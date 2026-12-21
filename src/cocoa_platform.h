//========================================================================
// GLX 3.6 Cocoa - www.glx.org
//------------------------------------------------------------------------
// Copyright (c) 2009-2019 Camilla Löwy <elmindreda@glx.org>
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

#include <stdint.h>

#include <Carbon/Carbon.h>
#include <IOKit/hid/IOHIDLib.h>

// NOTE: All of NSGL was deprecated in the 10.14 SDK
//       This disables the pointless warnings for every symbol we use
#ifndef GL_SILENCE_DEPRECATION
#define GL_SILENCE_DEPRECATION
#endif

#if defined(__OBJC__)
#import <Cocoa/Cocoa.h>
#else
typedef void* id;
#endif

// NOTE: Many Cocoa enum values have been renamed and we need to build across
//       SDK versions where one is unavailable or deprecated.
//       We use the newer names in code and replace them with the older names if
//       the base SDK does not provide the newer names.

#if MAC_OS_X_VERSION_MAX_ALLOWED < 101400
 #define NSOpenGLContextParameterSwapInterval NSOpenGLCPSwapInterval
 #define NSOpenGLContextParameterSurfaceOpacity NSOpenGLCPSurfaceOpacity
#endif

#if MAC_OS_X_VERSION_MAX_ALLOWED < 101200
 #define NSBitmapFormatAlphaNonpremultiplied NSAlphaNonpremultipliedBitmapFormat
 #define NSEventMaskAny NSAnyEventMask
 #define NSEventMaskKeyUp NSKeyUpMask
 #define NSEventModifierFlagCapsLock NSAlphaShiftKeyMask
 #define NSEventModifierFlagCommand NSCommandKeyMask
 #define NSEventModifierFlagControl NSControlKeyMask
 #define NSEventModifierFlagDeviceIndependentFlagsMask NSDeviceIndependentModifierFlagsMask
 #define NSEventModifierFlagOption NSAlternateKeyMask
 #define NSEventModifierFlagShift NSShiftKeyMask
 #define NSEventTypeApplicationDefined NSApplicationDefined
 #define NSWindowStyleMaskBorderless NSBorderlessWindowMask
 #define NSWindowStyleMaskClosable NSClosableWindowMask
 #define NSWindowStyleMaskMiniaturizable NSMiniaturizableWindowMask
 #define NSWindowStyleMaskResizable NSResizableWindowMask
 #define NSWindowStyleMaskTitled NSTitledWindowMask
#endif

// NOTE: Many Cocoa dynamically linked constants have been renamed and we need
//       to build across SDK versions where one is unavailable or deprecated.
//       We use the newer names in code and replace them with the older names if
//       the deployment target is older than the newer names.

#if MAC_OS_X_VERSION_MIN_REQUIRED < 101300
 #define NSPasteboardTypeURL NSURLPboardType
#endif

typedef VkFlags VkMacOSSurfaceCreateFlagsMVK;
typedef VkFlags VkMetalSurfaceCreateFlagsEXT;

typedef struct VkMacOSSurfaceCreateInfoMVK
{
    VkStructureType                 sType;
    const void*                     pNext;
    VkMacOSSurfaceCreateFlagsMVK    flags;
    const void*                     pView;
} VkMacOSSurfaceCreateInfoMVK;

typedef struct VkMetalSurfaceCreateInfoEXT
{
    VkStructureType                 sType;
    const void*                     pNext;
    VkMetalSurfaceCreateFlagsEXT    flags;
    const void*                     pLayer;
} VkMetalSurfaceCreateInfoEXT;

typedef VkResult (APIENTRY *PFN_vkCreateMacOSSurfaceMVK)(VkInstance,const VkMacOSSurfaceCreateInfoMVK*,const VkAllocationCallbacks*,VkSurfaceKHR*);
typedef VkResult (APIENTRY *PFN_vkCreateMetalSurfaceEXT)(VkInstance,const VkMetalSurfaceCreateInfoEXT*,const VkAllocationCallbacks*,VkSurfaceKHR*);

#define GLX_COCOA_WINDOW_STATE         _GLXwindowNS  ns;
#define GLX_COCOA_LIBRARY_WINDOW_STATE _GLXlibraryNS ns;
#define GLX_COCOA_MONITOR_STATE        _GLXmonitorNS ns;
#define GLX_COCOA_CURSOR_STATE         _GLXcursorNS  ns;

#define GLX_NSGL_CONTEXT_STATE         _GLXcontextNSGL nsgl;
#define GLX_NSGL_LIBRARY_CONTEXT_STATE _GLXlibraryNSGL nsgl;

// HIToolbox.framework pointer typedefs
#define kTISPropertyUnicodeKeyLayoutData _glx.ns.tis.kPropertyUnicodeKeyLayoutData
typedef TISInputSourceRef (*PFN_TISCopyCurrentKeyboardLayoutInputSource)(void);
#define TISCopyCurrentKeyboardLayoutInputSource _glx.ns.tis.CopyCurrentKeyboardLayoutInputSource
typedef void* (*PFN_TISGetInputSourceProperty)(TISInputSourceRef,CFStringRef);
#define TISGetInputSourceProperty _glx.ns.tis.GetInputSourceProperty
typedef UInt8 (*PFN_LMGetKbdType)(void);
#define LMGetKbdType _glx.ns.tis.GetKbdType


// NSGL-specific per-context data
//
typedef struct _GLXcontextNSGL
{
    id                pixelFormat;
    id                object;
} _GLXcontextNSGL;

// NSGL-specific global data
//
typedef struct _GLXlibraryNSGL
{
    // dlopen handle for OpenGL.framework (for glxGetProcAddress)
    CFBundleRef     framework;
} _GLXlibraryNSGL;

// Cocoa-specific per-window data
//
typedef struct _GLXwindowNS
{
    id              object;
    id              delegate;
    id              view;
    id              layer;

    GLXbool        maximized;
    GLXbool        occluded;
    GLXbool        scaleFramebuffer;

    // Cached window properties to filter out duplicate events
    int             width, height;
    int             fbWidth, fbHeight;
    float           xscale, yscale;

    // The total sum of the distances the cursor has been warped
    // since the last cursor motion event was processed
    // This is kept to counteract Cocoa doing the same internally
    double          cursorWarpDeltaX, cursorWarpDeltaY;
} _GLXwindowNS;

// Cocoa-specific global data
//
typedef struct _GLXlibraryNS
{
    CGEventSourceRef    eventSource;
    id                  delegate;
    GLXbool            cursorHidden;
    TISInputSourceRef   inputSource;
    IOHIDManagerRef     hidManager;
    id                  unicodeData;
    id                  helper;
    id                  keyUpMonitor;
    id                  nibObjects;

    char                keynames[GLX_KEY_LAST + 1][17];
    short int           keycodes[256];
    short int           scancodes[GLX_KEY_LAST + 1];
    char*               clipboardString;
    CGPoint             cascadePoint;
    // Where to place the cursor when re-enabled
    double              restoreCursorPosX, restoreCursorPosY;
    // The window whose disabled cursor mode is active
    _GLXwindow*        disabledCursorWindow;

    struct {
        CFBundleRef     bundle;
        PFN_TISCopyCurrentKeyboardLayoutInputSource CopyCurrentKeyboardLayoutInputSource;
        PFN_TISGetInputSourceProperty GetInputSourceProperty;
        PFN_LMGetKbdType GetKbdType;
        CFStringRef     kPropertyUnicodeKeyLayoutData;
    } tis;
} _GLXlibraryNS;

// Cocoa-specific per-monitor data
//
typedef struct _GLXmonitorNS
{
    CGDirectDisplayID   displayID;
    CGDisplayModeRef    previousMode;
    uint32_t            unitNumber;
    id                  screen;
    double              fallbackRefreshRate;
} _GLXmonitorNS;

// Cocoa-specific per-cursor data
//
typedef struct _GLXcursorNS
{
    id              object;
} _GLXcursorNS;


GLXbool _glxConnectCocoa(int platformID, _GLXplatform* platform);
int _glxInitCocoa(void);
void _glxTerminateCocoa(void);

GLXbool _glxCreateWindowCocoa(_GLXwindow* window, const _GLXwndconfig* wndconfig, const _GLXctxconfig* ctxconfig, const _GLXfbconfig* fbconfig);
void _glxDestroyWindowCocoa(_GLXwindow* window);
void _glxSetWindowTitleCocoa(_GLXwindow* window, const char* title);
void _glxSetWindowIconCocoa(_GLXwindow* window, int count, const GLXimage* images);
void _glxGetWindowPosCocoa(_GLXwindow* window, int* xpos, int* ypos);
void _glxSetWindowPosCocoa(_GLXwindow* window, int xpos, int ypos);
void _glxGetWindowSizeCocoa(_GLXwindow* window, int* width, int* height);
void _glxSetWindowSizeCocoa(_GLXwindow* window, int width, int height);
void _glxSetWindowSizeLimitsCocoa(_GLXwindow* window, int minwidth, int minheight, int maxwidth, int maxheight);
void _glxSetWindowAspectRatioCocoa(_GLXwindow* window, int numer, int denom);
void _glxGetFramebufferSizeCocoa(_GLXwindow* window, int* width, int* height);
void _glxGetWindowFrameSizeCocoa(_GLXwindow* window, int* left, int* top, int* right, int* bottom);
void _glxGetWindowContentScaleCocoa(_GLXwindow* window, float* xscale, float* yscale);
void _glxIconifyWindowCocoa(_GLXwindow* window);
void _glxRestoreWindowCocoa(_GLXwindow* window);
void _glxMaximizeWindowCocoa(_GLXwindow* window);
void _glxShowWindowCocoa(_GLXwindow* window);
void _glxHideWindowCocoa(_GLXwindow* window);
void _glxRequestWindowAttentionCocoa(_GLXwindow* window);
void _glxFocusWindowCocoa(_GLXwindow* window);
void _glxSetWindowMonitorCocoa(_GLXwindow* window, _GLXmonitor* monitor, int xpos, int ypos, int width, int height, int refreshRate);
GLXbool _glxWindowFocusedCocoa(_GLXwindow* window);
GLXbool _glxWindowIconifiedCocoa(_GLXwindow* window);
GLXbool _glxWindowVisibleCocoa(_GLXwindow* window);
GLXbool _glxWindowMaximizedCocoa(_GLXwindow* window);
GLXbool _glxWindowHoveredCocoa(_GLXwindow* window);
GLXbool _glxFramebufferTransparentCocoa(_GLXwindow* window);
void _glxSetWindowResizableCocoa(_GLXwindow* window, GLXbool enabled);
void _glxSetWindowDecoratedCocoa(_GLXwindow* window, GLXbool enabled);
void _glxSetWindowFloatingCocoa(_GLXwindow* window, GLXbool enabled);
float _glxGetWindowOpacityCocoa(_GLXwindow* window);
void _glxSetWindowOpacityCocoa(_GLXwindow* window, float opacity);
void _glxSetWindowMousePassthroughCocoa(_GLXwindow* window, GLXbool enabled);

void _glxSetRawMouseMotionCocoa(_GLXwindow *window, GLXbool enabled);
GLXbool _glxRawMouseMotionSupportedCocoa(void);

void _glxPollEventsCocoa(void);
void _glxWaitEventsCocoa(void);
void _glxWaitEventsTimeoutCocoa(double timeout);
void _glxPostEmptyEventCocoa(void);

void _glxGetCursorPosCocoa(_GLXwindow* window, double* xpos, double* ypos);
void _glxSetCursorPosCocoa(_GLXwindow* window, double xpos, double ypos);
void _glxSetCursorModeCocoa(_GLXwindow* window, int mode);
const char* _glxGetScancodeNameCocoa(int scancode);
int _glxGetKeyScancodeCocoa(int key);
GLXbool _glxCreateCursorCocoa(_GLXcursor* cursor, const GLXimage* image, int xhot, int yhot);
GLXbool _glxCreateStandardCursorCocoa(_GLXcursor* cursor, int shape);
void _glxDestroyCursorCocoa(_GLXcursor* cursor);
void _glxSetCursorCocoa(_GLXwindow* window, _GLXcursor* cursor);
void _glxSetClipboardStringCocoa(const char* string);
const char* _glxGetClipboardStringCocoa(void);

EGLenum _glxGetEGLPlatformCocoa(EGLint** attribs);
EGLNativeDisplayType _glxGetEGLNativeDisplayCocoa(void);
EGLNativeWindowType _glxGetEGLNativeWindowCocoa(_GLXwindow* window);

void _glxGetRequiredInstanceExtensionsCocoa(char** extensions);
GLXbool _glxGetPhysicalDevicePresentationSupportCocoa(VkInstance instance, VkPhysicalDevice device, uint32_t queuefamily);
VkResult _glxCreateWindowSurfaceCocoa(VkInstance instance, _GLXwindow* window, const VkAllocationCallbacks* allocator, VkSurfaceKHR* surface);

void _glxFreeMonitorCocoa(_GLXmonitor* monitor);
void _glxGetMonitorPosCocoa(_GLXmonitor* monitor, int* xpos, int* ypos);
void _glxGetMonitorContentScaleCocoa(_GLXmonitor* monitor, float* xscale, float* yscale);
void _glxGetMonitorWorkareaCocoa(_GLXmonitor* monitor, int* xpos, int* ypos, int* width, int* height);
GLXvidmode* _glxGetVideoModesCocoa(_GLXmonitor* monitor, int* count);
GLXbool _glxGetVideoModeCocoa(_GLXmonitor* monitor, GLXvidmode* mode);
GLXbool _glxGetGammaRampCocoa(_GLXmonitor* monitor, GLXgammaramp* ramp);
void _glxSetGammaRampCocoa(_GLXmonitor* monitor, const GLXgammaramp* ramp);

void _glxPollMonitorsCocoa(void);
void _glxSetVideoModeCocoa(_GLXmonitor* monitor, const GLXvidmode* desired);
void _glxRestoreVideoModeCocoa(_GLXmonitor* monitor);

float _glxTransformYCocoa(float y);

GLXbool _glxInitNSGL(void);
void _glxTerminateNSGL(void);
GLXbool _glxCreateContextNSGL(_GLXwindow* window,
                                const _GLXctxconfig* ctxconfig,
                                const _GLXfbconfig* fbconfig);
void _glxDestroyContextNSGL(_GLXwindow* window);

