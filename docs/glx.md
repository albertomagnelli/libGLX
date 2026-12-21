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
