//========================================================================
// Simple multi-window example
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

#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#define GLX_INCLUDE_NONE
#include <../include/GLX/backend/glx.h>

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char** argv)
{
    int xpos, ypos, height;
    const char* description;
    GLXwindow* windows[4];

    if (!glxInit())
    {
        glxGetError(&description);
        printf("Error: %s\n", description);
        exit(EXIT_FAILURE);
    }

    glxWindowHint(GLX_DECORATED, GLX_FALSE);

    glxGetMonitorWorkarea(glxGetPrimaryMonitor(), &xpos, &ypos, NULL, &height);

    for (int i = 0;  i < 4;  i++)
    {
        const int size = height / 5;
        const struct
        {
            float r, g, b;
        } colors[] =
        {
            { 0.95f, 0.32f, 0.11f },
            { 0.50f, 0.80f, 0.16f },
            {   0.f, 0.68f, 0.94f },
            { 0.98f, 0.74f, 0.04f }
        };

        if (i > 0)
            glxWindowHint(GLX_FOCUS_ON_SHOW, GLX_FALSE);

        glxWindowHint(GLX_POSITION_X, xpos + size * (1 + (i & 1)));
        glxWindowHint(GLX_POSITION_Y, ypos + size * (1 + (i >> 1)));

        windows[i] = glxCreateWindow(size, size, "Multi-Window Example", NULL, NULL);
        if (!windows[i])
        {
            glxGetError(&description);
            printf("Error: %s\n", description);
            glxTerminate();
            exit(EXIT_FAILURE);
        }

        glxSetInputMode(windows[i], GLX_STICKY_KEYS, GLX_TRUE);

        glxMakeContextCurrent(windows[i]);
        gladLoadGL(glxGetProcAddress);
        glClearColor(colors[i].r, colors[i].g, colors[i].b, 1.f);
    }

    for (;;)
    {
        for (int i = 0;  i < 4;  i++)
        {
            glxMakeContextCurrent(windows[i]);
            glClear(GL_COLOR_BUFFER_BIT);
            glxSwapBuffers(windows[i]);

            if (glxWindowShouldClose(windows[i]) ||
                glxGetKey(windows[i], GLX_KEY_ESCAPE))
            {
                glxTerminate();
                exit(EXIT_SUCCESS);
            }
        }

        glxWaitEvents();
    }
}

