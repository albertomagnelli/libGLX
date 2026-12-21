// Erzeugt .sglfont-Dateien (Bitmap, SDF und farbige Bitmap) aus TTF/OTF-Dateien.
#pragma once

#include <GLX/FontBinary.hpp>
#include <GLX/Image.hpp>

#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace fontgen {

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

// Erzeugt Bitmap- und Farb-Bitmap-Atlanten für beliebige Größen (z. B.
// 10,13,17,25) sowie einen SDF-Atlas für sdfSize. spread <= 0 wählt einen
// automatischen SDF-Radius passend zur EM-Größe.
[[nodiscard]] GeneratedFontSet GenerateFonts(
    const std::filesystem::path& input, std::span<const f32> bitmapSizes,
    f32 sdfSize, f32 spread = 0.f);

// Einfache Variante: alle drei Varianten mit derselben Größe.
[[nodiscard]] GeneratedFontSet GenerateFonts(const std::filesystem::path& input,
                                             f32 size, f32 spread = 0.f);

}  // namespace fontgen
