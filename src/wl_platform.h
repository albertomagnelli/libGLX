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

#include <wayland-client-core.h>
#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-compose.h>

typedef VkFlags VkWaylandSurfaceCreateFlagsKHR;

typedef struct VkWaylandSurfaceCreateInfoKHR
{
    VkStructureType                 sType;
    const void*                     pNext;
    VkWaylandSurfaceCreateFlagsKHR  flags;
    struct wl_display*              display;
    struct wl_surface*              surface;
} VkWaylandSurfaceCreateInfoKHR;

typedef VkResult (APIENTRY *PFN_vkCreateWaylandSurfaceKHR)(VkInstance,const VkWaylandSurfaceCreateInfoKHR*,const VkAllocationCallbacks*,VkSurfaceKHR*);
typedef VkBool32 (APIENTRY *PFN_vkGetPhysicalDeviceWaylandPresentationSupportKHR)(VkPhysicalDevice,uint32_t,struct wl_display*);

typedef int (* PFN_wl_display_flush)(struct wl_display* display);
typedef void (* PFN_wl_display_cancel_read)(struct wl_display* display);
typedef int (* PFN_wl_display_dispatch_pending)(struct wl_display* display);
typedef int (* PFN_wl_display_read_events)(struct wl_display* display);
typedef struct wl_display* (* PFN_wl_display_connect)(const char*);
typedef void (* PFN_wl_display_disconnect)(struct wl_display*);
typedef int (* PFN_wl_display_roundtrip)(struct wl_display*);
typedef int (* PFN_wl_display_get_fd)(struct wl_display*);
typedef int (* PFN_wl_display_prepare_read)(struct wl_display*);
typedef struct wl_event_queue* (* PFN_wl_display_create_queue)(struct wl_display*);
typedef void (* PFN_wl_event_queue_destroy)(struct wl_event_queue*);
typedef int (* PFN_wl_display_prepare_read_queue)(struct wl_display*,struct wl_event_queue*);
typedef int (* PFN_wl_display_dispatch_queue_pending)(struct wl_display*,struct wl_event_queue*);
typedef void (* PFN_wl_proxy_marshal)(struct wl_proxy*,uint32_t,...);
typedef int (* PFN_wl_proxy_add_listener)(struct wl_proxy*,void(**)(void),void*);
typedef void (* PFN_wl_proxy_destroy)(struct wl_proxy*);
typedef struct wl_proxy* (* PFN_wl_proxy_marshal_constructor)(struct wl_proxy*,uint32_t,const struct wl_interface*,...);
typedef struct wl_proxy* (* PFN_wl_proxy_marshal_constructor_versioned)(struct wl_proxy*,uint32_t,const struct wl_interface*,uint32_t,...);
typedef void* (* PFN_wl_proxy_get_user_data)(struct wl_proxy*);
typedef void (* PFN_wl_proxy_set_user_data)(struct wl_proxy*,void*);
typedef void (* PFN_wl_proxy_set_tag)(struct wl_proxy*,const char*const*);
typedef const char* const* (* PFN_wl_proxy_get_tag)(struct wl_proxy*);
typedef uint32_t (* PFN_wl_proxy_get_version)(struct wl_proxy*);
typedef struct wl_proxy* (* PFN_wl_proxy_marshal_flags)(struct wl_proxy*,uint32_t,const struct wl_interface*,uint32_t,uint32_t,...);
typedef void* (* PFN_wl_proxy_create_wrapper)(void*);
typedef void (* PFN_wl_proxy_wrapper_destroy)(void*);
typedef void (* PFN_wl_proxy_set_queue)(struct wl_proxy*,struct wl_event_queue*);
#define wl_display_flush _glx.wl.client.display_flush
#define wl_display_cancel_read _glx.wl.client.display_cancel_read
#define wl_display_dispatch_pending _glx.wl.client.display_dispatch_pending
#define wl_display_read_events _glx.wl.client.display_read_events
#define wl_display_disconnect _glx.wl.client.display_disconnect
#define wl_display_roundtrip _glx.wl.client.display_roundtrip
#define wl_display_get_fd _glx.wl.client.display_get_fd
#define wl_display_prepare_read _glx.wl.client.display_prepare_read
#define wl_display_create_queue _glx.wl.client.display_create_queue
#define wl_display_prepare_read_queue _glx.wl.client.display_prepare_read_queue
#define wl_display_dispatch_queue_pending _glx.wl.client.display_dispatch_queue_pending
#define wl_event_queue_destroy _glx.wl.client.event_queue_destroy
#define wl_proxy_marshal _glx.wl.client.proxy_marshal
#define wl_proxy_add_listener _glx.wl.client.proxy_add_listener
#define wl_proxy_destroy _glx.wl.client.proxy_destroy
#define wl_proxy_marshal_constructor _glx.wl.client.proxy_marshal_constructor
#define wl_proxy_marshal_constructor_versioned _glx.wl.client.proxy_marshal_constructor_versioned
#define wl_proxy_get_user_data _glx.wl.client.proxy_get_user_data
#define wl_proxy_set_user_data _glx.wl.client.proxy_set_user_data
#define wl_proxy_get_tag _glx.wl.client.proxy_get_tag
#define wl_proxy_set_tag _glx.wl.client.proxy_set_tag
#define wl_proxy_get_version _glx.wl.client.proxy_get_version
#define wl_proxy_marshal_flags _glx.wl.client.proxy_marshal_flags
#define wl_proxy_create_wrapper _glx.wl.client.proxy_create_wrapper
#define wl_proxy_wrapper_destroy _glx.wl.client.proxy_wrapper_destroy
#define wl_proxy_set_queue _glx.wl.client.proxy_set_queue

struct wl_shm;
struct wl_output;

#define wl_display_interface _glx_wl_display_interface
#define wl_subcompositor_interface _glx_wl_subcompositor_interface
#define wl_compositor_interface _glx_wl_compositor_interface
#define wl_shm_interface _glx_wl_shm_interface
#define wl_data_device_manager_interface _glx_wl_data_device_manager_interface
#define wl_shell_interface _glx_wl_shell_interface
#define wl_buffer_interface _glx_wl_buffer_interface
#define wl_callback_interface _glx_wl_callback_interface
#define wl_data_device_interface _glx_wl_data_device_interface
#define wl_data_offer_interface _glx_wl_data_offer_interface
#define wl_data_source_interface _glx_wl_data_source_interface
#define wl_keyboard_interface _glx_wl_keyboard_interface
#define wl_output_interface _glx_wl_output_interface
#define wl_pointer_interface _glx_wl_pointer_interface
#define wl_region_interface _glx_wl_region_interface
#define wl_registry_interface _glx_wl_registry_interface
#define wl_seat_interface _glx_wl_seat_interface
#define wl_shell_surface_interface _glx_wl_shell_surface_interface
#define wl_shm_pool_interface _glx_wl_shm_pool_interface
#define wl_subsurface_interface _glx_wl_subsurface_interface
#define wl_surface_interface _glx_wl_surface_interface
#define wl_touch_interface _glx_wl_touch_interface
#define zwp_idle_inhibitor_v1_interface _glx_zwp_idle_inhibitor_v1_interface
#define zwp_idle_inhibit_manager_v1_interface _glx_zwp_idle_inhibit_manager_v1_interface
#define zwp_confined_pointer_v1_interface _glx_zwp_confined_pointer_v1_interface
#define zwp_locked_pointer_v1_interface _glx_zwp_locked_pointer_v1_interface
#define zwp_pointer_constraints_v1_interface _glx_zwp_pointer_constraints_v1_interface
#define zwp_relative_pointer_v1_interface _glx_zwp_relative_pointer_v1_interface
#define zwp_relative_pointer_manager_v1_interface _glx_zwp_relative_pointer_manager_v1_interface
#define wp_viewport_interface _glx_wp_viewport_interface
#define wp_viewporter_interface _glx_wp_viewporter_interface
#define xdg_toplevel_interface _glx_xdg_toplevel_interface
#define zxdg_toplevel_decoration_v1_interface _glx_zxdg_toplevel_decoration_v1_interface
#define zxdg_decoration_manager_v1_interface _glx_zxdg_decoration_manager_v1_interface
#define xdg_popup_interface _glx_xdg_popup_interface
#define xdg_positioner_interface _glx_xdg_positioner_interface
#define xdg_surface_interface _glx_xdg_surface_interface
#define xdg_toplevel_interface _glx_xdg_toplevel_interface
#define xdg_wm_base_interface _glx_xdg_wm_base_interface
#define xdg_activation_v1_interface _glx_xdg_activation_v1_interface
#define xdg_activation_token_v1_interface _glx_xdg_activation_token_v1_interface
#define wl_surface_interface _glx_wl_surface_interface
#define wp_fractional_scale_v1_interface _glx_wp_fractional_scale_v1_interface

#define GLX_WAYLAND_WINDOW_STATE         _GLXwindowWayland  wl;
#define GLX_WAYLAND_LIBRARY_WINDOW_STATE _GLXlibraryWayland wl;
#define GLX_WAYLAND_MONITOR_STATE        _GLXmonitorWayland wl;
#define GLX_WAYLAND_CURSOR_STATE         _GLXcursorWayland  wl;

struct wl_cursor_image
{
    uint32_t width;
    uint32_t height;
    uint32_t hotspot_x;
    uint32_t hotspot_y;
    uint32_t delay;
};

struct wl_cursor
{
    unsigned int image_count;
    struct wl_cursor_image** images;
    char* name;
};

typedef struct wl_cursor_theme* (* PFN_wl_cursor_theme_load)(const char*, int, struct wl_shm*);
typedef void (* PFN_wl_cursor_theme_destroy)(struct wl_cursor_theme*);
typedef struct wl_cursor* (* PFN_wl_cursor_theme_get_cursor)(struct wl_cursor_theme*, const char*);
typedef struct wl_buffer* (* PFN_wl_cursor_image_get_buffer)(struct wl_cursor_image*);
#define wl_cursor_theme_load _glx.wl.cursor.theme_load
#define wl_cursor_theme_destroy _glx.wl.cursor.theme_destroy
#define wl_cursor_theme_get_cursor _glx.wl.cursor.theme_get_cursor
#define wl_cursor_image_get_buffer _glx.wl.cursor.image_get_buffer

typedef struct wl_egl_window* (* PFN_wl_egl_window_create)(struct wl_surface*, int, int);
typedef void (* PFN_wl_egl_window_destroy)(struct wl_egl_window*);
typedef void (* PFN_wl_egl_window_resize)(struct wl_egl_window*, int, int, int, int);
#define wl_egl_window_create _glx.wl.egl.window_create
#define wl_egl_window_destroy _glx.wl.egl.window_destroy
#define wl_egl_window_resize _glx.wl.egl.window_resize

typedef struct xkb_context* (* PFN_xkb_context_new)(enum xkb_context_flags);
typedef void (* PFN_xkb_context_unref)(struct xkb_context*);
typedef struct xkb_keymap* (* PFN_xkb_keymap_new_from_string)(struct xkb_context*, const char*, enum xkb_keymap_format, enum xkb_keymap_compile_flags);
typedef void (* PFN_xkb_keymap_unref)(struct xkb_keymap*);
typedef xkb_mod_index_t (* PFN_xkb_keymap_mod_get_index)(struct xkb_keymap*, const char*);
typedef int (* PFN_xkb_keymap_key_repeats)(struct xkb_keymap*, xkb_keycode_t);
typedef int (* PFN_xkb_keymap_key_get_syms_by_level)(struct xkb_keymap*,xkb_keycode_t,xkb_layout_index_t,xkb_level_index_t,const xkb_keysym_t**);
typedef struct xkb_state* (* PFN_xkb_state_new)(struct xkb_keymap*);
typedef void (* PFN_xkb_state_unref)(struct xkb_state*);
typedef int (* PFN_xkb_state_key_get_syms)(struct xkb_state*, xkb_keycode_t, const xkb_keysym_t**);
typedef enum xkb_state_component (* PFN_xkb_state_update_mask)(struct xkb_state*, xkb_mod_mask_t, xkb_mod_mask_t, xkb_mod_mask_t, xkb_layout_index_t, xkb_layout_index_t, xkb_layout_index_t);
typedef xkb_layout_index_t (* PFN_xkb_state_key_get_layout)(struct xkb_state*,xkb_keycode_t);
typedef int (* PFN_xkb_state_mod_index_is_active)(struct xkb_state*,xkb_mod_index_t,enum xkb_state_component);
typedef uint32_t (* PFN_xkb_keysym_to_utf32)(xkb_keysym_t);
typedef int (* PFN_xkb_keysym_to_utf8)(xkb_keysym_t, char*, size_t);
#define xkb_context_new _glx.wl.xkb.context_new
#define xkb_context_unref _glx.wl.xkb.context_unref
#define xkb_keymap_new_from_string _glx.wl.xkb.keymap_new_from_string
#define xkb_keymap_unref _glx.wl.xkb.keymap_unref
#define xkb_keymap_mod_get_index _glx.wl.xkb.keymap_mod_get_index
#define xkb_keymap_key_repeats _glx.wl.xkb.keymap_key_repeats
#define xkb_keymap_key_get_syms_by_level _glx.wl.xkb.keymap_key_get_syms_by_level
#define xkb_state_new _glx.wl.xkb.state_new
#define xkb_state_unref _glx.wl.xkb.state_unref
#define xkb_state_key_get_syms _glx.wl.xkb.state_key_get_syms
#define xkb_state_update_mask _glx.wl.xkb.state_update_mask
#define xkb_state_key_get_layout _glx.wl.xkb.state_key_get_layout
#define xkb_state_mod_index_is_active _glx.wl.xkb.state_mod_index_is_active
#define xkb_keysym_to_utf32 _glx.wl.xkb.keysym_to_utf32
#define xkb_keysym_to_utf8 _glx.wl.xkb.keysym_to_utf8

typedef struct xkb_compose_table* (* PFN_xkb_compose_table_new_from_locale)(struct xkb_context*, const char*, enum xkb_compose_compile_flags);
typedef void (* PFN_xkb_compose_table_unref)(struct xkb_compose_table*);
typedef struct xkb_compose_state* (* PFN_xkb_compose_state_new)(struct xkb_compose_table*, enum xkb_compose_state_flags);
typedef void (* PFN_xkb_compose_state_unref)(struct xkb_compose_state*);
typedef enum xkb_compose_feed_result (* PFN_xkb_compose_state_feed)(struct xkb_compose_state*, xkb_keysym_t);
typedef enum xkb_compose_status (* PFN_xkb_compose_state_get_status)(struct xkb_compose_state*);
typedef xkb_keysym_t (* PFN_xkb_compose_state_get_one_sym)(struct xkb_compose_state*);
#define xkb_compose_table_new_from_locale _glx.wl.xkb.compose_table_new_from_locale
#define xkb_compose_table_unref _glx.wl.xkb.compose_table_unref
#define xkb_compose_state_new _glx.wl.xkb.compose_state_new
#define xkb_compose_state_unref _glx.wl.xkb.compose_state_unref
#define xkb_compose_state_feed _glx.wl.xkb.compose_state_feed
#define xkb_compose_state_get_status _glx.wl.xkb.compose_state_get_status
#define xkb_compose_state_get_one_sym _glx.wl.xkb.compose_state_get_one_sym

struct libdecor;
struct libdecor_frame;
struct libdecor_state;
struct libdecor_configuration;

enum libdecor_error
{
    LIBDECOR_ERROR_COMPOSITOR_INCOMPATIBLE,
    LIBDECOR_ERROR_INVALID_FRAME_CONFIGURATION,
};

enum libdecor_window_state
{
    LIBDECOR_WINDOW_STATE_NONE = 0,
    LIBDECOR_WINDOW_STATE_ACTIVE = 1,
    LIBDECOR_WINDOW_STATE_MAXIMIZED = 2,
    LIBDECOR_WINDOW_STATE_FULLSCREEN = 4,
    LIBDECOR_WINDOW_STATE_TILED_LEFT = 8,
    LIBDECOR_WINDOW_STATE_TILED_RIGHT = 16,
    LIBDECOR_WINDOW_STATE_TILED_TOP = 32,
    LIBDECOR_WINDOW_STATE_TILED_BOTTOM = 64
};

enum libdecor_capabilities
{
    LIBDECOR_ACTION_MOVE = 1,
    LIBDECOR_ACTION_RESIZE = 2,
    LIBDECOR_ACTION_MINIMIZE = 4,
    LIBDECOR_ACTION_FULLSCREEN = 8,
    LIBDECOR_ACTION_CLOSE = 16
};

struct libdecor_interface
{
    void (* error)(struct libdecor*,enum libdecor_error,const char*);
    void (* reserved0)(void);
    void (* reserved1)(void);
    void (* reserved2)(void);
    void (* reserved3)(void);
    void (* reserved4)(void);
    void (* reserved5)(void);
    void (* reserved6)(void);
    void (* reserved7)(void);
    void (* reserved8)(void);
    void (* reserved9)(void);
};

struct libdecor_frame_interface
{
    void (* configure)(struct libdecor_frame*,struct libdecor_configuration*,void*);
    void (* close)(struct libdecor_frame*,void*);
    void (* commit)(struct libdecor_frame*,void*);
    void (* dismiss_popup)(struct libdecor_frame*,const char*,void*);
    void (* reserved0)(void);
    void (* reserved1)(void);
    void (* reserved2)(void);
    void (* reserved3)(void);
    void (* reserved4)(void);
    void (* reserved5)(void);
    void (* reserved6)(void);
    void (* reserved7)(void);
    void (* reserved8)(void);
    void (* reserved9)(void);
};

typedef struct libdecor* (* PFN_libdecor_new)(struct wl_display*,const struct libdecor_interface*);
typedef void (* PFN_libdecor_unref)(struct libdecor*);
typedef int (* PFN_libdecor_get_fd)(struct libdecor*);
typedef int (* PFN_libdecor_dispatch)(struct libdecor*,int);
typedef struct libdecor_frame* (* PFN_libdecor_decorate)(struct libdecor*,struct wl_surface*,const struct libdecor_frame_interface*,void*);
typedef void (* PFN_libdecor_frame_unref)(struct libdecor_frame*);
typedef void (* PFN_libdecor_frame_set_app_id)(struct libdecor_frame*,const char*);
typedef void (* PFN_libdecor_frame_set_title)(struct libdecor_frame*,const char*);
typedef void (* PFN_libdecor_frame_set_minimized)(struct libdecor_frame*);
typedef void (* PFN_libdecor_frame_set_fullscreen)(struct libdecor_frame*,struct wl_output*);
typedef void (* PFN_libdecor_frame_unset_fullscreen)(struct libdecor_frame*);
typedef void (* PFN_libdecor_frame_map)(struct libdecor_frame*);
typedef void (* PFN_libdecor_frame_commit)(struct libdecor_frame*,struct libdecor_state*,struct libdecor_configuration*);
typedef void (* PFN_libdecor_frame_set_min_content_size)(struct libdecor_frame*,int,int);
typedef void (* PFN_libdecor_frame_set_max_content_size)(struct libdecor_frame*,int,int);
typedef void (* PFN_libdecor_frame_set_maximized)(struct libdecor_frame*);
typedef void (* PFN_libdecor_frame_unset_maximized)(struct libdecor_frame*);
typedef void (* PFN_libdecor_frame_set_capabilities)(struct libdecor_frame*,enum libdecor_capabilities);
typedef void (* PFN_libdecor_frame_unset_capabilities)(struct libdecor_frame*,enum libdecor_capabilities);
typedef void (* PFN_libdecor_frame_set_visibility)(struct libdecor_frame*,bool visible);
typedef bool (* PFN_libdecor_frame_is_visible)(struct libdecor_frame*);
typedef struct xdg_toplevel* (* PFN_libdecor_frame_get_xdg_toplevel)(struct libdecor_frame*);
typedef bool (* PFN_libdecor_configuration_get_content_size)(struct libdecor_configuration*,struct libdecor_frame*,int*,int*);
typedef bool (* PFN_libdecor_configuration_get_window_state)(struct libdecor_configuration*,enum libdecor_window_state*);
typedef struct libdecor_state* (* PFN_libdecor_state_new)(int,int);
typedef void (* PFN_libdecor_state_free)(struct libdecor_state*);
#define libdecor_new _glx.wl.libdecor.libdecor_new_
#define libdecor_unref _glx.wl.libdecor.libdecor_unref_
#define libdecor_get_fd _glx.wl.libdecor.libdecor_get_fd_
#define libdecor_dispatch _glx.wl.libdecor.libdecor_dispatch_
#define libdecor_decorate _glx.wl.libdecor.libdecor_decorate_
#define libdecor_frame_unref _glx.wl.libdecor.libdecor_frame_unref_
#define libdecor_frame_set_app_id _glx.wl.libdecor.libdecor_frame_set_app_id_
#define libdecor_frame_set_title _glx.wl.libdecor.libdecor_frame_set_title_
#define libdecor_frame_set_minimized _glx.wl.libdecor.libdecor_frame_set_minimized_
#define libdecor_frame_set_fullscreen _glx.wl.libdecor.libdecor_frame_set_fullscreen_
#define libdecor_frame_unset_fullscreen _glx.wl.libdecor.libdecor_frame_unset_fullscreen_
#define libdecor_frame_map _glx.wl.libdecor.libdecor_frame_map_
#define libdecor_frame_commit _glx.wl.libdecor.libdecor_frame_commit_
#define libdecor_frame_set_min_content_size _glx.wl.libdecor.libdecor_frame_set_min_content_size_
#define libdecor_frame_set_max_content_size _glx.wl.libdecor.libdecor_frame_set_max_content_size_
#define libdecor_frame_set_maximized _glx.wl.libdecor.libdecor_frame_set_maximized_
#define libdecor_frame_unset_maximized _glx.wl.libdecor.libdecor_frame_unset_maximized_
#define libdecor_frame_set_capabilities _glx.wl.libdecor.libdecor_frame_set_capabilities_
#define libdecor_frame_unset_capabilities _glx.wl.libdecor.libdecor_frame_unset_capabilities_
#define libdecor_frame_set_visibility _glx.wl.libdecor.libdecor_frame_set_visibility_
#define libdecor_frame_is_visible _glx.wl.libdecor.libdecor_frame_is_visible_
#define libdecor_frame_get_xdg_toplevel _glx.wl.libdecor.libdecor_frame_get_xdg_toplevel_
#define libdecor_configuration_get_content_size _glx.wl.libdecor.libdecor_configuration_get_content_size_
#define libdecor_configuration_get_window_state _glx.wl.libdecor.libdecor_configuration_get_window_state_
#define libdecor_state_new _glx.wl.libdecor.libdecor_state_new_
#define libdecor_state_free _glx.wl.libdecor.libdecor_state_free_

typedef struct _GLXfallbackEdgeWayland
{
    struct wl_surface*          surface;
    struct wl_subsurface*       subsurface;
    struct wp_viewport*         viewport;
} _GLXfallbackEdgeWayland;

typedef struct _GLXofferWayland
{
    struct wl_data_offer*       offer;
    GLXbool                    text_plain_utf8;
    GLXbool                    text_uri_list;
} _GLXofferWayland;

typedef struct _GLXscaleWayland
{
    struct wl_output*           output;
    int32_t                     factor;
} _GLXscaleWayland;

// Wayland-specific per-window data
//
typedef struct _GLXwindowWayland
{
    int                         width, height;
    int                         fbWidth, fbHeight;
    GLXbool                    visible;
    GLXbool                    maximized;
    GLXbool                    activated;
    GLXbool                    fullscreen;
    GLXbool                    transparent;
    GLXbool                    scaleFramebuffer;
    struct wl_surface*          surface;

    struct {
        struct wl_event_queue*  queue;
        struct wl_egl_window*   window;
        struct wl_callback*     callback;
        struct wl_surface*      wrapper;
        int                     interval;
    } egl;

    struct {
        int                     width, height;
        GLXbool                maximized;
        GLXbool                iconified;
        GLXbool                activated;
        GLXbool                fullscreen;
    } pending;

    struct {
        struct xdg_surface*     surface;
        struct xdg_toplevel*    toplevel;
        struct zxdg_toplevel_decoration_v1* decoration;
        uint32_t                decorationMode;
    } xdg;

    struct {
        struct libdecor_frame*  frame;
    } libdecor;

    double                      cursorPosX, cursorPosY;

    char*                       appId;

    // We need to track the monitors the window spans on to calculate the
    // optimal scaling factor.
    int32_t                     bufferScale;
    _GLXscaleWayland*          outputScales;
    size_t                      outputScaleCount;
    size_t                      outputScaleSize;

    struct wp_viewport*             scalingViewport;
    uint32_t                        scalingNumerator;
    struct wp_fractional_scale_v1*  fractionalScale;

    struct zwp_relative_pointer_v1* relativePointer;
    struct zwp_locked_pointer_v1*   lockedPointer;
    struct zwp_confined_pointer_v1* confinedPointer;

    struct zwp_idle_inhibitor_v1*   idleInhibitor;
    struct xdg_activation_token_v1* activationToken;

    struct {
        GLXbool                    decorations;
        struct wl_buffer*           buffer;
        _GLXfallbackEdgeWayland    top, left, right, bottom;
        double                      pointerX, pointerY;
        uint32_t                    buttonPressSerial;
        const char*                 cursorName;
    } fallback;
} _GLXwindowWayland;

// Wayland-specific global data
//
typedef struct _GLXlibraryWayland
{
    struct wl_display*          display;
    struct wl_registry*         registry;
    struct wl_compositor*       compositor;
    struct wl_subcompositor*    subcompositor;
    struct wl_shm*              shm;
    struct wl_seat*             seat;
    struct wl_pointer*          pointer;
    struct wl_keyboard*         keyboard;
    struct wl_data_device_manager*          dataDeviceManager;
    struct wl_data_device*      dataDevice;
    struct xdg_wm_base*         wmBase;
    struct zxdg_decoration_manager_v1*      decorationManager;
    struct wp_viewporter*       viewporter;
    struct zwp_relative_pointer_manager_v1* relativePointerManager;
    struct zwp_pointer_constraints_v1*      pointerConstraints;
    struct zwp_idle_inhibit_manager_v1*     idleInhibitManager;
    struct xdg_activation_v1*               activationManager;
    struct wp_fractional_scale_manager_v1*  fractionalScaleManager;

    _GLXofferWayland*          offers;
    unsigned int                offerCount;

    struct wl_data_offer*       selectionOffer;
    struct wl_data_source*      selectionSource;

    struct wl_data_offer*       dragOffer;
    _GLXwindow*                dragFocus;
    uint32_t                    dragSerial;

    const char*                 tag;

    struct wl_surface*          pointerSurface;
    struct wl_cursor_theme*     cursorTheme;
    struct wl_cursor_theme*     cursorThemeHiDPI;
    struct wl_surface*          cursorSurface;
    int                         cursorTimerfd;
    uint32_t                    serial;
    uint32_t                    pointerEnterSerial;

    int                         keyRepeatTimerfd;
    int32_t                     keyRepeatRate;
    int32_t                     keyRepeatDelay;
    int                         keyRepeatScancode;

    char*                       clipboardString;
    short int                   keycodes[256];
    short int                   scancodes[GLX_KEY_LAST + 1];
    char                        keynames[GLX_KEY_LAST + 1][5];

    struct {
        struct wl_surface*      pointerSurface;
        unsigned int            events;
        double                  pointerX;
        double                  pointerY;
        double                  scrollX;
        double                  scrollY;
        double                  discreteX;
        double                  discreteY;
        int                     button;
        int                     action;
    } pending;

    struct {
        void*                   handle;
        struct xkb_context*     context;
        struct xkb_keymap*      keymap;
        struct xkb_state*       state;

        struct xkb_compose_state* composeState;

        xkb_mod_index_t         controlIndex;
        xkb_mod_index_t         altIndex;
        xkb_mod_index_t         shiftIndex;
        xkb_mod_index_t         superIndex;
        xkb_mod_index_t         capsLockIndex;
        xkb_mod_index_t         numLockIndex;
        unsigned int            modifiers;

        PFN_xkb_context_new context_new;
        PFN_xkb_context_unref context_unref;
        PFN_xkb_keymap_new_from_string keymap_new_from_string;
        PFN_xkb_keymap_unref keymap_unref;
        PFN_xkb_keymap_mod_get_index keymap_mod_get_index;
        PFN_xkb_keymap_key_repeats keymap_key_repeats;
        PFN_xkb_keymap_key_get_syms_by_level keymap_key_get_syms_by_level;
        PFN_xkb_state_new state_new;
        PFN_xkb_state_unref state_unref;
        PFN_xkb_state_key_get_syms state_key_get_syms;
        PFN_xkb_state_update_mask state_update_mask;
        PFN_xkb_state_key_get_layout state_key_get_layout;
        PFN_xkb_state_mod_index_is_active state_mod_index_is_active;
        PFN_xkb_keysym_to_utf32 keysym_to_utf32;
        PFN_xkb_keysym_to_utf8 keysym_to_utf8;

        PFN_xkb_compose_table_new_from_locale compose_table_new_from_locale;
        PFN_xkb_compose_table_unref compose_table_unref;
        PFN_xkb_compose_state_new compose_state_new;
        PFN_xkb_compose_state_unref compose_state_unref;
        PFN_xkb_compose_state_feed compose_state_feed;
        PFN_xkb_compose_state_get_status compose_state_get_status;
        PFN_xkb_compose_state_get_one_sym compose_state_get_one_sym;
    } xkb;

    _GLXwindow*                keyboardFocus;

    struct {
        void*                                       handle;
        PFN_wl_display_flush                        display_flush;
        PFN_wl_display_cancel_read                  display_cancel_read;
        PFN_wl_display_dispatch_pending             display_dispatch_pending;
        PFN_wl_display_read_events                  display_read_events;
        PFN_wl_display_disconnect                   display_disconnect;
        PFN_wl_display_roundtrip                    display_roundtrip;
        PFN_wl_display_get_fd                       display_get_fd;
        PFN_wl_display_prepare_read                 display_prepare_read;
        PFN_wl_display_create_queue                 display_create_queue;
        PFN_wl_display_prepare_read_queue           display_prepare_read_queue;
        PFN_wl_display_dispatch_queue_pending       display_dispatch_queue_pending;
        PFN_wl_event_queue_destroy                  event_queue_destroy;
        PFN_wl_proxy_marshal                        proxy_marshal;
        PFN_wl_proxy_add_listener                   proxy_add_listener;
        PFN_wl_proxy_destroy                        proxy_destroy;
        PFN_wl_proxy_marshal_constructor            proxy_marshal_constructor;
        PFN_wl_proxy_marshal_constructor_versioned  proxy_marshal_constructor_versioned;
        PFN_wl_proxy_get_user_data                  proxy_get_user_data;
        PFN_wl_proxy_set_user_data                  proxy_set_user_data;
        PFN_wl_proxy_get_tag                        proxy_get_tag;
        PFN_wl_proxy_set_tag                        proxy_set_tag;
        PFN_wl_proxy_get_version                    proxy_get_version;
        PFN_wl_proxy_marshal_flags                  proxy_marshal_flags;
        PFN_wl_proxy_create_wrapper                 proxy_create_wrapper;
        PFN_wl_proxy_wrapper_destroy                proxy_wrapper_destroy;
        PFN_wl_proxy_set_queue                      proxy_set_queue;
    } client;

    struct {
        void*                   handle;

        PFN_wl_cursor_theme_load theme_load;
        PFN_wl_cursor_theme_destroy theme_destroy;
        PFN_wl_cursor_theme_get_cursor theme_get_cursor;
        PFN_wl_cursor_image_get_buffer image_get_buffer;
    } cursor;

    struct {
        void*                   handle;

        PFN_wl_egl_window_create window_create;
        PFN_wl_egl_window_destroy window_destroy;
        PFN_wl_egl_window_resize window_resize;
    } egl;

    struct {
        void*                   handle;
        struct libdecor*        context;
        GLXbool                ready;
        PFN_libdecor_new        libdecor_new_;
        PFN_libdecor_unref      libdecor_unref_;
        PFN_libdecor_get_fd     libdecor_get_fd_;
        PFN_libdecor_dispatch   libdecor_dispatch_;
        PFN_libdecor_decorate   libdecor_decorate_;
        PFN_libdecor_frame_unref libdecor_frame_unref_;
        PFN_libdecor_frame_set_app_id libdecor_frame_set_app_id_;
        PFN_libdecor_frame_set_title libdecor_frame_set_title_;
        PFN_libdecor_frame_set_minimized libdecor_frame_set_minimized_;
        PFN_libdecor_frame_set_fullscreen libdecor_frame_set_fullscreen_;
        PFN_libdecor_frame_unset_fullscreen libdecor_frame_unset_fullscreen_;
        PFN_libdecor_frame_map libdecor_frame_map_;
        PFN_libdecor_frame_commit libdecor_frame_commit_;
        PFN_libdecor_frame_set_min_content_size libdecor_frame_set_min_content_size_;
        PFN_libdecor_frame_set_max_content_size libdecor_frame_set_max_content_size_;
        PFN_libdecor_frame_set_maximized libdecor_frame_set_maximized_;
        PFN_libdecor_frame_unset_maximized libdecor_frame_unset_maximized_;
        PFN_libdecor_frame_set_capabilities libdecor_frame_set_capabilities_;
        PFN_libdecor_frame_unset_capabilities libdecor_frame_unset_capabilities_;
        PFN_libdecor_frame_set_visibility libdecor_frame_set_visibility_;
        PFN_libdecor_frame_is_visible libdecor_frame_is_visible_;
        PFN_libdecor_frame_get_xdg_toplevel libdecor_frame_get_xdg_toplevel_;
        PFN_libdecor_configuration_get_content_size libdecor_configuration_get_content_size_;
        PFN_libdecor_configuration_get_window_state libdecor_configuration_get_window_state_;
        PFN_libdecor_state_new libdecor_state_new_;
        PFN_libdecor_state_free libdecor_state_free_;
    } libdecor;
} _GLXlibraryWayland;

// Wayland-specific per-monitor data
//
typedef struct _GLXmonitorWayland
{
    struct wl_output*           output;
    uint32_t                    name;
    int                         currentMode;

    int                         x;
    int                         y;
    int32_t                     scale;
} _GLXmonitorWayland;

// Wayland-specific per-cursor data
//
typedef struct _GLXcursorWayland
{
    struct wl_cursor*           cursor;
    struct wl_cursor*           cursorHiDPI;
    struct wl_buffer*           buffer;
    int                         width, height;
    int                         xhot, yhot;
    int                         currentImage;
} _GLXcursorWayland;

GLXbool _glxConnectWayland(int platformID, _GLXplatform* platform);
int _glxInitWayland(void);
void _glxTerminateWayland(void);

GLXbool _glxCreateWindowWayland(_GLXwindow* window, const _GLXwndconfig* wndconfig, const _GLXctxconfig* ctxconfig, const _GLXfbconfig* fbconfig);
void _glxDestroyWindowWayland(_GLXwindow* window);
void _glxSetWindowTitleWayland(_GLXwindow* window, const char* title);
void _glxSetWindowIconWayland(_GLXwindow* window, int count, const GLXimage* images);
void _glxGetWindowPosWayland(_GLXwindow* window, int* xpos, int* ypos);
void _glxSetWindowPosWayland(_GLXwindow* window, int xpos, int ypos);
void _glxGetWindowSizeWayland(_GLXwindow* window, int* width, int* height);
void _glxSetWindowSizeWayland(_GLXwindow* window, int width, int height);
void _glxSetWindowSizeLimitsWayland(_GLXwindow* window, int minwidth, int minheight, int maxwidth, int maxheight);
void _glxSetWindowAspectRatioWayland(_GLXwindow* window, int numer, int denom);
void _glxGetFramebufferSizeWayland(_GLXwindow* window, int* width, int* height);
void _glxGetWindowFrameSizeWayland(_GLXwindow* window, int* left, int* top, int* right, int* bottom);
void _glxGetWindowContentScaleWayland(_GLXwindow* window, float* xscale, float* yscale);
void _glxIconifyWindowWayland(_GLXwindow* window);
void _glxRestoreWindowWayland(_GLXwindow* window);
void _glxMaximizeWindowWayland(_GLXwindow* window);
void _glxShowWindowWayland(_GLXwindow* window);
void _glxHideWindowWayland(_GLXwindow* window);
void _glxRequestWindowAttentionWayland(_GLXwindow* window);
void _glxFocusWindowWayland(_GLXwindow* window);
void _glxSetWindowMonitorWayland(_GLXwindow* window, _GLXmonitor* monitor, int xpos, int ypos, int width, int height, int refreshRate);
GLXbool _glxWindowFocusedWayland(_GLXwindow* window);
GLXbool _glxWindowIconifiedWayland(_GLXwindow* window);
GLXbool _glxWindowVisibleWayland(_GLXwindow* window);
GLXbool _glxWindowMaximizedWayland(_GLXwindow* window);
GLXbool _glxWindowHoveredWayland(_GLXwindow* window);
GLXbool _glxFramebufferTransparentWayland(_GLXwindow* window);
void _glxSetWindowResizableWayland(_GLXwindow* window, GLXbool enabled);
void _glxSetWindowDecoratedWayland(_GLXwindow* window, GLXbool enabled);
void _glxSetWindowFloatingWayland(_GLXwindow* window, GLXbool enabled);
float _glxGetWindowOpacityWayland(_GLXwindow* window);
void _glxSetWindowOpacityWayland(_GLXwindow* window, float opacity);
void _glxSetWindowMousePassthroughWayland(_GLXwindow* window, GLXbool enabled);

void _glxSetRawMouseMotionWayland(_GLXwindow* window, GLXbool enabled);
GLXbool _glxRawMouseMotionSupportedWayland(void);

void _glxPollEventsWayland(void);
void _glxWaitEventsWayland(void);
void _glxWaitEventsTimeoutWayland(double timeout);
void _glxPostEmptyEventWayland(void);

void _glxGetCursorPosWayland(_GLXwindow* window, double* xpos, double* ypos);
void _glxSetCursorPosWayland(_GLXwindow* window, double xpos, double ypos);
void _glxSetCursorModeWayland(_GLXwindow* window, int mode);
const char* _glxGetScancodeNameWayland(int scancode);
int _glxGetKeyScancodeWayland(int key);
GLXbool _glxCreateCursorWayland(_GLXcursor* cursor, const GLXimage* image, int xhot, int yhot);
GLXbool _glxCreateStandardCursorWayland(_GLXcursor* cursor, int shape);
void _glxDestroyCursorWayland(_GLXcursor* cursor);
void _glxSetCursorWayland(_GLXwindow* window, _GLXcursor* cursor);
void _glxSetClipboardStringWayland(const char* string);
const char* _glxGetClipboardStringWayland(void);

EGLenum _glxGetEGLPlatformWayland(EGLint** attribs);
EGLNativeDisplayType _glxGetEGLNativeDisplayWayland(void);
EGLNativeWindowType _glxGetEGLNativeWindowWayland(_GLXwindow* window);

void _glxGetRequiredInstanceExtensionsWayland(char** extensions);
GLXbool _glxGetPhysicalDevicePresentationSupportWayland(VkInstance instance, VkPhysicalDevice device, uint32_t queuefamily);
VkResult _glxCreateWindowSurfaceWayland(VkInstance instance, _GLXwindow* window, const VkAllocationCallbacks* allocator, VkSurfaceKHR* surface);

void _glxFreeMonitorWayland(_GLXmonitor* monitor);
void _glxGetMonitorPosWayland(_GLXmonitor* monitor, int* xpos, int* ypos);
void _glxGetMonitorContentScaleWayland(_GLXmonitor* monitor, float* xscale, float* yscale);
void _glxGetMonitorWorkareaWayland(_GLXmonitor* monitor, int* xpos, int* ypos, int* width, int* height);
GLXvidmode* _glxGetVideoModesWayland(_GLXmonitor* monitor, int* count);
GLXbool _glxGetVideoModeWayland(_GLXmonitor* monitor, GLXvidmode* mode);
GLXbool _glxGetGammaRampWayland(_GLXmonitor* monitor, GLXgammaramp* ramp);
void _glxSetGammaRampWayland(_GLXmonitor* monitor, const GLXgammaramp* ramp);

void _glxAddOutputWayland(uint32_t name, uint32_t version);
void _glxUpdateBufferScaleFromOutputsWayland(_GLXwindow* window);

void _glxAddSeatListenerWayland(struct wl_seat* seat);
void _glxAddDataDeviceListenerWayland(struct wl_data_device* device);

GLXbool _glxWaitForEGLFrameWayland(_GLXwindow* window);

