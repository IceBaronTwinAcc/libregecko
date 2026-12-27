cmake_minimum_required(VERSION 3.25)
project(LibreGeckoBgfxTools LANGUAGES C CXX)
set(BGFX_BUILD_TOOLS ON)
set(BGFX_BUILD_TOOLS_SHADER ON)
include(../bgfx-dependencies.cmake)
set(gex_shaderc_directory "${CMAKE_BINARY_DIR}/_deps/bgfx.cmake-build/cmake/bgfx")
set_target_properties(shaderc PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${gex_shaderc_directory}")
foreach(configuration IN ITEMS DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set_target_properties(shaderc PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_${configuration} "${gex_shaderc_directory}")
endforeach()
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    FetchContent_GetProperties(bgfx SOURCE_DIR gex_bgfx_source)
    target_include_directories(shaderc PRIVATE "${gex_bgfx_source}/3rdparty/d3d4linux/include")
    add_custom_target(gex_bgfx_hlsl_runtime
        COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:shaderc>/../windows"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${gex_bgfx_source}/tools/bin/windows/d3d4linux.exe"
            "${gex_bgfx_source}/tools/bin/windows/d3dcompiler_47.dll"
            "$<TARGET_FILE_DIR:shaderc>/../windows")
    add_dependencies(shaderc gex_bgfx_hlsl_runtime)
endif()
