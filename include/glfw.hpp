#pragma once
// C++17/C++23 RAII wrapper for GLFW 3.5.1: the library, windows with C++ callables as event handlers, monitors,
// gamepads and OpenGL contexts. Errors carry the library's GLFW_* codes as std::error_code (glfw::errc).
//
// As GLFW itself, everything here is for the main thread only, except what says "any thread".

#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE // else glfw3.h includes the system's OpenGL header, which clashes with OpenGL loaders
#endif
#include <GLFW/glfw3.h>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

namespace glfw {

// Everything up to the compatibility block is shared by the C++17 and C++23 variants below it: one category
// object and one state of the library in a program that mixes both standards.

// The GLFW_* error codes of glfw3.h, as std::error_code: e.code == glfw::errc::platform_unavailable.
enum class errc {
    not_initialized = GLFW_NOT_INITIALIZED,
    no_current_context = GLFW_NO_CURRENT_CONTEXT,
    invalid_enum = GLFW_INVALID_ENUM,
    invalid_value = GLFW_INVALID_VALUE,
    out_of_memory = GLFW_OUT_OF_MEMORY,
    api_unavailable = GLFW_API_UNAVAILABLE,
    version_unavailable = GLFW_VERSION_UNAVAILABLE,
    platform_error = GLFW_PLATFORM_ERROR,
    format_unavailable = GLFW_FORMAT_UNAVAILABLE,
    no_window_context = GLFW_NO_WINDOW_CONTEXT,
    cursor_unavailable = GLFW_CURSOR_UNAVAILABLE,
    feature_unavailable = GLFW_FEATURE_UNAVAILABLE,
    feature_unimplemented = GLFW_FEATURE_UNIMPLEMENTED,
    platform_unavailable = GLFW_PLATFORM_UNAVAILABLE,
};

} // namespace glfw

template <>
struct std::is_error_code_enum<glfw::errc> : std::true_type {};

namespace glfw {

// name() "glfw"; message() is the text GLFW uses when it has nothing more exact to say.
inline const std::error_category& category() noexcept
{
    struct Category : std::error_category {
        const char* name() const noexcept override { return "glfw"; }
        std::string message(int c) const override
        {
            switch (static_cast<errc>(c)) { // a copy of the table in _glfwInputError: C has no function for it
            case errc::not_initialized: return "The GLFW library is not initialized";
            case errc::no_current_context: return "There is no current context";
            case errc::invalid_enum: return "Invalid argument for enum parameter";
            case errc::invalid_value: return "Invalid value for parameter";
            case errc::out_of_memory: return "Out of memory";
            case errc::api_unavailable: return "The requested API is unavailable";
            case errc::version_unavailable: return "The requested API version is unavailable";
            case errc::platform_error: return "A platform-specific error occurred";
            case errc::format_unavailable: return "The requested format is unavailable";
            case errc::no_window_context: return "The specified window has no context";
            case errc::cursor_unavailable: return "The specified cursor shape is unavailable";
            case errc::feature_unavailable: return "The requested feature cannot be implemented for this platform";
            case errc::feature_unimplemented:
                return "The requested feature has not yet been implemented for this platform";
            case errc::platform_unavailable: return "The requested platform is unavailable";
            }
            return "ERROR: UNKNOWN GLFW ERROR";
        }
    };
    static const Category c;
    return c;
}

inline std::error_code make_error_code(errc e) noexcept { return {static_cast<int>(e), category()}; }

struct Error {
    std::error_code code; // compare: e.code == glfw::errc::invalid_value
    std::string message;  // GLFW's own description of this error (glfwGetError)
};

enum class Platform {
    Any = GLFW_ANY_PLATFORM, // the one the program runs on; never Null
    Win32 = GLFW_PLATFORM_WIN32,
    Cocoa = GLFW_PLATFORM_COCOA,
    Wayland = GLFW_PLATFORM_WAYLAND,
    X11 = GLFW_PLATFORM_X11,
    Null = GLFW_PLATFORM_NULL, // no screen and no input: for tests
};

enum class Key {
    Unknown = GLFW_KEY_UNKNOWN, Space = GLFW_KEY_SPACE, Apostrophe = GLFW_KEY_APOSTROPHE,
    Comma = GLFW_KEY_COMMA, Minus = GLFW_KEY_MINUS, Period = GLFW_KEY_PERIOD, Slash = GLFW_KEY_SLASH,
    Digit0 = GLFW_KEY_0, Digit1 = GLFW_KEY_1, Digit2 = GLFW_KEY_2, Digit3 = GLFW_KEY_3, Digit4 = GLFW_KEY_4,
    Digit5 = GLFW_KEY_5, Digit6 = GLFW_KEY_6, Digit7 = GLFW_KEY_7, Digit8 = GLFW_KEY_8, Digit9 = GLFW_KEY_9,
    Semicolon = GLFW_KEY_SEMICOLON, Equal = GLFW_KEY_EQUAL, A = GLFW_KEY_A, B = GLFW_KEY_B, C = GLFW_KEY_C,
    D = GLFW_KEY_D, E = GLFW_KEY_E, F = GLFW_KEY_F, G = GLFW_KEY_G, H = GLFW_KEY_H, I = GLFW_KEY_I,
    J = GLFW_KEY_J, K = GLFW_KEY_K, L = GLFW_KEY_L, M = GLFW_KEY_M, N = GLFW_KEY_N, O = GLFW_KEY_O,
    P = GLFW_KEY_P, Q = GLFW_KEY_Q, R = GLFW_KEY_R, S = GLFW_KEY_S, T = GLFW_KEY_T, U = GLFW_KEY_U,
    V = GLFW_KEY_V, W = GLFW_KEY_W, X = GLFW_KEY_X, Y = GLFW_KEY_Y, Z = GLFW_KEY_Z,
    LeftBracket = GLFW_KEY_LEFT_BRACKET, Backslash = GLFW_KEY_BACKSLASH, RightBracket = GLFW_KEY_RIGHT_BRACKET,
    GraveAccent = GLFW_KEY_GRAVE_ACCENT, World1 = GLFW_KEY_WORLD_1, World2 = GLFW_KEY_WORLD_2,
    Escape = GLFW_KEY_ESCAPE, Enter = GLFW_KEY_ENTER, Tab = GLFW_KEY_TAB, Backspace = GLFW_KEY_BACKSPACE,
    Insert = GLFW_KEY_INSERT, Delete = GLFW_KEY_DELETE, Right = GLFW_KEY_RIGHT, Left = GLFW_KEY_LEFT,
    Down = GLFW_KEY_DOWN, Up = GLFW_KEY_UP, PageUp = GLFW_KEY_PAGE_UP, PageDown = GLFW_KEY_PAGE_DOWN,
    Home = GLFW_KEY_HOME, End = GLFW_KEY_END, CapsLock = GLFW_KEY_CAPS_LOCK, ScrollLock = GLFW_KEY_SCROLL_LOCK,
    NumLock = GLFW_KEY_NUM_LOCK, PrintScreen = GLFW_KEY_PRINT_SCREEN, Pause = GLFW_KEY_PAUSE, F1 = GLFW_KEY_F1,
    F2 = GLFW_KEY_F2, F3 = GLFW_KEY_F3, F4 = GLFW_KEY_F4, F5 = GLFW_KEY_F5, F6 = GLFW_KEY_F6, F7 = GLFW_KEY_F7,
    F8 = GLFW_KEY_F8, F9 = GLFW_KEY_F9, F10 = GLFW_KEY_F10, F11 = GLFW_KEY_F11, F12 = GLFW_KEY_F12,
    F13 = GLFW_KEY_F13, F14 = GLFW_KEY_F14, F15 = GLFW_KEY_F15, F16 = GLFW_KEY_F16, F17 = GLFW_KEY_F17,
    F18 = GLFW_KEY_F18, F19 = GLFW_KEY_F19, F20 = GLFW_KEY_F20, F21 = GLFW_KEY_F21, F22 = GLFW_KEY_F22,
    F23 = GLFW_KEY_F23, F24 = GLFW_KEY_F24, F25 = GLFW_KEY_F25, Kp0 = GLFW_KEY_KP_0, Kp1 = GLFW_KEY_KP_1,
    Kp2 = GLFW_KEY_KP_2, Kp3 = GLFW_KEY_KP_3, Kp4 = GLFW_KEY_KP_4, Kp5 = GLFW_KEY_KP_5, Kp6 = GLFW_KEY_KP_6,
    Kp7 = GLFW_KEY_KP_7, Kp8 = GLFW_KEY_KP_8, Kp9 = GLFW_KEY_KP_9, KpDecimal = GLFW_KEY_KP_DECIMAL,
    KpDivide = GLFW_KEY_KP_DIVIDE, KpMultiply = GLFW_KEY_KP_MULTIPLY, KpSubtract = GLFW_KEY_KP_SUBTRACT,
    KpAdd = GLFW_KEY_KP_ADD, KpEnter = GLFW_KEY_KP_ENTER, KpEqual = GLFW_KEY_KP_EQUAL,
    LeftShift = GLFW_KEY_LEFT_SHIFT, LeftControl = GLFW_KEY_LEFT_CONTROL, LeftAlt = GLFW_KEY_LEFT_ALT,
    LeftSuper = GLFW_KEY_LEFT_SUPER, RightShift = GLFW_KEY_RIGHT_SHIFT, RightControl = GLFW_KEY_RIGHT_CONTROL,
    RightAlt = GLFW_KEY_RIGHT_ALT, RightSuper = GLFW_KEY_RIGHT_SUPER, Menu = GLFW_KEY_MENU,
};

enum class MouseButton {
    Left = GLFW_MOUSE_BUTTON_LEFT, Right = GLFW_MOUSE_BUTTON_RIGHT, Middle = GLFW_MOUSE_BUTTON_MIDDLE,
    // not Button4 and Button5: those are macros in X11/X.h
    Fourth = GLFW_MOUSE_BUTTON_4, Fifth = GLFW_MOUSE_BUTTON_5, Sixth = GLFW_MOUSE_BUTTON_6,
    Seventh = GLFW_MOUSE_BUTTON_7, Eighth = GLFW_MOUSE_BUTTON_8,
};

enum class Action { Release = GLFW_RELEASE, Press = GLFW_PRESS, Repeat = GLFW_REPEAT };

enum class Mod { Shift = GLFW_MOD_SHIFT, Control = GLFW_MOD_CONTROL, Alt = GLFW_MOD_ALT, Super = GLFW_MOD_SUPER };

// The modifier keys held down during an event.
struct Mods {
    int bits = 0;
    constexpr bool has(Mod m) const noexcept { return (bits & static_cast<int>(m)) != 0; }
};

enum class CursorMode {
    Normal = GLFW_CURSOR_NORMAL,
    Hidden = GLFW_CURSOR_HIDDEN,     // invisible over the window
    Disabled = GLFW_CURSOR_DISABLED, // invisible and locked to the window, with unlimited movement: 3D cameras
    Captured = GLFW_CURSOR_CAPTURED, // visible and kept inside the window
};

enum class Attribute {
    Focused = GLFW_FOCUSED, // read only, as the next five
    Iconified = GLFW_ICONIFIED,
    Maximized = GLFW_MAXIMIZED,
    Hovered = GLFW_HOVERED,
    Visible = GLFW_VISIBLE,
    TransparentFramebuffer = GLFW_TRANSPARENT_FRAMEBUFFER,
    Resizable = GLFW_RESIZABLE,
    Decorated = GLFW_DECORATED,
    Floating = GLFW_FLOATING,
    AutoIconify = GLFW_AUTO_ICONIFY,          // a full-screen window that loses focus
    FocusOnShow = GLFW_FOCUS_ON_SHOW,         // show() also gives focus
    MousePassthrough = GLFW_MOUSE_PASSTHROUGH, // mouse events go to the window below
};

enum class GamepadButton {
    A = GLFW_GAMEPAD_BUTTON_A, B = GLFW_GAMEPAD_BUTTON_B, X = GLFW_GAMEPAD_BUTTON_X, Y = GLFW_GAMEPAD_BUTTON_Y,
    LeftBumper = GLFW_GAMEPAD_BUTTON_LEFT_BUMPER, RightBumper = GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER,
    Back = GLFW_GAMEPAD_BUTTON_BACK, Start = GLFW_GAMEPAD_BUTTON_START, Guide = GLFW_GAMEPAD_BUTTON_GUIDE,
    LeftThumb = GLFW_GAMEPAD_BUTTON_LEFT_THUMB, RightThumb = GLFW_GAMEPAD_BUTTON_RIGHT_THUMB,
    DpadUp = GLFW_GAMEPAD_BUTTON_DPAD_UP, DpadRight = GLFW_GAMEPAD_BUTTON_DPAD_RIGHT,
    DpadDown = GLFW_GAMEPAD_BUTTON_DPAD_DOWN, DpadLeft = GLFW_GAMEPAD_BUTTON_DPAD_LEFT,
};

enum class GamepadAxis {
    LeftX = GLFW_GAMEPAD_AXIS_LEFT_X, LeftY = GLFW_GAMEPAD_AXIS_LEFT_Y, RightX = GLFW_GAMEPAD_AXIS_RIGHT_X,
    RightY = GLFW_GAMEPAD_AXIS_RIGHT_Y, LeftTrigger = GLFW_GAMEPAD_AXIS_LEFT_TRIGGER,
    RightTrigger = GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER,
};

// In screen coordinates, which are not always pixels: only framebuffer sizes are in pixels.
struct Size {
    int width = 0, height = 0;
};
struct Position {
    int x = 0, y = 0;
};
struct Point {
    double x = 0, y = 0;
};
struct Scale {
    float x = 0, y = 0;
};

using VideoMode = GLFWvidmode; // width, height, redBits, greenBits, blueBits, refreshRate

// A monitor as it was when Library::monitors() was called.
struct Monitor {
    GLFWmonitor* handle = nullptr;
    std::string name;
    Position position;
    Size physicalSize; // in millimetres, as the monitor reports it: may be wrong or 0
    Scale contentScale;
    Position workAreaPosition; // without task bars and menu bars
    Size workAreaSize;
    VideoMode mode{};             // the current one
    std::vector<VideoMode> modes; // all it supports, the largest last
};

// A connected gamepad and its state when Library::gamepads() was called.
struct Gamepad {
    int id = 0; // the same as long as it stays connected
    std::string name;
    GLFWgamepadstate state{};

    bool pressed(GamepadButton b) const noexcept { return state.buttons[static_cast<int>(b)] == GLFW_PRESS; }
    // Sticks: -1 (left, up) to 1. Triggers: -1 (released) to 1.
    float axis(GamepadAxis a) const noexcept { return state.axes[static_cast<int>(a)]; }
};

struct KeyEvent {
    Key key;
    int scancode; // tells keys apart that have no Key of their own (Key::Unknown)
    Action action;
    Mods mods;
};

struct MouseButtonEvent {
    MouseButton button;
    Action action;
    Mods mods;
};

// Any of them may stay empty. They run inside Library::pollEvents() and waitEvents(), and also inside window
// functions that cause an event, such as Window::setSize().
// A handler may:
// - throw: the exception never passes through GLFW. The running or the next pollEvents() or waitEvents() throws
//   it; the other events are handled first. Of several exceptions only the first is kept.
// - destroy or move any Window, its own too, and the Library. A destroyed window gets no more events; the real
//   window closes when the wrapper's call that ran the handler returns. But do not assign a new window to a Window
//   object that is just being destroyed.
// - replace the handlers, and call everything except pollEvents() and waitEvents(). One exception: when a monitor
//   is unplugged, GLFW resizes the full-screen windows on it before it forgets the monitor. Do not put a window
//   back on that monitor in a resize handler.
struct Handlers {
    std::function<void(const KeyEvent&)> key;
    std::function<void(char32_t)> character; // text input, with the keyboard layout applied
    std::function<void(const MouseButtonEvent&)> mouseButton;
    std::function<void(Point)> cursorPosition; // relative to the window's content area
    std::function<void(Point)> scroll;         // offsets
    std::function<void(Size)> resize;
    std::function<void(Size)> framebufferResize; // in pixels: the size for glViewport
    std::function<void()> close; // the user wants to close: shouldClose() is now true, setShouldClose(false) refuses
    std::function<void(bool focused)> focus;
    std::function<void(const std::vector<std::string>& paths)> drop; // dropped files, paths in UTF-8
};

enum class ClientApi {
    NoApi = GLFW_NO_API, // no context: for Vulkan, Direct3D, Metal
    OpenGL = GLFW_OPENGL_API,
    OpenGLES = GLFW_OPENGL_ES_API,
};

enum class Profile {
    Any = GLFW_OPENGL_ANY_PROFILE,
    Core = GLFW_OPENGL_CORE_PROFILE,
    Compatibility = GLFW_OPENGL_COMPAT_PROFILE,
};

// The defaults are GLFW's. Unlike GLFW's hints they never carry over to the next window.
struct WindowOptions {
    std::optional<Monitor> monitor; // full screen on this monitor, in its video mode closest to the window's size
    std::optional<int> refreshRate; // of that video mode, in Hz; not set: the highest
    std::optional<Position> position; // not set: the system chooses
    bool resizable = true;
    bool visible = true;
    bool decorated = true; // border, title bar and buttons
    bool focused = true;
    bool floating = false; // always on top
    bool maximized = false;
    bool transparentFramebuffer = false;
    bool scaleToMonitor = false; // multiply the size by the monitor's content scale

    ClientApi clientApi = ClientApi::OpenGL;
    int contextVersionMajor = 1, contextVersionMinor = 0; // the lowest acceptable version
    Profile profile = Profile::Any;                       // only for OpenGL 3.2 and later
    bool forwardCompatible = false;                       // macOS needs it for OpenGL 3.2 and later
    bool debugContext = false;
    int depthBits = 24, stencilBits = 8;
    int samples = 0; // multisampling; 0: off
    bool srgbCapable = false;
};

namespace shared {

// The error of the last C call, taken out of GLFW; no code when there was none.
inline Error take()
{
    const char* text = nullptr;
    const int code = glfwGetError(&text);
    return code == GLFW_NO_ERROR ? Error{} : Error{{code, category()}, text};
}

// Runs C calls that cannot run handlers. GLFW keeps an error until someone asks for it, so an old one is dropped.
template <class F>
Error checked(F f)
{
    glfwGetError(nullptr);
    f();
    return take();
}

struct State;

// One glfwInit(). Owned by the Library objects and by every window: the last of them ends it.
struct Session {
    Session() = default;
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    ~Session() { glfwTerminate(); } // does nothing when glfwInit() failed

    void rethrow()
    {
        if (exception)
            std::rethrow_exception(std::exchange(exception, nullptr));
    }

    int depth = 0;         // C calls that can run handlers, and handlers, on the stack
    State* dead = nullptr; // destroyed windows that GLFW may still be using, linked by State::nextDead
    std::exception_ptr exception; // from a handler
    Error error;                  // of the C call on the stack, kept here while a handler runs
};

inline std::weak_ptr<Session>& current() noexcept
{
    static std::weak_ptr<Session> session;
    return session;
}

// What GLFW holds as a window's user pointer. On the heap, so it stays put when the Window moves.
struct State {
    explicit State(std::shared_ptr<Session> s) noexcept : session(std::move(s)) {}

    void listen() noexcept
    {
        glfwSetWindowUserPointer(handle, this);
        glfwSetKeyCallback(handle, [](GLFWwindow* w, int key, int scancode, int action, int mods) {
            run(w, &Handlers::key, [&](auto& h) {
                h(KeyEvent{static_cast<Key>(key), scancode, static_cast<Action>(action), Mods{mods}});
            });
        });
        glfwSetCharCallback(handle, [](GLFWwindow* w, unsigned int c) {
            run(w, &Handlers::character, [&](auto& h) { h(static_cast<char32_t>(c)); });
        });
        glfwSetMouseButtonCallback(handle, [](GLFWwindow* w, int button, int action, int mods) {
            run(w, &Handlers::mouseButton, [&](auto& h) {
                h(MouseButtonEvent{static_cast<MouseButton>(button), static_cast<Action>(action), Mods{mods}});
            });
        });
        glfwSetCursorPosCallback(handle, [](GLFWwindow* w, double x, double y) {
            run(w, &Handlers::cursorPosition, [&](auto& h) { h(Point{x, y}); });
        });
        glfwSetScrollCallback(handle, [](GLFWwindow* w, double x, double y) {
            run(w, &Handlers::scroll, [&](auto& h) { h(Point{x, y}); });
        });
        glfwSetWindowSizeCallback(handle, [](GLFWwindow* w, int width, int height) {
            run(w, &Handlers::resize, [&](auto& h) { h(Size{width, height}); });
        });
        glfwSetFramebufferSizeCallback(handle, [](GLFWwindow* w, int width, int height) {
            run(w, &Handlers::framebufferResize, [&](auto& h) { h(Size{width, height}); });
        });
        glfwSetWindowCloseCallback(handle, [](GLFWwindow* w) {
            run(w, &Handlers::close, [](auto& h) { h(); });
        });
        glfwSetWindowFocusCallback(handle, [](GLFWwindow* w, int focused) {
            run(w, &Handlers::focus, [&](auto& h) { h(focused == GLFW_TRUE); });
        });
        glfwSetDropCallback(handle, [](GLFWwindow* w, int count, const char** paths) {
            run(w, &Handlers::drop, [&](auto& h) { h(std::vector<std::string>(paths, paths + count)); });
        });
    }

    // No exception may cross the C frames: it is kept in the session and rethrown when C has returned.
    template <class H, class F>
    static void run(GLFWwindow* w, H Handlers::* event, F call) noexcept
    {
        const State& window = *static_cast<State*>(glfwGetWindowUserPointer(w));
        Session& session = *window.session; // alive: a State is freed only when depth is back at 0
        ++session.depth;
        {
            const std::shared_ptr<const Handlers> handlers = window.handlers; // alive if the handler replaces them
            if (handlers && handlers.get()->*event) {
                Error outer; // the handler may use GLFW too: its errors and those of the C call must not mix
                try {
                    outer = take();
                    if (!outer.code)
                        outer = std::move(session.error);
                    call(handlers.get()->*event);
                } catch (...) {
                    if (!session.exception)
                        session.exception = std::current_exception();
                }
                glfwGetError(nullptr);
                session.error = std::move(outer);
            }
        }
        --session.depth;
    }

    GLFWwindow* handle = nullptr;
    std::shared_ptr<Session> session;
    std::shared_ptr<const Handlers> handlers; // NULL: none
    State* nextDead = nullptr;
};

// Around C calls that can run handlers. The outermost one really destroys the windows that a handler destroyed:
// GLFW still uses a window after its handler returns, and glfwDestroyWindow() is not allowed in a callback.
class Scope {
public:
    explicit Scope(std::shared_ptr<Session> s) noexcept : session(std::move(s)) { ++session->depth; }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
    ~Scope()
    {
        if (session->depth == 1)
            while (State* const s = session->dead) { // can run handlers of other windows, which can add to the list
                session->dead = s->nextDead;
                glfwDestroyWindow(s->handle);
                delete s;
            }
        --session->depth;
    }

    const std::shared_ptr<Session> session; // a copy: a handler may destroy all other owners
};

// Runs C calls that can run handlers. Uses nothing of the caller's object after them.
template <class F>
Error call(const std::shared_ptr<Session>& s, F f)
{
    const Scope scope(s);
    scope.session->error = {};
    Error e = checked(f);
    if (!e.code)
        e = std::move(scope.session->error);
    return e;
}

struct Close {
    void operator()(State* s) const noexcept
    {
        const Scope scope(s->session);
        s->nextDead = std::exchange(s->session->dead, s);
        s->handlers = nullptr; // no events for a destroyed window
    }
};

// GLFW does not check a monitor's handle, and frees the monitor when it is disconnected.
inline bool connected(GLFWmonitor* m) noexcept
{
    int count = 0;
    GLFWmonitor** const all = glfwGetMonitors(&count);
    for (int i = 0; i < count; ++i)
        if (all[i] == m)
            return true;
    return false;
}

inline void setHints(const WindowOptions& o) noexcept
{
    glfwDefaultWindowHints();
    glfwWindowHint(GLFW_REFRESH_RATE, o.refreshRate.value_or(GLFW_DONT_CARE));
    if (o.position) {
        glfwWindowHint(GLFW_POSITION_X, o.position->x);
        glfwWindowHint(GLFW_POSITION_Y, o.position->y);
    }
    glfwWindowHint(GLFW_RESIZABLE, o.resizable);
    glfwWindowHint(GLFW_VISIBLE, o.visible);
    glfwWindowHint(GLFW_DECORATED, o.decorated);
    glfwWindowHint(GLFW_FOCUSED, o.focused);
    glfwWindowHint(GLFW_FLOATING, o.floating);
    glfwWindowHint(GLFW_MAXIMIZED, o.maximized);
    glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, o.transparentFramebuffer);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, o.scaleToMonitor);
    glfwWindowHint(GLFW_CLIENT_API, static_cast<int>(o.clientApi));
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, o.contextVersionMajor);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, o.contextVersionMinor);
    glfwWindowHint(GLFW_OPENGL_PROFILE, static_cast<int>(o.profile));
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, o.forwardCompatible);
    glfwWindowHint(GLFW_CONTEXT_DEBUG, o.debugContext);
    glfwWindowHint(GLFW_DEPTH_BITS, o.depthBits);
    glfwWindowHint(GLFW_STENCIL_BITS, o.stencilBits);
    glfwWindowHint(GLFW_SAMPLES, o.samples);
    glfwWindowHint(GLFW_SRGB_CAPABLE, o.srgbCapable);
}

} // namespace shared
} // namespace glfw

// C++23: std::expected and std::span. Older: the header-only tl::expected and span-lite (which
// itself uses std::span in C++20), fetched by CMake and installed next to this header.
// Each variant opens its own inline namespace, so a program mixing C++17 and C++23 targets gets
// distinct symbols instead of one inline function name with two different return types.
#if __has_include(<version>)
#include <version>
#endif
#if defined(__cpp_lib_expected) && __cpp_lib_expected >= 202202L
#include <expected>
#include <span>
namespace glfw { inline namespace cxx23 {
using std::expected;
using std::span;
using std::unexpected;
#else
#include <nonstd/span.hpp>
#include <tl/expected.hpp>
namespace glfw { inline namespace cxx17 {
using nonstd::span;
using tl::expected;
using tl::unexpected;
#endif

template <class T>
using Result = expected<T, Error>;

// The exception API for every function: throws std::system_error(code, message).
template <class T>
T orThrow(Result<T> r)
{
    if (!r) {
        const Error& e = r.error();
        if (e.message == e.code.message())
            throw std::system_error(e.code); // what() would repeat the same text twice
        throw std::system_error(e.code, e.message);
    }
    if constexpr (!std::is_void_v<T>)
        return std::move(*r);
}

namespace detail {

inline unexpected<Error> fail(std::error_code code, std::string message)
{
    return unexpected<Error>(Error{code, std::move(message)});
}

// For a C function that returned NULL: its error, or `otherwise` when it set none.
inline unexpected<Error> fail(Error e, errc otherwise, const char* message)
{
    return e.code ? unexpected<Error>(std::move(e)) : fail(otherwise, message);
}

inline Result<void> done(Error e)
{
    if (e.code)
        return unexpected<Error>(std::move(e));
    return {};
}

// In a Debug build of GLFW a negative size is a failed assert, not an error.
inline unexpected<Error> badSize(Size s)
{
    return fail(errc::invalid_value,
                "Invalid window size " + std::to_string(s.width) + "x" + std::to_string(s.height));
}

inline unexpected<Error> notConnected() { return fail(errc::invalid_value, "The monitor is not connected"); }

// GLFW would silently cut the text there.
inline bool hasNul(const std::string& s) noexcept { return s.find('\0') != std::string::npos; }
inline unexpected<Error> nulInText() { return fail(errc::invalid_value, "The text contains a NUL character"); }

} // namespace detail

// A window. Owns a GLFWwindow; move-only. It keeps GLFW running, so it may outlive the Library object.
// After a move from it, it is like a closed window: shouldClose() is true, functions that return a Result give
// errc::invalid_value, the others do nothing.
// If its context is current on another thread, that thread must let go of it before the window is destroyed.
class Window {
public:
    // Closing a window can run a handler of another window, which may touch this object once more: called again in
    // there, std::optional::reset() runs ~Window() a second time. So state_ is empty before the window closes, and
    // nothing reads it after that. A unique_ptr member does not do this: its own destructor looks at it again.
    ~Window()
    {
        if (shared::State* const s = std::exchange(state_, nullptr))
            shared::Close()(s);
    }
    Window(Window&& w) noexcept : state_(std::exchange(w.state_, nullptr)) {}
    Window& operator=(Window&& w) noexcept
    {
        Window old(std::move(w));
        std::swap(state_, old.state_);
        return *this;
    }

    // Replaces all handlers. The window has none at first.
    void setHandlers(Handlers handlers)
    {
        if (state_)
            state_->handlers = std::make_shared<const Handlers>(std::move(handlers));
    }

    // Any thread, not synchronized.
    bool shouldClose() const noexcept { return !state_ || glfwWindowShouldClose(state_->handle); }
    void setShouldClose(bool close) noexcept
    {
        if (state_)
            glfwSetWindowShouldClose(state_->handle, close);
    }

    std::string title() const { return state_ ? glfwGetWindowTitle(state_->handle) : std::string(); }
    // UTF-8. Errors: invalid_value (a NUL character).
    Result<void> setTitle(const std::string& title)
    {
        if (detail::hasNul(title))
            return detail::nulInText();
        return call([&](GLFWwindow* w) { glfwSetWindowTitle(w, title.c_str()); });
    }

    // Of the content area, without the frame. Errors of all functions down to handle(): platform_error, and
    // feature_unavailable for what the platform cannot do (Wayland has no window positions, for example).
    Result<Size> size() const
    {
        return read<Size>([](GLFWwindow* w, Size& s) { glfwGetWindowSize(w, &s.width, &s.height); });
    }
    // Errors: invalid_value (negative).
    Result<void> setSize(Size s)
    {
        if (s.width < 0 || s.height < 0)
            return detail::badSize(s);
        return call([s](GLFWwindow* w) { glfwSetWindowSize(w, s.width, s.height); });
    }
    // In pixels.
    Result<Size> framebufferSize() const
    {
        return read<Size>([](GLFWwindow* w, Size& s) { glfwGetFramebufferSize(w, &s.width, &s.height); });
    }
    Result<Position> position() const
    {
        return read<Position>([](GLFWwindow* w, Position& p) { glfwGetWindowPos(w, &p.x, &p.y); });
    }
    Result<void> setPosition(Position p)
    {
        return call([p](GLFWwindow* w) { glfwSetWindowPos(w, p.x, p.y); });
    }
    // How much larger than usual text and user interface should be drawn.
    Result<Scale> contentScale() const
    {
        return read<Scale>([](GLFWwindow* w, Scale& s) { glfwGetWindowContentScale(w, &s.x, &s.y); });
    }

    bool isFullscreen() const noexcept { return state_ && glfwGetWindowMonitor(state_->handle); }
    // In the monitor's video mode closest to `mode`; with monitor.mode the desktop's mode does not change.
    // Errors: invalid_value (a monitor that is not connected any more, a size below 1, a negative refresh rate other
    // than GLFW_DONT_CARE, which asks for the highest).
    Result<void> setFullscreen(const Monitor& monitor, const VideoMode& mode)
    {
        if (!shared::connected(monitor.handle))
            return detail::notConnected();
        return setMonitor(monitor.handle, {}, {mode.width, mode.height}, mode.refreshRate);
    }
    // Errors: invalid_value (a size below 1).
    Result<void> setWindowed(Position p, Size s) { return setMonitor(nullptr, p, s, GLFW_DONT_CARE); }

    Result<void> show() { return call(glfwShowWindow); }
    Result<void> hide() { return call(glfwHideWindow); }
    Result<void> focus() { return call(glfwFocusWindow); }

    Result<bool> attribute(Attribute a) const
    {
        return read<bool>([a](GLFWwindow* w, bool& on) { on = glfwGetWindowAttrib(w, static_cast<int>(a)) != 0; });
    }
    // Errors: invalid_enum (an attribute that is read only).
    Result<void> setAttribute(Attribute a, bool on)
    {
        return call([a, on](GLFWwindow* w) { glfwSetWindowAttrib(w, static_cast<int>(a), on); });
    }

    // The state after the last processed events. False for Key::Unknown.
    bool pressed(Key k) const noexcept { return state_ && glfwGetKey(state_->handle, static_cast<int>(k)); }
    bool pressed(MouseButton b) const noexcept
    {
        return state_ && glfwGetMouseButton(state_->handle, static_cast<int>(b));
    }
    // Relative to the content area.
    Result<Point> cursorPosition() const
    {
        return read<Point>([](GLFWwindow* w, Point& p) { glfwGetCursorPos(w, &p.x, &p.y); });
    }
    Result<CursorMode> cursorMode() const
    {
        return read<CursorMode>([](GLFWwindow* w, CursorMode& m) {
            m = static_cast<CursorMode>(glfwGetInputMode(w, GLFW_CURSOR));
        });
    }
    Result<void> setCursorMode(CursorMode m)
    {
        return call([m](GLFWwindow* w) { glfwSetInputMode(w, GLFW_CURSOR, static_cast<int>(m)); });
    }

    // Makes the window's OpenGL context current on the calling thread. Any thread, but a context can be current
    // on one thread only. Errors: no_window_context (ClientApi::NoApi).
    Result<void> makeContextCurrent()
    {
        return get([](GLFWwindow* w) { glfwMakeContextCurrent(w); });
    }
    // Any thread. Errors: no_window_context (ClientApi::NoApi).
    Result<void> swapBuffers()
    {
        return get([](GLFWwindow* w) { glfwSwapBuffers(w); });
    }

    // For C functions this wrapper lacks. NULL after a move. Do not destroy the window, change its user pointer
    // or its callbacks (a library that calls the previous callbacks, such as Dear ImGui, is fine). When such a C
    // function runs a handler that destroys a window, the window closes in the next wrapper call that can run
    // handlers, such as pollEvents(). If the handler destroys the last owner of GLFW too, GLFW runs until then.
    GLFWwindow* handle() const noexcept { return state_ ? state_->handle : nullptr; }

private:
    friend class Library;
    using Owner = std::unique_ptr<shared::State, shared::Close>;
    explicit Window(Owner state) noexcept : state_(state.release()) {}

    static unexpected<Error> gone() { return detail::fail(errc::invalid_value, "The window was moved from"); }

    // A C call that can run handlers, which may move or destroy this Window: uses only the handle after it.
    template <class F>
    Result<void> call(F f)
    {
        if (!state_)
            return gone();
        return detail::done(shared::call(state_->session, [&f, w = state_->handle] { f(w); }));
    }
    // C calls that cannot run handlers.
    template <class F>
    Result<void> get(F f) const
    {
        if (!state_)
            return gone();
        return detail::done(shared::checked([&] { f(state_->handle); }));
    }
    template <class T, class F>
    Result<T> read(F f) const
    {
        T value{};
        Result<void> r = get([&](GLFWwindow* w) { f(w, value); });
        if (!r)
            return unexpected<Error>(std::move(r.error()));
        return value;
    }

    Result<void> setMonitor(GLFWmonitor* m, Position p, Size s, int refreshRate)
    {
        if (s.width < 0 || s.height < 0)
            return detail::badSize(s);
        return call([=](GLFWwindow* w) { glfwSetWindowMonitor(w, m, p.x, p.y, s.width, s.height, refreshRate); });
    }

    shared::State* state_; // owned; NULL after a move
};

// GLFW, initialized. GLFW runs as long as there is a Library object, a copy of one, or a Window: the last of them
// ends it. After a move from it, functions give errc::not_initialized unless another object keeps GLFW running.
// Do not call glfwInit() or glfwTerminate() yourself next to it.
class Library {
public:
    // While GLFW runs, this gives one more owner of it. Call it on the main thread, and destroy the last owner
    // there. Errors: platform_unavailable (not in this build, no X11 display, or GLFW already runs on another
    // platform), platform_error (also Wayland without a display). To try another platform, do it after any error.
    static Result<Library> init(Platform platform = Platform::Any)
    {
        if (std::shared_ptr<shared::Session> running = shared::current().lock()) {
            if (platform != Platform::Any && static_cast<int>(platform) != glfwGetPlatform())
                return detail::fail(errc::platform_unavailable, "GLFW already runs on another platform");
            return Library(std::move(running));
        }
        auto session = std::make_shared<shared::Session>(); // before glfwInit: nothing may throw after it
        int ok = GLFW_FALSE;
        Error e = shared::checked([&] {
            glfwInitHint(GLFW_PLATFORM, static_cast<int>(platform));
            ok = glfwInit();
        });
        if (!ok)
            return detail::fail(std::move(e), errc::platform_error, "glfwInit failed");
        shared::current() = session;
        return Library(std::move(session));
    }

    // The platform in use.
    Platform platform() const noexcept { return static_cast<Platform>(glfwGetPlatform()); }

    // title: UTF-8. Errors: invalid_value (a size below 1, a version or profile that does not exist, a NUL
    // character in the title, a monitor that is not connected any more), api_unavailable, version_unavailable and
    // format_unavailable (no such context here), platform_error.
    Result<Window> createWindow(Size size, const std::string& title, const WindowOptions& options = {})
    {
        if (!session_)
            return notInitialized();
        if (size.width < 0 || size.height < 0)
            return detail::badSize(size);
        if (detail::hasNul(title))
            return detail::nulInText();
        GLFWmonitor* const monitor = options.monitor ? options.monitor->handle : nullptr;
        if (options.monitor && !shared::connected(monitor))
            return detail::notConnected();
        Window::Owner state(new shared::State(session_));
        Error e = shared::call(session_, [&] {
            shared::setHints(options);
            state->handle = glfwCreateWindow(size.width, size.height, title.c_str(), monitor, nullptr);
        });
        if (!state->handle)
            return detail::fail(std::move(e), errc::platform_error, "glfwCreateWindow failed");
        state->listen();
        return Window(std::move(state));
    }

    // Runs the handlers for all waiting events and returns. Throws what a handler threw (see Handlers).
    // Errors: platform_error, std::errc::operation_not_permitted (called from a handler).
    Result<void> pollEvents() { return events(glfwPollEvents); }
    // The same, but sleeps until there is at least one event.
    Result<void> waitEvents() { return events(glfwWaitEvents); }
    // At most this long. Errors: also invalid_value (negative or not finite).
    Result<void> waitEvents(std::chrono::duration<double> timeout)
    {
        const double seconds = timeout.count();
        if (!std::isfinite(seconds) || seconds < 0) // a failed assert in a Debug build of GLFW
            return detail::fail(errc::invalid_value, "Invalid time " + std::to_string(seconds));
        return events([seconds] { glfwWaitEventsTimeout(seconds); });
    }
    // Any thread: wakes up waitEvents().
    Result<void> postEmptyEvent() { return detail::done(shared::checked(glfwPostEmptyEvent)); }

    // The primary monitor first; empty when there is none. Errors: platform_error.
    Result<std::vector<Monitor>> monitors() const
    {
        std::vector<Monitor> all;
        Error e = shared::checked([&] {
            int count = 0;
            GLFWmonitor** const handles = glfwGetMonitors(&count);
            for (int i = 0; i < count; ++i) {
                Monitor m;
                m.handle = handles[i];
                m.name = glfwGetMonitorName(m.handle);
                glfwGetMonitorPos(m.handle, &m.position.x, &m.position.y);
                glfwGetMonitorPhysicalSize(m.handle, &m.physicalSize.width, &m.physicalSize.height);
                glfwGetMonitorContentScale(m.handle, &m.contentScale.x, &m.contentScale.y);
                glfwGetMonitorWorkarea(m.handle, &m.workAreaPosition.x, &m.workAreaPosition.y,
                                       &m.workAreaSize.width, &m.workAreaSize.height);
                if (const VideoMode* const mode = glfwGetVideoMode(m.handle))
                    m.mode = *mode;
                int modes = 0;
                if (const VideoMode* const first = glfwGetVideoModes(m.handle, &modes))
                    m.modes.assign(first, first + modes);
                all.push_back(std::move(m));
            }
        });
        if (e.code)
            return unexpected<Error>(std::move(e));
        return all;
    }

    // Every connected joystick that GLFW knows as a gamepad. Errors: platform_error.
    Result<std::vector<Gamepad>> gamepads() const
    {
        std::vector<Gamepad> all;
        Error e = shared::checked([&] {
            for (int id = GLFW_JOYSTICK_1; id <= GLFW_JOYSTICK_LAST; ++id) {
                Gamepad g;
                g.id = id;
                if (!glfwGetGamepadState(id, &g.state))
                    continue;
                if (const char* const name = glfwGetGamepadName(id)) // NULL: disconnected just now
                    g.name = name;
                all.push_back(std::move(g));
            }
        });
        if (e.code)
            return unexpected<Error>(std::move(e));
        return all;
    }

    // UTF-8. Errors: format_unavailable (empty, or not text), platform_error.
    Result<std::string> clipboard() const
    {
        const char* text = nullptr;
        Error e = shared::checked([&] { text = glfwGetClipboardString(nullptr); });
        if (!text)
            return detail::fail(std::move(e), errc::format_unavailable, "The clipboard has no text");
        return text;
    }
    // Errors: invalid_value (a NUL character), platform_error.
    Result<void> setClipboard(const std::string& text)
    {
        if (detail::hasNul(text))
            return detail::nulInText();
        return detail::done(shared::checked([&] { glfwSetClipboardString(nullptr, text.c_str()); }));
    }

    // Any thread. Seconds since GLFW was initialized.
    double time() const noexcept { return glfwGetTime(); }

    // Any thread. The extensions a VkInstance needs for window surfaces; create the surface with
    // glfwCreateWindowSurface(instance, window.handle(), ...). The strings live as long as GLFW runs.
    // Errors: api_unavailable (no Vulkan, or it cannot draw to windows).
    Result<std::vector<const char*>> requiredVulkanExtensions() const
    {
        std::uint32_t count = 0;
        const char** names = nullptr;
        Error e = shared::checked([&] { names = glfwGetRequiredInstanceExtensions(&count); });
        if (!names)
            return detail::fail(std::move(e), errc::api_unavailable, "Vulkan cannot draw to windows here");
        return std::vector<const char*>(names, names + count);
    }

private:
    explicit Library(std::shared_ptr<shared::Session> session) noexcept : session_(std::move(session)) {}

    static unexpected<Error> notInitialized()
    {
        const std::error_code code = errc::not_initialized;
        return detail::fail(code, code.message());
    }

    template <class F>
    Result<void> events(F process)
    {
        const std::shared_ptr<shared::Session> session = session_; // a handler may move or destroy this Library
        if (!session)
            return notInitialized();
        if (session->depth != 0)
            return detail::fail(std::make_error_code(std::errc::operation_not_permitted),
                                "Events cannot be processed inside a handler");
        session->rethrow(); // from a handler that ran outside this function: do not wait before throwing it
        Error e = shared::call(session, process);
        session->rethrow();
        return detail::done(std::move(e));
    }

    std::shared_ptr<shared::Session> session_;
};

// Both work on the context that is current on the calling thread. Any thread.

// Screen updates to wait for in Window::swapBuffers(): 1 is vsync, 0 is off. Errors: no_current_context.
inline Result<void> swapInterval(int interval)
{
    return detail::done(shared::checked([&] { glfwSwapInterval(interval); }));
}

// The address of an OpenGL function. A loader such as glad takes the C function instead:
// gladLoadGL(glfwGetProcAddress). Errors: no_current_context, api_unavailable (there is no such function).
inline Result<GLFWglproc> getProcAddress(const std::string& name)
{
    GLFWglproc address = nullptr;
    Error e = shared::checked([&] { address = glfwGetProcAddress(name.c_str()); });
    if (!address)
        return detail::fail(std::move(e), errc::api_unavailable, "There is no OpenGL function of this name");
    return address;
}

}} // namespace glfw::cxx23 or glfw::cxx17
