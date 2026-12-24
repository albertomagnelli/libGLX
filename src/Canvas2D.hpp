#pragma once
#include "GLX/Color.hpp"
#include "GLX/Font.hpp"

namespace glx {
  enum class FillMode : u8 {
    OutLine,
    Fill
  };

  class Canvas2D {
    private:
      FillMode m_fillMode{FillMode::Fill};
      Color    m_Color{BLACK};
      Font     m_BitmapFont;
      Font     m_SDFFont;
      vec2     m_cursor{0};
      f32      m_Linewidth{1.0};
      mat4     m_transformation{1.0};
      bool     m_dirty{true};
    public:
      Canvas2D& clear(FillMode fillMode);

      Canvas2D& move(vec2 pos);
      Canvas2D& scale(vec2 pos);
      Canvas2D& rotate(f32 angle);

      Canvas2D& setFillMode(FillMode fillMode);
      Canvas2D& setColor(Color color);
      Canvas2D& setFont(Font font);

      Canvas2D& drawPixel(f32 x, f32 y);
      Canvas2D& drawPixels(std::span<vec2>);
      Canvas2D& drawLine(f32 x1, f32 y1, f32 x2, f32 y2);
      Canvas2D& drawLine(vec2 start, vec2 end);
      Canvas2D& drawLineTo(vec2 end);
      Canvas2D& drawCircle(f32 centerX, f32 centerY, f32 radius);
      Canvas2D& drawCircle(vec2 center, f32 radius);
      Canvas2D& drawEllipse(f32 centerX, f32 centerY, f32 radiusX, f32 radiusY);
      Canvas2D& drawEllipse(vec2 center, f32 radiusX, f32 radiusY);
      Canvas2D& drawRectangle(vec2 topLeft, f32 width, f32 height, f32 borderRadius = 0.0);
      Canvas2D& drawRectangle(vec2 topLeft, vec2 bottomRight, f32 borderRadius = 0.0);
      Canvas2D& drawRectangle(Rectangle rectangle, f32 borderRadius = 0.0);

      Canvas2D& drawPolygon(std::span<vec2>);
      Canvas2D& drawQuadraticSpline(std::span<vec2>);
      Canvas2D& drawCubicSpline(std::span<vec2>);
      Canvas2D& drawCatmullRomSpline(std::span<vec2>);

      Canvas2D& drawText(std::string_view text);
      Canvas2D& drawSDFText(std::string_view text, f32 size);

      Canvas2D& drawTexture(Rectangle, Texture2d text, f32 borderRadius = 0.0f);

      void flush();
  };
}
