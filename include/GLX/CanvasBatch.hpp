//
// Datentypen zwischen Canvas2D und Canvas2DRenderer:
//   CanvasRecording – Aufzeichnung auf der CPU
//   CanvasBatch     – dieselben Daten auf der GPU, von beliebig vielen
//                     Canvas2D je einer, gezeichnet von einem Renderer
//
#pragma once

#include "Types.hpp"

#include <glad/gl.h>

#include <vector>

namespace glx {

class Texture2d;

enum class CanvasKind : u32 { Box = 0, Ellipse = 1, Mesh = 2, Glyph = 3 };

inline constexpr u32 kCanvasSdfText = 1u << 8;
inline constexpr u32 kCanvasInvertSdf = 1u << 9;
inline constexpr u32 kCanvasColorText = 1u << 10;
inline constexpr u32 kCanvasImage = 1u << 11;

// std430-Instanzdaten, 1:1 zum SSBO im Shader.
struct CanvasInstance {
    mat2 axes{1.f};    // lokal -> Bildschirm
    vec2 origin{0.f};
    vec2 center{0.f};  // Quadmitte in lokalen Koordinaten
    vec2 halfSize{0.f};
    u32 fill{0};       // RGBA8
    u32 stroke{0};     // RGBA8
    vec4 uvRect{0.f, 0.f, 1.f, 1.f};
    f32 radius{0.f};
    f32 strokeWidth{0.f};
    u32 kindFlags{0};  // CanvasKind | kCanvas*
    u32 texture{0};    // Index in CanvasRecording::textures, 0 = keine
};
static_assert(sizeof(CanvasInstance) == 80, "Layout muss zum GLSL-Struct passen");

struct CanvasMeshRange {
    u32 indexCount{0};
    u32 firstIndex{0};
};

// Alles, was ein flush() auf die GPU bringt.
struct CanvasRecording {
    std::vector<vec2> vertices;
    std::vector<u32> indices;
    std::vector<CanvasInstance> instances;
    std::vector<CanvasMeshRange> meshes;  // parallel zu instances
    std::vector<Texture2d*> textures;     // Index 0 = nullptr
};

// Layout laut GL-Spezifikation für glMultiDrawElementsIndirect.
struct CanvasDrawCommand {
    u32 count{0};
    u32 instanceCount{0};
    u32 firstIndex{0};
    i32 baseVertex{0};
    u32 baseInstance{0};
};
static_assert(sizeof(CanvasDrawCommand) == 20);

class CanvasBatch {
public:
    CanvasBatch() = default;
    CanvasBatch(const CanvasBatch&) = delete;
    CanvasBatch& operator=(const CanvasBatch&) = delete;

    [[nodiscard]] u32 getInstanceCount() const noexcept { return m_instanceCount; }
    [[nodiscard]] u32 getCommandCount() const noexcept {
        return static_cast<u32>(m_commands.size());
    }

private:
    friend class Canvas2DRenderer;

    // Wachsender Buffer; gibt sich selbst frei.
    class Buffer {
    public:
        Buffer() = default;
        ~Buffer() { glDeleteBuffers(1, &m_id); }
        Buffer(const Buffer&) = delete;
        Buffer& operator=(const Buffer&) = delete;
        void assign(const void* data, usize bytes);
        [[nodiscard]] GLuint id() const noexcept { return m_id; }

    private:
        GLuint m_id{0};
        usize m_capacity{0};
    };

    struct DrawRun {
        u32 firstCommand{0};
        u32 commandCount{0};
        GLuint texture{0};  // nur ohne Bindless
    };

    Buffer m_vertexBuffer;
    Buffer m_indexBuffer;
    Buffer m_instanceBuffer;
    Buffer m_handleBuffer;
    Buffer m_commandBuffer;
    std::vector<CanvasDrawCommand> m_commands;
    std::vector<DrawRun> m_runs;
    u32 m_instanceCount{0};
};

}  // namespace glx
