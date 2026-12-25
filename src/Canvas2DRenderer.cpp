//
// Canvas2DRenderer.cpp – OpenGL-Renderer für Canvas2D.
//
#include "GLX/Canvas2DRenderer.hpp"
#include "GLX/DefaultSdfFont.hpp"
#include "GLX/Framebuffer.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

namespace glx {
namespace {

constexpr auto kCommonGlsl = R"(
struct Instance {
    mat2 axes;
    vec2 origin;
    vec2 center;
    vec2 halfSize;
    uint fill;
    uint stroke;
    vec4 uvRect;
    float radius;
    float strokeWidth;
    uint kindFlags;
    uint texture;
};
layout(std430, binding = 0) readonly buffer Instances { Instance instances[]; };
)";

constexpr auto kVertexGlsl = R"(
layout(location = 0) in vec2 aPosition;
uniform vec2 uResolution;
out vec2 vLocal;   // Abstand zur Formmitte in lokalen Einheiten
out vec2 vUv;      // 0..1 über die Form, ohne Kantenzugabe
flat out int vIndex;

void main() {
    const int index = gl_BaseInstance + gl_InstanceID;
    vIndex = index;
    const Instance s = instances[index];
    const uint kind = s.kindFlags & 0xFFu;

    vec2 local = aPosition;  // Meshes liegen schon in lokalen Koordinaten
    vLocal = vec2(0.0);
    vUv = vec2(0.0);
    if (kind != 2u) {
        // Formen bekommen Platz für Kontur und Antialiasing, Glyphen nicht.
        const vec2 scale = max(vec2(length(s.axes[0]), length(s.axes[1])), vec2(1e-6));
        const vec2 pad = kind == 3u ? vec2(0.0) : s.strokeWidth * 0.5 + 2.0 / scale;
        vLocal = aPosition * (s.halfSize + pad);
        vUv = vLocal / max(s.halfSize * 2.0, vec2(1e-6)) + 0.5;
        local = s.center + vLocal;
    }
    const vec2 screen = s.axes * local + s.origin + 0.5;
    gl_Position = vec4(screen.x / uResolution.x * 2.0 - 1.0,
                       1.0 - screen.y / uResolution.y * 2.0, 0.0, 1.0);
}
)";

constexpr auto kFragmentGlsl = R"(
in vec2 vLocal;
in vec2 vUv;
flat in int vIndex;
layout(location = 0) out vec4 fragColor;

#ifdef GLX_BINDLESS
layout(std430, binding = 1) readonly buffer Handles { uvec2 handles[]; };
#define ATLAS(index) sampler2D(handles[index])
#else
layout(binding = 0) uniform sampler2D uTexture;
#define ATLAS(index) uTexture
#endif

float sdRoundBox(vec2 p, vec2 halfSize, float radius) {
    const vec2 q = abs(p) - halfSize + radius;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - radius;
}

// Näherung, ausreichend für 1px-Antialiasing.
float sdEllipse(vec2 p, vec2 r) {
    const float a = length(p / r);
    const float b = length(p / (r * r));
    return b > 1e-8 ? a * (a - 1.0) / b : -min(r.x, r.y);
}

void main() {
    const Instance s = instances[vIndex];
    const uint kind = s.kindFlags & 0xFFu;
    const vec4 fill = unpackUnorm4x8(s.fill);

    if (kind == 2u) {
        fragColor = vec4(fill.rgb * fill.a, fill.a);
        return;
    }

    if (kind == 3u) {
        const vec2 halfTexel = 0.5 / vec2(textureSize(ATLAS(s.texture), 0));
        const vec2 uv = clamp(mix(s.uvRect.xy, s.uvRect.zw, vUv),
                              s.uvRect.xy + halfTexel, s.uvRect.zw - halfTexel);
        const vec4 texel = texture(ATLAS(s.texture), uv);
        vec3 rgb = fill.rgb;
        float coverage = texel.r;  // Gray-Atlas
        if ((s.kindFlags & 0x100u) != 0u) {  // SDF
            const float d = (s.kindFlags & 0x200u) != 0u ? 1.0 - texel.r : texel.r;
            const float w = max(fwidth(d) * 0.75, 0.002);
            coverage = smoothstep(0.5 - w, 0.5 + w, d);
        } else if ((s.kindFlags & 0x400u) != 0u) {  // Farbschrift
            rgb = texel.rgb;
            coverage = texel.a;
        }
        const float alpha = coverage * fill.a;
        fragColor = vec4(rgb * alpha, alpha);
        return;
    }

    const float d = kind == 0u ? sdRoundBox(vLocal, s.halfSize, s.radius)
                               : sdEllipse(vLocal, s.halfSize);
    // Pixelgröße in lokalen Einheiten aus der Transformation: fwidth(d) ist in
    // der Mitte kleiner Formen unstetig und dämpft 1px-Formen.
    const float aa = 1.0 / sqrt(max(abs(determinant(s.axes)), 1e-12));
    vec4 color = fill;
    color.a *= clamp(0.5 - d / aa, 0.0, 1.0);
    if ((s.kindFlags & 0x800u) != 0u) color *= texture(ATLAS(s.texture), vUv);

    const vec4 stroke = unpackUnorm4x8(s.stroke);
    const float strokeAlpha =
        s.strokeWidth > 0.0
            ? clamp(0.5 - (abs(d) - s.strokeWidth * 0.5) / aa, 0.0, 1.0) * stroke.a
            : 0.0;

    // Premultiplied, Kontur über Füllung.
    const float under = color.a * (1.0 - strokeAlpha);
    fragColor = vec4(stroke.rgb * strokeAlpha + color.rgb * under, strokeAlpha + under);
}
)";

[[nodiscard]] Shader compileShader(bool bindless) {
    std::string header = "#version 460 core\n";
    if (bindless) {
        header += "#extension GL_ARB_bindless_texture : require\n#define GLX_BINDLESS 1\n";
    }
    return Shader::FromSources({
        {.stage = ShaderStage::Vertex, .source = header + kCommonGlsl + kVertexGlsl, .baseDir = ".", .debugName = "canvas2d.vert"},
        {.stage = ShaderStage::Fragment, .source = header + kCommonGlsl + kFragmentGlsl, .baseDir = ".", .debugName = "canvas2d.frag"},
    });
}

// Manche SDF-Atlanten enthalten Glyphen mit umgekehrtem Vorzeichen: dann ist
// der Rand des Glyphenfelds überwiegend hell.
[[nodiscard]] bool isInvertedGlyph(const Image& atlas, const FontBinaryGlyph& glyph) {
    const i32 x0 = static_cast<i32>(glyph.atlas.x) + 1;
    const i32 x1 = static_cast<i32>(glyph.atlas.x + glyph.atlas.width) - 2;
    const i32 y0 = static_cast<i32>(glyph.atlas.y) + 1;
    const i32 y1 = static_cast<i32>(glyph.atlas.y + glyph.atlas.height) - 2;
    if (x1 <= x0 || y1 <= y0) return false;
    u32 bright = 0;
    u32 total = 0;
    const auto sample = [&](i32 x, i32 y) {
        if (x < 0 || y < 0 || x >= atlas.getWidth() || y >= atlas.getHeight()) return;
        bright += atlas.getPixel(x, y)[0] > 200u ? 1u : 0u;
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

}  // namespace

void CanvasBatch::Buffer::assign(const void* data, usize bytes) {
    if (bytes == 0) return;
    if (bytes > m_capacity) {
        m_capacity = std::max({bytes, m_capacity * 2, usize{1024}});
        glDeleteBuffers(1, &m_id);
        glCreateBuffers(1, &m_id);
        glNamedBufferStorage(m_id, static_cast<GLsizeiptr>(m_capacity), nullptr,
                             GL_DYNAMIC_STORAGE_BIT);
    }
    glNamedBufferSubData(m_id, 0, static_cast<GLsizeiptr>(bytes), data);
}

Canvas2DRenderer::Canvas2DRenderer() {
    // GLX_CANVAS2D_NO_BINDLESS erzwingt den Ersatzpfad (für Tests).
    m_bindless = std::getenv("GLX_CANVAS2D_NO_BINDLESS") == nullptr &&
                 Texture2d::IsResidencySupported();
    try {
        m_shader = compileShader(m_bindless);
    } catch (const ShaderError&) {
        if (!m_bindless) throw;
        m_bindless = false;
        m_shader = compileShader(false);
    }
    glEnableVertexArrayAttrib(m_vao.id, 0);
    glVertexArrayAttribFormat(m_vao.id, 0, 2, GL_FLOAT, GL_FALSE, 0);
    glVertexArrayAttribBinding(m_vao.id, 0, 0);

    m_bitmapFont = addFont(Font::LoadDefault(17.f));
    m_sdfFont = addFont(Font::LoadFromMemory(GetDefaultSdfFontData()));
}

FontId Canvas2DRenderer::addFont(Font font) {
    auto entry = std::make_unique<FontEntry>();
    entry->texture = font.createTexture();
    if (font.isDistanceField()) {
        for (const FontBinaryGlyph& glyph : font.getGlyphs()) {
            entry->inverted.push_back(isInvertedGlyph(font.getAtlas(), glyph));
        }
    }
    entry->font = std::move(font);
    m_fonts.push_back(std::move(entry));
    return {static_cast<u32>(m_fonts.size() - 1)};
}

void Canvas2DRenderer::buildCommands(const CanvasRecording& recording, bool bindless,
                                     CanvasBatch& batch) {
    batch.m_commands.clear();
    batch.m_runs.clear();
    for (u32 i = 0; i < recording.instances.size(); ++i) {
        const CanvasMeshRange mesh = recording.meshes[i];
        const u32 ref = recording.instances[i].texture;
        const GLuint texture = !bindless && ref != 0 ? recording.textures[ref]->getId() : 0;

        // Formen ohne Textur passen in jeden Lauf.
        const bool newRun =
            batch.m_runs.empty() || (texture != 0 && batch.m_runs.back().texture != 0 &&
                                     batch.m_runs.back().texture != texture);
        if (newRun) batch.m_runs.push_back({batch.getCommandCount(), 0, 0});
        if (texture != 0) batch.m_runs.back().texture = texture;

        if (newRun || batch.m_commands.back().firstIndex != mesh.firstIndex) {
            batch.m_commands.push_back({mesh.indexCount, 0, mesh.firstIndex, 0, i});
            ++batch.m_runs.back().commandCount;
        }
        ++batch.m_commands.back().instanceCount;
    }
}

void Canvas2DRenderer::upload(const CanvasRecording& recording, CanvasBatch& batch) const {
    batch.m_instanceCount = static_cast<u32>(recording.instances.size());
    batch.m_vertexBuffer.assign(recording.vertices.data(),
                                recording.vertices.size() * sizeof(vec2));
    batch.m_indexBuffer.assign(recording.indices.data(), recording.indices.size() * sizeof(u32));
    batch.m_instanceBuffer.assign(recording.instances.data(),
                                  recording.instances.size() * sizeof(CanvasInstance));

    if (m_bindless) {
        std::vector<u64> handles(recording.textures.size(), 0);
        for (usize i = 1; i < recording.textures.size(); ++i) {
            Texture2d& texture = *recording.textures[i];
            if (!texture.makeResident()) {
                throw TextureError("Canvas2D: Textur lässt sich nicht resident machen");
            }
            handles[i] = texture.getTextureHandle();
        }
        batch.m_handleBuffer.assign(handles.data(), handles.size() * sizeof(u64));
    }

    buildCommands(recording, m_bindless, batch);
    batch.m_commandBuffer.assign(batch.m_commands.data(),
                                 batch.m_commands.size() * sizeof(CanvasDrawCommand));
}

void Canvas2DRenderer::draw(const CanvasBatch& batch, vec2 viewportSize) {
    m_drawCallCount = 0;
    if (batch.m_commands.empty()) return;

    const GLboolean blend = glIsEnabled(GL_BLEND);
    const GLboolean depth = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    GLint srcRgb{}, dstRgb{}, srcAlpha{}, dstAlpha{}, program{}, vao{}, indirect{};
    GLint ssbo0{}, ssbo1{}, texture0{};
    glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    glGetIntegerv(GL_DRAW_INDIRECT_BUFFER_BINDING, &indirect);
    glGetIntegeri_v(GL_SHADER_STORAGE_BUFFER_BINDING, 0, &ssbo0);
    glGetIntegeri_v(GL_SHADER_STORAGE_BUFFER_BINDING, 1, &ssbo1);
    glGetIntegeri_v(GL_TEXTURE_BINDING_2D, 0, &texture0);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glVertexArrayVertexBuffer(m_vao.id, 0, batch.m_vertexBuffer.id(), 0, sizeof(vec2));
    glVertexArrayElementBuffer(m_vao.id, batch.m_indexBuffer.id());
    glBindVertexArray(m_vao.id);
    m_shader.use();
    m_shader.setUniform("uResolution", viewportSize);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, batch.m_instanceBuffer.id());
    if (m_bindless) glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, batch.m_handleBuffer.id());
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, batch.m_commandBuffer.id());

    for (const CanvasBatch::DrawRun& run : batch.m_runs) {
        if (run.texture != 0) glBindTextureUnit(0, run.texture);
        glMultiDrawElementsIndirect(
            GL_TRIANGLES, GL_UNSIGNED_INT,
            reinterpret_cast<const void*>(static_cast<usize>(run.firstCommand) *
                                          sizeof(CanvasDrawCommand)),
            static_cast<GLsizei>(run.commandCount), 0);
        ++m_drawCallCount;
    }

    glBindTextureUnit(0, static_cast<GLuint>(texture0));
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, static_cast<GLuint>(indirect));
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, static_cast<GLuint>(ssbo0));
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, static_cast<GLuint>(ssbo1));
    glBindVertexArray(static_cast<GLuint>(vao));
    glUseProgram(static_cast<GLuint>(program));
    glBlendFuncSeparate(static_cast<GLenum>(srcRgb), static_cast<GLenum>(dstRgb),
                        static_cast<GLenum>(srcAlpha), static_cast<GLenum>(dstAlpha));
    if (!blend) glDisable(GL_BLEND);
    if (depth) glEnable(GL_DEPTH_TEST);
    if (cull) glEnable(GL_CULL_FACE);
}

void Canvas2DRenderer::drawInto(const CanvasBatch& batch, const Framebuffer& target) {
    GLint previousFramebuffer = 0;
    GLint previousViewport[4] = {};
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousFramebuffer);
    glGetIntegerv(GL_VIEWPORT, previousViewport);

    target.bind();
    target.setViewport();
    draw(batch, vec2{static_cast<f32>(target.getWidth()), static_cast<f32>(target.getHeight())});

    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previousFramebuffer));
    glViewport(previousViewport[0], previousViewport[1], previousViewport[2],
               previousViewport[3]);
}

}  // namespace glx
