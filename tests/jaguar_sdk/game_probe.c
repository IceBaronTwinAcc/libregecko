//__BIGPEMU_SCRIPT_MODULE__
//__BIGPEMU_META_DESC__ "Read-only LibreGecko Jaguar game development probe."

#include "bigpcrt.h"
#include "libregecko_game_probe_addresses.h"

static int frame_event = -1, loaded_event = -1;
static unsigned frames, log_cursor, snapshot_frame, initialized;
static unsigned gpu_profile[256];
static unsigned gpu_stack = 0xf04000;
static unsigned gpu_busy_frames, cpu_busy_frames;
static unsigned cpu_profile[2048], was_gpu_busy;
static unsigned profiling_gameplay;

#ifdef CAPTURE_TEXTURES
static unsigned vram_word(unsigned x, unsigned y) {
    const unsigned page = PAGES + (((y & 511) >> 4) * 128 + ((x & 1023) >> 3)) * 8;
    const unsigned source = bigpemu_jag_read32(page);
    if (!source)
        return 0;
    unsigned word = bigpemu_jag_read16(source + ((y & 15) * bigpemu_jag_read16(page + 4) + (x & 7)) * 2);
    const unsigned flags = bigpemu_jag_read16(page + 6);
    if (flags & 1)
        word = ((word << 8) | (word >> 8)) & 65535;
    else if (flags & 2)
        word = ((word >> 12) | ((word >> 4) & 240) | ((word << 4) & 3840) | (word << 12)) & 65535;
    return word;
}
#endif

#ifdef CAPTURE_TEXTURES
static void capture_textures(unsigned number) {
    if (number >= 10000)
        return;
    char name[] = "libregecko-textures-0000.bin";
    for (unsigned i = 0, value = number; i < 4; ++i, value /= 10)
        name[sizeof(name) - 6 - i] = '0' + value % 10;
    const uint64_t file = fs_open(name, 1);
    if (!file)
        return;
    const unsigned char header[16] = {'L', 'G', 'J', 'T', 'X', '0', '0', '1', 0, 0, 1, 36, 0, 0, 0, 0};
    fs_write(header, sizeof(header), file);
    unsigned char record[292];
    for (unsigned i = 0; i < bigpemu_jag_read32(DRAW_COUNT) && i < 512; ++i) {
        const unsigned draw = DRAWS + i * 56;
        const unsigned tpage = bigpemu_jag_read16(draw + 44), clut = bigpemu_jag_read16(draw + 46);
        if (bigpemu_jag_read8(draw + 51) != 1 || ((tpage >> 7) & 3) || bigpemu_jag_read32(draw + 8) != 65536 ||
            bigpemu_jag_read32(draw + 20) != 65536 || bigpemu_jag_read32(draw + 12) || bigpemu_jag_read32(draw + 16))
            continue;
        const unsigned u = (bigpemu_jag_read32(draw) >> 16) & 255;
        const unsigned v = (bigpemu_jag_read32(draw + 4) >> 16) & 255;
        const unsigned width = bigpemu_jag_read16(draw + 40), height = bigpemu_jag_read16(draw + 42);
        for (unsigned y = 0; y < height;) {
            const unsigned ty = (v + y) & 255;
            for (unsigned x = 0; x < width;) {
                const unsigned tx = (u + x) & 255;
                const unsigned bx = (tpage & 15) * 64 + (tx / 4 & ~7u);
                const unsigned by = (tpage & 16) * 16 + (ty & ~15u);
                for (unsigned row = 0; row < 16; ++row)
                    for (unsigned column = 0; column < 8; ++column) {
                        const unsigned word = vram_word(bx + column, by + row);
                        const unsigned index = (row * 8 + column) * 2;
                        record[index] = word;
                        record[index + 1] = word >> 8;
                    }
                for (unsigned color = 0; color < 16; ++color) {
                    const unsigned word = vram_word((clut & 63) * 16 + color, clut >> 6);
                    record[256 + color * 2] = word;
                    record[257 + color * 2] = word >> 8;
                }
                record[288] = bigpemu_jag_read8(draw + 48);
                record[289] = bigpemu_jag_read8(draw + 49);
                record[290] = bigpemu_jag_read8(draw + 50);
                record[291] = 0;
                fs_write(record, sizeof(record), file);
                unsigned step = 32 - (tx & 31);
                if (step > width - x)
                    step = width - x;
                x += step;
            }
            unsigned step = 16 - (ty & 15);
            if (step > height - y)
                step = height - y;
            y += step;
        }
    }
    fs_close(file);
}
#endif

#ifdef CAPTURE_RAW_PAGES
static void capture_raw_pages(void) {
    const uint64_t file = fs_open("libregecko-rawpages-0000.bin", 1);
    if (!file)
        return;
    const unsigned char header[16] = {'L', 'G', 'J', 'T', 'X', '0', '0', '1', 0, 0, 1, 36, 0, 0, 0, 0};
    fs_write(header, sizeof(header), file);
    unsigned char record[292] = {0};
    for (unsigned page = 0; page < 4096; ++page) {
        const unsigned source = bigpemu_jag_read32(PAGES + page * 8);
        const unsigned flags = bigpemu_jag_read16(PAGES + page * 8 + 6);
        if (!source || (flags & 1))
            continue;
        const unsigned stride = bigpemu_jag_read16(PAGES + page * 8 + 4);
        if (stride == 8)
            bigpemu_jag_sysmemread(record, source, 256);
        else
            for (unsigned y = 0; y < 16; ++y)
                bigpemu_jag_sysmemread(record + y * 16, source + y * stride * 2, 16);
        if (flags & 2) {
            for (unsigned i = 0; i < 256; ++i)
                record[i] = (record[i] << 4) | (record[i] >> 4);
        } else {
            for (unsigned i = 0; i < 256; i += 2) {
                const unsigned char value = record[i];
                record[i] = record[i + 1];
                record[i + 1] = value;
            }
        }
        fs_write(record, sizeof(record), file);
    }
    fs_close(file);
}
#endif

static void compose_row(unsigned y, unsigned *row) {
    for (unsigned x = 0; x < 320; ++x)
        row[x] = 0;
    const unsigned objects = bigpemu_jag_read32(OBJECTS), first = bigpemu_jag_read32(FIRST);
    const unsigned colors = bigpemu_jag_read32(PALETTE), count = bigpemu_jag_read32(OBJECT_COUNT);
    const unsigned top = bigpemu_jag_read32(DISPLAY_TOP);
    for (unsigned i = 0; i < count && i < 1024; ++i) {
        const unsigned high = bigpemu_jag_read32(first + i * 8), low = bigpemu_jag_read32(first + i * 8 + 4);
        if (low & 7)
            continue;
        const unsigned ypos = ((low >> 3) & 2047) - top, height = (low >> 14) & 1023;
        if (y * 2 < ypos || (y * 2 - ypos) / 2 >= height)
            continue;
        const unsigned p2h = bigpemu_jag_read32(objects + i * 16 + 8);
        const unsigned p2l = bigpemu_jag_read32(objects + i * 16 + 12);
        const unsigned depth = (p2l >> 12) & 7, per_phrase = depth == 2 ? 16 : 4;
        const unsigned width = ((p2l >> 28) | ((p2h & 63) << 4)) * per_phrase;
        const unsigned stride = (p2l >> 18) & 1023, pitch = (p2l >> 15) & 7;
        const unsigned source = ((high >> 11) << 3) + ((y * 2 - ypos) / 2) * stride * 8;
        const unsigned bank = (p2h >> 9) & 15, transparent = (p2h >> 15) & 1;
        const int xpos = (int)(p2l << 20) >> 20;
        for (unsigned x = 0; x < width; ++x) {
            if (xpos + (int)x < 0 || xpos + (int)x >= 320)
                continue;
            const unsigned data = source + (x / per_phrase) * pitch * 8;
            unsigned index, pixel;
            if (depth == 2) {
                index = (bigpemu_jag_read8(data + (x % 16) / 2) >> ((1 - (x & 1)) * 4)) & 15;
                pixel = bigpemu_jag_read16(colors + (bank * 16 + index) * 2);
            } else {
                index = pixel = bigpemu_jag_read16(data + (x % 4) * 2);
            }
            if (transparent && !index)
                continue;
            row[xpos + x] = pixel;
        }
    }
}

static void snapshot(unsigned game_frame) {
    if (!bigpemu_jag_read32(OBJECTS))
        return;
    const uint64_t file = fs_open("libregecko-frame.ppm", 1);
    printf("Snapshot: objects=%u native=%u file=%x\n", bigpemu_jag_read32(OBJECT_COUNT),
           bigpemu_jag_read32(NATIVE_DRAWS), (unsigned)file);
    printf("Timing: frame=%u prepare=%u gpu_wait=%u present=%u uploads=%u memory=%x dsp=%u video=%u\n",
           bigpemu_jag_read32(FRAME_MS), bigpemu_jag_read32(PREPARE_MS), bigpemu_jag_read32(GPU_MS),
           bigpemu_jag_read32(PRESENT_MS), bigpemu_jag_read32(UPLOAD_MS), bigpemu_jag_read16(0xf00000),
           bigpemu_jag_read32(DSP_JOBS), bigpemu_jag_read32(VIDEO_SERIAL));
    printf("Atlas cache: hits=%u misses=%u\n", bigpemu_jag_read32(ATLAS_HITS), bigpemu_jag_read32(ATLAS_MISSES));
    printf("Prepare: native=%u patches=%u cached=%u batches=%u\n", bigpemu_jag_read32(NATIVE_MS),
           bigpemu_jag_read32(PATCH_MS), bigpemu_jag_read32(CACHED_DRAWS), bigpemu_jag_read32(RASTER_BATCHES));
    printf("Native rejects: geometry=%u UV=%u storage=%u pages=%u alignment=%u zero=%u holes=%u banks=%u\n",
           bigpemu_jag_read32(REJECTIONS + 4), bigpemu_jag_read32(REJECTIONS + 8), bigpemu_jag_read32(REJECTIONS + 12),
           bigpemu_jag_read32(REJECTIONS + 16), bigpemu_jag_read32(REJECTIONS + 20),
           bigpemu_jag_read32(REJECTIONS + 24), bigpemu_jag_read32(REJECTIONS + 28),
           bigpemu_jag_read32(REJECTIONS + 32));
    if (!file)
        return;
    const char header[] = "P6\n320 224\n255\n";
    fs_write(header, sizeof(header) - 1, file);
    unsigned hash = 2166136261u;
    unsigned char row[320 * 3];
    unsigned composed[320];
    unsigned mismatches = 0;
    for (unsigned y = 0; y < 224; ++y) {
        compose_row(y, composed);
        for (unsigned x = 0; x < 320; ++x) {
            const unsigned pixel = composed[x];
#ifdef COMPARE_REFERENCE
            const unsigned reference = bigpemu_jag_read16(bigpemu_jag_read32(VISIBLE) + (y * 320 + x) * 2);
            if (reference != pixel) {
                if (!mismatches)
                    printf("First pixel difference: x=%u y=%u object=%x reference=%x\n", x, y, pixel, reference);
                ++mismatches;
            }
#endif
            hash = (hash ^ pixel) * 16777619u;
            const unsigned red = pixel >> 11, green = pixel & 63, blue = (pixel >> 6) & 31;
            row[x * 3] = (red << 3) | (red >> 2);
            row[x * 3 + 1] = (green << 2) | (green >> 4);
            row[x * 3 + 2] = (blue << 3) | (blue >> 2);
        }
        fs_write(row, sizeof(row), file);
    }
    fs_close(file);
#ifdef COMPARE_REFERENCE
    printf("Reference: mismatches=%u\n", mismatches);
#else
    (void)mismatches;
#endif
    printf("Frame: game=%u video=%u hash=%x player=%d,%d camera=%d,%d buttons=%x input=%x clock=%u\n", game_frame,
           frames, hash, (int)bigpemu_jag_read32(PLAYER_X), (int)bigpemu_jag_read32(PLAYER_Y),
           (int)bigpemu_jag_read32(CAMERA_X), (int)bigpemu_jag_read32(CAMERA_Y), bigpemu_jag_get_buttons(0),
           bigpemu_jag_read32(INPUT), bigpemu_jag_read32(CLOCK));
    printf("Lifecycle: level=%d flow=%d transition=%d hp=%d restarts=%u\n", (int)bigpemu_jag_read32(LEVEL_INDEX),
           (int)bigpemu_jag_read32(LEVEL_FLOW), (int)bigpemu_jag_read32(LEVEL_TRANSITION),
           (int)bigpemu_jag_read32(PLAYER_HP), bigpemu_jag_read32(RESTARTS));
}

static void probe_copy(const uint32_t address) {
    const unsigned sp = bigpemu_jag_m68k_get_areg(7);
    const unsigned dest = bigpemu_jag_read32(sp + 4);
    if (dest < 0x4000)
        printf("Low memory copy: PC=%x caller=%x dest=%x size=%x\n", address, bigpemu_jag_read32(sp), dest,
               bigpemu_jag_read32(sp + 12));
}

static void probe_startup(const uint32_t address) {
    const unsigned renderer = bigpemu_jag_read32(RENDERER_SLOT);
    const unsigned vtable = bigpemu_jag_read32(renderer);
    printf("Startup: PC=%x phase=%u renderer=%x vtable=%x direct=%x\n", address, bigpemu_jag_read32(PHASE), renderer,
           vtable, bigpemu_jag_read32(vtable + 36));
}

#ifdef PROFILE_STAGES
static const unsigned stage_addresses[] = STAGE_ADDRESSES;
static const char *stage_names[] = {"play",
                                    "objects",
                                    "draw_objects",
                                    "collisions",
                                    "camera",
                                    "block_anims",
                                    "tile_anims",
                                    "tiles",
                                    "cels",
                                    "timer",
                                    "present",
                                    "memcpy",
                                    "memset",
                                    "snprintf",
                                    "sdiv32",
                                    "udiv32",
                                    "sdiv64",
                                    "display_object",
                                    "sprite_submit",
                                    "image_operation",
                                    "image_clean",
                                    "palette_select",
                                    "find_glob",
                                    "sprite_modulation",
                                    "display_transformed",
                                    "display_positioned",
                                    "upload_vram",
                                    "texture_upload",
                                    "atlas_invalidate",
                                    "mapped_tag",
                                    "append_native",
                                    "atlas_sample",
                                    "atlas_lookup",
                                    "resolve_page",
                                    "prune_objects",
                                    "finish_objects",
                                    "present_objects"};
enum { STAGE_COUNT = sizeof(stage_addresses) / sizeof(stage_addresses[0]) };
_Static_assert(sizeof(stage_names) / sizeof(stage_names[0]) == STAGE_COUNT, "stage names");
static unsigned stage_ms[STAGE_COUNT], stage_own_ms[STAGE_COUNT], stage_calls[STAGE_COUNT], stage_depth;
static struct {
    unsigned return_pc, id, start, children;
} stage_stack[64];

static void stage_report(unsigned frame);

static void stage_return(const uint32_t address) {
    const unsigned now = bigpemu_jag_read32(CLOCK);
    while (stage_depth && stage_stack[stage_depth - 1].return_pc == address) {
        --stage_depth;
        const unsigned id = stage_stack[stage_depth].id;
        const unsigned elapsed = now - stage_stack[stage_depth].start;
        stage_ms[id] += elapsed;
        stage_own_ms[id] += elapsed - stage_stack[stage_depth].children;
        ++stage_calls[id];
        if (stage_depth)
            stage_stack[stage_depth - 1].children += elapsed;
        if (id == 0)
            stage_report(bigpemu_jag_read32(FRAMES) + 1);
    }
    for (unsigned i = 0; i < stage_depth; ++i)
        if (stage_stack[i].return_pc == address)
            return;
    bigpemu_jag_m68k_bp_del(address);
}

static void stage_enter(const uint32_t address) {
    if (address == MEMCPY || address == MEMSET)
        probe_copy(address);
    if (bigpemu_jag_read32(PHASE) != 6)
        return;
    if (stage_depth == 64) {
        printf("Stage profiler overflow\n");
        return;
    }
    unsigned id = 0;
    while (id < STAGE_COUNT && stage_addresses[id] != address)
        ++id;
    if (id == STAGE_COUNT)
        return;
    const unsigned pc = bigpemu_jag_read32(bigpemu_jag_m68k_get_areg(7));
    stage_stack[stage_depth].return_pc = pc;
    stage_stack[stage_depth].id = id;
    stage_stack[stage_depth].start = bigpemu_jag_read32(CLOCK);
    stage_stack[stage_depth].children = 0;
    ++stage_depth;
    bigpemu_jag_m68k_bp_add(pc, stage_return);
}

static void stage_report(unsigned frame) {
    for (unsigned i = 0; i < STAGE_COUNT; ++i) {
        printf("Stage: frame=%u name=%s inclusive=%u own=%u calls=%u\n", frame, stage_names[i], stage_ms[i],
               stage_own_ms[i], stage_calls[i]);
        stage_ms[i] = stage_own_ms[i] = stage_calls[i] = 0;
    }
}
#endif

#ifdef PROFILE_ATLAS
static void probe_atlas(const uint32_t address) {
    (void)address;
    if (bigpemu_jag_read32(PHASE) != 6)
        return;
    const unsigned draw = bigpemu_jag_read32(bigpemu_jag_m68k_get_areg(7) + 8);
    const unsigned tpage = bigpemu_jag_read16(draw + 44);
    if (bigpemu_jag_read8(draw + 51) != 1 || bigpemu_jag_read8(draw + 53) != 255 || ((tpage >> 7) & 3) ||
        bigpemu_jag_read32(draw + 8) != 65536 || bigpemu_jag_read32(draw + 20) != 65536 ||
        bigpemu_jag_read32(draw + 12) || bigpemu_jag_read32(draw + 16))
        return;
    const int x = (int16_t)bigpemu_jag_read16(draw + 36);
    const int width = (int16_t)bigpemu_jag_read16(draw + 40), height = (int16_t)bigpemu_jag_read16(draw + 42);
    if (width <= 0 || height <= 0)
        return;
    const unsigned u = (bigpemu_jag_read32(draw) >> 16) & 255, v = (bigpemu_jag_read32(draw + 4) >> 16) & 255;
    const unsigned column = u & 31;
    const unsigned left = x == 0 ? column % 16 : 0;
    const unsigned right = x + width == 320 ? (16 - ((column + width) % 16)) % 16 : 0;
    if ((column - left) % 4 || (width + left + right) % 4 || column + width + right > 32 || (v & 15) + height > 16)
        return;
    const unsigned tx = (tpage & 15) * 64 + u / 4, ty = (tpage & 16) * 16 + v;
    const unsigned color =
        (bigpemu_jag_read8(draw + 48) << 16) | (bigpemu_jag_read8(draw + 49) << 8) | bigpemu_jag_read8(draw + 50);
    printf("Atlas key: frame=%u page=%u clut=%u color=%x\n", bigpemu_jag_read32(FRAMES), (ty >> 4) * 128 + (tx >> 3),
           bigpemu_jag_read16(draw + 46), color);
}
#endif

static uint32_t probe_loaded(const int32_t event, void *data) {
    (void)event;
    (void)data;
    printf("CPU clock: cycles_per_millisecond=%u\n", bigpemu_jag_m68k_cycle_for_usec(1000.0));
    bigpemu_jag_m68k_bp_add(MEMCPY, probe_copy);
    bigpemu_jag_m68k_bp_add(MEMSET, probe_copy);
    const unsigned addresses[] = {INIT_PACKETS, INIT_DRAW,     INIT_SURFACES, INIT_SETTINGS, INIT_PADS,
                                  INIT_SOUND,   OPEN_GRAPHICS, INIT_BACKDROP, OPEN_IDL};
    for (unsigned i = 0; i < sizeof(addresses) / sizeof(addresses[0]); ++i)
        bigpemu_jag_m68k_bp_add(addresses[i], probe_startup);
#ifdef PROFILE_ATLAS
    bigpemu_jag_m68k_bp_add(ATLAS_SAMPLE, probe_atlas);
#endif
#ifdef PROFILE_STAGES
    for (unsigned i = 0; i < STAGE_COUNT; ++i)
        bigpemu_jag_m68k_bp_add(stage_addresses[i], stage_enter);
#endif
    return 0;
}

static uint32_t probe_frame(const int32_t event, void *data) {
    (void)event;
    (void)data;
    if (!profiling_gameplay && bigpemu_jag_read32(PHASE) == 6 && bigpemu_jag_read32(FRAMES)) {
        profiling_gameplay = 1;
        for (unsigned i = 0; i < 2048; ++i)
            cpu_profile[i] = 0;
        for (unsigned i = 0; i < 256; ++i)
            gpu_profile[i] = 0;
        gpu_busy_frames = cpu_busy_frames = 0;
    }
    if (bigpemu_jag_read32(PHASE) == 6 && (bigpemu_jag_read32(0xf02114) & 1)) {
        ++gpu_busy_frames;
        if (!was_gpu_busy) {
#ifdef CAPTURE_TEXTURES
            capture_textures(bigpemu_jag_read32(FRAMES) + 1);
#endif
#ifdef CAPTURE_RAW_PAGES
            capture_raw_pages();
#endif
        }
        if (!was_gpu_busy && bigpemu_jag_read32(FRAMES) < 3) {
            unsigned pixels = 0, fast = 0;
            const unsigned count = bigpemu_jag_read32(DRAW_COUNT);
            for (unsigned i = 0; i < count && i < 512; ++i) {
                const unsigned draw = DRAWS + i * 56;
                const unsigned area = bigpemu_jag_read16(draw + 40) * bigpemu_jag_read16(draw + 42);
                pixels += area;
                if (bigpemu_jag_read32(FRAMES) == 0 &&
                    (i < 12 || bigpemu_jag_read8(draw + 51) != 1 || bigpemu_jag_read32(draw + 8) != 65536 ||
                     bigpemu_jag_read32(draw + 20) != 65536)) {
                    const unsigned tpage = bigpemu_jag_read16(draw + 44), clut = bigpemu_jag_read16(draw + 46);
                    const unsigned u = (bigpemu_jag_read32(draw) >> 16) & 255;
                    const unsigned v = (bigpemu_jag_read32(draw + 4) >> 16) & 255;
                    const unsigned tx = (tpage & 15) * 64 + u / 4, ty = (tpage & 16) * 16 + v;
                    const unsigned page = PAGES + ((ty >> 4) * 128 + (tx >> 3)) * 8;
                    printf("Draw candidate: i=%u xy=%u,%u wh=%u,%u uv=%u,%u flags=%u depth=%u step=%x,%x "
                           "page=%x stride=%u storage=%u clut=%x\n",
                           i, bigpemu_jag_read16(draw + 36), bigpemu_jag_read16(draw + 38),
                           bigpemu_jag_read16(draw + 40), bigpemu_jag_read16(draw + 42), u, v,
                           bigpemu_jag_read8(draw + 51), (tpage >> 7) & 3, bigpemu_jag_read32(draw + 8),
                           bigpemu_jag_read32(draw + 20), bigpemu_jag_read32(page), bigpemu_jag_read16(page + 4),
                           bigpemu_jag_read16(page + 6), clut);
                }
                const unsigned dx = bigpemu_jag_read32(draw + 8), dy = bigpemu_jag_read32(draw + 20);
                if (bigpemu_jag_read8(draw + 51) == 1 && bigpemu_jag_read8(draw + 53) == 255 &&
                    ((bigpemu_jag_read16(draw + 44) >> 7) & 3) == 0 && (dx == 65536 || dx == 0xffff0000u) &&
                    !bigpemu_jag_read32(draw + 12) && !bigpemu_jag_read32(draw + 16) &&
                    (dy == 65536 || dy == 0xffff0000u))
                    fast += area;
            }
            printf("Draw workload: commands=%u pixels=%u fast=%u\n", count, pixels, fast);
        }
        was_gpu_busy = 1;
        const unsigned pc = bigpemu_jag_gpu_get_pc();
        if (pc >= 0xf03000 && pc < 0xf04000)
            ++gpu_profile[(pc - 0xf03000) / 16];
        const unsigned sp = bigpemu_jag_gpu_get_reg(15);
        if (sp < gpu_stack)
            gpu_stack = sp;
    } else if (bigpemu_jag_read32(PHASE) == 6) {
        ++cpu_busy_frames;
        was_gpu_busy = 0;
        const unsigned pc = bigpemu_jag_m68k_get_pc();
        if (pc >= 0x802000 && pc < 0x882000)
            ++cpu_profile[(pc - 0x802000) / 256];
    }
    if (++frames % 10)
        return 0;
    const unsigned phase = bigpemu_jag_read32(PHASE);
    if (!initialized) {
        if (phase < 1 || phase > 7) {
            printf("LibreGecko startup: PC=%x\n", bigpemu_jag_m68k_get_pc());
            return 0;
        }
        initialized = 1;
    }
    const unsigned game_frame = bigpemu_jag_read32(FRAMES);
    if (bigpemu_jag_read32(PHASE) == 6 && game_frame && game_frame != snapshot_frame) {
        snapshot_frame = game_frame;
        snapshot(game_frame);
        if (game_frame % 10 == 0) {
            unsigned hottest = 0;
            for (unsigned i = 1; i < 256; ++i)
                if (gpu_profile[i] > gpu_profile[hottest])
                    hottest = i;
            printf("GPU profile: PC=%x samples=%u stack=%x blocks=%u draws=%u busy=%u cpu=%u\n",
                   0xf03000 + hottest * 16, gpu_profile[hottest], gpu_stack, bigpemu_jag_read32(FREE_BLOCKS),
                   bigpemu_jag_read32(DRAW_COUNT), gpu_busy_frames, cpu_busy_frames);
            for (unsigned n = 0; n < 8; ++n) {
                unsigned cpu_hottest = 0;
                for (unsigned i = 1; i < 2048; ++i)
                    if (cpu_profile[i] > cpu_profile[cpu_hottest])
                        cpu_hottest = i;
                printf("CPU profile: PC=%x samples=%u\n", 0x802000 + cpu_hottest * 256, cpu_profile[cpu_hottest]);
                cpu_profile[cpu_hottest] = 0;
            }
        }
    }
    printf("LibreGecko game: phase=%u frames=%u heap=%x failure=%x PC=%x SP=%x GPU=%x\n", bigpemu_jag_read32(PHASE),
           bigpemu_jag_read32(FRAMES), bigpemu_jag_read32(HEAP), bigpemu_jag_read32(FAILURE), bigpemu_jag_m68k_get_pc(),
           bigpemu_jag_read32(EXCEPTION_SP), bigpemu_jag_read32(0xf02114));
    printf("Registers: A7=%x A2=%x D0=%x VEC2=%x VEC64=%x INT=%x\n", bigpemu_jag_m68k_get_areg(7),
           bigpemu_jag_m68k_get_areg(2), bigpemu_jag_m68k_get_dreg(0), bigpemu_jag_read32(8), bigpemu_jag_read32(0x100),
           bigpemu_jag_read16(0xf000e0));
    if (frames % 60 == 0) {
        unsigned ram = 0, rom = 0;
        for (unsigned i = 0; i < 4096; ++i)
            if (bigpemu_jag_read32(PAGES + i * 8)) {
                if (bigpemu_jag_read16(PAGES + i * 8 + 6) & 1)
                    rom += 256;
                else
                    ram += 256;
            }
        printf("Textures: RAM=%u ROM=%u\n", ram, rom);
    }
    if (bigpemu_jag_read32(PHASE) == 0)
        return 0;
    const unsigned end = bigpemu_jag_read32(LOG_POSITION);
    if (end - log_cursor > 16384)
        log_cursor = end - 16384;
    char text[257];
    while (log_cursor != end) {
        unsigned size = 0;
        while (size < 256 && log_cursor != end) {
            text[size++] = (char)bigpemu_jag_read8(LOG + (log_cursor++ % 16384));
        }
        text[size] = 0;
        printf("Guest: %s", text);
    }
    return 0;
}

void bigp_init() {
    frame_event = bigpemu_register_event_emu_thread_frame(bigpemu_get_module_handle(), probe_frame);
    loaded_event = bigpemu_register_event_sw_loaded(bigpemu_get_module_handle(), probe_loaded);
}
void bigp_shutdown() {
    bigpemu_unregister_event(bigpemu_get_module_handle(), frame_event);
    bigpemu_unregister_event(bigpemu_get_module_handle(), loaded_event);
}
