# Canvas2D-Beispiel

Zeigt die 2D-Zeichen-API von libGLX: `glx::Canvas2D` sammelt Zeichenbefehle auf
der CPU, `glx::Canvas2DRenderer` lädt sie beim `flush()` auf die GPU und
zeichnet sie mit `glMultiDrawElementsIndirect` (ein Draw-Call pro Batch,
Bindless-Texturen wenn verfügbar, sonst Fallback).

## Bauen und starten

```sh
cmake --build build --target canvas2d
./build/examples/canvas2d
```

Fenster 800×660, OpenGL 4.6 Core. Voraussetzung ist ein laufender X-/Wayland-Display.

## Bedienung

| Eingabe | Wirkung |
|---|---|
| Maus | verschiebt den halbtransparenten Zeiger |
| LEERTASTE | Pause der Animation |
| ESC oder Fenster schließen | beendet das Programm |

### Screenshot

```sh
./build/examples/canvas2d --shot bild.png
```

Schreibt ein Bild und beendet sich. Das Format ergibt sich aus der Endung
(`png`, `jpg`, `bmp`, `tga`); gespeichert wird über `glx::ImageIO`. Der
Multisample-Backbuffer wird dafür erst in einen eigenen Framebuffer aufgelöst.

## Aufbau

Zwei Ebenen, ein Renderer:

```cpp
glx::Canvas2DRenderer renderer;
glx::Canvas2D staticLayer(renderer);    // nur bei Größenänderung neu aufgebaut
glx::Canvas2D dynamicLayer(renderer);   // jedes Frame neu aufgezeichnet

staticLayer.clear(); /* ... statische Inhalte ... */
staticLayer.flush();                    // lädt einmal hoch (Batch)

dynamicLayer.clear(); /* ... Animation ... */
const glx::CanvasBatch& moving = dynamicLayer.flush();
renderer.draw(staticLayer.flush(), size);   // Reihenfolge = Ebenen
renderer.draw(moving, size);
```

- `staticLayer` wird nur bei Größenänderung neu aufgezeichnet und
  hochgeladen; `flush()` ohne Änderung macht nichts.
- `dynamicLayer` wird in jedem Frame neu aufgebaut.
- Jede Ebene ist ein eigenes `Canvas2D` mit eigenem `CanvasBatch`; der
  Renderer hält Shader und Schriften nur einmal.

## Was dargestellt wird

**Statische Panels**

- `rect / circle / ellipse / polygon`: Füllung, Kontur, Eckenradius in einem
  Aufruf (`Style` mit `.fill`, `.stroke`, `.width`, `.radius`)
- `line / polyline / splines`: Linien mit wachsender Breite, Linienzug,
  quadratische/kubische Splines, Catmull-Rom, Pixel
- `text`: Bitmap-Standardschrift und SDF-Schrift in 14/22/36 px
  (`canvas.sdfFont()`, `.size`)
- `image`: Textur mit Eckenradius und Tönung (`ImageStyle`)

**Dynamische Ebene**

- Verschachtelte Transformationen als Stack wie in Legacy-OpenGL:
  `pushMatrix()`/`popMatrix()` mit `translate`, `rotate`, `scale` und
  `loadIdentity`; das orangene Quadrat und neun Orbit-Quadrate
- Pulsierender rosa Ring (Skalierung wirkt auch auf Konturbreite und Radius)
- Balkendiagramm und FPS-Anzeige (`glx::DrawFPS`)

## Hinweise zur API

- Koordinaten: (0,0) oben links, y nach unten; ganze Zahlen treffen
  Pixelmittelpunkte. Winkel im Bogenmaß.
- Breiten und Radien sind lokale Einheiten und skalieren mit der
  Transformation.
- Rechtecke, Ellipsen, Linien und Text glättet Canvas2D selbst; Polygone,
  Linienzüge und Splines sind Dreiecksnetze und werden im Beispiel durch den
  MSAA-16x-Framebuffer geglättet.
- Ein `Canvas2D` braucht einen `Canvas2DRenderer`, der länger lebt als das
  Canvas; Texturen müssen leben, solange der Batch gezeichnet wird.
- Global: `canvas.setGlobalTransform(affine)` setzt eine Abbildung für alles,
  die lokalen Stack, `clear()` und `loadIdentity()` überdauert;
  `Ergebnis = global * lokal`. `glx::Affine2` baut man fließend, z. B.
  `Affine2{}.scaledAround(center, zoom).rotatedAround(center, angle)`;
  `canvas.globalTranslate/globalRotate/globalScale` sind die äquivalenten
  Einzelschritte. Das Beispiel nutzt das für eine leichte Drehung und Zoom der
  dynamischen Ebene um die Bildmitte.
- Offscreen: das Beispiel rendert die Szene in ein `glx::Framebuffer` mit
  MSAA 16x (`glx::SampleCount::Sixteen`, auf diesem Rechner ggf. auf
  `GL_MAX_SAMPLES` begrenzt), löst mit `glx::ResolveFramebuffer()` auf und
  blittet in das single-sample Fenster; `renderer.drawInto(batch, framebuffer)`.
- Frame: `glx::BeginFrame()` … `glx::EndFrame()` tauscht die Puffer und beendet
  die Zeitmessung für `glx::GetFrameTime()`.

## Tests

```sh
DISPLAY=:0 ctest --test-dir build -R glx_canvas2d --output-on-failure
```

`glx_canvas2d` und `glx_canvas2d_fallback` (ohne Bindless) prüfen Pixelwerte,
Draw-Call-Zahlen und die Gleichheit beider Pfade. Einzelbild des Tests:

```sh
DISPLAY=:0 ./build/tests/glx_canvas2d --shot /tmp/canvas2d_test.png
```
