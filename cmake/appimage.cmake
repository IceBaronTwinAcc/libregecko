find_program(GEX_APPIMAGETOOL NAMES appimagetool appimagetool-x86_64.AppImage REQUIRED)
set(GEX_APPIMAGE_RUNTIME "" CACHE FILEPATH "Optional local AppImage type-2 runtime")
set(GEX_APPIMAGE_FFMPEG_LICENSE "" CACHE FILEPATH "License file for the static FFmpeg build, if linked")

set(appimage_ffmpeg_license "")
if(gex_ffmpeg_enabled)
    if(NOT EXISTS "${GEX_APPIMAGE_FFMPEG_LICENSE}" OR IS_DIRECTORY "${GEX_APPIMAGE_FFMPEG_LICENSE}")
        message(FATAL_ERROR "Set GEX_APPIMAGE_FFMPEG_LICENSE to the license file for the linked FFmpeg build.")
    endif()
    set(appimage_ffmpeg_license "${GEX_APPIMAGE_FFMPEG_LICENSE}")
endif()

set(appimage_dir "${CMAKE_CURRENT_BINARY_DIR}/appimage/$<CONFIG>")
set(appimage_file "${appimage_dir}/Gex-x86_64.AppImage")
add_custom_target(appimage
    COMMAND "${CMAKE_COMMAND}"
        "-DAPPDIR=${appimage_dir}/Gex.AppDir"
        "-DOUTPUT=${appimage_file}"
        "-DGEX_EXECUTABLE=$<TARGET_FILE:gex_desktop>"
        "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DSDL_LICENSE=${SDL2_SOURCE_DIR}/LICENSE.txt"
        "-DFFMPEG_LICENSE=${appimage_ffmpeg_license}"
        "-DAPPIMAGETOOL=${GEX_APPIMAGETOOL}"
        "-DRUNTIME=${GEX_APPIMAGE_RUNTIME}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/package-appimage.cmake"
    DEPENDS gex_desktop
    BYPRODUCTS "${appimage_file}"
    COMMENT "Packaging Gex-x86_64.AppImage"
    VERBATIM)
