//
// High-level .sglfont loaders: atlas glyph fonts (bitmap/SDF/MSDF) and baked
// mesh fonts. Ported from SGL's FontBinary/Font/MeshFont loading path.
//
#include "GLX/Font.hpp"
#include "GLX/DefaultFont.hpp"
#include "GLX/MeshFont.hpp"

#include <GLX/Logger.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace glx {
Font Font::Build(const std::string& family, const FontBinaryHeader& header,
                 const std::vector<FontBinaryGlyph>& glyphs,
                 const std::vector<FontBinaryKerning>& kerning,
                 const std::vector<u8>& atlasPng,
                 std::vector<f32> availableSizes) {
    if (header.kind > static_cast<u32>(FontBinaryKind::Color) ||
        header.kind == static_cast<u32>(FontBinaryKind::Mesh)) {
        throw FontError("Unbekannte Schriftart in Binärdatei.");
    }
    if (glyphs.empty()) {
        throw FontError("Binäre Schrift enthält keine Glyphen.");
    }

    LoadOptions options;
    if (header.kind == static_cast<u32>(FontBinaryKind::Color)) {
        options.forceFormat = ImageFormat::Rgba;
    } else if (header.kind == static_cast<u32>(FontBinaryKind::Msdf)) {
        options.forceFormat = ImageFormat::Rgb;
    } else {
        options.forceFormat = ImageFormat::Gray;
    }
    Image atlas;
    try {
        atlas = ImageIO::LoadFromMemory(atlasPng, options);
    } catch (const ImageError& error) {
        throw FontError(std::string("Atlas konnte nicht dekodiert werden: ") + error.what());
    }

    for (const FontBinaryGlyph& glyph : glyphs) {
        if (glyph.atlas.width <= 0.f || glyph.atlas.height <= 0.f) continue;
        const f32 maxX = static_cast<f32>(atlas.getWidth()) + 0.5f;
        const f32 maxY = static_cast<f32>(atlas.getHeight()) + 0.5f;
        if (glyph.atlas.x + glyph.atlas.width > maxX ||
            glyph.atlas.y + glyph.atlas.height > maxY) {
            throw FontError("Glyphenrechteck liegt außerhalb des Atlas.");
        }
    }

    Font font;
    font.m_atlas = std::move(atlas);
    font.m_family = family;
    font.m_unitsPerEm = header.unitsPerEm;
    font.m_spread = header.spread;
    if (header.fallback != kFontBinaryNoFallback) {
        font.m_fallback = header.fallback;
    }
    font.m_glyphs = glyphs;
    font.m_kerning = kerning;
    font.m_metrics = FontMetrics{header.emSize, header.ascent,
                                 header.descent, header.lineHeight};
    font.m_availableSizes = std::move(availableSizes);
    switch (static_cast<FontBinaryKind>(header.kind)) {
        case FontBinaryKind::Msdf: font.m_kind = FontKind::Msdf; break;
        case FontBinaryKind::Sdf: font.m_kind = FontKind::Sdf; break;
        case FontBinaryKind::Color: font.m_kind = FontKind::Color; break;
        default: font.m_kind = FontKind::Bitmap; break;
    }
    return font;
}

Font Font::FromBinary(const FontBinaryData& binary) {
    if (binary.isMesh()) {
        throw FontError("Binäre Mesh-Schrift muss mit glx::MeshFont geladen werden.");
    }
    if (!binary.faces.empty()) {
        const FontBinaryFace& face = binary.faces.front();
        return Build(binary.family, face.header, face.glyphs, face.kerning,
                     face.atlasPng, binary.availableSizes());
    }
    return Build(binary.family, binary.header, binary.glyphs, binary.kerning,
                 binary.atlasPng, binary.availableSizes());
}

Font Font::FromBinary(const FontBinaryData& binary, const f32 size) {
    if (binary.isMesh()) {
        throw FontError("Binäre Mesh-Schrift muss mit glx::MeshFont geladen werden.");
    }
    if (binary.faces.empty()) {
        return FromBinary(binary);
    }
    const FontBinaryFace* best = &binary.faces.front();
    f32 bestDifference = std::abs(best->header.emSize - size);
    for (const FontBinaryFace& face : binary.faces) {
        const f32 difference = std::abs(face.header.emSize - size);
        if (difference < bestDifference) {
            bestDifference = difference;
            best = &face;
        }
    }
    return Build(binary.family, best->header, best->glyphs, best->kerning,
                 best->atlasPng, binary.availableSizes());
}

MeshFont MeshFont::FromBinary(const FontBinaryData& binary) {
    if (!binary.isMesh()) {
        throw MeshFontError("Binärdatei ist keine Mesh-Schrift.");
    }
    if (!binary.isValid()) {
        throw MeshFontError("Mesh-Schrift enthält keine Glyphen.");
    }
    MeshFont font;
    font.m_data = binary;
    return font;
}

Font Font::Load(const std::filesystem::path& file) {
    return FromBinary(LoadFontBinary(file));
}

Font Font::Load(const std::filesystem::path& file, const f32 size) {
    return FromBinary(LoadFontBinary(file), size);
}

Font Font::LoadFromMemory(const std::span<const u8> bytes) {
    return FromBinary(LoadFontBinaryFromMemory(bytes));
}

Font Font::LoadFromMemory(const std::span<const u8> bytes, const f32 size) {
    return FromBinary(LoadFontBinaryFromMemory(bytes), size);
}

Font Font::LoadDefault(const f32 size) {
    return LoadFromMemory(GetDefaultFontData(), size);
}

std::expected<Font, std::string> Font::TryLoadDefault(const f32 size) noexcept {
    return TryLoadFromMemory(GetDefaultFontData(), size);
}

std::expected<Font, std::string> Font::TryLoad(const std::filesystem::path& file) noexcept {
    try {
        return Load(file);
    } catch (const std::exception& error) {
        return std::unexpected(std::string(error.what()));
    }
}

std::expected<Font, std::string> Font::TryLoad(const std::filesystem::path& file,
                                              const f32 size) noexcept {
    try {
        return Load(file, size);
    } catch (const std::exception& error) {
        return std::unexpected(std::string(error.what()));
    }
}

std::expected<Font, std::string> Font::TryLoadFromMemory(
    const std::span<const u8> bytes) noexcept {
    try {
        return LoadFromMemory(bytes);
    } catch (const std::exception& error) {
        return std::unexpected(std::string(error.what()));
    }
}

std::expected<Font, std::string> Font::TryLoadFromMemory(
    const std::span<const u8> bytes, const f32 size) noexcept {
    try {
        return LoadFromMemory(bytes, size);
    } catch (const std::exception& error) {
        return std::unexpected(std::string(error.what()));
    }
}

std::vector<f32> Font::GetAvailableSizes(const std::filesystem::path& file) {
    return GetAvailableSizesFromMemory(ReadFileBytes(file));
}

std::vector<f32> Font::GetAvailableSizesFromMemory(const std::span<const u8> bytes) {
    const FontBinaryData binary = LoadFontBinaryFromMemory(bytes);
    if (binary.isMesh()) {
        throw FontError("Binäre Mesh-Schrift hat keine Bitmap-Größen.");
    }
    std::vector<f32> sizes = binary.availableSizes();
    if (sizes.empty()) {
        throw FontError("Binäre Schrift enthält keine Schriftgrößen.");
    }
    return sizes;
}

const FontBinaryGlyph* Font::getGlyph(const u32 codepoint) const noexcept {
    const auto it = std::find_if(m_glyphs.begin(), m_glyphs.end(),
                                 [codepoint](const FontBinaryGlyph& glyph) {
                                     return glyph.codepoint == codepoint;
                                 });
    return it == m_glyphs.end() ? nullptr : &*it;
}

f32 Font::kerning(const u32 left, const u32 right) const noexcept {
    for (const FontBinaryKerning& pair : m_kerning) {
        if (pair.left == left && pair.right == right) return pair.adjustment;
    }
    return 0.f;
}

MeshFont MeshFont::Load(const std::filesystem::path& file) {
    return FromBinary(LoadFontBinary(file));
}

MeshFont MeshFont::LoadFromMemory(const std::span<const u8> bytes) {
    return FromBinary(LoadFontBinaryFromMemory(bytes));
}

std::expected<MeshFont, std::string> MeshFont::TryLoad(
    const std::filesystem::path& file) noexcept {
    try {
        return Load(file);
    } catch (const std::exception& error) {
        return std::unexpected(std::string(error.what()));
    }
}

const FontBinaryMeshGlyph* MeshFont::getGlyph(const u32 codepoint) const noexcept {
    const auto it = std::find_if(m_data.meshGlyphs.begin(), m_data.meshGlyphs.end(),
                                 [codepoint](const FontBinaryMeshGlyph& glyph) {
                                     return glyph.codepoint == codepoint;
                                 });
    return it == m_data.meshGlyphs.end() ? nullptr : &*it;
}

}  // namespace glx
