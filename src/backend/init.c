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
#include <stdio.h>
#include <stdarg.h>
#include <assert.h>


// NOTE: The global variables below comprise all mutable global data in GLX
//       Any other mutable global variable is a bug

// This contains all mutable state shared between compilation units of GLX
//
_GLXlibrary _glx = { GLX_FALSE };

// These are outside of _glx so they can be used before initialization and
// after termination without special handling when _glx is cleared to zero
//
static _GLXerror _glxMainThreadError;
static GLXerrorfun _glxErrorCallback;
static GLXallocator _glxInitAllocator;
static _GLXinitconfig _glxInitHints =
{
    .hatButtons = true,
    .angleType = GLX_ANGLE_PLATFORM_TYPE_NONE,
    .platformID = GLX_ANY_PLATFORM,
    .vulkanLoader = NULL,
    .ns =
    {
        .menubar = true,
        .chdir = true
    },
    .x11 =
    {
        .xcbVulkanSurface = true,
    },
    .wl =
    {
        .libdecorMode = GLX_WAYLAND_PREFER_LIBDECOR
    },
};

// The allocation function used when no custom allocator is set
//
static void* defaultAllocate(size_t size, void* user)
{
    return malloc(size);
}

// The deallocation function used when no custom allocator is set
//
static void defaultDeallocate(void* block, void* user)
{
    free(block);
}

// The reallocation function used when no custom allocator is set
//
static void* defaultReallocate(void* block, size_t size, void* user)
{
    return realloc(block, size);
}

// Terminate the library
//
static void terminate(void)
{
    int i;

    memset(&_glx.callbacks, 0, sizeof(_glx.callbacks));

    while (_glx.windowListHead)
        glxDestroyWindow((GLXwindow*) _glx.windowListHead);

    while (_glx.cursorListHead)
        glxDestroyCursor((GLXcursor*) _glx.cursorListHead);

    for (i = 0;  i < _glx.monitorCount;  i++)
    {
        _GLXmonitor* monitor = _glx.monitors[i];
        if (monitor->originalRamp.size)
            _glx.platform.setGammaRamp(monitor, &monitor->originalRamp);
        _glxFreeMonitor(monitor);
    }

    _glx_free(_glx.monitors);
    _glx.monitors = NULL;
    _glx.monitorCount = 0;

    _glx_free(_glx.mappings);
    _glx.mappings = NULL;
    _glx.mappingCount = 0;

    _glxTerminateVulkan();
    _glx.platform.terminateJoysticks();
    _glx.platform.terminate();

    _glx.initialized = GLX_FALSE;

    while (_glx.errorListHead)
    {
        _GLXerror* error = _glx.errorListHead;
        _glx.errorListHead = error->next;
        _glx_free(error);
    }

    _glxPlatformDestroyTls(&_glx.contextSlot);
    _glxPlatformDestroyTls(&_glx.errorSlot);
    _glxPlatformDestroyMutex(&_glx.errorLock);

    memset(&_glx, 0, sizeof(_glx));
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

// Encode a Unicode code point to a UTF-8 stream
// Based on cutef8 by Jeff Bezanson (Public Domain)
//
size_t _glxEncodeUTF8(char* s, uint32_t codepoint)
{
    size_t count = 0;

    if (codepoint < 0x80)
        s[count++] = (char) codepoint;
    else if (codepoint < 0x800)
    {
        s[count++] = (codepoint >> 6) | 0xc0;
        s[count++] = (codepoint & 0x3f) | 0x80;
    }
    else if (codepoint < 0x10000)
    {
        s[count++] = (codepoint >> 12) | 0xe0;
        s[count++] = ((codepoint >> 6) & 0x3f) | 0x80;
        s[count++] = (codepoint & 0x3f) | 0x80;
    }
    else if (codepoint < 0x110000)
    {
        s[count++] = (codepoint >> 18) | 0xf0;
        s[count++] = ((codepoint >> 12) & 0x3f) | 0x80;
        s[count++] = ((codepoint >> 6) & 0x3f) | 0x80;
        s[count++] = (codepoint & 0x3f) | 0x80;
    }

    return count;
}

// Splits and translates a text/uri-list into separate file paths
// NOTE: This function destroys the provided string
//
char** _glxParseUriList(char* text, int* count)
{
    const char* prefix = "file://";
    char** paths = NULL;
    char* line;

    *count = 0;

    while ((line = strtok(text, "\r\n")))
    {
        char* path;

        text = NULL;

        if (line[0] == '#')
            continue;

        if (strncmp(line, prefix, strlen(prefix)) == 0)
        {
            line += strlen(prefix);
            // TODO: Validate hostname
            while (*line != '/')
                line++;
        }

        (*count)++;

        path = _glx_calloc(strlen(line) + 1, 1);
        paths = _glx_realloc(paths, *count * sizeof(char*));
        paths[*count - 1] = path;

        while (*line)
        {
            if (line[0] == '%' && line[1] && line[2])
            {
                const char digits[3] = { line[1], line[2], '\0' };
                *path = (char) strtol(digits, NULL, 16);
                line += 2;
            }
            else
                *path = *line;

            path++;
            line++;
        }
    }

    return paths;
}

char* _glx_strdup(const char* source)
{
    const size_t length = strlen(source);
    char* result = _glx_calloc(length + 1, 1);
    strcpy(result, source);
    return result;
}

int _glx_min(int a, int b)
{
    return a < b ? a : b;
}

int _glx_max(int a, int b)
{
    return a > b ? a : b;
}

void* _glx_calloc(size_t count, size_t size)
{
    if (count && size)
    {
        void* block;

        if (count > SIZE_MAX / size)
        {
            _glxInputError(GLX_INVALID_VALUE, "Allocation size overflow");
            return NULL;
        }

        block = _glx.allocator.allocate(count * size, _glx.allocator.user);
        if (block)
            return memset(block, 0, count * size);
        else
        {
            _glxInputError(GLX_OUT_OF_MEMORY, NULL);
            return NULL;
        }
    }
    else
        return NULL;
}

void* _glx_realloc(void* block, size_t size)
{
    if (block && size)
    {
        void* resized = _glx.allocator.reallocate(block, size, _glx.allocator.user);
        if (resized)
            return resized;
        else
        {
            _glxInputError(GLX_OUT_OF_MEMORY, NULL);
            return NULL;
        }
    }
    else if (block)
    {
        _glx_free(block);
        return NULL;
    }
    else
        return _glx_calloc(1, size);
}

void _glx_free(void* block)
{
    if (block)
        _glx.allocator.deallocate(block, _glx.allocator.user);
}


//////////////////////////////////////////////////////////////////////////
//////                         GLX event API                       //////
//////////////////////////////////////////////////////////////////////////

// Notifies shared code of an error
//
void _glxInputError(int code, const char* format, ...)
{
    _GLXerror* error;
    char description[_GLX_MESSAGE_SIZE];

    if (format)
    {
        va_list vl;

        va_start(vl, format);
        vsnprintf(description, sizeof(description), format, vl);
        va_end(vl);

        description[sizeof(description) - 1] = '\0';
    }
    else
    {
        if (code == GLX_NOT_INITIALIZED)
            strcpy(description, "The GLX library is not initialized");
        else if (code == GLX_NO_CURRENT_CONTEXT)
            strcpy(description, "There is no current context");
        else if (code == GLX_INVALID_ENUM)
            strcpy(description, "Invalid argument for enum parameter");
        else if (code == GLX_INVALID_VALUE)
            strcpy(description, "Invalid value for parameter");
        else if (code == GLX_OUT_OF_MEMORY)
            strcpy(description, "Out of memory");
        else if (code == GLX_API_UNAVAILABLE)
            strcpy(description, "The requested API is unavailable");
        else if (code == GLX_VERSION_UNAVAILABLE)
            strcpy(description, "The requested API version is unavailable");
        else if (code == GLX_PLATFORM_ERROR)
            strcpy(description, "A platform-specific error occurred");
        else if (code == GLX_FORMAT_UNAVAILABLE)
            strcpy(description, "The requested format is unavailable");
        else if (code == GLX_NO_WINDOW_CONTEXT)
            strcpy(description, "The specified window has no context");
        else if (code == GLX_CURSOR_UNAVAILABLE)
            strcpy(description, "The specified cursor shape is unavailable");
        else if (code == GLX_FEATURE_UNAVAILABLE)
            strcpy(description, "The requested feature cannot be implemented for this platform");
        else if (code == GLX_FEATURE_UNIMPLEMENTED)
            strcpy(description, "The requested feature has not yet been implemented for this platform");
        else if (code == GLX_PLATFORM_UNAVAILABLE)
            strcpy(description, "The requested platform is unavailable");
        else
            strcpy(description, "ERROR: UNKNOWN GLX ERROR");
    }

    if (_glx.initialized)
    {
        error = _glxPlatformGetTls(&_glx.errorSlot);
        if (!error)
        {
            error = _glx_calloc(1, sizeof(_GLXerror));
            _glxPlatformSetTls(&_glx.errorSlot, error);
            _glxPlatformLockMutex(&_glx.errorLock);
            error->next = _glx.errorListHead;
            _glx.errorListHead = error;
            _glxPlatformUnlockMutex(&_glx.errorLock);
        }
    }
    else
        error = &_glxMainThreadError;

    error->code = code;
    strcpy(error->description, description);

    if (_glxErrorCallback)
        _glxErrorCallback(code, description);
}


//////////////////////////////////////////////////////////////////////////
//////                        GLX public API                       //////
//////////////////////////////////////////////////////////////////////////

GLXAPI int glxInit(void)
{
    if (_glx.initialized)
        return GLX_TRUE;

    memset(&_glx, 0, sizeof(_glx));
    _glx.hints.init = _glxInitHints;

    _glx.allocator = _glxInitAllocator;
    if (!_glx.allocator.allocate)
    {
        _glx.allocator.allocate   = defaultAllocate;
        _glx.allocator.reallocate = defaultReallocate;
        _glx.allocator.deallocate = defaultDeallocate;
    }

    if (!_glxSelectPlatform(_glx.hints.init.platformID, &_glx.platform))
        return GLX_FALSE;

    if (!_glx.platform.init())
    {
        terminate();
        return GLX_FALSE;
    }

    if (!_glxPlatformCreateMutex(&_glx.errorLock) ||
        !_glxPlatformCreateTls(&_glx.errorSlot) ||
        !_glxPlatformCreateTls(&_glx.contextSlot))
    {
        terminate();
        return GLX_FALSE;
    }

    _glxPlatformSetTls(&_glx.errorSlot, &_glxMainThreadError);

    _glxInitGamepadMappings();

    _glxPlatformInitTimer();
    _glx.timer.offset = _glxPlatformGetTimerValue();

    _glx.initialized = GLX_TRUE;

    glxDefaultWindowHints();
    return GLX_TRUE;
}

GLXAPI void glxTerminate(void)
{
    if (!_glx.initialized)
        return;

    terminate();
}

GLXAPI void glxInitHint(int hint, int value)
{
    switch (hint)
    {
        case GLX_JOYSTICK_HAT_BUTTONS:
            _glxInitHints.hatButtons = value;
            return;
        case GLX_ANGLE_PLATFORM_TYPE:
            _glxInitHints.angleType = value;
            return;
        case GLX_PLATFORM:
            _glxInitHints.platformID = value;
            return;
        case GLX_COCOA_CHDIR_RESOURCES:
            _glxInitHints.ns.chdir = value;
            return;
        case GLX_COCOA_MENUBAR:
            _glxInitHints.ns.menubar = value;
            return;
        case GLX_X11_XCB_VULKAN_SURFACE:
            _glxInitHints.x11.xcbVulkanSurface = value;
            return;
        case GLX_WAYLAND_LIBDECOR:
            _glxInitHints.wl.libdecorMode = value;
            return;
    }

    _glxInputError(GLX_INVALID_ENUM,
                    "Invalid init hint 0x%08X", hint);
}

GLXAPI void glxInitAllocator(const GLXallocator* allocator)
{
    if (allocator)
    {
        if (allocator->allocate && allocator->reallocate && allocator->deallocate)
            _glxInitAllocator = *allocator;
        else
            _glxInputError(GLX_INVALID_VALUE, "Missing function in allocator");
    }
    else
        memset(&_glxInitAllocator, 0, sizeof(GLXallocator));
}

GLXAPI void glxInitVulkanLoader(PFN_vkGetInstanceProcAddr loader)
{
    _glxInitHints.vulkanLoader = loader;
}

GLXAPI void glxGetVersion(int* major, int* minor, int* rev)
{
    if (major != NULL)
        *major = GLX_VERSION_MAJOR;
    if (minor != NULL)
        *minor = GLX_VERSION_MINOR;
    if (rev != NULL)
        *rev = GLX_VERSION_REVISION;
}

GLXAPI int glxGetError(const char** description)
{
    _GLXerror* error;
    int code = GLX_NO_ERROR;

    if (description)
        *description = NULL;

    if (_glx.initialized)
        error = _glxPlatformGetTls(&_glx.errorSlot);
    else
        error = &_glxMainThreadError;

    if (error)
    {
        code = error->code;
        error->code = GLX_NO_ERROR;
        if (description && code)
            *description = error->description;
    }

    return code;
}

GLXAPI GLXerrorfun glxSetErrorCallback(GLXerrorfun cbfun)
{
    _GLX_SWAP(GLXerrorfun, _glxErrorCallback, cbfun);
    return cbfun;
}

