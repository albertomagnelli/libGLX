//========================================================================
// GLX 3.6 Win32 - www.glx.org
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

// We don't need all the fancy stuff
#ifndef NOMINMAX
 #define NOMINMAX
#endif

#ifndef VC_EXTRALEAN
 #define VC_EXTRALEAN
#endif

#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif

// This is a workaround for the fact that glx.h needs to export APIENTRY (for
// example to allow applications to correctly declare a GL_KHR_debug callback)
// but windows.h assumes no one will define APIENTRY before it does
#undef APIENTRY

// GLX on Windows is Unicode only and does not work in MBCS mode
#ifndef UNICODE
 #define UNICODE
#endif

// GLX requires Windows 7 or later
#if WINVER < 0x0601
 #undef WINVER
 #define WINVER 0x0601
#endif
#if _WIN32_WINNT < 0x0601
 #undef _WIN32_WINNT
 #define _WIN32_WINNT 0x0601
#endif

// GLX uses DirectInput8 interfaces
#define DIRECTINPUT_VERSION 0x0800

// GLX uses OEM cursor resources
#define OEMRESOURCE

#include <wctype.h>
#include <windows.h>
#include <dwmapi.h>
#include <dinput.h>
#include <xinput.h>
#include <dbt.h>

// HACK: Define macros that some windows.h variants don't
#ifndef WM_COPYGLOBALDATA
 #define WM_COPYGLOBALDATA 0x0049
#endif
#ifndef WM_DPICHANGED
 #define WM_DPICHANGED 0x02E0
#endif
#ifndef EDS_ROTATEDMODE
 #define EDS_ROTATEDMODE 0x00000004
#endif
#ifndef _WIN32_WINNT_WINBLUE
 #define _WIN32_WINNT_WINBLUE 0x0603
#endif
#ifndef _WIN32_WINNT_WIN8
 #define _WIN32_WINNT_WIN8 0x0602
#endif
#ifndef WM_GETDPISCALEDSIZE
 #define WM_GETDPISCALEDSIZE 0x02e4
#endif
#ifndef USER_DEFAULT_SCREEN_DPI
 #define USER_DEFAULT_SCREEN_DPI 96
#endif

#ifndef DPI_ENUMS_DECLARED
typedef enum
{
    PROCESS_DPI_UNAWARE = 0,
    PROCESS_SYSTEM_DPI_AWARE = 1,
    PROCESS_PER_MONITOR_DPI_AWARE = 2
} PROCESS_DPI_AWARENESS;
typedef enum
{
    MDT_EFFECTIVE_DPI = 0,
    MDT_ANGULAR_DPI = 1,
    MDT_RAW_DPI = 2,
    MDT_DEFAULT = MDT_EFFECTIVE_DPI
} MONITOR_DPI_TYPE;
#endif /*DPI_ENUMS_DECLARED*/

#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((HANDLE) -4)
#endif /*DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2*/

// Replacement for versionhelpers.h macros, as we cannot rely on the
// application having a correct embedded manifest
//
#define IsWindows8OrGreater()                                         \
    _glxIsWindowsVersionOrGreaterWin32(HIBYTE(_WIN32_WINNT_WIN8),    \
                                        LOBYTE(_WIN32_WINNT_WIN8), 0)
#define IsWindows8Point1OrGreater()                                   \
    _glxIsWindowsVersionOrGreaterWin32(HIBYTE(_WIN32_WINNT_WINBLUE), \
                                        LOBYTE(_WIN32_WINNT_WINBLUE), 0)

// Windows 10 Anniversary Update
#define _glxIsWindows10Version1607OrGreaterWin32() \
    _glxIsWindows10BuildOrGreaterWin32(14393)
// Windows 10 Creators Update
#define _glxIsWindows10Version1703OrGreaterWin32() \
    _glxIsWindows10BuildOrGreaterWin32(15063)

// HACK: Define macros that some xinput.h variants don't
#ifndef XINPUT_CAPS_WIRELESS
 #define XINPUT_CAPS_WIRELESS 0x0002
#endif
#ifndef XINPUT_DEVSUBTYPE_WHEEL
 #define XINPUT_DEVSUBTYPE_WHEEL 0x02
#endif
#ifndef XINPUT_DEVSUBTYPE_ARCADE_STICK
 #define XINPUT_DEVSUBTYPE_ARCADE_STICK 0x03
#endif
#ifndef XINPUT_DEVSUBTYPE_FLIGHT_STICK
 #define XINPUT_DEVSUBTYPE_FLIGHT_STICK 0x04
#endif
#ifndef XINPUT_DEVSUBTYPE_DANCE_PAD
 #define XINPUT_DEVSUBTYPE_DANCE_PAD 0x05
#endif
#ifndef XINPUT_DEVSUBTYPE_GUITAR
 #define XINPUT_DEVSUBTYPE_GUITAR 0x06
#endif
#ifndef XINPUT_DEVSUBTYPE_DRUM_KIT
 #define XINPUT_DEVSUBTYPE_DRUM_KIT 0x08
#endif
#ifndef XINPUT_DEVSUBTYPE_ARCADE_PAD
 #define XINPUT_DEVSUBTYPE_ARCADE_PAD 0x13
#endif
#ifndef XUSER_MAX_COUNT
 #define XUSER_MAX_COUNT 4
#endif

// HACK: Define macros that some dinput.h variants don't
#ifndef DIDFT_OPTIONAL
 #define DIDFT_OPTIONAL 0x80000000
#endif

#define WGL_NUMBER_PIXEL_FORMATS_ARB 0x2000
#define WGL_SUPPORT_OPENGL_ARB 0x2010
#define WGL_DRAW_TO_WINDOW_ARB 0x2001
#define WGL_PIXEL_TYPE_ARB 0x2013
#define WGL_TYPE_RGBA_ARB 0x202b
#define WGL_ACCELERATION_ARB 0x2003
#define WGL_NO_ACCELERATION_ARB 0x2025
#define WGL_RED_BITS_ARB 0x2015
#define WGL_RED_SHIFT_ARB 0x2016
#define WGL_GREEN_BITS_ARB 0x2017
#define WGL_GREEN_SHIFT_ARB 0x2018
#define WGL_BLUE_BITS_ARB 0x2019
#define WGL_BLUE_SHIFT_ARB 0x201a
#define WGL_ALPHA_BITS_ARB 0x201b
#define WGL_ALPHA_SHIFT_ARB 0x201c
#define WGL_ACCUM_BITS_ARB 0x201d
#define WGL_ACCUM_RED_BITS_ARB 0x201e
#define WGL_ACCUM_GREEN_BITS_ARB 0x201f
#define WGL_ACCUM_BLUE_BITS_ARB 0x2020
#define WGL_ACCUM_ALPHA_BITS_ARB 0x2021
#define WGL_DEPTH_BITS_ARB 0x2022
#define WGL_STENCIL_BITS_ARB 0x2023
#define WGL_AUX_BUFFERS_ARB 0x2024
#define WGL_STEREO_ARB 0x2012
#define WGL_DOUBLE_BUFFER_ARB 0x2011
#define WGL_SAMPLES_ARB 0x2042
#define WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB 0x20a9
#define WGL_CONTEXT_DEBUG_BIT_ARB 0x00000001
#define WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB 0x00000002
#define WGL_CONTEXT_PROFILE_MASK_ARB 0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x00000001
#define WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB 0x00000002
#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_FLAGS_ARB 0x2094
#define WGL_CONTEXT_ES2_PROFILE_BIT_EXT 0x00000004
#define WGL_CONTEXT_ROBUST_ACCESS_BIT_ARB 0x00000004
#define WGL_LOSE_CONTEXT_ON_RESET_ARB 0x8252
#define WGL_CONTEXT_RESET_NOTIFICATION_STRATEGY_ARB 0x8256
#define WGL_NO_RESET_NOTIFICATION_ARB 0x8261
#define WGL_CONTEXT_RELEASE_BEHAVIOR_ARB 0x2097
#define WGL_CONTEXT_RELEASE_BEHAVIOR_NONE_ARB 0
#define WGL_CONTEXT_RELEASE_BEHAVIOR_FLUSH_ARB 0x2098
#define WGL_CONTEXT_OPENGL_NO_ERROR_ARB 0x31b3
#define WGL_COLORSPACE_EXT 0x309d
#define WGL_COLORSPACE_SRGB_EXT 0x3089

#define ERROR_INVALID_VERSION_ARB 0x2095
#define ERROR_INVALID_PROFILE_ARB 0x2096
#define ERROR_INCOMPATIBLE_DEVICE_CONTEXTS_ARB 0x2054

// xinput.dll function pointer typedefs
typedef DWORD (WINAPI * PFN_XInputGetCapabilities)(DWORD,DWORD,XINPUT_CAPABILITIES*);
typedef DWORD (WINAPI * PFN_XInputGetState)(DWORD,XINPUT_STATE*);
typedef DWORD (WINAPI * PFN_XInputSetState)(DWORD,XINPUT_VIBRATION*);
#define XInputGetCapabilities _glx.win32.xinput.GetCapabilities
#define XInputGetState _glx.win32.xinput.GetState
#define XInputSetState _glx.win32.xinput.SetState

// dinput8.dll function pointer typedefs
typedef HRESULT (WINAPI * PFN_DirectInput8Create)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN);
#define DirectInput8Create _glx.win32.dinput8.Create

// user32.dll function pointer typedefs
typedef BOOL (WINAPI * PFN_EnableNonClientDpiScaling)(HWND);
typedef BOOL (WINAPI * PFN_SetProcessDpiAwarenessContext)(HANDLE);
typedef UINT (WINAPI * PFN_GetDpiForWindow)(HWND);
typedef BOOL (WINAPI * PFN_AdjustWindowRectExForDpi)(LPRECT,DWORD,BOOL,DWORD,UINT);
typedef int (WINAPI * PFN_GetSystemMetricsForDpi)(int,UINT);
#define EnableNonClientDpiScaling _glx.win32.user32.EnableNonClientDpiScaling_
#define SetProcessDpiAwarenessContext _glx.win32.user32.SetProcessDpiAwarenessContext_
#define GetDpiForWindow _glx.win32.user32.GetDpiForWindow_
#define AdjustWindowRectExForDpi _glx.win32.user32.AdjustWindowRectExForDpi_
#define GetSystemMetricsForDpi _glx.win32.user32.GetSystemMetricsForDpi_

// dwmapi.dll function pointer typedefs
typedef HRESULT (WINAPI * PFN_DwmIsCompositionEnabled)(BOOL*);
typedef HRESULT (WINAPI * PFN_DwmFlush)(VOID);
typedef HRESULT(WINAPI * PFN_DwmEnableBlurBehindWindow)(HWND,const DWM_BLURBEHIND*);
typedef HRESULT (WINAPI * PFN_DwmGetColorizationColor)(DWORD*,BOOL*);
#define DwmIsCompositionEnabled _glx.win32.dwmapi.IsCompositionEnabled
#define DwmFlush _glx.win32.dwmapi.Flush
#define DwmEnableBlurBehindWindow _glx.win32.dwmapi.EnableBlurBehindWindow
#define DwmGetColorizationColor _glx.win32.dwmapi.GetColorizationColor

// shcore.dll function pointer typedefs
typedef HRESULT (WINAPI * PFN_SetProcessDpiAwareness)(PROCESS_DPI_AWARENESS);
typedef HRESULT (WINAPI * PFN_GetDpiForMonitor)(HMONITOR,MONITOR_DPI_TYPE,UINT*,UINT*);
#define SetProcessDpiAwareness _glx.win32.shcore.SetProcessDpiAwareness_
#define GetDpiForMonitor _glx.win32.shcore.GetDpiForMonitor_

// ntdll.dll function pointer typedefs
typedef LONG (WINAPI * PFN_RtlVerifyVersionInfo)(OSVERSIONINFOEXW*,ULONG,ULONGLONG);
#define RtlVerifyVersionInfo _glx.win32.ntdll.RtlVerifyVersionInfo_

// WGL extension pointer typedefs
typedef BOOL (WINAPI * PFNWGLSWAPINTERVALEXTPROC)(int);
typedef BOOL (WINAPI * PFNWGLGETPIXELFORMATATTRIBIVARBPROC)(HDC,int,int,UINT,const int*,int*);
typedef const char* (WINAPI * PFNWGLGETEXTENSIONSSTRINGEXTPROC)(void);
typedef const char* (WINAPI * PFNWGLGETEXTENSIONSSTRINGARBPROC)(HDC);
typedef HGLRC (WINAPI * PFNWGLCREATECONTEXTATTRIBSARBPROC)(HDC,HGLRC,const int*);
#define wglSwapIntervalEXT _glx.wgl.SwapIntervalEXT
#define wglGetPixelFormatAttribivARB _glx.wgl.GetPixelFormatAttribivARB
#define wglGetExtensionsStringEXT _glx.wgl.GetExtensionsStringEXT
#define wglGetExtensionsStringARB _glx.wgl.GetExtensionsStringARB
#define wglCreateContextAttribsARB _glx.wgl.CreateContextAttribsARB

// opengl32.dll function pointer typedefs
typedef HGLRC (WINAPI * PFN_wglCreateContext)(HDC);
typedef BOOL (WINAPI * PFN_wglDeleteContext)(HGLRC);
typedef PROC (WINAPI * PFN_wglGetProcAddress)(LPCSTR);
typedef HDC (WINAPI * PFN_wglGetCurrentDC)(void);
typedef HGLRC (WINAPI * PFN_wglGetCurrentContext)(void);
typedef BOOL (WINAPI * PFN_wglMakeCurrent)(HDC,HGLRC);
typedef BOOL (WINAPI * PFN_wglShareLists)(HGLRC,HGLRC);
#define wglCreateContext _glx.wgl.CreateContext
#define wglDeleteContext _glx.wgl.DeleteContext
#define wglGetProcAddress _glx.wgl.GetProcAddress
#define wglGetCurrentDC _glx.wgl.GetCurrentDC
#define wglGetCurrentContext _glx.wgl.GetCurrentContext
#define wglMakeCurrent _glx.wgl.MakeCurrent
#define wglShareLists _glx.wgl.ShareLists

typedef VkFlags VkWin32SurfaceCreateFlagsKHR;

typedef struct VkWin32SurfaceCreateInfoKHR
{
    VkStructureType                 sType;
    const void*                     pNext;
    VkWin32SurfaceCreateFlagsKHR    flags;
    HINSTANCE                       hinstance;
    HWND                            hwnd;
} VkWin32SurfaceCreateInfoKHR;

typedef VkResult (APIENTRY *PFN_vkCreateWin32SurfaceKHR)(VkInstance,const VkWin32SurfaceCreateInfoKHR*,const VkAllocationCallbacks*,VkSurfaceKHR*);
typedef VkBool32 (APIENTRY *PFN_vkGetPhysicalDeviceWin32PresentationSupportKHR)(VkPhysicalDevice,uint32_t);

#define GLX_WIN32_WINDOW_STATE         _GLXwindowWin32  win32;
#define GLX_WIN32_LIBRARY_WINDOW_STATE _GLXlibraryWin32 win32;
#define GLX_WIN32_MONITOR_STATE        _GLXmonitorWin32 win32;
#define GLX_WIN32_CURSOR_STATE         _GLXcursorWin32  win32;

#define GLX_WGL_CONTEXT_STATE          _GLXcontextWGL wgl;
#define GLX_WGL_LIBRARY_CONTEXT_STATE  _GLXlibraryWGL wgl;


// WGL-specific per-context data
//
typedef struct _GLXcontextWGL
{
    HDC       dc;
    HGLRC     handle;
    int       interval;
} _GLXcontextWGL;

// WGL-specific global data
//
typedef struct _GLXlibraryWGL
{
    HINSTANCE                           instance;
    PFN_wglCreateContext                CreateContext;
    PFN_wglDeleteContext                DeleteContext;
    PFN_wglGetProcAddress               GetProcAddress;
    PFN_wglGetCurrentDC                 GetCurrentDC;
    PFN_wglGetCurrentContext            GetCurrentContext;
    PFN_wglMakeCurrent                  MakeCurrent;
    PFN_wglShareLists                   ShareLists;

    PFNWGLSWAPINTERVALEXTPROC           SwapIntervalEXT;
    PFNWGLGETPIXELFORMATATTRIBIVARBPROC GetPixelFormatAttribivARB;
    PFNWGLGETEXTENSIONSSTRINGEXTPROC    GetExtensionsStringEXT;
    PFNWGLGETEXTENSIONSSTRINGARBPROC    GetExtensionsStringARB;
    PFNWGLCREATECONTEXTATTRIBSARBPROC   CreateContextAttribsARB;
    bool                                EXT_swap_control;
    bool                                EXT_colorspace;
    bool                                ARB_multisample;
    bool                                ARB_framebuffer_sRGB;
    bool                                EXT_framebuffer_sRGB;
    bool                                ARB_pixel_format;
    bool                                ARB_create_context;
    bool                                ARB_create_context_profile;
    bool                                EXT_create_context_es2_profile;
    bool                                ARB_create_context_robustness;
    bool                                ARB_create_context_no_error;
    bool                                ARB_context_flush_control;
} _GLXlibraryWGL;

// Win32-specific per-window data
//
typedef struct _GLXwindowWin32
{
    HWND                handle;
    HICON               bigIcon;
    HICON               smallIcon;

    GLXbool            cursorTracked;
    GLXbool            frameAction;
    GLXbool            iconified;
    GLXbool            maximized;
    // Whether to enable framebuffer transparency on DWM
    GLXbool            transparent;
    GLXbool            scaleToMonitor;
    GLXbool            keymenu;
    GLXbool            showDefault;

    // Cached size used to filter out duplicate events
    int                 width, height;

    // The last received cursor position, regardless of source
    int                 lastCursorPosX, lastCursorPosY;
    // The last received high surrogate when decoding pairs of UTF-16 messages
    WCHAR               highSurrogate;
} _GLXwindowWin32;

// Win32-specific global data
//
typedef struct _GLXlibraryWin32
{
    HINSTANCE           instance;
    HWND                helperWindowHandle;
    ATOM                helperWindowClass;
    ATOM                mainWindowClass;
    HDEVNOTIFY          deviceNotificationHandle;
    int                 acquiredMonitorCount;
    char*               clipboardString;
    short int           keycodes[512];
    short int           scancodes[GLX_KEY_LAST + 1];
    char                keynames[GLX_KEY_LAST + 1][5];
    // Where to place the cursor when re-enabled
    double              restoreCursorPosX, restoreCursorPosY;
    // The window whose disabled cursor mode is active
    _GLXwindow*        disabledCursorWindow;
    // The window the cursor is captured in
    _GLXwindow*        capturedCursorWindow;
    RAWINPUT*           rawInput;
    int                 rawInputSize;
    UINT                mouseTrailSize;
    // The cursor handle to use to hide the cursor (NULL or a transparent cursor)
    HCURSOR             blankCursor;

    struct {
        HINSTANCE                       instance;
        PFN_DirectInput8Create          Create;
        IDirectInput8W*                 api;
    } dinput8;

    struct {
        HINSTANCE                       instance;
        PFN_XInputGetCapabilities       GetCapabilities;
        PFN_XInputGetState              GetState;
        PFN_XInputSetState              SetState;
    } xinput;

    struct {
        HINSTANCE                       instance;
        PFN_EnableNonClientDpiScaling   EnableNonClientDpiScaling_;
        PFN_SetProcessDpiAwarenessContext SetProcessDpiAwarenessContext_;
        PFN_GetDpiForWindow             GetDpiForWindow_;
        PFN_AdjustWindowRectExForDpi    AdjustWindowRectExForDpi_;
        PFN_GetSystemMetricsForDpi      GetSystemMetricsForDpi_;
    } user32;

    struct {
        HINSTANCE                       instance;
        PFN_DwmIsCompositionEnabled     IsCompositionEnabled;
        PFN_DwmFlush                    Flush;
        PFN_DwmEnableBlurBehindWindow   EnableBlurBehindWindow;
        PFN_DwmGetColorizationColor     GetColorizationColor;
    } dwmapi;

    struct {
        HINSTANCE                       instance;
        PFN_SetProcessDpiAwareness      SetProcessDpiAwareness_;
        PFN_GetDpiForMonitor            GetDpiForMonitor_;
    } shcore;

    struct {
        HINSTANCE                       instance;
        PFN_RtlVerifyVersionInfo        RtlVerifyVersionInfo_;
    } ntdll;
} _GLXlibraryWin32;

// Win32-specific per-monitor data
//
typedef struct _GLXmonitorWin32
{
    HMONITOR            handle;
    // This size matches the static size of DISPLAY_DEVICE.DeviceName
    WCHAR               adapterName[32];
    WCHAR               displayName[32];
    char                publicAdapterName[32];
    char                publicDisplayName[32];
    GLXbool            modesPruned;
    GLXbool            modeChanged;
} _GLXmonitorWin32;

// Win32-specific per-cursor data
//
typedef struct _GLXcursorWin32
{
    HCURSOR             handle;
} _GLXcursorWin32;


GLXbool _glxConnectWin32(int platformID, _GLXplatform* platform);
int _glxInitWin32(void);
void _glxTerminateWin32(void);

WCHAR* _glxCreateWideStringFromUTF8Win32(const char* source);
char* _glxCreateUTF8FromWideStringWin32(const WCHAR* source);
BOOL _glxIsWindowsVersionOrGreaterWin32(WORD major, WORD minor, WORD sp);
BOOL _glxIsWindows10BuildOrGreaterWin32(WORD build);
void _glxInputErrorWin32(int error, const char* description);
void _glxUpdateKeyNamesWin32(void);

void _glxPollMonitorsWin32(void);
void _glxSetVideoModeWin32(_GLXmonitor* monitor, const GLXvidmode* desired);
void _glxRestoreVideoModeWin32(_GLXmonitor* monitor);
void _glxGetHMONITORContentScaleWin32(HMONITOR handle, float* xscale, float* yscale);

GLXbool _glxCreateWindowWin32(_GLXwindow* window, const _GLXwndconfig* wndconfig, const _GLXctxconfig* ctxconfig, const _GLXfbconfig* fbconfig);
void _glxDestroyWindowWin32(_GLXwindow* window);
void _glxSetWindowTitleWin32(_GLXwindow* window, const char* title);
void _glxSetWindowIconWin32(_GLXwindow* window, int count, const GLXimage* images);
void _glxGetWindowPosWin32(_GLXwindow* window, int* xpos, int* ypos);
void _glxSetWindowPosWin32(_GLXwindow* window, int xpos, int ypos);
void _glxGetWindowSizeWin32(_GLXwindow* window, int* width, int* height);
void _glxSetWindowSizeWin32(_GLXwindow* window, int width, int height);
void _glxSetWindowSizeLimitsWin32(_GLXwindow* window, int minwidth, int minheight, int maxwidth, int maxheight);
void _glxSetWindowAspectRatioWin32(_GLXwindow* window, int numer, int denom);
void _glxGetFramebufferSizeWin32(_GLXwindow* window, int* width, int* height);
void _glxGetWindowFrameSizeWin32(_GLXwindow* window, int* left, int* top, int* right, int* bottom);
void _glxGetWindowContentScaleWin32(_GLXwindow* window, float* xscale, float* yscale);
void _glxIconifyWindowWin32(_GLXwindow* window);
void _glxRestoreWindowWin32(_GLXwindow* window);
void _glxMaximizeWindowWin32(_GLXwindow* window);
void _glxShowWindowWin32(_GLXwindow* window);
void _glxHideWindowWin32(_GLXwindow* window);
void _glxRequestWindowAttentionWin32(_GLXwindow* window);
void _glxFocusWindowWin32(_GLXwindow* window);
void _glxSetWindowMonitorWin32(_GLXwindow* window, _GLXmonitor* monitor, int xpos, int ypos, int width, int height, int refreshRate);
GLXbool _glxWindowFocusedWin32(_GLXwindow* window);
GLXbool _glxWindowIconifiedWin32(_GLXwindow* window);
GLXbool _glxWindowVisibleWin32(_GLXwindow* window);
GLXbool _glxWindowMaximizedWin32(_GLXwindow* window);
GLXbool _glxWindowHoveredWin32(_GLXwindow* window);
GLXbool _glxFramebufferTransparentWin32(_GLXwindow* window);
void _glxSetWindowResizableWin32(_GLXwindow* window, GLXbool enabled);
void _glxSetWindowDecoratedWin32(_GLXwindow* window, GLXbool enabled);
void _glxSetWindowFloatingWin32(_GLXwindow* window, GLXbool enabled);
void _glxSetWindowMousePassthroughWin32(_GLXwindow* window, GLXbool enabled);
float _glxGetWindowOpacityWin32(_GLXwindow* window);
void _glxSetWindowOpacityWin32(_GLXwindow* window, float opacity);

void _glxSetRawMouseMotionWin32(_GLXwindow *window, GLXbool enabled);
GLXbool _glxRawMouseMotionSupportedWin32(void);

void _glxPollEventsWin32(void);
void _glxWaitEventsWin32(void);
void _glxWaitEventsTimeoutWin32(double timeout);
void _glxPostEmptyEventWin32(void);

void _glxGetCursorPosWin32(_GLXwindow* window, double* xpos, double* ypos);
void _glxSetCursorPosWin32(_GLXwindow* window, double xpos, double ypos);
void _glxSetCursorModeWin32(_GLXwindow* window, int mode);
const char* _glxGetScancodeNameWin32(int scancode);
int _glxGetKeyScancodeWin32(int key);
GLXbool _glxCreateCursorWin32(_GLXcursor* cursor, const GLXimage* image, int xhot, int yhot);
GLXbool _glxCreateStandardCursorWin32(_GLXcursor* cursor, int shape);
void _glxDestroyCursorWin32(_GLXcursor* cursor);
void _glxSetCursorWin32(_GLXwindow* window, _GLXcursor* cursor);
void _glxSetClipboardStringWin32(const char* string);
const char* _glxGetClipboardStringWin32(void);

EGLenum _glxGetEGLPlatformWin32(EGLint** attribs);
EGLNativeDisplayType _glxGetEGLNativeDisplayWin32(void);
EGLNativeWindowType _glxGetEGLNativeWindowWin32(_GLXwindow* window);

void _glxGetRequiredInstanceExtensionsWin32(char** extensions);
GLXbool _glxGetPhysicalDevicePresentationSupportWin32(VkInstance instance, VkPhysicalDevice device, uint32_t queuefamily);
VkResult _glxCreateWindowSurfaceWin32(VkInstance instance, _GLXwindow* window, const VkAllocationCallbacks* allocator, VkSurfaceKHR* surface);

void _glxFreeMonitorWin32(_GLXmonitor* monitor);
void _glxGetMonitorPosWin32(_GLXmonitor* monitor, int* xpos, int* ypos);
void _glxGetMonitorContentScaleWin32(_GLXmonitor* monitor, float* xscale, float* yscale);
void _glxGetMonitorWorkareaWin32(_GLXmonitor* monitor, int* xpos, int* ypos, int* width, int* height);
GLXvidmode* _glxGetVideoModesWin32(_GLXmonitor* monitor, int* count);
GLXbool _glxGetVideoModeWin32(_GLXmonitor* monitor, GLXvidmode* mode);
GLXbool _glxGetGammaRampWin32(_GLXmonitor* monitor, GLXgammaramp* ramp);
void _glxSetGammaRampWin32(_GLXmonitor* monitor, const GLXgammaramp* ramp);

GLXbool _glxInitJoysticksWin32(void);
void _glxTerminateJoysticksWin32(void);
GLXbool _glxPollJoystickWin32(_GLXjoystick* js, int mode);
const char* _glxGetMappingNameWin32(void);
void _glxUpdateGamepadGUIDWin32(char* guid);

GLXbool _glxInitWGL(void);
void _glxTerminateWGL(void);
GLXbool _glxCreateContextWGL(_GLXwindow* window,
                               const _GLXctxconfig* ctxconfig,
                               const _GLXfbconfig* fbconfig);

