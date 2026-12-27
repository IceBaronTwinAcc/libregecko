find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(gex_sdl2_android_directory "${CMAKE_CURRENT_BINARY_DIR}/sdl2-android-bgfx")
set(gex_sdl2_android_sources "${SDL2_SOURCE_DIR}/src/core/android/SDL_android.c"
    "${SDL2_SOURCE_DIR}/src/video/android/SDL_androidevents.c")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare_sdl2_android_bgfx.py" ${gex_sdl2_android_sources})
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare_sdl2_android_bgfx.py"
        --source-root "${SDL2_SOURCE_DIR}" --output-dir "${gex_sdl2_android_directory}"
    RESULT_VARIABLE gex_sdl2_android_result)
if(NOT gex_sdl2_android_result STREQUAL "0")
    message(FATAL_ERROR "Failed to prepare the SDL2 Android external-context source.")
endif()
get_target_property(gex_sdl2_sources SDL2 SOURCES)
foreach(source IN LISTS gex_sdl2_android_sources)
    if(NOT source IN_LIST gex_sdl2_sources)
        message(FATAL_ERROR "SDL2 does not contain the expected Android source: ${source}")
    endif()
    list(REMOVE_ITEM gex_sdl2_sources "${source}")
endforeach()
set_property(TARGET SDL2 PROPERTY SOURCES "${gex_sdl2_sources}")
target_sources(SDL2 PRIVATE "${gex_sdl2_android_directory}/SDL_android.c"
    "${gex_sdl2_android_directory}/SDL_androidevents.c")
target_include_directories(SDL2 PRIVATE "${SDL2_SOURCE_DIR}/src/core/android" "${SDL2_SOURCE_DIR}/src/video/android")
