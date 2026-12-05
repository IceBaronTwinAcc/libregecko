#include "gex/game/globals.h"
extern "C" {
void CollectAnItem(unsigned int value) {
    int index = 0;
    unsigned int *slot = object256_draw_palette_table;
    while (slot < object256_draw_palette_table + 6) {
        if (*slot == 4) {
            object256_draw_palette_table[index] = value;
            return;
        }
        slot += 1;
        index += 1;
    }
}
}
