//========================================================================
// GLX 3.6 - www.glx.org
//------------------------------------------------------------------------
// Copyright (c) 2002-2006 Marcus Geelnard
// Copyright (c) 2006-2019 Camilla Löwy <elmindreda@glx.org>
// Copyright (c) 2012 Torsten Walluhn <tw@mad-cad.net>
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

#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <float.h>
#include <math.h>

//////////////////////////////////////////////////////////////////////////
//////                         GLX event API                       //////
//////////////////////////////////////////////////////////////////////////

// Notifies shared code that a window has lost or received input focus
//
void _glxInputWindowFocus(_GLXwindow* window, GLXbool focused)
{
    assert(window != NULL);
    assert(focused == GLX_TRUE || focused == GLX_FALSE);

    if (window->callbacks.focus)
        window->callbacks.focus((GLXwindow*) window, focused);

    if (!focused)
    {
        int key, button;

        for (key = 0;  key <= GLX_KEY_LAST;  key++)
        {
            if (window->keys[key] == GLX_PRESS)
            {
                const int scancode = _glx.platform.getKeyScancode(key);
                _glxInputKey(window, key, scancode, GLX_RELEASE, 0);
            }
        }

        for (button = 0;  button <= GLX_MOUSE_BUTTON_LAST;  button++)
        {
            if (window->mouseButtons[button] == GLX_PRESS)
                _glxInputMouseClick(window, button, GLX_RELEASE, 0);
        }
    }
}

// Notifies shared code that a window has moved
// The position is specified in content area relative screen coordinates
//
void _glxInputWindowPos(_GLXwindow* window, int x, int y)
{
    assert(window != NULL);

    if (window->callbacks.pos)
        window->callbacks.pos((GLXwindow*) window, x, y);
}

// Notifies shared code that a window has been resized
// The size is specified in screen coordinates
//
void _glxInputWindowSize(_GLXwindow* window, int width, int height)
{
    assert(window != NULL);
    assert(width >= 0);
    assert(height >= 0);

    if (window->callbacks.size)
        window->callbacks.size((GLXwindow*) window, width, height);
}

// Notifies shared code that a window has been iconified or restored
//
void _glxInputWindowIconify(_GLXwindow* window, GLXbool iconified)
{
    assert(window != NULL);
    assert(iconified == GLX_TRUE || iconified == GLX_FALSE);

    if (window->callbacks.iconify)
        window->callbacks.iconify((GLXwindow*) window, iconified);
}

// Notifies shared code that a window has been maximized or restored
//
void _glxInputWindowMaximize(_GLXwindow* window, GLXbool maximized)
{
    assert(window != NULL);
    assert(maximized == GLX_TRUE || maximized == GLX_FALSE);

    if (window->callbacks.maximize)
        window->callbacks.maximize((GLXwindow*) window, maximized);
}

// Notifies shared code that a window framebuffer has been resized
// The size is specified in pixels
//
void _glxInputFramebufferSize(_GLXwindow* window, int width, int height)
{
    assert(window != NULL);
    assert(width >= 0);
    assert(height >= 0);

    if (window->callbacks.fbsize)
        window->callbacks.fbsize((GLXwindow*) window, width, height);
}

// Notifies shared code that a window content scale has changed
// The scale is specified as the ratio between the current and default DPI
//
void _glxInputWindowContentScale(_GLXwindow* window, float xscale, float yscale)
{
    assert(window != NULL);
    assert(xscale > 0.f);
    assert(isfinite(xscale));
    assert(yscale > 0.f);
    assert(isfinite(yscale));

    if (window->callbacks.scale)
        window->callbacks.scale((GLXwindow*) window, xscale, yscale);
}

// Notifies shared code that the window contents needs updating
//
void _glxInputWindowDamage(_GLXwindow* window)
{
    assert(window != NULL);

    if (window->callbacks.refresh)
        window->callbacks.refresh((GLXwindow*) window);
}

// Notifies shared code that the user wishes to close a window
//
void _glxInputWindowCloseRequest(_GLXwindow* window)
{
    assert(window != NULL);

    window->shouldClose = GLX_TRUE;

    if (window->callbacks.close)
        window->callbacks.close((GLXwindow*) window);
}

// Notifies shared code that a window has changed its desired monitor
//
void _glxInputWindowMonitor(_GLXwindow* window, _GLXmonitor* monitor)
{
    assert(window != NULL);
    window->monitor = monitor;
}

//////////////////////////////////////////////////////////////////////////
//////                        GLX public API                       //////
//////////////////////////////////////////////////////////////////////////

GLXAPI GLXwindow* glxCreateWindow(int width, int height,
                                     const char* title,
                                     GLXmonitor* monitor,
                                     GLXwindow* share)
{
    _GLXfbconfig fbconfig;
    _GLXctxconfig ctxconfig;
    _GLXwndconfig wndconfig;
    _GLXwindow* window;

    assert(title != NULL);
    assert(width >= 0);
    assert(height >= 0);

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (width <= 0 || height <= 0)
    {
        _glxInputError(GLX_INVALID_VALUE,
                        "Invalid window size %ix%i",
                        width, height);

        return NULL;
    }

    fbconfig  = _glx.hints.framebuffer;
    ctxconfig = _glx.hints.context;
    wndconfig = _glx.hints.window;

    wndconfig.width   = width;
    wndconfig.height  = height;
    ctxconfig.share   = (_GLXwindow*) share;

    if (!_glxIsValidContextConfig(&ctxconfig))
        return NULL;

    window = _glx_calloc(1, sizeof(_GLXwindow));
    window->next = _glx.windowListHead;
    _glx.windowListHead = window;

    window->videoMode.width       = width;
    window->videoMode.height      = height;
    window->videoMode.redBits     = fbconfig.redBits;
    window->videoMode.greenBits   = fbconfig.greenBits;
    window->videoMode.blueBits    = fbconfig.blueBits;
    window->videoMode.refreshRate = _glx.hints.refreshRate;

    window->monitor          = (_GLXmonitor*) monitor;
    window->resizable        = wndconfig.resizable;
    window->decorated        = wndconfig.decorated;
    window->autoIconify      = wndconfig.autoIconify;
    window->floating         = wndconfig.floating;
    window->focusOnShow      = wndconfig.focusOnShow;
    window->mousePassthrough = wndconfig.mousePassthrough;
    window->cursorMode       = GLX_CURSOR_NORMAL;

    window->doublebuffer = fbconfig.doublebuffer;

    window->minwidth    = GLX_DONT_CARE;
    window->minheight   = GLX_DONT_CARE;
    window->maxwidth    = GLX_DONT_CARE;
    window->maxheight   = GLX_DONT_CARE;
    window->numer       = GLX_DONT_CARE;
    window->denom       = GLX_DONT_CARE;
    window->title       = _glx_strdup(title);

    if (!_glx.platform.createWindow(window, &wndconfig, &ctxconfig, &fbconfig))
    {
        glxDestroyWindow((GLXwindow*) window);
        return NULL;
    }

    return (GLXwindow*) window;
}

void glxDefaultWindowHints(void)
{
    _GLX_REQUIRE_INIT();

    // The default is OpenGL with minimum version 1.0
    memset(&_glx.hints.context, 0, sizeof(_glx.hints.context));
    _glx.hints.context.client = GLX_OPENGL_API;
    _glx.hints.context.source = GLX_NATIVE_CONTEXT_API;
    _glx.hints.context.major  = 1;
    _glx.hints.context.minor  = 0;

    // The default is a focused, visible, resizable window with decorations
    memset(&_glx.hints.window, 0, sizeof(_glx.hints.window));
    _glx.hints.window.resizable    = true;
    _glx.hints.window.visible      = true;
    _glx.hints.window.decorated    = true;
    _glx.hints.window.focused      = true;
    _glx.hints.window.autoIconify  = true;
    _glx.hints.window.centerCursor = true;
    _glx.hints.window.focusOnShow  = true;
    _glx.hints.window.xpos         = GLX_ANY_POSITION;
    _glx.hints.window.ypos         = GLX_ANY_POSITION;
    _glx.hints.window.scaleFramebuffer = true;

    // The default is 24 bits of color, 24 bits of depth and 8 bits of stencil,
    // double buffered
    memset(&_glx.hints.framebuffer, 0, sizeof(_glx.hints.framebuffer));
    _glx.hints.framebuffer.redBits      = 8;
    _glx.hints.framebuffer.greenBits    = 8;
    _glx.hints.framebuffer.blueBits     = 8;
    _glx.hints.framebuffer.alphaBits    = 8;
    _glx.hints.framebuffer.depthBits    = 24;
    _glx.hints.framebuffer.stencilBits  = 8;
    _glx.hints.framebuffer.doublebuffer = true;

    // The default is to select the highest available refresh rate
    _glx.hints.refreshRate = GLX_DONT_CARE;
}

GLXAPI void glxWindowHint(int hint, int value)
{
    _GLX_REQUIRE_INIT();

    switch (hint)
    {
        case GLX_RED_BITS:
            _glx.hints.framebuffer.redBits = value;
            return;
        case GLX_GREEN_BITS:
            _glx.hints.framebuffer.greenBits = value;
            return;
        case GLX_BLUE_BITS:
            _glx.hints.framebuffer.blueBits = value;
            return;
        case GLX_ALPHA_BITS:
            _glx.hints.framebuffer.alphaBits = value;
            return;
        case GLX_DEPTH_BITS:
            _glx.hints.framebuffer.depthBits = value;
            return;
        case GLX_STENCIL_BITS:
            _glx.hints.framebuffer.stencilBits = value;
            return;
        case GLX_ACCUM_RED_BITS:
            _glx.hints.framebuffer.accumRedBits = value;
            return;
        case GLX_ACCUM_GREEN_BITS:
            _glx.hints.framebuffer.accumGreenBits = value;
            return;
        case GLX_ACCUM_BLUE_BITS:
            _glx.hints.framebuffer.accumBlueBits = value;
            return;
        case GLX_ACCUM_ALPHA_BITS:
            _glx.hints.framebuffer.accumAlphaBits = value;
            return;
        case GLX_AUX_BUFFERS:
            _glx.hints.framebuffer.auxBuffers = value;
            return;
        case GLX_STEREO:
            _glx.hints.framebuffer.stereo = value;
            return;
        case GLX_DOUBLEBUFFER:
            _glx.hints.framebuffer.doublebuffer = value;
            return;
        case GLX_TRANSPARENT_FRAMEBUFFER:
            _glx.hints.framebuffer.transparent = value;
            return;
        case GLX_SAMPLES:
            _glx.hints.framebuffer.samples = value;
            return;
        case GLX_SRGB_CAPABLE:
            _glx.hints.framebuffer.sRGB = value;
            return;
        case GLX_RESIZABLE:
            _glx.hints.window.resizable = value;
            return;
        case GLX_DECORATED:
            _glx.hints.window.decorated = value;
            return;
        case GLX_FOCUSED:
            _glx.hints.window.focused = value;
            return;
        case GLX_AUTO_ICONIFY:
            _glx.hints.window.autoIconify = value;
            return;
        case GLX_FLOATING:
            _glx.hints.window.floating = value;
            return;
        case GLX_MAXIMIZED:
            _glx.hints.window.maximized = value;
            return;
        case GLX_VISIBLE:
            _glx.hints.window.visible = value;
            return;
        case GLX_POSITION_X:
            _glx.hints.window.xpos = value;
            return;
        case GLX_POSITION_Y:
            _glx.hints.window.ypos = value;
            return;
        case GLX_WIN32_KEYBOARD_MENU:
            _glx.hints.window.win32.keymenu = value;
            return;
        case GLX_WIN32_SHOWDEFAULT:
            _glx.hints.window.win32.showDefault = value;
            return;
        case GLX_COCOA_GRAPHICS_SWITCHING:
            _glx.hints.context.nsgl.offline = value;
            return;
        case GLX_SCALE_TO_MONITOR:
            _glx.hints.window.scaleToMonitor = value;
            return;
        case GLX_SCALE_FRAMEBUFFER:
        case GLX_COCOA_RETINA_FRAMEBUFFER:
            _glx.hints.window.scaleFramebuffer = value;
            return;
        case GLX_CENTER_CURSOR:
            _glx.hints.window.centerCursor = value;
            return;
        case GLX_FOCUS_ON_SHOW:
            _glx.hints.window.focusOnShow = value;
            return;
        case GLX_MOUSE_PASSTHROUGH:
            _glx.hints.window.mousePassthrough = value;
            return;
        case GLX_CLIENT_API:
            _glx.hints.context.client = value;
            return;
        case GLX_CONTEXT_CREATION_API:
            _glx.hints.context.source = value;
            return;
        case GLX_CONTEXT_VERSION_MAJOR:
            _glx.hints.context.major = value;
            return;
        case GLX_CONTEXT_VERSION_MINOR:
            _glx.hints.context.minor = value;
            return;
        case GLX_CONTEXT_ROBUSTNESS:
            _glx.hints.context.robustness = value;
            return;
        case GLX_OPENGL_FORWARD_COMPAT:
            _glx.hints.context.forward = value;
            return;
        case GLX_CONTEXT_DEBUG:
            _glx.hints.context.debug = value;
            return;
        case GLX_CONTEXT_NO_ERROR:
            _glx.hints.context.noerror = value;
            return;
        case GLX_OPENGL_PROFILE:
            _glx.hints.context.profile = value;
            return;
        case GLX_CONTEXT_RELEASE_BEHAVIOR:
            _glx.hints.context.release = value;
            return;
        case GLX_REFRESH_RATE:
            _glx.hints.refreshRate = value;
            return;
    }

    _glxInputError(GLX_INVALID_ENUM, "Invalid window hint 0x%08X", hint);
}

GLXAPI void glxWindowHintString(int hint, const char* value)
{
    assert(value != NULL);

    _GLX_REQUIRE_INIT();

    switch (hint)
    {
        case GLX_COCOA_FRAME_NAME:
            strncpy(_glx.hints.window.ns.frameName, value,
                    sizeof(_glx.hints.window.ns.frameName) - 1);
            return;
        case GLX_X11_CLASS_NAME:
            strncpy(_glx.hints.window.x11.className, value,
                    sizeof(_glx.hints.window.x11.className) - 1);
            return;
        case GLX_X11_INSTANCE_NAME:
            strncpy(_glx.hints.window.x11.instanceName, value,
                    sizeof(_glx.hints.window.x11.instanceName) - 1);
            return;
        case GLX_WAYLAND_APP_ID:
            strncpy(_glx.hints.window.wl.appId, value,
                    sizeof(_glx.hints.window.wl.appId) - 1);
            return;
    }

    _glxInputError(GLX_INVALID_ENUM, "Invalid window hint string 0x%08X", hint);
}

GLXAPI void glxDestroyWindow(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;

    // Allow closing of NULL (to match the behavior of free)
    if (window == NULL)
        return;

    // Clear all callbacks to avoid exposing a half torn-down window object
    memset(&window->callbacks, 0, sizeof(window->callbacks));

    // The window's context must not be current on another thread when the
    // window is destroyed
    if (window == _glxPlatformGetTls(&_glx.contextSlot))
        glxMakeContextCurrent(NULL);

    _glx.platform.destroyWindow(window);

    // Unlink window from global linked list
    {
        _GLXwindow** prev = &_glx.windowListHead;

        while (*prev != window)
            prev = &((*prev)->next);

        *prev = window->next;
    }

    _glx_free(window->title);
    _glx_free(window);
}

GLXAPI int glxWindowShouldClose(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(0);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    return window->shouldClose;
}

GLXAPI void glxSetWindowShouldClose(GLXwindow* handle, int value)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    window->shouldClose = value;
}

GLXAPI const char* glxGetWindowTitle(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    return window->title;
}

GLXAPI void glxSetWindowTitle(GLXwindow* handle, const char* title)
{
    assert(title != NULL);

    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    char* prev = window->title;
    window->title = _glx_strdup(title);

    _glx.platform.setWindowTitle(window, title);
    _glx_free(prev);
}

GLXAPI void glxSetWindowIcon(GLXwindow* handle,
                               int count, const GLXimage* images)
{
    int i;

    assert(count >= 0);
    assert(count == 0 || images != NULL);

    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (count < 0)
    {
        _glxInputError(GLX_INVALID_VALUE, "Invalid image count for window icon");
        return;
    }

    for (i = 0; i < count; i++)
    {
        assert(images[i].pixels != NULL);

        if (images[i].width <= 0 || images[i].height <= 0)
        {
            _glxInputError(GLX_INVALID_VALUE,
                            "Invalid image dimensions for window icon");
            return;
        }
    }

    _glx.platform.setWindowIcon(window, count, images);
}

GLXAPI void glxGetWindowPos(GLXwindow* handle, int* xpos, int* ypos)
{
    if (xpos)
        *xpos = 0;
    if (ypos)
        *ypos = 0;

    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _glx.platform.getWindowPos(window, xpos, ypos);
}

GLXAPI void glxSetWindowPos(GLXwindow* handle, int xpos, int ypos)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (window->monitor)
        return;

    _glx.platform.setWindowPos(window, xpos, ypos);
}

GLXAPI void glxGetWindowSize(GLXwindow* handle, int* width, int* height)
{
    if (width)
        *width = 0;
    if (height)
        *height = 0;

    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _glx.platform.getWindowSize(window, width, height);
}

GLXAPI void glxSetWindowSize(GLXwindow* handle, int width, int height)
{
    assert(width >= 0);
    assert(height >= 0);

    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    window->videoMode.width  = width;
    window->videoMode.height = height;

    _glx.platform.setWindowSize(window, width, height);
}

GLXAPI void glxSetWindowSizeLimits(GLXwindow* handle,
                                     int minwidth, int minheight,
                                     int maxwidth, int maxheight)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (minwidth != GLX_DONT_CARE && minheight != GLX_DONT_CARE)
    {
        if (minwidth < 0 || minheight < 0)
        {
            _glxInputError(GLX_INVALID_VALUE,
                            "Invalid window minimum size %ix%i",
                            minwidth, minheight);
            return;
        }
    }

    if (maxwidth != GLX_DONT_CARE && maxheight != GLX_DONT_CARE)
    {
        if (maxwidth < 0 || maxheight < 0 ||
            maxwidth < minwidth || maxheight < minheight)
        {
            _glxInputError(GLX_INVALID_VALUE,
                            "Invalid window maximum size %ix%i",
                            maxwidth, maxheight);
            return;
        }
    }

    window->minwidth  = minwidth;
    window->minheight = minheight;
    window->maxwidth  = maxwidth;
    window->maxheight = maxheight;

    if (window->monitor || !window->resizable)
        return;

    _glx.platform.setWindowSizeLimits(window,
                                       minwidth, minheight,
                                       maxwidth, maxheight);
}

GLXAPI void glxSetWindowAspectRatio(GLXwindow* handle, int numer, int denom)
{
    assert(numer != 0);
    assert(denom != 0);

    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (numer != GLX_DONT_CARE && denom != GLX_DONT_CARE)
    {
        if (numer <= 0 || denom <= 0)
        {
            _glxInputError(GLX_INVALID_VALUE,
                            "Invalid window aspect ratio %i:%i",
                            numer, denom);
            return;
        }
    }

    window->numer = numer;
    window->denom = denom;

    if (window->monitor || !window->resizable)
        return;

    _glx.platform.setWindowAspectRatio(window, numer, denom);
}

GLXAPI void glxGetFramebufferSize(GLXwindow* handle, int* width, int* height)
{
    if (width)
        *width = 0;
    if (height)
        *height = 0;

    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _glx.platform.getFramebufferSize(window, width, height);
}

GLXAPI void glxGetWindowFrameSize(GLXwindow* handle,
                                    int* left, int* top,
                                    int* right, int* bottom)
{
    if (left)
        *left = 0;
    if (top)
        *top = 0;
    if (right)
        *right = 0;
    if (bottom)
        *bottom = 0;

    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _glx.platform.getWindowFrameSize(window, left, top, right, bottom);
}

GLXAPI void glxGetWindowContentScale(GLXwindow* handle,
                                       float* xscale, float* yscale)
{
    if (xscale)
        *xscale = 0.f;
    if (yscale)
        *yscale = 0.f;

    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _glx.platform.getWindowContentScale(window, xscale, yscale);
}

GLXAPI float glxGetWindowOpacity(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(0.f);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    return _glx.platform.getWindowOpacity(window);
}

GLXAPI void glxSetWindowOpacity(GLXwindow* handle, float opacity)
{
    assert(isfinite(opacity));
    assert(opacity >= 0.f);
    assert(opacity <= 1.f);

    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (!isfinite(opacity) || opacity < 0.f || opacity > 1.f)
    {
        _glxInputError(GLX_INVALID_VALUE, "Invalid window opacity %f", opacity);
        return;
    }

    _glx.platform.setWindowOpacity(window, opacity);
}

GLXAPI void glxIconifyWindow(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _glx.platform.iconifyWindow(window);
}

GLXAPI void glxRestoreWindow(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _glx.platform.restoreWindow(window);
}

GLXAPI void glxMaximizeWindow(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (window->monitor)
        return;

    _glx.platform.maximizeWindow(window);
}

GLXAPI void glxShowWindow(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (window->monitor)
        return;

    _glx.platform.showWindow(window);

    if (window->focusOnShow)
        _glx.platform.focusWindow(window);
}

GLXAPI void glxRequestWindowAttention(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _glx.platform.requestWindowAttention(window);
}

GLXAPI void glxHideWindow(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (window->monitor)
        return;

    _glx.platform.hideWindow(window);
}

GLXAPI void glxFocusWindow(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _glx.platform.focusWindow(window);
}

GLXAPI int glxGetWindowAttrib(GLXwindow* handle, int attrib)
{
    _GLX_REQUIRE_INIT_OR_RETURN(0);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    switch (attrib)
    {
        case GLX_FOCUSED:
            return _glx.platform.windowFocused(window);
        case GLX_ICONIFIED:
            return _glx.platform.windowIconified(window);
        case GLX_VISIBLE:
            return _glx.platform.windowVisible(window);
        case GLX_MAXIMIZED:
            return _glx.platform.windowMaximized(window);
        case GLX_HOVERED:
            return _glx.platform.windowHovered(window);
        case GLX_FOCUS_ON_SHOW:
            return window->focusOnShow;
        case GLX_MOUSE_PASSTHROUGH:
            return window->mousePassthrough;
        case GLX_TRANSPARENT_FRAMEBUFFER:
            return _glx.platform.framebufferTransparent(window);
        case GLX_RESIZABLE:
            return window->resizable;
        case GLX_DECORATED:
            return window->decorated;
        case GLX_FLOATING:
            return window->floating;
        case GLX_AUTO_ICONIFY:
            return window->autoIconify;
        case GLX_DOUBLEBUFFER:
            return window->doublebuffer;
        case GLX_CLIENT_API:
            return window->context.client;
        case GLX_CONTEXT_CREATION_API:
            return window->context.source;
        case GLX_CONTEXT_VERSION_MAJOR:
            return window->context.major;
        case GLX_CONTEXT_VERSION_MINOR:
            return window->context.minor;
        case GLX_CONTEXT_REVISION:
            return window->context.revision;
        case GLX_CONTEXT_ROBUSTNESS:
            return window->context.robustness;
        case GLX_OPENGL_FORWARD_COMPAT:
            return window->context.forward;
        case GLX_CONTEXT_DEBUG:
            return window->context.debug;
        case GLX_OPENGL_PROFILE:
            return window->context.profile;
        case GLX_CONTEXT_RELEASE_BEHAVIOR:
            return window->context.release;
        case GLX_CONTEXT_NO_ERROR:
            return window->context.noerror;
    }

    _glxInputError(GLX_INVALID_ENUM, "Invalid window attribute 0x%08X", attrib);
    return 0;
}

GLXAPI void glxSetWindowAttrib(GLXwindow* handle, int attrib, int value)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    value = value ? GLX_TRUE : GLX_FALSE;

    switch (attrib)
    {
        case GLX_AUTO_ICONIFY:
            window->autoIconify = value;
            return;

        case GLX_RESIZABLE:
            window->resizable = value;
            if (!window->monitor)
                _glx.platform.setWindowResizable(window, value);
            return;

        case GLX_DECORATED:
            window->decorated = value;
            if (!window->monitor)
                _glx.platform.setWindowDecorated(window, value);
            return;

        case GLX_FLOATING:
            window->floating = value;
            if (!window->monitor)
                _glx.platform.setWindowFloating(window, value);
            return;

        case GLX_FOCUS_ON_SHOW:
            window->focusOnShow = value;
            return;

        case GLX_MOUSE_PASSTHROUGH:
            window->mousePassthrough = value;
            _glx.platform.setWindowMousePassthrough(window, value);
            return;
    }

    _glxInputError(GLX_INVALID_ENUM, "Invalid window attribute 0x%08X", attrib);
}

GLXAPI GLXmonitor* glxGetWindowMonitor(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    return (GLXmonitor*) window->monitor;
}

GLXAPI void glxSetWindowMonitor(GLXwindow* wh,
                                  GLXmonitor* mh,
                                  int xpos, int ypos,
                                  int width, int height,
                                  int refreshRate)
{
    assert(width >= 0);
    assert(height >= 0);

    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) wh;
    _GLXmonitor* monitor = (_GLXmonitor*) mh;
    assert(window != NULL);

    if (width <= 0 || height <= 0)
    {
        _glxInputError(GLX_INVALID_VALUE,
                        "Invalid window size %ix%i",
                        width, height);
        return;
    }

    if (refreshRate < 0 && refreshRate != GLX_DONT_CARE)
    {
        _glxInputError(GLX_INVALID_VALUE,
                        "Invalid refresh rate %i",
                        refreshRate);
        return;
    }

    window->videoMode.width       = width;
    window->videoMode.height      = height;
    window->videoMode.refreshRate = refreshRate;

    _glx.platform.setWindowMonitor(window, monitor,
                                    xpos, ypos, width, height,
                                    refreshRate);
}

GLXAPI void glxSetWindowUserPointer(GLXwindow* handle, void* pointer)
{
    _GLX_REQUIRE_INIT();

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    window->userPointer = pointer;
}

GLXAPI void* glxGetWindowUserPointer(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    return window->userPointer;
}

GLXAPI GLXwindowposfun glxSetWindowPosCallback(GLXwindow* handle,
                                                  GLXwindowposfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXwindowposfun, window->callbacks.pos, cbfun);
    return cbfun;
}

GLXAPI GLXwindowsizefun glxSetWindowSizeCallback(GLXwindow* handle,
                                                    GLXwindowsizefun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXwindowsizefun, window->callbacks.size, cbfun);
    return cbfun;
}

GLXAPI GLXwindowclosefun glxSetWindowCloseCallback(GLXwindow* handle,
                                                      GLXwindowclosefun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXwindowclosefun, window->callbacks.close, cbfun);
    return cbfun;
}

GLXAPI GLXwindowrefreshfun glxSetWindowRefreshCallback(GLXwindow* handle,
                                                          GLXwindowrefreshfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXwindowrefreshfun, window->callbacks.refresh, cbfun);
    return cbfun;
}

GLXAPI GLXwindowfocusfun glxSetWindowFocusCallback(GLXwindow* handle,
                                                      GLXwindowfocusfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXwindowfocusfun, window->callbacks.focus, cbfun);
    return cbfun;
}

GLXAPI GLXwindowiconifyfun glxSetWindowIconifyCallback(GLXwindow* handle,
                                                          GLXwindowiconifyfun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXwindowiconifyfun, window->callbacks.iconify, cbfun);
    return cbfun;
}

GLXAPI GLXwindowmaximizefun glxSetWindowMaximizeCallback(GLXwindow* handle,
                                                            GLXwindowmaximizefun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXwindowmaximizefun, window->callbacks.maximize, cbfun);
    return cbfun;
}

GLXAPI GLXframebuffersizefun glxSetFramebufferSizeCallback(GLXwindow* handle,
                                                              GLXframebuffersizefun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXframebuffersizefun, window->callbacks.fbsize, cbfun);
    return cbfun;
}

GLXAPI GLXwindowcontentscalefun glxSetWindowContentScaleCallback(GLXwindow* handle,
                                                                    GLXwindowcontentscalefun cbfun)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    _GLX_SWAP(GLXwindowcontentscalefun, window->callbacks.scale, cbfun);
    return cbfun;
}

GLXAPI void glxPollEvents(void)
{
    _GLX_REQUIRE_INIT();
    _glx.platform.pollEvents();
}

GLXAPI void glxWaitEvents(void)
{
    _GLX_REQUIRE_INIT();
    _glx.platform.waitEvents();
}

GLXAPI void glxWaitEventsTimeout(double timeout)
{
    _GLX_REQUIRE_INIT();
    assert(isfinite(timeout));
    assert(timeout >= 0.0);

    if (!isfinite(timeout) || timeout < 0.0)
    {
        _glxInputError(GLX_INVALID_VALUE, "Invalid time %f", timeout);
        return;
    }

    _glx.platform.waitEventsTimeout(timeout);
}

GLXAPI void glxPostEmptyEvent(void)
{
    _GLX_REQUIRE_INIT();
    _glx.platform.postEmptyEvent();
}

