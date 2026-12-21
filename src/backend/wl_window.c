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

#if !defined(_GNU_SOURCE)
 #define _GNU_SOURCE
#endif

#include "internal.h"

#if defined(_GLX_WAYLAND)

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <assert.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/timerfd.h>
#include <poll.h>
#include <linux/input-event-codes.h>

#include "wayland-client-protocol.h"
#include "xdg-shell-client-protocol.h"
#include "xdg-decoration-unstable-v1-client-protocol.h"
#include "viewporter-client-protocol.h"
#include "relative-pointer-unstable-v1-client-protocol.h"
#include "pointer-constraints-unstable-v1-client-protocol.h"
#include "xdg-activation-v1-client-protocol.h"
#include "idle-inhibit-unstable-v1-client-protocol.h"
#include "fractional-scale-v1-client-protocol.h"

#define GLX_BORDER_SIZE    4
#define GLX_CAPTION_HEIGHT 24

#define GLX_PENDING_SURFACE    1
#define GLX_PENDING_BUTTON     2
#define GLX_PENDING_MOTION     4
#define GLX_PENDING_SCROLL     8
#define GLX_PENDING_DISCRETE   16

static int createTmpfileCloexec(char* tmpname)
{
    int fd;

    fd = mkostemp(tmpname, O_CLOEXEC);
    if (fd >= 0)
        unlink(tmpname);

    return fd;
}

/*
 * Create a new, unique, anonymous file of the given size, and
 * return the file descriptor for it. The file descriptor is set
 * CLOEXEC. The file is immediately suitable for mmap()'ing
 * the given size at offset zero.
 *
 * The file should not have a permanent backing store like a disk,
 * but may have if XDG_RUNTIME_DIR is not properly implemented in OS.
 *
 * The file name is deleted from the file system.
 *
 * The file is suitable for buffer sharing between processes by
 * transmitting the file descriptor over Unix sockets using the
 * SCM_RIGHTS methods.
 *
 * posix_fallocate() is used to guarantee that disk space is available
 * for the file at the given size. If disk space is insufficient, errno
 * is set to ENOSPC. If posix_fallocate() is not supported, program may
 * receive SIGBUS on accessing mmap()'ed file contents instead.
 */
static int createAnonymousFile(off_t size)
{
    static const char template[] = "/glx-shared-XXXXXX";
    const char* path;
    char* name;
    int fd;
    int ret;

#ifdef HAVE_MEMFD_CREATE
    fd = memfd_create("glx-shared", MFD_CLOEXEC | MFD_ALLOW_SEALING);
    if (fd >= 0)
    {
        // We can add this seal before calling posix_fallocate(), as the file
        // is currently zero-sized anyway.
        //
        // There is also no need to check for the return value, we couldn’t do
        // anything with it anyway.
        fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_SEAL);
    }
    else
#elif defined(SHM_ANON)
    fd = shm_open(SHM_ANON, O_RDWR | O_CLOEXEC, 0600);
    if (fd < 0)
#endif
    {
        path = getenv("XDG_RUNTIME_DIR");
        if (!path)
        {
            errno = ENOENT;
            return -1;
        }

        name = _glx_calloc(strlen(path) + sizeof(template), 1);
        strcpy(name, path);
        strcat(name, template);

        fd = createTmpfileCloexec(name);
        _glx_free(name);
        if (fd < 0)
            return -1;
    }

#if defined(SHM_ANON)
    // posix_fallocate does not work on SHM descriptors
    ret = ftruncate(fd, size);
#else
    ret = posix_fallocate(fd, 0, size);
#endif
    if (ret != 0)
    {
        close(fd);
        errno = ret;
        return -1;
    }
    return fd;
}

static struct wl_buffer* createShmBuffer(const GLXimage* image)
{
    const int stride = image->width * 4;
    const int length = image->width * image->height * 4;

    const int fd = createAnonymousFile(length);
    if (fd < 0)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to create buffer file of size %d: %s",
                        length, strerror(errno));
        return NULL;
    }

    void* data = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (data == MAP_FAILED)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to map file: %s", strerror(errno));
        close(fd);
        return NULL;
    }

    struct wl_shm_pool* pool = wl_shm_create_pool(_glx.wl.shm, fd, length);

    close(fd);

    unsigned char* source = (unsigned char*) image->pixels;
    unsigned char* target = data;
    for (int i = 0;  i < image->width * image->height;  i++, source += 4)
    {
        unsigned int alpha = source[3];

        *target++ = (unsigned char) ((source[2] * alpha) / 255);
        *target++ = (unsigned char) ((source[1] * alpha) / 255);
        *target++ = (unsigned char) ((source[0] * alpha) / 255);
        *target++ = (unsigned char) alpha;
    }

    struct wl_buffer* buffer =
        wl_shm_pool_create_buffer(pool, 0,
                                  image->width,
                                  image->height,
                                  stride, WL_SHM_FORMAT_ARGB8888);
    munmap(data, length);
    wl_shm_pool_destroy(pool);

    return buffer;
}

static void callbackHandleDone(void* userData, struct wl_callback* callback, uint32_t data)
{
    wl_callback_destroy(callback);
}

static const struct wl_callback_listener noopCallbackListener =
{
    callbackHandleDone
};

static void createFallbackEdge(_GLXwindow* window,
                               _GLXfallbackEdgeWayland* edge,
                               struct wl_surface* parent,
                               struct wl_buffer* buffer,
                               int x, int y,
                               int width, int height)
{
    edge->surface = wl_compositor_create_surface(_glx.wl.compositor);
    wl_surface_set_user_data(edge->surface, window);
    wl_proxy_set_tag((struct wl_proxy*) edge->surface, &_glx.wl.tag);
    edge->subsurface = wl_subcompositor_get_subsurface(_glx.wl.subcompositor,
                                                       edge->surface, parent);
    wl_subsurface_set_position(edge->subsurface, x, y);
    edge->viewport = wp_viewporter_get_viewport(_glx.wl.viewporter,
                                                edge->surface);
    wp_viewport_set_destination(edge->viewport, width, height);
    wl_surface_attach(edge->surface, buffer, 0, 0);

    struct wl_region* region = wl_compositor_create_region(_glx.wl.compositor);
    wl_region_add(region, 0, 0, width, height);
    wl_surface_set_opaque_region(edge->surface, region);
    wl_surface_commit(edge->surface);
    wl_region_destroy(region);
}

static void createFallbackDecorations(_GLXwindow* window)
{
    unsigned char data[] = { 224, 224, 224, 255 };
    const GLXimage image = { 1, 1, data };

    if (!_glx.wl.viewporter)
        return;

    if (!window->wl.fallback.buffer)
        window->wl.fallback.buffer = createShmBuffer(&image);
    if (!window->wl.fallback.buffer)
        return;

    createFallbackEdge(window, &window->wl.fallback.top, window->wl.surface,
                       window->wl.fallback.buffer,
                       0, -GLX_CAPTION_HEIGHT,
                       window->wl.width, GLX_CAPTION_HEIGHT);
    createFallbackEdge(window, &window->wl.fallback.left, window->wl.surface,
                       window->wl.fallback.buffer,
                       -GLX_BORDER_SIZE, -GLX_CAPTION_HEIGHT,
                       GLX_BORDER_SIZE, window->wl.height + GLX_CAPTION_HEIGHT);
    createFallbackEdge(window, &window->wl.fallback.right, window->wl.surface,
                       window->wl.fallback.buffer,
                       window->wl.width, -GLX_CAPTION_HEIGHT,
                       GLX_BORDER_SIZE, window->wl.height + GLX_CAPTION_HEIGHT);
    createFallbackEdge(window, &window->wl.fallback.bottom, window->wl.surface,
                       window->wl.fallback.buffer,
                       -GLX_BORDER_SIZE, window->wl.height,
                       window->wl.width + GLX_BORDER_SIZE * 2, GLX_BORDER_SIZE);

    window->wl.fallback.decorations = GLX_TRUE;
}

static void destroyFallbackEdge(_GLXfallbackEdgeWayland* edge)
{
    if (edge->surface == _glx.wl.pointerSurface)
        _glx.wl.pointerSurface = NULL;

    if (edge->subsurface)
        wl_subsurface_destroy(edge->subsurface);
    if (edge->surface)
        wl_surface_destroy(edge->surface);
    if (edge->viewport)
        wp_viewport_destroy(edge->viewport);

    edge->surface = NULL;
    edge->subsurface = NULL;
    edge->viewport = NULL;
}

static void destroyFallbackDecorations(_GLXwindow* window)
{
    window->wl.fallback.decorations = GLX_FALSE;

    destroyFallbackEdge(&window->wl.fallback.top);
    destroyFallbackEdge(&window->wl.fallback.left);
    destroyFallbackEdge(&window->wl.fallback.right);
    destroyFallbackEdge(&window->wl.fallback.bottom);
}

static void updateFallbackDecorationCursor(_GLXwindow* window, double xpos, double ypos)
{
    window->wl.fallback.pointerX = xpos;
    window->wl.fallback.pointerY = ypos;

    const char* cursorName = "left_ptr";

    if (window->resizable)
    {
        if (_glx.wl.pointerSurface == window->wl.fallback.top.surface)
        {
            if (ypos < GLX_BORDER_SIZE)
                cursorName = "n-resize";
        }
        else if (_glx.wl.pointerSurface == window->wl.fallback.left.surface)
        {
            if (ypos < GLX_BORDER_SIZE)
                cursorName = "nw-resize";
            else
                cursorName = "w-resize";
        }
        else if (_glx.wl.pointerSurface == window->wl.fallback.right.surface)
        {
            if (ypos < GLX_BORDER_SIZE)
                cursorName = "ne-resize";
            else
                cursorName = "e-resize";
        }
        else if (_glx.wl.pointerSurface == window->wl.fallback.bottom.surface)
        {
            if (xpos < GLX_BORDER_SIZE)
                cursorName = "sw-resize";
            else if (xpos > window->wl.width + GLX_BORDER_SIZE)
                cursorName = "se-resize";
            else
                cursorName = "s-resize";
        }
    }

    if (window->wl.fallback.cursorName != cursorName)
    {
        struct wl_surface* surface = _glx.wl.cursorSurface;
        struct wl_cursor_theme* theme = _glx.wl.cursorTheme;
        int scale = 1;

        if (window->wl.bufferScale > 1 && _glx.wl.cursorThemeHiDPI)
        {
            // We only support up to scale=2 for now, since libwayland-cursor
            // requires us to load a different theme for each size.
            scale = 2;
            theme = _glx.wl.cursorThemeHiDPI;
        }

        struct wl_cursor* cursor = wl_cursor_theme_get_cursor(theme, cursorName);
        if (!cursor)
            return;

        // TODO: handle animated cursors too.
        struct wl_cursor_image* image = cursor->images[0];
        if (!image)
            return;

        struct wl_buffer* buffer = wl_cursor_image_get_buffer(image);
        if (!buffer)
            return;

        wl_pointer_set_cursor(_glx.wl.pointer, _glx.wl.pointerEnterSerial,
                              surface,
                              image->hotspot_x / scale,
                              image->hotspot_y / scale);
        wl_surface_set_buffer_scale(surface, scale);
        wl_surface_attach(surface, buffer, 0, 0);
        wl_surface_damage(surface, 0, 0, image->width, image->height);
        wl_surface_commit(surface);

        window->wl.fallback.cursorName = cursorName;
    }
}

static void handleFallbackDecorationButton(_GLXwindow* window, int button, int action)
{
    if (action != GLX_PRESS)
        return;

    const double xpos = window->wl.fallback.pointerX;
    const double ypos = window->wl.fallback.pointerY;
    const uint32_t serial = window->wl.fallback.buttonPressSerial;

    if (button == GLX_MOUSE_BUTTON_LEFT)
    {
        uint32_t edges = XDG_TOPLEVEL_RESIZE_EDGE_NONE;

        if (_glx.wl.pointerSurface == window->wl.fallback.top.surface)
        {
            if (ypos < GLX_BORDER_SIZE)
                edges = XDG_TOPLEVEL_RESIZE_EDGE_TOP;
            else
                xdg_toplevel_move(window->wl.xdg.toplevel, _glx.wl.seat, serial);
        }
        else if (_glx.wl.pointerSurface == window->wl.fallback.left.surface)
        {
            if (ypos < GLX_BORDER_SIZE)
                edges = XDG_TOPLEVEL_RESIZE_EDGE_TOP_LEFT;
            else
                edges = XDG_TOPLEVEL_RESIZE_EDGE_LEFT;
        }
        else if (_glx.wl.pointerSurface == window->wl.fallback.right.surface)
        {
            if (ypos < GLX_BORDER_SIZE)
                edges = XDG_TOPLEVEL_RESIZE_EDGE_TOP_RIGHT;
            else
                edges = XDG_TOPLEVEL_RESIZE_EDGE_RIGHT;
        }
        else if (_glx.wl.pointerSurface == window->wl.fallback.bottom.surface)
        {
            if (xpos < GLX_BORDER_SIZE)
                edges = XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_LEFT;
            else if (xpos > window->wl.width + GLX_BORDER_SIZE)
                edges = XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_RIGHT;
            else
                edges = XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM;
        }

        if (edges != XDG_TOPLEVEL_RESIZE_EDGE_NONE)
            xdg_toplevel_resize(window->wl.xdg.toplevel, _glx.wl.seat, serial, edges);
    }
    else if (button == GLX_MOUSE_BUTTON_RIGHT)
    {
        if (!window->wl.xdg.toplevel)
            return;

        if (_glx.wl.pointerSurface != window->wl.fallback.top.surface)
            return;

        if (ypos < GLX_BORDER_SIZE)
            return;

        xdg_toplevel_show_window_menu(window->wl.xdg.toplevel, _glx.wl.seat, serial,
                                      xpos, ypos - GLX_CAPTION_HEIGHT - GLX_BORDER_SIZE);
    }
}

static void xdgDecorationHandleConfigure(void* userData,
                                         struct zxdg_toplevel_decoration_v1* decoration,
                                         uint32_t mode)
{
    _GLXwindow* window = userData;

    window->wl.xdg.decorationMode = mode;

    if (mode == ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE)
    {
        if (window->decorated && !window->monitor)
            createFallbackDecorations(window);
    }
    else
        destroyFallbackDecorations(window);
}

static const struct zxdg_toplevel_decoration_v1_listener xdgDecorationListener =
{
    xdgDecorationHandleConfigure,
};

// Makes the surface considered as XRGB instead of ARGB.
static void setContentAreaOpaque(_GLXwindow* window)
{
    struct wl_region* region;

    region = wl_compositor_create_region(_glx.wl.compositor);
    if (!region)
        return;

    wl_region_add(region, 0, 0, window->wl.width, window->wl.height);
    wl_surface_set_opaque_region(window->wl.surface, region);
    wl_region_destroy(region);
}

static void resizeFramebuffer(_GLXwindow* window)
{
    if (window->wl.fractionalScale)
    {
        // Round halfway away from zero per fractional-scale-v1 protocol spec
        window->wl.fbWidth = (window->wl.width * window->wl.scalingNumerator + 60) / 120;
        window->wl.fbHeight = (window->wl.height * window->wl.scalingNumerator + 60) / 120;
    }
    else
    {
        window->wl.fbWidth = window->wl.width * window->wl.bufferScale;
        window->wl.fbHeight = window->wl.height * window->wl.bufferScale;
    }

    if (window->wl.egl.window)
    {
        wl_egl_window_resize(window->wl.egl.window,
                             window->wl.fbWidth,
                             window->wl.fbHeight,
                             0, 0);
    }

    if (!window->wl.transparent)
        setContentAreaOpaque(window);

    _glxInputFramebufferSize(window, window->wl.fbWidth, window->wl.fbHeight);
}

static GLXbool resizeWindow(_GLXwindow* window, int width, int height)
{
    width = _glx_max(width, 1);
    height = _glx_max(height, 1);

    if (width == window->wl.width && height == window->wl.height)
        return GLX_FALSE;

    window->wl.width = width;
    window->wl.height = height;

    resizeFramebuffer(window);

    if (window->wl.scalingViewport)
    {
        wp_viewport_set_destination(window->wl.scalingViewport,
                                    window->wl.width,
                                    window->wl.height);
    }

    if (window->wl.fallback.decorations)
    {
        wp_viewport_set_destination(window->wl.fallback.top.viewport,
                                    window->wl.width,
                                    GLX_CAPTION_HEIGHT);
        wl_surface_commit(window->wl.fallback.top.surface);

        wp_viewport_set_destination(window->wl.fallback.left.viewport,
                                    GLX_BORDER_SIZE,
                                    window->wl.height + GLX_CAPTION_HEIGHT);
        wl_surface_commit(window->wl.fallback.left.surface);

        wl_subsurface_set_position(window->wl.fallback.right.subsurface,
                                window->wl.width, -GLX_CAPTION_HEIGHT);
        wp_viewport_set_destination(window->wl.fallback.right.viewport,
                                    GLX_BORDER_SIZE,
                                    window->wl.height + GLX_CAPTION_HEIGHT);
        wl_surface_commit(window->wl.fallback.right.surface);

        wl_subsurface_set_position(window->wl.fallback.bottom.subsurface,
                                -GLX_BORDER_SIZE, window->wl.height);
        wp_viewport_set_destination(window->wl.fallback.bottom.viewport,
                                    window->wl.width + GLX_BORDER_SIZE * 2,
                                    GLX_BORDER_SIZE);
        wl_surface_commit(window->wl.fallback.bottom.surface);
    }

    return GLX_TRUE;
}

void _glxUpdateBufferScaleFromOutputsWayland(_GLXwindow* window)
{
    if (wl_compositor_get_version(_glx.wl.compositor) <
        WL_SURFACE_SET_BUFFER_SCALE_SINCE_VERSION)
    {
        return;
    }

    if (!window->wl.scaleFramebuffer)
        return;

    // When using fractional scaling, the buffer scale should remain at 1
    if (window->wl.fractionalScale)
        return;

    // Get the scale factor from the highest scale monitor.
    int32_t maxScale = 1;

    for (size_t i = 0; i < window->wl.outputScaleCount; i++)
        maxScale = _glx_max(window->wl.outputScales[i].factor, maxScale);

    // Only change the framebuffer size if the scale changed.
    if (window->wl.bufferScale != maxScale)
    {
        window->wl.bufferScale = maxScale;
        wl_surface_set_buffer_scale(window->wl.surface, maxScale);
        _glxInputWindowContentScale(window, maxScale, maxScale);
        resizeFramebuffer(window);

        if (window->wl.visible)
            _glxInputWindowDamage(window);
    }
}

static void surfaceHandleEnter(void* userData,
                               struct wl_surface* surface,
                               struct wl_output* output)
{
    if (wl_proxy_get_tag((struct wl_proxy*) output) != &_glx.wl.tag)
        return;

    _GLXwindow* window = userData;
    _GLXmonitor* monitor = wl_output_get_user_data(output);
    if (!window || !monitor)
        return;

    if (window->wl.outputScaleCount + 1 > window->wl.outputScaleSize)
    {
        window->wl.outputScaleSize++;
        window->wl.outputScales =
            _glx_realloc(window->wl.outputScales,
                          window->wl.outputScaleSize * sizeof(_GLXscaleWayland));
    }

    window->wl.outputScaleCount++;
    window->wl.outputScales[window->wl.outputScaleCount - 1] =
        (_GLXscaleWayland) { output, monitor->wl.scale };

    _glxUpdateBufferScaleFromOutputsWayland(window);
}

static void surfaceHandleLeave(void* userData,
                               struct wl_surface* surface,
                               struct wl_output* output)
{
    if (wl_proxy_get_tag((struct wl_proxy*) output) != &_glx.wl.tag)
        return;

    _GLXwindow* window = userData;

    for (size_t i = 0; i < window->wl.outputScaleCount; i++)
    {
        if (window->wl.outputScales[i].output == output)
        {
            window->wl.outputScales[i] =
                window->wl.outputScales[window->wl.outputScaleCount - 1];
            window->wl.outputScaleCount--;
            break;
        }
    }

    _glxUpdateBufferScaleFromOutputsWayland(window);
}

static const struct wl_surface_listener surfaceListener =
{
    surfaceHandleEnter,
    surfaceHandleLeave
};

static void setIdleInhibitor(_GLXwindow* window, GLXbool enable)
{
    if (enable && !window->wl.idleInhibitor && _glx.wl.idleInhibitManager)
    {
        window->wl.idleInhibitor =
            zwp_idle_inhibit_manager_v1_create_inhibitor(
                _glx.wl.idleInhibitManager, window->wl.surface);
        if (!window->wl.idleInhibitor)
            _glxInputError(GLX_PLATFORM_ERROR,
                            "Wayland: Failed to create idle inhibitor");
    }
    else if (!enable && window->wl.idleInhibitor)
    {
        zwp_idle_inhibitor_v1_destroy(window->wl.idleInhibitor);
        window->wl.idleInhibitor = NULL;
    }
}

// Make the specified window and its video mode active on its monitor
//
static void acquireMonitor(_GLXwindow* window)
{
    if (window->wl.libdecor.frame)
    {
        libdecor_frame_set_fullscreen(window->wl.libdecor.frame,
                                      window->monitor->wl.output);
    }
    else if (window->wl.xdg.toplevel)
    {
        xdg_toplevel_set_fullscreen(window->wl.xdg.toplevel,
                                    window->monitor->wl.output);
    }

    setIdleInhibitor(window, GLX_TRUE);

    if (window->wl.fallback.decorations)
        destroyFallbackDecorations(window);
}

// Remove the window and restore the original video mode
//
static void releaseMonitor(_GLXwindow* window)
{
    if (window->wl.libdecor.frame)
        libdecor_frame_unset_fullscreen(window->wl.libdecor.frame);
    else if (window->wl.xdg.toplevel)
        xdg_toplevel_unset_fullscreen(window->wl.xdg.toplevel);

    setIdleInhibitor(window, GLX_FALSE);

    if (!window->wl.libdecor.frame &&
        window->wl.xdg.decorationMode != ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE)
    {
        if (window->decorated)
            createFallbackDecorations(window);
    }
}

void fractionalScaleHandlePreferredScale(void* userData,
                                         struct wp_fractional_scale_v1* fractionalScale,
                                         uint32_t numerator)
{
    _GLXwindow* window = userData;

    window->wl.scalingNumerator = numerator;
    _glxInputWindowContentScale(window, numerator / 120.f, numerator / 120.f);
    resizeFramebuffer(window);

    if (window->wl.visible)
        _glxInputWindowDamage(window);
}

const struct wp_fractional_scale_v1_listener fractionalScaleListener =
{
    fractionalScaleHandlePreferredScale,
};

static void xdgToplevelHandleConfigure(void* userData,
                                       struct xdg_toplevel* toplevel,
                                       int32_t width,
                                       int32_t height,
                                       struct wl_array* states)
{
    _GLXwindow* window = userData;
    uint32_t* state;

    window->wl.pending.activated  = GLX_FALSE;
    window->wl.pending.maximized  = GLX_FALSE;
    window->wl.pending.fullscreen = GLX_FALSE;

    wl_array_for_each(state, states)
    {
        switch (*state)
        {
            case XDG_TOPLEVEL_STATE_MAXIMIZED:
                window->wl.pending.maximized = GLX_TRUE;
                break;
            case XDG_TOPLEVEL_STATE_FULLSCREEN:
                window->wl.pending.fullscreen = GLX_TRUE;
                break;
            case XDG_TOPLEVEL_STATE_RESIZING:
                break;
            case XDG_TOPLEVEL_STATE_ACTIVATED:
                window->wl.pending.activated = GLX_TRUE;
                break;
        }
    }

    if (width && height)
    {
        if (window->wl.fallback.decorations)
        {
            window->wl.pending.width  = _glx_max(0, width - GLX_BORDER_SIZE * 2);
            window->wl.pending.height =
                _glx_max(0, height - GLX_BORDER_SIZE - GLX_CAPTION_HEIGHT);
        }
        else
        {
            window->wl.pending.width  = width;
            window->wl.pending.height = height;
        }
    }
    else
    {
        window->wl.pending.width  = window->wl.width;
        window->wl.pending.height = window->wl.height;
    }
}

static void xdgToplevelHandleClose(void* userData,
                                   struct xdg_toplevel* toplevel)
{
    _GLXwindow* window = userData;
    _glxInputWindowCloseRequest(window);
}

static const struct xdg_toplevel_listener xdgToplevelListener =
{
    xdgToplevelHandleConfigure,
    xdgToplevelHandleClose
};

static void xdgSurfaceHandleConfigure(void* userData,
                                      struct xdg_surface* surface,
                                      uint32_t serial)
{
    _GLXwindow* window = userData;

    xdg_surface_ack_configure(surface, serial);

    if (window->wl.activated != window->wl.pending.activated)
    {
        window->wl.activated = window->wl.pending.activated;
        if (!window->wl.activated)
        {
            if (window->monitor && window->autoIconify)
                xdg_toplevel_set_minimized(window->wl.xdg.toplevel);
        }
    }

    if (window->wl.maximized != window->wl.pending.maximized)
    {
        window->wl.maximized = window->wl.pending.maximized;
        _glxInputWindowMaximize(window, window->wl.maximized);
    }

    window->wl.fullscreen = window->wl.pending.fullscreen;

    int width  = window->wl.pending.width;
    int height = window->wl.pending.height;

    if (!window->wl.maximized && !window->wl.fullscreen)
    {
        if (window->numer != GLX_DONT_CARE && window->denom != GLX_DONT_CARE)
        {
            const float aspectRatio = (float) width / (float) height;
            const float targetRatio = (float) window->numer / (float) window->denom;
            if (aspectRatio < targetRatio)
                height = width / targetRatio;
            else if (aspectRatio > targetRatio)
                width = height * targetRatio;
        }
    }

    if (resizeWindow(window, width, height))
    {
        _glxInputWindowSize(window, window->wl.width, window->wl.height);

        if (window->wl.visible)
            _glxInputWindowDamage(window);
    }

    if (!window->wl.visible)
    {
        // Allow the window to be mapped only if it either has no XDG
        // decorations or they have already received a configure event
        if (!window->wl.xdg.decoration || window->wl.xdg.decorationMode)
        {
            window->wl.visible = GLX_TRUE;
            _glxInputWindowDamage(window);
        }
    }
}

static const struct xdg_surface_listener xdgSurfaceListener =
{
    xdgSurfaceHandleConfigure
};

void libdecorFrameHandleConfigure(struct libdecor_frame* frame,
                                  struct libdecor_configuration* config,
                                  void* userData)
{
    _GLXwindow* window = userData;
    int width, height;

    enum libdecor_window_state windowState;
    GLXbool fullscreen, activated, maximized;

    if (libdecor_configuration_get_window_state(config, &windowState))
    {
        fullscreen = (windowState & LIBDECOR_WINDOW_STATE_FULLSCREEN) != 0;
        activated = (windowState & LIBDECOR_WINDOW_STATE_ACTIVE) != 0;
        maximized = (windowState & LIBDECOR_WINDOW_STATE_MAXIMIZED) != 0;
    }
    else
    {
        fullscreen = window->wl.fullscreen;
        activated = window->wl.activated;
        maximized = window->wl.maximized;
    }

    if (!libdecor_configuration_get_content_size(config, frame, &width, &height))
    {
        width = window->wl.width;
        height = window->wl.height;
    }

    if (!maximized && !fullscreen)
    {
        if (window->numer != GLX_DONT_CARE && window->denom != GLX_DONT_CARE)
        {
            const float aspectRatio = (float) width / (float) height;
            const float targetRatio = (float) window->numer / (float) window->denom;
            if (aspectRatio < targetRatio)
                height = width / targetRatio;
            else if (aspectRatio > targetRatio)
                width = height * targetRatio;
        }
    }

    struct libdecor_state* frameState = libdecor_state_new(width, height);
    libdecor_frame_commit(frame, frameState, config);
    libdecor_state_free(frameState);

    // NOTE: Frame visibility must only be set after a frame state has been committed
    if (window->decorated != libdecor_frame_is_visible(window->wl.libdecor.frame))
        libdecor_frame_set_visibility(window->wl.libdecor.frame, window->decorated);

    if (window->wl.activated != activated)
    {
        window->wl.activated = activated;
        if (!window->wl.activated)
        {
            if (window->monitor && window->autoIconify)
                libdecor_frame_set_minimized(window->wl.libdecor.frame);
        }
    }

    if (window->wl.maximized != maximized)
    {
        window->wl.maximized = maximized;
        _glxInputWindowMaximize(window, window->wl.maximized);
    }

    window->wl.fullscreen = fullscreen;

    GLXbool damaged = GLX_FALSE;

    if (!window->wl.visible)
    {
        window->wl.visible = GLX_TRUE;
        damaged = GLX_TRUE;
    }

    if (resizeWindow(window, width, height))
    {
        _glxInputWindowSize(window, window->wl.width, window->wl.height);
        damaged = GLX_TRUE;
    }

    if (damaged)
        _glxInputWindowDamage(window);
    else
        wl_surface_commit(window->wl.surface);
}

void libdecorFrameHandleClose(struct libdecor_frame* frame, void* userData)
{
    _GLXwindow* window = userData;
    _glxInputWindowCloseRequest(window);
}

void libdecorFrameHandleCommit(struct libdecor_frame* frame, void* userData)
{
    _GLXwindow* window = userData;
    wl_surface_commit(window->wl.surface);
}

void libdecorFrameHandleDismissPopup(struct libdecor_frame* frame,
                                     const char* seatName,
                                     void* userData)
{
}

static const struct libdecor_frame_interface libdecorFrameInterface =
{
    libdecorFrameHandleConfigure,
    libdecorFrameHandleClose,
    libdecorFrameHandleCommit,
    libdecorFrameHandleDismissPopup
};

static GLXbool createLibdecorFrame(_GLXwindow* window)
{
    // Allow libdecor to finish initialization of itself and its plugin
    while (!_glx.wl.libdecor.ready)
        _glxWaitEventsWayland();

    window->wl.libdecor.frame = libdecor_decorate(_glx.wl.libdecor.context,
                                                  window->wl.surface,
                                                  &libdecorFrameInterface,
                                                  window);
    if (!window->wl.libdecor.frame)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to create libdecor frame");
        return GLX_FALSE;
    }

    if (strlen(window->wl.appId))
        libdecor_frame_set_app_id(window->wl.libdecor.frame, window->wl.appId);

    libdecor_frame_set_title(window->wl.libdecor.frame, window->title);

    if (window->resizable)
    {
        if (window->minwidth != GLX_DONT_CARE &&
            window->minheight != GLX_DONT_CARE)
        {
            libdecor_frame_set_min_content_size(window->wl.libdecor.frame,
                                                window->minwidth,
                                                window->minheight);
        }

        if (window->maxwidth != GLX_DONT_CARE &&
            window->maxheight != GLX_DONT_CARE)
        {
            libdecor_frame_set_max_content_size(window->wl.libdecor.frame,
                                                window->maxwidth,
                                                window->maxheight);
        }
    }
    else
    {
        libdecor_frame_unset_capabilities(window->wl.libdecor.frame,
                                          LIBDECOR_ACTION_RESIZE);
        libdecor_frame_set_min_content_size(window->wl.libdecor.frame,
                                            window->wl.width,
                                            window->wl.height);
        libdecor_frame_set_max_content_size(window->wl.libdecor.frame,
                                            window->wl.width,
                                            window->wl.height);
    }

    if (window->monitor)
    {
        libdecor_frame_set_fullscreen(window->wl.libdecor.frame,
                                      window->monitor->wl.output);
        setIdleInhibitor(window, GLX_TRUE);
    }
    else
    {
        // Frame visibility is applied in libdecorFrameHandleConfigure

        if (window->wl.maximized)
            libdecor_frame_set_maximized(window->wl.libdecor.frame);

        setIdleInhibitor(window, GLX_FALSE);
    }

    libdecor_frame_map(window->wl.libdecor.frame);
    wl_display_roundtrip(_glx.wl.display);
    return GLX_TRUE;
}

static void updateXdgSizeLimits(_GLXwindow* window)
{
    int minwidth, minheight, maxwidth, maxheight;

    if (window->resizable)
    {
        if (window->minwidth == GLX_DONT_CARE || window->minheight == GLX_DONT_CARE)
            minwidth = minheight = 0;
        else
        {
            minwidth  = window->minwidth;
            minheight = window->minheight;

            if (window->wl.fallback.decorations)
            {
                minwidth  += GLX_BORDER_SIZE * 2;
                minheight += GLX_CAPTION_HEIGHT + GLX_BORDER_SIZE;
            }
        }

        if (window->maxwidth == GLX_DONT_CARE || window->maxheight == GLX_DONT_CARE)
            maxwidth = maxheight = 0;
        else
        {
            maxwidth  = window->maxwidth;
            maxheight = window->maxheight;

            if (window->wl.fallback.decorations)
            {
                maxwidth  += GLX_BORDER_SIZE * 2;
                maxheight += GLX_CAPTION_HEIGHT + GLX_BORDER_SIZE;
            }
        }
    }
    else
    {
        minwidth = maxwidth = window->wl.width;
        minheight = maxheight = window->wl.height;
    }

    xdg_toplevel_set_min_size(window->wl.xdg.toplevel, minwidth, minheight);
    xdg_toplevel_set_max_size(window->wl.xdg.toplevel, maxwidth, maxheight);
}

static GLXbool createXdgShellObjects(_GLXwindow* window)
{
    window->wl.xdg.surface = xdg_wm_base_get_xdg_surface(_glx.wl.wmBase,
                                                         window->wl.surface);
    if (!window->wl.xdg.surface)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to create xdg-surface for window");
        return GLX_FALSE;
    }

    xdg_surface_add_listener(window->wl.xdg.surface, &xdgSurfaceListener, window);

    window->wl.xdg.toplevel = xdg_surface_get_toplevel(window->wl.xdg.surface);
    if (!window->wl.xdg.toplevel)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to create xdg-toplevel for window");
        return GLX_FALSE;
    }

    xdg_toplevel_add_listener(window->wl.xdg.toplevel, &xdgToplevelListener, window);

    if (window->wl.appId)
        xdg_toplevel_set_app_id(window->wl.xdg.toplevel, window->wl.appId);

    xdg_toplevel_set_title(window->wl.xdg.toplevel, window->title);

    if (window->monitor)
    {
        xdg_toplevel_set_fullscreen(window->wl.xdg.toplevel, window->monitor->wl.output);
        setIdleInhibitor(window, GLX_TRUE);
    }
    else
    {
        if (window->wl.maximized)
            xdg_toplevel_set_maximized(window->wl.xdg.toplevel);

        setIdleInhibitor(window, GLX_FALSE);
    }

    if (_glx.wl.decorationManager)
    {
        window->wl.xdg.decoration =
            zxdg_decoration_manager_v1_get_toplevel_decoration(
                _glx.wl.decorationManager, window->wl.xdg.toplevel);
        zxdg_toplevel_decoration_v1_add_listener(window->wl.xdg.decoration,
                                                 &xdgDecorationListener,
                                                 window);

        uint32_t mode;

        if (window->decorated)
            mode = ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE;
        else
            mode = ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE;

        zxdg_toplevel_decoration_v1_set_mode(window->wl.xdg.decoration, mode);
    }
    else
    {
        if (window->decorated && !window->monitor)
            createFallbackDecorations(window);
    }

    updateXdgSizeLimits(window);

    wl_surface_commit(window->wl.surface);
    wl_display_roundtrip(_glx.wl.display);
    return GLX_TRUE;
}

static GLXbool createShellObjects(_GLXwindow* window)
{
    if (_glx.wl.libdecor.context)
    {
        if (createLibdecorFrame(window))
            return GLX_TRUE;
    }

    return createXdgShellObjects(window);
}

static void destroyShellObjects(_GLXwindow* window)
{
    destroyFallbackDecorations(window);

    if (window->wl.libdecor.frame)
        libdecor_frame_unref(window->wl.libdecor.frame);

    if (window->wl.xdg.decoration)
        zxdg_toplevel_decoration_v1_destroy(window->wl.xdg.decoration);

    if (window->wl.xdg.toplevel)
        xdg_toplevel_destroy(window->wl.xdg.toplevel);

    if (window->wl.xdg.surface)
        xdg_surface_destroy(window->wl.xdg.surface);

    window->wl.libdecor.frame = NULL;
    window->wl.xdg.decoration = NULL;
    window->wl.xdg.decorationMode = 0;
    window->wl.xdg.toplevel = NULL;
    window->wl.xdg.surface = NULL;
}

static GLXbool createNativeSurface(_GLXwindow* window,
                                    const _GLXwndconfig* wndconfig,
                                    const _GLXfbconfig* fbconfig)
{
    window->wl.surface = wl_compositor_create_surface(_glx.wl.compositor);
    if (!window->wl.surface)
    {
        _glxInputError(GLX_PLATFORM_ERROR, "Wayland: Failed to create window surface");
        return GLX_FALSE;
    }

    wl_proxy_set_tag((struct wl_proxy*) window->wl.surface, &_glx.wl.tag);
    wl_surface_add_listener(window->wl.surface,
                            &surfaceListener,
                            window);

    window->wl.width = wndconfig->width;
    window->wl.height = wndconfig->height;
    window->wl.fbWidth = wndconfig->width;
    window->wl.fbHeight = wndconfig->height;
    window->wl.appId = _glx_strdup(wndconfig->wl.appId);

    window->wl.bufferScale = 1;
    window->wl.scalingNumerator = 120;
    window->wl.scaleFramebuffer = wndconfig->scaleFramebuffer;

    window->wl.maximized = wndconfig->maximized;

    window->wl.transparent = fbconfig->transparent;
    if (!window->wl.transparent)
        setContentAreaOpaque(window);

    if (_glx.wl.fractionalScaleManager)
    {
        if (window->wl.scaleFramebuffer)
        {
            window->wl.scalingViewport =
                wp_viewporter_get_viewport(_glx.wl.viewporter, window->wl.surface);

            wp_viewport_set_destination(window->wl.scalingViewport,
                                        window->wl.width,
                                        window->wl.height);

            window->wl.fractionalScale =
                wp_fractional_scale_manager_v1_get_fractional_scale(
                    _glx.wl.fractionalScaleManager,
                    window->wl.surface);

            wp_fractional_scale_v1_add_listener(window->wl.fractionalScale,
                                                &fractionalScaleListener,
                                                window);
        }
    }

    return GLX_TRUE;
}

static void setCursorImage(_GLXwindow* window,
                           _GLXcursorWayland* cursorWayland)
{
    struct itimerspec timer = {0};
    struct wl_cursor* wlCursor = cursorWayland->cursor;
    struct wl_cursor_image* image;
    struct wl_buffer* buffer;
    struct wl_surface* surface = _glx.wl.cursorSurface;
    int scale = 1;

    if (!wlCursor)
        buffer = cursorWayland->buffer;
    else
    {
        if (window->wl.bufferScale > 1 && cursorWayland->cursorHiDPI)
        {
            wlCursor = cursorWayland->cursorHiDPI;
            scale = 2;
        }

        image = wlCursor->images[cursorWayland->currentImage];
        buffer = wl_cursor_image_get_buffer(image);
        if (!buffer)
            return;

        timer.it_value.tv_sec = image->delay / 1000;
        timer.it_value.tv_nsec = (image->delay % 1000) * 1000000;
        timerfd_settime(_glx.wl.cursorTimerfd, 0, &timer, NULL);

        cursorWayland->width = image->width;
        cursorWayland->height = image->height;
        cursorWayland->xhot = image->hotspot_x;
        cursorWayland->yhot = image->hotspot_y;
    }

    wl_pointer_set_cursor(_glx.wl.pointer, _glx.wl.pointerEnterSerial,
                          surface,
                          cursorWayland->xhot / scale,
                          cursorWayland->yhot / scale);
    wl_surface_set_buffer_scale(surface, scale);
    wl_surface_attach(surface, buffer, 0, 0);
    wl_surface_damage(surface, 0, 0,
                      cursorWayland->width, cursorWayland->height);
    wl_surface_commit(surface);
}

static void incrementCursorImage(void)
{
    if (!_glx.wl.pointerSurface)
        return;

    _GLXwindow* window = wl_surface_get_user_data(_glx.wl.pointerSurface);
    if (window->wl.surface != _glx.wl.pointerSurface)
        return;

    _GLXcursor* cursor = window->cursor;
    if (cursor && cursor->wl.cursor)
    {
        cursor->wl.currentImage += 1;
        cursor->wl.currentImage %= cursor->wl.cursor->image_count;
        setCursorImage(window, &cursor->wl);
    }
}

static GLXbool flushDisplay(void)
{
    while (wl_display_flush(_glx.wl.display) == -1)
    {
        if (errno != EAGAIN)
            return GLX_FALSE;

        struct pollfd fd = { wl_display_get_fd(_glx.wl.display), POLLOUT };

        while (poll(&fd, 1, -1) == -1)
        {
            if (errno != EINTR && errno != EAGAIN)
                return GLX_FALSE;
        }
    }

    return GLX_TRUE;
}

static int translateKey(uint32_t scancode)
{
    if (scancode < sizeof(_glx.wl.keycodes) / sizeof(_glx.wl.keycodes[0]))
        return _glx.wl.keycodes[scancode];

    return GLX_KEY_UNKNOWN;
}

static xkb_keysym_t composeSymbol(xkb_keysym_t sym)
{
    if (sym == XKB_KEY_NoSymbol || !_glx.wl.xkb.composeState)
        return sym;
    if (xkb_compose_state_feed(_glx.wl.xkb.composeState, sym)
            != XKB_COMPOSE_FEED_ACCEPTED)
        return sym;
    switch (xkb_compose_state_get_status(_glx.wl.xkb.composeState))
    {
        case XKB_COMPOSE_COMPOSED:
            return xkb_compose_state_get_one_sym(_glx.wl.xkb.composeState);
        case XKB_COMPOSE_COMPOSING:
        case XKB_COMPOSE_CANCELLED:
            return XKB_KEY_NoSymbol;
        case XKB_COMPOSE_NOTHING:
        default:
            return sym;
    }
}

static void inputText(_GLXwindow* window, uint32_t scancode)
{
    const xkb_keysym_t* keysyms;
    const xkb_keycode_t keycode = scancode + 8;

    if (xkb_state_key_get_syms(_glx.wl.xkb.state, keycode, &keysyms) == 1)
    {
        const xkb_keysym_t keysym = composeSymbol(keysyms[0]);
        const uint32_t codepoint = xkb_keysym_to_utf32(keysym);
        if (codepoint != 0)
        {
            const int mods = _glx.wl.xkb.modifiers;
            const int plain = !(mods & (GLX_MOD_CONTROL | GLX_MOD_ALT));
            _glxInputChar(window, codepoint, mods, plain);
        }
    }
}

static void handleEvents(double* timeout)
{
#if defined(GLX_BUILD_LINUX_JOYSTICK)
    if (_glx.joysticksInitialized)
        _glxDetectJoystickConnectionLinux();
#endif

    GLXbool event = GLX_FALSE;
    enum { DISPLAY_FD, KEYREPEAT_FD, CURSOR_FD };
    struct pollfd fds[] =
    {
        [DISPLAY_FD] = { wl_display_get_fd(_glx.wl.display), POLLIN },
        [KEYREPEAT_FD] = { _glx.wl.keyRepeatTimerfd, POLLIN },
        [CURSOR_FD] = { _glx.wl.cursorTimerfd, POLLIN }
    };

    while (!event)
    {
        if (_glx.wl.libdecor.context)
        {
            // Dispatch unconditionally because it also processes non-Wayland events
            if (libdecor_dispatch(_glx.wl.libdecor.context, 0) > 0)
                event = GLX_TRUE;
        }

        while (wl_display_prepare_read(_glx.wl.display) != 0)
        {
            if (wl_display_dispatch_pending(_glx.wl.display) > 0)
                event = GLX_TRUE;
        }

        // If an error other than EAGAIN happens, we have likely been disconnected
        // from the Wayland session; try to handle that the best we can.
        if (!flushDisplay())
        {
            wl_display_cancel_read(_glx.wl.display);

            _GLXwindow* window = _glx.windowListHead;
            while (window)
            {
                _glxInputWindowCloseRequest(window);
                window = window->next;
            }

            return;
        }

        double immediate = 0.0;

        if (event)
            timeout = &immediate;

        if (!_glxPollPOSIX(fds, sizeof(fds) / sizeof(fds[0]), timeout))
        {
            wl_display_cancel_read(_glx.wl.display);
            return;
        }

        if (fds[DISPLAY_FD].revents & POLLIN)
        {
            wl_display_read_events(_glx.wl.display);
            if (wl_display_dispatch_pending(_glx.wl.display) > 0)
                event = GLX_TRUE;
        }
        else
            wl_display_cancel_read(_glx.wl.display);

        if (fds[KEYREPEAT_FD].revents & POLLIN)
        {
            uint64_t repeats;

            if (read(_glx.wl.keyRepeatTimerfd, &repeats, sizeof(repeats)) == 8)
            {
                if (_glx.wl.keyboardFocus)
                {
                    for (uint64_t i = 0; i < repeats; i++)
                    {
                        _glxInputKey(_glx.wl.keyboardFocus,
                                      translateKey(_glx.wl.keyRepeatScancode),
                                      _glx.wl.keyRepeatScancode,
                                      GLX_PRESS,
                                      _glx.wl.xkb.modifiers);
                        inputText(_glx.wl.keyboardFocus, _glx.wl.keyRepeatScancode);
                    }

                    event = GLX_TRUE;
                }

            }
        }

        if (fds[CURSOR_FD].revents & POLLIN)
        {
            uint64_t repeats;

            if (read(_glx.wl.cursorTimerfd, &repeats, sizeof(repeats)) == 8)
                incrementCursorImage();
        }
    }
}

// Reads the specified data offer as the specified MIME type
//
static char* readDataOfferAsString(struct wl_data_offer* offer, const char* mimeType)
{
    int fds[2];

    if (pipe2(fds, O_CLOEXEC) == -1)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to create pipe for data offer: %s",
                        strerror(errno));
        return NULL;
    }

    wl_data_offer_receive(offer, mimeType, fds[1]);
    flushDisplay();
    close(fds[1]);

    char* string = NULL;
    size_t size = 0;
    size_t length = 0;

    for (;;)
    {
        const size_t readSize = 4096;
        const size_t requiredSize = length + readSize + 1;
        if (requiredSize > size)
        {
            char* longer = _glx_realloc(string, requiredSize);
            if (!longer)
            {
                _glxInputError(GLX_OUT_OF_MEMORY, NULL);
                _glx_free(string);
                close(fds[0]);
                return NULL;
            }

            string = longer;
            size = requiredSize;
        }

        const ssize_t result = read(fds[0], string + length, readSize);
        if (result == 0)
            break;
        else if (result == -1)
        {
            if (errno == EINTR)
                continue;

            _glxInputError(GLX_PLATFORM_ERROR,
                            "Wayland: Failed to read from data offer pipe: %s",
                            strerror(errno));
            _glx_free(string);
            close(fds[0]);
            return NULL;
        }

        length += result;
    }

    close(fds[0]);

    string[length] = '\0';
    return string;
}

static void processPointerEnterSurface(struct wl_surface* surface)
{
    _glx.wl.pointerSurface = surface;

    _GLXwindow* window = wl_surface_get_user_data(_glx.wl.pointerSurface);
    if (window->wl.surface == _glx.wl.pointerSurface)
    {
        _glxSetCursorWayland(window, window->cursor);
        _glxInputCursorEnter(window, GLX_TRUE);
    }
}

static void processPointerLeaveSurface(struct wl_surface* surface)
{
    _glx.wl.pointerSurface = NULL;

    _GLXwindow* window = wl_surface_get_user_data(surface);
    if (window->wl.surface == surface)
        _glxInputCursorEnter(window, GLX_FALSE);
    else
    {
        if (window->wl.fallback.decorations)
            window->wl.fallback.cursorName = NULL;
    }
}

static void processPointerMotion(double xpos, double ypos)
{
    _GLXwindow* window = wl_surface_get_user_data(_glx.wl.pointerSurface);
    if (window->wl.surface == _glx.wl.pointerSurface)
    {
        if (window->cursorMode != GLX_CURSOR_DISABLED)
        {
            window->wl.cursorPosX = xpos;
            window->wl.cursorPosY = ypos;
            _glxInputCursorPos(window, window->wl.cursorPosX, window->wl.cursorPosY);
        }
    }
    else
    {
        if (window->wl.fallback.decorations)
            updateFallbackDecorationCursor(window, xpos, ypos);
    }
}

static void processPointerButton(int button, int action)
{
    _GLXwindow* window = wl_surface_get_user_data(_glx.wl.pointerSurface);
    if (window->wl.surface == _glx.wl.pointerSurface)
        _glxInputMouseClick(window, button, action, _glx.wl.xkb.modifiers);
    else
    {
        if (window->wl.fallback.decorations)
            handleFallbackDecorationButton(window, button, action);
    }
}

static void processPointerScroll(double xoffset, double yoffset)
{
    _GLXwindow* window = wl_surface_get_user_data(_glx.wl.pointerSurface);
    if (window->wl.surface == _glx.wl.pointerSurface)
        _glxInputScroll(window, xoffset, yoffset);
}

static void pointerHandleEnter(void* userData,
                               struct wl_pointer* pointer,
                               uint32_t serial,
                               struct wl_surface* surface,
                               wl_fixed_t sx,
                               wl_fixed_t sy)
{
    // Happens in the case we just destroyed the surface.
    if (!surface)
        return;

    if (wl_proxy_get_tag((struct wl_proxy*) surface) != &_glx.wl.tag)
        return;

    _glx.wl.serial = serial;
    _glx.wl.pointerEnterSerial = serial;

    const double xpos = wl_fixed_to_double(sx);
    const double ypos = wl_fixed_to_double(sy);

    if (wl_pointer_get_version(pointer) >= WL_POINTER_FRAME_SINCE_VERSION)
    {
        _glx.wl.pending.events |= (GLX_PENDING_SURFACE | GLX_PENDING_MOTION);
        _glx.wl.pending.pointerSurface = surface;
        _glx.wl.pending.pointerX = xpos;
        _glx.wl.pending.pointerY = ypos;
    }
    else
    {
        processPointerEnterSurface(surface);
        processPointerMotion(xpos, ypos);
    }
}

static void pointerHandleLeave(void* userData,
                               struct wl_pointer* pointer,
                               uint32_t serial,
                               struct wl_surface* surface)
{
    if (!surface)
        return;

    if (wl_proxy_get_tag((struct wl_proxy*) surface) != &_glx.wl.tag)
        return;

    _glx.wl.serial = serial;

    if (wl_pointer_get_version(pointer) >= WL_POINTER_FRAME_SINCE_VERSION)
    {
        _glx.wl.pending.events |= GLX_PENDING_SURFACE;
        _glx.wl.pending.pointerSurface = NULL;
    }
    else
        processPointerLeaveSurface(surface);
}

static void pointerHandleMotion(void* userData,
                                struct wl_pointer* pointer,
                                uint32_t time,
                                wl_fixed_t sx,
                                wl_fixed_t sy)
{
    if (!_glx.wl.pointerSurface)
        return;

    const double xpos = wl_fixed_to_double(sx);
    const double ypos = wl_fixed_to_double(sy);

    if (wl_pointer_get_version(pointer) >= WL_POINTER_FRAME_SINCE_VERSION)
    {
        _glx.wl.pending.events |= GLX_PENDING_MOTION;
        _glx.wl.pending.pointerX = xpos;
        _glx.wl.pending.pointerY = ypos;
    }
    else
        processPointerMotion(xpos, ypos);
}

static void pointerHandleButton(void* userData,
                                struct wl_pointer* pointer,
                                uint32_t serial,
                                uint32_t time,
                                uint32_t buttonID,
                                uint32_t state)
{
    if (!_glx.wl.pointerSurface)
        return;

    _glx.wl.serial = serial;

    const int button = buttonID - BTN_LEFT;
    const int action = (state == WL_POINTER_BUTTON_STATE_PRESSED);

    _GLXwindow* window = wl_surface_get_user_data(_glx.wl.pointerSurface);
    if (window->wl.fallback.decorations)
    {
        if (action == GLX_PRESS)
            window->wl.fallback.buttonPressSerial = serial;
    }

    if (wl_pointer_get_version(pointer) >= WL_POINTER_FRAME_SINCE_VERSION)
    {
        _glx.wl.pending.events |= GLX_PENDING_BUTTON;
        _glx.wl.pending.button = button;
        _glx.wl.pending.action = action;
    }
    else
        processPointerButton(button, action);
}

static void pointerHandleAxis(void* userData,
                              struct wl_pointer* pointer,
                              uint32_t time,
                              uint32_t axis,
                              wl_fixed_t value)
{
    if (!_glx.wl.pointerSurface)
        return;

    if (wl_pointer_get_version(pointer) >= WL_POINTER_FRAME_SINCE_VERSION)
    {
        _glx.wl.pending.events |= GLX_PENDING_SCROLL;
        if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL)
            _glx.wl.pending.scrollX = -wl_fixed_to_double(value) / 10.0;
        else if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL)
            _glx.wl.pending.scrollY = -wl_fixed_to_double(value) / 10.0;
    }
    else
    {
        // NOTE: 10 units of motion per mouse wheel step seems to be a common ratio
        if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL)
            processPointerScroll(-wl_fixed_to_double(value) / 10.0, 0.0);
        else if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL)
            processPointerScroll(0.0, -wl_fixed_to_double(value) / 10.0);
    }
}

static void pointerHandleFrame(void* userData, struct wl_pointer* pointer)
{
    if (_glx.wl.pending.events & GLX_PENDING_SURFACE)
    {
        if (_glx.wl.pointerSurface)
            processPointerLeaveSurface(_glx.wl.pointerSurface);

        if (_glx.wl.pending.pointerSurface)
            processPointerEnterSurface(_glx.wl.pending.pointerSurface);
    }

    if (!_glx.wl.pointerSurface)
        return;

    if (_glx.wl.pending.events & GLX_PENDING_MOTION)
        processPointerMotion(_glx.wl.pending.pointerX, _glx.wl.pending.pointerY);

    if (_glx.wl.pending.events & GLX_PENDING_BUTTON)
        processPointerButton(_glx.wl.pending.button, _glx.wl.pending.action);

    if (_glx.wl.pending.events & GLX_PENDING_DISCRETE)
        processPointerScroll(_glx.wl.pending.discreteX, _glx.wl.pending.discreteY);
    else if (_glx.wl.pending.events & GLX_PENDING_SCROLL)
        processPointerScroll(_glx.wl.pending.scrollX, _glx.wl.pending.scrollY);

    memset(&_glx.wl.pending, 0, sizeof(_glx.wl.pending));
}

static void pointerHandleAxisSource(void* userData,
                                    struct wl_pointer* pointer,
                                    uint32_t axisSource)
{
}

static void pointerHandleAxisStop(void* userData,
                                  struct wl_pointer* pointer,
                                  uint32_t time,
                                  uint32_t axis)
{
}

static void pointerHandleAxisDiscrete(void* userData,
                                      struct wl_pointer* pointer,
                                      uint32_t axis,
                                      int32_t discrete)
{
}

static void pointerHandleAxisValue120(void* data,
                                      struct wl_pointer* pointer,
                                      uint32_t axis,
                                      int32_t value120)
{
    if (!_glx.wl.pointerSurface)
        return;

    _glx.wl.pending.events |= GLX_PENDING_DISCRETE;
    if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL)
        _glx.wl.pending.discreteX = -(value120 / 120.0);
    else if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL)
        _glx.wl.pending.discreteY = -(value120 / 120.0);
}

static const struct wl_pointer_listener pointerListener =
{
    pointerHandleEnter,
    pointerHandleLeave,
    pointerHandleMotion,
    pointerHandleButton,
    pointerHandleAxis,
    pointerHandleFrame,
    pointerHandleAxisSource,
    pointerHandleAxisStop,
    pointerHandleAxisDiscrete,
    pointerHandleAxisValue120
};

static void keyboardHandleKeymap(void* userData,
                                 struct wl_keyboard* keyboard,
                                 uint32_t format,
                                 int fd,
                                 uint32_t size)
{
    struct xkb_keymap* keymap;
    struct xkb_state* state;
    struct xkb_compose_table* composeTable;
    struct xkb_compose_state* composeState;

    char* mapStr;
    const char* locale;

    if (format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1)
    {
        close(fd);
        return;
    }

    mapStr = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (mapStr == MAP_FAILED)
    {
        close(fd);
        return;
    }

    keymap = xkb_keymap_new_from_string(_glx.wl.xkb.context,
                                        mapStr,
                                        XKB_KEYMAP_FORMAT_TEXT_V1,
                                        XKB_KEYMAP_COMPILE_NO_FLAGS);
    munmap(mapStr, size);
    close(fd);

    if (!keymap)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to compile keymap");
        return;
    }

    state = xkb_state_new(keymap);
    if (!state)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to create XKB state");
        xkb_keymap_unref(keymap);
        return;
    }

    // Look up the preferred locale, falling back to "C" as default.
    locale = getenv("LC_ALL");
    if (!locale)
        locale = getenv("LC_CTYPE");
    if (!locale)
        locale = getenv("LANG");
    if (!locale)
        locale = "C";

    composeTable =
        xkb_compose_table_new_from_locale(_glx.wl.xkb.context, locale,
                                          XKB_COMPOSE_COMPILE_NO_FLAGS);
    if (composeTable)
    {
        composeState =
            xkb_compose_state_new(composeTable, XKB_COMPOSE_STATE_NO_FLAGS);
        xkb_compose_table_unref(composeTable);
        if (composeState)
            _glx.wl.xkb.composeState = composeState;
        else
            _glxInputError(GLX_PLATFORM_ERROR,
                            "Wayland: Failed to create XKB compose state");
    }
    else
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to create XKB compose table");
    }

    xkb_keymap_unref(_glx.wl.xkb.keymap);
    xkb_state_unref(_glx.wl.xkb.state);
    _glx.wl.xkb.keymap = keymap;
    _glx.wl.xkb.state = state;

    _glx.wl.xkb.controlIndex  = xkb_keymap_mod_get_index(_glx.wl.xkb.keymap, "Control");
    _glx.wl.xkb.altIndex      = xkb_keymap_mod_get_index(_glx.wl.xkb.keymap, "Mod1");
    _glx.wl.xkb.shiftIndex    = xkb_keymap_mod_get_index(_glx.wl.xkb.keymap, "Shift");
    _glx.wl.xkb.superIndex    = xkb_keymap_mod_get_index(_glx.wl.xkb.keymap, "Mod4");
    _glx.wl.xkb.capsLockIndex = xkb_keymap_mod_get_index(_glx.wl.xkb.keymap, "Lock");
    _glx.wl.xkb.numLockIndex  = xkb_keymap_mod_get_index(_glx.wl.xkb.keymap, "Mod2");
}

static void keyboardHandleEnter(void* userData,
                                struct wl_keyboard* keyboard,
                                uint32_t serial,
                                struct wl_surface* surface,
                                struct wl_array* keys)
{
    // Happens in the case we just destroyed the surface.
    if (!surface)
        return;

    if (wl_proxy_get_tag((struct wl_proxy*) surface) != &_glx.wl.tag)
        return;

    _GLXwindow* window = wl_surface_get_user_data(surface);
    if (surface != window->wl.surface)
        return;

    _glx.wl.serial = serial;
    _glx.wl.keyboardFocus = window;
    _glxInputWindowFocus(window, GLX_TRUE);
}

static void keyboardHandleLeave(void* userData,
                                struct wl_keyboard* keyboard,
                                uint32_t serial,
                                struct wl_surface* surface)
{
    _GLXwindow* window = _glx.wl.keyboardFocus;

    if (!window)
        return;

    struct itimerspec timer = {0};
    timerfd_settime(_glx.wl.keyRepeatTimerfd, 0, &timer, NULL);

    _glx.wl.serial = serial;
    _glx.wl.keyboardFocus = NULL;
    _glxInputWindowFocus(window, GLX_FALSE);
}

static void keyboardHandleKey(void* userData,
                              struct wl_keyboard* keyboard,
                              uint32_t serial,
                              uint32_t time,
                              uint32_t scancode,
                              uint32_t state)
{
    _GLXwindow* window = _glx.wl.keyboardFocus;
    if (!window)
        return;

    const int key = translateKey(scancode);
    const int action =
        state == WL_KEYBOARD_KEY_STATE_PRESSED ? GLX_PRESS : GLX_RELEASE;

    _glx.wl.serial = serial;

    struct itimerspec timer = {0};

    if (action == GLX_PRESS)
    {
        const xkb_keycode_t keycode = scancode + 8;

        if (xkb_keymap_key_repeats(_glx.wl.xkb.keymap, keycode) &&
            _glx.wl.keyRepeatRate > 0)
        {
            _glx.wl.keyRepeatScancode = scancode;
            if (_glx.wl.keyRepeatRate > 1)
                timer.it_interval.tv_nsec = 1000000000 / _glx.wl.keyRepeatRate;
            else
                timer.it_interval.tv_sec = 1;

            timer.it_value.tv_sec = _glx.wl.keyRepeatDelay / 1000;
            timer.it_value.tv_nsec = (_glx.wl.keyRepeatDelay % 1000) * 1000000;
            timerfd_settime(_glx.wl.keyRepeatTimerfd, 0, &timer, NULL);
        }
    }
    else if (scancode == _glx.wl.keyRepeatScancode)
    {
        timerfd_settime(_glx.wl.keyRepeatTimerfd, 0, &timer, NULL);
    }

    _glxInputKey(window, key, scancode, action, _glx.wl.xkb.modifiers);

    if (action == GLX_PRESS)
        inputText(window, scancode);
}

static void keyboardHandleModifiers(void* userData,
                                    struct wl_keyboard* keyboard,
                                    uint32_t serial,
                                    uint32_t modsDepressed,
                                    uint32_t modsLatched,
                                    uint32_t modsLocked,
                                    uint32_t group)
{
    _glx.wl.serial = serial;

    if (!_glx.wl.xkb.keymap)
        return;

    xkb_state_update_mask(_glx.wl.xkb.state,
                          modsDepressed,
                          modsLatched,
                          modsLocked,
                          0,
                          0,
                          group);

    _glx.wl.xkb.modifiers = 0;

    struct
    {
        xkb_mod_index_t index;
        unsigned int bit;
    } modifiers[] =
    {
        { _glx.wl.xkb.controlIndex,  GLX_MOD_CONTROL },
        { _glx.wl.xkb.altIndex,      GLX_MOD_ALT },
        { _glx.wl.xkb.shiftIndex,    GLX_MOD_SHIFT },
        { _glx.wl.xkb.superIndex,    GLX_MOD_SUPER },
        { _glx.wl.xkb.capsLockIndex, GLX_MOD_CAPS_LOCK },
        { _glx.wl.xkb.numLockIndex,  GLX_MOD_NUM_LOCK }
    };

    for (size_t i = 0; i < sizeof(modifiers) / sizeof(modifiers[0]); i++)
    {
        if (xkb_state_mod_index_is_active(_glx.wl.xkb.state,
                                          modifiers[i].index,
                                          XKB_STATE_MODS_EFFECTIVE) == 1)
        {
            _glx.wl.xkb.modifiers |= modifiers[i].bit;
        }
    }
}

static void keyboardHandleRepeatInfo(void* userData,
                                     struct wl_keyboard* keyboard,
                                     int32_t rate,
                                     int32_t delay)
{
    if (keyboard != _glx.wl.keyboard)
        return;

    _glx.wl.keyRepeatRate = rate;
    _glx.wl.keyRepeatDelay = delay;
}

static const struct wl_keyboard_listener keyboardListener =
{
    keyboardHandleKeymap,
    keyboardHandleEnter,
    keyboardHandleLeave,
    keyboardHandleKey,
    keyboardHandleModifiers,
    keyboardHandleRepeatInfo,
};

static void seatHandleCapabilities(void* userData,
                                   struct wl_seat* seat,
                                   enum wl_seat_capability caps)
{
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !_glx.wl.pointer)
    {
        _glx.wl.pointer = wl_seat_get_pointer(seat);
        wl_pointer_add_listener(_glx.wl.pointer, &pointerListener, NULL);
    }
    else if (!(caps & WL_SEAT_CAPABILITY_POINTER) && _glx.wl.pointer)
    {
        if (wl_pointer_get_version(_glx.wl.pointer) >= WL_POINTER_RELEASE_SINCE_VERSION)
            wl_pointer_release(_glx.wl.pointer);
        else
            wl_pointer_destroy(_glx.wl.pointer);

        _glx.wl.pointer = NULL;
    }

    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !_glx.wl.keyboard)
    {
        _glx.wl.keyboard = wl_seat_get_keyboard(seat);
        wl_keyboard_add_listener(_glx.wl.keyboard, &keyboardListener, NULL);

        if (wl_keyboard_get_version(_glx.wl.keyboard) <
            WL_KEYBOARD_REPEAT_INFO_SINCE_VERSION)
        {
            _glx.wl.keyRepeatRate = 4;
            _glx.wl.keyRepeatDelay = 500;
        }
    }
    else if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && _glx.wl.keyboard)
    {
        if (wl_keyboard_get_version(_glx.wl.keyboard) >= WL_KEYBOARD_RELEASE_SINCE_VERSION)
            wl_keyboard_release(_glx.wl.keyboard);
        else
            wl_keyboard_destroy(_glx.wl.keyboard);

        _glx.wl.keyboard = NULL;
    }
}

static void seatHandleName(void* userData,
                           struct wl_seat* seat,
                           const char* name)
{
}

static const struct wl_seat_listener seatListener =
{
    seatHandleCapabilities,
    seatHandleName,
};

static void dataOfferHandleOffer(void* userData,
                                 struct wl_data_offer* offer,
                                 const char* mimeType)
{
    for (unsigned int i = 0; i < _glx.wl.offerCount; i++)
    {
        if (_glx.wl.offers[i].offer == offer)
        {
            if (strcmp(mimeType, "text/plain;charset=utf-8") == 0)
                _glx.wl.offers[i].text_plain_utf8 = GLX_TRUE;
            else if (strcmp(mimeType, "text/uri-list") == 0)
                _glx.wl.offers[i].text_uri_list = GLX_TRUE;

            break;
        }
    }
}

static const struct wl_data_offer_listener dataOfferListener =
{
    dataOfferHandleOffer
};

static void dataDeviceHandleDataOffer(void* userData,
                                      struct wl_data_device* device,
                                      struct wl_data_offer* offer)
{
    _GLXofferWayland* offers =
        _glx_realloc(_glx.wl.offers,
                      sizeof(_GLXofferWayland) * (_glx.wl.offerCount + 1));
    if (!offers)
    {
        _glxInputError(GLX_OUT_OF_MEMORY, NULL);
        return;
    }

    _glx.wl.offers = offers;
    _glx.wl.offerCount++;

    _glx.wl.offers[_glx.wl.offerCount - 1] = (_GLXofferWayland) { offer };
    wl_data_offer_add_listener(offer, &dataOfferListener, NULL);
}

static void dataDeviceHandleEnter(void* userData,
                                  struct wl_data_device* device,
                                  uint32_t serial,
                                  struct wl_surface* surface,
                                  wl_fixed_t x,
                                  wl_fixed_t y,
                                  struct wl_data_offer* offer)
{
    if (_glx.wl.dragOffer)
    {
        wl_data_offer_destroy(_glx.wl.dragOffer);
        _glx.wl.dragOffer = NULL;
        _glx.wl.dragFocus = NULL;
    }

    unsigned int i;

    for (i = 0; i < _glx.wl.offerCount; i++)
    {
        if (_glx.wl.offers[i].offer == offer)
            break;
    }

    if (i == _glx.wl.offerCount)
        return;

    if (surface && wl_proxy_get_tag((struct wl_proxy*) surface) == &_glx.wl.tag)
    {
        _GLXwindow* window = wl_surface_get_user_data(surface);
        if (window->wl.surface == surface)
        {
            if (_glx.wl.offers[i].text_uri_list)
            {
                _glx.wl.dragOffer = offer;
                _glx.wl.dragFocus = window;
                _glx.wl.dragSerial = serial;

                wl_data_offer_accept(offer, serial, "text/uri-list");
            }
        }
    }

    if (!_glx.wl.dragOffer)
    {
        wl_data_offer_accept(offer, serial, NULL);
        wl_data_offer_destroy(offer);
    }

    _glx.wl.offers[i] = _glx.wl.offers[_glx.wl.offerCount - 1];
    _glx.wl.offerCount--;
}

static void dataDeviceHandleLeave(void* userData,
                                  struct wl_data_device* device)
{
    if (_glx.wl.dragOffer)
    {
        wl_data_offer_destroy(_glx.wl.dragOffer);
        _glx.wl.dragOffer = NULL;
        _glx.wl.dragFocus = NULL;
    }
}

static void dataDeviceHandleMotion(void* userData,
                                   struct wl_data_device* device,
                                   uint32_t time,
                                   wl_fixed_t x,
                                   wl_fixed_t y)
{
}

static void dataDeviceHandleDrop(void* userData,
                                 struct wl_data_device* device)
{
    if (!_glx.wl.dragOffer)
        return;

    char* string = readDataOfferAsString(_glx.wl.dragOffer, "text/uri-list");
    if (string)
    {
        int count;
        char** paths = _glxParseUriList(string, &count);
        if (paths)
        {
            _glxInputDrop(_glx.wl.dragFocus, count, (const char**) paths);

            for (int i = 0; i < count; i++)
                _glx_free(paths[i]);

            _glx_free(paths);
        }

        _glx_free(string);
    }
}

static void dataDeviceHandleSelection(void* userData,
                                      struct wl_data_device* device,
                                      struct wl_data_offer* offer)
{
    if (_glx.wl.selectionOffer)
    {
        wl_data_offer_destroy(_glx.wl.selectionOffer);
        _glx.wl.selectionOffer = NULL;
    }

    for (unsigned int i = 0; i < _glx.wl.offerCount; i++)
    {
        if (_glx.wl.offers[i].offer == offer)
        {
            if (_glx.wl.offers[i].text_plain_utf8)
                _glx.wl.selectionOffer = offer;
            else
                wl_data_offer_destroy(offer);

            _glx.wl.offers[i] = _glx.wl.offers[_glx.wl.offerCount - 1];
            _glx.wl.offerCount--;
            break;
        }
    }
}

const struct wl_data_device_listener dataDeviceListener =
{
    dataDeviceHandleDataOffer,
    dataDeviceHandleEnter,
    dataDeviceHandleLeave,
    dataDeviceHandleMotion,
    dataDeviceHandleDrop,
    dataDeviceHandleSelection,
};

static void xdgActivationHandleDone(void* userData,
                                    struct xdg_activation_token_v1* activationToken,
                                    const char* token)
{
    _GLXwindow* window = userData;

    if (activationToken != window->wl.activationToken)
        return;

    xdg_activation_v1_activate(_glx.wl.activationManager, token, window->wl.surface);
    xdg_activation_token_v1_destroy(window->wl.activationToken);
    window->wl.activationToken = NULL;
}

static const struct xdg_activation_token_v1_listener xdgActivationListener =
{
    xdgActivationHandleDone
};

static void callbackHandleFrame(void* userData, struct wl_callback* callback, uint32_t data)
{
    _GLXwindow* window = userData;
    wl_callback_destroy(callback);
    window->wl.egl.callback = NULL;
}

static const struct wl_callback_listener frameCallbackListener =
{
    callbackHandleFrame
};

void _glxAddSeatListenerWayland(struct wl_seat* seat)
{
    wl_seat_add_listener(seat, &seatListener, NULL);
}

void _glxAddDataDeviceListenerWayland(struct wl_data_device* device)
{
    wl_data_device_add_listener(device, &dataDeviceListener, NULL);
}

GLXbool _glxWaitForEGLFrameWayland(_GLXwindow* window)
{
    double timeout = 0.02;

    while (window->wl.egl.callback)
    {
        if (wl_display_prepare_read_queue(_glx.wl.display, window->wl.egl.queue) != 0)
        {
            wl_display_dispatch_queue_pending(_glx.wl.display, window->wl.egl.queue);
            continue;
        }

        if (!flushDisplay())
        {
            wl_display_cancel_read(_glx.wl.display);
            return GLX_FALSE;
        }

        struct pollfd fd = { wl_display_get_fd(_glx.wl.display), POLLIN };

        if (!_glxPollPOSIX(&fd, 1, &timeout))
        {
            wl_display_cancel_read(_glx.wl.display);
            return GLX_FALSE;
        }

        wl_display_read_events(_glx.wl.display);
        wl_display_dispatch_queue_pending(_glx.wl.display, window->wl.egl.queue);
    }

    window->wl.egl.callback = wl_surface_frame(window->wl.egl.wrapper);
    wl_callback_add_listener(window->wl.egl.callback, &frameCallbackListener, window);

    // If the window is hidden when the wait is over then don't swap
    return window->wl.visible;
}

//////////////////////////////////////////////////////////////////////////
//////                       GLX platform API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxCreateWindowWayland(_GLXwindow* window,
                                  const _GLXwndconfig* wndconfig,
                                  const _GLXctxconfig* ctxconfig,
                                  const _GLXfbconfig* fbconfig)
{
    if (!createNativeSurface(window, wndconfig, fbconfig))
        return GLX_FALSE;

    if (ctxconfig->client != GLX_NO_API)
    {
        if (ctxconfig->source == GLX_EGL_CONTEXT_API ||
            ctxconfig->source == GLX_NATIVE_CONTEXT_API)
        {
            window->wl.egl.window = wl_egl_window_create(window->wl.surface,
                                                         window->wl.fbWidth,
                                                         window->wl.fbHeight);
            if (!window->wl.egl.window)
            {
                _glxInputError(GLX_PLATFORM_ERROR,
                                "Wayland: Failed to create EGL window");
                return GLX_FALSE;
            }

            window->wl.egl.queue = wl_display_create_queue(_glx.wl.display);
            if (!window->wl.egl.queue)
            {
                _glxInputError(GLX_PLATFORM_ERROR,
                                "Wayland: Failed to create EGL frame queue");
                return GLX_FALSE;
            }

            window->wl.egl.wrapper = wl_proxy_create_wrapper(window->wl.surface);
            if (!window->wl.egl.wrapper)
            {
                _glxInputError(GLX_PLATFORM_ERROR,
                                "Wayland: Failed to create surface wrapper");
                return GLX_FALSE;
            }

            wl_proxy_set_queue((struct wl_proxy*) window->wl.egl.wrapper,
                               window->wl.egl.queue);

            window->wl.egl.interval = 1;

            if (!_glxInitEGL())
                return GLX_FALSE;
            if (!_glxCreateContextEGL(window, ctxconfig, fbconfig))
                return GLX_FALSE;
        }
        else if (ctxconfig->source == GLX_OSMESA_CONTEXT_API)
        {
            if (!_glxInitOSMesa())
                return GLX_FALSE;
            if (!_glxCreateContextOSMesa(window, ctxconfig, fbconfig))
                return GLX_FALSE;
        }

        if (!_glxRefreshContextAttribs(window, ctxconfig))
            return GLX_FALSE;
    }

    if (wndconfig->mousePassthrough)
        _glxSetWindowMousePassthroughWayland(window, GLX_TRUE);

    if (window->monitor || wndconfig->visible)
    {
        if (!createShellObjects(window))
            return GLX_FALSE;
    }

    return GLX_TRUE;
}

void _glxDestroyWindowWayland(_GLXwindow* window)
{
    if (window->wl.surface == _glx.wl.pointerSurface)
        _glx.wl.pointerSurface = NULL;

    if (window == _glx.wl.keyboardFocus)
    {
        struct itimerspec timer = {0};
        timerfd_settime(_glx.wl.keyRepeatTimerfd, 0, &timer, NULL);

        _glx.wl.keyboardFocus = NULL;
    }

    if (window->wl.fractionalScale)
        wp_fractional_scale_v1_destroy(window->wl.fractionalScale);

    if (window->wl.scalingViewport)
        wp_viewport_destroy(window->wl.scalingViewport);

    if (window->wl.activationToken)
        xdg_activation_token_v1_destroy(window->wl.activationToken);

    if (window->wl.idleInhibitor)
        zwp_idle_inhibitor_v1_destroy(window->wl.idleInhibitor);

    if (window->wl.relativePointer)
        zwp_relative_pointer_v1_destroy(window->wl.relativePointer);

    if (window->wl.lockedPointer)
        zwp_locked_pointer_v1_destroy(window->wl.lockedPointer);

    if (window->wl.confinedPointer)
        zwp_confined_pointer_v1_destroy(window->wl.confinedPointer);

    if (window->context.destroy)
        window->context.destroy(window);

    destroyShellObjects(window);

    if (window->wl.fallback.buffer)
        wl_buffer_destroy(window->wl.fallback.buffer);

    if (window->wl.egl.callback)
        wl_callback_destroy(window->wl.egl.callback);

    if (window->wl.egl.wrapper)
        wl_proxy_wrapper_destroy(window->wl.egl.wrapper);

    if (window->wl.egl.queue)
        wl_event_queue_destroy(window->wl.egl.queue);

    if (window->wl.egl.window)
        wl_egl_window_destroy(window->wl.egl.window);

    if (window->wl.surface)
        wl_surface_destroy(window->wl.surface);

    _glx_free(window->wl.appId);
    _glx_free(window->wl.outputScales);
}

void _glxSetWindowTitleWayland(_GLXwindow* window, const char* title)
{
    if (window->wl.libdecor.frame)
        libdecor_frame_set_title(window->wl.libdecor.frame, title);
    else if (window->wl.xdg.toplevel)
        xdg_toplevel_set_title(window->wl.xdg.toplevel, title);
}

void _glxSetWindowIconWayland(_GLXwindow* window,
                               int count, const GLXimage* images)
{
    _glxInputError(GLX_FEATURE_UNAVAILABLE,
                    "Wayland: The platform does not support setting the window icon");
}

void _glxGetWindowPosWayland(_GLXwindow* window, int* xpos, int* ypos)
{
    // A Wayland client is not aware of its position, so just warn and leave it
    // as (0, 0)

    _glxInputError(GLX_FEATURE_UNAVAILABLE,
                    "Wayland: The platform does not provide the window position");
}

void _glxSetWindowPosWayland(_GLXwindow* window, int xpos, int ypos)
{
    // A Wayland client can not set its position, so just warn

    _glxInputError(GLX_FEATURE_UNAVAILABLE,
                    "Wayland: The platform does not support setting the window position");
}

void _glxGetWindowSizeWayland(_GLXwindow* window, int* width, int* height)
{
    if (width)
        *width = window->wl.width;
    if (height)
        *height = window->wl.height;
}

void _glxSetWindowSizeWayland(_GLXwindow* window, int width, int height)
{
    if (window->monitor)
    {
        // Video mode setting is not available on Wayland
    }
    else
    {
        if (!resizeWindow(window, width, height))
            return;

        if (window->wl.libdecor.frame)
        {
            struct libdecor_state* frameState =
                libdecor_state_new(window->wl.width, window->wl.height);
            libdecor_frame_commit(window->wl.libdecor.frame, frameState, NULL);
            libdecor_state_free(frameState);
        }

        if (window->wl.visible)
            _glxInputWindowDamage(window);
    }
}

void _glxSetWindowSizeLimitsWayland(_GLXwindow* window,
                                     int minwidth, int minheight,
                                     int maxwidth, int maxheight)
{
    if (window->wl.libdecor.frame)
    {
        if (minwidth == GLX_DONT_CARE || minheight == GLX_DONT_CARE)
            minwidth = minheight = 0;

        if (maxwidth == GLX_DONT_CARE || maxheight == GLX_DONT_CARE)
            maxwidth = maxheight = 0;

        libdecor_frame_set_min_content_size(window->wl.libdecor.frame,
                                            minwidth, minheight);
        libdecor_frame_set_max_content_size(window->wl.libdecor.frame,
                                            maxwidth, maxheight);
    }
    else if (window->wl.xdg.toplevel)
        updateXdgSizeLimits(window);
}

void _glxSetWindowAspectRatioWayland(_GLXwindow* window, int numer, int denom)
{
    if (window->wl.maximized || window->wl.fullscreen)
        return;

    int width = window->wl.width, height = window->wl.height;

    if (numer != GLX_DONT_CARE && denom != GLX_DONT_CARE)
    {
        const float aspectRatio = (float) width / (float) height;
        const float targetRatio = (float) numer / (float) denom;
        if (aspectRatio < targetRatio)
            height /= targetRatio;
        else if (aspectRatio > targetRatio)
            width *= targetRatio;
    }

    if (resizeWindow(window, width, height))
    {
        if (window->wl.libdecor.frame)
        {
            struct libdecor_state* frameState =
                libdecor_state_new(window->wl.width, window->wl.height);
            libdecor_frame_commit(window->wl.libdecor.frame, frameState, NULL);
            libdecor_state_free(frameState);
        }

        _glxInputWindowSize(window, window->wl.width, window->wl.height);

        if (window->wl.visible)
            _glxInputWindowDamage(window);
    }
}

void _glxGetFramebufferSizeWayland(_GLXwindow* window, int* width, int* height)
{
    if (width)
        *width = window->wl.fbWidth;
    if (height)
        *height = window->wl.fbHeight;
}

void _glxGetWindowFrameSizeWayland(_GLXwindow* window,
                                    int* left, int* top,
                                    int* right, int* bottom)
{
    if (window->wl.fallback.decorations)
    {
        if (top)
            *top = GLX_CAPTION_HEIGHT;
        if (left)
            *left = GLX_BORDER_SIZE;
        if (right)
            *right = GLX_BORDER_SIZE;
        if (bottom)
            *bottom = GLX_BORDER_SIZE;
    }
}

void _glxGetWindowContentScaleWayland(_GLXwindow* window,
                                       float* xscale, float* yscale)
{
    if (window->wl.fractionalScale)
    {
        if (xscale)
            *xscale = (float) window->wl.scalingNumerator / 120.f;
        if (yscale)
            *yscale = (float) window->wl.scalingNumerator / 120.f;
    }
    else
    {
        if (xscale)
            *xscale = (float) window->wl.bufferScale;
        if (yscale)
            *yscale = (float) window->wl.bufferScale;
    }
}

void _glxIconifyWindowWayland(_GLXwindow* window)
{
    if (window->wl.libdecor.frame)
        libdecor_frame_set_minimized(window->wl.libdecor.frame);
    else if (window->wl.xdg.toplevel)
        xdg_toplevel_set_minimized(window->wl.xdg.toplevel);
}

void _glxRestoreWindowWayland(_GLXwindow* window)
{
    if (window->monitor)
    {
        // There is no way to unset minimized, or even to know if we are
        // minimized, so there is nothing to do in this case.
    }
    else
    {
        // We assume we are not minimized and act only on maximization

        if (window->wl.maximized)
        {
            if (window->wl.libdecor.frame)
                libdecor_frame_unset_maximized(window->wl.libdecor.frame);
            else if (window->wl.xdg.toplevel)
                xdg_toplevel_unset_maximized(window->wl.xdg.toplevel);
            else
                window->wl.maximized = GLX_FALSE;
        }
    }
}

void _glxMaximizeWindowWayland(_GLXwindow* window)
{
    if (window->wl.libdecor.frame)
        libdecor_frame_set_maximized(window->wl.libdecor.frame);
    else if (window->wl.xdg.toplevel)
        xdg_toplevel_set_maximized(window->wl.xdg.toplevel);
    else
        window->wl.maximized = GLX_TRUE;
}

void _glxShowWindowWayland(_GLXwindow* window)
{
    if (!window->wl.libdecor.frame && !window->wl.xdg.toplevel)
    {
        // NOTE: The XDG surface and role are created here so command-line applications
        //       with off-screen windows do not appear in for example the Unity dock
        createShellObjects(window);
    }
}

void _glxHideWindowWayland(_GLXwindow* window)
{
    if (window->wl.visible)
    {
        window->wl.visible = GLX_FALSE;
        destroyShellObjects(window);

        wl_surface_attach(window->wl.surface, NULL, 0, 0);
        wl_surface_commit(window->wl.surface);

        flushDisplay();
    }
}

void _glxRequestWindowAttentionWayland(_GLXwindow* window)
{
    if (!_glx.wl.activationManager)
        return;

    // We're about to overwrite this with a new request
    if (window->wl.activationToken)
        xdg_activation_token_v1_destroy(window->wl.activationToken);

    window->wl.activationToken =
        xdg_activation_v1_get_activation_token(_glx.wl.activationManager);
    xdg_activation_token_v1_add_listener(window->wl.activationToken,
                                         &xdgActivationListener,
                                         window);

    xdg_activation_token_v1_commit(window->wl.activationToken);
}

void _glxFocusWindowWayland(_GLXwindow* window)
{
    if (!_glx.wl.activationManager)
        return;

    if (window->wl.activationToken)
        xdg_activation_token_v1_destroy(window->wl.activationToken);

    window->wl.activationToken =
        xdg_activation_v1_get_activation_token(_glx.wl.activationManager);
    xdg_activation_token_v1_add_listener(window->wl.activationToken,
                                         &xdgActivationListener,
                                         window);

    xdg_activation_token_v1_set_serial(window->wl.activationToken,
                                       _glx.wl.serial,
                                       _glx.wl.seat);

    _GLXwindow* requester = _glx.wl.keyboardFocus;
    if (requester)
    {
        xdg_activation_token_v1_set_surface(window->wl.activationToken,
                                            requester->wl.surface);

        if (requester->wl.appId)
        {
            xdg_activation_token_v1_set_app_id(window->wl.activationToken,
                                               requester->wl.appId);
        }
    }

    xdg_activation_token_v1_commit(window->wl.activationToken);
}

void _glxSetWindowMonitorWayland(_GLXwindow* window,
                                  _GLXmonitor* monitor,
                                  int xpos, int ypos,
                                  int width, int height,
                                  int refreshRate)
{
    if (window->monitor == monitor)
    {
        if (!monitor)
            _glxSetWindowSizeWayland(window, width, height);

        return;
    }

    if (window->monitor)
        releaseMonitor(window);

    _glxInputWindowMonitor(window, monitor);

    if (window->monitor)
        acquireMonitor(window);
    else
        _glxSetWindowSizeWayland(window, width, height);
}

GLXbool _glxWindowFocusedWayland(_GLXwindow* window)
{
    return _glx.wl.keyboardFocus == window;
}

GLXbool _glxWindowIconifiedWayland(_GLXwindow* window)
{
    // xdg-shell doesn’t give any way to request whether a surface is
    // iconified.
    return GLX_FALSE;
}

GLXbool _glxWindowVisibleWayland(_GLXwindow* window)
{
    return window->wl.visible;
}

GLXbool _glxWindowMaximizedWayland(_GLXwindow* window)
{
    return window->wl.maximized;
}

GLXbool _glxWindowHoveredWayland(_GLXwindow* window)
{
    return window->wl.surface == _glx.wl.pointerSurface;
}

GLXbool _glxFramebufferTransparentWayland(_GLXwindow* window)
{
    return window->wl.transparent;
}

void _glxSetWindowResizableWayland(_GLXwindow* window, GLXbool enabled)
{
    if (window->wl.libdecor.frame)
    {
        if (enabled)
        {
            libdecor_frame_set_capabilities(window->wl.libdecor.frame,
                                            LIBDECOR_ACTION_RESIZE);
        }
        else
        {
            libdecor_frame_unset_capabilities(window->wl.libdecor.frame,
                                              LIBDECOR_ACTION_RESIZE);
        }
    }
    else if (window->wl.xdg.toplevel)
        updateXdgSizeLimits(window);
}

void _glxSetWindowDecoratedWayland(_GLXwindow* window, GLXbool enabled)
{
    if (window->wl.libdecor.frame)
    {
        libdecor_frame_set_visibility(window->wl.libdecor.frame, enabled);
    }
    else if (window->wl.xdg.decoration)
    {
        uint32_t mode;

        if (enabled)
            mode = ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE;
        else
            mode = ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE;

        zxdg_toplevel_decoration_v1_set_mode(window->wl.xdg.decoration, mode);
    }
    else if (window->wl.xdg.toplevel)
    {
        if (enabled)
            createFallbackDecorations(window);
        else
            destroyFallbackDecorations(window);
    }
}

void _glxSetWindowFloatingWayland(_GLXwindow* window, GLXbool enabled)
{
    _glxInputError(GLX_FEATURE_UNAVAILABLE,
                    "Wayland: Platform does not support making a window floating");
}

void _glxSetWindowMousePassthroughWayland(_GLXwindow* window, GLXbool enabled)
{
    if (enabled)
    {
        struct wl_region* region = wl_compositor_create_region(_glx.wl.compositor);
        wl_surface_set_input_region(window->wl.surface, region);
        wl_region_destroy(region);
    }
    else
        wl_surface_set_input_region(window->wl.surface, NULL);
}

float _glxGetWindowOpacityWayland(_GLXwindow* window)
{
    return 1.f;
}

void _glxSetWindowOpacityWayland(_GLXwindow* window, float opacity)
{
    _glxInputError(GLX_FEATURE_UNAVAILABLE,
                    "Wayland: The platform does not support setting the window opacity");
}

void _glxSetRawMouseMotionWayland(_GLXwindow* window, GLXbool enabled)
{
    // This is handled in relativePointerHandleRelativeMotion
}

GLXbool _glxRawMouseMotionSupportedWayland(void)
{
    return GLX_TRUE;
}

void _glxPollEventsWayland(void)
{
    double timeout = 0.0;
    handleEvents(&timeout);
}

void _glxWaitEventsWayland(void)
{
    handleEvents(NULL);
}

void _glxWaitEventsTimeoutWayland(double timeout)
{
    handleEvents(&timeout);
}

void _glxPostEmptyEventWayland(void)
{
    struct wl_callback* callback = wl_display_sync(_glx.wl.display);
    wl_callback_add_listener(callback, &noopCallbackListener, NULL);

    flushDisplay();
}

void _glxGetCursorPosWayland(_GLXwindow* window, double* xpos, double* ypos)
{
    if (xpos)
        *xpos = window->wl.cursorPosX;
    if (ypos)
        *ypos = window->wl.cursorPosY;
}

void _glxSetCursorPosWayland(_GLXwindow* window, double x, double y)
{
    _glxInputError(GLX_FEATURE_UNAVAILABLE,
                    "Wayland: The platform does not support setting the cursor position");
}

void _glxSetCursorModeWayland(_GLXwindow* window, int mode)
{
    _glxSetCursorWayland(window, window->cursor);
}

const char* _glxGetScancodeNameWayland(int scancode)
{
    if (scancode < 0 || scancode > 255)
    {
        _glxInputError(GLX_INVALID_VALUE,
                        "Wayland: Invalid scancode %i",
                        scancode);
        return NULL;
    }

    const int key = _glx.wl.keycodes[scancode];
    if (key == GLX_KEY_UNKNOWN)
        return NULL;

    const xkb_keycode_t keycode = scancode + 8;
    const xkb_layout_index_t layout =
        xkb_state_key_get_layout(_glx.wl.xkb.state, keycode);
    if (layout == XKB_LAYOUT_INVALID)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to retrieve layout for key name");
        return NULL;
    }

    const xkb_keysym_t* keysyms = NULL;
    xkb_keymap_key_get_syms_by_level(_glx.wl.xkb.keymap,
                                     keycode,
                                     layout,
                                     0,
                                     &keysyms);
    if (keysyms == NULL)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to retrieve keysym for key name");
        return NULL;
    }

    // WORKAROUND: xkb_keysym_to_utf8() requires the third parameter (size of the output buffer)
    // to be at least 7 (6 bytes + a null terminator), because it was written when UTF-8
    // sequences could be up to 6 bytes long. The _glx.wl.keynames buffers are only 5 bytes
    // long, because UTF-8 sequences are now limited to 4 bytes and no codepoints were ever assigned
    // that needed more than that. To work around this, we first copy to a temporary buffer.
    //
    // See: https://github.com/xkbcommon/libxkbcommon/issues/418
    char temp_buffer[7];
    const int bytes_written = xkb_keysym_to_utf8(keysyms[0], temp_buffer, sizeof(temp_buffer));
    if (bytes_written <= 0 || bytes_written > 5)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to encode keysym as UTF-8");
        return NULL;
    }
    memcpy(_glx.wl.keynames[key], temp_buffer, bytes_written);

    return _glx.wl.keynames[key];
}

int _glxGetKeyScancodeWayland(int key)
{
    return _glx.wl.scancodes[key];
}

GLXbool _glxCreateCursorWayland(_GLXcursor* cursor,
                                  const GLXimage* image,
                                  int xhot, int yhot)
{
    cursor->wl.buffer = createShmBuffer(image);
    if (!cursor->wl.buffer)
        return GLX_FALSE;

    cursor->wl.width = image->width;
    cursor->wl.height = image->height;
    cursor->wl.xhot = xhot;
    cursor->wl.yhot = yhot;
    return GLX_TRUE;
}

GLXbool _glxCreateStandardCursorWayland(_GLXcursor* cursor, int shape)
{
    const char* name = NULL;

    // Try the XDG names first
    switch (shape)
    {
        case GLX_ARROW_CURSOR:
            name = "default";
            break;
        case GLX_IBEAM_CURSOR:
            name = "text";
            break;
        case GLX_CROSSHAIR_CURSOR:
            name = "crosshair";
            break;
        case GLX_POINTING_HAND_CURSOR:
            name = "pointer";
            break;
        case GLX_RESIZE_EW_CURSOR:
            name = "ew-resize";
            break;
        case GLX_RESIZE_NS_CURSOR:
            name = "ns-resize";
            break;
        case GLX_RESIZE_NWSE_CURSOR:
            name = "nwse-resize";
            break;
        case GLX_RESIZE_NESW_CURSOR:
            name = "nesw-resize";
            break;
        case GLX_RESIZE_ALL_CURSOR:
            name = "all-scroll";
            break;
        case GLX_NOT_ALLOWED_CURSOR:
            name = "not-allowed";
            break;
    }

    cursor->wl.cursor = wl_cursor_theme_get_cursor(_glx.wl.cursorTheme, name);

    if (_glx.wl.cursorThemeHiDPI)
    {
        cursor->wl.cursorHiDPI =
            wl_cursor_theme_get_cursor(_glx.wl.cursorThemeHiDPI, name);
    }

    if (!cursor->wl.cursor)
    {
        // Fall back to the core X11 names
        switch (shape)
        {
            case GLX_ARROW_CURSOR:
                name = "left_ptr";
                break;
            case GLX_IBEAM_CURSOR:
                name = "xterm";
                break;
            case GLX_CROSSHAIR_CURSOR:
                name = "crosshair";
                break;
            case GLX_POINTING_HAND_CURSOR:
                name = "hand2";
                break;
            case GLX_RESIZE_EW_CURSOR:
                name = "sb_h_double_arrow";
                break;
            case GLX_RESIZE_NS_CURSOR:
                name = "sb_v_double_arrow";
                break;
            case GLX_RESIZE_ALL_CURSOR:
                name = "fleur";
                break;
            default:
                _glxInputError(GLX_CURSOR_UNAVAILABLE,
                                "Wayland: Standard cursor shape unavailable");
                return GLX_FALSE;
        }

        cursor->wl.cursor = wl_cursor_theme_get_cursor(_glx.wl.cursorTheme, name);
        if (!cursor->wl.cursor)
        {
            _glxInputError(GLX_CURSOR_UNAVAILABLE,
                            "Wayland: Failed to create standard cursor \"%s\"",
                            name);
            return GLX_FALSE;
        }

        if (_glx.wl.cursorThemeHiDPI)
        {
            if (!cursor->wl.cursorHiDPI)
            {
                cursor->wl.cursorHiDPI =
                    wl_cursor_theme_get_cursor(_glx.wl.cursorThemeHiDPI, name);
            }
        }
    }

    return GLX_TRUE;
}

void _glxDestroyCursorWayland(_GLXcursor* cursor)
{
    // If it's a standard cursor we don't need to do anything here
    if (cursor->wl.cursor)
        return;

    if (cursor->wl.buffer)
        wl_buffer_destroy(cursor->wl.buffer);
}

static void relativePointerHandleRelativeMotion(void* userData,
                                                struct zwp_relative_pointer_v1* pointer,
                                                uint32_t timeHi,
                                                uint32_t timeLo,
                                                wl_fixed_t dx,
                                                wl_fixed_t dy,
                                                wl_fixed_t dxUnaccel,
                                                wl_fixed_t dyUnaccel)
{
    _GLXwindow* window = userData;
    double xpos = window->virtualCursorPosX;
    double ypos = window->virtualCursorPosY;

    if (window->cursorMode != GLX_CURSOR_DISABLED)
        return;

    if (window->rawMouseMotion)
    {
        xpos += wl_fixed_to_double(dxUnaccel);
        ypos += wl_fixed_to_double(dyUnaccel);
    }
    else
    {
        xpos += wl_fixed_to_double(dx);
        ypos += wl_fixed_to_double(dy);
    }

    _glxInputCursorPos(window, xpos, ypos);
}

static const struct zwp_relative_pointer_v1_listener relativePointerListener =
{
    relativePointerHandleRelativeMotion
};

static void lockedPointerHandleLocked(void* userData,
                                      struct zwp_locked_pointer_v1* lockedPointer)
{
}

static void lockedPointerHandleUnlocked(void* userData,
                                        struct zwp_locked_pointer_v1* lockedPointer)
{
}

static const struct zwp_locked_pointer_v1_listener lockedPointerListener =
{
    lockedPointerHandleLocked,
    lockedPointerHandleUnlocked
};

static void lockPointer(_GLXwindow* window)
{
    if (!_glx.wl.relativePointerManager)
    {
        _glxInputError(GLX_FEATURE_UNAVAILABLE,
                        "Wayland: The compositor does not support relative pointer motion");
        return;
    }

    if (!_glx.wl.pointerConstraints)
    {
        _glxInputError(GLX_FEATURE_UNAVAILABLE,
                        "Wayland: The compositor does not support locking the pointer");
    }

    window->wl.relativePointer =
        zwp_relative_pointer_manager_v1_get_relative_pointer(
            _glx.wl.relativePointerManager,
            _glx.wl.pointer);
    zwp_relative_pointer_v1_add_listener(window->wl.relativePointer,
                                         &relativePointerListener,
                                         window);

    window->wl.lockedPointer =
        zwp_pointer_constraints_v1_lock_pointer(
            _glx.wl.pointerConstraints,
            window->wl.surface,
            _glx.wl.pointer,
            NULL,
            ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_PERSISTENT);
    zwp_locked_pointer_v1_add_listener(window->wl.lockedPointer,
                                       &lockedPointerListener,
                                       window);
}

static void unlockPointer(_GLXwindow* window)
{
    zwp_relative_pointer_v1_destroy(window->wl.relativePointer);
    window->wl.relativePointer = NULL;

    zwp_locked_pointer_v1_destroy(window->wl.lockedPointer);
    window->wl.lockedPointer = NULL;
}

static void confinedPointerHandleConfined(void* userData,
                                          struct zwp_confined_pointer_v1* confinedPointer)
{
}

static void confinedPointerHandleUnconfined(void* userData,
                                            struct zwp_confined_pointer_v1* confinedPointer)
{
}

static const struct zwp_confined_pointer_v1_listener confinedPointerListener =
{
    confinedPointerHandleConfined,
    confinedPointerHandleUnconfined
};

static void confinePointer(_GLXwindow* window)
{
    if (!_glx.wl.pointerConstraints)
    {
        _glxInputError(GLX_FEATURE_UNAVAILABLE,
                        "Wayland: The compositor does not support confining the pointer");
    }

    window->wl.confinedPointer =
        zwp_pointer_constraints_v1_confine_pointer(
            _glx.wl.pointerConstraints,
            window->wl.surface,
            _glx.wl.pointer,
            NULL,
            ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_PERSISTENT);

    zwp_confined_pointer_v1_add_listener(window->wl.confinedPointer,
                                         &confinedPointerListener,
                                         window);
}

static void unconfinePointer(_GLXwindow* window)
{
    zwp_confined_pointer_v1_destroy(window->wl.confinedPointer);
    window->wl.confinedPointer = NULL;
}

void _glxSetCursorWayland(_GLXwindow* window, _GLXcursor* cursor)
{
    if (!_glx.wl.pointer)
        return;

    if (window->wl.surface != _glx.wl.pointerSurface)
        return;

    // Update pointer lock to match cursor mode
    if (window->cursorMode == GLX_CURSOR_DISABLED)
    {
        if (window->wl.confinedPointer)
            unconfinePointer(window);
        if (!window->wl.lockedPointer)
            lockPointer(window);
    }
    else if (window->cursorMode == GLX_CURSOR_CAPTURED)
    {
        if (window->wl.lockedPointer)
            unlockPointer(window);
        if (!window->wl.confinedPointer)
            confinePointer(window);
    }
    else if (window->cursorMode == GLX_CURSOR_NORMAL ||
             window->cursorMode == GLX_CURSOR_HIDDEN)
    {
        if (window->wl.lockedPointer)
            unlockPointer(window);
        else if (window->wl.confinedPointer)
            unconfinePointer(window);
    }

    if (window->cursorMode == GLX_CURSOR_NORMAL ||
        window->cursorMode == GLX_CURSOR_CAPTURED)
    {
        if (cursor)
            setCursorImage(window, &cursor->wl);
        else
        {
            struct wl_cursor* defaultCursor =
                wl_cursor_theme_get_cursor(_glx.wl.cursorTheme, "left_ptr");
            if (!defaultCursor)
            {
                _glxInputError(GLX_PLATFORM_ERROR,
                                "Wayland: Standard cursor not found");
                return;
            }

            struct wl_cursor* defaultCursorHiDPI = NULL;
            if (_glx.wl.cursorThemeHiDPI)
            {
                defaultCursorHiDPI =
                    wl_cursor_theme_get_cursor(_glx.wl.cursorThemeHiDPI, "left_ptr");
            }

            _GLXcursorWayland cursorWayland =
            {
                defaultCursor,
                defaultCursorHiDPI,
                NULL,
                0, 0,
                0, 0,
                0
            };

            setCursorImage(window, &cursorWayland);
        }
    }
    else if (window->cursorMode == GLX_CURSOR_HIDDEN ||
             window->cursorMode == GLX_CURSOR_DISABLED)
    {
        wl_pointer_set_cursor(_glx.wl.pointer, _glx.wl.pointerEnterSerial, NULL, 0, 0);
    }
}

static void dataSourceHandleTarget(void* userData,
                                   struct wl_data_source* source,
                                   const char* mimeType)
{
    if (_glx.wl.selectionSource != source)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Unknown clipboard data source");
        return;
    }
}

static void dataSourceHandleSend(void* userData,
                                 struct wl_data_source* source,
                                 const char* mimeType,
                                 int fd)
{
    // Ignore it if this is an outdated or invalid request
    if (_glx.wl.selectionSource != source ||
        strcmp(mimeType, "text/plain;charset=utf-8") != 0)
    {
        close(fd);
        return;
    }

    char* string = _glx.wl.clipboardString;
    size_t length = strlen(string);

    while (length > 0)
    {
        const ssize_t result = write(fd, string, length);
        if (result == -1)
        {
            if (errno == EINTR)
                continue;

            _glxInputError(GLX_PLATFORM_ERROR,
                            "Wayland: Error while writing the clipboard: %s",
                            strerror(errno));
            break;
        }

        length -= result;
        string += result;
    }

    close(fd);
}

static void dataSourceHandleCancelled(void* userData,
                                      struct wl_data_source* source)
{
    wl_data_source_destroy(source);

    if (_glx.wl.selectionSource != source)
        return;

    _glx.wl.selectionSource = NULL;
}

static const struct wl_data_source_listener dataSourceListener =
{
    dataSourceHandleTarget,
    dataSourceHandleSend,
    dataSourceHandleCancelled,
};

void _glxSetClipboardStringWayland(const char* string)
{
    if (_glx.wl.selectionSource)
    {
        wl_data_source_destroy(_glx.wl.selectionSource);
        _glx.wl.selectionSource = NULL;
    }

    char* copy = _glx_strdup(string);
    if (!copy)
    {
        _glxInputError(GLX_OUT_OF_MEMORY, NULL);
        return;
    }

    _glx_free(_glx.wl.clipboardString);
    _glx.wl.clipboardString = copy;

    _glx.wl.selectionSource =
        wl_data_device_manager_create_data_source(_glx.wl.dataDeviceManager);
    if (!_glx.wl.selectionSource)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to create clipboard data source");
        return;
    }
    wl_data_source_add_listener(_glx.wl.selectionSource,
                                &dataSourceListener,
                                NULL);
    wl_data_source_offer(_glx.wl.selectionSource, "text/plain;charset=utf-8");
    wl_data_device_set_selection(_glx.wl.dataDevice,
                                 _glx.wl.selectionSource,
                                 _glx.wl.serial);
}

const char* _glxGetClipboardStringWayland(void)
{
    if (!_glx.wl.selectionOffer)
    {
        _glxInputError(GLX_FORMAT_UNAVAILABLE,
                        "Wayland: No clipboard data available");
        return NULL;
    }

    if (_glx.wl.selectionSource)
        return _glx.wl.clipboardString;

    _glx_free(_glx.wl.clipboardString);
    _glx.wl.clipboardString =
        readDataOfferAsString(_glx.wl.selectionOffer, "text/plain;charset=utf-8");
    return _glx.wl.clipboardString;
}

EGLenum _glxGetEGLPlatformWayland(EGLint** attribs)
{
    if (_glx.egl.EXT_platform_base && _glx.egl.EXT_platform_wayland)
        return EGL_PLATFORM_WAYLAND_EXT;
    else
        return 0;
}

EGLNativeDisplayType _glxGetEGLNativeDisplayWayland(void)
{
    return _glx.wl.display;
}

EGLNativeWindowType _glxGetEGLNativeWindowWayland(_GLXwindow* window)
{
    return window->wl.egl.window;
}

void _glxGetRequiredInstanceExtensionsWayland(char** extensions)
{
    if (!_glx.vk.KHR_surface || !_glx.vk.KHR_wayland_surface)
        return;

    extensions[0] = "VK_KHR_surface";
    extensions[1] = "VK_KHR_wayland_surface";
}

GLXbool _glxGetPhysicalDevicePresentationSupportWayland(VkInstance instance,
                                                          VkPhysicalDevice device,
                                                          uint32_t queuefamily)
{
    PFN_vkGetPhysicalDeviceWaylandPresentationSupportKHR
        vkGetPhysicalDeviceWaylandPresentationSupportKHR =
        (PFN_vkGetPhysicalDeviceWaylandPresentationSupportKHR)
        vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceWaylandPresentationSupportKHR");
    if (!vkGetPhysicalDeviceWaylandPresentationSupportKHR)
    {
        _glxInputError(GLX_API_UNAVAILABLE,
                        "Wayland: Vulkan instance missing VK_KHR_wayland_surface extension");
        return VK_NULL_HANDLE;
    }

    return vkGetPhysicalDeviceWaylandPresentationSupportKHR(device,
                                                            queuefamily,
                                                            _glx.wl.display);
}

VkResult _glxCreateWindowSurfaceWayland(VkInstance instance,
                                         _GLXwindow* window,
                                         const VkAllocationCallbacks* allocator,
                                         VkSurfaceKHR* surface)
{
    VkResult err;
    VkWaylandSurfaceCreateInfoKHR sci;
    PFN_vkCreateWaylandSurfaceKHR vkCreateWaylandSurfaceKHR;

    vkCreateWaylandSurfaceKHR = (PFN_vkCreateWaylandSurfaceKHR)
        vkGetInstanceProcAddr(instance, "vkCreateWaylandSurfaceKHR");
    if (!vkCreateWaylandSurfaceKHR)
    {
        _glxInputError(GLX_API_UNAVAILABLE,
                        "Wayland: Vulkan instance missing VK_KHR_wayland_surface extension");
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }

    memset(&sci, 0, sizeof(sci));
    sci.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;
    sci.display = _glx.wl.display;
    sci.surface = window->wl.surface;

    err = vkCreateWaylandSurfaceKHR(instance, &sci, allocator, surface);
    if (err)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Wayland: Failed to create Vulkan surface: %s",
                        _glxGetVulkanResultString(err));
    }

    return err;
}


//////////////////////////////////////////////////////////////////////////
//////                        GLX native API                       //////
//////////////////////////////////////////////////////////////////////////

GLXAPI struct wl_display* glxGetWaylandDisplay(void)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (_glx.platform.platformID != GLX_PLATFORM_WAYLAND)
    {
        _glxInputError(GLX_PLATFORM_UNAVAILABLE,
                        "Wayland: Platform not initialized");
        return NULL;
    }

    return _glx.wl.display;
}

GLXAPI struct wl_surface* glxGetWaylandWindow(GLXwindow* handle)
{
    _GLX_REQUIRE_INIT_OR_RETURN(NULL);

    if (_glx.platform.platformID != GLX_PLATFORM_WAYLAND)
    {
        _glxInputError(GLX_PLATFORM_UNAVAILABLE,
                        "Wayland: Platform not initialized");
        return NULL;
    }

    _GLXwindow* window = (_GLXwindow*) handle;
    assert(window != NULL);

    return window->wl.surface;
}

#endif // _GLX_WAYLAND

