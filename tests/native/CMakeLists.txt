cmake_minimum_required(VERSION 3.20)
project(LibreGeckoNativeTests LANGUAGES CXX)

get_filename_component(port "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(native-script-callbacks "${port}/tests/script_native.cpp"
    "${port}/src/engine/script/script_native.cpp"
    "${port}/src/engine/script/script_set_frame_group.cpp" "${port}/src/engine/script/script_set_frame_index.cpp"
    "${port}/src/engine/script/script_clear_mid_point.cpp"
    "${port}/src/engine/script/script_add_work_field.cpp" "${port}/src/engine/script/script_sub_work_field.cpp"
    "${port}/src/engine/script/script_get_level_status.cpp"
    "${port}/src/engine/script/script_mod_work_field.cpp" "${port}/src/engine/script/script_draw_object.cpp"
    "${port}/src/engine/script/event_extract_short.cpp")
target_compile_definitions(native-script-callbacks PRIVATE GEX_NATIVE_SCRIPT_PROBE)

add_executable(native-runtime "${port}/tests/native_runtime.cpp"
    "${port}/tests/native_blocks.cpp"
    "${port}/tests/native_motion_paths.cpp" "${port}/src/game/objects/object_advance_motion_path.cpp"
    "${port}/src/engine/archive/bloc_init_table.cpp" "${port}/src/engine/archive/bloc_loaded.cpp"
    "${port}/src/engine/archive/bloc_block_loader.cpp" "${port}/src/engine/archive/bloc_free_blocks.cpp"
    "${port}/tests/glob_extras.cpp" "${port}/src/game/objects/gob_extra_resolve.cpp"
    "${port}/src/engine/render/rm_extra_resolve.cpp"
    "${port}/tests/native_textures.cpp"
    "${port}/tests/native_cache_release.cpp" "${port}/src/engine/render/image_cache_release_draw_entry.cpp"
    "${port}/src/engine/render/image_cache_clear_linked_entry.cpp"
    "${port}/tests/native_cache_owners.cpp"
    "${port}/src/engine/render/draw_cache_init.cpp" "${port}/src/engine/render/draw_cache_clear.cpp"
    "${port}/src/engine/render/image_cache_evict_overlapping_slots.cpp"
    "${port}/src/engine/render/image_cache_allocate_texture_rectangle.cpp"
    "${port}/src/engine/render/image_cache_get_single_record.cpp" "${port}/src/engine/render/image_cache_get_record_chain.cpp"
    "${port}/src/engine/render/tile_cache_get_palette_slot.cpp" "${port}/src/engine/render/image_cache_queue_tile_draw_record.cpp"
    "${port}/src/engine/render/img_unpack.cpp" "${port}/src/engine/render/graphics_pack_clut_id.cpp"
    "${port}/src/engine/render/rm_load_textures.cpp" "${port}/src/game/objects/gob_load_textures.cpp"
    "${port}/src/engine/archive/archive_storage.cpp" "${port}/src/engine/glob/glob_runtime.cpp" "${port}/src/engine/script/script_images.cpp"
    "${port}/src/engine/script/script_returns.cpp"
    "${port}/src/game/level/par_draw_parallax.cpp" "${port}/src/engine/archive/link_resolve.cpp")
target_sources(native-runtime PRIVATE
    "${port}/src/engine/math/lst_insert_before.cpp"
    "${port}/src/engine/math/lst_insert_after.cpp"
    "${port}/src/engine/math/lst_remove.cpp"
    "${port}/src/engine/math/lst_add_tail.cpp"
    "${port}/src/engine/math/lst_rem_tail.cpp"
    "${port}/src/engine/math/lst_init.cpp")
target_compile_definitions(native-runtime PRIVATE GEX_NATIVE_RUNTIME_PROBE)

add_executable(native-vram "${port}/tests/native_vram.cpp"
    "${port}/src/engine/render/vram_uploads.cpp"
    "${port}/src/engine/render/software/graphics_upload_vram_rectangle.cpp"
    "${port}/src/platform/renderer.cpp"
    "${port}/src/game/core/game_pause.cpp")
target_compile_definitions(native-vram PRIVATE GEX_RENDERER_SOFTWARE=1)

add_executable(native-sprites "${port}/tests/native_sprites.cpp" "${port}/src/engine/render/graphics_queue_sprite_draw_packets.cpp")
add_executable(native-transformed-sprites "${port}/tests/native_transformed_sprites.cpp"
    "${port}/src/engine/render/graphics_queue_transformed_sprite.cpp")
add_executable(native-retail-data "${port}/tests/native_retail_data.cpp")
target_compile_definitions(native-retail-data PRIVATE GEX_NATIVE_RETAIL_PROBE)
add_executable(native-dc-textures "${port}/tests/dreamcast_texture_memory.cpp"
    "${port}/src/platform/dreamcast/texture_memory.cpp")
add_executable(native-dc-audio "${port}/tests/dreamcast_audio_gain.cpp")
add_executable(native-jaguar-textures "${port}/tests/jaguar_textures.cpp"
    "${port}/src/platform/jaguar/texture_memory.cpp" "${port}/src/platform/jaguar/render_kernel.c")
set_source_files_properties("${port}/src/platform/jaguar/render_kernel.c" PROPERTIES
    LANGUAGE CXX COMPILE_DEFINITIONS
    "main=jaguar_raster;pages=gpu_pages;draws=gpu_draws;draw_count=gpu_draw_count;framebuffer=gpu_framebuffer;object_list=gpu_object_list;coverage=gpu_coverage")
target_include_directories(native-jaguar-textures PRIVATE "${port}/include")
target_compile_features(native-jaguar-textures PRIVATE cxx_std_17)
add_executable(native-jaguar-cartridge "${port}/tests/jaguar_cartridge.cpp"
    "${port}/src/platform/jaguar/cartridge.cpp")
target_compile_features(native-jaguar-cartridge PRIVATE cxx_std_17)
add_executable(native-jaguar-runtime "${port}/tests/jaguar_runtime.cpp")
target_include_directories(native-jaguar-runtime PRIVATE "${port}/include")
target_compile_features(native-jaguar-runtime PRIVATE cxx_std_17)
add_executable(native-jaguar-objects "${port}/tests/jaguar_objects.cpp"
    "${port}/src/platform/jaguar/object_processor.cpp" "${port}/src/platform/jaguar/cartridge.cpp")
target_include_directories(native-jaguar-objects PRIVATE "${port}/include")
target_compile_features(native-jaguar-objects PRIVATE cxx_std_17)
add_executable(native-jaguar-atlas "${port}/tests/jaguar_atlas.cpp"
    "${port}/src/platform/jaguar/native_atlas.cpp" "${port}/src/platform/jaguar/texture_memory.cpp")
target_include_directories(native-jaguar-atlas PRIVATE "${port}/include")
target_compile_features(native-jaguar-atlas PRIVATE cxx_std_17)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
target_compile_features(native-dc-audio PRIVATE cxx_std_17)
target_include_directories(native-dc-textures PRIVATE "${port}/include")
target_compile_features(native-dc-textures PRIVATE cxx_std_17)
add_executable(native-script-math "${port}/tests/native_script_math.cpp")
add_executable(native-intros "${port}/tests/native_intros.cpp"
    "${port}/src/engine/glob/obi_initialize_object_intro_tracker.cpp" "${port}/src/engine/glob/obi_new_object_intro_tracker.cpp"
    "${port}/src/engine/glob/obi_introduce_all_immediate.cpp" "${port}/src/engine/glob/obi_introduce_objects.cpp")
add_executable(native-spatial-sound "${port}/tests/native_spatial_sound.cpp"
    "${port}/src/engine/audio/snd_play_ob_sound.cpp")
include(../music_fixture_sources.cmake)
add_executable(native-music ${gex_music_fixture_sources})

add_executable(native-archive "${port}/tests/native_archive.cpp"
    "${port}/src/engine/archive/file_open.cpp" "${port}/src/engine/archive/file_read_maybe_from_idl.cpp")

add_executable(native-palettes "${port}/tests/native_palettes.cpp"
    "${port}/tests/native_animated_palette.cpp"
    "${port}/src/game/objects/object_draw_animated_palette_and_optional_particles.cpp"
    "${port}/src/engine/render/adjust_plut.cpp" "${port}/src/engine/render/color_convert_rgb_to_hsv.cpp"
    "${port}/src/engine/render/color_convert_hsv_to_rgb.cpp")

add_executable(native-globs "${port}/tests/native_globs.cpp" "${port}/src/engine/glob/glob_runtime.cpp"
    "${port}/src/engine/archive/archive_storage.cpp" "${port}/src/engine/script/script_images.cpp" "${port}/src/engine/archive/link_resolve.cpp"
    "${port}/src/game/objects/gob_resolve_load_object.cpp" "${port}/src/engine/render/background_draw_visible_parts.cpp")

foreach(target native-script-callbacks native-runtime native-vram native-sprites native-transformed-sprites native-retail-data native-archive native-palettes native-globs native-script-math native-intros native-spatial-sound native-music)
    target_include_directories(${target} PRIVATE "${port}/include")
    target_compile_features(${target} PRIVATE cxx_std_14)
endforeach()
enable_testing()
add_test(NAME native-dc-textures COMMAND native-dc-textures)
add_test(NAME native-dc-audio COMMAND native-dc-audio)
add_test(NAME native-jaguar-textures COMMAND native-jaguar-textures)
add_test(NAME native-jaguar-cartridge COMMAND native-jaguar-cartridge)
add_test(NAME native-jaguar-runtime COMMAND native-jaguar-runtime)
add_test(NAME native-jaguar-objects COMMAND native-jaguar-objects)
add_test(NAME native-jaguar-atlas COMMAND "${Python3_EXECUTABLE}"
    "${port}/tests/jaguar_sdk/test_atlas.py" "$<TARGET_FILE:native-jaguar-atlas>")
set_tests_properties(native-jaguar-atlas PROPERTIES
    ENVIRONMENT "PYTHONPYCACHEPREFIX=${CMAKE_BINARY_DIR}/pycache;SDL_AUDIODRIVER=dummy")
add_test(NAME native-script-callbacks COMMAND native-script-callbacks)
add_test(NAME native-runtime COMMAND native-runtime)
add_test(NAME native-vram COMMAND native-vram)
add_test(NAME native-sprites COMMAND native-sprites)
add_test(NAME native-transformed-sprites COMMAND native-transformed-sprites)
add_test(NAME native-retail-data COMMAND native-retail-data)
add_test(NAME native-archive COMMAND native-archive)
add_test(NAME native-palettes COMMAND native-palettes)
add_test(NAME native-globs COMMAND native-globs)
add_test(NAME native-script-math COMMAND native-script-math)
add_test(NAME native-intros COMMAND native-intros)
add_test(NAME native-spatial-sound COMMAND native-spatial-sound)
add_test(NAME native-music COMMAND native-music)
