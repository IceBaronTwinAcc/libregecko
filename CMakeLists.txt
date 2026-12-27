cmake_minimum_required(VERSION 3.20)
project(LibreGecko LANGUAGES C CXX)

if(EMSCRIPTEN)
    option(GEX_WASM_THREADS "Enable a WebAssembly postprocessing worker" ON)
    if(GEX_WASM_THREADS)
        add_compile_options(-pthread)
        add_link_options(-pthread)
    endif()
endif()

set(GEX_PLATFORM_BACKEND "AUTO" CACHE STRING "Platform backend: AUTO, SDL2, UWP, DREAMCAST, WII, GAMECUBE, or NULL")
set_property(CACHE GEX_PLATFORM_BACKEND PROPERTY STRINGS AUTO SDL2 UWP DREAMCAST WII GAMECUBE NULL)
if(GEX_PLATFORM_BACKEND STREQUAL "AUTO")
    if(CMAKE_SYSTEM_NAME STREQUAL "dreamcast")
        set(gex_backend "DREAMCAST")
    elseif(CMAKE_SYSTEM_NAME STREQUAL "NintendoWii")
        set(gex_backend "WII")
    elseif(CMAKE_SYSTEM_NAME STREQUAL "NintendoGameCube")
        set(gex_backend "GAMECUBE")
    else()
        set(gex_backend "SDL2")
    endif()
else()
    set(gex_backend "${GEX_PLATFORM_BACKEND}")
endif()

set(gex_valid_backends SDL2 UWP DREAMCAST WII GAMECUBE NULL)
if(gex_backend STREQUAL "WIN32")
    message(FATAL_ERROR "The WIN32 (GDI) backend has been retired. Use -DGEX_PLATFORM_BACKEND=SDL2 for desktop Windows.")
endif()
if(NOT gex_backend IN_LIST gex_valid_backends)
    message(FATAL_ERROR "Invalid GEX_PLATFORM_BACKEND '${GEX_PLATFORM_BACKEND}'; expected AUTO, SDL2, UWP, DREAMCAST, WII, GAMECUBE, or NULL.")
endif()

option(GEX_BUILD_APPIMAGE "Enable the Linux x86-64 AppImage packaging target" OFF)
if(GEX_BUILD_APPIMAGE AND (NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR ANDROID OR EMSCRIPTEN
        OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$"
        OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT gex_backend STREQUAL "SDL2"))
    message(FATAL_ERROR "The AppImage target requires an x86-64 Linux SDL2 build.")
endif()

if(gex_backend STREQUAL "UWP" AND NOT MINGW)
    message(FATAL_ERROR "The ${gex_backend} backend requires a MinGW toolchain.")
elseif(gex_backend STREQUAL "SDL2" AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT MINGW AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT WIIU)
    message(FATAL_ERROR "The SDL2 backend requires Linux, MinGW, macOS, Android, Emscripten, or Wii U.")
elseif(gex_backend STREQUAL "DREAMCAST" AND NOT CMAKE_SYSTEM_NAME STREQUAL "dreamcast")
    message(FATAL_ERROR "The DREAMCAST backend requires the KallistiOS Dreamcast toolchain.")
elseif(gex_backend STREQUAL "WII" AND NOT NINTENDO_WII)
    message(FATAL_ERROR "The WII backend requires the devkitPro Wii toolchain.")
elseif(gex_backend STREQUAL "GAMECUBE" AND NOT NINTENDO_GAMECUBE)
    message(FATAL_ERROR "The GAMECUBE backend requires the devkitPro GameCube toolchain.")
endif()

if(gex_backend STREQUAL "DREAMCAST")
    set(gex_default_renderer "CUSTOM")
else()
    set(gex_default_renderer "SOFTWARE")
endif()
set(GEX_RENDERER_BACKEND "${gex_default_renderer}" CACHE STRING "Renderer backend: SOFTWARE or CUSTOM")
set_property(CACHE GEX_RENDERER_BACKEND PROPERTY STRINGS SOFTWARE CUSTOM)
if(NOT GEX_RENDERER_BACKEND STREQUAL "SOFTWARE" AND NOT GEX_RENDERER_BACKEND STREQUAL "CUSTOM")
    message(FATAL_ERROR "Invalid GEX_RENDERER_BACKEND '${GEX_RENDERER_BACKEND}'; expected SOFTWARE or CUSTOM.")
endif()

add_library(gex_platform STATIC src/platform/video.cpp src/platform/pixel_scaler.cpp src/platform/keyboard.cpp src/platform/renderer.cpp
    src/platform/gamepad.cpp
    src/platform/window_error.cpp src/platform/services.cpp src/platform/sound_worker.cpp)
# Keep per-pixel CPU scalers fast even in unoptimized/Debug builds.
set_source_files_properties(src/platform/pixel_scaler.cpp PROPERTIES
    COMPILE_OPTIONS "$<$<AND:$<CXX_COMPILER_ID:Clang,AppleClang,GNU>,$<NOT:$<CONFIG:Release,RelWithDebInfo,MinSizeRel>>>:-O2>")
target_include_directories(gex_platform PUBLIC include)
target_compile_features(gex_platform PUBLIC cxx_std_17)
target_compile_options(gex_platform PRIVATE -Wall -Wextra)
if(NOT gex_backend STREQUAL "DREAMCAST" AND NOT gex_backend STREQUAL "WII" AND NOT gex_backend STREQUAL "GAMECUBE" AND NOT WIIU AND NOT EMSCRIPTEN)
    find_package(Threads REQUIRED)
    target_link_libraries(gex_platform PRIVATE Threads::Threads)
endif()
if(NOT gex_backend STREQUAL "DREAMCAST")
    target_sources(gex_platform PRIVATE src/platform/stdio/cdio.cpp src/platform/pcm.cpp)
    if(NOT WIN32)
        target_compile_definitions(gex_platform PRIVATE _FILE_OFFSET_BITS=64)
    endif()
else()
    target_sources(gex_platform PRIVATE
        src/platform/dreamcast/audio.cpp
        src/platform/dreamcast/cdio.cpp
        src/platform/dreamcast/timer.cpp
        src/platform/dreamcast/input.cpp
        src/platform/dreamcast/spu_transfer.cpp
        src/platform/dreamcast/video.cpp
        src/platform/dreamcast/pvr_renderer.cpp
        src/platform/dreamcast/texture_memory.cpp
        src/platform/dreamcast/save_vmu.cpp)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libmpeg2/libmpeg2/decode.c")
        message(FATAL_ERROR "Dreamcast requires libmpeg2. Run: git submodule update --init -- third_party/libmpeg2")
    endif()
    add_library(gex_libmpeg2 STATIC
        third_party/libmpeg2/libmpeg2/alloc.c
        third_party/libmpeg2/libmpeg2/cpu_accel.c
        third_party/libmpeg2/libmpeg2/cpu_state.c
        third_party/libmpeg2/libmpeg2/decode.c
        third_party/libmpeg2/libmpeg2/header.c
        third_party/libmpeg2/libmpeg2/idct.c
        third_party/libmpeg2/libmpeg2/motion_comp.c
        third_party/libmpeg2/libmpeg2/slice.c)
    target_include_directories(gex_libmpeg2
        PUBLIC third_party/libmpeg2/include
        PRIVATE cmake/dreamcast/libmpeg2 third_party/libmpeg2/libmpeg2)
    target_compile_options(gex_libmpeg2 PRIVATE
        -O3 -fno-lto -fomit-frame-pointer -fbuiltin -DNDEBUG -w)
    target_link_libraries(gex_platform PRIVATE gex_libmpeg2)
    # Hot platform/PVR/audio paths compiled at -O3 with SH-4 fast-math & builtins (JM-18).
    target_compile_options(gex_platform PRIVATE
        -O3 -fno-lto -fomit-frame-pointer -fbuiltin -ffast-math -ffp-contract=fast -mfsca -mfsrra
        -ffunction-sections -fdata-sections -fno-pic -DNDEBUG)
endif()
set(gex_ffmpeg_enabled FALSE)
if(gex_backend STREQUAL "SDL2")
    target_sources(gex_platform PRIVATE src/platform/sdl2/timer.cpp
        src/platform/sdl2/memory.cpp src/platform/sdl2/pcm_output.cpp
        src/platform/sdl2/video.cpp src/platform/sdl2/joystick.cpp
        src/platform/sdl2/input.cpp
        src/platform/sdl2/touch_overlay.cpp
        src/platform/asset_setup.cpp)
    if(NOT WIIU)
        target_compile_definitions(gex_platform PUBLIC GEX_ENABLE_TOUCH_CONTROLS=1)
    endif()
    if(ANDROID)
        set(SDL_TEST OFF CACHE BOOL "" FORCE)
        set(SDL_SHARED ON CACHE BOOL "" FORCE)
        set(SDL_STATIC OFF CACHE BOOL "" FORCE)
        set(SDL2_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/SDL2" CACHE PATH "Path to SDL2 source tree for Android")
        add_subdirectory("${SDL2_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/SDL2" EXCLUDE_FROM_ALL)
        target_sources(gex_platform PRIVATE src/platform/android/touch_input.cpp src/platform/asset_picker_stub.cpp)
        target_link_libraries(gex_platform PUBLIC SDL2::SDL2 PRIVATE log android)
        set(GEX_ANDROID_FFMPEG_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/build/android/ffmpeg-install"
            CACHE PATH "Prefix containing per-ABI static FFmpeg built for Android")
        set(_gex_ffmpeg_prefix "${GEX_ANDROID_FFMPEG_PREFIX}/${ANDROID_ABI}")
        set(_gex_ffmpeg_label "Android")
    elseif(EMSCRIPTEN)
        target_sources(gex_platform PRIVATE src/platform/asset_picker_stub.cpp)
        target_compile_options(gex_platform PUBLIC -sUSE_SDL=2)
        target_link_options(gex_platform PUBLIC -sUSE_SDL=2)
        set(GEX_EMSCRIPTEN_FFMPEG_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/ffmpeg-install"
            CACHE PATH "Prefix containing static FFmpeg built for Emscripten")
        set(_gex_ffmpeg_prefix "${GEX_EMSCRIPTEN_FFMPEG_PREFIX}")
        set(_gex_ffmpeg_label "Emscripten")
    elseif(WIIU)
        find_package(SDL2 CONFIG REQUIRED)
        target_sources(gex_platform PRIVATE src/platform/asset_picker_stub.cpp)
        target_compile_definitions(gex_platform PUBLIC GEX_WIIU=1 GEX_CONSOLE=1)
        # Cemu mistakes conditional PowerPC traps for debugger breakpoints.
        # Keep the same checks as ordinary branches followed by unconditional traps.
        target_compile_options(gex_platform PRIVATE -fno-if-conversion -fno-if-conversion2)
        target_link_libraries(gex_platform PUBLIC SDL2::SDL2)
        set(GEX_FFMPEG_INSTALL_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/ffmpeg-install"
            CACHE PATH "Prefix containing static Wii U FFmpeg libraries")
        set(_gex_ffmpeg_prefix "${GEX_FFMPEG_INSTALL_PREFIX}")
        set(_gex_ffmpeg_label "Wii U")
    elseif(APPLE OR MINGW)
        set(SDL_TEST OFF CACHE BOOL "" FORCE)
        set(SDL_SHARED OFF CACHE BOOL "" FORCE)
        set(SDL_STATIC ON CACHE BOOL "" FORCE)
        set(SDL2_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/SDL2" CACHE PATH "Path to the SDL2 source tree")
        if(NOT EXISTS "${SDL2_SOURCE_DIR}/CMakeLists.txt")
            message(FATAL_ERROR "SDL2 sources not found at ${SDL2_SOURCE_DIR}; see docs/building.md or set SDL2_SOURCE_DIR.")
        endif()
        add_subdirectory("${SDL2_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/SDL2" EXCLUDE_FROM_ALL)
        target_link_libraries(gex_platform PUBLIC SDL2::SDL2-static)
        if(MINGW)
            target_sources(gex_platform PRIVATE src/platform/win32/asset_picker.cpp)
            target_link_libraries(gex_platform PRIVATE ole32 shell32 user32 uuid)
            set(_gex_ffmpeg_label "Windows")
        else()
            set_source_files_properties(src/platform/macos/asset_picker.mm PROPERTIES
                LANGUAGE CXX
                COMPILE_OPTIONS "-x;objective-c++")
            target_sources(gex_platform PRIVATE src/platform/macos/asset_picker.mm)
            target_link_libraries(gex_platform PRIVATE "-framework AppKit")
            set(_gex_ffmpeg_label "macOS")
        endif()
        set(GEX_FFMPEG_INSTALL_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/ffmpeg-install"
            CACHE PATH "Prefix containing static FFmpeg libraries")
        set(_gex_ffmpeg_prefix "${GEX_FFMPEG_INSTALL_PREFIX}")
    else()
        find_path(GEX_X11_INCLUDE_DIR X11/Xlib.h REQUIRED)
        target_sources(gex_platform PRIVATE src/platform/sdl2/asset_picker_linux.cpp)
        target_include_directories(gex_platform PRIVATE "${GEX_X11_INCLUDE_DIR}")
        if(GEX_BUILD_APPIMAGE)
            set(SDL2_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/SDL2" CACHE PATH "Path to the SDL2 source tree")
            if(NOT EXISTS "${SDL2_SOURCE_DIR}/CMakeLists.txt" OR NOT EXISTS "${SDL2_SOURCE_DIR}/LICENSE.txt")
                message(FATAL_ERROR "SDL2 sources or license not found at ${SDL2_SOURCE_DIR}; see docs/building.md.")
            endif()
            set(SDL_TEST OFF CACHE BOOL "" FORCE)
            set(SDL_SHARED OFF CACHE BOOL "" FORCE)
            set(SDL_STATIC ON CACHE BOOL "" FORCE)
            add_subdirectory("${SDL2_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/SDL2" EXCLUDE_FROM_ALL)
            target_link_libraries(gex_platform PUBLIC SDL2::SDL2-static PRIVATE X11)
        else()
            find_path(GEX_SDL2_INCLUDE_DIR SDL.h PATH_SUFFIXES SDL2 REQUIRED)
            target_include_directories(gex_platform PRIVATE "${GEX_SDL2_INCLUDE_DIR}")
            target_link_libraries(gex_platform PRIVATE SDL2 X11)
        endif()
        set(GEX_FFMPEG_INSTALL_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/ffmpeg-install"
            CACHE PATH "Prefix containing static FFmpeg libraries")
        set(_gex_ffmpeg_prefix "${GEX_FFMPEG_INSTALL_PREFIX}")
        set(_gex_ffmpeg_label "Linux")
    endif()
    option(GEX_ENABLE_FFMPEG "Enable FFmpeg FMV playback when available" ON)
    if((ANDROID OR EMSCRIPTEN OR GEX_ENABLE_FFMPEG)
       AND EXISTS "${_gex_ffmpeg_prefix}/lib/libavformat.a"
       AND EXISTS "${_gex_ffmpeg_prefix}/lib/libavcodec.a"
       AND EXISTS "${_gex_ffmpeg_prefix}/lib/libswscale.a"
       AND EXISTS "${_gex_ffmpeg_prefix}/lib/libswresample.a"
       AND EXISTS "${_gex_ffmpeg_prefix}/lib/libavutil.a")
        target_sources(gex_platform PRIVATE src/platform/ffmpeg_video.cpp)
        target_compile_definitions(gex_platform PRIVATE GEX_HAVE_FFMPEG=1)
        target_include_directories(gex_platform PRIVATE "${_gex_ffmpeg_prefix}/include")
        target_link_libraries(gex_platform PRIVATE
            "${_gex_ffmpeg_prefix}/lib/libavformat.a"
            "${_gex_ffmpeg_prefix}/lib/libavcodec.a"
            "${_gex_ffmpeg_prefix}/lib/libswscale.a"
            "${_gex_ffmpeg_prefix}/lib/libswresample.a"
            "${_gex_ffmpeg_prefix}/lib/libavutil.a")
        if(MINGW)
            target_link_libraries(gex_platform PRIVATE bcrypt ole32)
        elseif(NOT ANDROID AND NOT EMSCRIPTEN)
            target_link_libraries(gex_platform PRIVATE m)
        endif()
        set(gex_ffmpeg_enabled TRUE)
        message(STATUS "GEX FMV playback enabled via ${_gex_ffmpeg_label} static FFmpeg (${_gex_ffmpeg_prefix})")
    else()
        message(STATUS "GEX FMV playback disabled for ${_gex_ffmpeg_label} (no static FFmpeg at ${_gex_ffmpeg_prefix})")
    endif()
elseif(gex_backend STREQUAL "UWP")
    target_sources(gex_platform PRIVATE
        src/platform/uwp/timer.cpp
        src/platform/uwp/pcm_output.cpp
        src/platform/uwp/video.cpp
        src/platform/uwp/asset_picker.cpp
        src/platform/asset_setup.cpp
        src/platform/asset_picker_stub.cpp)
    target_include_directories(gex_platform PRIVATE src)
    target_link_libraries(gex_platform PRIVATE windowsapp d3d11 dxgi xinputuap mmdevapi uuid)
    option(GEX_ENABLE_FFMPEG "Enable FFmpeg FMV playback when available" ON)
    set(GEX_FFMPEG_INSTALL_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/ffmpeg-install"
        CACHE PATH "Prefix containing static FFmpeg libraries")
    if(GEX_ENABLE_FFMPEG
       AND EXISTS "${GEX_FFMPEG_INSTALL_PREFIX}/lib/libavformat.a"
       AND EXISTS "${GEX_FFMPEG_INSTALL_PREFIX}/lib/libavcodec.a"
       AND EXISTS "${GEX_FFMPEG_INSTALL_PREFIX}/lib/libswscale.a"
       AND EXISTS "${GEX_FFMPEG_INSTALL_PREFIX}/lib/libswresample.a"
       AND EXISTS "${GEX_FFMPEG_INSTALL_PREFIX}/lib/libavutil.a")
        target_sources(gex_platform PRIVATE src/platform/ffmpeg_video.cpp)
        target_compile_definitions(gex_platform PRIVATE GEX_HAVE_FFMPEG=1)
        target_include_directories(gex_platform PRIVATE "${GEX_FFMPEG_INSTALL_PREFIX}/include")
        target_link_libraries(gex_platform PRIVATE
            "${GEX_FFMPEG_INSTALL_PREFIX}/lib/libavformat.a"
            "${GEX_FFMPEG_INSTALL_PREFIX}/lib/libavcodec.a"
            "${GEX_FFMPEG_INSTALL_PREFIX}/lib/libswscale.a"
            "${GEX_FFMPEG_INSTALL_PREFIX}/lib/libswresample.a"
            "${GEX_FFMPEG_INSTALL_PREFIX}/lib/libavutil.a")
        set(gex_ffmpeg_enabled TRUE)
        message(STATUS "GEX FMV playback enabled via UWP static FFmpeg (${GEX_FFMPEG_INSTALL_PREFIX})")
    else()
        message(STATUS "GEX FMV playback disabled for UWP (no static FFmpeg at ${GEX_FFMPEG_INSTALL_PREFIX})")
    endif()
elseif(gex_backend STREQUAL "WII" OR gex_backend STREQUAL "GAMECUBE")
    target_compile_definitions(gex_platform PUBLIC GEX_${gex_backend}=1 GEX_CONSOLE=1)
    if(NOT GEX_RENDERER_BACKEND STREQUAL "SOFTWARE")
        message(FATAL_ERROR "The ${gex_backend} backend currently requires the software renderer.")
    endif()
    target_sources(gex_platform PRIVATE
        src/platform/wii/video.cpp src/platform/wii/timer.cpp
        src/platform/sdl2/joystick.cpp src/platform/sdl2/input.cpp
        src/platform/sdl2/pcm_output.cpp)
    set(GEX_OGC_SDL2_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/sdl2-install"
        CACHE PATH "Prefix containing SDL2 input/audio built for this console")
    find_package(SDL2 CONFIG REQUIRED HINTS "${GEX_OGC_SDL2_PREFIX}")
    target_compile_definitions(gex_platform PUBLIC SDL_MAIN_HANDLED)
    target_link_libraries(gex_platform PUBLIC fat SDL2::SDL2-static)
    if(gex_backend STREQUAL "WII")
        set(GEX_FFMPEG_INSTALL_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/ffmpeg-install"
            CACHE PATH "Prefix containing static Wii FFmpeg libraries")
        foreach(library avformat avcodec swscale swresample avutil)
            if(NOT EXISTS "${GEX_FFMPEG_INSTALL_PREFIX}/lib/lib${library}.a")
                message(FATAL_ERROR "Wii FMV playback requires static FFmpeg. Run: sh tools/build_wii_ffmpeg.sh /path/to/FFmpeg-7.1.1")
            endif()
            target_link_libraries(gex_platform PRIVATE "${GEX_FFMPEG_INSTALL_PREFIX}/lib/lib${library}.a")
        endforeach()
        target_sources(gex_platform PRIVATE src/platform/ffmpeg_video.cpp)
        target_compile_definitions(gex_platform PRIVATE GEX_HAVE_FFMPEG=1)
        target_include_directories(gex_platform PRIVATE "${GEX_FFMPEG_INSTALL_PREFIX}/include")
        set(gex_ffmpeg_enabled TRUE)
    endif()
elseif(gex_backend STREQUAL "NULL")
    target_sources(gex_platform PRIVATE src/platform/null/timer.cpp
        src/platform/null/pcm_output.cpp src/platform/null/video.cpp
        src/platform/null/joystick.cpp src/platform/asset_setup.cpp
        src/platform/asset_picker_stub.cpp)
endif()
if(NOT gex_backend STREQUAL "DREAMCAST")
    target_sources(gex_platform PRIVATE src/platform/stdio/save_file.cpp)
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
file(GLOB_RECURSE recovered_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/game/*.cpp")
list(FILTER recovered_sources EXCLUDE REGEX "/src/engine/render/software/")

add_library(gex_recovered STATIC ${recovered_sources})
set_target_properties(gex_recovered PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
target_compile_options(gex_recovered PRIVATE -Wall)
# Do not pass -fdata-sections or -Wl,-dead_strip on Apple: Mach-O atomizes
# data at every global symbol and breaks contiguous generated retail tables.
if(NOT APPLE)
    target_compile_options(gex_recovered PRIVATE -ffunction-sections -fdata-sections)
    target_link_options(gex_recovered INTERFACE -Wl,--gc-sections)
endif()
target_include_directories(gex_recovered PRIVATE include)
if(gex_backend STREQUAL "WII")
    target_compile_definitions(gex_recovered PRIVATE GEX_WII=1 GEX_CONSOLE=1)
elseif(gex_backend STREQUAL "GAMECUBE")
    target_compile_definitions(gex_recovered PRIVATE GEX_GAMECUBE=1 GEX_CONSOLE=1)
    target_compile_options(gex_recovered PRIVATE -Os)
elseif(WIIU)
    target_compile_definitions(gex_recovered PRIVATE GEX_WIIU=1 GEX_CONSOLE=1)
endif()
if(gex_backend STREQUAL "SDL2" AND NOT WIIU)
    target_compile_definitions(gex_recovered PRIVATE GEX_ENABLE_TOUCH_CONTROLS=1)
endif()
if(gex_backend STREQUAL "DREAMCAST")
    option(GEX_DC_FRAME_DIAGNOSTICS "Trace individual missed Dreamcast frames" OFF)
    option(GEX_DC_RENDER_STATS "Log Dreamcast renderer statistics over serial" OFF)
    target_compile_definitions(gex_platform PRIVATE
        $<$<BOOL:${GEX_DC_FRAME_DIAGNOSTICS}>:GEX_DC_FRAME_DIAGNOSTICS=1>
        $<$<BOOL:${GEX_DC_RENDER_STATS}>:GEX_DC_RENDER_STATS=1>)
    # Compile the 1,300+ recovered game units with -Os to save ~1 MB RAM and keep SH-4 8 KB I-cache hot.
    target_compile_options(gex_recovered PRIVATE
        -Os -fno-lto -fomit-frame-pointer -fbuiltin -ffast-math -ffp-contract=fast -mfsca -mfsrra
        -fno-pic -DNDEBUG)
endif()

if(GEX_RENDERER_BACKEND STREQUAL "SOFTWARE")
    file(GLOB software_renderer_sources CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/render/software/*.cpp")
    add_library(gex_renderer_software STATIC ${software_renderer_sources})
    set_target_properties(gex_renderer_software PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
    target_compile_options(gex_renderer_software PRIVATE -Wall -ffunction-sections -fdata-sections)
    target_include_directories(gex_renderer_software PRIVATE include)
    target_link_libraries(gex_renderer_software PRIVATE gex_recovered gex_platform)
    target_link_libraries(gex_platform PRIVATE gex_renderer_software)
    target_compile_definitions(gex_platform PRIVATE GEX_RENDERER_SOFTWARE=1)
else()
    target_compile_definitions(gex_recovered PUBLIC GEX_NO_SOFTWARE_FRAMEBUFFER=1)
endif()
set(gex_table_generator "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_runtime_table.py")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/portable")
set(gex_runtime_tables_cpp "${CMAKE_CURRENT_BINARY_DIR}/portable/retail_tables_runtime.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${gex_table_generator}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/functions.tsv"
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/symbol_renames.json")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${gex_table_generator}" --runtime-loader
    "${CMAKE_CURRENT_SOURCE_DIR}" "${gex_runtime_tables_cpp}"
    COMMAND_ERROR_IS_FATAL ANY)
target_sources(gex_recovered PRIVATE "${gex_runtime_tables_cpp}")
include(CTest)
if(gex_backend STREQUAL "WII" OR gex_backend STREQUAL "GAMECUBE")
    if(gex_backend STREQUAL "WII")
        set(gex_console_target gex_wii)
    else()
        set(gex_console_target gex_gamecube)
    endif()
    add_executable(${gex_console_target} src/platform/wii/main.cpp)
    target_link_libraries(${gex_console_target} PRIVATE gex_recovered gex_platform)
    target_compile_options(${gex_console_target} PRIVATE -Wall -Wextra)
    # ogc_create_dol uses OUTPUT_NAME; keep the debug ELF's runtime name unchanged.
    set_target_properties(${gex_console_target} PROPERTIES OUTPUT_NAME "boot" RUNTIME_OUTPUT_NAME "Gex" SUFFIX ".elf")
    ogc_create_dol(${gex_console_target})
elseif(WIIU)
    add_executable(gex_wiiu src/platform/wiiu/main.cpp)
    target_link_libraries(gex_wiiu PRIVATE gex_recovered gex_platform)
    target_compile_options(gex_wiiu PRIVATE -Wall -Wextra)
    set_target_properties(gex_wiiu PROPERTIES OUTPUT_NAME "Gex" SUFFIX ".elf")
    wut_create_rpx(gex_wiiu)
    wut_create_wuhb(gex_wiiu NAME "Gex" SHORTNAME "Gex")
elseif(gex_backend STREQUAL "DREAMCAST")
    # Link the compatibility export directly, before GCC's weak fallback.
    add_executable(gex_dc src/platform/dreamcast/main.cpp src/platform/dreamcast/kos_runtime.cpp)
    target_link_libraries(gex_dc PRIVATE gex_recovered gex_platform gex_libmpeg2)
    target_compile_options(gex_dc PRIVATE -Wall -Wextra -O3 -fno-lto -fomit-frame-pointer -fbuiltin -ffast-math -ffp-contract=fast -mfsca -mfsrra -DNDEBUG)
    target_link_options(gex_dc PRIVATE -fno-lto)
    set_target_properties(gex_dc PROPERTIES SUFFIX ".elf")
elseif(ANDROID)
    add_library(main SHARED src/platform/launcher.cpp)
    target_link_libraries(main PRIVATE gex_recovered gex_platform SDL2::SDL2main SDL2::SDL2 log android)
    target_compile_options(main PRIVATE -Wall -Wextra)
elseif(EMSCRIPTEN)
    add_executable(gex_web src/platform/launcher.cpp)
    target_link_libraries(gex_web PRIVATE gex_recovered gex_platform)
    target_compile_options(gex_web PRIVATE -Wall -Wextra)
    set_target_properties(gex_web PROPERTIES SUFFIX ".js")
    target_link_options(gex_web PRIVATE
        -sUSE_SDL=2
        -sASYNCIFY=1
        -sASYNCIFY_STACK_SIZE=131072
        -sEMULATE_FUNCTION_POINTER_CASTS=1
        -sALLOW_MEMORY_GROWTH=1
        -sINITIAL_MEMORY=134217728
        -sINVOKE_RUN=0
        -sEXIT_RUNTIME=0
        -sMODULARIZE=1
        -sEXPORT_NAME=createGexWeb
        "-sEXPORTED_RUNTIME_METHODS=['callMain','FS','IDBFS']"
        -lidbfs.js)
    if(GEX_WASM_THREADS)
        set_target_properties(gex_web PROPERTIES OUTPUT_NAME gex_web_threaded)
        target_link_options(gex_web PRIVATE
            "-sPTHREAD_POOL_SIZE=Math.min(3,Math.max(0,(navigator.hardwareConcurrency||1)-1))"
            -sPTHREAD_POOL_SIZE_STRICT=2
            -sALLOW_BLOCKING_ON_MAIN_THREAD=0)
    endif()
elseif(gex_backend STREQUAL "UWP")
    add_executable(gex_uwp src/platform/uwp/main.cpp)
    set_target_properties(gex_uwp PROPERTIES OUTPUT_NAME "Gex")
    target_link_libraries(gex_uwp PRIVATE gex_recovered gex_platform windowsapp d3d11 dxgi xinputuap mmdevapi uuid)
    target_compile_options(gex_uwp PRIVATE -Wall -Wextra)
    target_link_options(gex_uwp PRIVATE
        -municode
        -Wl,--subsystem,windows
        -Wl,--appcontainer
        -static-libstdc++
        -static-libgcc
        -Wl,-Bstatic -lpthread -Wl,-Bdynamic
        "$<$<CONFIG:Release>:LINKER:--strip-all>")
else()
    if(MINGW)
        enable_language(RC)
        add_executable(gex_desktop src/platform/launcher.cpp src/platform/win32/app_icon.rc)
    else()
        add_executable(gex_desktop src/platform/launcher.cpp)
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set_target_properties(gex_desktop PROPERTIES OUTPUT_NAME "gex")
    else()
        set_target_properties(gex_desktop PROPERTIES OUTPUT_NAME "Gex")
    endif()
    target_link_libraries(gex_desktop PRIVATE gex_recovered gex_platform)
    target_compile_options(gex_desktop PRIVATE -Wall -Wextra)
    if(MINGW)
        target_link_options(gex_desktop PRIVATE -static "$<$<CONFIG:Release>:LINKER:--strip-all>")
    endif()
endif()
if(GEX_BUILD_APPIMAGE)
    include(cmake/appimage.cmake)
endif()
if(BUILD_TESTING)
    if(GEX_RENDERER_BACKEND STREQUAL "SOFTWARE")
        add_executable(gex_render_portability_test tests/render_portability.cpp)
        target_link_libraries(gex_render_portability_test PRIVATE gex_recovered gex_platform)
        target_compile_options(gex_render_portability_test PRIVATE -Wall -Wextra)
        if(MINGW)
            target_link_options(gex_render_portability_test PRIVATE -static)
        endif()
        add_test(NAME render-portability COMMAND gex_render_portability_test)
    endif()
    add_executable(gex_retail_table_test tests/native_retail_data.cpp)
    target_link_libraries(gex_retail_table_test PRIVATE gex_recovered gex_platform)
    target_compile_options(gex_retail_table_test PRIVATE -Wall -Wextra)
    if(MINGW)
        target_link_options(gex_retail_table_test PRIVATE -static)
    endif()
    add_test(NAME retail-scalar-data COMMAND gex_retail_table_test)
    add_executable(gex_boot_test tests/boot.cpp)
    target_link_libraries(gex_boot_test PRIVATE gex_recovered gex_platform)
    target_compile_options(gex_boot_test PRIVATE -Wall -Wextra)
    if(MINGW)
        target_link_options(gex_boot_test PRIVATE -static)
    endif()
    add_executable(gex_timer_test tests/timer.cpp)
    target_compile_options(gex_timer_test PRIVATE -Wall -Wextra)
    add_executable(gex_cdio_test tests/cdio.cpp tests/map_resources.cpp tests/object_pools.cpp tests/glob_extras.cpp)
    target_compile_options(gex_cdio_test PRIVATE -Wall -Wextra)
    if(GEX_RENDERER_BACKEND STREQUAL "SOFTWARE")
        target_compile_definitions(gex_cdio_test PRIVATE GEX_RENDERER_SOFTWARE=1)
    endif()
    add_executable(gex_input_test tests/input.cpp)
    target_compile_options(gex_input_test PRIVATE -Wall -Wextra)
    target_include_directories(gex_input_test PRIVATE include)
    add_executable(gex_sound_test tests/sound.cpp)
    target_compile_options(gex_sound_test PRIVATE -Wall -Wextra)
    target_include_directories(gex_sound_test PRIVATE include)
    add_executable(gex_pal_swap_test tests/pal_swap.cpp)
    target_compile_options(gex_pal_swap_test PRIVATE -Wall -Wextra)
    target_link_libraries(gex_pal_swap_test PRIVATE gex_recovered gex_platform)
    add_executable(gex_dc_texture_test tests/dreamcast_texture_memory.cpp src/platform/dreamcast/texture_memory.cpp)
    target_include_directories(gex_dc_texture_test PRIVATE include)
    target_compile_features(gex_dc_texture_test PRIVATE cxx_std_17)
    target_compile_options(gex_dc_texture_test PRIVATE -Wall -Wextra)
    add_test(NAME dreamcast-texture-memory COMMAND gex_dc_texture_test)
    add_executable(gex_dc_audio_test tests/dreamcast_audio_gain.cpp)
    target_compile_features(gex_dc_audio_test PRIVATE cxx_std_17)
    target_compile_options(gex_dc_audio_test PRIVATE -Wall -Wextra)
    if(MINGW)
        target_link_options(gex_dc_audio_test PRIVATE -static)
    endif()
    add_test(NAME dreamcast-audio-gain COMMAND gex_dc_audio_test)
    add_executable(gex_script_native_test tests/script_native.cpp)
    target_compile_options(gex_script_native_test PRIVATE -Wall -Wextra)
    target_include_directories(gex_script_native_test PRIVATE include)
    # Use the fixture's in-memory connectors without pulling in the rest of the game.
    include(tests/music_fixture_sources.cmake)
    add_executable(gex_music_test ${gex_music_fixture_sources})
    target_compile_options(gex_music_test PRIVATE -Wall -Wextra)
    target_include_directories(gex_music_test PRIVATE include)
    target_compile_features(gex_music_test PRIVATE cxx_std_17)
    target_link_libraries(gex_script_native_test PRIVATE gex_recovered gex_platform)
    target_link_libraries(gex_sound_test PRIVATE gex_recovered gex_platform)
    target_include_directories(gex_cdio_test PRIVATE include)
    target_link_libraries(gex_timer_test PRIVATE gex_recovered gex_platform)
    target_link_libraries(gex_cdio_test PRIVATE gex_recovered gex_platform)
    target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_STDIO_ASSETS)
    target_compile_definitions(gex_sound_test PRIVATE GEX_HAS_SOFTWARE_PCM)
    add_test(NAME pcm-lifecycle COMMAND gex_sound_test --pcm-lifecycle)
    add_test(NAME audio-worker-notifications COMMAND gex_sound_test --worker-notifications)
    set_tests_properties(audio-worker-notifications PROPERTIES TIMEOUT 5)
    set_tests_properties(pcm-lifecycle PROPERTIES TIMEOUT 5 ENVIRONMENT "SDL_AUDIODRIVER=dummy")
    if(gex_ffmpeg_enabled)
        add_executable(gex_fmv_test tests/fmv.cpp)
        target_compile_options(gex_fmv_test PRIVATE -Wall -Wextra)
        target_include_directories(gex_fmv_test PRIVATE include)
        target_link_libraries(gex_fmv_test PRIVATE gex_platform gex_recovered gex_platform)
        if(MINGW)
            target_link_options(gex_fmv_test PRIVATE -static)
        endif()
        add_test(NAME fmv-missing COMMAND gex_fmv_test)
        set_tests_properties(fmv-missing PROPERTIES TIMEOUT 5 ENVIRONMENT "SDL_AUDIODRIVER=dummy")
    endif()
    target_link_libraries(gex_input_test PRIVATE gex_recovered gex_platform)
    if(MINGW)
        target_link_options(gex_music_test PRIVATE -static)
        target_link_options(gex_script_native_test PRIVATE -static)
        target_link_options(gex_sound_test PRIVATE -static)
        target_link_options(gex_pal_swap_test PRIVATE -static)
        target_link_options(gex_timer_test PRIVATE -static)
        target_link_options(gex_cdio_test PRIVATE -static)
        target_link_options(gex_input_test PRIVATE -static)
    endif()
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/cdio-fixture")
    add_executable(gex_save_test tests/save_system_test.cpp)
    target_compile_options(gex_save_test PRIVATE -Wall -Wextra)
    target_include_directories(gex_save_test PRIVATE include)
    target_link_libraries(gex_save_test PRIVATE gex_recovered gex_platform)
    if(MINGW)
        target_link_options(gex_save_test PRIVATE -static)
    endif()
    add_test(NAME save-system COMMAND gex_save_test)
    set_tests_properties(save-system PROPERTIES TIMEOUT 5)
    if(NOT gex_backend STREQUAL "DREAMCAST")
        add_executable(gex_asset_setup_test tests/asset_setup.cpp)
        target_compile_options(gex_asset_setup_test PRIVATE -Wall -Wextra)
        target_include_directories(gex_asset_setup_test PRIVATE include)
        target_link_libraries(gex_asset_setup_test PRIVATE gex_recovered gex_platform)
        if(MINGW)
            target_link_options(gex_asset_setup_test PRIVATE -static)
        endif()
        add_test(NAME asset-setup COMMAND gex_asset_setup_test)
        set_tests_properties(asset-setup PROPERTIES TIMEOUT 5)
    endif()
    add_test(NAME recovered-timer COMMAND gex_timer_test)
    add_executable(gex_frame_wait_test tests/frame_wait.cpp)
    target_include_directories(gex_frame_wait_test PRIVATE include)
    target_compile_features(gex_frame_wait_test PRIVATE cxx_std_17)
    add_test(NAME frame-wait-deadlines COMMAND gex_frame_wait_test)
    add_test(NAME recovered-cdio COMMAND gex_cdio_test)
    add_test(NAME collision-contours COMMAND gex_cdio_test --collision-contours)
    set_tests_properties(collision-contours PROPERTIES TIMEOUT 5)
    add_test(NAME recovered-input COMMAND gex_input_test)
    if(gex_backend STREQUAL "SDL2" AND NOT (ANDROID OR EMSCRIPTEN OR WIIU))
        target_compile_definitions(gex_sound_test PRIVATE GEX_TEST_SDL_AUDIO=1)
        add_test(NAME pcm-idle COMMAND gex_sound_test --pcm-idle)
        set_tests_properties(pcm-idle PROPERTIES TIMEOUT 5 ENVIRONMENT "SDL_AUDIODRIVER=dummy")
        add_executable(gex_sdl_power_test tests/sdl_power.cpp)
        target_compile_definitions(gex_sdl_power_test PRIVATE SDL_MAIN_HANDLED)
        target_compile_features(gex_sdl_power_test PRIVATE cxx_std_17)
        target_link_libraries(gex_sdl_power_test PRIVATE gex_recovered gex_platform)
        if(NOT APPLE AND NOT MINGW)
            target_include_directories(gex_sdl_power_test PRIVATE "${GEX_SDL2_INCLUDE_DIR}")
        endif()
        if(MINGW)
            target_link_options(gex_sdl_power_test PRIVATE -static)
        endif()
        add_test(NAME sdl-cached-presentation COMMAND gex_sdl_power_test)
        set_tests_properties(sdl-cached-presentation PROPERTIES TIMEOUT 20
            ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy;SDL_RENDER_DRIVER=software")
        if(NOT CMAKE_CROSSCOMPILING)
            find_package(Java QUIET COMPONENTS Development Runtime)
            if(Java_FOUND)
                set(refresh_policy_class "${CMAKE_CURRENT_BINARY_DIR}/java-tests/com/gex/port/RefreshRatePolicyTest.class")
                add_custom_command(OUTPUT "${refresh_policy_class}"
                    COMMAND "${Java_JAVAC_EXECUTABLE}" -d "${CMAKE_CURRENT_BINARY_DIR}/java-tests"
                        "${CMAKE_CURRENT_SOURCE_DIR}/android/app/src/main/java/com/gex/port/RefreshRatePolicy.java"
                        "${CMAKE_CURRENT_SOURCE_DIR}/tests/android/RefreshRatePolicyTest.java"
                    DEPENDS android/app/src/main/java/com/gex/port/RefreshRatePolicy.java
                        tests/android/RefreshRatePolicyTest.java VERBATIM)
                add_custom_target(gex_android_refresh_policy_test ALL DEPENDS "${refresh_policy_class}")
                add_test(NAME android-refresh-policy COMMAND "${Java_JAVA_EXECUTABLE}"
                    -cp "${CMAKE_CURRENT_BINARY_DIR}/java-tests" com.gex.port.RefreshRatePolicyTest)
            endif()
        endif()
        target_compile_definitions(gex_input_test PRIVATE GEX_TEST_SDL_GAMEPAD=1 SDL_MAIN_HANDLED)
        if(NOT APPLE AND NOT MINGW)
            target_include_directories(gex_input_test PRIVATE "${GEX_SDL2_INCLUDE_DIR}")
        endif()
        add_test(NAME sdl-gamepad COMMAND gex_input_test --gamepad)
        set_tests_properties(sdl-gamepad PROPERTIES TIMEOUT 5 SKIP_RETURN_CODE 77
            ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
        add_executable(gex_sdl_ogc_input_test tests/sdl_ogc_input.cpp)
        target_link_libraries(gex_sdl_ogc_input_test PRIVATE gex_recovered gex_platform)
        target_include_directories(gex_sdl_ogc_input_test PRIVATE src/platform/sdl2)
        target_compile_definitions(gex_sdl_ogc_input_test PRIVATE SDL_MAIN_HANDLED)
        target_compile_options(gex_sdl_ogc_input_test PRIVATE -Wall -Wextra)
        if(NOT APPLE AND NOT MINGW)
            target_include_directories(gex_sdl_ogc_input_test PRIVATE "${GEX_SDL2_INCLUDE_DIR}")
        endif()
        if(MINGW)
            target_link_options(gex_sdl_ogc_input_test PRIVATE -static)
        endif()
        add_test(NAME sdl-ogc-input COMMAND gex_sdl_ogc_input_test)
        set_tests_properties(sdl-ogc-input PROPERTIES TIMEOUT 10 SKIP_RETURN_CODE 77
            ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
        add_executable(gex_sdl_tls_test tests/sdl_tls.cpp src/platform/pixel_scaler.cpp)
        target_include_directories(gex_sdl_tls_test PRIVATE include src/platform/sdl2)
        target_compile_definitions(gex_sdl_tls_test PRIVATE GEX_WIIU=1 SDL_MAIN_HANDLED)
        target_compile_features(gex_sdl_tls_test PRIVATE cxx_std_17)
        target_compile_options(gex_sdl_tls_test PRIVATE -Wall -Wextra)
        if(MINGW OR APPLE)
            target_link_libraries(gex_sdl_tls_test PRIVATE SDL2::SDL2-static)
        else()
            target_include_directories(gex_sdl_tls_test PRIVATE "${GEX_SDL2_INCLUDE_DIR}")
            target_link_libraries(gex_sdl_tls_test PRIVATE SDL2 Threads::Threads)
        endif()
        add_test(NAME sdl-thread-local-filters COMMAND gex_sdl_tls_test)
        set_tests_properties(sdl-thread-local-filters PROPERTIES TIMEOUT 10
            ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
        if(MINGW)
            add_executable(gex_windows_sdl_video_test tests/windows_sdl_video.cpp)
            target_link_libraries(gex_windows_sdl_video_test PRIVATE gex_recovered gex_platform)
            target_compile_options(gex_windows_sdl_video_test PRIVATE -Wall -Wextra)
            target_link_options(gex_windows_sdl_video_test PRIVATE -static)
            add_test(NAME windows-sdl-postprocessing COMMAND gex_windows_sdl_video_test)
            add_test(NAME windows-sdl-postprocessing-single-cpu COMMAND gex_windows_sdl_video_test --single-cpu)
            set_tests_properties(windows-sdl-postprocessing windows-sdl-postprocessing-single-cpu
                PROPERTIES TIMEOUT 10 SKIP_RETURN_CODE 77
                ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
        endif()
    endif()
    add_test(NAME native-script-callbacks COMMAND gex_script_native_test)
    add_test(NAME music-stream COMMAND gex_music_test)
    add_test(NAME gex_pal_swap_test COMMAND gex_pal_swap_test)
    set_tests_properties(recovered-timer recovered-cdio recovered-input native-script-callbacks music-stream gex_pal_swap_test PROPERTIES TIMEOUT 5)
endif()

separate_arguments(audit_flags NATIVE_COMMAND "${CMAKE_CXX_FLAGS}")
add_custom_target(audit-recovered
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools" "${CMAKE_CURRENT_SOURCE_DIR}/src" ""
            "${CMAKE_CURRENT_BINARY_DIR}/recovered-audit.tsv"
            "${CMAKE_CXX_COMPILER}" "${CMAKE_NM}" ${audit_flags}
            "-I${CMAKE_CURRENT_SOURCE_DIR}/include"
    USES_TERMINAL VERBATIM)
