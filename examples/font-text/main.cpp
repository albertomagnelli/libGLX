// Text rendering with a .sglfont file loaded through libGLX.
//
// The font is decoded by glx::Font (SDF atlas, glyph table and kerning); the
// atlas becomes a glx::Texture2d and each glyph is a textured quad generated
// on the CPU. The fragment shader does the SDF thresholding, so the same text
// stays sharp when the font size changes. Window, context, glad, input and
// shader compilation all come from libGLX.

#include <GLX/Font.hpp>
#include <GLX/Glx.hpp>
#include <GLX/Shader.hpp>
#include <GLX/Texture.hpp>
#include <GLX/backend/glx.h>
#include <glad/gl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct Options {
    i32 width = 900;
    i32 height = 380;
    f32 fontSize = 48.f;
    bool hidden = false;
    std::string shotPath;
    std::string bmFontPath;
    std::string text;
};

Options parseArgs(int argc, char** argv) {
    Options options;
    options.text =
        "libGLX  -  SGL font rendering\n"
        "The quick brown fox jumps over the lazy dog\n"
        "0123456789  Abcdef  SDF atlas\n"
        "Up / Down or wheel: size    ESC: quit";

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto next = [&](const char* what) -> std::string {
            if (i + 1 >= argc) throw std::runtime_error(std::string("missing value after ") + what);
            return argv[++i];
        };
        if (arg == "--shot") options.shotPath = next("--shot");
        else if (arg == "--size") {
            const std::string value = next("--size");
            const auto x = value.find('x');
            if (x == std::string::npos) throw std::runtime_error("--size expects WxH");
            options.width = std::stoi(value.substr(0, x));
            options.height = std::stoi(value.substr(x + 1));
        } else if (arg == "--font-size") options.fontSize = std::stof(next("--font-size"));
        else if (arg == "--text") options.text = next("--text");
        else if (arg == "--bmfont") options.bmFontPath = next("--bmfont");
        else if (arg == "--hidden") options.hidden = true;
        else if (arg == "--help" || arg == "-h") {
            std::printf(
                "usage: font-text [options]\n"
                "  --size WxH        window size (default 900x380)\n"
                "  --font-size N     initial em size in pixels (default 48)\n"
                "  --text STRING     text to render ('\\n' for a new line)\n"
                "  --bmfont FILE     BMFont .fnt (+ PNG atlas) instead of the built-in font\n"
                "  --shot FILE       render one frame, write a PPM and exit\n"
                "  --hidden          start with a hidden window\n");
            std::exit(0);
        } else {
            throw std::runtime_error("unknown argument: " + arg);
        }
    }
    // Accept a literal \n in --text for scripting convenience.
    for (std::size_t i = 0; i + 1 < options.text.size(); ++i) {
        if (options.text[i] == '\\' && options.text[i + 1] == 'n') {
            options.text[i] = '\n';
            options.text.erase(i + 1, 1);
        }
    }
    return options;
}

std::vector<u32> decodeUtf8(const std::string_view text) {
    std::vector<u32> codepoints;
    std::size_t i = 0;
    while (i < text.size()) {
        const u8 lead = static_cast<u8>(text[i]);
        u32 codepoint = 0xFFFDu;
        std::size_t length = 1;
        if (lead < 0x80u) {
            codepoint = lead;
        } else if ((lead & 0xE0u) == 0xC0u && i + 1 < text.size()) {
            codepoint = (static_cast<u32>(lead & 0x1Fu) << 6) |
                        (static_cast<u8>(text[i + 1]) & 0x3Fu);
            length = 2;
        } else if ((lead & 0xF0u) == 0xE0u && i + 2 < text.size()) {
            codepoint = (static_cast<u32>(lead & 0x0Fu) << 12) |
                        (static_cast<u32>(static_cast<u8>(text[i + 1]) & 0x3Fu) << 6) |
                        (static_cast<u8>(text[i + 2]) & 0x3Fu);
            length = 3;
        } else if ((lead & 0xF8u) == 0xF0u && i + 3 < text.size()) {
            codepoint = (static_cast<u32>(lead & 0x07u) << 18) |
                        (static_cast<u32>(static_cast<u8>(text[i + 1]) & 0x3Fu) << 12) |
                        (static_cast<u32>(static_cast<u8>(text[i + 2]) & 0x3Fu) << 6) |
                        (static_cast<u8>(text[i + 3]) & 0x3Fu);
            length = 4;
        }
        codepoints.push_back(codepoint);
        i += length;
    }
    return codepoints;
}

struct Vertex {
    f32 x;
    f32 y;
    f32 u;
    f32 v;
    f32 invert;
    f32 rectU0;
    f32 rectV0;
    f32 rectU1;
    f32 rectV1;
};

// A few glyphs in the original CloisterBlack atlas were baked with the SDF
// sign inverted (bright border, dark ink). Detect them from the border pixels
// and let the shader flip the distance instead of showing a white box.
bool isInvertedGlyph(const glx::Font& font, const glx::FontBinaryGlyph& glyph) {
    const auto& rect = glyph.atlas;
    const i32 x0 = static_cast<i32>(rect.x) + 1;
    const i32 x1 = static_cast<i32>(rect.x + rect.width) - 2;
    const i32 y0 = static_cast<i32>(rect.y) + 1;
    const i32 y1 = static_cast<i32>(rect.y + rect.height) - 2;
    if (x1 <= x0 || y1 <= y0) return false;
    u32 bright = 0;
    u32 total = 0;
    const auto sample = [&](const i32 x, const i32 y) {
        bright += font.getAtlas().getPixel(x, y)[0] > 200u ? 1u : 0u;
        ++total;
    };
    for (i32 x = x0; x <= x1; ++x) {
        sample(x, y0);
        sample(x, y1);
    }
    for (i32 y = y0; y <= y1; ++y) {
        sample(x0, y);
        sample(x1, y);
    }
    return total > 0 && bright * 2u > total;
}

std::vector<Vertex> buildText(const glx::Font& font, const std::string_view text,
                              const f32 pixelSize, const f32 startX, const f32 startY) {
    const f32 scale = pixelSize / font.getMetrics().size;
    const f32 atlasWidth = static_cast<f32>(font.getAtlas().getWidth());
    const f32 atlasHeight = static_cast<f32>(font.getAtlas().getHeight());

    std::vector<Vertex> vertices;
    f32 penX = startX;
    f32 penY = startY;
    u32 previous = 0;

    for (const u32 codepoint : decodeUtf8(text)) {
        if (codepoint == '\n') {
            penX = startX;
            penY += font.getMetrics().lineHeight * scale;
            previous = 0;
            continue;
        }
        const glx::FontBinaryGlyph* const glyph =
            font.hasGlyph(codepoint) ? font.getGlyph(codepoint)
                                     : font.getGlyph(font.getFallback().value_or(0xFFFDu));
        if (!glyph) {
            previous = codepoint;
            continue;
        }

        penX += font.kerning(previous, codepoint) * scale;
        const f32 x = penX + glyph->bearing.x * scale;
        const f32 y = penY - glyph->bearing.y * scale;
        const f32 width = glyph->atlas.width * scale;
        const f32 height = glyph->atlas.height * scale;

        const f32 invert = isInvertedGlyph(font, *glyph) ? 1.f : 0.f;
        if (width > 0.f && height > 0.f) {
            const f32 u0 = glyph->atlas.x / atlasWidth;
            const f32 v0 = glyph->atlas.y / atlasHeight;
            const f32 u1 = (glyph->atlas.x + glyph->atlas.width) / atlasWidth;
            const f32 v1 = (glyph->atlas.y + glyph->atlas.height) / atlasHeight;
            vertices.push_back({x, y, u0, v0, invert, u0, v0, u1, v1});
            vertices.push_back({x, y + height, u0, v1, invert, u0, v0, u1, v1});
            vertices.push_back({x + width, y, u1, v0, invert, u0, v0, u1, v1});
            vertices.push_back({x + width, y, u1, v0, invert, u0, v0, u1, v1});
            vertices.push_back({x, y + height, u0, v1, invert, u0, v0, u1, v1});
            vertices.push_back({x + width, y + height, u1, v1, invert, u0, v0, u1, v1});
        }
        penX += glyph->advance * scale;
        previous = codepoint;
    }
    return vertices;
}

void writePpm(const std::filesystem::path& path, const i32 width, const i32 height,
              const std::vector<u8>& rgb) {
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("cannot write screenshot: " + path.string());
    out << "P6\n" << width << ' ' << height << "\n255\n";
    for (i32 y = height - 1; y >= 0; --y) {
        out.write(reinterpret_cast<const char*>(rgb.data() + static_cast<std::size_t>(y) * width * 3u),
                  static_cast<std::streamsize>(width) * 3);
    }
}

const char* vertexSource = R"(#version 450 core
layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aUv;
layout(location = 2) in float aInvert;
layout(location = 3) in vec4 aUvRect;
uniform vec2 uResolution;
out vec2 vUv;
out float vInvert;
flat out vec4 vUvRect;
void main() {
    vec2 ndc = aPosition / uResolution * 2.0 - 1.0;
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
    vUv = aUv;
    vInvert = aInvert;
    vUvRect = aUvRect;
}
)";

const char* fragmentSource = R"(#version 450 core
in vec2 vUv;
in float vInvert;
flat in vec4 vUvRect;
uniform sampler2D uAtlas;
uniform vec4 uColor;
uniform float uIsSdf;
uniform float uIsColor;
out vec4 fragColor;
void main() {
    // Clamp to the texel centers inside this glyph's atlas rectangle so
    // bilinear filtering never bleeds neighboring glyphs into quad edges.
    vec2 halfTexel = 0.5 / vec2(textureSize(uAtlas, 0));
    vec2 uv = clamp(vUv, vUvRect.xy + halfTexel, vUvRect.zw - halfTexel);
    vec4 texel = texture(uAtlas, uv);
    float d = texel.r;
    d = mix(d, 1.0 - d, vInvert * uIsSdf);
    float width = max(fwidth(d) * 0.75, 0.002);
    float sdfAlpha = smoothstep(0.5 - width, 0.5 + width, d);
    float alpha = mix(texel.r, sdfAlpha, uIsSdf);
    vec3 rgb = uIsColor > 0.5 ? texel.rgb : uColor.rgb;
    if (uIsColor > 0.5) alpha = texel.a;
    fragColor = vec4(rgb, uColor.a * alpha);
}
)";

}  // namespace

int main(int argc, char** argv) {
    Options options;
    try {
        options = parseArgs(argc, argv);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "error: %s\n", error.what());
        return 2;
    }

#ifndef GLX_FONT_SGLFONT_PATH
#error "GLX_FONT_SGLFONT_PATH is not defined"
#endif

    try {
        const glx::Font font = options.bmFontPath.empty()
                                   ? glx::Font::Load(GLX_FONT_SGLFONT_PATH)
                                   : glx::Font::Load(options.bmFontPath);
        std::printf("font '%s': %zu glyphs, %.1f em, %dx%d atlas\n",
                    font.getFamily().c_str(), font.getGlyphs().size(), font.getMetrics().size,
                    font.getAtlas().getWidth(), font.getAtlas().getHeight());

        glx::GlxInitHints hints;
        hints.width = options.width;
        hints.height = options.height;
        hints.title = "libGLX - SGL Font Text";
        hints.visible = !options.hidden && options.shotPath.empty();
        hints.samples = 0;
        hints.redBits = 8;
        hints.greenBits = 8;
        hints.blueBits = 8;
        hints.alphaBits = 8;
        const auto init = glx::InitGLX(hints);
        if (!init) {
            std::fprintf(stderr, "InitGLX failed: %s\n", init.error().c_str());
            return 1;
        }

        const GLXwindow* const window = glx::GetGlxWindow();
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_DEPTH_TEST);

        const glx::Texture2d atlas = font.createTexture();
        const glx::Shader shader = glx::Shader::FromSources({
            {glx::ShaderStage::Vertex, vertexSource, ".", "font.vert"},
            {glx::ShaderStage::Fragment, fragmentSource, ".", "font.frag"}});
        shader.use();
        shader.setUniform("uAtlas", 0);
        shader.setUniform("uIsSdf", font.isDistanceField() ? 1.f : 0.f);
        shader.setUniform("uIsColor", font.isColor() ? 1.f : 0.f);
        shader.setUniform("uColor", vec4{0.96f, 0.97f, 1.f, 1.f});
        atlas.use(0);

        GLuint vao = 0;
        GLuint vbo = 0;
        glCreateVertexArrays(1, &vao);
        glCreateBuffers(1, &vbo);
        glVertexArrayVertexBuffer(vao, 0, vbo, 0, static_cast<GLint>(sizeof(Vertex)));
        glEnableVertexArrayAttrib(vao, 0);
        glVertexArrayAttribFormat(vao, 0, 2, GL_FLOAT, GL_FALSE, 0);
        glVertexArrayAttribBinding(vao, 0, 0);
        glEnableVertexArrayAttrib(vao, 1);
        glVertexArrayAttribFormat(vao, 1, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(f32));
        glVertexArrayAttribBinding(vao, 1, 0);
        glEnableVertexArrayAttrib(vao, 2);
        glVertexArrayAttribFormat(vao, 2, 1, GL_FLOAT, GL_FALSE, 4 * sizeof(f32));
        glVertexArrayAttribBinding(vao, 2, 0);
        glEnableVertexArrayAttrib(vao, 3);
        glVertexArrayAttribFormat(vao, 3, 4, GL_FLOAT, GL_FALSE, 5 * sizeof(f32));
        glVertexArrayAttribBinding(vao, 3, 0);
        glBindVertexArray(vao);

        f32 fontSize = options.fontSize;
        bool dirty = true;
        i32 vertexCount = 0;
        const bool shotMode = !options.shotPath.empty();

        while (!glx::WindowShouldClose()) {
            glx::BeginFrame();
            const ivec2 scroll = glx::GetMouseScroll();
            if (glx::IsKeyPressed(GLX_KEY_UP) || scroll.y > 0) {
                fontSize += 4.f;
                dirty = true;
            }
            if (glx::IsKeyPressed(GLX_KEY_DOWN) || scroll.y < 0) {
                fontSize = std::max(12.f, fontSize - 4.f);
                dirty = true;
            }

            const i32 width = glx::GetRenderWidth();
            const i32 height = glx::GetRenderHeight();
            if (width <= 0 || height <= 0) continue;

            if (dirty) {
                const std::vector<Vertex> vertices = buildText(font, options.text, fontSize,
                                                                24.f, 36.f);
                glNamedBufferData(vbo, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)),
                                  vertices.data(), GL_DYNAMIC_DRAW);
                vertexCount = static_cast<i32>(vertices.size());
                dirty = false;
            }

            glViewport(0, 0, width, height);
            glClearColor(0.055f, 0.065f, 0.09f, 1.f);
            glClear(GL_COLOR_BUFFER_BIT);
            shader.use();
            shader.setUniform("uResolution", vec2{static_cast<f32>(width),
                                                      static_cast<f32>(height)});
            atlas.use(0);
            glBindVertexArray(vao);
            glDrawArrays(GL_TRIANGLES, 0, vertexCount);

            glx::DrawFPS(glx::GlxTextAlignH::Right, glx::GlxTextAlignV::Top,
                         glx::Color{90, 220, 255, 255}, 20.f);
            if (shotMode) {
                std::vector<u8> pixels(static_cast<std::size_t>(width) * height * 3u);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glReadBuffer(GL_BACK);
                glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
                writePpm(options.shotPath, width, height, pixels);
                std::printf("[shot] %s %dx%d font=%s em=%.1f vertices=%d\n",
                            options.shotPath.c_str(), width, height,
                            font.getFamily().c_str(), fontSize, vertexCount);
                break;
            }

            glxSwapBuffers(const_cast<GLXwindow*>(window));
        }

        glDeleteBuffers(1, &vbo);
        glDeleteVertexArrays(1, &vao);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "error: %s\n", error.what());
        return 1;
    }
    return 0;
}
