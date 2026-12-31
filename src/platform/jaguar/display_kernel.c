#include "display_kernel.h"
#include "object_kernel.h"
#include "texture_kernel.h"
#include "raw_page_kernel.h"

#define LOCAL __attribute__((section(".lbss"), aligned(4)))
#define SHARED __attribute__((section(".data.shared"), aligned(4)))

volatile uint32_t command LOCAL;
volatile uint32_t ready LOCAL;
volatile uint32_t jobs LOCAL;
uint32_t *volatile target SHARED;
const uint32_t *volatile saved SHARED;
uint32_t *volatile root SHARED;
volatile uint32_t count SHARED;
volatile uint32_t swap SHARED;
volatile uint32_t link_high SHARED;
volatile uint32_t link_low SHARED;
volatile uint32_t prepare LOCAL;
volatile uint32_t prepared_count SHARED;
uint32_t (*volatile prepare_objects)[4] SHARED;
uint32_t (*volatile prepare_saved)[2] SHARED;
const uint32_t *volatile prepare_coverage SHARED;
uint16_t *volatile prepare_prefix SHARED;
volatile uint32_t prepare_top SHARED;
JaguarTextureTransfer texture_transfer SHARED;
JaguarRawPageLookup raw_page_lookup SHARED;

static void restore(void) {
    if (command) {
        jag_restore_objects(target, saved, count);
        if (swap) {
            root[4] = link_high;
            root[5] = link_low;
        }
        ++jobs;
        __asm__ volatile("" ::: "memory");
        command = 0;
    }
}

int main(void) {
    ready = 1;
    for (;;) {
        restore();
        const uint32_t work = prepare;
        if (!work)
            continue;
        if (work == 1)
            prepared_count = jag_prune_objects(prepare_objects, prepare_saved, prepared_count, prepare_coverage,
                                               prepare_prefix, prepare_top, restore);
        else if (work == 3)
            jag_upload_texture(&texture_transfer, restore);
        else if (work == 4)
            raw_page_lookup.result = jag_resolve_page(&raw_page_lookup.page, raw_page_lookup.image,
                                                      raw_page_lookup.count, raw_page_lookup.index, restore);
        else
            prepared_count = jag_finish_objects(prepare_objects, prepare_saved, prepared_count, restore);
        __asm__ volatile("" ::: "memory");
        prepare = 0;
    }
}
