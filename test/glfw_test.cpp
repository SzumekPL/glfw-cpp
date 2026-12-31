#ifdef NDEBUG
constexpr bool cAsserts = false;
#else
constexpr bool cAsserts = true; // GLFW is a Debug build too: bad sizes abort in raw C, so they are not tried there
#endif
#undef NDEBUG // keep asserts in Release builds
#include <glfw.hpp>

#include "inside.h"

#include <cassert>
#include <chrono>
#include <climits>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>
#ifdef _MSC_VER
#include <crtdbg.h>
#include <cstdlib>
#endif

// The wrapper must behave exactly like the C API, above all on bad input and wrong order of calls. Everything
// runs on GLFW's Null platform, so there is no screen and no window to see; events come from inside.c.
// Before every wrapper call an old error is left in GLFW: it must never come out as the error of that call.
// Deliberate differences (fixes):
//  1. A negative size, or a negative or not finite timeout, is errc::invalid_value. C has an assert there, which
//     aborts a Debug build; without it glfwSetWindowSize takes the negative size.
//  2. A second Library shares GLFW, which ends with the last Library or Window. In C the first glfwTerminate()
//     ends it for everybody. Asking for another platform than the running one is platform_unavailable; C says OK.
//  3. Hints never carry over from one window to the next.
//  4. A handler may destroy its own window; C forbids it (use after free). A handler may throw.
//  5. pollEvents() and waitEvents() inside a handler are operation_not_permitted; C forbids them.
//  6. A monitor that is not connected any more is invalid_value; C uses freed memory.
//  7. NULL from C without an error (an empty clipboard here) is an error too.
//  8. A NUL character in a title or in the clipboard is invalid_value; C cuts the text there.
//  9. An error of a C call is not lost, and not replaced, when a handler that runs inside it uses GLFW too.

namespace {

using glfw::errc;
using glfw::Library;
using glfw::Platform;
using glfw::Window;

int compared = 0, errors = 0;

struct Raw {
    int code = GLFW_NO_ERROR;
    std::string text;
};

Raw lastError()
{
    const char* text = nullptr;
    const int code = glfwGetError(&text);
    return {code, text ? text : ""};
}

template <class F>
Raw raw(F f)
{
    glfwGetError(nullptr);
    f();
    return lastError();
}

void stale() { insideError(GLFW_OUT_OF_MEMORY, "an old error"); }

template <class T>
Raw errorOf(const glfw::Result<T>& r)
{
    if (r)
        return {};
    const glfw::Error& e = r.error();
    assert(e.code.category() == glfw::category() && e.code.value() != 0);
    try {
        glfw::orThrow(glfw::Result<void>(glfw::unexpected<glfw::Error>(e)));
        assert(false);
    } catch (const std::system_error& thrown) {
        const std::string generic = e.code.message();
        assert(thrown.code() == e.code);
        assert(thrown.what() == (e.message == generic ? generic : e.message + ": " + generic));
    }
    return {e.code.value(), e.message};
}

void same(const Raw& theirs, const Raw& ours)
{
    ++compared;
    errors += theirs.code != GLFW_NO_ERROR;
    if (theirs.code != ours.code || theirs.text != ours.text) {
        std::fprintf(stderr, "C: 0x%X %s\nwrapper: 0x%X %s\n", static_cast<unsigned>(theirs.code), theirs.text.c_str(),
                     static_cast<unsigned>(ours.code), ours.text.c_str());
        assert(false);
    }
}

template <class T>
bool is(const glfw::Result<T>& r, std::error_code code)
{
    return !r && r.error().code == code && !r.error().message.empty();
}

bool running() { return raw([] { glfwGetPlatform(); }).code == GLFW_NO_ERROR; }

Library start() { return glfw::orThrow(Library::init(Platform::Null)); }

glfw::WindowOptions noApi()
{
    glfw::WindowOptions o;
    o.clientApi = glfw::ClientApi::NoApi;
    return o;
}

Window open(Library& lib, glfw::Size size = {300, 200})
{
    return glfw::orThrow(lib.createWindow(size, "test", noApi()));
}

// --- Error codes ------------------------------------------------------------------------------------
void testCategory()
{
    assert(std::string(glfw::category().name()) == "glfw");
    // The table is a copy of the one in _glfwInputError, which GLFW uses for an error without a text.
    for (int c = GLFW_NOT_INITIALIZED - 1; c <= GLFW_PLATFORM_UNAVAILABLE + 1; ++c)
        assert(raw([c] { insideError(c, nullptr); }).text == glfw::category().message(c));
    assert(glfw::make_error_code(errc::platform_unavailable).value() == GLFW_PLATFORM_UNAVAILABLE);
    static_assert(std::is_error_code_enum_v<errc>);
}

// --- The library ------------------------------------------------------------------------------------
void testInit()
{
    assert(!running());

    // Platforms this GLFW was built without, and nonsense. Those it has are not started: they need a screen.
    for (int p : {GLFW_PLATFORM_WIN32, GLFW_PLATFORM_COCOA, GLFW_PLATFORM_WAYLAND, GLFW_PLATFORM_X11, 0, -1, 12345}) {
        const Raw supported = raw([&] {
            if (glfwPlatformSupported(p))
                p = GLFW_PLATFORM_NULL;
        });
        if (p == GLFW_PLATFORM_NULL)
            continue;
        const Raw theirs = raw([&] {
            glfwInitHint(GLFW_PLATFORM, p);
            assert(!glfwInit());
        });
        assert(theirs.code == (supported.code ? GLFW_INVALID_ENUM : GLFW_PLATFORM_UNAVAILABLE));
        stale();
        same(theirs, errorOf(Library::init(static_cast<Platform>(p))));
        assert(!running());
    }

    stale(); // glfwInit keeps an old error; init() must not take it for its own
    {
        Library lib = start();
        assert(running() && lib.platform() == Platform::Null);
        assert(insideWindows() == 0);
    }
    assert(!running());

    // Fix 2. In C a second glfwInit() is fine, but the first glfwTerminate() ends both.
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
    assert(glfwInit() && glfwInit());
    glfwTerminate();
    assert(!running());
    {
        std::optional<Library> first = start();
        std::optional<Library> second = glfw::orThrow(Library::init());
        assert(second->platform() == Platform::Null);
        assert(is(Library::init(Platform::X11), errc::platform_unavailable));
        first.reset();
        assert(running() && second->pollEvents() && open(*second).size()->width == 300);
        std::optional<Window> window = open(*second);
        second.reset(); // the window outlives every Library
        assert(running() && window->size()->width == 300 && window->setSize({5, 6}) && window->size()->height == 6);
        Library third = glfw::orThrow(Library::init()); // the same GLFW as the window's
        assert(insideWindows() == 1);
        window.reset();
        assert(running() && insideWindows() == 0);
    }
    assert(!running());

    // Moved-from objects.
    static_assert(!std::is_copy_constructible_v<Window>);
    static_assert(std::is_nothrow_move_constructible_v<Library> && std::is_nothrow_move_assignable_v<Window>);
    std::optional<Library> a = start();
    std::optional<Library> b = std::move(*a);
    assert(is(a->pollEvents(), errc::not_initialized) && is(a->waitEvents(), errc::not_initialized));
    assert(is(a->createWindow({1, 1}, "x"), errc::not_initialized));
    assert(b->pollEvents());
    b.reset();
    assert(!running());
    assert(is(a->monitors(), errc::not_initialized) && is(a->gamepads(), errc::not_initialized));
    assert(is(a->clipboard(), errc::not_initialized) && is(a->setClipboard("x"), errc::not_initialized));
    assert(is(a->postEmptyEvent(), errc::not_initialized));
    assert(is(a->requiredVulkanExtensions(), errc::not_initialized));
    assert(a->time() == 0.0);
}

// --- Window options ---------------------------------------------------------------------------------
std::vector<char> hints()
{
    std::vector<char> all(insideHints(nullptr, 0));
    insideHints(all.data(), all.size());
    return all;
}

struct Hint {
    std::function<void()> theirs;
    std::function<void(glfw::WindowOptions&)> ours;
};

// Every option sets exactly its own hint, and a window's options do not reach the next one (fix 3).
void testHints()
{
    using O = glfw::WindowOptions;
    const Hint all[] = {
        {[] {}, [](O&) {}},
        {[] { glfwWindowHint(GLFW_REFRESH_RATE, 75); }, [](O& o) { o.refreshRate = 75; }},
        {[] {
             glfwWindowHint(GLFW_POSITION_X, -7);
             glfwWindowHint(GLFW_POSITION_Y, 9);
         },
         [](O& o) { o.position = glfw::Position{-7, 9}; }},
        {[] { glfwWindowHint(GLFW_RESIZABLE, 0); }, [](O& o) { o.resizable = false; }},
        {[] { glfwWindowHint(GLFW_VISIBLE, 0); }, [](O& o) { o.visible = false; }},
        {[] { glfwWindowHint(GLFW_DECORATED, 0); }, [](O& o) { o.decorated = false; }},
        {[] { glfwWindowHint(GLFW_FOCUSED, 0); }, [](O& o) { o.focused = false; }},
        {[] { glfwWindowHint(GLFW_FLOATING, 1); }, [](O& o) { o.floating = true; }},
        {[] { glfwWindowHint(GLFW_MAXIMIZED, 1); }, [](O& o) { o.maximized = true; }},
        {[] { glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, 1); }, [](O& o) { o.transparentFramebuffer = true; }},
        {[] { glfwWindowHint(GLFW_SCALE_TO_MONITOR, 1); }, [](O& o) { o.scaleToMonitor = true; }},
        {[] { glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4); }, [](O& o) { o.contextVersionMajor = 4; }},
        {[] { glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5); }, [](O& o) { o.contextVersionMinor = 5; }},
        {[] { glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE); },
         [](O& o) { o.profile = glfw::Profile::Core; }},
        {[] { glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, 1); }, [](O& o) { o.forwardCompatible = true; }},
        {[] { glfwWindowHint(GLFW_CONTEXT_DEBUG, 1); }, [](O& o) { o.debugContext = true; }},
        {[] { glfwWindowHint(GLFW_DEPTH_BITS, 16); }, [](O& o) { o.depthBits = 16; }},
        {[] { glfwWindowHint(GLFW_STENCIL_BITS, 0); }, [](O& o) { o.stencilBits = 0; }},
        {[] { glfwWindowHint(GLFW_SAMPLES, 4); }, [](O& o) { o.samples = 4; }},
        {[] { glfwWindowHint(GLFW_SRGB_CAPABLE, 1); }, [](O& o) { o.srgbCapable = true; }},
    };
    constexpr int attributes[] = {GLFW_FOCUSED, GLFW_ICONIFIED, GLFW_MAXIMIZED, GLFW_HOVERED, GLFW_VISIBLE,
                                  GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_RESIZABLE, GLFW_DECORATED, GLFW_FLOATING,
                                  GLFW_AUTO_ICONIFY, GLFW_FOCUS_ON_SHOW, GLFW_MOUSE_PASSTHROUGH};
    Library lib = start();
    std::vector<char> defaults;
    for (const Hint& h : all) {
        glfwDefaultWindowHints();
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        h.theirs();
        const std::vector<char> theirs = hints();
        std::vector<int> theirAttributes;
        GLFWwindow* const w = glfwCreateWindow(40, 30, "x", nullptr, nullptr);
        assert(w);
        for (int a : attributes)
            theirAttributes.push_back(glfwGetWindowAttrib(w, a));
        int x = 0, y = 0;
        glfwGetWindowPos(w, &x, &y);
        glfwDestroyWindow(w);
        for (int hint : {GLFW_POSITION_X, GLFW_POSITION_Y, GLFW_STEREO, GLFW_MOUSE_PASSTHROUGH, GLFW_RED_BITS})
            glfwWindowHint(hint, 1); // C code's hints do not reach our window either

        glfw::WindowOptions options = noApi();
        h.ours(options);
        const Window window = glfw::orThrow(lib.createWindow({40, 30}, "x", options));
        ++compared;
        assert(hints() == theirs);
        if (defaults.empty())
            defaults = theirs;
        else
            assert(theirs != defaults); // the comparison sees this hint
        for (std::size_t i = 0; i < theirAttributes.size(); ++i)
            assert(*window.attribute(static_cast<glfw::Attribute>(attributes[i])) == (theirAttributes[i] != 0));
        assert(window.position()->x == x && window.position()->y == y);
    }
    // OpenGL is the default, as in C. The Null platform has it only where OSMesa is installed.
    glfwDefaultWindowHints();
    const std::vector<char> theirs = hints();
    (void)lib.createWindow({40, 30}, "x");
    assert(hints() == theirs);
}

void testCreateErrors()
{
    Library lib = start();
    const auto compare = [&](glfw::Size size, const glfw::WindowOptions& o) {
        GLFWwindow* w = nullptr;
        const Raw theirs = raw([&] {
            glfwDefaultWindowHints();
            glfwWindowHint(GLFW_CLIENT_API, static_cast<int>(o.clientApi));
            glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, o.contextVersionMajor);
            glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, o.contextVersionMinor);
            glfwWindowHint(GLFW_OPENGL_PROFILE, static_cast<int>(o.profile));
            glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, o.forwardCompatible);
            w = glfwCreateWindow(size.width, size.height, "x", nullptr, nullptr);
        });
        const bool created = w != nullptr;
        glfwDestroyWindow(w);
        stale();
        const auto ours = lib.createWindow(size, "x", o);
        assert(ours.has_value() == created);
        same(created ? Raw{} : theirs, errorOf(ours));
        return created;
    };

    constexpr int versions[][2] = {{1, 0},  {1, 5},  {1, 6}, {2, 1},  {2, 2},       {3, 0},       {3, 1}, {3, 2},
                                   {3, 3},  {3, 4},  {4, 6}, {99, 0}, {0, 0},       {-1, 0},      {1, -1}, {3, -1},
                                   {2, 0},  {1, 1},  {1, 2}, {0, 9},  {INT_MAX, 0}, {INT_MIN, 0}, {4, INT_MAX}};
    for (int api : {GLFW_NO_API, GLFW_OPENGL_API, GLFW_OPENGL_ES_API, 1, -1, 0x00030003})
        for (const auto& v : versions)
            for (int profile : {GLFW_OPENGL_ANY_PROFILE, GLFW_OPENGL_CORE_PROFILE, GLFW_OPENGL_COMPAT_PROFILE, 7})
                for (bool forward : {false, true}) {
                    glfw::WindowOptions o;
                    o.clientApi = static_cast<glfw::ClientApi>(api);
                    o.contextVersionMajor = v[0];
                    o.contextVersionMinor = v[1];
                    o.profile = static_cast<glfw::Profile>(profile);
                    o.forwardCompatible = forward;
                    compare({40, 30}, o);
                }

    for (const glfw::Size s : {glfw::Size{0, 0}, {0, 5}, {5, 0}, {1, 1}, {INT_MAX, 1}, {INT_MAX, INT_MAX}})
        assert(compare(s, noApi()) == (s.width > 0 && s.height > 0));
    for (const glfw::Size s : {glfw::Size{-1, 5}, {5, -1}, {INT_MIN, INT_MIN}, {-1, 0}, {0, -1}}) { // fix 1
        if (!cAsserts)
            compare(s, noApi());
        stale();
        const auto r = lib.createWindow(s, "x", noApi());
        assert(is(r, errc::invalid_value));
        assert(r.error().message == "Invalid window size " + std::to_string(s.width) + "x" + std::to_string(s.height));
    }
    // Several errors at once: the size comes first, as in C.
    glfw::WindowOptions bad;
    bad.contextVersionMajor = -1;
    bad.profile = static_cast<glfw::Profile>(7);
    compare({0, 0}, bad);

    using namespace std::string_literals;
    assert(is(lib.createWindow({5, 5}, "a\0b"s, noApi()), errc::invalid_value)); // fix 8
    assert(insideWindows() == 0);
}

// --- One window, the same calls in C and in the wrapper ----------------------------------------------
std::string events; // what the callbacks or handlers of the current run got

void log(const char* what, double a = 0, double b = 0, double c = 0, double d = 0)
{
    char line[200];
    std::snprintf(line, sizeof line, "%s %g %g %g %g\n", what, a, b, c, d);
    events += line;
}

void rawCallbacks(GLFWwindow* w)
{
    glfwSetKeyCallback(w, [](GLFWwindow*, int k, int s, int a, int m) { log("key", k, s, a, m); });
    glfwSetCharCallback(w, [](GLFWwindow*, unsigned int c) { log("character", c); });
    glfwSetMouseButtonCallback(w, [](GLFWwindow*, int b, int a, int m) { log("mouseButton", b, a, m); });
    glfwSetCursorPosCallback(w, [](GLFWwindow*, double x, double y) { log("cursorPosition", x, y); });
    glfwSetScrollCallback(w, [](GLFWwindow*, double x, double y) { log("scroll", x, y); });
    glfwSetWindowSizeCallback(w, [](GLFWwindow*, int x, int y) { log("resize", x, y); });
    glfwSetFramebufferSizeCallback(w, [](GLFWwindow*, int x, int y) { log("framebufferResize", x, y); });
    glfwSetWindowCloseCallback(w, [](GLFWwindow* window) { log("close", glfwWindowShouldClose(window)); });
    glfwSetWindowFocusCallback(w, [](GLFWwindow*, int f) { log("focus", f); });
    glfwSetDropCallback(w, [](GLFWwindow*, int n, const char** paths) {
        log("drop", n);
        for (int i = 0; i < n; ++i)
            events += std::string(paths[i]) + "\n";
    });
}

glfw::Handlers handlers(const Window& window)
{
    glfw::Handlers h;
    h.key = [](const glfw::KeyEvent& e) {
        log("key", static_cast<int>(e.key), e.scancode, static_cast<int>(e.action), e.mods.bits);
        assert(e.mods.has(glfw::Mod::Shift) == ((e.mods.bits & GLFW_MOD_SHIFT) != 0));
        assert(e.mods.has(glfw::Mod::Control) == ((e.mods.bits & GLFW_MOD_CONTROL) != 0));
        assert(e.mods.has(glfw::Mod::Alt) == ((e.mods.bits & GLFW_MOD_ALT) != 0));
        assert(e.mods.has(glfw::Mod::Super) == ((e.mods.bits & GLFW_MOD_SUPER) != 0));
    };
    h.character = [](char32_t c) { log("character", static_cast<double>(c)); };
    h.mouseButton = [](const glfw::MouseButtonEvent& e) {
        log("mouseButton", static_cast<int>(e.button), static_cast<int>(e.action), e.mods.bits);
    };
    h.cursorPosition = [](glfw::Point p) { log("cursorPosition", p.x, p.y); };
    h.scroll = [](glfw::Point p) { log("scroll", p.x, p.y); };
    h.resize = [](glfw::Size s) { log("resize", s.width, s.height); };
    h.framebufferResize = [](glfw::Size s) { log("framebufferResize", s.width, s.height); };
    h.close = [&window] { log("close", window.shouldClose()); };
    h.focus = [](bool f) { log("focus", f); };
    h.drop = [](const std::vector<std::string>& paths) {
        log("drop", static_cast<double>(paths.size()));
        for (const std::string& p : paths)
            events += p + "\n";
    };
    return h;
}

constexpr glfw::Attribute kAttributes[] = {
    glfw::Attribute::Focused,   glfw::Attribute::Iconified,   glfw::Attribute::Maximized,
    glfw::Attribute::Hovered,   glfw::Attribute::Visible,     glfw::Attribute::TransparentFramebuffer,
    glfw::Attribute::Resizable, glfw::Attribute::Decorated,   glfw::Attribute::Floating,
    glfw::Attribute::AutoIconify, glfw::Attribute::FocusOnShow, glfw::Attribute::MousePassthrough};

std::string state(GLFWwindow* w)
{
    std::string all;
    const auto add = [&](auto v) { all.append(std::to_string(v)).append(" "); };
    int x = 0, y = 0;
    glfwGetWindowSize(w, &x, &y), add(x), add(y);
    glfwGetFramebufferSize(w, &x, &y), add(x), add(y);
    glfwGetWindowPos(w, &x, &y), add(x), add(y);
    float fx = 0, fy = 0;
    glfwGetWindowContentScale(w, &fx, &fy), add(fx), add(fy);
    double dx = 0, dy = 0;
    glfwGetCursorPos(w, &dx, &dy), add(dx), add(dy);
    for (glfw::Attribute a : kAttributes)
        add(glfwGetWindowAttrib(w, static_cast<int>(a)));
    for (int k : {GLFW_KEY_A, GLFW_KEY_ESCAPE, GLFW_KEY_MENU, GLFW_KEY_UNKNOWN})
        add(glfwGetKey(w, k));
    for (int b : {GLFW_MOUSE_BUTTON_LEFT, GLFW_MOUSE_BUTTON_8, 8})
        add(glfwGetMouseButton(w, b));
    add(glfwGetInputMode(w, GLFW_CURSOR));
    add(glfwWindowShouldClose(w));
    add(glfwGetWindowMonitor(w) != nullptr);
    return all + glfwGetWindowTitle(w);
}

std::string state(const Window& w)
{
    std::string all;
    const auto add = [&](auto v) {
        all.append(std::to_string(v)).append(" ");
        stale();
    };
    stale();
    add(w.size()->width), add(w.size()->height);
    add(w.framebufferSize()->width), add(w.framebufferSize()->height);
    add(w.position()->x), add(w.position()->y);
    add(w.contentScale()->x), add(w.contentScale()->y);
    add(w.cursorPosition()->x), add(w.cursorPosition()->y);
    for (glfw::Attribute a : kAttributes)
        add(static_cast<int>(*w.attribute(a)));
    for (glfw::Key k : {glfw::Key::A, glfw::Key::Escape, glfw::Key::Menu, glfw::Key::Unknown})
        add(static_cast<int>(w.pressed(k)));
    for (glfw::MouseButton b : {glfw::MouseButton::Left, glfw::MouseButton::Eighth, static_cast<glfw::MouseButton>(8)})
        add(static_cast<int>(w.pressed(b)));
    add(static_cast<int>(*w.cursorMode()));
    add(static_cast<int>(w.shouldClose()));
    add(static_cast<int>(w.isFullscreen()));
    return all + w.title();
}

struct Step {
    std::function<void(GLFWwindow*)> theirs;
    std::function<glfw::Result<void>(Window&)> ours;
};

std::vector<Step> steps(const std::vector<glfw::Monitor>& monitors)
{
    std::vector<Step> all;
    for (const glfw::Size s : {glfw::Size{0, 0}, {1, 1}, {640, 480}, {640, 480}, {INT_MAX, 3}})
        all.push_back({[s](GLFWwindow* w) { glfwSetWindowSize(w, s.width, s.height); },
                       [s](Window& w) { return w.setSize(s); }});
    // A quarter of the range: more overflows inside GLFW's Null platform.
    for (const glfw::Position p : {glfw::Position{0, 0}, {-5000, 7}, {INT_MIN / 4, INT_MAX / 4}})
        all.push_back({[p](GLFWwindow* w) { glfwSetWindowPos(w, p.x, p.y); },
                       [p](Window& w) { return w.setPosition(p); }});
    for (const char* t : {"", "za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87", "\xFF not UTF-8"})
        all.push_back({[t](GLFWwindow* w) { glfwSetWindowTitle(w, t); }, [t](Window& w) { return w.setTitle(t); }});
    all.push_back({glfwShowWindow, [](Window& w) { return w.show(); }});
    all.push_back({glfwHideWindow, [](Window& w) { return w.hide(); }});
    all.push_back({glfwFocusWindow, [](Window& w) { return w.focus(); }});
    // Attributes C cannot set (GLFW_FOCUSED, ...) and one that does not exist (0) are errors.
    std::vector<glfw::Attribute> attributes(std::begin(kAttributes), std::end(kAttributes));
    attributes.push_back(static_cast<glfw::Attribute>(0));
    for (glfw::Attribute a : attributes)
        for (bool on : {true, false})
            all.push_back({[a, on](GLFWwindow* w) { glfwSetWindowAttrib(w, static_cast<int>(a), on); },
                           [a, on](Window& w) { return w.setAttribute(a, on); }});
    for (int m : {GLFW_CURSOR_NORMAL, GLFW_CURSOR_HIDDEN, GLFW_CURSOR_DISABLED, GLFW_CURSOR_CAPTURED, 0, -1})
        all.push_back({[m](GLFWwindow* w) { glfwSetInputMode(w, GLFW_CURSOR, m); },
                       [m](Window& w) { return w.setCursorMode(static_cast<glfw::CursorMode>(m)); }});
    all.push_back({[](GLFWwindow* w) { glfwGetWindowAttrib(w, 1); },
                   [](Window& w) {
                       const auto r = w.attribute(static_cast<glfw::Attribute>(1));
                       return r ? glfw::Result<void>() : glfw::unexpected<glfw::Error>(r.error());
                   }});
    for (const GLFWvidmode v : {GLFWvidmode{800, 600, 8, 8, 8, 60}, {1, 1, 0, 0, 0, 0}, {0, 5, 8, 8, 8, 60},
                                {800, 600, 8, 8, 8, -1}, {800, 600, 8, 8, 8, -2}, {0, 0, 8, 8, 8, -2}})
        all.push_back({[v](GLFWwindow* w) {
                           glfwSetWindowMonitor(w, glfwGetPrimaryMonitor(), 0, 0, v.width, v.height, v.refreshRate);
                       },
                       [v, monitors](Window& w) { return w.setFullscreen(monitors.at(0), v); }});
    for (const glfw::Size s : {glfw::Size{320, 240}, {0, 1}, {1, 0}})
        all.push_back({[s](GLFWwindow* w) { glfwSetWindowMonitor(w, nullptr, 3, 4, s.width, s.height, -1); },
                       [s](Window& w) { return w.setWindowed({3, 4}, s); }});
    for (bool close : {true, false})
        all.push_back({[close](GLFWwindow* w) { glfwSetWindowShouldClose(w, close); },
                       [close](Window& w) {
                           w.setShouldClose(close);
                           return glfw::Result<void>();
                       }});
    // No OpenGL context.
    all.push_back({glfwMakeContextCurrent, [](Window& w) { return w.makeContextCurrent(); }});
    all.push_back({glfwSwapBuffers, [](Window& w) { return w.swapBuffers(); }});

    // Events: the same C function for both.
    const auto event = [&](std::function<void(GLFWwindow*)> f) {
        all.push_back({f, [f](Window& w) {
                           f(w.handle());
                           return glfw::Result<void>();
                       }});
    };
    for (int key : {GLFW_KEY_A, GLFW_KEY_ESCAPE, GLFW_KEY_MENU, GLFW_KEY_UNKNOWN})
        for (int action : {GLFW_PRESS, GLFW_PRESS, GLFW_RELEASE}) // pressed twice: a repeat
            event([=](GLFWwindow* w) { insideKey(w, key, 77, action, action ? GLFW_MOD_SHIFT | GLFW_MOD_ALT : 0x3F); });
    for (unsigned int c : {65u, 0x17Cu, 0x1F600u, 7u}) // 7 is a control character: no event
        event([=](GLFWwindow* w) { insideChar(w, c); });
    for (int button : {0, 1, 7, 8}) // 8 is over the limit: no event
        for (int action : {GLFW_PRESS, GLFW_RELEASE})
            event([=](GLFWwindow* w) { insideMouseButton(w, button, action, GLFW_MOD_CONTROL | GLFW_MOD_SUPER); });
    event([](GLFWwindow* w) { insideCursor(w, 1.5, -2.25); });
    event([](GLFWwindow* w) { insideCursor(w, 0, 1e6); });
    event([](GLFWwindow* w) { insideScroll(w, -0.5, 120); });
    event([](GLFWwindow* w) { insideClose(w); });
    event([](GLFWwindow* w) { insideFocus(w, 0); }); // releases the pressed keys and buttons
    event([](GLFWwindow* w) { insideFocus(w, 1); });
    event([](GLFWwindow* w) {
        const char* paths[] = {"/tmp/a b", "C:\\\xC5\xBC.txt", ""};
        insideDrop(w, 3, paths);
    });
    return all;
}

void testWindow()
{
    std::vector<std::size_t> order; // every step once, then in random order
    std::vector<Raw> theirErrors;
    std::vector<std::string> theirStates;
    std::string theirEvents;
    {
        Library lib = start();
        const std::vector<Step> all = steps(*lib.monitors());
        std::minstd_rand random(1);
        for (std::size_t i = 0; i < 3000; ++i)
            order.push_back(i < all.size() ? i : random() % all.size());
        glfwDefaultWindowHints();
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        GLFWwindow* const w = glfwCreateWindow(300, 200, "test", nullptr, nullptr);
        rawCallbacks(w);
        theirStates.push_back(state(w));
        for (std::size_t i : order) {
            theirErrors.push_back(raw([&] { all[i].theirs(w); }));
            theirStates.push_back(state(w));
        }
        theirEvents = std::exchange(events, {});
        glfwDestroyWindow(w);
    }
    Library lib = start();
    const std::vector<Step> all = steps(*lib.monitors());
    Window w = open(lib);
    w.setHandlers(handlers(w));
    assert(state(w) == theirStates[0]);
    for (std::size_t i = 0; i < order.size(); ++i) {
        stale();
        same(theirErrors[i], errorOf(all[order[i]].ours(w)));
        assert(state(w) == theirStates[i + 1]);
        assert(state(w.handle()) == theirStates[i + 1]);
    }
    assert(std::exchange(events, {}) == theirEvents);
    for (const char* what : {"key", "character", "mouseButton", "cursorPosition", "scroll", "resize",
                             "framebufferResize", "close", "focus", "drop"})
        assert(theirEvents.find(std::string("\n") + what + " ") != std::string::npos);

    // Fix 1. Without its assert, C takes a negative size.
    assert(w.setWindowed({}, {9, 9})); // the last random step may have left it in full screen
    if (!cAsserts) {
        assert(raw([&] { glfwSetWindowSize(w.handle(), -1, -1); }).code == GLFW_NO_ERROR);
        assert(w.size()->width == -1);
    }
    assert(w.setSize({9, 9}));
    assert(is(w.setSize({-1, 5}), errc::invalid_value) && is(w.setSize({5, INT_MIN}), errc::invalid_value));
    assert(is(w.setWindowed({}, {-1, 5}), errc::invalid_value));
    assert(is(w.setFullscreen(lib.monitors()->at(0), {5, -1, 8, 8, 8, 60}), errc::invalid_value));
    assert(w.size()->width == 9 && !w.isFullscreen());
    using namespace std::string_literals;
    assert(is(w.setTitle("a\0b"s), errc::invalid_value)); // fix 8

    // Without handlers nothing happens; none are left over from before.
    w.setHandlers({});
    events.clear();
    insideKey(w.handle(), GLFW_KEY_A, 1, GLFW_PRESS, 0);
    insideFocus(w.handle(), 1);
    assert(events.empty());

    // A moved-from window.
    Window moved = std::move(w);
    assert(moved.size()->width == 9 && w.handle() == nullptr && w.shouldClose() && w.title().empty());
    assert(!w.pressed(glfw::Key::A) && !w.pressed(glfw::MouseButton::Left) && !w.isFullscreen());
    w.setShouldClose(false);
    w.setHandlers({});
    for (const Raw& r : {errorOf(w.size()), errorOf(w.framebufferSize()), errorOf(w.position()), errorOf(w.contentScale()),
                         errorOf(w.cursorPosition()), errorOf(w.cursorMode()), errorOf(w.show()), errorOf(w.hide()),
                         errorOf(w.attribute(glfw::Attribute::Focused)), errorOf(w.setSize({1, 1})),
                         errorOf(w.setPosition({1, 1})), errorOf(w.setTitle("x")), errorOf(w.focus()),
                         errorOf(w.setAttribute(glfw::Attribute::Floating, true)),
                         errorOf(w.setCursorMode(glfw::CursorMode::Normal)), errorOf(w.setWindowed({}, {1, 1})),
                         errorOf(w.setFullscreen(lib.monitors()->at(0), {5, 5, 8, 8, 8, 60})),
                         errorOf(w.makeContextCurrent()), errorOf(w.swapBuffers())})
        assert(r.code == GLFW_INVALID_VALUE && r.text == "The window was moved from");
    w = std::move(moved); // and back
    assert(w.size()->width == 9 && insideWindows() == 1);
    w = open(lib); // closes the old one
    assert(w.size()->width == 300 && insideWindows() == 1);
    Window& self = w;
    w = std::move(self);
    assert(w.size()->width == 300 && insideWindows() == 1);
    insideHighDpi();
    assert(w.framebufferSize()->width == 600 && w.framebufferSize()->height == 400 && w.size()->width == 300);
}

// --- Handlers that do more than look ----------------------------------------------------------------
std::function<void()> source; // what happens in the next pollEvents() or waitEvents()

Library startWithEvents()
{
    Library lib = start();
    insideEvents([] {
        if (source)
            std::exchange(source, nullptr)();
    });
    return lib;
}

template <class F>
bool throws(const char* what, F f)
{
    try {
        (void)f();
    } catch (const std::runtime_error& e) {
        return std::string(e.what()) == what;
    }
    return false;
}

void testExceptions()
{
    Library lib = startWithEvents();
    Window w = open(lib);
    GLFWwindow* const h = w.handle();
    std::string seen;
    glfw::Handlers handlers;
    handlers.character = [&](char32_t c) {
        seen += static_cast<char>(c);
        if (c < 'a')
            throw std::runtime_error(std::string(1, static_cast<char>(c)));
    };
    handlers.resize = [](glfw::Size) { throw std::runtime_error("resize"); };
    w.setHandlers(handlers);

    // Out of every function that handles events; the other events are not lost; the first exception wins.
    const auto type = [h] {
        for (const char c : {'x', 'A', 'y', 'B', 'z'})
            insideChar(h, static_cast<unsigned int>(c));
    };
    source = type;
    assert(throws("A", [&] { return lib.pollEvents(); }) && std::exchange(seen, {}) == "xAyBz");
    assert(lib.pollEvents()); // thrown once
    source = type;
    assert(throws("A", [&] { return lib.waitEvents(); }) && std::exchange(seen, {}) == "xAyBz");
    source = type;
    assert(throws("A", [&] { return lib.waitEvents(std::chrono::milliseconds(1500)); }));
    assert(insideCounts()->timeout == 1.5 && std::exchange(seen, {}) == "xAyBz");

    // From an event that a window function caused: the function returns, the next pollEvents() throws before it
    // handles (or waits for) other events.
    assert(w.setSize({11, 12}) && w.size()->width == 11);
    bool polled = false;
    source = [&] { polled = true; };
    assert(throws("resize", [&] { return lib.waitEvents(); }) && !polled);
    assert(lib.waitEvents() && polled);

    // An exception that nobody asks for ends with the library.
    assert(w.setSize({13, 14}));
}

void testErrorsInHandlers()
{
    Library lib = startWithEvents();
    Window w = open(lib);
    GLFWwindow* const h = w.handle();
    int ran = 0;
    glfw::Handlers handlers;
    handlers.close = [&] {
        ++ran;
        assert(w.size()); // does not see the error of the glfwPollEvents() it runs in
        assert(is(w.setCursorMode(static_cast<glfw::CursorMode>(1)), errc::invalid_enum));
        assert(is(w.swapBuffers(), errc::no_window_context));
        glfwSetInputMode(w.handle(), 1, 1); // an error left in GLFW
    };
    w.setHandlers(handlers);
    // Fix 9. In C the handler's error is all that is left.
    source = [h] {
        insideError(GLFW_PLATFORM_ERROR, "of the event loop");
        insideClose(h);
        insideClose(h);
    };
    const auto r = lib.pollEvents();
    assert(is(r, errc::platform_error) && r.error().message == "of the event loop" && ran == 2);
    source = [h] {
        insideClose(h);
        insideError(GLFW_PLATFORM_ERROR, "after the handler");
    };
    assert(lib.pollEvents().error().message == "after the handler");
    source = [h] { insideClose(h); };
    assert(lib.pollEvents() && ran == 4);
    // The same inside a window function that causes an event.
    handlers.resize = [&](glfw::Size) { glfwSetInputMode(w.handle(), 1, 1); };
    w.setHandlers(handlers);
    assert(w.setSize({7, 7}));
}

void testLifetimeInHandlers()
{
    static GLFWwindow* focused; // gets a focus event while GLFW destroys another window, as on Windows
    const auto focusEvent = [] {
        if (GLFWwindow* const f = std::exchange(focused, nullptr))
            insideFocus(f, 0);
    };
    { // Fix 4: a handler destroys its own window. GLFW still uses it, and sends one more event.
        Library lib = startWithEvents();
        std::optional<Window> w = open(lib);
        GLFWwindow* const h = w->handle();
        int seen = 0;
        glfw::Handlers handlers;
        handlers.character = [&](char32_t) {
            ++seen;
            w.reset();
            assert(insideWindows() == 1);
        };
        handlers.framebufferResize = [&](glfw::Size) {
            ++seen;
            w.reset();
        };
        handlers.resize = [&](glfw::Size) { ++seen; };
        w->setHandlers(handlers);
        source = [h] {
            insideChar(h, 'a');
            insideChar(h, 'b');
        };
        assert(lib.pollEvents() && seen == 1 && insideWindows() == 0);
        // The same in a window function: C sends framebufferResize, then resize.
        w = open(lib);
        w->setHandlers(handlers);
        assert(w->setSize({5, 5}) && seen == 2 && !w && insideWindows() == 0);
        // ... and in GLFW's own function: the window goes with the next wrapper call that can run handlers.
        w = open(lib);
        w->setHandlers(handlers);
        glfwSetWindowSize(w->handle(), 5, 5);
        assert(seen == 3 && !w && insideWindows() == 1);
        assert(lib.pollEvents() && insideWindows() == 0);
    }
    assert(!running());
    { // GLFW's own function again, and the handler destroys the last owners: GLFW runs until the next such call.
        std::optional<Library> lib = start();
        std::optional<Window> w = open(*lib);
        glfw::Handlers handlers;
        handlers.resize = [&](glfw::Size) {
            lib.reset();
            w.reset();
        };
        w->setHandlers(handlers);
        glfwSetWindowSize(w->handle(), 5, 5);
        assert(running() && insideWindows() == 1);
        assert(start().pollEvents());
        assert(!running()); // the temporary Library above was the last owner
    }
    { // The last owners go in a handler: GLFW ends when the outermost call returns, and the exception survives.
        std::optional<Library> lib = startWithEvents();
        std::optional<Window> w = open(*lib);
        GLFWwindow* const h = w->handle();
        glfw::Handlers handlers;
        handlers.close = [&] {
            lib.reset();
            w.reset();
            assert(running());
            throw std::runtime_error("the end");
        };
        w->setHandlers(handlers);
        source = [h] { insideClose(h); };
        assert(throws("the end", [&] { return lib->pollEvents(); }));
        assert(!running());
    }
    { // A handler moves its window, and replaces the handlers while one of them runs.
        Library lib = startWithEvents();
        Window w = open(lib);
        GLFWwindow* const h = w.handle();
        std::optional<Window> other;
        std::string seen;
        auto token = std::make_shared<int>(1);
        const std::weak_ptr<int> alive = token;
        glfw::Handlers second;
        second.character = [&](char32_t) { seen += '2'; };
        glfw::Handlers first;
        first.character = [&, token = std::move(token)](char32_t) {
            seen += '1';
            other = std::move(w);
            other->setHandlers(second);
            assert(!alive.expired()); // this lambda still exists
        };
        w.setHandlers(std::move(first));
        first = {};
        source = [h] {
            insideChar(h, 'a');
            insideChar(h, 'b');
        };
        assert(lib.pollEvents() && seen == "12" && !w.handle() && other->handle() == h && alive.expired());
        source = [h] { insideChar(h, 'c'); };
        assert(lib.pollEvents() && seen == "122");
    }
    { // Windows created in a handler, and one that is destroyed while another is.
        Library lib = startWithEvents();
        std::vector<Window> windows;
        std::optional<Window> a = open(lib), b = open(lib), c = open(lib);
        GLFWwindow* const h = a->handle();
        glfw::Handlers handlers;
        handlers.close = [&] {
            windows.push_back(open(lib));
            assert(is(lib.createWindow({0, 0}, "x"), errc::invalid_value));
            a.reset();
            assert(insideWindows() == 4);
        };
        a->setHandlers(handlers);
        focused = b->handle();
        glfw::Handlers onB;
        onB.focus = [&](bool) { c.reset(); };
        b->setHandlers(onB);
        insideOnDestroy(focusEvent);
        source = [h] { insideClose(h); };
        assert(lib.pollEvents() && !a && !c && insideWindows() == 2);
        insideOnDestroy(nullptr);
    }
    for (const bool move : {false, true}) { // A handler of another window touches the one that is just closing.
        Library lib = startWithEvents();
        Window main = open(lib);
        std::optional<Window> tool = open(lib), other;
        Window* const closing = &*tool;
        int seen = 0;
        glfw::Handlers handlers;
        handlers.focus = [&](bool) {
            ++seen;
            assert(!closing->handle() && closing->shouldClose());
            if (move)
                other = std::move(*closing);
            else
                tool.reset(); // in MSVC's library it still has a value here: ~Window() runs twice
        };
        main.setHandlers(handlers);
        focused = main.handle();
        insideOnDestroy(focusEvent);
        tool.reset();
        assert(seen == 1 && !tool && other.has_value() == move && insideWindows() == 1);
        insideOnDestroy(nullptr);
    }
    { // Fix 5.
        Library lib = startWithEvents();
        Window w = open(lib);
        GLFWwindow* const h = w.handle();
        int refused = 0;
        glfw::Handlers handlers;
        handlers.close = [&] {
            const auto no = std::make_error_code(std::errc::operation_not_permitted);
            refused += is(lib.pollEvents(), no) && is(lib.waitEvents(), no);
            refused += is(lib.waitEvents(std::chrono::seconds(1)), no);
            refused += Library::init().has_value(); // one more owner is fine
        };
        w.setHandlers(handlers);
        source = [h] { insideClose(h); };
        assert(lib.pollEvents() && refused == 3 && lib.pollEvents());
    }
    assert(!running());
}

void testWait()
{
    Library lib = startWithEvents();
    const double inf = std::numeric_limits<double>::infinity(), nan = std::numeric_limits<double>::quiet_NaN();
    for (double t : {-1.0, -1e-300, inf, -inf, nan}) {
        insideCounts()->timeout = 42;
        stale();
        const auto r = lib.waitEvents(std::chrono::duration<double>(t));
        assert(is(r, errc::invalid_value) && insideCounts()->timeout == 42);
        if (!cAsserts)
            same(raw([&] { glfwWaitEventsTimeout(t); }), errorOf(r));
    }
    for (double t : {0.0, -0.0, 0.25, 1e300}) {
        stale();
        assert(lib.waitEvents(std::chrono::duration<double>(t)) && insideCounts()->timeout == t);
    }
    assert(insideCounts()->events == 't');
    assert(lib.pollEvents() && insideCounts()->events == 'p');
    assert(lib.waitEvents() && insideCounts()->events == 'w');
    stale();
    assert(lib.postEmptyEvent());
}

// --- Monitors, gamepads, clipboard, time, contexts ---------------------------------------------------
void testMonitors()
{
    Library lib = start();
    stale();
    const std::vector<glfw::Monitor> all = *lib.monitors();
    int count = 0;
    GLFWmonitor** const theirs = glfwGetMonitors(&count);
    assert(all.size() == static_cast<std::size_t>(count) && count == 1);
    const glfw::Monitor& m = all[0];
    GLFWmonitor* const h = theirs[0];
    int a = 0, b = 0, c = 0, d = 0;
    assert(m.handle == h && m.name == glfwGetMonitorName(h) && !m.name.empty());
    glfwGetMonitorPos(h, &a, &b);
    assert(m.position.x == a && m.position.y == b);
    glfwGetMonitorPhysicalSize(h, &a, &b);
    assert(m.physicalSize.width == a && m.physicalSize.height == b && a != b);
    glfwGetMonitorWorkarea(h, &a, &b, &c, &d);
    assert(m.workAreaPosition.x == a && m.workAreaPosition.y == b && a != b);
    assert(m.workAreaSize.width == c && m.workAreaSize.height == d && c != d);
    float x = 0, y = 0;
    glfwGetMonitorContentScale(h, &x, &y);
    assert(m.contentScale.x == x && m.contentScale.y == y && x > 0);
    assert(std::memcmp(&m.mode, glfwGetVideoMode(h), sizeof m.mode) == 0 && m.mode.width > 0);
    const GLFWvidmode* const modes = glfwGetVideoModes(h, &count);
    assert(m.modes.size() == static_cast<std::size_t>(count) && count > 0);
    assert(std::memcmp(m.modes.data(), modes, m.modes.size() * sizeof(GLFWvidmode)) == 0);

    glfw::WindowOptions options = noApi();
    options.monitor = m;
    Window full = glfw::orThrow(lib.createWindow({800, 600}, "full screen", options));
    assert(full.isFullscreen() && glfwGetWindowMonitor(full.handle()) == h);
    Window w = open(lib);

    insidePlugMonitor();
    assert(lib.monitors()->size() == 2 && lib.monitors()->at(1).name == "Second");
    assert(w.setFullscreen(lib.monitors()->at(1), m.mode) && w.isFullscreen() && w.setWindowed({}, {9, 9}));

    // Fix 6: GLFW frees the monitor when it is unplugged; full.isFullscreen() ends by itself.
    for (const std::size_t left : {1u, 0u}) {
        insideUnplugMonitor();
        assert(lib.monitors()->size() == left && !full.isFullscreen());
        assert(is(lib.createWindow({800, 600}, "x", options), errc::invalid_value));
        assert(is(w.setFullscreen(m, m.mode), errc::invalid_value) && !w.isFullscreen());
    }
    options.monitor = glfw::Monitor{};
    assert(is(lib.createWindow({800, 600}, "x", options), errc::invalid_value));
}

void testGamepads()
{
    Library lib = start();
    stale();
    assert(lib.gamepads() && lib.gamepads()->empty());
    const char* const guid = "0123456789abcdef0123456789abcdef";
    const int unknown = insidePlugGamepad("ffffffffffffffffffffffffffffffff", 1, 1, 0); // no mapping: not a gamepad
    assert(glfwUpdateGamepadMappings("0123456789abcdef0123456789abcdef,Test Pad,a:b0,b:b1,start:b2,dpleft:b3,"
                                     "leftx:a0,righty:a1,lefttrigger:a2,"));
    const int id = insidePlugGamepad(guid, 3, 4, 0);
    assert(unknown == 0 && id == 1);

    std::minstd_rand random(2);
    for (int round = 0; round < 200; ++round) {
        for (int i = 0; i < 4; ++i)
            insideButton(id, i, static_cast<int>(random() % 2));
        for (int i = 0; i < 3; ++i)
            insideAxis(id, i, static_cast<float>(random() % 2001) / 1000.f - 1.f);
        GLFWgamepadstate theirs;
        assert(glfwGetGamepadState(id, &theirs));
        stale();
        const auto pads = lib.gamepads();
        ++compared;
        assert(pads && pads->size() == 1);
        const glfw::Gamepad& pad = pads->at(0);
        assert(pad.id == id && pad.name == "Test Pad" && pad.name == glfwGetGamepadName(id));
        for (int b = 0; b <= GLFW_GAMEPAD_BUTTON_LAST; ++b)
            assert(pad.pressed(static_cast<glfw::GamepadButton>(b)) == (theirs.buttons[b] == GLFW_PRESS));
        for (int i = 0; i <= GLFW_GAMEPAD_AXIS_LAST; ++i)
            assert(pad.axis(static_cast<glfw::GamepadAxis>(i)) == theirs.axes[i]);
    }
    insideUnplugGamepad(id);
    assert(lib.gamepads()->empty());
    insideUnplugGamepad(unknown);
}

void testClipboard()
{
    Library lib = start();
    // Fix 7. On the Null platform C returns NULL and sets no error.
    assert(raw([] { assert(!glfwGetClipboardString(nullptr)); }).code == GLFW_NO_ERROR);
    stale();
    assert(is(lib.clipboard(), errc::format_unavailable));
    for (const std::string& text : {std::string("za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87"), std::string(),
                                    std::string("\xFF\n"), std::string(1 << 20, 'x')}) {
        stale();
        assert(lib.setClipboard(text) && glfwGetClipboardString(nullptr) == text);
        stale();
        assert(lib.clipboard() && *lib.clipboard() == text);
    }
    using namespace std::string_literals;
    assert(is(lib.setClipboard("a\0b"s), errc::invalid_value) && lib.clipboard()->size() == 1 << 20); // fix 8
}

void testTime()
{
    Library lib = start();
    const double a = glfwGetTime(), b = lib.time(), c = glfwGetTime();
    assert(0 <= a && a <= b && b <= c);
}

void testContexts()
{
    Library lib = start();
    // Without a current context.
    const Raw interval = raw([] { glfwSwapInterval(1); });
    const Raw address = raw([] { assert(!glfwGetProcAddress("glClear")); });
    stale();
    same(interval, errorOf(glfw::swapInterval(1)));
    stale();
    same(address, errorOf(glfw::getProcAddress("glClear")));

    Window w = open(lib), other = open(lib);
    insideContext(w.handle()); // the Null platform has no OpenGL: these are pretended contexts
    insideContext(other.handle());
    stale();
    assert(w.makeContextCurrent() && glfwGetCurrentContext() == w.handle());
    assert(other.makeContextCurrent() && glfwGetCurrentContext() == other.handle());
    stale();
    assert(w.swapBuffers() && insideCounts()->swapped == w.handle()); // needs no current context
    stale();
    assert(glfw::swapInterval(-1) && insideCounts()->interval == -1);
    stale();
    assert(*glfw::getProcAddress("glClear") == glfwGetProcAddress("glClear"));
    stale();
    assert(is(glfw::getProcAddress("glNoSuchFunction"), errc::api_unavailable)); // fix 7
    other = std::move(w); // destroys the window whose context is current
    assert(!glfwGetCurrentContext());
}

void testVulkan()
{
    Library lib = start();
    std::uint32_t count = 0;
    const char** names = nullptr;
    const Raw theirs = raw([&] { names = glfwGetRequiredInstanceExtensions(&count); });
    stale();
    const auto ours = lib.requiredVulkanExtensions();
    if (names)
        assert(ours && *ours == std::vector<const char*>(names, names + count) && count > 0);
    else if (theirs.code)
        same(theirs, errorOf(ours)); // no Vulkan loader on this machine
    else
        assert(is(ours, errc::api_unavailable)); // fix 7: a loader without surfaces
    std::printf("Vulkan: %s\n", ours ? "yes" : ours.error().message.c_str());
}

} // namespace

int main()
{
#ifdef _MSC_VER // a failed assert prints and exits instead of opening a dialog
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
#endif
    testCategory();
    testInit();
    testHints();
    testCreateErrors();
    testWindow();
    testExceptions();
    testErrorsInHandlers();
    testLifetimeInHandlers();
    testWait();
    testMonitors();
    testGamepads();
    testClipboard();
    testTime();
    testContexts();
    testVulkan();
    assert(!running());
    std::printf("%d comparisons with raw GLFW, %d of them errors\n", compared, errors);
}
