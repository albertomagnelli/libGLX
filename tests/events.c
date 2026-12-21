//========================================================================
// Event linter (event spewer)
// Copyright (c) Camilla Löwy <elmindreda@glx.org>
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
//
// This test hooks every available callback and outputs their arguments
//
// Log messages go to stdout, error messages to stderr
//
// Every event also gets a (sequential) number to aid discussion of logs
//
//========================================================================

#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#define GLX_INCLUDE_NONE
#include <../include/GLX/backend/glx.h>

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <locale.h>

#include "getopt.h"

// Event index
static unsigned int counter = 0;

typedef struct
{
    GLXwindow* window;
    int number;
    int closeable;
} Slot;

static void usage(void)
{
    printf("Usage: events [-f] [-h] [-n WINDOWS]\n");
    printf("Options:\n");
    printf("  -f use full screen\n");
    printf("  -h show this help\n");
    printf("  -n the number of windows to create\n");
}

static const char* get_key_name(int key)
{
    switch (key)
    {
        // Printable keys
        case GLX_KEY_A:            return "A";
        case GLX_KEY_B:            return "B";
        case GLX_KEY_C:            return "C";
        case GLX_KEY_D:            return "D";
        case GLX_KEY_E:            return "E";
        case GLX_KEY_F:            return "F";
        case GLX_KEY_G:            return "G";
        case GLX_KEY_H:            return "H";
        case GLX_KEY_I:            return "I";
        case GLX_KEY_J:            return "J";
        case GLX_KEY_K:            return "K";
        case GLX_KEY_L:            return "L";
        case GLX_KEY_M:            return "M";
        case GLX_KEY_N:            return "N";
        case GLX_KEY_O:            return "O";
        case GLX_KEY_P:            return "P";
        case GLX_KEY_Q:            return "Q";
        case GLX_KEY_R:            return "R";
        case GLX_KEY_S:            return "S";
        case GLX_KEY_T:            return "T";
        case GLX_KEY_U:            return "U";
        case GLX_KEY_V:            return "V";
        case GLX_KEY_W:            return "W";
        case GLX_KEY_X:            return "X";
        case GLX_KEY_Y:            return "Y";
        case GLX_KEY_Z:            return "Z";
        case GLX_KEY_1:            return "1";
        case GLX_KEY_2:            return "2";
        case GLX_KEY_3:            return "3";
        case GLX_KEY_4:            return "4";
        case GLX_KEY_5:            return "5";
        case GLX_KEY_6:            return "6";
        case GLX_KEY_7:            return "7";
        case GLX_KEY_8:            return "8";
        case GLX_KEY_9:            return "9";
        case GLX_KEY_0:            return "0";
        case GLX_KEY_SPACE:        return "SPACE";
        case GLX_KEY_MINUS:        return "MINUS";
        case GLX_KEY_EQUAL:        return "EQUAL";
        case GLX_KEY_LEFT_BRACKET: return "LEFT BRACKET";
        case GLX_KEY_RIGHT_BRACKET: return "RIGHT BRACKET";
        case GLX_KEY_BACKSLASH:    return "BACKSLASH";
        case GLX_KEY_SEMICOLON:    return "SEMICOLON";
        case GLX_KEY_APOSTROPHE:   return "APOSTROPHE";
        case GLX_KEY_GRAVE_ACCENT: return "GRAVE ACCENT";
        case GLX_KEY_COMMA:        return "COMMA";
        case GLX_KEY_PERIOD:       return "PERIOD";
        case GLX_KEY_SLASH:        return "SLASH";
        case GLX_KEY_WORLD_1:      return "WORLD 1";
        case GLX_KEY_WORLD_2:      return "WORLD 2";

        // Function keys
        case GLX_KEY_ESCAPE:       return "ESCAPE";
        case GLX_KEY_F1:           return "F1";
        case GLX_KEY_F2:           return "F2";
        case GLX_KEY_F3:           return "F3";
        case GLX_KEY_F4:           return "F4";
        case GLX_KEY_F5:           return "F5";
        case GLX_KEY_F6:           return "F6";
        case GLX_KEY_F7:           return "F7";
        case GLX_KEY_F8:           return "F8";
        case GLX_KEY_F9:           return "F9";
        case GLX_KEY_F10:          return "F10";
        case GLX_KEY_F11:          return "F11";
        case GLX_KEY_F12:          return "F12";
        case GLX_KEY_F13:          return "F13";
        case GLX_KEY_F14:          return "F14";
        case GLX_KEY_F15:          return "F15";
        case GLX_KEY_F16:          return "F16";
        case GLX_KEY_F17:          return "F17";
        case GLX_KEY_F18:          return "F18";
        case GLX_KEY_F19:          return "F19";
        case GLX_KEY_F20:          return "F20";
        case GLX_KEY_F21:          return "F21";
        case GLX_KEY_F22:          return "F22";
        case GLX_KEY_F23:          return "F23";
        case GLX_KEY_F24:          return "F24";
        case GLX_KEY_F25:          return "F25";
        case GLX_KEY_UP:           return "UP";
        case GLX_KEY_DOWN:         return "DOWN";
        case GLX_KEY_LEFT:         return "LEFT";
        case GLX_KEY_RIGHT:        return "RIGHT";
        case GLX_KEY_LEFT_SHIFT:   return "LEFT SHIFT";
        case GLX_KEY_RIGHT_SHIFT:  return "RIGHT SHIFT";
        case GLX_KEY_LEFT_CONTROL: return "LEFT CONTROL";
        case GLX_KEY_RIGHT_CONTROL: return "RIGHT CONTROL";
        case GLX_KEY_LEFT_ALT:     return "LEFT ALT";
        case GLX_KEY_RIGHT_ALT:    return "RIGHT ALT";
        case GLX_KEY_TAB:          return "TAB";
        case GLX_KEY_ENTER:        return "ENTER";
        case GLX_KEY_BACKSPACE:    return "BACKSPACE";
        case GLX_KEY_INSERT:       return "INSERT";
        case GLX_KEY_DELETE:       return "DELETE";
        case GLX_KEY_PAGE_UP:      return "PAGE UP";
        case GLX_KEY_PAGE_DOWN:    return "PAGE DOWN";
        case GLX_KEY_HOME:         return "HOME";
        case GLX_KEY_END:          return "END";
        case GLX_KEY_KP_0:         return "KEYPAD 0";
        case GLX_KEY_KP_1:         return "KEYPAD 1";
        case GLX_KEY_KP_2:         return "KEYPAD 2";
        case GLX_KEY_KP_3:         return "KEYPAD 3";
        case GLX_KEY_KP_4:         return "KEYPAD 4";
        case GLX_KEY_KP_5:         return "KEYPAD 5";
        case GLX_KEY_KP_6:         return "KEYPAD 6";
        case GLX_KEY_KP_7:         return "KEYPAD 7";
        case GLX_KEY_KP_8:         return "KEYPAD 8";
        case GLX_KEY_KP_9:         return "KEYPAD 9";
        case GLX_KEY_KP_DIVIDE:    return "KEYPAD DIVIDE";
        case GLX_KEY_KP_MULTIPLY:  return "KEYPAD MULTIPLY";
        case GLX_KEY_KP_SUBTRACT:  return "KEYPAD SUBTRACT";
        case GLX_KEY_KP_ADD:       return "KEYPAD ADD";
        case GLX_KEY_KP_DECIMAL:   return "KEYPAD DECIMAL";
        case GLX_KEY_KP_EQUAL:     return "KEYPAD EQUAL";
        case GLX_KEY_KP_ENTER:     return "KEYPAD ENTER";
        case GLX_KEY_PRINT_SCREEN: return "PRINT SCREEN";
        case GLX_KEY_NUM_LOCK:     return "NUM LOCK";
        case GLX_KEY_CAPS_LOCK:    return "CAPS LOCK";
        case GLX_KEY_SCROLL_LOCK:  return "SCROLL LOCK";
        case GLX_KEY_PAUSE:        return "PAUSE";
        case GLX_KEY_LEFT_SUPER:   return "LEFT SUPER";
        case GLX_KEY_RIGHT_SUPER:  return "RIGHT SUPER";
        case GLX_KEY_MENU:         return "MENU";

        default:                    return "UNKNOWN";
    }
}

static const char* get_action_name(int action)
{
    switch (action)
    {
        case GLX_PRESS:
            return "pressed";
        case GLX_RELEASE:
            return "released";
        case GLX_REPEAT:
            return "repeated";
    }

    return "caused unknown action";
}

static const char* get_button_name(int button)
{
    switch (button)
    {
        case GLX_MOUSE_BUTTON_LEFT:
            return "left";
        case GLX_MOUSE_BUTTON_RIGHT:
            return "right";
        case GLX_MOUSE_BUTTON_MIDDLE:
            return "middle";
        default:
        {
            static char name[16];
            snprintf(name, sizeof(name), "%i", button);
            return name;
        }
    }
}

static const char* get_mods_name(int mods)
{
    static char name[512];

    if (mods == 0)
        return " no mods";

    name[0] = '\0';

    if (mods & GLX_MOD_SHIFT)
        strcat(name, " shift");
    if (mods & GLX_MOD_CONTROL)
        strcat(name, " control");
    if (mods & GLX_MOD_ALT)
        strcat(name, " alt");
    if (mods & GLX_MOD_SUPER)
        strcat(name, " super");
    if (mods & GLX_MOD_CAPS_LOCK)
        strcat(name, " capslock-on");
    if (mods & GLX_MOD_NUM_LOCK)
        strcat(name, " numlock-on");

    return name;
}

static size_t encode_utf8(char* s, unsigned int ch)
{
    size_t count = 0;

    if (ch < 0x80)
        s[count++] = (char) ch;
    else if (ch < 0x800)
    {
        s[count++] = (ch >> 6) | 0xc0;
        s[count++] = (ch & 0x3f) | 0x80;
    }
    else if (ch < 0x10000)
    {
        s[count++] = (ch >> 12) | 0xe0;
        s[count++] = ((ch >> 6) & 0x3f) | 0x80;
        s[count++] = (ch & 0x3f) | 0x80;
    }
    else if (ch < 0x110000)
    {
        s[count++] = (ch >> 18) | 0xf0;
        s[count++] = ((ch >> 12) & 0x3f) | 0x80;
        s[count++] = ((ch >> 6) & 0x3f) | 0x80;
        s[count++] = (ch & 0x3f) | 0x80;
    }

    return count;
}

static void error_callback(int error, const char* description)
{
    fprintf(stderr, "Error: %s\n", description);
}

static void window_pos_callback(GLXwindow* window, int x, int y)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Window position: %i %i\n",
           counter++, slot->number, glxGetTime(), x, y);
}

static void window_size_callback(GLXwindow* window, int width, int height)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Window size: %i %i\n",
           counter++, slot->number, glxGetTime(), width, height);
}

static void framebuffer_size_callback(GLXwindow* window, int width, int height)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Framebuffer size: %i %i\n",
           counter++, slot->number, glxGetTime(), width, height);
}

static void window_content_scale_callback(GLXwindow* window, float xscale, float yscale)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Window content scale: %0.3f %0.3f\n",
           counter++, slot->number, glxGetTime(), xscale, yscale);
}

static void window_close_callback(GLXwindow* window)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Window close\n",
           counter++, slot->number, glxGetTime());

    if (!slot->closeable)
    {
        printf("(( closing is disabled, press %s to re-enable )\n",
               glxGetKeyName(GLX_KEY_C, 0));
    }

    glxSetWindowShouldClose(window, slot->closeable);
}

static void window_refresh_callback(GLXwindow* window)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Window refresh\n",
           counter++, slot->number, glxGetTime());

    glxMakeContextCurrent(window);
    glClear(GL_COLOR_BUFFER_BIT);
    glxSwapBuffers(window);
}

static void window_focus_callback(GLXwindow* window, int focused)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Window %s\n",
           counter++, slot->number, glxGetTime(),
           focused ? "focused" : "defocused");
}

static void window_iconify_callback(GLXwindow* window, int iconified)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Window was %s\n",
           counter++, slot->number, glxGetTime(),
           iconified ? "iconified" : "uniconified");
}

static void window_maximize_callback(GLXwindow* window, int maximized)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Window was %s\n",
           counter++, slot->number, glxGetTime(),
           maximized ? "maximized" : "unmaximized");
}

static void mouse_button_callback(GLXwindow* window, int button, int action, int mods)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Mouse button %i (%s) (with%s) was %s\n",
           counter++, slot->number, glxGetTime(), button,
           get_button_name(button),
           get_mods_name(mods),
           get_action_name(action));
}

static void cursor_position_callback(GLXwindow* window, double x, double y)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Cursor position: %f %f\n",
           counter++, slot->number, glxGetTime(), x, y);
}

static void cursor_enter_callback(GLXwindow* window, int entered)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Cursor %s window\n",
           counter++, slot->number, glxGetTime(),
           entered ? "entered" : "left");
}

static void scroll_callback(GLXwindow* window, double x, double y)
{
    Slot* slot = glxGetWindowUserPointer(window);
    printf("%08x to %i at %0.3f: Scroll: %0.3f %0.3f\n",
           counter++, slot->number, glxGetTime(), x, y);
}

static void key_callback(GLXwindow* window, int key, int scancode, int action, int mods)
{
    Slot* slot = glxGetWindowUserPointer(window);

    if (key == GLX_KEY_UNKNOWN)
    {
        printf("%08x to %i at %0.3f: Key (%s) Scancode 0x%04x (with%s) was %s\n",
                counter++, slot->number, glxGetTime(),
                get_key_name(key), scancode,
                get_mods_name(mods),
                get_action_name(action));
    }
    else
    {
        const char* name = glxGetKeyName(key, scancode);
        if (name)
        {
            printf("%08x to %i at %0.3f: Key 0x%04x (%s) Scancode 0x%04x Name %s (with%s) was %s\n",
                   counter++, slot->number, glxGetTime(),
                   key, get_key_name(key), scancode, name,
                   get_mods_name(mods),
                   get_action_name(action));
        }
        else
        {
            printf("%08x to %i at %0.3f: Key 0x%04x (%s) Scancode 0x%04x (with%s) was %s\n",
                   counter++, slot->number, glxGetTime(),
                   key, get_key_name(key), scancode,
                   get_mods_name(mods),
                   get_action_name(action));
        }
    }

    if (action != GLX_PRESS)
        return;

    switch (key)
    {
        case GLX_KEY_C:
        {
            slot->closeable = !slot->closeable;

            printf("(( closing %s ))\n", slot->closeable ? "enabled" : "disabled");
            break;
        }

        case GLX_KEY_L:
        {
            const int state = glxGetInputMode(window, GLX_LOCK_KEY_MODS);
            glxSetInputMode(window, GLX_LOCK_KEY_MODS, !state);

            printf("(( lock key mods %s ))\n", !state ? "enabled" : "disabled");
            break;
        }
    }
}

static void char_callback(GLXwindow* window, unsigned int codepoint)
{
    Slot* slot = glxGetWindowUserPointer(window);
    char string[5] = "";

    encode_utf8(string, codepoint);
    printf("%08x to %i at %0.3f: Character 0x%08x (%s) input\n",
           counter++, slot->number, glxGetTime(), codepoint, string);
}

static void drop_callback(GLXwindow* window, int count, const char* paths[])
{
    int i;
    Slot* slot = glxGetWindowUserPointer(window);

    printf("%08x to %i at %0.3f: Drop input\n",
           counter++, slot->number, glxGetTime());

    for (i = 0;  i < count;  i++)
        printf("  %i: \"%s\"\n", i, paths[i]);
}

static void monitor_callback(GLXmonitor* monitor, int event)
{
    if (event == GLX_CONNECTED)
    {
        int x, y, widthMM, heightMM;
        const GLXvidmode* mode = glxGetVideoMode(monitor);

        glxGetMonitorPos(monitor, &x, &y);
        glxGetMonitorPhysicalSize(monitor, &widthMM, &heightMM);

        printf("%08x at %0.3f: Monitor %s (%ix%i at %ix%i, %ix%i mm) was connected\n",
               counter++,
               glxGetTime(),
               glxGetMonitorName(monitor),
               mode->width, mode->height,
               x, y,
               widthMM, heightMM);
    }
    else if (event == GLX_DISCONNECTED)
    {
        printf("%08x at %0.3f: Monitor %s was disconnected\n",
               counter++,
               glxGetTime(),
               glxGetMonitorName(monitor));
    }
}

static void joystick_callback(int jid, int event)
{
    if (event == GLX_CONNECTED)
    {
        int axisCount, buttonCount, hatCount;

        glxGetJoystickAxes(jid, &axisCount);
        glxGetJoystickButtons(jid, &buttonCount);
        glxGetJoystickHats(jid, &hatCount);

        printf("%08x at %0.3f: Joystick %i (%s) was connected with %i axes, %i buttons, and %i hats\n",
               counter++, glxGetTime(),
               jid,
               glxGetJoystickName(jid),
               axisCount,
               buttonCount,
               hatCount);

        if (glxJoystickIsGamepad(jid))
        {
            printf("  Joystick %i (%s) has a gamepad mapping (%s)\n",
                   jid,
                   glxGetJoystickGUID(jid),
                   glxGetGamepadName(jid));
        }
        else
        {
            printf("  Joystick %i (%s) has no gamepad mapping\n",
                   jid,
                   glxGetJoystickGUID(jid));
        }
    }
    else
    {
        printf("%08x at %0.3f: Joystick %i was disconnected\n",
               counter++, glxGetTime(), jid);
    }
}

int main(int argc, char** argv)
{
    Slot* slots;
    GLXmonitor* monitor = NULL;
    int ch, i, width, height, count = 1;

    glxSetErrorCallback(error_callback);

    if (!glxInit())
        exit(EXIT_FAILURE);

    printf("Library initialized\n");

    glxSetMonitorCallback(monitor_callback);
    glxSetJoystickCallback(joystick_callback);

    while ((ch = getopt(argc, argv, "hfn:")) != -1)
    {
        switch (ch)
        {
            case 'h':
                usage();
                exit(EXIT_SUCCESS);

            case 'f':
                monitor = glxGetPrimaryMonitor();
                break;

            case 'n':
                count = (int) strtoul(optarg, NULL, 10);
                break;

            default:
                usage();
                exit(EXIT_FAILURE);
        }
    }

    if (monitor)
    {
        const GLXvidmode* mode = glxGetVideoMode(monitor);

        glxWindowHint(GLX_REFRESH_RATE, mode->refreshRate);
        glxWindowHint(GLX_RED_BITS, mode->redBits);
        glxWindowHint(GLX_GREEN_BITS, mode->greenBits);
        glxWindowHint(GLX_BLUE_BITS, mode->blueBits);

        width = mode->width;
        height = mode->height;
    }
    else
    {
        width  = 640;
        height = 480;
    }

    slots = calloc(count, sizeof(Slot));

    for (i = 0;  i < count;  i++)
    {
        char title[128];

        slots[i].closeable = GLX_TRUE;
        slots[i].number = i + 1;

        snprintf(title, sizeof(title), "Event Linter (Window %i)", slots[i].number);

        if (monitor)
        {
            printf("Creating full screen window %i (%ix%i on %s)\n",
                   slots[i].number,
                   width, height,
                   glxGetMonitorName(monitor));
        }
        else
        {
            printf("Creating windowed mode window %i (%ix%i)\n",
                   slots[i].number,
                   width, height);
        }

        slots[i].window = glxCreateWindow(width, height, title, monitor, NULL);
        if (!slots[i].window)
        {
            free(slots);
            glxTerminate();
            exit(EXIT_FAILURE);
        }
        glxSetInputMode(slots[i].window, GLX_UNLIMITED_MOUSE_BUTTONS, GLX_TRUE);

        glxSetWindowUserPointer(slots[i].window, slots + i);

        glxSetWindowPosCallback(slots[i].window, window_pos_callback);
        glxSetWindowSizeCallback(slots[i].window, window_size_callback);
        glxSetFramebufferSizeCallback(slots[i].window, framebuffer_size_callback);
        glxSetWindowContentScaleCallback(slots[i].window, window_content_scale_callback);
        glxSetWindowCloseCallback(slots[i].window, window_close_callback);
        glxSetWindowRefreshCallback(slots[i].window, window_refresh_callback);
        glxSetWindowFocusCallback(slots[i].window, window_focus_callback);
        glxSetWindowIconifyCallback(slots[i].window, window_iconify_callback);
        glxSetWindowMaximizeCallback(slots[i].window, window_maximize_callback);
        glxSetMouseButtonCallback(slots[i].window, mouse_button_callback);
        glxSetCursorPosCallback(slots[i].window, cursor_position_callback);
        glxSetCursorEnterCallback(slots[i].window, cursor_enter_callback);
        glxSetScrollCallback(slots[i].window, scroll_callback);
        glxSetKeyCallback(slots[i].window, key_callback);
        glxSetCharCallback(slots[i].window, char_callback);
        glxSetDropCallback(slots[i].window, drop_callback);

        glxMakeContextCurrent(slots[i].window);
        gladLoadGL(glxGetProcAddress);
        glxSwapBuffers(slots[i].window);
    }

    printf("Main loop starting\n");

    for (;;)
    {
        for (i = 0;  i < count;  i++)
        {
            if (glxWindowShouldClose(slots[i].window))
                break;
        }

        if (i < count)
            break;

        glxWaitEvents();

        // Workaround for an issue with msvcrt and mintty
        fflush(stdout);
    }

    free(slots);
    glxTerminate();
    exit(EXIT_SUCCESS);
}

