//
// Baked mesh fonts from the .sglfont binary format. Ported from SGL's
// MeshFont::FromFile / ParseBakedMesh. Glyph meshes stay in EM units; the
// caller decides how to scale them for a scene.
//
#pragma once

#include "FontBinary.hpp"
#include "Types.hpp"

#include <expected>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace glx {

class MeshFontError : public std::runtime_error {
public:
    explicit MeshFontError(const std::string& message) : std::runtime_error(message) {}
};

class MeshFont {
public:
    MeshFont() = default;

    [[nodiscard]] static MeshFont Load(const std::filesystem::path& file);
    [[nodiscard]] static MeshFont LoadFromMemory(std::span<const u8> bytes);
    [[nodiscard]] static std::expected<MeshFont, std::string> TryLoad(
        const std::filesystem::path& file) noexcept;

    [[nodiscard]] bool isValid() const noexcept { return !m_data.meshGlyphs.empty(); }
    [[nodiscard]] const std::string& getFamily() const noexcept { return m_data.family; }
    [[nodiscard]] const FontBinaryHeader& getHeader() const noexcept { return m_data.header; }
    [[nodiscard]] f32 getEmSize() const noexcept { return m_data.header.emSize; }
    [[nodiscard]] f32 getAscent() const noexcept { return m_data.header.ascent; }
    [[nodiscard]] f32 getDescent() const noexcept { return m_data.header.descent; }
    [[nodiscard]] f32 getLineHeight() const noexcept { return m_data.header.lineHeight; }
    [[nodiscard]] u32 getUnitsPerEm() const noexcept { return m_data.header.unitsPerEm; }
    [[nodiscard]] std::optional<u32> getFallback() const noexcept { return m_data.fallback(); }
    [[nodiscard]] const std::vector<FontBinaryMeshGlyph>& getGlyphs() const noexcept {
        return m_data.meshGlyphs;
    }
    [[nodiscard]] const FontBinaryMeshGlyph* getGlyph(u32 codepoint) const noexcept;
    [[nodiscard]] f32 kerning(u32 left, u32 right) const noexcept {
        return m_data.kerningFor(left, right);
    }

private:
    [[nodiscard]] static MeshFont FromBinary(const FontBinaryData& binary);

    FontBinaryData m_data{};
};

namespace detail {
class FreeTypeFace;
struct BakedMeshFont;
}  // namespace detail

// Number of samples along curved outlines (only affects FreeType fonts).
enum class MeshQuality : u8 { Low = 10, Normal = 20, High = 150 };

// Extruded glyph: front/back caps plus walls, one normal per vertex.
struct GlyphMesh3d {
    std::vector<vec3> positions;
    std::vector<vec3> normals;
    std::vector<u32> indices;

    [[nodiscard]] bool isEmpty() const noexcept { return indices.empty(); }
    [[nodiscard]] u32 getTriangleCount() const noexcept {
        return static_cast<u32>(indices.size() / 3);
    }
};

// Base for mesh fonts, either baked (.sglfont) or built from a TTF via
// FreeType + earcut. All metrics/advances are in EM units.
class MeshFontBase {
public:
    MeshFontBase() = default;
    MeshFontBase(MeshFontBase&&) noexcept;
    MeshFontBase& operator=(MeshFontBase&&) noexcept;
    MeshFontBase(const MeshFontBase&) = delete;
    MeshFontBase& operator=(const MeshFontBase&) = delete;

    [[nodiscard]] bool isValid() const noexcept {
        return m_font != nullptr || m_baked != nullptr;
    }
    [[nodiscard]] u32 getGlyphCount() const noexcept;
    [[nodiscard]] f32 getAscent() const noexcept;
    [[nodiscard]] f32 getDescent() const noexcept;
    [[nodiscard]] f32 getLineHeight() const noexcept;
    [[nodiscard]] u32 getUnitsPerEm() const noexcept;
    [[nodiscard]] const std::string& getFamilyName() const noexcept { return m_family; }
    [[nodiscard]] bool hasGlyph(u32 codepoint) const;
    [[nodiscard]] f32 advance(u32 codepoint) const;
    [[nodiscard]] f32 kerning(u32 left, u32 right) const;
    [[nodiscard]] f32 measure(std::string_view text, f32 pixelSize) const;
    [[nodiscard]] static u32 LineCount(std::string_view text);

    void setGlyphCacheLimit(std::size_t limit) noexcept;
    [[nodiscard]] std::size_t getGlyphCacheLimit() const noexcept;

protected:
    ~MeshFontBase();

    void loadFromFile(const std::filesystem::path& file);
    void loadFromMemory(std::span<const u8> data);

    std::shared_ptr<detail::FreeTypeFace> m_font;
    std::shared_ptr<detail::BakedMeshFont> m_baked;
    std::string m_family;
    std::size_t m_meshCacheLimit{4096};
};

class Font3d : public MeshFontBase {
public:
    Font3d() = default;
    ~Font3d() = default;
    Font3d(Font3d&&) noexcept = default;
    Font3d& operator=(Font3d&&) noexcept = default;
    Font3d(const Font3d&) = delete;
    Font3d& operator=(const Font3d&) = delete;

    [[nodiscard]] static Font3d FromFile(const std::filesystem::path& file);
    [[nodiscard]] static Font3d FromMemory(std::span<const u8> data);

    // Bake glyph meshes into a .sglfont file. Empty codepoints means the
    // default ASCII 32..126 + Latin-1 160..255 set.
    void saveBinary(const std::filesystem::path& file, f32 depth,
                    MeshQuality quality = MeshQuality::Normal,
                    std::span<const u32> codepoints = {}) const;

    // depth is the total extrusion in EM units (z from -depth/2 to +depth/2).
    [[nodiscard]] GlyphMesh3d glyphMesh3d(
        u32 codepoint, f32 depth, MeshQuality quality = MeshQuality::Normal) const;
    [[nodiscard]] const GlyphMesh3d& cachedGlyphMesh3d(
        u32 codepoint, f32 depth, MeshQuality quality = MeshQuality::Normal) const;
    void clearGlyphCache() const noexcept;
    [[nodiscard]] std::size_t getGlyphCacheSize() const noexcept;

private:
    struct CachedMesh3d {
        GlyphMesh3d mesh;
    };
    mutable std::map<std::tuple<u32, u8, f32>, CachedMesh3d> m_mesh3dCache;
};

[[nodiscard]] std::filesystem::path FindSystemFont(
    const std::string& preferred = "DejaVuSans.ttf");

}  // namespace glx
