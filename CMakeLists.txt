cmake_minimum_required(VERSION 3.20)
project(gex_source_port LANGUAGES C CXX)

set(GEX_PLATFORM_BACKEND "AUTO" CACHE STRING "Platform backend: AUTO, SDL2, WIN32, DREAMCAST, or NULL")
set_property(CACHE GEX_PLATFORM_BACKEND PROPERTY STRINGS AUTO SDL2 WIN32 DREAMCAST NULL)
if(GEX_PLATFORM_BACKEND STREQUAL "AUTO")
    if(CMAKE_SYSTEM_NAME STREQUAL "dreamcast")
        set(gex_backend "DREAMCAST")
    elseif(MINGW)
        set(gex_backend "WIN32")
    else()
        set(gex_backend "SDL2")
    endif()
else()
    set(gex_backend "${GEX_PLATFORM_BACKEND}")
endif()

set(gex_valid_backends WIN32 SDL2 DREAMCAST NULL)
if(NOT gex_backend IN_LIST gex_valid_backends)
    message(FATAL_ERROR "Invalid GEX_PLATFORM_BACKEND '${GEX_PLATFORM_BACKEND}'; expected AUTO, SDL2, WIN32, DREAMCAST, or NULL.")
endif()

if(gex_backend STREQUAL "WIN32" AND NOT MINGW)
    message(FATAL_ERROR "The WIN32 backend requires a MinGW toolchain.")
elseif(gex_backend STREQUAL "SDL2" AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID AND NOT EMSCRIPTEN)
    message(FATAL_ERROR "The SDL2 backend requires Linux, Android, or Emscripten.")
elseif(gex_backend STREQUAL "DREAMCAST" AND NOT CMAKE_SYSTEM_NAME STREQUAL "dreamcast")
    message(FATAL_ERROR "The DREAMCAST backend requires the KallistiOS Dreamcast toolchain.")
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

add_library(gex_platform STATIC src/platform/video.cpp src/platform/keyboard.cpp src/platform/renderer.cpp
    src/platform/window_error.cpp src/platform/services.cpp src/platform/sound_worker.cpp)
target_include_directories(gex_platform PUBLIC include)
target_compile_features(gex_platform PUBLIC cxx_std_17)
target_compile_options(gex_platform PRIVATE -Wall -Wextra)
if(NOT gex_backend STREQUAL "DREAMCAST" AND NOT EMSCRIPTEN)
    find_package(Threads REQUIRED)
    target_link_libraries(gex_platform PRIVATE Threads::Threads)
endif()
if(NOT gex_backend STREQUAL "WIN32" AND NOT gex_backend STREQUAL "DREAMCAST")
    target_sources(gex_platform PRIVATE src/platform/stdio/cdio.cpp src/platform/pcm.cpp)
    if(NOT WIN32)
        target_compile_definitions(gex_platform PRIVATE _FILE_OFFSET_BITS=64)
    endif()
elseif(gex_backend STREQUAL "DREAMCAST")
    target_sources(gex_platform PRIVATE
        src/platform/pcm.cpp
        src/platform/dreamcast/cdio.cpp
        src/platform/dreamcast/timer.cpp
        src/platform/dreamcast/input.cpp
        src/platform/dreamcast/pcm_output.cpp
        src/platform/dreamcast/video.cpp
        src/platform/dreamcast/pvr_renderer.cpp
        src/platform/dreamcast/save_vmu.cpp)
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
        PRIVATE third_party/libmpeg2/config_dc third_party/libmpeg2/libmpeg2)
    target_compile_options(gex_libmpeg2 PRIVATE
        -O3 -fno-lto -fomit-frame-pointer -fbuiltin -DNDEBUG -w)
    target_link_libraries(gex_platform PRIVATE gex_libmpeg2)
    # Hot platform/PVR/audio paths compiled at -O3 with SH-4 fast-math & builtins (JM-18).
    target_compile_options(gex_platform PRIVATE
        -O3 -fno-lto -fomit-frame-pointer -fbuiltin -ffast-math -ffp-contract=fast -mfsca -mfsrra
        -ffunction-sections -fdata-sections -fno-pic -DNDEBUG)
endif()
if(gex_backend STREQUAL "WIN32")
    target_sources(gex_platform PRIVATE src/platform/win32/video.cpp src/platform/win32/services.cpp
        src/platform/win32/timer.cpp src/platform/win32/sound.cpp src/platform/win32/joystick.cpp)
    target_link_libraries(gex_platform PRIVATE winmm dsound user32 gdi32)
elseif(gex_backend STREQUAL "SDL2")
    target_sources(gex_platform PRIVATE src/platform/sdl2/timer.cpp
        src/platform/sdl2/memory.cpp src/platform/sdl2/pcm_output.cpp
        src/platform/sdl2/video.cpp src/platform/sdl2/joystick.cpp)
    if(ANDROID)
        set(SDL_TEST OFF CACHE BOOL "" FORCE)
        set(SDL_SHARED ON CACHE BOOL "" FORCE)
        set(SDL_STATIC OFF CACHE BOOL "" FORCE)
        set(SDL2_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/SDL2" CACHE PATH "Path to SDL2 source tree for Android")
        add_subdirectory("${SDL2_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/SDL2" EXCLUDE_FROM_ALL)
        target_sources(gex_platform PRIVATE src/platform/android/touch_input.cpp)
        target_link_libraries(gex_platform PUBLIC SDL2::SDL2 PRIVATE log android)
        set(GEX_ANDROID_FFMPEG_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/build/android/ffmpeg-install"
            CACHE PATH "Prefix containing per-ABI static FFmpeg built for Android")
        set(_gex_android_ffmpeg_abi_dir "${GEX_ANDROID_FFMPEG_PREFIX}/${ANDROID_ABI}")
        if(EXISTS "${_gex_android_ffmpeg_abi_dir}/lib/libavformat.a"
           AND EXISTS "${_gex_android_ffmpeg_abi_dir}/lib/libavcodec.a"
           AND EXISTS "${_gex_android_ffmpeg_abi_dir}/lib/libswscale.a"
           AND EXISTS "${_gex_android_ffmpeg_abi_dir}/lib/libswresample.a"
           AND EXISTS "${_gex_android_ffmpeg_abi_dir}/lib/libavutil.a")
            target_sources(gex_platform PRIVATE src/platform/ffmpeg_video.cpp)
            target_compile_definitions(gex_platform PRIVATE GEX_HAVE_FFMPEG=1)
            target_include_directories(gex_platform PRIVATE "${_gex_android_ffmpeg_abi_dir}/include")
            target_link_libraries(gex_platform PRIVATE
                "${_gex_android_ffmpeg_abi_dir}/lib/libavformat.a"
                "${_gex_android_ffmpeg_abi_dir}/lib/libavcodec.a"
                "${_gex_android_ffmpeg_abi_dir}/lib/libswscale.a"
                "${_gex_android_ffmpeg_abi_dir}/lib/libswresample.a"
                "${_gex_android_ffmpeg_abi_dir}/lib/libavutil.a")
            message(STATUS "GEX FMV playback enabled via Android static FFmpeg (${_gex_android_ffmpeg_abi_dir})")
        else()
            message(STATUS "GEX FMV playback disabled for Android (no static FFmpeg at ${_gex_android_ffmpeg_abi_dir})")
        endif()
        set(GEX_ENABLE_FFMPEG OFF CACHE BOOL "Enable FFmpeg FMV playback when available" FORCE)
    elseif(EMSCRIPTEN)
        target_compile_options(gex_platform PUBLIC -sUSE_SDL=2)
        target_link_options(gex_platform PUBLIC -sUSE_SDL=2)
        set(GEX_EMSCRIPTEN_FFMPEG_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/ffmpeg-install"
            CACHE PATH "Prefix containing static FFmpeg built for Emscripten")
        if(EXISTS "${GEX_EMSCRIPTEN_FFMPEG_PREFIX}/lib/libavformat.a"
           AND EXISTS "${GEX_EMSCRIPTEN_FFMPEG_PREFIX}/lib/libavcodec.a"
           AND EXISTS "${GEX_EMSCRIPTEN_FFMPEG_PREFIX}/lib/libswscale.a"
           AND EXISTS "${GEX_EMSCRIPTEN_FFMPEG_PREFIX}/lib/libswresample.a"
           AND EXISTS "${GEX_EMSCRIPTEN_FFMPEG_PREFIX}/lib/libavutil.a")
            target_sources(gex_platform PRIVATE src/platform/ffmpeg_video.cpp)
            target_compile_definitions(gex_platform PRIVATE GEX_HAVE_FFMPEG=1)
            target_include_directories(gex_platform PRIVATE "${GEX_EMSCRIPTEN_FFMPEG_PREFIX}/include")
            target_link_libraries(gex_platform PRIVATE
                "${GEX_EMSCRIPTEN_FFMPEG_PREFIX}/lib/libavformat.a"
                "${GEX_EMSCRIPTEN_FFMPEG_PREFIX}/lib/libavcodec.a"
                "${GEX_EMSCRIPTEN_FFMPEG_PREFIX}/lib/libswscale.a"
                "${GEX_EMSCRIPTEN_FFMPEG_PREFIX}/lib/libswresample.a"
                "${GEX_EMSCRIPTEN_FFMPEG_PREFIX}/lib/libavutil.a")
            message(STATUS "GEX FMV playback enabled via Emscripten static FFmpeg (${GEX_EMSCRIPTEN_FFMPEG_PREFIX})")
        else()
            message(STATUS "GEX FMV playback disabled for Emscripten (no static FFmpeg at ${GEX_EMSCRIPTEN_FFMPEG_PREFIX})")
        endif()
        set(GEX_ENABLE_FFMPEG OFF CACHE BOOL "Enable FFmpeg FMV playback when available" FORCE)
    else()
        find_path(GEX_SDL2_INCLUDE_DIR SDL.h PATH_SUFFIXES SDL2 REQUIRED)
        find_path(GEX_X11_INCLUDE_DIR X11/Xlib.h REQUIRED)
        target_include_directories(gex_platform PRIVATE "${GEX_SDL2_INCLUDE_DIR}" "${GEX_X11_INCLUDE_DIR}")
        target_link_libraries(gex_platform PRIVATE SDL2 X11)
        option(GEX_ENABLE_FFMPEG "Enable FFmpeg FMV playback when available" ON)
    endif()
    if(GEX_ENABLE_FFMPEG)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(GEX_FFMPEG QUIET IMPORTED_TARGET libavformat libavcodec libswscale libswresample libavutil)
            if(GEX_FFMPEG_FOUND)
                include(CheckCXXSourceCompiles)
                set(CMAKE_REQUIRED_LIBRARIES PkgConfig::GEX_FFMPEG)
                check_cxx_source_compiles("
                    extern \"C\" {
                    #include <libavformat/avformat.h>
                    }
                    int main() { return avformat_version() == 0; }
                " GEX_FFMPEG_LINKABLE)
                unset(CMAKE_REQUIRED_LIBRARIES)
                if(GEX_FFMPEG_LINKABLE)
                    target_sources(gex_platform PRIVATE src/platform/ffmpeg_video.cpp)
                    target_compile_definitions(gex_platform PRIVATE GEX_HAVE_FFMPEG=1)
                    target_link_libraries(gex_platform PRIVATE PkgConfig::GEX_FFMPEG)
                    message(STATUS "GEX FMV playback enabled via FFmpeg")
                else()
                    message(STATUS "GEX FMV playback disabled (FFmpeg not linkable for target ABI)")
                endif()
            endif()
        endif()
    endif()
elseif(gex_backend STREQUAL "NULL")
    target_sources(gex_platform PRIVATE src/platform/null/timer.cpp
        src/platform/null/pcm_output.cpp src/platform/null/video.cpp
        src/platform/null/joystick.cpp)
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
target_compile_options(gex_recovered PRIVATE -Wall -ffunction-sections -fdata-sections)
target_link_options(gex_recovered INTERFACE -Wl,--gc-sections)
target_include_directories(gex_recovered PRIVATE include)
if(gex_backend STREQUAL "DREAMCAST")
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
set(GEX_OBJECT_DEFINITIONS "" CACHE FILEPATH "Locally extracted retail object metadata")
set(GEX_PLAYER_STATES "" CACHE FILEPATH "Locally extracted retail player state metadata")
set(GEX_STATE_NAMES "" CACHE FILEPATH "Locally extracted retail player state names")
set(GEX_TILE_ATTRIBUTES "" CACHE FILEPATH "Locally extracted retail tile collision metadata")
set(GEX_SCRIPT_TABLES "" CACHE FILEPATH "Locally extracted retail script dispatch and globals metadata")
set(GEX_SCRIPT_ROUTINES "" CACHE FILEPATH "Locally extracted retail script object callback selectors")
set(GEX_CORNER_MOTION "" CACHE FILEPATH "Locally extracted retail player corner-motion tables")
set(GEX_PLAYER_MOTION "" CACHE FILEPATH "Locally extracted retail player surface and movement tables")
set(GEX_OBJECT_RUNTIME "" CACHE FILEPATH "Locally extracted retail object runtime tables and diagnostics")
set(GEX_COLLISION_EFFECTS "" CACHE FILEPATH "Locally extracted retail collision effect tables")
set(GEX_OBJECT_EFFECTS "" CACHE FILEPATH "Locally extracted retail object effects and level diagnostics")
set(GEX_OBJECT_PALETTES "" CACHE FILEPATH "Locally extracted retail object palette animation data")
set(GEX_VOICE_SITUATIONS "" CACHE FILEPATH "Locally extracted retail voice-situation tables")
set(GEX_LEVEL_SELECTOR "" CACHE FILEPATH "Locally extracted retail level-selection metadata")
set(GEX_MENU_GRAPHICS "" CACHE FILEPATH "Locally extracted retail menu graphics data")
set(GEX_TITLE_DATA "" CACHE FILEPATH "Locally extracted retail title menu and password data")
set(GEX_PLAYER_EFFECTS "" CACHE FILEPATH "Locally extracted retail player effect data")
set(GEX_HUB_TV "" CACHE FILEPATH "Locally extracted retail hub TV and remote data")
set(GEX_RESULTS_UI "" CACHE FILEPATH "Locally extracted retail results and button UI data")
set(GEX_ENCOUNTER_MOTION "" CACHE FILEPATH "Locally extracted retail encounter motion tables")
set(gex_all_retail_tables TRUE)
function(gex_add_retail_table kind file)
    if(NOT file)
        set(gex_all_retail_tables FALSE PARENT_SCOPE)
        return()
    endif()
    set(generator "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_runtime_table.py")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/portable")
    set(output "${CMAKE_CURRENT_BINARY_DIR}/portable/retail_${kind}.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${generator}" "${file}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/functions.tsv"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/symbol_renames.json")
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${generator}" --kind "${kind}"
        "${file}" "${CMAKE_CURRENT_SOURCE_DIR}" "${output}"
        COMMAND_ERROR_IS_FATAL ANY)
    target_sources(gex_recovered PRIVATE "${output}")
endfunction()
gex_add_retail_table(objects "${GEX_OBJECT_DEFINITIONS}")
gex_add_retail_table(tiles "${GEX_TILE_ATTRIBUTES}")
gex_add_retail_table(script-native "${GEX_SCRIPT_TABLES}")
gex_add_retail_table(script-events "${GEX_SCRIPT_TABLES}")
gex_add_retail_table(script-globals "${GEX_SCRIPT_TABLES}")
gex_add_retail_table(script-routines "${GEX_SCRIPT_ROUTINES}")
gex_add_retail_table(corner-motion "${GEX_CORNER_MOTION}")
gex_add_retail_table(player-motion "${GEX_PLAYER_MOTION}")
gex_add_retail_table(object-runtime "${GEX_OBJECT_RUNTIME}")
gex_add_retail_table(collision-effects "${GEX_COLLISION_EFFECTS}")
gex_add_retail_table(object-effects "${GEX_OBJECT_EFFECTS}")
gex_add_retail_table(object-palettes "${GEX_OBJECT_PALETTES}")
gex_add_retail_table(voice-situations "${GEX_VOICE_SITUATIONS}")
gex_add_retail_table(level-selector "${GEX_LEVEL_SELECTOR}")
gex_add_retail_table(menu-graphics "${GEX_MENU_GRAPHICS}")
gex_add_retail_table(title-data "${GEX_TITLE_DATA}")
gex_add_retail_table(player-effects "${GEX_PLAYER_EFFECTS}")
gex_add_retail_table(hub-tv "${GEX_HUB_TV}")
gex_add_retail_table(results-ui "${GEX_RESULTS_UI}")
gex_add_retail_table(encounter-motion "${GEX_ENCOUNTER_MOTION}")
gex_add_retail_table(player-data "${GEX_PLAYER_STATES}")
gex_add_retail_table(player-dispatch "${GEX_PLAYER_STATES}")
gex_add_retail_table(state-names "${GEX_STATE_NAMES}")
include(CTest)
if(gex_all_retail_tables)
    if(gex_backend STREQUAL "DREAMCAST")
        add_executable(gex_dc src/platform/dreamcast/main.cpp)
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
            "-sEXPORTED_RUNTIME_METHODS=['callMain','FS','IDBFS']"
            -lidbfs.js)
    else()
        add_executable(gex_desktop src/platform/launcher.cpp)
        target_link_libraries(gex_desktop PRIVATE gex_recovered gex_platform)
        target_compile_options(gex_desktop PRIVATE -Wall -Wextra)
        if(MINGW)
            target_link_options(gex_desktop PRIVATE -static)
        endif()
    endif()
endif()
if(BUILD_TESTING)
    if(gex_all_retail_tables)
        add_executable(gex_boot_test tests/boot.cpp)
        target_link_libraries(gex_boot_test PRIVATE gex_recovered gex_platform)
        target_compile_options(gex_boot_test PRIVATE -Wall -Wextra)
        if(MINGW)
            target_link_options(gex_boot_test PRIVATE -static)
        endif()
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
    add_executable(gex_script_native_test tests/script_native.cpp)
    target_compile_options(gex_script_native_test PRIVATE -Wall -Wextra)
    target_include_directories(gex_script_native_test PRIVATE include)
    add_executable(gex_music_test tests/native_music.cpp)
    target_compile_options(gex_music_test PRIVATE -Wall -Wextra)
    target_include_directories(gex_music_test PRIVATE include)
    target_link_libraries(gex_music_test PRIVATE gex_recovered)
    target_compile_features(gex_music_test PRIVATE cxx_std_17)
    target_link_libraries(gex_script_native_test PRIVATE gex_recovered gex_platform)
    target_link_libraries(gex_sound_test PRIVATE gex_recovered gex_platform)
    target_include_directories(gex_cdio_test PRIVATE include)
    target_link_libraries(gex_timer_test PRIVATE gex_recovered gex_platform)
    target_link_libraries(gex_cdio_test PRIVATE gex_recovered gex_platform)
    if(NOT gex_backend STREQUAL "WIN32")
        target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_STDIO_ASSETS)
        target_compile_definitions(gex_sound_test PRIVATE GEX_HAS_SOFTWARE_PCM)
        add_test(NAME pcm-lifecycle COMMAND gex_sound_test --pcm-lifecycle)
        set_tests_properties(pcm-lifecycle PROPERTIES TIMEOUT 5 ENVIRONMENT "SDL_AUDIODRIVER=dummy")
    endif()
    if(GEX_FFMPEG_LINKABLE)
        add_executable(gex_fmv_test tests/fmv.cpp)
        target_compile_options(gex_fmv_test PRIVATE -Wall -Wextra)
        target_include_directories(gex_fmv_test PRIVATE include)
        target_link_libraries(gex_fmv_test PRIVATE gex_recovered gex_platform)
        add_test(NAME fmv-missing COMMAND gex_fmv_test)
        set_tests_properties(fmv-missing PROPERTIES TIMEOUT 5 ENVIRONMENT "SDL_AUDIODRIVER=dummy")
    endif()
    if(GEX_PLAYER_STATES)
        target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_PLAYER_STATES)
    endif()
    if(GEX_STATE_NAMES)
        target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_STATE_NAMES)
    endif()
    if(GEX_ENCOUNTER_MOTION)
        target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_ENCOUNTER_MOTION)
    endif()
    if(GEX_RESULTS_UI AND GEX_TITLE_DATA AND GEX_VOICE_SITUATIONS)
        target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_RESULTS_UI)
    endif()
    if(GEX_SCRIPT_TABLES)
        target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_SCRIPT_TABLES)
    endif()
    if(GEX_VOICE_SITUATIONS)
        target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_VOICE_SITUATIONS)
    endif()
    if(GEX_LEVEL_SELECTOR)
        target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_LEVEL_SELECTOR)
    endif()
    if(GEX_MENU_GRAPHICS)
        target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_MENU_GRAPHICS)
    endif()
    if(GEX_TITLE_DATA)
        target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_TITLE_DATA)
    endif()
    if(GEX_PLAYER_EFFECTS)
        target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_PLAYER_EFFECTS)
    endif()
    if(GEX_HUB_TV AND GEX_TITLE_DATA)
        target_compile_definitions(gex_cdio_test PRIVATE GEX_HAS_HUB_TV)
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
        if(gex_backend STREQUAL "WIN32")
            target_link_libraries(gex_cdio_test PRIVATE user32)
        endif()
    endif()
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/cdio-fixture")
    add_executable(gex_save_test tests/save_system_test.cpp)
    target_compile_options(gex_save_test PRIVATE -Wall -Wextra)
    target_include_directories(gex_save_test PRIVATE include)
    target_link_libraries(gex_save_test PRIVATE gex_recovered gex_platform)
    add_test(NAME save-system COMMAND gex_save_test)
    set_tests_properties(save-system PROPERTIES TIMEOUT 5)
    add_test(NAME recovered-timer COMMAND gex_timer_test)
    add_test(NAME recovered-cdio COMMAND gex_cdio_test)
    add_test(NAME recovered-input COMMAND gex_input_test)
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
