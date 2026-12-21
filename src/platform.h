//========================================================================
// GLX 3.6 - www.glx.org
//------------------------------------------------------------------------
// Copyright (c) 2002-2006 Marcus Geelnard
// Copyright (c) 2006-2018 Camilla Löwy <elmindreda@glx.org>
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

#if defined(GLX_BUILD_WIN32_TIMER) || \
    defined(GLX_BUILD_WIN32_MODULE) || \
    defined(GLX_BUILD_WIN32_THREAD) || \
    defined(GLX_BUILD_MACOS_TIMER) || \
    defined(GLX_BUILD_POSIX_TIMER) || \
    defined(GLX_BUILD_POSIX_MODULE) || \
    defined(GLX_BUILD_POSIX_THREAD) || \
    defined(GLX_BUILD_POSIX_POLL) || \
    defined(GLX_BUILD_LINUX_JOYSTICK)
 #error "You must not define these; define zero or more _GLX_<platform> macros instead"
#endif

#include "null_platform.h"
#define GLX_EXPOSE_NATIVE_EGL
#define GLX_EXPOSE_NATIVE_OSMESA

#if defined(_GLX_WIN32)
 #include "win32_platform.h"
 #define GLX_EXPOSE_NATIVE_WIN32
 #define GLX_EXPOSE_NATIVE_WGL
#else
 #define GLX_WIN32_WINDOW_STATE
 #define GLX_WIN32_MONITOR_STATE
 #define GLX_WIN32_CURSOR_STATE
 #define GLX_WIN32_LIBRARY_WINDOW_STATE
 #define GLX_WGL_CONTEXT_STATE
 #define GLX_WGL_LIBRARY_CONTEXT_STATE
#endif

#if defined(_GLX_COCOA)
 #include "cocoa_platform.h"
 #define GLX_EXPOSE_NATIVE_COCOA
 #define GLX_EXPOSE_NATIVE_NSGL
#else
 #define GLX_COCOA_WINDOW_STATE
 #define GLX_COCOA_MONITOR_STATE
 #define GLX_COCOA_CURSOR_STATE
 #define GLX_COCOA_LIBRARY_WINDOW_STATE
 #define GLX_NSGL_CONTEXT_STATE
 #define GLX_NSGL_LIBRARY_CONTEXT_STATE
#endif

#if defined(_GLX_WAYLAND)
 #include "wl_platform.h"
 #define GLX_EXPOSE_NATIVE_WAYLAND
#else
 #define GLX_WAYLAND_WINDOW_STATE
 #define GLX_WAYLAND_MONITOR_STATE
 #define GLX_WAYLAND_CURSOR_STATE
 #define GLX_WAYLAND_LIBRARY_WINDOW_STATE
#endif

#if defined(_GLX_X11)
 #include "x11_platform.h"
 #define GLX_EXPOSE_NATIVE_X11
 #define GLX_EXPOSE_NATIVE_GLX
#else
 #define GLX_X11_WINDOW_STATE
 #define GLX_X11_MONITOR_STATE
 #define GLX_X11_CURSOR_STATE
 #define GLX_X11_LIBRARY_WINDOW_STATE
 #define GLX_GLX_CONTEXT_STATE
 #define GLX_GLX_LIBRARY_CONTEXT_STATE
#endif

#include "null_joystick.h"

#if defined(_GLX_WIN32)
 #include "win32_joystick.h"
#else
 #define GLX_WIN32_JOYSTICK_STATE
 #define GLX_WIN32_LIBRARY_JOYSTICK_STATE
#endif

#if defined(_GLX_COCOA)
 #include "cocoa_joystick.h"
#else
 #define GLX_COCOA_JOYSTICK_STATE
 #define GLX_COCOA_LIBRARY_JOYSTICK_STATE
#endif

#if (defined(_GLX_X11) || defined(_GLX_WAYLAND)) && defined(__linux__)
 #define GLX_BUILD_LINUX_JOYSTICK
#endif

#if defined(GLX_BUILD_LINUX_JOYSTICK)
 #include "linux_joystick.h"
#else
 #define GLX_LINUX_JOYSTICK_STATE
 #define GLX_LINUX_LIBRARY_JOYSTICK_STATE
#endif

#define GLX_PLATFORM_WINDOW_STATE \
        GLX_WIN32_WINDOW_STATE \
        GLX_COCOA_WINDOW_STATE \
        GLX_WAYLAND_WINDOW_STATE \
        GLX_X11_WINDOW_STATE \
        GLX_NULL_WINDOW_STATE \

#define GLX_PLATFORM_MONITOR_STATE \
        GLX_WIN32_MONITOR_STATE \
        GLX_COCOA_MONITOR_STATE \
        GLX_WAYLAND_MONITOR_STATE \
        GLX_X11_MONITOR_STATE \
        GLX_NULL_MONITOR_STATE \

#define GLX_PLATFORM_CURSOR_STATE \
        GLX_WIN32_CURSOR_STATE \
        GLX_COCOA_CURSOR_STATE \
        GLX_WAYLAND_CURSOR_STATE \
        GLX_X11_CURSOR_STATE \
        GLX_NULL_CURSOR_STATE \

#define GLX_PLATFORM_JOYSTICK_STATE \
        GLX_WIN32_JOYSTICK_STATE \
        GLX_COCOA_JOYSTICK_STATE \
        GLX_LINUX_JOYSTICK_STATE

#define GLX_PLATFORM_LIBRARY_WINDOW_STATE \
        GLX_WIN32_LIBRARY_WINDOW_STATE \
        GLX_COCOA_LIBRARY_WINDOW_STATE \
        GLX_WAYLAND_LIBRARY_WINDOW_STATE \
        GLX_X11_LIBRARY_WINDOW_STATE \
        GLX_NULL_LIBRARY_WINDOW_STATE \

#define GLX_PLATFORM_LIBRARY_JOYSTICK_STATE \
        GLX_WIN32_LIBRARY_JOYSTICK_STATE \
        GLX_COCOA_LIBRARY_JOYSTICK_STATE \
        GLX_LINUX_LIBRARY_JOYSTICK_STATE

#define GLX_PLATFORM_CONTEXT_STATE \
        GLX_WGL_CONTEXT_STATE \
        GLX_NSGL_CONTEXT_STATE \
        GLX_GLX_CONTEXT_STATE

#define GLX_PLATFORM_LIBRARY_CONTEXT_STATE \
        GLX_WGL_LIBRARY_CONTEXT_STATE \
        GLX_NSGL_LIBRARY_CONTEXT_STATE \
        GLX_GLX_LIBRARY_CONTEXT_STATE

#if defined(_WIN32)
 #define GLX_BUILD_WIN32_THREAD
#else
 #define GLX_BUILD_POSIX_THREAD
#endif

#if defined(GLX_BUILD_WIN32_THREAD)
 #include "win32_thread.h"
 #define GLX_PLATFORM_TLS_STATE    GLX_WIN32_TLS_STATE
 #define GLX_PLATFORM_MUTEX_STATE  GLX_WIN32_MUTEX_STATE
#elif defined(GLX_BUILD_POSIX_THREAD)
 #include "posix_thread.h"
 #define GLX_PLATFORM_TLS_STATE    GLX_POSIX_TLS_STATE
 #define GLX_PLATFORM_MUTEX_STATE  GLX_POSIX_MUTEX_STATE
#endif

#if defined(_WIN32)
 #define GLX_BUILD_WIN32_TIMER
#elif defined(__APPLE__)
 #define GLX_BUILD_MACOS_TIMER
#else
 #define GLX_BUILD_POSIX_TIMER
#endif

#if defined(GLX_BUILD_WIN32_TIMER)
 #include "win32_time.h"
 #define GLX_PLATFORM_LIBRARY_TIMER_STATE  GLX_WIN32_LIBRARY_TIMER_STATE
#elif defined(GLX_BUILD_MACOS_TIMER)
 #include "macos_time.h"
 #define GLX_PLATFORM_LIBRARY_TIMER_STATE  GLX_MACOS_LIBRARY_TIMER_STATE
#elif defined(GLX_BUILD_POSIX_TIMER)
 #include "posix_time.h"
 #define GLX_PLATFORM_LIBRARY_TIMER_STATE  GLX_POSIX_LIBRARY_TIMER_STATE
#endif

#if defined(_WIN32)
 #define GLX_BUILD_WIN32_MODULE
#else
 #define GLX_BUILD_POSIX_MODULE
#endif

#if defined(_GLX_WAYLAND) || defined(_GLX_X11)
 #include "posix_poll.h"
 #define GLX_BUILD_POSIX_POLL
#endif

