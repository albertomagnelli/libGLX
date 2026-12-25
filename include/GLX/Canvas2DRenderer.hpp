//
// Canvas2DRenderer – OpenGL-Teil des 2D-Zeichnens.
//
// Besitzt Shader, VAO und alle Schriften samt Atlastexturen; die Geometrie
// liegt in den CanvasBatch-Objekten. Ein Renderer bedient beliebig viele
// Canvas2D und zeichnet deren Batches mit glMultiDrawElementsIndirect.
//
// Mit GL_ARB_bindless_texture ist das ein einziger Draw: Die Instanz hält nur
// einen Index in die Handle-Tabelle. Ohne die Erweiterung beginnt bei jedem
// Texturwechsel ein neuer Lauf; die Zeichenreihenfolge bleibt erhalten.
// drawInto(batch, framebuffer) rendert in ein Framebuffer-Ziel (MSAA 0..16,
// auflösen mit ResolveFramebuffer).
//
#pragma once

#include "Canvas2D.hpp"
#include "Font.hpp"
#include "Shader.hpp"
#include "Texture.hpp"
#include "Types.hpp"

#include <glad/gl.h>

#include <memory>
#include <vector>

namespace glx {

class Framebuffer;

class Canvas2DRenderer {
public:
    struct FontEntry {
        Font font;
        Texture2d texture;
        std::vector<bool> inverted;  // je Glyphe: SDF mit umgekehrtem Vorzeichen
    };

    Canvas2DRenderer();
    // Canvas2D hält eine Referenz, deshalb weder kopier- noch verschiebbar.
    Canvas2DRenderer(const Canvas2DRenderer&) = delete;
    Canvas2DRenderer& operator=(const Canvas2DRenderer&) = delete;

    // Registriert eine Schrift und lädt ihren Atlas.
    [[nodiscard]] FontId addFont(Font font);
    [[nodiscard]] FontId defaultBitmapFont() const noexcept { return m_bitmapFont; }
    [[nodiscard]] FontId defaultSdfFont() const noexcept { return m_sdfFont; }
    // Wirft std::out_of_range bei fremder FontId.
    [[nodiscard]] FontEntry& fontEntry(const FontId id) const { return *m_fonts.at(id.index); }

    // Von Canvas2D::flush() gerufen.
    void upload(const CanvasRecording& recording, CanvasBatch& batch) const;
    // Zeichnet einen Batch; die Reihenfolge der Aufrufe ist die der Ebenen.
    void draw(const CanvasBatch& batch, vec2 viewportSize);
    // Zeichnet einen Batch in ein Renderziel. Bindet das Ziel, setzt dessen
    // Viewport und stellt danach die vorherige Framebuffer-Bindung und den
    // Viewport wieder her. Das Ziel wird nicht geleert (target.clear() vorher)
    // und ein MSAA-Ziel bleibt multisample: auflösen mit ResolveFramebuffer().
    // Eigener Name, weil draw(batch, {w, h}) sonst mit Framebuffer(i32, i32)
    // mehrdeutig wäre.
    void drawInto(const CanvasBatch& batch, const Framebuffer& target);

    [[nodiscard]] bool usesBindlessTextures() const noexcept { return m_bindless; }
    // Draw-Calls des letzten draw().
    [[nodiscard]] u32 getDrawCallCount() const noexcept { return m_drawCallCount; }

private:
    struct VertexArray {
        VertexArray() { glCreateVertexArrays(1, &id); }
        ~VertexArray() { glDeleteVertexArrays(1, &id); }
        VertexArray(const VertexArray&) = delete;
        VertexArray& operator=(const VertexArray&) = delete;
        GLuint id{0};
    };

    static void buildCommands(const CanvasRecording& recording, bool bindless, CanvasBatch& batch);

    bool m_bindless{false};
    Shader m_shader;
    VertexArray m_vao;
    std::vector<std::unique_ptr<FontEntry>> m_fonts;  // stabile Adressen
    FontId m_bitmapFont;
    FontId m_sdfFont;
    u32 m_drawCallCount{0};
};

}  // namespace glx
