set(BGFX_BUILD_TOOLS OFF)
include(${CMAKE_CURRENT_LIST_DIR}/bgfx-dependencies.cmake)
FetchContent_GetProperties(bgfx SOURCE_DIR gex_bgfx_source)
FetchContent_GetProperties(bx SOURCE_DIR gex_bx_source)
FetchContent_GetProperties(bimg SOURCE_DIR gex_bimg_source)
if(ANDROID AND GEX_BGFX_NOTICE_DIRECTORY)
    foreach(dependency bgfx bx bimg)
        string(TOUPPER "${dependency}" notice)
        configure_file("${gex_${dependency}_source}/LICENSE"
            "${GEX_BGFX_NOTICE_DIRECTORY}/${CMAKE_BUILD_TYPE}/licenses/${notice}-LICENSE.txt" COPYONLY)
    endforeach()
endif()

if(CMAKE_HOST_WIN32)
    set(gex_host_executable_suffix ".exe")
else()
    set(gex_host_executable_suffix "")
endif()
set(GEX_BGFX_SHADERC "${CMAKE_SOURCE_DIR}/build/bgfx-host/_deps/bgfx.cmake-build/cmake/bgfx/shaderc${gex_host_executable_suffix}"
    CACHE FILEPATH "Native host shaderc executable")
set(gex_shader_dependencies "")
if(NOT EXISTS "${GEX_BGFX_SHADERC}")
    include(ExternalProject)
    set(GEX_BGFX_SHADERC "${CMAKE_CURRENT_BINARY_DIR}/bgfx-tools/_deps/bgfx.cmake-build/cmake/bgfx/shaderc${gex_host_executable_suffix}")
    ExternalProject_Add(gex_bgfx_shaderc
        SOURCE_DIR "${CMAKE_SOURCE_DIR}/cmake/bgfx-host"
        BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/bgfx-tools"
        CMAKE_ARGS -DCMAKE_BUILD_TYPE=Release
        BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --config Release --target shaderc --parallel 4
        INSTALL_COMMAND ""
        BUILD_BYPRODUCTS "${GEX_BGFX_SHADERC}")
    list(APPEND gex_shader_dependencies gex_bgfx_shaderc)
endif()

if(ANDROID)
    set(gex_shader_profiles essl spirv)
elseif(EMSCRIPTEN)
    set(gex_shader_profiles essl)
    target_link_options(gex_platform PUBLIC -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2)
elseif(CMAKE_SYSTEM_NAME STREQUAL "WindowsStore")
    set(gex_shader_profiles dx11)
elseif(WIN32)
    set(gex_shader_profiles dx11 glsl spirv)
elseif(APPLE)
    set(gex_shader_profiles metal)
else()
    set(gex_shader_profiles glsl spirv)
endif()
set(gex_bgfx_shader_headers "")
foreach(profile IN LISTS gex_shader_profiles)
    if(profile STREQUAL "essl")
        set(shader_platform asm.js)
        set(shader_profile 300_es)
    elseif(profile STREQUAL "dx11")
        set(shader_platform windows)
        set(shader_profile s_5_0)
    elseif(profile STREQUAL "metal")
        set(shader_platform osx)
        set(shader_profile metal)
    elseif(profile STREQUAL "spirv")
        set(shader_platform linux)
        set(shader_profile spirv)
    else()
        set(shader_platform linux)
        set(shader_profile 330)
    endif()
    foreach(shader vs_draw vs_screen fs_draw fs_copy fs_present fs_filter fs_xbrz_mask)
        if(shader MATCHES "^vs_")
            set(shader_type vertex)
        else()
            set(shader_type fragment)
        endif()
        set(source "${CMAKE_SOURCE_DIR}/src/platform/bgfx/shaders/${shader}.sc")
        set(output "${CMAKE_CURRENT_BINARY_DIR}/bgfx-shaders/${profile}/${shader}.h")
        set(gex_shader_command "${GEX_BGFX_SHADERC}")
        if(profile STREQUAL "dx11" AND CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
            set(gex_shader_command "${CMAKE_COMMAND}" -E env
                "WINEDLLOVERRIDES=d3dcompiler_47=n\\;winepulse.drv=d\\;winealsa.drv=d"
                "PULSE_SERVER=/dev/null" "PIPEWIRE_REMOTE=nonexistent" "${GEX_BGFX_SHADERC}")
        endif()
        add_custom_command(OUTPUT "${output}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/bgfx-shaders/${profile}"
            COMMAND ${gex_shader_command} -f "${source}" -o "${output}"
                --type "${shader_type}" --platform "${shader_platform}" -p "${shader_profile}"
                --varyingdef "${CMAKE_SOURCE_DIR}/src/platform/bgfx/shaders/varying.def.sc"
                -i "${gex_bgfx_source}/src" --bin2c "${shader}_${profile}"
            DEPENDS "${source}" "${CMAKE_SOURCE_DIR}/src/platform/bgfx/shaders/common.sh"
                "${CMAKE_SOURCE_DIR}/src/platform/bgfx/shaders/xbrz.sh"
                "${CMAKE_SOURCE_DIR}/src/platform/bgfx/shaders/varying.def.sc"
                "${GEX_BGFX_SHADERC}" ${gex_shader_dependencies}
            VERBATIM)
        list(APPEND gex_bgfx_shader_headers "${output}")
    endforeach()
endforeach()
add_library(gex_bgfx STATIC src/platform/bgfx/renderer.cpp ${gex_bgfx_shader_headers})
foreach(profile IN LISTS gex_shader_profiles)
    string(TOUPPER "${profile}" shader_definition)
    target_compile_definitions(gex_bgfx PRIVATE "GEX_BGFX_SHADER_${shader_definition}=1")
endforeach()
target_compile_features(gex_bgfx PRIVATE cxx_std_20)
target_include_directories(gex_bgfx PRIVATE include "${CMAKE_CURRENT_BINARY_DIR}/bgfx-shaders")
target_compile_options(gex_bgfx PRIVATE ${gex_warning_flags})
target_link_libraries(gex_bgfx PRIVATE bgfx bx)
if(EMSCRIPTEN)
    target_compile_options(gex_bgfx PRIVATE -sUSE_SDL=2)
elseif(ANDROID)
    target_link_libraries(gex_bgfx PRIVATE SDL2::SDL2 EGL GLESv3)
elseif(WIN32 OR APPLE OR GEX_BUILD_APPIMAGE)
    target_link_libraries(gex_bgfx PRIVATE SDL2::SDL2-static)
else()
    target_include_directories(gex_bgfx PRIVATE "${GEX_SDL2_INCLUDE_DIR}")
    target_link_libraries(gex_bgfx PRIVATE SDL2)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "WindowsStore")
    target_compile_definitions(gex_bgfx PRIVATE GEX_UWP=1 WINAPI_FAMILY=WINAPI_FAMILY_APP
        NTDDI_VERSION=0x0A000000)
endif()
