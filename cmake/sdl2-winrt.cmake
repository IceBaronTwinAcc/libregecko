find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(gex_sdl2_winrt_directory "${CMAKE_CURRENT_BINARY_DIR}/sdl2-winrt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare_sdl2_winrt.py"
    "${SDL2_SOURCE_DIR}/src/core/winrt/SDL_winrtapp_direct3d.cpp"
    "${SDL2_SOURCE_DIR}/src/video/winrt/SDL_winrtvideo.cpp"
    "${SDL2_SOURCE_DIR}/src/audio/wasapi/SDL_wasapi_winrt.cpp")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare_sdl2_winrt.py"
        --source-root "${SDL2_SOURCE_DIR}" --output-dir "${gex_sdl2_winrt_directory}"
    RESULT_VARIABLE gex_sdl2_winrt_result)
if(NOT gex_sdl2_winrt_result STREQUAL "0")
    message(FATAL_ERROR "Failed to prepare the SDL2 Xbox WinRT compatibility sources.")
endif()

get_target_property(gex_sdl2_sources SDL2-static SOURCES)
foreach(source IN ITEMS src/core/winrt/SDL_winrtapp_direct3d.cpp src/video/winrt/SDL_winrtvideo.cpp
        src/audio/wasapi/SDL_wasapi_winrt.cpp)
    if(NOT "${SDL2_SOURCE_DIR}/${source}" IN_LIST gex_sdl2_sources)
        message(FATAL_ERROR "SDL2-static does not contain the expected WinRT source: ${source}")
    endif()
    list(REMOVE_ITEM gex_sdl2_sources "${SDL2_SOURCE_DIR}/${source}")
endforeach()
set_property(TARGET SDL2-static PROPERTY SOURCES "${gex_sdl2_sources}")
set(gex_sdl2_winrt_sources
    "${gex_sdl2_winrt_directory}/SDL_winrtapp_direct3d.cpp"
    "${gex_sdl2_winrt_directory}/SDL_winrtvideo.cpp"
    "${gex_sdl2_winrt_directory}/SDL_wasapi_winrt.cpp")
target_sources(SDL2-static PRIVATE ${gex_sdl2_winrt_sources})
target_include_directories(SDL2-static PRIVATE
    "${SDL2_SOURCE_DIR}/src/core/winrt" "${SDL2_SOURCE_DIR}/src/video/winrt"
    "${SDL2_SOURCE_DIR}/src/audio/wasapi")
set_source_files_properties(${gex_sdl2_winrt_sources}
    PROPERTIES COMPILE_OPTIONS "${gex_winrt_compile_options}")
