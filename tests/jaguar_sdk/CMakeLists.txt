cmake_minimum_required(VERSION 3.25)
project(LibreGeckoJaguarSdkTests LANGUAGES C CXX)

if(NOT CMAKE_CROSSCOMPILING OR NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "m68000")
    message(FATAL_ERROR "Configure with -DCMAKE_TOOLCHAIN_FILE=../../cmake/jaguar.cmake")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(jrisc_cc NAMES jrisc-elf-gcc PATHS "${GEX_JAGUAR_SDK}/bin" NO_DEFAULT_PATH REQUIRED)

foreach(core gpu dsp)
    set(core_flags)
    if(core STREQUAL "dsp")
        list(APPEND core_flags -mdsp)
    endif()
    set(core_object "${CMAKE_CURRENT_BINARY_DIR}/${core}.o")
    add_custom_command(OUTPUT "${core_object}"
        COMMAND "${jrisc_cc}" -std=c11 -Os -ffreestanding -Wall -Wextra -Werror
            ${core_flags} -mjaguar-object "${CMAKE_CURRENT_SOURCE_DIR}/kernel.c" -o "${core_object}"
        DEPENDS kernel.c
        VERBATIM)
    set_source_files_properties("${core_object}" PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
    list(APPEND core_objects "${core_object}")
endforeach()

add_executable(libregecko_jaguar_sdk main.cpp c_probe.c ${core_objects})
set_target_properties(libregecko_jaguar_sdk PROPERTIES
    OUTPUT_NAME sdk-smoke SUFFIX .elf
    C_STANDARD 11 C_STANDARD_REQUIRED YES C_EXTENSIONS NO
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_compile_options(libregecko_jaguar_sdk PRIVATE -Os -Wall -Wextra -Werror)
target_link_options(libregecko_jaguar_sdk PRIVATE
    -Wl,--defsym,__jag_text_start=0x802000
    -Wl,--defsym,__jag_data_start=0x4000
    "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/sdk-smoke.map")

set(raw_image "${CMAKE_CURRENT_BINARY_DIR}/sdk-smoke.bin")
add_custom_command(TARGET libregecko_jaguar_sdk POST_BUILD
    COMMAND "${CMAKE_OBJCOPY}" -O binary "$<TARGET_FILE:libregecko_jaguar_sdk>" "${raw_image}"
    BYPRODUCTS "${raw_image}"
    VERBATIM)

enable_testing()
add_test(NAME jaguar-sdk-layout COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/verify_elf.py" "$<TARGET_FILE:libregecko_jaguar_sdk>" "${raw_image}")
add_test(NAME jaguar-private-packer COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_packer.py")
set_tests_properties(jaguar-private-packer PROPERTIES
    ENVIRONMENT "PYTHONPYCACHEPREFIX=${CMAKE_CURRENT_BINARY_DIR}/pycache")

if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    find_program(xvfb_run NAMES xvfb-run)
    find_program(xauth NAMES xauth)
    find_program(xwininfo NAMES xwininfo)
    if(xvfb_run AND xauth AND xwininfo)
        add_test(NAME jaguar-headless-isolation COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/test_headless.py")
    endif()
endif()
