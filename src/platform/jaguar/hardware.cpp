#include "cartridge.h"
#include "render_kernel.h"
#include "object_processor.h"
#include "stack_guard.h"
#include "texture_memory.h"
#include "texture_kernel.h"
#include "native_atlas.h"
#include "raw_page_kernel.h"
#include "gex/platform/input.h"
#include "gex/platform/timer.h"

#include <cstdint>
#include <jaguar.h>

extern "C" volatile std::uint32_t jaguar_input;
volatile std::uint32_t jaguar_input;
extern "C" {
extern char __dsp_image_start[], __dsp_image_end[], __dsp_image_dest[], __dsp_entry[];
extern volatile std::uint32_t dsp_command, dsp_ready, dsp_count, dsp_swap, dsp_link_high, dsp_link_low;
extern volatile std::uint32_t dsp_prepare, dsp_prepared_count;
extern std::uint32_t *volatile dsp_target, *volatile dsp_root;
extern const std::uint32_t *volatile dsp_saved;
extern std::uint32_t (*volatile dsp_prepare_objects)[4], (*volatile dsp_prepare_saved)[2];
extern const std::uint32_t *volatile dsp_prepare_coverage;
extern std::uint16_t *volatile dsp_prepare_prefix;
extern volatile std::uint32_t dsp_prepare_top;
extern JaguarTextureTransfer dsp_texture_transfer;
extern JaguarRawPageLookup dsp_raw_page_lookup;
extern volatile std::uint32_t jaguar_failure;
std::uint32_t jaguar_display_top;
volatile std::uint32_t jaguar_visible_objects, jaguar_visible_first, jaguar_visible_palette, jaguar_visible_count;
volatile std::uint32_t jaguar_visible_pixels;
}

namespace {
volatile std::uint16_t &reg16(std::uintptr_t address) {
    return *reinterpret_cast<volatile std::uint16_t *>(address);
}
volatile std::uint32_t &reg32(std::uintptr_t address) {
    return *reinterpret_cast<volatile std::uint32_t *>(address);
}
alignas(16) volatile std::uint32_t objects[12];
volatile std::uint32_t milliseconds, frame_serial;
gex::jaguar::ObjectFrame *volatile next_objects;
gex::jaguar::ObjectFrame *visible_objects;
const std::uint16_t *pending_pixels;
bool flip_in_flight;

void prepare_objects(gex::jaguar::ObjectFrame &frame, unsigned command) {
    dsp_prepare_objects = frame.objects;
    dsp_prepare_saved = frame.first;
    dsp_prepared_count = frame.count;
    asm volatile("" ::: "memory");
    dsp_prepare = command;
    while (dsp_prepare)
        asm volatile("stop #0x2000" ::: "memory");
    frame.count = dsp_prepared_count;
}

void complete_flip() {
    if (!flip_in_flight || dsp_command)
        return;
    jaguar_visible_pixels = reinterpret_cast<std::uintptr_t>(pending_pixels);
    jaguar_visible_objects = reinterpret_cast<std::uintptr_t>(visible_objects->objects);
    jaguar_visible_first = reinterpret_cast<std::uintptr_t>(visible_objects->first);
    jaguar_visible_palette = reinterpret_cast<std::uintptr_t>(visible_objects->palettes);
    jaguar_visible_count = visible_objects->count;
    flip_in_flight = false;
    next_objects = nullptr;
}

void restore_object() {
    if (dsp_command) {
        jaguar_failure = 0x106;
        return;
    }
    const bool changed = next_objects != nullptr;
    if (changed) {
        visible_objects = next_objects;
    }
    if (!visible_objects)
        return;
    dsp_target = visible_objects->objects[0];
    dsp_saved = visible_objects->first[0];
    dsp_count = visible_objects->count;
    dsp_swap = changed;
    if (changed) {
        for (unsigned i = 0; i < 256; ++i)
            reg16(0xf00400 + i * 2) = visible_objects->palettes[i];
        const auto address = reinterpret_cast<std::uintptr_t>(visible_objects->objects);
        const std::uint64_t branch = (std::uint64_t(address >> 3) << 24) | (1u << 14) | (2047u << 3) | 3;
        dsp_link_high = static_cast<std::uint32_t>(branch >> 32);
        dsp_link_low = static_cast<std::uint32_t>(branch);
        flip_in_flight = true;
    }
    asm volatile("" ::: "memory");
    dsp_command = 1;
}

void __attribute__((interrupt)) interrupt_handler() {
    const auto pending = reg16(0xf000e0);
    if (pending & 8)
        ++milliseconds;
    complete_flip();
    if (pending & 1) {
        restore_object();
        ++frame_serial;
    }
    reg16(0xf000e0) = static_cast<std::uint16_t>((pending << 8) | 9);
    reg16(0xf000e2) = 0;
}

class Controller final : public gex::InputBackend {
  public:
    gex::InputFrame poll(bool) override {
        gex::InputFrame input;
        reg16(0xf14000) = 0x807e;
        const auto directions = static_cast<std::uint16_t>(~reg16(0xf14000));
        const auto buttons = static_cast<std::uint16_t>(~reg16(0xf14002));
        if (directions & 0x100)
            input.primary |= gex::action(gex::Action::Up);
        if (directions & 0x200)
            input.primary |= gex::action(gex::Action::Down);
        if (directions & 0x400)
            input.primary |= gex::action(gex::Action::Left);
        if (directions & 0x800)
            input.primary |= gex::action(gex::Action::Right);
        if (buttons & 2)
            input.primary |= gex::action(gex::Action::Jump);
        reg16(0xf14000) = 0x807d;
        if (!(reg16(0xf14002) & 2))
            input.primary |= gex::action(gex::Action::Whip);
        reg16(0xf14000) = 0x807b;
        if (!(reg16(0xf14002) & 2))
            input.primary |= gex::action(gex::Action::Lash);
        reg16(0xf14000) = 0x8077;
        if (!(reg16(0xf14002) & 2))
            input.primary |= gex::action(gex::Action::Run);
        jaguar_input = input.primary;
        return input;
    }
};
Controller controller;
} // namespace

void gex::jaguar::clear_framebuffer(std::uint16_t *pixels) {
    constexpr std::uintptr_t base = 0xf02200, flags = 0xf02204, clip = 0xf02208, pixel = 0xf0220c;
    constexpr std::uintptr_t step = 0xf02210, fraction_step = 0xf02214, fraction_pixel = 0xf02218;
    constexpr std::uintptr_t command = 0xf02238, count = 0xf0223c;
    constexpr std::uint32_t pixel16 = 4u << 3, width320 = 33u << 9, update_a1 = 1u << 9;
    while (!(reg32(command) & 1))
        asm volatile("stop #0x2000" ::: "memory");
    reg32(base) = reinterpret_cast<std::uintptr_t>(pixels);
    reg32(flags) = pixel16 | width320;
    reg32(clip) = 0;
    reg32(pixel) = reg32(fraction_pixel) = reg32(fraction_step) = 0;
    reg32(step) = (1u << 16) | std::uint16_t(-320);
    reg32(count) = (224u << 16) | 320;
    reg32(command) = update_a1;
    while (!(reg32(command) & 1))
        asm volatile("stop #0x2000" ::: "memory");
}

extern "C" volatile std::uint32_t jaguar_failure, jaguar_exception_sp;
volatile std::uint32_t jaguar_exception_sp;
extern "C" void jaguar_exception();
asm(".text\n"
    ".globl jaguar_exception\n"
    "jaguar_exception:\n"
    "move.l %sp,jaguar_exception_sp\n"
    "move.l #2,jaguar_failure\n"
    "1: stop #0x2700\n"
    "bra 1b\n");

void gex::jaguar::initialize_hardware() {
    asm volatile("move.w #0x2700,%%sr" ::: "memory");
    for (unsigned vector = 2; vector < 48; ++vector)
        reg32(vector * 4) = reinterpret_cast<std::uintptr_t>(&jaguar_exception);
    asm volatile("move.l %0,0x100" ::"r"(&interrupt_handler) : "memory");
    const bool ntsc = (reg16(0xf14002) & 16) != 0;
    jaguar_display_top = (ntsc ? 266 : 322) - 224;
    const auto stop = reinterpret_cast<std::uintptr_t>(&objects[8]);
    auto branch = [&](unsigned index, unsigned y, unsigned condition) {
        const std::uint64_t phrase = (std::uint64_t(stop >> 3) << 24) | (condition << 14) | (y << 3) | 3;
        objects[index] = static_cast<std::uint32_t>(phrase >> 32);
        objects[index + 1] = static_cast<std::uint32_t>(phrase);
    };
    branch(0, jaguar_display_top, 1);
    branch(2, jaguar_display_top + 447, 2);
    const std::uint64_t second = (std::uint64_t(80) << 28) | (80u << 18) | (1u << 15) | (4u << 12);
    objects[6] = static_cast<std::uint32_t>(second >> 32);
    objects[7] = static_cast<std::uint32_t>(second);
    objects[8] = 0;
    objects[9] = 4;
    objects[4] = static_cast<std::uint32_t>((std::uint64_t(stop >> 3) << 24) >> 32);
    objects[5] = static_cast<std::uint32_t>(std::uint64_t(stop >> 3) << 24);
    const auto pointer = reinterpret_cast<std::uintptr_t>(objects);
    gpu_object_list = static_cast<std::uint32_t>((pointer << 16) | (pointer >> 16));
    gex::jaguar::initialize_stack_guard(__jaguar_dsp_stack_guard);
    jag_core_start(JAG_DSP_BASE, __dsp_image_start, __dsp_image_end, __dsp_image_dest, __dsp_entry);
    while (!dsp_ready)
        ;
    dsp_root = const_cast<std::uint32_t *>(objects);
    reg16(0xf00028) = 0x06c7;
    reg16(0xf0002a) = 0;
    reg16(0xf0002c) = 0;
    reg16(0xf00058) = 0;
    const unsigned horizontal_begin = (ntsc ? 823 : 843) - 640 - 4;
    reg16(0xf00038) = static_cast<std::uint16_t>(horizontal_begin);
    reg16(0xf0003a) = static_cast<std::uint16_t>(horizontal_begin);
    reg16(0xf0003c) = 0x400 | 639;
    reg16(0xf00046) = static_cast<std::uint16_t>(jaguar_display_top);
    reg16(0xf00048) = 0xffff;
    reg16(0xf0004e) = static_cast<std::uint16_t>(jaguar_display_top + 449);
    reg16(0xf00050) = 26590;
    reg16(0xf00052) = 0;
    reg16(0xf000e0) = 0x1f09;
    gex::bind_input_backend(&controller);
    asm volatile("move.w #0x2000,%%sr" ::: "memory");
}

void gex::jaguar::present_objects(ObjectFrame &frame, const std::uint16_t *pixels) {
    pending_pixels = pixels;
    next_objects = &frame;
    while (next_objects)
        asm volatile("stop #0x2000" ::: "memory");
}

void gex::jaguar::prune_objects_on_dsp(ObjectFrame &frame, const std::uint32_t *coverage, std::uint16_t *prefix) {
    dsp_prepare_coverage = coverage;
    dsp_prepare_prefix = prefix;
    dsp_prepare_top = jaguar_display_top;
    prepare_objects(frame, 1);
}

void gex::jaguar::finish_objects_on_dsp(ObjectFrame &frame) {
    prepare_objects(frame, 2);
}

void gex::jaguar::upload_texture_on_dsp(std::uint16_t *destination, const void *source, unsigned width, unsigned height,
                                        unsigned destination_stride, unsigned source_stride,
                                        VramPixelEncoding encoding) {
    dsp_texture_transfer = {
        destination,   static_cast<const std::uint8_t *>(source),   width, height, destination_stride,
        source_stride, encoding == VramPixelEncoding::little_endian};
    asm volatile("" ::: "memory");
    dsp_prepare = 3;
    while (dsp_prepare)
        asm volatile("stop #0x2000" ::: "memory");
}

const std::uint8_t *gex::jaguar::resolve_texture_on_dsp(const JaguarTexturePage &page, const std::uint8_t *image,
                                                        unsigned count, unsigned index) {
    dsp_raw_page_lookup = {page, image, count, index, nullptr};
    asm volatile("" ::: "memory");
    dsp_prepare = 4;
    while (dsp_prepare)
        asm volatile("stop #0x2000" ::: "memory");
    asm volatile("" ::: "memory");
    return dsp_raw_page_lookup.result;
}

std::uint32_t gex_milliseconds() {
    return milliseconds;
}
std::uint32_t gex_worker_milliseconds() {
    return milliseconds;
}
void gex_sleep(std::uint32_t duration) {
    const auto start = milliseconds;
    while (milliseconds - start < duration)
        asm volatile("stop #0x2000" ::: "memory");
}
void gex_debug_break() {
    jaguar_failure = 3;
    jaguar_exception();
}
