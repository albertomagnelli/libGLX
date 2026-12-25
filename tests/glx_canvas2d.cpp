// Test für Canvas2D + Canvas2DRenderer: rendert headless und prüft Pixel.
// Mit GLX_CANVAS2D_NO_BINDLESS=1 läuft derselbe Test über den Ersatzpfad.
// --shot DATEI schreibt die Übersichtsszene (Format nach Endung).
#include <stdexcept>
#include <cmath>
#include <GLX/Canvas2D.hpp>
#include <GLX/Framebuffer.hpp>
#include <GLX/Canvas2DRenderer.hpp>
#include <GLX/Glx.hpp>
#include <GLX/Image.hpp>
#include <GLX/Logger.hpp>
#include <glad/gl.h>

#include <array>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

constexpr i32 kWidth = 400;
constexpr i32 kHeight = 300;
int failures = 0;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            LOG_ERROR("canvas2d-test", "FEHLER: {} (Zeile {})", #condition, __LINE__);               \
            ++failures;                                                           \
        }                                                                         \
    } while (false)

std::array<u8, 4> pixel(i32 x, i32 y) {
    std::array<u8, 4> rgba{};
    glReadPixels(x, kHeight - 1 - y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    return rgba;
}

bool is(i32 x, i32 y, const glx::Color& c) {
    const auto p = pixel(x, y);
    const bool ok = std::abs(p[0] - c.r) <= 3 && std::abs(p[1] - c.g) <= 3 &&
                    std::abs(p[2] - c.b) <= 3;
    if (!ok) LOG_ERROR("canvas2d-test", "Pixel ({},{}) = ({},{},{})", x, y, p[0], p[1], p[2]);
    return ok;
}

i32 countLit(i32 x0, i32 y0, i32 x1, i32 y1) {
    i32 hits = 0;
    for (i32 y = y0; y < y1; ++y) {
        for (i32 x = x0; x < x1; ++x) hits += pixel(x, y)[0] > 128 ? 1 : 0;
    }
    return hits;
}

// Summe der Deckung in Pixeln entlang einer Zeile (Weiß auf Schwarz).
f32 coverage(i32 x0, i32 x1, i32 y) {
    f32 sum = 0.f;
    for (i32 x = x0; x < x1; ++x) sum += static_cast<f32>(pixel(x, y)[0]) / 255.f;
    return sum;
}

void render(glx::Canvas2D& canvas, glx::Canvas2DRenderer& renderer) {
    const glx::CanvasBatch& batch = canvas.flush();
    CHECK(!canvas.isDirty());
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    glViewport(0, 0, kWidth, kHeight);
    renderer.draw(batch, {static_cast<f32>(kWidth), static_cast<f32>(kHeight)});
    CHECK(glGetError() == GL_NO_ERROR);
}

}  // namespace

int main(int argc, char** argv) {
    glx::GlxInitHints hints;
    hints.width = kWidth;
    hints.height = kHeight;
    hints.visible = false;
    hints.samples = 0;
    const auto init = glx::InitGLX(hints);
    if (!init) {
        LOG_ERROR("canvas2d-test", "InitGLX fehlgeschlagen: {}", init.error());
        return 1;
    }

    // 4x1 Texel: Rot, Grün, Blau, Weiß.
    constexpr std::array<u8, 16> kStripes{255, 0, 0,   255, 0,   255, 0,   255,
                                          0,   0, 255, 255, 255, 255, 255, 255};
    glx::Texture2d stripes = glx::Texture2d::FromImage(
        glx::Image(4, 1, glx::ImageFormat::Rgba, kStripes),
        {.minFilter = glx::TextureFilter::Nearest, .magFilter = glx::TextureFilter::Nearest});

    glx::Canvas2DRenderer renderer;
    glx::Canvas2D canvas(renderer);
    CHECK(canvas.isDirty());

    // ── SDF- und Bitmapschrift sind dieselbe Schrift ────────────────────
    {
        const glx::Font& bitmap = renderer.fontEntry(canvas.bitmapFont()).font;
        const glx::Font& sdf = renderer.fontEntry(canvas.sdfFont()).font;
        CHECK(sdf.isDistanceField());
        CHECK(sdf.getFamily() == bitmap.getFamily());
        CHECK(sdf.getGlyphs().size() == bitmap.getGlyphs().size());
        const f32 scale = bitmap.getMetrics().size / sdf.getMetrics().size;
        for (const u32 c : {u32{'A'}, u32{'G'}, u32{'m'}, u32{0xE4}, u32{0x20AC}}) {
            CHECK(std::abs(sdf.getGlyph(c)->advance * scale - bitmap.getGlyph(c)->advance) < 0.1f);
        }
    }

    // ── Übersichtsszene mit allen Methoden ──────────────────────────────
    canvas.rect({20, 20, 100, 60}, {.fill = glx::RED, .radius = 10});
    canvas.circle({200, 50}, 30, {.fill = glx::GREEN});
    canvas.ellipse({300, 50}, {40, 20}, {.fill = glx::BLUE});
    canvas.rect({20, 100, 100, 60}, {.stroke = glx::WHITE, .width = 1, .radius = 6});
    canvas.polygon(std::array<vec2, 3>{{{20, 200}, {120, 200}, {70, 260}}},
                   {.fill = glx::YELLOW, .stroke = glx::WHITE, .width = 2});
    canvas.line({150, 120}, {250, 120}, {.color = glx::CYAN});
    canvas.polyline(std::array<vec2, 3>{{{150, 135}, {200, 145}, {250, 135}}},
                    {.color = glx::MAGENTA, .width = 3});
    canvas.quadraticSpline(std::array<vec2, 3>{{{150, 170}, {200, 150}, {250, 170}}});
    canvas.cubicSpline(std::array<vec2, 4>{{{150, 190}, {180, 170}, {220, 210}, {250, 190}}});
    canvas.catmullRom(std::array<vec2, 4>{{{270, 120}, {300, 100}, {330, 140}, {360, 120}}});
    canvas.pixel({20, 280}, glx::WHITE);
    canvas.text({40, 280}, "Hello Canvas2D");
    canvas.text({220, 280}, "GLX", {.font = canvas.sdfFont(), .size = 32});
    canvas.image({320, 200, 60, 40}, stripes, {.radius = 6});
    {
        canvas.pushMatrix();
        canvas.translate({330, 110});
        canvas.rotate(0.4f);
        canvas.translate({-330, -110});
        canvas.rect({310, 90, 40, 40}, {.fill = glx::ORANGE, .radius = 4});
        canvas.popMatrix();
    }
    render(canvas, renderer);
    CHECK(is(70, 50, glx::RED));
    CHECK(is(200, 50, glx::GREEN));
    CHECK(is(300, 50, glx::BLUE));
    CHECK(is(70, 220, glx::YELLOW));
    CHECK(is(200, 120, glx::CYAN));
    CHECK(is(20, 130, glx::WHITE));
    CHECK(is(20, 280, glx::WHITE));
    CHECK(is(330, 110, glx::ORANGE));
    CHECK(countLit(40, 262, 210, 296) > 100);
    CHECK(countLit(220, 250, 340, 296) > 100);
    std::printf("bindless=%d instances=%u commands=%u drawCalls=%u\n",
                renderer.usesBindlessTextures(), canvas.flush().getInstanceCount(),
                canvas.flush().getCommandCount(), renderer.getDrawCallCount());
    if (renderer.usesBindlessTextures()) CHECK(renderer.getDrawCallCount() == 1);
    if (argc > 2 && std::string(argv[1]) == "--shot") {
        std::vector<u8> rgba(static_cast<usize>(kWidth) * kHeight * 4u);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadBuffer(GL_BACK);
        glReadPixels(0, 0, kWidth, kHeight, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        glx::Image image(kWidth, kHeight, glx::ImageFormat::Rgba, rgba);
        image.flipVertically();
        glx::ImageIO::Save(image, argv[2]);
    }

    // ── Aufzeichnung bleibt nach flush() erhalten ───────────────────────
    canvas.pixel({390, 290}, glx::WHITE);
    CHECK(canvas.isDirty());
    render(canvas, renderer);
    CHECK(is(70, 50, glx::RED));
    CHECK(is(390, 290, glx::WHITE));

    // ── Text ist ein Command ────────────────────────────────────────────
    canvas.clear();
    canvas.text({10, 100}, "MMMMMMMMMM");
    render(canvas, renderer);
    CHECK(canvas.flush().getInstanceCount() == 10);
    CHECK(canvas.flush().getCommandCount() == 1);

    // ── Bitmapschrift ist pixelgenau: Bild = Atlas ──────────────────────
    canvas.clear();
    canvas.text({50.3f, 100.6f}, "H");
    render(canvas, renderer);
    {
        const glx::Font& font = renderer.fontEntry(canvas.bitmapFont()).font;
        const glx::FontBinaryGlyph* h = font.getGlyph('H');
        const i32 x0 = static_cast<i32>(std::floor(50.3f + h->bearing.x + 0.5f));
        const i32 y0 = static_cast<i32>(std::floor(100.6f - h->bearing.y + 0.5f));
        i32 wrong = 0;
        for (i32 y = 0; y < static_cast<i32>(h->atlas.height); ++y) {
            for (i32 x = 0; x < static_cast<i32>(h->atlas.width); ++x) {
                const i32 expected = font.getAtlas().getPixel(
                    static_cast<i32>(h->atlas.x) + x, static_cast<i32>(h->atlas.y) + y)[0];
                wrong += std::abs(pixel(x0 + x, y0 + y)[0] - expected) > 2 ? 1 : 0;
            }
        }
        CHECK(wrong == 0);
    }

    // ── Regression: neue Schrift bekommt ihren eigenen Atlas ────────────
    canvas.clear();
    canvas.text({10, 100}, "MMMM");
    render(canvas, renderer);
    const i32 small = countLit(0, 40, 200, 120);
    const glx::FontId big = renderer.addFont(glx::Font::LoadDefault(30.f));
    canvas.clear();
    canvas.text({10, 100}, "MMMM", {.font = big});
    render(canvas, renderer);
    CHECK(countLit(0, 40, 200, 120) > small * 2);

    // ── Regression: clear() und Scope setzen die Transformation zurück ──
    {
        canvas.pushMatrix();
        canvas.translate({200, 150});
        canvas.rotate(1.5707963f);
        canvas.translate({-200, -150});
        canvas.clear();
        canvas.rect({240, 145, 40, 10}, {.fill = glx::WHITE});
        canvas.popMatrix();
    }
    render(canvas, renderer);
    CHECK(is(260, 150, glx::WHITE));

    // ── Regression: Pixel und Linien sind immer gefüllt ─────────────────
    canvas.clear();
    canvas.pixel({50, 50}, glx::WHITE);
    canvas.line({100, 50}, {150, 50}, {.width = 9});
    render(canvas, renderer);
    CHECK(is(50, 50, glx::WHITE));
    CHECK(is(125, 50, glx::WHITE));

    // ── Regression: UVs beziehen sich auf das Rechteck, nicht die Zugabe ─
    canvas.clear();
    canvas.image({100, 100, 16, 8}, stripes);
    render(canvas, renderer);
    CHECK(is(103, 104, glx::Color{255, 0, 0}));
    CHECK(is(105, 104, glx::Color{0, 255, 0}));
    CHECK(is(111, 104, glx::Color{0, 0, 255}));
    CHECK(is(113, 104, glx::Color{255, 255, 255}));

    // ── Regression: Breiten skalieren bei Formen und Meshes gleich ──────
    canvas.clear();
    {
        canvas.pushMatrix();
        canvas.scale({4, 4});
        canvas.rect({10, 10, 20, 20}, {.stroke = glx::WHITE, .width = 2});
        canvas.polygon(std::array<vec2, 4>{{{50, 10}, {70, 10}, {70, 30}, {50, 30}}},
                       {.stroke = glx::WHITE, .width = 2});
        canvas.popMatrix();
    }
    render(canvas, renderer);
    CHECK(std::abs(coverage(25, 56, 80) - 8.f) < 0.1f);    // Form
    CHECK(std::abs(coverage(185, 216, 80) - 8.f) < 0.1f);  // Mesh

    // ── Reihenfolge über Texturwechsel hinweg ───────────────────────────
    canvas.clear();
    canvas.image({100, 100, 40, 40}, stripes);
    canvas.text({100, 130}, "MM");
    canvas.image({100, 100, 40, 40}, stripes);
    canvas.rect({100, 100, 10, 10}, {.fill = glx::WHITE});
    render(canvas, renderer);
    CHECK(is(125, 125, glx::Color{0, 0, 255}));
    CHECK(is(105, 105, glx::WHITE));
    CHECK(renderer.getDrawCallCount() == (renderer.usesBindlessTextures() ? 1u : 3u));

    // ── Ein Renderer, mehrere Batches ───────────────────────────────────
    {
        glx::Canvas2D back(renderer);
        glx::Canvas2D front(renderer);
        back.rect({50, 50, 100, 100}, {.fill = glx::RED});
        front.rect({100, 100, 100, 100}, {.fill = glx::GREEN});
        front.text({100, 40}, "MM");
        const glx::CanvasBatch& backBatch = back.flush();
        const glx::CanvasBatch& frontBatch = front.flush();
        const auto drawBoth = [&] {
            glClear(GL_COLOR_BUFFER_BIT);
            renderer.draw(backBatch, {400.f, 300.f});
            renderer.draw(frontBatch, {400.f, 300.f});
            CHECK(glGetError() == GL_NO_ERROR);
        };
        drawBoth();
        CHECK(is(70, 70, glx::RED));
        CHECK(is(125, 125, glx::GREEN));  // Reihenfolge der draw()-Aufrufe
        CHECK(is(180, 180, glx::GREEN));

        // Neue Aufzeichnung in einer Ebene lässt die andere unberührt.
        back.clear();
        back.rect({250, 50, 40, 40}, {.fill = glx::BLUE});
        CHECK(&back.flush() == &backBatch);
        drawBoth();
        CHECK(is(70, 70, glx::BLACK));
        CHECK(is(270, 70, glx::BLUE));
        CHECK(is(180, 180, glx::GREEN));
        CHECK(countLit(98, 20, 140, 42) > 10);
    }

    // ── Transformationsstack wie glPushMatrix/glPopMatrix ───────────────
    {
        canvas.clear();
        canvas.pushMatrix();
        canvas.translate({100.f, 100.f});
        canvas.rotate(1.5707963f);
        canvas.scale(2.f);
        canvas.rect({0.f, 0.f, 10.f, 4.f}, {.fill = glx::RED});
        canvas.popMatrix();
        canvas.rect({0.f, 0.f, 10.f, 4.f}, {.fill = glx::GREEN});
        render(canvas, renderer);
        CHECK(is(96, 110, glx::RED));
        CHECK(is(5, 2, glx::GREEN));
        CHECK(!is(98, 102, glx::GREEN));
    }
    {
        canvas.clear();
        canvas.pushMatrix();
        canvas.translate({50.f, 50.f});
        canvas.rotate(1.5707963f);
        canvas.loadIdentity();
        canvas.rect({10.f, 10.f, 20.f, 10.f}, {.fill = glx::BLUE});
        canvas.popMatrix();
        render(canvas, renderer);
        CHECK(is(20, 15, glx::BLUE));
    }
    {
        bool threw = false;
        try {
            canvas.popMatrix();
        } catch (const std::logic_error&) {
            threw = true;
        }
        CHECK(threw);
    }

    // ── Affine2: fließende Kette ────────────────────────────────────────
    {
        const auto near = [](const vec2 a, const vec2 b) {
            return std::abs(a.x - b.x) < 1e-4f && std::abs(a.y - b.y) < 1e-4f;
        };
        // Identität
        CHECK(near(glx::Affine2{}.apply({3.f, 4.f}), {3.f, 4.f}));
        // Kette links-nach-rechts = Matrixprodukt translate * rotate * scale,
        // dieselbe Reihenfolge wie canvas.translate(); canvas.rotate(); canvas.scale()
        const glx::Affine2 chain = glx::Affine2{}.translated({10.f, 0.f}).rotated(1.5707963f);
        CHECK(near(chain.apply({1.f, 0.f}), {10.f, 1.f}));
        // uniformes Skalieren + mehrere Schritte
        const glx::Affine2 full =
            glx::Affine2{}.translated({5.f, 5.f}).rotated(1.5707963f).scaled(2.f);
        CHECK(near(full.apply({1.f, 0.f}), {5.f, 7.f}));
        // Drehung um und Skalierung um einen Punkt
        CHECK(near(glx::Affine2{}.rotatedAround({10.f, 10.f}, 1.5707963f).apply({12.f, 10.f}),
                   {10.f, 12.f}));
        CHECK(near(glx::Affine2{}.scaledAround({10.f, 10.f}, 2.f).apply({12.f, 10.f}),
                   {14.f, 10.f}));
        // Statische Erzeuger bleiben
        CHECK(near(glx::Affine2::translation({1.f, 2.f}).apply({0.f, 0.f}), {1.f, 2.f}));
        CHECK(near(glx::Affine2::scaling(2.f).apply({1.f, 1.f}), {2.f, 2.f}));
        // Verkettung mit operator*: a * b wendet zuerst b an
        const glx::Affine2 a = glx::Affine2::translation({10.f, 0.f});
        const glx::Affine2 b = glx::Affine2::rotation(1.5707963f);
        CHECK(near((a * b).apply({1.f, 0.f}), {10.f, 1.f}));
    }

    // ── Globale affine Transformation ───────────────────────────────────
    {
        canvas.clear();
        canvas.globalTranslate({50, 30});
        canvas.globalScale(2.f);
        canvas.rect({10, 10, 20, 10}, {.fill = glx::RED});
        // lokal (10..30, 10..20) * 2 + (50,30) = (70..110, 50..70)
        render(canvas, renderer);
        CHECK(is(90, 60, glx::RED));
        CHECK(!is(40, 40, glx::RED));

        // Lokale Transformation kommt dazu: global * lokal
        canvas.clear();
        canvas.setGlobalTransform(glx::Affine2::scaling({2.f, 2.f}));
        canvas.pushMatrix();
        canvas.translate({10, 10});
        canvas.rect({0, 0, 10, 10}, {.fill = glx::GREEN});
        canvas.popMatrix();
        render(canvas, renderer);
        CHECK(is(30, 30, glx::GREEN));

        // Drehung um den Ursprung: (x, y) -> (-y, x)
        canvas.clear();
        canvas.setGlobalTransform({});
        canvas.globalRotate(1.5707963f);
        canvas.rect({100, -100, 10, 10}, {.fill = glx::RED});  // -> x 90..100, y 100..110
        render(canvas, renderer);
        CHECK(is(95, 105, glx::RED));

        // clear(), loadIdentity() und push/pop lassen die globale Abbildung stehen.
        canvas.clear();
        canvas.pushMatrix();
        canvas.loadIdentity();
        canvas.rect({100, -100, 10, 10}, {.fill = glx::BLUE});
        canvas.popMatrix();
        render(canvas, renderer);
        CHECK(is(95, 105, glx::BLUE));

        // Zurücksetzen
        canvas.setGlobalTransform({});
        canvas.clear();
        canvas.rect({10, 10, 10, 10}, {.fill = glx::WHITE});
        render(canvas, renderer);
        CHECK(is(15, 15, glx::WHITE));
        CHECK(!is(95, 105, glx::BLUE));
    }

    // ── Framebuffer als Renderziel, MSAA 0..16 ───────────────────────────
    {
        CHECK(glx::ToSampleCount(0) == glx::SampleCount::None);
        CHECK(glx::ToSampleCount(1) == glx::SampleCount::One);
        CHECK(glx::ToSampleCount(2) == glx::SampleCount::Two);
        CHECK(glx::ToSampleCount(3) == glx::SampleCount::Four);
        CHECK(glx::ToSampleCount(5) == glx::SampleCount::Eight);
        CHECK(glx::ToSampleCount(9) == glx::SampleCount::Sixteen);
        CHECK(glx::ToSampleCount(16) == glx::SampleCount::Sixteen);

        glx::Framebuffer plain(kWidth, kHeight, {.samples = glx::SampleCount::None});
        CHECK(!plain.isMultisampled());
        CHECK(plain.getSampleCount() == 1);
        plain.resize(ivec2{200, 100});
        CHECK(plain.getWidth() == 200 && plain.getHeight() == 100);
        plain.resize(ivec2{kWidth, kHeight});
        CHECK(plain.getWidth() == kWidth && plain.getHeight() == kHeight);
    }

    // In ein Framebuffer-Ziel rendern; Bindung und Viewport werden wiederhergestellt.
    {
        canvas.clear();
        canvas.rect({100, 100, 80, 60}, {.fill = glx::RED});
        const glx::CanvasBatch& batch = canvas.flush();

        glx::Framebuffer plain(kWidth, kHeight);
        plain.clear(glx::Color{0, 0, 0, 255});
        glViewport(0, 0, 123, 77);
        renderer.drawInto(batch, plain);
        CHECK(glGetError() == GL_NO_ERROR);

        GLint fb = -1, vp[4] = {};
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fb);
        glGetIntegerv(GL_VIEWPORT, vp);
        CHECK(fb == 0);
        CHECK(vp[0] == 0 && vp[1] == 0 && vp[2] == 123 && vp[3] == 77);
        glViewport(0, 0, kWidth, kHeight);

        u8 rgba[4] = {};
        CHECK(plain.readPixel(120, kHeight - 1 - 110, rgba));
        CHECK(std::abs(rgba[0] - glx::RED.r) <= 3 && std::abs(rgba[1] - glx::RED.g) <= 3 &&
              std::abs(rgba[2] - glx::RED.b) <= 3);

        // MSAA-Stufen 0..16: 0/1 bitgleich zum Referenzbild, ab 2 geglättete Kanten.
        canvas.clear();
        canvas.polygon(std::array<vec2, 3>{{{40, 40}, {340, 240}, {60, 260}}},
                       {.fill = glx::RED});
        const glx::CanvasBatch& tri = canvas.flush();

        glx::Framebuffer reference(kWidth, kHeight);
        reference.clear(glx::Color{0, 0, 0, 255});
        renderer.drawInto(tri, reference);
        const glx::Image expected = reference.readPixels();
        CHECK(expected.getWidth() == kWidth && expected.getHeight() == kHeight);

        const usize bytes = static_cast<usize>(kWidth) * static_cast<usize>(kHeight) * 4u;
        for (const i32 wanted : {0, 1, 2, 4, 8, 16}) {
            const glx::SampleCount count = glx::ClampSampleCount(glx::ToSampleCount(wanted));
            glx::Framebuffer target(kWidth, kHeight, {.samples = count});
            target.clear(glx::Color{0, 0, 0, 255});
            renderer.drawInto(tri, target);
            CHECK(glGetError() == GL_NO_ERROR);
            CHECK(target.getSampleCount() == glx::ToSamples(count));

            glx::Framebuffer resolved(kWidth, kHeight);
            glx::Image actual;
            if (target.isMultisampled()) {
                glx::ResolveFramebuffer(target, resolved);
                actual = resolved.readPixels();
            } else {
                actual = target.readPixels();
            }
            CHECK(actual.getWidth() == expected.getWidth());
            CHECK(actual.getHeight() == expected.getHeight());
            usize differing = 0;
            for (usize i = 0; i + 3 < bytes; i += 4) {
                if (std::memcmp(expected.getData() + i, actual.getData() + i, 4) != 0) {
                    ++differing;
                }
            }
            if (count == glx::SampleCount::None || count == glx::SampleCount::One) {
                CHECK(differing == 0);
            } else {
                CHECK(differing > 0);
            }
        }
    }

    std::printf("Canvas2D-Test: %d Fehler\n", failures);
    return failures == 0 ? 0 : 1;
}
