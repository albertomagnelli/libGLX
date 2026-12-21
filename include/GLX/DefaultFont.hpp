//
// Embedded default bitmap font: DejaVu Sans (sizes 10, 13, 17, 20, 30 px).
// The data is a version-2 .sglfont with multiple bitmap faces.
//
#pragma once

#include "Types.hpp"

#include <span>

namespace glx {

// Raw .sglfont bytes of the built-in default font (no color bitmap).
[[nodiscard]] std::span<const u8> GetDefaultFontData() noexcept;

}  // namespace glx
