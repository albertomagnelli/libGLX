//
// Loader for the SGL binary font format (.sglfont), ported to libGLX.
//
// The format is little-endian and self-describing: an 80-byte header, a UTF-8
// family name, a 32-byte-per-glyph table, a 12-byte-per-pair kerning table and
// a payload that is either an embedded PNG (bitmap/SDF/MSDF) or baked mesh
// glyphs. The magic is authoritative, the file extension is only a convention.
//
// This header is data-only: no rendering, no GL objects and no FreeType.
//
#pragma once

#include "Types.hpp"

#include <algorithm>
#include <array>
#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace glx {

class FontBinaryError : public std::runtime_error {
public:
    explicit FontBinaryError(const std::string& message) : std::runtime_error(message) {}
};

inline constexpr std::array<u8, 8> kFontBinaryMagic{'S', 'G', 'L', 'F',
                                                    'O', 'N', 'T', '\0'};
inline constexpr u32 kFontBinaryVersion = 1;
// Version 2 stores multiple atlas faces (arbitrary bitmap sizes) in one file.
inline constexpr u32 kFontBinaryVersionMultiSize = 2;
inline constexpr u32 kFontBinaryHeaderSize = 80;
inline constexpr u32 kFontBinaryNoFallback = 0xFFFFFFFFu;

enum class FontBinaryKind : u32 { Bitmap = 0, Sdf = 1, Msdf = 2, Mesh = 3, Color = 4 };

struct FontBinaryHeader {
    u32 kind{0};
    u32 flags{0};
    u32 glyphCount{0};
    u32 kerningCount{0};
    u32 fallback{kFontBinaryNoFallback};
    u32 unitsPerEm{0};
    u32 familyBytes{0};
    u32 payloadBytes{0};
    f32 emSize{0.f};
    f32 ascent{0.f};
    f32 descent{0.f};
    f32 lineHeight{0.f};
    f32 spread{0.f};
    u32 faceCount{1};  // number of atlas faces (version 2); 1 for version 1
};

struct FontGlyphRect {
    f32 x{0.f};
    f32 y{0.f};
    f32 width{0.f};
    f32 height{0.f};
};

struct FontBinaryGlyph {
    u32 codepoint{0};
    FontGlyphRect atlas{};  // pixels inside the atlas (0 for mesh fonts)
    vec2 bearing{0.f, 0.f};
    f32 advance{0.f};
};

struct FontBinaryKerning {
    u32 left{0};
    u32 right{0};
    f32 adjustment{0.f};
};

struct FontBinaryMeshGlyph {
    u32 codepoint{0};
    f32 bearingX{0.f};
    f32 bearingY{0.f};
    f32 advance{0.f};
    f32 depth{0.f};
    std::vector<vec3> positions;
    std::vector<vec3> normals;
    std::vector<u32> indices;
};

// One rasterized atlas face (size). Version 2 files can contain several of
// these to store multiple arbitrary bitmap sizes in a single .sglfont.
struct FontBinaryFace {
    FontBinaryHeader header{};
    std::vector<FontBinaryGlyph> glyphs;
    std::vector<FontBinaryKerning> kerning;
    std::vector<u8> atlasPng;

    [[nodiscard]] bool isValid() const noexcept {
        return header.glyphCount != 0 && !atlasPng.empty() && !glyphs.empty();
    }
    [[nodiscard]] const FontBinaryGlyph* findGlyph(u32 codepoint) const noexcept;
    [[nodiscard]] std::optional<u32> fallback() const noexcept;
    [[nodiscard]] f32 kerningFor(u32 left, u32 right) const noexcept;
};

struct FontBinaryData {
    FontBinaryHeader header{};
    std::string family;
    std::vector<FontBinaryGlyph> glyphs;
    std::vector<FontBinaryKerning> kerning;
    std::vector<u8> atlasPng;         // bitmap/SDF/MSDF payload
    std::vector<FontBinaryMeshGlyph> meshGlyphs;  // mesh payload
    // All faces of a multi-size file (empty for version 1 / mesh fonts).
    // The header/glyphs/kerning/atlasPng fields above mirror faces.front().
    std::vector<FontBinaryFace> faces;

    [[nodiscard]] bool isMesh() const noexcept {
        return header.kind == static_cast<u32>(FontBinaryKind::Mesh);
    }
    [[nodiscard]] bool isValid() const noexcept {
        if (!faces.empty()) {
            return std::all_of(faces.begin(), faces.end(),
                               [](const FontBinaryFace& face) { return face.isValid(); });
        }
        return header.glyphCount != 0 && (isMesh() ? !meshGlyphs.empty() : !atlasPng.empty());
    }
    [[nodiscard]] const FontBinaryGlyph* findGlyph(u32 codepoint) const noexcept;
    [[nodiscard]] std::optional<u32> fallback() const noexcept;
    [[nodiscard]] f32 kerningFor(u32 left, u32 right) const noexcept;
    // Sorted ascending, deduplicated list of available atlas sizes in pixels.
    [[nodiscard]] std::vector<f32> availableSizes() const;
    // Finds a face with the given size (within a small tolerance), or nullptr.
    [[nodiscard]] const FontBinaryFace* findFace(f32 size, f32 tolerance = 0.01f) const noexcept;
};

[[nodiscard]] bool HasFontBinaryMagic(std::span<const u8> data) noexcept;
[[nodiscard]] bool IsFontBinaryFile(const std::filesystem::path& file);
[[nodiscard]] std::vector<u8> ReadFileBytes(const std::filesystem::path& file);

[[nodiscard]] FontBinaryData LoadFontBinaryFromMemory(std::span<const u8> data);
[[nodiscard]] FontBinaryData LoadFontBinary(const std::filesystem::path& file);
[[nodiscard]] std::expected<FontBinaryData, std::string> TryLoadFontBinaryFromMemory(
    std::span<const u8> data) noexcept;
[[nodiscard]] std::expected<FontBinaryData, std::string> TryLoadFontBinary(
    const std::filesystem::path& file) noexcept;

// Serialises the same structure again (round-trip / font tools).
[[nodiscard]] std::vector<u8> SaveFontBinary(const FontBinaryData& data);

}  // namespace glx
