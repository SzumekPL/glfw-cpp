cmake_minimum_required(VERSION 3.24)
project(glfw_cpp LANGUAGES C CXX)

include(FetchContent)
include(GNUInstallDirs)
# The static library only: no examples, tests or documentation, and no install rules of its own.
set(GLFW_LIBRARY_TYPE STATIC)
set(GLFW_BUILD_EXAMPLES OFF)
set(GLFW_BUILD_TESTS OFF)
set(GLFW_BUILD_DOCS OFF)
set(GLFW_INSTALL OFF)

# GLFW stops with an error when the development packages of X11 or Wayland are missing. Here the backend is
# switched off instead, with a message. Set GLFW_BUILD_X11 or GLFW_BUILD_WAYLAND yourself to skip the check.
set(glfw_cpp_no_backend FALSE)
set(glfw_cpp_missing "")
if(UNIX AND NOT APPLE)
    if(NOT DEFINED GLFW_BUILD_X11)
        find_package(X11 QUIET)
        foreach(header Xrandr Xinerama Xkb Xcursor Xi Xshape) # those GLFW's src/CMakeLists.txt asks for
            if(NOT X11_FOUND OR NOT X11_${header}_INCLUDE_PATH)
                set(GLFW_BUILD_X11 OFF)
            endif()
        endforeach()
        if(DEFINED GLFW_BUILD_X11)
            list(APPEND glfw_cpp_missing GLFW_BUILD_X11)
            message(NOTICE "glfw_cpp: X11 development files not found, building without X11. "
                           "On Debian and Ubuntu install: xorg-dev")
        endif()
    endif()
    if(NOT DEFINED GLFW_BUILD_WAYLAND)
        find_program(WAYLAND_SCANNER_EXECUTABLE NAMES wayland-scanner)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(glfw_cpp_wayland QUIET
                wayland-client>=0.2.7 wayland-cursor>=0.2.7 wayland-egl>=0.2.7 xkbcommon>=0.5.0)
        endif()
        if(NOT WAYLAND_SCANNER_EXECUTABLE OR NOT glfw_cpp_wayland_FOUND)
            set(GLFW_BUILD_WAYLAND OFF)
            list(APPEND glfw_cpp_missing GLFW_BUILD_WAYLAND)
            message(NOTICE "glfw_cpp: Wayland development files not found, building without Wayland. "
                           "On Debian and Ubuntu install: libwayland-dev libxkbcommon-dev pkg-config")
        endif()
    endif()
endif()
FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.5.1 # .github/upstream-check.sh reads and bumps this line
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(glfw)
foreach(option IN LISTS glfw_cpp_missing) # GLFW cached the OFF: forget it, so the next configure looks again
    unset(${option} CACHE)
endforeach()
if(UNIX AND NOT APPLE AND NOT GLFW_BUILD_X11 AND NOT GLFW_BUILD_WAYLAND)
    set(glfw_cpp_no_backend TRUE)
    message(WARNING "glfw_cpp: GLFW is built without X11 and Wayland. Programs will compile, but "
                    "glfw::Library::init() will fail with platform_unavailable: only Platform::Null, which has no "
                    "screen, is left. Install the packages named above and configure again.")
endif()

# C++17 stand-ins for std::expected and std::span (header-only; the header picks std:: when it can).
# SOURCE_SUBDIR points nowhere on purpose: we only need their headers, not their CMake projects.
FetchContent_Declare(tl_expected
    GIT_REPOSITORY https://github.com/TartanLlama/expected.git
    GIT_TAG        v1.3.1
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  none)
FetchContent_Declare(span_lite
    GIT_REPOSITORY https://github.com/martinmoene/span-lite.git
    GIT_TAG        v0.11.0
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  none)
FetchContent_MakeAvailable(tl_expected span_lite)

add_library(glfw_cpp INTERFACE)
add_library(glfw_cpp::glfw_cpp ALIAS glfw_cpp) # same name as after find_package
target_include_directories(glfw_cpp INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${tl_expected_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${span_lite_SOURCE_DIR}/include>
    # glfw_cpp/ first: our GLFW/glfw3.h and stand-ins win over other copies in the same prefix
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/glfw_cpp>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(glfw_cpp INTERFACE glfw)
target_compile_features(glfw_cpp INTERFACE cxx_std_17)

# cmake --install, then find_package(glfw_cpp CONFIG) + glfw_cpp::glfw_cpp.
install(FILES include/glfw.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
# GLFW's headers, its library and the stand-ins in subdirectories, so they never overwrite another package's copy
# of the same files (a system GLFW installs GLFW/glfw3.h and libglfw3 too).
install(FILES ${glfw_SOURCE_DIR}/include/GLFW/glfw3.h ${glfw_SOURCE_DIR}/include/GLFW/glfw3native.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/glfw_cpp/GLFW)
install(FILES ${tl_expected_SOURCE_DIR}/include/tl/expected.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/glfw_cpp/tl)
install(FILES ${span_lite_SOURCE_DIR}/include/nonstd/span.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/glfw_cpp/nonstd)
install(TARGETS glfw_cpp glfw EXPORT glfw_cpp-targets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}/glfw_cpp)
install(EXPORT glfw_cpp-targets NAMESPACE glfw_cpp:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/glfw_cpp)
configure_file(cmake/glfw_cpp-config.cmake.in glfw_cpp-config.cmake @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/glfw_cpp-config.cmake DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/glfw_cpp)

enable_testing()
# test/inside.c reaches into GLFW: the platform without a screen has no input of its own. It is compiled as a
# part of GLFW is, with the same definitions and include directories.
add_executable(glfw_test test/glfw_test.cpp test/inside.c)
target_link_libraries(glfw_test PRIVATE glfw_cpp)
set_source_files_properties(test/inside.c PROPERTIES
    COMPILE_DEFINITIONS "$<TARGET_PROPERTY:glfw,COMPILE_DEFINITIONS>"
    INCLUDE_DIRECTORIES "$<TARGET_PROPERTY:glfw,INCLUDE_DIRECTORIES>")
add_test(NAME glfw_test COMMAND glfw_test)
