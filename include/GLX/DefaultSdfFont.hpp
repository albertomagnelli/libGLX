//
// Eingebetteter Standard-SDF-Font: DejaVu Sans wie die Bitmapschrift
// (.sglfont, SDF, 32 px EM, ASCII, Latin-1 und Euro).
// Wird von Canvas2D fuer m_SDFFont verwendet; kein Dateizugriff zur Laufzeit.
//
#pragma once

#include "Types.hpp"

#include <span>

namespace glx {

// Rohdaten des eingebetteten SDF-Fonts im .sglfont-Format.
[[nodiscard]] std::span<const u8> GetDefaultSdfFontData() noexcept;

}  // namespace glx
