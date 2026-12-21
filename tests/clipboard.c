//========================================================================
// Clipboard test program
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
// This program is used to test the clipboard functionality.
//
//========================================================================

#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#define GLX_INCLUDE_NONE
#include <../include/GLX/backend/glx.h>

#include <stdio.h>
#include <stdlib.h>

#include "getopt.h"

#if defined(__APPLE__)
 #define MODIFIER GLX_MOD_SUPER
#else
 #define MODIFIER GLX_MOD_CONTROL
#endif

static void usage(void)
{
    printf("Usage: clipboard [-h]\n");
}

static void error_callback(int error, const char* description)
{
    fprintf(stderr, "Error: %s\n", description);
}

static void key_callback(GLXwindow* window, int key, int scancode, int action, int mods)
{
    if (action != GLX_PRESS)
        return;

    switch (key)
    {
        case GLX_KEY_ESCAPE:
            glxSetWindowShouldClose(window, GLX_TRUE);
            break;

        case GLX_KEY_V:
            if (mods == MODIFIER)
            {
                const char* string;

                string = glxGetClipboardString(NULL);
                if (string)
                    printf("Clipboard contains \"%s\"\n", string);
                else
                    printf("Clipboard does not contain a string\n");
            }
            break;

        case GLX_KEY_C:
            if (mods == MODIFIER)
            {
                const char* string = "Hello GLX World!";
                glxSetClipboardString(NULL, string);
                printf("Setting clipboard to \"%s\"\n", string);
            }
            break;
    }
}

int main(int argc, char** argv)
{
    int ch;
    GLXwindow* window;

    while ((ch = getopt(argc, argv, "h")) != -1)
    {
        switch (ch)
        {
            case 'h':
                usage();
                exit(EXIT_SUCCESS);

            default:
                usage();
                exit(EXIT_FAILURE);
        }
    }

    glxSetErrorCallback(error_callback);

    if (!glxInit())
    {
        fprintf(stderr, "Failed to initialize GLX\n");
        exit(EXIT_FAILURE);
    }

    window = glxCreateWindow(200, 200, "Clipboard Test", NULL, NULL);
    if (!window)
    {
        glxTerminate();

        fprintf(stderr, "Failed to open GLX window\n");
        exit(EXIT_FAILURE);
    }

    glxMakeContextCurrent(window);
    gladLoadGL(glxGetProcAddress);
    glxSwapInterval(1);

    glxSetKeyCallback(window, key_callback);

    glClearColor(0.5f, 0.5f, 0.5f, 0);

    while (!glxWindowShouldClose(window))
    {
        glClear(GL_COLOR_BUFFER_BIT);

        glxSwapBuffers(window);
        glxWaitEvents();
    }

    glxTerminate();
    exit(EXIT_SUCCESS);
}

