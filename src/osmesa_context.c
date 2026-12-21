//========================================================================
// GLX 3.6 OSMesa - www.glx.org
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
#include <assert.h>

static void makeContextCurrentOSMesa(_GLXwindow* window)
{
    if (window)
    {
        int width, height;
        _glx.platform.getFramebufferSize(window, &width, &height);

        // Check to see if we need to allocate a new buffer
        if ((window->context.osmesa.buffer == NULL) ||
            (width != window->context.osmesa.width) ||
            (height != window->context.osmesa.height))
        {
            _glx_free(window->context.osmesa.buffer);

            // Allocate the new buffer (width * height * 8-bit RGBA)
            window->context.osmesa.buffer = _glx_calloc(4, (size_t) width * height);
            window->context.osmesa.width  = width;
            window->context.osmesa.height = height;
        }

        if (!OSMesaMakeCurrent(window->context.osmesa.handle,
                               window->context.osmesa.buffer,
                               GL_UNSIGNED_BYTE,
                               width, height))
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "OSMesa: Failed to make context current");
            return;
        }
    }

    _glxPlatformSetTls(&_glx.contextSlot, window);
}

static GLXglproc getProcAddressOSMesa(const char* procname)
{
    return (GLXglproc) OSMesaGetProcAddress(procname);
}

static void destroyContextOSMesa(_GLXwindow* window)
{
    if (window->context.osmesa.handle)
    {
        OSMesaDestroyContext(window->context.osmesa.handle);
        window->context.osmesa.handle = NULL;
    }

    if (window->context.osmesa.buffer)
    {
        _glx_free(window->context.osmesa.buffer);
        window->context.osmesa.width = 0;
        window->context.osmesa.height = 0;
    }
}

static void swapBuffersOSMesa(_GLXwindow* window)
{
    // No double buffering on OSMesa
}

static void swapIntervalOSMesa(int interval)
{
    // No swap interval on OSMesa
}

static int extensionSupportedOSMesa(const char* extension)
{
    // OSMesa does not have extensions
    return GLX_FALSE;
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxInitOSMesa(void)
{
    int i;
    const char* sonames[] =
    {
#if defined(_GLX_OSMESA_LIBRARY)
        _GLX_OSMESA_LIBRARY,
#elif defined(_WIN32)
        "libOSMesa.dll",
        "OSMesa.dll",
#elif defined(__APPLE__)
        "libOSMesa.8.dylib",
#elif defined(__CYGWIN__)
        "libOSMesa-8.so",
#elif defined(__OpenBSD__) || defined(__NetBSD__)
        "libOSMesa.so",
#else
        "libOSMesa.so.8",
        "libOSMesa.so.6",
#endif
        NULL
    };

    if (_glx.osmesa.handle)
        return GLX_TRUE;

    for (i = 0;  sonames[i];  i++)
    {
        _glx.osmesa.handle = _glxPlatformLoadModule(sonames[i]);
        if (_glx.osmesa.handle)
            break;
    }

    if (!_glx.osmesa.handle)
    {
        _glxInputError(GLX_API_UNAVAILABLE, "OSMesa: Library not found");
        return GLX_FALSE;
    }

    _glx.osmesa.CreateContextExt = (PFN_OSMesaCreateContextExt)
        _glxPlatformGetModuleSymbol(_glx.osmesa.handle, "OSMesaCreateContextExt");
    _glx.osmesa.CreateContextAttribs = (PFN_OSMesaCreateContextAttribs)
        _glxPlatformGetModuleSymbol(_glx.osmesa.handle, "OSMesaCreateContextAttribs");
    _glx.osmesa.DestroyContext = (PFN_OSMesaDestroyContext)
        _glxPlatformGetModuleSymbol(_glx.osmesa.handle, "OSMesaDestroyContext");
    _glx.osmesa.MakeCurrent = (PFN_OSMesaMakeCurrent)
        _glxPlatformGetModuleSymbol(_glx.osmesa.handle, "OSMesaMakeCurrent");
    _glx.osmesa.GetColorBuffer = (PFN_OSMesaGetColorBuffer)
        _glxPlatformGetModuleSymbol(_glx.osmesa.handle, "OSMesaGetColorBuffer");
    _glx.osmesa.GetDepthBuffer = (PFN_OSMesaGetDepthBuffer)
        _glxPlatformGetModuleSymbol(_glx.osmesa.handle, "OSMesaGetDepthBuffer");
    _glx.osmesa.GetProcAddress = (PFN_OSMesaGetProcAddress)
        _glxPlatformGetModuleSymbol(_glx.osmesa.handle, "OSMesaGetProcAddress");

    if (!_glx.osmesa.CreateContextExt ||
        !_glx.osmesa.DestroyContext ||
        !_glx.osmesa.MakeCurrent ||
        !_glx.osmesa.GetColorBuffer ||
        !_glx.osmesa.GetDepthBuffer ||
        !_glx.osmesa.GetProcAddress)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "OSMesa: Failed to load required entry points");

        _glxTerminateOSMesa();
        return GLX_FALSE;
    }

    return GLX_TRUE;
}

void _glxTerminateOSMesa(void)
{
    _glxPlatformFreeModule(_glx.osmesa.handle);
    _glx.osmesa.handle = NULL;
}

#define SET_ATTRIB(a, v) \
{ \
    assert(((size_t) index + 1) < sizeof(attribs) / sizeof(attribs[0])); \
    attribs[index++] = a; \
    attribs[index++] = v; \
}

GLXbool _glxCreateContextOSMesa(_GLXwindow* window,
                                  const _GLXctxconfig* ctxconfig,
                                  const _GLXfbconfig* fbconfig)
{
    OSMesaContext share = NULL;
    const int accumBits = fbconfig->accumRedBits +
                          fbconfig->accumGreenBits +
                          fbconfig->accumBlueBits +
                          fbconfig->accumAlphaBits;

    if (ctxconfig->client == GLX_OPENGL_ES_API)
    {
        _glxInputError(GLX_API_UNAVAILABLE,
                        "OSMesa: OpenGL ES is not available on OSMesa");
        return GLX_FALSE;
    }

    if (ctxconfig->share)
        share = ctxconfig->share->context.osmesa.handle;

    if (OSMesaCreateContextAttribs)
    {
        int index = 0, attribs[40];

        SET_ATTRIB(OSMESA_FORMAT, OSMESA_RGBA);
        SET_ATTRIB(OSMESA_DEPTH_BITS, fbconfig->depthBits);
        SET_ATTRIB(OSMESA_STENCIL_BITS, fbconfig->stencilBits);
        SET_ATTRIB(OSMESA_ACCUM_BITS, accumBits);

        if (ctxconfig->profile == GLX_OPENGL_CORE_PROFILE)
        {
            SET_ATTRIB(OSMESA_PROFILE, OSMESA_CORE_PROFILE);
        }
        else if (ctxconfig->profile == GLX_OPENGL_COMPAT_PROFILE)
        {
            SET_ATTRIB(OSMESA_PROFILE, OSMESA_COMPAT_PROFILE);
        }

        if (ctxconfig->major != 1 || ctxconfig->minor != 0)
        {
            SET_ATTRIB(OSMESA_CONTEXT_MAJOR_VERSION, ctxconfig->major);
            SET_ATTRIB(OSMESA_CONTEXT_MINOR_VERSION, ctxconfig->minor);
        }

        if (ctxconfig->forward)
        {
            _glxInputError(GLX_VERSION_UNAVAILABLE,
                            "OSMesa: Forward-compatible contexts not supported");
            return GLX_FALSE;
        }

        SET_ATTRIB(0, 0);

        window->context.osmesa.handle =
            OSMesaCreateContextAttribs(attribs, share);
    }
    else
    {
        if (ctxconfig->profile)
        {
            _glxInputError(GLX_VERSION_UNAVAILABLE,
                            "OSMesa: OpenGL profiles unavailable");
            return GLX_FALSE;
        }

        window->context.osmesa.handle =
            OSMesaCreateContextExt(OSMESA_RGBA,
                                   fbconfig->depthBits,
                                   fbconfig->stencilBits,
                                   accumBits,
                                   share);
    }

    if (window->context.osmesa.handle == NULL)
    {
        _glxInputError(GLX_VERSION_UNAVAILABLE,
                        "OSMesa: Failed to create context");
        return GLX_FALSE;
    }

    window->context.makeCurrent = makeContextCurrentOSMesa;
    window->context.swapBuffers = swapBuffersOSMesa;
    window->context.swapInterval = swapIntervalOSMesa;
    window->context.extensionSupported = extensionSupportedOSMesa;
    window->context.getProcAddress = getProcAddressOSMesa;
    window->context.destroy = destroyContextOSMesa;

    return GLX_TRUE;
}

#undef SET_ATTRIB


//////////////////////////////////////////////////////////////////////////
//////                        GLX native API                       //////
//////////////////////////////////////////////////////////////////////////

GLXAPI int glxGetOSMesaColorBuffer(GLXwindow* handle, int* width,
                                     int* height, int* format, void** buffer)
{
    void* mesaBuffer;
    GLint mesaWidth, mesaHeight, mesaFormat;

    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (window->context.source != GLX_OSMESA_CONTEXT_API)
    {
        _glxInputError(GLX_NO_WINDOW_CONTEXT, NULL);
        return GLX_FALSE;
    }

    if (!OSMesaGetColorBuffer(window->context.osmesa.handle,
                              &mesaWidth, &mesaHeight,
                              &mesaFormat, &mesaBuffer))
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "OSMesa: Failed to retrieve color buffer");
        return GLX_FALSE;
    }

    if (width)
        *width = mesaWidth;
    if (height)
        *height = mesaHeight;
    if (format)
        *format = mesaFormat;
    if (buffer)
        *buffer = mesaBuffer;

    return GLX_TRUE;
}

GLXAPI int glxGetOSMesaDepthBuffer(GLXwindow* handle,
                                     int* width, int* height,
                                     int* bytesPerValue,
                                     void** buffer)
{
    void* mesaBuffer;
    GLint mesaWidth, mesaHeight, mesaBytes;

    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (window->context.source != GLX_OSMESA_CONTEXT_API)
    {
        _glxInputError(GLX_NO_WINDOW_CONTEXT, NULL);
        return GLX_FALSE;
    }

    if (!OSMesaGetDepthBuffer(window->context.osmesa.handle,
                              &mesaWidth, &mesaHeight,
                              &mesaBytes, &mesaBuffer))
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "OSMesa: Failed to retrieve depth buffer");
        return GLX_FALSE;
    }

    if (width)
        *width = mesaWidth;
    if (height)
        *height = mesaHeight;
    if (bytesPerValue)
        *bytesPerValue = mesaBytes;
    if (buffer)
        *buffer = mesaBuffer;

    return GLX_TRUE;
}

GLXAPI OSMesaContext glxGetOSMesaContext(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    if (window->context.source != GLX_OSMESA_CONTEXT_API)
    {
        _glxInputError(GLX_NO_WINDOW_CONTEXT, NULL);
        return NULL;
    }

    return window->context.osmesa.handle;
}

