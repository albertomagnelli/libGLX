//========================================================================
// GLX 3.6 - www.glx.org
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

#pragma once

#if defined(_GLX_USE_CONFIG_H)
 #include "glx_config.h"
#endif

#if defined(GLX_INCLUDE_GLCOREARB) || \
    defined(GLX_INCLUDE_ES1)       || \
    defined(GLX_INCLUDE_ES2)       || \
    defined(GLX_INCLUDE_ES3)       || \
    defined(GLX_INCLUDE_ES31)      || \
    defined(GLX_INCLUDE_ES32)      || \
    defined(GLX_INCLUDE_NONE)      || \
    defined(GLX_INCLUDE_GLEXT)     || \
    defined(GLX_INCLUDE_GLU)       || \
    defined(GLX_INCLUDE_VULKAN)    || \
    defined(GLX_DLL)
 #error "You must not define any header option macros when compiling GLX"
#endif

#define GLX_INCLUDE_NONE
#include "../../include/GLX/backend/glx.h"

#include <stdbool.h>

#define _GLX_INSERT_FIRST      0
#define _GLX_INSERT_LAST       1

#define _GLX_POLL_PRESENCE     0
#define _GLX_POLL_AXES         1
#define _GLX_POLL_BUTTONS      2
#define _GLX_POLL_ALL          (_GLX_POLL_AXES | _GLX_POLL_BUTTONS)

#define _GLX_MESSAGE_SIZE      1024

typedef int GLXbool;
typedef void (*GLXproc)(void);

typedef struct _GLXerror       _GLXerror;
typedef struct _GLXinitconfig  _GLXinitconfig;
typedef struct _GLXwndconfig   _GLXwndconfig;
typedef struct _GLXctxconfig   _GLXctxconfig;
typedef struct _GLXfbconfig    _GLXfbconfig;
typedef struct _GLXcontext     _GLXcontext;
typedef struct _GLXwindow      _GLXwindow;
typedef struct _GLXplatform    _GLXplatform;
typedef struct _GLXlibrary     _GLXlibrary;
typedef struct _GLXmonitor     _GLXmonitor;
typedef struct _GLXcursor      _GLXcursor;
typedef struct _GLXmapelement  _GLXmapelement;
typedef struct _GLXmapping     _GLXmapping;
typedef struct _GLXjoystick    _GLXjoystick;
typedef struct _GLXtls         _GLXtls;
typedef struct _GLXmutex       _GLXmutex;

#define GL_VERSION 0x1f02
#define GL_NONE 0
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_UNSIGNED_BYTE 0x1401
#define GL_EXTENSIONS 0x1f03
#define GL_NUM_EXTENSIONS 0x821d
#define GL_CONTEXT_FLAGS 0x821e
#define GL_CONTEXT_FLAG_FORWARD_COMPATIBLE_BIT 0x00000001
#define GL_CONTEXT_FLAG_DEBUG_BIT 0x00000002
#define GL_CONTEXT_PROFILE_MASK 0x9126
#define GL_CONTEXT_COMPATIBILITY_PROFILE_BIT 0x00000002
#define GL_CONTEXT_CORE_PROFILE_BIT 0x00000001
#define GL_RESET_NOTIFICATION_STRATEGY_ARB 0x8256
#define GL_LOSE_CONTEXT_ON_RESET_ARB 0x8252
#define GL_NO_RESET_NOTIFICATION_ARB 0x8261
#define GL_CONTEXT_RELEASE_BEHAVIOR 0x82fb
#define GL_CONTEXT_RELEASE_BEHAVIOR_FLUSH 0x82fc
#define GL_CONTEXT_FLAG_NO_ERROR_BIT_KHR 0x00000008

typedef int GLint;
typedef unsigned int GLuint;
typedef unsigned int GLenum;
typedef unsigned int GLbitfield;
typedef unsigned char GLubyte;

typedef void (APIENTRY * PFNGLCLEARPROC)(GLbitfield);
typedef const GLubyte* (APIENTRY * PFNGLGETSTRINGPROC)(GLenum);
typedef void (APIENTRY * PFNGLGETINTEGERVPROC)(GLenum,GLint*);
typedef const GLubyte* (APIENTRY * PFNGLGETSTRINGIPROC)(GLenum,GLuint);
typedef void (APIENTRY * PFNGLFLUSHPROC)(void);

#define EGL_SUCCESS 0x3000
#define EGL_NOT_INITIALIZED 0x3001
#define EGL_BAD_ACCESS 0x3002
#define EGL_BAD_ALLOC 0x3003
#define EGL_BAD_ATTRIBUTE 0x3004
#define EGL_BAD_CONFIG 0x3005
#define EGL_BAD_CONTEXT 0x3006
#define EGL_BAD_CURRENT_SURFACE 0x3007
#define EGL_BAD_DISPLAY 0x3008
#define EGL_BAD_MATCH 0x3009
#define EGL_BAD_NATIVE_PIXMAP 0x300a
#define EGL_BAD_NATIVE_WINDOW 0x300b
#define EGL_BAD_PARAMETER 0x300c
#define EGL_BAD_SURFACE 0x300d
#define EGL_CONTEXT_LOST 0x300e
#define EGL_COLOR_BUFFER_TYPE 0x303f
#define EGL_RGB_BUFFER 0x308e
#define EGL_SURFACE_TYPE 0x3033
#define EGL_WINDOW_BIT 0x0004
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_ES_BIT 0x0001
#define EGL_OPENGL_ES2_BIT 0x0004
#define EGL_OPENGL_BIT 0x0008
#define EGL_ALPHA_SIZE 0x3021
#define EGL_BLUE_SIZE 0x3022
#define EGL_GREEN_SIZE 0x3023
#define EGL_RED_SIZE 0x3024
#define EGL_DEPTH_SIZE 0x3025
#define EGL_STENCIL_SIZE 0x3026
#define EGL_SAMPLES 0x3031
#define EGL_OPENGL_ES_API 0x30a0
#define EGL_OPENGL_API 0x30a2
#define EGL_NONE 0x3038
#define EGL_RENDER_BUFFER 0x3086
#define EGL_SINGLE_BUFFER 0x3085
#define EGL_EXTENSIONS 0x3055
#define EGL_CONTEXT_CLIENT_VERSION 0x3098
#define EGL_NATIVE_VISUAL_ID 0x302e
#define EGL_NO_SURFACE ((EGLSurface) 0)
#define EGL_NO_DISPLAY ((EGLDisplay) 0)
#define EGL_NO_CONTEXT ((EGLContext) 0)
#define EGL_DEFAULT_DISPLAY ((EGLNativeDisplayType) 0)
#define EGL_PBUFFER_BIT 0x0001
#define EGL_WIDTH 0x3057
#define EGL_HEIGHT 0x3056

#define EGL_CONTEXT_OPENGL_FORWARD_COMPATIBLE_BIT_KHR 0x00000002
#define EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR 0x00000001
#define EGL_CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT_KHR 0x00000002
#define EGL_CONTEXT_OPENGL_DEBUG_BIT_KHR 0x00000001
#define EGL_CONTEXT_OPENGL_RESET_NOTIFICATION_STRATEGY_KHR 0x31bd
#define EGL_NO_RESET_NOTIFICATION_KHR 0x31be
#define EGL_LOSE_CONTEXT_ON_RESET_KHR 0x31bf
#define EGL_CONTEXT_OPENGL_ROBUST_ACCESS_BIT_KHR 0x00000004
#define EGL_CONTEXT_MAJOR_VERSION_KHR 0x3098
#define EGL_CONTEXT_MINOR_VERSION_KHR 0x30fb
#define EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR 0x30fd
#define EGL_CONTEXT_FLAGS_KHR 0x30fc
#define EGL_CONTEXT_OPENGL_NO_ERROR_KHR 0x31b3
#define EGL_GL_COLORSPACE_KHR 0x309d
#define EGL_GL_COLORSPACE_SRGB_KHR 0x3089
#define EGL_CONTEXT_RELEASE_BEHAVIOR_KHR 0x2097
#define EGL_CONTEXT_RELEASE_BEHAVIOR_NONE_KHR 0
#define EGL_CONTEXT_RELEASE_BEHAVIOR_FLUSH_KHR 0x2098
#define EGL_PLATFORM_X11_EXT 0x31d5
#define EGL_PLATFORM_WAYLAND_EXT 0x31d8
#define EGL_PRESENT_OPAQUE_EXT 0x31df
#define EGL_PLATFORM_ANGLE_ANGLE 0x3202
#define EGL_PLATFORM_ANGLE_TYPE_ANGLE 0x3203
#define EGL_PLATFORM_ANGLE_TYPE_OPENGL_ANGLE 0x320d
#define EGL_PLATFORM_ANGLE_TYPE_OPENGLES_ANGLE 0x320e
#define EGL_PLATFORM_ANGLE_TYPE_D3D9_ANGLE 0x3207
#define EGL_PLATFORM_ANGLE_TYPE_D3D11_ANGLE 0x3208
#define EGL_PLATFORM_ANGLE_TYPE_VULKAN_ANGLE 0x3450
#define EGL_PLATFORM_ANGLE_TYPE_METAL_ANGLE 0x3489
#define EGL_PLATFORM_ANGLE_NATIVE_PLATFORM_TYPE_ANGLE 0x348f
#define EGL_PLATFORM_SURFACELESS_MESA 0x31dd

typedef int EGLint;
typedef unsigned int EGLBoolean;
typedef unsigned int EGLenum;
typedef void* EGLConfig;
typedef void* EGLContext;
typedef void* EGLDisplay;
typedef void* EGLSurface;

typedef void* EGLNativeDisplayType;
typedef void* EGLNativeWindowType;

// EGL function pointer typedefs
typedef EGLBoolean (APIENTRY * PFN_eglGetConfigAttrib)(EGLDisplay,EGLConfig,EGLint,EGLint*);
typedef EGLBoolean (APIENTRY * PFN_eglGetConfigs)(EGLDisplay,EGLConfig*,EGLint,EGLint*);
typedef EGLDisplay (APIENTRY * PFN_eglGetDisplay)(EGLNativeDisplayType);
typedef EGLint (APIENTRY * PFN_eglGetError)(void);
typedef EGLBoolean (APIENTRY * PFN_eglInitialize)(EGLDisplay,EGLint*,EGLint*);
typedef EGLBoolean (APIENTRY * PFN_eglTerminate)(EGLDisplay);
typedef EGLBoolean (APIENTRY * PFN_eglBindAPI)(EGLenum);
typedef EGLContext (APIENTRY * PFN_eglCreateContext)(EGLDisplay,EGLConfig,EGLContext,const EGLint*);
typedef EGLBoolean (APIENTRY * PFN_eglDestroySurface)(EGLDisplay,EGLSurface);
typedef EGLBoolean (APIENTRY * PFN_eglDestroyContext)(EGLDisplay,EGLContext);
typedef EGLSurface (APIENTRY * PFN_eglCreateWindowSurface)(EGLDisplay,EGLConfig,EGLNativeWindowType,const EGLint*);
typedef EGLSurface (APIENTRY * PFN_eglCreatePbufferSurface)(EGLDisplay,EGLContext,const EGLint*);
typedef EGLBoolean (APIENTRY * PFN_eglMakeCurrent)(EGLDisplay,EGLSurface,EGLSurface,EGLContext);
typedef EGLBoolean (APIENTRY * PFN_eglSwapBuffers)(EGLDisplay,EGLSurface);
typedef EGLBoolean (APIENTRY * PFN_eglSwapInterval)(EGLDisplay,EGLint);
typedef const char* (APIENTRY * PFN_eglQueryString)(EGLDisplay,EGLint);
typedef GLXglproc (APIENTRY * PFN_eglGetProcAddress)(const char*);
#define eglGetConfigAttrib _glx.egl.GetConfigAttrib
#define eglGetConfigs _glx.egl.GetConfigs
#define eglGetDisplay _glx.egl.GetDisplay
#define eglGetError _glx.egl.GetError
#define eglInitialize _glx.egl.Initialize
#define eglTerminate _glx.egl.Terminate
#define eglBindAPI _glx.egl.BindAPI
#define eglCreateContext _glx.egl.CreateContext
#define eglDestroySurface _glx.egl.DestroySurface
#define eglDestroyContext _glx.egl.DestroyContext
#define eglCreateWindowSurface _glx.egl.CreateWindowSurface
#define eglCreatePbufferSurface _glx.egl.CreatePbufferSurface
#define eglMakeCurrent _glx.egl.MakeCurrent
#define eglSwapBuffers _glx.egl.SwapBuffers
#define eglSwapInterval _glx.egl.SwapInterval
#define eglQueryString _glx.egl.QueryString
#define eglGetProcAddress _glx.egl.GetProcAddress

typedef EGLDisplay (APIENTRY * PFNEGLGETPLATFORMDISPLAYEXTPROC)(EGLenum,void*,const EGLint*);
typedef EGLSurface (APIENTRY * PFNEGLCREATEPLATFORMWINDOWSURFACEEXTPROC)(EGLDisplay,EGLConfig,void*,const EGLint*);
#define eglGetPlatformDisplayEXT _glx.egl.GetPlatformDisplayEXT
#define eglCreatePlatformWindowSurfaceEXT _glx.egl.CreatePlatformWindowSurfaceEXT

#define OSMESA_RGBA 0x1908
#define OSMESA_FORMAT 0x22
#define OSMESA_DEPTH_BITS 0x30
#define OSMESA_STENCIL_BITS 0x31
#define OSMESA_ACCUM_BITS 0x32
#define OSMESA_PROFILE 0x33
#define OSMESA_CORE_PROFILE 0x34
#define OSMESA_COMPAT_PROFILE 0x35
#define OSMESA_CONTEXT_MAJOR_VERSION 0x36
#define OSMESA_CONTEXT_MINOR_VERSION 0x37

typedef void* OSMesaContext;
typedef void (*OSMESAproc)(void);

typedef OSMesaContext (GLAPIENTRY * PFN_OSMesaCreateContextExt)(GLenum,GLint,GLint,GLint,OSMesaContext);
typedef OSMesaContext (GLAPIENTRY * PFN_OSMesaCreateContextAttribs)(const int*,OSMesaContext);
typedef void (GLAPIENTRY * PFN_OSMesaDestroyContext)(OSMesaContext);
typedef int (GLAPIENTRY * PFN_OSMesaMakeCurrent)(OSMesaContext,void*,int,int,int);
typedef int (GLAPIENTRY * PFN_OSMesaGetColorBuffer)(OSMesaContext,int*,int*,int*,void**);
typedef int (GLAPIENTRY * PFN_OSMesaGetDepthBuffer)(OSMesaContext,int*,int*,int*,void**);
typedef GLXglproc (GLAPIENTRY * PFN_OSMesaGetProcAddress)(const char*);
#define OSMesaCreateContextExt _glx.osmesa.CreateContextExt
#define OSMesaCreateContextAttribs _glx.osmesa.CreateContextAttribs
#define OSMesaDestroyContext _glx.osmesa.DestroyContext
#define OSMesaMakeCurrent _glx.osmesa.MakeCurrent
#define OSMesaGetColorBuffer _glx.osmesa.GetColorBuffer
#define OSMesaGetDepthBuffer _glx.osmesa.GetDepthBuffer
#define OSMesaGetProcAddress _glx.osmesa.GetProcAddress

#define VK_NULL_HANDLE 0

typedef void* VkInstance;
typedef void* VkPhysicalDevice;
typedef uint64_t VkSurfaceKHR;
typedef uint32_t VkFlags;
typedef uint32_t VkBool32;

typedef enum VkStructureType
{
    VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR = 1000004000,
    VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR = 1000005000,
    VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR = 1000006000,
    VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR = 1000009000,
    VK_STRUCTURE_TYPE_MACOS_SURFACE_CREATE_INFO_MVK = 1000123000,
    VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT = 1000217000,
    VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT = 1000256000,
    VK_STRUCTURE_TYPE_MAX_ENUM = 0x7FFFFFFF
} VkStructureType;

typedef enum VkResult
{
    VK_SUCCESS = 0,
    VK_NOT_READY = 1,
    VK_TIMEOUT = 2,
    VK_EVENT_SET = 3,
    VK_EVENT_RESET = 4,
    VK_INCOMPLETE = 5,
    VK_ERROR_OUT_OF_HOST_MEMORY = -1,
    VK_ERROR_OUT_OF_DEVICE_MEMORY = -2,
    VK_ERROR_INITIALIZATION_FAILED = -3,
    VK_ERROR_DEVICE_LOST = -4,
    VK_ERROR_MEMORY_MAP_FAILED = -5,
    VK_ERROR_LAYER_NOT_PRESENT = -6,
    VK_ERROR_EXTENSION_NOT_PRESENT = -7,
    VK_ERROR_FEATURE_NOT_PRESENT = -8,
    VK_ERROR_INCOMPATIBLE_DRIVER = -9,
    VK_ERROR_TOO_MANY_OBJECTS = -10,
    VK_ERROR_FORMAT_NOT_SUPPORTED = -11,
    VK_ERROR_SURFACE_LOST_KHR = -1000000000,
    VK_SUBOPTIMAL_KHR = 1000001003,
    VK_ERROR_OUT_OF_DATE_KHR = -1000001004,
    VK_ERROR_INCOMPATIBLE_DISPLAY_KHR = -1000003001,
    VK_ERROR_NATIVE_WINDOW_IN_USE_KHR = -1000000001,
    VK_ERROR_VALIDATION_FAILED_EXT = -1000011001,
    VK_RESULT_MAX_ENUM = 0x7FFFFFFF
} VkResult;

typedef struct VkAllocationCallbacks VkAllocationCallbacks;

typedef struct VkExtensionProperties
{
    char            extensionName[256];
    uint32_t        specVersion;
} VkExtensionProperties;

typedef void (APIENTRY * PFN_vkVoidFunction)(void);

typedef PFN_vkVoidFunction (APIENTRY * PFN_vkGetInstanceProcAddr)(VkInstance,const char*);
typedef VkResult (APIENTRY * PFN_vkEnumerateInstanceExtensionProperties)(const char*,uint32_t*,VkExtensionProperties*);
#define vkGetInstanceProcAddr _glx.vk.GetInstanceProcAddr

#include "platform.h"

#define GLX_NATIVE_INCLUDE_NONE
#include "../../include/GLX/backend/glxnative.h"

// Checks for whether the library has been initialized
#define _GLX_REQUIRE_INIT()                         \
    if (!_glx.initialized)                          \
    {                                                \
        _glxInputError(GLX_NOT_INITIALIZED, NULL); \
        return;                                      \
    }
#define _GLX_REQUIRE_INIT_OR_RETURN(x)              \
    if (!_glx.initialized)                          \
    {                                                \
        _glxInputError(GLX_NOT_INITIALIZED, NULL); \
        return x;                                    \
    }

// Swaps the provided pointers
#define _GLX_SWAP(type, x, y) \
    {                          \
        type t;                \
        t = x;                 \
        x = y;                 \
        y = t;                 \
    }

// Per-thread error structure
//
struct _GLXerror
{
    _GLXerror*     next;
    int             code;
    char            description[_GLX_MESSAGE_SIZE];
};

// Initialization configuration
//
// Parameters relating to the initialization of the library
//
struct _GLXinitconfig
{
    bool          hatButtons;
    int           angleType;
    int           platformID;
    PFN_vkGetInstanceProcAddr vulkanLoader;
    struct {
        bool      menubar;
        bool      chdir;
    } ns;
    struct {
        bool      xcbVulkanSurface;
    } x11;
    struct {
        int       libdecorMode;
    } wl;
};

// Window configuration
//
// Parameters relating to the creation of the window but not directly related
// to the framebuffer.  This is used to pass window creation parameters from
// shared code to the platform API.
//
struct _GLXwndconfig
{
    int           xpos;
    int           ypos;
    int           width;
    int           height;
    bool          resizable;
    bool          visible;
    bool          decorated;
    bool          focused;
    bool          autoIconify;
    bool          floating;
    bool          maximized;
    bool          centerCursor;
    bool          focusOnShow;
    bool          mousePassthrough;
    bool          scaleToMonitor;
    bool          scaleFramebuffer;
    struct {
        char      frameName[256];
    } ns;
    struct {
        char      className[256];
        char      instanceName[256];
    } x11;
    struct {
        bool      keymenu;
        bool      showDefault;
    } win32;
    struct {
        char      appId[256];
    } wl;
};

// Context configuration
//
// Parameters relating to the creation of the context but not directly related
// to the framebuffer.  This is used to pass context creation parameters from
// shared code to the platform API.
//
struct _GLXctxconfig
{
    int           client;
    int           source;
    int           major;
    int           minor;
    bool          forward;
    bool          debug;
    bool          noerror;
    int           profile;
    int           robustness;
    int           release;
    _GLXwindow*  share;
    struct {
        bool      offline;
    } nsgl;
};

// Framebuffer configuration
//
// This describes buffers and their sizes.  It also contains
// a platform-specific ID used to map back to the backend API object.
//
// It is used to pass framebuffer parameters from shared code to the platform
// API and also to enumerate and select available framebuffer configs.
//
struct _GLXfbconfig
{
    int         redBits;
    int         greenBits;
    int         blueBits;
    int         alphaBits;
    int         depthBits;
    int         stencilBits;
    int         accumRedBits;
    int         accumGreenBits;
    int         accumBlueBits;
    int         accumAlphaBits;
    int         auxBuffers;
    bool        stereo;
    int         samples;
    bool        sRGB;
    bool        doublebuffer;
    bool        transparent;
    uintptr_t   handle;
};

// Context structure
//
struct _GLXcontext
{
    int                 client;
    int                 source;
    int                 major, minor, revision;
    GLXbool            forward, debug, noerror;
    int                 profile;
    int                 robustness;
    int                 release;

    PFNGLGETSTRINGIPROC  GetStringi;
    PFNGLGETINTEGERVPROC GetIntegerv;
    PFNGLGETSTRINGPROC   GetString;
    PFNGLFLUSHPROC       Flush;

    void (*makeCurrent)(_GLXwindow*);
    void (*swapBuffers)(_GLXwindow*);
    void (*swapInterval)(int);
    int (*extensionSupported)(const char*);
    GLXglproc (*getProcAddress)(const char*);
    void (*destroy)(_GLXwindow*);

    struct {
        EGLConfig       config;
        EGLContext      handle;
        EGLSurface      surface;
        void*           client;
    } egl;

    struct {
        OSMesaContext   handle;
        int             width;
        int             height;
        void*           buffer;
    } osmesa;

    // This is defined in platform.h
    GLX_PLATFORM_CONTEXT_STATE
};

// Window and context structure
//
struct _GLXwindow
{
    struct _GLXwindow* next;

    // Window settings and state
    GLXbool            resizable;
    GLXbool            decorated;
    GLXbool            autoIconify;
    GLXbool            floating;
    GLXbool            focusOnShow;
    GLXbool            mousePassthrough;
    GLXbool            shouldClose;
    void*               userPointer;
    GLXbool            doublebuffer;
    GLXvidmode         videoMode;
    _GLXmonitor*       monitor;
    _GLXcursor*        cursor;
    char*               title;

    int                 minwidth, minheight;
    int                 maxwidth, maxheight;
    int                 numer, denom;

    GLXbool            stickyKeys;
    GLXbool            stickyMouseButtons;
    GLXbool            lockKeyMods;
    GLXbool            disableMouseButtonLimit;
    int                 cursorMode;
    char                mouseButtons[GLX_MOUSE_BUTTON_LAST + 1];
    char                keys[GLX_KEY_LAST + 1];
    // Virtual cursor position when cursor is disabled
    double              virtualCursorPosX, virtualCursorPosY;
    GLXbool            rawMouseMotion;

    _GLXcontext        context;

    struct {
        GLXwindowposfun          pos;
        GLXwindowsizefun         size;
        GLXwindowclosefun        close;
        GLXwindowrefreshfun      refresh;
        GLXwindowfocusfun        focus;
        GLXwindowiconifyfun      iconify;
        GLXwindowmaximizefun     maximize;
        GLXframebuffersizefun    fbsize;
        GLXwindowcontentscalefun scale;
        GLXmousebuttonfun        mouseButton;
        GLXcursorposfun          cursorPos;
        GLXcursorenterfun        cursorEnter;
        GLXscrollfun             scroll;
        GLXkeyfun                key;
        GLXcharfun               character;
        GLXcharmodsfun           charmods;
        GLXdropfun               drop;
    } callbacks;

    // This is defined in platform.h
    GLX_PLATFORM_WINDOW_STATE
};

// Monitor structure
//
struct _GLXmonitor
{
    char            name[128];
    void*           userPointer;

    // Physical dimensions in millimeters.
    int             widthMM, heightMM;

    // The window whose video mode is current on this monitor
    _GLXwindow*    window;

    GLXvidmode*    modes;
    int             modeCount;
    GLXvidmode     currentMode;

    GLXgammaramp   originalRamp;
    GLXgammaramp   currentRamp;

    // This is defined in platform.h
    GLX_PLATFORM_MONITOR_STATE
};

// Cursor structure
//
struct _GLXcursor
{
    _GLXcursor*    next;
    // This is defined in platform.h
    GLX_PLATFORM_CURSOR_STATE
};

// Gamepad mapping element structure
//
struct _GLXmapelement
{
    uint8_t         type;
    uint8_t         index;
    int8_t          axisScale;
    int8_t          axisOffset;
};

// Gamepad mapping structure
//
struct _GLXmapping
{
    char            name[128];
    char            guid[33];
    _GLXmapelement buttons[15];
    _GLXmapelement axes[6];
};

// Joystick structure
//
struct _GLXjoystick
{
    GLXbool        allocated;
    GLXbool        connected;
    float*          axes;
    int             axisCount;
    unsigned char*  buttons;
    int             buttonCount;
    unsigned char*  hats;
    int             hatCount;
    char            name[128];
    void*           userPointer;
    char            guid[33];
    _GLXmapping*   mapping;

    // This is defined in platform.h
    GLX_PLATFORM_JOYSTICK_STATE
};

// Thread local storage structure
//
struct _GLXtls
{
    // This is defined in platform.h
    GLX_PLATFORM_TLS_STATE
};

// Mutex structure
//
struct _GLXmutex
{
    // This is defined in platform.h
    GLX_PLATFORM_MUTEX_STATE
};

// Platform API structure
//
struct _GLXplatform
{
    int platformID;
    // init
    GLXbool (*init)(void);
    void (*terminate)(void);
    // input
    void (*getCursorPos)(_GLXwindow*,double*,double*);
    void (*setCursorPos)(_GLXwindow*,double,double);
    void (*setCursorMode)(_GLXwindow*,int);
    void (*setRawMouseMotion)(_GLXwindow*,GLXbool);
    GLXbool (*rawMouseMotionSupported)(void);
    GLXbool (*createCursor)(_GLXcursor*,const GLXimage*,int,int);
    GLXbool (*createStandardCursor)(_GLXcursor*,int);
    void (*destroyCursor)(_GLXcursor*);
    void (*setCursor)(_GLXwindow*,_GLXcursor*);
    const char* (*getScancodeName)(int);
    int (*getKeyScancode)(int);
    void (*setClipboardString)(const char*);
    const char* (*getClipboardString)(void);
    GLXbool (*initJoysticks)(void);
    void (*terminateJoysticks)(void);
    GLXbool (*pollJoystick)(_GLXjoystick*,int);
    const char* (*getMappingName)(void);
    void (*updateGamepadGUID)(char*);
    // Force Feedback (evdev/XInput); NULL, wenn die Plattform es nicht kann
    GLXbool (*hasForceFeedback)(_GLXjoystick*);
    GLXbool (*playRumble)(_GLXjoystick*,float,float,double);
    GLXbool (*playEffect)(_GLXjoystick*,int,float,double);
    GLXbool (*stopEffects)(_GLXjoystick*);
    void (*closeForceFeedback)(_GLXjoystick*);
    // monitor
    void (*freeMonitor)(_GLXmonitor*);
    void (*getMonitorPos)(_GLXmonitor*,int*,int*);
    void (*getMonitorContentScale)(_GLXmonitor*,float*,float*);
    void (*getMonitorWorkarea)(_GLXmonitor*,int*,int*,int*,int*);
    GLXvidmode* (*getVideoModes)(_GLXmonitor*,int*);
    GLXbool (*getVideoMode)(_GLXmonitor*,GLXvidmode*);
    GLXbool (*getGammaRamp)(_GLXmonitor*,GLXgammaramp*);
    void (*setGammaRamp)(_GLXmonitor*,const GLXgammaramp*);
    // window
    GLXbool (*createWindow)(_GLXwindow*,const _GLXwndconfig*,const _GLXctxconfig*,const _GLXfbconfig*);
    void (*destroyWindow)(_GLXwindow*);
    void (*setWindowTitle)(_GLXwindow*,const char*);
    void (*setWindowIcon)(_GLXwindow*,int,const GLXimage*);
    void (*getWindowPos)(_GLXwindow*,int*,int*);
    void (*setWindowPos)(_GLXwindow*,int,int);
    void (*getWindowSize)(_GLXwindow*,int*,int*);
    void (*setWindowSize)(_GLXwindow*,int,int);
    void (*setWindowSizeLimits)(_GLXwindow*,int,int,int,int);
    void (*setWindowAspectRatio)(_GLXwindow*,int,int);
    void (*getFramebufferSize)(_GLXwindow*,int*,int*);
    void (*getWindowFrameSize)(_GLXwindow*,int*,int*,int*,int*);
    void (*getWindowContentScale)(_GLXwindow*,float*,float*);
    void (*iconifyWindow)(_GLXwindow*);
    void (*restoreWindow)(_GLXwindow*);
    void (*maximizeWindow)(_GLXwindow*);
    void (*showWindow)(_GLXwindow*);
    void (*hideWindow)(_GLXwindow*);
    void (*requestWindowAttention)(_GLXwindow*);
    void (*focusWindow)(_GLXwindow*);
    void (*setWindowMonitor)(_GLXwindow*,_GLXmonitor*,int,int,int,int,int);
    GLXbool (*windowFocused)(_GLXwindow*);
    GLXbool (*windowIconified)(_GLXwindow*);
    GLXbool (*windowVisible)(_GLXwindow*);
    GLXbool (*windowMaximized)(_GLXwindow*);
    GLXbool (*windowHovered)(_GLXwindow*);
    GLXbool (*framebufferTransparent)(_GLXwindow*);
    float (*getWindowOpacity)(_GLXwindow*);
    void (*setWindowResizable)(_GLXwindow*,GLXbool);
    void (*setWindowDecorated)(_GLXwindow*,GLXbool);
    void (*setWindowFloating)(_GLXwindow*,GLXbool);
    void (*setWindowOpacity)(_GLXwindow*,float);
    void (*setWindowMousePassthrough)(_GLXwindow*,GLXbool);
    void (*pollEvents)(void);
    void (*waitEvents)(void);
    void (*waitEventsTimeout)(double);
    void (*postEmptyEvent)(void);
    // EGL
    EGLenum (*getEGLPlatform)(EGLint**);
    EGLNativeDisplayType (*getEGLNativeDisplay)(void);
    EGLNativeWindowType (*getEGLNativeWindow)(_GLXwindow*);
    // vulkan
    void (*getRequiredInstanceExtensions)(char**);
    GLXbool (*getPhysicalDevicePresentationSupport)(VkInstance,VkPhysicalDevice,uint32_t);
    VkResult (*createWindowSurface)(VkInstance,_GLXwindow*,const VkAllocationCallbacks*,VkSurfaceKHR*);
};

// Library global data
//
struct _GLXlibrary
{
    GLXbool            initialized;
    GLXallocator       allocator;

    _GLXplatform       platform;

    struct {
        _GLXinitconfig init;
        _GLXfbconfig   framebuffer;
        _GLXwndconfig  window;
        _GLXctxconfig  context;
        int             refreshRate;
    } hints;

    _GLXerror*         errorListHead;
    _GLXcursor*        cursorListHead;
    _GLXwindow*        windowListHead;

    _GLXmonitor**      monitors;
    int                 monitorCount;

    GLXbool            joysticksInitialized;
    _GLXjoystick       joysticks[GLX_JOYSTICK_LAST + 1];
    _GLXmapping*       mappings;
    int                 mappingCount;

    _GLXtls            errorSlot;
    _GLXtls            contextSlot;
    _GLXmutex          errorLock;

    struct {
        uint64_t        offset;
        // This is defined in platform.h
        GLX_PLATFORM_LIBRARY_TIMER_STATE
    } timer;

    struct {
        EGLenum         platform;
        EGLDisplay      display;
        EGLint          major, minor;
        GLXbool        prefix;

        bool            KHR_create_context;
        bool            KHR_create_context_no_error;
        bool            KHR_gl_colorspace;
        bool            KHR_get_all_proc_addresses;
        bool            KHR_context_flush_control;
        bool            EXT_client_extensions;
        bool            EXT_platform_base;
        bool            EXT_platform_x11;
        bool            EXT_platform_wayland;
        bool            EXT_present_opaque;
        bool            ANGLE_platform_angle;
        bool            ANGLE_platform_angle_opengl;
        bool            ANGLE_platform_angle_d3d;
        bool            ANGLE_platform_angle_vulkan;
        bool            ANGLE_platform_angle_metal;
        bool            MESA_platform_surfaceless;

        void*           handle;

        PFN_eglGetConfigAttrib      GetConfigAttrib;
        PFN_eglGetConfigs           GetConfigs;
        PFN_eglGetDisplay           GetDisplay;
        PFN_eglGetError             GetError;
        PFN_eglInitialize           Initialize;
        PFN_eglTerminate            Terminate;
        PFN_eglBindAPI              BindAPI;
        PFN_eglCreateContext        CreateContext;
        PFN_eglDestroySurface       DestroySurface;
        PFN_eglDestroyContext       DestroyContext;
        PFN_eglCreateWindowSurface  CreateWindowSurface;
        PFN_eglCreatePbufferSurface CreatePbufferSurface;
        PFN_eglMakeCurrent          MakeCurrent;
        PFN_eglSwapBuffers          SwapBuffers;
        PFN_eglSwapInterval         SwapInterval;
        PFN_eglQueryString          QueryString;
        PFN_eglGetProcAddress       GetProcAddress;

        PFNEGLGETPLATFORMDISPLAYEXTPROC GetPlatformDisplayEXT;
        PFNEGLCREATEPLATFORMWINDOWSURFACEEXTPROC CreatePlatformWindowSurfaceEXT;
    } egl;

    struct {
        void*           handle;

        PFN_OSMesaCreateContextExt      CreateContextExt;
        PFN_OSMesaCreateContextAttribs  CreateContextAttribs;
        PFN_OSMesaDestroyContext        DestroyContext;
        PFN_OSMesaMakeCurrent           MakeCurrent;
        PFN_OSMesaGetColorBuffer        GetColorBuffer;
        PFN_OSMesaGetDepthBuffer        GetDepthBuffer;
        PFN_OSMesaGetProcAddress        GetProcAddress;

    } osmesa;

    struct {
        GLXbool        available;
        void*           handle;
        char*           extensions[2];
        PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
        bool            KHR_surface;
        bool            KHR_win32_surface;
        bool            MVK_macos_surface;
        bool            EXT_metal_surface;
        bool            KHR_xlib_surface;
        bool            KHR_xcb_surface;
        bool            KHR_wayland_surface;
        bool            EXT_headless_surface;
    } vk;

    struct {
        GLXmonitorfun  monitor;
        GLXjoystickfun joystick;
    } callbacks;

    // These are defined in platform.h
    GLX_PLATFORM_LIBRARY_WINDOW_STATE
    GLX_PLATFORM_LIBRARY_CONTEXT_STATE
    GLX_PLATFORM_LIBRARY_JOYSTICK_STATE
};

// Global state shared between compilation units of GLX
//
extern _GLXlibrary _glx;


//////////////////////////////////////////////////////////////////////////
//////                       GLX platform API                      //////
//////////////////////////////////////////////////////////////////////////

void _glxPlatformInitTimer(void);
uint64_t _glxPlatformGetTimerValue(void);
uint64_t _glxPlatformGetTimerFrequency(void);

GLXbool _glxPlatformCreateTls(_GLXtls* tls);
void _glxPlatformDestroyTls(_GLXtls* tls);
void* _glxPlatformGetTls(_GLXtls* tls);
void _glxPlatformSetTls(_GLXtls* tls, void* value);

GLXbool _glxPlatformCreateMutex(_GLXmutex* mutex);
void _glxPlatformDestroyMutex(_GLXmutex* mutex);
void _glxPlatformLockMutex(_GLXmutex* mutex);
void _glxPlatformUnlockMutex(_GLXmutex* mutex);

void* _glxPlatformLoadModule(const char* path);
void _glxPlatformFreeModule(void* module);
GLXproc _glxPlatformGetModuleSymbol(void* module, const char* name);


//////////////////////////////////////////////////////////////////////////
//////                         GLX event API                       //////
//////////////////////////////////////////////////////////////////////////

void _glxInputWindowFocus(_GLXwindow* window, GLXbool focused);
void _glxInputWindowPos(_GLXwindow* window, int xpos, int ypos);
void _glxInputWindowSize(_GLXwindow* window, int width, int height);
void _glxInputFramebufferSize(_GLXwindow* window, int width, int height);
void _glxInputWindowContentScale(_GLXwindow* window,
                                  float xscale, float yscale);
void _glxInputWindowIconify(_GLXwindow* window, GLXbool iconified);
void _glxInputWindowMaximize(_GLXwindow* window, GLXbool maximized);
void _glxInputWindowDamage(_GLXwindow* window);
void _glxInputWindowCloseRequest(_GLXwindow* window);
void _glxInputWindowMonitor(_GLXwindow* window, _GLXmonitor* monitor);

void _glxInputKey(_GLXwindow* window,
                   int key, int scancode, int action, int mods);
void _glxInputChar(_GLXwindow* window,
                    uint32_t codepoint, int mods, GLXbool plain);
void _glxInputScroll(_GLXwindow* window, double xoffset, double yoffset);
void _glxInputMouseClick(_GLXwindow* window, int button, int action, int mods);
void _glxInputCursorPos(_GLXwindow* window, double xpos, double ypos);
void _glxInputCursorEnter(_GLXwindow* window, GLXbool entered);
void _glxInputDrop(_GLXwindow* window, int count, const char** names);
void _glxInputJoystick(_GLXjoystick* js, int event);
void _glxInputJoystickAxis(_GLXjoystick* js, int axis, float value);
void _glxInputJoystickButton(_GLXjoystick* js, int button, char value);
void _glxInputJoystickHat(_GLXjoystick* js, int hat, char value);

void _glxInputMonitor(_GLXmonitor* monitor, int action, int placement);
void _glxInputMonitorWindow(_GLXmonitor* monitor, _GLXwindow* window);

#if defined(__GNUC__)
void _glxInputError(int code, const char* format, ...)
    __attribute__((format(printf, 2, 3)));
#else
void _glxInputError(int code, const char* format, ...);
#endif


//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxSelectPlatform(int platformID, _GLXplatform* platform);

GLXbool _glxStringInExtensionString(const char* string, const char* extensions);
const _GLXfbconfig* _glxChooseFBConfig(const _GLXfbconfig* desired,
                                         const _GLXfbconfig* alternatives,
                                         unsigned int count);
GLXbool _glxRefreshContextAttribs(_GLXwindow* window,
                                    const _GLXctxconfig* ctxconfig);
GLXbool _glxIsValidContextConfig(const _GLXctxconfig* ctxconfig);

const GLXvidmode* _glxChooseVideoMode(_GLXmonitor* monitor,
                                        const GLXvidmode* desired);
int _glxCompareVideoModes(const GLXvidmode* first, const GLXvidmode* second);
_GLXmonitor* _glxAllocMonitor(const char* name, int widthMM, int heightMM);
void _glxFreeMonitor(_GLXmonitor* monitor);
void _glxAllocGammaArrays(GLXgammaramp* ramp, unsigned int size);
void _glxFreeGammaArrays(GLXgammaramp* ramp);
void _glxSplitBPP(int bpp, int* red, int* green, int* blue);

void _glxInitGamepadMappings(void);
_GLXjoystick* _glxAllocJoystick(const char* name,
                                  const char* guid,
                                  int axisCount,
                                  int buttonCount,
                                  int hatCount);
void _glxFreeJoystick(_GLXjoystick* js);
void _glxCenterCursorInContentArea(_GLXwindow* window);

GLXbool _glxInitEGL(void);
void _glxTerminateEGL(void);
GLXbool _glxCreateContextEGL(_GLXwindow* window,
                               const _GLXctxconfig* ctxconfig,
                               const _GLXfbconfig* fbconfig);
#if defined(_GLX_X11)
GLXbool _glxChooseVisualEGL(const _GLXwndconfig* wndconfig,
                              const _GLXctxconfig* ctxconfig,
                              const _GLXfbconfig* fbconfig,
                              Visual** visual, int* depth);
#endif /*_GLX_X11*/

GLXbool _glxInitOSMesa(void);
void _glxTerminateOSMesa(void);
GLXbool _glxCreateContextOSMesa(_GLXwindow* window,
                                  const _GLXctxconfig* ctxconfig,
                                  const _GLXfbconfig* fbconfig);

GLXbool _glxInitVulkan(int mode);
void _glxTerminateVulkan(void);
const char* _glxGetVulkanResultString(VkResult result);

size_t _glxEncodeUTF8(char* s, uint32_t codepoint);
char** _glxParseUriList(char* text, int* count);

char* _glx_strdup(const char* source);
int _glx_min(int a, int b);
int _glx_max(int a, int b);

void* _glx_calloc(size_t count, size_t size);
void* _glx_realloc(void* pointer, size_t size);
void _glx_free(void* pointer);

