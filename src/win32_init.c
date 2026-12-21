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

#include "internal.h"

#if defined(_GLX_WIN32)

#include <stdlib.h>

static const GUID _glx_GUID_DEVINTERFACE_HID =
    {0x4d1e55b2,0xf16f,0x11cf,{0x88,0xcb,0x00,0x11,0x11,0x00,0x00,0x30}};

#define GUID_DEVINTERFACE_HID _glx_GUID_DEVINTERFACE_HID

#if defined(_GLX_USE_HYBRID_HPG) || defined(_GLX_USE_OPTIMUS_HPG)

#if defined(_GLX_BUILD_DLL)
 #pragma message("These symbols must be exported by the executable and have no effect in a DLL")
#endif

// Executables (but not DLLs) exporting this symbol with this value will be
// automatically directed to the high-performance GPU on Nvidia Optimus systems
// with up-to-date drivers
//
__declspec(dllexport) DWORD NvOptimusEnablement = 1;

// Executables (but not DLLs) exporting this symbol with this value will be
// automatically directed to the high-performance GPU on AMD PowerXpress systems
// with up-to-date drivers
//
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;

#endif // _GLX_USE_HYBRID_HPG

#if defined(_GLX_BUILD_DLL)

// GLX DLL entry point
//
BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    return TRUE;
}

#endif // _GLX_BUILD_DLL

// Load necessary libraries (DLLs)
//
static GLXbool loadLibraries(void)
{
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (const WCHAR*) &_glx,
                            (HMODULE*) &_glx.win32.instance))
    {
        _glxInputErrorWin32(GLX_PLATFORM_ERROR,
                             "Win32: Failed to retrieve own module handle");
        return GLX_FALSE;
    }

    _glx.win32.user32.instance = _glxPlatformLoadModule("user32.dll");
    if (!_glx.win32.user32.instance)
    {
        _glxInputErrorWin32(GLX_PLATFORM_ERROR,
                             "Win32: Failed to load user32.dll");
        return GLX_FALSE;
    }

    _glx.win32.user32.EnableNonClientDpiScaling_ = (PFN_EnableNonClientDpiScaling)
        _glxPlatformGetModuleSymbol(_glx.win32.user32.instance, "EnableNonClientDpiScaling");
    _glx.win32.user32.SetProcessDpiAwarenessContext_ = (PFN_SetProcessDpiAwarenessContext)
        _glxPlatformGetModuleSymbol(_glx.win32.user32.instance, "SetProcessDpiAwarenessContext");
    _glx.win32.user32.GetDpiForWindow_ = (PFN_GetDpiForWindow)
        _glxPlatformGetModuleSymbol(_glx.win32.user32.instance, "GetDpiForWindow");
    _glx.win32.user32.AdjustWindowRectExForDpi_ = (PFN_AdjustWindowRectExForDpi)
        _glxPlatformGetModuleSymbol(_glx.win32.user32.instance, "AdjustWindowRectExForDpi");
    _glx.win32.user32.GetSystemMetricsForDpi_ = (PFN_GetSystemMetricsForDpi)
        _glxPlatformGetModuleSymbol(_glx.win32.user32.instance, "GetSystemMetricsForDpi");

    _glx.win32.dinput8.instance = _glxPlatformLoadModule("dinput8.dll");
    if (_glx.win32.dinput8.instance)
    {
        _glx.win32.dinput8.Create = (PFN_DirectInput8Create)
            _glxPlatformGetModuleSymbol(_glx.win32.dinput8.instance, "DirectInput8Create");
    }

    {
        int i;
        const char* names[] =
        {
            "xinput1_4.dll",
            "xinput1_3.dll",
            "xinput9_1_0.dll",
            "xinput1_2.dll",
            "xinput1_1.dll",
            NULL
        };

        for (i = 0;  names[i];  i++)
        {
            _glx.win32.xinput.instance = _glxPlatformLoadModule(names[i]);
            if (_glx.win32.xinput.instance)
            {
                _glx.win32.xinput.GetCapabilities = (PFN_XInputGetCapabilities)
                    _glxPlatformGetModuleSymbol(_glx.win32.xinput.instance, "XInputGetCapabilities");
                _glx.win32.xinput.GetState = (PFN_XInputGetState)
                    _glxPlatformGetModuleSymbol(_glx.win32.xinput.instance, "XInputGetState");
                _glx.win32.xinput.SetState = (PFN_XInputSetState)
                    _glxPlatformGetModuleSymbol(_glx.win32.xinput.instance, "XInputSetState");

                break;
            }
        }
    }

    _glx.win32.dwmapi.instance = _glxPlatformLoadModule("dwmapi.dll");
    if (_glx.win32.dwmapi.instance)
    {
        _glx.win32.dwmapi.IsCompositionEnabled = (PFN_DwmIsCompositionEnabled)
            _glxPlatformGetModuleSymbol(_glx.win32.dwmapi.instance, "DwmIsCompositionEnabled");
        _glx.win32.dwmapi.Flush = (PFN_DwmFlush)
            _glxPlatformGetModuleSymbol(_glx.win32.dwmapi.instance, "DwmFlush");
        _glx.win32.dwmapi.EnableBlurBehindWindow = (PFN_DwmEnableBlurBehindWindow)
            _glxPlatformGetModuleSymbol(_glx.win32.dwmapi.instance, "DwmEnableBlurBehindWindow");
        _glx.win32.dwmapi.GetColorizationColor = (PFN_DwmGetColorizationColor)
            _glxPlatformGetModuleSymbol(_glx.win32.dwmapi.instance, "DwmGetColorizationColor");
    }

    _glx.win32.shcore.instance = _glxPlatformLoadModule("shcore.dll");
    if (_glx.win32.shcore.instance)
    {
        _glx.win32.shcore.SetProcessDpiAwareness_ = (PFN_SetProcessDpiAwareness)
            _glxPlatformGetModuleSymbol(_glx.win32.shcore.instance, "SetProcessDpiAwareness");
        _glx.win32.shcore.GetDpiForMonitor_ = (PFN_GetDpiForMonitor)
            _glxPlatformGetModuleSymbol(_glx.win32.shcore.instance, "GetDpiForMonitor");
    }

    _glx.win32.ntdll.instance = _glxPlatformLoadModule("ntdll.dll");
    if (_glx.win32.ntdll.instance)
    {
        _glx.win32.ntdll.RtlVerifyVersionInfo_ = (PFN_RtlVerifyVersionInfo)
            _glxPlatformGetModuleSymbol(_glx.win32.ntdll.instance, "RtlVerifyVersionInfo");
    }

    return GLX_TRUE;
}

// Create key code translation tables
//
static void createKeyTables(void)
{
    int scancode;

    memset(_glx.win32.keycodes, -1, sizeof(_glx.win32.keycodes));
    memset(_glx.win32.scancodes, -1, sizeof(_glx.win32.scancodes));

    _glx.win32.keycodes[0x00B] = GLX_KEY_0;
    _glx.win32.keycodes[0x002] = GLX_KEY_1;
    _glx.win32.keycodes[0x003] = GLX_KEY_2;
    _glx.win32.keycodes[0x004] = GLX_KEY_3;
    _glx.win32.keycodes[0x005] = GLX_KEY_4;
    _glx.win32.keycodes[0x006] = GLX_KEY_5;
    _glx.win32.keycodes[0x007] = GLX_KEY_6;
    _glx.win32.keycodes[0x008] = GLX_KEY_7;
    _glx.win32.keycodes[0x009] = GLX_KEY_8;
    _glx.win32.keycodes[0x00A] = GLX_KEY_9;
    _glx.win32.keycodes[0x01E] = GLX_KEY_A;
    _glx.win32.keycodes[0x030] = GLX_KEY_B;
    _glx.win32.keycodes[0x02E] = GLX_KEY_C;
    _glx.win32.keycodes[0x020] = GLX_KEY_D;
    _glx.win32.keycodes[0x012] = GLX_KEY_E;
    _glx.win32.keycodes[0x021] = GLX_KEY_F;
    _glx.win32.keycodes[0x022] = GLX_KEY_G;
    _glx.win32.keycodes[0x023] = GLX_KEY_H;
    _glx.win32.keycodes[0x017] = GLX_KEY_I;
    _glx.win32.keycodes[0x024] = GLX_KEY_J;
    _glx.win32.keycodes[0x025] = GLX_KEY_K;
    _glx.win32.keycodes[0x026] = GLX_KEY_L;
    _glx.win32.keycodes[0x032] = GLX_KEY_M;
    _glx.win32.keycodes[0x031] = GLX_KEY_N;
    _glx.win32.keycodes[0x018] = GLX_KEY_O;
    _glx.win32.keycodes[0x019] = GLX_KEY_P;
    _glx.win32.keycodes[0x010] = GLX_KEY_Q;
    _glx.win32.keycodes[0x013] = GLX_KEY_R;
    _glx.win32.keycodes[0x01F] = GLX_KEY_S;
    _glx.win32.keycodes[0x014] = GLX_KEY_T;
    _glx.win32.keycodes[0x016] = GLX_KEY_U;
    _glx.win32.keycodes[0x02F] = GLX_KEY_V;
    _glx.win32.keycodes[0x011] = GLX_KEY_W;
    _glx.win32.keycodes[0x02D] = GLX_KEY_X;
    _glx.win32.keycodes[0x015] = GLX_KEY_Y;
    _glx.win32.keycodes[0x02C] = GLX_KEY_Z;

    _glx.win32.keycodes[0x028] = GLX_KEY_APOSTROPHE;
    _glx.win32.keycodes[0x02B] = GLX_KEY_BACKSLASH;
    _glx.win32.keycodes[0x033] = GLX_KEY_COMMA;
    _glx.win32.keycodes[0x00D] = GLX_KEY_EQUAL;
    _glx.win32.keycodes[0x029] = GLX_KEY_GRAVE_ACCENT;
    _glx.win32.keycodes[0x01A] = GLX_KEY_LEFT_BRACKET;
    _glx.win32.keycodes[0x00C] = GLX_KEY_MINUS;
    _glx.win32.keycodes[0x034] = GLX_KEY_PERIOD;
    _glx.win32.keycodes[0x01B] = GLX_KEY_RIGHT_BRACKET;
    _glx.win32.keycodes[0x027] = GLX_KEY_SEMICOLON;
    _glx.win32.keycodes[0x035] = GLX_KEY_SLASH;
    _glx.win32.keycodes[0x056] = GLX_KEY_WORLD_2;

    _glx.win32.keycodes[0x00E] = GLX_KEY_BACKSPACE;
    _glx.win32.keycodes[0x153] = GLX_KEY_DELETE;
    _glx.win32.keycodes[0x14F] = GLX_KEY_END;
    _glx.win32.keycodes[0x01C] = GLX_KEY_ENTER;
    _glx.win32.keycodes[0x001] = GLX_KEY_ESCAPE;
    _glx.win32.keycodes[0x147] = GLX_KEY_HOME;
    _glx.win32.keycodes[0x152] = GLX_KEY_INSERT;
    _glx.win32.keycodes[0x15D] = GLX_KEY_MENU;
    _glx.win32.keycodes[0x151] = GLX_KEY_PAGE_DOWN;
    _glx.win32.keycodes[0x149] = GLX_KEY_PAGE_UP;
    _glx.win32.keycodes[0x045] = GLX_KEY_PAUSE;
    _glx.win32.keycodes[0x039] = GLX_KEY_SPACE;
    _glx.win32.keycodes[0x00F] = GLX_KEY_TAB;
    _glx.win32.keycodes[0x03A] = GLX_KEY_CAPS_LOCK;
    _glx.win32.keycodes[0x145] = GLX_KEY_NUM_LOCK;
    _glx.win32.keycodes[0x046] = GLX_KEY_SCROLL_LOCK;
    _glx.win32.keycodes[0x03B] = GLX_KEY_F1;
    _glx.win32.keycodes[0x03C] = GLX_KEY_F2;
    _glx.win32.keycodes[0x03D] = GLX_KEY_F3;
    _glx.win32.keycodes[0x03E] = GLX_KEY_F4;
    _glx.win32.keycodes[0x03F] = GLX_KEY_F5;
    _glx.win32.keycodes[0x040] = GLX_KEY_F6;
    _glx.win32.keycodes[0x041] = GLX_KEY_F7;
    _glx.win32.keycodes[0x042] = GLX_KEY_F8;
    _glx.win32.keycodes[0x043] = GLX_KEY_F9;
    _glx.win32.keycodes[0x044] = GLX_KEY_F10;
    _glx.win32.keycodes[0x057] = GLX_KEY_F11;
    _glx.win32.keycodes[0x058] = GLX_KEY_F12;
    _glx.win32.keycodes[0x064] = GLX_KEY_F13;
    _glx.win32.keycodes[0x065] = GLX_KEY_F14;
    _glx.win32.keycodes[0x066] = GLX_KEY_F15;
    _glx.win32.keycodes[0x067] = GLX_KEY_F16;
    _glx.win32.keycodes[0x068] = GLX_KEY_F17;
    _glx.win32.keycodes[0x069] = GLX_KEY_F18;
    _glx.win32.keycodes[0x06A] = GLX_KEY_F19;
    _glx.win32.keycodes[0x06B] = GLX_KEY_F20;
    _glx.win32.keycodes[0x06C] = GLX_KEY_F21;
    _glx.win32.keycodes[0x06D] = GLX_KEY_F22;
    _glx.win32.keycodes[0x06E] = GLX_KEY_F23;
    _glx.win32.keycodes[0x076] = GLX_KEY_F24;
    _glx.win32.keycodes[0x038] = GLX_KEY_LEFT_ALT;
    _glx.win32.keycodes[0x01D] = GLX_KEY_LEFT_CONTROL;
    _glx.win32.keycodes[0x02A] = GLX_KEY_LEFT_SHIFT;
    _glx.win32.keycodes[0x15B] = GLX_KEY_LEFT_SUPER;
    _glx.win32.keycodes[0x137] = GLX_KEY_PRINT_SCREEN;
    _glx.win32.keycodes[0x138] = GLX_KEY_RIGHT_ALT;
    _glx.win32.keycodes[0x11D] = GLX_KEY_RIGHT_CONTROL;
    _glx.win32.keycodes[0x036] = GLX_KEY_RIGHT_SHIFT;
    _glx.win32.keycodes[0x15C] = GLX_KEY_RIGHT_SUPER;
    _glx.win32.keycodes[0x150] = GLX_KEY_DOWN;
    _glx.win32.keycodes[0x14B] = GLX_KEY_LEFT;
    _glx.win32.keycodes[0x14D] = GLX_KEY_RIGHT;
    _glx.win32.keycodes[0x148] = GLX_KEY_UP;

    _glx.win32.keycodes[0x052] = GLX_KEY_KP_0;
    _glx.win32.keycodes[0x04F] = GLX_KEY_KP_1;
    _glx.win32.keycodes[0x050] = GLX_KEY_KP_2;
    _glx.win32.keycodes[0x051] = GLX_KEY_KP_3;
    _glx.win32.keycodes[0x04B] = GLX_KEY_KP_4;
    _glx.win32.keycodes[0x04C] = GLX_KEY_KP_5;
    _glx.win32.keycodes[0x04D] = GLX_KEY_KP_6;
    _glx.win32.keycodes[0x047] = GLX_KEY_KP_7;
    _glx.win32.keycodes[0x048] = GLX_KEY_KP_8;
    _glx.win32.keycodes[0x049] = GLX_KEY_KP_9;
    _glx.win32.keycodes[0x04E] = GLX_KEY_KP_ADD;
    _glx.win32.keycodes[0x053] = GLX_KEY_KP_DECIMAL;
    _glx.win32.keycodes[0x135] = GLX_KEY_KP_DIVIDE;
    _glx.win32.keycodes[0x11C] = GLX_KEY_KP_ENTER;
    _glx.win32.keycodes[0x059] = GLX_KEY_KP_EQUAL;
    _glx.win32.keycodes[0x037] = GLX_KEY_KP_MULTIPLY;
    _glx.win32.keycodes[0x04A] = GLX_KEY_KP_SUBTRACT;

    for (scancode = 0;  scancode < 512;  scancode++)
    {
        if (_glx.win32.keycodes[scancode] > 0)
            _glx.win32.scancodes[_glx.win32.keycodes[scancode]] = scancode;
    }
}

// Window procedure for the hidden helper window
//
static LRESULT CALLBACK helperWindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
        case WM_DISPLAYCHANGE:
            _glxPollMonitorsWin32();
            break;

        case WM_DEVICECHANGE:
        {
            if (!_glx.joysticksInitialized)
                break;

            if (wParam == DBT_DEVICEARRIVAL)
            {
                DEV_BROADCAST_HDR* dbh = (DEV_BROADCAST_HDR*) lParam;
                if (dbh && dbh->dbch_devicetype == DBT_DEVTYP_DEVICEINTERFACE)
                    _glxDetectJoystickConnectionWin32();
            }
            else if (wParam == DBT_DEVICEREMOVECOMPLETE)
            {
                DEV_BROADCAST_HDR* dbh = (DEV_BROADCAST_HDR*) lParam;
                if (dbh && dbh->dbch_devicetype == DBT_DEVTYP_DEVICEINTERFACE)
                    _glxDetectJoystickDisconnectionWin32();
            }

            break;
        }
    }

    return DefWindowProcW(hWnd, uMsg, wParam, lParam);
}

// Creates a dummy window for behind-the-scenes work
//
static GLXbool createHelperWindow(void)
{
    MSG msg;
    WNDCLASSEXW wc = { sizeof(wc) };

    wc.style         = CS_OWNDC;
    wc.lpfnWndProc   = (WNDPROC) helperWindowProc;
    wc.hInstance     = _glx.win32.instance;
    wc.lpszClassName = L"GLX Helper";

    _glx.win32.helperWindowClass = RegisterClassExW(&wc);
    if (!_glx.win32.helperWindowClass)
    {
        _glxInputErrorWin32(GLX_PLATFORM_ERROR,
                             "Win32: Failed to register helper window class");
        return GLX_FALSE;
    }

    _glx.win32.helperWindowHandle =
        CreateWindowExW(WS_EX_OVERLAPPEDWINDOW,
                        MAKEINTATOM(_glx.win32.helperWindowClass),
                        L"GLX message window",
                        WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                        0, 0, 1, 1,
                        NULL, NULL,
                        _glx.win32.instance,
                        NULL);

    if (!_glx.win32.helperWindowHandle)
    {
        _glxInputErrorWin32(GLX_PLATFORM_ERROR,
                             "Win32: Failed to create helper window");
        return GLX_FALSE;
    }

    // HACK: The command to the first ShowWindow call is ignored if the parent
    //       process passed along a STARTUPINFO, so clear that with a no-op call
    ShowWindow(_glx.win32.helperWindowHandle, SW_HIDE);

    // Register for HID device notifications
    {
        DEV_BROADCAST_DEVICEINTERFACE_W dbi;
        ZeroMemory(&dbi, sizeof(dbi));
        dbi.dbcc_size = sizeof(dbi);
        dbi.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
        dbi.dbcc_classguid = GUID_DEVINTERFACE_HID;

        _glx.win32.deviceNotificationHandle =
            RegisterDeviceNotificationW(_glx.win32.helperWindowHandle,
                                        (DEV_BROADCAST_HDR*) &dbi,
                                        DEVICE_NOTIFY_WINDOW_HANDLE);
    }

    while (PeekMessageW(&msg, _glx.win32.helperWindowHandle, 0, 0, PM_REMOVE))
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

   return GLX_TRUE;
}

//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

// Returns a wide string version of the specified UTF-8 string
//
WCHAR* _glxCreateWideStringFromUTF8Win32(const char* source)
{
    WCHAR* target;
    int count;

    count = MultiByteToWideChar(CP_UTF8, 0, source, -1, NULL, 0);
    if (!count)
    {
        _glxInputErrorWin32(GLX_PLATFORM_ERROR,
                             "Win32: Failed to convert string from UTF-8");
        return NULL;
    }

    target = _glx_calloc(count, sizeof(WCHAR));

    if (!MultiByteToWideChar(CP_UTF8, 0, source, -1, target, count))
    {
        _glxInputErrorWin32(GLX_PLATFORM_ERROR,
                             "Win32: Failed to convert string from UTF-8");
        _glx_free(target);
        return NULL;
    }

    return target;
}

// Returns a UTF-8 string version of the specified wide string
//
char* _glxCreateUTF8FromWideStringWin32(const WCHAR* source)
{
    char* target;
    int size;

    size = WideCharToMultiByte(CP_UTF8, 0, source, -1, NULL, 0, NULL, NULL);
    if (!size)
    {
        _glxInputErrorWin32(GLX_PLATFORM_ERROR,
                             "Win32: Failed to convert string to UTF-8");
        return NULL;
    }

    target = _glx_calloc(size, 1);

    if (!WideCharToMultiByte(CP_UTF8, 0, source, -1, target, size, NULL, NULL))
    {
        _glxInputErrorWin32(GLX_PLATFORM_ERROR,
                             "Win32: Failed to convert string to UTF-8");
        _glx_free(target);
        return NULL;
    }

    return target;
}

// Reports the specified error, appending information about the last Win32 error
//
void _glxInputErrorWin32(int error, const char* description)
{
    WCHAR buffer[_GLX_MESSAGE_SIZE] = L"";
    char message[_GLX_MESSAGE_SIZE] = "";

    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM |
                       FORMAT_MESSAGE_IGNORE_INSERTS |
                       FORMAT_MESSAGE_MAX_WIDTH_MASK,
                   NULL,
                   GetLastError() & 0xffff,
                   MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                   buffer,
                   sizeof(buffer) / sizeof(WCHAR),
                   NULL);
    WideCharToMultiByte(CP_UTF8, 0, buffer, -1, message, sizeof(message), NULL, NULL);

    _glxInputError(error, "%s: %s", description, message);
}

// Updates key names according to the current keyboard layout
//
void _glxUpdateKeyNamesWin32(void)
{
    int key;
    BYTE state[256] = {0};

    memset(_glx.win32.keynames, 0, sizeof(_glx.win32.keynames));

    for (key = GLX_KEY_SPACE;  key <= GLX_KEY_LAST;  key++)
    {
        UINT vk;
        int scancode, length;
        WCHAR chars[16];

        scancode = _glx.win32.scancodes[key];
        if (scancode == -1)
            continue;

        if (key >= GLX_KEY_KP_0 && key <= GLX_KEY_KP_ADD)
        {
            const UINT vks[] =
            {
                VK_NUMPAD0,  VK_NUMPAD1,  VK_NUMPAD2, VK_NUMPAD3,
                VK_NUMPAD4,  VK_NUMPAD5,  VK_NUMPAD6, VK_NUMPAD7,
                VK_NUMPAD8,  VK_NUMPAD9,  VK_DECIMAL, VK_DIVIDE,
                VK_MULTIPLY, VK_SUBTRACT, VK_ADD
            };

            vk = vks[key - GLX_KEY_KP_0];
        }
        else
            vk = MapVirtualKeyW(scancode, MAPVK_VSC_TO_VK);

        length = ToUnicode(vk, scancode, state,
                           chars, sizeof(chars) / sizeof(WCHAR),
                           0);

        if (length == -1)
        {
            // This is a dead key, so we need a second simulated key press
            // to make it output its own character (usually a diacritic)
            length = ToUnicode(vk, scancode, state,
                               chars, sizeof(chars) / sizeof(WCHAR),
                               0);
        }

        if (length < 1)
            continue;

        WideCharToMultiByte(CP_UTF8, 0, chars, 1,
                            _glx.win32.keynames[key],
                            sizeof(_glx.win32.keynames[key]),
                            NULL, NULL);
    }
}

// Replacement for IsWindowsVersionOrGreater, as we cannot rely on the
// application having a correct embedded manifest
//
BOOL _glxIsWindowsVersionOrGreaterWin32(WORD major, WORD minor, WORD sp)
{
    OSVERSIONINFOEXW osvi = { sizeof(osvi), major, minor, 0, 0, {0}, sp };
    DWORD mask = VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR;
    ULONGLONG cond = VerSetConditionMask(0, VER_MAJORVERSION, VER_GREATER_EQUAL);
    cond = VerSetConditionMask(cond, VER_MINORVERSION, VER_GREATER_EQUAL);
    cond = VerSetConditionMask(cond, VER_SERVICEPACKMAJOR, VER_GREATER_EQUAL);
    // HACK: Use RtlVerifyVersionInfo instead of VerifyVersionInfoW as the
    //       latter lies unless the user knew to embed a non-default manifest
    //       announcing support for Windows 10 via supportedOS GUID
    return RtlVerifyVersionInfo(&osvi, mask, cond) == 0;
}

// Checks whether we are on at least the specified build of Windows 10
//
BOOL _glxIsWindows10BuildOrGreaterWin32(WORD build)
{
    OSVERSIONINFOEXW osvi = { sizeof(osvi), 10, 0, build };
    DWORD mask = VER_MAJORVERSION | VER_MINORVERSION | VER_BUILDNUMBER;
    ULONGLONG cond = VerSetConditionMask(0, VER_MAJORVERSION, VER_GREATER_EQUAL);
    cond = VerSetConditionMask(cond, VER_MINORVERSION, VER_GREATER_EQUAL);
    cond = VerSetConditionMask(cond, VER_BUILDNUMBER, VER_GREATER_EQUAL);
    // HACK: Use RtlVerifyVersionInfo instead of VerifyVersionInfoW as the
    //       latter lies unless the user knew to embed a non-default manifest
    //       announcing support for Windows 10 via supportedOS GUID
    return RtlVerifyVersionInfo(&osvi, mask, cond) == 0;
}

GLXbool _glxConnectWin32(int platformID, _GLXplatform* platform)
{
    const _GLXplatform win32 =
    {
        .platformID = GLX_PLATFORM_WIN32,
        .init = _glxInitWin32,
        .terminate = _glxTerminateWin32,
        .getCursorPos = _glxGetCursorPosWin32,
        .setCursorPos = _glxSetCursorPosWin32,
        .setCursorMode = _glxSetCursorModeWin32,
        .setRawMouseMotion = _glxSetRawMouseMotionWin32,
        .rawMouseMotionSupported = _glxRawMouseMotionSupportedWin32,
        .createCursor = _glxCreateCursorWin32,
        .createStandardCursor = _glxCreateStandardCursorWin32,
        .destroyCursor = _glxDestroyCursorWin32,
        .setCursor = _glxSetCursorWin32,
        .getScancodeName = _glxGetScancodeNameWin32,
        .getKeyScancode = _glxGetKeyScancodeWin32,
        .setClipboardString = _glxSetClipboardStringWin32,
        .getClipboardString = _glxGetClipboardStringWin32,
        .initJoysticks = _glxInitJoysticksWin32,
        .terminateJoysticks = _glxTerminateJoysticksWin32,
        .pollJoystick = _glxPollJoystickWin32,
        .getMappingName = _glxGetMappingNameWin32,
        .updateGamepadGUID = _glxUpdateGamepadGUIDWin32,
        .freeMonitor = _glxFreeMonitorWin32,
        .getMonitorPos = _glxGetMonitorPosWin32,
        .getMonitorContentScale = _glxGetMonitorContentScaleWin32,
        .getMonitorWorkarea = _glxGetMonitorWorkareaWin32,
        .getVideoModes = _glxGetVideoModesWin32,
        .getVideoMode = _glxGetVideoModeWin32,
        .getGammaRamp = _glxGetGammaRampWin32,
        .setGammaRamp = _glxSetGammaRampWin32,
        .createWindow = _glxCreateWindowWin32,
        .destroyWindow = _glxDestroyWindowWin32,
        .setWindowTitle = _glxSetWindowTitleWin32,
        .setWindowIcon = _glxSetWindowIconWin32,
        .getWindowPos = _glxGetWindowPosWin32,
        .setWindowPos = _glxSetWindowPosWin32,
        .getWindowSize = _glxGetWindowSizeWin32,
        .setWindowSize = _glxSetWindowSizeWin32,
        .setWindowSizeLimits = _glxSetWindowSizeLimitsWin32,
        .setWindowAspectRatio = _glxSetWindowAspectRatioWin32,
        .getFramebufferSize = _glxGetFramebufferSizeWin32,
        .getWindowFrameSize = _glxGetWindowFrameSizeWin32,
        .getWindowContentScale = _glxGetWindowContentScaleWin32,
        .iconifyWindow = _glxIconifyWindowWin32,
        .restoreWindow = _glxRestoreWindowWin32,
        .maximizeWindow = _glxMaximizeWindowWin32,
        .showWindow = _glxShowWindowWin32,
        .hideWindow = _glxHideWindowWin32,
        .requestWindowAttention = _glxRequestWindowAttentionWin32,
        .focusWindow = _glxFocusWindowWin32,
        .setWindowMonitor = _glxSetWindowMonitorWin32,
        .windowFocused = _glxWindowFocusedWin32,
        .windowIconified = _glxWindowIconifiedWin32,
        .windowVisible = _glxWindowVisibleWin32,
        .windowMaximized = _glxWindowMaximizedWin32,
        .windowHovered = _glxWindowHoveredWin32,
        .framebufferTransparent = _glxFramebufferTransparentWin32,
        .getWindowOpacity = _glxGetWindowOpacityWin32,
        .setWindowResizable = _glxSetWindowResizableWin32,
        .setWindowDecorated = _glxSetWindowDecoratedWin32,
        .setWindowFloating = _glxSetWindowFloatingWin32,
        .setWindowOpacity = _glxSetWindowOpacityWin32,
        .setWindowMousePassthrough = _glxSetWindowMousePassthroughWin32,
        .pollEvents = _glxPollEventsWin32,
        .waitEvents = _glxWaitEventsWin32,
        .waitEventsTimeout = _glxWaitEventsTimeoutWin32,
        .postEmptyEvent = _glxPostEmptyEventWin32,
        .getEGLPlatform = _glxGetEGLPlatformWin32,
        .getEGLNativeDisplay = _glxGetEGLNativeDisplayWin32,
        .getEGLNativeWindow = _glxGetEGLNativeWindowWin32,
        .getRequiredInstanceExtensions = _glxGetRequiredInstanceExtensionsWin32,
        .getPhysicalDevicePresentationSupport = _glxGetPhysicalDevicePresentationSupportWin32,
        .createWindowSurface = _glxCreateWindowSurfaceWin32
    };

    *platform = win32;
    return GLX_TRUE;
}

int _glxInitWin32(void)
{
    if (!loadLibraries())
        return GLX_FALSE;

    createKeyTables();
    _glxUpdateKeyNamesWin32();

    if (_glxIsWindows10Version1703OrGreaterWin32())
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    else if (IsWindows8Point1OrGreater())
        SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE);
    else
        SetProcessDPIAware();

    if (!createHelperWindow())
        return GLX_FALSE;

    _glxPollMonitorsWin32();
    return GLX_TRUE;
}

void _glxTerminateWin32(void)
{
    if (_glx.win32.blankCursor)
        DestroyIcon((HICON) _glx.win32.blankCursor);

    if (_glx.win32.deviceNotificationHandle)
        UnregisterDeviceNotification(_glx.win32.deviceNotificationHandle);

    if (_glx.win32.helperWindowHandle)
        DestroyWindow(_glx.win32.helperWindowHandle);
    if (_glx.win32.helperWindowClass)
        UnregisterClassW(MAKEINTATOM(_glx.win32.helperWindowClass), _glx.win32.instance);
    if (_glx.win32.mainWindowClass)
        UnregisterClassW(MAKEINTATOM(_glx.win32.mainWindowClass), _glx.win32.instance);

    _glx_free(_glx.win32.clipboardString);
    _glx_free(_glx.win32.rawInput);

    _glxTerminateWGL();
    _glxTerminateEGL();
    _glxTerminateOSMesa();

    _glxPlatformFreeModule(_glx.win32.xinput.instance);
    _glxPlatformFreeModule(_glx.win32.dinput8.instance);
    _glxPlatformFreeModule(_glx.win32.user32.instance);
    _glxPlatformFreeModule(_glx.win32.dwmapi.instance);
    _glxPlatformFreeModule(_glx.win32.shcore.instance);
    _glxPlatformFreeModule(_glx.win32.ntdll.instance);

    memset(&_glx.win32, 0, sizeof(_glx.win32));
}

#endif // _GLX_WIN32

