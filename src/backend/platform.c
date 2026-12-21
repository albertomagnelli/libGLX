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

#include "internal.h"

#include <string.h>
#include <stdlib.h>

// These construct a string literal from individual numeric constants
#define _GLX_CONCAT_VERSION(m, n, r) #m "." #n "." #r
#define _GLX_MAKE_VERSION(m, n, r) _GLX_CONCAT_VERSION(m, n, r)

//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

static const struct
{
    int ID;
    GLXbool (*connect)(int,_GLXplatform*);
} supportedPlatforms[] =
{
#if defined(_GLX_WIN32)
    { GLX_PLATFORM_WIN32, _glxConnectWin32 },
#endif
#if defined(_GLX_COCOA)
    { GLX_PLATFORM_COCOA, _glxConnectCocoa },
#endif
#if defined(_GLX_WAYLAND)
    { GLX_PLATFORM_WAYLAND, _glxConnectWayland },
#endif
#if defined(_GLX_X11)
    { GLX_PLATFORM_X11, _glxConnectX11 },
#endif
};

GLXbool _glxSelectPlatform(int desiredID, _GLXplatform* platform)
{
    const size_t count = sizeof(supportedPlatforms) / sizeof(supportedPlatforms[0]);
    size_t i;

    if (desiredID != GLX_ANY_PLATFORM &&
        desiredID != GLX_PLATFORM_WIN32 &&
        desiredID != GLX_PLATFORM_COCOA &&
        desiredID != GLX_PLATFORM_WAYLAND &&
        desiredID != GLX_PLATFORM_X11 &&
        desiredID != GLX_PLATFORM_NULL)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid platform ID 0x%08X", desiredID);
        return GLX_FALSE;
    }

    // Only allow the Null platform if specifically requested
    if (desiredID == GLX_PLATFORM_NULL)
        return _glxConnectNull(desiredID, platform);
    else if (count == 0)
    {
        _glxInputError(GLX_PLATFORM_UNAVAILABLE, "This binary only supports the Null platform");
        return GLX_FALSE;
    }

#if defined(_GLX_WAYLAND) && defined(_GLX_X11)
    if (desiredID == GLX_ANY_PLATFORM)
    {
        const char* const session = getenv("XDG_SESSION_TYPE");
        if (session)
        {
            // Only follow XDG_SESSION_TYPE if it is set correctly and the
            // environment looks plausble; otherwise fall back to detection
            if (strcmp(session, "wayland") == 0 && getenv("WAYLAND_DISPLAY"))
                desiredID = GLX_PLATFORM_WAYLAND;
            else if (strcmp(session, "x11") == 0 && getenv("DISPLAY"))
                desiredID = GLX_PLATFORM_X11;
        }
    }
#endif

    if (desiredID == GLX_ANY_PLATFORM)
    {
        // If there is exactly one platform available for auto-selection, let it emit the
        // error on failure as the platform-specific error description may be more helpful
        if (count == 1)
            return supportedPlatforms[0].connect(supportedPlatforms[0].ID, platform);

        for (i = 0;  i < count;  i++)
        {
            if (supportedPlatforms[i].connect(desiredID, platform))
                return GLX_TRUE;
        }

        _glxInputError(GLX_PLATFORM_UNAVAILABLE, "Failed to detect any supported platform");
    }
    else
    {
        for (i = 0;  i < count;  i++)
        {
            if (supportedPlatforms[i].ID == desiredID)
                return supportedPlatforms[i].connect(desiredID, platform);
        }

        _glxInputError(GLX_PLATFORM_UNAVAILABLE, "The requested platform is not supported");
    }

    return GLX_FALSE;
}

//////////////////////////////////////////////////////////////////////////
//////                        GLX public API                       //////
//////////////////////////////////////////////////////////////////////////

GLXAPI int glxGetPlatform(void)
{
    _GLX_REQUIRE_INIT_OR_RETURN(0);
    return _glx.platform.platformID;
}

GLXAPI int glxPlatformSupported(int platformID)
{
    const size_t count = sizeof(supportedPlatforms) / sizeof(supportedPlatforms[0]);
    size_t i;

    if (platformID != GLX_PLATFORM_WIN32 &&
        platformID != GLX_PLATFORM_COCOA &&
        platformID != GLX_PLATFORM_WAYLAND &&
        platformID != GLX_PLATFORM_X11 &&
        platformID != GLX_PLATFORM_NULL)
    {
        _glxInputError(GLX_INVALID_ENUM, "Invalid platform ID 0x%08X", platformID);
        return GLX_FALSE;
    }

    if (platformID == GLX_PLATFORM_NULL)
        return GLX_TRUE;

    for (i = 0;  i < count;  i++)
    {
        if (platformID == supportedPlatforms[i].ID)
            return GLX_TRUE;
    }

    return GLX_FALSE;
}

GLXAPI const char* glxGetVersionString(void)
{
    return _GLX_MAKE_VERSION(GLX_VERSION_MAJOR,
                              GLX_VERSION_MINOR,
                              GLX_VERSION_REVISION)
#if defined(_GLX_WIN32)
        " Win32 WGL"
#endif
#if defined(_GLX_COCOA)
        " Cocoa NSGL"
#endif
#if defined(_GLX_WAYLAND)
        " Wayland"
#endif
#if defined(_GLX_X11)
        " X11 GLX"
#endif
        " Null"
        " EGL"
        " OSMesa"
#if defined(__MINGW64_VERSION_MAJOR)
        " MinGW-w64"
#elif defined(_MSC_VER)
        " VisualC"
#endif
#if defined(_GLX_USE_HYBRID_HPG) || defined(_GLX_USE_OPTIMUS_HPG)
        " hybrid-GPU"
#endif
#if defined(_POSIX_MONOTONIC_CLOCK)
        " monotonic"
#endif
#if defined(_GLX_BUILD_DLL)
#if defined(_WIN32)
        " DLL"
#elif defined(__APPLE__)
        " dynamic"
#else
        " shared"
#endif
#endif
        ;
}

