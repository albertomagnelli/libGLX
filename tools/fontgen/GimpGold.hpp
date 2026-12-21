#pragma once

#include <GLX/FontBinary.hpp>
#include <GLX/Image.hpp>

#include <filesystem>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace fontgen {

struct GimpGoldRequest {
    std::filesystem::path input;
    std::filesystem::path gimp{"gimp"};
    std::filesystem::path script;
    f32 size{120.0f};
    std::vector<std::pair<std::string, std::string>> environment;
};

struct GimpGoldResult {
    glx::FontBinaryData binary;
    glx::Image atlas;
};

// Erzeugt einen farbigen Bitmap-Font aus der TTF-Datei. Die Glyphen werden
// ueber das GIMP-Python-Skript stilisiert, waehrend Metriken, Bearing,
// Vorschub, Kerning und Fallback aus der Bitmap-Rasterung stammen.
[[nodiscard]] GimpGoldResult LoadGimpGoldFont(
    const GimpGoldRequest& request, std::span<const u32> codepoints);

// Standardpfad des eingebauten GIMP-Skripts (kann per Umgebungsvariable
// GLX_GIMP_ATLAS_SCRIPT oder SGL_GIMP_ATLAS_SCRIPT ueberschrieben werden).
[[nodiscard]] std::filesystem::path DefaultGimpScriptPath();

}  // namespace fontgen
