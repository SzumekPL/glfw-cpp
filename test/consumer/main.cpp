#ifdef _WIN32
#include <windows.h> // without NOMINMAX on purpose: its macros must not break glfw.hpp
#endif
#include <glfw.hpp>

int main()
{
    auto lib = glfw::Library::init(glfw::Platform::Null); // no screen
    if (!lib)
        return 1;
    glfw::WindowOptions options;
    options.clientApi = glfw::ClientApi::NoApi;
    const auto good = lib->createWindow({640, 480}, "Hello", options);
    const auto bad = lib->createWindow({0, 480}, "Hello", options);
    return good && good->size()->width == 640 && !bad && bad.error().code == glfw::errc::invalid_value ? 0 : 1;
}
