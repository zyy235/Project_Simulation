# =====================================================================
#  Project Simulation - Windows (Win32+DX11) / Linux (SDL2+OpenGL3) /
#                       Android (NativeActivity+EGL+GLES3, no SDL) / headless.
#
#  The game and UI live in main.cpp. Everything that touches an OS goes
#  through the plf:: facade in include/platform.h; exactly one of
#  src/platform/backend_*.cpp defines it (each file also self-guards on
#  its own macros, so a wrong pick simply compiles to nothing).
#
#  Windows  cmake -S . -B build -G "MinGW Makefiles" && cmake --build build -j
#  Linux    cmake -S . -B build -DPLF_TARGET=SDL && cmake --build build -j
#  Android  cmake -S . -B build_android -DPLF_TARGET=ANDROID -G Ninja \
#             -DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
#             -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24
#           (android/'s Gradle project drives the same command)
# =====================================================================
cmake_minimum_required(VERSION 3.22)
project(ProjectSimulation LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---- which platform -------------------------------------------------
# AUTO follows the compiler; override with -DPLF_TARGET=...
set(PLF_TARGET "AUTO" CACHE STRING "AUTO | WINDOWS | SDL | ANDROID | HEADLESS")
set_property(CACHE PLF_TARGET PROPERTY STRINGS AUTO WINDOWS SDL ANDROID HEADLESS)

if(PLF_TARGET STREQUAL "AUTO")
    if(ANDROID)
        set(PLF_TARGET_RESOLVED "ANDROID")
    elseif(WIN32)
        set(PLF_TARGET_RESOLVED "WINDOWS")
    elseif(UNIX)
        set(PLF_TARGET_RESOLVED "SDL")
    else()
        set(PLF_TARGET_RESOLVED "HEADLESS")
    endif()
else()
    set(PLF_TARGET_RESOLVED "${PLF_TARGET}")
endif()
message(STATUS "Project Simulation: platform backend = ${PLF_TARGET_RESOLVED}")

# ---- third-party locations ------------------------------------------
# Dear ImGui core is vendored at the repo root; its backends may sit in
# ./backends or next to the core files.
set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE PATH "Dear ImGui core sources")
set(IMGUI_BACKEND_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/backends;${CMAKE_CURRENT_SOURCE_DIR}"
    CACHE STRING "Directories searched for imgui_impl_*.cpp")

function(plf_find_backend out name)
    foreach(dir ${IMGUI_BACKEND_DIRS})
        if(EXISTS "${dir}/${name}.cpp")
            set(${out} "${dir}/${name}.cpp" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    set(${out} "" PARENT_SCOPE)
endfunction()

# ---- game sources ---------------------------------------------------
# A NativeActivity APK loads the game as libmain.so, so on Android the target
# is a shared library; on every other platform it is an executable.
if(PLF_TARGET_RESOLVED STREQUAL "ANDROID")
    add_library(${PROJECT_NAME} SHARED)
else()
    add_executable(${PROJECT_NAME})
endif()
if(NOT ANDROID)
    # tech_document.txt (12/7) item 19: the desktop binary is named after the update, while
    # the Android project keeps "Project Simulation" as the app label.
    set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "Project Simulation - The Ephemeral Assurance")
endif()

target_sources(${PROJECT_NAME} PRIVATE
    main.cpp
    src/i18n/i18n.cpp
    src/i18n/lang_zh.cpp
    src/i18n/lang_ja.cpp
    src/i18n/lang_fr.cpp
    src/i18n/lang_ui_extra.cpp
    src/i18n/lang_bulk.cpp
    src/i18n/lang_todo_ach.cpp
    src/i18n/lang_todo_early.cpp
    src/i18n/lang_todo_late.cpp
    src/i18n/lang_todo_ui.cpp)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${IMGUI_DIR})

# imgui_impl_*.cpp include their own headers, which sit beside them.
foreach(bdir ${IMGUI_BACKEND_DIRS})
    if(IS_DIRECTORY ${bdir})
        target_include_directories(${PROJECT_NAME} PRIVATE ${bdir})
    endif()
endforeach()

file(GLOB IMGUI_CORE CONFIGURE_DEPENDS
    ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp)
if(NOT IMGUI_CORE)
    message(FATAL_ERROR "Dear ImGui core not found under ${IMGUI_DIR}")
endif()
target_sources(${PROJECT_NAME} PRIVATE ${IMGUI_CORE})

# ---- platform backend -----------------------------------------------
if(PLF_TARGET_RESOLVED STREQUAL "WINDOWS")
    target_sources(${PROJECT_NAME} PRIVATE src/platform/backend_win32_dx11.cpp)
    plf_find_backend(IMPL_WIN32 imgui_impl_win32)
    plf_find_backend(IMPL_DX11  imgui_impl_dx11)
    if(NOT IMPL_WIN32 OR NOT IMPL_DX11)
        message(FATAL_ERROR
            "imgui_impl_win32.cpp / imgui_impl_dx11.cpp not found. Searched: ${IMGUI_BACKEND_DIRS}")
    endif()
    target_sources(${PROJECT_NAME} PRIVATE ${IMPL_WIN32} ${IMPL_DX11})
    # The Windows SDK ships d3dcompiler.lib; MinGW only has libd3dcompiler_47.a.
    if(MSVC)
        set(PLF_D3DCOMPILER d3dcompiler)
    else()
        set(PLF_D3DCOMPILER d3dcompiler_47)
    endif()
    target_link_libraries(${PROJECT_NAME} PRIVATE
        d3d11 dxgi ${PLF_D3DCOMPILER} ole32 dwmapi windowscodecs
        user32 gdi32 imm32 winmm comdlg32 oleaut32)
    if(MSVC)
        # Same "no console behind the game" as -mwindows below. The game defines
        # only main(), so the subsystem switch has to come with the entry point.
        target_link_options(${PROJECT_NAME} PRIVATE "/SUBSYSTEM:WINDOWS" "/ENTRY:mainCRTStartup")
    endif()
    if(MINGW)
        # No console window behind the game.
        target_link_options(${PROJECT_NAME} PRIVATE -mwindows)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Project_Simulation_private.rc")
            enable_language(RC)
            target_sources(${PROJECT_NAME} PRIVATE Project_Simulation_private.rc)
            # Item 28: the same counter Makefile.win uses, so the two build paths
            # cannot stamp one number onto two different binaries.
            find_program(PLF_PYTHON NAMES python python3 py)
            if(PLF_PYTHON)
                add_custom_target(bump_build
                    COMMAND "${PLF_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/bump_build.py"
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                    COMMENT "Incrementing the build number")
                add_dependencies(${PROJECT_NAME} bump_build)
            else()
                message(STATUS "No python found: the build number stays where it is.")
            endif()
        endif()
    endif()

elseif(PLF_TARGET_RESOLVED STREQUAL "ANDROID")
    # NativeActivity + EGL + OpenGL ES 3 through src/platform/backend_android_native.cpp.
    # Everything it needs ships inside the NDK, so unlike the SDL path this
    # target requires no third-party download at all.
    if(NOT ANDROID)
        message(FATAL_ERROR
            "PLF_TARGET=ANDROID needs the Android toolchain: pass "
            "-DCMAKE_TOOLCHAIN_FILE=<ndk>/build/cmake/android.toolchain.cmake "
            "-DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24")
    endif()
    enable_language(C)      # native_app_glue is C
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        PLF_ANDROID_NATIVE=1 IMGUI_IMPL_OPENGL_ES3=1)
    target_sources(${PROJECT_NAME} PRIVATE src/platform/backend_android_native.cpp)
    plf_find_backend(IMPL_ANDROID imgui_impl_android)
    plf_find_backend(IMPL_GL3     imgui_impl_opengl3)
    if(NOT IMPL_ANDROID OR NOT IMPL_GL3)
        message(FATAL_ERROR
            "imgui_impl_android.cpp and imgui_impl_opengl3.cpp are required but were not "
            "found in ${IMGUI_BACKEND_DIRS}.")
    endif()
    target_sources(${PROJECT_NAME} PRIVATE ${IMPL_ANDROID} ${IMPL_GL3})

    set(PLF_APP_GLUE "${ANDROID_NDK}/sources/android/native_app_glue")
    if(NOT EXISTS "${PLF_APP_GLUE}/android_native_app_glue.c")
        message(FATAL_ERROR "native_app_glue not found under ${PLF_APP_GLUE}")
    endif()
    target_sources(${PROJECT_NAME} PRIVATE ${PLF_APP_GLUE}/android_native_app_glue.c)
    target_include_directories(${PROJECT_NAME} PRIVATE ${PLF_APP_GLUE})
    target_compile_options(${PROJECT_NAME} PRIVATE -fPIC)
    target_link_libraries(${PROJECT_NAME} PRIVATE EGL GLESv3 android log)
    # ANativeActivity loads android_main() from lib<name>.so; the manifest's
    # android.app.lib_name says "main", and AGP packages libc++_shared.so
    # alongside it for ANDROID_STL=c++_shared.
    set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "main")

elseif(PLF_TARGET_RESOLVED STREQUAL "SDL")
    # Desktop Linux/BSD: SDL2 for the window and input, ImGui's OpenGL3 backend
    # for drawing. Android deliberately does NOT use this path - it goes through
    # PLF_TARGET=ANDROID with NativeActivity and no SDL at all.
    if(ANDROID)
        message(FATAL_ERROR
            "Android does not build against SDL2 in this repo: use -DPLF_TARGET=ANDROID "
            "(see the ANDROID branch above and android/'s Gradle project).")
    endif()
    target_compile_definitions(${PROJECT_NAME} PRIVATE PLF_SDL2=1)
    target_sources(${PROJECT_NAME} PRIVATE src/platform/backend_sdl2_gl3.cpp)
    plf_find_backend(IMPL_SDL2 imgui_impl_sdl2)
    plf_find_backend(IMPL_GL3  imgui_impl_opengl3)
    if(NOT IMPL_SDL2 OR NOT IMPL_GL3)
        message(FATAL_ERROR
            "imgui_impl_sdl2.cpp and imgui_impl_opengl3.cpp are required but were not found in "
            "${IMGUI_BACKEND_DIRS}. imgui_impl_sdl2.cpp is vendored in ./backends, so this "
            "means the tree was pruned; point -DIMGUI_BACKEND_DIRS at a full ImGui 1.93 "
            "checkout instead.")
    endif()
    target_sources(${PROJECT_NAME} PRIVATE ${IMPL_SDL2} ${IMPL_GL3})

    # libsdl2-dev ships a CMake config; libsdl2 on other distros often only
    # exposes pkg-config. Take whichever exists, then fall back to find_*.
    find_package(SDL2 CONFIG QUIET)
    if(NOT TARGET SDL2::SDL2)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(SDL2_PC IMPORTED_TARGET sdl2)
        endif()
    endif()
    if(TARGET SDL2::SDL2)
        target_link_libraries(${PROJECT_NAME} PRIVATE SDL2::SDL2)
    elseif(TARGET PkgConfig::SDL2_PC)
        target_link_libraries(${PROJECT_NAME} PRIVATE PkgConfig::SDL2_PC)
    else()
        find_path(SDL2_INCLUDE_DIR SDL2/SDL.h PATH_SUFFIXES SDL2)
        find_library(SDL2_LIBRARY NAMES SDL2 sdl2)
        if(NOT SDL2_INCLUDE_DIR OR NOT SDL2_LIBRARY)
            message(FATAL_ERROR
                "SDL2 development files not found. Debian/Ubuntu: apt install libsdl2-dev; "
                "Fedora: dnf install SDL2-devel; then re-run cmake.")
        endif()
        target_include_directories(${PROJECT_NAME} PRIVATE ${SDL2_INCLUDE_DIR})
        target_link_libraries(${PROJECT_NAME} PRIVATE ${SDL2_LIBRARY})
    endif()
    target_link_libraries(${PROJECT_NAME} PRIVATE GL)
    # backends/imgui_impl_opengl3.cpp resolves its entry points with dlopen/dlsym/
    # dlclose. glibc only folded libdl into libc at 2.34, so on older distros
    # (Ubuntu 20.04 = 2.31, Debian 11 = 2.31) those three references are
    # undefined unless -ldl is on the link line; CMAKE_DL_LIBS is that flag on the
    # platforms that still need it and empty on the ones that do not, hence the
    # guard -- `target_link_libraries(tgt PRIVATE)` with nothing after PRIVATE is a
    # CMake error, not a no-op.
    if(CMAKE_DL_LIBS)
        target_link_libraries(${PROJECT_NAME} PRIVATE ${CMAKE_DL_LIBS})
    endif()

else()
    # Console/headless: main() falls back to the CLI loop when gui_init() fails.
    target_sources(${PROJECT_NAME} PRIVATE src/platform/backend_stub.cpp)
endif()

# ---- warnings --------------------------------------------------------
if(MSVC)
    # Without /utf-8 MSVC reads these sources in the ANSI codepage, so a UTF-8
    # translation table (src/i18n/lang_*.cpp) has its closing quote eaten by a
    # double-byte sequence and the whole file fails as "newline in constant".
    target_compile_options(${PROJECT_NAME} PRIVATE /W3 /utf-8)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra)
endif()

# ---- assets next to the binary ---------------------------------------
# The game reads data files from the working directory (except on Android,
# where plf::asset_path() resolves against the APK assets).
set(PLF_ASSET_GLOBS "consola*.ttf" "*.png" "*.mp3" "LORE.txt")
set(PLF_ASSETS "")
foreach(pat ${PLF_ASSET_GLOBS})
    file(GLOB matched ${CMAKE_CURRENT_SOURCE_DIR}/${pat})
    list(APPEND PLF_ASSETS ${matched})
endforeach()
if(PLF_ASSETS AND NOT ANDROID)
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PLF_ASSETS}
                $<TARGET_FILE_DIR:${PROJECT_NAME}>
        COMMENT "Copying runtime assets next to the executable")
endif()
