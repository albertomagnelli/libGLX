// Prüft InitGLX() mit expliziten Hints (Größe, Titel, Sichtbarkeit, Version, MSAA).
#define GLX_INCLUDE_NONE
#include <GLX/Glx.hpp>
#include <GLX/backend/glx.h>
#include <glad/gl.h>

#include <cstdio>
#include <string>

static int failures = 0;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition))                                                         \
        {                                                                         \
            std::fprintf(stderr, "FEHLER: %s (Zeile %d)\n", #condition, __LINE__); \
            ++failures;                                                            \
        }                                                                         \
    } while (false)

int main()
{
    glx::GlxInitHints hints;
    hints.width = 320;
    hints.height = 240;
    hints.title = "GLX Hints Test";
    hints.visible = false;
    hints.majorVersion = 4;
    hints.minorVersion = 6;
    hints.profile = glx::GlxProfile::Core;
    hints.samples = 4;
    hints.depthBits = 16;
    hints.resizable = false;
    hints.decorated = false;

    const auto result = glx::InitGLX(hints);
    if (!result)
    {
        std::fprintf(stderr, "InitGLX(Hints) fehlgeschlagen: %s\n", result.error().c_str());
        return 1;
    }

    CHECK(glx::GetScreenWidth() == 320);
    CHECK(glx::GetScreenHeight() == 240);
    CHECK(glx::GetRenderWidth() >= 320);
    CHECK(glx::GetRenderHeight() >= 240);
    CHECK(glx::GetScreenSize() == ivec2(glx::GetScreenWidth(), glx::GetScreenHeight()));
    CHECK(glx::GetRenderSize() == ivec2(glx::GetRenderWidth(), glx::GetRenderHeight()));
    CHECK(glx::GetScreenSize() == ivec2(320, 240));
    CHECK(std::string(glxGetWindowTitle(glx::GetGlxWindow())) == "GLX Hints Test");

    GLint samples = 0;
    glGetIntegerv(GL_SAMPLES, &samples);
    std::printf("Hints: %dx%d, '%s', samples=%d, GL=%s\n",
                glx::GetScreenWidth(), glx::GetScreenHeight(),
                glxGetWindowTitle(glx::GetGlxWindow()), samples,
                reinterpret_cast<const char*>(glGetString(GL_VERSION)));

    std::printf("Ergebnis: %d Fehler\n", failures);
    // RAII räumt Fenster, Audiogerät und GLX beim Programmende auf.
    return failures ? 1 : 0;
}
