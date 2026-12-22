//
// Atlas glyph fonts loaded from the .sglfont binary format (bitmap/SDF/MSDF).
// Ported from SGL's Font::LoadBinary; no rendering or GL objects here.
//
#pragma once

#include "FontBinary.hpp"
#include "Image.hpp"
#include "Texture.hpp"
#include "Types.hpp"

#include <expected>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace glx {

class FontError : public std::runtime_error {
public:
    explicit FontError(const std::string& message) : std::runtime_error(message) {}
};

enum class FontKind : u32 { Bitmap = 0, Sdf = 1, Msdf = 2, Color = 3 };

struct FontMetrics {
    f32 size{16.f};
    f32 ascent{12.f};
    f32 descent{4.f};
    f32 lineHeight{19.f};
};

class Font {
public:
    Font() = default;

    [[nodiscard]] static Font Load(const std::filesystem::path& file);
    // BMFont (.fnt XML + PNG atlas). The atlas path from <page file="..."/>
    // is resolved relative to the .fnt file unless atlasFile is given.
    [[nodiscard]] static Font LoadBMFont(const std::filesystem::path& fntFile,
                                         const std::filesystem::path& atlasFile = {});
    [[nodiscard]] static bool IsBMFontFile(const std::filesystem::path& file) noexcept;
    // Selects the available atlas size closest to size (multi-size bitmap fonts).
    [[nodiscard]] static Font Load(const std::filesystem::path& file, f32 size);
    [[nodiscard]] static Font LoadFromMemory(std::span<const u8> bytes);
    [[nodiscard]] static Font LoadFromMemory(std::span<const u8> bytes, f32 size);
    // Loads the built-in DejaVu Sans bitmap font (sizes 10,13,17,20,30).
    [[nodiscard]] static Font LoadDefault(f32 size = 17.f);
    [[nodiscard]] static std::expected<Font, std::string> TryLoadDefault(
        f32 size = 17.f) noexcept;
    [[nodiscard]] static std::expected<Font, std::string> TryLoad(
        const std::filesystem::path& file) noexcept;
    [[nodiscard]] static std::expected<Font, std::string> TryLoad(
        const std::filesystem::path& file, f32 size) noexcept;
    [[nodiscard]] static std::expected<Font, std::string> TryLoadFromMemory(
        std::span<const u8> bytes) noexcept;
    [[nodiscard]] static std::expected<Font, std::string> TryLoadFromMemory(
        std::span<const u8> bytes, f32 size) noexcept;

    // Lists all atlas sizes stored in a .sglfont, sorted ascending (in pixels).
    [[nodiscard]] static std::vector<f32> GetAvailableSizes(
        const std::filesystem::path& file);
    [[nodiscard]] static std::vector<f32> GetAvailableSizesFromMemory(
        std::span<const u8> bytes);

    [[nodiscard]] bool isValid() const noexcept { return m_atlas.getWidth() > 0 && !m_glyphs.empty(); }
    [[nodiscard]] FontKind getKind() const noexcept { return m_kind; }
    [[nodiscard]] bool isDistanceField() const noexcept {
        return m_kind == FontKind::Sdf || m_kind == FontKind::Msdf;
    }
    [[nodiscard]] bool isColor() const noexcept { return m_kind == FontKind::Color; }
    [[nodiscard]] const Image& getAtlas() const noexcept { return m_atlas; }
    [[nodiscard]] const FontMetrics& getMetrics() const noexcept { return m_metrics; }
    [[nodiscard]] f32 getSpread() const noexcept { return m_spread; }
    [[nodiscard]] u32 getUnitsPerEm() const noexcept { return m_unitsPerEm; }
    [[nodiscard]] const std::string& getFamily() const noexcept { return m_family; }
    [[nodiscard]] std::optional<u32> getFallback() const noexcept { return m_fallback; }
    [[nodiscard]] const std::vector<FontBinaryGlyph>& getGlyphs() const noexcept { return m_glyphs; }
    [[nodiscard]] const std::vector<f32>& getAvailableSizes() const noexcept {
        return m_availableSizes;
    }

    // Uploads the atlas with atlas-safe settings (clamp-to-edge, no mipmaps).
    [[nodiscard]] Texture2d createTexture() const;

    [[nodiscard]] const FontBinaryGlyph* getGlyph(u32 codepoint) const noexcept;
    [[nodiscard]] bool hasGlyph(u32 codepoint) const noexcept { return getGlyph(codepoint) != nullptr; }
    [[nodiscard]] f32 kerning(u32 left, u32 right) const noexcept;

private:
    [[nodiscard]] static Font FromBinary(const FontBinaryData& binary);
    [[nodiscard]] static Font FromBinary(const FontBinaryData& binary, f32 size);
    [[nodiscard]] static Font Build(
        const std::string& family, const FontBinaryHeader& header,
        const std::vector<FontBinaryGlyph>& glyphs,
        const std::vector<FontBinaryKerning>& kerning,
        const std::vector<u8>& atlasPng, std::vector<f32> availableSizes);

    Image m_atlas{};
    FontMetrics m_metrics{};
    FontKind m_kind{FontKind::Bitmap};
    f32 m_spread{0.f};
    u32 m_unitsPerEm{0};
    std::string m_family;
    std::optional<u32> m_fallback;
    std::vector<FontBinaryGlyph> m_glyphs;
    std::vector<FontBinaryKerning> m_kerning;
    std::vector<f32> m_availableSizes;
};

}  // namespace glx
