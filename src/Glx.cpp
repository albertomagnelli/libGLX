//
// C++-Initialisierungsschicht: GLX-Fehler-Callback, Versionserkennung,
// Fenster/Context, glad und optionaler OpenGL-Debug-Callback.
//
#include "GLX/Glx.hpp"
#include "GLX/Logger.hpp"
#include <GLX/Audio.hpp>
#define GLX_INCLUDE_NONE
#include "GLX/backend/glx.h"
#include <glad/gl.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string>
#include <utility>

namespace glx
{
    namespace
    {
        struct GlVersion
        {
            int major{0};
            int minor{0};
        };

        struct GlxRuntime
        {
            GLXwindow* window{nullptr};
            bool initialized{false};
        };

        // Der Zeiger ist bewusst erst nach glxInit() initialisiert: Wayland/EGL
        // registrieren beim Initialize eigene atexit-Handler. Unsere Aufräumung
        // muss NACH diesen registriert werden, damit sie beim Exit ZUERST läuft
        // und der EGLDisplay noch gültig ist.
        GlxRuntime*& runtimePtr()
        {
            static GlxRuntime* instance = nullptr;
            return instance;
        }

        bool& cleanupRegistered()
        {
            static bool registered = false;
            return registered;
        }

        bool& resizedFlag()
        {
            static bool resized = false;
            return resized;
        }

        void framebufferSizeCallback(GLXwindow*, int, int)
        {
            resizedFlag() = true;
        }

        struct WindowRect
        {
            int x{0};
            int y{0};
            int width{0};
            int height{0};
            bool valid{false};
        };

        WindowRect& savedWindow()
        {
            static WindowRect rect;
            return rect;
        }

        WindowRect& borderlessWindow()
        {
            static WindowRect rect;
            return rect;
        }

        struct SizeLimits
        {
            int minWidth{GLX_DONT_CARE};
            int minHeight{GLX_DONT_CARE};
            int maxWidth{GLX_DONT_CARE};
            int maxHeight{GLX_DONT_CARE};
        };

        SizeLimits& sizeLimits()
        {
            static SizeLimits limits;
            return limits;
        }

        void applySizeLimits(GLXwindow* const window)
        {
            if (!window)
                return;
            const auto& limits = sizeLimits();
            glxSetWindowSizeLimits(window, limits.minWidth, limits.minHeight,
                                   limits.maxWidth, limits.maxHeight);
        }

        GLXmonitor* findMonitor(const i32 index)
        {
            if (!GetGlxWindow())
                return nullptr;
            int count = 0;
            GLXmonitor* const* const monitors = glxGetMonitors(&count);
            if (!monitors || index < 0 || index >= count)
                return nullptr;
            return monitors[index];
        }

        // Monitor mit der größten Überdeckung mit dem Fenster (raylib-Semantik).
        GLXmonitor* currentMonitor(GLXwindow* const window)
        {
            // Wayland kennt keine Fensterposition; dort ist der Primary-Monitor
            // die definierte Neutralwahl (ein glxGetWindowPos würde einen Fehler
            // auslösen).
            if (!window || glxGetPlatform() == GLX_PLATFORM_WAYLAND)
                return glxGetPrimaryMonitor();

            int wx = 0, wy = 0, ww = 0, wh = 0;
            glxGetWindowPos(window, &wx, &wy);
            glxGetWindowSize(window, &ww, &wh);

            int count = 0;
            GLXmonitor* const* const monitors = glxGetMonitors(&count);
            GLXmonitor* best = nullptr;
            int bestArea = 0;
            for (int i = 0;  monitors && i < count;  i++)
            {
                int mx = 0, my = 0, mw = 0, mh = 0;
                glxGetMonitorWorkarea(monitors[i], &mx, &my, &mw, &mh);
                const int left = std::max(wx, mx);
                const int top = std::max(wy, my);
                const int right = std::min(wx + ww, mx + mw);
                const int bottom = std::min(wy + wh, my + mh);
                const int area = std::max(0, right - left) * std::max(0, bottom - top);
                if (area > bestArea)
                {
                    bestArea = area;
                    best = monitors[i];
                }
            }
            return best ? best : glxGetPrimaryMonitor();
        }

        void shutdown(GlxRuntime& state, const bool log)
        {
            CloseAudioDevice();
            if (state.window)
            {
                glxDestroyWindow(state.window);
                state.window = nullptr;
            }
            if (state.initialized)
            {
                glxTerminate();
                state.initialized = false;
            }
            if (log)
                LOG_INFO("glx", "GLX-Runtime: Audio geschlossen, Fenster zerstört und glxTerminate() aufgerufen");
        }

        void cleanupAtExit()
        {
            GlxRuntime*& pointer = runtimePtr();
            if (!pointer)
                return;
            shutdown(*pointer, true);
            delete pointer;
            pointer = nullptr;
        }

        void errorCallback(const int code, const char* const description)
        {
            LOG_ERROR("glx", "GLX-Fehler {}: {}", code,
                      description ? description : "(keine Beschreibung)");
        }

#ifndef NDEBUG
        void GLAD_API_PTR debugCallback(const GLenum source, const GLenum type,
                                        const GLuint id, const GLenum severity,
                                        const GLsizei length,
                                        const GLchar* const message,
                                        const void* const userParam)
        {
            (void) length;
            (void) userParam;
            const char* const text = message ? message : "(leere Debug-Nachricht)";

            if (severity == GL_DEBUG_SEVERITY_HIGH || severity == GL_DEBUG_SEVERITY_MEDIUM)
                LOG_ERROR("gl.debug", "{} (Quelle={}, Typ={}, ID={})", text, source, type, id);
            else if (severity == GL_DEBUG_SEVERITY_LOW)
                LOG_WARN("gl.debug", "{} (Quelle={}, Typ={}, ID={})", text, source, type, id);
            else
                LOG_DEBUG("gl.debug", "{} (Quelle={}, Typ={}, ID={})", text, source, type, id);
        }
#endif

        // Alle Fenster-/Framebuffer-/Context-Hints auf einmal setzen. GLX-Hints
        // bleiben sticky, deshalb vor JEDEM CreateWindow aufrufen.
        void applyHints(const GlxInitHints& hints, const bool visible,
                        const int major, const int minor, const bool debug)
        {
            glxDefaultWindowHints();

            glxWindowHint(GLX_RESIZABLE, hints.resizable);
            glxWindowHint(GLX_VISIBLE, visible);
            glxWindowHint(GLX_DECORATED, hints.decorated);
            glxWindowHint(GLX_FOCUSED, hints.focused);
            glxWindowHint(GLX_AUTO_ICONIFY, hints.autoIconify);
            glxWindowHint(GLX_CENTER_CURSOR, hints.centerCursor);
            glxWindowHint(GLX_FLOATING, hints.floating);
            glxWindowHint(GLX_MAXIMIZED, hints.maximized);
            glxWindowHint(GLX_MOUSE_PASSTHROUGH, hints.mousePassthrough);
            glxWindowHint(GLX_TRANSPARENT_FRAMEBUFFER, hints.transparentFramebuffer);
            glxWindowHint(GLX_SCALE_TO_MONITOR, hints.scaleToMonitor);
            if (hints.setPosition)
            {
                glxWindowHint(GLX_POSITION_X, hints.x);
                glxWindowHint(GLX_POSITION_Y, hints.y);
            }
            else
            {
                glxWindowHint(GLX_POSITION_X, GLX_ANY_POSITION);
                glxWindowHint(GLX_POSITION_Y, GLX_ANY_POSITION);
            }

            glxWindowHint(GLX_RED_BITS, hints.redBits);
            glxWindowHint(GLX_GREEN_BITS, hints.greenBits);
            glxWindowHint(GLX_BLUE_BITS, hints.blueBits);
            glxWindowHint(GLX_ALPHA_BITS, hints.alphaBits);
            glxWindowHint(GLX_DEPTH_BITS, hints.depthBits);
            glxWindowHint(GLX_STENCIL_BITS, hints.stencilBits);
            glxWindowHint(GLX_ACCUM_RED_BITS, hints.accumRedBits);
            glxWindowHint(GLX_ACCUM_GREEN_BITS, hints.accumGreenBits);
            glxWindowHint(GLX_ACCUM_BLUE_BITS, hints.accumBlueBits);
            glxWindowHint(GLX_ACCUM_ALPHA_BITS, hints.accumAlphaBits);
            glxWindowHint(GLX_AUX_BUFFERS, hints.auxBuffers);
            glxWindowHint(GLX_SAMPLES, hints.samples);
            glxWindowHint(GLX_DOUBLEBUFFER, hints.doubleBuffer);
            glxWindowHint(GLX_STEREO, hints.stereo);

            glxWindowHint(GLX_CLIENT_API, hints.clientApi == GlxClientApi::OpenGLES
                                              ? GLX_OPENGL_ES_API : GLX_OPENGL_API);
            glxWindowHint(GLX_CONTEXT_CREATION_API, hints.contextApi == GlxContextApi::EGL
                                                        ? GLX_EGL_CONTEXT_API : GLX_NATIVE_CONTEXT_API);
            glxWindowHint(GLX_CONTEXT_VERSION_MAJOR, major);
            glxWindowHint(GLX_CONTEXT_VERSION_MINOR, minor);
            glxWindowHint(GLX_OPENGL_PROFILE, hints.profile == GlxProfile::Compatibility
                                                  ? GLX_OPENGL_COMPAT_PROFILE : GLX_OPENGL_CORE_PROFILE);
            glxWindowHint(GLX_OPENGL_FORWARD_COMPAT, hints.forwardCompatible);
            glxWindowHint(GLX_OPENGL_DEBUG_CONTEXT, debug);
            glxWindowHint(GLX_CONTEXT_ROBUSTNESS, hints.robustness < 0
                                                      ? GLX_NO_ROBUSTNESS : hints.robustness);
            glxWindowHint(GLX_CONTEXT_RELEASE_BEHAVIOR, hints.releaseBehavior < 0
                                                            ? GLX_ANY_RELEASE_BEHAVIOR
                                                            : hints.releaseBehavior);
            glxWindowHint(GLX_CONTEXT_NO_ERROR, hints.noError);
        }

        // Höchste angebotene Version ermitteln. Ohne explizite Version in den
        // Hints wird von oben nach unten probiert.
        std::expected<GlVersion, std::string> detectVersion(const GlxInitHints& hints)
        {
            constexpr std::array<GlVersion, 8> coreCandidates{{
                {4, 6}, {4, 5}, {4, 4}, {4, 3}, {4, 2}, {4, 1}, {4, 0}, {3, 3}
            }};
            constexpr std::array<GlVersion, 12> compatCandidates{{
                {4, 6}, {4, 5}, {4, 4}, {4, 3}, {4, 2}, {4, 1}, {4, 0},
                {3, 3}, {3, 2}, {3, 1}, {3, 0}, {2, 1}
            }};
            const std::span<const GlVersion> candidates =
                hints.profile == GlxProfile::Compatibility
                    ? std::span<const GlVersion>(compatCandidates)
                    : std::span<const GlVersion>(coreCandidates);

            for (const GlVersion candidate : candidates)
            {
                applyHints(hints, false, candidate.major, candidate.minor, false);

                GLXwindow* const probe = glxCreateWindow(16, 16, "GLX probe", nullptr, nullptr);
                if (!probe)
                    continue;

                glxMakeContextCurrent(probe);
                const int loaded = gladLoadGL(reinterpret_cast<GLADloadfunc>(glxGetProcAddress));
                if (!loaded)
                {
                    glxMakeContextCurrent(nullptr);
                    glxDestroyWindow(probe);
                    return std::unexpected("glad konnte den OpenGL-Loader nicht binden");
                }

                GLint major = 0;
                GLint minor = 0;
                const char* const versionText =
                    reinterpret_cast<const char*>(glGetString(GL_VERSION));
                if (!versionText || std::sscanf(versionText, "%d.%d", &major, &minor) != 2)
                {
                    glGetIntegerv(GL_MAJOR_VERSION, &major);
                    glGetIntegerv(GL_MINOR_VERSION, &minor);
                }
                glxMakeContextCurrent(nullptr);
                glxDestroyWindow(probe);

                if (major > 0)
                {
                    LOG_DEBUG("glx", "Probe {}.{} lieferte OpenGL {}.{}",
                              candidate.major, candidate.minor, major, minor);
                    return GlVersion{major, minor};
                }
            }

            return std::unexpected("Kein passender OpenGL-Context verfügbar");
        }

        GLXwindow* createWindow(const GlxInitHints& hints, const GlVersion version,
                                const bool debug)
        {
            applyHints(hints, hints.visible, version.major, version.minor, debug);
            return glxCreateWindow(hints.width, hints.height, hints.title.c_str(),
                                   nullptr, nullptr);
        }
    }

    std::expected<bool, std::string> InitGLX(const GlxInitHints& hints)
    {
        if (runtimePtr() && runtimePtr()->window)
        {
            LOG_WARN("glx", "InitGLX() erneut aufgerufen; vorhandenes Fenster bleibt aktiv");
            return true;
        }

        glxSetErrorCallback(errorCallback);

        if (!glxInit())
            return std::unexpected("glxInit() fehlgeschlagen");

        InitAudioDevice();

        if (!runtimePtr())
            runtimePtr() = new GlxRuntime;
        auto& state = *runtimePtr();
        state.initialized = true;

        std::expected<GlVersion, std::string> version;
        if (hints.majorVersion > 0)
            version = GlVersion{hints.majorVersion, hints.minorVersion};
        else
            version = detectVersion(hints);
        if (!version)
        {
            auto message = std::move(version.error());
            shutdown(state, false);
            return std::unexpected(std::move(message));
        }

        GLXwindow* window = createWindow(hints, *version, hints.debugContext);
#ifndef NDEBUG
        if (!window && hints.debugContext)
        {
            LOG_WARN("glx", "Debug-Context nicht verfügbar, erneut ohne Debug-Flag");
            window = createWindow(hints, *version, false);
        }
#endif
        if (!window)
        {
            shutdown(state, false);
            return std::unexpected("GLX-Fenster konnte nicht erzeugt werden");
        }
        state.window = window;
        glxSetFramebufferSizeCallback(window, framebufferSizeCallback);
        resizedFlag() = false;
        applySizeLimits(window);

        glxMakeContextCurrent(window);
        if (!gladLoadGL(reinterpret_cast<GLADloadfunc>(glxGetProcAddress)))
        {
            shutdown(state, false);
            return std::unexpected("gladLoadGL() fehlgeschlagen");
        }

#ifndef NDEBUG
        if (glDebugMessageCallback)
        {
            glEnable(GL_DEBUG_OUTPUT);
            glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
            glDebugMessageCallback(debugCallback, nullptr);
            glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE,
                                  GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
            LOG_DEBUG("glx", "OpenGL-Debug-Callback aktiv");
        }
        else
        {
            LOG_WARN("glx", "OpenGL-Debug-Callback nicht verfügbar");
        }
#endif

        const char* const renderer = reinterpret_cast<const char*>(glGetString(GL_VERSION));
        LOG_INFO("glx", "GLX initialisiert: OpenGL {}.{} ({})",
                 version->major, version->minor, renderer ? renderer : "unbekannt");

        // Erst hier registrieren: Wayland/EGL legen während der Fenster- und
        // Context-Erzeugung ihre eigenen atexit-Handler an. Unser Handler muss
        // zuletzt registriert sein, damit er beim Exit zuerst läuft.
        if (!cleanupRegistered())
        {
            if (std::atexit(cleanupAtExit) != 0)
                LOG_WARN("glx", "atexit-Registrierung fehlgeschlagen");
            else
                cleanupRegistered() = true;
        }
        return true;
    }

    GLXwindow* GetGlxWindow() noexcept
    {
        const GlxRuntime* const state = runtimePtr();
        return state ? state->window : nullptr;
    }

    bool WindowShouldClose()
    {
        GLXwindow* const window = GetGlxWindow();
        return window &&
               (glxWindowShouldClose(window) || glxGetKey(window, GLX_KEY_ESCAPE) == GLX_PRESS);
    }

    bool IsWindowReady()
    {
        return GetGlxWindow() != nullptr && glxGetCurrentContext() != nullptr;
    }

    bool IsWindowFullscreen()
    {
        GLXwindow* const window = GetGlxWindow();
        return window && glxGetWindowMonitor(window) != nullptr;
    }

    bool IsWindowHidden()
    {
        GLXwindow* const window = GetGlxWindow();
        return window && glxGetWindowAttrib(window, GLX_VISIBLE) == GLX_FALSE;
    }

    bool IsWindowMinimized()
    {
        GLXwindow* const window = GetGlxWindow();
        return window && glxGetWindowAttrib(window, GLX_ICONIFIED);
    }

    bool IsWindowMaximized()
    {
        GLXwindow* const window = GetGlxWindow();
        return window && glxGetWindowAttrib(window, GLX_MAXIMIZED);
    }

    bool IsWindowFocused()
    {
        GLXwindow* const window = GetGlxWindow();
        return window && glxGetWindowAttrib(window, GLX_FOCUSED);
    }

    bool IsWindowResized()
    {
        const bool resized = resizedFlag();
        resizedFlag() = false;
        return resized;
    }

    void ToggleFullscreen()
    {
        GLXwindow* const window = GetGlxWindow();
        if (!window)
            return;

        GLXmonitor* monitor = glxGetWindowMonitor(window);
        if (monitor)
        {
            const auto& rect = savedWindow();
            glxSetWindowMonitor(window, nullptr, rect.x, rect.y,
                                rect.width, rect.height, 0);
            return;
        }

        auto& rect = savedWindow();
        glxGetWindowPos(window, &rect.x, &rect.y);
        glxGetWindowSize(window, &rect.width, &rect.height);
        rect.valid = true;

        monitor = currentMonitor(window);
        const GLXvidmode* const mode = glxGetVideoMode(monitor);
        if (!mode)
            return;
        glxSetWindowMonitor(window, monitor, 0, 0,
                            mode->width, mode->height, mode->refreshRate);
    }

    void ToggleBorderlessWindowed()
    {
        GLXwindow* const window = GetGlxWindow();
        if (!window)
            return;

        auto& rect = borderlessWindow();
        if (glxGetWindowAttrib(window, GLX_DECORATED))
        {
            glxGetWindowPos(window, &rect.x, &rect.y);
            glxGetWindowSize(window, &rect.width, &rect.height);
            rect.valid = true;

            int x = 0, y = 0, width = 0, height = 0;
            glxGetMonitorWorkarea(currentMonitor(window), &x, &y, &width, &height);
            glxSetWindowMonitor(window, nullptr, x, y, width, height, 0);
            glxSetWindowAttrib(window, GLX_DECORATED, GLX_FALSE);
        }
        else
        {
            if (rect.valid)
                glxSetWindowMonitor(window, nullptr, rect.x, rect.y,
                                    rect.width, rect.height, 0);
            glxSetWindowAttrib(window, GLX_DECORATED, GLX_TRUE);
        }
    }

    void MaximizeWindow()
    {
        if (GLXwindow* const window = GetGlxWindow())
            glxMaximizeWindow(window);
    }

    void MinimizeWindow()
    {
        if (GLXwindow* const window = GetGlxWindow())
            glxIconifyWindow(window);
    }

    void RestoreWindow()
    {
        if (GLXwindow* const window = GetGlxWindow())
            glxRestoreWindow(window);
    }

    void SetWindowTitle(const char* const title)
    {
        if (GLXwindow* const window = GetGlxWindow())
            glxSetWindowTitle(window, title ? title : "");
    }

    void SetWindowPosition(const i32 x, const i32 y)
    {
        if (GLXwindow* const window = GetGlxWindow())
            glxSetWindowPos(window, x, y);
    }

    void SetWindowMonitor(const i32 monitor)
    {
        GLXwindow* const window = GetGlxWindow();
        if (!window)
            return;
        if (monitor < 0)
        {
            glxSetWindowMonitor(window, nullptr, 100, 100, 800, 600, 0);
            return;
        }
        GLXmonitor* const target = findMonitor(monitor);
        const GLXvidmode* const mode = target ? glxGetVideoMode(target) : nullptr;
        if (!mode)
            return;
        glxSetWindowMonitor(window, target, 0, 0, mode->width, mode->height,
                            mode->refreshRate);
    }

    void SetWindowMinSize(const i32 width, const i32 height)
    {
        sizeLimits().minWidth = width;
        sizeLimits().minHeight = height;
        applySizeLimits(GetGlxWindow());
    }

    void SetWindowMaxSize(const i32 width, const i32 height)
    {
        sizeLimits().maxWidth = width;
        sizeLimits().maxHeight = height;
        applySizeLimits(GetGlxWindow());
    }

    void SetWindowSize(const i32 width, const i32 height)
    {
        if (GLXwindow* const window = GetGlxWindow())
            glxSetWindowSize(window, width, height);
    }

    void SetWindowOpacity(const f32 opacity)
    {
        if (GLXwindow* const window = GetGlxWindow())
            glxSetWindowOpacity(window, std::clamp(opacity, 0.f, 1.f));
    }

    void SetWindowFocused()
    {
        if (GLXwindow* const window = GetGlxWindow())
            glxFocusWindow(window);
    }

    void CenterWindow()
    {
        GLXwindow* const window = GetGlxWindow();
        if (!window)
            return;

        // Wayland vergibt Fensterpositionen selbst; ein SetWindowPos würde
        // einen Plattformfehler erzeugen. Einmalig warnen, nichts tun.
        if (glxGetPlatform() == GLX_PLATFORM_WAYLAND)
        {
            static bool warned = false;
            if (!warned)
            {
                warned = true;
                LOG_WARN("glx", "Wayland unterstützt keine Fensterposition; CenterWindow() übersprungen");
            }
            return;
        }

        int width = 0;
        int height = 0;
        glxGetWindowSize(window, &width, &height);

        int monitorX = 0;
        int monitorY = 0;
        int monitorWidth = 0;
        int monitorHeight = 0;
        glxGetMonitorWorkarea(currentMonitor(window), &monitorX, &monitorY,
                              &monitorWidth, &monitorHeight);

        glxSetWindowPos(window,
                        monitorX + (monitorWidth - width) / 2,
                        monitorY + (monitorHeight - height) / 2);
    }

    i32 GetScreenWidth()
    {
        GLXwindow* const window = GetGlxWindow();
        int width = 0;
        int height = 0;
        if (window)
            glxGetWindowSize(window, &width, &height);
        return width;
    }

    i32 GetScreenHeight()
    {
        GLXwindow* const window = GetGlxWindow();
        int width = 0;
        int height = 0;
        if (window)
            glxGetWindowSize(window, &width, &height);
        return height;
    }

    i32 GetRenderWidth()
    {
        GLXwindow* const window = GetGlxWindow();
        int width = 0;
        int height = 0;
        if (window)
            glxGetFramebufferSize(window, &width, &height);
        return width;
    }

    i32 GetRenderHeight()
    {
        GLXwindow* const window = GetGlxWindow();
        int width = 0;
        int height = 0;
        if (window)
            glxGetFramebufferSize(window, &width, &height);
        return height;
    }

    i32 GetMonitorCount()
    {
        if (!GetGlxWindow())
            return 0;
        int count = 0;
        glxGetMonitors(&count);
        return count;
    }

    i32 GetCurrentMonitor()
    {
        GLXwindow* const window = GetGlxWindow();
        if (!window)
            return 0;
        int count = 0;
        GLXmonitor* const* const monitors = glxGetMonitors(&count);
        const GLXmonitor* const target = currentMonitor(window);
        for (int i = 0;  monitors && i < count;  i++)
        {
            if (monitors[i] == target)
                return i;
        }
        return 0;
    }

    ivec2 GetMonitorPosition(const i32 monitor)
    {
        GLXmonitor* const target = findMonitor(monitor);
        int x = 0;
        int y = 0;
        if (target)
            glxGetMonitorPos(target, &x, &y);
        return {x, y};
    }

    i32 GetMonitorWidth(const i32 monitor)
    {
        GLXmonitor* const target = findMonitor(monitor);
        const GLXvidmode* const mode = target ? glxGetVideoMode(target) : nullptr;
        return mode ? mode->width : 0;
    }

    i32 GetMonitorHeight(const i32 monitor)
    {
        GLXmonitor* const target = findMonitor(monitor);
        const GLXvidmode* const mode = target ? glxGetVideoMode(target) : nullptr;
        return mode ? mode->height : 0;
    }

    i32 GetMonitorPhysicalWidth(const i32 monitor)
    {
        GLXmonitor* const target = findMonitor(monitor);
        int width = 0;
        int height = 0;
        if (target)
            glxGetMonitorPhysicalSize(target, &width, &height);
        return width;
    }

    i32 GetMonitorPhysicalHeight(const i32 monitor)
    {
        GLXmonitor* const target = findMonitor(monitor);
        int width = 0;
        int height = 0;
        if (target)
            glxGetMonitorPhysicalSize(target, &width, &height);
        return height;
    }

    i32 GetMonitorRefreshRate(const i32 monitor)
    {
        GLXmonitor* const target = findMonitor(monitor);
        const GLXvidmode* const mode = target ? glxGetVideoMode(target) : nullptr;
        return mode ? mode->refreshRate : 0;
    }

    ivec2 GetWindowPosition()
    {
        GLXwindow* const window = GetGlxWindow();
        int x = 0;
        int y = 0;
        if (window)
            glxGetWindowPos(window, &x, &y);
        return {x, y};
    }

    ivec2 GetWindowScaleDPI()
    {
        GLXwindow* const window = GetGlxWindow();
        f32 x = 1.f;
        f32 y = 1.f;
        if (window)
            glxGetWindowContentScale(window, &x, &y);
        return {static_cast<i32>(x + 0.5f), static_cast<i32>(y + 0.5f)};
    }

    std::string GetMonitorName(const i32 monitor)
    {
        GLXmonitor* const target = findMonitor(monitor);
        const char* const name = target ? glxGetMonitorName(target) : nullptr;
        return name ? std::string(name) : std::string();
    }

    void SetClipboardText(const std::string& text)
    {
        if (GLXwindow* const window = GetGlxWindow())
            glxSetClipboardString(window, text.c_str());
    }

    std::string GetClipboardText()
    {
        GLXwindow* const window = GetGlxWindow();
        const char* const text = window ? glxGetClipboardString(window) : nullptr;
        return text ? std::string(text) : std::string();
    }
}
