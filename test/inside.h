// See inside.c. Include GLFW/glfw3.h (or glfw.hpp) first.
#pragma once
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct insideCalls {
    char events;         // the last function that handled events: p(oll), w(ait) or t(imeout)
    double timeout;      // of the last glfwWaitEventsTimeout
    GLFWwindow* swapped; // by the last glfwSwapBuffers
    int interval;        // of the last glfwSwapInterval
} insideCalls;
insideCalls* insideCounts(void);

// These three last until glfwTerminate.
void insideEvents(void (*source)(void)); // what glfwPollEvents and both glfwWaitEvents functions call
void insideOnDestroy(void (*hook)(void)); // called in the middle of every glfwDestroyWindow

void insideHighDpi(void); // framebuffers are twice as large as their windows

int insideWindows(void); // that exist in GLFW
size_t insideHints(void* out, size_t room); // copies all window hints; the size they need
void insideError(int code, const char* text); // NULL: with the text GLFW has for the code

void insideKey(GLFWwindow* w, int key, int scancode, int action, int mods);
void insideChar(GLFWwindow* w, unsigned int c);
void insideMouseButton(GLFWwindow* w, int button, int action, int mods);
void insideCursor(GLFWwindow* w, double x, double y);
void insideScroll(GLFWwindow* w, double x, double y);
void insideClose(GLFWwindow* w);
void insideFocus(GLFWwindow* w, int focused);
void insideDrop(GLFWwindow* w, int count, const char** paths);

void insidePlugMonitor(void);   // as the last one
void insideUnplugMonitor(void); // the first one

int insidePlugGamepad(const char* guid, int axes, int buttons, int hats);
void insideUnplugGamepad(int id);
void insideAxis(int id, int axis, float value);
void insideButton(int id, int button, int down);

void insideContext(GLFWwindow* w); // gives a window without a context a pretended one
#ifdef __cplusplus
}
#endif
