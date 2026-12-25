//
// Canvas2D.cpp – reine CPU-Aufzeichnung, keine OpenGL-Aufrufe.
//
#include "GLX/Canvas2D.hpp"
#include "GLX/Canvas2DRenderer.hpp"

#include <stdexcept>
#include <mapbox/earcut.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace glx {
namespace {

constexpr u32 kSplineSegments = 16;
constexpr f32 kMiterLimit = 2.0f;
constexpr CanvasMeshRange kUnitQuad{6, 0};

[[nodiscard]] u32 packColor(const Color& c) noexcept {
    return static_cast<u32>(c.r) | (static_cast<u32>(c.g) << 8) |
           (static_cast<u32>(c.b) << 16) | (static_cast<u32>(c.a) << 24);
}

[[nodiscard]] vec2 perp(vec2 v) noexcept { return {-v.y, v.x}; }

[[nodiscard]] vec2 safeNormalize(vec2 v) noexcept {
    const f32 length = glm::length(v);
    return length > 1e-6f ? v / length : vec2{1.f, 0.f};
}

// Liest das nächste UTF-8-Zeichen; ungültige Bytes werden zu U+FFFD.
[[nodiscard]] u32 nextCodepoint(std::string_view text, usize& i) noexcept {
    const u8 lead = static_cast<u8>(text[i++]);
    if (lead < 0x80u) return lead;
    const u32 extra = (lead & 0xE0u) == 0xC0u   ? 1u
                      : (lead & 0xF0u) == 0xE0u ? 2u
                      : (lead & 0xF8u) == 0xF0u ? 3u
                                                : 0u;
    if (extra == 0 || i + extra > text.size()) return 0xFFFDu;
    u32 codepoint = lead & (0x3Fu >> extra);
    for (u32 k = 0; k < extra; ++k) {
        codepoint = (codepoint << 6) | (static_cast<u8>(text[i++]) & 0x3Fu);
    }
    return codepoint;
}

}  // namespace

Canvas2D::Canvas2D(Canvas2DRenderer& renderer)
    : m_renderer(renderer),
      m_bitmapFont(renderer.defaultBitmapFont()),
      m_sdfFont(renderer.defaultSdfFont()) {
    clear();
}

void Canvas2D::clear() {
    m_recording.instances.clear();
    m_recording.meshes.clear();
    m_recording.textures.assign(1, nullptr);
    // Das Unit-Quad liegt immer am Anfang der Geometrie.
    m_recording.vertices.assign({{-1.f, -1.f}, {-1.f, 1.f}, {1.f, -1.f}, {1.f, 1.f}});
    m_recording.indices.assign({0, 1, 2, 2, 1, 3});
    // clear() setzt nur die aktuelle Matrix zurück; der Stack bleibt gültig.
    m_transform = {};
    m_dirty = true;
}

void Canvas2D::pushMatrix() { m_stack.push_back(m_transform); }

void Canvas2D::popMatrix() {
    if (m_stack.empty()) {
        throw std::logic_error("Canvas2D: popMatrix() ohne pushMatrix()");
    }
    m_transform = m_stack.back();
    m_stack.pop_back();
}

void Canvas2D::loadIdentity() { m_transform = {}; }

void Canvas2D::translate(const vec2 t) { m_transform = m_transform * Affine2::translation(t); }

void Canvas2D::rotate(const f32 angle) { m_transform = m_transform * Affine2::rotation(angle); }

void Canvas2D::scale(const vec2 s) { m_transform = m_transform * Affine2::scaling(s); }

void Canvas2D::scale(const f32 s) { scale({s, s}); }

void Canvas2D::setGlobalTransform(const Affine2& transform) { m_global = transform; }

void Canvas2D::globalTranslate(const vec2 t) { m_global = m_global * Affine2::translation(t); }

void Canvas2D::globalRotate(const f32 angle) { m_global = m_global * Affine2::rotation(angle); }

void Canvas2D::globalScale(const vec2 s) { m_global = m_global * Affine2::scaling(s); }

void Canvas2D::globalScale(const f32 s) { globalScale({s, s}); }

const CanvasBatch& Canvas2D::flush() {
    if (m_dirty) {
        m_renderer.upload(m_recording, m_batch);
        m_dirty = false;
    }
    return m_batch;
}

CanvasInstance Canvas2D::makeInstance(CanvasKind kind) const {
    CanvasInstance instance;
    const Affine2 combined = m_global * m_transform;
    instance.axes = combined.linear;
    instance.origin = combined.offset;
    instance.kindFlags = static_cast<u32>(kind);
    return instance;
}

void Canvas2D::push(const CanvasInstance& instance, CanvasMeshRange mesh) {
    m_recording.instances.push_back(instance);
    m_recording.meshes.push_back(mesh);
    m_dirty = true;
}

void Canvas2D::pushQuad(const CanvasInstance& instance) { push(instance, kUnitQuad); }

void Canvas2D::pushShape(CanvasKind kind, vec2 center, vec2 halfSize, const Style& style) {
    const bool hasStroke = style.width > 0.f && style.stroke.a > 0;
    if (style.fill.a == 0 && !hasStroke) return;
    CanvasInstance instance = makeInstance(kind);
    instance.center = center;
    instance.halfSize = halfSize;
    instance.fill = packColor(style.fill);
    instance.radius = std::clamp(style.radius, 0.f, std::min(halfSize.x, halfSize.y));
    if (hasStroke) {
        instance.stroke = packColor(style.stroke);
        instance.strokeWidth = style.width;
    }
    pushQuad(instance);
}

void Canvas2D::pushMesh(std::span<const vec2> points, std::span<const u32> indices,
                        Color color) {
    if (indices.empty()) return;
    const u32 base = static_cast<u32>(m_recording.vertices.size());
    const CanvasMeshRange mesh{static_cast<u32>(indices.size()),
                               static_cast<u32>(m_recording.indices.size())};
    m_recording.vertices.insert(m_recording.vertices.end(), points.begin(), points.end());
    for (const u32 index : indices) m_recording.indices.push_back(base + index);
    CanvasInstance instance = makeInstance(CanvasKind::Mesh);
    instance.fill = packColor(color);
    push(instance, mesh);
}

void Canvas2D::pixel(vec2 position, Color color) {
    pushShape(CanvasKind::Box, position, {0.5f, 0.5f}, {.fill = color});
}

void Canvas2D::pixels(std::span<const vec2> positions, Color color) {
    for (const vec2& position : positions) pixel(position, color);
}

void Canvas2D::line(vec2 start, vec2 end, const LineStyle& style) {
    if (style.width <= 0.f || style.color.a == 0) return;
    const vec2 delta = end - start;
    const vec2 direction = safeNormalize(delta);
    const f32 half = style.width * 0.5f;
    // Gedrehte Box mit runden Enden; die Drehung steckt in der Instanz.
    pushMatrix();
    m_transform = m_transform * Affine2{mat2{direction, perp(direction)}, (start + end) * 0.5f};
    pushShape(CanvasKind::Box, {0.f, 0.f}, {glm::length(delta) * 0.5f + half, half},
              {.fill = style.color, .radius = half});
    popMatrix();
}

void Canvas2D::rect(const Rectangle& rectangle, const Style& style) {
    if (rectangle.isEmpty()) return;
    pushShape(CanvasKind::Box, rectangle.getCenter(), rectangle.getSize() * 0.5f, style);
}

void Canvas2D::circle(vec2 center, f32 radius, const Style& style) {
    ellipse(center, {radius, radius}, style);
}

void Canvas2D::ellipse(vec2 center, vec2 radii, const Style& style) {
    if (radii.x <= 0.f || radii.y <= 0.f) return;
    pushShape(CanvasKind::Ellipse, center, radii, style);
}

void Canvas2D::polygon(std::span<const vec2> points, const Style& style) {
    if (points.size() < 3) return;
    if (style.fill.a > 0) {
        std::vector<std::vector<std::array<f64, 2>>> rings(1);
        rings[0].reserve(points.size());
        for (const vec2& p : points) rings[0].push_back({p.x, p.y});
        const std::vector<u32> triangles = mapbox::earcut<u32>(rings);
        pushMesh(points, triangles, style.fill);
    }
    stroke(points, true, {style.stroke, style.width});
}

void Canvas2D::stroke(std::span<const vec2> points, bool closed, const LineStyle& style) {
    const usize count = points.size();
    if (count < 2 || style.width <= 0.f || style.color.a == 0) return;
    const f32 half = style.width * 0.5f;

    std::vector<vec2> band;
    band.reserve(count * 2);
    for (usize i = 0; i < count; ++i) {
        const vec2 p = points[i];
        const bool hasPrevious = closed || i > 0;
        const bool hasNext = closed || i + 1 < count;
        const vec2 in = hasPrevious ? p - points[(i + count - 1) % count] : vec2{0.f};
        const vec2 out = hasNext ? points[(i + 1) % count] - p : vec2{0.f};
        const vec2 n0 = perp(safeNormalize(hasPrevious ? in : out));
        const vec2 n1 = perp(safeNormalize(hasNext ? out : in));
        vec2 miter = n0 + n1;
        const f32 denominator = glm::dot(miter, n0);
        if (std::abs(denominator) < 1e-3f) {
            miter = n0;
        } else {
            miter /= denominator;
            const f32 length = glm::length(miter);
            if (length > kMiterLimit) miter *= kMiterLimit / length;
        }
        band.push_back(p + miter * half);
        band.push_back(p - miter * half);
    }

    const usize segments = closed ? count : count - 1;
    std::vector<u32> indices;
    indices.reserve(segments * 6);
    for (usize i = 0; i < segments; ++i) {
        const u32 a = static_cast<u32>(i * 2);
        const u32 b = static_cast<u32>(((i + 1) % count) * 2);
        indices.insert(indices.end(), {a, a + 1, b, a + 1, b + 1, b});
    }
    pushMesh(band, indices, style.color);
}

void Canvas2D::polyline(std::span<const vec2> points, const LineStyle& style) {
    stroke(points, false, style);
}

void Canvas2D::quadraticSpline(std::span<const vec2> points, const LineStyle& style) {
    if (points.size() < 3) return;
    m_scratch.assign(1, points[0]);
    for (usize i = 1; i + 1 < points.size(); i += 2) {
        const vec2 p0 = m_scratch.back();
        for (u32 k = 1; k <= kSplineSegments; ++k) {
            const f32 t = static_cast<f32>(k) / kSplineSegments;
            const f32 u = 1.f - t;
            m_scratch.push_back(u * u * p0 + 2.f * u * t * points[i] + t * t * points[i + 1]);
        }
    }
    stroke(m_scratch, false, style);
}

void Canvas2D::cubicSpline(std::span<const vec2> points, const LineStyle& style) {
    if (points.size() < 4) return;
    m_scratch.assign(1, points[0]);
    for (usize i = 1; i + 2 < points.size(); i += 3) {
        const vec2 p0 = m_scratch.back();
        for (u32 k = 1; k <= kSplineSegments; ++k) {
            const f32 t = static_cast<f32>(k) / kSplineSegments;
            const f32 u = 1.f - t;
            m_scratch.push_back(u * u * u * p0 + 3.f * u * u * t * points[i] +
                                3.f * u * t * t * points[i + 1] + t * t * t * points[i + 2]);
        }
    }
    stroke(m_scratch, false, style);
}

void Canvas2D::catmullRom(std::span<const vec2> points, const LineStyle& style) {
    const usize count = points.size();
    if (count < 2) return;
    m_scratch.assign(1, points[0]);
    for (usize i = 0; i + 1 < count; ++i) {
        const vec2 p0 = points[i > 0 ? i - 1 : 0];
        const vec2 p1 = points[i];
        const vec2 p2 = points[i + 1];
        const vec2 p3 = points[std::min(i + 2, count - 1)];
        for (u32 k = 1; k <= kSplineSegments; ++k) {
            const f32 t = static_cast<f32>(k) / kSplineSegments;
            m_scratch.push_back(
                0.5f * (2.f * p1 + (p2 - p0) * t +
                        (2.f * p0 - 5.f * p1 + 4.f * p2 - p3) * t * t +
                        (3.f * p1 - p0 - 3.f * p2 + p3) * t * t * t));
        }
    }
    stroke(m_scratch, false, style);
}

u32 Canvas2D::registerTexture(Texture2d& texture) {
    auto& textures = m_recording.textures;
    const auto it = std::ranges::find(textures, &texture);
    if (it != textures.end()) return static_cast<u32>(it - textures.begin());
    textures.push_back(&texture);
    return static_cast<u32>(textures.size() - 1);
}

vec2 Canvas2D::text(vec2 position, std::string_view utf8, const TextStyle& style) {
    const FontId id = style.font.index == FontId::kDefault ? m_bitmapFont : style.font;
    Canvas2DRenderer::FontEntry& entry = m_renderer.fontEntry(id);
    const Font& font = entry.font;
    const f32 scale = (style.size > 0.f ? style.size : font.getMetrics().size) /
                      font.getMetrics().size;
    if (utf8.empty() || scale <= 0.f) return position;

    const vec2 atlas{static_cast<f32>(font.getAtlas().getWidth()),
                     static_cast<f32>(font.getAtlas().getHeight())};
    const u32 textureRef = registerTexture(entry.texture);
    // Unverdrehte Bitmapschrift rastet auf Pixelkanten ein, sonst verwischt sie.
    const Affine2 combined = m_global * m_transform;
    const bool snap = !font.isDistanceField() && combined.linear == mat2{1.f};

    vec2 pen = position;
    u32 previous = 0;
    for (usize i = 0; i < utf8.size();) {
        const u32 codepoint = nextCodepoint(utf8, i);
        if (codepoint == '\n') {
            pen = {position.x, pen.y + font.getMetrics().lineHeight * scale};
            previous = 0;
            continue;
        }
        const FontBinaryGlyph* glyph = font.getGlyph(codepoint);
        if (!glyph) glyph = font.getGlyph(font.getFallback().value_or(0xFFFDu));
        if (!glyph) continue;
        pen.x += font.kerning(previous, codepoint) * scale;
        previous = codepoint;

        const vec2 size = vec2{glyph->atlas.width, glyph->atlas.height} * scale;
        if (size.x > 0.f && size.y > 0.f) {
            vec2 corner{pen.x + glyph->bearing.x * scale, pen.y - glyph->bearing.y * scale};
            if (snap) {
                corner = glm::floor(corner + combined.offset + 0.5f) - combined.offset - 0.5f;
            }
            CanvasInstance instance = makeInstance(CanvasKind::Glyph);
            instance.center = corner + size * 0.5f;
            instance.halfSize = size * 0.5f;
            instance.fill = packColor(style.color);
            instance.texture = textureRef;
            instance.uvRect = {glyph->atlas.x / atlas.x, glyph->atlas.y / atlas.y,
                               (glyph->atlas.x + glyph->atlas.width) / atlas.x,
                               (glyph->atlas.y + glyph->atlas.height) / atlas.y};
            if (font.isDistanceField()) {
                instance.kindFlags |= kCanvasSdfText;
                const auto index = static_cast<usize>(glyph - font.getGlyphs().data());
                if (entry.inverted[index]) instance.kindFlags |= kCanvasInvertSdf;
            } else if (font.isColor()) {
                instance.kindFlags |= kCanvasColorText;
            }
            pushQuad(instance);
        }
        pen.x += glyph->advance * scale;
    }
    return pen;
}

void Canvas2D::image(const Rectangle& rectangle, Texture2d& texture, const ImageStyle& style) {
    if (rectangle.isEmpty()) return;
    CanvasInstance instance = makeInstance(CanvasKind::Box);
    instance.center = rectangle.getCenter();
    instance.halfSize = rectangle.getSize() * 0.5f;
    instance.fill = packColor(style.tint);
    instance.radius =
        std::clamp(style.radius, 0.f, std::min(instance.halfSize.x, instance.halfSize.y));
    instance.kindFlags |= kCanvasImage;
    instance.texture = registerTexture(texture);
    pushQuad(instance);
}

}  // namespace glx
