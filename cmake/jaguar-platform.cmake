find_package(Python3 REQUIRED COMPONENTS Interpreter)
if(NOT EXISTS "${GEX_JAGUAR_SDK}/m68k-jaguar-elf/lib/libstdc++.a")
    message(FATAL_ERROR "Jaguar game builds require: sh tools/build_jaguar_runtime.sh")
endif()

file(GLOB_RECURSE gex_jaguar_core_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/game/*.cpp")
list(FILTER gex_jaguar_core_sources EXCLUDE REGEX "/src/engine/render/software/")
add_library(gex_recovered STATIC ${gex_jaguar_core_sources})
target_compile_features(gex_recovered PUBLIC cxx_std_17)
target_include_directories(gex_recovered PUBLIC include)
target_compile_definitions(gex_recovered PUBLIC GEX_NO_SOFTWARE_FRAMEBUFFER=1 GEX_CONSOLE=1)
target_compile_options(gex_recovered PRIVATE
    -O3 -Wall -fno-freestanding -ffunction-sections -fdata-sections -fomit-frame-pointer)

set(gex_table_generator "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_runtime_table.py")
set(gex_runtime_tables_cpp "${CMAKE_CURRENT_BINARY_DIR}/portable/retail_tables_runtime.cpp")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/portable")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${gex_table_generator}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/functions.tsv"
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/symbol_renames.json")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${gex_table_generator}" --runtime-loader
    "${CMAKE_CURRENT_SOURCE_DIR}" "${gex_runtime_tables_cpp}"
    COMMAND_ERROR_IS_FATAL ANY)
target_sources(gex_recovered PRIVATE "${gex_runtime_tables_cpp}")

find_program(jrisc_cc NAMES jrisc-elf-gcc PATHS "${GEX_JAGUAR_SDK}/bin" NO_DEFAULT_PATH REQUIRED)
set(jaguar_core_stack_size 1024)
set(gpu_object "${CMAKE_CURRENT_BINARY_DIR}/render-kernel.o")
add_custom_command(OUTPUT "${gpu_object}"
    COMMAND "${jrisc_cc}" -std=c11 -Os -ffreestanding -Wall -Wextra -Werror
        -mlocal-frame-limit=256 -Wl,--local-stack-size=512,--no-auto-overlay
        "-Wl,--dram-stack-size=${jaguar_core_stack_size}"
        "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/render-kernel.map"
        -mjaguar-object "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/jaguar/render_kernel.c" -o "${gpu_object}"
    DEPENDS src/platform/jaguar/render_kernel.c src/platform/jaguar/render_kernel.h
    VERBATIM)
set_source_files_properties("${gpu_object}" PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
set(dsp_object "${CMAKE_CURRENT_BINARY_DIR}/display-kernel.o")
add_custom_command(OUTPUT "${dsp_object}"
    COMMAND "${jrisc_cc}" -std=c11 -Os -ffreestanding -Wall -Wextra -Werror -mdsp
        -Wl,--local-stack-size=512,--no-auto-overlay
        "-Wl,--dram-stack-size=${jaguar_core_stack_size}"
        "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/display-kernel.map"
        -mjaguar-object "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/jaguar/display_kernel.c" -o "${dsp_object}"
    DEPENDS src/platform/jaguar/display_kernel.c src/platform/jaguar/display_kernel.h
        src/platform/jaguar/object_kernel.h src/platform/jaguar/texture_kernel.h src/platform/jaguar/render_kernel.h
        src/platform/jaguar/raw_page_kernel.h
    VERBATIM)
set_source_files_properties("${dsp_object}" PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
add_library(gex_platform STATIC
    src/platform/jaguar/cartridge.cpp src/platform/jaguar/runtime.cpp
    src/platform/jaguar/hardware.cpp src/platform/jaguar/audio.cpp
    src/platform/jaguar/platform.cpp src/platform/jaguar/renderer.cpp
    src/platform/jaguar/texture_memory.cpp src/platform/jaguar/object_processor.cpp src/platform/jaguar/native_atlas.cpp
    src/platform/services.cpp src/platform/renderer.cpp
    src/platform/keyboard.cpp src/platform/gamepad.cpp src/platform/window_error.cpp)
target_include_directories(gex_platform PUBLIC include)
target_compile_features(gex_platform PUBLIC cxx_std_17)
option(GEX_JAGUAR_VALIDATE_OBJECTS "Rasterize an independent full framebuffer for Object Processor comparisons" OFF)
if(GEX_JAGUAR_VALIDATE_OBJECTS)
    target_compile_definitions(gex_platform PRIVATE GEX_JAGUAR_VALIDATE_OBJECTS=1)
endif()
target_compile_definitions(gex_platform PUBLIC GEX_NO_SOFTWARE_FRAMEBUFFER=1 GEX_CONSOLE=1)
target_compile_options(gex_platform PRIVATE -O3 -Wall -fno-freestanding
    -ffunction-sections -fdata-sections -fomit-frame-pointer)
add_executable(gex_jaguar src/platform/jaguar/main.cpp "${gpu_object}" "${dsp_object}")
set_target_properties(gex_jaguar PROPERTIES OUTPUT_NAME Gex SUFFIX .elf)
target_compile_options(gex_jaguar PRIVATE -Os -Wall -fno-freestanding -ffunction-sections -fdata-sections)
target_link_options(gex_jaguar PRIVATE
    "-Wl,--defsym,__jaguar_gpu_stack_guard=gpu___dram_stack-${jaguar_core_stack_size}"
    "-Wl,--defsym,__jaguar_dsp_stack_guard=dsp___dram_stack-${jaguar_core_stack_size}"
    -Wl,--gc-sections -Wl,--defsym,__jag_text_start=0x802000
    -Wl,--defsym,__jag_data_start=0x4000 -Wl,--defsym,__jag_stack_size=16384
    "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/Gex.map")
target_link_libraries(gex_jaguar PRIVATE
    -Wl,--start-group gex_recovered gex_platform stdc++ m c gcc jaguar -Wl,--end-group)
add_custom_command(TARGET gex_jaguar POST_BUILD
    COMMAND "${CMAKE_OBJCOPY}" -O binary "$<TARGET_FILE:gex_jaguar>" "${CMAKE_CURRENT_BINARY_DIR}/Gex.bin"
    BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/Gex.bin"
    VERBATIM)
