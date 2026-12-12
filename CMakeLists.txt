cmake_minimum_required(VERSION 3.16)

project(Main)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG ${PROJECT_SOURCE_DIR}/bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE ${PROJECT_SOURCE_DIR}/bin)

add_compile_definitions(GLFW_INCLUDE_NONE)

include_directories(
    include
    external/glad/include
    external/glfw/include
    external/stb_image/include
    external/glm/include
    external/imgui
    external/imgui/backends
)

aux_source_directory(src MAIN_SRC_FILE)
aux_source_directory(external/glad/src MAIN_SRC_FILE)
aux_source_directory(external/stb_image/src MAIN_SRC_FILE)

set(IMGUI_SRC
    external/imgui/imgui.cpp
    external/imgui/imgui_draw.cpp
    external/imgui/imgui_tables.cpp
    external/imgui/imgui_widgets.cpp
    external/imgui/backends/imgui_impl_glfw.cpp
    external/imgui/backends/imgui_impl_opengl3.cpp
)

if (MSVC)
    link_directories(external/glfw/lib/win32)
elseif(MINGW)
    link_directories(external/glfw/lib/mingw)
else()
    link_directories(external/glfw/lib/linux)
endif()

add_executable(Main ${MAIN_SRC_FILE} ${IMGUI_SRC})
target_compile_definitions(Main PRIVATE "RES_DIR=\"${PROJECT_SOURCE_DIR}/bin/res\"")

if(MSVC)
    target_link_libraries(Main glfw3 opengl32 gdi32)
elseif(MINGW)
    target_link_libraries(Main glfw3 opengl32 gdi32)
else()
    set(_oo_sys "")
    foreach(_spec GL:libGL.so.1 X11:libX11.so.6 Xrandr:libXrandr.so.2 Xxf86vm:libXxf86vm.so.1 Xinerama:libXinerama.so.1 Xcursor:libXcursor.so.1 Xi:libXi.so.6)
        string(REPLACE ":" ";" _parts "${_spec}")
        list(GET _parts 0 _short)
        list(GET _parts 1 _soname)
        set(_picked "")
        foreach(_dir /usr/lib/x86_64-linux-gnu /lib/x86_64-linux-gnu /usr/lib64 /usr/lib /lib64 /lib)
            if(_picked STREQUAL "" AND EXISTS "${_dir}/lib${_short}.so")
                set(_picked "${_dir}/lib${_short}.so")
            elseif(_picked STREQUAL "" AND EXISTS "${_dir}/${_soname}")
                set(_picked "${_dir}/${_soname}")
            endif()
        endforeach()
        if(_picked STREQUAL "")
            message(FATAL_ERROR "Missing lib${_short} (looked for lib${_short}.so and ${_soname})")
        endif()
        list(APPEND _oo_sys "${_picked}")
    endforeach()
    target_link_libraries(Main glfw3 ${_oo_sys} pthread dl)
endif()
