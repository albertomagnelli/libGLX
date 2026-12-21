//========================================================================
// GLX 3.6 - www.glx.org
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

#define GLX_NULL_WINDOW_STATE          _GLXwindowNull null;
#define GLX_NULL_LIBRARY_WINDOW_STATE  _GLXlibraryNull null;
#define GLX_NULL_MONITOR_STATE         _GLXmonitorNull null;

#define GLX_NULL_CONTEXT_STATE
#define GLX_NULL_CURSOR_STATE
#define GLX_NULL_LIBRARY_CONTEXT_STATE

#define GLX_NULL_SC_FIRST          GLX_NULL_SC_SPACE
#define GLX_NULL_SC_SPACE          1
#define GLX_NULL_SC_APOSTROPHE     2
#define GLX_NULL_SC_COMMA          3
#define GLX_NULL_SC_MINUS          4
#define GLX_NULL_SC_PERIOD         5
#define GLX_NULL_SC_SLASH          6
#define GLX_NULL_SC_0              7
#define GLX_NULL_SC_1              8
#define GLX_NULL_SC_2              9
#define GLX_NULL_SC_3              10
#define GLX_NULL_SC_4              11
#define GLX_NULL_SC_5              12
#define GLX_NULL_SC_6              13
#define GLX_NULL_SC_7              14
#define GLX_NULL_SC_8              15
#define GLX_NULL_SC_9              16
#define GLX_NULL_SC_SEMICOLON      17
#define GLX_NULL_SC_EQUAL          18
#define GLX_NULL_SC_LEFT_BRACKET   19
#define GLX_NULL_SC_BACKSLASH      20
#define GLX_NULL_SC_RIGHT_BRACKET  21
#define GLX_NULL_SC_GRAVE_ACCENT   22
#define GLX_NULL_SC_WORLD_1        23
#define GLX_NULL_SC_WORLD_2        24
#define GLX_NULL_SC_ESCAPE         25
#define GLX_NULL_SC_ENTER          26
#define GLX_NULL_SC_TAB            27
#define GLX_NULL_SC_BACKSPACE      28
#define GLX_NULL_SC_INSERT         29
#define GLX_NULL_SC_DELETE         30
#define GLX_NULL_SC_RIGHT          31
#define GLX_NULL_SC_LEFT           32
#define GLX_NULL_SC_DOWN           33
#define GLX_NULL_SC_UP             34
#define GLX_NULL_SC_PAGE_UP        35
#define GLX_NULL_SC_PAGE_DOWN      36
#define GLX_NULL_SC_HOME           37
#define GLX_NULL_SC_END            38
#define GLX_NULL_SC_CAPS_LOCK      39
#define GLX_NULL_SC_SCROLL_LOCK    40
#define GLX_NULL_SC_NUM_LOCK       41
#define GLX_NULL_SC_PRINT_SCREEN   42
#define GLX_NULL_SC_PAUSE          43
#define GLX_NULL_SC_A              44
#define GLX_NULL_SC_B              45
#define GLX_NULL_SC_C              46
#define GLX_NULL_SC_D              47
#define GLX_NULL_SC_E              48
#define GLX_NULL_SC_F              49
#define GLX_NULL_SC_G              50
#define GLX_NULL_SC_H              51
#define GLX_NULL_SC_I              52
#define GLX_NULL_SC_J              53
#define GLX_NULL_SC_K              54
#define GLX_NULL_SC_L              55
#define GLX_NULL_SC_M              56
#define GLX_NULL_SC_N              57
#define GLX_NULL_SC_O              58
#define GLX_NULL_SC_P              59
#define GLX_NULL_SC_Q              60
#define GLX_NULL_SC_R              61
#define GLX_NULL_SC_S              62
#define GLX_NULL_SC_T              63
#define GLX_NULL_SC_U              64
#define GLX_NULL_SC_V              65
#define GLX_NULL_SC_W              66
#define GLX_NULL_SC_X              67
#define GLX_NULL_SC_Y              68
#define GLX_NULL_SC_Z              69
#define GLX_NULL_SC_F1             70
#define GLX_NULL_SC_F2             71
#define GLX_NULL_SC_F3             72
#define GLX_NULL_SC_F4             73
#define GLX_NULL_SC_F5             74
#define GLX_NULL_SC_F6             75
#define GLX_NULL_SC_F7             76
#define GLX_NULL_SC_F8             77
#define GLX_NULL_SC_F9             78
#define GLX_NULL_SC_F10            79
#define GLX_NULL_SC_F11            80
#define GLX_NULL_SC_F12            81
#define GLX_NULL_SC_F13            82
#define GLX_NULL_SC_F14            83
#define GLX_NULL_SC_F15            84
#define GLX_NULL_SC_F16            85
#define GLX_NULL_SC_F17            86
#define GLX_NULL_SC_F18            87
#define GLX_NULL_SC_F19            88
#define GLX_NULL_SC_F20            89
#define GLX_NULL_SC_F21            90
#define GLX_NULL_SC_F22            91
#define GLX_NULL_SC_F23            92
#define GLX_NULL_SC_F24            93
#define GLX_NULL_SC_F25            94
#define GLX_NULL_SC_KP_0           95
#define GLX_NULL_SC_KP_1           96
#define GLX_NULL_SC_KP_2           97
#define GLX_NULL_SC_KP_3           98
#define GLX_NULL_SC_KP_4           99
#define GLX_NULL_SC_KP_5           100
#define GLX_NULL_SC_KP_6           101
#define GLX_NULL_SC_KP_7           102
#define GLX_NULL_SC_KP_8           103
#define GLX_NULL_SC_KP_9           104
#define GLX_NULL_SC_KP_DECIMAL     105
#define GLX_NULL_SC_KP_DIVIDE      106
#define GLX_NULL_SC_KP_MULTIPLY    107
#define GLX_NULL_SC_KP_SUBTRACT    108
#define GLX_NULL_SC_KP_ADD         109
#define GLX_NULL_SC_KP_ENTER       110
#define GLX_NULL_SC_KP_EQUAL       111
#define GLX_NULL_SC_LEFT_SHIFT     112
#define GLX_NULL_SC_LEFT_CONTROL   113
#define GLX_NULL_SC_LEFT_ALT       114
#define GLX_NULL_SC_LEFT_SUPER     115
#define GLX_NULL_SC_RIGHT_SHIFT    116
#define GLX_NULL_SC_RIGHT_CONTROL  117
#define GLX_NULL_SC_RIGHT_ALT      118
#define GLX_NULL_SC_RIGHT_SUPER    119
#define GLX_NULL_SC_MENU           120
#define GLX_NULL_SC_LAST           GLX_NULL_SC_MENU

typedef VkFlags VkHeadlessSurfaceCreateFlagsEXT;

typedef struct VkHeadlessSurfaceCreateInfoEXT
{
    VkStructureType                 sType;
    const void*                     pNext;
    VkHeadlessSurfaceCreateFlagsEXT flags;
} VkHeadlessSurfaceCreateInfoEXT;

typedef VkResult (APIENTRY *PFN_vkCreateHeadlessSurfaceEXT)(VkInstance,const VkHeadlessSurfaceCreateInfoEXT*,const VkAllocationCallbacks*,VkSurfaceKHR*);

// Null-specific per-window data
//
typedef struct _GLXwindowNull
{
    int             xpos;
    int             ypos;
    int             width;
    int             height;
    GLXbool        visible;
    GLXbool        iconified;
    GLXbool        maximized;
    GLXbool        resizable;
    GLXbool        decorated;
    GLXbool        floating;
    GLXbool        transparent;
    float           opacity;
} _GLXwindowNull;

// Null-specific per-monitor data
//
typedef struct _GLXmonitorNull
{
    GLXgammaramp   ramp;
} _GLXmonitorNull;

// Null-specific global data
//
typedef struct _GLXlibraryNull
{
    int             xcursor;
    int             ycursor;
    char*           clipboardString;
    _GLXwindow*    focusedWindow;
    uint16_t        keycodes[GLX_NULL_SC_LAST + 1];
    uint8_t         scancodes[GLX_KEY_LAST + 1];
} _GLXlibraryNull;

void _glxPollMonitorsNull(void);

GLXbool _glxConnectNull(int platformID, _GLXplatform* platform);
int _glxInitNull(void);
void _glxTerminateNull(void);

void _glxFreeMonitorNull(_GLXmonitor* monitor);
void _glxGetMonitorPosNull(_GLXmonitor* monitor, int* xpos, int* ypos);
void _glxGetMonitorContentScaleNull(_GLXmonitor* monitor, float* xscale, float* yscale);
void _glxGetMonitorWorkareaNull(_GLXmonitor* monitor, int* xpos, int* ypos, int* width, int* height);
GLXvidmode* _glxGetVideoModesNull(_GLXmonitor* monitor, int* found);
GLXbool _glxGetVideoModeNull(_GLXmonitor* monitor, GLXvidmode* mode);
GLXbool _glxGetGammaRampNull(_GLXmonitor* monitor, GLXgammaramp* ramp);
void _glxSetGammaRampNull(_GLXmonitor* monitor, const GLXgammaramp* ramp);

GLXbool _glxCreateWindowNull(_GLXwindow* window, const _GLXwndconfig* wndconfig, const _GLXctxconfig* ctxconfig, const _GLXfbconfig* fbconfig);
void _glxDestroyWindowNull(_GLXwindow* window);
void _glxSetWindowTitleNull(_GLXwindow* window, const char* title);
void _glxSetWindowIconNull(_GLXwindow* window, int count, const GLXimage* images);
void _glxSetWindowMonitorNull(_GLXwindow* window, _GLXmonitor* monitor, int xpos, int ypos, int width, int height, int refreshRate);
void _glxGetWindowPosNull(_GLXwindow* window, int* xpos, int* ypos);
void _glxSetWindowPosNull(_GLXwindow* window, int xpos, int ypos);
void _glxGetWindowSizeNull(_GLXwindow* window, int* width, int* height);
void _glxSetWindowSizeNull(_GLXwindow* window, int width, int height);
void _glxSetWindowSizeLimitsNull(_GLXwindow* window, int minwidth, int minheight, int maxwidth, int maxheight);
void _glxSetWindowAspectRatioNull(_GLXwindow* window, int n, int d);
void _glxGetFramebufferSizeNull(_GLXwindow* window, int* width, int* height);
void _glxGetWindowFrameSizeNull(_GLXwindow* window, int* left, int* top, int* right, int* bottom);
void _glxGetWindowContentScaleNull(_GLXwindow* window, float* xscale, float* yscale);
void _glxIconifyWindowNull(_GLXwindow* window);
void _glxRestoreWindowNull(_GLXwindow* window);
void _glxMaximizeWindowNull(_GLXwindow* window);
GLXbool _glxWindowMaximizedNull(_GLXwindow* window);
GLXbool _glxWindowHoveredNull(_GLXwindow* window);
GLXbool _glxFramebufferTransparentNull(_GLXwindow* window);
void _glxSetWindowResizableNull(_GLXwindow* window, GLXbool enabled);
void _glxSetWindowDecoratedNull(_GLXwindow* window, GLXbool enabled);
void _glxSetWindowFloatingNull(_GLXwindow* window, GLXbool enabled);
void _glxSetWindowMousePassthroughNull(_GLXwindow* window, GLXbool enabled);
float _glxGetWindowOpacityNull(_GLXwindow* window);
void _glxSetWindowOpacityNull(_GLXwindow* window, float opacity);
void _glxSetRawMouseMotionNull(_GLXwindow *window, GLXbool enabled);
GLXbool _glxRawMouseMotionSupportedNull(void);
void _glxShowWindowNull(_GLXwindow* window);
void _glxRequestWindowAttentionNull(_GLXwindow* window);
void _glxHideWindowNull(_GLXwindow* window);
void _glxFocusWindowNull(_GLXwindow* window);
GLXbool _glxWindowFocusedNull(_GLXwindow* window);
GLXbool _glxWindowIconifiedNull(_GLXwindow* window);
GLXbool _glxWindowVisibleNull(_GLXwindow* window);
void _glxPollEventsNull(void);
void _glxWaitEventsNull(void);
void _glxWaitEventsTimeoutNull(double timeout);
void _glxPostEmptyEventNull(void);
void _glxGetCursorPosNull(_GLXwindow* window, double* xpos, double* ypos);
void _glxSetCursorPosNull(_GLXwindow* window, double x, double y);
void _glxSetCursorModeNull(_GLXwindow* window, int mode);
GLXbool _glxCreateCursorNull(_GLXcursor* cursor, const GLXimage* image, int xhot, int yhot);
GLXbool _glxCreateStandardCursorNull(_GLXcursor* cursor, int shape);
void _glxDestroyCursorNull(_GLXcursor* cursor);
void _glxSetCursorNull(_GLXwindow* window, _GLXcursor* cursor);
void _glxSetClipboardStringNull(const char* string);
const char* _glxGetClipboardStringNull(void);
const char* _glxGetScancodeNameNull(int scancode);
int _glxGetKeyScancodeNull(int key);

EGLenum _glxGetEGLPlatformNull(EGLint** attribs);
EGLNativeDisplayType _glxGetEGLNativeDisplayNull(void);
EGLNativeWindowType _glxGetEGLNativeWindowNull(_GLXwindow* window);

void _glxGetRequiredInstanceExtensionsNull(char** extensions);
GLXbool _glxGetPhysicalDevicePresentationSupportNull(VkInstance instance, VkPhysicalDevice device, uint32_t queuefamily);
VkResult _glxCreateWindowSurfaceNull(VkInstance instance, _GLXwindow* window, const VkAllocationCallbacks* allocator, VkSurfaceKHR* surface);

void _glxPollMonitorsNull(void);

