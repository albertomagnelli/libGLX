//
// Beispiel für Canvas2D / Canvas2DRenderer.
//
// Zwei Ebenen:
//   statisch   – wird nur bei Größenänderung neu aufgezeichnet und hochgeladen
//   dynamisch  – wird in jedem Frame neu aufgezeichnet
// Jede Ebene ist ein Canvas2D mit eigenem Batch, ein Renderer zeichnet beide.
// Gezeichnet wird in ein Offscreen-Ziel mit MSAA 16x; das Ergebnis wird in ein
// Single-Sample-Ziel aufgelöst und in das Fenster geblittet. Die dynamische
// Ebene bekommt zusätzlich eine globale Abbildung (Drehung + Zoom um die
// Bildmitte), die auf ihre lokalen Transformationen obendrauf wirkt.
//
// Transformationen: canvas.pushMatrix()/popMatrix() mit translate/rotate/scale
// wie in Legacy-OpenGL.
//
// Tasten: LEERTASTE Pause, ESC Ende. Die Maus steuert den Zeiger.
// Optionen: --shot DATEI.png schreibt ein Bild (Format nach Endung: png, jpg, bmp, tga)
// und beendet sich.
//
#include <GLX/Canvas2D.hpp>
#include <GLX/Canvas2DRenderer.hpp>
#include <GLX/Framebuffer.hpp>
#include <GLX/Glx.hpp>
#include <GLX/Image.hpp>
#include <GLX/Logger.hpp>
#include <GLX/backend/glx.h>
#include <glad/gl.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <exception>
#include <format>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr glx::Color kBackground{18, 20, 28, 255};
constexpr glx::Color kPanel{32, 36, 50, 255};
constexpr glx::Color kBorder{80, 90, 120, 255};
constexpr glx::Color kText{225, 230, 240, 255};
constexpr glx::Color kMuted{140, 150, 175, 255};
constexpr glx::Color kViolet{150, 100, 220, 255};
constexpr glx::Color kPink{255, 110, 180, 255};
constexpr glx::Color kSky{100, 190, 255, 255};
constexpr glx::Color kLime{120, 230, 90, 255};

// Panel mit Überschrift; Rückgabe = linke obere Ecke der Zeichenfläche.
vec2 panel(glx::Canvas2D& canvas, const glx::Rectangle& area, const std::string_view title) {
    canvas.rect(area, {.fill = kPanel, .stroke = kBorder, .width = 1, .radius = 10});
    const vec2 corner{area.x + 16.f, area.y + 26.f};
    canvas.text(corner, title, {.color = kMuted});
    return {corner.x, corner.y + 16.f};
}

// Alles, was sich nicht bewegt.
void recordStatic(glx::Canvas2D& canvas, glx::Texture2d& checker, const f32 width) {
    canvas.clear();
    canvas.text({24.f, 44.f}, "Canvas2D", {.font = canvas.sdfFont(), .size = 34, .color = kText});
    canvas.text({210.f, 44.f}, "statische und dynamische Ebene, je ein Draw-Call",
                {.color = kMuted});

    const f32 column = (width - 64.f) * 0.5f;
    const f32 right = 40.f + column;

    // Flächen: Füllung, Kontur und Eckenradius in einem Aufruf.
    vec2 o = panel(canvas, {24.f, 68.f, column, 190.f}, "rect / circle / ellipse / polygon");
    canvas.rect({o.x, o.y + 8.f, 90.f, 60.f}, {.fill = glx::RED});
    canvas.rect({o.x + 110.f, o.y + 8.f, 90.f, 60.f},
                {.fill = glx::BLUE, .stroke = glx::WHITE, .width = 3, .radius = 16});
    canvas.circle({o.x + 252.f, o.y + 38.f}, 32.f, {.stroke = glx::GREEN, .width = 6});
    canvas.ellipse({o.x + 54.f, o.y + 108.f}, {54.f, 24.f}, {.fill = kViolet});
    canvas.polygon(std::array<vec2, 7>{{{o.x + 130.f, o.y + 90.f},
                                        {o.x + 200.f, o.y + 82.f},
                                        {o.x + 176.f, o.y + 104.f},
                                        {o.x + 216.f, o.y + 132.f},
                                        {o.x + 160.f, o.y + 122.f},
                                        {o.x + 124.f, o.y + 134.f},
                                        {o.x + 146.f, o.y + 110.f}}},
                   {.fill = glx::GOLD, .stroke = glx::ORANGE, .width = 2});

    // Linien und Splines.
    o = panel(canvas, {right, 68.f, column, 190.f}, "line / polyline / splines");
    for (i32 i = 0; i < 5; ++i) {
        const f32 y = o.y + 8.f + static_cast<f32>(i) * 14.f;
        canvas.line({o.x, y}, {o.x + 90.f, y}, {.color = kText, .width = 1.f + i * 2.f});
    }
    canvas.polyline(std::array<vec2, 5>{{{o.x + 120.f, o.y + 70.f},
                                         {o.x + 145.f, o.y + 10.f},
                                         {o.x + 170.f, o.y + 70.f},
                                         {o.x + 195.f, o.y + 10.f},
                                         {o.x + 220.f, o.y + 70.f}}},
                    {.color = glx::MAGENTA, .width = 4});
    const std::array<vec2, 3> quadratic{
        {{o.x, o.y + 130.f}, {o.x + 45.f, o.y + 70.f}, {o.x + 90.f, o.y + 130.f}}};
    canvas.quadraticSpline(quadratic, {.color = glx::CYAN, .width = 3});
    const std::array<vec2, 4> cubic{{{o.x + 110.f, o.y + 110.f},
                                     {o.x + 140.f, o.y + 60.f},
                                     {o.x + 170.f, o.y + 160.f},
                                     {o.x + 200.f, o.y + 110.f}}};
    canvas.cubicSpline(cubic, {.color = glx::YELLOW, .width = 3});
    const std::array<vec2, 5> smooth{{{o.x + 220.f, o.y + 120.f},
                                      {o.x + 240.f, o.y + 90.f},
                                      {o.x + 262.f, o.y + 130.f},
                                      {o.x + 284.f, o.y + 92.f},
                                      {o.x + 304.f, o.y + 118.f}}};
    canvas.catmullRom(smooth, {.color = kLime, .width = 3});
    canvas.pixels(smooth, glx::WHITE);

    // Text: Bitmap in nativer Größe, SDF in beliebiger Größe.
    o = panel(canvas, {24.f, 274.f, column, 200.f}, "text");
    canvas.text({o.x, o.y + 16.f}, "Bitmap: Ä Ö Ü ß € 0123456789", {.color = kText});
    f32 y = o.y + 40.f;
    for (const f32 size : {14.f, 22.f, 36.f}) {
        y += size * 0.5f;
        canvas.text({o.x, y}, std::format("SDF {:.0f} px: Zwölf", size),
                    {.font = canvas.sdfFont(), .size = size, .color = kText});
        y += size * 0.9f;
    }

    // Bilder: Tönung und Eckenradius.
    o = panel(canvas, {right, 274.f, column, 200.f}, "image");
    canvas.image({o.x, o.y + 8.f, 96.f, 96.f}, checker);
    canvas.image({o.x + 112.f, o.y + 8.f, 96.f, 96.f}, checker, {.radius = 24});
    canvas.image({o.x + 224.f, o.y + 8.f, 96.f, 96.f}, checker,
                 {.tint = {255, 160, 80, 255}, .radius = 48});

    canvas.text({24.f, 500.f}, "transform (dynamisch):", {.color = kMuted});
}

// Alles, was sich bewegt.
void recordDynamic(glx::Canvas2D& canvas, const f32 time, const vec2 mouse) {
    canvas.clear();

    // Transformationen als Stack wie glPushMatrix/glPopMatrix.
    canvas.pushMatrix();
    canvas.translate({120.f, 560.f});
    canvas.rotate(time);
    canvas.rect({-36.f, -36.f, 72.f, 72.f},
                {.fill = glx::ORANGE, .stroke = glx::WHITE, .width = 2, .radius = 8});
    for (i32 i = 0; i < 9; ++i) {
        canvas.pushMatrix();
        canvas.rotate(static_cast<f32>(i) * static_cast<f32>(2.0f*M_PI/9.0f));
        canvas.translate({66.f, 0.f});
        canvas.rotate(-2.f * time);
        canvas.rect({-9.f, -9.f, 18.f, 18.f}, {.fill = kSky, .radius = 3});
        canvas.popMatrix();
    }
    canvas.popMatrix();
    {
        // Skalierung wirkt auch auf Konturbreiten und Radien.
        const f32 pulse = 1.f + 0.3f * std::sin(time * 2.f);
        canvas.pushMatrix();
        canvas.translate({300.f, 560.f});
        canvas.scale(pulse);
        canvas.circle({0.f, 0.f}, 28.f, {.fill = kPanel, .stroke = kPink, .width = 4});
        canvas.line({0.f, 0.f}, {22.f * std::cos(time * 3.f), 22.f * std::sin(time * 3.f)},
                    {.color = kPink, .width = 3});
        canvas.popMatrix();
    }

    // Balkendiagramm.
    for (i32 i = 0; i < 24; ++i) {
        const f32 h = 14.f + 62.f * std::abs(std::sin(time * 1.3f + static_cast<f32>(i) * 0.35f));
        canvas.rect({400.f + static_cast<f32>(i) * 14.f, 600.f - h, 10.f, h},
                    {.fill = {80, static_cast<u8>(120 + i * 5), 220, 255}, .radius = 3});
    }

    // Halbtransparenter Zeiger über allem.
    canvas.circle(mouse, 14.f, {.fill = {255, 255, 255, 50}, .stroke = glx::WHITE, .width = 2});
}

glx::Texture2d makeChecker() {
    constexpr i32 kSize = 8;
    std::vector<u8> rgba;
    for (i32 y = 0; y < kSize; ++y) {
        for (i32 x = 0; x < kSize; ++x) {
            const bool light = ((x + y) & 1) == 0;
            rgba.insert(rgba.end(), {static_cast<u8>(light ? 240 : 40 + x * 24),
                                     static_cast<u8>(light ? 240 : 40 + y * 24),
                                     static_cast<u8>(light ? 240 : 200), 255});
        }
    }
    return glx::Texture2d::FromImage(
        glx::Image(kSize, kSize, glx::ImageFormat::Rgba, rgba),
        {.minFilter = glx::TextureFilter::Nearest, .magFilter = glx::TextureFilter::Nearest});
}

bool writeShot(const std::string& path, const i32 width, const i32 height) {
    std::vector<u8> pixels(static_cast<usize>(width) * static_cast<usize>(height) * 4u);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

    glx::Image image(width, height, glx::ImageFormat::Rgba, pixels);
    image.flipVertically();
    if (const auto saved = glx::ImageIO::TrySave(image, path); !saved) {
        LOG_ERROR("canvas2d", "Screenshot {} nicht speicherbar: {}", path, saved.error().what());
        return false;
    }
    LOG_INFO("canvas2d", "Screenshot gespeichert: {}", path);
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    std::string shotPath;
    if (argc == 3 && std::string_view(argv[1]) == "--shot") {
        shotPath = argv[2];
    } else if (argc != 1) {
        LOG_ERROR("canvas2d", "Aufruf: {} [--shot DATEI.png]", argv[0]);
        return 2;
    }

    glx::GlxInitHints hints;
    hints.width = 800;
    hints.height = 660;
    hints.title = "libGLX - Canvas2D";
    hints.visible = shotPath.empty();
    // Das Fenster selbst ist single-sample: Die Szene entsteht in einem
    // Offscreen-Framebuffer mit MSAA 16x (auch für Netze wie Polygone/Splines).
    hints.samples = 0;
    if (const auto init = glx::InitGLX(hints); !init) {
        LOG_ERROR("canvas2d", "InitGLX fehlgeschlagen: {}", init.error());
        return 1;
    }

    try {
        // Texturen vor den Renderern anlegen: Sie müssen länger leben.
        glx::Texture2d checker = makeChecker();
        glx::Canvas2DRenderer renderer;
        glx::Canvas2D staticLayer(renderer);
        glx::Canvas2D dynamicLayer(renderer);
        glx::Framebuffer sceneMsaa(hints.width, hints.height,
                                   {.samples = glx::SampleCount::Sixteen});
        glx::Framebuffer sceneResolved(hints.width, hints.height);
        if (!sceneMsaa.isMultisampled()) {
            LOG_ERROR("canvas2d", "MSAA 16x nicht verfügbar, Ziel ist {}",
                      glx::ToString(sceneMsaa.getSamples()));
        }

        ivec2 recorded{0, 0};
        ivec2 pixelSize{hints.width, hints.height};
        f32 time = shotPath.empty() ? 0.f : 0.6f;
        f64 previous = glxGetTime();
        bool paused = !shotPath.empty();

        while (!glx::WindowShouldClose()) {
            glx::BeginFrame();
            if (glx::IsKeyPressed(GLX_KEY_SPACE)) paused = !paused;

            // Gezeichnet wird in Fensterkoordinaten, der Viewport in Pixeln.
            const ivec2 size{glx::GetScreenWidth(), glx::GetScreenHeight()};
            const i32 width = glx::GetRenderWidth();
            const i32 height = glx::GetRenderHeight();
            if (width <= 0 || height <= 0) continue;

            if (size != recorded) {
                recordStatic(staticLayer, checker, static_cast<f32>(size.x));
                recorded = size;
            }
            if (ivec2{width, height} != pixelSize) {
                sceneMsaa.resize(width, height);
                sceneResolved.resize(width, height);
                pixelSize = {width, height};
            }

            const f64 now = glxGetTime();
            if (!paused) time += static_cast<f32>(now - previous);
            previous = now;
            const vec2 mouse = shotPath.empty() ? vec2{glx::GetMousePosition()} : vec2{700, 520};
            recordDynamic(dynamicLayer, time, mouse);

            // Globale Abbildung der dynamischen Ebene: leichte Drehung und
            // Zoom um die Bildmitte (Ergebnis = global * lokal). Die statische
            // Ebene bleibt unberührt.
            const vec2 center{static_cast<f32>(size.x) * 0.5f, static_cast<f32>(size.y) * 0.5f};
            dynamicLayer.setGlobalTransform({});
            dynamicLayer.globalTranslate(center);
            dynamicLayer.globalRotate(0.02f * std::sin(time));
            dynamicLayer.globalScale(1.f + 0.02f * std::sin(time * 1.5f));
            dynamicLayer.globalTranslate(-center);

            // Unveränderte Ebenen lädt flush() nicht erneut hoch.
            const glx::CanvasBatch& fixed = staticLayer.flush();
            const glx::CanvasBatch& moving = dynamicLayer.flush();
            sceneMsaa.clear(kBackground);
            renderer.drawInto(fixed, sceneMsaa);
            renderer.drawInto(moving, sceneMsaa);
            glx::ResolveFramebuffer(sceneMsaa, sceneResolved);
            glx::Framebuffer::BindDefault();
            glViewport(0, 0, width, height);
            glBlitNamedFramebuffer(sceneResolved.getId(), 0, 0, 0, width, height, 0, 0, width,
                                   height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glx::DrawFPS(glx::GlxTextAlignH::Right, glx::GlxTextAlignV::Top, kLime);

            if (!shotPath.empty()) {
                std::printf("msaa=%s statisch: %u Instanzen; dynamisch: %u Instanzen\n",
                            glx::ToString(sceneMsaa.getSamples()), fixed.getInstanceCount(),
                            moving.getInstanceCount());
                return writeShot(shotPath, width, height) && glGetError() == GL_NO_ERROR ? 0 : 1;
            }
            glx::EndFrame();
        }
    } catch (const std::exception& error) {
        LOG_ERROR("canvas2d", "Fehler: {}", error.what());
        return 1;
    }
    return 0;
}
