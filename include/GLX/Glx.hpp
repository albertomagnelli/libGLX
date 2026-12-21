//
// C++-Initialisierungsschicht über der GLX-Backend-API.
//
#pragma once

#include "Types.hpp"

#include <expected>
#include <string>

struct GLXwindow;

namespace glx
{
    enum class GlxClientApi { OpenGL, OpenGLES };
    enum class GlxContextApi { Native, EGL };
    enum class GlxProfile { Core, Compatibility };

    // Fenster-/Context-Hints für InitGLX. -1 bedeutet GLX_DONT_CARE,
    // majorVersion/minorVersion = 0 automatisch ermitteln.
    struct GlxInitHints
    {
        // Fenster
        i32 width{800};
        i32 height{600};
        std::string title{"GLX"};
        bool visible{true};
        bool resizable{true};
        bool decorated{true};
        bool focused{true};
        bool autoIconify{true};
        bool centerCursor{true};
        bool floating{false};
        bool maximized{false};
        bool mousePassthrough{false};
        bool transparentFramebuffer{false};
        bool scaleToMonitor{false};
        bool setPosition{false};
        i32 x{0};
        i32 y{0};

        // Framebuffer
        i32 redBits{8};
        i32 greenBits{8};
        i32 blueBits{8};
        i32 alphaBits{8};
        i32 depthBits{24};
        i32 stencilBits{8};
        i32 accumRedBits{-1};
        i32 accumGreenBits{-1};
        i32 accumBlueBits{-1};
        i32 accumAlphaBits{-1};
        i32 auxBuffers{-1};
        i32 samples{0};
        bool doubleBuffer{true};
        bool stereo{false};

        // Kontext
        GlxClientApi clientApi{GlxClientApi::OpenGL};
        GlxContextApi contextApi{GlxContextApi::Native};
        i32 majorVersion{0};
        i32 minorVersion{0};
        GlxProfile profile{GlxProfile::Core};
        bool forwardCompatible{false};
#ifndef NDEBUG
        bool debugContext{true};
#else
        bool debugContext{false};
#endif
        // -1 bedeutet "Standard" (GLFW akzeptiert hier kein DONT_CARE).
        i32 robustness{-1};
        i32 releaseBehavior{-1};
        bool noError{false};
    };
    // Initialisiert Fehler-Callback, GLX, die höchste verfügbare OpenGL-Version,
    // ein Fenster mit Current Context, glad und (in Debug-Builds) den
    // OpenGL-Debug-Callback. Bei Fehlern wird die Ursache zurückgegeben.
    // Das Fenster wird in einer globalen RAII-Struktur gehalten und beim
    // Programmende zusammen mit glxTerminate() automatisch abgeräumt.
    [[nodiscard]] std::expected<bool, std::string> InitGLX(
        const GlxInitHints& hints = GlxInitHints{});

    // Das von InitGLX erzeugte Fenster, oder nullptr vor/nach der Initialisierung.
    [[nodiscard]] GLXwindow* GetGlxWindow() noexcept;
    
    bool WindowShouldClose();                               // Check if application should close (KEY_ESCAPE pressed or windows close icon clicked)
    bool IsWindowReady();                                   // Check if window has been initialized successfully
    bool IsWindowFullscreen();                              // Check if window is currently fullscreen
    bool IsWindowHidden();                                  // Check if window is currently hidden
    bool IsWindowMinimized();                               // Check if window is currently minimized
    bool IsWindowMaximized();                               // Check if window is currently maximized
    bool IsWindowFocused();                                 // Check if window is currently focused
    bool IsWindowResized();                                 // Check if window has been resized last frame
    void ToggleFullscreen();                                // Toggle window state: fullscreen/windowed, resizes monitor to match window resolution
    void ToggleBorderlessWindowed();                        // Toggle window state: borderless windowed, resizes window to match monitor resolution
    void MaximizeWindow();                                  // Set window state: maximized, if resizable
    void MinimizeWindow();                                  // Set window state: minimized, if resizable
    void RestoreWindow();                                   // Restore window from being minimized/maximized
    void SetWindowTitle(const char *title);                     // Set title for window
    void SetWindowPosition(i32 x, i32 y);                       // Set window position on screen
    void SetWindowMonitor(i32 monitor);                         // Set monitor for the current window
    void SetWindowMinSize(i32 width, i32 height);               // Set window minimum dimensions (for FLAG_WINDOW_RESIZABLE)
    void SetWindowMaxSize(i32 width, i32 height);               // Set window maximum dimensions (for FLAG_WINDOW_RESIZABLE)
    void SetWindowSize(i32 width, i32 height);                  // Set window dimensions
    void SetWindowOpacity(float opacity);                       // Set window opacity [0.0f..1.0f]
    void SetWindowFocused();                                // Set window focused
    void CenterWindow();
    i32 GetScreenWidth();                                   // Get current screen width
    i32 GetScreenHeight();                                  // Get current screen height
    i32 GetRenderWidth();                                   // Get current render width (it considers HiDPI)
    i32 GetRenderHeight();                                  // Get current render height (it considers HiDPI)
    i32 GetMonitorCount();                                  // Get number of connected monitors
    i32 GetCurrentMonitor();                                // Get current monitor where window is placed
    ivec2 GetMonitorPosition(i32 monitor);                    // Get specified monitor position
    i32 GetMonitorWidth(i32 monitor);                           // Get specified monitor width (current video mode used by monitor)
    i32 GetMonitorHeight(i32 monitor);                          // Get specified monitor height (current video mode used by monitor)
    i32 GetMonitorPhysicalWidth(i32 monitor);                   // Get specified monitor physical width in millimetres
    i32 GetMonitorPhysicalHeight(i32 monitor);                  // Get specified monitor physical height in millimetres
    i32 GetMonitorRefreshRate(i32 monitor);                     // Get specified monitor refresh rate
    ivec2 GetWindowPosition();                            // Get window position XY on monitor
    ivec2 GetWindowScaleDPI();                            // Get window scale DPI factor
    std::string GetMonitorName(i32 monitor);                    // Get the human-readable, UTF-8 encoded name of the specified monitor
    void SetClipboardText(const std::string& text);                    // Set clipboard text content
   std::string GetClipboardText();                         // Get clipboard text content

}
