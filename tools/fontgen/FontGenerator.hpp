// Erzeugt .sglfont-Dateien (Bitmap, SDF und farbige Bitmap) aus TTF/OTF-Dateien.
#pragma once

#include <GLX/Color.hpp>
#include <GLX/FontBinary.hpp>
#include <GLX/Image.hpp>

#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace fontgen {

// Stilparameter fuer den Farb-Bitmap-Atlas (entsprechen den Gold-Optionen des
// GIMP-Skripts, ohne Raster/Hintergrund im Glyphen-Atlas).
struct ColorStyle {
    std::string characters;  // leer = Standard (ASCII + Latin-1 + Euro)

    glx::Color background{0x1F, 0x1F, 0x1F, 255};  // nur fuer die Vorschau
    glx::Color goldLight{0xF6, 0xD9, 0x8A, 255};
    glx::Color goldDark{0x6E, 0x3B, 0x12, 255};

    glx::Color outline{0x2A, 0x17, 0x08, 255};
    i32 outlinePx{3};

    i32 bevelPx{3};
    glx::Color bevelDark{0x5A, 0x31, 0x0D, 255};
    f32 bevelDarkOpacity{100.f};
    glx::Color bevelLight{0xFF, 0xF0, 0xB8, 255};
    f32 bevelLightOpacity{85.f};

    i32 rimPx{2};
    glx::Color rim{0xFF, 0xE9, 0xA8, 255};
    f32 rimOpacity{35.f};

    glx::Color shadow{0x0B, 0x07, 0x04, 255};
    f32 shadowOpacity{85.f};
    i32 shadowDx{4};
    i32 shadowDy{5};
    f32 shadowBlur{3.f};
};

struct GeneratedFace {
    f32 size{0.f};
    glx::Image atlas;
    f32 spread{0.f};
};

struct GeneratedAtlasFont {
    glx::FontBinaryData binary;
    std::vector<GeneratedFace> faces;  // eine Vorschau pro verfügbarer Größe
};

struct GeneratedFontSet {
    std::string family;
    GeneratedAtlasFont bitmap;
    GeneratedAtlasFont sdf;
    GeneratedAtlasFont color;
};

// Erzeugt nur den normalen Bitmap-Atlas für eine Größe (o. g. als Quelle für
// Metriken/Kerning bei der GIMP-Farbfont-Erzeugung).
[[nodiscard]] GeneratedAtlasFont GenerateBitmapFace(
    const std::filesystem::path& input, f32 size,
    std::span<const u32> codepoints = {});

// Erzeugt nur den SDF-Atlas (Zeichensatz wie die Bitmapschrift).
[[nodiscard]] GeneratedAtlasFont GenerateSdfFace(
    const std::filesystem::path& input, f32 size, f32 spread = 0.f);

// Erzeugt Bitmap- und Farb-Bitmap-Atlanten für beliebige Größen (z. B.
// 10,13,17,25) sowie einen SDF-Atlas für sdfSize. spread <= 0 wählt einen
// automatischen SDF-Radius passend zur EM-Größe.
[[nodiscard]] GeneratedFontSet GenerateFonts(
    const std::filesystem::path& input, std::span<const f32> bitmapSizes,
    f32 sdfSize, f32 spread = 0.f, const ColorStyle& colorStyle = {});

// Einfache Variante: alle drei Varianten mit derselben Größe.
[[nodiscard]] GeneratedFontSet GenerateFonts(
    const std::filesystem::path& input, f32 size, f32 spread = 0.f,
    const ColorStyle& colorStyle = {});

}  // namespace fontgen
