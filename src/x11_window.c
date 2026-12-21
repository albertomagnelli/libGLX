//========================================================================
// GLX 3.6 X11 - www.glx.org
//------------------------------------------------------------------------
// Copyright (c) 2002-2006 Marcus Geelnard
// Copyright (c) 2006-2019 Camilla Löwy <elmindreda@glx.org>
//
// This software is provided 'as-is', without any express or implied
// warranty. In no event will the authors be held liable for any damages
// arising from the use of this software.
//
// Permission is granted to anyone to use this software for any purpose,
// including commercial applications, and to alter it and redistribute it
// freely, subject to the following restrictions:
//
// 1. The origin of this software must not be misrepresented; you must not
//    claim that you wrote the original software. If you use this software
//    in a product, an acknowledgment in the product documentation would
//    be appreciated but is not required.
//
// 2. Altered source versions must be plainly marked as such, and must not
//    be misrepresented as being the original software.
//
// 3. This notice may not be removed or altered from any source
//    distribution.
//
//========================================================================

#include "internal.h"

#if defined(_GLX_X11)

#include <X11/cursorfont.h>
#include <X11/Xmd.h>

#include <poll.h>

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <errno.h>
#include <assert.h>

// Action for EWMH client messages
#define _NET_WM_STATE_REMOVE        0
#define _NET_WM_STATE_ADD           1
#define _NET_WM_STATE_TOGGLE        2

// Additional mouse button names for XButtonEvent
#define Button6            6
#define Button7            7

// Motif WM hints flags
#define MWM_HINTS_DECORATIONS   2
#define MWM_DECOR_ALL           1

#define _GLX_XDND_VERSION 5

// Wait for event data to arrive on the X11 display socket
// This avoids blocking other threads via the per-display Xlib lock that also
// covers GLX functions
//
static GLXbool waitForX11Event(double* timeout)
{
    struct pollfd fd = { ConnectionNumber(_glx.x11.display), POLLIN };

    while (!XPending(_glx.x11.display))
    {
        if (!_glxPollPOSIX(&fd, 1, timeout))
            return GLX_FALSE;
    }

    return GLX_TRUE;
}

// Wait for event data to arrive on any event file descriptor
// This avoids blocking other threads via the per-display Xlib lock that also
// covers GLX functions
//
static GLXbool waitForAnyEvent(double* timeout)
{
    enum { XLIB_FD, PIPE_FD, INOTIFY_FD };
    struct pollfd fds[] =
    {
        [XLIB_FD] = { ConnectionNumber(_glx.x11.display), POLLIN },
        [PIPE_FD] = { _glx.x11.emptyEventPipe[0], POLLIN },
        [INOTIFY_FD] = { -1, POLLIN }
    };

#if defined(GLX_BUILD_LINUX_JOYSTICK)
    if (_glx.joysticksInitialized)
        fds[INOTIFY_FD].fd = _glx.linjs.inotify;
#endif

    while (!XPending(_glx.x11.display))
    {
        if (!_glxPollPOSIX(fds, sizeof(fds) / sizeof(fds[0]), timeout))
            return GLX_FALSE;

        for (int i = 1; i < sizeof(fds) / sizeof(fds[0]); i++)
        {
            if (fds[i].revents & POLLIN)
                return GLX_TRUE;
        }
    }

    return GLX_TRUE;
}

// Writes a byte to the empty event pipe
//
static void writeEmptyEvent(void)
{
    for (;;)
    {
        const char byte = 0;
        const ssize_t result = write(_glx.x11.emptyEventPipe[1], &byte, 1);
        if (result == 1 || (result == -1 && errno != EINTR))
            break;
    }
}

// Drains available data from the empty event pipe
//
static void drainEmptyEvents(void)
{
    for (;;)
    {
        char dummy[64];
        const ssize_t result = read(_glx.x11.emptyEventPipe[0], dummy, sizeof(dummy));
        if (result == -1 && errno != EINTR)
            break;
    }
}

// Waits until a VisibilityNotify event arrives for the specified window or the
// timeout period elapses (ICCCM section 4.2.2)
//
static GLXbool waitForVisibilityNotify(_GLXwindow* window)
{
    XEvent dummy;
    double timeout = 0.1;

    while (!XCheckTypedWindowEvent(_glx.x11.display,
                                   window->x11.handle,
                                   VisibilityNotify,
                                   &dummy))
    {
        if (!waitForX11Event(&timeout))
            return GLX_FALSE;
    }

    return GLX_TRUE;
}

// Returns whether the window is iconified
//
static int getWindowState(_GLXwindow* window)
{
    int result = WithdrawnState;
    struct {
        CARD32 state;
        Window icon;
    } *state = NULL;

    if (_glxGetWindowPropertyX11(window->x11.handle,
                                  _glx.x11.WM_STATE,
                                  _glx.x11.WM_STATE,
                                  (unsigned char**) &state) >= 2)
    {
        result = state->state;
    }

    if (state)
        XFree(state);

    return result;
}

// Returns whether the event is a selection event
//
static Bool isSelectionEvent(Display* display, XEvent* event, XPointer pointer)
{
    if (event->xany.window != _glx.x11.helperWindowHandle)
        return False;

    return event->type == SelectionRequest ||
           event->type == SelectionNotify ||
           event->type == SelectionClear;
}

// Returns whether it is a _NET_FRAME_EXTENTS event for the specified window
//
static Bool isFrameExtentsEvent(Display* display, XEvent* event, XPointer pointer)
{
    _GLXwindow* window = (_GLXwindow*) pointer;
    return event->type == PropertyNotify &&
           event->xproperty.state == PropertyNewValue &&
           event->xproperty.window == window->x11.handle &&
           event->xproperty.atom == _glx.x11.NET_FRAME_EXTENTS;
}

// Returns whether it is a property event for the specified selection transfer
//
static Bool isSelPropNewValueNotify(Display* display, XEvent* event, XPointer pointer)
{
    XEvent* notification = (XEvent*) pointer;
    return event->type == PropertyNotify &&
           event->xproperty.state == PropertyNewValue &&
           event->xproperty.window == notification->xselection.requestor &&
           event->xproperty.atom == notification->xselection.property;
}

// Translates an X event modifier state mask
//
static int translateState(int state)
{
    int mods = 0;

    if (state & ShiftMask)
        mods |= GLX_MOD_SHIFT;
    if (state & ControlMask)
        mods |= GLX_MOD_CONTROL;
    if (state & Mod1Mask)
        mods |= GLX_MOD_ALT;
    if (state & Mod4Mask)
        mods |= GLX_MOD_SUPER;
    if (state & LockMask)
        mods |= GLX_MOD_CAPS_LOCK;
    if (state & Mod2Mask)
        mods |= GLX_MOD_NUM_LOCK;

    return mods;
}

// Translates an X11 key code to a GLX key token
//
static int translateKey(int scancode)
{
    // Use the pre-filled LUT (see createKeyTables() in x11_init.c)
    if (scancode < 0 || scancode > 255)
        return GLX_KEY_UNKNOWN;

    return _glx.x11.keycodes[scancode];
}

// Sends an EWMH or ICCCM event to the window manager
//
static void sendEventToWM(_GLXwindow* window, Atom type,
                          long a, long b, long c, long d, long e)
{
    XEvent event = { ClientMessage };
    event.xclient.window = window->x11.handle;
    event.xclient.format = 32; // Data is 32-bit longs
    event.xclient.message_type = type;
    event.xclient.data.l[0] = a;
    event.xclient.data.l[1] = b;
    event.xclient.data.l[2] = c;
    event.xclient.data.l[3] = d;
    event.xclient.data.l[4] = e;

    XSendEvent(_glx.x11.display, _glx.x11.root,
               False,
               SubstructureNotifyMask | SubstructureRedirectMask,
               &event);
}

// Updates the normal hints according to the window settings
//
static void updateNormalHints(_GLXwindow* window, int width, int height)
{
    XSizeHints* hints = XAllocSizeHints();

    long supplied;
    XGetWMNormalHints(_glx.x11.display, window->x11.handle, hints, &supplied);

    hints->flags &= ~(PMinSize | PMaxSize | PAspect);

    if (!window->monitor)
    {
        if (window->resizable)
        {
            if (window->minwidth != GLX_DONT_CARE &&
                window->minheight != GLX_DONT_CARE)
            {
                hints->flags |= PMinSize;
                hints->min_width = window->minwidth;
                hints->min_height = window->minheight;
            }

            if (window->maxwidth != GLX_DONT_CARE &&
                window->maxheight != GLX_DONT_CARE)
            {
                hints->flags |= PMaxSize;
                hints->max_width = window->maxwidth;
                hints->max_height = window->maxheight;
            }

            if (window->numer != GLX_DONT_CARE &&
                window->denom != GLX_DONT_CARE)
            {
                hints->flags |= PAspect;
                hints->min_aspect.x = hints->max_aspect.x = window->numer;
                hints->min_aspect.y = hints->max_aspect.y = window->denom;
            }
        }
        else
        {
            hints->flags |= (PMinSize | PMaxSize);
            hints->min_width  = hints->max_width  = width;
            hints->min_height = hints->max_height = height;
        }
    }

    XSetWMNormalHints(_glx.x11.display, window->x11.handle, hints);
    XFree(hints);
}

// Updates the full screen status of the window
//
static void updateWindowMode(_GLXwindow* window)
{
    if (window->monitor)
    {
        if (_glx.x11.xinerama.available &&
            _glx.x11.NET_WM_FULLSCREEN_MONITORS)
        {
            sendEventToWM(window,
                          _glx.x11.NET_WM_FULLSCREEN_MONITORS,
                          window->monitor->x11.index,
                          window->monitor->x11.index,
                          window->monitor->x11.index,
                          window->monitor->x11.index,
                          0);
        }

        if (_glx.x11.NET_WM_STATE && _glx.x11.NET_WM_STATE_FULLSCREEN)
        {
            sendEventToWM(window,
                          _glx.x11.NET_WM_STATE,
                          _NET_WM_STATE_ADD,
                          _glx.x11.NET_WM_STATE_FULLSCREEN,
                          0, 1, 0);
        }
        else
        {
            // This is the butcher's way of removing window decorations
            // Setting the override-redirect attribute on a window makes the
            // window manager ignore the window completely (ICCCM, section 4)
            // The good thing is that this makes undecorated full screen windows
            // easy to do; the bad thing is that we have to do everything
            // manually and some things (like iconify/restore) won't work at
            // all, as those are tasks usually performed by the window manager

            XSetWindowAttributes attributes;
            attributes.override_redirect = True;
            XChangeWindowAttributes(_glx.x11.display,
                                    window->x11.handle,
                                    CWOverrideRedirect,
                                    &attributes);

            window->x11.overrideRedirect = GLX_TRUE;
        }

        // Enable compositor bypass
        if (!window->x11.transparent)
        {
            const unsigned long value = 1;

            XChangeProperty(_glx.x11.display,  window->x11.handle,
                            _glx.x11.NET_WM_BYPASS_COMPOSITOR, XA_CARDINAL, 32,
                            PropModeReplace, (unsigned char*) &value, 1);
        }
    }
    else
    {
        if (_glx.x11.xinerama.available &&
            _glx.x11.NET_WM_FULLSCREEN_MONITORS)
        {
            XDeleteProperty(_glx.x11.display, window->x11.handle,
                            _glx.x11.NET_WM_FULLSCREEN_MONITORS);
        }

        if (_glx.x11.NET_WM_STATE && _glx.x11.NET_WM_STATE_FULLSCREEN)
        {
            sendEventToWM(window,
                          _glx.x11.NET_WM_STATE,
                          _NET_WM_STATE_REMOVE,
                          _glx.x11.NET_WM_STATE_FULLSCREEN,
                          0, 1, 0);
        }
        else
        {
            XSetWindowAttributes attributes;
            attributes.override_redirect = False;
            XChangeWindowAttributes(_glx.x11.display,
                                    window->x11.handle,
                                    CWOverrideRedirect,
                                    &attributes);

            window->x11.overrideRedirect = GLX_FALSE;
        }

        // Disable compositor bypass
        if (!window->x11.transparent)
        {
            XDeleteProperty(_glx.x11.display, window->x11.handle,
                            _glx.x11.NET_WM_BYPASS_COMPOSITOR);
        }
    }
}

// Decode a Unicode code point from a UTF-8 stream
// Based on cutef8 by Jeff Bezanson (Public Domain)
//
static uint32_t decodeUTF8(const char** s)
{
    uint32_t codepoint = 0, count = 0;
    static const uint32_t offsets[] =
    {
        0x00000000u, 0x00003080u, 0x000e2080u,
        0x03c82080u, 0xfa082080u, 0x82082080u
    };

    do
    {
        codepoint = (codepoint << 6) + (unsigned char) **s;
        (*s)++;
        count++;
    } while ((**s & 0xc0) == 0x80);

    assert(count <= 6);
    return codepoint - offsets[count - 1];
}

// Convert the specified Latin-1 string to UTF-8
//
static char* convertLatin1toUTF8(const char* source)
{
    size_t size = 1;
    const char* sp;

    for (sp = source;  *sp;  sp++)
        size += (*sp & 0x80) ? 2 : 1;

    char* target = _glx_calloc(size, 1);
    char* tp = target;

    for (sp = source;  *sp;  sp++)
        tp += _glxEncodeUTF8(tp, *sp);

    return target;
}

// Updates the cursor image according to its cursor mode
//
static void updateCursorImage(_GLXwindow* window)
{
    if (window->cursorMode == GLX_CURSOR_NORMAL ||
        window->cursorMode == GLX_CURSOR_CAPTURED)
    {
        if (window->cursor)
        {
            XDefineCursor(_glx.x11.display, window->x11.handle,
                          window->cursor->x11.handle);
        }
        else
            XUndefineCursor(_glx.x11.display, window->x11.handle);
    }
    else
    {
        XDefineCursor(_glx.x11.display, window->x11.handle,
                      _glx.x11.hiddenCursorHandle);
    }
}

// Grabs the cursor and confines it to the window
//
static void captureCursor(_GLXwindow* window)
{
    XGrabPointer(_glx.x11.display, window->x11.handle, True,
                 ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
                 GrabModeAsync, GrabModeAsync,
                 window->x11.handle,
                 None,
                 CurrentTime);
}

// Ungrabs the cursor
//
static void releaseCursor(void)
{
    XUngrabPointer(_glx.x11.display, CurrentTime);
}

// Enable XI2 raw mouse motion events
//
static void enableRawMouseMotion(_GLXwindow* window)
{
    XIEventMask em;
    unsigned char mask[XIMaskLen(XI_RawMotion)] = { 0 };

    em.deviceid = XIAllMasterDevices;
    em.mask_len = sizeof(mask);
    em.mask = mask;
    XISetMask(mask, XI_RawMotion);

    XISelectEvents(_glx.x11.display, _glx.x11.root, &em, 1);
}

// Disable XI2 raw mouse motion events
//
static void disableRawMouseMotion(_GLXwindow* window)
{
    XIEventMask em;
    unsigned char mask[] = { 0 };

    em.deviceid = XIAllMasterDevices;
    em.mask_len = sizeof(mask);
    em.mask = mask;

    XISelectEvents(_glx.x11.display, _glx.x11.root, &em, 1);
}

// Apply disabled cursor mode to a focused window
//
static void disableCursor(_GLXwindow* window)
{
    if (window->rawMouseMotion)
        enableRawMouseMotion(window);

    _glx.x11.disabledCursorWindow = window;
    _glxGetCursorPosX11(window,
                         &_glx.x11.restoreCursorPosX,
                         &_glx.x11.restoreCursorPosY);
    updateCursorImage(window);
    _glxCenterCursorInContentArea(window);
    captureCursor(window);
}

// Exit disabled cursor mode for the specified window
//
static void enableCursor(_GLXwindow* window)
{
    if (window->rawMouseMotion)
        disableRawMouseMotion(window);

    _glx.x11.disabledCursorWindow = NULL;
    releaseCursor();
    _glxSetCursorPosX11(window,
                         _glx.x11.restoreCursorPosX,
                         _glx.x11.restoreCursorPosY);
    updateCursorImage(window);
}

// Clear its handle when the input context has been destroyed
//
static void inputContextDestroyCallback(XIC ic, XPointer clientData, XPointer callData)
{
    _GLXwindow* window = (_GLXwindow*) clientData;
    window->x11.ic = NULL;
}

// Create the X11 window (and its colormap)
//
static GLXbool createNativeWindow(_GLXwindow* window,
                                   const _GLXwndconfig* wndconfig,
                                   Visual* visual, int depth)
{
    int width = wndconfig->width;
    int height = wndconfig->height;

    if (wndconfig->scaleToMonitor)
    {
        width *= _glx.x11.contentScaleX;
        height *= _glx.x11.contentScaleY;
    }

    // The dimensions must be nonzero, or a BadValue error results.
    width = _glx_max(1, width);
    height = _glx_max(1, height);

    int xpos = 0, ypos = 0;

    if (wndconfig->xpos != GLX_ANY_POSITION && wndconfig->ypos != GLX_ANY_POSITION)
    {
        xpos = wndconfig->xpos;
        ypos = wndconfig->ypos;
    }

    // Create a colormap based on the visual used by the current context
    window->x11.colormap = XCreateColormap(_glx.x11.display,
                                           _glx.x11.root,
                                           visual,
                                           AllocNone);

    window->x11.transparent = _glxIsVisualTransparentX11(visual);

    XSetWindowAttributes wa = { 0 };
    wa.colormap = window->x11.colormap;
    wa.event_mask = StructureNotifyMask | KeyPressMask | KeyReleaseMask |
                    PointerMotionMask | ButtonPressMask | ButtonReleaseMask |
                    ExposureMask | FocusChangeMask | VisibilityChangeMask |
                    EnterWindowMask | LeaveWindowMask | PropertyChangeMask;

    _glxGrabErrorHandlerX11();

    window->x11.parent = _glx.x11.root;
    window->x11.handle = XCreateWindow(_glx.x11.display,
                                       _glx.x11.root,
                                       xpos, ypos,
                                       width, height,
                                       0,      // Border width
                                       depth,  // Color depth
                                       InputOutput,
                                       visual,
                                       CWBorderPixel | CWColormap | CWEventMask,
                                       &wa);

    _glxReleaseErrorHandlerX11();

    if (!window->x11.handle)
    {
        _glxInputErrorX11(GLX_PLATFORM_ERROR,
                           "X11: Failed to create window");
        return GLX_FALSE;
    }

    XSaveContext(_glx.x11.display,
                 window->x11.handle,
                 _glx.x11.context,
                 (XPointer) window);

    if (!wndconfig->decorated)
        _glxSetWindowDecoratedX11(window, GLX_FALSE);

    if (_glx.x11.NET_WM_STATE && !window->monitor)
    {
        Atom states[3];
        int count = 0;

        if (wndconfig->floating)
        {
            if (_glx.x11.NET_WM_STATE_ABOVE)
                states[count++] = _glx.x11.NET_WM_STATE_ABOVE;
        }

        if (wndconfig->maximized)
        {
            if (_glx.x11.NET_WM_STATE_MAXIMIZED_VERT &&
                _glx.x11.NET_WM_STATE_MAXIMIZED_HORZ)
            {
                states[count++] = _glx.x11.NET_WM_STATE_MAXIMIZED_VERT;
                states[count++] = _glx.x11.NET_WM_STATE_MAXIMIZED_HORZ;
                window->x11.maximized = GLX_TRUE;
            }
        }

        if (count)
        {
            XChangeProperty(_glx.x11.display, window->x11.handle,
                            _glx.x11.NET_WM_STATE, XA_ATOM, 32,
                            PropModeReplace, (unsigned char*) states, count);
        }
    }

    // Declare the WM protocols supported by GLX
    {
        Atom protocols[] =
        {
            _glx.x11.WM_DELETE_WINDOW,
            _glx.x11.NET_WM_PING
        };

        XSetWMProtocols(_glx.x11.display, window->x11.handle,
                        protocols, sizeof(protocols) / sizeof(Atom));
    }

    // Declare our PID
    {
        const long pid = getpid();

        XChangeProperty(_glx.x11.display,  window->x11.handle,
                        _glx.x11.NET_WM_PID, XA_CARDINAL, 32,
                        PropModeReplace,
                        (unsigned char*) &pid, 1);
    }

    if (_glx.x11.NET_WM_WINDOW_TYPE && _glx.x11.NET_WM_WINDOW_TYPE_NORMAL)
    {
        Atom type = _glx.x11.NET_WM_WINDOW_TYPE_NORMAL;
        XChangeProperty(_glx.x11.display,  window->x11.handle,
                        _glx.x11.NET_WM_WINDOW_TYPE, XA_ATOM, 32,
                        PropModeReplace, (unsigned char*) &type, 1);
    }

    // Set ICCCM WM_HINTS property
    {
        XWMHints* hints = XAllocWMHints();
        if (!hints)
        {
            _glxInputError(GLX_OUT_OF_MEMORY,
                            "X11: Failed to allocate WM hints");
            return GLX_FALSE;
        }

        hints->flags = StateHint;
        hints->initial_state = NormalState;

        XSetWMHints(_glx.x11.display, window->x11.handle, hints);
        XFree(hints);
    }

    // Set ICCCM WM_NORMAL_HINTS property
    {
        XSizeHints* hints = XAllocSizeHints();
        if (!hints)
        {
            _glxInputError(GLX_OUT_OF_MEMORY, "X11: Failed to allocate size hints");
            return GLX_FALSE;
        }

        if (!wndconfig->resizable)
        {
            hints->flags |= (PMinSize | PMaxSize);
            hints->min_width  = hints->max_width  = width;
            hints->min_height = hints->max_height = height;
        }

        // HACK: Explicitly setting PPosition to any value causes some WMs, notably
        //       Compiz and Metacity, to honor the position of unmapped windows
        if (wndconfig->xpos != GLX_ANY_POSITION && wndconfig->ypos != GLX_ANY_POSITION)
        {
            hints->flags |= PPosition;
            hints->x = 0;
            hints->y = 0;
        }

        hints->flags |= PWinGravity;
        hints->win_gravity = StaticGravity;

        XSetWMNormalHints(_glx.x11.display, window->x11.handle, hints);
        XFree(hints);
    }

    // Set ICCCM WM_CLASS property
    {
        XClassHint* hint = XAllocClassHint();

        if (strlen(wndconfig->x11.instanceName) &&
            strlen(wndconfig->x11.className))
        {
            hint->res_name = (char*) wndconfig->x11.instanceName;
            hint->res_class = (char*) wndconfig->x11.className;
        }
        else
        {
            const char* resourceName = getenv("RESOURCE_NAME");
            if (resourceName && strlen(resourceName))
                hint->res_name = (char*) resourceName;
            else if (strlen(window->title))
                hint->res_name = (char*) window->title;
            else
                hint->res_name = (char*) "glx-application";

            if (strlen(window->title))
                hint->res_class = (char*) window->title;
            else
                hint->res_class = (char*) "GLX-Application";
        }

        XSetClassHint(_glx.x11.display, window->x11.handle, hint);
        XFree(hint);
    }

    // Announce support for Xdnd (drag and drop)
    {
        const Atom version = _GLX_XDND_VERSION;
        XChangeProperty(_glx.x11.display, window->x11.handle,
                        _glx.x11.XdndAware, XA_ATOM, 32,
                        PropModeReplace, (unsigned char*) &version, 1);
    }

    if (_glx.x11.im)
        _glxCreateInputContextX11(window);

    _glxSetWindowTitleX11(window, window->title);
    _glxGetWindowPosX11(window, &window->x11.xpos, &window->x11.ypos);
    _glxGetWindowSizeX11(window, &window->x11.width, &window->x11.height);

    return GLX_TRUE;
}

// Set the specified property to the selection converted to the requested target
//
static Atom writeTargetToProperty(const XSelectionRequestEvent* request)
{
    char* selectionString = NULL;
    const Atom formats[] = { _glx.x11.UTF8_STRING, XA_STRING };
    const int formatCount = sizeof(formats) / sizeof(formats[0]);

    if (request->selection == _glx.x11.PRIMARY)
        selectionString = _glx.x11.primarySelectionString;
    else
        selectionString = _glx.x11.clipboardString;

    if (request->property == None)
    {
        // The requester is a legacy client (ICCCM section 2.2)
        // We don't support legacy clients, so fail here
        return None;
    }

    if (request->target == _glx.x11.TARGETS)
    {
        // The list of supported targets was requested

        const Atom targets[] = { _glx.x11.TARGETS,
                                 _glx.x11.MULTIPLE,
                                 _glx.x11.UTF8_STRING,
                                 XA_STRING };

        XChangeProperty(_glx.x11.display,
                        request->requestor,
                        request->property,
                        XA_ATOM,
                        32,
                        PropModeReplace,
                        (unsigned char*) targets,
                        sizeof(targets) / sizeof(targets[0]));

        return request->property;
    }

    if (request->target == _glx.x11.MULTIPLE)
    {
        // Multiple conversions were requested

        Atom* targets;
        const unsigned long count =
            _glxGetWindowPropertyX11(request->requestor,
                                      request->property,
                                      _glx.x11.ATOM_PAIR,
                                      (unsigned char**) &targets);

        for (unsigned long i = 0;  i < count;  i += 2)
        {
            int j;

            for (j = 0;  j < formatCount;  j++)
            {
                if (targets[i] == formats[j])
                    break;
            }

            if (j < formatCount)
            {
                XChangeProperty(_glx.x11.display,
                                request->requestor,
                                targets[i + 1],
                                targets[i],
                                8,
                                PropModeReplace,
                                (unsigned char *) selectionString,
                                strlen(selectionString));
            }
            else
                targets[i + 1] = None;
        }

        XChangeProperty(_glx.x11.display,
                        request->requestor,
                        request->property,
                        _glx.x11.ATOM_PAIR,
                        32,
                        PropModeReplace,
                        (unsigned char*) targets,
                        count);

        XFree(targets);

        return request->property;
    }

    if (request->target == _glx.x11.SAVE_TARGETS)
    {
        // The request is a check whether we support SAVE_TARGETS
        // It should be handled as a no-op side effect target

        XChangeProperty(_glx.x11.display,
                        request->requestor,
                        request->property,
                        _glx.x11.NULL_,
                        32,
                        PropModeReplace,
                        NULL,
                        0);

        return request->property;
    }

    // Conversion to a data target was requested

    for (int i = 0;  i < formatCount;  i++)
    {
        if (request->target == formats[i])
        {
            // The requested target is one we support

            XChangeProperty(_glx.x11.display,
                            request->requestor,
                            request->property,
                            request->target,
                            8,
                            PropModeReplace,
                            (unsigned char *) selectionString,
                            strlen(selectionString));

            return request->property;
        }
    }

    // The requested target is not supported

    return None;
}

static void handleSelectionRequest(XEvent* event)
{
    const XSelectionRequestEvent* request = &event->xselectionrequest;

    XEvent reply = { SelectionNotify };
    reply.xselection.property = writeTargetToProperty(request);
    reply.xselection.display = request->display;
    reply.xselection.requestor = request->requestor;
    reply.xselection.selection = request->selection;
    reply.xselection.target = request->target;
    reply.xselection.time = request->time;

    XSendEvent(_glx.x11.display, request->requestor, False, 0, &reply);
}

static const char* getSelectionString(Atom selection)
{
    char** selectionString = NULL;
    const Atom targets[] = { _glx.x11.UTF8_STRING, XA_STRING };
    const size_t targetCount = sizeof(targets) / sizeof(targets[0]);

    if (selection == _glx.x11.PRIMARY)
        selectionString = &_glx.x11.primarySelectionString;
    else
        selectionString = &_glx.x11.clipboardString;

    if (XGetSelectionOwner(_glx.x11.display, selection) ==
        _glx.x11.helperWindowHandle)
    {
        // Instead of doing a large number of X round-trips just to put this
        // string into a window property and then read it back, just return it
        return *selectionString;
    }

    _glx_free(*selectionString);
    *selectionString = NULL;

    for (size_t i = 0;  i < targetCount;  i++)
    {
        char* data;
        Atom actualType;
        int actualFormat;
        unsigned long itemCount, bytesAfter;
        XEvent notification, dummy;

        XConvertSelection(_glx.x11.display,
                          selection,
                          targets[i],
                          _glx.x11.GLX_SELECTION,
                          _glx.x11.helperWindowHandle,
                          CurrentTime);

        while (!XCheckTypedWindowEvent(_glx.x11.display,
                                       _glx.x11.helperWindowHandle,
                                       SelectionNotify,
                                       &notification))
        {
            waitForX11Event(NULL);
        }

        if (notification.xselection.property == None)
            continue;

        XCheckIfEvent(_glx.x11.display,
                      &dummy,
                      isSelPropNewValueNotify,
                      (XPointer) &notification);

        XGetWindowProperty(_glx.x11.display,
                           notification.xselection.requestor,
                           notification.xselection.property,
                           0,
                           LONG_MAX,
                           True,
                           AnyPropertyType,
                           &actualType,
                           &actualFormat,
                           &itemCount,
                           &bytesAfter,
                           (unsigned char**) &data);

        if (actualType == _glx.x11.INCR)
        {
            size_t size = 1;
            char* string = NULL;

            for (;;)
            {
                while (!XCheckIfEvent(_glx.x11.display,
                                      &dummy,
                                      isSelPropNewValueNotify,
                                      (XPointer) &notification))
                {
                    waitForX11Event(NULL);
                }

                XFree(data);
                XGetWindowProperty(_glx.x11.display,
                                   notification.xselection.requestor,
                                   notification.xselection.property,
                                   0,
                                   LONG_MAX,
                                   True,
                                   AnyPropertyType,
                                   &actualType,
                                   &actualFormat,
                                   &itemCount,
                                   &bytesAfter,
                                   (unsigned char**) &data);

                if (itemCount)
                {
                    size += itemCount;
                    string = _glx_realloc(string, size);
                    string[size - itemCount - 1] = '\0';
                    strcat(string, data);
                }

                if (!itemCount)
                {
                    if (string)
                    {
                        if (targets[i] == XA_STRING)
                        {
                            *selectionString = convertLatin1toUTF8(string);
                            _glx_free(string);
                        }
                        else
                            *selectionString = string;
                    }

                    break;
                }
            }
        }
        else if (actualType == targets[i])
        {
            if (targets[i] == XA_STRING)
                *selectionString = convertLatin1toUTF8(data);
            else
                *selectionString = _glx_strdup(data);
        }

        XFree(data);

        if (*selectionString)
            break;
    }

    if (!*selectionString)
    {
        _glxInputError(GLX_FORMAT_UNAVAILABLE,
                        "X11: Failed to convert selection to string");
    }

    return *selectionString;
}

// Make the specified window and its video mode active on its monitor
//
static void acquireMonitor(_GLXwindow* window)
{
    if (_glx.x11.saver.count == 0)
    {
        // Remember old screen saver settings
        XGetScreenSaver(_glx.x11.display,
                        &_glx.x11.saver.timeout,
                        &_glx.x11.saver.interval,
                        &_glx.x11.saver.blanking,
                        &_glx.x11.saver.exposure);

        // Disable screen saver
        XSetScreenSaver(_glx.x11.display, 0, 0, DontPreferBlanking,
                        DefaultExposures);
    }

    if (!window->monitor->window)
        _glx.x11.saver.count++;

    _glxSetVideoModeX11(window->monitor, &window->videoMode);

    if (window->x11.overrideRedirect)
    {
        int xpos, ypos;
        GLXvidmode mode;

        // Manually position the window over its monitor
        _glxGetMonitorPosX11(window->monitor, &xpos, &ypos);
        _glxGetVideoModeX11(window->monitor, &mode);

        XMoveResizeWindow(_glx.x11.display, window->x11.handle,
                          xpos, ypos, mode.width, mode.height);
    }

    _glxInputMonitorWindow(window->monitor, window);
}

// Remove the window and restore the original video mode
//
static void releaseMonitor(_GLXwindow* window)
{
    if (window->monitor->window != window)
        return;

    _glxInputMonitorWindow(window->monitor, NULL);
    _glxRestoreVideoModeX11(window->monitor);

    _glx.x11.saver.count--;

    if (_glx.x11.saver.count == 0)
    {
        // Restore old screen saver settings
        XSetScreenSaver(_glx.x11.display,
                        _glx.x11.saver.timeout,
                        _glx.x11.saver.interval,
                        _glx.x11.saver.blanking,
                        _glx.x11.saver.exposure);
    }
}

// Process the specified X event
//
static void processEvent(XEvent *event)
{
    int keycode = 0;
    Bool filtered = False;

    // HACK: Save scancode as some IMs clear the field in XFilterEvent
    if (event->type == KeyPress || event->type == KeyRelease)
        keycode = event->xkey.keycode;

    filtered = XFilterEvent(event, None);

    if (_glx.x11.randr.available)
    {
        if (event->type == _glx.x11.randr.eventBase + RRNotify)
        {
            XRRUpdateConfiguration(event);
            _glxPollMonitorsX11();
            return;
        }
    }

    if (_glx.x11.xkb.available)
    {
        if (event->type == _glx.x11.xkb.eventBase + XkbEventCode)
        {
            if (((XkbEvent*) event)->any.xkb_type == XkbStateNotify &&
                (((XkbEvent*) event)->state.changed & XkbGroupStateMask))
            {
                _glx.x11.xkb.group = ((XkbEvent*) event)->state.group;
            }

            return;
        }
    }

    if (event->type == GenericEvent)
    {
        if (_glx.x11.xi.available)
        {
            _GLXwindow* window = _glx.x11.disabledCursorWindow;

            if (window &&
                window->rawMouseMotion &&
                event->xcookie.extension == _glx.x11.xi.majorOpcode &&
                XGetEventData(_glx.x11.display, &event->xcookie) &&
                event->xcookie.evtype == XI_RawMotion)
            {
                XIRawEvent* re = event->xcookie.data;
                if (re->valuators.mask_len)
                {
                    const double* values = re->raw_values;
                    double xpos = window->virtualCursorPosX;
                    double ypos = window->virtualCursorPosY;

                    if (XIMaskIsSet(re->valuators.mask, 0))
                    {
                        xpos += *values;
                        values++;
                    }

                    if (XIMaskIsSet(re->valuators.mask, 1))
                        ypos += *values;

                    _glxInputCursorPos(window, xpos, ypos);
                }
            }

            XFreeEventData(_glx.x11.display, &event->xcookie);
        }

        return;
    }

    if (event->type == SelectionRequest)
    {
        handleSelectionRequest(event);
        return;
    }

    _GLXwindow* window = NULL;
    if (XFindContext(_glx.x11.display,
                     event->xany.window,
                     _glx.x11.context,
                     (XPointer*) &window) != 0)
    {
        // This is an event for a window that has already been destroyed
        return;
    }

    switch (event->type)
    {
        case ReparentNotify:
        {
            window->x11.parent = event->xreparent.parent;
            return;
        }

        case KeyPress:
        {
            const int key = translateKey(keycode);
            const int mods = translateState(event->xkey.state);
            const int plain = !(mods & (GLX_MOD_CONTROL | GLX_MOD_ALT));

            if (window->x11.ic)
            {
                // HACK: Do not report the key press events duplicated by XIM
                //       Duplicate key releases are filtered out implicitly by
                //       the GLX key repeat logic in _glxInputKey
                //       A timestamp per key is used to handle simultaneous keys
                // NOTE: Always allow the first event for each key through
                //       (the server never sends a timestamp of zero)
                // NOTE: Timestamp difference is compared to handle wrap-around
                Time diff = event->xkey.time - window->x11.keyPressTimes[keycode];
                if (diff == event->xkey.time || (diff > 0 && diff < ((Time)1 << 31)))
                {
                    if (keycode)
                        _glxInputKey(window, key, keycode, GLX_PRESS, mods);

                    window->x11.keyPressTimes[keycode] = event->xkey.time;
                }

                if (!filtered)
                {
                    int count;
                    Status status;
                    char buffer[100];
                    char* chars = buffer;

                    count = Xutf8LookupString(window->x11.ic,
                                              &event->xkey,
                                              buffer, sizeof(buffer) - 1,
                                              NULL, &status);

                    if (status == XBufferOverflow)
                    {
                        chars = _glx_calloc(count + 1, 1);
                        count = Xutf8LookupString(window->x11.ic,
                                                  &event->xkey,
                                                  chars, count,
                                                  NULL, &status);
                    }

                    if (status == XLookupChars || status == XLookupBoth)
                    {
                        const char* c = chars;
                        chars[count] = '\0';
                        while (c - chars < count)
                            _glxInputChar(window, decodeUTF8(&c), mods, plain);
                    }

                    if (chars != buffer)
                        _glx_free(chars);
                }
            }
            else
            {
                KeySym keysym;
                XLookupString(&event->xkey, NULL, 0, &keysym, NULL);

                _glxInputKey(window, key, keycode, GLX_PRESS, mods);

                const uint32_t codepoint = _glxKeySym2UnicodeX11(keysym);
                if (codepoint != GLX_INVALID_CODEPOINT)
                    _glxInputChar(window, codepoint, mods, plain);
            }

            return;
        }

        case KeyRelease:
        {
            const int key = translateKey(keycode);
            const int mods = translateState(event->xkey.state);

            if (!_glx.x11.xkb.detectable)
            {
                // HACK: Key repeat events will arrive as KeyRelease/KeyPress
                //       pairs with similar or identical time stamps
                //       The key repeat logic in _glxInputKey expects only key
                //       presses to repeat, so detect and discard release events
                if (XEventsQueued(_glx.x11.display, QueuedAfterReading))
                {
                    XEvent next;
                    XPeekEvent(_glx.x11.display, &next);

                    if (next.type == KeyPress &&
                        next.xkey.window == event->xkey.window &&
                        next.xkey.keycode == keycode)
                    {
                        // HACK: The time of repeat events sometimes doesn't
                        //       match that of the press event, so add an
                        //       epsilon
                        //       Toshiyuki Takahashi can press a button
                        //       16 times per second so it's fairly safe to
                        //       assume that no human is pressing the key 50
                        //       times per second (value is ms)
                        if ((next.xkey.time - event->xkey.time) < 20)
                        {
                            // This is very likely a server-generated key repeat
                            // event, so ignore it
                            return;
                        }
                    }
                }
            }

            _glxInputKey(window, key, keycode, GLX_RELEASE, mods);
            return;
        }

        case ButtonPress:
        {
            const int mods = translateState(event->xbutton.state);

            if (event->xbutton.button == Button1)
                _glxInputMouseClick(window, GLX_MOUSE_BUTTON_LEFT, GLX_PRESS, mods);
            else if (event->xbutton.button == Button2)
                _glxInputMouseClick(window, GLX_MOUSE_BUTTON_MIDDLE, GLX_PRESS, mods);
            else if (event->xbutton.button == Button3)
                _glxInputMouseClick(window, GLX_MOUSE_BUTTON_RIGHT, GLX_PRESS, mods);

            // Modern X provides scroll events as mouse button presses
            else if (event->xbutton.button == Button4)
                _glxInputScroll(window, 0.0, 1.0);
            else if (event->xbutton.button == Button5)
                _glxInputScroll(window, 0.0, -1.0);
            else if (event->xbutton.button == Button6)
                _glxInputScroll(window, 1.0, 0.0);
            else if (event->xbutton.button == Button7)
                _glxInputScroll(window, -1.0, 0.0);

            else
            {
                // Additional buttons after 7 are treated as regular buttons
                // We subtract 4 to fill the gap left by scroll input above
                _glxInputMouseClick(window,
                                     event->xbutton.button - Button1 - 4,
                                     GLX_PRESS,
                                     mods);
            }

            return;
        }

        case ButtonRelease:
        {
            const int mods = translateState(event->xbutton.state);

            if (event->xbutton.button == Button1)
            {
                _glxInputMouseClick(window,
                                     GLX_MOUSE_BUTTON_LEFT,
                                     GLX_RELEASE,
                                     mods);
            }
            else if (event->xbutton.button == Button2)
            {
                _glxInputMouseClick(window,
                                     GLX_MOUSE_BUTTON_MIDDLE,
                                     GLX_RELEASE,
                                     mods);
            }
            else if (event->xbutton.button == Button3)
            {
                _glxInputMouseClick(window,
                                     GLX_MOUSE_BUTTON_RIGHT,
                                     GLX_RELEASE,
                                     mods);
            }
            else if (event->xbutton.button > Button7)
            {
                // Additional buttons after 7 are treated as regular buttons
                // We subtract 4 to fill the gap left by scroll input above
                _glxInputMouseClick(window,
                                     event->xbutton.button - Button1 - 4,
                                     GLX_RELEASE,
                                     mods);
            }

            return;
        }

        case EnterNotify:
        {
            // XEnterWindowEvent is XCrossingEvent
            const int x = event->xcrossing.x;
            const int y = event->xcrossing.y;

            // HACK: This is a workaround for WMs (KWM, Fluxbox) that otherwise
            //       ignore the defined cursor for hidden cursor mode
            if (window->cursorMode == GLX_CURSOR_HIDDEN)
                updateCursorImage(window);

            _glxInputCursorEnter(window, GLX_TRUE);
            _glxInputCursorPos(window, x, y);

            window->x11.lastCursorPosX = x;
            window->x11.lastCursorPosY = y;
            return;
        }

        case LeaveNotify:
        {
            _glxInputCursorEnter(window, GLX_FALSE);
            return;
        }

        case MotionNotify:
        {
            const int x = event->xmotion.x;
            const int y = event->xmotion.y;

            if (x != window->x11.warpCursorPosX ||
                y != window->x11.warpCursorPosY)
            {
                // The cursor was moved by something other than GLX

                if (window->cursorMode == GLX_CURSOR_DISABLED)
                {
                    if (_glx.x11.disabledCursorWindow != window)
                        return;
                    if (window->rawMouseMotion)
                        return;

                    const int dx = x - window->x11.lastCursorPosX;
                    const int dy = y - window->x11.lastCursorPosY;

                    _glxInputCursorPos(window,
                                        window->virtualCursorPosX + dx,
                                        window->virtualCursorPosY + dy);
                }
                else
                    _glxInputCursorPos(window, x, y);
            }

            window->x11.lastCursorPosX = x;
            window->x11.lastCursorPosY = y;
            return;
        }

        case ConfigureNotify:
        {
            if (event->xconfigure.width != window->x11.width ||
                event->xconfigure.height != window->x11.height)
            {
                window->x11.width = event->xconfigure.width;
                window->x11.height = event->xconfigure.height;

                _glxInputFramebufferSize(window,
                                          event->xconfigure.width,
                                          event->xconfigure.height);

                _glxInputWindowSize(window,
                                     event->xconfigure.width,
                                     event->xconfigure.height);
            }

            int xpos = event->xconfigure.x;
            int ypos = event->xconfigure.y;

            // NOTE: ConfigureNotify events from the server are in local
            //       coordinates, so if we are reparented we need to translate
            //       the position into root (screen) coordinates
            if (!event->xany.send_event && window->x11.parent != _glx.x11.root)
            {
                _glxGrabErrorHandlerX11();

                Window dummy;
                XTranslateCoordinates(_glx.x11.display,
                                      window->x11.parent,
                                      _glx.x11.root,
                                      xpos, ypos,
                                      &xpos, &ypos,
                                      &dummy);

                _glxReleaseErrorHandlerX11();
                if (_glx.x11.errorCode == BadWindow)
                    return;
            }

            if (xpos != window->x11.xpos || ypos != window->x11.ypos)
            {
                window->x11.xpos = xpos;
                window->x11.ypos = ypos;

                _glxInputWindowPos(window, xpos, ypos);
            }

            return;
        }

        case ClientMessage:
        {
            // Custom client message, probably from the window manager

            if (filtered)
                return;

            if (event->xclient.message_type == None)
                return;

            if (event->xclient.message_type == _glx.x11.WM_PROTOCOLS)
            {
                const Atom protocol = event->xclient.data.l[0];
                if (protocol == None)
                    return;

                if (protocol == _glx.x11.WM_DELETE_WINDOW)
                {
                    // The window manager was asked to close the window, for
                    // example by the user pressing a 'close' window decoration
                    // button
                    _glxInputWindowCloseRequest(window);
                }
                else if (protocol == _glx.x11.NET_WM_PING)
                {
                    // The window manager is pinging the application to ensure
                    // it's still responding to events

                    XEvent reply = *event;
                    reply.xclient.window = _glx.x11.root;

                    XSendEvent(_glx.x11.display, _glx.x11.root,
                               False,
                               SubstructureNotifyMask | SubstructureRedirectMask,
                               &reply);
                }
            }
            else if (event->xclient.message_type == _glx.x11.XdndEnter)
            {
                // A drag operation has entered the window
                unsigned long count;
                Atom* formats = NULL;
                const GLXbool list = event->xclient.data.l[1] & 1;

                _glx.x11.xdnd.source  = event->xclient.data.l[0];
                _glx.x11.xdnd.version = event->xclient.data.l[1] >> 24;
                _glx.x11.xdnd.format  = None;

                if (_glx.x11.xdnd.version > _GLX_XDND_VERSION)
                    return;

                if (list)
                {
                    count = _glxGetWindowPropertyX11(_glx.x11.xdnd.source,
                                                      _glx.x11.XdndTypeList,
                                                      XA_ATOM,
                                                      (unsigned char**) &formats);
                }
                else
                {
                    count = 3;
                    formats = (Atom*) event->xclient.data.l + 2;
                }

                for (unsigned int i = 0;  i < count;  i++)
                {
                    if (formats[i] == _glx.x11.text_uri_list)
                    {
                        _glx.x11.xdnd.format = _glx.x11.text_uri_list;
                        break;
                    }
                }

                if (list && formats)
                    XFree(formats);
            }
            else if (event->xclient.message_type == _glx.x11.XdndDrop)
            {
                // The drag operation has finished by dropping on the window
                Time time = CurrentTime;

                if (_glx.x11.xdnd.version > _GLX_XDND_VERSION)
                    return;

                if (_glx.x11.xdnd.format)
                {
                    if (_glx.x11.xdnd.version >= 1)
                        time = event->xclient.data.l[2];

                    // Request the chosen format from the source window
                    XConvertSelection(_glx.x11.display,
                                      _glx.x11.XdndSelection,
                                      _glx.x11.xdnd.format,
                                      _glx.x11.XdndSelection,
                                      window->x11.handle,
                                      time);
                }
                else if (_glx.x11.xdnd.version >= 2)
                {
                    XEvent reply = { ClientMessage };
                    reply.xclient.window = _glx.x11.xdnd.source;
                    reply.xclient.message_type = _glx.x11.XdndFinished;
                    reply.xclient.format = 32;
                    reply.xclient.data.l[0] = window->x11.handle;
                    reply.xclient.data.l[1] = 0; // The drag was rejected
                    reply.xclient.data.l[2] = None;

                    XSendEvent(_glx.x11.display, _glx.x11.xdnd.source,
                               False, NoEventMask, &reply);
                    XFlush(_glx.x11.display);
                }
            }
            else if (event->xclient.message_type == _glx.x11.XdndPosition)
            {
                // The drag operation has moved over the window
                const int xabs = (event->xclient.data.l[2] >> 16) & 0xffff;
                const int yabs = (event->xclient.data.l[2]) & 0xffff;
                Window dummy;
                int xpos, ypos;

                if (_glx.x11.xdnd.version > _GLX_XDND_VERSION)
                    return;

                XTranslateCoordinates(_glx.x11.display,
                                      _glx.x11.root,
                                      window->x11.handle,
                                      xabs, yabs,
                                      &xpos, &ypos,
                                      &dummy);

                _glxInputCursorPos(window, xpos, ypos);

                XEvent reply = { ClientMessage };
                reply.xclient.window = _glx.x11.xdnd.source;
                reply.xclient.message_type = _glx.x11.XdndStatus;
                reply.xclient.format = 32;
                reply.xclient.data.l[0] = window->x11.handle;
                reply.xclient.data.l[2] = 0; // Specify an empty rectangle
                reply.xclient.data.l[3] = 0;

                if (_glx.x11.xdnd.format)
                {
                    // Reply that we are ready to copy the dragged data
                    reply.xclient.data.l[1] = 1; // Accept with no rectangle
                    if (_glx.x11.xdnd.version >= 2)
                        reply.xclient.data.l[4] = _glx.x11.XdndActionCopy;
                }

                XSendEvent(_glx.x11.display, _glx.x11.xdnd.source,
                           False, NoEventMask, &reply);
                XFlush(_glx.x11.display);
            }

            return;
        }

        case SelectionNotify:
        {
            if (event->xselection.property == _glx.x11.XdndSelection)
            {
                // The converted data from the drag operation has arrived
                char* data;
                const unsigned long result =
                    _glxGetWindowPropertyX11(event->xselection.requestor,
                                              event->xselection.property,
                                              event->xselection.target,
                                              (unsigned char**) &data);

                if (result)
                {
                    int count;
                    char** paths = _glxParseUriList(data, &count);

                    _glxInputDrop(window, count, (const char**) paths);

                    for (int i = 0;  i < count;  i++)
                        _glx_free(paths[i]);
                    _glx_free(paths);
                }

                if (data)
                    XFree(data);

                if (_glx.x11.xdnd.version >= 2)
                {
                    XEvent reply = { ClientMessage };
                    reply.xclient.window = _glx.x11.xdnd.source;
                    reply.xclient.message_type = _glx.x11.XdndFinished;
                    reply.xclient.format = 32;
                    reply.xclient.data.l[0] = window->x11.handle;
                    reply.xclient.data.l[1] = result;
                    reply.xclient.data.l[2] = _glx.x11.XdndActionCopy;

                    XSendEvent(_glx.x11.display, _glx.x11.xdnd.source,
                               False, NoEventMask, &reply);
                    XFlush(_glx.x11.display);
                }
            }

            return;
        }

        case FocusIn:
        {
            if (event->xfocus.mode == NotifyGrab ||
                event->xfocus.mode == NotifyUngrab)
            {
                // Ignore focus events from popup indicator windows, window menu
                // key chords and window dragging
                return;
            }

            if (window->cursorMode == GLX_CURSOR_DISABLED)
                disableCursor(window);
            else if (window->cursorMode == GLX_CURSOR_CAPTURED)
                captureCursor(window);

            if (window->x11.ic)
                XSetICFocus(window->x11.ic);

            _glxInputWindowFocus(window, GLX_TRUE);
            return;
        }

        case FocusOut:
        {
            if (event->xfocus.mode == NotifyGrab ||
                event->xfocus.mode == NotifyUngrab)
            {
                // Ignore focus events from popup indicator windows, window menu
                // key chords and window dragging
                return;
            }

            if (window->cursorMode == GLX_CURSOR_DISABLED)
                enableCursor(window);
            else if (window->cursorMode == GLX_CURSOR_CAPTURED)
                releaseCursor();

            if (window->x11.ic)
                XUnsetICFocus(window->x11.ic);

            if (window->monitor && window->autoIconify)
                _glxIconifyWindowX11(window);

            _glxInputWindowFocus(window, GLX_FALSE);
            return;
        }

        case Expose:
        {
            _glxInputWindowDamage(window);
            return;
        }

        case PropertyNotify:
        {
            if (event->xproperty.state != PropertyNewValue)
                return;

            if (event->xproperty.atom == _glx.x11.WM_STATE)
            {
                const int state = getWindowState(window);
                if (state != IconicState && state != NormalState)
                    return;

                const GLXbool iconified = (state == IconicState);
                if (window->x11.iconified != iconified)
                {
                    if (window->monitor)
                    {
                        if (iconified)
                            releaseMonitor(window);
                        else
                            acquireMonitor(window);
                    }

                    window->x11.iconified = iconified;
                    _glxInputWindowIconify(window, iconified);
                }
            }
            else if (event->xproperty.atom == _glx.x11.NET_WM_STATE)
            {
                const GLXbool maximized = _glxWindowMaximizedX11(window);
                if (window->x11.maximized != maximized)
                {
                    window->x11.maximized = maximized;
                    _glxInputWindowMaximize(window, maximized);
                }
            }

            return;
        }

        case DestroyNotify:
            return;
    }
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

// Retrieve a single window property of the specified type
// Inspired by fghGetWindowProperty from freeglut
//
unsigned long _glxGetWindowPropertyX11(Window window,
                                        Atom property,
                                        Atom type,
                                        unsigned char** value)
{
    Atom actualType;
    int actualFormat;
    unsigned long itemCount, bytesAfter;

    XGetWindowProperty(_glx.x11.display,
                       window,
                       property,
                       0,
                       LONG_MAX,
                       False,
                       type,
                       &actualType,
                       &actualFormat,
                       &itemCount,
                       &bytesAfter,
                       value);

    return itemCount;
}

GLXbool _glxIsVisualTransparentX11(Visual* visual)
{
    if (!_glx.x11.xrender.available)
        return GLX_FALSE;

    XRenderPictFormat* pf = XRenderFindVisualFormat(_glx.x11.display, visual);
    return pf && pf->direct.alphaMask;
}

// Push contents of our selection to clipboard manager
//
void _glxPushSelectionToManagerX11(void)
{
    XConvertSelection(_glx.x11.display,
                      _glx.x11.CLIPBOARD_MANAGER,
                      _glx.x11.SAVE_TARGETS,
                      None,
                      _glx.x11.helperWindowHandle,
                      CurrentTime);

    for (;;)
    {
        XEvent event;

        while (XCheckIfEvent(_glx.x11.display, &event, isSelectionEvent, NULL))
        {
            switch (event.type)
            {
                case SelectionRequest:
                    handleSelectionRequest(&event);
                    break;

                case SelectionNotify:
                {
                    if (event.xselection.target == _glx.x11.SAVE_TARGETS)
                    {
                        // This means one of two things; either the selection
                        // was not owned, which means there is no clipboard
                        // manager, or the transfer to the clipboard manager has
                        // completed
                        // In either case, it means we are done here
                        return;
                    }

                    break;
                }
            }
        }

        waitForX11Event(NULL);
    }
}

void _glxCreateInputContextX11(_GLXwindow* window)
{
    XIMCallback callback;
    callback.callback = (XIMProc) inputContextDestroyCallback;
    callback.client_data = (XPointer) window;

    window->x11.ic = XCreateIC(_glx.x11.im,
                               XNInputStyle,
                               XIMPreeditNothing | XIMStatusNothing,
                               XNClientWindow,
                               window->x11.handle,
                               XNFocusWindow,
                               window->x11.handle,
                               XNDestroyCallback,
                               &callback,
                               NULL);

    if (window->x11.ic)
    {
        XWindowAttributes attribs;
        XGetWindowAttributes(_glx.x11.display, window->x11.handle, &attribs);

        unsigned long filter = 0;
        if (XGetICValues(window->x11.ic, XNFilterEvents, &filter, NULL) == NULL)
        {
            XSelectInput(_glx.x11.display,
                         window->x11.handle,
                         attribs.your_event_mask | filter);
        }
    }
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX platform API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxCreateWindowX11(_GLXwindow* window,
                              const _GLXwndconfig* wndconfig,
                              const _GLXctxconfig* ctxconfig,
                              const _GLXfbconfig* fbconfig)
{
    Visual* visual = NULL;
    int depth;

    if (ctxconfig->client != GLX_NO_API)
    {
        if (ctxconfig->source == GLX_NATIVE_CONTEXT_API)
        {
            if (!_glxInitGLX())
                return GLX_FALSE;
            if (!_glxChooseVisualGLX(wndconfig, ctxconfig, fbconfig, &visual, &depth))
                return GLX_FALSE;
        }
        else if (ctxconfig->source == GLX_EGL_CONTEXT_API)
        {
            if (!_glxInitEGL())
                return GLX_FALSE;
            if (!_glxChooseVisualEGL(wndconfig, ctxconfig, fbconfig, &visual, &depth))
                return GLX_FALSE;
        }
        else if (ctxconfig->source == GLX_OSMESA_CONTEXT_API)
        {
            if (!_glxInitOSMesa())
                return GLX_FALSE;
        }
    }

    if (!visual)
    {
        visual = DefaultVisual(_glx.x11.display, _glx.x11.screen);
        depth = DefaultDepth(_glx.x11.display, _glx.x11.screen);
    }

    if (!createNativeWindow(window, wndconfig, visual, depth))
        return GLX_FALSE;

    if (ctxconfig->client != GLX_NO_API)
    {
        if (ctxconfig->source == GLX_NATIVE_CONTEXT_API)
        {
            if (!_glxCreateContextGLX(window, ctxconfig, fbconfig))
                return GLX_FALSE;
        }
        else if (ctxconfig->source == GLX_EGL_CONTEXT_API)
        {
            if (!_glxCreateContextEGL(window, ctxconfig, fbconfig))
                return GLX_FALSE;
        }
        else if (ctxconfig->source == GLX_OSMESA_CONTEXT_API)
        {
            if (!_glxCreateContextOSMesa(window, ctxconfig, fbconfig))
                return GLX_FALSE;
        }

        if (!_glxRefreshContextAttribs(window, ctxconfig))
            return GLX_FALSE;
    }

    if (wndconfig->mousePassthrough)
        _glxSetWindowMousePassthroughX11(window, GLX_TRUE);

    if (window->monitor)
    {
        _glxShowWindowX11(window);
        updateWindowMode(window);
        acquireMonitor(window);

        if (wndconfig->centerCursor)
            _glxCenterCursorInContentArea(window);
    }
    else
    {
        if (wndconfig->visible)
        {
            _glxShowWindowX11(window);
            if (wndconfig->focused)
                _glxFocusWindowX11(window);
        }
    }

    XFlush(_glx.x11.display);
    return GLX_TRUE;
}

void _glxDestroyWindowX11(_GLXwindow* window)
{
    if (_glx.x11.disabledCursorWindow == window)
        enableCursor(window);

    if (window->monitor)
        releaseMonitor(window);

    if (window->x11.ic)
    {
        XDestroyIC(window->x11.ic);
        window->x11.ic = NULL;
    }

    if (window->context.destroy)
        window->context.destroy(window);

    if (window->x11.handle)
    {
        XDeleteContext(_glx.x11.display, window->x11.handle, _glx.x11.context);
        XUnmapWindow(_glx.x11.display, window->x11.handle);
        XDestroyWindow(_glx.x11.display, window->x11.handle);
        window->x11.handle = (Window) 0;
    }

    if (window->x11.colormap)
    {
        XFreeColormap(_glx.x11.display, window->x11.colormap);
        window->x11.colormap = (Colormap) 0;
    }

    XFlush(_glx.x11.display);
}

void _glxSetWindowTitleX11(_GLXwindow* window, const char* title)
{
    if (_glx.x11.xlib.utf8)
    {
        Xutf8SetWMProperties(_glx.x11.display,
                             window->x11.handle,
                             title, title,
                             NULL, 0,
                             NULL, NULL, NULL);
    }

    XChangeProperty(_glx.x11.display,  window->x11.handle,
                    _glx.x11.NET_WM_NAME, _glx.x11.UTF8_STRING, 8,
                    PropModeReplace,
                    (unsigned char*) title, strlen(title));

    XChangeProperty(_glx.x11.display,  window->x11.handle,
                    _glx.x11.NET_WM_ICON_NAME, _glx.x11.UTF8_STRING, 8,
                    PropModeReplace,
                    (unsigned char*) title, strlen(title));

    XFlush(_glx.x11.display);
}

void _glxSetWindowIconX11(_GLXwindow* window, int count, const GLXimage* images)
{
    if (count)
    {
        int longCount = 0;

        for (int i = 0;  i < count;  i++)
            longCount += 2 + images[i].width * images[i].height;

        unsigned long* icon = _glx_calloc(longCount, sizeof(unsigned long));
        unsigned long* target = icon;

        for (int i = 0;  i < count;  i++)
        {
            *target++ = images[i].width;
            *target++ = images[i].height;

            for (int j = 0;  j < images[i].width * images[i].height;  j++)
            {
                *target++ = (((unsigned long) images[i].pixels[j * 4 + 0]) << 16) |
                            (((unsigned long) images[i].pixels[j * 4 + 1]) <<  8) |
                            (((unsigned long) images[i].pixels[j * 4 + 2]) <<  0) |
                            (((unsigned long) images[i].pixels[j * 4 + 3]) << 24);
            }
        }

        // NOTE: XChangeProperty expects 32-bit values like the image data above to be
        //       placed in the 32 least significant bits of individual longs.  This is
        //       true even if long is 64-bit and a WM protocol calls for "packed" data.
        //       This is because of a historical mistake that then became part of the Xlib
        //       ABI.  Xlib will pack these values into a regular array of 32-bit values
        //       before sending it over the wire.
        XChangeProperty(_glx.x11.display, window->x11.handle,
                        _glx.x11.NET_WM_ICON,
                        XA_CARDINAL, 32,
                        PropModeReplace,
                        (unsigned char*) icon,
                        longCount);

        _glx_free(icon);
    }
    else
    {
        XDeleteProperty(_glx.x11.display, window->x11.handle,
                        _glx.x11.NET_WM_ICON);
    }

    XFlush(_glx.x11.display);
}

void _glxGetWindowPosX11(_GLXwindow* window, int* xpos, int* ypos)
{
    Window dummy;
    int x, y;

    XTranslateCoordinates(_glx.x11.display, window->x11.handle, _glx.x11.root,
                          0, 0, &x, &y, &dummy);

    if (xpos)
        *xpos = x;
    if (ypos)
        *ypos = y;
}

void _glxSetWindowPosX11(_GLXwindow* window, int xpos, int ypos)
{
    // HACK: Explicitly setting PPosition to any value causes some WMs, notably
    //       Compiz and Metacity, to honor the position of unmapped windows
    if (!_glxWindowVisibleX11(window))
    {
        long supplied;
        XSizeHints* hints = XAllocSizeHints();

        if (XGetWMNormalHints(_glx.x11.display, window->x11.handle, hints, &supplied))
        {
            hints->flags |= PPosition;
            hints->x = hints->y = 0;

            XSetWMNormalHints(_glx.x11.display, window->x11.handle, hints);
        }

        XFree(hints);
    }

    XMoveWindow(_glx.x11.display, window->x11.handle, xpos, ypos);
    XFlush(_glx.x11.display);
}

void _glxGetWindowSizeX11(_GLXwindow* window, int* width, int* height)
{
    XWindowAttributes attribs;
    XGetWindowAttributes(_glx.x11.display, window->x11.handle, &attribs);

    if (width)
        *width = attribs.width;
    if (height)
        *height = attribs.height;
}

void _glxSetWindowSizeX11(_GLXwindow* window, int width, int height)
{
    // The dimensions must be nonzero, or a BadValue error results
    width = _glx_max(1, width);
    height = _glx_max(1, height);

    if (window->monitor)
    {
        if (window->monitor->window == window)
            acquireMonitor(window);
    }
    else
    {
        if (!window->resizable)
            updateNormalHints(window, width, height);

        XResizeWindow(_glx.x11.display, window->x11.handle, width, height);
    }

    XFlush(_glx.x11.display);
}

void _glxSetWindowSizeLimitsX11(_GLXwindow* window,
                                 int minwidth, int minheight,
                                 int maxwidth, int maxheight)
{
    int width, height;
    _glxGetWindowSizeX11(window, &width, &height);
    updateNormalHints(window, width, height);
    XFlush(_glx.x11.display);
}

void _glxSetWindowAspectRatioX11(_GLXwindow* window, int numer, int denom)
{
    int width, height;
    _glxGetWindowSizeX11(window, &width, &height);
    updateNormalHints(window, width, height);
    XFlush(_glx.x11.display);
}

void _glxGetFramebufferSizeX11(_GLXwindow* window, int* width, int* height)
{
    _glxGetWindowSizeX11(window, width, height);
}

void _glxGetWindowFrameSizeX11(_GLXwindow* window,
                                int* left, int* top,
                                int* right, int* bottom)
{
    long* extents = NULL;

    if (window->monitor || !window->decorated)
        return;

    if (_glx.x11.NET_FRAME_EXTENTS == None)
        return;

    if (!_glxWindowVisibleX11(window) &&
        _glx.x11.NET_REQUEST_FRAME_EXTENTS)
    {
        XEvent event;
        double timeout = 0.5;

        // Ensure _NET_FRAME_EXTENTS is set, allowing glxGetWindowFrameSize to
        // function before the window is mapped
        sendEventToWM(window, _glx.x11.NET_REQUEST_FRAME_EXTENTS,
                      0, 0, 0, 0, 0);

        // HACK: Use a timeout because earlier versions of some window managers
        //       (at least Unity, Fluxbox and Xfwm) failed to send the reply
        //       They have been fixed but broken versions are still in the wild
        //       If you are affected by this and your window manager is NOT
        //       listed above, PLEASE report it to their and our issue trackers
        while (!XCheckIfEvent(_glx.x11.display,
                              &event,
                              isFrameExtentsEvent,
                              (XPointer) window))
        {
            if (!waitForX11Event(&timeout))
            {
                _glxInputError(GLX_PLATFORM_ERROR,
                                "X11: The window manager has a broken _NET_REQUEST_FRAME_EXTENTS implementation; please report this issue");
                return;
            }
        }
    }

    if (_glxGetWindowPropertyX11(window->x11.handle,
                                  _glx.x11.NET_FRAME_EXTENTS,
                                  XA_CARDINAL,
                                  (unsigned char**) &extents) == 4)
    {
        if (left)
            *left = extents[0];
        if (top)
            *top = extents[2];
        if (right)
            *right = extents[1];
        if (bottom)
            *bottom = extents[3];
    }

    if (extents)
        XFree(extents);
}

void _glxGetWindowContentScaleX11(_GLXwindow* window, float* xscale, float* yscale)
{
    if (xscale)
        *xscale = _glx.x11.contentScaleX;
    if (yscale)
        *yscale = _glx.x11.contentScaleY;
}

void _glxIconifyWindowX11(_GLXwindow* window)
{
    if (window->x11.overrideRedirect)
    {
        // Override-redirect windows cannot be iconified or restored, as those
        // tasks are performed by the window manager
        _glxInputError(GLX_PLATFORM_ERROR,
                        "X11: Iconification of full screen windows requires a WM that supports EWMH full screen");
        return;
    }

    XIconifyWindow(_glx.x11.display, window->x11.handle, _glx.x11.screen);
    XFlush(_glx.x11.display);
}

void _glxRestoreWindowX11(_GLXwindow* window)
{
    if (window->x11.overrideRedirect)
    {
        // Override-redirect windows cannot be iconified or restored, as those
        // tasks are performed by the window manager
        _glxInputError(GLX_PLATFORM_ERROR,
                        "X11: Iconification of full screen windows requires a WM that supports EWMH full screen");
        return;
    }

    if (_glxWindowIconifiedX11(window))
    {
        XMapWindow(_glx.x11.display, window->x11.handle);
        waitForVisibilityNotify(window);
    }
    else if (_glxWindowVisibleX11(window))
    {
        if (_glx.x11.NET_WM_STATE &&
            _glx.x11.NET_WM_STATE_MAXIMIZED_VERT &&
            _glx.x11.NET_WM_STATE_MAXIMIZED_HORZ)
        {
            sendEventToWM(window,
                          _glx.x11.NET_WM_STATE,
                          _NET_WM_STATE_REMOVE,
                          _glx.x11.NET_WM_STATE_MAXIMIZED_VERT,
                          _glx.x11.NET_WM_STATE_MAXIMIZED_HORZ,
                          1, 0);
        }
    }

    XFlush(_glx.x11.display);
}

void _glxMaximizeWindowX11(_GLXwindow* window)
{
    if (!_glx.x11.NET_WM_STATE ||
        !_glx.x11.NET_WM_STATE_MAXIMIZED_VERT ||
        !_glx.x11.NET_WM_STATE_MAXIMIZED_HORZ)
    {
        return;
    }

    if (_glxWindowVisibleX11(window))
    {
        sendEventToWM(window,
                    _glx.x11.NET_WM_STATE,
                    _NET_WM_STATE_ADD,
                    _glx.x11.NET_WM_STATE_MAXIMIZED_VERT,
                    _glx.x11.NET_WM_STATE_MAXIMIZED_HORZ,
                    1, 0);
    }
    else
    {
        Atom* states = NULL;
        unsigned long count =
            _glxGetWindowPropertyX11(window->x11.handle,
                                      _glx.x11.NET_WM_STATE,
                                      XA_ATOM,
                                      (unsigned char**) &states);

        // NOTE: We don't check for failure as this property may not exist yet
        //       and that's fine (and we'll create it implicitly with append)

        Atom missing[2] =
        {
            _glx.x11.NET_WM_STATE_MAXIMIZED_VERT,
            _glx.x11.NET_WM_STATE_MAXIMIZED_HORZ
        };
        unsigned long missingCount = 2;

        for (unsigned long i = 0;  i < count;  i++)
        {
            for (unsigned long j = 0;  j < missingCount;  j++)
            {
                if (states[i] == missing[j])
                {
                    missing[j] = missing[missingCount - 1];
                    missingCount--;
                }
            }
        }

        if (states)
            XFree(states);

        if (!missingCount)
            return;

        XChangeProperty(_glx.x11.display, window->x11.handle,
                        _glx.x11.NET_WM_STATE, XA_ATOM, 32,
                        PropModeAppend,
                        (unsigned char*) missing,
                        missingCount);
    }

    XFlush(_glx.x11.display);
}

void _glxShowWindowX11(_GLXwindow* window)
{
    if (_glxWindowVisibleX11(window))
        return;

    if (window->floating && _glx.x11.NET_WM_STATE && _glx.x11.NET_WM_STATE_ABOVE)
    {
        Atom* states = NULL;
        const unsigned long count =
            _glxGetWindowPropertyX11(window->x11.handle,
                                      _glx.x11.NET_WM_STATE,
                                      XA_ATOM, (unsigned char**) &states);

        // NOTE: We don't check for failure as this property may not exist yet
        //       and that's fine (and we'll create it implicitly with append)

        unsigned long i;

        for (i = 0;  i < count;  i++)
        {
            if (states[i] == _glx.x11.NET_WM_STATE_ABOVE)
                break;
        }

        if (i == count)
        {
            XChangeProperty(_glx.x11.display, window->x11.handle,
                            _glx.x11.NET_WM_STATE, XA_ATOM, 32,
                            PropModeAppend,
                            (unsigned char*) &_glx.x11.NET_WM_STATE_ABOVE,
                            1);
        }

        if (states)
            XFree(states);
    }

    XMapWindow(_glx.x11.display, window->x11.handle);
    waitForVisibilityNotify(window);
}

void _glxHideWindowX11(_GLXwindow* window)
{
    XUnmapWindow(_glx.x11.display, window->x11.handle);
    XFlush(_glx.x11.display);
}

void _glxRequestWindowAttentionX11(_GLXwindow* window)
{
    if (!_glx.x11.NET_WM_STATE || !_glx.x11.NET_WM_STATE_DEMANDS_ATTENTION)
        return;

    sendEventToWM(window,
                  _glx.x11.NET_WM_STATE,
                  _NET_WM_STATE_ADD,
                  _glx.x11.NET_WM_STATE_DEMANDS_ATTENTION,
                  0, 1, 0);
}

void _glxFocusWindowX11(_GLXwindow* window)
{
    if (_glx.x11.NET_ACTIVE_WINDOW)
        sendEventToWM(window, _glx.x11.NET_ACTIVE_WINDOW, 1, 0, 0, 0, 0);
    else if (_glxWindowVisibleX11(window))
    {
        XRaiseWindow(_glx.x11.display, window->x11.handle);
        XSetInputFocus(_glx.x11.display, window->x11.handle,
                       RevertToParent, CurrentTime);
    }

    XFlush(_glx.x11.display);
}

void _glxSetWindowMonitorX11(_GLXwindow* window,
                              _GLXmonitor* monitor,
                              int xpos, int ypos,
                              int width, int height,
                              int refreshRate)
{
    if (window->monitor == monitor)
    {
        if (monitor)
        {
            if (monitor->window == window)
                acquireMonitor(window);
        }
        else
        {
            if (!window->resizable)
                updateNormalHints(window, width, height);

            XMoveResizeWindow(_glx.x11.display, window->x11.handle,
                              xpos, ypos, width, height);
        }

        XFlush(_glx.x11.display);
        return;
    }

    if (window->monitor)
    {
        _glxSetWindowDecoratedX11(window, window->decorated);
        _glxSetWindowFloatingX11(window, window->floating);
        releaseMonitor(window);
    }

    _glxInputWindowMonitor(window, monitor);
    updateNormalHints(window, width, height);

    if (window->monitor)
    {
        if (!_glxWindowVisibleX11(window))
        {
            XMapRaised(_glx.x11.display, window->x11.handle);
            waitForVisibilityNotify(window);
        }

        updateWindowMode(window);
        acquireMonitor(window);
    }
    else
    {
        updateWindowMode(window);
        XMoveResizeWindow(_glx.x11.display, window->x11.handle,
                          xpos, ypos, width, height);
    }

    XFlush(_glx.x11.display);
}

GLXbool _glxWindowFocusedX11(_GLXwindow* window)
{
    Window focused;
    int state;

    XGetInputFocus(_glx.x11.display, &focused, &state);
    return window->x11.handle == focused;
}

GLXbool _glxWindowIconifiedX11(_GLXwindow* window)
{
    return getWindowState(window) == IconicState;
}

GLXbool _glxWindowVisibleX11(_GLXwindow* window)
{
    XWindowAttributes wa;
    XGetWindowAttributes(_glx.x11.display, window->x11.handle, &wa);
    return wa.map_state == IsViewable;
}

GLXbool _glxWindowMaximizedX11(_GLXwindow* window)
{
    Atom* states;
    GLXbool maximized = GLX_FALSE;

    if (!_glx.x11.NET_WM_STATE ||
        !_glx.x11.NET_WM_STATE_MAXIMIZED_VERT ||
        !_glx.x11.NET_WM_STATE_MAXIMIZED_HORZ)
    {
        return maximized;
    }

    const unsigned long count =
        _glxGetWindowPropertyX11(window->x11.handle,
                                  _glx.x11.NET_WM_STATE,
                                  XA_ATOM,
                                  (unsigned char**) &states);

    for (unsigned long i = 0;  i < count;  i++)
    {
        if (states[i] == _glx.x11.NET_WM_STATE_MAXIMIZED_VERT ||
            states[i] == _glx.x11.NET_WM_STATE_MAXIMIZED_HORZ)
        {
            maximized = GLX_TRUE;
            break;
        }
    }

    if (states)
        XFree(states);

    return maximized;
}

GLXbool _glxWindowHoveredX11(_GLXwindow* window)
{
    Window w = _glx.x11.root;
    while (w)
    {
        Window root;
        int rootX, rootY, childX, childY;
        unsigned int mask;

        _glxGrabErrorHandlerX11();

        const Bool result = XQueryPointer(_glx.x11.display, w,
                                          &root, &w, &rootX, &rootY,
                                          &childX, &childY, &mask);

        _glxReleaseErrorHandlerX11();

        if (_glx.x11.errorCode == BadWindow)
            w = _glx.x11.root;
        else if (!result)
            return GLX_FALSE;
        else if (w == window->x11.handle)
            return GLX_TRUE;
    }

    return GLX_FALSE;
}

GLXbool _glxFramebufferTransparentX11(_GLXwindow* window)
{
    if (!window->x11.transparent)
        return GLX_FALSE;

    return XGetSelectionOwner(_glx.x11.display, _glx.x11.NET_WM_CM_Sx) != None;
}

void _glxSetWindowResizableX11(_GLXwindow* window, GLXbool enabled)
{
    int width, height;
    _glxGetWindowSizeX11(window, &width, &height);
    updateNormalHints(window, width, height);
}

void _glxSetWindowDecoratedX11(_GLXwindow* window, GLXbool enabled)
{
    struct
    {
        unsigned long flags;
        unsigned long functions;
        unsigned long decorations;
        long input_mode;
        unsigned long status;
    } hints = {0};

    hints.flags = MWM_HINTS_DECORATIONS;
    hints.decorations = enabled ? MWM_DECOR_ALL : 0;

    XChangeProperty(_glx.x11.display, window->x11.handle,
                    _glx.x11.MOTIF_WM_HINTS,
                    _glx.x11.MOTIF_WM_HINTS, 32,
                    PropModeReplace,
                    (unsigned char*) &hints,
                    sizeof(hints) / sizeof(long));
}

void _glxSetWindowFloatingX11(_GLXwindow* window, GLXbool enabled)
{
    if (!_glx.x11.NET_WM_STATE || !_glx.x11.NET_WM_STATE_ABOVE)
        return;

    if (_glxWindowVisibleX11(window))
    {
        const long action = enabled ? _NET_WM_STATE_ADD : _NET_WM_STATE_REMOVE;
        sendEventToWM(window,
                      _glx.x11.NET_WM_STATE,
                      action,
                      _glx.x11.NET_WM_STATE_ABOVE,
                      0, 1, 0);
    }
    else
    {
        // NOTE: _NET_WM_STATE_ABOVE is added when the window is shown
        if (enabled)
            return;

        Atom* states = NULL;
        const unsigned long count =
            _glxGetWindowPropertyX11(window->x11.handle,
                                      _glx.x11.NET_WM_STATE,
                                      XA_ATOM,
                                      (unsigned char**) &states);

        // NOTE: We don't check for failure as this property may not exist yet
        //       and that's fine (and we'll create it implicitly with append)

        unsigned long i;

        for (i = 0;  i < count;  i++)
        {
            if (states[i] == _glx.x11.NET_WM_STATE_ABOVE)
                break;
        }

        if (i < count)
        {
            states[i] = states[count - 1];
            XChangeProperty(_glx.x11.display, window->x11.handle,
                            _glx.x11.NET_WM_STATE, XA_ATOM, 32,
                            PropModeReplace, (unsigned char*) states, count - 1);
        }

        if (states)
            XFree(states);
    }

    XFlush(_glx.x11.display);
}

void _glxSetWindowMousePassthroughX11(_GLXwindow* window, GLXbool enabled)
{
    if (!_glx.x11.xshape.available)
        return;

    if (enabled)
    {
        Region region = XCreateRegion();
        XShapeCombineRegion(_glx.x11.display, window->x11.handle,
                            ShapeInput, 0, 0, region, ShapeSet);
        XDestroyRegion(region);
    }
    else
    {
        XShapeCombineMask(_glx.x11.display, window->x11.handle,
                          ShapeInput, 0, 0, None, ShapeSet);
    }
}

float _glxGetWindowOpacityX11(_GLXwindow* window)
{
    float opacity = 1.f;

    if (XGetSelectionOwner(_glx.x11.display, _glx.x11.NET_WM_CM_Sx))
    {
        CARD32* value = NULL;

        if (_glxGetWindowPropertyX11(window->x11.handle,
                                      _glx.x11.NET_WM_WINDOW_OPACITY,
                                      XA_CARDINAL,
                                      (unsigned char**) &value))
        {
            opacity = (float) (*value / (double) 0xffffffffu);
        }

        if (value)
            XFree(value);
    }

    return opacity;
}

void _glxSetWindowOpacityX11(_GLXwindow* window, float opacity)
{
    const CARD32 value = (CARD32) (0xffffffffu * (double) opacity);
    XChangeProperty(_glx.x11.display, window->x11.handle,
                    _glx.x11.NET_WM_WINDOW_OPACITY, XA_CARDINAL, 32,
                    PropModeReplace, (unsigned char*) &value, 1);
}

void _glxSetRawMouseMotionX11(_GLXwindow *window, GLXbool enabled)
{
    if (!_glx.x11.xi.available)
        return;

    if (_glx.x11.disabledCursorWindow != window)
        return;

    if (enabled)
        enableRawMouseMotion(window);
    else
        disableRawMouseMotion(window);
}

GLXbool _glxRawMouseMotionSupportedX11(void)
{
    return _glx.x11.xi.available;
}

void _glxPollEventsX11(void)
{
    drainEmptyEvents();

#if defined(GLX_BUILD_LINUX_JOYSTICK)
    if (_glx.joysticksInitialized)
        _glxDetectJoystickConnectionLinux();
#endif
    XPending(_glx.x11.display);

    while (QLength(_glx.x11.display))
    {
        XEvent event;
        XNextEvent(_glx.x11.display, &event);
        processEvent(&event);
    }

    _GLXwindow* window = _glx.x11.disabledCursorWindow;
    if (window)
    {
        int width, height;
        _glxGetWindowSizeX11(window, &width, &height);

        // NOTE: Re-center the cursor only if it has moved since the last call,
        //       to avoid breaking glxWaitEvents with MotionNotify
        if (window->x11.lastCursorPosX != width / 2 ||
            window->x11.lastCursorPosY != height / 2)
        {
            _glxSetCursorPosX11(window, width / 2, height / 2);
        }
    }

    XFlush(_glx.x11.display);
}

void _glxWaitEventsX11(void)
{
    waitForAnyEvent(NULL);
    _glxPollEventsX11();
}

void _glxWaitEventsTimeoutX11(double timeout)
{
    waitForAnyEvent(&timeout);
    _glxPollEventsX11();
}

void _glxPostEmptyEventX11(void)
{
    writeEmptyEvent();
}

void _glxGetCursorPosX11(_GLXwindow* window, double* xpos, double* ypos)
{
    Window root, child;
    int rootX, rootY, childX, childY;
    unsigned int mask;

    XQueryPointer(_glx.x11.display, window->x11.handle,
                  &root, &child,
                  &rootX, &rootY, &childX, &childY,
                  &mask);

    if (xpos)
        *xpos = childX;
    if (ypos)
        *ypos = childY;
}

void _glxSetCursorPosX11(_GLXwindow* window, double x, double y)
{
    // Store the new position so it can be recognized later
    window->x11.warpCursorPosX = (int) x;
    window->x11.warpCursorPosY = (int) y;

    XWarpPointer(_glx.x11.display, None, window->x11.handle,
                 0,0,0,0, (int) x, (int) y);
    XFlush(_glx.x11.display);
}

void _glxSetCursorModeX11(_GLXwindow* window, int mode)
{
    if (_glxWindowFocusedX11(window))
    {
        if (mode == GLX_CURSOR_DISABLED)
        {
            _glxGetCursorPosX11(window,
                                 &_glx.x11.restoreCursorPosX,
                                 &_glx.x11.restoreCursorPosY);
            _glxCenterCursorInContentArea(window);
            if (window->rawMouseMotion)
                enableRawMouseMotion(window);
        }
        else if (_glx.x11.disabledCursorWindow == window)
        {
            if (window->rawMouseMotion)
                disableRawMouseMotion(window);
        }

        if (mode == GLX_CURSOR_DISABLED || mode == GLX_CURSOR_CAPTURED)
            captureCursor(window);
        else
            releaseCursor();

        if (mode == GLX_CURSOR_DISABLED)
            _glx.x11.disabledCursorWindow = window;
        else if (_glx.x11.disabledCursorWindow == window)
        {
            _glx.x11.disabledCursorWindow = NULL;
            _glxSetCursorPosX11(window,
                                 _glx.x11.restoreCursorPosX,
                                 _glx.x11.restoreCursorPosY);
        }
    }

    updateCursorImage(window);
    XFlush(_glx.x11.display);
}

const char* _glxGetScancodeNameX11(int scancode)
{
    if (!_glx.x11.xkb.available)
        return NULL;

    if (scancode < 0 || scancode > 0xff)
    {
        _glxInputError(GLX_INVALID_VALUE, "Invalid scancode %i", scancode);
        return NULL;
    }

    const int key = _glx.x11.keycodes[scancode];
    if (key == GLX_KEY_UNKNOWN)
        return NULL;

    const KeySym keysym = XkbKeycodeToKeysym(_glx.x11.display,
                                             scancode, _glx.x11.xkb.group, 0);
    if (keysym == NoSymbol)
        return NULL;

    const uint32_t codepoint = _glxKeySym2UnicodeX11(keysym);
    if (codepoint == GLX_INVALID_CODEPOINT)
        return NULL;

    const size_t count = _glxEncodeUTF8(_glx.x11.keynames[key], codepoint);
    if (count == 0)
        return NULL;

    _glx.x11.keynames[key][count] = '\0';
    return _glx.x11.keynames[key];
}

int _glxGetKeyScancodeX11(int key)
{
    return _glx.x11.scancodes[key];
}

GLXbool _glxCreateCursorX11(_GLXcursor* cursor,
                              const GLXimage* image,
                              int xhot, int yhot)
{
    cursor->x11.handle = _glxCreateNativeCursorX11(image, xhot, yhot);
    if (!cursor->x11.handle)
        return GLX_FALSE;

    return GLX_TRUE;
}

GLXbool _glxCreateStandardCursorX11(_GLXcursor* cursor, int shape)
{
    if (_glx.x11.xcursor.handle)
    {
        char* theme = XcursorGetTheme(_glx.x11.display);
        if (theme)
        {
            const int size = XcursorGetDefaultSize(_glx.x11.display);
            const char* name = NULL;

            switch (shape)
            {
                case GLX_ARROW_CURSOR:
                    name = "default";
                    break;
                case GLX_IBEAM_CURSOR:
                    name = "text";
                    break;
                case GLX_CROSSHAIR_CURSOR:
                    name = "crosshair";
                    break;
                case GLX_POINTING_HAND_CURSOR:
                    name = "pointer";
                    break;
                case GLX_RESIZE_EW_CURSOR:
                    name = "ew-resize";
                    break;
                case GLX_RESIZE_NS_CURSOR:
                    name = "ns-resize";
                    break;
                case GLX_RESIZE_NWSE_CURSOR:
                    name = "nwse-resize";
                    break;
                case GLX_RESIZE_NESW_CURSOR:
                    name = "nesw-resize";
                    break;
                case GLX_RESIZE_ALL_CURSOR:
                    name = "all-scroll";
                    break;
                case GLX_NOT_ALLOWED_CURSOR:
                    name = "not-allowed";
                    break;
            }

            XcursorImage* image = XcursorLibraryLoadImage(name, theme, size);
            if (image)
            {
                cursor->x11.handle = XcursorImageLoadCursor(_glx.x11.display, image);
                XcursorImageDestroy(image);
            }
        }
    }

    if (!cursor->x11.handle)
    {
        unsigned int native = 0;

        switch (shape)
        {
            case GLX_ARROW_CURSOR:
                native = XC_left_ptr;
                break;
            case GLX_IBEAM_CURSOR:
                native = XC_xterm;
                break;
            case GLX_CROSSHAIR_CURSOR:
                native = XC_crosshair;
                break;
            case GLX_POINTING_HAND_CURSOR:
                native = XC_hand2;
                break;
            case GLX_RESIZE_EW_CURSOR:
                native = XC_sb_h_double_arrow;
                break;
            case GLX_RESIZE_NS_CURSOR:
                native = XC_sb_v_double_arrow;
                break;
            case GLX_RESIZE_ALL_CURSOR:
                native = XC_fleur;
                break;
            default:
                _glxInputError(GLX_CURSOR_UNAVAILABLE,
                                "X11: Standard cursor shape unavailable");
                return GLX_FALSE;
        }

        cursor->x11.handle = XCreateFontCursor(_glx.x11.display, native);
        if (!cursor->x11.handle)
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "X11: Failed to create standard cursor");
            return GLX_FALSE;
        }
    }

    return GLX_TRUE;
}

void _glxDestroyCursorX11(_GLXcursor* cursor)
{
    if (cursor->x11.handle)
        XFreeCursor(_glx.x11.display, cursor->x11.handle);
}

void _glxSetCursorX11(_GLXwindow* window, _GLXcursor* cursor)
{
    if (window->cursorMode == GLX_CURSOR_NORMAL ||
        window->cursorMode == GLX_CURSOR_CAPTURED)
    {
        updateCursorImage(window);
        XFlush(_glx.x11.display);
    }
}

void _glxSetClipboardStringX11(const char* string)
{
    char* copy = _glx_strdup(string);
    _glx_free(_glx.x11.clipboardString);
    _glx.x11.clipboardString = copy;

    XSetSelectionOwner(_glx.x11.display,
                       _glx.x11.CLIPBOARD,
                       _glx.x11.helperWindowHandle,
                       CurrentTime);

    if (XGetSelectionOwner(_glx.x11.display, _glx.x11.CLIPBOARD) !=
        _glx.x11.helperWindowHandle)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "X11: Failed to become owner of clipboard selection");
    }
}

const char* _glxGetClipboardStringX11(void)
{
    return getSelectionString(_glx.x11.CLIPBOARD);
}

EGLenum _glxGetEGLPlatformX11(EGLint** attribs)
{
    if (_glx.egl.ANGLE_platform_angle)
    {
        int type = 0;

        if (_glx.egl.ANGLE_platform_angle_opengl)
        {
            if (_glx.hints.init.angleType == GLX_ANGLE_PLATFORM_TYPE_OPENGL)
                type = EGL_PLATFORM_ANGLE_TYPE_OPENGL_ANGLE;
        }

        if (_glx.egl.ANGLE_platform_angle_vulkan)
        {
            if (_glx.hints.init.angleType == GLX_ANGLE_PLATFORM_TYPE_VULKAN)
                type = EGL_PLATFORM_ANGLE_TYPE_VULKAN_ANGLE;
        }

        if (type)
        {
            *attribs = _glx_calloc(5, sizeof(EGLint));
            (*attribs)[0] = EGL_PLATFORM_ANGLE_TYPE_ANGLE;
            (*attribs)[1] = type;
            (*attribs)[2] = EGL_PLATFORM_ANGLE_NATIVE_PLATFORM_TYPE_ANGLE;
            (*attribs)[3] = EGL_PLATFORM_X11_EXT;
            (*attribs)[4] = EGL_NONE;
            return EGL_PLATFORM_ANGLE_ANGLE;
        }
    }

    if (_glx.egl.EXT_platform_base && _glx.egl.EXT_platform_x11)
        return EGL_PLATFORM_X11_EXT;

    return 0;
}

EGLNativeDisplayType _glxGetEGLNativeDisplayX11(void)
{
    return _glx.x11.display;
}

EGLNativeWindowType _glxGetEGLNativeWindowX11(_GLXwindow* window)
{
    if (_glx.egl.platform)
        return &window->x11.handle;
    else
        return (EGLNativeWindowType) window->x11.handle;
}

void _glxGetRequiredInstanceExtensionsX11(char** extensions)
{
    if (!_glx.vk.KHR_surface)
        return;

    if (!_glx.vk.KHR_xcb_surface || !_glx.x11.x11xcb.handle)
    {
        if (!_glx.vk.KHR_xlib_surface)
            return;
    }

    extensions[0] = "VK_KHR_surface";

    // NOTE: VK_KHR_xcb_surface is preferred due to some early ICDs exposing but
    //       not correctly implementing VK_KHR_xlib_surface
    if (_glx.vk.KHR_xcb_surface && _glx.x11.x11xcb.handle)
        extensions[1] = "VK_KHR_xcb_surface";
    else
        extensions[1] = "VK_KHR_xlib_surface";
}

GLXbool _glxGetPhysicalDevicePresentationSupportX11(VkInstance instance,
                                                      VkPhysicalDevice device,
                                                      uint32_t queuefamily)
{
    VisualID visualID = XVisualIDFromVisual(DefaultVisual(_glx.x11.display,
                                                          _glx.x11.screen));

    if (_glx.vk.KHR_xcb_surface && _glx.x11.x11xcb.handle)
    {
        PFN_vkGetPhysicalDeviceXcbPresentationSupportKHR
            vkGetPhysicalDeviceXcbPresentationSupportKHR =
            (PFN_vkGetPhysicalDeviceXcbPresentationSupportKHR)
            vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceXcbPresentationSupportKHR");
        if (!vkGetPhysicalDeviceXcbPresentationSupportKHR)
        {
            _glxInputError(GLX_API_UNAVAILABLE,
                            "X11: Vulkan instance missing VK_KHR_xcb_surface extension");
            return GLX_FALSE;
        }

        xcb_connection_t* connection = XGetXCBConnection(_glx.x11.display);
        if (!connection)
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "X11: Failed to retrieve XCB connection");
            return GLX_FALSE;
        }

        return vkGetPhysicalDeviceXcbPresentationSupportKHR(device,
                                                            queuefamily,
                                                            connection,
                                                            visualID);
    }
    else
    {
        PFN_vkGetPhysicalDeviceXlibPresentationSupportKHR
            vkGetPhysicalDeviceXlibPresentationSupportKHR =
            (PFN_vkGetPhysicalDeviceXlibPresentationSupportKHR)
            vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceXlibPresentationSupportKHR");
        if (!vkGetPhysicalDeviceXlibPresentationSupportKHR)
        {
            _glxInputError(GLX_API_UNAVAILABLE,
                            "X11: Vulkan instance missing VK_KHR_xlib_surface extension");
            return GLX_FALSE;
        }

        return vkGetPhysicalDeviceXlibPresentationSupportKHR(device,
                                                             queuefamily,
                                                             _glx.x11.display,
                                                             visualID);
    }
}

VkResult _glxCreateWindowSurfaceX11(VkInstance instance,
                                     _GLXwindow* window,
                                     const VkAllocationCallbacks* allocator,
                                     VkSurfaceKHR* surface)
{
    if (_glx.vk.KHR_xcb_surface && _glx.x11.x11xcb.handle)
    {
        VkResult err;
        VkXcbSurfaceCreateInfoKHR sci;
        PFN_vkCreateXcbSurfaceKHR vkCreateXcbSurfaceKHR;

        xcb_connection_t* connection = XGetXCBConnection(_glx.x11.display);
        if (!connection)
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "X11: Failed to retrieve XCB connection");
            return VK_ERROR_EXTENSION_NOT_PRESENT;
        }

        vkCreateXcbSurfaceKHR = (PFN_vkCreateXcbSurfaceKHR)
            vkGetInstanceProcAddr(instance, "vkCreateXcbSurfaceKHR");
        if (!vkCreateXcbSurfaceKHR)
        {
            _glxInputError(GLX_API_UNAVAILABLE,
                            "X11: Vulkan instance missing VK_KHR_xcb_surface extension");
            return VK_ERROR_EXTENSION_NOT_PRESENT;
        }

        memset(&sci, 0, sizeof(sci));
        sci.sType = VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR;
        sci.connection = connection;
        sci.window = window->x11.handle;

        err = vkCreateXcbSurfaceKHR(instance, &sci, allocator, surface);
        if (err)
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "X11: Failed to create Vulkan XCB surface: %s",
                            _glxGetVulkanResultString(err));
        }

        return err;
    }
    else
    {
        VkResult err;
        VkXlibSurfaceCreateInfoKHR sci;
        PFN_vkCreateXlibSurfaceKHR vkCreateXlibSurfaceKHR;

        vkCreateXlibSurfaceKHR = (PFN_vkCreateXlibSurfaceKHR)
            vkGetInstanceProcAddr(instance, "vkCreateXlibSurfaceKHR");
        if (!vkCreateXlibSurfaceKHR)
        {
            _glxInputError(GLX_API_UNAVAILABLE,
                            "X11: Vulkan instance missing VK_KHR_xlib_surface extension");
            return VK_ERROR_EXTENSION_NOT_PRESENT;
        }

        memset(&sci, 0, sizeof(sci));
        sci.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
        sci.dpy = _glx.x11.display;
        sci.window = window->x11.handle;

        err = vkCreateXlibSurfaceKHR(instance, &sci, allocator, surface);
        if (err)
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "X11: Failed to create Vulkan X11 surface: %s",
                            _glxGetVulkanResultString(err));
        }

        return err;
    }
}


//////////////////////////////////////////////////////////////////////////
//////                        GLX native API                       //////
//////////////////////////////////////////////////////////////////////////

GLXAPI Display* glxGetX11Display(void)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (_glx.platform.platformID != GLX_PLATFORM_X11)
    {
        _glxInputError(GLX_PLATFORM_UNAVAILABLE, "X11: Platform not initialized");
        return NULL;
    }

    return _glx.x11.display;
}

GLXAPI Window glxGetX11Window(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(None);

    if (_glx.platform.platformID != GLX_PLATFORM_X11)
    {
        _glxInputError(GLX_PLATFORM_UNAVAILABLE, "X11: Platform not initialized");
        return None;
    }

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    return window->x11.handle;
}

GLXAPI void glxSetX11SelectionString(const char* string)
{
    _GLX_REQUIRE_INIT();

    if (_glx.platform.platformID != GLX_PLATFORM_X11)
    {
        _glxInputError(GLX_PLATFORM_UNAVAILABLE, "X11: Platform not initialized");
        return;
    }

    assert(string != NULL);

    _glx_free(_glx.x11.primarySelectionString);
    _glx.x11.primarySelectionString = _glx_strdup(string);

    XSetSelectionOwner(_glx.x11.display,
                       _glx.x11.PRIMARY,
                       _glx.x11.helperWindowHandle,
                       CurrentTime);

    if (XGetSelectionOwner(_glx.x11.display, _glx.x11.PRIMARY) !=
        _glx.x11.helperWindowHandle)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "X11: Failed to become owner of primary selection");
    }
}

GLXAPI const char* glxGetX11SelectionString(void)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (_glx.platform.platformID != GLX_PLATFORM_X11)
    {
        _glxInputError(GLX_PLATFORM_UNAVAILABLE, "X11: Platform not initialized");
        return NULL;
    }

    return getSelectionString(_glx.x11.PRIMARY);
}

#endif // _GLX_X11

