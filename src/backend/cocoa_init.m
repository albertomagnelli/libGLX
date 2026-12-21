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

#include "internal.h"

#if defined(_GLX_COCOA)

#include <sys/param.h> // For MAXPATHLEN

// Needed for _NSGetProgname
#include <crt_externs.h>

// Change to our application bundle's resources directory, if present
//
static void changeToResourcesDirectory(void)
{
    char resourcesPath[MAXPATHLEN];

    CFBundleRef bundle = CFBundleGetMainBundle();
    if (!bundle)
        return;

    CFURLRef resourcesURL = CFBundleCopyResourcesDirectoryURL(bundle);

    CFStringRef last = CFURLCopyLastPathComponent(resourcesURL);
    if (CFStringCompare(CFSTR("Resources"), last, 0) != kCFCompareEqualTo)
    {
        CFRelease(last);
        CFRelease(resourcesURL);
        return;
    }

    CFRelease(last);

    if (!CFURLGetFileSystemRepresentation(resourcesURL,
                                          true,
                                          (UInt8*) resourcesPath,
                                          MAXPATHLEN))
    {
        CFRelease(resourcesURL);
        return;
    }

    CFRelease(resourcesURL);

    chdir(resourcesPath);
}

// Set up the menu bar (manually)
// This is nasty, nasty stuff -- calls to undocumented semi-private APIs that
// could go away at any moment, lots of stuff that really should be
// localize(d|able), etc.  Add a nib to save us this horror.
//
static void createMenuBar(void)
{
    NSString* appName = nil;
    NSDictionary* bundleInfo = [[NSBundle mainBundle] infoDictionary];
    NSString* nameKeys[] =
    {
        @"CFBundleDisplayName",
        @"CFBundleName",
        @"CFBundleExecutable",
    };

    // Try to figure out what the calling application is called

    for (size_t i = 0;  i < sizeof(nameKeys) / sizeof(nameKeys[0]);  i++)
    {
        id name = bundleInfo[nameKeys[i]];
        if (name &&
            [name isKindOfClass:[NSString class]] &&
            ![name isEqualToString:@""])
        {
            appName = name;
            break;
        }
    }

    if (!appName)
    {
        char** progname = _NSGetProgname();
        if (progname && *progname)
            appName = @(*progname);
        else
            appName = @"GLX Application";
    }

    NSMenu* bar = [[NSMenu alloc] init];
    [NSApp setMainMenu:bar];

    NSMenuItem* appMenuItem =
        [bar addItemWithTitle:@"" action:NULL keyEquivalent:@""];
    NSMenu* appMenu = [[NSMenu alloc] init];
    [appMenuItem setSubmenu:appMenu];

    [appMenu addItemWithTitle:[NSString stringWithFormat:@"About %@", appName]
                       action:@selector(orderFrontStandardAboutPanel:)
                keyEquivalent:@""];
    [appMenu addItem:[NSMenuItem separatorItem]];
    NSMenu* servicesMenu = [[NSMenu alloc] init];
    [NSApp setServicesMenu:servicesMenu];
    [[appMenu addItemWithTitle:@"Services"
                       action:NULL
                keyEquivalent:@""] setSubmenu:servicesMenu];
    [servicesMenu release];
    [appMenu addItem:[NSMenuItem separatorItem]];
    [appMenu addItemWithTitle:[NSString stringWithFormat:@"Hide %@", appName]
                       action:@selector(hide:)
                keyEquivalent:@"h"];
    [[appMenu addItemWithTitle:@"Hide Others"
                       action:@selector(hideOtherApplications:)
                keyEquivalent:@"h"]
        setKeyEquivalentModifierMask:NSEventModifierFlagOption | NSEventModifierFlagCommand];
    [appMenu addItemWithTitle:@"Show All"
                       action:@selector(unhideAllApplications:)
                keyEquivalent:@""];
    [appMenu addItem:[NSMenuItem separatorItem]];
    [appMenu addItemWithTitle:[NSString stringWithFormat:@"Quit %@", appName]
                       action:@selector(terminate:)
                keyEquivalent:@"q"];

    NSMenuItem* windowMenuItem =
        [bar addItemWithTitle:@"" action:NULL keyEquivalent:@""];
    [bar release];
    NSMenu* windowMenu = [[NSMenu alloc] initWithTitle:@"Window"];
    [NSApp setWindowsMenu:windowMenu];
    [windowMenuItem setSubmenu:windowMenu];

    [windowMenu addItemWithTitle:@"Minimize"
                          action:@selector(performMiniaturize:)
                   keyEquivalent:@"m"];
    [windowMenu addItemWithTitle:@"Zoom"
                          action:@selector(performZoom:)
                   keyEquivalent:@""];
    [windowMenu addItem:[NSMenuItem separatorItem]];
    [windowMenu addItemWithTitle:@"Bring All to Front"
                          action:@selector(arrangeInFront:)
                   keyEquivalent:@""];

    // TODO: Make this appear at the bottom of the menu (for consistency)
    [windowMenu addItem:[NSMenuItem separatorItem]];
    [[windowMenu addItemWithTitle:@"Enter Full Screen"
                           action:@selector(toggleFullScreen:)
                    keyEquivalent:@"f"]
     setKeyEquivalentModifierMask:NSEventModifierFlagControl | NSEventModifierFlagCommand];

    // Prior to Snow Leopard, we need to use this oddly-named semi-private API
    // to get the application menu working properly.
    SEL setAppleMenuSelector = NSSelectorFromString(@"setAppleMenu:");
    [NSApp performSelector:setAppleMenuSelector withObject:appMenu];
}

// Create key code translation tables
//
static void createKeyTables(void)
{
    memset(_glx.ns.keycodes, -1, sizeof(_glx.ns.keycodes));
    memset(_glx.ns.scancodes, -1, sizeof(_glx.ns.scancodes));

    _glx.ns.keycodes[0x1D] = GLX_KEY_0;
    _glx.ns.keycodes[0x12] = GLX_KEY_1;
    _glx.ns.keycodes[0x13] = GLX_KEY_2;
    _glx.ns.keycodes[0x14] = GLX_KEY_3;
    _glx.ns.keycodes[0x15] = GLX_KEY_4;
    _glx.ns.keycodes[0x17] = GLX_KEY_5;
    _glx.ns.keycodes[0x16] = GLX_KEY_6;
    _glx.ns.keycodes[0x1A] = GLX_KEY_7;
    _glx.ns.keycodes[0x1C] = GLX_KEY_8;
    _glx.ns.keycodes[0x19] = GLX_KEY_9;
    _glx.ns.keycodes[0x00] = GLX_KEY_A;
    _glx.ns.keycodes[0x0B] = GLX_KEY_B;
    _glx.ns.keycodes[0x08] = GLX_KEY_C;
    _glx.ns.keycodes[0x02] = GLX_KEY_D;
    _glx.ns.keycodes[0x0E] = GLX_KEY_E;
    _glx.ns.keycodes[0x03] = GLX_KEY_F;
    _glx.ns.keycodes[0x05] = GLX_KEY_G;
    _glx.ns.keycodes[0x04] = GLX_KEY_H;
    _glx.ns.keycodes[0x22] = GLX_KEY_I;
    _glx.ns.keycodes[0x26] = GLX_KEY_J;
    _glx.ns.keycodes[0x28] = GLX_KEY_K;
    _glx.ns.keycodes[0x25] = GLX_KEY_L;
    _glx.ns.keycodes[0x2E] = GLX_KEY_M;
    _glx.ns.keycodes[0x2D] = GLX_KEY_N;
    _glx.ns.keycodes[0x1F] = GLX_KEY_O;
    _glx.ns.keycodes[0x23] = GLX_KEY_P;
    _glx.ns.keycodes[0x0C] = GLX_KEY_Q;
    _glx.ns.keycodes[0x0F] = GLX_KEY_R;
    _glx.ns.keycodes[0x01] = GLX_KEY_S;
    _glx.ns.keycodes[0x11] = GLX_KEY_T;
    _glx.ns.keycodes[0x20] = GLX_KEY_U;
    _glx.ns.keycodes[0x09] = GLX_KEY_V;
    _glx.ns.keycodes[0x0D] = GLX_KEY_W;
    _glx.ns.keycodes[0x07] = GLX_KEY_X;
    _glx.ns.keycodes[0x10] = GLX_KEY_Y;
    _glx.ns.keycodes[0x06] = GLX_KEY_Z;

    _glx.ns.keycodes[0x27] = GLX_KEY_APOSTROPHE;
    _glx.ns.keycodes[0x2A] = GLX_KEY_BACKSLASH;
    _glx.ns.keycodes[0x2B] = GLX_KEY_COMMA;
    _glx.ns.keycodes[0x18] = GLX_KEY_EQUAL;
    _glx.ns.keycodes[0x32] = GLX_KEY_GRAVE_ACCENT;
    _glx.ns.keycodes[0x21] = GLX_KEY_LEFT_BRACKET;
    _glx.ns.keycodes[0x1B] = GLX_KEY_MINUS;
    _glx.ns.keycodes[0x2F] = GLX_KEY_PERIOD;
    _glx.ns.keycodes[0x1E] = GLX_KEY_RIGHT_BRACKET;
    _glx.ns.keycodes[0x29] = GLX_KEY_SEMICOLON;
    _glx.ns.keycodes[0x2C] = GLX_KEY_SLASH;
    _glx.ns.keycodes[0x0A] = GLX_KEY_WORLD_1;

    _glx.ns.keycodes[0x33] = GLX_KEY_BACKSPACE;
    _glx.ns.keycodes[0x39] = GLX_KEY_CAPS_LOCK;
    _glx.ns.keycodes[0x75] = GLX_KEY_DELETE;
    _glx.ns.keycodes[0x7D] = GLX_KEY_DOWN;
    _glx.ns.keycodes[0x77] = GLX_KEY_END;
    _glx.ns.keycodes[0x24] = GLX_KEY_ENTER;
    _glx.ns.keycodes[0x35] = GLX_KEY_ESCAPE;
    _glx.ns.keycodes[0x7A] = GLX_KEY_F1;
    _glx.ns.keycodes[0x78] = GLX_KEY_F2;
    _glx.ns.keycodes[0x63] = GLX_KEY_F3;
    _glx.ns.keycodes[0x76] = GLX_KEY_F4;
    _glx.ns.keycodes[0x60] = GLX_KEY_F5;
    _glx.ns.keycodes[0x61] = GLX_KEY_F6;
    _glx.ns.keycodes[0x62] = GLX_KEY_F7;
    _glx.ns.keycodes[0x64] = GLX_KEY_F8;
    _glx.ns.keycodes[0x65] = GLX_KEY_F9;
    _glx.ns.keycodes[0x6D] = GLX_KEY_F10;
    _glx.ns.keycodes[0x67] = GLX_KEY_F11;
    _glx.ns.keycodes[0x6F] = GLX_KEY_F12;
    _glx.ns.keycodes[0x69] = GLX_KEY_PRINT_SCREEN;
    _glx.ns.keycodes[0x6B] = GLX_KEY_F14;
    _glx.ns.keycodes[0x71] = GLX_KEY_F15;
    _glx.ns.keycodes[0x6A] = GLX_KEY_F16;
    _glx.ns.keycodes[0x40] = GLX_KEY_F17;
    _glx.ns.keycodes[0x4F] = GLX_KEY_F18;
    _glx.ns.keycodes[0x50] = GLX_KEY_F19;
    _glx.ns.keycodes[0x5A] = GLX_KEY_F20;
    _glx.ns.keycodes[0x73] = GLX_KEY_HOME;
    _glx.ns.keycodes[0x72] = GLX_KEY_INSERT;
    _glx.ns.keycodes[0x7B] = GLX_KEY_LEFT;
    _glx.ns.keycodes[0x3A] = GLX_KEY_LEFT_ALT;
    _glx.ns.keycodes[0x3B] = GLX_KEY_LEFT_CONTROL;
    _glx.ns.keycodes[0x38] = GLX_KEY_LEFT_SHIFT;
    _glx.ns.keycodes[0x37] = GLX_KEY_LEFT_SUPER;
    _glx.ns.keycodes[0x6E] = GLX_KEY_MENU;
    _glx.ns.keycodes[0x47] = GLX_KEY_NUM_LOCK;
    _glx.ns.keycodes[0x79] = GLX_KEY_PAGE_DOWN;
    _glx.ns.keycodes[0x74] = GLX_KEY_PAGE_UP;
    _glx.ns.keycodes[0x7C] = GLX_KEY_RIGHT;
    _glx.ns.keycodes[0x3D] = GLX_KEY_RIGHT_ALT;
    _glx.ns.keycodes[0x3E] = GLX_KEY_RIGHT_CONTROL;
    _glx.ns.keycodes[0x3C] = GLX_KEY_RIGHT_SHIFT;
    _glx.ns.keycodes[0x36] = GLX_KEY_RIGHT_SUPER;
    _glx.ns.keycodes[0x31] = GLX_KEY_SPACE;
    _glx.ns.keycodes[0x30] = GLX_KEY_TAB;
    _glx.ns.keycodes[0x7E] = GLX_KEY_UP;

    _glx.ns.keycodes[0x52] = GLX_KEY_KP_0;
    _glx.ns.keycodes[0x53] = GLX_KEY_KP_1;
    _glx.ns.keycodes[0x54] = GLX_KEY_KP_2;
    _glx.ns.keycodes[0x55] = GLX_KEY_KP_3;
    _glx.ns.keycodes[0x56] = GLX_KEY_KP_4;
    _glx.ns.keycodes[0x57] = GLX_KEY_KP_5;
    _glx.ns.keycodes[0x58] = GLX_KEY_KP_6;
    _glx.ns.keycodes[0x59] = GLX_KEY_KP_7;
    _glx.ns.keycodes[0x5B] = GLX_KEY_KP_8;
    _glx.ns.keycodes[0x5C] = GLX_KEY_KP_9;
    _glx.ns.keycodes[0x45] = GLX_KEY_KP_ADD;
    _glx.ns.keycodes[0x41] = GLX_KEY_KP_DECIMAL;
    _glx.ns.keycodes[0x4B] = GLX_KEY_KP_DIVIDE;
    _glx.ns.keycodes[0x4C] = GLX_KEY_KP_ENTER;
    _glx.ns.keycodes[0x51] = GLX_KEY_KP_EQUAL;
    _glx.ns.keycodes[0x43] = GLX_KEY_KP_MULTIPLY;
    _glx.ns.keycodes[0x4E] = GLX_KEY_KP_SUBTRACT;

    for (int scancode = 0;  scancode < 256;  scancode++)
    {
        // Store the reverse translation for faster key name lookup
        if (_glx.ns.keycodes[scancode] >= 0)
            _glx.ns.scancodes[_glx.ns.keycodes[scancode]] = scancode;
    }
}

// Retrieve Unicode data for the current keyboard layout
//
static GLXbool updateUnicodeData(void)
{
    if (_glx.ns.inputSource)
    {
        CFRelease(_glx.ns.inputSource);
        _glx.ns.inputSource = NULL;
        _glx.ns.unicodeData = nil;
    }

    _glx.ns.inputSource = TISCopyCurrentKeyboardLayoutInputSource();
    if (!_glx.ns.inputSource)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Cocoa: Failed to retrieve keyboard layout input source");
        return GLX_FALSE;
    }

    _glx.ns.unicodeData =
        TISGetInputSourceProperty(_glx.ns.inputSource,
                                  kTISPropertyUnicodeKeyLayoutData);
    if (!_glx.ns.unicodeData)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Cocoa: Failed to retrieve keyboard layout Unicode data");
        return GLX_FALSE;
    }

    return GLX_TRUE;
}

// Load HIToolbox.framework and the TIS symbols we need from it
//
static GLXbool initializeTIS(void)
{
    // This works only because Cocoa has already loaded it properly
    _glx.ns.tis.bundle =
        CFBundleGetBundleWithIdentifier(CFSTR("com.apple.HIToolbox"));
    if (!_glx.ns.tis.bundle)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Cocoa: Failed to load HIToolbox.framework");
        return GLX_FALSE;
    }

    CFStringRef* kPropertyUnicodeKeyLayoutData =
        CFBundleGetDataPointerForName(_glx.ns.tis.bundle,
                                      CFSTR("kTISPropertyUnicodeKeyLayoutData"));
    _glx.ns.tis.CopyCurrentKeyboardLayoutInputSource =
        CFBundleGetFunctionPointerForName(_glx.ns.tis.bundle,
                                          CFSTR("TISCopyCurrentKeyboardLayoutInputSource"));
    _glx.ns.tis.GetInputSourceProperty =
        CFBundleGetFunctionPointerForName(_glx.ns.tis.bundle,
                                          CFSTR("TISGetInputSourceProperty"));
    _glx.ns.tis.GetKbdType =
        CFBundleGetFunctionPointerForName(_glx.ns.tis.bundle,
                                          CFSTR("LMGetKbdType"));

    if (!kPropertyUnicodeKeyLayoutData ||
        !TISCopyCurrentKeyboardLayoutInputSource ||
        !TISGetInputSourceProperty ||
        !LMGetKbdType)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Cocoa: Failed to load TIS API symbols");
        return GLX_FALSE;
    }

    _glx.ns.tis.kPropertyUnicodeKeyLayoutData =
        *kPropertyUnicodeKeyLayoutData;

    return updateUnicodeData();
}

@interface GLXHelper : NSObject
@end

@implementation GLXHelper

- (void)selectedKeyboardInputSourceChanged:(NSObject* )object
{
    updateUnicodeData();
}

- (void)doNothing:(id)object
{
}

@end // GLXHelper

@interface GLXApplicationDelegate : NSObject <NSApplicationDelegate>
@end

@implementation GLXApplicationDelegate

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender
{
    for (_GLXwindow* window = _glx.windowListHead;  window;  window = window->next)
        _glxInputWindowCloseRequest(window);

    return NSTerminateCancel;
}

- (void)applicationDidChangeScreenParameters:(NSNotification *) notification
{
    for (_GLXwindow* window = _glx.windowListHead;  window;  window = window->next)
    {
        if (window->context.client != GLX_NO_API)
            [window->context.nsgl.object update];
    }

    _glxPollMonitorsCocoa();
}

- (void)applicationWillFinishLaunching:(NSNotification *)notification
{
    if (_glx.hints.init.ns.menubar)
    {
        // Menu bar setup must go between sharedApplication and finishLaunching
        // in order to properly emulate the behavior of NSApplicationMain

        if ([[NSBundle mainBundle] pathForResource:@"MainMenu" ofType:@"nib"])
        {
            [[NSBundle mainBundle] loadNibNamed:@"MainMenu"
                                          owner:NSApp
                                topLevelObjects:&_glx.ns.nibObjects];
        }
        else
            createMenuBar();
    }
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification
{
    _glxPostEmptyEventCocoa();
    [NSApp stop:nil];
}

- (void)applicationDidHide:(NSNotification *)notification
{
    for (int i = 0;  i < _glx.monitorCount;  i++)
        _glxRestoreVideoModeCocoa(_glx.monitors[i]);
}

@end // GLXApplicationDelegate

//////////////////////////////////////////////////////////////////////////
//////                       GLX platform API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxConnectCocoa(int platformID, _GLXplatform* platform)
{
    const _GLXplatform cocoa =
    {
        .platformID = GLX_PLATFORM_COCOA,
        .init = _glxInitCocoa,
        .terminate = _glxTerminateCocoa,
        .getCursorPos = _glxGetCursorPosCocoa,
        .setCursorPos = _glxSetCursorPosCocoa,
        .setCursorMode = _glxSetCursorModeCocoa,
        .setRawMouseMotion = _glxSetRawMouseMotionCocoa,
        .rawMouseMotionSupported = _glxRawMouseMotionSupportedCocoa,
        .createCursor = _glxCreateCursorCocoa,
        .createStandardCursor = _glxCreateStandardCursorCocoa,
        .destroyCursor = _glxDestroyCursorCocoa,
        .setCursor = _glxSetCursorCocoa,
        .getScancodeName = _glxGetScancodeNameCocoa,
        .getKeyScancode = _glxGetKeyScancodeCocoa,
        .setClipboardString = _glxSetClipboardStringCocoa,
        .getClipboardString = _glxGetClipboardStringCocoa,
        .initJoysticks = _glxInitJoysticksCocoa,
        .terminateJoysticks = _glxTerminateJoysticksCocoa,
        .pollJoystick = _glxPollJoystickCocoa,
        .getMappingName = _glxGetMappingNameCocoa,
        .updateGamepadGUID = _glxUpdateGamepadGUIDCocoa,
        .freeMonitor = _glxFreeMonitorCocoa,
        .getMonitorPos = _glxGetMonitorPosCocoa,
        .getMonitorContentScale = _glxGetMonitorContentScaleCocoa,
        .getMonitorWorkarea = _glxGetMonitorWorkareaCocoa,
        .getVideoModes = _glxGetVideoModesCocoa,
        .getVideoMode = _glxGetVideoModeCocoa,
        .getGammaRamp = _glxGetGammaRampCocoa,
        .setGammaRamp = _glxSetGammaRampCocoa,
        .createWindow = _glxCreateWindowCocoa,
        .destroyWindow = _glxDestroyWindowCocoa,
        .setWindowTitle = _glxSetWindowTitleCocoa,
        .setWindowIcon = _glxSetWindowIconCocoa,
        .getWindowPos = _glxGetWindowPosCocoa,
        .setWindowPos = _glxSetWindowPosCocoa,
        .getWindowSize = _glxGetWindowSizeCocoa,
        .setWindowSize = _glxSetWindowSizeCocoa,
        .setWindowSizeLimits = _glxSetWindowSizeLimitsCocoa,
        .setWindowAspectRatio = _glxSetWindowAspectRatioCocoa,
        .getFramebufferSize = _glxGetFramebufferSizeCocoa,
        .getWindowFrameSize = _glxGetWindowFrameSizeCocoa,
        .getWindowContentScale = _glxGetWindowContentScaleCocoa,
        .iconifyWindow = _glxIconifyWindowCocoa,
        .restoreWindow = _glxRestoreWindowCocoa,
        .maximizeWindow = _glxMaximizeWindowCocoa,
        .showWindow = _glxShowWindowCocoa,
        .hideWindow = _glxHideWindowCocoa,
        .requestWindowAttention = _glxRequestWindowAttentionCocoa,
        .focusWindow = _glxFocusWindowCocoa,
        .setWindowMonitor = _glxSetWindowMonitorCocoa,
        .windowFocused = _glxWindowFocusedCocoa,
        .windowIconified = _glxWindowIconifiedCocoa,
        .windowVisible = _glxWindowVisibleCocoa,
        .windowMaximized = _glxWindowMaximizedCocoa,
        .windowHovered = _glxWindowHoveredCocoa,
        .framebufferTransparent = _glxFramebufferTransparentCocoa,
        .getWindowOpacity = _glxGetWindowOpacityCocoa,
        .setWindowResizable = _glxSetWindowResizableCocoa,
        .setWindowDecorated = _glxSetWindowDecoratedCocoa,
        .setWindowFloating = _glxSetWindowFloatingCocoa,
        .setWindowOpacity = _glxSetWindowOpacityCocoa,
        .setWindowMousePassthrough = _glxSetWindowMousePassthroughCocoa,
        .pollEvents = _glxPollEventsCocoa,
        .waitEvents = _glxWaitEventsCocoa,
        .waitEventsTimeout = _glxWaitEventsTimeoutCocoa,
        .postEmptyEvent = _glxPostEmptyEventCocoa,
        .getEGLPlatform = _glxGetEGLPlatformCocoa,
        .getEGLNativeDisplay = _glxGetEGLNativeDisplayCocoa,
        .getEGLNativeWindow = _glxGetEGLNativeWindowCocoa,
        .getRequiredInstanceExtensions = _glxGetRequiredInstanceExtensionsCocoa,
        .getPhysicalDevicePresentationSupport = _glxGetPhysicalDevicePresentationSupportCocoa,
        .createWindowSurface = _glxCreateWindowSurfaceCocoa
    };

    *platform = cocoa;
    return GLX_TRUE;
}

int _glxInitCocoa(void)
{
    @autoreleasepool {

    _glx.ns.helper = [[GLXHelper alloc] init];

    [NSThread detachNewThreadSelector:@selector(doNothing:)
                             toTarget:_glx.ns.helper
                           withObject:nil];

    [NSApplication sharedApplication];

    _glx.ns.delegate = [[GLXApplicationDelegate alloc] init];
    if (_glx.ns.delegate == nil)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "Cocoa: Failed to create application delegate");
        return GLX_FALSE;
    }

    [NSApp setDelegate:_glx.ns.delegate];

    NSEvent* (^block)(NSEvent*) = ^ NSEvent* (NSEvent* event)
    {
        if ([event modifierFlags] & NSEventModifierFlagCommand)
            [[NSApp keyWindow] sendEvent:event];

        return event;
    };

    _glx.ns.keyUpMonitor =
        [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyUp
                                              handler:block];

    if (_glx.hints.init.ns.chdir)
        changeToResourcesDirectory();

    // Press and Hold prevents some keys from emitting repeated characters
    NSDictionary* defaults = @{@"ApplePressAndHoldEnabled":@NO};
    [[NSUserDefaults standardUserDefaults] registerDefaults:defaults];

    [[NSNotificationCenter defaultCenter]
        addObserver:_glx.ns.helper
           selector:@selector(selectedKeyboardInputSourceChanged:)
               name:NSTextInputContextKeyboardSelectionDidChangeNotification
             object:nil];

    createKeyTables();

    _glx.ns.eventSource = CGEventSourceCreate(kCGEventSourceStateHIDSystemState);
    if (!_glx.ns.eventSource)
        return GLX_FALSE;

    CGEventSourceSetLocalEventsSuppressionInterval(_glx.ns.eventSource, 0.0);

    if (!initializeTIS())
        return GLX_FALSE;

    _glxPollMonitorsCocoa();

    if (![[NSRunningApplication currentApplication] isFinishedLaunching])
        [NSApp run];

    // In case we are unbundled, make us a proper UI application
    if (_glx.hints.init.ns.menubar)
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];

    return GLX_TRUE;

    } // autoreleasepool
}

void _glxTerminateCocoa(void)
{
    @autoreleasepool {

    if (_glx.ns.inputSource)
    {
        CFRelease(_glx.ns.inputSource);
        _glx.ns.inputSource = NULL;
        _glx.ns.unicodeData = nil;
    }

    if (_glx.ns.eventSource)
    {
        CFRelease(_glx.ns.eventSource);
        _glx.ns.eventSource = NULL;
    }

    if (_glx.ns.delegate)
    {
        [NSApp setDelegate:nil];
        [_glx.ns.delegate release];
        _glx.ns.delegate = nil;
    }

    if (_glx.ns.helper)
    {
        [[NSNotificationCenter defaultCenter]
            removeObserver:_glx.ns.helper
                      name:NSTextInputContextKeyboardSelectionDidChangeNotification
                    object:nil];
        [[NSNotificationCenter defaultCenter]
            removeObserver:_glx.ns.helper];
        [_glx.ns.helper release];
        _glx.ns.helper = nil;
    }

    if (_glx.ns.keyUpMonitor)
        [NSEvent removeMonitor:_glx.ns.keyUpMonitor];

    _glx_free(_glx.ns.clipboardString);

    _glxTerminateNSGL();
    _glxTerminateEGL();
    _glxTerminateOSMesa();

    memset(&_glx.ns, 0, sizeof(_glx.ns));

    } // autoreleasepool
}

#endif // _GLX_COCOA

