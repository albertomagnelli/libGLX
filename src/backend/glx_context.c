//========================================================================
// GLX 3.6 GLX - www.glx.org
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

#include <string.h>
#include <stdlib.h>
#include <assert.h>

#ifndef GLXBadProfileARB
 #define GLXBadProfileARB 13
#endif


// Returns the specified attribute of the specified GLXFBConfig
//
static int getGLXFBConfigAttrib(GLXFBConfig fbconfig, int attrib)
{
    int value;
    glXGetFBConfigAttrib(_glx.x11.display, fbconfig, attrib, &value);
    return value;
}

// Return the GLXFBConfig most closely matching the specified hints
//
static GLXbool chooseGLXFBConfig(const _GLXfbconfig* desired,
                                  GLXFBConfig* result)
{
    GLXFBConfig* nativeConfigs;
    _GLXfbconfig* usableConfigs;
    const _GLXfbconfig* closest;
    int nativeCount, usableCount;
    const char* vendor;
    GLXbool trustWindowBit = GLX_TRUE;

    // HACK: This is a (hopefully temporary) workaround for Chromium
    //       (VirtualBox GL) not setting the window bit on any GLXFBConfigs
    vendor = glXGetClientString(_glx.x11.display, GLXW_VENDOR);
    if (vendor && strcmp(vendor, "Chromium") == 0)
        trustWindowBit = GLX_FALSE;

    nativeConfigs =
        glXGetFBConfigs(_glx.x11.display, _glx.x11.screen, &nativeCount);
    if (!nativeConfigs || !nativeCount)
    {
        _glxInputError(GLX_API_UNAVAILABLE, "GLX: No GLXFBConfigs returned");
        return GLX_FALSE;
    }

    usableConfigs = _glx_calloc(nativeCount, sizeof(_GLXfbconfig));
    usableCount = 0;

    for (int i = 0;  i < nativeCount;  i++)
    {
        const GLXFBConfig n = nativeConfigs[i];
        _GLXfbconfig* u = usableConfigs + usableCount;

        // Only consider RGBA GLXFBConfigs
        if (!(getGLXFBConfigAttrib(n, GLXW_RENDER_TYPE) & GLXW_RGBA_BIT))
            continue;

        // Only consider window GLXFBConfigs
        if (!(getGLXFBConfigAttrib(n, GLXW_DRAWABLE_TYPE) & GLXW_WINDOW_BIT))
        {
            if (trustWindowBit)
                continue;
        }

        if (getGLXFBConfigAttrib(n, GLXW_DOUBLEBUFFER) != desired->doublebuffer)
            continue;

        if (desired->transparent)
        {
            XVisualInfo* vi = glXGetVisualFromFBConfig(_glx.x11.display, n);
            if (vi)
            {
                u->transparent = _glxIsVisualTransparentX11(vi->visual);
                XFree(vi);
            }
        }

        u->redBits = getGLXFBConfigAttrib(n, GLXW_RED_SIZE);
        u->greenBits = getGLXFBConfigAttrib(n, GLXW_GREEN_SIZE);
        u->blueBits = getGLXFBConfigAttrib(n, GLXW_BLUE_SIZE);

        u->alphaBits = getGLXFBConfigAttrib(n, GLXW_ALPHA_SIZE);
        u->depthBits = getGLXFBConfigAttrib(n, GLXW_DEPTH_SIZE);
        u->stencilBits = getGLXFBConfigAttrib(n, GLXW_STENCIL_SIZE);

        u->accumRedBits = getGLXFBConfigAttrib(n, GLXW_ACCUM_RED_SIZE);
        u->accumGreenBits = getGLXFBConfigAttrib(n, GLXW_ACCUM_GREEN_SIZE);
        u->accumBlueBits = getGLXFBConfigAttrib(n, GLXW_ACCUM_BLUE_SIZE);
        u->accumAlphaBits = getGLXFBConfigAttrib(n, GLXW_ACCUM_ALPHA_SIZE);

        u->auxBuffers = getGLXFBConfigAttrib(n, GLXW_AUX_BUFFERS);
        u->stereo = getGLXFBConfigAttrib(n, GLXW_STEREO);

        if (_glx.glx.ARB_multisample)
            u->samples = getGLXFBConfigAttrib(n, GLXW_SAMPLES);

        if (_glx.glx.ARB_framebuffer_sRGB || _glx.glx.EXT_framebuffer_sRGB)
            u->sRGB = getGLXFBConfigAttrib(n, GLXW_FRAMEBUFFER_SRGB_CAPABLE_ARB);

        u->handle = (uintptr_t) n;
        usableCount++;
    }

    closest = _glxChooseFBConfig(desired, usableConfigs, usableCount);
    if (closest)
        *result = (GLXFBConfig) closest->handle;

    XFree(nativeConfigs);
    _glx_free(usableConfigs);

    return closest != NULL;
}

// Create the OpenGL context using legacy API
//
static GLXContext createLegacyContextGLX(_GLXwindow* window,
                                         GLXFBConfig fbconfig,
                                         GLXContext share)
{
    return glXCreateNewContext(_glx.x11.display,
                               fbconfig,
                               GLXW_RGBA_TYPE,
                               share,
                               True);
}

static void makeContextCurrentGLX(_GLXwindow* window)
{
    if (window)
    {
        if (!glXMakeCurrent(_glx.x11.display,
                            window->context.glx.window,
                            window->context.glx.handle))
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "GLX: Failed to make context current");
            return;
        }
    }
    else
    {
        if (!glXMakeCurrent(_glx.x11.display, None, NULL))
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "GLX: Failed to clear current context");
            return;
        }
    }

    _glxPlatformSetTls(&_glx.contextSlot, window);
}

static void swapBuffersGLX(_GLXwindow* window)
{
    glXSwapBuffers(_glx.x11.display, window->context.glx.window);
}

static void swapIntervalGLX(int interval)
{
    _GLXwindow* window = _glxPlatformGetTls(&_glx.contextSlot);
    assert(window != NULL);

    if (_glx.glx.EXT_swap_control)
    {
        _glx.glx.SwapIntervalEXT(_glx.x11.display,
                                  window->context.glx.window,
                                  interval);
    }
    else if (_glx.glx.MESA_swap_control)
        _glx.glx.SwapIntervalMESA(interval);
    else if (_glx.glx.SGI_swap_control)
    {
        if (interval > 0)
            _glx.glx.SwapIntervalSGI(interval);
    }
}

static int extensionSupportedGLX(const char* extension)
{
    const char* extensions =
        glXQueryExtensionsString(_glx.x11.display, _glx.x11.screen);
    if (extensions)
    {
        if (_glxStringInExtensionString(extension, extensions))
            return GLX_TRUE;
    }

    return GLX_FALSE;
}

static GLXglproc getProcAddressGLX(const char* procname)
{
    if (_glx.glx.GetProcAddress)
        return _glx.glx.GetProcAddress((const GLubyte*) procname);
    else if (_glx.glx.GetProcAddressARB)
        return _glx.glx.GetProcAddressARB((const GLubyte*) procname);
    else
    {
        // NOTE: glvnd provides GLX 1.4, so this can only happen with libGL
        return _glxPlatformGetModuleSymbol(_glx.glx.handle, procname);
    }
}

static void destroyContextGLX(_GLXwindow* window)
{
    if (window->context.glx.window)
    {
        glXDestroyWindow(_glx.x11.display, window->context.glx.window);
        window->context.glx.window = None;
    }

    if (window->context.glx.handle)
    {
        glXDestroyContext(_glx.x11.display, window->context.glx.handle);
        window->context.glx.handle = NULL;
    }
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxInitGLX(void)
{
    const char* sonames[] =
    {
#if defined(_GLX_GLX_LIBRARY)
        _GLX_GLX_LIBRARY,
#elif defined(__CYGWIN__)
        "libGL-1.so",
#elif defined(__OpenBSD__) || defined(__NetBSD__)
        "libGL.so",
#else
        "libGLX.so.0",
        "libGL.so.1",
        "libGL.so",
#endif
        NULL
    };

    if (_glx.glx.handle)
        return GLX_TRUE;

    for (int i = 0;  sonames[i];  i++)
    {
        _glx.glx.handle = _glxPlatformLoadModule(sonames[i]);
        if (_glx.glx.handle)
            break;
    }

    if (!_glx.glx.handle)
    {
        _glxInputError(GLX_API_UNAVAILABLE, "GLX: Failed to load GLX");
        return GLX_FALSE;
    }

    _glx.glx.GetFBConfigs = (PFNGLXGETFBCONFIGSPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXGetFBConfigs");
    _glx.glx.GetFBConfigAttrib = (PFNGLXGETFBCONFIGATTRIBPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXGetFBConfigAttrib");
    _glx.glx.GetClientString = (PFNGLXGETCLIENTSTRINGPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXGetClientString");
    _glx.glx.QueryExtension = (PFNGLXQUERYEXTENSIONPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXQueryExtension");
    _glx.glx.QueryVersion = (PFNGLXQUERYVERSIONPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXQueryVersion");
    _glx.glx.DestroyContext = (PFNGLXDESTROYCONTEXTPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXDestroyContext");
    _glx.glx.MakeCurrent = (PFNGLXMAKECURRENTPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXMakeCurrent");
    _glx.glx.SwapBuffers = (PFNGLXSWAPBUFFERSPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXSwapBuffers");
    _glx.glx.QueryExtensionsString = (PFNGLXQUERYEXTENSIONSSTRINGPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXQueryExtensionsString");
    _glx.glx.CreateNewContext = (PFNGLXCREATENEWCONTEXTPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXCreateNewContext");
    _glx.glx.CreateWindow = (PFNGLXCREATEWINDOWPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXCreateWindow");
    _glx.glx.DestroyWindow = (PFNGLXDESTROYWINDOWPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXDestroyWindow");
    _glx.glx.GetVisualFromFBConfig = (PFNGLXGETVISUALFROMFBCONFIGPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXGetVisualFromFBConfig");

    if (!_glx.glx.GetFBConfigs ||
        !_glx.glx.GetFBConfigAttrib ||
        !_glx.glx.GetClientString ||
        !_glx.glx.QueryExtension ||
        !_glx.glx.QueryVersion ||
        !_glx.glx.DestroyContext ||
        !_glx.glx.MakeCurrent ||
        !_glx.glx.SwapBuffers ||
        !_glx.glx.QueryExtensionsString ||
        !_glx.glx.CreateNewContext ||
        !_glx.glx.CreateWindow ||
        !_glx.glx.DestroyWindow ||
        !_glx.glx.GetVisualFromFBConfig)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "GLX: Failed to load required entry points");
        return GLX_FALSE;
    }

    // NOTE: Unlike GLX 1.3 entry points these are not required to be present
    _glx.glx.GetProcAddress = (PFNGLXGETPROCADDRESSPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXGetProcAddress");
    _glx.glx.GetProcAddressARB = (PFNGLXGETPROCADDRESSPROC)
        _glxPlatformGetModuleSymbol(_glx.glx.handle, "glXGetProcAddressARB");

    if (!glXQueryExtension(_glx.x11.display,
                           &_glx.glx.errorBase,
                           &_glx.glx.eventBase))
    {
        _glxInputError(GLX_API_UNAVAILABLE, "GLX: GLX extension not found");
        return GLX_FALSE;
    }

    if (!glXQueryVersion(_glx.x11.display, &_glx.glx.major, &_glx.glx.minor))
    {
        _glxInputError(GLX_API_UNAVAILABLE,
                        "GLX: Failed to query GLX version");
        return GLX_FALSE;
    }

    if (_glx.glx.major == 1 && _glx.glx.minor < 3)
    {
        _glxInputError(GLX_API_UNAVAILABLE,
                        "GLX: GLX version 1.3 is required");
        return GLX_FALSE;
    }

    if (extensionSupportedGLX("GLX_EXT_swap_control"))
    {
        _glx.glx.SwapIntervalEXT = (PFNGLXSWAPINTERVALEXTPROC)
            getProcAddressGLX("glXSwapIntervalEXT");

        if (_glx.glx.SwapIntervalEXT)
            _glx.glx.EXT_swap_control = true;
    }

    if (extensionSupportedGLX("GLX_SGI_swap_control"))
    {
        _glx.glx.SwapIntervalSGI = (PFNGLXSWAPINTERVALSGIPROC)
            getProcAddressGLX("glXSwapIntervalSGI");

        if (_glx.glx.SwapIntervalSGI)
            _glx.glx.SGI_swap_control = true;
    }

    if (extensionSupportedGLX("GLX_MESA_swap_control"))
    {
        _glx.glx.SwapIntervalMESA = (PFNGLXSWAPINTERVALMESAPROC)
            getProcAddressGLX("glXSwapIntervalMESA");

        if (_glx.glx.SwapIntervalMESA)
            _glx.glx.MESA_swap_control = true;
    }

    if (extensionSupportedGLX("GLX_ARB_multisample"))
        _glx.glx.ARB_multisample = true;

    if (extensionSupportedGLX("GLX_ARB_framebuffer_sRGB"))
        _glx.glx.ARB_framebuffer_sRGB = true;

    if (extensionSupportedGLX("GLX_EXT_framebuffer_sRGB"))
        _glx.glx.EXT_framebuffer_sRGB = true;

    if (extensionSupportedGLX("GLX_ARB_create_context"))
    {
        _glx.glx.CreateContextAttribsARB = (PFNGLXCREATECONTEXTATTRIBSARBPROC)
            getProcAddressGLX("glXCreateContextAttribsARB");

        if (_glx.glx.CreateContextAttribsARB)
            _glx.glx.ARB_create_context = true;
    }

    if (extensionSupportedGLX("GLX_ARB_create_context_robustness"))
        _glx.glx.ARB_create_context_robustness = true;

    if (extensionSupportedGLX("GLX_ARB_create_context_profile"))
        _glx.glx.ARB_create_context_profile = true;

    if (extensionSupportedGLX("GLX_EXT_create_context_es2_profile"))
        _glx.glx.EXT_create_context_es2_profile = true;

    if (extensionSupportedGLX("GLX_ARB_create_context_no_error"))
        _glx.glx.ARB_create_context_no_error = true;

    if (extensionSupportedGLX("GLX_ARB_context_flush_control"))
        _glx.glx.ARB_context_flush_control = true;

    return GLX_TRUE;
}

void _glxTerminateGLX(void)
{
    // NOTE: This function must not call any X11 functions, as it is called
    //       after XCloseDisplay (see _glxTerminateX11 for details)

    _glxPlatformFreeModule(_glx.glx.handle);
    _glx.glx.handle = NULL;
}

#define SET_ATTRIB(a, v) \
{ \
    assert(((size_t) index + 1) < sizeof(attribs) / sizeof(attribs[0])); \
    attribs[index++] = a; \
    attribs[index++] = v; \
}

GLXbool _glxCreateContextGLX(_GLXwindow* window,
                               const _GLXctxconfig* ctxconfig,
                               const _GLXfbconfig* fbconfig)
{
    int attribs[40];
    GLXFBConfig native = NULL;
    GLXContext share = NULL;

    if (ctxconfig->share)
        share = ctxconfig->share->context.glx.handle;

    if (!chooseGLXFBConfig(fbconfig, &native))
    {
        _glxInputError(GLX_FORMAT_UNAVAILABLE,
                        "GLX: Failed to find a suitable GLXFBConfig");
        return GLX_FALSE;
    }

    if (ctxconfig->client == GLX_OPENGL_ES_API)
    {
        if (!_glx.glx.ARB_create_context ||
            !_glx.glx.ARB_create_context_profile ||
            !_glx.glx.EXT_create_context_es2_profile)
        {
            _glxInputError(GLX_API_UNAVAILABLE,
                            "GLX: OpenGL ES requested but GLX_EXT_create_context_es2_profile is unavailable");
            return GLX_FALSE;
        }
    }

    if (ctxconfig->forward)
    {
        if (!_glx.glx.ARB_create_context)
        {
            _glxInputError(GLX_VERSION_UNAVAILABLE,
                            "GLX: Forward compatibility requested but GLX_ARB_create_context_profile is unavailable");
            return GLX_FALSE;
        }
    }

    if (ctxconfig->profile)
    {
        if (!_glx.glx.ARB_create_context ||
            !_glx.glx.ARB_create_context_profile)
        {
            _glxInputError(GLX_VERSION_UNAVAILABLE,
                            "GLX: An OpenGL profile requested but GLX_ARB_create_context_profile is unavailable");
            return GLX_FALSE;
        }
    }

    _glxGrabErrorHandlerX11();

    if (_glx.glx.ARB_create_context)
    {
        int index = 0, mask = 0, flags = 0;

        if (ctxconfig->client == GLX_OPENGL_API)
        {
            if (ctxconfig->forward)
                flags |= GLX_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB;

            if (ctxconfig->profile == GLX_OPENGL_CORE_PROFILE)
                mask |= GLX_CONTEXT_CORE_PROFILE_BIT_ARB;
            else if (ctxconfig->profile == GLX_OPENGL_COMPAT_PROFILE)
                mask |= GLX_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB;
        }
        else
            mask |= GLX_CONTEXT_ES2_PROFILE_BIT_EXT;

        if (ctxconfig->debug)
            flags |= GLX_CONTEXT_DEBUG_BIT_ARB;

        if (ctxconfig->robustness)
        {
            if (_glx.glx.ARB_create_context_robustness)
            {
                if (ctxconfig->robustness == GLX_NO_RESET_NOTIFICATION)
                {
                    SET_ATTRIB(GLX_CONTEXT_RESET_NOTIFICATION_STRATEGY_ARB,
                               GLX_NO_RESET_NOTIFICATION_ARB);
                }
                else if (ctxconfig->robustness == GLX_LOSE_CONTEXT_ON_RESET)
                {
                    SET_ATTRIB(GLX_CONTEXT_RESET_NOTIFICATION_STRATEGY_ARB,
                               GLX_LOSE_CONTEXT_ON_RESET_ARB);
                }

                flags |= GLX_CONTEXT_ROBUST_ACCESS_BIT_ARB;
            }
        }

        if (ctxconfig->release)
        {
            if (_glx.glx.ARB_context_flush_control)
            {
                if (ctxconfig->release == GLX_RELEASE_BEHAVIOR_NONE)
                {
                    SET_ATTRIB(GLX_CONTEXT_RELEASE_BEHAVIOR_ARB,
                               GLX_CONTEXT_RELEASE_BEHAVIOR_NONE_ARB);
                }
                else if (ctxconfig->release == GLX_RELEASE_BEHAVIOR_FLUSH)
                {
                    SET_ATTRIB(GLX_CONTEXT_RELEASE_BEHAVIOR_ARB,
                               GLX_CONTEXT_RELEASE_BEHAVIOR_FLUSH_ARB);
                }
            }
        }

        if (ctxconfig->noerror)
        {
            if (_glx.glx.ARB_create_context_no_error)
                SET_ATTRIB(GLX_CONTEXT_OPENGL_NO_ERROR_ARB, GLX_TRUE);
        }

        // NOTE: Only request an explicitly versioned context when necessary, as
        //       explicitly requesting version 1.0 does not always return the
        //       highest version supported by the driver
        if (ctxconfig->major != 1 || ctxconfig->minor != 0)
        {
            SET_ATTRIB(GLX_CONTEXT_MAJOR_VERSION_ARB, ctxconfig->major);
            SET_ATTRIB(GLX_CONTEXT_MINOR_VERSION_ARB, ctxconfig->minor);
        }

        if (mask)
            SET_ATTRIB(GLX_CONTEXT_PROFILE_MASK_ARB, mask);

        if (flags)
            SET_ATTRIB(GLX_CONTEXT_FLAGS_ARB, flags);

        SET_ATTRIB(None, None);

        window->context.glx.handle =
            _glx.glx.CreateContextAttribsARB(_glx.x11.display,
                                              native,
                                              share,
                                              True,
                                              attribs);

        // HACK: This is a fallback for broken versions of the Mesa
        //       implementation of GLX_ARB_create_context_profile that fail
        //       default 1.0 context creation with a GLXBadProfileARB error in
        //       violation of the extension spec
        if (!window->context.glx.handle)
        {
            if (_glx.x11.errorCode == _glx.glx.errorBase + GLXBadProfileARB &&
                ctxconfig->client == GLX_OPENGL_API &&
                ctxconfig->profile == GLX_OPENGL_ANY_PROFILE &&
                ctxconfig->forward == GLX_FALSE)
            {
                window->context.glx.handle =
                    createLegacyContextGLX(window, native, share);
            }
        }
    }
    else
    {
        window->context.glx.handle =
            createLegacyContextGLX(window, native, share);
    }

    _glxReleaseErrorHandlerX11();

    if (!window->context.glx.handle)
    {
        _glxInputErrorX11(GLX_VERSION_UNAVAILABLE, "GLX: Failed to create context");
        return GLX_FALSE;
    }

    window->context.glx.window =
        glXCreateWindow(_glx.x11.display, native, window->x11.handle, NULL);
    if (!window->context.glx.window)
    {
        _glxInputError(GLX_PLATFORM_ERROR, "GLX: Failed to create window");
        return GLX_FALSE;
    }

    window->context.glx.fbconfig = native;

    window->context.makeCurrent = makeContextCurrentGLX;
    window->context.swapBuffers = swapBuffersGLX;
    window->context.swapInterval = swapIntervalGLX;
    window->context.extensionSupported = extensionSupportedGLX;
    window->context.getProcAddress = getProcAddressGLX;
    window->context.destroy = destroyContextGLX;

    return GLX_TRUE;
}

#undef SET_ATTRIB

// Returns the Visual and depth of the chosen GLXFBConfig
//
GLXbool _glxChooseVisualGLX(const _GLXwndconfig* wndconfig,
                              const _GLXctxconfig* ctxconfig,
                              const _GLXfbconfig* fbconfig,
                              Visual** visual, int* depth)
{
    GLXFBConfig native;
    XVisualInfo* result;

    if (!chooseGLXFBConfig(fbconfig, &native))
    {
        _glxInputError(GLX_FORMAT_UNAVAILABLE,
                        "GLX: Failed to find a suitable GLXFBConfig");
        return GLX_FALSE;
    }

    result = glXGetVisualFromFBConfig(_glx.x11.display, native);
    if (!result)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "GLX: Failed to retrieve Visual for GLXFBConfig");
        return GLX_FALSE;
    }

    *visual = result->visual;
    *depth  = result->depth;

    XFree(result);
    return GLX_TRUE;
}


//////////////////////////////////////////////////////////////////////////
//////                        GLX native API                       //////
//////////////////////////////////////////////////////////////////////////

GLXAPI GLXContext glxGetGLXContext(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (_glx.platform.platformID != GLX_PLATFORM_X11)
    {
        _glxInputError(GLX_PLATFORM_UNAVAILABLE, "GLX: Platform not initialized");
        return NULL;
    }

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (window->context.source != GLX_NATIVE_CONTEXT_API)
    {
        _glxInputError(GLX_NO_WINDOW_CONTEXT, NULL);
        return NULL;
    }

    return window->context.glx.handle;
}

GLXAPI GLXWindow glxGetGLXWindow(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(None);

    if (_glx.platform.platformID != GLX_PLATFORM_X11)
    {
        _glxInputError(GLX_PLATFORM_UNAVAILABLE, "GLX: Platform not initialized");
        return None;
    }

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (window->context.source != GLX_NATIVE_CONTEXT_API)
    {
        _glxInputError(GLX_NO_WINDOW_CONTEXT, NULL);
        return None;
    }

    return window->context.glx.window;
}

GLXAPI int glxGetGLXFBConfig(GLXwindow* handle, GLXFBConfig* config)
{
    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    if (_glx.platform.platformID != GLX_PLATFORM_X11)
    {
        _glxInputError(GLX_PLATFORM_UNAVAILABLE, "GLX: Platform not initialized");
        return GLX_FALSE;
    }

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);
    assert(config != NULL);

    if (window->context.source != GLX_NATIVE_CONTEXT_API)
    {
        _glxInputError(GLX_NO_WINDOW_CONTEXT, NULL);
        return GLX_FALSE;
    }

    *config = window->context.glx.fbconfig;
    return GLX_TRUE;
}

#endif // _GLX_X11

