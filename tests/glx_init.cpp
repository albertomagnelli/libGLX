// Prüft die C++-Initialisierungsschicht und die neuen Window/Monitor-Wrapper.
#define GLX_INCLUDE_NONE
#include <thread>
#include <chrono>
#include <GLX/Glx.hpp>
#include <GLX/Logger.hpp>
#include <GLX/backend/glx.h>
#include <GLX/Color.hpp>
#include <GLX/Image.hpp>
#include <GLX/Shader.hpp>
#include <GLX/Audio.hpp>
#include <glad/gl.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

static int failures = 0;

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition))                                                           \
        {                                                                           \
            std::fprintf(stderr, "FEHLER: %s (Zeile %d)\n", #condition, __LINE__);   \
            ++failures;                                                             \
        }                                                                           \
    } while (false)

int main()
{
    glx::log::setLevel(glx::log::Level::Debug);

    const auto result = glx::InitGLX();
    if (!result)
    {
        std::fprintf(stderr, "InitGLX fehlgeschlagen: %s\n", result.error().c_str());
        return 1;
    }

    if (!glxGetCurrentContext() || !glx::GetGlxWindow() || !glx::IsWindowReady())
    {
        std::fprintf(stderr, "Kein Current Context / Fenster nach InitGLX\n");
        return 1;
    }

    const int screenWidth = glx::GetScreenWidth();
    const int screenHeight = glx::GetScreenHeight();
    const int renderWidth = glx::GetRenderWidth();
    const int renderHeight = glx::GetRenderHeight();
    const int monitorCount = glx::GetMonitorCount();
    const int currentMonitor = glx::GetCurrentMonitor();
    const std::string monitorName = glx::GetMonitorName(currentMonitor);

    std::printf("InitGLX ok, GL-Version: %s\n",
                reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    std::printf("Fenster %dx%d, Framebuffer %dx%d, Monitore %d (aktuell %d: %s)\n",
                screenWidth, screenHeight, renderWidth, renderHeight,
                monitorCount, currentMonitor, monitorName.c_str());

    CHECK(screenWidth == 800);
    CHECK(screenHeight == 600);
    CHECK(renderWidth >= 800);
    CHECK(renderHeight >= 600);
    CHECK(monitorCount >= 1);
    CHECK(currentMonitor >= 0 && currentMonitor < monitorCount);
    CHECK(!monitorName.empty());
    CHECK(glx::GetMonitorWidth(currentMonitor) > 0);
    CHECK(glx::GetMonitorHeight(currentMonitor) > 0);
    // Xvfb liefert überhaupt keine Refresh-Rate (0); ein negatives oder
    // fehlendes Ergebnis ist der definierte Neutralfall.
    CHECK(glx::GetMonitorRefreshRate(currentMonitor) >= 0);

    // Reine Abfragen: definierte Neutralwerte, keine WM-abhängigen Annahmen.
    (void) glx::WindowShouldClose();
    (void) glx::IsWindowFullscreen();
    (void) glx::IsWindowHidden();
    (void) glx::IsWindowMinimized();
    (void) glx::IsWindowMaximized();
    (void) glx::IsWindowFocused();
    (void) glx::IsWindowResized();
    (void) glx::GetWindowScaleDPI();
    (void) glx::GetMonitorPosition(currentMonitor);
    (void) glx::GetMonitorPhysicalWidth(currentMonitor);
    (void) glx::GetMonitorPhysicalHeight(currentMonitor);

    // Setter aufrufen; Größe/Position sind WM-abhängig und werden nicht geprüft.
    glx::SetWindowTitle("GLX Init Test");
    CHECK(std::string(glxGetWindowTitle(glx::GetGlxWindow())) == "GLX Init Test");
    glx::SetWindowMinSize(100, 100);
    glx::SetWindowMaxSize(1920, 1080);
    glx::SetWindowSize(640, 480);
    glx::SetWindowFocused();
    glx::SetWindowMonitor(-1);

    // Adressen nehmen, damit auch die auf Wayland nicht unterstützten bzw.
    // WM-intensiven Wrapper gelinkt werden, ohne hier Plattformfehler zu
    // provozieren oder den echten Desktop umzuschalten.
    [[maybe_unused]] auto* position = &glx::GetWindowPosition;
    [[maybe_unused]] auto* setPosition = &glx::SetWindowPosition;
    [[maybe_unused]] auto* setOpacity = &glx::SetWindowOpacity;
    [[maybe_unused]] auto* center = &glx::CenterWindow;
    [[maybe_unused]] auto* setClipboard = &glx::SetClipboardText;
    [[maybe_unused]] auto* getClipboard = &glx::GetClipboardText;
    [[maybe_unused]] auto* fullscreen = &glx::ToggleFullscreen;
    [[maybe_unused]] auto* borderless = &glx::ToggleBorderlessWindowed;
    [[maybe_unused]] auto* maximize = &glx::MaximizeWindow;
    [[maybe_unused]] auto* minimize = &glx::MinimizeWindow;
    [[maybe_unused]] auto* restore = &glx::RestoreWindow;

    // Portierte Klassen: Namespace glx und STB-Linkage prüfen.
    const glx::Color orange = glx::ORANGE;
    CHECK(orange.r == 255 && orange.g == 161);
    try
    {
        const glx::Image image(4, 4, glx::ImageFormat::Rgba, 128);
        const auto path = std::filesystem::temp_directory_path() / "glx_init_image.png";
        glx::ImageIO::Save(image, path);
        const glx::Image loaded = glx::ImageIO::Load(path);
        CHECK(loaded.getWidth() == 4);
        CHECK(loaded.getHeight() == 4);
        std::filesystem::remove(path);
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "FEHLER: Bild-IO: %s\n", error.what());
        ++failures;
    }

    // Mesh-/Task-Stufen: names, extensions, auto-injected #extension.
    CHECK(glx::ToString(glx::ShaderStage::Mesh) == "mesh");
    CHECK(glx::ToString(glx::ShaderStage::Task) == "task");
    CHECK(glx::FileExtension(glx::ShaderStage::Mesh) == "mesh");
    CHECK(glx::StageFromName("meshext") == glx::ShaderStage::Mesh);
    CHECK(glx::StageFromName("task") == glx::ShaderStage::Task);
    const glx::ResolvedSource resolvedMesh =
        glx::ResolveSource("void main() {}\n", ".", {}, "probe", glx::ShaderStage::Mesh);
    CHECK(resolvedMesh.getText().find("#extension GL_EXT_mesh_shader : require") !=
          std::string::npos);
    const auto splitTask = glx::SplitStages("void main() {}\n", ".", "foo.task.glsl",
                                            std::nullopt, "foo.task.glsl");
    CHECK(!splitTask.empty() && splitTask.front().stage == glx::ShaderStage::Task);
    std::printf("EXT mesh shader support: %d\n", glx::Shader::IsMeshShaderSupported());
    if (glx::Shader::IsMeshShaderSupported())
    {
        glx::StageSource mesh;
        mesh.stage = glx::ShaderStage::Mesh;
        mesh.baseDir = ".";
        mesh.debugName = "probe.mesh";
        mesh.source = R"(#version 450 core
layout(local_size_x = 1) in;
layout(triangles, max_vertices = 3, max_primitives = 1) out;
void main()
{
    SetMeshOutputsEXT(3, 1);
    gl_MeshVerticesEXT[0].gl_Position = vec4(-0.5, -0.5, 0.0, 1.0);
    gl_MeshVerticesEXT[1].gl_Position = vec4( 0.5, -0.5, 0.0, 1.0);
    gl_MeshVerticesEXT[2].gl_Position = vec4( 0.0,  0.5, 0.0, 1.0);
    gl_PrimitiveTriangleIndicesEXT[0] = uvec3(0, 1, 2);
}
)";
        glx::StageSource fragment;
        fragment.stage = glx::ShaderStage::Fragment;
        fragment.baseDir = ".";
        fragment.debugName = "probe.frag";
        fragment.source =
            "#version 450 core\nout vec4 oColor;\nvoid main() { oColor = vec4(1,0,0,1); }\n";
        try
        {
            const glx::Shader shader = glx::Shader::FromSources({mesh, fragment});
            CHECK(shader.isValid());
            CHECK(shader.hasMeshStages());
            shader.dispatchMeshTasks(1, 1, 1);
        }
        catch (const glx::ShaderError& error)
        {
            std::fprintf(stderr, "FEHLER: Mesh-Shader: %s\n", error.what());
            ++failures;
        }
    }

    // Audio: dekodierungsfreie Pfade der portierten Klassen.
    std::printf("Audio device bereit: %d\n", glx::IsAudioDeviceReady());
    glx::Wave wave;
    const std::vector<f32> samples(2000, 0.25f);
    CHECK(wave.setSamples(samples, 48000, 2));
    CHECK(glx::IsWaveValid(wave));
    CHECK(wave.getFrameCount() == 1000);
    CHECK(wave.getSampleCount() == 2000);
    CHECK(wave.getSampleRate() == 48000);
    CHECK(wave.getChannels() == 2);
    CHECK(std::abs(wave.getDuration() - 1000.f / 48000.f) < 1e-4f);
    const glx::Wave copy = glx::WaveCopy(wave);
    CHECK(copy.isValid());
    CHECK(glx::WaveCrop(wave, 0, 99));
    CHECK(wave.getFrameCount() == 100);
    CHECK(glx::WaveFormat(wave, 24000, 32, 1));
    CHECK(wave.getSampleRate() == 24000 && wave.getChannels() == 1);

    // Input-Snapshot: genau ein Poll pro BeginFrame, Kanten gegen Vorframe.
    glx::BeginFrame();
    const glx::GlxInputState& input = glx::GetInputState();
    CHECK(input.keys.size() == glx::kKeyCount);
    CHECK(input.mouseButtons.size() == glx::kMouseButtonCount);
    CHECK(input.mouseDelta.x == 0 && input.mouseDelta.y == 0);
    CHECK(glx::IsJoystickConnected(0) == (glxJoystickPresent(0) != 0));
    CHECK(glx::IsGamepadConnected(0) == (glxJoystickIsGamepad(0) != 0));
    glx::BeginFrame();
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
    glx::EndFrame();
    const f32 frameTime = glx::GetFrameTime();
    CHECK(frameTime >= 0.025f && frameTime < 1.f);
    // Ohne BeginFrame() wird nur getauscht, die Messung bleibt stehen.
    glx::EndFrame();
    CHECK(glx::GetFrameTime() == frameTime);
    (void) input;
    glx::DrawFPS();
    glx::DrawFPS(glx::GlxTextAlignH::Center, glx::GlxTextAlignV::Center,
                 glx::Color{200, 60, 60, 255}, 24.f);

    // Neu deklarierte raylib-kompatible Helfer.
    CHECK(glx::IsKeyUp(GLX_KEY_ESCAPE));
    CHECK(glx::GetKeyName(GLX_KEY_A) != nullptr);
    CHECK(glx::IsMouseButtonUp(GLX_MOUSE_BUTTON_LEFT));
    CHECK(glx::GetMouseX() == glx::GetMousePosition().x);
    CHECK(glx::GetMouseY() == glx::GetMousePosition().y);
    CHECK(glx::GetMouseWheelMoveV().x == glx::GetMouseScroll().x);
    CHECK(glx::GetGamepadAxisCount(0) >= 0);
    CHECK(glx::GetGamepadButtonPressed() == -1);
    CHECK(glx::GetGamepadName(0) != nullptr);
    CHECK(glx::SetGamepadMappings(nullptr) >= 0);
    glx::SetExitKey(GLX_KEY_ESCAPE);
    glx::SetMouseOffset(0, 0);
    glx::SetMouseScale(1.f, 1.f);
    glx::SetMouseCursor(0);
    CHECK(glx::GetKeyPressed() == 0);
    CHECK(glx::GetCharPressed() == 0);

    std::printf("Ergebnis: %d Fehler\n", failures);
    // Kein glxDestroyWindow / glxTerminate: die globale Struktur räumt beim
    // Programmende auf.
    return failures ? 1 : 0;
}
