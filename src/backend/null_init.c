//========================================================================
// GLX 3.6 - www.glx.org
//------------------------------------------------------------------------
// Copyright (c) 2016 Google Inc.
// Copyright (c) 2016-2017 Camilla Löwy <elmindreda@glx.org>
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


//////////////////////////////////////////////////////////////////////////
//////                       GLX platform API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxConnectNull(int platformID, _GLXplatform* platform)
{
    const _GLXplatform null =
    {
        .platformID = GLX_PLATFORM_NULL,
        .init = _glxInitNull,
        .terminate = _glxTerminateNull,
        .getCursorPos = _glxGetCursorPosNull,
        .setCursorPos = _glxSetCursorPosNull,
        .setCursorMode = _glxSetCursorModeNull,
        .setRawMouseMotion = _glxSetRawMouseMotionNull,
        .rawMouseMotionSupported = _glxRawMouseMotionSupportedNull,
        .createCursor = _glxCreateCursorNull,
        .createStandardCursor = _glxCreateStandardCursorNull,
        .destroyCursor = _glxDestroyCursorNull,
        .setCursor = _glxSetCursorNull,
        .getScancodeName = _glxGetScancodeNameNull,
        .getKeyScancode = _glxGetKeyScancodeNull,
        .setClipboardString = _glxSetClipboardStringNull,
        .getClipboardString = _glxGetClipboardStringNull,
        .initJoysticks = _glxInitJoysticksNull,
        .terminateJoysticks = _glxTerminateJoysticksNull,
        .pollJoystick = _glxPollJoystickNull,
        .getMappingName = _glxGetMappingNameNull,
        .updateGamepadGUID = _glxUpdateGamepadGUIDNull,
        .freeMonitor = _glxFreeMonitorNull,
        .getMonitorPos = _glxGetMonitorPosNull,
        .getMonitorContentScale = _glxGetMonitorContentScaleNull,
        .getMonitorWorkarea = _glxGetMonitorWorkareaNull,
        .getVideoModes = _glxGetVideoModesNull,
        .getVideoMode = _glxGetVideoModeNull,
        .getGammaRamp = _glxGetGammaRampNull,
        .setGammaRamp = _glxSetGammaRampNull,
        .createWindow = _glxCreateWindowNull,
        .destroyWindow = _glxDestroyWindowNull,
        .setWindowTitle = _glxSetWindowTitleNull,
        .setWindowIcon = _glxSetWindowIconNull,
        .getWindowPos = _glxGetWindowPosNull,
        .setWindowPos = _glxSetWindowPosNull,
        .getWindowSize = _glxGetWindowSizeNull,
        .setWindowSize = _glxSetWindowSizeNull,
        .setWindowSizeLimits = _glxSetWindowSizeLimitsNull,
        .setWindowAspectRatio = _glxSetWindowAspectRatioNull,
        .getFramebufferSize = _glxGetFramebufferSizeNull,
        .getWindowFrameSize = _glxGetWindowFrameSizeNull,
        .getWindowContentScale = _glxGetWindowContentScaleNull,
        .iconifyWindow = _glxIconifyWindowNull,
        .restoreWindow = _glxRestoreWindowNull,
        .maximizeWindow = _glxMaximizeWindowNull,
        .showWindow = _glxShowWindowNull,
        .hideWindow = _glxHideWindowNull,
        .requestWindowAttention = _glxRequestWindowAttentionNull,
        .focusWindow = _glxFocusWindowNull,
        .setWindowMonitor = _glxSetWindowMonitorNull,
        .windowFocused = _glxWindowFocusedNull,
        .windowIconified = _glxWindowIconifiedNull,
        .windowVisible = _glxWindowVisibleNull,
        .windowMaximized = _glxWindowMaximizedNull,
        .windowHovered = _glxWindowHoveredNull,
        .framebufferTransparent = _glxFramebufferTransparentNull,
        .getWindowOpacity = _glxGetWindowOpacityNull,
        .setWindowResizable = _glxSetWindowResizableNull,
        .setWindowDecorated = _glxSetWindowDecoratedNull,
        .setWindowFloating = _glxSetWindowFloatingNull,
        .setWindowOpacity = _glxSetWindowOpacityNull,
        .setWindowMousePassthrough = _glxSetWindowMousePassthroughNull,
        .pollEvents = _glxPollEventsNull,
        .waitEvents = _glxWaitEventsNull,
        .waitEventsTimeout = _glxWaitEventsTimeoutNull,
        .postEmptyEvent = _glxPostEmptyEventNull,
        .getEGLPlatform = _glxGetEGLPlatformNull,
        .getEGLNativeDisplay = _glxGetEGLNativeDisplayNull,
        .getEGLNativeWindow = _glxGetEGLNativeWindowNull,
        .getRequiredInstanceExtensions = _glxGetRequiredInstanceExtensionsNull,
        .getPhysicalDevicePresentationSupport = _glxGetPhysicalDevicePresentationSupportNull,
        .createWindowSurface = _glxCreateWindowSurfaceNull
    };

    *platform = null;
    return GLX_TRUE;
}

int _glxInitNull(void)
{
    int scancode;

    memset(_glx.null.keycodes, -1, sizeof(_glx.null.keycodes));
    memset(_glx.null.scancodes, -1, sizeof(_glx.null.scancodes));

    _glx.null.keycodes[GLX_NULL_SC_SPACE]         = GLX_KEY_SPACE;
    _glx.null.keycodes[GLX_NULL_SC_APOSTROPHE]    = GLX_KEY_APOSTROPHE;
    _glx.null.keycodes[GLX_NULL_SC_COMMA]         = GLX_KEY_COMMA;
    _glx.null.keycodes[GLX_NULL_SC_MINUS]         = GLX_KEY_MINUS;
    _glx.null.keycodes[GLX_NULL_SC_PERIOD]        = GLX_KEY_PERIOD;
    _glx.null.keycodes[GLX_NULL_SC_SLASH]         = GLX_KEY_SLASH;
    _glx.null.keycodes[GLX_NULL_SC_0]             = GLX_KEY_0;
    _glx.null.keycodes[GLX_NULL_SC_1]             = GLX_KEY_1;
    _glx.null.keycodes[GLX_NULL_SC_2]             = GLX_KEY_2;
    _glx.null.keycodes[GLX_NULL_SC_3]             = GLX_KEY_3;
    _glx.null.keycodes[GLX_NULL_SC_4]             = GLX_KEY_4;
    _glx.null.keycodes[GLX_NULL_SC_5]             = GLX_KEY_5;
    _glx.null.keycodes[GLX_NULL_SC_6]             = GLX_KEY_6;
    _glx.null.keycodes[GLX_NULL_SC_7]             = GLX_KEY_7;
    _glx.null.keycodes[GLX_NULL_SC_8]             = GLX_KEY_8;
    _glx.null.keycodes[GLX_NULL_SC_9]             = GLX_KEY_9;
    _glx.null.keycodes[GLX_NULL_SC_SEMICOLON]     = GLX_KEY_SEMICOLON;
    _glx.null.keycodes[GLX_NULL_SC_EQUAL]         = GLX_KEY_EQUAL;
    _glx.null.keycodes[GLX_NULL_SC_A]             = GLX_KEY_A;
    _glx.null.keycodes[GLX_NULL_SC_B]             = GLX_KEY_B;
    _glx.null.keycodes[GLX_NULL_SC_C]             = GLX_KEY_C;
    _glx.null.keycodes[GLX_NULL_SC_D]             = GLX_KEY_D;
    _glx.null.keycodes[GLX_NULL_SC_E]             = GLX_KEY_E;
    _glx.null.keycodes[GLX_NULL_SC_F]             = GLX_KEY_F;
    _glx.null.keycodes[GLX_NULL_SC_G]             = GLX_KEY_G;
    _glx.null.keycodes[GLX_NULL_SC_H]             = GLX_KEY_H;
    _glx.null.keycodes[GLX_NULL_SC_I]             = GLX_KEY_I;
    _glx.null.keycodes[GLX_NULL_SC_J]             = GLX_KEY_J;
    _glx.null.keycodes[GLX_NULL_SC_K]             = GLX_KEY_K;
    _glx.null.keycodes[GLX_NULL_SC_L]             = GLX_KEY_L;
    _glx.null.keycodes[GLX_NULL_SC_M]             = GLX_KEY_M;
    _glx.null.keycodes[GLX_NULL_SC_N]             = GLX_KEY_N;
    _glx.null.keycodes[GLX_NULL_SC_O]             = GLX_KEY_O;
    _glx.null.keycodes[GLX_NULL_SC_P]             = GLX_KEY_P;
    _glx.null.keycodes[GLX_NULL_SC_Q]             = GLX_KEY_Q;
    _glx.null.keycodes[GLX_NULL_SC_R]             = GLX_KEY_R;
    _glx.null.keycodes[GLX_NULL_SC_S]             = GLX_KEY_S;
    _glx.null.keycodes[GLX_NULL_SC_T]             = GLX_KEY_T;
    _glx.null.keycodes[GLX_NULL_SC_U]             = GLX_KEY_U;
    _glx.null.keycodes[GLX_NULL_SC_V]             = GLX_KEY_V;
    _glx.null.keycodes[GLX_NULL_SC_W]             = GLX_KEY_W;
    _glx.null.keycodes[GLX_NULL_SC_X]             = GLX_KEY_X;
    _glx.null.keycodes[GLX_NULL_SC_Y]             = GLX_KEY_Y;
    _glx.null.keycodes[GLX_NULL_SC_Z]             = GLX_KEY_Z;
    _glx.null.keycodes[GLX_NULL_SC_LEFT_BRACKET]  = GLX_KEY_LEFT_BRACKET;
    _glx.null.keycodes[GLX_NULL_SC_BACKSLASH]     = GLX_KEY_BACKSLASH;
    _glx.null.keycodes[GLX_NULL_SC_RIGHT_BRACKET] = GLX_KEY_RIGHT_BRACKET;
    _glx.null.keycodes[GLX_NULL_SC_GRAVE_ACCENT]  = GLX_KEY_GRAVE_ACCENT;
    _glx.null.keycodes[GLX_NULL_SC_WORLD_1]       = GLX_KEY_WORLD_1;
    _glx.null.keycodes[GLX_NULL_SC_WORLD_2]       = GLX_KEY_WORLD_2;
    _glx.null.keycodes[GLX_NULL_SC_ESCAPE]        = GLX_KEY_ESCAPE;
    _glx.null.keycodes[GLX_NULL_SC_ENTER]         = GLX_KEY_ENTER;
    _glx.null.keycodes[GLX_NULL_SC_TAB]           = GLX_KEY_TAB;
    _glx.null.keycodes[GLX_NULL_SC_BACKSPACE]     = GLX_KEY_BACKSPACE;
    _glx.null.keycodes[GLX_NULL_SC_INSERT]        = GLX_KEY_INSERT;
    _glx.null.keycodes[GLX_NULL_SC_DELETE]        = GLX_KEY_DELETE;
    _glx.null.keycodes[GLX_NULL_SC_RIGHT]         = GLX_KEY_RIGHT;
    _glx.null.keycodes[GLX_NULL_SC_LEFT]          = GLX_KEY_LEFT;
    _glx.null.keycodes[GLX_NULL_SC_DOWN]          = GLX_KEY_DOWN;
    _glx.null.keycodes[GLX_NULL_SC_UP]            = GLX_KEY_UP;
    _glx.null.keycodes[GLX_NULL_SC_PAGE_UP]       = GLX_KEY_PAGE_UP;
    _glx.null.keycodes[GLX_NULL_SC_PAGE_DOWN]     = GLX_KEY_PAGE_DOWN;
    _glx.null.keycodes[GLX_NULL_SC_HOME]          = GLX_KEY_HOME;
    _glx.null.keycodes[GLX_NULL_SC_END]           = GLX_KEY_END;
    _glx.null.keycodes[GLX_NULL_SC_CAPS_LOCK]     = GLX_KEY_CAPS_LOCK;
    _glx.null.keycodes[GLX_NULL_SC_SCROLL_LOCK]   = GLX_KEY_SCROLL_LOCK;
    _glx.null.keycodes[GLX_NULL_SC_NUM_LOCK]      = GLX_KEY_NUM_LOCK;
    _glx.null.keycodes[GLX_NULL_SC_PRINT_SCREEN]  = GLX_KEY_PRINT_SCREEN;
    _glx.null.keycodes[GLX_NULL_SC_PAUSE]         = GLX_KEY_PAUSE;
    _glx.null.keycodes[GLX_NULL_SC_F1]            = GLX_KEY_F1;
    _glx.null.keycodes[GLX_NULL_SC_F2]            = GLX_KEY_F2;
    _glx.null.keycodes[GLX_NULL_SC_F3]            = GLX_KEY_F3;
    _glx.null.keycodes[GLX_NULL_SC_F4]            = GLX_KEY_F4;
    _glx.null.keycodes[GLX_NULL_SC_F5]            = GLX_KEY_F5;
    _glx.null.keycodes[GLX_NULL_SC_F6]            = GLX_KEY_F6;
    _glx.null.keycodes[GLX_NULL_SC_F7]            = GLX_KEY_F7;
    _glx.null.keycodes[GLX_NULL_SC_F8]            = GLX_KEY_F8;
    _glx.null.keycodes[GLX_NULL_SC_F9]            = GLX_KEY_F9;
    _glx.null.keycodes[GLX_NULL_SC_F10]           = GLX_KEY_F10;
    _glx.null.keycodes[GLX_NULL_SC_F11]           = GLX_KEY_F11;
    _glx.null.keycodes[GLX_NULL_SC_F12]           = GLX_KEY_F12;
    _glx.null.keycodes[GLX_NULL_SC_F13]           = GLX_KEY_F13;
    _glx.null.keycodes[GLX_NULL_SC_F14]           = GLX_KEY_F14;
    _glx.null.keycodes[GLX_NULL_SC_F15]           = GLX_KEY_F15;
    _glx.null.keycodes[GLX_NULL_SC_F16]           = GLX_KEY_F16;
    _glx.null.keycodes[GLX_NULL_SC_F17]           = GLX_KEY_F17;
    _glx.null.keycodes[GLX_NULL_SC_F18]           = GLX_KEY_F18;
    _glx.null.keycodes[GLX_NULL_SC_F19]           = GLX_KEY_F19;
    _glx.null.keycodes[GLX_NULL_SC_F20]           = GLX_KEY_F20;
    _glx.null.keycodes[GLX_NULL_SC_F21]           = GLX_KEY_F21;
    _glx.null.keycodes[GLX_NULL_SC_F22]           = GLX_KEY_F22;
    _glx.null.keycodes[GLX_NULL_SC_F23]           = GLX_KEY_F23;
    _glx.null.keycodes[GLX_NULL_SC_F24]           = GLX_KEY_F24;
    _glx.null.keycodes[GLX_NULL_SC_F25]           = GLX_KEY_F25;
    _glx.null.keycodes[GLX_NULL_SC_KP_0]          = GLX_KEY_KP_0;
    _glx.null.keycodes[GLX_NULL_SC_KP_1]          = GLX_KEY_KP_1;
    _glx.null.keycodes[GLX_NULL_SC_KP_2]          = GLX_KEY_KP_2;
    _glx.null.keycodes[GLX_NULL_SC_KP_3]          = GLX_KEY_KP_3;
    _glx.null.keycodes[GLX_NULL_SC_KP_4]          = GLX_KEY_KP_4;
    _glx.null.keycodes[GLX_NULL_SC_KP_5]          = GLX_KEY_KP_5;
    _glx.null.keycodes[GLX_NULL_SC_KP_6]          = GLX_KEY_KP_6;
    _glx.null.keycodes[GLX_NULL_SC_KP_7]          = GLX_KEY_KP_7;
    _glx.null.keycodes[GLX_NULL_SC_KP_8]          = GLX_KEY_KP_8;
    _glx.null.keycodes[GLX_NULL_SC_KP_9]          = GLX_KEY_KP_9;
    _glx.null.keycodes[GLX_NULL_SC_KP_DECIMAL]    = GLX_KEY_KP_DECIMAL;
    _glx.null.keycodes[GLX_NULL_SC_KP_DIVIDE]     = GLX_KEY_KP_DIVIDE;
    _glx.null.keycodes[GLX_NULL_SC_KP_MULTIPLY]   = GLX_KEY_KP_MULTIPLY;
    _glx.null.keycodes[GLX_NULL_SC_KP_SUBTRACT]   = GLX_KEY_KP_SUBTRACT;
    _glx.null.keycodes[GLX_NULL_SC_KP_ADD]        = GLX_KEY_KP_ADD;
    _glx.null.keycodes[GLX_NULL_SC_KP_ENTER]      = GLX_KEY_KP_ENTER;
    _glx.null.keycodes[GLX_NULL_SC_KP_EQUAL]      = GLX_KEY_KP_EQUAL;
    _glx.null.keycodes[GLX_NULL_SC_LEFT_SHIFT]    = GLX_KEY_LEFT_SHIFT;
    _glx.null.keycodes[GLX_NULL_SC_LEFT_CONTROL]  = GLX_KEY_LEFT_CONTROL;
    _glx.null.keycodes[GLX_NULL_SC_LEFT_ALT]      = GLX_KEY_LEFT_ALT;
    _glx.null.keycodes[GLX_NULL_SC_LEFT_SUPER]    = GLX_KEY_LEFT_SUPER;
    _glx.null.keycodes[GLX_NULL_SC_RIGHT_SHIFT]   = GLX_KEY_RIGHT_SHIFT;
    _glx.null.keycodes[GLX_NULL_SC_RIGHT_CONTROL] = GLX_KEY_RIGHT_CONTROL;
    _glx.null.keycodes[GLX_NULL_SC_RIGHT_ALT]     = GLX_KEY_RIGHT_ALT;
    _glx.null.keycodes[GLX_NULL_SC_RIGHT_SUPER]   = GLX_KEY_RIGHT_SUPER;
    _glx.null.keycodes[GLX_NULL_SC_MENU]          = GLX_KEY_MENU;

    for (scancode = GLX_NULL_SC_FIRST;  scancode < GLX_NULL_SC_LAST;  scancode++)
    {
        if (_glx.null.keycodes[scancode] > 0)
            _glx.null.scancodes[_glx.null.keycodes[scancode]] = scancode;
    }

    _glxPollMonitorsNull();
    return GLX_TRUE;
}

void _glxTerminateNull(void)
{
    free(_glx.null.clipboardString);
    _glxTerminateOSMesa();
    _glxTerminateEGL();
    memset(&_glx.null, 0, sizeof(_glx.null));
}

