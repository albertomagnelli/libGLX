# libGLX

[![CI (main)](https://github.com/albertomagnelli/libGLX/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/albertomagnelli/libGLX/actions/workflows/ci.yml?query=branch%3Amain)

libGLX ist ein Fork von **GLFW 3.6** unter dem API-Präfix `glx`/`GLX`. Die
Bibliothek stellt Fenster, Contexts, Eingaben und einen OpenGL-4.6-Loader
bereit und ergänzt den upstream-APIumfang um Force Feedback, eine
SDL-kompatible Gamepad-Datenbank und eine C++-Wrapper-Schicht.

## CI-Status

[![CI (main)](https://github.com/albertomagnelli/libGLX/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/albertomagnelli/libGLX/actions/workflows/ci.yml?query=branch%3Amain)

| Job | Konfiguration |
| --- | --- |
| `Linux / GCC / Debug (static)` | GCC, `-Werror`, X11 + Wayland, Tests und Beispiele, `xvfb-run ctest` |
| `Linux / Clang / Release (shared)` | Clang, `BUILD_SHARED_LIBS=ON`, Tests, `xvfb-run ctest` |

Das Badge zeigt den Status des letzten Laufs auf `main`; alle Läufe stehen unter
[Actions](https://github.com/albertomagnelli/libGLX/actions/workflows/ci.yml).

## Features

- **C99-Backend** (GLFW 3.6): X11, Wayland, Win32, Cocoa, Null-Backend,
  Vulkan/OSMesa/EGL/GLX/WGL/NSGL-Contexts.
- **Force Feedback**: evdev (`EVIOCSFF`) unter Linux mit Rumble, konstanten,
  periodischen und Feder-Effekten; XInput-Rumble unter Windows. Neue API:
  `glxJoystickHasForceFeedback`, `glxJoystickRumble`,
  `glxJoystickPlayEffect`, `glxJoystickStopEffects`,
  `glxJoystickCloseForceFeedback`.
- **Gamepad-Datenbank**: 2303 SDL3-kompatible Zuordnungen aus
  `data/gamecontrollerdb.txt`, beim Configure eingebettet und über
  `glxGamepadDatabaseLoad/Count/Find` und `glxGamepadMakeGuid` nutzbar.
- **glad2** für OpenGL 4.6 Core (mit allen Khronos-Extensionen,
  inkl. `GL_EXT_mesh_shader`) direkt in der Bibliothek.
- **C++-Wrapper** (`<GLX/Glx.hpp>`): `glx::InitGLX()` mit
  `std::expected<bool, std::string>`, automatische Versionserkennung,
  Debug-Callback in Debug-Builds und RAII-Aufräumung von Fenster und
  `glxTerminate()` beim Programmende. Dazu raylib-artige Window-/Monitor-
  Helfer und ein `Logger.hpp` mit Sinks, Level und Quellort.
- **Zusätzliche Klassen** in `namespace glx`: `Color`, `Image`/`ImageIO`
  (stb_image), `Texture`, `Framebuffer`, `Shader` (inkl. Task/Mesh-Shader
  über `GL_EXT_mesh_shader`), `Geometry`, `Noise`, `GpuTimer`,
  `Audio` (`Wave`, `Sound`, `Music`, `AudioStream`; WAV/FLAC/MP3/OGG/QOA/XM
  über miniaudio, stb_vorbis, qoa und jar_xm).

## Voraussetzungen

- CMake ≥ 3.16, ein C99- und ein C++23-Compiler
- Linux: X11- und/oder Wayland-Entwicklungsheader, `xkbcommon`,
  OpenGL-Header und GLM (`libglm-dev`)
- Die Header von glad und stb liegen im Repository; es sind keine
  zusätzlichen Downloads nötig.

## Bauen

```sh
cmake -S . -B build -DGLX_BUILD_DOCS=OFF -DGLX_BUILD_TESTS=ON -DGLX_BUILD_EXAMPLES=ON
cmake --build build -j8
ctest --test-dir build --output-on-failure
```

Wichtige Optionen:

| Option | Standard | Bedeutung |
| --- | --- | --- |
| `BUILD_SHARED_LIBS` | `OFF` | Shared statt statisch bauen |
| `GLX_BUILD_TESTS` | `ON` (Standalone) | Tests und `ctest`-Targets |
| `GLX_BUILD_EXAMPLES` | `ON` (Standalone) | Beispiele bauen |
| `GLX_BUILD_GLAD` | `ON` | glad2 in die Bibliothek compilieren |
| `GLX_BUILD_DOCS` | `ON` | Doxygen-Doku (benötigt Doxygen ≥ 1.9.8) |
| `GLX_BUILD_X11` / `GLX_BUILD_WAYLAND` | `ON` | Backend-Auswahl unter Linux |

Installation und Einbindung:

```sh
cmake --install build --prefix /pfad/zu/prefix
# Consumer:
# find_package(glx CONFIG REQUIRED)
# target_link_libraries(app PRIVATE glx)
```

## Schnellstart (C)

```c
#include <GLX/backend/glx.h>
#include <glad/gl.h>

glxInit();
glxWindowHint(GLX_CONTEXT_VERSION_MAJOR, 4);
glxWindowHint(GLX_CONTEXT_VERSION_MINOR, 6);
glxWindowHint(GLX_OPENGL_PROFILE, GLX_OPENGL_CORE_PROFILE);
GLXwindow* window = glxCreateWindow(800, 600, "libGLX", NULL, NULL);
glxMakeContextCurrent(window);
gladLoadGL((GLADloadfunc) glxGetProcAddress);

while (!glxWindowShouldClose(window))
{
    glxPollEvents();
    glClear(GL_COLOR_BUFFER_BIT);
    glxSwapBuffers(window);
}
```

## Schnellstart (C++)

```cpp
#include <GLX/Glx.hpp>
#include <glad/gl.h>

// Ohne Argument gelten die Defaults (800x600, "GLX", Core, 4.6 auto-detect, ...).
glx::GlxInitHints hints;
hints.width = 1280;
hints.height = 720;
hints.title = "libGLX";
hints.samples = 4;
auto result = glx::InitGLX(hints);
if (!result)
    return 1;

glx::SetWindowTitle("libGLX");
glx::CenterWindow();
// Fenster, Audiogerät und glxTerminate() werden beim Programmende automatisch abgeräumt.
```

## Beispiele

`examples/joystick-info` listet alle angeschlossenen Joysticks und Gamepads,
zeigt Rohzustand und Mapping und steuert zwei Kreise mit den rechten Sticks
(blau = Gamepad 1, rot = Gamepad 2). `R` löst Rumble auf allen
Force-Feedback-Geräten aus, `Esc` schließt das Fenster. Die weiteren Beispiele
(gears, wave, particles, triangle-opengl, …) stammen aus GLFW.

## Tests

- `glx_features`: Gamepad-Datenbank, GUID/Mapping, Force-Feedback-API und
  OpenGL-4.6-Ladevorgang.
- `glx_init`: C++-Initialisierung, Window-/Monitor-Wrapper, Bild-IO über stb
  und Mesh-/Task-Shader-Erkennung (echtes Kompilieren und Dispatch, wenn
  `GL_EXT_mesh_shader` verfügbar ist).

## Projektlayout

```
include/GLX/        C++-API (Glx.hpp, Logger.hpp, Types.hpp, Klassen)
include/GLX/backend C99-API (glx.h, glxnative.h)
include/glad/       generierter glad2-Header
src/backend/        GLFW-Backend, Gamepad-DB, glad-Implementierung, STB
src/                C++-Implementierungen
data/               gamecontrollerdb.txt
docs/               Zusatzdokumentation (docs/glx.md)
examples/ tests/    Beispiele und CTest-Tests
```

## Plattformhinweise

Unter Wayland vergibt der Compositor Fensterpositionen; `glxSetWindowPos`,
`glxGetWindowPos` und damit `glx::CenterWindow()` sind dort nicht verfügbar
(`GLX_FEATURE_UNAVAILABLE`). `glx::GetCurrentMonitor()` liefert in diesem Fall
den Primary-Monitor. Force Feedback setzt Schreibzugriff auf
`/dev/input/event*` voraus (z. B. Gruppe `input`).

## Lizenz und Herkunft

Das Backend basiert auf [GLFW 3.6](https://github.com/glfw/glfw) unter der
zlib/libpng-Lizenz (siehe `LICENSE.md` und `CONTRIBUTORS.md`). Die
Gamepad-Datenbank stammt aus SDL_GameControllerDB, der OpenGL-Loader von
[glad](https://github.com/Dav1dde/glad), Bild-IO von
[stb](https://github.com/nothings/stb), Audio von miniaudio/qoa/jar_xm.
Die ergänzenden C++-Klassen und die GLX-Wrapper stehen unter derselben
zlib/libpng-Lizenz.
