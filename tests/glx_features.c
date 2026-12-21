//========================================================================
// GLX-Funktionstest: Gamepad-Datenbank, Force-Feedback-API, glad-Loader.
//========================================================================

#define GLX_INCLUDE_NONE
#include <../include/GLX/backend/glx.h>
#include <glad/gl.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition))                                                       \
        {                                                                       \
            printf("FEHLER: %s (Zeile %d)\n", #condition, __LINE__);            \
            failures++;                                                         \
        }                                                                       \
    } while (0)

int main(void)
{
    GLXgamepadmapping mapping;
    char guid[33];
    int glOk = 0;

    if (!glxInit())
    {
        printf("FEHLER: glxInit\n");
        return 1;
    }

    // --- Gamepad-Datenbank ------------------------------------------------
    CHECK(glxGamepadDatabaseLoad(NULL) == GLX_TRUE);
    printf("Gamepad-Zuordnungen: %d\n", glxGamepadDatabaseCount());
    CHECK(glxGamepadDatabaseCount() >= 2000);

    glxGamepadMakeGuid(0x0003, 0x1234, 0x5678, 0x0001, guid);
    printf("GUID: %s\n", guid);
    CHECK(strcmp(guid, "03000000341200007856000001000000") == 0);

    memset(&mapping, 0, sizeof(mapping));
    CHECK(glxGamepadDatabaseFind("03000000c82d00001930000011010000",
                                 "Linux", &mapping) == GLX_TRUE);
    printf("Mapping: %s / %s\n", mapping.name, mapping.platform);
    CHECK(strcmp(mapping.name, "8BitDo 64") == 0);
    CHECK(mapping.buttons[GLX_GAMEPAD_BUTTON_A] == 0);
    CHECK(mapping.hatBits[GLX_GAMEPAD_BUTTON_DPAD_UP] == 1);
    CHECK(mapping.axes[GLX_GAMEPAD_AXIS_LEFT_X] == 0);
    CHECK(mapping.axes[GLX_GAMEPAD_AXIS_LEFT_Y] == 1);
    CHECK(glxGamepadDatabaseFind("ffffffffffffffffffffffffffffffff",
                                 "Linux", &mapping) == GLX_FALSE);

    // --- Force Feedback: definierte neutrale Werte ohne FF-Gerät ----------
    printf("Joystick 1 vorhanden: %d, Force Feedback: %d\n",
           glxJoystickPresent(GLX_JOYSTICK_1),
           glxJoystickHasForceFeedback(GLX_JOYSTICK_1));
    if (glxJoystickPresent(GLX_JOYSTICK_1))
        printf("Joystick 1: %s, Gamepad: %d\n",
               glxGetJoystickName(GLX_JOYSTICK_1),
               glxJoystickIsGamepad(GLX_JOYSTICK_1));
    if (glxJoystickHasForceFeedback(GLX_JOYSTICK_1))
    {
        const int rumble = glxJoystickRumble(GLX_JOYSTICK_1, 0.5f, 0.5f, 0.2);
        const int effect = glxJoystickPlayEffect(GLX_JOYSTICK_1,
                                                GLX_EFFECT_RUMBLE, 0.5f, 0.2);
        const int stop = glxJoystickStopEffects(GLX_JOYSTICK_1);
        printf("Rumble: %d, Effekt: %d, Stop: %d\n", rumble, effect, stop);
    }
    CHECK(glxJoystickRumble(GLX_JOYSTICK_1, 2.f, 0.f, 1.0) == GLX_FALSE);
    CHECK(glxJoystickPlayEffect(GLX_JOYSTICK_1, 99, 1.f, 1.0) == GLX_FALSE);
    CHECK(glxJoystickStopEffects(GLX_JOYSTICK_1) == GLX_FALSE ||
          glxJoystickPresent(GLX_JOYSTICK_1) == GLX_TRUE);

    // --- glad: OpenGL-4.6-Core-Loader über GLX-Funktionszeiger ------------
    glxWindowHint(GLX_VISIBLE, GLX_FALSE);
    glxWindowHint(GLX_CONTEXT_VERSION_MAJOR, 4);
    glxWindowHint(GLX_CONTEXT_VERSION_MINOR, 6);
    glxWindowHint(GLX_OPENGL_PROFILE, GLX_OPENGL_CORE_PROFILE);

    GLXwindow* window = glxCreateWindow(64, 64, "glx_features", NULL, NULL);
    if (window)
    {
        glxMakeContextCurrent(window);
        glOk = gladLoadGL((GLADloadfunc) glxGetProcAddress) != 0;
        printf("gladLoadGL: %d, Version: %s, GLAD 4.6: %d\n",
               glOk, glOk ? (const char*) glGetString(GL_VERSION) : "-",
               GLAD_GL_VERSION_4_6 != 0);
        CHECK(glOk != 0);
        CHECK(GLAD_GL_VERSION_4_6 != 0);
        if (glOk)
        {
            glClearColor(0.f, 0.f, 0.f, 1.f);
            glClear(GL_COLOR_BUFFER_BIT);
            CHECK(glGetError() == GL_NO_ERROR);
        }
        glxDestroyWindow(window);
    }
    else
    {
        printf("Hinweis: kein GL-Fenster (headless) - GL-Pruefung uebersprungen\n");
    }

    glxTerminate();
    printf("Ergebnis: %d Fehler\n", failures);
    return failures ? 1 : 0;
}
