#pragma once

#include <stdint.h>

typedef void (*JaguarObjectService)(void);

static inline unsigned jag_prune_objects(uint32_t (*objects)[4], uint32_t (*saved)[2], unsigned count,
                                         const uint32_t *coverage, uint16_t *prefix, unsigned display_top,
                                         JaguarObjectService service) {
    unsigned retained = 0;
    prefix[0] = 0;
    for (unsigned i = 0; i < count; ++i) {
        if (service)
            service();
        const uint32_t first = saved[i][1], second = objects[i][3];
        const unsigned y = (((first >> 3) & 2047) - display_top) / 2;
        const unsigned height = (first >> 14) & 1023, depth = (second >> 12) & 7;
        const unsigned width = (((objects[i][2] & 63) << 4) | (second >> 28)) * (depth == 2 ? 16 : 4);
        const int x = (int)(second & 4095) - ((second & 2048) ? 4096 : 0);
        const unsigned left = (unsigned)(x < 0 ? 0 : x) >> 4;
        const int end = x + (int)width;
        const unsigned right = (unsigned)((end < 320 ? end : 320) - 1) >> 4;
        const uint32_t mask = ((1u << (right - left + 1)) - 1) << left;
        unsigned row = y;
        while (row < y + height && (coverage[row] & mask) == mask)
            ++row;
        if (row < y + height) {
            saved[retained][0] = saved[i][0];
            saved[retained][1] = saved[i][1];
            objects[retained][2] = objects[i][2];
            objects[retained][3] = objects[i][3];
            ++retained;
        }
        prefix[i + 1] = (uint16_t)retained;
    }
    return retained;
}

static inline unsigned jag_finish_objects(uint32_t (*objects)[4], uint32_t (*saved)[2], unsigned count,
                                          JaguarObjectService service) {
    const unsigned groups = (count + 7) / 8;
    if (count >= 32 && count + groups <= 1024 && !(saved[0][1] & 7)) {
        const unsigned original_count = count;
        for (unsigned group = groups; group--;) {
            if (service)
                service();
            const unsigned start = group * 8, remaining = original_count - start;
            const unsigned length = remaining < 8 ? remaining : 8, guard = start + group;
            unsigned top = 2047, bottom = 0;
            for (unsigned j = length; j--;) {
                const unsigned source = start + j, destination = guard + 1 + j;
                const uint32_t first = saved[source][1];
                const unsigned y = (first >> 3) & 2047, height = (first >> 14) & 1023;
                if (y < top)
                    top = y;
                if (y + height * 2 - 1 > bottom)
                    bottom = y + height * 2 - 1;
                saved[destination][0] = saved[source][0];
                saved[destination][1] = saved[source][1];
                objects[destination][2] = objects[source][2];
                objects[destination][3] = objects[source][3];
            }
            const uintptr_t next = (uintptr_t)objects[guard + length + 1];
            const uint32_t high = (uint32_t)((next >> 11) & 2047), link = (uint32_t)((next & 2040) << 21);
            objects[guard][0] = saved[guard][0] = high;
            objects[guard][1] = saved[guard][1] = link | (1u << 14) | (top << 3) | 3;
            objects[guard][2] = high;
            objects[guard][3] = link | (2u << 14) | ((bottom < 2047 ? bottom : 2047) << 3) | 3;
        }
        count += groups;
    }
    for (unsigned i = 0; i < count; ++i) {
        if (service)
            service();
        if (saved[i][1] & 7)
            continue;
        const uintptr_t next = (uintptr_t)objects[i + 1];
        objects[i][0] = saved[i][0] = (saved[i][0] & 0xfffff800u) | ((next >> 11) & 2047);
        objects[i][1] = saved[i][1] = (saved[i][1] & 0xffffffu) | ((next & 2040) << 21);
    }
    objects[count][0] = 0;
    objects[count][1] = 4;
    return count;
}
