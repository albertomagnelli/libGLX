//
// C++-Initialisierungsschicht: GLX-Fehler-Callback, Versionserkennung,
// Fenster/Context, glad und optionaler OpenGL-Debug-Callback.
//
#include "GLX/Glx.hpp"
#include "GLX/Logger.hpp"
#include <GLX/Audio.hpp>
#include <GLX/Font.hpp>
#include <GLX/Shader.hpp>
#include <GLX/Texture.hpp>
#define GLX_INCLUDE_NONE
#include "GLX/backend/glx.h"
#include <glad/gl.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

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

        struct InputCache
        {
            GlxInputState state{};
            ivec2 lastMouse{};
            ivec2 scrollAccum{};
            ivec2 mouseOffset{0, 0};
            f32 mouseScaleX{1.f};
            f32 mouseScaleY{1.f};
            std::deque<i32> keyPressedQueue;
            std::deque<i32> charPressedQueue;
            i32 lastGamepadButton{-1};
            i32 exitKey{GLX_KEY_ESCAPE};
            std::array<GLXcursor*, 11> cursors{};
            bool firstFrame{true};
        };

        InputCache& inputCache()
        {
            static InputCache cache;
            return cache;
        }

        void destroyCursors()
        {
            auto& cursors = inputCache().cursors;
            for (GLXcursor* cursor : cursors)
            {
                if (cursor)
                    glxDestroyCursor(cursor);
                cursor = nullptr;
            }
        }

        // FPS overlay: one shared default font and one tiny text shader.
        struct FpsOverlay
        {
            std::unique_ptr<Font> font;
            std::unique_ptr<Texture2d> atlas;
            std::unique_ptr<Shader> shader;
            GLuint vao{0};
            GLuint vbo{0};
            bool ready{false};
            std::size_t frames{0};
            double elapsed{0.0};
            f32 fps{0.f};
            std::chrono::steady_clock::time_point last{};
        };

        struct FrameTimer
        {
            std::chrono::steady_clock::time_point start{};
            bool running{false};
            f32 seconds{0.f};
        };

        FrameTimer& frameTimer()
        {
            static FrameTimer timer;
            return timer;
        }

        FpsOverlay& fpsOverlay()
        {
            static FpsOverlay overlay;
            return overlay;
        }

        void destroyFpsOverlay()
        {
            FpsOverlay& overlay = fpsOverlay();
            if (overlay.vbo)
                glDeleteBuffers(1, &overlay.vbo);
            if (overlay.vao)
                glDeleteVertexArrays(1, &overlay.vao);
            overlay.vbo = 0;
            overlay.vao = 0;
            overlay.ready = false;
            // Font, atlas and shader are static objects; let the C++ runtime
            // destroy them after the GL objects above have been released.
        }

        void scrollCallback(GLXwindow*, double xOffset, double yOffset)
        {
            InputCache& cache = inputCache();
            cache.scrollAccum.x += static_cast<i32>(xOffset);
            cache.scrollAccum.y += static_cast<i32>(yOffset);
        }

        void keyCallback(GLXwindow*, int key, int, int action, int)
        {
            InputCache& cache = inputCache();
            if (key < 0 || static_cast<std::size_t>(key) >= kKeyCount)
                return;
            if (action == GLX_PRESS)
                cache.keyPressedQueue.push_back(key);
            else if (action == GLX_REPEAT)
                cache.state.keysRepeat[static_cast<std::size_t>(key)] = 1;
        }

        void charCallback(GLXwindow*, unsigned int codepoint)
        {
            inputCache().charPressedQueue.push_back(static_cast<i32>(codepoint));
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

        void shutdown(GlxRuntime& state, const bool log);
        void destroyCursors();
        void destroyFpsOverlay();

        void shutdown(GlxRuntime& state, const bool log)
        {
            CloseAudioDevice();
            destroyFpsOverlay();
            destroyCursors();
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
        glxSetScrollCallback(window, scrollCallback);
        glxSetKeyCallback(window, keyCallback);
        glxSetCharCallback(window, charCallback);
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
        if (!window)
            return false;
        const i32 exitKey = inputCache().exitKey;
        return glxWindowShouldClose(window) || (exitKey > 0 && IsKeyPressed(exitKey));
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

    static_assert(kKeyCount > GLX_KEY_LAST);
    static_assert(kMouseButtonCount > GLX_MOUSE_BUTTON_LAST);
    static_assert(kJoystickCount > GLX_JOYSTICK_LAST);
    static_assert(kGamepadButtonCount == GLX_GAMEPAD_BUTTON_LAST + 1);
    static_assert(kGamepadAxisCount == GLX_GAMEPAD_AXIS_LAST + 1);

    void EndFrame()
    {
        GLXwindow* const window = GetGlxWindow();
        if (!window)
            return;

        glxSwapBuffers(window);

        FrameTimer& timer = frameTimer();
        if (timer.running)
        {
            timer.seconds = std::chrono::duration<f32>(
                std::chrono::steady_clock::now() - timer.start).count();
            timer.running = false;
        }
    }

    f32 GetFrameTime() noexcept
    {
        return frameTimer().seconds;
    }

    void BeginFrame()
    {
        GLXwindow* const window = GetGlxWindow();
        if (!window)
            return;

        FrameTimer& timer = frameTimer();
        timer.start = std::chrono::steady_clock::now();
        timer.running = true;

        // Ein Poll pro Frame, wie in raylibs PollInputEvents().
        glxPollEvents();

        InputCache& cache = inputCache();
        GlxInputState& state = cache.state;
        cache.lastGamepadButton = -1;

        for (std::size_t i = 0;  i < kKeyCount;  i++)
        {
            state.keysPrevious[i] = state.keys[i];
            state.keysRepeat[i] = 0;
        }
        for (std::size_t i = 0;  i < kKeyCount;  i++)
        {
            // GLX-Tasten: Nur druckbare Zeichen ab 32 und benannte Tasten
            // darüber; 0 (Unknown) und 1..31 sind nicht abfragbar.
            const bool validKey = i >= 32;
            const int value = validKey && i <= static_cast<std::size_t>(GLX_KEY_LAST)
                                  ? glxGetKey(window, static_cast<int>(i)) : GLX_RELEASE;
            state.keys[i] = (value == GLX_PRESS || value == GLX_REPEAT) ? 1 : 0;
            state.keysPressed[i] = state.keys[i] && !state.keysPrevious[i] ? 1 : 0;
            state.keysReleased[i] = !state.keys[i] && state.keysPrevious[i] ? 1 : 0;
        }

        for (std::size_t i = 0;  i < kMouseButtonCount;  i++)
            state.mouseButtonsPrevious[i] = state.mouseButtons[i];
        for (std::size_t i = 0;  i < kMouseButtonCount;  i++)
        {
            const int value = i <= static_cast<std::size_t>(GLX_MOUSE_BUTTON_LAST)
                                  ? glxGetMouseButton(window, static_cast<int>(i)) : GLX_RELEASE;
            state.mouseButtons[i] = value == GLX_PRESS ? 1 : 0;
            state.mouseButtonsPressed[i] = state.mouseButtons[i] && !state.mouseButtonsPrevious[i] ? 1 : 0;
            state.mouseButtonsReleased[i] = !state.mouseButtons[i] && state.mouseButtonsPrevious[i] ? 1 : 0;
        }

        double mouseX = 0.0;
        double mouseY = 0.0;
        glxGetCursorPos(window, &mouseX, &mouseY);
        const ivec2 mouse{
            static_cast<i32>((mouseX - cache.mouseOffset.x) * cache.mouseScaleX),
            static_cast<i32>((mouseY - cache.mouseOffset.y) * cache.mouseScaleY)};
        if (cache.firstFrame)
        {
            cache.lastMouse = mouse;
            cache.firstFrame = false;
        }
        state.mousePosition = mouse;
        state.mouseDelta = mouse - cache.lastMouse;
        cache.lastMouse = mouse;
        state.mouseScroll = cache.scrollAccum;
        cache.scrollAccum = ivec2{0, 0};

        for (int jid = 0;  jid < static_cast<int>(kJoystickCount);  jid++)
        {
            auto& connected = state.joystickConnected[static_cast<std::size_t>(jid)];
            auto& padConnected = state.gamepadConnected[static_cast<std::size_t>(jid)];
            auto& padButtons = state.gamepadButtons[static_cast<std::size_t>(jid)];
            auto& padPrevious = state.gamepadButtonsPrevious[static_cast<std::size_t>(jid)];
            auto& padPressed = state.gamepadButtonsPressed[static_cast<std::size_t>(jid)];
            auto& padReleased = state.gamepadButtonsReleased[static_cast<std::size_t>(jid)];
            auto& padAxes = state.gamepadAxes[static_cast<std::size_t>(jid)];

            connected = glxJoystickPresent(jid) ? 1 : 0;
            if (!connected)
            {
                padConnected = 0;
                padButtons.fill(0);
                padPrevious.fill(0);
                padPressed.fill(0);
                padReleased.fill(0);
                padAxes.fill(0.f);
                state.joystickAxes[static_cast<std::size_t>(jid)].fill(0.f);
                state.joystickButtons[static_cast<std::size_t>(jid)].fill(0);
                state.joystickHats[static_cast<std::size_t>(jid)].fill(0);
                continue;
            }

            int count = 0;
            const float* axes = glxGetJoystickAxes(jid, &count);
            for (int i = 0;  axes && i < count && i < static_cast<int>(kJoystickAxisCount);  i++)
                state.joystickAxes[static_cast<std::size_t>(jid)][static_cast<std::size_t>(i)] = axes[i];

            count = 0;
            const unsigned char* buttons = glxGetJoystickButtons(jid, &count);
            for (int i = 0;  buttons && i < count && i < 32;  i++)
                state.joystickButtons[static_cast<std::size_t>(jid)][static_cast<std::size_t>(i)] = buttons[i];

            count = 0;
            const unsigned char* hats = glxGetJoystickHats(jid, &count);
            for (int i = 0;  hats && i < count && i < static_cast<int>(kJoystickHatCount);  i++)
                state.joystickHats[static_cast<std::size_t>(jid)][static_cast<std::size_t>(i)] = hats[i];

            padConnected = glxJoystickIsGamepad(jid) ? 1 : 0;
            GLXgamepadstate pad{};
            if (!padConnected || !glxGetGamepadState(jid, &pad))
            {
                padButtons.fill(0);
                padPrevious.fill(0);
                padPressed.fill(0);
                padReleased.fill(0);
                padAxes.fill(0.f);
                continue;
            }

            for (std::size_t b = 0;  b < kGamepadButtonCount;  b++)
            {
                padPrevious[b] = padButtons[b];
                padButtons[b] = pad.buttons[b] == GLX_PRESS ? 1 : 0;
                padPressed[b] = padButtons[b] && !padPrevious[b] ? 1 : 0;
                padReleased[b] = !padButtons[b] && padPrevious[b] ? 1 : 0;
                if (padPressed[b])
                    cache.lastGamepadButton = static_cast<i32>(b);
            }
            for (std::size_t a = 0;  a < kGamepadAxisCount;  a++)
                padAxes[a] = pad.axes[a];
        }
    }

    const GlxInputState& GetInputState() noexcept
    {
        return inputCache().state;
    }

    bool IsKeyDown(const i32 key)
    {
        return key >= 0 && static_cast<std::size_t>(key) < kKeyCount &&
               GetInputState().keys[static_cast<std::size_t>(key)] != 0;
    }

    bool IsKeyPressed(const i32 key)
    {
        return key >= 0 && static_cast<std::size_t>(key) < kKeyCount &&
               GetInputState().keysPressed[static_cast<std::size_t>(key)] != 0;
    }

    bool IsKeyReleased(const i32 key)
    {
        return key >= 0 && static_cast<std::size_t>(key) < kKeyCount &&
               GetInputState().keysReleased[static_cast<std::size_t>(key)] != 0;
    }

    bool IsMouseButtonDown(const i32 button)
    {
        return button >= 0 && static_cast<std::size_t>(button) < kMouseButtonCount &&
               GetInputState().mouseButtons[static_cast<std::size_t>(button)] != 0;
    }

    bool IsMouseButtonPressed(const i32 button)
    {
        return button >= 0 && static_cast<std::size_t>(button) < kMouseButtonCount &&
               GetInputState().mouseButtonsPressed[static_cast<std::size_t>(button)] != 0;
    }

    bool IsMouseButtonReleased(const i32 button)
    {
        return button >= 0 && static_cast<std::size_t>(button) < kMouseButtonCount &&
               GetInputState().mouseButtonsReleased[static_cast<std::size_t>(button)] != 0;
    }

    ivec2 GetMousePosition() { return GetInputState().mousePosition; }
    ivec2 GetMouseDelta() { return GetInputState().mouseDelta; }
    ivec2 GetMouseScroll() noexcept { return GetInputState().mouseScroll; }

    bool IsGamepadButtonDown(const i32 jid, const i32 button)
    {
        return jid >= 0 && jid < static_cast<i32>(kJoystickCount) && button >= 0 &&
               button < static_cast<i32>(kGamepadButtonCount) &&
               GetInputState().gamepadButtons[static_cast<std::size_t>(jid)][static_cast<std::size_t>(button)] != 0;
    }

    bool IsGamepadButtonPressed(const i32 jid, const i32 button)
    {
        return jid >= 0 && jid < static_cast<i32>(kJoystickCount) && button >= 0 &&
               button < static_cast<i32>(kGamepadButtonCount) &&
               GetInputState().gamepadButtonsPressed[static_cast<std::size_t>(jid)][static_cast<std::size_t>(button)] != 0;
    }

    bool IsGamepadButtonReleased(const i32 jid, const i32 button)
    {
        return jid >= 0 && jid < static_cast<i32>(kJoystickCount) && button >= 0 &&
               button < static_cast<i32>(kGamepadButtonCount) &&
               GetInputState().gamepadButtonsReleased[static_cast<std::size_t>(jid)][static_cast<std::size_t>(button)] != 0;
    }

    f32 GetGamepadAxis(const i32 jid, const i32 axis) noexcept
    {
        if (jid < 0 || jid >= static_cast<i32>(kJoystickCount) ||
            axis < 0 || axis >= static_cast<i32>(kGamepadAxisCount))
            return 0.f;
        return GetInputState().gamepadAxes[static_cast<std::size_t>(jid)][static_cast<std::size_t>(axis)];
    }

    bool IsJoystickConnected(const i32 jid) noexcept
    {
        return jid >= 0 && jid < static_cast<i32>(kJoystickCount) &&
               GetInputState().joystickConnected[static_cast<std::size_t>(jid)] != 0;
    }

    bool IsGamepadConnected(const i32 jid) noexcept
    {
        return jid >= 0 && jid < static_cast<i32>(kJoystickCount) &&
               GetInputState().gamepadConnected[static_cast<std::size_t>(jid)] != 0;
    }

    // --- Raylib-kompatible Input-Helfer -------------------------------------

    bool IsKeyPressedRepeat(const i32 key)
    {
        return key >= 32 && static_cast<std::size_t>(key) < kKeyCount &&
               GetInputState().keysRepeat[static_cast<std::size_t>(key)] != 0;
    }

    bool IsKeyUp(const i32 key)
    {
        return !IsKeyDown(key);
    }

    i32 GetKeyPressed()
    {
        auto& queue = inputCache().keyPressedQueue;
        if (queue.empty())
            return 0;
        const i32 key = queue.front();
        queue.pop_front();
        return key;
    }

    i32 GetCharPressed()
    {
        auto& queue = inputCache().charPressedQueue;
        if (queue.empty())
            return 0;
        const i32 codepoint = queue.front();
        queue.pop_front();
        return codepoint;
    }

    const char* GetKeyName(const i32 key)
    {
        GLXwindow* const window = GetGlxWindow();
        if (!window || key < 0)
            return "";
        const char* const name = glxGetKeyName(key, glxGetKeyScancode(key));
        return name ? name : "";
    }

    void SetExitKey(const i32 key)
    {
        inputCache().exitKey = key;
    }

    bool IsGamepadAvailable(const i32 gamepad)
    {
        return gamepad >= 0 && gamepad < static_cast<i32>(kJoystickCount) &&
               glxJoystickIsGamepad(gamepad) != 0;
    }

    const char* GetGamepadName(const i32 gamepad)
    {
        if (gamepad < 0 || gamepad >= static_cast<i32>(kJoystickCount))
            return "";
        const char* const name = glxGetJoystickName(gamepad);
        return name ? name : "";
    }

    bool IsGamepadButtonUp(const i32 gamepad, const i32 button)
    {
        return !IsGamepadButtonDown(gamepad, button);
    }

    i32 GetGamepadButtonPressed()
    {
        return inputCache().lastGamepadButton;
    }

    i32 GetGamepadAxisCount(const i32 gamepad)
    {
        if (gamepad < 0 || gamepad >= static_cast<i32>(kJoystickCount))
            return 0;
        int count = 0;
        glxGetJoystickAxes(gamepad, &count);
        return count;
    }

    f32 GetGamepadAxisMovement(const i32 gamepad, const i32 axis)
    {
        return GetGamepadAxis(gamepad, axis);
    }

    i32 SetGamepadMappings(const char* mappings)
    {
        return mappings ? glxUpdateGamepadMappings(mappings) : glxGamepadDatabaseLoad(nullptr);
    }

    void SetGamepadVibration(const i32 gamepad, const f32 leftMotor,
                             const f32 rightMotor, const f32 duration)
    {
        if (gamepad >= 0 && gamepad < static_cast<i32>(kJoystickCount) && duration > 0.f)
            glxJoystickRumble(gamepad, leftMotor, rightMotor, duration * 1000.f);
    }

    bool IsMouseButtonUp(const i32 button)
    {
        return !IsMouseButtonDown(button);
    }

    i32 GetMouseX()
    {
        return GetMousePosition().x;
    }

    i32 GetMouseY()
    {
        return GetMousePosition().y;
    }

    void SetMousePosition(const i32 x, const i32 y)
    {
        if (GLXwindow* const window = GetGlxWindow())
            glxSetCursorPos(window, static_cast<double>(x), static_cast<double>(y));
    }

    void SetMouseOffset(const i32 offsetX, const i32 offsetY)
    {
        InputCache& cache = inputCache();
        cache.mouseOffset = ivec2{offsetX, offsetY};
    }

    void SetMouseScale(const f32 scaleX, const f32 scaleY)
    {
        InputCache& cache = inputCache();
        cache.mouseScaleX = scaleX;
        cache.mouseScaleY = scaleY;
    }

    f32 GetMouseWheelMove()
    {
        const ivec2 scroll = GetMouseScroll();
        return std::abs(scroll.x) > std::abs(scroll.y)
                   ? static_cast<f32>(scroll.x) : static_cast<f32>(scroll.y);
    }

    ivec2 GetMouseWheelMoveV()
    {
        return GetMouseScroll();
    }

    void SetMouseCursor(const i32 cursor)
    {
        GLXwindow* const window = GetGlxWindow();
        if (!window || cursor < 0 || cursor > 10)
            return;

        GLXcursor* target = nullptr;
        if (cursor > 0)
        {
            static constexpr std::array<int, 10> kShapes{{
                GLX_ARROW_CURSOR, GLX_IBEAM_CURSOR, GLX_CROSSHAIR_CURSOR,
                GLX_POINTING_HAND_CURSOR, GLX_RESIZE_EW_CURSOR, GLX_RESIZE_NS_CURSOR,
                GLX_RESIZE_NWSE_CURSOR, GLX_RESIZE_NESW_CURSOR,
                GLX_RESIZE_ALL_CURSOR, GLX_NOT_ALLOWED_CURSOR
            }};
            GLXcursor*& cached = inputCache().cursors[static_cast<std::size_t>(cursor)];
            if (!cached)
                cached = glxCreateStandardCursor(kShapes[static_cast<std::size_t>(cursor - 1)]);
            target = cached;
        }
        glxSetCursor(window, target);
    }
    namespace
    {
        struct FpsVertex
        {
            f32 x{0.f};
            f32 y{0.f};
            f32 u{0.f};
            f32 v{0.f};
        };

        constexpr const char* kFpsVertexSource = R"(#version 330 core
layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aUv;
uniform vec2 uResolution;
out vec2 vUv;
void main()
{
    vec2 ndc = aPosition / uResolution * 2.0 - 1.0;
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
    vUv = aUv;
}
)";

        constexpr const char* kFpsFragmentSource = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uAtlas;
uniform vec4 uColor;
out vec4 fragColor;
void main()
{
    fragColor = vec4(uColor.rgb, uColor.a * texture(uAtlas, vUv).r);
}
)";
    }  // namespace

    void DrawFPS(const GlxTextAlignH horizontal, const GlxTextAlignV vertical,
                 const Color color, const f32 size)
    {
        GLXwindow* const window = GetGlxWindow();
        if (!window)
            return;

        using Clock = std::chrono::steady_clock;
        FpsOverlay& overlay = fpsOverlay();
        const auto now = Clock::now();
        if (overlay.last.time_since_epoch().count() == 0)
            overlay.last = now;
        // Mit BeginFrame()/EndFrame() zählt die gemessene Frametime, sonst der
        // Abstand zwischen den Aufrufen.
        const double dt = GetFrameTime() > 0.f
                              ? GetFrameTime()
                              : std::chrono::duration<double>(now - overlay.last).count();
        overlay.last = now;
        if (dt > 0.0)
        {
            ++overlay.frames;
            overlay.elapsed += dt;
            if (overlay.elapsed >= 0.5)
            {
                overlay.fps = static_cast<f32>(overlay.frames / overlay.elapsed);
                overlay.frames = 0;
                overlay.elapsed = 0.0;
            }
        }

        if (!overlay.ready)
        {
            overlay.font = std::make_unique<Font>(Font::LoadDefault(17.f));
            if (!overlay.font->isValid())
                return;
            overlay.atlas = std::make_unique<Texture2d>(
                overlay.font->createTexture());
            overlay.shader = std::make_unique<Shader>(Shader::FromSources({
                {ShaderStage::Vertex, kFpsVertexSource, ".", "fps.vert"},
                {ShaderStage::Fragment, kFpsFragmentSource, ".", "fps.frag"}}));
            glCreateVertexArrays(1, &overlay.vao);
            glCreateBuffers(1, &overlay.vbo);
            glVertexArrayVertexBuffer(overlay.vao, 0, overlay.vbo, 0,
                                      static_cast<GLint>(sizeof(FpsVertex)));
            glEnableVertexArrayAttrib(overlay.vao, 0);
            glVertexArrayAttribFormat(overlay.vao, 0, 2, GL_FLOAT, GL_FALSE, 0);
            glVertexArrayAttribBinding(overlay.vao, 0, 0);
            glEnableVertexArrayAttrib(overlay.vao, 1);
            glVertexArrayAttribFormat(overlay.vao, 1, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(f32));
            glVertexArrayAttribBinding(overlay.vao, 1, 0);
            overlay.ready = true;
        }

        const i32 width = GetRenderWidth();
        const i32 height = GetRenderHeight();
        if (width <= 0 || height <= 0)
            return;

        const Font& font = *overlay.font;
        const f32 scale = size / std::max(1.f, font.getMetrics().size);
        const std::string text = std::format("FPS: {:.1f}", overlay.fps);

        f32 textWidth = 0.f;
        f32 minOffsetY = 0.f;
        f32 maxOffsetY = 0.f;
        u32 previous = 0;
        for (const char character : text)
        {
            const u32 codepoint = static_cast<u8>(character);
            textWidth += font.kerning(previous, codepoint) * scale;
            if (const FontBinaryGlyph* const glyph = font.getGlyph(codepoint))
            {
                textWidth += glyph->advance * scale;
                if (glyph->atlas.height > 0.f)
                {
                    const f32 top = -glyph->bearing.y * scale;
                    minOffsetY = std::min(minOffsetY, top);
                    maxOffsetY = std::max(maxOffsetY, top + glyph->atlas.height * scale);
                }
            }
            previous = codepoint;
        }
        const f32 textHeight = maxOffsetY - minOffsetY;
        const f32 margin = 10.f;
        f32 penX = horizontal == GlxTextAlignH::Left
                             ? margin
                             : (horizontal == GlxTextAlignH::Center
                                    ? (static_cast<f32>(width) - textWidth) * 0.5f
                                    : static_cast<f32>(width) - textWidth - margin);
        const f32 inkTop = vertical == GlxTextAlignV::Top
                               ? margin
                               : (vertical == GlxTextAlignV::Center
                                      ? (static_cast<f32>(height) - textHeight) * 0.5f
                                      : static_cast<f32>(height) - textHeight - margin);
        const f32 penY = inkTop - minOffsetY;

        const f32 atlasWidth = static_cast<f32>(font.getAtlas().getWidth());
        const f32 atlasHeight = static_cast<f32>(font.getAtlas().getHeight());
        std::vector<FpsVertex> vertices;
        vertices.reserve(text.size() * 6u);
        previous = 0;
        for (const char character : text)
        {
            const u32 codepoint = static_cast<u8>(character);
            penX += font.kerning(previous, codepoint) * scale;
            if (const FontBinaryGlyph* const glyph = font.getGlyph(codepoint))
            {
                if (glyph->atlas.width > 0.f && glyph->atlas.height > 0.f)
                {
                    const f32 x = penX + glyph->bearing.x * scale;
                    const f32 y = penY - glyph->bearing.y * scale;
                    const f32 w = glyph->atlas.width * scale;
                    const f32 h = glyph->atlas.height * scale;
                    const f32 u0 = glyph->atlas.x / atlasWidth;
                    const f32 v0 = glyph->atlas.y / atlasHeight;
                    const f32 u1 = (glyph->atlas.x + glyph->atlas.width) / atlasWidth;
                    const f32 v1 = (glyph->atlas.y + glyph->atlas.height) / atlasHeight;
                    vertices.push_back({x, y, u0, v0});
                    vertices.push_back({x, y + h, u0, v1});
                    vertices.push_back({x + w, y, u1, v0});
                    vertices.push_back({x + w, y, u1, v0});
                    vertices.push_back({x, y + h, u0, v1});
                    vertices.push_back({x + w, y + h, u1, v1});
                }
                penX += glyph->advance * scale;
            }
            previous = codepoint;
        }
        if (vertices.empty())
            return;

        glNamedBufferData(overlay.vbo, static_cast<GLsizeiptr>(vertices.size() * sizeof(FpsVertex)),
                          vertices.data(), GL_DYNAMIC_DRAW);

        const bool blendWasEnabled = glIsEnabled(GL_BLEND) != 0;
        const bool depthWasEnabled = glIsEnabled(GL_DEPTH_TEST) != 0;
        GLint srcRGB = GL_ONE;
        GLint dstRGB = GL_ZERO;
        GLint srcAlpha = GL_ONE;
        GLint dstAlpha = GL_ZERO;
        glGetIntegerv(GL_BLEND_SRC_RGB, &srcRGB);
        glGetIntegerv(GL_BLEND_DST_RGB, &dstRGB);
        glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
        glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_DEPTH_TEST);

        overlay.shader->use();
        overlay.shader->setUniform("uResolution",
                                  vec2{static_cast<f32>(width), static_cast<f32>(height)});
        overlay.shader->setUniform("uColor", color.toVec4());
        overlay.atlas->use(0);
        glBindVertexArray(overlay.vao);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size()));
        glBindVertexArray(0);
        Shader::Unbind();

        glBlendFuncSeparate(srcRGB, dstRGB, srcAlpha, dstAlpha);
        if (!blendWasEnabled)
            glDisable(GL_BLEND);
        if (depthWasEnabled)
            glEnable(GL_DEPTH_TEST);
    }

}  // namespace glx

GLXAPI void glxDrawFPS(void)
{
    glx::DrawFPS();
}
