//========================================================================
// Joystick-/Gamepad-Übersicht und Visualisierung
// Listet alle angeschlossenen Joysticks und Gamepads und zeigt standardmäßig
// zwei Kreise: blau = rechter Stick von Gamepad 1, rot = rechter Stick von
// Gamepad 2. Mit -t läuft das Programm nur als Textausgabe.
//========================================================================

#define GLX_INCLUDE_NONE
#include <../include/GLX/backend/glx.h>
#include <glad/gl.h>

#include <getopt.h>
#include <math.h>
#include <parse_int.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CIRCLE_SEGMENTS 64
#define MOVE_SPEED      320.f
#define DEADZONE        0.15f

static const char* const kButtonNames[GLX_GAMEPAD_BUTTON_LAST + 1] =
{
    "A", "B", "X", "Y", "Back", "Start", "Guide",
    "LThumb", "RThumb", "LB", "RB",
    "DUp", "DRight", "DDown", "DLeft"
};

static const char* const kAxisNames[GLX_GAMEPAD_AXIS_LAST + 1] =
{
    "LeftX", "LeftY", "RightX", "RightY", "LTrigger", "RTrigger"
};

static const char* const kVertexSource =
    "#version 330 core\n"
    "layout(location = 0) in vec2 aUnit;\n"
    "uniform vec2 uResolution;\n"
    "uniform vec2 uCenter;\n"
    "uniform float uRadius;\n"
    "void main()\n"
    "{\n"
    "    vec2 pixel = uCenter + aUnit * uRadius;\n"
    "    gl_Position = vec4(pixel / uResolution * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";

static const char* const kFragmentSource =
    "#version 330 core\n"
    "out vec4 oColor;\n"
    "uniform vec3 uColor;\n"
    "void main()\n"
    "{\n"
    "    oColor = vec4(uColor, 1.0);\n"
    "}\n";

typedef struct
{
    GLXwindow* window;
    GLuint program;
    GLuint vao;
    GLuint vbo;
    GLint resolution;
    GLint center;
    GLint radius;
    GLint color;
    float width;
    float height;
} CircleRenderer;

typedef struct
{
    float x;
    float y;
} CirclePosition;

static void usage(void)
{
    printf("Usage: joystick-info [-gn:hrs:tw]\n");
    printf("Options:\n");
    printf(" -g   Only list devices with a gamepad mapping\n");
    printf(" -h   Display this help\n");
    printf(" -n N Exit after N frames/polls (default: until window closes)\n");
    printf(" -r   Play a short rumble on every force feedback device\n");
    printf(" -s P Save the last rendered frame as a PPM image\n");
    printf(" -t   Text only, no window (one poll unless -n/-w is given)\n");
    printf(" -w   Watch mode in text mode: refresh every 250 ms\n");
    printf("\n");
    printf("Blue circle: right stick of gamepad 1 (joystick 0).\n");
    printf("Red circle:  right stick of gamepad 2 (joystick 1).\n");
    printf("Esc closes the window, R rumbles every force feedback device.\n");
    printf("Hotplug events are printed while polling.\n");
}

static const char* hatName(unsigned char hat)
{
    switch (hat)
    {
        case GLX_HAT_CENTERED:   return "centered";
        case GLX_HAT_UP:         return "up";
        case GLX_HAT_RIGHT:      return "right";
        case GLX_HAT_DOWN:       return "down";
        case GLX_HAT_LEFT:       return "left";
        case GLX_HAT_RIGHT_UP:   return "right-up";
        case GLX_HAT_RIGHT_DOWN: return "right-down";
        case GLX_HAT_LEFT_UP:    return "left-up";
        case GLX_HAT_LEFT_DOWN:  return "left-down";
        default:                 return "unknown";
    }
}

static void joystickCallback(int jid, int event)
{
    printf("[Event] Joystick %d %s\n", jid,
           event == GLX_CONNECTED ? "connected" : "disconnected");
}

static void rumbleAll(void);

static void keyCallback(GLXwindow* window, int key, int scancode,
                        int action, int mods)
{
    (void) scancode;
    (void) mods;
    if (action != GLX_PRESS)
        return;

    if (key == GLX_KEY_ESCAPE)
        glxSetWindowShouldClose(window, GLX_TRUE);
    else if (key == GLX_KEY_R)
        rumbleAll();
}

static void printJoystick(int jid)
{
    int axisCount = 0;
    int buttonCount = 0;
    int hatCount = 0;
    const float* axes = glxGetJoystickAxes(jid, &axisCount);
    const unsigned char* buttons = glxGetJoystickButtons(jid, &buttonCount);
    const unsigned char* hats = glxGetJoystickHats(jid, &hatCount);
    const int isGamepad = glxJoystickIsGamepad(jid);

    printf("\nJoystick %d\n", jid);
    printf("  Name:            %s\n", glxGetJoystickName(jid));
    printf("  GUID:            %s\n", glxGetJoystickGUID(jid));
    printf("  Gamepad:         %s", isGamepad ? "yes" : "no");
    if (isGamepad && glxGetGamepadName(jid))
        printf(" (%s)", glxGetGamepadName(jid));
    printf("\n");
    printf("  Force feedback:  %s\n",
           glxJoystickHasForceFeedback(jid) ? "yes" : "no");
    printf("  Axes: %d", axisCount);
    if (axes)
    {
        for (int i = 0;  i < axisCount;  i++)
            printf("  %d=%.2f", i, axes[i]);
    }
    printf("\n");

    printf("  Buttons: %d, pressed:", buttonCount);
    if (buttons)
    {
        for (int i = 0;  i < buttonCount;  i++)
        {
            if (buttons[i] == GLX_PRESS)
                printf(" %d", i);
        }
    }
    printf("\n");

    printf("  Hats: %d", hatCount);
    if (hats)
    {
        for (int i = 0;  i < hatCount;  i++)
            printf("  %d=%s", i, hatName(hats[i]));
    }
    printf("\n");

    if (isGamepad)
    {
        GLXgamepadstate state;
        if (glxGetGamepadState(jid, &state))
        {
            printf("  Gamepad axes:");
            for (int i = 0;  i <= GLX_GAMEPAD_AXIS_LAST;  i++)
                printf("  %s=%.2f", kAxisNames[i], state.axes[i]);
            printf("\n");

            printf("  Gamepad buttons pressed:");
            for (int i = 0;  i <= GLX_GAMEPAD_BUTTON_LAST;  i++)
            {
                if (state.buttons[i] == GLX_PRESS)
                    printf(" %s", kButtonNames[i]);
            }
            printf("\n");
        }
    }
}

static void listJoysticks(int gamepadOnly)
{
    int count = 0;
    int gamepads = 0;

    for (int jid = GLX_JOYSTICK_1;  jid <= GLX_JOYSTICK_LAST;  jid++)
    {
        if (!glxJoystickPresent(jid))
            continue;
        if (glxJoystickIsGamepad(jid))
            gamepads++;
        if (!gamepadOnly || glxJoystickIsGamepad(jid))
        {
            count++;
            printJoystick(jid);
        }
    }

    printf("\n%s: %d, gamepads: %d\n",
           gamepadOnly ? "Gamepads listed" : "Joysticks listed", count, gamepads);
    fflush(stdout);
}

static void rumbleAll(void)
{
    for (int jid = GLX_JOYSTICK_1;  jid <= GLX_JOYSTICK_LAST;  jid++)
    {
        if (!glxJoystickPresent(jid) || !glxJoystickHasForceFeedback(jid))
            continue;

        printf("  Rumble on joystick %d: %s\n", jid,
               glxJoystickRumble(jid, 0.4f, 0.6f, 0.25) ? "ok" : "failed");
    }
}

static GLuint compileShader(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);

    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        fprintf(stderr, "Shader error: %s\n", log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

// Erzeugt das Fenster, lädt glad und baut das Kreis-Shaderprogramm.
// Rückgabe: 1 bei Erfolg, 0 wenn ein Fenster oder Context fehlt.
static int initRenderer(CircleRenderer* r)
{
    GLuint fragment = 0;
    GLint success = 0;
    float vertices[(CIRCLE_SEGMENTS + 2) * 2];
    int framebufferWidth = 0;
    int framebufferHeight = 0;

    memset(r, 0, sizeof(*r));

    glxWindowHint(GLX_CONTEXT_VERSION_MAJOR, 4);
    glxWindowHint(GLX_CONTEXT_VERSION_MINOR, 6);
    glxWindowHint(GLX_OPENGL_PROFILE, GLX_OPENGL_CORE_PROFILE);

    r->window = glxCreateWindow(800, 600, "Joystick circles", NULL, NULL);
    if (!r->window)
    {
        fprintf(stderr, "No window available; falling back to text output\n");
        return 0;
    }
    glxMakeContextCurrent(r->window);
    glxSetKeyCallback(r->window, keyCallback);

    if (!gladLoadGL((GLADloadfunc) glxGetProcAddress))
    {
        fprintf(stderr, "Failed to load OpenGL 4.6; falling back to text output\n");
        glxDestroyWindow(r->window);
        r->window = NULL;
        return 0;
    }

    const GLuint vertex = compileShader(GL_VERTEX_SHADER, kVertexSource);
    fragment      = compileShader(GL_FRAGMENT_SHADER, kFragmentSource);
    if (!vertex || !fragment)
    {
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        glxDestroyWindow(r->window);
        r->window = NULL;
        return 0;
    }

    r->program = glCreateProgram();
    glAttachShader(r->program, vertex);
    glAttachShader(r->program, fragment);
    glLinkProgram(r->program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    glGetProgramiv(r->program, GL_LINK_STATUS, &success);
    if (!success)
    {
        char log[1024];
        glGetProgramInfoLog(r->program, sizeof(log), NULL, log);
        fprintf(stderr, "Shader link error: %s\n", log);
        glDeleteProgram(r->program);
        glxDestroyWindow(r->window);
        r->window = NULL;
        return 0;
    }

    r->resolution = glGetUniformLocation(r->program, "uResolution");
    r->center = glGetUniformLocation(r->program, "uCenter");
    r->radius = glGetUniformLocation(r->program, "uRadius");
    r->color = glGetUniformLocation(r->program, "uColor");

    // Mittelpunkt + Kreisrand; der erste Randpunkt wird am Ende wiederholt,
    // sonst bleibt beim Triangle-Fan ein Keil offen.
    vertices[0] = 0.f;
    vertices[1] = 0.f;
    for (int i = 0;  i <= CIRCLE_SEGMENTS;  i++)
    {
        const float angle = (float) (2.0 * 3.141592653589793 * i / CIRCLE_SEGMENTS);
        vertices[(i + 1) * 2]      = cosf(angle);
        vertices[(i + 1) * 2 + 1]  = sinf(angle);
    }

    glGenVertexArrays(1, &r->vao);
    glGenBuffers(1, &r->vbo);
    glBindVertexArray(r->vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, NULL);
    glBindVertexArray(0);

    glxGetFramebufferSize(r->window, &framebufferWidth, &framebufferHeight);
    r->width = (float) framebufferWidth;
    r->height = (float) framebufferHeight;
    return 1;
}

static void drawCircle(const CircleRenderer* r, float x, float y,
                       float red, float green, float blue)
{
    glUseProgram(r->program);
    glUniform2f(r->resolution, r->width, r->height);
    glUniform2f(r->center, x, y);
    glUniform1f(r->radius, 42.f);
    glUniform3f(r->color, red, green, blue);
    glBindVertexArray(r->vao);
    glDrawArrays(GL_TRIANGLE_FAN, 0, CIRCLE_SEGMENTS + 2);
}

// Bewegt einen Kreis mit dem rechten Stick des angegebenen_gamepads.
// Die Joystick-IDs beginnen bei 0 (GLX_JOYSTICK_1).
static void moveWithRightStick(CirclePosition* position, int jid,
                               float delta, float radius,
                               float width, float height)
{
    GLXgamepadstate state;
    if (!glxJoystickPresent(jid) || !glxJoystickIsGamepad(jid) ||
        !glxGetGamepadState(jid, &state))
        return;

    const float rawX = state.axes[GLX_GAMEPAD_AXIS_RIGHT_X];
    const float rawY = state.axes[GLX_GAMEPAD_AXIS_RIGHT_Y];
    const float axisX = fabsf(rawX) < DEADZONE ? 0.f :
                        (rawX - copysignf(DEADZONE, rawX)) / (1.f - DEADZONE);
    const float axisY = fabsf(rawY) < DEADZONE ? 0.f :
                        (rawY - copysignf(DEADZONE, rawY)) / (1.f - DEADZONE);

    // GLX liefert -1 für "nach oben"; im Framebuffer ist +y oben.
    position->x += axisX * MOVE_SPEED * delta;
    position->y -= axisY * MOVE_SPEED * delta;

    if (position->x < radius)       position->x = radius;
    if (position->x > width - radius)  position->x = width - radius;
    if (position->y < radius)       position->y = radius;
    if (position->y > height - radius) position->y = height - radius;
}

static void saveScreenshot(const char* path, int width, int height)
{
    unsigned char* pixels = malloc((size_t) width * height * 4);
    if (!pixels)
        return;

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

    FILE* file = fopen(path, "wb");
    if (file)
    {
        fprintf(file, "P6\n%d %d\n255\n", width, height);
        for (int y = height - 1;  y >= 0;  y--)
        {
            for (int x = 0;  x < width;  x++)
            {
                const unsigned char* pixel = pixels + ((size_t) (y * width + x) * 4);
                fwrite(pixel, 1, 3, file);
            }
        }
        fclose(file);
        printf("Screenshot: %s\n", path);
    }
    else
    {
        fprintf(stderr, "Cannot write screenshot: %s\n", path);
    }
    free(pixels);
}

static void destroyRenderer(CircleRenderer* r)
{
    if (!r->window)
        return;
    glDeleteBuffers(1, &r->vbo);
    glDeleteVertexArrays(1, &r->vao);
    glDeleteProgram(r->program);
    glxDestroyWindow(r->window);
    r->window = NULL;
}

int main(int argc, char** argv)
{
    int ch;
    int frames = 0;
    int gamepadOnly = 0;
    int doRumble = 0;
    int watch = 0;
    int textOnly = 0;
    const char* screenshotPath = NULL;
    CircleRenderer renderer;
    CirclePosition blue;
    CirclePosition red;
    double lastTime;

    if (!glxInit())
    {
        fprintf(stderr, "Failed to initialize GLX\n");
        exit(EXIT_FAILURE);
    }

    while ((ch = getopt(argc, argv, "gn:hrs:tw")) != -1)
    {
        switch (ch)
        {
            case 'g':
                gamepadOnly = 1;
                break;
            case 'n':
                if (!glxParseInt(optarg, &frames) || frames < 1)
                {
                    fprintf(stderr, "Invalid frame count: %s\n", optarg);
                    glxTerminate();
                    exit(EXIT_FAILURE);
                }
                break;
            case 'r':
                doRumble = 1;
                break;
            case 's':
                screenshotPath = optarg;
                break;
            case 't':
                textOnly = 1;
                break;
            case 'w':
                watch = 1;
                break;
            case 'h':
                usage();
                glxTerminate();
                exit(EXIT_SUCCESS);
            default:
                usage();
                glxTerminate();
                exit(EXIT_FAILURE);
        }
    }

    glxSetJoystickCallback(joystickCallback);

    // Initiale Geräteübersicht – auch im Fenstermodus einmalig.
    listJoysticks(gamepadOnly);
    if (doRumble)
        rumbleAll();

    if (textOnly || !initRenderer(&renderer))
    {
        if (!frames)
            frames = 1;
        for (int frame = 0;  ;  frame++)
        {
            if (watch)
                glxWaitEventsTimeout(0.25);
            else
                glxPollEvents();

            if (frames > 1 || watch)
                printf("--- Poll %d ---\n", frame + 1);
            listJoysticks(gamepadOnly);
            if (!watch && frame + 1 >= frames)
                break;
        }
        glxSetJoystickCallback(NULL);
        glxTerminate();
        return EXIT_SUCCESS;
    }

    blue.x = renderer.width * 0.35f;
    blue.y = renderer.height * 0.5f;
    red.x = renderer.width * 0.65f;
    red.y = renderer.height * 0.5f;

    printf("Blue: gamepad 1 (right stick), red: gamepad 2 (right stick), "
           "Esc: quit, R: rumble all\n");
    lastTime = glxGetTime();

    for (int frame = 0;  ;  frame++)
    {
        glxPollEvents();
        if (glxWindowShouldClose(renderer.window))
            break;

        const double now = glxGetTime();
        float delta = (float) (now - lastTime);
        lastTime = now;
        if (delta > 0.1f)
            delta = 0.1f;

        moveWithRightStick(&blue, GLX_JOYSTICK_1, delta, 42.f,
                           renderer.width, renderer.height);
        moveWithRightStick(&red, GLX_JOYSTICK_1 + 1, delta, 42.f,
                           renderer.width, renderer.height);

        int width = 0;
        int height = 0;
        glxGetFramebufferSize(renderer.window, &width, &height);
        renderer.width = (float) width;
        renderer.height = (float) height;
        glViewport(0, 0, width, height);
        glClearColor(0.06f, 0.07f, 0.10f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        drawCircle(&renderer, blue.x, blue.y, 0.15f, 0.55f, 1.0f);
        drawCircle(&renderer, red.x, red.y, 1.0f, 0.18f, 0.18f);
        if (screenshotPath && (!frames || frame + 1 == frames))
            saveScreenshot(screenshotPath, width, height);
        glxDrawFPS();
        glxSwapBuffers(renderer.window);
        if (frames && frame + 1 >= frames)
            break;
    }

    destroyRenderer(&renderer);
    glxSetJoystickCallback(NULL);
    glxTerminate();
    return EXIT_SUCCESS;
}
