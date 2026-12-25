//
// C++-Initialisierungsschicht über der GLX-Backend-API.
//
#pragma once

#include "Types.hpp"
#include "Color.hpp"

#include <array>
#include <expected>
#include <string>

struct GLXwindow;

namespace glx {
  enum class GlxClientApi { OpenGL, OpenGLES };

  enum class GlxContextApi { Native, EGL };

  enum class GlxProfile { Core, Compatibility };

  // Fenster-/Context-Hints für InitGLX. -1 bedeutet GLX_DONT_CARE,
  // majorVersion/minorVersion = 0 automatisch ermitteln.
  struct GlxInitHints {
    // Fenster
    i32         width{800};
    i32         height{600};
    std::string title{"GLX"};
    bool        visible{true};
    bool        resizable{true};
    bool        decorated{true};
    bool        focused{true};
    bool        autoIconify{true};
    bool        centerCursor{true};
    bool        floating{false};
    bool        maximized{false};
    bool        mousePassthrough{false};
    bool        transparentFramebuffer{false};
    bool        scaleToMonitor{false};
    bool        setPosition{false};
    i32         x{0};
    i32         y{0};

    // Framebuffer
    i32  redBits{8};
    i32  greenBits{8};
    i32  blueBits{8};
    i32  alphaBits{8};
    i32  depthBits{24};
    i32  stencilBits{8};
    i32  accumRedBits{-1};
    i32  accumGreenBits{-1};
    i32  accumBlueBits{-1};
    i32  accumAlphaBits{-1};
    i32  auxBuffers{-1};
    i32  samples{0};
    bool doubleBuffer{true};
    bool stereo{false};

    // Kontext
    GlxClientApi  clientApi{GlxClientApi::OpenGL};
    GlxContextApi contextApi{GlxContextApi::Native};
    i32           majorVersion{0};
    i32           minorVersion{0};
    GlxProfile    profile{GlxProfile::Core};
    bool          forwardCompatible{false};
    #ifndef NDEBUG
    bool debugContext{true};
    #else
    bool debugContext{false};
    #endif
    // -1 bedeutet "Standard" (GLFW akzeptiert hier kein DONT_CARE).
    i32  robustness{-1};
    i32  releaseBehavior{-1};
    bool noError{false};
  };

  // Frame-Input-Snapshot (raylib-Art): BeginFrame() pollt die Events genau
  // einmal und füllt current/previous/edge arrays. Die Kapazitäten decken
  // GLX_KEY_LAST (348), GLX_MOUSE_BUTTON_LAST (7) und GLX_JOYSTICK_LAST (15) ab.
  inline constexpr std::size_t kKeyCount           = 512;
  inline constexpr std::size_t kMouseButtonCount   = 8;
  inline constexpr std::size_t kJoystickCount      = 16;
  inline constexpr std::size_t kGamepadButtonCount = 15;
  inline constexpr std::size_t kGamepadAxisCount   = 6;
  inline constexpr std::size_t kJoystickAxisCount  = 16;
  inline constexpr std::size_t kJoystickHatCount   = 4;

  struct GlxInputState {
    std::array<u8, kKeyCount> keys{};
    std::array<u8, kKeyCount> keysPrevious{};
    std::array<u8, kKeyCount> keysPressed{};
    std::array<u8, kKeyCount> keysRepeat{};
    std::array<u8, kKeyCount> keysReleased{};

    std::array<u8, kMouseButtonCount> mouseButtons{};
    std::array<u8, kMouseButtonCount> mouseButtonsPrevious{};
    std::array<u8, kMouseButtonCount> mouseButtonsPressed{};
    std::array<u8, kMouseButtonCount> mouseButtonsReleased{};
    ivec2                             mousePosition{};
    ivec2                             mouseDelta{};
    ivec2                             mouseScroll{};

    std::array<u8, kJoystickCount>                                  joystickConnected{};
    std::array<u8, kJoystickCount>                                  gamepadConnected{};
    std::array<std::array<f32, kJoystickAxisCount>, kJoystickCount> joystickAxes{};
    std::array<std::array<u8, 32>, kJoystickCount>                  joystickButtons{};
    std::array<std::array<u8, kJoystickHatCount>, kJoystickCount>   joystickHats{};

    std::array<std::array<u8, kGamepadButtonCount>, kJoystickCount> gamepadButtons{};
    std::array<std::array<u8, kGamepadButtonCount>, kJoystickCount> gamepadButtonsPrevious{};
    std::array<std::array<u8, kGamepadButtonCount>, kJoystickCount> gamepadButtonsPressed{};
    std::array<std::array<u8, kGamepadButtonCount>, kJoystickCount> gamepadButtonsReleased{};
    std::array<std::array<f32, kGamepadAxisCount>, kJoystickCount>  gamepadAxes{};
  };

    // Overlay with the current frames per second, drawn with the embedded
    // default font. Defaults: top-right, white, 20 px.
    enum class GlxTextAlignH : u8 { Left, Center, Right };
    enum class GlxTextAlignV : u8 { Top, Center, Bottom };

    void DrawFPS(GlxTextAlignH horizontal = GlxTextAlignH::Right,
                 GlxTextAlignV vertical = GlxTextAlignV::Top,
                 Color color = Color{255, 255, 255, 255},
                 f32 size = 20.f);

    // Events einmal pollen, dann Tastatur-, Maus- und Joystick-/Gamepad-Zustand
    // für diesen Frame sammeln und die Flanken (pressed/released) berechnen.
    void BeginFrame();
    // Tauscht die Puffer und beendet die mit BeginFrame() gestartete Messung.
    void EndFrame();
    // Dauer des letzten Frames in Sekunden, BeginFrame() bis einschließlich
    // Pufferwechsel (also inklusive VSync-Wartezeit). 0 vor dem ersten EndFrame().
    [[nodiscard]] f32 GetFrameTime() noexcept;
  [[nodiscard]] const GlxInputState& GetInputState() noexcept;
  [[nodiscard]] ivec2                GetMouseScroll() noexcept;
  [[nodiscard]] f32                  GetGamepadAxis(i32 jid, i32 axis) noexcept;
  [[nodiscard]] bool                 IsJoystickConnected(i32 jid) noexcept;
  [[nodiscard]] bool                 IsGamepadConnected(i32 jid) noexcept;

  // Initialisiert Fehler-Callback, GLX, die höchste verfügbare OpenGL-Version,
  // ein Fenster mit Current Context, glad und (in Debug-Builds) den
  // OpenGL-Debug-Callback. Bei Fehlern wird die Ursache zurückgegeben.
  // Das Fenster wird in einer globalen RAII-Struktur gehalten und beim
  // Programmende zusammen mit glxTerminate() automatisch abgeräumt.
  [[nodiscard]] std::expected<bool, std::string> InitGLX(
    const GlxInitHints& hints = GlxInitHints{});

  // Das von InitGLX erzeugte Fenster, oder nullptr vor/nach der Initialisierung.
  [[nodiscard]] GLXwindow* GetGlxWindow() noexcept;

  bool WindowShouldClose(); // Check if application should close (KEY_ESCAPE pressed or windows close icon clicked)
  bool IsWindowReady(); // Check if window has been initialized successfully
  bool IsWindowFullscreen(); // Check if window is currently fullscreen
  bool IsWindowHidden(); // Check if window is currently hidden
  bool IsWindowMinimized(); // Check if window is currently minimized
  bool IsWindowMaximized(); // Check if window is currently maximized
  bool IsWindowFocused(); // Check if window is currently focused
  bool IsWindowResized(); // Check if window has been resized last frame
  void ToggleFullscreen(); // Toggle window state: fullscreen/windowed, resizes monitor to match window resolution
  void ToggleBorderlessWindowed();
  // Toggle window state: borderless windowed, resizes window to match monitor resolution
  void MaximizeWindow(); // Set window state: maximized, if resizable
  void MinimizeWindow(); // Set window state: minimized, if resizable
  void RestoreWindow(); // Restore window from being minimized/maximized
  void SetWindowTitle(const char* title); // Set title for window
  void SetWindowPosition(i32 x, i32 y); // Set window position on screen
  void SetWindowMonitor(i32 monitor); // Set monitor for the current window
  void SetWindowMinSize(i32 width, i32 height); // Set window minimum dimensions (for FLAG_WINDOW_RESIZABLE)
  void SetWindowMaxSize(i32 width, i32 height); // Set window maximum dimensions (for FLAG_WINDOW_RESIZABLE)
  void SetWindowSize(i32 width, i32 height); // Set window dimensions
  void SetWindowOpacity(f32 opacity); // Set window opacity [0.0f..1.0f]
  void SetWindowFocused(); // Set window focused
  void CenterWindow();
  i32 GetScreenWidth(); // Get current screen width
  i32 GetScreenHeight(); // Get current screen height
  i32 GetRenderWidth(); // Get current render width (it considers HiDPI)
  i32 GetRenderHeight(); // Get current render height (it considers HiDPI)
  ivec2 GetScreenSize(); // Get current screen size {width, height}
  ivec2 GetRenderSize(); // Get current render size {width, height} (it considers HiDPI)
  i32 GetMonitorCount(); // Get number of connected monitors
  i32 GetCurrentMonitor(); // Get current monitor where window is placed
  ivec2 GetMonitorPosition(i32 monitor); // Get specified monitor position
  i32 GetMonitorWidth(i32 monitor); // Get specified monitor width (current video mode used by monitor)
  i32 GetMonitorHeight(i32 monitor); // Get specified monitor height (current video mode used by monitor)
  i32 GetMonitorPhysicalWidth(i32 monitor); // Get specified monitor physical width in millimetres
  i32 GetMonitorPhysicalHeight(i32 monitor); // Get specified monitor physical height in millimetres
  i32 GetMonitorRefreshRate(i32 monitor); // Get specified monitor refresh rate
  ivec2 GetWindowPosition(); // Get window position XY on monitor
  ivec2 GetWindowScaleDPI(); // Get window scale DPI factor
  std::string GetMonitorName(i32 monitor); // Get the human-readable, UTF-8 encoded name of the specified monitor
  void SetClipboardText(const std::string& text); // Set clipboard text content
  std::string GetClipboardText(); // Get clipboard text content

  //------------------------------------------------------------------------------------
  // Input Handling Functions (Module: core)
  //------------------------------------------------------------------------------------

  // Input-related functions: keyboard
  bool        IsKeyPressed(i32 key);       // Check if key has been pressed once
  bool        IsKeyPressedRepeat(i32 key); // Check if key has been pressed again
  bool        IsKeyDown(i32 key);          // Check if key is being pressed
  bool        IsKeyReleased(i32 key);      // Check if key has been released once
  bool        IsKeyUp(i32 key);            // Check if key is NOT being pressed
  i32         GetKeyPressed();
  // Get key pressed (keycode), call it multiple times for keys queued, returns 0 when the queue is empty
  i32         GetCharPressed();
  // Get char pressed (unicode), call it multiple times for chars queued, returns 0 when the queue is empty
  const char* GetKeyName(i32 key);
  // Get name of a QWERTY key on the current keyboard layout (eg returns string 'q' for KEY_A on an AZERTY keyboard)
  void        SetExitKey(i32 key); // Set a custom key to exit program (default is ESC)

  // Input-related functions: gamepads
  bool        IsGamepadAvailable(i32 gamepad);                  // Check if gamepad is available
  const char* GetGamepadName(i32 gamepad);                      // Get gamepad internal name id
  bool        IsGamepadButtonPressed(i32 gamepad, i32 button);  // Check if gamepad button has been pressed once
  bool        IsGamepadButtonDown(i32 gamepad, i32 button);     // Check if gamepad button is being pressed
  bool        IsGamepadButtonReleased(i32 gamepad, i32 button); // Check if gamepad button has been released once
  bool        IsGamepadButtonUp(i32 gamepad, i32 button);       // Check if gamepad button is NOT being pressed
  i32         GetGamepadButtonPressed();                        // Get the last gamepad button pressed
  i32         GetGamepadAxisCount(i32 gamepad);                 // Get axis count for a gamepad
  f32         GetGamepadAxisMovement(i32 gamepad, i32 axis);    // Get movement value for a gamepad axis
  i32         SetGamepadMappings(const char* mappings);         // Set internal gamepad mappings (SDL_GameControllerDB)
  void        SetGamepadVibration(i32 gamepad, f32 leftMotor, f32 rightMotor, f32 duration);
  // Set gamepad vibration for both motors (duration in seconds)

  // Input-related functions: mouse
  bool  IsMouseButtonPressed(i32 button);         // Check if mouse button has been pressed once
  bool  IsMouseButtonDown(i32 button);            // Check if mouse button is being pressed
  bool  IsMouseButtonReleased(i32 button);        // Check if mouse button has been released once
  bool  IsMouseButtonUp(i32 button);              // Check if mouse button is NOT being pressed
  i32   GetMouseX();                              // Get mouse position X
  i32   GetMouseY();                              // Get mouse position Y
  ivec2 GetMousePosition();                       // Get mouse position XY
  ivec2 GetMouseDelta();                          // Get mouse delta between frames
  void  SetMousePosition(i32 x, i32 y);           // Set mouse position XY
  void  SetMouseOffset(i32 offsetX, i32 offsetY); // Set mouse offset
  void  SetMouseScale(f32 scaleX, f32 scaleY);    // Set mouse scaling
  f32   GetMouseWheelMove();                      // Get mouse wheel movement for X or Y, whichever is larger
  ivec2 GetMouseWheelMoveV();                     // Get mouse wheel movement for both X and Y
  void  SetMouseCursor(i32 cursor);               // Set mouse cursor
}
