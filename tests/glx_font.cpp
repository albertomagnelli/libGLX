// Tests for the ported .sglfont loader (binary format, atlas and mesh fonts).
#include <GLX/DefaultFont.hpp>
#include <GLX/Font.hpp>
#include <GLX/FontBinary.hpp>
#include <GLX/MeshFont.hpp>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition))                                                         \
        {                                                                         \
            std::fprintf(stderr, "FEHLER: %s (Zeile %d)\n", #condition, __LINE__); \
            ++failures;                                                            \
        }                                                                         \
    } while (false)

int main()
{
#ifndef GLX_FONT_TEST_PATH
#error "GLX_FONT_TEST_PATH not defined"
#endif
    const std::filesystem::path path = GLX_FONT_TEST_PATH;

    CHECK(glx::IsFontBinaryFile(path));
    const glx::FontBinaryData binary = glx::LoadFontBinary(path);
    CHECK(!binary.isMesh());
    CHECK(binary.header.kind == static_cast<u32>(glx::FontBinaryKind::Sdf));
    CHECK(binary.header.emSize > 0.f);
    CHECK(binary.glyphs.size() == 189);
    CHECK(binary.atlasPng.size() == 83385);
    CHECK(binary.findGlyph('A') != nullptr);
    std::printf("Font '%s': %zu Glyphen, %zu Kerning-Paare, %zu Atlas-Bytes\n",
                binary.family.c_str(), binary.glyphs.size(), binary.kerning.size(),
                binary.atlasPng.size());

    const glx::Font font = glx::Font::Load(path);
    CHECK(font.isValid());
    CHECK(font.getKind() == glx::FontKind::Sdf);
    CHECK(font.getAtlas().getWidth() > 0 && font.getAtlas().getHeight() > 0);
    CHECK(font.hasGlyph('A'));
    CHECK(font.kerning('A', 'A') == binary.kerningFor('A', 'A'));

    // Round-trip through the writer.
    const std::vector<u8> saved = glx::SaveFontBinary(binary);
    CHECK(saved.size() == std::filesystem::file_size(path));
    const glx::FontBinaryData reloaded = glx::LoadFontBinaryFromMemory(saved);
    CHECK(reloaded.header.kind == binary.header.kind);
    CHECK(reloaded.family == binary.family);
    CHECK(reloaded.glyphs.size() == binary.glyphs.size());
    CHECK(reloaded.atlasPng == binary.atlasPng);

    // Synthetic baked mesh font: 3 vertices, one triangle.
    glx::FontBinaryData mesh;
    mesh.header.kind = static_cast<u32>(glx::FontBinaryKind::Mesh);
    mesh.header.emSize = 32.f;
    mesh.header.ascent = 24.f;
    mesh.header.descent = 8.f;
    mesh.header.lineHeight = 38.f;
    mesh.family = "Test Mesh";
    mesh.glyphs.push_back(glx::FontBinaryGlyph{'A', {}, {0.f, 0.f}, 12.f});
    glx::FontBinaryMeshGlyph glyph;
    glyph.codepoint = 'A';
    glyph.advance = 12.f;
    glyph.depth = 0.1f;
    glyph.positions = {{0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}};
    glyph.normals = {{0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}};
    glyph.indices = {0, 1, 2};
    mesh.meshGlyphs.push_back(glyph);
    const std::vector<u8> meshBytes = glx::SaveFontBinary(mesh);
    const glx::MeshFont meshFont = glx::MeshFont::LoadFromMemory(meshBytes);
    CHECK(meshFont.isValid());
    CHECK(meshFont.getFamily() == "Test Mesh");
    const glx::FontBinaryMeshGlyph* loadedGlyph = meshFont.getGlyph('A');
    CHECK(loadedGlyph != nullptr);
    if (loadedGlyph)
    {
        CHECK(loadedGlyph->positions.size() == 3);
        CHECK(loadedGlyph->indices.size() == 3);
        CHECK(loadedGlyph->positions[2].y == 1.f);
        CHECK(loadedGlyph->indices[2] == 2);
    }

    // Multi-size bitmap font: several arbitrary sizes in one .sglfont.
    const std::vector<f32> expectedSizes{10.f, 13.f, 17.f, 25.f};
    glx::FontBinaryData multi;
    multi.family = binary.family;
    multi.faces.reserve(expectedSizes.size());
    for (const f32 size : expectedSizes)
    {
        glx::FontBinaryFace face;
        face.header = binary.header;
        face.header.emSize = size;
        face.header.faceCount = 1;
        face.glyphs = binary.glyphs;
        face.kerning = binary.kerning;
        face.atlasPng = binary.atlasPng;
        multi.faces.push_back(std::move(face));
    }
    multi.header = multi.faces.front().header;
    multi.header.faceCount = static_cast<u32>(multi.faces.size());
    multi.glyphs = multi.faces.front().glyphs;
    multi.kerning = multi.faces.front().kerning;
    multi.atlasPng = multi.faces.front().atlasPng;
    const std::vector<u8> multiBytes = glx::SaveFontBinary(multi);
    const glx::FontBinaryData multiLoaded = glx::LoadFontBinaryFromMemory(multiBytes);
    CHECK(multiLoaded.faces.size() == expectedSizes.size());
    CHECK(multiLoaded.availableSizes() == expectedSizes);
    const std::vector<f32> listedSizes = glx::Font::GetAvailableSizesFromMemory(multiBytes);
    CHECK(listedSizes == expectedSizes);
    const glx::Font font17 = glx::Font::LoadFromMemory(multiBytes, 17.f);
    CHECK(font17.isValid());
    CHECK(std::abs(font17.getMetrics().size - 17.f) < 0.001f);
    CHECK(font17.getAvailableSizes() == expectedSizes);
    const glx::Font nearest = glx::Font::LoadFromMemory(multiBytes, 12.f);
    CHECK(std::abs(nearest.getMetrics().size - 13.f) < 0.001f);

    // Built-in default font: DejaVu Sans bitmap faces at 10,13,17,20,30 px.
    const std::vector<f32> defaultSizes{10.f, 13.f, 17.f, 20.f, 30.f};
    CHECK(glx::Font::GetAvailableSizesFromMemory(glx::GetDefaultFontData()) ==
          defaultSizes);
    const glx::Font defaultFont = glx::Font::LoadDefault(17.f);
    CHECK(defaultFont.isValid());
    CHECK(defaultFont.getKind() == glx::FontKind::Bitmap);
    CHECK(std::abs(defaultFont.getMetrics().size - 17.f) < 0.001f);
    CHECK(defaultFont.getAvailableSizes() == defaultSizes);
    CHECK(defaultFont.hasGlyph('A'));
    CHECK(defaultFont.hasGlyph(0x20ACu));
    const glx::Font defaultSmall = glx::Font::LoadDefault(10.f);
    CHECK(std::abs(defaultSmall.getMetrics().size - 10.f) < 0.001f);
    const glx::Font defaultLarge = glx::Font::LoadDefault(30.f);
    CHECK(std::abs(defaultLarge.getMetrics().size - 30.f) < 0.001f);

    const auto bad = glx::TryLoadFontBinaryFromMemory(std::span<const u8>{});
    CHECK(!bad.has_value());

    // BMFont XML + PNG atlas.
    const std::filesystem::path bmFontPath = GLX_BMFONT_TEST_PATH;
    CHECK(glx::Font::IsBMFontFile(bmFontPath));
    const glx::Font bmFont = glx::Font::Load(bmFontPath);
    CHECK(bmFont.isValid());
    CHECK(bmFont.getKind() == glx::FontKind::Color);
    CHECK(bmFont.getFamily() == "ZunftUndKrone");
    CHECK(bmFont.getGlyphs().size() == 192);
    CHECK(bmFont.hasGlyph('A'));
    CHECK(bmFont.getAtlas().getWidth() == 864);
    CHECK(bmFont.getAtlas().getHeight() == 1152);
    std::printf("BMFont '%s': %zu Glyphen, %dx%d Atlas\n",
                bmFont.getFamily().c_str(), bmFont.getGlyphs().size(),
                bmFont.getAtlas().getWidth(), bmFont.getAtlas().getHeight());

    // Full 3D path: FreeType outline -> earcut caps -> extruded walls.
    const std::filesystem::path systemFont = glx::FindSystemFont();
    if (!systemFont.empty())
    {
        const glx::Font3d font3d = glx::Font3d::FromFile(systemFont);
        CHECK(font3d.isValid());
        CHECK(font3d.hasGlyph('A'));
        const glx::GlyphMesh3d glyph = font3d.glyphMesh3d('A', 0.2f, glx::MeshQuality::Normal);
        CHECK(!glyph.isEmpty());
        CHECK(glyph.normals.size() == glyph.positions.size());
        CHECK(font3d.measure("Hello", 16.f) > 0.f);
        std::printf("Font3d '%s': %u triangles for 'A'\n",
                    font3d.getFamilyName().c_str(), glyph.getTriangleCount());

        const std::filesystem::path bakedPath = "glx_meshfont_test.sglfont";
        font3d.saveBinary(bakedPath, 0.2f, glx::MeshQuality::Low,
                          std::vector<u32>{'A', 'B'});
        const glx::Font3d baked = glx::Font3d::FromFile(bakedPath);
        CHECK(baked.hasGlyph('A'));
        CHECK(!baked.glyphMesh3d('A', 0.2f).isEmpty());
        std::filesystem::remove(bakedPath);
    }
    else
    {
        std::printf("Hinweis: keine Systemschrift gefunden, Font3d-Test uebersprungen\n");
    }

    std::printf("Ergebnis: %d Fehler\n", failures);
    return failures ? 1 : 0;
}
