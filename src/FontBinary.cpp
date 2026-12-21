//
// Implementation of the .sglfont binary loader (ported from SGL's
// FontBinary.hpp / Font::LoadBinary / BakedMeshFont parser).
//
#include "GLX/FontBinary.hpp"

#include <GLX/Logger.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <utility>

namespace glx {
namespace {

constexpr std::size_t kGlyphRecordSize = 32;
constexpr std::size_t kKerningRecordSize = 12;

u32 encodeF32(const f32 value) noexcept {
    return std::bit_cast<u32>(value);
}

f32 decodeF32(const u32 value) noexcept {
    return std::bit_cast<f32>(value);
}

class ByteWriter {
public:
    void writeU8(const u8 value) { m_data.push_back(value); }

    void writeU32(const u32 value) {
        m_data.push_back(static_cast<u8>(value & 0xFFu));
        m_data.push_back(static_cast<u8>((value >> 8) & 0xFFu));
        m_data.push_back(static_cast<u8>((value >> 16) & 0xFFu));
        m_data.push_back(static_cast<u8>((value >> 24) & 0xFFu));
    }

    void writeF32(const f32 value) { writeU32(encodeF32(value)); }

    void writeBytes(const std::span<const u8> values) {
        m_data.insert(m_data.end(), values.begin(), values.end());
    }

    void writeString(const std::string_view text) {
        m_data.insert(m_data.end(), text.begin(), text.end());
    }

    [[nodiscard]] const std::vector<u8>& data() const noexcept { return m_data; }
    [[nodiscard]] std::vector<u8> take() { return std::move(m_data); }

private:
    std::vector<u8> m_data;
};

class ByteReader {
public:
    explicit ByteReader(const std::span<const u8> data) : m_data(data) {}

    [[nodiscard]] bool readU8(u8& value) {
        if (m_offset + 1 > m_data.size()) return false;
        value = m_data[m_offset++];
        return true;
    }

    [[nodiscard]] bool readU32(u32& value) {
        if (m_offset + 4 > m_data.size()) return false;
        value = static_cast<u32>(m_data[m_offset]) |
                (static_cast<u32>(m_data[m_offset + 1]) << 8) |
                (static_cast<u32>(m_data[m_offset + 2]) << 16) |
                (static_cast<u32>(m_data[m_offset + 3]) << 24);
        m_offset += 4;
        return true;
    }

    [[nodiscard]] bool readF32(f32& value) {
        u32 bits = 0;
        if (!readU32(bits)) return false;
        value = decodeF32(bits);
        return true;
    }

    [[nodiscard]] bool readBytes(const std::span<u8> destination) {
        if (m_offset + destination.size() > m_data.size()) return false;
        std::copy_n(m_data.begin() + static_cast<std::ptrdiff_t>(m_offset),
                    destination.size(), destination.begin());
        m_offset += destination.size();
        return true;
    }

    [[nodiscard]] std::span<const u8> remainder() const { return m_data.subspan(m_offset); }
    [[nodiscard]] std::size_t remaining() const noexcept { return m_data.size() - m_offset; }

private:
    std::span<const u8> m_data;
    std::size_t m_offset{0};
};

[[nodiscard]] bool finite(const f32 value) noexcept {
    return std::isfinite(value);
}

[[nodiscard]] FontBinaryHeader readHeader(ByteReader& input, u32& version) {
    std::array<u8, kFontBinaryMagic.size()> magic{};
    if (!input.readBytes(magic)) throw FontBinaryError("Schriftdatei ist zu kurz.");
    if (!HasFontBinaryMagic(magic)) throw FontBinaryError("Keine SGL-Font-Magic.");

    u32 headerSize = 0;
    if (!input.readU32(version) || !input.readU32(headerSize)) {
        throw FontBinaryError("Schriftkopf ist unvollständig.");
    }
    if (version != kFontBinaryVersion && version != kFontBinaryVersionMultiSize) {
        throw FontBinaryError("Unbekannte Formatversion " + std::to_string(version) + ".");
    }
    if (headerSize != kFontBinaryHeaderSize) {
        throw FontBinaryError("Ungültige Kopfgröße " + std::to_string(headerSize) + ".");
    }

    FontBinaryHeader header;
    u32 reserved0 = 0;
    u32 reserved1 = 0;
    u32 reserved2 = 0;
    if (!input.readU32(header.kind) || !input.readU32(header.flags) ||
        !input.readU32(header.glyphCount) || !input.readU32(header.kerningCount) ||
        !input.readU32(header.fallback) || !input.readU32(header.unitsPerEm) ||
        !input.readU32(header.familyBytes) || !input.readU32(header.payloadBytes) ||
        !input.readF32(header.emSize) || !input.readF32(header.ascent) ||
        !input.readF32(header.descent) || !input.readF32(header.lineHeight) ||
        !input.readF32(header.spread) || !input.readU32(reserved0) ||
        !input.readU32(reserved1) || !input.readU32(reserved2)) {
        throw FontBinaryError("Schriftkopf ist unvollständig.");
    }
    if (version == kFontBinaryVersionMultiSize) {
        if (reserved0 == 0) {
            throw FontBinaryError("Ungültige Anzahl an Schriftgrößen in Binärdatei.");
        }
        header.faceCount = reserved0;
    } else {
        header.faceCount = 1;
    }
    return header;
}

void writeHeader(ByteWriter& output, const FontBinaryHeader& header,
                 const u32 version = kFontBinaryVersion,
                 const u32 faceCount = 0) {
    output.writeBytes(kFontBinaryMagic);
    output.writeU32(version);
    output.writeU32(kFontBinaryHeaderSize);
    output.writeU32(header.kind);
    output.writeU32(header.flags);
    output.writeU32(header.glyphCount);
    output.writeU32(header.kerningCount);
    output.writeU32(header.fallback);
    output.writeU32(header.unitsPerEm);
    output.writeU32(header.familyBytes);
    output.writeU32(header.payloadBytes);
    output.writeF32(header.emSize);
    output.writeF32(header.ascent);
    output.writeF32(header.descent);
    output.writeF32(header.lineHeight);
    output.writeF32(header.spread);
    output.writeU32(version == kFontBinaryVersionMultiSize ? faceCount : 0);
    output.writeU32(0);
    output.writeU32(0);
}

void readGlyphTable(ByteReader& input, const u32 glyphCount,
                    std::vector<FontBinaryGlyph>& glyphs) {
    if (glyphCount == 0) {
        throw FontBinaryError("Binäre Schrift enthält keine Glyphen.");
    }
    if (glyphCount > input.remaining() / kGlyphRecordSize) {
        throw FontBinaryError("Glyphentabelle ist abgeschnitten.");
    }
    glyphs.reserve(glyphCount);
    for (u32 i = 0; i < glyphCount; ++i) {
        FontBinaryGlyph glyph;
        if (!input.readU32(glyph.codepoint) || !input.readF32(glyph.atlas.x) ||
            !input.readF32(glyph.atlas.y) || !input.readF32(glyph.atlas.width) ||
            !input.readF32(glyph.atlas.height) || !input.readF32(glyph.bearing.x) ||
            !input.readF32(glyph.bearing.y) || !input.readF32(glyph.advance)) {
            throw FontBinaryError("Glyphentabelle ist abgeschnitten.");
        }
        if (!finite(glyph.atlas.x) || !finite(glyph.atlas.y) ||
            !finite(glyph.atlas.width) || !finite(glyph.atlas.height) ||
            !finite(glyph.bearing.x) || !finite(glyph.bearing.y) ||
            !finite(glyph.advance) || glyph.atlas.x < 0.f || glyph.atlas.y < 0.f ||
            glyph.atlas.width < 0.f || glyph.atlas.height < 0.f) {
            throw FontBinaryError("Ungültiger Glypheneintrag in Binärdatei.");
        }
        glyphs.push_back(glyph);
    }
}

void readKerningTable(ByteReader& input, const u32 kerningCount,
                       std::vector<FontBinaryKerning>& kerning) {
    if (kerningCount > input.remaining() / kKerningRecordSize) {
        throw FontBinaryError("Kerning-Tabelle ist abgeschnitten.");
    }
    kerning.reserve(kerningCount);
    for (u32 i = 0; i < kerningCount; ++i) {
        FontBinaryKerning pair;
        if (!input.readU32(pair.left) || !input.readU32(pair.right) ||
            !input.readF32(pair.adjustment) || !finite(pair.adjustment)) {
            throw FontBinaryError("Kerning-Tabelle ist abgeschnitten.");
        }
        kerning.push_back(pair);
    }
}

void writeGlyphTable(ByteWriter& output,
                     const std::vector<FontBinaryGlyph>& glyphs) {
    for (const FontBinaryGlyph& glyph : glyphs) {
        output.writeU32(glyph.codepoint);
        output.writeF32(glyph.atlas.x);
        output.writeF32(glyph.atlas.y);
        output.writeF32(glyph.atlas.width);
        output.writeF32(glyph.atlas.height);
        output.writeF32(glyph.bearing.x);
        output.writeF32(glyph.bearing.y);
        output.writeF32(glyph.advance);
    }
}

void writeKerningTable(ByteWriter& output,
                        const std::vector<FontBinaryKerning>& kerning) {
    for (const FontBinaryKerning& pair : kerning) {
        output.writeU32(pair.left);
        output.writeU32(pair.right);
        output.writeF32(pair.adjustment);
    }
}

void validateAtlasHeader(const FontBinaryHeader& header) {
    if (!finite(header.emSize) || !finite(header.ascent) ||
        !finite(header.descent) || !finite(header.lineHeight) ||
        !finite(header.spread) || header.emSize <= 0.f) {
        throw FontBinaryError("Ungültige Schriftmetriken in Binärdatei.");
    }
    if (header.kind > static_cast<u32>(FontBinaryKind::Color) ||
        header.kind == static_cast<u32>(FontBinaryKind::Mesh)) {
        throw FontBinaryError("Unbekannte Schriftart in Binärdatei.");
    }
}

FontBinaryFace readAtlasFace(ByteReader& input) {
    FontBinaryFace face;
    FontBinaryHeader& header = face.header;
    if (!input.readU32(header.kind) || !input.readU32(header.flags) ||
        !input.readU32(header.glyphCount) || !input.readU32(header.kerningCount) ||
        !input.readU32(header.fallback) || !input.readU32(header.unitsPerEm) ||
        !input.readU32(header.payloadBytes) || !input.readF32(header.emSize) ||
        !input.readF32(header.ascent) || !input.readF32(header.descent) ||
        !input.readF32(header.lineHeight) || !input.readF32(header.spread)) {
        throw FontBinaryError("Schriftgrößen-Kopf ist abgeschnitten.");
    }
    validateAtlasHeader(header);
    readGlyphTable(input, header.glyphCount, face.glyphs);
    readKerningTable(input, header.kerningCount, face.kerning);
    if (header.payloadBytes == 0 || header.payloadBytes > input.remaining()) {
        throw FontBinaryError("Atlas-Payload ist abgeschnitten.");
    }
    std::vector<u8> payload(header.payloadBytes);
    if (!input.readBytes(payload)) {
        throw FontBinaryError("Atlas-Payload ist abgeschnitten.");
    }
    face.atlasPng = std::move(payload);
    header.faceCount = 1;
    return face;
}

void writeAtlasFace(ByteWriter& output, const FontBinaryFace& face) {
    const FontBinaryHeader header = face.header;
    output.writeU32(header.kind);
    output.writeU32(header.flags);
    output.writeU32(static_cast<u32>(face.glyphs.size()));
    output.writeU32(static_cast<u32>(face.kerning.size()));
    output.writeU32(header.fallback);
    output.writeU32(header.unitsPerEm);
    output.writeU32(static_cast<u32>(face.atlasPng.size()));
    output.writeF32(header.emSize);
    output.writeF32(header.ascent);
    output.writeF32(header.descent);
    output.writeF32(header.lineHeight);
    output.writeF32(header.spread);
    writeGlyphTable(output, face.glyphs);
    writeKerningTable(output, face.kerning);
    output.writeBytes(face.atlasPng);
}

void readMeshPayload(ByteReader& payload, const std::vector<FontBinaryGlyph>& glyphs,
                     std::vector<FontBinaryMeshGlyph>& meshes) {
    meshes.reserve(glyphs.size());
    for (const FontBinaryGlyph& record : glyphs) {
        u32 codepoint = 0;
        u32 vertexCount = 0;
        u32 indexCount = 0;
        f32 depth = 0.f;
        if (!payload.readU32(codepoint) || !payload.readU32(vertexCount) ||
            !payload.readU32(indexCount) || !payload.readF32(depth)) {
            throw FontBinaryError("Mesh-Record ist abgeschnitten.");
        }
        if (codepoint != record.codepoint) {
            throw FontBinaryError("Mesh-Record passt nicht zur Glyphentabelle.");
        }
        if (indexCount % 3u != 0u || !finite(depth) || depth < 0.f) {
            throw FontBinaryError("Ungültiger Mesh-Record in Binärdatei.");
        }

        const u64 needed = static_cast<u64>(vertexCount) * 24u +
                           static_cast<u64>(indexCount) * 4u;
        if (needed > payload.remaining()) {
            throw FontBinaryError("Mesh-Daten sind abgeschnitten.");
        }

        FontBinaryMeshGlyph mesh;
        mesh.codepoint = codepoint;
        mesh.bearingX = record.bearing.x;
        mesh.bearingY = record.bearing.y;
        mesh.advance = record.advance;
        mesh.depth = depth;
        mesh.positions.resize(vertexCount);
        mesh.normals.resize(vertexCount);
        mesh.indices.resize(indexCount);

        for (vec3& position : mesh.positions) {
            if (!payload.readF32(position.x) || !payload.readF32(position.y) ||
                !payload.readF32(position.z)) {
                throw FontBinaryError("Mesh-Positionen sind abgeschnitten.");
            }
        }
        for (vec3& normal : mesh.normals) {
            if (!payload.readF32(normal.x) || !payload.readF32(normal.y) ||
                !payload.readF32(normal.z)) {
                throw FontBinaryError("Mesh-Normalen sind abgeschnitten.");
            }
        }
        for (u32& index : mesh.indices) {
            if (!payload.readU32(index)) {
                throw FontBinaryError("Mesh-Indizes sind abgeschnitten.");
            }
            if (index >= vertexCount) {
                throw FontBinaryError("Mesh-Index liegt außerhalb der Vertexliste.");
            }
        }
        meshes.push_back(std::move(mesh));
    }
}

void writeMeshPayload(ByteWriter& output, const FontBinaryData& data) {
    for (const FontBinaryMeshGlyph& mesh : data.meshGlyphs) {
        output.writeU32(mesh.codepoint);
        output.writeU32(static_cast<u32>(mesh.positions.size()));
        output.writeU32(static_cast<u32>(mesh.indices.size()));
        output.writeF32(mesh.depth);
        for (const vec3& position : mesh.positions) {
            output.writeF32(position.x);
            output.writeF32(position.y);
            output.writeF32(position.z);
        }
        for (const vec3& normal : mesh.normals) {
            output.writeF32(normal.x);
            output.writeF32(normal.y);
            output.writeF32(normal.z);
        }
        for (const u32 index : mesh.indices) output.writeU32(index);
    }
}

}  // namespace

const FontBinaryGlyph* FontBinaryFace::findGlyph(const u32 codepoint) const noexcept {
    const auto it = std::find_if(glyphs.begin(), glyphs.end(),
                                 [codepoint](const FontBinaryGlyph& glyph) {
                                     return glyph.codepoint == codepoint;
                                 });
    return it == glyphs.end() ? nullptr : &*it;
}

std::optional<u32> FontBinaryFace::fallback() const noexcept {
    if (header.fallback == kFontBinaryNoFallback) return std::nullopt;
    return header.fallback;
}

f32 FontBinaryFace::kerningFor(const u32 left, const u32 right) const noexcept {
    for (const FontBinaryKerning& pair : kerning) {
        if (pair.left == left && pair.right == right) return pair.adjustment;
    }
    return 0.f;
}

const FontBinaryGlyph* FontBinaryData::findGlyph(const u32 codepoint) const noexcept {
    const auto it = std::find_if(glyphs.begin(), glyphs.end(),
                                 [codepoint](const FontBinaryGlyph& glyph) {
                                     return glyph.codepoint == codepoint;
                                 });
    return it == glyphs.end() ? nullptr : &*it;
}

std::optional<u32> FontBinaryData::fallback() const noexcept {
    if (header.fallback == kFontBinaryNoFallback) return std::nullopt;
    return header.fallback;
}

f32 FontBinaryData::kerningFor(const u32 left, const u32 right) const noexcept {
    for (const FontBinaryKerning& pair : kerning) {
        if (pair.left == left && pair.right == right) return pair.adjustment;
    }
    return 0.f;
}

std::vector<f32> FontBinaryData::availableSizes() const {
    std::vector<f32> sizes;
    if (!faces.empty()) {
        sizes.reserve(faces.size());
        for (const FontBinaryFace& face : faces) {
            if (face.header.emSize > 0.f && finite(face.header.emSize)) {
                sizes.push_back(face.header.emSize);
            }
        }
    } else if (header.emSize > 0.f && finite(header.emSize)) {
        sizes.push_back(header.emSize);
    }
    std::sort(sizes.begin(), sizes.end());
    sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
    return sizes;
}

const FontBinaryFace* FontBinaryData::findFace(const f32 size,
                                               const f32 tolerance) const noexcept {
    for (const FontBinaryFace& face : faces) {
        if (std::abs(face.header.emSize - size) <= tolerance) {
            return &face;
        }
    }
    return nullptr;
}

bool HasFontBinaryMagic(const std::span<const u8> data) noexcept {
    if (data.size() < kFontBinaryMagic.size()) return false;
    return std::equal(kFontBinaryMagic.begin(), kFontBinaryMagic.end(), data.begin());
}

bool IsFontBinaryFile(const std::filesystem::path& file) {
    std::ifstream input(file, std::ios::binary);
    if (!input) return false;
    std::array<u8, kFontBinaryMagic.size()> magic{};
    input.read(reinterpret_cast<char*>(magic.data()),
               static_cast<std::streamsize>(magic.size()));
    if (!input) return false;
    return HasFontBinaryMagic(magic);
}

std::vector<u8> ReadFileBytes(const std::filesystem::path& file) {
    std::ifstream input(file, std::ios::binary);
    if (!input) throw FontBinaryError("Datei konnte nicht geöffnet werden: " + file.string());
    input.seekg(0, std::ios::end);
    const std::streamoff size = input.tellg();
    if (size < 0) {
        throw FontBinaryError("Dateigröße konnte nicht ermittelt werden: " + file.string());
    }
    input.seekg(0, std::ios::beg);
    std::vector<u8> bytes(static_cast<std::size_t>(size));
    if (!bytes.empty()) {
        input.read(reinterpret_cast<char*>(bytes.data()),
                   static_cast<std::streamsize>(bytes.size()));
        if (!input) {
            throw FontBinaryError("Datei konnte nicht vollständig gelesen werden: " +
                                  file.string());
        }
    }
    return bytes;
}

FontBinaryData LoadFontBinaryFromMemory(const std::span<const u8> data) {
    ByteReader input(data);
    u32 version = 0;
    FontBinaryData font;
    font.header = readHeader(input, version);

    const auto header = font.header;
    if (!finite(header.emSize) || !finite(header.ascent) ||
        !finite(header.descent) || !finite(header.lineHeight) ||
        !finite(header.spread) || header.emSize <= 0.f) {
        throw FontBinaryError("Ungültige Schriftmetriken in Binärdatei.");
    }
    if (header.kind > static_cast<u32>(FontBinaryKind::Color)) {
        throw FontBinaryError("Unbekannte Schriftart in Binärdatei.");
    }
    if (version == kFontBinaryVersion && header.glyphCount == 0) {
        throw FontBinaryError("Binäre Schrift enthält keine Glyphen.");
    }

    // Family name is stored before the tables; parse it here directly and let
    // the table readers start after the name.
    if (header.familyBytes > input.remaining()) {
        throw FontBinaryError("Abgeschnittener Family-Name in Binärdatei.");
    }
    std::vector<u8> familyBytes(header.familyBytes);
    if (!input.readBytes(familyBytes)) {
        throw FontBinaryError("Abgeschnittener Family-Name in Binärdatei.");
    }
    font.family.assign(reinterpret_cast<const char*>(familyBytes.data()), familyBytes.size());

    if (version == kFontBinaryVersionMultiSize) {
        if (header.kind == static_cast<u32>(FontBinaryKind::Mesh)) {
            throw FontBinaryError("Mesh-Schriften unterstützen keine mehreren Größen.");
        }
        if (header.faceCount == 0) {
            throw FontBinaryError("Binäre Schrift enthält keine Schriftgrößen.");
        }
        if (header.faceCount > input.remaining() / 48u) {
            throw FontBinaryError("Schriftgrößen-Tabelle ist abgeschnitten.");
        }
        font.faces.reserve(header.faceCount);
        for (u32 i = 0; i < header.faceCount; ++i) {
            font.faces.push_back(readAtlasFace(input));
        }
        if (font.faces.empty()) {
            throw FontBinaryError("Binäre Schrift enthält keine Schriftgrößen.");
        }
        const FontBinaryFace& primary = font.faces.front();
        font.header = primary.header;
        font.header.familyBytes = header.familyBytes;
        font.header.faceCount = static_cast<u32>(font.faces.size());
        font.glyphs = primary.glyphs;
        font.kerning = primary.kerning;
        font.atlasPng = primary.atlasPng;

        LOG_DEBUG("glx", "SGL-Font geladen: {} ({} Größen, {} Glyphen, kind={})",
                  font.family, font.faces.size(), font.glyphs.size(), header.kind);
        return font;
    }

    readGlyphTable(input, header.glyphCount, font.glyphs);
    readKerningTable(input, header.kerningCount, font.kerning);

    if (header.payloadBytes > input.remaining()) {
        throw FontBinaryError("Payload ist abgeschnitten.");
    }
    const std::span<const u8> payload = input.remainder().first(header.payloadBytes);

    if (font.isMesh()) {
        ByteReader meshInput(payload);
        readMeshPayload(meshInput, font.glyphs, font.meshGlyphs);
        if (font.meshGlyphs.empty()) {
            throw FontBinaryError("Mesh-Schrift enthält keine Glyphen.");
        }
    } else {
        font.atlasPng.assign(payload.begin(), payload.end());
        if (font.atlasPng.empty()) {
            throw FontBinaryError("Atlas-Payload ist leer.");
        }
    }

    LOG_DEBUG("glx", "SGL-Font geladen: {} ({} Glyphen, kind={})", font.family,
              font.glyphs.size(), header.kind);
    return font;
}

FontBinaryData LoadFontBinary(const std::filesystem::path& file) {
    return LoadFontBinaryFromMemory(ReadFileBytes(file));
}

std::expected<FontBinaryData, std::string> TryLoadFontBinaryFromMemory(
    const std::span<const u8> data) noexcept {
    try {
        return LoadFontBinaryFromMemory(data);
    } catch (const std::exception& error) {
        return std::unexpected(std::string(error.what()));
    }
}

std::expected<FontBinaryData, std::string> TryLoadFontBinary(
    const std::filesystem::path& file) noexcept {
    try {
        return LoadFontBinary(file);
    } catch (const std::exception& error) {
        return std::unexpected(std::string(error.what()));
    }
}

std::vector<u8> SaveFontBinary(const FontBinaryData& data) {
    if (!data.faces.empty() && !data.isMesh() && data.faces.size() > 1) {
        const FontBinaryFace& primary = data.faces.front();
        FontBinaryHeader header = primary.header;
        header.glyphCount = static_cast<u32>(primary.glyphs.size());
        header.kerningCount = static_cast<u32>(primary.kerning.size());
        header.familyBytes = static_cast<u32>(data.family.size());
        header.payloadBytes = static_cast<u32>(primary.atlasPng.size());
        header.faceCount = static_cast<u32>(data.faces.size());
        if (header.kind == static_cast<u32>(FontBinaryKind::Mesh)) {
            throw FontBinaryError("Mesh-Schriften unterstützen keine mehreren Größen.");
        }

        ByteWriter output;
        writeHeader(output, header, kFontBinaryVersionMultiSize, header.faceCount);
        output.writeString(data.family);
        for (const FontBinaryFace& face : data.faces) {
            writeAtlasFace(output, face);
        }
        return output.take();
    }

    FontBinaryHeader header = data.header;
    header.glyphCount = static_cast<u32>(data.glyphs.size());
    header.kerningCount = static_cast<u32>(data.kerning.size());
    header.familyBytes = static_cast<u32>(data.family.size());

    ByteWriter payload;
    if (data.isMesh()) {
        writeMeshPayload(payload, data);
    } else {
        payload.writeBytes(data.atlasPng);
    }
    header.payloadBytes = static_cast<u32>(payload.data().size());

    ByteWriter output;
    writeHeader(output, header);
    output.writeString(data.family);
    writeGlyphTable(output, data.glyphs);
    writeKerningTable(output, data.kerning);
    output.writeBytes(payload.data());
    return output.take();
}

}  // namespace glx
