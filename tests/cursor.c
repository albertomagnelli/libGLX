//========================================================================
// Cursor & input mode tests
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
// This test provides an interface to the cursor image and cursor mode
// parts of the API.
//
// Custom cursor image generation by urraka.
//
//========================================================================

#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#define GLX_INCLUDE_NONE
#include <../include/GLX/backend/glx.h>

#if defined(_MSC_VER)
 // Make MS math.h define M_PI
 #define _USE_MATH_DEFINES
#endif

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "linmath.h"

#define CURSOR_FRAME_COUNT 60

static const char* vertex_shader_text =
"#version 110\n"
"uniform mat4 MVP;\n"
"attribute vec2 vPos;\n"
"void main()\n"
"{\n"
"    gl_Position = MVP * vec4(vPos, 0.0, 1.0);\n"
"}\n";

static const char* fragment_shader_text =
"#version 110\n"
"void main()\n"
"{\n"
"    gl_FragColor = vec4(1.0);\n"
"}\n";

static double cursor_x;
static double cursor_y;
static int swap_interval = 1;
static int wait_events = GLX_TRUE;
static int animate_cursor = GLX_FALSE;
static int track_cursor = GLX_FALSE;
static GLXcursor* standard_cursors[10];
static GLXcursor* tracking_cursor = NULL;

static void error_callback(int error, const char* description)
{
    fprintf(stderr, "Error: %s\n", description);
}

static float star(int x, int y, float t)
{
    const float c = 64 / 2.f;

    const float i = (0.25f * (float) sin(2.f * M_PI * t) + 0.75f);
    const float k = 64 * 0.046875f * i;

    const float dist = (float) sqrt((x - c) * (x - c) + (y - c) * (y - c));

    const float salpha = 1.f - dist / c;
    const float xalpha = (float) x == c ? c : k / (float) fabs(x - c);
    const float yalpha = (float) y == c ? c : k / (float) fabs(y - c);

    return (float) fmax(0.f, fmin(1.f, i * salpha * 0.2f + salpha * xalpha * yalpha));
}

static GLXcursor* create_cursor_frame(float t)
{
    int i = 0, x, y;
    unsigned char buffer[64 * 64 * 4];
    const GLXimage image = { 64, 64, buffer };

    for (y = 0;  y < image.width;  y++)
    {
        for (x = 0;  x < image.height;  x++)
        {
            buffer[i++] = 255;
            buffer[i++] = 255;
            buffer[i++] = 255;
            buffer[i++] = (unsigned char) (255 * star(x, y, t));
        }
    }

    return glxCreateCursor(&image, image.width / 2, image.height / 2);
}

static GLXcursor* create_tracking_cursor(void)
{
    int i = 0, x, y;
    unsigned char buffer[32 * 32 * 4];
    const GLXimage image = { 32, 32, buffer };

    for (y = 0;  y < image.width;  y++)
    {
        for (x = 0;  x < image.height;  x++)
        {
            if (x == 7 || y == 7)
            {
                buffer[i++] = 255;
                buffer[i++] = 0;
                buffer[i++] = 0;
                buffer[i++] = 255;
            }
            else
            {
                buffer[i++] = 0;
                buffer[i++] = 0;
                buffer[i++] = 0;
                buffer[i++] = 0;
            }
        }
    }

    return glxCreateCursor(&image, 7, 7);
}

static void cursor_position_callback(GLXwindow* window, double x, double y)
{
    printf("%0.3f: Cursor position: %f %f (%+f %+f)\n",
           glxGetTime(),
           x, y, x - cursor_x, y - cursor_y);

    cursor_x = x;
    cursor_y = y;
}

static void key_callback(GLXwindow* window, int key, int scancode, int action, int mods)
{
    if (action != GLX_PRESS)
        return;

    switch (key)
    {
        case GLX_KEY_A:
        {
            animate_cursor = !animate_cursor;
            if (!animate_cursor)
                glxSetCursor(window, NULL);

            break;
        }

        case GLX_KEY_ESCAPE:
        {
            const int mode = glxGetInputMode(window, GLX_CURSOR);
            if (mode != GLX_CURSOR_DISABLED && mode != GLX_CURSOR_CAPTURED)
            {
                glxSetWindowShouldClose(window, GLX_TRUE);
                break;
            }

            /* FALLTHROUGH */
        }

        case GLX_KEY_N:
            glxSetInputMode(window, GLX_CURSOR, GLX_CURSOR_NORMAL);
            glxGetCursorPos(window, &cursor_x, &cursor_y);
            printf("(( cursor is normal ))\n");
            break;

        case GLX_KEY_D:
            glxSetInputMode(window, GLX_CURSOR, GLX_CURSOR_DISABLED);
            printf("(( cursor is disabled ))\n");
            break;

        case GLX_KEY_H:
            glxSetInputMode(window, GLX_CURSOR, GLX_CURSOR_HIDDEN);
            printf("(( cursor is hidden ))\n");
            break;

        case GLX_KEY_C:
            glxSetInputMode(window, GLX_CURSOR, GLX_CURSOR_CAPTURED);
            printf("(( cursor is captured ))\n");
            break;

        case GLX_KEY_R:
            if (!glxRawMouseMotionSupported())
                break;

            if (glxGetInputMode(window, GLX_RAW_MOUSE_MOTION))
            {
                glxSetInputMode(window, GLX_RAW_MOUSE_MOTION, GLX_FALSE);
                printf("(( raw input is disabled ))\n");
            }
            else
            {
                glxSetInputMode(window, GLX_RAW_MOUSE_MOTION, GLX_TRUE);
                printf("(( raw input is enabled ))\n");
            }
            break;

        case GLX_KEY_SPACE:
            swap_interval = 1 - swap_interval;
            printf("(( swap interval: %i ))\n", swap_interval);
            glxSwapInterval(swap_interval);
            break;

        case GLX_KEY_W:
            wait_events = !wait_events;
            printf("(( %sing for events ))\n", wait_events ? "wait" : "poll");
            break;

        case GLX_KEY_T:
            track_cursor = !track_cursor;
            if (track_cursor)
                glxSetCursor(window, tracking_cursor);
            else
                glxSetCursor(window, NULL);

            break;

        case GLX_KEY_P:
        {
            double x, y;
            glxGetCursorPos(window, &x, &y);

            printf("Query before set: %f %f (%+f %+f)\n",
                   x, y, x - cursor_x, y - cursor_y);
            cursor_x = x;
            cursor_y = y;

            glxSetCursorPos(window, cursor_x, cursor_y);
            glxGetCursorPos(window, &x, &y);

            printf("Query after set: %f %f (%+f %+f)\n",
                   x, y, x - cursor_x, y - cursor_y);
            cursor_x = x;
            cursor_y = y;
            break;
        }

        case GLX_KEY_UP:
            glxSetCursorPos(window, 0, 0);
            glxGetCursorPos(window, &cursor_x, &cursor_y);
            break;

        case GLX_KEY_DOWN:
        {
            int width, height;
            glxGetWindowSize(window, &width, &height);
            glxSetCursorPos(window, width - 1, height - 1);
            glxGetCursorPos(window, &cursor_x, &cursor_y);
            break;
        }

        case GLX_KEY_0:
            glxSetCursor(window, NULL);
            break;

        case GLX_KEY_1:
        case GLX_KEY_2:
        case GLX_KEY_3:
        case GLX_KEY_4:
        case GLX_KEY_5:
        case GLX_KEY_6:
        case GLX_KEY_7:
        case GLX_KEY_8:
        case GLX_KEY_9:
        {
            int index = key - GLX_KEY_1;
            if (mods & GLX_MOD_SHIFT)
                index += 9;

            if (index < sizeof(standard_cursors) / sizeof(standard_cursors[0]))
                glxSetCursor(window, standard_cursors[index]);

            break;
        }

        case GLX_KEY_F11:
        case GLX_KEY_ENTER:
        {
            static int x, y, width, height;

            if (mods != GLX_MOD_ALT)
                return;

            if (glxGetWindowMonitor(window))
                glxSetWindowMonitor(window, NULL, x, y, width, height, 0);
            else
            {
                GLXmonitor* monitor = glxGetPrimaryMonitor();
                const GLXvidmode* mode = glxGetVideoMode(monitor);
                glxGetWindowPos(window, &x, &y);
                glxGetWindowSize(window, &width, &height);
                glxSetWindowMonitor(window, monitor,
                                     0, 0, mode->width, mode->height,
                                     mode->refreshRate);
            }

            glxGetCursorPos(window, &cursor_x, &cursor_y);
            break;
        }
    }
}

int main(void)
{
    int i;
    GLXwindow* window;
    GLXcursor* star_cursors[CURSOR_FRAME_COUNT];
    GLXcursor* current_frame = NULL;
    GLuint vertex_buffer, vertex_shader, fragment_shader, program;
    GLint mvp_location, vpos_location;

    glxSetErrorCallback(error_callback);

    if (!glxInit())
        exit(EXIT_FAILURE);

    tracking_cursor = create_tracking_cursor();
    if (!tracking_cursor)
    {
        glxTerminate();
        exit(EXIT_FAILURE);
    }

    for (i = 0;  i < CURSOR_FRAME_COUNT;  i++)
    {
        star_cursors[i] = create_cursor_frame(i / (float) CURSOR_FRAME_COUNT);
        if (!star_cursors[i])
        {
            glxTerminate();
            exit(EXIT_FAILURE);
        }
    }

    for (i = 0;  i < sizeof(standard_cursors) / sizeof(standard_cursors[0]);  i++)
    {
        const int shapes[] = {
            GLX_ARROW_CURSOR,
            GLX_IBEAM_CURSOR,
            GLX_CROSSHAIR_CURSOR,
            GLX_POINTING_HAND_CURSOR,
            GLX_RESIZE_EW_CURSOR,
            GLX_RESIZE_NS_CURSOR,
            GLX_RESIZE_NWSE_CURSOR,
            GLX_RESIZE_NESW_CURSOR,
            GLX_RESIZE_ALL_CURSOR,
            GLX_NOT_ALLOWED_CURSOR
        };

        standard_cursors[i] = glxCreateStandardCursor(shapes[i]);
    }

    glxWindowHint(GLX_CONTEXT_VERSION_MAJOR, 2);
    glxWindowHint(GLX_CONTEXT_VERSION_MINOR, 0);

    window = glxCreateWindow(640, 480, "Cursor Test", NULL, NULL);
    if (!window)
    {
        glxTerminate();
        exit(EXIT_FAILURE);
    }

    glxMakeContextCurrent(window);
    gladLoadGL(glxGetProcAddress);

    glGenBuffers(1, &vertex_buffer);
    glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer);

    vertex_shader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertex_shader, 1, &vertex_shader_text, NULL);
    glCompileShader(vertex_shader);

    fragment_shader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragment_shader, 1, &fragment_shader_text, NULL);
    glCompileShader(fragment_shader);

    program = glCreateProgram();
    glAttachShader(program, vertex_shader);
    glAttachShader(program, fragment_shader);
    glLinkProgram(program);

    mvp_location = glGetUniformLocation(program, "MVP");
    vpos_location = glGetAttribLocation(program, "vPos");

    glEnableVertexAttribArray(vpos_location);
    glVertexAttribPointer(vpos_location, 2, GL_FLOAT, GL_FALSE,
                          sizeof(vec2), (void*) 0);
    glUseProgram(program);

    glxGetCursorPos(window, &cursor_x, &cursor_y);
    printf("Cursor position: %f %f\n", cursor_x, cursor_y);

    glxSetCursorPosCallback(window, cursor_position_callback);
    glxSetKeyCallback(window, key_callback);

    while (!glxWindowShouldClose(window))
    {
        glClear(GL_COLOR_BUFFER_BIT);

        if (track_cursor)
        {
            int wnd_width, wnd_height, fb_width, fb_height;
            float scale;
            vec2 vertices[4];
            mat4x4 mvp;

            glxGetWindowSize(window, &wnd_width, &wnd_height);
            glxGetFramebufferSize(window, &fb_width, &fb_height);

            glViewport(0, 0, fb_width, fb_height);

            scale = (float) fb_width / (float) wnd_width;
            vertices[0][0] = 0.5f;
            vertices[0][1] = (float) (fb_height - floor(cursor_y * scale) - 1.f + 0.5f);
            vertices[1][0] = (float) fb_width + 0.5f;
            vertices[1][1] = (float) (fb_height - floor(cursor_y * scale) - 1.f + 0.5f);
            vertices[2][0] = (float) floor(cursor_x * scale) + 0.5f;
            vertices[2][1] = 0.5f;
            vertices[3][0] = (float) floor(cursor_x * scale) + 0.5f;
            vertices[3][1] = (float) fb_height + 0.5f;

            glBufferData(GL_ARRAY_BUFFER,
                         sizeof(vertices),
                         vertices,
                         GL_STREAM_DRAW);

            mat4x4_ortho(mvp, 0.f, (float) fb_width, 0.f, (float) fb_height, 0.f, 1.f);
            glUniformMatrix4fv(mvp_location, 1, GL_FALSE, (const GLfloat*) mvp);

            glDrawArrays(GL_LINES, 0, 4);
        }

        glxSwapBuffers(window);

        if (animate_cursor)
        {
            const int i = (int) (glxGetTime() * 30.0) % CURSOR_FRAME_COUNT;
            if (current_frame != star_cursors[i])
            {
                glxSetCursor(window, star_cursors[i]);
                current_frame = star_cursors[i];
            }
        }
        else
            current_frame = NULL;

        if (wait_events)
        {
            if (animate_cursor)
                glxWaitEventsTimeout(1.0 / 30.0);
            else
                glxWaitEvents();
        }
        else
            glxPollEvents();

        // Workaround for an issue with msvcrt and mintty
        fflush(stdout);
    }

    glxDestroyWindow(window);

    for (i = 0;  i < CURSOR_FRAME_COUNT;  i++)
        glxDestroyCursor(star_cursors[i]);

    for (i = 0;  i < sizeof(standard_cursors) / sizeof(standard_cursors[0]);  i++)
        glxDestroyCursor(standard_cursors[i]);

    glxTerminate();
    exit(EXIT_SUCCESS);
}

