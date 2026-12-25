# GLX-Erweiterungen

GLX ist ein Fork von GLFW 3.6 (Commit `92dcf4c`, Stand 2026-08). Die
.upstream-API bleibt unter umbenanntem Präfix erhalten: `GLFW_` → `GLX_`,
`glfw*` → `glx*`, Header `<GLFW/glfw3.h>` → `<GLX/glx.h>`,
`<GLFW/glfw3native.h>` → `<GLX/glxnative.h>`, CMake-Ziel `glx`,
CMake-Paket `glx`, pkg-config `glx.pc`. Die interne X11-GLX-Konstanten
(`GLXW_*`) wurden umbenannt, damit sie nicht mit den öffentlichen
`GLX_*`-Hints kollidieren.

## Gamepad-Datenbank

Die SDL3-kompatible Datenbank aus `data/gamecontrollerdb.txt` (2303
Zuordnungen) wird beim Configure in einen eingebetteten C++-Header
übersetzt. Ein C++-Parser (portiert aus dem SGL-Core-Modul) liefert
aufgelöste Button-/Achsenindizes, Invertierungen und Hat-Bits; `input.c`
füttert damit die bestehende GLX-Mapping-Pipeline. Fällt die Datenbank aus,
bleibt die klassische eingebettete Liste als Rückfall erhalten.

Öffentliche API in `<GLX/glx.h>`:

```c
int glxGamepadDatabaseLoad(const char* path);   // NULL = eingebettete DB
int glxGamepadDatabaseCount(void);
int glxGamepadDatabaseFind(const char* guid, const char* platform,
                           GLXgamepadmapping* out);
void glxGamepadMakeGuid(int bus, int vendor, int product, int version,
                        char guid[33]);
```

Umgebungsvariablen `GLX_GAMECONTROLLERDB` und `SDL_GAMECONTROLLERDB`
können eine externe Datenbankdatei angeben.

## C++-Initialisierung (Glx.hpp)

`include/GLX/Glx.hpp` bietet `glx::InitGLX()` (C++23,
`std::expected<bool, std::string>`). Die Funktion registriert den GLX-Fehler-
Callback über `Logger.hpp`, ruft `glxInit()`, ermittelt die höchste verfügbare
OpenGL-Core-Version (4.6 abwärts bis 3.3), erzeugt ein Fenster mit Current
Context, lädt glad und aktiviert in Debug-Builds (`NDEBUG` nicht definiert)
den OpenGL-Debug-Callback. Misserfolge kommen als `std::unexpected` mit
Ursache zurück; `GetGlxWindow()` liefert das Fenster. Fenster, Audiogerät und
`glxTerminate()` werden von einer globalen RAII-Struktur beim Programmende
automatisch abgeräumt – explizite Aufrufe sind nicht nötig. Der `atexit`-
Handler wird erst am Ende von `InitGLX()` registriert, damit die von
Wayland/EGL während der Fenstererzeugung registrierten Exit-Handler nicht
zuerst den EGLDisplay ungültig machen.
`tests/glx_init` prüft den Erfolgspfad. `InitGLX(const GlxInitHints& hints =
GlxInitHints{})` nimmt dabei Fenster- und Context-Hints entgegen: Größe, Titel,
Sichtbarkeit, Fensterattribute (resizable/decorated/focused/…), Position,
Framebuffer-Bits und Samples sowie Client-API, Context-API, Version, Profil
(Core/Kompatibel), Forward-Compatibility, Debug, Robustness, Release-Behavior
und No-Error. Ohne Argument gelten die Defaults; `majorVersion = 0` bedeutet
„höchste verfügbare Version ermitteln“. `tests/glx_init_hints` prüft einen
320×240-Fensteraufruf mit Titel und 4 Samples.

## Frame-Input

`glx::BeginFrame()` pollt die Events genau einmal und sammelt danach den
Tastatur-, Maus- und Joystick-/Gamepad-Zustand in `GlxInputState` (raylib-
Art): `current` wird mit dem Vorframe verglichen, daraus entstehen
`keysPressed/Released`, `mouseButtonsPressed/Released` und
`gamepadButtonsPressed/Released`. Mausposition und -Delta kommen von
`glxGetCursorPos`, der Scroll-Vektor wird im Scroll-Callback akkumuliert und
pro Frame zurückgesetzt. Für alle 16 Joystick-Slots werden Rohachsen,
Rohbuttons, Hats und – falls gemappt – `GLXgamepadstate` übernommen.
Helper: `IsKeyDown/Pressed/Released`, `IsMouseButton*`, `GetMousePosition/Delta/Scroll`,
`IsGamepadButton*`, `GetGamepadAxis`, `IsJoystickConnected`, `IsGamepadConnected`.
`GetInputState()` liefert das komplette Snapshot-Array. Zusätzlich stehen
raylib-kompatible Helfer bereit: `IsKeyUp/IsKeyPressedRepeat`, `GetKeyPressed`,
`GetCharPressed`, `GetKeyName`, `SetExitKey`, `IsGamepadAvailable`,
`GetGamepadName`, `IsGamepadButtonUp`, `GetGamepadButtonPressed`,
`GetGamepadAxisCount/Movement`, `SetGamepadMappings`, `SetGamepadVibration`,
`IsMouseButtonUp`, `GetMouseX/Y`, `SetMousePosition/Offset/Scale`,
`GetMouseWheelMove(V)` und `SetMouseCursor`. `WindowShouldClose()` reagiert auf
den konfigurierbaren Exit-Key (Standard Escape).

`glx::DrawFPS()` zeichnet die aktuelle Bildrate als Overlay mit der
eingebetteten Standardschrift. Signatur:

```cpp
void DrawFPS(GlxTextAlignH horizontal = GlxTextAlignH::Right,
             GlxTextAlignV vertical   = GlxTextAlignV::Top,
             Color color              = Color{255, 255, 255, 255},
             f32 size                 = 20.f);
```

Standard ist oben rechts, weiß, 20 px. Die Ausrichtung bezieht sich auf die
tatsächliche Glyphen-Bounding-Box; Blend- und Depth-State werden wiederhergestellt.
Für C-Beispiele gibt es `glxDrawFPS()` in `GLX/backend/glx.h` mit denselben
Defaults; alle Beispiele mit Renderloop rufen es direkt vor `glxSwapBuffers()`
auf (GLES-Beispiel ausgenommen).

## Schriften

`GLX/FontBinary.hpp` liest und schreibt das SGL-Binärformat `.sglfont`
(Little-Endian: 80-Byte-Header, UTF-8-Familienname, 32-Byte-Glyphen,
12-Byte-Kerning, PNG- oder Mesh-Payload). `glx::LoadFontBinary`,
`TryLoadFontBinary` und `SaveFontBinary` arbeiten direkt auf den rohen
Daten. Darauf aufbauend liefert `GLX/Font.hpp` einen Atlas-Font
(`glx::Font::Load`, `FontKind::Bitmap/Sdf/Msdf`, Metriken, Kerning,
`Image`-Atlas) und `GLX/MeshFont.hpp` einen gebackenen Mesh-Font
(`glx::MeshFont::Load`, Positionen/Normalen/Indizes in EM-Einheiten).
Zusätzlich erkennt `glx::Font::Load()` BMFont-Dateien (`.fnt`-XML plus PNG-
Atlas aus `<page file="...">`, relativ zur `.fnt`); `Font::LoadBMFont()`
nimmt den Atlas-Pfad optional explizit. Die RGBA-/RGB-Farben des Atlas bleiben
erhalten (`FontKind::Color`, `Font::isColor()`), die Deckkraft kommt aus dem
Alpha-Kanal. `Font::createTexture()` lädt den Atlas mit Clamp-to-Edge und ohne
Mipmaps – sonst saugt ein verkleinertes Glyph Farben aus Nachbarn im Atlas.
Kerning-Paare aus `<kerning>` werden übernommen.
`tests/glx_font` prüft das Format an `examples/CloisterBlack.sglfont`, einen
Mesh-Roundtrip und den vollständigen `Font3d`-Pfad (FreeType → earcut →
Extrusion → `saveBinary`). `examples/font-text` zeigt die praktische Nutzung:
Atlas-Textur, Glyphen-Quads, Kerning und SDF-Shading. `examples/meshfont-3d`
zeigt extrudierte 3D-Schrift mit Blinn-Phong, Rim-Light, Bodengitter und
weichem Schatten; `F` schaltet Drahtgitter, `--frame FILE` schreibt ein PNG.

## Modelle (CPU-seitig)

`GLX/Model.hpp`, `GLX/Material.hpp` und `GLX/MeshVertex.hpp` sind reine
Datenklassen: sie halten Vertices, Indizes, Nodes, Skins, Animationen und
PBR-Material-Maps (`glx::Image`), ohne OpenGL-Objekte oder Uploads.

`glx::ModelIO::Load()`/`LoadFromMemory()` und `glx::ModelAnimationIO::Load()`
lesen `.gltf`/`.glb` (cgltf, eingebettete Buffer/Data-URIs), `.fbx` (ufbx,
inkl. Skinning) und `.obj`/`.mtl` (tinyobjloader). Externe Texturen werden
relativ zur Modelldatei gesucht; Alpha-Modus und PBR-Skalare des Materials
werden übernommen. `tests/glx_model` lädt GLB, FBX mit Meshes, einen
Animations-Clip und ein synthetisches OBJ aus `examples/model-viewer/resources`.

Zusätzlich stellt `Glx.hpp` Window-/Monitor-Wrapper im raylib-Stil bereit:
`WindowShouldClose`, `IsWindowReady/Fullscreen/Hidden/Minimized/Maximized/
Focused/Resized`, `ToggleFullscreen`, `ToggleBorderlessWindowed`,
`Maximize/Minimize/RestoreWindow`, `CenterWindow`, `SetWindowTitle/Position/Monitor/MinSize/
MaxSize/Size/Opacity/Focused`, `GetScreenWidth/Height`,
`GetRenderWidth/Height`, `GetMonitorCount/CurrentMonitor`,
`GetMonitorPosition/Width/Height/PhysicalWidth/PhysicalHeight/RefreshRate/Name`,
`GetWindowPosition/ScaleDPI` und `Set/GetClipboardText`. Sie arbeiten auf dem
von `InitGLX()` verwalteten Fenster und liefern ohne Fenster definierte
Neutralwerte. Unter Wayland sind Fensterposition und -opacity nicht
verfügbar; `GetCurrentMonitor()` liefert dort den Primary-Monitor.

`Shader.hpp` unterstützt zusätzlich **GL_EXT_mesh_shader**: `ShaderStage::Task`
und `ShaderStage::Mesh` (Dateiendungen `.task`/`.mesh`, auch `.task.glsl`/
`.mesh.glsl`), Namenserkennung über `StageFromName`/`StageFromExtension` und
automatisch injiziertes `#extension GL_EXT_mesh_shader : require`. Die Pipeline
wird über `Shader::dispatchMeshTasks(numGroupsX, numGroupsY = 1, numGroupsZ = 1)` bzw.
`dispatchMeshTasksIndirect(offset)` gestartet; `IsMeshShaderSupported()` und
`hasMeshStages()` prüfen die Voraussetzungen. Ohne Treiberunterstützung sind
die Dispatch-Aufrufe definierte No-ops mit einer Warnung.

`GLX/Audio.hpp` stellt `glx::Wave`, `glx::Sound`, `glx::Music` und
`glx::AudioStream` sowie die raylib-artigen Freifunktionen (`LoadWave`,
`PlaySound`, `LoadMusicStream`, `UpdateAudioStream`, …) bereit. miniaudio,
stb_vorbis, qoa und jar_xm liegen unter `src/backend/audio` und werden in der
Bibliothek kompiliert. Ohne Ausgabegerät bleibt die Wiedergabe stumm, das
Dekodieren funktioniert weiter; `glx_init.cpp` prüft die PCM-Pfade
(`setSamples`, `WaveCopy`, `WaveCrop`, `WaveFormat`) ohne Audiogerät.

## Force Feedback

Neu sind sechs C-Funktionen; nicht unterstützte Geräte oder Plattformen
liefern `GLX_FALSE` statt abzustürzen:

```c
int glxJoystickHasForceFeedback(int jid);
int glxJoystickRumble(int jid, float low, float high, double seconds);
int glxJoystickPlayEffect(int jid, int effect, float strength, double seconds);
int glxJoystickStopEffects(int jid);
int glxJoystickCloseForceFeedback(int jid);
```

`effect` ist einer von `GLX_EFFECT_RUMBLE`, `GLX_EFFECT_CONSTANT`,
`GLX_EFFECT_PERIODIC`, `GLX_EFFECT_SPRING`. Stärken liegen in `[0,1]`,
`seconds` in Sekunden.

* Linux: evdev `EVIOCSFF`/`EVIOCRMFF` über ein zweites, schreibbares Handle
  auf `/dev/input/event*`. Rumble nutzt zwei periodische Sinuseffekte
  (50 Hz / 250 Hz), ersatzweise `FF_RUMBLE`. Konstante, periodische und
  Feder-Effekte werden nur gemeldet, wenn der Treiber sie anbietet.
  Das Handle wird beim Disconnect und bei `glxJoystickCloseForceFeedback`
  geschlossen.
* Windows: `XInputSetState` aus dynamisch geladenem xinput.dll für
  XInput-Controller (DirectInput-Geräte haben keinen gemeinsamen Weg).
* macOS/Null: keine Hooks, alle Aufrufe liefern `GLX_FALSE`.

## glad

`GLX_BUILD_GLAD` (Standard `ON`) compiliert den generierten glad2-Loader
für OpenGL 4.6 Core direkt in die Bibliothek. Header
`<glad/gl.h>` und `<KHR/khrplatform.h>` liegen unter `include/` und werden
installiert; `GLX_HAS_GLAD=1` ist eine public compile definition.

```c
#define GLX_INCLUDE_NONE
#include <GLX/glx.h>
#include <glad/gl.h>
// ... Fenster und Context erzeugen, dann:
if (gladLoadGL((GLADloadfunc) glxGetProcAddress))
    printf("%s\n", glGetString(GL_VERSION));
```

Die Testsuite benutzt weiterhin ihren eigenen glad1-Header unter `deps/`.

## Canvas2D: Transformationen (Stack)

`Canvas2D` führt einen Matrix-Stack wie `glPushMatrix`/`glPopMatrix`.
`translate`/`rotate`/`scale` verändern die aktuelle Abbildung und hängen sich
rechts an (wie `glTranslatef`/`glRotatef`/`glScalef`); Winkel im Bogenmaß.

```cpp
canvas.pushMatrix();
canvas.translate({120, 560});   // wie glTranslatef
canvas.rotate(time);            // wie glRotatef
canvas.scale(2.f);              // wie glScalef
canvas.rect({-10, -10, 20, 20}, {.fill = glx::ORANGE});
canvas.popMatrix();             // stellt die vorherige Transformation her
```

`pushMatrix()` sichert die aktuelle Abbildung, `loadIdentity()` setzt sie auf
Identität zurück. `popMatrix()` ohne Push wirft `std::logic_error`. `clear()`
setzt nur die aktuelle Matrix zurück, der Stack bleibt gültig. Drehung um
einen Punkt: `translate(p); rotate(a); translate(-p);`.

Zusätzlich gibt es eine **globale** affine Abbildung (Ansicht/Kamera), die auf
alles wirkt: `Ergebnis = global * lokal`. `clear()`, `loadIdentity()` und
`pushMatrix()`/`popMatrix()` lassen sie unverändert.

```cpp
canvas.setGlobalTransform(glx::Affine2{});   // zurücksetzen / ersetzen
canvas.globalTranslate({40, 20});            // hängt rechts an: T * R * S
canvas.globalRotate(0.1f);
canvas.globalScale(2.f);                     // auch globalScale(vec2)
```

`getGlobalTransform()` liefert die aktuelle globale Abbildung.

`glx::Affine2` selbst lässt sich fließend aufbauen (links nach rechts wie das
Matrixprodukt, gleiche Reihenfolge wie `canvas.translate/rotate/scale`):

```cpp
const glx::Affine2 view = glx::Affine2{}.translated({40, 20}).rotated(0.1f).scaled(2.f);
canvas.setGlobalTransform(view);
canvas.setGlobalTransform(glx::Affine2{}.scaledAround({400, 330}, 1.1f).rotatedAround({400, 330}, a));
```

`translated`, `rotated`, `scaled` (vec2 oder f32), `rotatedAround`,
`scaledAround`, `apply(p)`; statische Erzeuger sind `translation`, `rotation`,
`scaling` (auch `scaling(f32)`).

## Canvas2D in ein Framebuffer rendern (MSAA 0–16)

`Canvas2DRenderer::drawInto(batch, framebuffer)` zeichnet in ein
Offscreen-Ziel. Das Ziel wird gebunden, der Viewport auf dessen Maße gesetzt
und danach Framebuffer-Bindung und Viewport wiederhergestellt. Das Ziel wird
nicht geleert (`target.clear()` vorher); ein MSAA-Ziel bleibt multisample und
wird mit `ResolveFramebuffer()` aufgelöst. Der eigene Name vermeidet die
Mehrdeutigkeit mit `draw(batch, {w, h})`.

```cpp
glx::Framebuffer msaa(800, 600, {.samples = glx::SampleCount::Sixteen});  // 0 = None
glx::Framebuffer resolved(800, 600);
msaa.clear();
renderer.drawInto(canvas.flush(), msaa);
if (msaa.isMultisampled()) glx::ResolveFramebuffer(msaa, resolved);
resolved.getColorTexture(0).use(0);
```

`glx::ToSampleCount(0..16)` bildet eine Sample-Anzahl auf
None/One/Two/Four/Eight/Sixteen ab (aufgerundet), `glx::ClampSampleCount()`
begrenzt auf `GL_MAX_SAMPLES` der Hardware.

## Bauen und Prüfen

```sh
cmake -S . -B build -DGLX_BUILD_DOCS=OFF -DGLX_BUILD_TESTS=ON
cmake --build build -j8
ctest --test-dir build --output-on-failure
```

`tests/glx_features.c` prüft Datenbank, GUID, Mapping, Force-Feedback-API
und den tatsächlichen GL-4.6-Ladevorgang.

## Beispiel: joystick-info

`examples/joystick-info` listet alle verbundenen Joysticks und Gamepads:
Name, GUID, Mapping-Name, Force-Feedback-Fähigkeit, Rohachsen/-knöpfe/-Hüte
und – für gemappte Pads – den normalisierten Gamepad-Zustand. Hotplug
meldet das Programm während des Pollens.

Standardmäßig öffnet das Beispiel zusätzlich ein OpenGL-4.6-Fenster:
Der **blaue Kreis** wird vom rechten Stick von Gamepad 1 (Joystick-ID 0)
gesteuert, der **rote Kreis** vom rechten Stick von Gamepad 2 (ID 1).
Die Sticks bewegen die Kreise mit bis zu 320 px/s; ein Totbereich von
0,15 verhindert Drift. **R** löst Rumble auf allen Force-Feedback-Geräten
aus, **Esc** beendet das Fenster. Ohne Fenster/Context fällt das Programm
automatisch auf Textausgabe zurück.

```sh
./build/examples/joystick-info               # Fenster bis Esc/Schließen
./build/examples/joystick-info -n 120        # 120 Frames, dann Ende
./build/examples/joystick-info -s frame.ppm  # letztes Frame als PPM speichern
./build/examples/joystick-info -t -n 1       # nur Textausgabe (ein Poll)
./build/examples/joystick-info -t -w         # Text-Dauerbetrieb, 250 ms
./build/examples/joystick-info -t -g         # nur Gamepads auflisten
./build/examples/joystick-info -r            # kurzes Rumble auf allen FF-Geräten
```
