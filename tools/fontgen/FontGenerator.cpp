// Erzeugt aus TTF/OTF-Dateien Bitmap-, SDF- und Farb-Bitmap-Schriften im
// .sglfont-Binärformat. Die Rasterung uebernimmt stb_truetype.
#include "FontGenerator.hpp"
#include "GimpGold.hpp"

#include <imstb_truetype.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace fontgen {
namespace {

constexpr i32 kAtlasWidth = 1024;
constexpr i32 kBitmapPadding = 4;
constexpr i32 kSdfPadding = 2;
constexpr i32 kMaxAtlasHeight = 4096;
constexpr f32 kDistanceInfinity = 1.0e12f;
constexpr int kNameIdFontFamily = 1;

struct RasterGlyph {
    u32 codepoint{0};
    i32 glyphIndex{0};
    i32 width{0};
    i32 height{0};
    i32 xOffset{0};
    i32 yOffset{0};
    i32 x{0};
    i32 y{0};
    f32 advance{0.f};
    std::vector<u8> bitmap;
    std::vector<u8> rgba;
};

f32 recommendedSpread(const f32 emSize) {
    return std::clamp(emSize * 0.125f, 2.0f, 16.0f);
}

std::vector<u32> defaultCodepoints() {
    std::vector<u32> codepoints;
    codepoints.reserve(191);
    for (u32 codepoint = 32; codepoint <= 126; ++codepoint) {
        codepoints.push_back(codepoint);
    }
    for (u32 codepoint = 160; codepoint <= 255; ++codepoint) {
        codepoints.push_back(codepoint);
    }
    codepoints.push_back(0x20ACu);  // Euro sign (€)
    return codepoints;
}

std::vector<u32> decodeUtf8(const std::string_view text) {
    std::vector<u32> codepoints;
    std::size_t index = 0;
    while (index < text.size()) {
        const u8 lead = static_cast<u8>(text[index]);
        u32 codepoint = 0xFFFDu;
        std::size_t length = 1;
        if (lead < 0x80u) {
            codepoint = lead;
        } else if ((lead & 0xE0u) == 0xC0u && index + 1 < text.size()) {
            codepoint = (static_cast<u32>(lead & 0x1Fu) << 6) |
                        (static_cast<u8>(text[index + 1]) & 0x3Fu);
            length = 2;
        } else if ((lead & 0xF0u) == 0xE0u && index + 2 < text.size()) {
            codepoint = (static_cast<u32>(lead & 0x0Fu) << 12) |
                        (static_cast<u32>(static_cast<u8>(text[index + 1]) & 0x3Fu) << 6) |
                        (static_cast<u8>(text[index + 2]) & 0x3Fu);
            length = 3;
        } else if ((lead & 0xF8u) == 0xF0u && index + 3 < text.size()) {
            codepoint = (static_cast<u32>(lead & 0x07u) << 18) |
                        (static_cast<u32>(static_cast<u8>(text[index + 1]) & 0x3Fu) << 12) |
                        (static_cast<u32>(static_cast<u8>(text[index + 2]) & 0x3Fu) << 6) |
                        (static_cast<u8>(text[index + 3]) & 0x3Fu);
            length = 4;
        }
        if (codepoint != 0u && codepoint != 0xFFFDu) {
            codepoints.push_back(codepoint);
        }
        index += length;
    }
    std::sort(codepoints.begin(), codepoints.end());
    codepoints.erase(std::unique(codepoints.begin(), codepoints.end()),
                     codepoints.end());
    return codepoints;
}

u32 unitsPerEmOf(const stbtt_fontinfo& info) {
    const unsigned char* const head = info.data + info.head;
    const u32 units = (static_cast<u32>(head[18]) << 8) | static_cast<u32>(head[19]);
    return units > 0 ? units : 1000u;
}

void appendUtf8(std::string& out, const u32 codepoint) {
    if (codepoint < 0x80u) {
        out.push_back(static_cast<char>(codepoint));
    } else if (codepoint < 0x800u) {
        out.push_back(static_cast<char>(0xC0u | (codepoint >> 6)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    } else if (codepoint < 0x10000u) {
        out.push_back(static_cast<char>(0xE0u | (codepoint >> 12)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (codepoint >> 18)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    }
}

std::string fontFamilyName(const stbtt_fontinfo& info,
                           const std::filesystem::path& input) {
    int length = 0;
    const char* raw = stbtt_GetFontNameString(
        &info, &length, STBTT_PLATFORM_ID_MICROSOFT, STBTT_MS_EID_UNICODE_BMP,
        STBTT_MS_LANG_ENGLISH, kNameIdFontFamily);
    if (raw == nullptr || length < 2) {
        return input.stem().string();
    }

    const auto* bytes = reinterpret_cast<const unsigned char*>(raw);
    std::string family;
    for (int i = 0; i + 1 < length; i += 2) {
        u32 codepoint = (static_cast<u32>(bytes[i]) << 8) |
                        static_cast<u32>(bytes[i + 1]);
        if (codepoint >= 0xD800u && codepoint <= 0xDBFFu && i + 3 < length) {
            const u32 low = (static_cast<u32>(bytes[i + 2]) << 8) |
                            static_cast<u32>(bytes[i + 3]);
            if (low >= 0xDC00u && low <= 0xDFFFu) {
                codepoint = 0x10000u + ((codepoint - 0xD800u) << 10) +
                            (low - 0xDC00u);
                i += 2;
            }
        }
        appendUtf8(family, codepoint);
    }
    return family.empty() ? input.stem().string() : family;
}

i32 packGlyphs(std::vector<RasterGlyph>& glyphs, const i32 atlasPadding) {
    i32 penX = atlasPadding;
    i32 penY = atlasPadding;
    i32 rowHeight = 0;

    for (RasterGlyph& glyph : glyphs) {
        if (glyph.width <= 0 || glyph.height <= 0) {
            glyph.x = 0;
            glyph.y = 0;
            continue;
        }
        if (glyph.width > kAtlasWidth - 2 * atlasPadding) {
            return -1;
        }
        if (penX + glyph.width + atlasPadding > kAtlasWidth) {
            penX = atlasPadding;
            penY += rowHeight + atlasPadding;
            rowHeight = 0;
        }
        glyph.x = penX;
        glyph.y = penY;
        penX += glyph.width + atlasPadding;
        rowHeight = std::max(rowHeight, glyph.height);
    }

    const i32 atlasHeight = penY + rowHeight + atlasPadding;
    if (atlasHeight <= 0 || atlasHeight > kMaxAtlasHeight) {
        return -1;
    }
    return atlasHeight;
}

void edt1d(const f32* f, f32* d, const i32 n, std::vector<i32>& v,
           std::vector<f32>& z) {
    i32 k = 0;
    v[0] = 0;
    z[0] = -kDistanceInfinity;
    z[1] = kDistanceInfinity;
    for (i32 q = 1; q < n; ++q) {
        f32 s = 0.f;
        for (;;) {
            const i32 p = v[k];
            s = ((f[q] + static_cast<f32>(q * q)) -
                 (f[p] + static_cast<f32>(p * p))) /
                (2.f * static_cast<f32>(q - p));
            if (s <= z[k]) {
                --k;
            } else {
                break;
            }
        }
        ++k;
        v[k] = q;
        z[k] = s;
        z[k + 1] = kDistanceInfinity;
    }

    k = 0;
    for (i32 q = 0; q < n; ++q) {
        while (z[k + 1] < static_cast<f32>(q)) {
            ++k;
        }
        const f32 delta = static_cast<f32>(q - v[k]);
        d[q] = delta * delta + f[v[k]];
    }
}

void edt2d(std::vector<f32>& grid, const i32 width, const i32 height) {
    const i32 maxDimension = std::max(width, height);
    std::vector<f32> f(static_cast<std::size_t>(maxDimension));
    std::vector<f32> d(static_cast<std::size_t>(maxDimension));
    std::vector<i32> v(static_cast<std::size_t>(maxDimension));
    std::vector<f32> z(static_cast<std::size_t>(maxDimension + 1));

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            f[static_cast<std::size_t>(x)] =
                grid[static_cast<std::size_t>(y) * width + x];
        }
        edt1d(f.data(), d.data(), width, v, z);
        for (i32 x = 0; x < width; ++x) {
            grid[static_cast<std::size_t>(y) * width + x] =
                d[static_cast<std::size_t>(x)];
        }
    }
    for (i32 x = 0; x < width; ++x) {
        for (i32 y = 0; y < height; ++y) {
            f[static_cast<std::size_t>(y)] =
                grid[static_cast<std::size_t>(y) * width + x];
        }
        edt1d(f.data(), d.data(), height, v, z);
        for (i32 y = 0; y < height; ++y) {
            grid[static_cast<std::size_t>(y) * width + x] =
                d[static_cast<std::size_t>(y)];
        }
    }
}

std::vector<u8> buildSignedDistanceField(const std::vector<u8>& coverage,
                                         const i32 width, const i32 height,
                                         const f32 spread) {
    const std::size_t pixelCount = static_cast<std::size_t>(width) * height;
    std::vector<u8> inside(pixelCount, 0);
    bool hasInside = false;
    for (std::size_t i = 0; i < pixelCount; ++i) {
        if (coverage[i] >= 128u) {
            inside[i] = 1;
            hasInside = true;
        }
    }
    if (!hasInside) {
        return std::vector<u8>(pixelCount, 0);
    }

    std::vector<f32> distanceToInside(pixelCount);
    std::vector<f32> distanceToOutside(pixelCount);
    for (std::size_t i = 0; i < pixelCount; ++i) {
        if (inside[i] != 0) {
            distanceToInside[i] = 0.f;
            distanceToOutside[i] = kDistanceInfinity;
        } else {
            distanceToInside[i] = kDistanceInfinity;
            distanceToOutside[i] = 0.f;
        }
    }
    edt2d(distanceToInside, width, height);
    edt2d(distanceToOutside, width, height);

    std::vector<u8> sdf(pixelCount, 0);
    const f32 safeSpread = std::max(spread, 0.5f);
    for (std::size_t i = 0; i < pixelCount; ++i) {
        f32 signedDistance = 0.f;
        if (inside[i] != 0) {
            signedDistance = std::sqrt(distanceToOutside[i]) - 0.5f;
        } else {
            signedDistance = -(std::sqrt(distanceToInside[i]) - 0.5f);
        }
        const f32 encoded =
            std::clamp(0.5f + 0.5f * signedDistance / safeSpread, 0.f, 1.f);
        sdf[i] = static_cast<u8>(std::lround(encoded * 255.f));
    }
    return sdf;
}

glx::Image rasterToGrayAtlas(const std::vector<RasterGlyph>& glyphs,
                             const i32 atlasHeight) {
    glx::Image atlas(kAtlasWidth, atlasHeight, glx::ImageFormat::Gray, 0);
    for (const RasterGlyph& glyph : glyphs) {
        if (glyph.width <= 0 || glyph.height <= 0) {
            continue;
        }
        for (i32 row = 0; row < glyph.height; ++row) {
            const u8* const source =
                glyph.bitmap.data() +
                static_cast<std::size_t>(row) * glyph.width;
            u8* const target = atlas.getScanline(glyph.y + row) + glyph.x;
            std::copy_n(source, glyph.width, target);
        }
    }
    return atlas;
}

[[maybe_unused]] glx::Color mixColor(const glx::Color& from, const glx::Color& to, const f32 t) {
    const auto channel = [t](const u8 a, const u8 b) {
        return static_cast<u8>(std::lround(
            static_cast<f32>(a) + (static_cast<f32>(b) - static_cast<f32>(a)) * t));
    };
    return glx::Color{channel(from.r, to.r), channel(from.g, to.g),
                      channel(from.b, to.b), 255};
}

[[maybe_unused]] void compositePixel(std::vector<u8>& pixels, const std::size_t pixel,
                     const glx::Color& color, const f32 alpha) {
    const f32 sourceAlpha =
        std::clamp(alpha, 0.f, 1.f) * (static_cast<f32>(color.a) / 255.f);
    if (sourceAlpha <= 0.f) {
        return;
    }
    u8* const target = pixels.data() + pixel * 4;
    const f32 destinationAlpha = static_cast<f32>(target[3]) / 255.f;
    const f32 outputAlpha = sourceAlpha + destinationAlpha * (1.f - sourceAlpha);
    if (outputAlpha <= 0.f) {
        target[0] = target[1] = target[2] = target[3] = 0;
        return;
    }
    const f32 inverse = 1.f / outputAlpha;
    const auto blend = [&](const u8 dst, const u8 src) {
        const f32 value =
            (static_cast<f32>(src) * sourceAlpha +
             static_cast<f32>(dst) * destinationAlpha * (1.f - sourceAlpha)) *
            inverse;
        return static_cast<u8>(std::lround(std::clamp(value, 0.f, 255.f)));
    };
    target[0] = blend(target[0], color.r);
    target[1] = blend(target[1], color.g);
    target[2] = blend(target[2], color.b);
    target[3] = static_cast<u8>(std::lround(std::clamp(outputAlpha * 255.f, 0.f, 255.f)));
}

[[maybe_unused]] std::vector<f32> blurMask(const std::vector<f32>& source, const i32 width,
                          const i32 height, const f32 sigma) {
    if (sigma <= 0.f) {
        return source;
    }
    const i32 radius = std::max(1, static_cast<i32>(std::ceil(sigma * 3.f)));
    std::vector<f32> kernel(static_cast<std::size_t>(2 * radius + 1));
    f32 sum = 0.f;
    for (i32 i = -radius; i <= radius; ++i) {
        const f32 value =
            std::exp(-(static_cast<f32>(i * i)) / (2.f * sigma * sigma));
        kernel[static_cast<std::size_t>(i + radius)] = value;
        sum += value;
    }
    for (f32& value : kernel) {
        value /= sum;
    }

    const std::size_t count = static_cast<std::size_t>(width) * height;
    std::vector<f32> horizontal(count, 0.f);
    std::vector<f32> result(count, 0.f);
    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            f32 value = 0.f;
            for (i32 k = -radius; k <= radius; ++k) {
                const i32 sx = x + k;
                if (sx < 0 || sx >= width) continue;
                value += source[static_cast<std::size_t>(y) * width + sx] *
                         kernel[static_cast<std::size_t>(k + radius)];
            }
            horizontal[static_cast<std::size_t>(y) * width + x] = value;
        }
    }
    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            f32 value = 0.f;
            for (i32 k = -radius; k <= radius; ++k) {
                const i32 sy = y + k;
                if (sy < 0 || sy >= height) continue;
                value += horizontal[static_cast<std::size_t>(sy) * width + x] *
                         kernel[static_cast<std::size_t>(k + radius)];
            }
            result[static_cast<std::size_t>(y) * width + x] = value;
        }
    }
    return result;
}

[[maybe_unused]] RasterGlyph makeStyledColorGlyph(const RasterGlyph& source,
                                 const ColorStyle& style) {
    RasterGlyph result = source;
    if (source.width <= 0 || source.height <= 0) {
        return result;
    }

    const i32 outlinePx = std::max(0, style.outlinePx);
    const i32 shadowDx = style.shadowDx;
    const i32 shadowDy = style.shadowDy;
    const f32 shadowBlur = std::max(0.f, style.shadowBlur);
    const i32 pad = outlinePx +
                    std::max(std::abs(shadowDx), std::abs(shadowDy)) +
                    static_cast<i32>(std::ceil(shadowBlur * 3.f)) + 4;
    const i32 width = source.width + 2 * pad;
    const i32 height = source.height + 2 * pad;
    const std::size_t pixelCount = static_cast<std::size_t>(width) * height;

    std::vector<f32> glyphMask(pixelCount, 0.f);
    for (i32 row = 0; row < source.height; ++row) {
        for (i32 column = 0; column < source.width; ++column) {
            const u8 value =
                source.bitmap[static_cast<std::size_t>(row) * source.width + column];
            glyphMask[static_cast<std::size_t>(row + pad) * width +
                      static_cast<std::size_t>(column + pad)] =
                static_cast<f32>(value) / 255.f;
        }
    }

    std::vector<u8> pixels(pixelCount * 4u, 0);
    const auto sampleMask = [&](const i32 x, const i32 y) -> f32 {
        if (x < 0 || y < 0 || x >= width || y >= height) return 0.f;
        return glyphMask[static_cast<std::size_t>(y) * width + x];
    };

    // 1) Weicher Schlagschatten.
    if (style.shadowOpacity > 0.f && style.shadow.a > 0) {
        std::vector<f32> shadowMask(pixelCount, 0.f);
        for (i32 y = 0; y < height; ++y) {
            for (i32 x = 0; x < width; ++x) {
                shadowMask[static_cast<std::size_t>(y) * width + x] =
                    sampleMask(x - shadowDx, y - shadowDy);
            }
        }
        if (shadowBlur > 0.f) {
            shadowMask = blurMask(shadowMask, width, height, shadowBlur);
        }
        const f32 opacity = std::clamp(style.shadowOpacity / 100.f, 0.f, 1.f);
        for (std::size_t i = 0; i < pixelCount; ++i) {
            if (shadowMask[i] > 0.f) {
                compositePixel(pixels, i, style.shadow, shadowMask[i] * opacity);
            }
        }
    }

    const bool needDistance = outlinePx > 0 ||
                              (style.rimPx > 0 && style.rimOpacity > 0.f);
    std::vector<f32> distanceToGlyph;
    std::vector<f32> distanceToOutside;
    if (needDistance) {
        distanceToGlyph.assign(pixelCount, kDistanceInfinity);
        distanceToOutside.assign(pixelCount, kDistanceInfinity);
        for (std::size_t i = 0; i < pixelCount; ++i) {
            if (glyphMask[i] >= 0.5f) {
                distanceToGlyph[i] = 0.f;
            } else {
                distanceToOutside[i] = 0.f;
            }
        }
        edt2d(distanceToGlyph, width, height);
        edt2d(distanceToOutside, width, height);
    }

    // 2) Dunkle Aussenkontur.
    if (outlinePx > 0) {
        std::vector<f32> outlineMask(pixelCount, 0.f);
        for (std::size_t i = 0; i < pixelCount; ++i) {
            const f32 distance = std::sqrt(distanceToGlyph[i]);
            outlineMask[i] = std::clamp(static_cast<f32>(outlinePx) + 0.5f - distance,
                                        0.f, 1.f);
        }
        for (std::size_t i = 0; i < pixelCount; ++i) {
            if (outlineMask[i] > 0.f) {
                compositePixel(pixels, i, style.outline, outlineMask[i]);
            }
        }
    }

    // 3) Goldflaeche mit diagonalem Verlauf.
    const f32 diagonal =
        static_cast<f32>(width * width + height * height);
    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            const std::size_t index = static_cast<std::size_t>(y) * width + x;
            const f32 mask = glyphMask[index];
            if (mask <= 0.f) {
                continue;
            }
            const f32 t = diagonal > 0.f
                              ? std::clamp(
                                    static_cast<f32>(x * width + y * height) / diagonal,
                                    0.f, 1.f)
                              : 0.f;
            const glx::Color gold = mixColor(style.goldLight, style.goldDark, t);
            compositePixel(pixels, index, gold, mask);
        }
    }

    // 4) Fase: unten/rechts dunkel, oben/links hell.
    const i32 bevelPx = std::max(0, style.bevelPx);
    if (bevelPx > 0) {
        const f32 darkOpacity =
            std::clamp(style.bevelDarkOpacity / 100.f, 0.f, 1.f);
        const f32 lightOpacity =
            std::clamp(style.bevelLightOpacity / 100.f, 0.f, 1.f);
        for (i32 y = 0; y < height; ++y) {
            for (i32 x = 0; x < width; ++x) {
                const std::size_t index = static_cast<std::size_t>(y) * width + x;
                const f32 mask = glyphMask[index];
                if (mask <= 0.f) continue;
                const f32 darkMask =
                    mask * (1.f - sampleMask(x + bevelPx, y + bevelPx));
                const f32 lightMask =
                    mask * (1.f - sampleMask(x - bevelPx, y - bevelPx));
                if (darkMask > 0.f) {
                    compositePixel(pixels, index, style.bevelDark,
                                   darkMask * darkOpacity);
                }
                if (lightMask > 0.f) {
                    compositePixel(pixels, index, style.bevelLight,
                                   lightMask * lightOpacity);
                }
            }
        }
    }

    // 5) Feine Innenkante als Streiflicht.
    if (style.rimPx > 0 && style.rimOpacity > 0.f) {
        const f32 opacity = std::clamp(style.rimOpacity / 100.f, 0.f, 1.f);
        for (std::size_t i = 0; i < pixelCount; ++i) {
            if (glyphMask[i] <= 0.f) continue;
            const f32 eroded =
                std::clamp(std::sqrt(distanceToOutside[i]) -
                               static_cast<f32>(style.rimPx) + 0.5f,
                           0.f, 1.f);
            const f32 rimMask = glyphMask[i] * (1.f - eroded);
            if (rimMask > 0.f) {
                compositePixel(pixels, i, style.rim, rimMask * opacity);
            }
        }
    }

    // Auf die sichtbaren Pixel zuschneiden (wie beim spaeteren Zuschneiden in
    // GimpGold), damit der Atlas nicht mit transparentem Rand aufgeblaeht wird.
    i32 minX = width;
    i32 minY = height;
    i32 maxX = -1;
    i32 maxY = -1;
    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            if (pixels[(static_cast<std::size_t>(y) * width + x) * 4 + 3] == 0) {
                continue;
            }
            minX = std::min(minX, x);
            minY = std::min(minY, y);
            maxX = std::max(maxX, x);
            maxY = std::max(maxY, y);
        }
    }
    result.bitmap.clear();
    if (maxX < minX || maxY < minY) {
        result.width = 0;
        result.height = 0;
        result.xOffset = 0;
        result.yOffset = 0;
        result.rgba.clear();
        return result;
    }

    const i32 croppedWidth = maxX - minX + 1;
    const i32 croppedHeight = maxY - minY + 1;
    std::vector<u8> cropped(static_cast<std::size_t>(croppedWidth) * croppedHeight * 4u);
    for (i32 row = 0; row < croppedHeight; ++row) {
        const u8* const sourceRow =
            pixels.data() +
            (static_cast<std::size_t>(row + minY) * width + minX) * 4;
        u8* const targetRow =
            cropped.data() + static_cast<std::size_t>(row) * croppedWidth * 4;
        std::copy_n(sourceRow, static_cast<std::size_t>(croppedWidth) * 4, targetRow);
    }
    result.width = croppedWidth;
    result.height = croppedHeight;
    result.xOffset = source.xOffset - pad + minX;
    result.yOffset = source.yOffset - pad + minY;
    result.rgba = std::move(cropped);
    return result;
}

[[maybe_unused]] glx::Image rasterToColorAtlas(const std::vector<RasterGlyph>& glyphs,
                              const i32 atlasHeight) {
    glx::Image atlas(kAtlasWidth, atlasHeight, glx::ImageFormat::Rgba, 0);
    for (const RasterGlyph& glyph : glyphs) {
        if (glyph.width <= 0 || glyph.height <= 0 || glyph.rgba.empty()) {
            continue;
        }
        for (i32 row = 0; row < glyph.height; ++row) {
            const u8* const source =
                glyph.rgba.data() +
                static_cast<std::size_t>(row) * glyph.width * 4;
            u8* const target =
                atlas.getScanline(glyph.y + row) + glyph.x * 4;
            std::copy_n(source, static_cast<std::size_t>(glyph.width) * 4,
                        target);
        }
    }
    return atlas;
}

glx::FontBinaryData makeBinaryFont(
    const std::vector<RasterGlyph>& glyphs, const glx::Image& atlas,
    const glx::FontBinaryKind kind, const std::string& family,
    const u32 unitsPerEm, const f32 emSize, const f32 ascent, const f32 descent,
    const f32 lineHeight, const f32 spread,
    const std::vector<glx::FontBinaryKerning>& kerning) {
    glx::FontBinaryData data;
    data.header.kind = static_cast<u32>(kind);
    data.header.flags = 0;
    data.header.fallback = glx::kFontBinaryNoFallback;
    for (const RasterGlyph& glyph : glyphs) {
        if (glyph.codepoint == '?') {
            data.header.fallback = '?';
            break;
        }
    }
    data.header.unitsPerEm = unitsPerEm;
    data.header.emSize = emSize;
    data.header.ascent = ascent;
    data.header.descent = descent;
    data.header.lineHeight = lineHeight;
    data.header.spread = spread;
    data.family = family;

    data.glyphs.reserve(glyphs.size());
    for (const RasterGlyph& glyph : glyphs) {
        glx::FontBinaryGlyph entry;
        entry.codepoint = glyph.codepoint;
        entry.atlas = glx::FontGlyphRect{
            static_cast<f32>(glyph.x), static_cast<f32>(glyph.y),
            static_cast<f32>(glyph.width), static_cast<f32>(glyph.height)};
        entry.bearing = vec2{static_cast<f32>(glyph.xOffset),
                             -static_cast<f32>(glyph.yOffset)};
        entry.advance = glyph.advance;
        data.glyphs.push_back(entry);
    }
    data.kerning = kerning;
    data.atlasPng = glx::ImageIO::Encode(atlas, glx::ImageFileFormat::Png);
    return data;
}

struct RasterizedFace {
    std::vector<RasterGlyph> glyphs;
    std::vector<glx::FontBinaryKerning> kerning;
    f32 ascent{0.f};
    f32 descent{0.f};
    f32 lineHeight{0.f};
};

RasterizedFace rasterizeFace(const stbtt_fontinfo& info, const f32 size,
                             const std::span<const u32> codepoints) {
    const f32 scale = stbtt_ScaleForMappingEmToPixels(&info, size);
    i32 ascentUnits = 0;
    i32 descentUnits = 0;
    i32 lineGapUnits = 0;
    stbtt_GetFontVMetrics(&info, &ascentUnits, &descentUnits, &lineGapUnits);

    RasterizedFace result;
    result.ascent = static_cast<f32>(ascentUnits) * scale;
    result.descent = static_cast<f32>(-descentUnits) * scale;
    result.lineHeight =
        static_cast<f32>(ascentUnits - descentUnits + lineGapUnits) * scale;

    result.glyphs.reserve(codepoints.size());
    for (const u32 codepoint : codepoints) {
        const i32 glyphIndex =
            stbtt_FindGlyphIndex(&info, static_cast<int>(codepoint));
        if (glyphIndex == 0) {
            continue;
        }
        i32 advanceUnits = 0;
        i32 leftSideBearing = 0;
        stbtt_GetGlyphHMetrics(&info, glyphIndex, &advanceUnits,
                               &leftSideBearing);
        i32 x0 = 0;
        i32 y0 = 0;
        i32 x1 = 0;
        i32 y1 = 0;
        stbtt_GetGlyphBitmapBox(&info, glyphIndex, scale, scale, &x0, &y0, &x1,
                                &y1);

        RasterGlyph glyph;
        glyph.codepoint = codepoint;
        glyph.glyphIndex = glyphIndex;
        glyph.width = x1 - x0;
        glyph.height = y1 - y0;
        glyph.xOffset = x0;
        glyph.yOffset = y0;
        glyph.advance = static_cast<f32>(advanceUnits) * scale;
        if (glyph.width > 0 && glyph.height > 0) {
            glyph.bitmap.resize(static_cast<std::size_t>(glyph.width) *
                                static_cast<std::size_t>(glyph.height));
            stbtt_MakeGlyphBitmap(&info, glyph.bitmap.data(), glyph.width,
                                  glyph.height, glyph.width, scale, scale,
                                  glyphIndex);
        }
        result.glyphs.push_back(std::move(glyph));
    }
    if (result.glyphs.empty()) {
        throw std::runtime_error(
            "Die Schrift enthält keine darstellbaren Glyphen.");
    }

    for (const RasterGlyph& left : result.glyphs) {
        for (const RasterGlyph& right : result.glyphs) {
            const int adjustment = stbtt_GetGlyphKernAdvance(
                &info, left.glyphIndex, right.glyphIndex);
            if (adjustment != 0) {
                result.kerning.push_back(glx::FontBinaryKerning{
                    left.codepoint, right.codepoint,
                    static_cast<f32>(adjustment) * scale});
            }
        }
    }
    return result;
}

glx::FontBinaryData combineFaces(
    const std::string& family, std::vector<glx::FontBinaryData>& faces) {
    if (faces.size() == 1) {
        return std::move(faces.front());
    }
    glx::FontBinaryData combined;
    combined.family = family;
    const glx::FontBinaryData& first = faces.front();
    combined.header = first.header;
    combined.header.faceCount = static_cast<u32>(faces.size());
    combined.glyphs = first.glyphs;
    combined.kerning = first.kerning;
    combined.atlasPng = first.atlasPng;
    combined.faces.reserve(faces.size());
    for (glx::FontBinaryData& source : faces) {
        glx::FontBinaryFace face;
        face.header = source.header;
        face.header.faceCount = 1;
        face.glyphs = std::move(source.glyphs);
        face.kerning = std::move(source.kerning);
        face.atlasPng = std::move(source.atlasPng);
        combined.faces.push_back(std::move(face));
    }
    return combined;
}

std::string hexColor(const glx::Color& color) {
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "#%02X%02X%02X",
                  static_cast<unsigned>(color.r),
                  static_cast<unsigned>(color.g),
                  static_cast<unsigned>(color.b));
    return buffer;
}

std::string numberString(const f32 value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.6g", static_cast<double>(value));
    return buffer;
}

std::vector<std::pair<std::string, std::string>> gimpEnvironment(
    const ColorStyle& style) {
    return {
        {"ATLAS_GOLD_LIGHT", hexColor(style.goldLight)},
        {"ATLAS_GOLD_DARK", hexColor(style.goldDark)},
        {"ATLAS_OUTLINE", hexColor(style.outline)},
        {"ATLAS_OUTLINE_PX", std::to_string(std::max(0, style.outlinePx))},
        {"ATLAS_BEVEL_PX", std::to_string(std::max(0, style.bevelPx))},
        {"ATLAS_BEVEL_DARK", hexColor(style.bevelDark)},
        {"ATLAS_BEVEL_DARK_OPACITY", numberString(style.bevelDarkOpacity)},
        {"ATLAS_BEVEL_LIGHT", hexColor(style.bevelLight)},
        {"ATLAS_BEVEL_LIGHT_OPACITY", numberString(style.bevelLightOpacity)},
        {"ATLAS_RIM_PX", std::to_string(std::max(0, style.rimPx))},
        {"ATLAS_RIM_COLOR", hexColor(style.rim)},
        {"ATLAS_RIM_OPACITY", numberString(style.rimOpacity)},
        {"ATLAS_SHADOW", hexColor(style.shadow)},
        {"ATLAS_SHADOW_OPACITY", numberString(style.shadowOpacity)},
        {"ATLAS_SHADOW_DX", std::to_string(style.shadowDx)},
        {"ATLAS_SHADOW_DY", std::to_string(style.shadowDy)},
        {"ATLAS_SHADOW_BLUR", numberString(style.shadowBlur)},
    };
}

GeneratedAtlasFont makeSdfFace(const stbtt_fontinfo& info, const std::string& family,
                               const f32 sdfSize, const f32 requestedSpread,
                               const std::span<const u32> codepoints) {
    const RasterizedFace sdfRaster = rasterizeFace(info, sdfSize, codepoints);
    const f32 sdfSpread =
        requestedSpread > 0.f ? std::max(requestedSpread, 0.5f)
                              : recommendedSpread(sdfSize);
    std::vector<RasterGlyph> sdfGlyphs = sdfRaster.glyphs;
    const i32 sdfPadding = static_cast<i32>(std::ceil(sdfSpread)) + 1;
    // Distanzen direkt aus den Konturen: ein aus dem 1-Bit-Raster berechnetes
    // Feld verliert die Kantenlage zwischen den Pixeln und wird treppig.
    const f32 scale = stbtt_ScaleForMappingEmToPixels(&info, sdfSize);
    for (RasterGlyph& glyph : sdfGlyphs) {
        if (glyph.width <= 0 || glyph.height <= 0) {
            continue;
        }
        int width = 0;
        int height = 0;
        int xOffset = 0;
        int yOffset = 0;
        unsigned char* const field = stbtt_GetCodepointSDF(
            &info, scale, static_cast<int>(glyph.codepoint), sdfPadding, 128,
            127.5f / sdfSpread, &width, &height, &xOffset, &yOffset);
        if (field == nullptr) {
            throw std::runtime_error("SDF-Glyphe konnte nicht erzeugt werden.");
        }
        glyph.bitmap.assign(field, field + static_cast<std::size_t>(width) * height);
        stbtt_FreeSDF(field, nullptr);
        glyph.width = width;
        glyph.height = height;
        glyph.xOffset = xOffset;
        glyph.yOffset = yOffset;
    }
    const i32 sdfHeight = packGlyphs(sdfGlyphs, kSdfPadding);
    if (sdfHeight <= 0) {
        throw std::runtime_error(
            "Glyphen passen nicht in den SDF-Atlas. Schriftgröße verkleinern.");
    }
    glx::Image sdfAtlas = rasterToGrayAtlas(sdfGlyphs, sdfHeight);
    GeneratedAtlasFont result;
    result.binary = makeBinaryFont(
        sdfGlyphs, sdfAtlas, glx::FontBinaryKind::Sdf, family, unitsPerEmOf(info),
        sdfSize, sdfRaster.ascent, sdfRaster.descent, sdfRaster.lineHeight,
        sdfSpread, sdfRaster.kerning);
    result.faces.push_back(
        GeneratedFace{sdfSize, std::move(sdfAtlas), sdfSpread});
    return result;
}

}  // namespace

GeneratedAtlasFont GenerateBitmapFace(const std::filesystem::path& input,
                                      const f32 size,
                                      const std::span<const u32> codepoints) {
    if (input.empty() || !std::filesystem::exists(input)) {
        throw std::runtime_error("Schriftdatei nicht gefunden: " +
                                 input.string());
    }
    if (!std::isfinite(size) || size <= 0.f) {
        throw std::runtime_error("Ungültige Schriftgröße.");
    }

    const std::vector<u8> data = glx::ReadFileBytes(input);
    const auto* const raw = reinterpret_cast<const unsigned char*>(data.data());
    const int offset = stbtt_GetFontOffsetForIndex(raw, 0);
    if (offset < 0) {
        throw std::runtime_error("Schriftdatei konnte nicht gelesen werden.");
    }
    stbtt_fontinfo info{};
    if (stbtt_InitFont(&info, raw, offset) == 0) {
        throw std::runtime_error("Schriftformat wird nicht unterstützt.");
    }

    std::vector<u32> actualCodepoints;
    if (codepoints.empty()) {
        actualCodepoints = defaultCodepoints();
    } else {
        actualCodepoints.assign(codepoints.begin(), codepoints.end());
        std::sort(actualCodepoints.begin(), actualCodepoints.end());
        actualCodepoints.erase(
            std::unique(actualCodepoints.begin(), actualCodepoints.end()),
            actualCodepoints.end());
    }
    if (actualCodepoints.empty()) {
        throw std::runtime_error("Die Zeichenliste enthält keine gültigen Zeichen.");
    }

    const RasterizedFace raster = rasterizeFace(info, size, actualCodepoints);
    std::vector<RasterGlyph> packed = raster.glyphs;
    const i32 atlasHeight = packGlyphs(packed, kBitmapPadding);
    if (atlasHeight <= 0) {
        throw std::runtime_error(
            "Glyphen passen nicht in den Bitmap-Atlas. Schriftgröße verkleinern.");
    }
    const glx::Image atlas = rasterToGrayAtlas(packed, atlasHeight);

    GeneratedAtlasFont result;
    result.binary = makeBinaryFont(
        packed, atlas, glx::FontBinaryKind::Bitmap, fontFamilyName(info, input),
        unitsPerEmOf(info), size, raster.ascent, raster.descent,
        raster.lineHeight, 0.f, raster.kerning);
    result.faces.push_back(GeneratedFace{size, atlas, 0.f});
    return result;
}

GeneratedAtlasFont GenerateSdfFace(const std::filesystem::path& input, const f32 size,
                                   const f32 spread) {
    if (!std::filesystem::exists(input)) {
        throw std::runtime_error("Schriftdatei nicht gefunden: " + input.string());
    }
    const std::vector<u8> data = glx::ReadFileBytes(input);
    const auto* const raw = reinterpret_cast<const unsigned char*>(data.data());
    const int offset = stbtt_GetFontOffsetForIndex(raw, 0);
    stbtt_fontinfo info{};
    if (offset < 0 || stbtt_InitFont(&info, raw, offset) == 0) {
        throw std::runtime_error("Schriftformat wird nicht unterstützt.");
    }
    return makeSdfFace(info, fontFamilyName(info, input), size, spread, defaultCodepoints());
}

GeneratedFontSet GenerateFonts(const std::filesystem::path& input,
                               const std::span<const f32> bitmapSizes,
                               const f32 sdfSize,
                               const f32 requestedSpread,
                               const ColorStyle& colorStyle) {
    if (input.empty()) {
        throw std::runtime_error("Keine Schriftdatei angegeben.");
    }
    if (!std::filesystem::exists(input)) {
        throw std::runtime_error("Schriftdatei nicht gefunden: " +
                                 input.string());
    }
    if (bitmapSizes.empty()) {
        throw std::runtime_error("Keine Bitmap-Schriftgrößen angegeben.");
    }
    std::vector<f32> sizes(bitmapSizes.begin(), bitmapSizes.end());
    for (const f32 size : sizes) {
        if (!std::isfinite(size) || size <= 0.f) {
            throw std::runtime_error("Ungültige Bitmap-Schriftgröße.");
        }
    }
    std::sort(sizes.begin(), sizes.end());
    sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
    if (!std::isfinite(sdfSize) || sdfSize <= 0.f) {
        throw std::runtime_error("Ungültige SDF-Schriftgröße.");
    }
    if (!std::isfinite(requestedSpread)) {
        throw std::runtime_error("Ungültiger SDF-Spread.");
    }

    const std::vector<u8> data = glx::ReadFileBytes(input);
    const auto* const raw =
        reinterpret_cast<const unsigned char*>(data.data());
    const int offset = stbtt_GetFontOffsetForIndex(raw, 0);
    if (offset < 0) {
        throw std::runtime_error("Schriftdatei konnte nicht gelesen werden.");
    }
    stbtt_fontinfo info{};
    if (stbtt_InitFont(&info, raw, offset) == 0) {
        throw std::runtime_error("Schriftformat wird nicht unterstützt.");
    }

    const u32 unitsPerEm = unitsPerEmOf(info);
    const std::string family = fontFamilyName(info, input);
    std::vector<u32> codepoints = colorStyle.characters.empty()
                                     ? defaultCodepoints()
                                     : decodeUtf8(colorStyle.characters);
    if (codepoints.empty()) {
        throw std::runtime_error("Die Zeichenliste enthält keine gültigen Zeichen.");
    }

    GeneratedFontSet result;
    result.family = family;

    std::vector<glx::FontBinaryData> bitmapBinaries;
    std::vector<glx::FontBinaryData> colorBinaries;
    bitmapBinaries.reserve(sizes.size());
    colorBinaries.reserve(sizes.size());
    result.bitmap.faces.reserve(sizes.size());
    result.color.faces.reserve(sizes.size());

    for (const f32 size : sizes) {
        const RasterizedFace raster = rasterizeFace(info, size, codepoints);
        std::vector<RasterGlyph> packed = raster.glyphs;
        const i32 atlasHeight = packGlyphs(packed, kBitmapPadding);
        if (atlasHeight <= 0) {
            throw std::runtime_error(
                "Glyphen passen nicht in den Bitmap-Atlas. Schriftgröße verkleinern.");
        }
        glx::Image bitmapAtlas = rasterToGrayAtlas(packed, atlasHeight);
        bitmapBinaries.push_back(makeBinaryFont(
            packed, bitmapAtlas, glx::FontBinaryKind::Bitmap, family,
            unitsPerEm, size, raster.ascent, raster.descent, raster.lineHeight,
            0.f, raster.kerning));
        result.bitmap.faces.push_back(
            GeneratedFace{size, std::move(bitmapAtlas), 0.f});

        GimpGoldRequest gold;
        gold.input = input;
        gold.size = size;
        gold.script = DefaultGimpScriptPath();
        gold.environment = gimpEnvironment(colorStyle);
        GimpGoldResult goldResult = LoadGimpGoldFont(gold, codepoints);
        colorBinaries.push_back(std::move(goldResult.binary));
        result.color.faces.push_back(
            GeneratedFace{size, std::move(goldResult.atlas), 0.f});
    }

    result.sdf = makeSdfFace(info, family, sdfSize, requestedSpread, codepoints);

    result.bitmap.binary = combineFaces(family, bitmapBinaries);
    result.color.binary = combineFaces(family, colorBinaries);
    return result;
}

GeneratedFontSet GenerateFonts(const std::filesystem::path& input,
                               const f32 size, const f32 requestedSpread,
                               const ColorStyle& colorStyle) {
    return GenerateFonts(input, std::span<const f32>(&size, 1), size,
                         requestedSpread, colorStyle);
}

}  // namespace fontgen
