// Reaches into GLFW, for tests only: the Null platform has no events, gamepads or OpenGL of its own.
// Events go through GLFW's own _glfwInput* functions, which the real platforms call too.
#include "internal.h"
#include "inside.h"

#include <string.h>

static void (*eventSource)(void);
static void (*destroyHook)(void);
static void (*realDestroyWindow)(_GLFWwindow*);
static insideCalls calls;

static void process(void)
{
    if (eventSource)
        eventSource();
}

static void pollEvents(void)
{
    calls.events = 'p';
    process();
}

static void waitEvents(void)
{
    calls.events = 'w';
    process();
}

static void waitEventsTimeout(double timeout)
{
    calls.events = 't';
    calls.timeout = timeout;
    process();
}

static void destroyWindow(_GLFWwindow* window)
{
    if (destroyHook)
        destroyHook();
    realDestroyWindow(window);
}

void insideEvents(void (*source)(void))
{
    eventSource = source;
    _glfw.platform.pollEvents = pollEvents;
    _glfw.platform.waitEvents = waitEvents;
    _glfw.platform.waitEventsTimeout = waitEventsTimeout;
}

void insideOnDestroy(void (*hook)(void))
{
    destroyHook = hook;
    if (_glfw.platform.destroyWindow != destroyWindow)
        realDestroyWindow = _glfw.platform.destroyWindow;
    _glfw.platform.destroyWindow = destroyWindow;
}

insideCalls* insideCounts(void) { return &calls; }

int insideWindows(void)
{
    int n = 0;
    for (const _GLFWwindow* w = _glfw.windowListHead; w; w = w->next)
        ++n;
    return n;
}

size_t insideHints(void* out, size_t room)
{
    if (room) // memcpy to NULL is not allowed, even of 0 bytes
        memcpy(out, &_glfw.hints, room < sizeof(_glfw.hints) ? room : sizeof(_glfw.hints));
    return sizeof(_glfw.hints);
}

void insideError(int code, const char* text) { _glfwInputError(code, text ? "%s" : NULL, text); }

void insideKey(GLFWwindow* w, int key, int scancode, int action, int mods)
{
    _glfwInputKey((_GLFWwindow*) w, key, scancode, action, mods);
}
void insideChar(GLFWwindow* w, unsigned int c) { _glfwInputChar((_GLFWwindow*) w, c, 0, GLFW_TRUE); }
void insideMouseButton(GLFWwindow* w, int button, int action, int mods)
{
    _glfwInputMouseClick((_GLFWwindow*) w, button, action, mods);
}
void insideCursor(GLFWwindow* w, double x, double y) { _glfwInputCursorPos((_GLFWwindow*) w, x, y); }
void insideScroll(GLFWwindow* w, double x, double y) { _glfwInputScroll((_GLFWwindow*) w, x, y); }
void insideClose(GLFWwindow* w) { _glfwInputWindowCloseRequest((_GLFWwindow*) w); }
void insideFocus(GLFWwindow* w, int focused) { _glfwInputWindowFocus((_GLFWwindow*) w, focused); }
void insideDrop(GLFWwindow* w, int count, const char** paths) { _glfwInputDrop((_GLFWwindow*) w, count, paths); }

static void framebufferSize(_GLFWwindow* window, int* width, int* height)
{
    _glfw.platform.getWindowSize(window, width, height);
    *width *= 2;
    *height *= 2;
}
void insideHighDpi(void) { _glfw.platform.getFramebufferSize = framebufferSize; }

void insidePlugMonitor(void)
{
    _glfwInputMonitor(_glfwAllocMonitor("Second", 300, 200), GLFW_CONNECTED, _GLFW_INSERT_LAST);
}
void insideUnplugMonitor(void) { _glfwInputMonitor(_glfw.monitors[0], GLFW_DISCONNECTED, 0); }

// --- A gamepad ---------------------------------------------------------------------------------------
static GLFWbool pollJoystick(_GLFWjoystick* js, int mode)
{
    (void) mode;
    return js->connected;
}

int insidePlugGamepad(const char* guid, int axes, int buttons, int hats)
{
    _GLFWjoystick* const js = _glfwAllocJoystick("test", guid, axes, buttons, hats);
    _glfw.platform.pollJoystick = pollJoystick;
    _glfwInputJoystick(js, GLFW_CONNECTED);
    return (int) (js - _glfw.joysticks);
}
void insideUnplugGamepad(int id)
{
    _glfwInputJoystick(_glfw.joysticks + id, GLFW_DISCONNECTED);
    _glfwFreeJoystick(_glfw.joysticks + id);
}
void insideAxis(int id, int axis, float value) { _glfwInputJoystickAxis(_glfw.joysticks + id, axis, value); }
void insideButton(int id, int button, int down)
{
    _glfwInputJoystickButton(_glfw.joysticks + id, button, (char) down);
}

// --- An OpenGL context -------------------------------------------------------------------------------
static void makeCurrent(_GLFWwindow* window) { _glfwPlatformSetTls(&_glfw.contextSlot, window); }
static void swapBuffers(_GLFWwindow* window) { calls.swapped = (GLFWwindow*) window; }
static void swapInterval(int interval) { calls.interval = interval; }
static void glFunction(void) {}
static GLFWglproc getProcAddress(const char* name) { return strcmp(name, "glClear") == 0 ? glFunction : NULL; }

void insideContext(GLFWwindow* w)
{
    _GLFWwindow* const window = (_GLFWwindow*) w;
    window->context.client = GLFW_OPENGL_API;
    window->context.source = GLFW_NATIVE_CONTEXT_API;
    window->context.makeCurrent = makeCurrent;
    window->context.swapBuffers = swapBuffers;
    window->context.swapInterval = swapInterval;
    window->context.getProcAddress = getProcAddress;
}
