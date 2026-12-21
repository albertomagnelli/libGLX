#pragma once

#include <sgl/Font.hpp>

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

// Erzeugt einen farbigen Bitmap-Font aus der TTF-Datei. Die Glyphen werden
// ueber das GIMP-Skript stilisiert, waehrend Metriken, Bearing, Vorschub,
// Kerning und Fallback aus derselben FreeType-Auswertung wie bei den anderen
// Schriftmodi stammen.
[[nodiscard]] sgl::Font LoadGimpGoldFont(
    const GimpGoldRequest& request, std::span<const u32> codepoints);

// Standardpfad des eingebauten GIMP-Skripts (kann per Umgebungsvariable oder
// CLI-Option ueberschrieben werden).
[[nodiscard]] std::filesystem::path DefaultGimpScriptPath();

}  // namespace fontgen
