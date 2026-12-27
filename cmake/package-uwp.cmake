if(CONFIG STREQUAL "Debug")
    message(FATAL_ERROR "Package a Release UWP build; the manifest references the retail C++ runtime framework.")
endif()
foreach(input OPENAPPX GEX_EXECUTABLE GEX_METADATA SDL_LICENSE)
    if(NOT EXISTS "${${input}}" OR IS_DIRECTORY "${${input}}")
        message(FATAL_ERROR "Missing ${input}: ${${input}}")
    endif()
endforeach()
if(FFMPEG_REQUIRED AND (NOT EXISTS "${FFMPEG_LICENSE}" OR IS_DIRECTORY "${FFMPEG_LICENSE}"))
    message(FATAL_ERROR "Set GEX_UWP_FFMPEG_LICENSE to the license file for the linked FFmpeg build.")
endif()

set(assets
    SplashScreen.png SplashScreen.scale-200.png SplashScreen.scale-400.png
    Square150x150Logo.png Square150x150Logo.scale-200.png
    Square310x310Logo.png Square310x310Logo.scale-200.png
    Square44x44Logo.png Square44x44Logo.scale-200.png
    Square71x71Logo.png Square71x71Logo.scale-200.png
    StoreLogo.png StoreLogo.scale-200.png
    Wide310x150Logo.png Wide310x150Logo.scale-200.png Wide310x150Logo.scale-400.png)
set(source_inputs "${SOURCE_DIR}/COPYING" "${SOURCE_DIR}/uwp/AppxManifest.xml")
foreach(asset IN LISTS assets)
    list(APPEND source_inputs "${SOURCE_DIR}/uwp/Assets/${asset}")
endforeach()
foreach(input IN LISTS source_inputs)
    if(NOT EXISTS "${input}" OR IS_DIRECTORY "${input}")
        message(FATAL_ERROR "Missing UWP package input: ${input}")
    endif()
endforeach()

get_filename_component(output_dir "${OUTPUT}" DIRECTORY)
get_filename_component(output_name "${OUTPUT}" NAME)
string(RANDOM LENGTH 16 ALPHABET 0123456789abcdef suffix)
set(staging "${output_dir}/.gex-uwp-${suffix}")
if(EXISTS "${staging}")
    message(FATAL_ERROR "Refusing to reuse existing staging directory: ${staging}")
endif()
set(layout "${staging}/layout")
set(pending "${staging}/${output_name}")
file(MAKE_DIRECTORY "${layout}/Assets")
configure_file("${GEX_EXECUTABLE}" "${layout}/Gex.exe" COPYONLY)
configure_file("${GEX_METADATA}" "${layout}/Gex.winmd" COPYONLY)
configure_file("${SOURCE_DIR}/uwp/AppxManifest.xml" "${layout}/AppxManifest.xml" COPYONLY)
configure_file("${SOURCE_DIR}/COPYING" "${layout}/COPYING.txt" COPYONLY)
configure_file("${SDL_LICENSE}" "${layout}/SDL2-LICENSE.txt" COPYONLY)
if(FFMPEG_REQUIRED)
    configure_file("${FFMPEG_LICENSE}" "${layout}/FFmpeg-LICENSE.txt" COPYONLY)
endif()
foreach(asset IN LISTS assets)
    configure_file("${SOURCE_DIR}/uwp/Assets/${asset}" "${layout}/Assets/${asset}" COPYONLY)
endforeach()

function(run_openappx)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env "TMPDIR=${staging}" "${OPENAPPX}" ${ARGN}
        RESULT_VARIABLE result)
    if(NOT result STREQUAL "0")
        file(REMOVE_RECURSE "${staging}")
        message(FATAL_ERROR "openappx ${ARGV0} failed: ${result}")
    endif()
endfunction()

run_openappx(validate --root "${layout}")
run_openappx(pack --root "${layout}" --out "${pending}" --backend python)
run_openappx(inspect --package "${pending}")
file(RENAME "${pending}" "${OUTPUT}")
file(REMOVE_RECURSE "${staging}")
message(STATUS "Unsigned UWP package: ${OUTPUT}")
