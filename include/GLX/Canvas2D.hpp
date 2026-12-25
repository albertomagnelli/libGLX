//
// Canvas2D – sammelt 2D-Zeichenbefehle auf der CPU (keine GL-Aufrufe).
//
// flush() lädt die Aufzeichnung in den eigenen CanvasBatch und gibt ihn
// zurück; ohne Änderung wird nichts hochgeladen. Die Aufzeichnung bleibt bis
// clear() erhalten. Mehrere Canvas2D (Ebenen) teilen sich einen Renderer.
//
// Koordinaten: (0,0) oben links, y nach unten, ganze Zahlen treffen
// Pixelmittelpunkte. Winkel im Bogenmaß. Alle Breiten und Radien sind lokale
// Einheiten und skalieren mit der Transformation. Transformationen: Stack wie
// in Legacy-OpenGL (pushMatrix/popMatrix mit translate/rotate/scale).
//
//   glx::Canvas2DRenderer renderer;
//   glx::Canvas2D canvas(renderer);
//   canvas.rect({20, 20, 300, 120}, {.fill = glx::BLUE, .stroke = glx::WHITE,
//                                    .width = 2, .radius = 12});
//   canvas.pushMatrix();
//   canvas.translate({330, 110});
//   canvas.rotate(0.4f);
//   canvas.translate({-330, -110});
//   canvas.rect({310, 90, 40, 40}, {.fill = glx::ORANGE});
//   canvas.popMatrix();
//   canvas.text({40, 280}, "Hallo", {.color = glx::WHITE});
//   renderer.draw(canvas.flush(), viewportSize);
//
#pragma once

#include "CanvasBatch.hpp"
#include "Color.hpp"
#include "Geometry.hpp"
#include "Texture.hpp"
#include "Types.hpp"

#include <cmath>
#include <span>
#include <string_view>
#include <vector>

namespace glx {

class Canvas2DRenderer;

// 2D-affine Abbildung p -> linear * p + offset.
// Die fließenden Methoden hängen hinten an, die Kette liest sich wie das
// Matrixprodukt von links nach rechts (gleiche Reihenfolge wie
// canvas.translate(); canvas.rotate(); canvas.scale()):
//   Affine2{}.translated({10, 20}).rotated(0.5f).scaled(2.f)
//   == translation({10,20}) * rotation(0.5f) * scaling(2.f)
struct Affine2 {
    mat2 linear{1.f};
    vec2 offset{0.f};

    [[nodiscard]] static Affine2 translation(const vec2 t) {
        return {.linear = mat2{1.f}, .offset = t};
    }
    [[nodiscard]] static Affine2 scaling(const vec2 s) {
        return {.linear = mat2{vec2{s.x, 0.f}, vec2{0.f, s.y}}, .offset = vec2{0.f}};
    }
    [[nodiscard]] static Affine2 scaling(const f32 s) { return scaling({s, s}); }
    [[nodiscard]] static Affine2 rotation(const f32 angle) {
        const f32 c = std::cos(angle);
        const f32 s = std::sin(angle);
        return {.linear = mat2{vec2{c, s}, vec2{-s, c}}, .offset = vec2{0.f}};
    }

    [[nodiscard]] Affine2 translated(const vec2 t) const { return *this * translation(t); }
    [[nodiscard]] Affine2 rotated(const f32 angle) const { return *this * rotation(angle); }
    [[nodiscard]] Affine2 scaled(const vec2 s) const { return *this * scaling(s); }
    [[nodiscard]] Affine2 scaled(const f32 s) const { return scaled({s, s}); }
    [[nodiscard]] Affine2 rotatedAround(const vec2 pivot, const f32 angle) const {
        return *this * translation(pivot) * rotation(angle) * translation(-pivot);
    }
    [[nodiscard]] Affine2 scaledAround(const vec2 pivot, const vec2 s) const {
        return *this * translation(pivot) * scaling(s) * translation(-pivot);
    }
    [[nodiscard]] Affine2 scaledAround(const vec2 pivot, const f32 s) const {
        return scaledAround(pivot, {s, s});
    }

    [[nodiscard]] vec2 apply(const vec2 p) const { return linear * p + offset; }
    // a * b wendet zuerst b an, dann a.
    [[nodiscard]] friend Affine2 operator*(const Affine2& a, const Affine2& b) {
        return {.linear = a.linear * b.linear, .offset = a.apply(b.offset)};
    }
};

// Verweis auf eine beim Renderer registrierte Schrift.
struct FontId {
    static constexpr u32 kDefault = ~0u;  // Standard-Bitmapschrift
    u32 index{kDefault};
};

// Stil für Flächen. Unsichtbar ist, was nicht gesetzt wird.
struct Style {
    Color fill{0, 0, 0, 0};
    Color stroke{0, 0, 0, 0};
    f32 width{0.f};   // Konturbreite, mittig auf der Kante
    f32 radius{0.f};  // Eckenradius (nur rect)
};

struct LineStyle {
    Color color{255, 255, 255, 255};
    f32 width{1.f};
};

struct TextStyle {
    FontId font{};
    f32 size{0.f};  // 0 = native Größe der Schrift
    Color color{255, 255, 255, 255};
};

struct ImageStyle {
    Color tint{255, 255, 255, 255};
    f32 radius{0.f};
};

class Canvas2D {
public:
    // Der Renderer muss länger leben als das Canvas.
    explicit Canvas2D(Canvas2DRenderer& renderer);

    void clear();
    const CanvasBatch& flush();
    [[nodiscard]] bool isDirty() const noexcept { return m_dirty; }

    // Transformationsstack wie glPushMatrix/glPopMatrix: pushMatrix() merkt
    // sich die aktuelle Abbildung, popMatrix() stellt sie wieder her.
    // translate/rotate/scale wirken auf die aktuelle Abbildung und hängen
    // sich rechts an (wie glTranslatef/glRotatef/glScalef). Winkel im
    // Bogenmaß. Jeder pushMatrix() braucht ein popMatrix() im selben Block.
    void pushMatrix();
    void popMatrix();  // wirft std::logic_error, wenn der Stack leer ist
    void loadIdentity();
    void translate(vec2 t);
    void rotate(f32 angle);
    void scale(vec2 s);
    void scale(f32 s);

    // Globale affine Abbildung (z. B. Ansicht/Kamera): wirkt zusätzlich auf
    // alles, Ergebnis = global * lokal. clear(), loadIdentity() und
    // pushMatrix()/popMatrix() lassen sie unverändert.
    // setGlobalTransform() ersetzt sie; die drei Methoden darunter hängen
    // rechts an (wie translate/rotate/scale für die lokale Matrix).
    void setGlobalTransform(const Affine2& transform);
    [[nodiscard]] const Affine2& getGlobalTransform() const noexcept { return m_global; }
    void globalTranslate(vec2 t);
    void globalRotate(f32 angle);
    void globalScale(vec2 s);
    void globalScale(f32 s);

    [[nodiscard]] FontId bitmapFont() const noexcept { return m_bitmapFont; }
    [[nodiscard]] FontId sdfFont() const noexcept { return m_sdfFont; }

    void pixel(vec2 position, Color color);
    void pixels(std::span<const vec2> positions, Color color);
    void line(vec2 start, vec2 end, const LineStyle& style = {});

    void rect(const Rectangle& rectangle, const Style& style);
    void circle(vec2 center, f32 radius, const Style& style);
    void ellipse(vec2 center, vec2 radii, const Style& style);
    void polygon(std::span<const vec2> points, const Style& style);

    void polyline(std::span<const vec2> points, const LineStyle& style = {});
    void quadraticSpline(std::span<const vec2> points, const LineStyle& style = {});
    void cubicSpline(std::span<const vec2> points, const LineStyle& style = {});
    void catmullRom(std::span<const vec2> points, const LineStyle& style = {});

    // position = Anfang der Grundlinie; Rückgabe = Stiftposition danach.
    vec2 text(vec2 position, std::string_view utf8, const TextStyle& style = {});

    // Die Textur muss leben, solange die Aufzeichnung gezeichnet wird.
    void image(const Rectangle& rectangle, Texture2d& texture, const ImageStyle& style = {});

private:
    [[nodiscard]] CanvasInstance makeInstance(CanvasKind kind) const;
    void push(const CanvasInstance& instance, CanvasMeshRange mesh);
    void pushQuad(const CanvasInstance& instance);
    void pushShape(CanvasKind kind, vec2 center, vec2 halfSize, const Style& style);
    void pushMesh(std::span<const vec2> points, std::span<const u32> indices, Color color);
    void stroke(std::span<const vec2> points, bool closed, const LineStyle& style);
    [[nodiscard]] u32 registerTexture(Texture2d& texture);

    Canvas2DRenderer& m_renderer;
    FontId m_bitmapFont;
    FontId m_sdfFont;
    Affine2 m_transform{};
    Affine2 m_global{};
    std::vector<Affine2> m_stack;
    CanvasRecording m_recording;
    CanvasBatch m_batch;
    std::vector<vec2> m_scratch;
    bool m_dirty{true};
};

}  // namespace glx
