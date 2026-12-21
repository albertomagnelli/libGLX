//========================================================================
// Multi-threading test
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
// This test is intended to verify whether the OpenGL context part of
// the GLX API is able to be used from multiple threads
//
//========================================================================

#include "tinycthread.h"

#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#define GLX_INCLUDE_NONE
#include <../include/GLX/backend/glx.h>

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

typedef struct
{
    GLXwindow* window;
    const char* title;
    float r, g, b;
    thrd_t id;
} Thread;

static volatile int running = GLX_TRUE;

static void error_callback(int error, const char* description)
{
    fprintf(stderr, "Error: %s\n", description);
}

static void key_callback(GLXwindow* window, int key, int scancode, int action, int mods)
{
    if (key == GLX_KEY_ESCAPE && action == GLX_PRESS)
        glxSetWindowShouldClose(window, GLX_TRUE);
}

static int thread_main(void* data)
{
    const Thread* thread = data;

    glxMakeContextCurrent(thread->window);
    glxSwapInterval(1);

    while (running)
    {
        const float v = (float) fabs(sin(glxGetTime() * 2.f));
        glClearColor(thread->r * v, thread->g * v, thread->b * v, 0.f);

        glClear(GL_COLOR_BUFFER_BIT);
        glxSwapBuffers(thread->window);
    }

    glxMakeContextCurrent(NULL);
    return 0;
}

int main(void)
{
    int i, result;
    Thread threads[] =
    {
        { NULL, "Red", 1.f, 0.f, 0.f, 0 },
        { NULL, "Green", 0.f, 1.f, 0.f, 0 },
        { NULL, "Blue", 0.f, 0.f, 1.f, 0 }
    };
    const int count = sizeof(threads) / sizeof(Thread);

    glxSetErrorCallback(error_callback);

    if (!glxInit())
        exit(EXIT_FAILURE);

    for (i = 0;  i < count;  i++)
    {
        glxWindowHint(GLX_POSITION_X, 200 + 250 * i);
        glxWindowHint(GLX_POSITION_Y, 200);

        threads[i].window = glxCreateWindow(200, 200,
                                             threads[i].title,
                                             NULL, NULL);
        if (!threads[i].window)
        {
            glxTerminate();
            exit(EXIT_FAILURE);
        }

        glxSetKeyCallback(threads[i].window, key_callback);
    }

    glxMakeContextCurrent(threads[0].window);
    gladLoadGL(glxGetProcAddress);
    glxMakeContextCurrent(NULL);

    for (i = 0;  i < count;  i++)
    {
        if (thrd_create(&threads[i].id, thread_main, threads + i) !=
            thrd_success)
        {
            fprintf(stderr, "Failed to create secondary thread\n");

            glxTerminate();
            exit(EXIT_FAILURE);
        }
    }

    while (running)
    {
        glxWaitEvents();

        for (i = 0;  i < count;  i++)
        {
            if (glxWindowShouldClose(threads[i].window))
                running = GLX_FALSE;
        }
    }

    for (i = 0;  i < count;  i++)
        glxHideWindow(threads[i].window);

    for (i = 0;  i < count;  i++)
        thrd_join(threads[i].id, &result);

    for (i = 0;  i < count;  i++)
        glxDestroyWindow(threads[i].window);

    glxTerminate();
    exit(EXIT_SUCCESS);
}

