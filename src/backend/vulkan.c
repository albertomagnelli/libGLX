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

#include <assert.h>
#include <string.h>
#include <stdlib.h>

#define _GLX_FIND_LOADER    1
#define _GLX_REQUIRE_LOADER 2

#if defined(__APPLE__)

#include <CoreFoundation/CoreFoundation.h>

static void* loadLocalVulkanLoaderMacOS(void)
{
    CFBundleRef bundle = CFBundleGetMainBundle();
    if (!bundle)
        return NULL;

    CFURLRef frameworksUrl = CFBundleCopyPrivateFrameworksURL(bundle);
    if (!frameworksUrl)
        return NULL;

    CFURLRef loaderUrl = CFURLCreateCopyAppendingPathComponent(
        kCFAllocatorDefault, frameworksUrl, CFSTR("libvulkan.1.dylib"), false);
    if (!loaderUrl)
    {
        CFRelease(frameworksUrl);
        return NULL;
    }

    char path[PATH_MAX];
    void* handle = NULL;

    if (CFURLGetFileSystemRepresentation(loaderUrl, true, (UInt8*) path, sizeof(path) - 1))
        handle = _glxPlatformLoadModule(path);

    CFRelease(loaderUrl);
    CFRelease(frameworksUrl);
    return handle;
}

#endif // __APPLE__

//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxInitVulkan(int mode)
{
    VkResult err;
    VkExtensionProperties* ep;
    PFN_vkEnumerateInstanceExtensionProperties vkEnumerateInstanceExtensionProperties;
    uint32_t i, count;

    if (_glx.vk.available)
        return GLX_TRUE;

    if (_glx.hints.init.vulkanLoader)
        _glx.vk.GetInstanceProcAddr = _glx.hints.init.vulkanLoader;
    else
    {
#if defined(_GLX_VULKAN_LIBRARY)
        _glx.vk.handle = _glxPlatformLoadModule(_GLX_VULKAN_LIBRARY);
#elif defined(_WIN32)
        _glx.vk.handle = _glxPlatformLoadModule("vulkan-1.dll");
#elif defined(__APPLE__)
        _glx.vk.handle = _glxPlatformLoadModule("libvulkan.1.dylib");
        if (!_glx.vk.handle)
            _glx.vk.handle = loadLocalVulkanLoaderMacOS();
#elif defined(__OpenBSD__) || defined(__NetBSD__)
        _glx.vk.handle = _glxPlatformLoadModule("libvulkan.so");
#else
        _glx.vk.handle = _glxPlatformLoadModule("libvulkan.so.1");
#endif
        if (!_glx.vk.handle)
        {
            if (mode == _GLX_REQUIRE_LOADER)
                _glxInputError(GLX_API_UNAVAILABLE, "Vulkan: Loader not found");

            return GLX_FALSE;
        }

        _glx.vk.GetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)
            _glxPlatformGetModuleSymbol(_glx.vk.handle, "vkGetInstanceProcAddr");
        if (!_glx.vk.GetInstanceProcAddr)
        {
            _glxInputError(GLX_API_UNAVAILABLE,
                            "Vulkan: Loader does not export vkGetInstanceProcAddr");

            _glxTerminateVulkan();
            return GLX_FALSE;
        }
    }

    vkEnumerateInstanceExtensionProperties = (PFN_vkEnumerateInstanceExtensionProperties)
        vkGetInstanceProcAddr(NULL, "vkEnumerateInstanceExtensionProperties");
    if (!vkEnumerateInstanceExtensionProperties)
    {
        _glxInputError(GLX_API_UNAVAILABLE,
                        "Vulkan: Failed to retrieve vkEnumerateInstanceExtensionProperties");

        _glxTerminateVulkan();
        return GLX_FALSE;
    }

    err = vkEnumerateInstanceExtensionProperties(NULL, &count, NULL);
    if (err)
    {
        // NOTE: This happens on systems with a loader but without any Vulkan ICD
        if (mode == _GLX_REQUIRE_LOADER)
        {
            _glxInputError(GLX_API_UNAVAILABLE,
                            "Vulkan: Failed to query instance extension count: %s",
                            _glxGetVulkanResultString(err));
        }

        _glxTerminateVulkan();
        return GLX_FALSE;
    }

    ep = _glx_calloc(count, sizeof(VkExtensionProperties));

    err = vkEnumerateInstanceExtensionProperties(NULL, &count, ep);
    if (err)
    {
        _glxInputError(GLX_API_UNAVAILABLE,
                        "Vulkan: Failed to query instance extensions: %s",
                        _glxGetVulkanResultString(err));

        _glx_free(ep);
        _glxTerminateVulkan();
        return GLX_FALSE;
    }

    for (i = 0;  i < count;  i++)
    {
        if (strcmp(ep[i].extensionName, "VK_KHR_surface") == 0)
            _glx.vk.KHR_surface = true;
        else if (strcmp(ep[i].extensionName, "VK_KHR_win32_surface") == 0)
            _glx.vk.KHR_win32_surface = true;
        else if (strcmp(ep[i].extensionName, "VK_MVK_macos_surface") == 0)
            _glx.vk.MVK_macos_surface = true;
        else if (strcmp(ep[i].extensionName, "VK_EXT_metal_surface") == 0)
            _glx.vk.EXT_metal_surface = true;
        else if (strcmp(ep[i].extensionName, "VK_KHR_xlib_surface") == 0)
            _glx.vk.KHR_xlib_surface = true;
        else if (strcmp(ep[i].extensionName, "VK_KHR_xcb_surface") == 0)
            _glx.vk.KHR_xcb_surface = true;
        else if (strcmp(ep[i].extensionName, "VK_KHR_wayland_surface") == 0)
            _glx.vk.KHR_wayland_surface = true;
        else if (strcmp(ep[i].extensionName, "VK_EXT_headless_surface") == 0)
            _glx.vk.EXT_headless_surface = true;
    }

    _glx_free(ep);

    _glx.vk.available = GLX_TRUE;

    _glx.platform.getRequiredInstanceExtensions(_glx.vk.extensions);

    return GLX_TRUE;
}

void _glxTerminateVulkan(void)
{
    _glxPlatformFreeModule(_glx.vk.handle);
    _glx.vk.handle = NULL;
}

const char* _glxGetVulkanResultString(VkResult result)
{
    switch (result)
    {
        case VK_SUCCESS:
            return "Success";
        case VK_NOT_READY:
            return "A fence or query has not yet completed";
        case VK_TIMEOUT:
            return "A wait operation has not completed in the specified time";
        case VK_EVENT_SET:
            return "An event is signaled";
        case VK_EVENT_RESET:
            return "An event is unsignaled";
        case VK_INCOMPLETE:
            return "A return array was too small for the result";
        case VK_ERROR_OUT_OF_HOST_MEMORY:
            return "A host memory allocation has failed";
        case VK_ERROR_OUT_OF_DEVICE_MEMORY:
            return "A device memory allocation has failed";
        case VK_ERROR_INITIALIZATION_FAILED:
            return "Initialization of an object could not be completed for implementation-specific reasons";
        case VK_ERROR_DEVICE_LOST:
            return "The logical or physical device has been lost";
        case VK_ERROR_MEMORY_MAP_FAILED:
            return "Mapping of a memory object has failed";
        case VK_ERROR_LAYER_NOT_PRESENT:
            return "A requested layer is not present or could not be loaded";
        case VK_ERROR_EXTENSION_NOT_PRESENT:
            return "A requested extension is not supported";
        case VK_ERROR_FEATURE_NOT_PRESENT:
            return "A requested feature is not supported";
        case VK_ERROR_INCOMPATIBLE_DRIVER:
            return "The requested version of Vulkan is not supported by the driver or is otherwise incompatible";
        case VK_ERROR_TOO_MANY_OBJECTS:
            return "Too many objects of the type have already been created";
        case VK_ERROR_FORMAT_NOT_SUPPORTED:
            return "A requested format is not supported on this device";
        case VK_ERROR_SURFACE_LOST_KHR:
            return "A surface is no longer available";
        case VK_SUBOPTIMAL_KHR:
            return "A swapchain no longer matches the surface properties exactly, but can still be used";
        case VK_ERROR_OUT_OF_DATE_KHR:
            return "A surface has changed in such a way that it is no longer compatible with the swapchain";
        case VK_ERROR_INCOMPATIBLE_DISPLAY_KHR:
            return "The display used by a swapchain does not use the same presentable image layout";
        case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR:
            return "The requested window is already connected to a VkSurfaceKHR, or to some other non-Vulkan API";
        case VK_ERROR_VALIDATION_FAILED_EXT:
            return "A validation layer found an error";
        default:
            return "ERROR: UNKNOWN VULKAN ERROR";
    }
}


//////////////////////////////////////////////////////////////////////////
//////                        GLX public API                       //////
//////////////////////////////////////////////////////////////////////////

GLXAPI int glxVulkanSupported(void)
{
    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);
    return _glxInitVulkan(_GLX_FIND_LOADER);
}

GLXAPI const char** glxGetRequiredInstanceExtensions(uint32_t* count)
{
    assert(count != NULL);

    *count = 0;

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (!_glxInitVulkan(_GLX_REQUIRE_LOADER))
        return NULL;

    if (!_glx.vk.extensions[0])
        return NULL;

    *count = 2;
    return (const char**) _glx.vk.extensions;
}

GLXAPI GLXvkproc glxGetInstanceProcAddress(VkInstance instance,
                                              const char* procname)
{
    GLXvkproc proc;
    assert(procname != NULL);

    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (!_glxInitVulkan(_GLX_REQUIRE_LOADER))
        return NULL;

    // NOTE: Vulkan 1.0 and 1.1 vkGetInstanceProcAddr cannot return itself
    if (strcmp(procname, "vkGetInstanceProcAddr") == 0)
        return (GLXvkproc) vkGetInstanceProcAddr;

    proc = (GLXvkproc) vkGetInstanceProcAddr(instance, procname);
    if (!proc)
    {
        if (_glx.vk.handle)
            proc = (GLXvkproc) _glxPlatformGetModuleSymbol(_glx.vk.handle, procname);
    }

    return proc;
}

GLXAPI int glxGetPhysicalDevicePresentationSupport(VkInstance instance,
                                                     VkPhysicalDevice device,
                                                     uint32_t queuefamily)
{
    _GLX_REQUIRE_INIT_OR_RETURN(GLX_FALSE);

    assert(instance != VK_NULL_HANDLE);
    assert(device != VK_NULL_HANDLE);

    if (!_glxInitVulkan(_GLX_REQUIRE_LOADER))
        return GLX_FALSE;

    if (!_glx.vk.extensions[0])
    {
        _glxInputError(GLX_API_UNAVAILABLE,
                        "Vulkan: Window surface creation extensions not found");
        return GLX_FALSE;
    }

    return _glx.platform.getPhysicalDevicePresentationSupport(instance,
                                                               device,
                                                               queuefamily);
}

GLXAPI VkResult glxCreateWindowSurface(VkInstance instance,
                                         GLXwindow* handle,
                                         const VkAllocationCallbacks* allocator,
                                         VkSurfaceKHR* surface)
{
    assert(surface != NULL);

    *surface = VK_NULL_HANDLE;

    _GLX_REQUIRE_INIT_OR_RETURN(VK_ERROR_INITIALIZATION_FAILED);

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);
    assert(instance != VK_NULL_HANDLE);

    if (!_glxInitVulkan(_GLX_REQUIRE_LOADER))
        return VK_ERROR_INITIALIZATION_FAILED;

    if (!_glx.vk.extensions[0])
    {
        _glxInputError(GLX_API_UNAVAILABLE,
                        "Vulkan: Window surface creation extensions not found");
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }

    if (window->context.client != GLX_NO_API)
    {
        _glxInputError(GLX_INVALID_VALUE,
                        "Vulkan: Window surface creation requires the window to have the client API set to GLX_NO_API");
        return VK_ERROR_NATIVE_WINDOW_IN_USE_KHR;
    }

    return _glx.platform.createWindowSurface(instance, window, allocator, surface);
}

