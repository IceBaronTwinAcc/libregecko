find_program(GEX_OPENAPPX NAMES openappx DOC "Native Appx/MSIX packaging tool")
find_program(GEX_OSSLSIGNCODE NAMES osslsigncode DOC "Native Appx signature tool")
find_program(GEX_OPENSSL NAMES openssl DOC "Certificate inspection tool")
set(GEX_UWP_FFMPEG_LICENSE "" CACHE FILEPATH "License file for the static UWP FFmpeg build, if linked")
set(GEX_UWP_SIGNING_PFX "${CMAKE_CURRENT_SOURCE_DIR}/bin/Xbox/GexDev.pfx"
    CACHE FILEPATH "Existing UWP signing key and certificate")
set(GEX_UWP_SIGNING_CERT "${CMAKE_CURRENT_SOURCE_DIR}/bin/Xbox/GexDev.cer"
    CACHE FILEPATH "Trusted public UWP signing certificate (DER or PEM)")

set(uwp_package_file "${CMAKE_CURRENT_SOURCE_DIR}/bin/UWP/$<CONFIG>/Gex-x64-unsigned.appx")
add_custom_target(uwp-package
    COMMAND "${CMAKE_COMMAND}"
        "-DOUTPUT=${uwp_package_file}"
        "-DGEX_EXECUTABLE=$<TARGET_FILE:gex_uwp>"
        "-DGEX_METADATA=${CMAKE_CURRENT_BINARY_DIR}/Gex.winmd"
        "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DSDL_LICENSE=${SDL2_SOURCE_DIR}/LICENSE.txt"
        "-DFFMPEG_REQUIRED=${gex_ffmpeg_enabled}"
        "-DFFMPEG_LICENSE=${GEX_UWP_FFMPEG_LICENSE}"
        "-DBGFX_REQUIRED=${GEX_ENABLE_BGFX}"
        "-DBGFX_LICENSE=${gex_bgfx_source}/LICENSE"
        "-DBX_LICENSE=${gex_bx_source}/LICENSE"
        "-DBIMG_LICENSE=${gex_bimg_source}/LICENSE"
        "-DOPENAPPX=${GEX_OPENAPPX}"
        "-DCONFIG=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/package-uwp.cmake"
    DEPENDS gex_uwp
    BYPRODUCTS "${uwp_package_file}"
    COMMENT "Packing and checking unsigned Gex UWP package with openappx"
    VERBATIM)

set(uwp_signed_file "${CMAKE_CURRENT_SOURCE_DIR}/bin/UWP/$<CONFIG>/Gex-x64-dev-signed.appx")
add_custom_target(uwp-sign
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/sign_uwp.py"
        "--package=${uwp_package_file}"
        "--pfx=${GEX_UWP_SIGNING_PFX}"
        "--certificate=${GEX_UWP_SIGNING_CERT}"
        "--out=${uwp_signed_file}"
        "--openappx=${GEX_OPENAPPX}"
        "--osslsigncode=${GEX_OSSLSIGNCODE}"
        "--openssl=${GEX_OPENSSL}"
    DEPENDS uwp-package
    BYPRODUCTS "${uwp_signed_file}"
        "${CMAKE_CURRENT_SOURCE_DIR}/bin/UWP/$<CONFIG>/Gex-x64-dev-signed.signer.pem"
        "${CMAKE_CURRENT_SOURCE_DIR}/bin/UWP/$<CONFIG>/Gex-x64-dev-signed.verification.txt"
    COMMENT "Signing and verifying Gex UWP package with the existing development certificate"
    VERBATIM)
