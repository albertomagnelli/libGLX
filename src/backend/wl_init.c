//========================================================================
// GLX 3.6 Wayland - www.glx.org
//------------------------------------------------------------------------
// Copyright (c) 2014 Jonas Ådahl <jadahl@gmail.com>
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

#if defined(_GLX_WAYLAND)

#include <errno.h>
#include <limits.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/timerfd.h>
#include <unistd.h>
#include <time.h>
#include <assert.h>

#include "wayland-client-protocol.h"
#include "xdg-shell-client-protocol.h"
#include "xdg-decoration-unstable-v1-client-protocol.h"
#include "viewporter-client-protocol.h"
#include "relative-pointer-unstable-v1-client-protocol.h"
#include "pointer-constraints-unstable-v1-client-protocol.h"
#include "fractional-scale-v1-client-protocol.h"
#include "xdg-activation-v1-client-protocol.h"
#include "idle-inhibit-unstable-v1-client-protocol.h"

// NOTE: Versions of wayland-scanner prior to 1.17.91 named every global array of
//       wl_interface pointers 'types', making it impossible to combine several unmodified
//       private-code files into a single compilation unit
// HACK: We override this name with a macro for each file, allowing them to coexist

#define types _glx_wayland_types
#include "wayland-client-protocol-code.h"
#undef types

#define types _glx_xdg_shell_types
#include "xdg-shell-client-protocol-code.h"
#undef types

#define types _glx_xdg_decoration_types
#include "xdg-decoration-unstable-v1-client-protocol-code.h"
#undef types

#define types _glx_viewporter_types
#include "viewporter-client-protocol-code.h"
#undef types

#define types _glx_relative_pointer_types
#include "relative-pointer-unstable-v1-client-protocol-code.h"
#undef types

#define types _glx_pointer_constraints_types
#include "pointer-constraints-unstable-v1-client-protocol-code.h"
#undef types

#define types _glx_fractional_scale_types
#include "fractional-scale-v1-client-protocol-code.h"
#undef types

#define types _glx_xdg_activation_types
#include "xdg-activation-v1-client-protocol-code.h"
#undef types

#define types _glx_idle_inhibit_types
#include "idle-inhibit-unstable-v1-client-protocol-code.h"
#undef types

static void wmBaseHandlePing(void* userData,
                             struct xdg_wm_base* wmBase,
                             uint32_t serial)
{
    xdg_wm_base_pong(wmBase, serial);
}

static const struct xdg_wm_base_listener wmBaseListener =
{
    wmBaseHandlePing
};

static void registryHandleGlobal(void* userData,
                                 struct wl_registry* registry,
                                 uint32_t name,
                                 const char* interface,
                                 uint32_t version)
{
    if (strcmp(interface, "wl_compositor") == 0)
    {
        _glx.wl.compositor =
            wl_registry_bind(registry, name, &wl_compositor_interface,
                             _glx_min(3, version));
    }
    else if (strcmp(interface, "wl_subcompositor") == 0)
    {
        _glx.wl.subcompositor =
            wl_registry_bind(registry, name, &wl_subcompositor_interface, 1);
    }
    else if (strcmp(interface, "wl_shm") == 0)
    {
        _glx.wl.shm =
            wl_registry_bind(registry, name, &wl_shm_interface, 1);
    }
    else if (strcmp(interface, "wl_output") == 0)
    {
        _glxAddOutputWayland(name, version);
    }
    else if (strcmp(interface, "wl_seat") == 0)
    {
        if (!_glx.wl.seat)
        {
            _glx.wl.seat =
                wl_registry_bind(registry, name, &wl_seat_interface,
                                 _glx_min(8, version));
            _glxAddSeatListenerWayland(_glx.wl.seat);
        }
    }
    else if (strcmp(interface, "wl_data_device_manager") == 0)
    {
        if (!_glx.wl.dataDeviceManager)
        {
            _glx.wl.dataDeviceManager =
                wl_registry_bind(registry, name,
                                 &wl_data_device_manager_interface, 1);
        }
    }
    else if (strcmp(interface, "xdg_wm_base") == 0)
    {
        _glx.wl.wmBase =
            wl_registry_bind(registry, name, &xdg_wm_base_interface, 1);
        xdg_wm_base_add_listener(_glx.wl.wmBase, &wmBaseListener, NULL);
    }
    else if (strcmp(interface, "zxdg_decoration_manager_v1") == 0)
    {
        _glx.wl.decorationManager =
            wl_registry_bind(registry, name,
                             &zxdg_decoration_manager_v1_interface,
                             1);
    }
    else if (strcmp(interface, "wp_viewporter") == 0)
    {
        _glx.wl.viewporter =
            wl_registry_bind(registry, name, &wp_viewporter_interface, 1);
    }
    else if (strcmp(interface, "zwp_relative_pointer_manager_v1") == 0)
    {
        _glx.wl.relativePointerManager =
            wl_registry_bind(registry, name,
                             &zwp_relative_pointer_manager_v1_interface,
                             1);
    }
    else if (strcmp(interface, "zwp_pointer_constraints_v1") == 0)
    {
        _glx.wl.pointerConstraints =
            wl_registry_bind(registry, name,
                             &zwp_pointer_constraints_v1_interface,
                             1);
    }
    else if (strcmp(interface, "zwp_idle_inhibit_manager_v1") == 0)
    {
        _glx.wl.idleInhibitManager =
            wl_registry_bind(registry, name,
                             &zwp_idle_inhibit_manager_v1_interface,
                             1);
    }
    else if (strcmp(interface, "xdg_activation_v1") == 0)
    {
        _glx.wl.activationManager =
            wl_registry_bind(registry, name,
                             &xdg_activation_v1_interface,
                             1);
    }
    else if (strcmp(interface, "wp_fractional_scale_manager_v1") == 0)
    {
        _glx.wl.fractionalScaleManager =
            wl_registry_bind(registry, name,
                             &wp_fractional_scale_manager_v1_interface,
                             1);
    }
}

static void registryHandleGlobalRemove(void* userData,
                                       struct wl_registry* registry,
                                       uint32_t name)
{
    for (int i = 0; i < _glx.monitorCount; ++i)
    {
        _GLXmonitor* monitor = _glx.monitors[i];
        if (monitor->wl.name == name)
        {
            _glxInputMonitor(monitor, GLX_DISCONNECTED, 0);
            return;
        }
    }
}


static const struct wl_registry_listener registryListener =
{
    registryHandleGlobal,
    registryHandleGlobalRemove
};

void libdecorHandleError(struct libdecor* context,
                         enum libdecor_error error,
                         const char* message)
{
    _glxInputError(GLX_PLATFORM_ERROR,
                    "Wayland: libdecor error %u: %s",
                    error, message);
}

static const struct libdecor_interface libdecorInterface =
{
    libdecorHandleError
};

static void libdecorReadyCallback(void* userData,
                                  struct wl_callback* callback,
                                  uint32_t time)
{
    _glx.wl.libdecor.ready = GLX_TRUE;
    wl_callback_destroy(callback);
}

static const struct wl_callback_listener libdecorReadyListener =
{
    libdecorReadyCallback
};

// Create key code translation tables
//
static void createKeyTables(void)
{
    memset(_glx.wl.keycodes, -1, sizeof(_glx.wl.keycodes));
    memset(_glx.wl.scancodes, -1, sizeof(_glx.wl.scancodes));

    _glx.wl.keycodes[KEY_GRAVE]      = GLX_KEY_GRAVE_ACCENT;
    _glx.wl.keycodes[KEY_1]          = GLX_KEY_1;
    _glx.wl.keycodes[KEY_2]          = GLX_KEY_2;
    _glx.wl.keycodes[KEY_3]          = GLX_KEY_3;
    _glx.wl.keycodes[KEY_4]          = GLX_KEY_4;
    _glx.wl.keycodes[KEY_5]          = GLX_KEY_5;
    _glx.wl.keycodes[KEY_6]          = GLX_KEY_6;
    _glx.wl.keycodes[KEY_7]          = GLX_KEY_7;
    _glx.wl.keycodes[KEY_8]          = GLX_KEY_8;
    _glx.wl.keycodes[KEY_9]          = GLX_KEY_9;
    _glx.wl.keycodes[KEY_0]          = GLX_KEY_0;
    _glx.wl.keycodes[KEY_SPACE]      = GLX_KEY_SPACE;
    _glx.wl.keycodes[KEY_MINUS]      = GLX_KEY_MINUS;
    _glx.wl.keycodes[KEY_EQUAL]      = GLX_KEY_EQUAL;
    _glx.wl.keycodes[KEY_Q]          = GLX_KEY_Q;
    _glx.wl.keycodes[KEY_W]          = GLX_KEY_W;
    _glx.wl.keycodes[KEY_E]          = GLX_KEY_E;
    _glx.wl.keycodes[KEY_R]          = GLX_KEY_R;
    _glx.wl.keycodes[KEY_T]          = GLX_KEY_T;
    _glx.wl.keycodes[KEY_Y]          = GLX_KEY_Y;
    _glx.wl.keycodes[KEY_U]          = GLX_KEY_U;
    _glx.wl.keycodes[KEY_I]          = GLX_KEY_I;
    _glx.wl.keycodes[KEY_O]          = GLX_KEY_O;
    _glx.wl.keycodes[KEY_P]          = GLX_KEY_P;
    _glx.wl.keycodes[KEY_LEFTBRACE]  = GLX_KEY_LEFT_BRACKET;
    _glx.wl.keycodes[KEY_RIGHTBRACE] = GLX_KEY_RIGHT_BRACKET;
    _glx.wl.keycodes[KEY_A]          = GLX_KEY_A;
    _glx.wl.keycodes[KEY_S]          = GLX_KEY_S;
    _glx.wl.keycodes[KEY_D]          = GLX_KEY_D;
    _glx.wl.keycodes[KEY_F]          = GLX_KEY_F;
    _glx.wl.keycodes[KEY_G]          = GLX_KEY_G;
    _glx.wl.keycodes[KEY_H]          = GLX_KEY_H;
    _glx.wl.keycodes[KEY_J]          = GLX_KEY_J;
    _glx.wl.keycodes[KEY_K]          = GLX_KEY_K;
    _glx.wl.keycodes[KEY_L]          = GLX_KEY_L;
    _glx.wl.keycodes[KEY_SEMICOLON]  = GLX_KEY_SEMICOLON;
    _glx.wl.keycodes[KEY_APOSTROPHE] = GLX_KEY_APOSTROPHE;
    _glx.wl.keycodes[KEY_Z]          = GLX_KEY_Z;
    _glx.wl.keycodes[KEY_X]          = GLX_KEY_X;
    _glx.wl.keycodes[KEY_C]          = GLX_KEY_C;
    _glx.wl.keycodes[KEY_V]          = GLX_KEY_V;
    _glx.wl.keycodes[KEY_B]          = GLX_KEY_B;
    _glx.wl.keycodes[KEY_N]          = GLX_KEY_N;
    _glx.wl.keycodes[KEY_M]          = GLX_KEY_M;
    _glx.wl.keycodes[KEY_COMMA]      = GLX_KEY_COMMA;
    _glx.wl.keycodes[KEY_DOT]        = GLX_KEY_PERIOD;
    _glx.wl.keycodes[KEY_SLASH]      = GLX_KEY_SLASH;
    _glx.wl.keycodes[KEY_BACKSLASH]  = GLX_KEY_BACKSLASH;
    _glx.wl.keycodes[KEY_ESC]        = GLX_KEY_ESCAPE;
    _glx.wl.keycodes[KEY_TAB]        = GLX_KEY_TAB;
    _glx.wl.keycodes[KEY_LEFTSHIFT]  = GLX_KEY_LEFT_SHIFT;
    _glx.wl.keycodes[KEY_RIGHTSHIFT] = GLX_KEY_RIGHT_SHIFT;
    _glx.wl.keycodes[KEY_LEFTCTRL]   = GLX_KEY_LEFT_CONTROL;
    _glx.wl.keycodes[KEY_RIGHTCTRL]  = GLX_KEY_RIGHT_CONTROL;
    _glx.wl.keycodes[KEY_LEFTALT]    = GLX_KEY_LEFT_ALT;
    _glx.wl.keycodes[KEY_RIGHTALT]   = GLX_KEY_RIGHT_ALT;
    _glx.wl.keycodes[KEY_LEFTMETA]   = GLX_KEY_LEFT_SUPER;
    _glx.wl.keycodes[KEY_RIGHTMETA]  = GLX_KEY_RIGHT_SUPER;
    _glx.wl.keycodes[KEY_COMPOSE]    = GLX_KEY_MENU;
    _glx.wl.keycodes[KEY_NUMLOCK]    = GLX_KEY_NUM_LOCK;
    _glx.wl.keycodes[KEY_CAPSLOCK]   = GLX_KEY_CAPS_LOCK;
    _glx.wl.keycodes[KEY_PRINT]      = GLX_KEY_PRINT_SCREEN;
    _glx.wl.keycodes[KEY_SCROLLLOCK] = GLX_KEY_SCROLL_LOCK;
    _glx.wl.keycodes[KEY_PAUSE]      = GLX_KEY_PAUSE;
    _glx.wl.keycodes[KEY_DELETE]     = GLX_KEY_DELETE;
    _glx.wl.keycodes[KEY_BACKSPACE]  = GLX_KEY_BACKSPACE;
    _glx.wl.keycodes[KEY_ENTER]      = GLX_KEY_ENTER;
    _glx.wl.keycodes[KEY_HOME]       = GLX_KEY_HOME;
    _glx.wl.keycodes[KEY_END]        = GLX_KEY_END;
    _glx.wl.keycodes[KEY_PAGEUP]     = GLX_KEY_PAGE_UP;
    _glx.wl.keycodes[KEY_PAGEDOWN]   = GLX_KEY_PAGE_DOWN;
    _glx.wl.keycodes[KEY_INSERT]     = GLX_KEY_INSERT;
    _glx.wl.keycodes[KEY_LEFT]       = GLX_KEY_LEFT;
    _glx.wl.keycodes[KEY_RIGHT]      = GLX_KEY_RIGHT;
    _glx.wl.keycodes[KEY_DOWN]       = GLX_KEY_DOWN;
    _glx.wl.keycodes[KEY_UP]         = GLX_KEY_UP;
    _glx.wl.keycodes[KEY_F1]         = GLX_KEY_F1;
    _glx.wl.keycodes[KEY_F2]         = GLX_KEY_F2;
    _glx.wl.keycodes[KEY_F3]         = GLX_KEY_F3;
    _glx.wl.keycodes[KEY_F4]         = GLX_KEY_F4;
    _glx.wl.keycodes[KEY_F5]         = GLX_KEY_F5;
    _glx.wl.keycodes[KEY_F6]         = GLX_KEY_F6;
    _glx.wl.keycodes[KEY_F7]         = GLX_KEY_F7;
    _glx.wl.keycodes[KEY_F8]         = GLX_KEY_F8;
    _glx.wl.keycodes[KEY_F9]         = GLX_KEY_F9;
    _glx.wl.keycodes[KEY_F10]        = GLX_KEY_F10;
    _glx.wl.keycodes[KEY_F11]        = GLX_KEY_F11;
    _glx.wl.keycodes[KEY_F12]        = GLX_KEY_F12;
    _glx.wl.keycodes[KEY_F13]        = GLX_KEY_F13;
    _glx.wl.keycodes[KEY_F14]        = GLX_KEY_F14;
    _glx.wl.keycodes[KEY_F15]        = GLX_KEY_F15;
    _glx.wl.keycodes[KEY_F16]        = GLX_KEY_F16;
    _glx.wl.keycodes[KEY_F17]        = GLX_KEY_F17;
    _glx.wl.keycodes[KEY_F18]        = GLX_KEY_F18;
    _glx.wl.keycodes[KEY_F19]        = GLX_KEY_F19;
    _glx.wl.keycodes[KEY_F20]        = GLX_KEY_F20;
    _glx.wl.keycodes[KEY_F21]        = GLX_KEY_F21;
    _glx.wl.keycodes[KEY_F22]        = GLX_KEY_F22;
    _glx.wl.keycodes[KEY_F23]        = GLX_KEY_F23;
    _glx.wl.keycodes[KEY_F24]        = GLX_KEY_F24;
    _glx.wl.keycodes[KEY_KPSLASH]    = GLX_KEY_KP_DIVIDE;
    _glx.wl.keycodes[KEY_KPASTERISK] = GLX_KEY_KP_MULTIPLY;
    _glx.wl.keycodes[KEY_KPMINUS]    = GLX_KEY_KP_SUBTRACT;
    _glx.wl.keycodes[KEY_KPPLUS]     = GLX_KEY_KP_ADD;
    _glx.wl.keycodes[KEY_KP0]        = GLX_KEY_KP_0;
    _glx.wl.keycodes[KEY_KP1]        = GLX_KEY_KP_1;
    _glx.wl.keycodes[KEY_KP2]        = GLX_KEY_KP_2;
    _glx.wl.keycodes[KEY_KP3]        = GLX_KEY_KP_3;
    _glx.wl.keycodes[KEY_KP4]        = GLX_KEY_KP_4;
    _glx.wl.keycodes[KEY_KP5]        = GLX_KEY_KP_5;
    _glx.wl.keycodes[KEY_KP6]        = GLX_KEY_KP_6;
    _glx.wl.keycodes[KEY_KP7]        = GLX_KEY_KP_7;
    _glx.wl.keycodes[KEY_KP8]        = GLX_KEY_KP_8;
    _glx.wl.keycodes[KEY_KP9]        = GLX_KEY_KP_9;
    _glx.wl.keycodes[KEY_KPDOT]      = GLX_KEY_KP_DECIMAL;
    _glx.wl.keycodes[KEY_KPEQUAL]    = GLX_KEY_KP_EQUAL;
    _glx.wl.keycodes[KEY_KPENTER]    = GLX_KEY_KP_ENTER;
    _glx.wl.keycodes[KEY_102ND]      = GLX_KEY_WORLD_2;

    for (int scancode = 0;  scancode < 256;  scancode++)
    {
        if (_glx.wl.keycodes[scancode] > 0)
            _glx.wl.scancodes[_glx.wl.keycodes[scancode]] = scancode;
    }
}

static GLXbool loadCursorTheme(void)
{
    int cursorSize = 16;

    const char* sizeString = getenv("XCURSOR_SIZE");
    if (sizeString)
    {
        errno = 0;
        const long cursorSizeLong = strtol(sizeString, NULL, 10);
        if (errno == 0 && cursorSizeLong > 0 && cursorSizeLong < INT_MAX)
            cursorSize = (int) cursorSizeLong;
    }

    const char* themeName = getenv("XCURSOR_THEME");

    _glx.wl.cursorTheme = wl_cursor_theme_load(themeName, cursorSize, _glx.wl.shm);
    if (!_glx.wl.cursorTheme)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to load default cursor theme");
        return GLX_FALSE;
    }

    // If this happens to be NULL, we just fallback to the scale=1 version.
    _glx.wl.cursorThemeHiDPI =
        wl_cursor_theme_load(themeName, cursorSize * 2, _glx.wl.shm);

    _glx.wl.cursorSurface = wl_compositor_create_surface(_glx.wl.compositor);
    _glx.wl.cursorTimerfd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
    return GLX_TRUE;
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX platform API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxConnectWayland(int platformID, _GLXplatform* platform)
{
    const _GLXplatform wayland =
    {
        .platformID = GLX_PLATFORM_WAYLAND,
        .init = _glxInitWayland,
        .terminate = _glxTerminateWayland,
        .getCursorPos = _glxGetCursorPosWayland,
        .setCursorPos = _glxSetCursorPosWayland,
        .setCursorMode = _glxSetCursorModeWayland,
        .setRawMouseMotion = _glxSetRawMouseMotionWayland,
        .rawMouseMotionSupported = _glxRawMouseMotionSupportedWayland,
        .createCursor = _glxCreateCursorWayland,
        .createStandardCursor = _glxCreateStandardCursorWayland,
        .destroyCursor = _glxDestroyCursorWayland,
        .setCursor = _glxSetCursorWayland,
        .getScancodeName = _glxGetScancodeNameWayland,
        .getKeyScancode = _glxGetKeyScancodeWayland,
        .setClipboardString = _glxSetClipboardStringWayland,
        .getClipboardString = _glxGetClipboardStringWayland,
#if defined(GLX_BUILD_LINUX_JOYSTICK)
        .initJoysticks = _glxInitJoysticksLinux,
        .terminateJoysticks = _glxTerminateJoysticksLinux,
        .pollJoystick = _glxPollJoystickLinux,
        .getMappingName = _glxGetMappingNameLinux,
        .updateGamepadGUID = _glxUpdateGamepadGUIDLinux,
#else
        .initJoysticks = _glxInitJoysticksNull,
        .terminateJoysticks = _glxTerminateJoysticksNull,
        .pollJoystick = _glxPollJoystickNull,
        .getMappingName = _glxGetMappingNameNull,
        .updateGamepadGUID = _glxUpdateGamepadGUIDNull,
#endif
        .freeMonitor = _glxFreeMonitorWayland,
        .getMonitorPos = _glxGetMonitorPosWayland,
        .getMonitorContentScale = _glxGetMonitorContentScaleWayland,
        .getMonitorWorkarea = _glxGetMonitorWorkareaWayland,
        .getVideoModes = _glxGetVideoModesWayland,
        .getVideoMode = _glxGetVideoModeWayland,
        .getGammaRamp = _glxGetGammaRampWayland,
        .setGammaRamp = _glxSetGammaRampWayland,
        .createWindow = _glxCreateWindowWayland,
        .destroyWindow = _glxDestroyWindowWayland,
        .setWindowTitle = _glxSetWindowTitleWayland,
        .setWindowIcon = _glxSetWindowIconWayland,
        .getWindowPos = _glxGetWindowPosWayland,
        .setWindowPos = _glxSetWindowPosWayland,
        .getWindowSize = _glxGetWindowSizeWayland,
        .setWindowSize = _glxSetWindowSizeWayland,
        .setWindowSizeLimits = _glxSetWindowSizeLimitsWayland,
        .setWindowAspectRatio = _glxSetWindowAspectRatioWayland,
        .getFramebufferSize = _glxGetFramebufferSizeWayland,
        .getWindowFrameSize = _glxGetWindowFrameSizeWayland,
        .getWindowContentScale = _glxGetWindowContentScaleWayland,
        .iconifyWindow = _glxIconifyWindowWayland,
        .restoreWindow = _glxRestoreWindowWayland,
        .maximizeWindow = _glxMaximizeWindowWayland,
        .showWindow = _glxShowWindowWayland,
        .hideWindow = _glxHideWindowWayland,
        .requestWindowAttention = _glxRequestWindowAttentionWayland,
        .focusWindow = _glxFocusWindowWayland,
        .setWindowMonitor = _glxSetWindowMonitorWayland,
        .windowFocused = _glxWindowFocusedWayland,
        .windowIconified = _glxWindowIconifiedWayland,
        .windowVisible = _glxWindowVisibleWayland,
        .windowMaximized = _glxWindowMaximizedWayland,
        .windowHovered = _glxWindowHoveredWayland,
        .framebufferTransparent = _glxFramebufferTransparentWayland,
        .getWindowOpacity = _glxGetWindowOpacityWayland,
        .setWindowResizable = _glxSetWindowResizableWayland,
        .setWindowDecorated = _glxSetWindowDecoratedWayland,
        .setWindowFloating = _glxSetWindowFloatingWayland,
        .setWindowOpacity = _glxSetWindowOpacityWayland,
        .setWindowMousePassthrough = _glxSetWindowMousePassthroughWayland,
        .pollEvents = _glxPollEventsWayland,
        .waitEvents = _glxWaitEventsWayland,
        .waitEventsTimeout = _glxWaitEventsTimeoutWayland,
        .postEmptyEvent = _glxPostEmptyEventWayland,
        .getEGLPlatform = _glxGetEGLPlatformWayland,
        .getEGLNativeDisplay = _glxGetEGLNativeDisplayWayland,
        .getEGLNativeWindow = _glxGetEGLNativeWindowWayland,
        .getRequiredInstanceExtensions = _glxGetRequiredInstanceExtensionsWayland,
        .getPhysicalDevicePresentationSupport = _glxGetPhysicalDevicePresentationSupportWayland,
        .createWindowSurface = _glxCreateWindowSurfaceWayland
    };

    void* module = _glxPlatformLoadModule("libwayland-client.so.0");
    if (!module)
    {
        if (platformID == GLX_PLATFORM_WAYLAND)
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "Wayland: Failed to load libwayland-client");
        }

        return GLX_FALSE;
    }

    PFN_wl_display_connect wl_display_connect = (PFN_wl_display_connect)
        _glxPlatformGetModuleSymbol(module, "wl_display_connect");
    if (!wl_display_connect)
    {
        if (platformID == GLX_PLATFORM_WAYLAND)
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "Wayland: Failed to load libwayland-client entry point");
        }

        _glxPlatformFreeModule(module);
        return GLX_FALSE;
    }

    struct wl_display* display = wl_display_connect(NULL);
    if (!display)
    {
        if (platformID == GLX_PLATFORM_WAYLAND)
            _glxInputError(GLX_PLATFORM_ERROR, "Wayland: Failed to connect to display");

        _glxPlatformFreeModule(module);
        return GLX_FALSE;
    }

    _glx.wl.display = display;
    _glx.wl.client.handle = module;

    *platform = wayland;
    return GLX_TRUE;
}

int _glxInitWayland(void)
{
    // These must be set before any failure checks
    _glx.wl.keyRepeatTimerfd = -1;
    _glx.wl.cursorTimerfd = -1;

    _glx.wl.tag = glxGetVersionString();

    _glx.wl.client.display_flush = (PFN_wl_display_flush)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_display_flush");
    _glx.wl.client.display_cancel_read = (PFN_wl_display_cancel_read)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_display_cancel_read");
    _glx.wl.client.display_dispatch_pending = (PFN_wl_display_dispatch_pending)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_display_dispatch_pending");
    _glx.wl.client.display_read_events = (PFN_wl_display_read_events)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_display_read_events");
    _glx.wl.client.display_disconnect = (PFN_wl_display_disconnect)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_display_disconnect");
    _glx.wl.client.display_roundtrip = (PFN_wl_display_roundtrip)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_display_roundtrip");
    _glx.wl.client.display_get_fd = (PFN_wl_display_get_fd)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_display_get_fd");
    _glx.wl.client.display_prepare_read = (PFN_wl_display_prepare_read)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_display_prepare_read");
    _glx.wl.client.display_create_queue = (PFN_wl_display_create_queue)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_display_create_queue");
    _glx.wl.client.display_prepare_read_queue = (PFN_wl_display_prepare_read_queue)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_display_prepare_read_queue");
    _glx.wl.client.display_dispatch_queue_pending = (PFN_wl_display_dispatch_queue_pending)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_display_dispatch_queue_pending");
    _glx.wl.client.event_queue_destroy = (PFN_wl_event_queue_destroy)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_event_queue_destroy");
    _glx.wl.client.proxy_marshal = (PFN_wl_proxy_marshal)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_marshal");
    _glx.wl.client.proxy_add_listener = (PFN_wl_proxy_add_listener)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_add_listener");
    _glx.wl.client.proxy_destroy = (PFN_wl_proxy_destroy)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_destroy");
    _glx.wl.client.proxy_marshal_constructor = (PFN_wl_proxy_marshal_constructor)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_marshal_constructor");
    _glx.wl.client.proxy_marshal_constructor_versioned = (PFN_wl_proxy_marshal_constructor_versioned)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_marshal_constructor_versioned");
    _glx.wl.client.proxy_get_user_data = (PFN_wl_proxy_get_user_data)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_get_user_data");
    _glx.wl.client.proxy_set_user_data = (PFN_wl_proxy_set_user_data)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_set_user_data");
    _glx.wl.client.proxy_get_tag = (PFN_wl_proxy_get_tag)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_get_tag");
    _glx.wl.client.proxy_set_tag = (PFN_wl_proxy_set_tag)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_set_tag");
    _glx.wl.client.proxy_get_version = (PFN_wl_proxy_get_version)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_get_version");
    _glx.wl.client.proxy_marshal_flags = (PFN_wl_proxy_marshal_flags)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_marshal_flags");
    _glx.wl.client.proxy_create_wrapper = (PFN_wl_proxy_create_wrapper)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_create_wrapper");
    _glx.wl.client.proxy_wrapper_destroy = (PFN_wl_proxy_wrapper_destroy)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_wrapper_destroy");
    _glx.wl.client.proxy_set_queue = (PFN_wl_proxy_set_queue)
        _glxPlatformGetModuleSymbol(_glx.wl.client.handle, "wl_proxy_set_queue");

    if (!_glx.wl.client.display_flush ||
        !_glx.wl.client.display_cancel_read ||
        !_glx.wl.client.display_dispatch_pending ||
        !_glx.wl.client.display_read_events ||
        !_glx.wl.client.display_disconnect ||
        !_glx.wl.client.display_roundtrip ||
        !_glx.wl.client.display_get_fd ||
        !_glx.wl.client.display_prepare_read ||
        !_glx.wl.client.display_create_queue ||
        !_glx.wl.client.display_prepare_read_queue ||
        !_glx.wl.client.display_dispatch_queue_pending ||
        !_glx.wl.client.event_queue_destroy ||
        !_glx.wl.client.proxy_marshal ||
        !_glx.wl.client.proxy_add_listener ||
        !_glx.wl.client.proxy_destroy ||
        !_glx.wl.client.proxy_marshal_constructor ||
        !_glx.wl.client.proxy_marshal_constructor_versioned ||
        !_glx.wl.client.proxy_get_user_data ||
        !_glx.wl.client.proxy_set_user_data ||
        !_glx.wl.client.proxy_get_tag ||
        !_glx.wl.client.proxy_set_tag ||
        !_glx.wl.client.proxy_create_wrapper ||
        !_glx.wl.client.proxy_wrapper_destroy ||
        !_glx.wl.client.proxy_set_queue)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to load libwayland-client entry point");
        return GLX_FALSE;
    }

    _glx.wl.cursor.handle = _glxPlatformLoadModule("libwayland-cursor.so.0");
    if (!_glx.wl.cursor.handle)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to load libwayland-cursor");
        return GLX_FALSE;
    }

    _glx.wl.cursor.theme_load = (PFN_wl_cursor_theme_load)
        _glxPlatformGetModuleSymbol(_glx.wl.cursor.handle, "wl_cursor_theme_load");
    _glx.wl.cursor.theme_destroy = (PFN_wl_cursor_theme_destroy)
        _glxPlatformGetModuleSymbol(_glx.wl.cursor.handle, "wl_cursor_theme_destroy");
    _glx.wl.cursor.theme_get_cursor = (PFN_wl_cursor_theme_get_cursor)
        _glxPlatformGetModuleSymbol(_glx.wl.cursor.handle, "wl_cursor_theme_get_cursor");
    _glx.wl.cursor.image_get_buffer = (PFN_wl_cursor_image_get_buffer)
        _glxPlatformGetModuleSymbol(_glx.wl.cursor.handle, "wl_cursor_image_get_buffer");

    _glx.wl.egl.handle = _glxPlatformLoadModule("libwayland-egl.so.1");
    if (!_glx.wl.egl.handle)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to load libwayland-egl");
        return GLX_FALSE;
    }

    _glx.wl.egl.window_create = (PFN_wl_egl_window_create)
        _glxPlatformGetModuleSymbol(_glx.wl.egl.handle, "wl_egl_window_create");
    _glx.wl.egl.window_destroy = (PFN_wl_egl_window_destroy)
        _glxPlatformGetModuleSymbol(_glx.wl.egl.handle, "wl_egl_window_destroy");
    _glx.wl.egl.window_resize = (PFN_wl_egl_window_resize)
        _glxPlatformGetModuleSymbol(_glx.wl.egl.handle, "wl_egl_window_resize");

    _glx.wl.xkb.handle = _glxPlatformLoadModule("libxkbcommon.so.0");
    if (!_glx.wl.xkb.handle)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to load libxkbcommon");
        return GLX_FALSE;
    }

    _glx.wl.xkb.context_new = (PFN_xkb_context_new)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_context_new");
    _glx.wl.xkb.context_unref = (PFN_xkb_context_unref)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_context_unref");
    _glx.wl.xkb.keymap_new_from_string = (PFN_xkb_keymap_new_from_string)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_keymap_new_from_string");
    _glx.wl.xkb.keymap_unref = (PFN_xkb_keymap_unref)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_keymap_unref");
    _glx.wl.xkb.keymap_mod_get_index = (PFN_xkb_keymap_mod_get_index)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_keymap_mod_get_index");
    _glx.wl.xkb.keymap_key_repeats = (PFN_xkb_keymap_key_repeats)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_keymap_key_repeats");
    _glx.wl.xkb.keymap_key_get_syms_by_level = (PFN_xkb_keymap_key_get_syms_by_level)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_keymap_key_get_syms_by_level");
    _glx.wl.xkb.state_new = (PFN_xkb_state_new)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_state_new");
    _glx.wl.xkb.state_unref = (PFN_xkb_state_unref)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_state_unref");
    _glx.wl.xkb.state_key_get_syms = (PFN_xkb_state_key_get_syms)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_state_key_get_syms");
    _glx.wl.xkb.state_update_mask = (PFN_xkb_state_update_mask)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_state_update_mask");
    _glx.wl.xkb.state_key_get_layout = (PFN_xkb_state_key_get_layout)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_state_key_get_layout");
    _glx.wl.xkb.state_mod_index_is_active = (PFN_xkb_state_mod_index_is_active)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_state_mod_index_is_active");
    _glx.wl.xkb.compose_table_new_from_locale = (PFN_xkb_compose_table_new_from_locale)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_compose_table_new_from_locale");
    _glx.wl.xkb.compose_table_unref = (PFN_xkb_compose_table_unref)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_compose_table_unref");
    _glx.wl.xkb.compose_state_new = (PFN_xkb_compose_state_new)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_compose_state_new");
    _glx.wl.xkb.compose_state_unref = (PFN_xkb_compose_state_unref)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_compose_state_unref");
    _glx.wl.xkb.compose_state_feed = (PFN_xkb_compose_state_feed)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_compose_state_feed");
    _glx.wl.xkb.compose_state_get_status = (PFN_xkb_compose_state_get_status)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_compose_state_get_status");
    _glx.wl.xkb.compose_state_get_one_sym = (PFN_xkb_compose_state_get_one_sym)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_compose_state_get_one_sym");
    _glx.wl.xkb.keysym_to_utf32 = (PFN_xkb_keysym_to_utf32)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_keysym_to_utf32");
    _glx.wl.xkb.keysym_to_utf8 = (PFN_xkb_keysym_to_utf8)
        _glxPlatformGetModuleSymbol(_glx.wl.xkb.handle, "xkb_keysym_to_utf8");

    if (!_glx.wl.xkb.context_new ||
        !_glx.wl.xkb.context_unref ||
        !_glx.wl.xkb.keymap_new_from_string ||
        !_glx.wl.xkb.keymap_unref ||
        !_glx.wl.xkb.keymap_mod_get_index ||
        !_glx.wl.xkb.keymap_key_repeats ||
        !_glx.wl.xkb.keymap_key_get_syms_by_level ||
        !_glx.wl.xkb.state_new ||
        !_glx.wl.xkb.state_unref ||
        !_glx.wl.xkb.state_key_get_syms ||
        !_glx.wl.xkb.state_update_mask ||
        !_glx.wl.xkb.state_key_get_layout ||
        !_glx.wl.xkb.state_mod_index_is_active ||
        !_glx.wl.xkb.compose_table_new_from_locale ||
        !_glx.wl.xkb.compose_table_unref ||
        !_glx.wl.xkb.compose_state_new ||
        !_glx.wl.xkb.compose_state_unref ||
        !_glx.wl.xkb.compose_state_feed ||
        !_glx.wl.xkb.compose_state_get_status ||
        !_glx.wl.xkb.compose_state_get_one_sym)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to load all entry points from libxkbcommon");
        return GLX_FALSE;
    }

    if (_glx.hints.init.wl.libdecorMode == GLX_WAYLAND_PREFER_LIBDECOR)
        _glx.wl.libdecor.handle = _glxPlatformLoadModule("libdecor-0.so.0");

    if (_glx.wl.libdecor.handle)
    {
        _glx.wl.libdecor.libdecor_new_ = (PFN_libdecor_new)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_new");
        _glx.wl.libdecor.libdecor_unref_ = (PFN_libdecor_unref)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_unref");
        _glx.wl.libdecor.libdecor_get_fd_ = (PFN_libdecor_get_fd)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_get_fd");
        _glx.wl.libdecor.libdecor_dispatch_ = (PFN_libdecor_dispatch)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_dispatch");
        _glx.wl.libdecor.libdecor_decorate_ = (PFN_libdecor_decorate)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_decorate");
        _glx.wl.libdecor.libdecor_frame_unref_ = (PFN_libdecor_frame_unref)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_unref");
        _glx.wl.libdecor.libdecor_frame_set_app_id_ = (PFN_libdecor_frame_set_app_id)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_set_app_id");
        _glx.wl.libdecor.libdecor_frame_set_title_ = (PFN_libdecor_frame_set_title)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_set_title");
        _glx.wl.libdecor.libdecor_frame_set_minimized_ = (PFN_libdecor_frame_set_minimized)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_set_minimized");
        _glx.wl.libdecor.libdecor_frame_set_fullscreen_ = (PFN_libdecor_frame_set_fullscreen)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_set_fullscreen");
        _glx.wl.libdecor.libdecor_frame_unset_fullscreen_ = (PFN_libdecor_frame_unset_fullscreen)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_unset_fullscreen");
        _glx.wl.libdecor.libdecor_frame_map_ = (PFN_libdecor_frame_map)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_map");
        _glx.wl.libdecor.libdecor_frame_commit_ = (PFN_libdecor_frame_commit)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_commit");
        _glx.wl.libdecor.libdecor_frame_set_min_content_size_ = (PFN_libdecor_frame_set_min_content_size)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_set_min_content_size");
        _glx.wl.libdecor.libdecor_frame_set_max_content_size_ = (PFN_libdecor_frame_set_max_content_size)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_set_max_content_size");
        _glx.wl.libdecor.libdecor_frame_set_maximized_ = (PFN_libdecor_frame_set_maximized)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_set_maximized");
        _glx.wl.libdecor.libdecor_frame_unset_maximized_ = (PFN_libdecor_frame_unset_maximized)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_unset_maximized");
        _glx.wl.libdecor.libdecor_frame_set_capabilities_ = (PFN_libdecor_frame_set_capabilities)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_set_capabilities");
        _glx.wl.libdecor.libdecor_frame_unset_capabilities_ = (PFN_libdecor_frame_unset_capabilities)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_unset_capabilities");
        _glx.wl.libdecor.libdecor_frame_set_visibility_ = (PFN_libdecor_frame_set_visibility)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_set_visibility");
        _glx.wl.libdecor.libdecor_frame_is_visible_ = (PFN_libdecor_frame_is_visible)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_is_visible");
        _glx.wl.libdecor.libdecor_frame_get_xdg_toplevel_ = (PFN_libdecor_frame_get_xdg_toplevel)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_frame_get_xdg_toplevel");
        _glx.wl.libdecor.libdecor_configuration_get_content_size_ = (PFN_libdecor_configuration_get_content_size)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_configuration_get_content_size");
        _glx.wl.libdecor.libdecor_configuration_get_window_state_ = (PFN_libdecor_configuration_get_window_state)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_configuration_get_window_state");
        _glx.wl.libdecor.libdecor_state_new_ = (PFN_libdecor_state_new)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_state_new");
        _glx.wl.libdecor.libdecor_state_free_ = (PFN_libdecor_state_free)
            _glxPlatformGetModuleSymbol(_glx.wl.libdecor.handle, "libdecor_state_free");

        if (!_glx.wl.libdecor.libdecor_new_ ||
            !_glx.wl.libdecor.libdecor_unref_ ||
            !_glx.wl.libdecor.libdecor_get_fd_ ||
            !_glx.wl.libdecor.libdecor_dispatch_ ||
            !_glx.wl.libdecor.libdecor_decorate_ ||
            !_glx.wl.libdecor.libdecor_frame_unref_ ||
            !_glx.wl.libdecor.libdecor_frame_set_app_id_ ||
            !_glx.wl.libdecor.libdecor_frame_set_title_ ||
            !_glx.wl.libdecor.libdecor_frame_set_minimized_ ||
            !_glx.wl.libdecor.libdecor_frame_set_fullscreen_ ||
            !_glx.wl.libdecor.libdecor_frame_unset_fullscreen_ ||
            !_glx.wl.libdecor.libdecor_frame_map_ ||
            !_glx.wl.libdecor.libdecor_frame_commit_ ||
            !_glx.wl.libdecor.libdecor_frame_set_min_content_size_ ||
            !_glx.wl.libdecor.libdecor_frame_set_max_content_size_ ||
            !_glx.wl.libdecor.libdecor_frame_set_maximized_ ||
            !_glx.wl.libdecor.libdecor_frame_unset_maximized_ ||
            !_glx.wl.libdecor.libdecor_frame_set_capabilities_ ||
            !_glx.wl.libdecor.libdecor_frame_unset_capabilities_ ||
            !_glx.wl.libdecor.libdecor_frame_set_visibility_ ||
            !_glx.wl.libdecor.libdecor_frame_is_visible_ ||
            !_glx.wl.libdecor.libdecor_frame_get_xdg_toplevel_ ||
            !_glx.wl.libdecor.libdecor_configuration_get_content_size_ ||
            !_glx.wl.libdecor.libdecor_configuration_get_window_state_ ||
            !_glx.wl.libdecor.libdecor_state_new_ ||
            !_glx.wl.libdecor.libdecor_state_free_)
        {
            _glxPlatformFreeModule(_glx.wl.libdecor.handle);
            memset(&_glx.wl.libdecor, 0, sizeof(_glx.wl.libdecor));
        }
    }

    _glx.wl.registry = wl_display_get_registry(_glx.wl.display);
    wl_registry_add_listener(_glx.wl.registry, &registryListener, NULL);

    createKeyTables();

    _glx.wl.keyRepeatTimerfd =
        timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
    if (_glx.wl.keyRepeatTimerfd == -1)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to create timerfd: %s",
                        strerror(errno));
        return GLX_FALSE;
    }

    _glx.wl.xkb.context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    if (!_glx.wl.xkb.context)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to initialize xkb context");
        return GLX_FALSE;
    }

    // Sync so we got all registry objects
    wl_display_roundtrip(_glx.wl.display);

    // Sync so we got all initial output events
    wl_display_roundtrip(_glx.wl.display);

    if (_glx.wl.libdecor.handle)
    {
        _glx.wl.libdecor.context = libdecor_new(_glx.wl.display, &libdecorInterface);
        if (_glx.wl.libdecor.context)
        {
            // Perform an initial dispatch and flush to get the init started
            libdecor_dispatch(_glx.wl.libdecor.context, 0);

            // Create sync point to "know" when libdecor is ready for use
            struct wl_callback* callback = wl_display_sync(_glx.wl.display);
            wl_callback_add_listener(callback, &libdecorReadyListener, NULL);
        }
    }

    if (!_glx.wl.wmBase)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to find xdg-shell in your compositor");
        return GLX_FALSE;
    }

    if (!_glx.wl.shm)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to find wl_shm in your compositor");
        return GLX_FALSE;
    }

    if (!loadCursorTheme())
        return GLX_FALSE;

    if (_glx.wl.seat && _glx.wl.dataDeviceManager)
    {
        _glx.wl.dataDevice =
            wl_data_device_manager_get_data_device(_glx.wl.dataDeviceManager,
                                                   _glx.wl.seat);
        _glxAddDataDeviceListenerWayland(_glx.wl.dataDevice);
    }

    return GLX_TRUE;
}

void _glxTerminateWayland(void)
{
    _glxTerminateEGL();
    _glxTerminateOSMesa();

    if (_glx.wl.libdecor.context)
    {
        // Allow libdecor to finish receiving all its requested globals
        // and ensure the associated sync callback object is destroyed
        while (!_glx.wl.libdecor.ready)
            _glxWaitEventsWayland();

        libdecor_unref(_glx.wl.libdecor.context);
    }

    if (_glx.wl.xkb.composeState)
        xkb_compose_state_unref(_glx.wl.xkb.composeState);
    if (_glx.wl.xkb.keymap)
        xkb_keymap_unref(_glx.wl.xkb.keymap);
    if (_glx.wl.xkb.state)
        xkb_state_unref(_glx.wl.xkb.state);
    if (_glx.wl.xkb.context)
        xkb_context_unref(_glx.wl.xkb.context);

    if (_glx.wl.cursorTheme)
        wl_cursor_theme_destroy(_glx.wl.cursorTheme);
    if (_glx.wl.cursorThemeHiDPI)
        wl_cursor_theme_destroy(_glx.wl.cursorThemeHiDPI);

    for (unsigned int i = 0; i < _glx.wl.offerCount; i++)
        wl_data_offer_destroy(_glx.wl.offers[i].offer);

    _glx_free(_glx.wl.offers);

    if (_glx.wl.cursorSurface)
        wl_surface_destroy(_glx.wl.cursorSurface);
    if (_glx.wl.subcompositor)
        wl_subcompositor_destroy(_glx.wl.subcompositor);
    if (_glx.wl.compositor)
        wl_compositor_destroy(_glx.wl.compositor);
    if (_glx.wl.shm)
        wl_shm_destroy(_glx.wl.shm);
    if (_glx.wl.viewporter)
        wp_viewporter_destroy(_glx.wl.viewporter);
    if (_glx.wl.decorationManager)
        zxdg_decoration_manager_v1_destroy(_glx.wl.decorationManager);
    if (_glx.wl.wmBase)
        xdg_wm_base_destroy(_glx.wl.wmBase);
    if (_glx.wl.selectionOffer)
        wl_data_offer_destroy(_glx.wl.selectionOffer);
    if (_glx.wl.dragOffer)
        wl_data_offer_destroy(_glx.wl.dragOffer);
    if (_glx.wl.selectionSource)
        wl_data_source_destroy(_glx.wl.selectionSource);
    if (_glx.wl.dataDevice)
        wl_data_device_destroy(_glx.wl.dataDevice);
    if (_glx.wl.dataDeviceManager)
        wl_data_device_manager_destroy(_glx.wl.dataDeviceManager);
    if (_glx.wl.pointer)
        wl_pointer_destroy(_glx.wl.pointer);
    if (_glx.wl.keyboard)
        wl_keyboard_destroy(_glx.wl.keyboard);
    if (_glx.wl.seat)
        wl_seat_destroy(_glx.wl.seat);
    if (_glx.wl.relativePointerManager)
        zwp_relative_pointer_manager_v1_destroy(_glx.wl.relativePointerManager);
    if (_glx.wl.pointerConstraints)
        zwp_pointer_constraints_v1_destroy(_glx.wl.pointerConstraints);
    if (_glx.wl.idleInhibitManager)
        zwp_idle_inhibit_manager_v1_destroy(_glx.wl.idleInhibitManager);
    if (_glx.wl.activationManager)
        xdg_activation_v1_destroy(_glx.wl.activationManager);
    if (_glx.wl.fractionalScaleManager)
        wp_fractional_scale_manager_v1_destroy(_glx.wl.fractionalScaleManager);
    if (_glx.wl.registry)
        wl_registry_destroy(_glx.wl.registry);
    if (_glx.wl.display)
    {
        wl_display_flush(_glx.wl.display);
        wl_display_disconnect(_glx.wl.display);
    }

    if (_glx.wl.keyRepeatTimerfd >= 0)
        close(_glx.wl.keyRepeatTimerfd);
    if (_glx.wl.cursorTimerfd >= 0)
        close(_glx.wl.cursorTimerfd);

    // Free modules only after all Wayland termination functions are called

    _glxPlatformFreeModule(_glx.egl.handle);
    _glxPlatformFreeModule(_glx.wl.libdecor.handle);
    _glxPlatformFreeModule(_glx.wl.egl.handle);
    _glxPlatformFreeModule(_glx.wl.xkb.handle);
    _glxPlatformFreeModule(_glx.wl.cursor.handle);
    _glxPlatformFreeModule(_glx.wl.client.handle);

    _glx_free(_glx.wl.clipboardString);

    memset(&_glx.wl, 0, sizeof(_glx.wl));
}

#endif // _GLX_WAYLAND

