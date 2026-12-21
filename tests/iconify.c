//========================================================================
// Iconify/restore test program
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
// This program is used to test the iconify/restore functionality for
// both full screen and windowed mode windows
//
//========================================================================

#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#define GLX_INCLUDE_NONE
#include <../include/GLX/backend/glx.h>

#include <stdio.h>
#include <stdlib.h>

#include "getopt.h"

static int windowed_xpos, windowed_ypos, windowed_width = 640, windowed_height = 480;

static void usage(void)
{
    printf("Usage: iconify [-h] [-f [-a] [-n]]\n");
    printf("Options:\n");
    printf("  -a create windows for all monitors\n");
    printf("  -f create full screen window(s)\n");
    printf("  -h show this help\n");
}

static void error_callback(int error, const char* description)
{
    fprintf(stderr, "Error: %s\n", description);
}

static void key_callback(GLXwindow* window, int key, int scancode, int action, int mods)
{
    printf("%0.2f Key %s\n",
           glxGetTime(),
           action == GLX_PRESS ? "pressed" : "released");

    if (action != GLX_PRESS)
        return;

    switch (key)
    {
        case GLX_KEY_I:
            glxIconifyWindow(window);
            break;
        case GLX_KEY_M:
            glxMaximizeWindow(window);
            break;
        case GLX_KEY_R:
            glxRestoreWindow(window);
            break;
        case GLX_KEY_ESCAPE:
            glxSetWindowShouldClose(window, GLX_TRUE);
            break;
        case GLX_KEY_A:
            glxSetWindowAttrib(window, GLX_AUTO_ICONIFY, !glxGetWindowAttrib(window, GLX_AUTO_ICONIFY));
            break;
        case GLX_KEY_B:
            glxSetWindowAttrib(window, GLX_RESIZABLE, !glxGetWindowAttrib(window, GLX_RESIZABLE));
            break;
        case GLX_KEY_D:
            glxSetWindowAttrib(window, GLX_DECORATED, !glxGetWindowAttrib(window, GLX_DECORATED));
            break;
        case GLX_KEY_F:
            glxSetWindowAttrib(window, GLX_FLOATING, !glxGetWindowAttrib(window, GLX_FLOATING));
            break;
        case GLX_KEY_F11:
        case GLX_KEY_ENTER:
        {
            if (mods != GLX_MOD_ALT)
                return;

            if (glxGetWindowMonitor(window))
            {
                glxSetWindowMonitor(window, NULL,
                                     windowed_xpos, windowed_ypos,
                                     windowed_width, windowed_height,
                                     0);
            }
            else
            {
                GLXmonitor* monitor = glxGetPrimaryMonitor();
                if (monitor)
                {
                    const GLXvidmode* mode = glxGetVideoMode(monitor);
                    glxGetWindowPos(window, &windowed_xpos, &windowed_ypos);
                    glxGetWindowSize(window, &windowed_width, &windowed_height);
                    glxSetWindowMonitor(window, monitor,
                                         0, 0, mode->width, mode->height,
                                         mode->refreshRate);
                }
            }

            break;
        }
    }
}

static void window_size_callback(GLXwindow* window, int width, int height)
{
    printf("%0.2f Window resized to %ix%i\n", glxGetTime(), width, height);
}

static void framebuffer_size_callback(GLXwindow* window, int width, int height)
{
    printf("%0.2f Framebuffer resized to %ix%i\n", glxGetTime(), width, height);
}

static void window_focus_callback(GLXwindow* window, int focused)
{
    printf("%0.2f Window %s\n",
           glxGetTime(),
           focused ? "focused" : "defocused");
}

static void window_iconify_callback(GLXwindow* window, int iconified)
{
    printf("%0.2f Window %s\n",
           glxGetTime(),
           iconified ? "iconified" : "uniconified");
}

static void window_maximize_callback(GLXwindow* window, int maximized)
{
    printf("%0.2f Window %s\n",
           glxGetTime(),
           maximized ? "maximized" : "unmaximized");
}

static void window_refresh_callback(GLXwindow* window)
{
    printf("%0.2f Window refresh\n", glxGetTime());

    glxMakeContextCurrent(window);

    glClear(GL_COLOR_BUFFER_BIT);
    glxSwapBuffers(window);
}

static GLXwindow* create_window(GLXmonitor* monitor)
{
    int width, height;
    GLXwindow* window;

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
        width = windowed_width;
        height = windowed_height;
    }

    window = glxCreateWindow(width, height, "Iconify", monitor, NULL);
    if (!window)
    {
        glxTerminate();
        exit(EXIT_FAILURE);
    }

    glxMakeContextCurrent(window);
    gladLoadGL(glxGetProcAddress);

    return window;
}

int main(int argc, char** argv)
{
    int ch, i, window_count;
    int fullscreen = GLX_FALSE, all_monitors = GLX_FALSE;
    GLXwindow** windows;

    while ((ch = getopt(argc, argv, "afhn")) != -1)
    {
        switch (ch)
        {
            case 'a':
                all_monitors = GLX_TRUE;
                break;

            case 'h':
                usage();
                exit(EXIT_SUCCESS);

            case 'f':
                fullscreen = GLX_TRUE;
                break;

            default:
                usage();
                exit(EXIT_FAILURE);
        }
    }

    glxSetErrorCallback(error_callback);

    if (!glxInit())
        exit(EXIT_FAILURE);

    if (fullscreen && all_monitors)
    {
        int monitor_count;
        GLXmonitor** monitors = glxGetMonitors(&monitor_count);

        window_count = monitor_count;
        windows = calloc(window_count, sizeof(GLXwindow*));

        for (i = 0;  i < monitor_count;  i++)
        {
            windows[i] = create_window(monitors[i]);
            if (!windows[i])
                break;
        }
    }
    else
    {
        GLXmonitor* monitor = NULL;

        if (fullscreen)
            monitor = glxGetPrimaryMonitor();

        window_count = 1;
        windows = calloc(window_count, sizeof(GLXwindow*));
        windows[0] = create_window(monitor);
    }

    for (i = 0;  i < window_count;  i++)
    {
        glxSetKeyCallback(windows[i], key_callback);
        glxSetFramebufferSizeCallback(windows[i], framebuffer_size_callback);
        glxSetWindowSizeCallback(windows[i], window_size_callback);
        glxSetWindowFocusCallback(windows[i], window_focus_callback);
        glxSetWindowIconifyCallback(windows[i], window_iconify_callback);
        glxSetWindowMaximizeCallback(windows[i], window_maximize_callback);
        glxSetWindowRefreshCallback(windows[i], window_refresh_callback);

        window_refresh_callback(windows[i]);

        printf("Window is %s and %s\n",
            glxGetWindowAttrib(windows[i], GLX_ICONIFIED) ? "iconified" : "restored",
            glxGetWindowAttrib(windows[i], GLX_FOCUSED) ? "focused" : "defocused");
    }

    for (;;)
    {
        glxWaitEvents();

        for (i = 0;  i < window_count;  i++)
        {
            if (glxWindowShouldClose(windows[i]))
                break;
        }

        if (i < window_count)
            break;

        // Workaround for an issue with msvcrt and mintty
        fflush(stdout);
    }

    glxTerminate();
    exit(EXIT_SUCCESS);
}

