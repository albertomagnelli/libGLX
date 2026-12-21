//========================================================================
// GLX 3.6 - www.glx.org
//------------------------------------------------------------------------
// Copyright (c) 2016 Google Inc.
// Copyright (c) 2016-2019 Camilla Löwy <elmindreda@glx.org>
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

#include <stdlib.h>
#include <string.h>

static void applySizeLimits(_GLXwindow* window, int* width, int* height)
{
    if (window->numer != GLX_DONT_CARE && window->denom != GLX_DONT_CARE)
    {
        const float ratio = (float) window->numer / (float) window->denom;
        *height = (int) (*width / ratio);
    }

    if (window->minwidth != GLX_DONT_CARE)
        *width = _glx_max(*width, window->minwidth);
    else if (window->maxwidth != GLX_DONT_CARE)
        *width = _glx_min(*width, window->maxwidth);

    if (window->minheight != GLX_DONT_CARE)
        *height = _glx_min(*height, window->minheight);
    else if (window->maxheight != GLX_DONT_CARE)
        *height = _glx_max(*height, window->maxheight);
}

static void fitToMonitor(_GLXwindow* window)
{
    GLXvidmode mode;
    _glxGetVideoModeNull(window->monitor, &mode);
    _glxGetMonitorPosNull(window->monitor,
                           &window->null.xpos,
                           &window->null.ypos);
    window->null.width = mode.width;
    window->null.height = mode.height;
}

static void acquireMonitor(_GLXwindow* window)
{
    _glxInputMonitorWindow(window->monitor, window);
}

static void releaseMonitor(_GLXwindow* window)
{
    if (window->monitor->window != window)
        return;

    _glxInputMonitorWindow(window->monitor, NULL);
}

static int createNativeWindow(_GLXwindow* window,
                              const _GLXwndconfig* wndconfig,
                              const _GLXfbconfig* fbconfig)
{
    if (window->monitor)
        fitToMonitor(window);
    else
    {
        if (wndconfig->xpos == GLX_ANY_POSITION && wndconfig->ypos == GLX_ANY_POSITION)
        {
            window->null.xpos = 17;
            window->null.ypos = 17;
        }
        else
        {
            window->null.xpos = wndconfig->xpos;
            window->null.ypos = wndconfig->ypos;
        }

        window->null.width = wndconfig->width;
        window->null.height = wndconfig->height;
    }

    window->null.visible = wndconfig->visible;
    window->null.decorated = wndconfig->decorated;
    window->null.maximized = wndconfig->maximized;
    window->null.floating = wndconfig->floating;
    window->null.transparent = fbconfig->transparent;
    window->null.opacity = 1.f;

    return GLX_TRUE;
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX platform API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxCreateWindowNull(_GLXwindow* window,
                               const _GLXwndconfig* wndconfig,
                               const _GLXctxconfig* ctxconfig,
                               const _GLXfbconfig* fbconfig)
{
    if (!createNativeWindow(window, wndconfig, fbconfig))
        return GLX_FALSE;

    if (ctxconfig->client != GLX_NO_API)
    {
        if (ctxconfig->source == GLX_NATIVE_CONTEXT_API ||
            ctxconfig->source == GLX_OSMESA_CONTEXT_API)
        {
            if (!_glxInitOSMesa())
                return GLX_FALSE;
            if (!_glxCreateContextOSMesa(window, ctxconfig, fbconfig))
                return GLX_FALSE;
        }
        else if (ctxconfig->source == GLX_EGL_CONTEXT_API)
        {
            if (!_glxInitEGL())
                return GLX_FALSE;
            if (!_glxCreateContextEGL(window, ctxconfig, fbconfig))
                return GLX_FALSE;
        }

        if (!_glxRefreshContextAttribs(window, ctxconfig))
            return GLX_FALSE;
    }

    if (wndconfig->mousePassthrough)
        _glxSetWindowMousePassthroughNull(window, GLX_TRUE);

    if (window->monitor)
    {
        _glxShowWindowNull(window);
        _glxFocusWindowNull(window);
        acquireMonitor(window);

        if (wndconfig->centerCursor)
            _glxCenterCursorInContentArea(window);
    }
    else
    {
        if (wndconfig->visible)
        {
            _glxShowWindowNull(window);
            if (wndconfig->focused)
                _glxFocusWindowNull(window);
        }
    }

    return GLX_TRUE;
}

void _glxDestroyWindowNull(_GLXwindow* window)
{
    if (window->monitor)
        releaseMonitor(window);

    if (_glx.null.focusedWindow == window)
        _glx.null.focusedWindow = NULL;

    if (window->context.destroy)
        window->context.destroy(window);
}

void _glxSetWindowTitleNull(_GLXwindow* window, const char* title)
{
}

void _glxSetWindowIconNull(_GLXwindow* window, int count, const GLXimage* images)
{
}

void _glxSetWindowMonitorNull(_GLXwindow* window,
                               _GLXmonitor* monitor,
                               int xpos, int ypos,
                               int width, int height,
                               int refreshRate)
{
    if (window->monitor == monitor)
    {
        if (!monitor)
        {
            _glxSetWindowPosNull(window, xpos, ypos);
            _glxSetWindowSizeNull(window, width, height);
        }

        return;
    }

    if (window->monitor)
        releaseMonitor(window);

    _glxInputWindowMonitor(window, monitor);

    if (window->monitor)
    {
        window->null.visible = GLX_TRUE;
        acquireMonitor(window);
        fitToMonitor(window);
    }
    else
    {
        _glxSetWindowPosNull(window, xpos, ypos);
        _glxSetWindowSizeNull(window, width, height);
    }
}

void _glxGetWindowPosNull(_GLXwindow* window, int* xpos, int* ypos)
{
    if (xpos)
        *xpos = window->null.xpos;
    if (ypos)
        *ypos = window->null.ypos;
}

void _glxSetWindowPosNull(_GLXwindow* window, int xpos, int ypos)
{
    if (window->monitor)
        return;

    if (window->null.xpos != xpos || window->null.ypos != ypos)
    {
        window->null.xpos = xpos;
        window->null.ypos = ypos;
        _glxInputWindowPos(window, xpos, ypos);
    }
}

void _glxGetWindowSizeNull(_GLXwindow* window, int* width, int* height)
{
    if (width)
        *width = window->null.width;
    if (height)
        *height = window->null.height;
}

void _glxSetWindowSizeNull(_GLXwindow* window, int width, int height)
{
    if (window->monitor)
        return;

    if (window->null.width != width || window->null.height != height)
    {
        window->null.width = width;
        window->null.height = height;
        _glxInputFramebufferSize(window, width, height);
        _glxInputWindowDamage(window);
        _glxInputWindowSize(window, width, height);
    }
}

void _glxSetWindowSizeLimitsNull(_GLXwindow* window,
                                  int minwidth, int minheight,
                                  int maxwidth, int maxheight)
{
    int width = window->null.width;
    int height = window->null.height;
    applySizeLimits(window, &width, &height);
    _glxSetWindowSizeNull(window, width, height);
}

void _glxSetWindowAspectRatioNull(_GLXwindow* window, int n, int d)
{
    int width = window->null.width;
    int height = window->null.height;
    applySizeLimits(window, &width, &height);
    _glxSetWindowSizeNull(window, width, height);
}

void _glxGetFramebufferSizeNull(_GLXwindow* window, int* width, int* height)
{
    if (width)
        *width = window->null.width;
    if (height)
        *height = window->null.height;
}

void _glxGetWindowFrameSizeNull(_GLXwindow* window,
                                 int* left, int* top,
                                 int* right, int* bottom)
{
    if (window->null.decorated && !window->monitor)
    {
        if (left)
            *left = 1;
        if (top)
            *top = 10;
        if (right)
            *right = 1;
        if (bottom)
            *bottom = 1;
    }
    else
    {
        if (left)
            *left = 0;
        if (top)
            *top = 0;
        if (right)
            *right = 0;
        if (bottom)
            *bottom = 0;
    }
}

void _glxGetWindowContentScaleNull(_GLXwindow* window, float* xscale, float* yscale)
{
    if (xscale)
        *xscale = 1.f;
    if (yscale)
        *yscale = 1.f;
}

void _glxIconifyWindowNull(_GLXwindow* window)
{
    if (_glx.null.focusedWindow == window)
    {
        _glx.null.focusedWindow = NULL;
        _glxInputWindowFocus(window, GLX_FALSE);
    }

    if (!window->null.iconified)
    {
        window->null.iconified = GLX_TRUE;
        _glxInputWindowIconify(window, GLX_TRUE);

        if (window->monitor)
            releaseMonitor(window);
    }
}

void _glxRestoreWindowNull(_GLXwindow* window)
{
    if (window->null.iconified)
    {
        window->null.iconified = GLX_FALSE;
        _glxInputWindowIconify(window, GLX_FALSE);

        if (window->monitor)
            acquireMonitor(window);
    }
    else if (window->null.maximized)
    {
        window->null.maximized = GLX_FALSE;
        _glxInputWindowMaximize(window, GLX_FALSE);
    }
}

void _glxMaximizeWindowNull(_GLXwindow* window)
{
    if (!window->null.maximized)
    {
        window->null.maximized = GLX_TRUE;
        _glxInputWindowMaximize(window, GLX_TRUE);
    }
}

GLXbool _glxWindowMaximizedNull(_GLXwindow* window)
{
    return window->null.maximized;
}

GLXbool _glxWindowHoveredNull(_GLXwindow* window)
{
    return _glx.null.xcursor >= window->null.xpos &&
           _glx.null.ycursor >= window->null.ypos &&
           _glx.null.xcursor <= window->null.xpos + window->null.width - 1 &&
           _glx.null.ycursor <= window->null.ypos + window->null.height - 1;
}

GLXbool _glxFramebufferTransparentNull(_GLXwindow* window)
{
    return window->null.transparent;
}

void _glxSetWindowResizableNull(_GLXwindow* window, GLXbool enabled)
{
    window->null.resizable = enabled;
}

void _glxSetWindowDecoratedNull(_GLXwindow* window, GLXbool enabled)
{
    window->null.decorated = enabled;
}

void _glxSetWindowFloatingNull(_GLXwindow* window, GLXbool enabled)
{
    window->null.floating = enabled;
}

void _glxSetWindowMousePassthroughNull(_GLXwindow* window, GLXbool enabled)
{
}

float _glxGetWindowOpacityNull(_GLXwindow* window)
{
    return window->null.opacity;
}

void _glxSetWindowOpacityNull(_GLXwindow* window, float opacity)
{
    window->null.opacity = opacity;
}

void _glxSetRawMouseMotionNull(_GLXwindow *window, GLXbool enabled)
{
}

GLXbool _glxRawMouseMotionSupportedNull(void)
{
    return GLX_TRUE;
}

void _glxShowWindowNull(_GLXwindow* window)
{
    window->null.visible = GLX_TRUE;
}

void _glxRequestWindowAttentionNull(_GLXwindow* window)
{
}

void _glxHideWindowNull(_GLXwindow* window)
{
    if (_glx.null.focusedWindow == window)
    {
        _glx.null.focusedWindow = NULL;
        _glxInputWindowFocus(window, GLX_FALSE);
    }

    window->null.visible = GLX_FALSE;
}

void _glxFocusWindowNull(_GLXwindow* window)
{
    _GLXwindow* previous;

    if (_glx.null.focusedWindow == window)
        return;

    if (!window->null.visible)
        return;

    previous = _glx.null.focusedWindow;
    _glx.null.focusedWindow = window;

    if (previous)
    {
        _glxInputWindowFocus(previous, GLX_FALSE);
        if (previous->monitor && previous->autoIconify)
            _glxIconifyWindowNull(previous);
    }

    _glxInputWindowFocus(window, GLX_TRUE);
}

GLXbool _glxWindowFocusedNull(_GLXwindow* window)
{
    return _glx.null.focusedWindow == window;
}

GLXbool _glxWindowIconifiedNull(_GLXwindow* window)
{
    return window->null.iconified;
}

GLXbool _glxWindowVisibleNull(_GLXwindow* window)
{
    return window->null.visible;
}

void _glxPollEventsNull(void)
{
}

void _glxWaitEventsNull(void)
{
}

void _glxWaitEventsTimeoutNull(double timeout)
{
}

void _glxPostEmptyEventNull(void)
{
}

void _glxGetCursorPosNull(_GLXwindow* window, double* xpos, double* ypos)
{
    if (xpos)
        *xpos = _glx.null.xcursor - window->null.xpos;
    if (ypos)
        *ypos = _glx.null.ycursor - window->null.ypos;
}

void _glxSetCursorPosNull(_GLXwindow* window, double x, double y)
{
    _glx.null.xcursor = window->null.xpos + (int) x;
    _glx.null.ycursor = window->null.ypos + (int) y;
}

void _glxSetCursorModeNull(_GLXwindow* window, int mode)
{
}

GLXbool _glxCreateCursorNull(_GLXcursor* cursor,
                               const GLXimage* image,
                               int xhot, int yhot)
{
    return GLX_TRUE;
}

GLXbool _glxCreateStandardCursorNull(_GLXcursor* cursor, int shape)
{
    return GLX_TRUE;
}

void _glxDestroyCursorNull(_GLXcursor* cursor)
{
}

void _glxSetCursorNull(_GLXwindow* window, _GLXcursor* cursor)
{
}

void _glxSetClipboardStringNull(const char* string)
{
    char* copy = _glx_strdup(string);
    _glx_free(_glx.null.clipboardString);
    _glx.null.clipboardString = copy;
}

const char* _glxGetClipboardStringNull(void)
{
    return _glx.null.clipboardString;
}

EGLenum _glxGetEGLPlatformNull(EGLint** attribs)
{
    if (_glx.egl.EXT_platform_base && _glx.egl.MESA_platform_surfaceless)
        return EGL_PLATFORM_SURFACELESS_MESA;
    else
        return 0;
}

EGLNativeDisplayType _glxGetEGLNativeDisplayNull(void)
{
    return EGL_DEFAULT_DISPLAY;
}

EGLNativeWindowType _glxGetEGLNativeWindowNull(_GLXwindow* window)
{
    return 0;
}

const char* _glxGetScancodeNameNull(int scancode)
{
    if (scancode < GLX_NULL_SC_FIRST || scancode > GLX_NULL_SC_LAST)
    {
        _glxInputError(GLX_INVALID_VALUE, "Invalid scancode %i", scancode);
        return NULL;
    }

    switch (scancode)
    {
        case GLX_NULL_SC_APOSTROPHE:
            return "'";
        case GLX_NULL_SC_COMMA:
            return ",";
        case GLX_NULL_SC_MINUS:
        case GLX_NULL_SC_KP_SUBTRACT:
            return "-";
        case GLX_NULL_SC_PERIOD:
        case GLX_NULL_SC_KP_DECIMAL:
            return ".";
        case GLX_NULL_SC_SLASH:
        case GLX_NULL_SC_KP_DIVIDE:
            return "/";
        case GLX_NULL_SC_SEMICOLON:
            return ";";
        case GLX_NULL_SC_EQUAL:
        case GLX_NULL_SC_KP_EQUAL:
            return "=";
        case GLX_NULL_SC_LEFT_BRACKET:
            return "[";
        case GLX_NULL_SC_RIGHT_BRACKET:
            return "]";
        case GLX_NULL_SC_KP_MULTIPLY:
            return "*";
        case GLX_NULL_SC_KP_ADD:
            return "+";
        case GLX_NULL_SC_BACKSLASH:
        case GLX_NULL_SC_WORLD_1:
        case GLX_NULL_SC_WORLD_2:
            return "\\";
        case GLX_NULL_SC_0:
        case GLX_NULL_SC_KP_0:
            return "0";
        case GLX_NULL_SC_1:
        case GLX_NULL_SC_KP_1:
            return "1";
        case GLX_NULL_SC_2:
        case GLX_NULL_SC_KP_2:
            return "2";
        case GLX_NULL_SC_3:
        case GLX_NULL_SC_KP_3:
            return "3";
        case GLX_NULL_SC_4:
        case GLX_NULL_SC_KP_4:
            return "4";
        case GLX_NULL_SC_5:
        case GLX_NULL_SC_KP_5:
            return "5";
        case GLX_NULL_SC_6:
        case GLX_NULL_SC_KP_6:
            return "6";
        case GLX_NULL_SC_7:
        case GLX_NULL_SC_KP_7:
            return "7";
        case GLX_NULL_SC_8:
        case GLX_NULL_SC_KP_8:
            return "8";
        case GLX_NULL_SC_9:
        case GLX_NULL_SC_KP_9:
            return "9";
        case GLX_NULL_SC_A:
            return "a";
        case GLX_NULL_SC_B:
            return "b";
        case GLX_NULL_SC_C:
            return "c";
        case GLX_NULL_SC_D:
            return "d";
        case GLX_NULL_SC_E:
            return "e";
        case GLX_NULL_SC_F:
            return "f";
        case GLX_NULL_SC_G:
            return "g";
        case GLX_NULL_SC_H:
            return "h";
        case GLX_NULL_SC_I:
            return "i";
        case GLX_NULL_SC_J:
            return "j";
        case GLX_NULL_SC_K:
            return "k";
        case GLX_NULL_SC_L:
            return "l";
        case GLX_NULL_SC_M:
            return "m";
        case GLX_NULL_SC_N:
            return "n";
        case GLX_NULL_SC_O:
            return "o";
        case GLX_NULL_SC_P:
            return "p";
        case GLX_NULL_SC_Q:
            return "q";
        case GLX_NULL_SC_R:
            return "r";
        case GLX_NULL_SC_S:
            return "s";
        case GLX_NULL_SC_T:
            return "t";
        case GLX_NULL_SC_U:
            return "u";
        case GLX_NULL_SC_V:
            return "v";
        case GLX_NULL_SC_W:
            return "w";
        case GLX_NULL_SC_X:
            return "x";
        case GLX_NULL_SC_Y:
            return "y";
        case GLX_NULL_SC_Z:
            return "z";
    }

    return NULL;
}

int _glxGetKeyScancodeNull(int key)
{
    return _glx.null.scancodes[key];
}

void _glxGetRequiredInstanceExtensionsNull(char** extensions)
{
    if (!_glx.vk.KHR_surface || !_glx.vk.EXT_headless_surface)
        return;

    extensions[0] = "VK_KHR_surface";
    extensions[1] = "VK_EXT_headless_surface";
}

GLXbool _glxGetPhysicalDevicePresentationSupportNull(VkInstance instance,
                                                       VkPhysicalDevice device,
                                                       uint32_t queuefamily)
{
    return GLX_TRUE;
}

VkResult _glxCreateWindowSurfaceNull(VkInstance instance,
                                      _GLXwindow* window,
                                      const VkAllocationCallbacks* allocator,
                                      VkSurfaceKHR* surface)
{
    PFN_vkCreateHeadlessSurfaceEXT vkCreateHeadlessSurfaceEXT =
        (PFN_vkCreateHeadlessSurfaceEXT)
        vkGetInstanceProcAddr(instance, "vkCreateHeadlessSurfaceEXT");
    if (!vkCreateHeadlessSurfaceEXT)
    {
        _glxInputError(GLX_API_UNAVAILABLE,
                        "Null: Vulkan instance missing VK_EXT_headless_surface extension");
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }

    VkHeadlessSurfaceCreateInfoEXT sci;
    memset(&sci, 0, sizeof(sci));
    sci.sType = VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT;

    const VkResult err = vkCreateHeadlessSurfaceEXT(instance, &sci, allocator, surface);
    if (err)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Null: Failed to create Vulkan surface: %s",
                        _glxGetVulkanResultString(err));
    }

    return err;
}

