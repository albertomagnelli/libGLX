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
#include <cstdlib>
#include <fstream>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace glx {
namespace {

std::string ReadTextFile(const std::filesystem::path& file) {
    std::ifstream input(file, std::ios::binary);
    if (!input) throw FontError("Schriftdatei konnte nicht geöffnet werden: " + file.string());
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

using Attributes = std::unordered_map<std::string, std::string>;

Attributes ParseAttributes(const std::string_view tag) {
    Attributes result;
    std::size_t cursor = 0;
    while (cursor < tag.size()) {
        const std::size_t keyStart = tag.find_first_not_of(" \t\r\n/", cursor);
        if (keyStart == std::string_view::npos) break;
        const std::size_t equals = tag.find('=', keyStart);
        if (equals == std::string_view::npos) break;
        const std::size_t valueStart = tag.find_first_of("\"'", equals + 1);
        if (valueStart == std::string_view::npos) break;
        const char quote = tag[valueStart];
        const std::size_t valueEnd = tag.find(quote, valueStart + 1);
        if (valueEnd == std::string_view::npos) break;
        result.emplace(std::string(tag.substr(keyStart, equals - keyStart)),
                       std::string(tag.substr(valueStart + 1, valueEnd - valueStart - 1)));
        cursor = valueEnd + 1;
    }
    return result;
}

std::vector<Attributes> FindElements(const std::string_view text,
                                     const std::string_view element) {
    std::vector<Attributes> result;
    std::size_t position = 0;
    const std::string needle = "<" + std::string(element);
    while ((position = text.find(needle, position)) != std::string_view::npos) {
        const std::size_t end = text.find('>', position + needle.size());
        if (end == std::string_view::npos) break;
        result.push_back(ParseAttributes(text.substr(position + needle.size(),
                                                     end - position - needle.size())));
        position = end + 1;
    }
    return result;
}

i32 AttributeInt(const Attributes& attributes, const char* key, const i32 fallback) {
    const auto it = attributes.find(key);
    if (it == attributes.end()) return fallback;
    const char* begin = it->second.c_str();
    char* end = nullptr;
    const long value = std::strtol(begin, &end, 10);
    return end == begin ? fallback : static_cast<i32>(value);
}

}  // namespace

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

Texture2d Font::createTexture() const {
    TextureOptions options;
    options.wrapS = TextureWrap::ClampToEdge;
    options.wrapT = TextureWrap::ClampToEdge;
    options.mipmaps = MipmapMode::None;
    return Texture2d::FromImage(m_atlas, options);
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
    if (IsBMFontFile(file)) {
        return LoadBMFont(file);
    }
    return FromBinary(LoadFontBinary(file));
}

bool Font::IsBMFontFile(const std::filesystem::path& file) noexcept {
    const std::string extension = file.extension().string();
    if (extension == ".fnt" || extension == ".FNT") return true;
    std::ifstream input(file, std::ios::binary);
    if (!input) return false;
    std::array<char, 5> head{};
    input.read(head.data(), head.size());
    return input.gcount() == static_cast<std::streamsize>(head.size()) &&
           std::string(head.data(), head.size()) == "<?xml";
}

Font Font::LoadBMFont(const std::filesystem::path& fntFile,
                      const std::filesystem::path& atlasFile) {
    const std::string xml = ReadTextFile(fntFile);
    const auto infos = FindElements(xml, "info");
    const auto commons = FindElements(xml, "common");
    if (infos.empty() || commons.empty()) {
        throw FontError("Keine BMFont-<info> oder <common> gefunden: " + fntFile.string());
    }

    const auto& info = infos.front();
    const auto& common = commons.front();
    const auto faceIt = info.find("face");
    const std::string family = faceIt == info.end() ? "BMFont" : faceIt->second;
    const f32 size = static_cast<f32>(AttributeInt(info, "size", 32));
    const i32 lineHeight = AttributeInt(common, "lineHeight", static_cast<i32>(size));
    const i32 base = AttributeInt(common, "base", static_cast<i32>(size));

    std::filesystem::path atlasPath = atlasFile;
    if (atlasPath.empty()) {
        const auto pages = FindElements(xml, "page ");
        if (pages.empty()) {
            throw FontError("BMFont enthält keine <page>: " + fntFile.string());
        }
        const auto fileIt = pages.front().find("file");
        if (fileIt == pages.front().end() || fileIt->second.empty()) {
            throw FontError("BMFont-<page> ohne Dateiname: " + fntFile.string());
        }
        atlasPath = fileIt->second;
        if (atlasPath.is_relative()) {
            atlasPath = fntFile.parent_path() / atlasPath;
        }
    }

    // Keep the atlas RGB(A) bytes untouched: this BMFont is a coloured bitmap
    // font, so neither the colours nor the alpha coverage may be discarded.
    const std::vector<u8> atlasBytes = ReadFileBytes(atlasPath);

    FontBinaryHeader header;
    header.kind = static_cast<u32>(FontBinaryKind::Color);
    header.flags = 0;
    header.fallback = '?';
    header.unitsPerEm = static_cast<u32>(size > 0.f ? size : 1.f);
    header.familyBytes = static_cast<u32>(family.size());
    header.emSize = size;
    header.ascent = static_cast<f32>(base);
    header.descent = static_cast<f32>(std::max(0, lineHeight - base));
    header.lineHeight = static_cast<f32>(lineHeight);
    header.spread = 0.f;

    FontBinaryData binary;
    binary.header = header;
    binary.family = family;
    binary.atlasPng = atlasBytes;

    for (const auto& attributes : FindElements(xml, "char ")) {
        FontBinaryGlyph glyph;
        glyph.codepoint = static_cast<u32>(AttributeInt(attributes, "id", 0));
        glyph.atlas = FontGlyphRect{
            static_cast<f32>(AttributeInt(attributes, "x", 0)),
            static_cast<f32>(AttributeInt(attributes, "y", 0)),
            static_cast<f32>(AttributeInt(attributes, "width", 0)),
            static_cast<f32>(AttributeInt(attributes, "height", 0))};
        glyph.bearing = vec2{static_cast<f32>(AttributeInt(attributes, "xoffset", 0)),
                             -static_cast<f32>(AttributeInt(attributes, "yoffset", 0))};
        glyph.advance = static_cast<f32>(AttributeInt(attributes, "xadvance", 0));
        if (glyph.codepoint != 0) binary.glyphs.push_back(glyph);
    }
    if (binary.glyphs.empty()) {
        throw FontError("BMFont enthält keine Glyphen: " + fntFile.string());
    }

    for (const auto& attributes : FindElements(xml, "kerning ")) {
        binary.kerning.push_back(FontBinaryKerning{
            static_cast<u32>(AttributeInt(attributes, "first", 0)),
            static_cast<u32>(AttributeInt(attributes, "second", 0)),
            static_cast<f32>(AttributeInt(attributes, "amount", 0))});
    }

    LOG_DEBUG("glx", "BMFont geladen: {} ({} Glyphen, {} Atlas-Bytes)", family,
              binary.glyphs.size(), binary.atlasPng.size());
    return FromBinary(binary);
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
