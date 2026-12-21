//========================================================================
// GLX 3.6 X11 - www.glx.org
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

#if defined(_GLX_X11)

#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stdio.h>
#include <locale.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <assert.h>


// Translate the X11 KeySyms for a key to a GLX key code
// NOTE: This is only used as a fallback, in case the XKB method fails
//       It is layout-dependent and will fail partially on most non-US layouts
//
static int translateKeySyms(const KeySym* keysyms, int width)
{
    if (width > 1)
    {
        switch (keysyms[1])
        {
            case XK_KP_0:           return GLX_KEY_KP_0;
            case XK_KP_1:           return GLX_KEY_KP_1;
            case XK_KP_2:           return GLX_KEY_KP_2;
            case XK_KP_3:           return GLX_KEY_KP_3;
            case XK_KP_4:           return GLX_KEY_KP_4;
            case XK_KP_5:           return GLX_KEY_KP_5;
            case XK_KP_6:           return GLX_KEY_KP_6;
            case XK_KP_7:           return GLX_KEY_KP_7;
            case XK_KP_8:           return GLX_KEY_KP_8;
            case XK_KP_9:           return GLX_KEY_KP_9;
            case XK_KP_Separator:
            case XK_KP_Decimal:     return GLX_KEY_KP_DECIMAL;
            case XK_KP_Equal:       return GLX_KEY_KP_EQUAL;
            case XK_KP_Enter:       return GLX_KEY_KP_ENTER;
            default:                break;
        }
    }

    switch (keysyms[0])
    {
        case XK_Escape:         return GLX_KEY_ESCAPE;
        case XK_Tab:            return GLX_KEY_TAB;
        case XK_Shift_L:        return GLX_KEY_LEFT_SHIFT;
        case XK_Shift_R:        return GLX_KEY_RIGHT_SHIFT;
        case XK_Control_L:      return GLX_KEY_LEFT_CONTROL;
        case XK_Control_R:      return GLX_KEY_RIGHT_CONTROL;
        case XK_Meta_L:
        case XK_Alt_L:          return GLX_KEY_LEFT_ALT;
        case XK_Mode_switch: // Mapped to Alt_R on many keyboards
        case XK_ISO_Level3_Shift: // AltGr on at least some machines
        case XK_Meta_R:
        case XK_Alt_R:          return GLX_KEY_RIGHT_ALT;
        case XK_Super_L:        return GLX_KEY_LEFT_SUPER;
        case XK_Super_R:        return GLX_KEY_RIGHT_SUPER;
        case XK_Menu:           return GLX_KEY_MENU;
        case XK_Num_Lock:       return GLX_KEY_NUM_LOCK;
        case XK_Caps_Lock:      return GLX_KEY_CAPS_LOCK;
        case XK_Print:          return GLX_KEY_PRINT_SCREEN;
        case XK_Scroll_Lock:    return GLX_KEY_SCROLL_LOCK;
        case XK_Pause:          return GLX_KEY_PAUSE;
        case XK_Delete:         return GLX_KEY_DELETE;
        case XK_BackSpace:      return GLX_KEY_BACKSPACE;
        case XK_Return:         return GLX_KEY_ENTER;
        case XK_Home:           return GLX_KEY_HOME;
        case XK_End:            return GLX_KEY_END;
        case XK_Page_Up:        return GLX_KEY_PAGE_UP;
        case XK_Page_Down:      return GLX_KEY_PAGE_DOWN;
        case XK_Insert:         return GLX_KEY_INSERT;
        case XK_Left:           return GLX_KEY_LEFT;
        case XK_Right:          return GLX_KEY_RIGHT;
        case XK_Down:           return GLX_KEY_DOWN;
        case XK_Up:             return GLX_KEY_UP;
        case XK_F1:             return GLX_KEY_F1;
        case XK_F2:             return GLX_KEY_F2;
        case XK_F3:             return GLX_KEY_F3;
        case XK_F4:             return GLX_KEY_F4;
        case XK_F5:             return GLX_KEY_F5;
        case XK_F6:             return GLX_KEY_F6;
        case XK_F7:             return GLX_KEY_F7;
        case XK_F8:             return GLX_KEY_F8;
        case XK_F9:             return GLX_KEY_F9;
        case XK_F10:            return GLX_KEY_F10;
        case XK_F11:            return GLX_KEY_F11;
        case XK_F12:            return GLX_KEY_F12;
        case XK_F13:            return GLX_KEY_F13;
        case XK_F14:            return GLX_KEY_F14;
        case XK_F15:            return GLX_KEY_F15;
        case XK_F16:            return GLX_KEY_F16;
        case XK_F17:            return GLX_KEY_F17;
        case XK_F18:            return GLX_KEY_F18;
        case XK_F19:            return GLX_KEY_F19;
        case XK_F20:            return GLX_KEY_F20;
        case XK_F21:            return GLX_KEY_F21;
        case XK_F22:            return GLX_KEY_F22;
        case XK_F23:            return GLX_KEY_F23;
        case XK_F24:            return GLX_KEY_F24;
        case XK_F25:            return GLX_KEY_F25;

        // Numeric keypad
        case XK_KP_Divide:      return GLX_KEY_KP_DIVIDE;
        case XK_KP_Multiply:    return GLX_KEY_KP_MULTIPLY;
        case XK_KP_Subtract:    return GLX_KEY_KP_SUBTRACT;
        case XK_KP_Add:         return GLX_KEY_KP_ADD;

        // These should have been detected in secondary keysym test above!
        case XK_KP_Insert:      return GLX_KEY_KP_0;
        case XK_KP_End:         return GLX_KEY_KP_1;
        case XK_KP_Down:        return GLX_KEY_KP_2;
        case XK_KP_Page_Down:   return GLX_KEY_KP_3;
        case XK_KP_Left:        return GLX_KEY_KP_4;
        case XK_KP_Right:       return GLX_KEY_KP_6;
        case XK_KP_Home:        return GLX_KEY_KP_7;
        case XK_KP_Up:          return GLX_KEY_KP_8;
        case XK_KP_Page_Up:     return GLX_KEY_KP_9;
        case XK_KP_Delete:      return GLX_KEY_KP_DECIMAL;
        case XK_KP_Equal:       return GLX_KEY_KP_EQUAL;
        case XK_KP_Enter:       return GLX_KEY_KP_ENTER;

        // Last resort: Check for printable keys (should not happen if the XKB
        // extension is available). This will give a layout dependent mapping
        // (which is wrong, and we may miss some keys, especially on non-US
        // keyboards), but it's better than nothing...
        case XK_a:              return GLX_KEY_A;
        case XK_b:              return GLX_KEY_B;
        case XK_c:              return GLX_KEY_C;
        case XK_d:              return GLX_KEY_D;
        case XK_e:              return GLX_KEY_E;
        case XK_f:              return GLX_KEY_F;
        case XK_g:              return GLX_KEY_G;
        case XK_h:              return GLX_KEY_H;
        case XK_i:              return GLX_KEY_I;
        case XK_j:              return GLX_KEY_J;
        case XK_k:              return GLX_KEY_K;
        case XK_l:              return GLX_KEY_L;
        case XK_m:              return GLX_KEY_M;
        case XK_n:              return GLX_KEY_N;
        case XK_o:              return GLX_KEY_O;
        case XK_p:              return GLX_KEY_P;
        case XK_q:              return GLX_KEY_Q;
        case XK_r:              return GLX_KEY_R;
        case XK_s:              return GLX_KEY_S;
        case XK_t:              return GLX_KEY_T;
        case XK_u:              return GLX_KEY_U;
        case XK_v:              return GLX_KEY_V;
        case XK_w:              return GLX_KEY_W;
        case XK_x:              return GLX_KEY_X;
        case XK_y:              return GLX_KEY_Y;
        case XK_z:              return GLX_KEY_Z;
        case XK_1:              return GLX_KEY_1;
        case XK_2:              return GLX_KEY_2;
        case XK_3:              return GLX_KEY_3;
        case XK_4:              return GLX_KEY_4;
        case XK_5:              return GLX_KEY_5;
        case XK_6:              return GLX_KEY_6;
        case XK_7:              return GLX_KEY_7;
        case XK_8:              return GLX_KEY_8;
        case XK_9:              return GLX_KEY_9;
        case XK_0:              return GLX_KEY_0;
        case XK_space:          return GLX_KEY_SPACE;
        case XK_minus:          return GLX_KEY_MINUS;
        case XK_equal:          return GLX_KEY_EQUAL;
        case XK_bracketleft:    return GLX_KEY_LEFT_BRACKET;
        case XK_bracketright:   return GLX_KEY_RIGHT_BRACKET;
        case XK_backslash:      return GLX_KEY_BACKSLASH;
        case XK_semicolon:      return GLX_KEY_SEMICOLON;
        case XK_apostrophe:     return GLX_KEY_APOSTROPHE;
        case XK_grave:          return GLX_KEY_GRAVE_ACCENT;
        case XK_comma:          return GLX_KEY_COMMA;
        case XK_period:         return GLX_KEY_PERIOD;
        case XK_slash:          return GLX_KEY_SLASH;
        case XK_less:           return GLX_KEY_WORLD_1; // At least in some layouts...
        default:                break;
    }

    // No matching translation was found
    return GLX_KEY_UNKNOWN;
}

// Create key code translation tables
//
static void createKeyTables(void)
{
    int scancodeMin, scancodeMax;

    memset(_glx.x11.keycodes, -1, sizeof(_glx.x11.keycodes));
    memset(_glx.x11.scancodes, -1, sizeof(_glx.x11.scancodes));

    if (_glx.x11.xkb.available)
    {
        // Use XKB to determine physical key locations independently of the
        // current keyboard layout

        XkbDescPtr desc = XkbGetMap(_glx.x11.display, 0, XkbUseCoreKbd);
        XkbGetNames(_glx.x11.display, XkbKeyNamesMask | XkbKeyAliasesMask, desc);

        scancodeMin = desc->min_key_code;
        scancodeMax = desc->max_key_code;

        const struct
        {
            int key;
            char* name;
        } keymap[] =
        {
            { GLX_KEY_GRAVE_ACCENT, "TLDE" },
            { GLX_KEY_1, "AE01" },
            { GLX_KEY_2, "AE02" },
            { GLX_KEY_3, "AE03" },
            { GLX_KEY_4, "AE04" },
            { GLX_KEY_5, "AE05" },
            { GLX_KEY_6, "AE06" },
            { GLX_KEY_7, "AE07" },
            { GLX_KEY_8, "AE08" },
            { GLX_KEY_9, "AE09" },
            { GLX_KEY_0, "AE10" },
            { GLX_KEY_MINUS, "AE11" },
            { GLX_KEY_EQUAL, "AE12" },
            { GLX_KEY_Q, "AD01" },
            { GLX_KEY_W, "AD02" },
            { GLX_KEY_E, "AD03" },
            { GLX_KEY_R, "AD04" },
            { GLX_KEY_T, "AD05" },
            { GLX_KEY_Y, "AD06" },
            { GLX_KEY_U, "AD07" },
            { GLX_KEY_I, "AD08" },
            { GLX_KEY_O, "AD09" },
            { GLX_KEY_P, "AD10" },
            { GLX_KEY_LEFT_BRACKET, "AD11" },
            { GLX_KEY_RIGHT_BRACKET, "AD12" },
            { GLX_KEY_A, "AC01" },
            { GLX_KEY_S, "AC02" },
            { GLX_KEY_D, "AC03" },
            { GLX_KEY_F, "AC04" },
            { GLX_KEY_G, "AC05" },
            { GLX_KEY_H, "AC06" },
            { GLX_KEY_J, "AC07" },
            { GLX_KEY_K, "AC08" },
            { GLX_KEY_L, "AC09" },
            { GLX_KEY_SEMICOLON, "AC10" },
            { GLX_KEY_APOSTROPHE, "AC11" },
            { GLX_KEY_Z, "AB01" },
            { GLX_KEY_X, "AB02" },
            { GLX_KEY_C, "AB03" },
            { GLX_KEY_V, "AB04" },
            { GLX_KEY_B, "AB05" },
            { GLX_KEY_N, "AB06" },
            { GLX_KEY_M, "AB07" },
            { GLX_KEY_COMMA, "AB08" },
            { GLX_KEY_PERIOD, "AB09" },
            { GLX_KEY_SLASH, "AB10" },
            { GLX_KEY_BACKSLASH, "BKSL" },
            { GLX_KEY_WORLD_1, "LSGT" },
            { GLX_KEY_SPACE, "SPCE" },
            { GLX_KEY_ESCAPE, "ESC" },
            { GLX_KEY_ENTER, "RTRN" },
            { GLX_KEY_TAB, "TAB" },
            { GLX_KEY_BACKSPACE, "BKSP" },
            { GLX_KEY_INSERT, "INS" },
            { GLX_KEY_DELETE, "DELE" },
            { GLX_KEY_RIGHT, "RGHT" },
            { GLX_KEY_LEFT, "LEFT" },
            { GLX_KEY_DOWN, "DOWN" },
            { GLX_KEY_UP, "UP" },
            { GLX_KEY_PAGE_UP, "PGUP" },
            { GLX_KEY_PAGE_DOWN, "PGDN" },
            { GLX_KEY_HOME, "HOME" },
            { GLX_KEY_END, "END" },
            { GLX_KEY_CAPS_LOCK, "CAPS" },
            { GLX_KEY_SCROLL_LOCK, "SCLK" },
            { GLX_KEY_NUM_LOCK, "NMLK" },
            { GLX_KEY_PRINT_SCREEN, "PRSC" },
            { GLX_KEY_PAUSE, "PAUS" },
            { GLX_KEY_F1, "FK01" },
            { GLX_KEY_F2, "FK02" },
            { GLX_KEY_F3, "FK03" },
            { GLX_KEY_F4, "FK04" },
            { GLX_KEY_F5, "FK05" },
            { GLX_KEY_F6, "FK06" },
            { GLX_KEY_F7, "FK07" },
            { GLX_KEY_F8, "FK08" },
            { GLX_KEY_F9, "FK09" },
            { GLX_KEY_F10, "FK10" },
            { GLX_KEY_F11, "FK11" },
            { GLX_KEY_F12, "FK12" },
            { GLX_KEY_F13, "FK13" },
            { GLX_KEY_F14, "FK14" },
            { GLX_KEY_F15, "FK15" },
            { GLX_KEY_F16, "FK16" },
            { GLX_KEY_F17, "FK17" },
            { GLX_KEY_F18, "FK18" },
            { GLX_KEY_F19, "FK19" },
            { GLX_KEY_F20, "FK20" },
            { GLX_KEY_F21, "FK21" },
            { GLX_KEY_F22, "FK22" },
            { GLX_KEY_F23, "FK23" },
            { GLX_KEY_F24, "FK24" },
            { GLX_KEY_F25, "FK25" },
            { GLX_KEY_KP_0, "KP0" },
            { GLX_KEY_KP_1, "KP1" },
            { GLX_KEY_KP_2, "KP2" },
            { GLX_KEY_KP_3, "KP3" },
            { GLX_KEY_KP_4, "KP4" },
            { GLX_KEY_KP_5, "KP5" },
            { GLX_KEY_KP_6, "KP6" },
            { GLX_KEY_KP_7, "KP7" },
            { GLX_KEY_KP_8, "KP8" },
            { GLX_KEY_KP_9, "KP9" },
            { GLX_KEY_KP_DECIMAL, "KPDL" },
            { GLX_KEY_KP_DIVIDE, "KPDV" },
            { GLX_KEY_KP_MULTIPLY, "KPMU" },
            { GLX_KEY_KP_SUBTRACT, "KPSU" },
            { GLX_KEY_KP_ADD, "KPAD" },
            { GLX_KEY_KP_ENTER, "KPEN" },
            { GLX_KEY_KP_EQUAL, "KPEQ" },
            { GLX_KEY_LEFT_SHIFT, "LFSH" },
            { GLX_KEY_LEFT_CONTROL, "LCTL" },
            { GLX_KEY_LEFT_ALT, "LALT" },
            { GLX_KEY_LEFT_SUPER, "LWIN" },
            { GLX_KEY_RIGHT_SHIFT, "RTSH" },
            { GLX_KEY_RIGHT_CONTROL, "RCTL" },
            { GLX_KEY_RIGHT_ALT, "RALT" },
            { GLX_KEY_RIGHT_ALT, "LVL3" },
            { GLX_KEY_RIGHT_ALT, "MDSW" },
            { GLX_KEY_RIGHT_SUPER, "RWIN" },
            { GLX_KEY_MENU, "MENU" }
        };

        // Find the X11 key code -> GLX key code mapping
        for (int scancode = scancodeMin;  scancode <= scancodeMax;  scancode++)
        {
            int key = GLX_KEY_UNKNOWN;

            // Map the key name to a GLX key code. Note: We use the US
            // keyboard layout. Because function keys aren't mapped correctly
            // when using traditional KeySym translations, they are mapped
            // here instead.
            for (int i = 0;  i < sizeof(keymap) / sizeof(keymap[0]);  i++)
            {
                if (strncmp(desc->names->keys[scancode].name,
                            keymap[i].name,
                            XkbKeyNameLength) == 0)
                {
                    key = keymap[i].key;
                    break;
                }
            }

            // Fall back to key aliases in case the key name did not match
            for (int i = 0;  i < desc->names->num_key_aliases;  i++)
            {
                if (key != GLX_KEY_UNKNOWN)
                    break;

                if (strncmp(desc->names->key_aliases[i].real,
                            desc->names->keys[scancode].name,
                            XkbKeyNameLength) != 0)
                {
                    continue;
                }

                for (int j = 0;  j < sizeof(keymap) / sizeof(keymap[0]);  j++)
                {
                    if (strncmp(desc->names->key_aliases[i].alias,
                                keymap[j].name,
                                XkbKeyNameLength) == 0)
                    {
                        key = keymap[j].key;
                        break;
                    }
                }
            }

            _glx.x11.keycodes[scancode] = key;
        }

        XkbFreeNames(desc, XkbKeyNamesMask, True);
        XkbFreeKeyboard(desc, 0, True);
    }
    else
        XDisplayKeycodes(_glx.x11.display, &scancodeMin, &scancodeMax);

    int width;
    KeySym* keysyms = XGetKeyboardMapping(_glx.x11.display,
                                          scancodeMin,
                                          scancodeMax - scancodeMin + 1,
                                          &width);

    for (int scancode = scancodeMin;  scancode <= scancodeMax;  scancode++)
    {
        // Translate the un-translated key codes using traditional X11 KeySym
        // lookups
        if (_glx.x11.keycodes[scancode] < 0)
        {
            const size_t base = (scancode - scancodeMin) * width;
            _glx.x11.keycodes[scancode] = translateKeySyms(&keysyms[base], width);
        }

        // Store the reverse translation for faster key name lookup
        if (_glx.x11.keycodes[scancode] > 0)
            _glx.x11.scancodes[_glx.x11.keycodes[scancode]] = scancode;
    }

    XFree(keysyms);
}

// Check whether the IM has a usable style
//
static GLXbool hasUsableInputMethodStyle(void)
{
    GLXbool found = GLX_FALSE;
    XIMStyles* styles = NULL;

    if (XGetIMValues(_glx.x11.im, XNQueryInputStyle, &styles, NULL) != NULL)
        return GLX_FALSE;

    for (unsigned int i = 0;  i < styles->count_styles;  i++)
    {
        if (styles->supported_styles[i] == (XIMPreeditNothing | XIMStatusNothing))
        {
            found = GLX_TRUE;
            break;
        }
    }

    XFree(styles);
    return found;
}

static void inputMethodDestroyCallback(XIM im, XPointer clientData, XPointer callData)
{
    _glx.x11.im = NULL;
}

static void inputMethodInstantiateCallback(Display* display,
                                           XPointer clientData,
                                           XPointer callData)
{
    if (_glx.x11.im)
        return;

    _glx.x11.im = XOpenIM(_glx.x11.display, 0, NULL, NULL);
    if (_glx.x11.im)
    {
        if (!hasUsableInputMethodStyle())
        {
            XCloseIM(_glx.x11.im);
            _glx.x11.im = NULL;
        }
    }

    if (_glx.x11.im)
    {
        XIMCallback callback;
        callback.callback = (XIMProc) inputMethodDestroyCallback;
        callback.client_data = NULL;
        XSetIMValues(_glx.x11.im, XNDestroyCallback, &callback, NULL);

        for (_GLXwindow* window = _glx.windowListHead;  window;  window = window->next)
            _glxCreateInputContextX11(window);
    }
}

// Return the atom ID only if it is listed in the specified array
//
static Atom getAtomIfSupported(Atom* supportedAtoms,
                               unsigned long atomCount,
                               const char* atomName)
{
    const Atom atom = XInternAtom(_glx.x11.display, atomName, False);

    for (unsigned long i = 0;  i < atomCount;  i++)
    {
        if (supportedAtoms[i] == atom)
            return atom;
    }

    return None;
}

// Check whether the running window manager is EWMH-compliant
//
static void detectEWMH(void)
{
    // First we read the _NET_SUPPORTING_WM_CHECK property on the root window

    Window* windowFromRoot = NULL;
    if (!_glxGetWindowPropertyX11(_glx.x11.root,
                                   _glx.x11.NET_SUPPORTING_WM_CHECK,
                                   XA_WINDOW,
                                   (unsigned char**) &windowFromRoot))
    {
        return;
    }

    _glxGrabErrorHandlerX11();

    // If it exists, it should be the XID of a top-level window
    // Then we look for the same property on that window

    Window* windowFromChild = NULL;
    if (!_glxGetWindowPropertyX11(*windowFromRoot,
                                   _glx.x11.NET_SUPPORTING_WM_CHECK,
                                   XA_WINDOW,
                                   (unsigned char**) &windowFromChild))
    {
        _glxReleaseErrorHandlerX11();
        XFree(windowFromRoot);
        return;
    }

    _glxReleaseErrorHandlerX11();

    // If the property exists, it should contain the XID of the window

    if (*windowFromRoot != *windowFromChild)
    {
        XFree(windowFromRoot);
        XFree(windowFromChild);
        return;
    }

    XFree(windowFromRoot);
    XFree(windowFromChild);

    // We are now fairly sure that an EWMH-compliant WM is currently running
    // We can now start querying the WM about what features it supports by
    // looking in the _NET_SUPPORTED property on the root window
    // It should contain a list of supported EWMH protocol and state atoms

    Atom* supportedAtoms = NULL;
    const unsigned long atomCount =
        _glxGetWindowPropertyX11(_glx.x11.root,
                                  _glx.x11.NET_SUPPORTED,
                                  XA_ATOM,
                                  (unsigned char**) &supportedAtoms);

    // See which of the atoms we support that are supported by the WM

    _glx.x11.NET_WM_STATE =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_WM_STATE");
    _glx.x11.NET_WM_STATE_ABOVE =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_WM_STATE_ABOVE");
    _glx.x11.NET_WM_STATE_FULLSCREEN =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_WM_STATE_FULLSCREEN");
    _glx.x11.NET_WM_STATE_MAXIMIZED_VERT =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_WM_STATE_MAXIMIZED_VERT");
    _glx.x11.NET_WM_STATE_MAXIMIZED_HORZ =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_WM_STATE_MAXIMIZED_HORZ");
    _glx.x11.NET_WM_STATE_DEMANDS_ATTENTION =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_WM_STATE_DEMANDS_ATTENTION");
    _glx.x11.NET_WM_FULLSCREEN_MONITORS =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_WM_FULLSCREEN_MONITORS");
    _glx.x11.NET_WM_WINDOW_TYPE =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_WM_WINDOW_TYPE");
    _glx.x11.NET_WM_WINDOW_TYPE_NORMAL =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_WM_WINDOW_TYPE_NORMAL");
    _glx.x11.NET_WORKAREA =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_WORKAREA");
    _glx.x11.NET_CURRENT_DESKTOP =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_CURRENT_DESKTOP");
    _glx.x11.NET_ACTIVE_WINDOW =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_ACTIVE_WINDOW");
    _glx.x11.NET_FRAME_EXTENTS =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_FRAME_EXTENTS");
    _glx.x11.NET_REQUEST_FRAME_EXTENTS =
        getAtomIfSupported(supportedAtoms, atomCount, "_NET_REQUEST_FRAME_EXTENTS");

    if (supportedAtoms)
        XFree(supportedAtoms);
}

// Look for and initialize supported X11 extensions
//
static GLXbool initExtensions(void)
{
#if defined(__OpenBSD__) || defined(__NetBSD__)
    _glx.x11.vidmode.handle = _glxPlatformLoadModule("libXxf86vm.so");
#else
    _glx.x11.vidmode.handle = _glxPlatformLoadModule("libXxf86vm.so.1");
#endif
    if (_glx.x11.vidmode.handle)
    {
        _glx.x11.vidmode.QueryExtension = (PFN_XF86VidModeQueryExtension)
            _glxPlatformGetModuleSymbol(_glx.x11.vidmode.handle, "XF86VidModeQueryExtension");
        _glx.x11.vidmode.GetGammaRamp = (PFN_XF86VidModeGetGammaRamp)
            _glxPlatformGetModuleSymbol(_glx.x11.vidmode.handle, "XF86VidModeGetGammaRamp");
        _glx.x11.vidmode.SetGammaRamp = (PFN_XF86VidModeSetGammaRamp)
            _glxPlatformGetModuleSymbol(_glx.x11.vidmode.handle, "XF86VidModeSetGammaRamp");
        _glx.x11.vidmode.GetGammaRampSize = (PFN_XF86VidModeGetGammaRampSize)
            _glxPlatformGetModuleSymbol(_glx.x11.vidmode.handle, "XF86VidModeGetGammaRampSize");

        _glx.x11.vidmode.available =
            XF86VidModeQueryExtension(_glx.x11.display,
                                      &_glx.x11.vidmode.eventBase,
                                      &_glx.x11.vidmode.errorBase);
    }

#if defined(__CYGWIN__)
    _glx.x11.xi.handle = _glxPlatformLoadModule("libXi-6.so");
#elif defined(__OpenBSD__) || defined(__NetBSD__)
    _glx.x11.xi.handle = _glxPlatformLoadModule("libXi.so");
#else
    _glx.x11.xi.handle = _glxPlatformLoadModule("libXi.so.6");
#endif
    if (_glx.x11.xi.handle)
    {
        _glx.x11.xi.QueryVersion = (PFN_XIQueryVersion)
            _glxPlatformGetModuleSymbol(_glx.x11.xi.handle, "XIQueryVersion");
        _glx.x11.xi.SelectEvents = (PFN_XISelectEvents)
            _glxPlatformGetModuleSymbol(_glx.x11.xi.handle, "XISelectEvents");

        if (XQueryExtension(_glx.x11.display,
                            "XInputExtension",
                            &_glx.x11.xi.majorOpcode,
                            &_glx.x11.xi.eventBase,
                            &_glx.x11.xi.errorBase))
        {
            _glx.x11.xi.major = 2;
            _glx.x11.xi.minor = 0;

            if (XIQueryVersion(_glx.x11.display,
                               &_glx.x11.xi.major,
                               &_glx.x11.xi.minor) == Success)
            {
                _glx.x11.xi.available = GLX_TRUE;
            }
        }
    }

#if defined(__CYGWIN__)
    _glx.x11.randr.handle = _glxPlatformLoadModule("libXrandr-2.so");
#elif defined(__OpenBSD__) || defined(__NetBSD__)
    _glx.x11.randr.handle = _glxPlatformLoadModule("libXrandr.so");
#else
    _glx.x11.randr.handle = _glxPlatformLoadModule("libXrandr.so.2");
#endif
    if (_glx.x11.randr.handle)
    {
        _glx.x11.randr.AllocGamma = (PFN_XRRAllocGamma)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRAllocGamma");
        _glx.x11.randr.FreeGamma = (PFN_XRRFreeGamma)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRFreeGamma");
        _glx.x11.randr.FreeCrtcInfo = (PFN_XRRFreeCrtcInfo)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRFreeCrtcInfo");
        _glx.x11.randr.FreeGamma = (PFN_XRRFreeGamma)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRFreeGamma");
        _glx.x11.randr.FreeOutputInfo = (PFN_XRRFreeOutputInfo)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRFreeOutputInfo");
        _glx.x11.randr.FreeScreenResources = (PFN_XRRFreeScreenResources)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRFreeScreenResources");
        _glx.x11.randr.GetCrtcGamma = (PFN_XRRGetCrtcGamma)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRGetCrtcGamma");
        _glx.x11.randr.GetCrtcGammaSize = (PFN_XRRGetCrtcGammaSize)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRGetCrtcGammaSize");
        _glx.x11.randr.GetCrtcInfo = (PFN_XRRGetCrtcInfo)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRGetCrtcInfo");
        _glx.x11.randr.GetOutputInfo = (PFN_XRRGetOutputInfo)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRGetOutputInfo");
        _glx.x11.randr.GetOutputPrimary = (PFN_XRRGetOutputPrimary)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRGetOutputPrimary");
        _glx.x11.randr.GetScreenResourcesCurrent = (PFN_XRRGetScreenResourcesCurrent)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRGetScreenResourcesCurrent");
        _glx.x11.randr.QueryExtension = (PFN_XRRQueryExtension)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRQueryExtension");
        _glx.x11.randr.QueryVersion = (PFN_XRRQueryVersion)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRQueryVersion");
        _glx.x11.randr.SelectInput = (PFN_XRRSelectInput)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRSelectInput");
        _glx.x11.randr.SetCrtcConfig = (PFN_XRRSetCrtcConfig)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRSetCrtcConfig");
        _glx.x11.randr.SetCrtcGamma = (PFN_XRRSetCrtcGamma)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRSetCrtcGamma");
        _glx.x11.randr.UpdateConfiguration = (PFN_XRRUpdateConfiguration)
            _glxPlatformGetModuleSymbol(_glx.x11.randr.handle, "XRRUpdateConfiguration");

        if (XRRQueryExtension(_glx.x11.display,
                              &_glx.x11.randr.eventBase,
                              &_glx.x11.randr.errorBase))
        {
            if (XRRQueryVersion(_glx.x11.display,
                                &_glx.x11.randr.major,
                                &_glx.x11.randr.minor))
            {
                // The GLX RandR path requires at least version 1.3
                if (_glx.x11.randr.major > 1 || _glx.x11.randr.minor >= 3)
                    _glx.x11.randr.available = GLX_TRUE;
            }
            else
            {
                _glxInputError(GLX_PLATFORM_ERROR,
                                "X11: Failed to query RandR version");
            }
        }
    }

    if (_glx.x11.randr.available)
    {
        XRRScreenResources* sr = XRRGetScreenResourcesCurrent(_glx.x11.display,
                                                              _glx.x11.root);

        if (!sr->ncrtc || !XRRGetCrtcGammaSize(_glx.x11.display, sr->crtcs[0]))
        {
            // This is likely an older Nvidia driver with broken gamma support
            // Flag it as useless and fall back to xf86vm gamma, if available
            _glx.x11.randr.gammaBroken = GLX_TRUE;
        }

        if (!sr->ncrtc)
        {
            // A system without CRTCs is likely a system with broken RandR
            // Disable the RandR monitor path and fall back to core functions
            _glx.x11.randr.monitorBroken = GLX_TRUE;
        }

        XRRFreeScreenResources(sr);
    }

    if (_glx.x11.randr.available && !_glx.x11.randr.monitorBroken)
    {
        XRRSelectInput(_glx.x11.display, _glx.x11.root,
                       RROutputChangeNotifyMask);
    }

#if defined(__CYGWIN__)
    _glx.x11.xcursor.handle = _glxPlatformLoadModule("libXcursor-1.so");
#elif defined(__OpenBSD__) || defined(__NetBSD__)
    _glx.x11.xcursor.handle = _glxPlatformLoadModule("libXcursor.so");
#else
    _glx.x11.xcursor.handle = _glxPlatformLoadModule("libXcursor.so.1");
#endif
    if (_glx.x11.xcursor.handle)
    {
        _glx.x11.xcursor.ImageCreate = (PFN_XcursorImageCreate)
            _glxPlatformGetModuleSymbol(_glx.x11.xcursor.handle, "XcursorImageCreate");
        _glx.x11.xcursor.ImageDestroy = (PFN_XcursorImageDestroy)
            _glxPlatformGetModuleSymbol(_glx.x11.xcursor.handle, "XcursorImageDestroy");
        _glx.x11.xcursor.ImageLoadCursor = (PFN_XcursorImageLoadCursor)
            _glxPlatformGetModuleSymbol(_glx.x11.xcursor.handle, "XcursorImageLoadCursor");
        _glx.x11.xcursor.GetTheme = (PFN_XcursorGetTheme)
            _glxPlatformGetModuleSymbol(_glx.x11.xcursor.handle, "XcursorGetTheme");
        _glx.x11.xcursor.GetDefaultSize = (PFN_XcursorGetDefaultSize)
            _glxPlatformGetModuleSymbol(_glx.x11.xcursor.handle, "XcursorGetDefaultSize");
        _glx.x11.xcursor.LibraryLoadImage = (PFN_XcursorLibraryLoadImage)
            _glxPlatformGetModuleSymbol(_glx.x11.xcursor.handle, "XcursorLibraryLoadImage");
    }

#if defined(__CYGWIN__)
    _glx.x11.xinerama.handle = _glxPlatformLoadModule("libXinerama-1.so");
#elif defined(__OpenBSD__) || defined(__NetBSD__)
    _glx.x11.xinerama.handle = _glxPlatformLoadModule("libXinerama.so");
#else
    _glx.x11.xinerama.handle = _glxPlatformLoadModule("libXinerama.so.1");
#endif
    if (_glx.x11.xinerama.handle)
    {
        _glx.x11.xinerama.IsActive = (PFN_XineramaIsActive)
            _glxPlatformGetModuleSymbol(_glx.x11.xinerama.handle, "XineramaIsActive");
        _glx.x11.xinerama.QueryExtension = (PFN_XineramaQueryExtension)
            _glxPlatformGetModuleSymbol(_glx.x11.xinerama.handle, "XineramaQueryExtension");
        _glx.x11.xinerama.QueryScreens = (PFN_XineramaQueryScreens)
            _glxPlatformGetModuleSymbol(_glx.x11.xinerama.handle, "XineramaQueryScreens");

        if (XineramaQueryExtension(_glx.x11.display,
                                   &_glx.x11.xinerama.major,
                                   &_glx.x11.xinerama.minor))
        {
            if (XineramaIsActive(_glx.x11.display))
                _glx.x11.xinerama.available = GLX_TRUE;
        }
    }

    _glx.x11.xkb.major = 1;
    _glx.x11.xkb.minor = 0;
    _glx.x11.xkb.available =
        XkbQueryExtension(_glx.x11.display,
                          &_glx.x11.xkb.majorOpcode,
                          &_glx.x11.xkb.eventBase,
                          &_glx.x11.xkb.errorBase,
                          &_glx.x11.xkb.major,
                          &_glx.x11.xkb.minor);

    if (_glx.x11.xkb.available)
    {
        Bool supported;

        if (XkbSetDetectableAutoRepeat(_glx.x11.display, True, &supported))
        {
            if (supported)
                _glx.x11.xkb.detectable = GLX_TRUE;
        }

        XkbStateRec state;
        if (XkbGetState(_glx.x11.display, XkbUseCoreKbd, &state) == Success)
            _glx.x11.xkb.group = (unsigned int)state.group;

        XkbSelectEventDetails(_glx.x11.display, XkbUseCoreKbd, XkbStateNotify,
                              XkbGroupStateMask, XkbGroupStateMask);
    }

    if (_glx.hints.init.x11.xcbVulkanSurface)
    {
#if defined(__CYGWIN__)
        _glx.x11.x11xcb.handle = _glxPlatformLoadModule("libX11-xcb-1.so");
#elif defined(__OpenBSD__) || defined(__NetBSD__)
        _glx.x11.x11xcb.handle = _glxPlatformLoadModule("libX11-xcb.so");
#else
        _glx.x11.x11xcb.handle = _glxPlatformLoadModule("libX11-xcb.so.1");
#endif
    }

    if (_glx.x11.x11xcb.handle)
    {
        _glx.x11.x11xcb.GetXCBConnection = (PFN_XGetXCBConnection)
            _glxPlatformGetModuleSymbol(_glx.x11.x11xcb.handle, "XGetXCBConnection");
    }

#if defined(__CYGWIN__)
    _glx.x11.xrender.handle = _glxPlatformLoadModule("libXrender-1.so");
#elif defined(__OpenBSD__) || defined(__NetBSD__)
    _glx.x11.xrender.handle = _glxPlatformLoadModule("libXrender.so");
#else
    _glx.x11.xrender.handle = _glxPlatformLoadModule("libXrender.so.1");
#endif
    if (_glx.x11.xrender.handle)
    {
        _glx.x11.xrender.QueryExtension = (PFN_XRenderQueryExtension)
            _glxPlatformGetModuleSymbol(_glx.x11.xrender.handle, "XRenderQueryExtension");
        _glx.x11.xrender.QueryVersion = (PFN_XRenderQueryVersion)
            _glxPlatformGetModuleSymbol(_glx.x11.xrender.handle, "XRenderQueryVersion");
        _glx.x11.xrender.FindVisualFormat = (PFN_XRenderFindVisualFormat)
            _glxPlatformGetModuleSymbol(_glx.x11.xrender.handle, "XRenderFindVisualFormat");

        if (XRenderQueryExtension(_glx.x11.display,
                                  &_glx.x11.xrender.errorBase,
                                  &_glx.x11.xrender.eventBase))
        {
            if (XRenderQueryVersion(_glx.x11.display,
                                    &_glx.x11.xrender.major,
                                    &_glx.x11.xrender.minor))
            {
                _glx.x11.xrender.available = GLX_TRUE;
            }
        }
    }

#if defined(__CYGWIN__)
    _glx.x11.xshape.handle = _glxPlatformLoadModule("libXext-6.so");
#elif defined(__OpenBSD__) || defined(__NetBSD__)
    _glx.x11.xshape.handle = _glxPlatformLoadModule("libXext.so");
#else
    _glx.x11.xshape.handle = _glxPlatformLoadModule("libXext.so.6");
#endif
    if (_glx.x11.xshape.handle)
    {
        _glx.x11.xshape.QueryExtension = (PFN_XShapeQueryExtension)
            _glxPlatformGetModuleSymbol(_glx.x11.xshape.handle, "XShapeQueryExtension");
        _glx.x11.xshape.ShapeCombineRegion = (PFN_XShapeCombineRegion)
            _glxPlatformGetModuleSymbol(_glx.x11.xshape.handle, "XShapeCombineRegion");
        _glx.x11.xshape.QueryVersion = (PFN_XShapeQueryVersion)
            _glxPlatformGetModuleSymbol(_glx.x11.xshape.handle, "XShapeQueryVersion");
        _glx.x11.xshape.ShapeCombineMask = (PFN_XShapeCombineMask)
            _glxPlatformGetModuleSymbol(_glx.x11.xshape.handle, "XShapeCombineMask");

        if (XShapeQueryExtension(_glx.x11.display,
            &_glx.x11.xshape.errorBase,
            &_glx.x11.xshape.eventBase))
        {
            if (XShapeQueryVersion(_glx.x11.display,
                &_glx.x11.xshape.major,
                &_glx.x11.xshape.minor))
            {
                _glx.x11.xshape.available = GLX_TRUE;
            }
        }
    }

    // Update the key code LUT
    // FIXME: We should listen to XkbMapNotify events to track changes to
    // the keyboard mapping.
    createKeyTables();

    // String format atoms
    _glx.x11.NULL_ = XInternAtom(_glx.x11.display, "NULL", False);
    _glx.x11.UTF8_STRING = XInternAtom(_glx.x11.display, "UTF8_STRING", False);
    _glx.x11.ATOM_PAIR = XInternAtom(_glx.x11.display, "ATOM_PAIR", False);

    // Custom selection property atom
    _glx.x11.GLX_SELECTION =
        XInternAtom(_glx.x11.display, "GLX_SELECTION", False);

    // ICCCM standard clipboard atoms
    _glx.x11.TARGETS = XInternAtom(_glx.x11.display, "TARGETS", False);
    _glx.x11.MULTIPLE = XInternAtom(_glx.x11.display, "MULTIPLE", False);
    _glx.x11.PRIMARY = XInternAtom(_glx.x11.display, "PRIMARY", False);
    _glx.x11.INCR = XInternAtom(_glx.x11.display, "INCR", False);
    _glx.x11.CLIPBOARD = XInternAtom(_glx.x11.display, "CLIPBOARD", False);

    // Clipboard manager atoms
    _glx.x11.CLIPBOARD_MANAGER =
        XInternAtom(_glx.x11.display, "CLIPBOARD_MANAGER", False);
    _glx.x11.SAVE_TARGETS =
        XInternAtom(_glx.x11.display, "SAVE_TARGETS", False);

    // Xdnd (drag and drop) atoms
    _glx.x11.XdndAware = XInternAtom(_glx.x11.display, "XdndAware", False);
    _glx.x11.XdndEnter = XInternAtom(_glx.x11.display, "XdndEnter", False);
    _glx.x11.XdndPosition = XInternAtom(_glx.x11.display, "XdndPosition", False);
    _glx.x11.XdndStatus = XInternAtom(_glx.x11.display, "XdndStatus", False);
    _glx.x11.XdndActionCopy = XInternAtom(_glx.x11.display, "XdndActionCopy", False);
    _glx.x11.XdndDrop = XInternAtom(_glx.x11.display, "XdndDrop", False);
    _glx.x11.XdndFinished = XInternAtom(_glx.x11.display, "XdndFinished", False);
    _glx.x11.XdndSelection = XInternAtom(_glx.x11.display, "XdndSelection", False);
    _glx.x11.XdndTypeList = XInternAtom(_glx.x11.display, "XdndTypeList", False);
    _glx.x11.text_uri_list = XInternAtom(_glx.x11.display, "text/uri-list", False);

    // ICCCM, EWMH and Motif window property atoms
    // These can be set safely even without WM support
    // The EWMH atoms that require WM support are handled in detectEWMH
    _glx.x11.WM_PROTOCOLS =
        XInternAtom(_glx.x11.display, "WM_PROTOCOLS", False);
    _glx.x11.WM_STATE =
        XInternAtom(_glx.x11.display, "WM_STATE", False);
    _glx.x11.WM_DELETE_WINDOW =
        XInternAtom(_glx.x11.display, "WM_DELETE_WINDOW", False);
    _glx.x11.NET_SUPPORTED =
        XInternAtom(_glx.x11.display, "_NET_SUPPORTED", False);
    _glx.x11.NET_SUPPORTING_WM_CHECK =
        XInternAtom(_glx.x11.display, "_NET_SUPPORTING_WM_CHECK", False);
    _glx.x11.NET_WM_ICON =
        XInternAtom(_glx.x11.display, "_NET_WM_ICON", False);
    _glx.x11.NET_WM_PING =
        XInternAtom(_glx.x11.display, "_NET_WM_PING", False);
    _glx.x11.NET_WM_PID =
        XInternAtom(_glx.x11.display, "_NET_WM_PID", False);
    _glx.x11.NET_WM_NAME =
        XInternAtom(_glx.x11.display, "_NET_WM_NAME", False);
    _glx.x11.NET_WM_ICON_NAME =
        XInternAtom(_glx.x11.display, "_NET_WM_ICON_NAME", False);
    _glx.x11.NET_WM_BYPASS_COMPOSITOR =
        XInternAtom(_glx.x11.display, "_NET_WM_BYPASS_COMPOSITOR", False);
    _glx.x11.NET_WM_WINDOW_OPACITY =
        XInternAtom(_glx.x11.display, "_NET_WM_WINDOW_OPACITY", False);
    _glx.x11.MOTIF_WM_HINTS =
        XInternAtom(_glx.x11.display, "_MOTIF_WM_HINTS", False);

    // The compositing manager selection name contains the screen number
    {
        char name[32];
        snprintf(name, sizeof(name), "_NET_WM_CM_S%u", _glx.x11.screen);
        _glx.x11.NET_WM_CM_Sx = XInternAtom(_glx.x11.display, name, False);
    }

    // Detect whether an EWMH-conformant window manager is running
    detectEWMH();

    return GLX_TRUE;
}

// Retrieve system content scale via folklore heuristics
//
static void getSystemContentScale(float* xscale, float* yscale)
{
    // Start by assuming the default X11 DPI
    // NOTE: Some desktop environments (KDE) may remove the Xft.dpi field when it
    //       would be set to 96, so assume that is the case if we cannot find it
    float xdpi = 96.f, ydpi = 96.f;

    // NOTE: Basing the scale on Xft.dpi where available should provide the most
    //       consistent user experience (matches Qt, Gtk, etc), although not
    //       always the most accurate one
    char* rms = XResourceManagerString(_glx.x11.display);
    if (rms)
    {
        XrmDatabase db = XrmGetStringDatabase(rms);
        if (db)
        {
            XrmValue value;
            char* type = NULL;

            if (XrmGetResource(db, "Xft.dpi", "Xft.Dpi", &type, &value))
            {
                if (type && strcmp(type, "String") == 0)
                    xdpi = ydpi = atof(value.addr);
            }

            XrmDestroyDatabase(db);
        }
    }

    *xscale = xdpi / 96.f;
    *yscale = ydpi / 96.f;
}

// Create a blank cursor for hidden and disabled cursor modes
//
static Cursor createHiddenCursor(void)
{
    unsigned char pixels[16 * 16 * 4] = { 0 };
    GLXimage image = { 16, 16, pixels };
    return _glxCreateNativeCursorX11(&image, 0, 0);
}

// Create a helper window for IPC
//
static Window createHelperWindow(void)
{
    XSetWindowAttributes wa;
    wa.event_mask = PropertyChangeMask;

    return XCreateWindow(_glx.x11.display, _glx.x11.root,
                         0, 0, 1, 1, 0, 0,
                         InputOnly,
                         DefaultVisual(_glx.x11.display, _glx.x11.screen),
                         CWEventMask, &wa);
}

// Create the pipe for empty events without assumuing the OS has pipe2(2)
//
static GLXbool createEmptyEventPipe(void)
{
    if (pipe(_glx.x11.emptyEventPipe) != 0)
    {
        _glxInputError(GLX_PLATFORM_ERROR,
                        "X11: Failed to create empty event pipe: %s",
                        strerror(errno));
        return GLX_FALSE;
    }

    for (int i = 0; i < 2; i++)
    {
        const int sf = fcntl(_glx.x11.emptyEventPipe[i], F_GETFL, 0);
        const int df = fcntl(_glx.x11.emptyEventPipe[i], F_GETFD, 0);

        if (sf == -1 || df == -1 ||
            fcntl(_glx.x11.emptyEventPipe[i], F_SETFL, sf | O_NONBLOCK) == -1 ||
            fcntl(_glx.x11.emptyEventPipe[i], F_SETFD, df | FD_CLOEXEC) == -1)
        {
            _glxInputError(GLX_PLATFORM_ERROR,
                            "X11: Failed to set flags for empty event pipe: %s",
                            strerror(errno));
            return GLX_FALSE;
        }
    }

    return GLX_TRUE;
}

// X error handler
//
static int errorHandler(Display *display, XErrorEvent* event)
{
    if (_glx.x11.display != display)
        return 0;

    _glx.x11.errorCode = event->error_code;
    return 0;
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX internal API                      //////
//////////////////////////////////////////////////////////////////////////

// Sets the X error handler callback
//
void _glxGrabErrorHandlerX11(void)
{
    assert(_glx.x11.errorHandler == NULL);
    _glx.x11.errorCode = Success;
    _glx.x11.errorHandler = XSetErrorHandler(errorHandler);
}

// Clears the X error handler callback
//
void _glxReleaseErrorHandlerX11(void)
{
    // Synchronize to make sure all commands are processed
    XSync(_glx.x11.display, False);
    XSetErrorHandler(_glx.x11.errorHandler);
    _glx.x11.errorHandler = NULL;
}

// Reports the specified error, appending information about the last X error
//
void _glxInputErrorX11(int error, const char* message)
{
    char buffer[_GLX_MESSAGE_SIZE];
    XGetErrorText(_glx.x11.display, _glx.x11.errorCode,
                  buffer, sizeof(buffer));

    _glxInputError(error, "%s: %s", message, buffer);
}

// Creates a native cursor object from the specified image and hotspot
//
Cursor _glxCreateNativeCursorX11(const GLXimage* image, int xhot, int yhot)
{
    Cursor cursor;

    if (!_glx.x11.xcursor.handle)
        return None;

    XcursorImage* native = XcursorImageCreate(image->width, image->height);
    if (native == NULL)
        return None;

    native->xhot = xhot;
    native->yhot = yhot;

    unsigned char* source = (unsigned char*) image->pixels;
    XcursorPixel* target = native->pixels;

    for (int i = 0;  i < image->width * image->height;  i++, target++, source += 4)
    {
        unsigned int alpha = source[3];

        *target = (alpha << 24) |
                  ((unsigned char) ((source[0] * alpha) / 255) << 16) |
                  ((unsigned char) ((source[1] * alpha) / 255) <<  8) |
                  ((unsigned char) ((source[2] * alpha) / 255) <<  0);
    }

    cursor = XcursorImageLoadCursor(_glx.x11.display, native);
    XcursorImageDestroy(native);

    return cursor;
}


//////////////////////////////////////////////////////////////////////////
//////                       GLX platform API                      //////
//////////////////////////////////////////////////////////////////////////

GLXbool _glxConnectX11(int platformID, _GLXplatform* platform)
{
    const _GLXplatform x11 =
    {
        .platformID = GLX_PLATFORM_X11,
        .init = _glxInitX11,
        .terminate = _glxTerminateX11,
        .getCursorPos = _glxGetCursorPosX11,
        .setCursorPos = _glxSetCursorPosX11,
        .setCursorMode = _glxSetCursorModeX11,
        .setRawMouseMotion = _glxSetRawMouseMotionX11,
        .rawMouseMotionSupported = _glxRawMouseMotionSupportedX11,
        .createCursor = _glxCreateCursorX11,
        .createStandardCursor = _glxCreateStandardCursorX11,
        .destroyCursor = _glxDestroyCursorX11,
        .setCursor = _glxSetCursorX11,
        .getScancodeName = _glxGetScancodeNameX11,
        .getKeyScancode = _glxGetKeyScancodeX11,
        .setClipboardString = _glxSetClipboardStringX11,
        .getClipboardString = _glxGetClipboardStringX11,
#if defined(GLX_BUILD_LINUX_JOYSTICK)
        .initJoysticks = _glxInitJoysticksLinux,
        .terminateJoysticks = _glxTerminateJoysticksLinux,
        .pollJoystick = _glxPollJoystickLinux,
        .getMappingName = _glxGetMappingNameLinux,
        .updateGamepadGUID = _glxUpdateGamepadGUIDLinux,
#else
        .initJoysticks = _glxInitJoysticksNull,
        .terminateJoysticks = _glxTerminateJoysticksNull,
        .pollJoystick = _glxPollJoystickNull,
        .getMappingName = _glxGetMappingNameNull,
        .updateGamepadGUID = _glxUpdateGamepadGUIDNull,
#endif
        .freeMonitor = _glxFreeMonitorX11,
        .getMonitorPos = _glxGetMonitorPosX11,
        .getMonitorContentScale = _glxGetMonitorContentScaleX11,
        .getMonitorWorkarea = _glxGetMonitorWorkareaX11,
        .getVideoModes = _glxGetVideoModesX11,
        .getVideoMode = _glxGetVideoModeX11,
        .getGammaRamp = _glxGetGammaRampX11,
        .setGammaRamp = _glxSetGammaRampX11,
        .createWindow = _glxCreateWindowX11,
        .destroyWindow = _glxDestroyWindowX11,
        .setWindowTitle = _glxSetWindowTitleX11,
        .setWindowIcon = _glxSetWindowIconX11,
        .getWindowPos = _glxGetWindowPosX11,
        .setWindowPos = _glxSetWindowPosX11,
        .getWindowSize = _glxGetWindowSizeX11,
        .setWindowSize = _glxSetWindowSizeX11,
        .setWindowSizeLimits = _glxSetWindowSizeLimitsX11,
        .setWindowAspectRatio = _glxSetWindowAspectRatioX11,
        .getFramebufferSize = _glxGetFramebufferSizeX11,
        .getWindowFrameSize = _glxGetWindowFrameSizeX11,
        .getWindowContentScale = _glxGetWindowContentScaleX11,
        .iconifyWindow = _glxIconifyWindowX11,
        .restoreWindow = _glxRestoreWindowX11,
        .maximizeWindow = _glxMaximizeWindowX11,
        .showWindow = _glxShowWindowX11,
        .hideWindow = _glxHideWindowX11,
        .requestWindowAttention = _glxRequestWindowAttentionX11,
        .focusWindow = _glxFocusWindowX11,
        .setWindowMonitor = _glxSetWindowMonitorX11,
        .windowFocused = _glxWindowFocusedX11,
        .windowIconified = _glxWindowIconifiedX11,
        .windowVisible = _glxWindowVisibleX11,
        .windowMaximized = _glxWindowMaximizedX11,
        .windowHovered = _glxWindowHoveredX11,
        .framebufferTransparent = _glxFramebufferTransparentX11,
        .getWindowOpacity = _glxGetWindowOpacityX11,
        .setWindowResizable = _glxSetWindowResizableX11,
        .setWindowDecorated = _glxSetWindowDecoratedX11,
        .setWindowFloating = _glxSetWindowFloatingX11,
        .setWindowOpacity = _glxSetWindowOpacityX11,
        .setWindowMousePassthrough = _glxSetWindowMousePassthroughX11,
        .pollEvents = _glxPollEventsX11,
        .waitEvents = _glxWaitEventsX11,
        .waitEventsTimeout = _glxWaitEventsTimeoutX11,
        .postEmptyEvent = _glxPostEmptyEventX11,
        .getEGLPlatform = _glxGetEGLPlatformX11,
        .getEGLNativeDisplay = _glxGetEGLNativeDisplayX11,
        .getEGLNativeWindow = _glxGetEGLNativeWindowX11,
        .getRequiredInstanceExtensions = _glxGetRequiredInstanceExtensionsX11,
        .getPhysicalDevicePresentationSupport = _glxGetPhysicalDevicePresentationSupportX11,
        .createWindowSurface = _glxCreateWindowSurfaceX11
    };

    // HACK: If the application has left the locale as "C" then both wide
    //       character text input and explicit UTF-8 input via XIM will break
    //       This sets the CTYPE part of the current locale from the environment
    //       in the hope that it is set to something more sane than "C"
    if (strcmp(setlocale(LC_CTYPE, NULL), "C") == 0)
        setlocale(LC_CTYPE, "");

#if defined(__CYGWIN__)
    void* module = _glxPlatformLoadModule("libX11-6.so");
#elif defined(__OpenBSD__) || defined(__NetBSD__)
    void* module = _glxPlatformLoadModule("libX11.so");
#else
    void* module = _glxPlatformLoadModule("libX11.so.6");
#endif
    if (!module)
    {
        if (platformID == GLX_PLATFORM_X11)
            _glxInputError(GLX_PLATFORM_ERROR, "X11: Failed to load Xlib");

        return GLX_FALSE;
    }

    PFN_XInitThreads XInitThreads = (PFN_XInitThreads)
        _glxPlatformGetModuleSymbol(module, "XInitThreads");
    PFN_XrmInitialize XrmInitialize = (PFN_XrmInitialize)
        _glxPlatformGetModuleSymbol(module, "XrmInitialize");
    PFN_XOpenDisplay XOpenDisplay = (PFN_XOpenDisplay)
        _glxPlatformGetModuleSymbol(module, "XOpenDisplay");
    if (!XInitThreads || !XrmInitialize || !XOpenDisplay)
    {
        if (platformID == GLX_PLATFORM_X11)
            _glxInputError(GLX_PLATFORM_ERROR, "X11: Failed to load Xlib entry point");

        _glxPlatformFreeModule(module);
        return GLX_FALSE;
    }

    XInitThreads();
    XrmInitialize();

    Display* display = XOpenDisplay(NULL);
    if (!display)
    {
        if (platformID == GLX_PLATFORM_X11)
        {
            const char* name = getenv("DISPLAY");
            if (name)
            {
                _glxInputError(GLX_PLATFORM_UNAVAILABLE,
                                "X11: Failed to open display %s", name);
            }
            else
            {
                _glxInputError(GLX_PLATFORM_UNAVAILABLE,
                                "X11: The DISPLAY environment variable is missing");
            }
        }

        _glxPlatformFreeModule(module);
        return GLX_FALSE;
    }

    _glx.x11.display = display;
    _glx.x11.xlib.handle = module;

    *platform = x11;
    return GLX_TRUE;
}

int _glxInitX11(void)
{
    _glx.x11.xlib.AllocClassHint = (PFN_XAllocClassHint)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XAllocClassHint");
    _glx.x11.xlib.AllocSizeHints = (PFN_XAllocSizeHints)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XAllocSizeHints");
    _glx.x11.xlib.AllocWMHints = (PFN_XAllocWMHints)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XAllocWMHints");
    _glx.x11.xlib.ChangeProperty = (PFN_XChangeProperty)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XChangeProperty");
    _glx.x11.xlib.ChangeWindowAttributes = (PFN_XChangeWindowAttributes)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XChangeWindowAttributes");
    _glx.x11.xlib.CheckIfEvent = (PFN_XCheckIfEvent)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XCheckIfEvent");
    _glx.x11.xlib.CheckTypedWindowEvent = (PFN_XCheckTypedWindowEvent)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XCheckTypedWindowEvent");
    _glx.x11.xlib.CloseDisplay = (PFN_XCloseDisplay)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XCloseDisplay");
    _glx.x11.xlib.CloseIM = (PFN_XCloseIM)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XCloseIM");
    _glx.x11.xlib.ConvertSelection = (PFN_XConvertSelection)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XConvertSelection");
    _glx.x11.xlib.CreateColormap = (PFN_XCreateColormap)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XCreateColormap");
    _glx.x11.xlib.CreateFontCursor = (PFN_XCreateFontCursor)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XCreateFontCursor");
    _glx.x11.xlib.CreateIC = (PFN_XCreateIC)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XCreateIC");
    _glx.x11.xlib.CreateRegion = (PFN_XCreateRegion)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XCreateRegion");
    _glx.x11.xlib.CreateWindow = (PFN_XCreateWindow)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XCreateWindow");
    _glx.x11.xlib.DefineCursor = (PFN_XDefineCursor)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XDefineCursor");
    _glx.x11.xlib.DeleteContext = (PFN_XDeleteContext)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XDeleteContext");
    _glx.x11.xlib.DeleteProperty = (PFN_XDeleteProperty)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XDeleteProperty");
    _glx.x11.xlib.DestroyIC = (PFN_XDestroyIC)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XDestroyIC");
    _glx.x11.xlib.DestroyRegion = (PFN_XDestroyRegion)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XDestroyRegion");
    _glx.x11.xlib.DestroyWindow = (PFN_XDestroyWindow)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XDestroyWindow");
    _glx.x11.xlib.DisplayKeycodes = (PFN_XDisplayKeycodes)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XDisplayKeycodes");
    _glx.x11.xlib.EventsQueued = (PFN_XEventsQueued)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XEventsQueued");
    _glx.x11.xlib.FilterEvent = (PFN_XFilterEvent)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XFilterEvent");
    _glx.x11.xlib.FindContext = (PFN_XFindContext)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XFindContext");
    _glx.x11.xlib.Flush = (PFN_XFlush)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XFlush");
    _glx.x11.xlib.Free = (PFN_XFree)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XFree");
    _glx.x11.xlib.FreeColormap = (PFN_XFreeColormap)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XFreeColormap");
    _glx.x11.xlib.FreeCursor = (PFN_XFreeCursor)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XFreeCursor");
    _glx.x11.xlib.FreeEventData = (PFN_XFreeEventData)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XFreeEventData");
    _glx.x11.xlib.GetErrorText = (PFN_XGetErrorText)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGetErrorText");
    _glx.x11.xlib.GetEventData = (PFN_XGetEventData)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGetEventData");
    _glx.x11.xlib.GetICValues = (PFN_XGetICValues)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGetICValues");
    _glx.x11.xlib.GetIMValues = (PFN_XGetIMValues)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGetIMValues");
    _glx.x11.xlib.GetInputFocus = (PFN_XGetInputFocus)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGetInputFocus");
    _glx.x11.xlib.GetKeyboardMapping = (PFN_XGetKeyboardMapping)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGetKeyboardMapping");
    _glx.x11.xlib.GetScreenSaver = (PFN_XGetScreenSaver)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGetScreenSaver");
    _glx.x11.xlib.GetSelectionOwner = (PFN_XGetSelectionOwner)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGetSelectionOwner");
    _glx.x11.xlib.GetVisualInfo = (PFN_XGetVisualInfo)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGetVisualInfo");
    _glx.x11.xlib.GetWMNormalHints = (PFN_XGetWMNormalHints)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGetWMNormalHints");
    _glx.x11.xlib.GetWindowAttributes = (PFN_XGetWindowAttributes)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGetWindowAttributes");
    _glx.x11.xlib.GetWindowProperty = (PFN_XGetWindowProperty)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGetWindowProperty");
    _glx.x11.xlib.GrabPointer = (PFN_XGrabPointer)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XGrabPointer");
    _glx.x11.xlib.IconifyWindow = (PFN_XIconifyWindow)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XIconifyWindow");
    _glx.x11.xlib.InternAtom = (PFN_XInternAtom)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XInternAtom");
    _glx.x11.xlib.LookupString = (PFN_XLookupString)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XLookupString");
    _glx.x11.xlib.MapRaised = (PFN_XMapRaised)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XMapRaised");
    _glx.x11.xlib.MapWindow = (PFN_XMapWindow)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XMapWindow");
    _glx.x11.xlib.MoveResizeWindow = (PFN_XMoveResizeWindow)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XMoveResizeWindow");
    _glx.x11.xlib.MoveWindow = (PFN_XMoveWindow)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XMoveWindow");
    _glx.x11.xlib.NextEvent = (PFN_XNextEvent)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XNextEvent");
    _glx.x11.xlib.OpenIM = (PFN_XOpenIM)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XOpenIM");
    _glx.x11.xlib.PeekEvent = (PFN_XPeekEvent)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XPeekEvent");
    _glx.x11.xlib.Pending = (PFN_XPending)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XPending");
    _glx.x11.xlib.QueryExtension = (PFN_XQueryExtension)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XQueryExtension");
    _glx.x11.xlib.QueryPointer = (PFN_XQueryPointer)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XQueryPointer");
    _glx.x11.xlib.RaiseWindow = (PFN_XRaiseWindow)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XRaiseWindow");
    _glx.x11.xlib.RegisterIMInstantiateCallback = (PFN_XRegisterIMInstantiateCallback)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XRegisterIMInstantiateCallback");
    _glx.x11.xlib.ResizeWindow = (PFN_XResizeWindow)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XResizeWindow");
    _glx.x11.xlib.ResourceManagerString = (PFN_XResourceManagerString)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XResourceManagerString");
    _glx.x11.xlib.SaveContext = (PFN_XSaveContext)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSaveContext");
    _glx.x11.xlib.SelectInput = (PFN_XSelectInput)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSelectInput");
    _glx.x11.xlib.SendEvent = (PFN_XSendEvent)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSendEvent");
    _glx.x11.xlib.SetClassHint = (PFN_XSetClassHint)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSetClassHint");
    _glx.x11.xlib.SetErrorHandler = (PFN_XSetErrorHandler)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSetErrorHandler");
    _glx.x11.xlib.SetICFocus = (PFN_XSetICFocus)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSetICFocus");
    _glx.x11.xlib.SetIMValues = (PFN_XSetIMValues)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSetIMValues");
    _glx.x11.xlib.SetInputFocus = (PFN_XSetInputFocus)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSetInputFocus");
    _glx.x11.xlib.SetLocaleModifiers = (PFN_XSetLocaleModifiers)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSetLocaleModifiers");
    _glx.x11.xlib.SetScreenSaver = (PFN_XSetScreenSaver)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSetScreenSaver");
    _glx.x11.xlib.SetSelectionOwner = (PFN_XSetSelectionOwner)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSetSelectionOwner");
    _glx.x11.xlib.SetWMHints = (PFN_XSetWMHints)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSetWMHints");
    _glx.x11.xlib.SetWMNormalHints = (PFN_XSetWMNormalHints)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSetWMNormalHints");
    _glx.x11.xlib.SetWMProtocols = (PFN_XSetWMProtocols)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSetWMProtocols");
    _glx.x11.xlib.SupportsLocale = (PFN_XSupportsLocale)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSupportsLocale");
    _glx.x11.xlib.Sync = (PFN_XSync)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XSync");
    _glx.x11.xlib.TranslateCoordinates = (PFN_XTranslateCoordinates)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XTranslateCoordinates");
    _glx.x11.xlib.UndefineCursor = (PFN_XUndefineCursor)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XUndefineCursor");
    _glx.x11.xlib.UngrabPointer = (PFN_XUngrabPointer)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XUngrabPointer");
    _glx.x11.xlib.UnmapWindow = (PFN_XUnmapWindow)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XUnmapWindow");
    _glx.x11.xlib.UnsetICFocus = (PFN_XUnsetICFocus)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XUnsetICFocus");
    _glx.x11.xlib.VisualIDFromVisual = (PFN_XVisualIDFromVisual)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XVisualIDFromVisual");
    _glx.x11.xlib.WarpPointer = (PFN_XWarpPointer)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XWarpPointer");
    _glx.x11.xkb.FreeKeyboard = (PFN_XkbFreeKeyboard)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XkbFreeKeyboard");
    _glx.x11.xkb.FreeNames = (PFN_XkbFreeNames)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XkbFreeNames");
    _glx.x11.xkb.GetMap = (PFN_XkbGetMap)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XkbGetMap");
    _glx.x11.xkb.GetNames = (PFN_XkbGetNames)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XkbGetNames");
    _glx.x11.xkb.GetState = (PFN_XkbGetState)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XkbGetState");
    _glx.x11.xkb.KeycodeToKeysym = (PFN_XkbKeycodeToKeysym)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XkbKeycodeToKeysym");
    _glx.x11.xkb.QueryExtension = (PFN_XkbQueryExtension)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XkbQueryExtension");
    _glx.x11.xkb.SelectEventDetails = (PFN_XkbSelectEventDetails)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XkbSelectEventDetails");
    _glx.x11.xkb.SetDetectableAutoRepeat = (PFN_XkbSetDetectableAutoRepeat)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XkbSetDetectableAutoRepeat");
    _glx.x11.xrm.DestroyDatabase = (PFN_XrmDestroyDatabase)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XrmDestroyDatabase");
    _glx.x11.xrm.GetResource = (PFN_XrmGetResource)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XrmGetResource");
    _glx.x11.xrm.GetStringDatabase = (PFN_XrmGetStringDatabase)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XrmGetStringDatabase");
    _glx.x11.xrm.UniqueQuark = (PFN_XrmUniqueQuark)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XrmUniqueQuark");
    _glx.x11.xlib.UnregisterIMInstantiateCallback = (PFN_XUnregisterIMInstantiateCallback)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "XUnregisterIMInstantiateCallback");
    _glx.x11.xlib.utf8LookupString = (PFN_Xutf8LookupString)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "Xutf8LookupString");
    _glx.x11.xlib.utf8SetWMProperties = (PFN_Xutf8SetWMProperties)
        _glxPlatformGetModuleSymbol(_glx.x11.xlib.handle, "Xutf8SetWMProperties");

    if (_glx.x11.xlib.utf8LookupString && _glx.x11.xlib.utf8SetWMProperties)
        _glx.x11.xlib.utf8 = GLX_TRUE;

    _glx.x11.screen = DefaultScreen(_glx.x11.display);
    _glx.x11.root = RootWindow(_glx.x11.display, _glx.x11.screen);
    _glx.x11.context = XUniqueContext();

    getSystemContentScale(&_glx.x11.contentScaleX, &_glx.x11.contentScaleY);

    if (!createEmptyEventPipe())
        return GLX_FALSE;

    if (!initExtensions())
        return GLX_FALSE;

    _glx.x11.helperWindowHandle = createHelperWindow();
    _glx.x11.hiddenCursorHandle = createHiddenCursor();

    if (XSupportsLocale() && _glx.x11.xlib.utf8)
    {
        XSetLocaleModifiers("");

        // If an IM is already present our callback will be called right away
        XRegisterIMInstantiateCallback(_glx.x11.display,
                                       NULL, NULL, NULL,
                                       inputMethodInstantiateCallback,
                                       NULL);
    }

    _glxPollMonitorsX11();
    return GLX_TRUE;
}

void _glxTerminateX11(void)
{
    if (_glx.x11.helperWindowHandle)
    {
        if (XGetSelectionOwner(_glx.x11.display, _glx.x11.CLIPBOARD) ==
            _glx.x11.helperWindowHandle)
        {
            _glxPushSelectionToManagerX11();
        }

        XDestroyWindow(_glx.x11.display, _glx.x11.helperWindowHandle);
        _glx.x11.helperWindowHandle = None;
    }

    if (_glx.x11.hiddenCursorHandle)
    {
        XFreeCursor(_glx.x11.display, _glx.x11.hiddenCursorHandle);
        _glx.x11.hiddenCursorHandle = (Cursor) 0;
    }

    _glx_free(_glx.x11.primarySelectionString);
    _glx_free(_glx.x11.clipboardString);

    XUnregisterIMInstantiateCallback(_glx.x11.display,
                                     NULL, NULL, NULL,
                                     inputMethodInstantiateCallback,
                                     NULL);

    if (_glx.x11.im)
    {
        XCloseIM(_glx.x11.im);
        _glx.x11.im = NULL;
    }

    if (_glx.x11.display)
    {
        XCloseDisplay(_glx.x11.display);
        _glx.x11.display = NULL;
    }

    _glxTerminateOSMesa();
    // NOTE: These need to be unloaded after XCloseDisplay, as they register
    //       cleanup callbacks that get called by that function
    _glxTerminateEGL();
    _glxTerminateGLX();

    _glxPlatformFreeModule(_glx.x11.x11xcb.handle);
    _glxPlatformFreeModule(_glx.x11.xcursor.handle);
    _glxPlatformFreeModule(_glx.x11.randr.handle);
    _glxPlatformFreeModule(_glx.x11.xinerama.handle);
    _glxPlatformFreeModule(_glx.x11.xrender.handle);
    _glxPlatformFreeModule(_glx.x11.xshape.handle);
    _glxPlatformFreeModule(_glx.x11.vidmode.handle);
    _glxPlatformFreeModule(_glx.x11.xi.handle);
    _glxPlatformFreeModule(_glx.x11.xlib.handle);

    if (_glx.x11.emptyEventPipe[0] || _glx.x11.emptyEventPipe[1])
    {
        close(_glx.x11.emptyEventPipe[0]);
        close(_glx.x11.emptyEventPipe[1]);
    }

    memset(&_glx.x11, 0, sizeof(_glx.x11));
}

#endif // _GLX_X11

