<p align="center">
  <img width="500" src="docs/logo.svg" alt="glfw-cpp: windows and input for modern C++">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-17%20%7C%2023-f43f5e?style=flat-square" alt="C++17 and C++23">
  <img src="https://img.shields.io/badge/GLFW-3.5.1-fb923c?style=flat-square" alt="GLFW 3.5.1">
  <img src="https://img.shields.io/badge/wrapper-one%20header-0ea5e9?style=flat-square" alt="the wrapper is one header">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-3fb950?style=flat-square" alt="MIT license"></a>
</p>

<p align="center">
  <a href="#-quick-start">Quick start</a> ·
  <a href="#-api">API</a> ·
  <a href="#-errors">Errors</a> ·
  <a href="#-differences-from-the-c-api">Differences from C</a>
</p>

<h1></h1>

<img align="right" width="50%" src="docs/typed.svg" alt="The same job: 29 lines in C, 14 with glfw-cpp">

**The GLFW you know, without the pain of C.**

A small C++17/C++23 wrapper for [GLFW](https://www.glfw.org/) 3.5.1, the C library for windows, keyboard, mouse, gamepads and OpenGL contexts.

- **Easy:** events go to normal lambdas, and window settings are one structure.
- **Safe:** the library and windows close themselves in any order, and a lambda can throw.
- **Clear:** errors are values (`std::expected`) with a text, or exceptions with `glfw::orThrow`.
- **Small:** one header, C++17 or C++23.
- **Tested:** over 4300 comparisons with the C library.

<br clear="right">

## 🚀 Quick start

### Step 1. Add it to your project

<details>
<summary><b>As a subfolder</b></summary>
<br>

```cmake
add_subdirectory(glfw-cpp)
target_link_libraries(my_app PRIVATE glfw_cpp::glfw_cpp)
```

</details>

<details>
<summary><b>As an installed package</b></summary>
<br>

First `cmake --install build --prefix <folder>`, then:

```cmake
find_package(glfw_cpp CONFIG REQUIRED) # with -DCMAKE_PREFIX_PATH=<folder>
target_link_libraries(my_app PRIVATE glfw_cpp::glfw_cpp)
```

The install puts `GLFW/glfw3.h`, the GLFW library and the two C++17 headers in `glfw_cpp` subfolders, so it does not overwrite the files of a system GLFW.

</details>

### Step 2. Use it

```cpp
#include <glfw.hpp>
#include <cstdio>
#include <exception>

int main()
try {
    auto lib = glfw::orThrow(glfw::Library::init());
    glfw::WindowOptions options;
    options.contextVersionMajor = 3;
    options.contextVersionMinor = 3;
    options.profile = glfw::Profile::Core;
    auto window = glfw::orThrow(lib.createWindow({800, 600}, "Hello", options));

    glfw::Handlers h;
    h.key = [&](const glfw::KeyEvent& e) {
        if (e.key == glfw::Key::Escape && e.action == glfw::Action::Press)
            window.setShouldClose(true);
    };
    h.framebufferResize = [](glfw::Size s) { std::printf("%d x %d pixels\n", s.width, s.height); };
    window.setHandlers(h);

    glfw::orThrow(window.makeContextCurrent());
    glfw::orThrow(glfw::swapInterval(1)); // vsync; after makeContextCurrent
    while (!window.shouldClose()) {
        // draw here
        glfw::orThrow(window.swapBuffers());
        glfw::orThrow(lib.pollEvents());
    }
} catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what()); // e.g. no OpenGL 3.3
    return 1;
}
```

The same without exceptions: every function that can fail returns a `glfw::Result`.

```cpp
auto window = lib.createWindow({800, 600}, "Hello");
if (!window)
    std::fprintf(stderr, "%s\n", window.error().message.c_str());
```

Full screen, in the current mode of the main monitor:

```cpp
const auto monitors = glfw::orThrow(lib.monitors());
if (!monitors.empty()) // the main monitor is the first
    glfw::orThrow(window.setFullscreen(monitors[0], monitors[0].mode));
```

## 📖 API

| Call | What it does |
|---|---|
| `glfw::Library::init(platform = Platform::Any)` | Starts GLFW (`glfwInit`) or gives one more owner of the one that already works. |
| `Library::createWindow(size, title, options = {})` | Creates a window. All settings are in `glfw::WindowOptions`, nothing stays for the next window. |
| `Library::pollEvents()` | Calls the handlers for waiting events. |
| `Library::waitEvents()`, `waitEvents(timeout)` | The same, but sleeps until the first event, at most `timeout` (`std::chrono`). |
| `Library::postEmptyEvent()` | Wakes up `waitEvents`, from any thread. |
| `Library::monitors()` | Monitors as normal values: name, position, size, scale, work area, modes. |
| `Library::gamepads()` | Connected gamepads with their state: `pressed(GamepadButton::A)`, `axis(GamepadAxis::LeftX)`. |
| `Library::clipboard()`, `setClipboard(text)` | The clipboard, UTF-8. |
| `Library::time()` | Seconds from the start of GLFW. |
| `Library::requiredVulkanExtensions()` | Extensions for `VkInstance` (`glfwGetRequiredInstanceExtensions`). |
| `Window::setHandlers(handlers)` | Sets all handlers at once (see below). |
| `Window::size`, `framebufferSize`, `position`, `contentScale`, `title`, `cursorPosition` | Reading; `setSize`, `setPosition`, `setTitle` change them. |
| `Window::show`, `hide`, `focus`, `shouldClose`, `setShouldClose` | As in C. |
| `Window::attribute(a)`, `setAttribute(a, on)` | `Attribute::Resizable`, `Floating`, `Focused`, `Iconified`, ... |
| `Window::setFullscreen(monitor, mode)`, `setWindowed(position, size)`, `isFullscreen` | Full screen and back (`glfwSetWindowMonitor`). |
| `Window::pressed(key)`, `pressed(mouseButton)` | Is a key or a button pressed. |
| `Window::cursorMode`, `setCursorMode(mode)` | `CursorMode::Normal`, `Hidden`, `Disabled` (a 3D camera), `Captured`. |
| `Window::makeContextCurrent`, `swapBuffers`, `glfw::swapInterval(n)` | The OpenGL context. |
| `glfw::getProcAddress(name)` | The address of an OpenGL function. A loader gets the C function directly: `gladLoadGL(glfwGetProcAddress)`. |
| `Window::handle()` | The raw `GLFWwindow*` for C functions that are not here, and for libraries like Dear ImGui. |
| `glfw::Result<T>` | `glfw::expected<T, glfw::Error>` |
| `glfw::expected`, `glfw::span` | `std::expected` and `std::span` when the standard library has them (C++23, C++20); in C++17 `tl::expected` and `nonstd::span` (span-lite) with almost the same interface. |
| `glfw::orThrow(result)` | Returns the value or throws `std::system_error` with the same code. |

<details>
<summary><b>Good to know</b></summary>
<br>

- `glfw.hpp` includes `GLFW/glfw3.h` with `GLFW_INCLUDE_NONE`, so without the OpenGL header of the system: you can include a loader (glad, GLEW) before it or after it.
- `clientApi = ClientApi::NoApi` gives a window without OpenGL, e.g. for Vulkan. A C function then creates the surface: `glfwCreateWindowSurface(instance, window.handle(), nullptr, &surface)` (include `vulkan/vulkan.h` before `glfw.hpp`).
- Window sizes are in screen coordinates, not always in pixels. For `glViewport` use `framebufferSize`.

</details>

## ⏳ Lifetime

- GLFW works as long as **at least one `Library` or `Window`** exists. So a window can outlive the `Library` object, the order of destroying does not matter, and a second `Library::init()` breaks nothing.
- A second `Library::init()` with another platform than the working one is the error `platform_unavailable`.
- You can move a `Window`, but you cannot copy it. An object after a move behaves like a closed window: `shouldClose()` is `true`, and functions that return a `Result` give `invalid_value`.
- A `Monitor` is the state from the moment of the call of `monitors()`. Using a monitor that is no longer there is `invalid_value`.
- Do not call `glfwInit` or `glfwTerminate` next to the wrapper, and do not change the user pointer or the callbacks of a window. The exception is libraries that call the previous callbacks, like Dear ImGui.

## 🎮 Handlers

`glfw::Handlers` has the fields `key`, `character`, `mouseButton`, `cursorPosition`, `scroll`, `resize`, `framebufferResize`, `close`, `focus` and `drop`. Each one can stay empty.

- Handlers are called in `pollEvents` and `waitEvents`, but also in window functions that cause an event, e.g. in `setSize`.
- **A handler can throw an exception.** It does not go through the C code: the current or the next `pollEvents` or `waitEvents` throws it, only after the other events are handled (none is lost). The first of several exceptions stays.
- **A handler can destroy or move any window, also its own**, and the `Library` object. A destroyed window gets no more events, and really disappears when the function of the wrapper in which the handler ran returns (after a C function called through `handle()`: in the next call that can run handlers, e.g. `pollEvents`; until then GLFW also works, even without an owner). Only do not assign a new window to a `Window` object that is just being destroyed.
- A handler can replace the handlers and create windows. It cannot call `pollEvents` or `waitEvents`: it gets `std::errc::operation_not_permitted`.
- `close` is called when `shouldClose()` is already `true`; `setShouldClose(false)` refuses to close.

## 🧵 Threads

GLFW is made for the **main thread**, and the wrapper does not hide this: there are no locks here. From any thread you can call only `postEmptyEvent`, `time`, `requiredVulkanExtensions`, `makeContextCurrent`, `swapBuffers`, `swapInterval`, `getProcAddress`, and `shouldClose` and `setShouldClose` (these two without synchronization). Every window and the last `Library` must also disappear in the main thread.

## 🚨 Errors

`result.error()` is `glfw::Error { std::error_code code; std::string message; }`. `code` has the value of `GLFW_*` from C and the category `glfw::category()` with the name `"glfw"`. Compare it with `glfw::errc`: `e.code == glfw::errc::api_unavailable`. The names are the names from C without `GLFW_`, in small letters. `message` is the text from `glfwGetError`, e.g. `WGL: Driver does not support OpenGL version 9.0`.

GLFW keeps an error until somebody asks about it. The wrapper clears it before each call and reads it just after, so an old error is never reported as a new one.

| `glfw::errc` | When |
|---|---|
| `platform_unavailable` | there is no screen (Wayland then reports `platform_error`), GLFW was built without this platform, or it already works on another one |
| `invalid_value` | a wrong size, time, version or profile of OpenGL; a NUL character in a text; a disconnected monitor; a window after a move |
| `invalid_enum` | a value outside the enum; an attribute that can only be read in `setAttribute` |
| `api_unavailable`, `version_unavailable`, `format_unavailable` | there is no such OpenGL or Vulkan here; `format_unavailable` also for a clipboard without text |
| `no_window_context`, `no_current_context` | a window without OpenGL; no context is current in this thread |
| `feature_unavailable`, `feature_unimplemented` | the platform cannot do it, e.g. the position of a window in Wayland |
| `platform_error` | a system error, the text is in `message` |
| `not_initialized` | a `Library` after a move |

## 🔍 Differences from the C API

The wrapper does exactly the same as the C API. The test makes the same calls in raw GLFW and in the wrapper and compares the error code, its text, the full state of the window and all events: over 4300 comparisons, over 1700 of them with an error. The differences below are there on purpose. They are fixes:

<details>
<summary><b>Show all 9 differences</b></summary>
<br>

1. **A negative size and a wrong time** are `invalid_value`. C has an `assert` there, which ends the program in Debug, and in Release `glfwSetWindowSize` accepts a negative size.
2. **A second `Library`** shares GLFW. In C the first `glfwTerminate` ends the library for everybody.
3. **Settings of a window do not pass to the next window.** In C the hints stay until you change them back.
4. **A handler can destroy its window and throw an exception.** In C the first is a use of freed memory, the second is undefined behavior.
5. **`pollEvents` in a handler** is the error `operation_not_permitted`; C forbids it, but does not check.
6. **A disconnected monitor** is `invalid_value`; C reads freed memory.
7. **`NULL` without an error** from C is also an error, e.g. an OpenGL function that does not exist is `api_unavailable`.
8. **A NUL character in a title or the clipboard** is `invalid_value`; C silently cuts the text.
9. **The error of a call is not lost** when a handler that uses GLFW itself runs during it.

</details>

## 🔧 For developers

<details>
<summary><b>Build and test</b></summary>
<br>

You need CMake 3.24 or newer and a compiler with C++17 or newer. CMake downloads GLFW with FetchContent (git, the release tag from the first `GIT_TAG` in `CMakeLists.txt`) and builds it with its own CMake files as a static library, without examples, tests and documentation. It also downloads two headers that replace missing types in C++17: [tl::expected](https://github.com/TartanLlama/expected) v1.3.1 and [span-lite](https://github.com/martinmoene/span-lite) v0.11.0. C++23 does not use them.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
```

```powershell
cmake --build build --config Release
```

```powershell
ctest --test-dir build -C Release --output-on-failure
```

### Linux: the X11 and Wayland packages

To build, GLFW needs the headers of X11 and Wayland. In Debian and Ubuntu:

```bash
sudo apt install xorg-dev libwayland-dev libxkbcommon-dev pkg-config
```

When the packages of one of them are missing, CMake turns it off and writes what is missing. **When both are missing, CMake shows a warning** (`CMake Warning`), and for an installed package `find_package` also shows it in every project that uses it: such a library compiles, but `Library::init()` returns `platform_unavailable`, because it has nothing to open a window with. `-DGLFW_BUILD_X11=ON` or `-DGLFW_BUILD_WAYLAND=ON` set by hand turns this check off, and a missing package is then an error of GLFW.

### What the test checks, and what it does not

The test does not need a screen and shows nothing: it works on the platform `Platform::Null` built into GLFW. It has one fake monitor of 1920 x 1080, windows without graphics and a clipboard in memory. It has no events, gamepads or OpenGL, so `test/inside.c` calls internal functions of GLFW through which real platforms report events too, and puts in a fake gamepad and a fake context.

**Not checked automatically:** real windows in Windows, X11, Wayland and macOS, real OpenGL and Vulkan, real keyboards, mice and gamepads, a change of the monitor mode. macOS was not built at all.

</details>

<details>
<summary><b>CI</b></summary>
<br>

- **CI** (`.github/workflows/ci.yml`) builds the project and runs the tests on every push to `main` and every PR: GCC and Clang on Ubuntu, MSVC on Windows, in Debug and Release (C++23), GCC in C++17, and GCC with ASan and UBSan (leaks, double free, access outside a buffer, undefined behavior). After the tests it installs the package and builds `test/consumer` with `find_package`, like another project would.
- **Upstream** (`.github/workflows/upstream.yml`) checks every Monday if there is a newer GLFW release tag. If yes, it updates the first `GIT_TAG`, builds, runs the tests and opens an issue `Upstream <tag>: tests passed/failed` with the result and a ready change for `CMakeLists.txt` (one issue for each release). You can also start it by hand (Actions → Upstream → Run workflow). It sees only tags with three numbers, like `3.5.1`; GLFW has also had two (`3.4`), and it does not notice such a release.
- The Ubuntu machines in CI do not have the X11 and Wayland packages, so GLFW is built there only with the Null platform: **the X11 and Wayland backends are not even compiled in CI.**

</details>

## 🚧 Limits

- Not supported: cursors and window icons, native handles (`glfw3native.h`), your own allocators, joysticks other than gamepads, your own gamepad mappings, sharing OpenGL objects between windows, limits of the size and shape of a window, minimizing and maximizing from code, the events `refresh`, move, scale change, cursor enter and monitor connected, raw mouse motion, gamma, names of keys. The window functions are available in C through `Window::handle()`.
- When a monitor is being disconnected, GLFW changes the size of full screen windows before it forgets the monitor. The `resize` handler must not put the window back on this monitor then: GLFW would later use freed memory.
- In Windows moving a window and changing its size with the mouse stop `pollEvents` until the button is released (the system works like this); the handlers `resize` and `framebufferResize` are called all the time and can draw.
- When there is no memory for a `std::function`, `std::string` or `std::vector`, you get `std::bad_alloc`.

## 📄 License

GLFW uses the zlib/libpng license (file `LICENSE.md` in its source) and is linked statically here: you can use it also in closed programs, and you do not have to name it in the documentation. The wrapper itself uses the MIT license (file `LICENSE`). The two C++17 headers installed with the package have their own licenses: tl::expected CC0, span-lite Boost Software License 1.0.

---

🤖 AI model used: Claude Opus 5.6 eXtra
