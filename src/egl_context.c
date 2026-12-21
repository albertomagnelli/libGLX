//========================================================================
// GLX 3.6 EGL - www.glx.org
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

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>


// Return a description of the specified EGL error
//
static const char* getEGLErrorString(EGLint error)
{
    switch (error)
    {
        case EGL_SUCCESS:
            return "Success";
        case EGL_NOT_INITIALIZED:
            return "EGL is not or could not be initialized";
        case EGL_BAD_ACCESS:
            return "EGL cannot access a requested resource";
        case EGL_BAD_ALLOC:
            return "EGL failed to allocate resources for the requested operation";
        case EGL_BAD_ATTRIBUTE:
            return "An unrecognized attribute or attribute value was passed in the attribute list";
        case EGL_BAD_CONTEXT:
            return "An EGLContext argument does not name a valid EGL rendering context";
        case EGL_BAD_CONFIG:
            return "An EGLConfig argument does not name a valid EGL frame buffer configuration";
        case EGL_BAD_CURRENT_SURFACE:
            return "The current surface of the calling thread is a window, pixel buffer or pixmap that is no longer valid";
        case EGL_BAD_DISPLAY:
            return "An EGLDisplay argument does not name a valid EGL display connection";
        case EGL_BAD_SURFACE:
            return "An EGLSurface argument does not name a valid surface configured for GL rendering";
        case EGL_BAD_MATCH:
            return "Arguments are inconsistent";
        case EGL_BAD_PARAMETER:
            return "One or more argument values are invalid";
        case EGL_BAD_NATIVE_PIXMAP:
            return "A NativePixmapType argument does not refer to a valid native pixmap";
        case EGL_BAD_NATIVE_WINDOW:
            return "A NativeWindowType argument does not refer to a valid native window";
        case EGL_CONTEXT_LOST:
            return "The application must destroy all contexts and reinitialise";
        default:
            return "ERROR: UNKNOWN EGL ERROR";
    }
}

// Returns the specified attribute of the specified EGLConfig
//
static int getEGLConfigAttrib(EGLConfig config, int attrib)
{
    int value;
    eglGetConfigAttrib(_glx.egl.display, config, attrib, &value);
    return value;
}

// Return the EGLConfig most closely matching the specified hints
//
static GLXbool chooseEGLConfig(const _GLXctxconfig* ctxconfig,
                                const _GLXfbconfig* fbconfig,
                                EGLConfig* result)
{
    EGLConfig* nativeConfigs;
    _GLXfbconfig* usableConfigs;
    const _GLXfbconfig* closest;
    int i, nativeCount, usableCount, apiBit, surfaceTypeBit;
    GLXbool wrongApiAvailable = GLX_FALSE;

    if (ctxconfig->client == GLX_OPENGL_ES_API)
    {
        if (ctxconfig->major == 1)
            apiBit = EGL_OPENGL_ES_BIT;
        else
            apiBit = EGL_OPENGL_ES2_BIT;
    }
    else
        apiBit = EGL_OPENGL_BIT;

    if (_glx.egl.platform == EGL_PLATFORM_SURFACELESS_MESA)
        surfaceTypeBit = EGL_PBUFFER_BIT;
    else
        surfaceTypeBit = EGL_WINDOW_BIT;

    if (fbconfig->stereo)
    {
        _glxInputError(GLX_FORMAT_UNAVAILABLE, "EGL: Stereo rendering not supported");
        return GLX_FALSE;
    }

    eglGetConfigs(_glx.egl.display, NULL, 0, &nativeCount);
    if (!nativeCount)
    {
        _glxInputError(GLX_API_UNAVAILABLE, "EGL: No EGLConfigs returned");
        return GLX_FALSE;
    }

    nativeConfigs = _glx_calloc(nativeCount, sizeof(EGLConfig));
    eglGetConfigs(_glx.egl.display, nativeConfigs, nativeCount, &nativeCount);

    usableConfigs = _glx_calloc(nativeCount, sizeof(_GLXfbconfig));
    usableCount = 0;

    for (i = 0;  i < nativeCount;  i++)
    {
        const EGLConfig n = nativeConfigs[i];
        _GLXfbconfig* u = usableConfigs + usableCount;

        // Only consider RGB(A) EGLConfigs
        if (getEGLConfigAttrib(n, EGL_COLOR_BUFFER_TYPE) != EGL_RGB_BUFFER)
            continue;

        if (!(getEGLConfigAttrib(n, EGL_SURFACE_TYPE) & surfaceTypeBit))
            continue;

#if defined(_GLX_X11)
        if (_glx.platform.platformID == GLX_PLATFORM_X11)
        {
            XVisualInfo vi = {0};

            // Only consider EGLConfigs with associated Visuals
            vi.visualid = getEGLConfigAttrib(n, EGL_NATIVE_VISUAL_ID);
            if (!vi.visualid)
                continue;

            if (fbconfig->transparent)
            {
                int count;
                XVisualInfo* vis =
                    XGetVisualInfo(_glx.x11.display, VisualIDMask, &vi, &count);
                if (vis)
                {
                    u->transparent = _glxIsVisualTransparentX11(vis[0].visual);
                    XFree(vis);
                }
            }
        }
#endif // _GLX_X11

        if (!(getEGLConfigAttrib(n, EGL_RENDERABLE_TYPE) & apiBit))
        {
            wrongApiAvailable = GLX_TRUE;
            continue;
        }

        u->redBits = getEGLConfigAttrib(n, EGL_RED_SIZE);
        u->greenBits = getEGLConfigAttrib(n, EGL_GREEN_SIZE);
        u->blueBits = getEGLConfigAttrib(n, EGL_BLUE_SIZE);

        u->alphaBits = getEGLConfigAttrib(n, EGL_ALPHA_SIZE);
        u->depthBits = getEGLConfigAttrib(n, EGL_DEPTH_SIZE);
        u->stencilBits = getEGLConfigAttrib(n, EGL_STENCIL_SIZE);

#if defined(_GLX_WAYLAND)
        if (_glx.platform.platformID == GLX_PLATFORM_WAYLAND)
        {
            // NOTE: The wl_surface opaque region is no guarantee that its buffer
            //       is presented as opaque, if it also has an alpha channel
            // HACK: If EGL_EXT_present_opaque is unavailable, ignore any config
            //       with an alpha channel to ensure the buffer is opaque
            if (!_glx.egl.EXT_present_opaque)
            {
                if (!fbconfig->transparent && u->alphaBits > 0)
                    continue;
            }
        }
#endif // _GLX_WAYLAND

        u->samples = getEGLConfigAttrib(n, EGL_SAMPLES);
        u->doublebuffer = fbconfig->doublebuffer;

        u->handle = (uintptr_t) n;
        usableCount++;
    }

    closest = _glxChooseFBConfig(fbconfig, usableConfigs, usableCount);
    if (closest)
        *result = (EGLConfig) closest->handle;
    else
    {
        if (wrongApiAvailable)
        {
            if (ctxconfig->client == GLX_OPENGL_ES_API)
            {
                if (ctxconfig->major == 1)
                {
                    _glxInputError(GLX_API_UNAVAILABLE,
                                    "EGL: Failed to find support for OpenGL ES 1.x");
                }
                else
                {
                    _glxInputError(GLX_API_UNAVAILABLE,
                                    "EGL: Failed to find support for OpenGL ES 2 or later");
                }
            }
            else
            {
                _glxInputError(GLX_API_UNAVAILABLE,
                                "EGL: Failed to find support for OpenGL");
            }
        }
        else
        {
            _glxInputError(GLX_FORMAT_UNAVAILABLE,
                            "EGL: Failed to find a suitable EGLConfig");
        }
    }

    _glx_free(nativeConfigs);
    _glx_free(usableConfigs);

    return closest != NULL;
}

static void makeContextCurrentEGL(_GLXwindow* window)
{
    if (window)
    {
        if (!eglMakeCurrent(_glx.egl.display,
                            window->context.egl.surface,
                            window->context.egl.surface,
                            window->context.egl.handle))
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "EGL: Failed to make context current: %s",
                            getEGLErrorString(eglGetError()));
            return;
        }

#if defined(_GLX_WAYLAND)
        // NOTE: Disable EGL vsync so we can substitute our own that includes a timeout
        if (_glx.platform.platformID == GLX_PLATFORM_WAYLAND)
            eglSwapInterval(_glx.egl.display, 0);
#endif // _GLX_WAYLAND
    }
    else
    {
        if (!eglMakeCurrent(_glx.egl.display,
                            EGL_NO_SURFACE,
                            EGL_NO_SURFACE,
                            EGL_NO_CONTEXT))
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "EGL: Failed to clear current context: %s",
                            getEGLErrorString(eglGetError()));
            return;
        }
    }

    _glxPlatformSetTls(&_glx.contextSlot, window);
}

static void swapBuffersEGL(_GLXwindow* window)
{
    if (window != _glxPlatformGetTls(&_glx.contextSlot))
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "EGL: The context must be current on the calling thread when swapping buffers");
        return;
    }

#if defined(_GLX_WAYLAND)
    if (_glx.platform.platformID == GLX_PLATFORM_WAYLAND)
    {
        // NOTE: Swapping buffers on a hidden window on Wayland makes it visible
        if (!window->wl.visible)
            return;

        // NOTE: We wait for a frame manually so we can add a timeout,
        //       as the EGL implementation will wait indefinitely
        if (window->wl.egl.interval > 0)
        {
            window->context.Flush();
            if (!_glxWaitForEGLFrameWayland(window))
                return;
        }
    }
#endif

    eglSwapBuffers(_glx.egl.display, window->context.egl.surface);
}

static void swapIntervalEGL(int interval)
{
#if defined(_GLX_WAYLAND)
    if (_glx.platform.platformID == GLX_PLATFORM_WAYLAND)
    {
        _GLXwindow* window = _glxPlatformGetTls(&_glx.contextSlot);
        assert(window != NULL);
        window->wl.egl.interval = interval;
        return;
    }
#endif

    eglSwapInterval(_glx.egl.display, interval);
}

static int extensionSupportedEGL(const char* extension)
{
    const char* extensions = eglQueryString(_glx.egl.display, EGL_EXTENSIONS);
    if (extensions)
    {
        if (_glxStringInExtensionString(extension, extensions))
            return GLX_TRUE;
    }

    return GLX_FALSE;
}

static GLXglproc getProcAddressEGL(const char* procname)
{
    const GLXglproc proc = (GLXglproc) eglGetProcAddress(procname);
    if (proc)
        return proc;

    if (!_glx.egl.KHR_get_all_proc_addresses)
    {
        _GLXwindow* window = _glxPlatformGetTls(&_glx.contextSlot);
        assert(window != NULL);

        return _glxPlatformGetModuleSymbol(window->context.egl.client, procname);
    }

    return NULL;
}

static void destroyContextEGL(_GLXwindow* window)
{
    // NOTE: Do not unload libGL.so.1 while the X11 display is still open,
    //       as it will make XCloseDisplay segfault
    if (_glx.platform.platformID != GLX_PLATFORM_X11 ||
        window->context.client != GLX_OPENGL_API)
    {
        _glxPlatformFreeModule(window->context.egl.client);
        window->context.egl.client = NULL;
    }

    if (window->context.egl.surface)
    {
        eglDestroySurface(_glx.egl.display, window->context.egl.surface);
        window->context.egl.surface = EGL_NO_SURFACE;
    }

    if (window->context.egl.handle)
    {
        eglDestroyContext(_glx.egl.display, window->context.egl.handle);
        window->context.egl.handle = EGL_NO_CONTEXT;
    }
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxInitEGL(void)
{
    int i;
    EGLint* attribs = NULL;
    const char* extensions;
    const char* sonames[] =
    {
#if defined(_GLX_EGL_LIBRARY)
        _GLX_EGL_LIBRARY,
#elif defined(_WIN32)
        "libEGL.dll",
        "EGL.dll",
#elif defined(__APPLE__)
        "libEGL.dylib",
#elif defined(__CYGWIN__)
        "libEGL-1.so",
#elif defined(__OpenBSD__) || defined(__NetBSD__)
        "libEGL.so",
#else
        "libEGL.so.1",
#endif
        NULL
    };

    if (_glx.egl.handle)
        return GLX_TRUE;

    for (i = 0;  sonames[i];  i++)
    {
        _glx.egl.handle = _glxPlatformLoadModule(sonames[i]);
        if (_glx.egl.handle)
            break;
    }

    if (!_glx.egl.handle)
    {
        _glxInputError(GLX_API_UNAVAILABLE, "EGL: Library not found");
        return GLX_FALSE;
    }

    _glx.egl.prefix = (strncmp(sonames[i], "lib", 3) == 0);

    _glx.egl.GetConfigAttrib = (PFN_eglGetConfigAttrib)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglGetConfigAttrib");
    _glx.egl.GetConfigs = (PFN_eglGetConfigs)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglGetConfigs");
    _glx.egl.GetDisplay = (PFN_eglGetDisplay)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglGetDisplay");
    _glx.egl.GetError = (PFN_eglGetError)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglGetError");
    _glx.egl.Initialize = (PFN_eglInitialize)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglInitialize");
    _glx.egl.Terminate = (PFN_eglTerminate)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglTerminate");
    _glx.egl.BindAPI = (PFN_eglBindAPI)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglBindAPI");
    _glx.egl.CreateContext = (PFN_eglCreateContext)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglCreateContext");
    _glx.egl.DestroySurface = (PFN_eglDestroySurface)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglDestroySurface");
    _glx.egl.DestroyContext = (PFN_eglDestroyContext)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglDestroyContext");
    _glx.egl.CreateWindowSurface = (PFN_eglCreateWindowSurface)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglCreateWindowSurface");
    _glx.egl.CreatePbufferSurface = (PFN_eglCreatePbufferSurface)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglCreatePbufferSurface");
    _glx.egl.MakeCurrent = (PFN_eglMakeCurrent)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglMakeCurrent");
    _glx.egl.SwapBuffers = (PFN_eglSwapBuffers)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglSwapBuffers");
    _glx.egl.SwapInterval = (PFN_eglSwapInterval)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglSwapInterval");
    _glx.egl.QueryString = (PFN_eglQueryString)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglQueryString");
    _glx.egl.GetProcAddress = (PFN_eglGetProcAddress)
        _glxPlatformGetModuleSymbol(_glx.egl.handle, "eglGetProcAddress");

    if (!_glx.egl.GetConfigAttrib ||
        !_glx.egl.GetConfigs ||
        !_glx.egl.GetDisplay ||
        !_glx.egl.GetError ||
        !_glx.egl.Initialize ||
        !_glx.egl.Terminate ||
        !_glx.egl.BindAPI ||
        !_glx.egl.CreateContext ||
        !_glx.egl.DestroySurface ||
        !_glx.egl.DestroyContext ||
        !_glx.egl.CreateWindowSurface ||
        !_glx.egl.CreatePbufferSurface ||
        !_glx.egl.MakeCurrent ||
        !_glx.egl.SwapBuffers ||
        !_glx.egl.SwapInterval ||
        !_glx.egl.QueryString ||
        !_glx.egl.GetProcAddress)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "EGL: Failed to load required entry points");

        _glxTerminateEGL();
        return GLX_FALSE;
    }

    extensions = eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);
    if (extensions && eglGetError() == EGL_SUCCESS)
        _glx.egl.EXT_client_extensions = GLX_TRUE;

    if (_glx.egl.EXT_client_extensions)
    {
        _glx.egl.EXT_platform_base =
            _glxStringInExtensionString("EGL_EXT_platform_base", extensions);
        _glx.egl.EXT_platform_x11 =
            _glxStringInExtensionString("EGL_EXT_platform_x11", extensions);
        _glx.egl.EXT_platform_wayland =
            _glxStringInExtensionString("EGL_EXT_platform_wayland", extensions);
        _glx.egl.ANGLE_platform_angle =
            _glxStringInExtensionString("EGL_ANGLE_platform_angle", extensions);
        _glx.egl.ANGLE_platform_angle_opengl =
            _glxStringInExtensionString("EGL_ANGLE_platform_angle_opengl", extensions);
        _glx.egl.ANGLE_platform_angle_d3d =
            _glxStringInExtensionString("EGL_ANGLE_platform_angle_d3d", extensions);
        _glx.egl.ANGLE_platform_angle_vulkan =
            _glxStringInExtensionString("EGL_ANGLE_platform_angle_vulkan", extensions);
        _glx.egl.ANGLE_platform_angle_metal =
            _glxStringInExtensionString("EGL_ANGLE_platform_angle_metal", extensions);
        _glx.egl.MESA_platform_surfaceless =
            _glxStringInExtensionString("EGL_MESA_platform_surfaceless", extensions);
    }

    if (_glx.egl.EXT_platform_base)
    {
        _glx.egl.GetPlatformDisplayEXT = (PFNEGLGETPLATFORMDISPLAYEXTPROC)
            eglGetProcAddress("eglGetPlatformDisplayEXT");
        _glx.egl.CreatePlatformWindowSurfaceEXT = (PFNEGLCREATEPLATFORMWINDOWSURFACEEXTPROC)
            eglGetProcAddress("eglCreatePlatformWindowSurfaceEXT");
    }

    _glx.egl.platform = _glx.platform.getEGLPlatform(&attribs);
    if (_glx.egl.platform)
    {
        _glx.egl.display =
            eglGetPlatformDisplayEXT(_glx.egl.platform,
                                     _glx.platform.getEGLNativeDisplay(),
                                     attribs);
    }
    else
        _glx.egl.display = eglGetDisplay(_glx.platform.getEGLNativeDisplay());

    _glx_free(attribs);

    if (_glx.egl.display == EGL_NO_DISPLAY)
    {
        _glxInputError(GLX_API_UNAVAILABLE,
                        "EGL: Failed to get EGL display: %s",
                        getEGLErrorString(eglGetError()));

        _glxTerminateEGL();
        return GLX_FALSE;
    }

    if (!eglInitialize(_glx.egl.display, &_glx.egl.major, &_glx.egl.minor))
    {
        _glxInputError(GLX_API_UNAVAILABLE,
                        "EGL: Failed to initialize EGL: %s",
                        getEGLErrorString(eglGetError()));

        _glxTerminateEGL();
        return GLX_FALSE;
    }

    _glx.egl.KHR_create_context =
        extensionSupportedEGL("EGL_KHR_create_context");
    _glx.egl.KHR_create_context_no_error =
        extensionSupportedEGL("EGL_KHR_create_context_no_error");
    _glx.egl.KHR_gl_colorspace =
        extensionSupportedEGL("EGL_KHR_gl_colorspace");
    _glx.egl.KHR_get_all_proc_addresses =
        extensionSupportedEGL("EGL_KHR_get_all_proc_addresses");
    _glx.egl.KHR_context_flush_control =
        extensionSupportedEGL("EGL_KHR_context_flush_control");
    _glx.egl.EXT_present_opaque =
        extensionSupportedEGL("EGL_EXT_present_opaque");

    return GLX_TRUE;
}

void _glxTerminateEGL(void)
{
    if (_glx.egl.display)
    {
        eglTerminate(_glx.egl.display);
        _glx.egl.display = EGL_NO_DISPLAY;
    }

    // Free modules only after all wayland termination functions are called
    if (_glx.platform.platformID != GLX_PLATFORM_WAYLAND)
    {
        _glxPlatformFreeModule(_glx.egl.handle);
        _glx.egl.handle = NULL;
    }
}

#define SET_ATTRIB(a, v) \
{ \
    assert(((size_t) index + 1) < sizeof(attribs) / sizeof(attribs[0])); \
    attribs[index++] = a; \
    attribs[index++] = v; \
}

GLXbool _glxCreateContextEGL(_GLXwindow* window,
                               const _GLXctxconfig* ctxconfig,
                               const _GLXfbconfig* fbconfig)
{
    EGLint attribs[40];
    EGLConfig config;
    EGLContext share = NULL;
    EGLNativeWindowType native;
    int index = 0;

    if (!_glx.egl.display)
    {
        _glxInputError(GLX_API_UNAVAILABLE, "EGL: API not available");
        return GLX_FALSE;
    }

    if (ctxconfig->share)
        share = ctxconfig->share->context.egl.handle;

    if (!chooseEGLConfig(ctxconfig, fbconfig, &config))
        return GLX_FALSE;

    if (ctxconfig->client == GLX_OPENGL_ES_API)
    {
        if (!eglBindAPI(EGL_OPENGL_ES_API))
        {
            _glxInputError(GLX_API_UNAVAILABLE,
                            "EGL: Failed to bind OpenGL ES: %s",
                            getEGLErrorString(eglGetError()));
            return GLX_FALSE;
        }
    }
    else
    {
        if (!eglBindAPI(EGL_OPENGL_API))
        {
            _glxInputError(GLX_API_UNAVAILABLE,
                            "EGL: Failed to bind OpenGL: %s",
                            getEGLErrorString(eglGetError()));
            return GLX_FALSE;
        }
    }

    if (_glx.egl.KHR_create_context)
    {
        int mask = 0, flags = 0;

        if (ctxconfig->client == GLX_OPENGL_API)
        {
            if (ctxconfig->forward)
                flags |= EGL_CONTEXT_OPENGL_FORWARD_COMPATIBLE_BIT_KHR;

            if (ctxconfig->profile == GLX_OPENGL_CORE_PROFILE)
                mask |= EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR;
            else if (ctxconfig->profile == GLX_OPENGL_COMPAT_PROFILE)
                mask |= EGL_CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT_KHR;
        }

        if (ctxconfig->debug)
            flags |= EGL_CONTEXT_OPENGL_DEBUG_BIT_KHR;

        if (ctxconfig->robustness)
        {
            if (ctxconfig->robustness == GLX_NO_RESET_NOTIFICATION)
            {
                SET_ATTRIB(EGL_CONTEXT_OPENGL_RESET_NOTIFICATION_STRATEGY_KHR,
                           EGL_NO_RESET_NOTIFICATION_KHR);
            }
            else if (ctxconfig->robustness == GLX_LOSE_CONTEXT_ON_RESET)
            {
                SET_ATTRIB(EGL_CONTEXT_OPENGL_RESET_NOTIFICATION_STRATEGY_KHR,
                           EGL_LOSE_CONTEXT_ON_RESET_KHR);
            }

            flags |= EGL_CONTEXT_OPENGL_ROBUST_ACCESS_BIT_KHR;
        }

        if (ctxconfig->major != 1 || ctxconfig->minor != 0)
        {
            SET_ATTRIB(EGL_CONTEXT_MAJOR_VERSION_KHR, ctxconfig->major);
            SET_ATTRIB(EGL_CONTEXT_MINOR_VERSION_KHR, ctxconfig->minor);
        }

        if (ctxconfig->noerror)
        {
            if (_glx.egl.KHR_create_context_no_error)
                SET_ATTRIB(EGL_CONTEXT_OPENGL_NO_ERROR_KHR, true);
        }

        if (mask)
            SET_ATTRIB(EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR, mask);

        if (flags)
            SET_ATTRIB(EGL_CONTEXT_FLAGS_KHR, flags);
    }
    else
    {
        if (ctxconfig->client == GLX_OPENGL_ES_API)
            SET_ATTRIB(EGL_CONTEXT_CLIENT_VERSION, ctxconfig->major);
    }

    if (_glx.egl.KHR_context_flush_control)
    {
        if (ctxconfig->release == GLX_RELEASE_BEHAVIOR_NONE)
        {
            SET_ATTRIB(EGL_CONTEXT_RELEASE_BEHAVIOR_KHR,
                       EGL_CONTEXT_RELEASE_BEHAVIOR_NONE_KHR);
        }
        else if (ctxconfig->release == GLX_RELEASE_BEHAVIOR_FLUSH)
        {
            SET_ATTRIB(EGL_CONTEXT_RELEASE_BEHAVIOR_KHR,
                       EGL_CONTEXT_RELEASE_BEHAVIOR_FLUSH_KHR);
        }
    }

    SET_ATTRIB(EGL_NONE, EGL_NONE);

    window->context.egl.handle = eglCreateContext(_glx.egl.display,
                                                  config, share, attribs);

    if (window->context.egl.handle == EGL_NO_CONTEXT)
    {
        _glxInputError(GLX_VERSION_UNAVAILABLE,
                        "EGL: Failed to create context: %s",
                        getEGLErrorString(eglGetError()));
        return GLX_FALSE;
    }

    // Set up attributes for surface creation
    index = 0;

    if (fbconfig->sRGB)
    {
        if (_glx.egl.KHR_gl_colorspace)
            SET_ATTRIB(EGL_GL_COLORSPACE_KHR, EGL_GL_COLORSPACE_SRGB_KHR);
    }

    if (!fbconfig->doublebuffer)
        SET_ATTRIB(EGL_RENDER_BUFFER, EGL_SINGLE_BUFFER);

    if (_glx.platform.platformID == GLX_PLATFORM_WAYLAND)
    {
        if (_glx.egl.EXT_present_opaque)
            SET_ATTRIB(EGL_PRESENT_OPAQUE_EXT, !fbconfig->transparent);
    }

    if (_glx.egl.platform == EGL_PLATFORM_SURFACELESS_MESA)
    {
        int width, height;
        _glx.platform.getFramebufferSize(window, &width, &height);

        SET_ATTRIB(EGL_WIDTH, width);
        SET_ATTRIB(EGL_HEIGHT, height);
    }

    SET_ATTRIB(EGL_NONE, EGL_NONE);

    native = _glx.platform.getEGLNativeWindow(window);
    if (!_glx.egl.platform || _glx.egl.platform == EGL_PLATFORM_ANGLE_ANGLE)
    {
        // HACK: Also use non-platform function for ANGLE, as it does not
        //       implement eglCreatePlatformWindowSurfaceEXT despite reporting
        //       support for EGL_EXT_platform_base
        window->context.egl.surface =
            eglCreateWindowSurface(_glx.egl.display, config, native, attribs);
    }
    else if (_glx.egl.platform == EGL_PLATFORM_SURFACELESS_MESA)
    {
        // HACK: Use a pbuffer surface as the default framebuffer
        window->context.egl.surface =
            eglCreatePbufferSurface(_glx.egl.display, config, attribs);
    }
    else
    {
        window->context.egl.surface =
            eglCreatePlatformWindowSurfaceEXT(_glx.egl.display, config, native, attribs);
    }

    if (window->context.egl.surface == EGL_NO_SURFACE)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "EGL: Failed to create window surface: %s",
                        getEGLErrorString(eglGetError()));
        return GLX_FALSE;
    }

    window->context.egl.config = config;

    // Load the appropriate client library
    if (!_glx.egl.KHR_get_all_proc_addresses)
    {
        int i;
        const char** sonames;
        const char* es1sonames[] =
        {
#if defined(_GLX_GLESV1_LIBRARY)
            _GLX_GLESV1_LIBRARY,
#elif defined(_WIN32)
            "GLESv1_CM.dll",
            "libGLES_CM.dll",
#elif defined(__APPLE__)
            "libGLESv1_CM.dylib",
#elif defined(__OpenBSD__) || defined(__NetBSD__)
            "libGLESv1_CM.so",
#else
            "libGLESv1_CM.so.1",
            "libGLES_CM.so.1",
#endif
            NULL
        };
        const char* es2sonames[] =
        {
#if defined(_GLX_GLESV2_LIBRARY)
            _GLX_GLESV2_LIBRARY,
#elif defined(_WIN32)
            "GLESv2.dll",
            "libGLESv2.dll",
#elif defined(__APPLE__)
            "libGLESv2.dylib",
#elif defined(__CYGWIN__)
            "libGLESv2-2.so",
#elif defined(__OpenBSD__) || defined(__NetBSD__)
            "libGLESv2.so",
#else
            "libGLESv2.so.2",
#endif
            NULL
        };
        const char* glsonames[] =
        {
#if defined(_GLX_OPENGL_LIBRARY)
            _GLX_OPENGL_LIBRARY,
#elif defined(_WIN32)
#elif defined(__APPLE__)
#elif defined(__OpenBSD__) || defined(__NetBSD__)
            "libGL.so",
#else
            "libOpenGL.so.0",
            "libGL.so.1",
#endif
            NULL
        };

        if (ctxconfig->client == GLX_OPENGL_ES_API)
        {
            if (ctxconfig->major == 1)
                sonames = es1sonames;
            else
                sonames = es2sonames;
        }
        else
            sonames = glsonames;

        for (i = 0;  sonames[i];  i++)
        {
            // HACK: Match presence of lib prefix to increase chance of finding
            //       a matching pair in the jungle that is Win32 EGL/GLES
            if (_glx.egl.prefix != (strncmp(sonames[i], "lib", 3) == 0))
                continue;

            window->context.egl.client = _glxPlatformLoadModule(sonames[i]);
            if (window->context.egl.client)
                break;
        }

        if (!window->context.egl.client)
        {
            _glxInputError(GLX_API_UNAVAILABLE,
                            "EGL: Failed to load client library");
            return GLX_FALSE;
        }
    }

    window->context.makeCurrent = makeContextCurrentEGL;
    window->context.swapBuffers = swapBuffersEGL;
    window->context.swapInterval = swapIntervalEGL;
    window->context.extensionSupported = extensionSupportedEGL;
    window->context.getProcAddress = getProcAddressEGL;
    window->context.destroy = destroyContextEGL;

    return GLX_TRUE;
}

#undef SET_ATTRIB

// Returns the Visual and depth of the chosen EGLConfig
//
#if defined(_GLX_X11)
GLXbool _glxChooseVisualEGL(const _GLXwndconfig* wndconfig,
                              const _GLXctxconfig* ctxconfig,
                              const _GLXfbconfig* fbconfig,
                              Visual** visual, int* depth)
{
    XVisualInfo* result;
    XVisualInfo desired;
    EGLConfig native;
    EGLint visualID = 0, count = 0;
    const long vimask = VisualScreenMask | VisualIDMask;

    if (!chooseEGLConfig(ctxconfig, fbconfig, &native))
        return GLX_FALSE;

    eglGetConfigAttrib(_glx.egl.display, native,
                       EGL_NATIVE_VISUAL_ID, &visualID);

    desired.screen = _glx.x11.screen;
    desired.visualid = visualID;

    result = XGetVisualInfo(_glx.x11.display, vimask, &desired, &count);
    if (!result)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "EGL: Failed to retrieve Visual for EGLConfig");
        return GLX_FALSE;
    }

    *visual = result->visual;
    *depth = result->depth;

    XFree(result);
    return GLX_TRUE;
}
#endif // _GLX_X11


//////////////////////////////////////////////////////////////////////////
//////                        GLX native API                       //////
//////////////////////////////////////////////////////////////////////////

GLXAPI EGLDisplay glxGetEGLDisplay(void)
{
    _GLX_REQUIRE_INIT_OR_RETURN(EGL_NO_DISPLAY);
    return _glx.egl.display;
}

GLXAPI EGLContext glxGetEGLContext(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(EGL_NO_CONTEXT);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (window->context.source != GLX_EGL_CONTEXT_API)
    {
        if (_glx.platform.platformID != GLX_PLATFORM_WAYLAND ||
            window->context.source != GLX_NATIVE_CONTEXT_API)
        {
            _glxInputError(GLX_NO_WINDOW_CONTEXT, NULL);
            return EGL_NO_CONTEXT;
        }
    }

    return window->context.egl.handle;
}

GLXAPI EGLSurface glxGetEGLSurface(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(EGL_NO_SURFACE);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (window->context.source != GLX_EGL_CONTEXT_API)
    {
        if (_glx.platform.platformID != GLX_PLATFORM_WAYLAND ||
            window->context.source != GLX_NATIVE_CONTEXT_API)
        {
            _glxInputError(GLX_NO_WINDOW_CONTEXT, NULL);
            return EGL_NO_SURFACE;
        }
    }

    return window->context.egl.surface;
}

GLXAPI int glxGetEGLConfig(GLXwindow* handle, EGLConfig* config)
{
    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);
    assert(config != NULL);

    if (window->context.source != GLX_EGL_CONTEXT_API)
    {
        if (_glx.platform.platformID != GLX_PLATFORM_WAYLAND ||
            window->context.source != GLX_NATIVE_CONTEXT_API)
        {
            _glxInputError(GLX_NO_WINDOW_CONTEXT, NULL);
            return GLX_FALSE;
        }
    }

    *config = window->context.egl.config;
    return GLX_TRUE;
}

