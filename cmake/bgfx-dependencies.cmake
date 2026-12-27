include(FetchContent)

FetchContent_Declare(bx
    URL https://codeload.github.com/bkaradzic/bx/tar.gz/48c6256c69b6e365357ff5d7c05dbafe91ad7b9a
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_Declare(bimg
    URL https://codeload.github.com/bkaradzic/bimg/tar.gz/8ac8ecf85671fb4923bf8e4ca53c1af38563298a
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_Declare(bgfx
    URL https://codeload.github.com/bkaradzic/bgfx/tar.gz/991098b5e9bd56d09c09c8d97ed144b098557d86
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_Declare(bgfx.cmake
    URL https://codeload.github.com/bkaradzic/bgfx.cmake/tar.gz/bde764cb5c705241fb9cb1bab22cc9e7327e61cb
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

set(BGFX_BUILD_EXAMPLES OFF)
set(BGFX_BUILD_TESTS OFF)
set(BGFX_INSTALL OFF)
set(BGFX_CUSTOM_TARGETS OFF)
set(BGFX_BUILD_TOOLS_BIN2C OFF)
set(BGFX_BUILD_TOOLS_GEOMETRY OFF)
set(BGFX_BUILD_TOOLS_TEXTURE OFF)
set(BGFX_CONFIG_VIDEO OFF)
set(BGFX_CONFIG_RENDERER_WEBGPU OFF)
set(BGFX_WITH_WAYLAND OFF)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT BGFX_BUILD_TOOLS)
    set(BGFX_WITH_WAYLAND ON)
endif()
set(BIMG_CONFIG_PARSE_ENABLE OFF)
set(BIMG_CONFIG_DECODE_ENABLE OFF)
set(BGFX_CONFIG_MULTITHREADED OFF)
set(BGFX_CONFIG_MAX_VIEWS 4096)
if(NOT BGFX_BUILD_TOOLS)
    set(BGFX_OPENGL_VERSION 43)
    if(ANDROID)
        set(BGFX_OPENGLES_VERSION 30)
    endif()
endif()
FetchContent_MakeAvailable(bgfx.cmake)
if(NOT BGFX_BUILD_TOOLS)
    if(ANDROID)
        # Ranchu's Vulkan driver corrupts swapchain metadata when assigning debug object names.
        target_compile_definitions(bgfx PRIVATE BGFX_CONFIG_DEBUG_OBJECT_NAME=0)
    endif()
    if(ANDROID AND ANDROID_ABI STREQUAL "armeabi-v7a")
        # Bionic exposes ARMv7 TLS through CP15, not the compiler's __aeabi_read_tp helper.
        target_compile_options(bx PRIVATE -mtp=cp15)
    endif()
    get_target_property(gex_bimg_sources bimg SOURCES)
    list(FILTER gex_bimg_sources EXCLUDE REGEX "/3rdparty/astc-encoder/")
    set_property(TARGET bimg PROPERTY SOURCES "${gex_bimg_sources}")
    if(CMAKE_SYSTEM_NAME STREQUAL "WindowsStore")
        foreach(target bgfx bx bimg)
            target_compile_definitions(${target} PRIVATE WINAPI_FAMILY=WINAPI_FAMILY_APP
                NTDDI_VERSION=0x0A000000)
        endforeach()
        target_compile_definitions(bgfx PRIVATE BGFX_CONFIG_RENDERER_DIRECT3D12=0
            BGFX_CONFIG_RENDERER_VULKAN=0 BGFX_CONFIG_RENDERER_OPENGL=0)
        target_link_libraries(bgfx PRIVATE windowsapp)
    endif()
endif()
