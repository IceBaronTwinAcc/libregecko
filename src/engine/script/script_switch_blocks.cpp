#include "gex/engine/level_api.h"
#include "gex/engine/script_api.h"
#include "gex/engine/unaligned.h"
#include "gex/game/level_blocks.h"
#include "gex/game/tile_attribute.h"
#include "gex/engine/script_native.h"
#include "gex/game/globals.h"

extern "C" {
extern const char kScriptSwitchBlockNumberAssertionFormat[];

void assert_fail(const char *format, ...);
extern "C" unsigned char *SCRIPT_SwitchBlocks(unsigned char *script, void *script_object) {
    (void)script_object;
    unsigned int number = gScriptWorkRegister;
    int valid;
    const gex::LevelState *level = gBlockAnims;
    switch (number) {
    case 1:
        valid = 1;
        gSwitchBlockGroupOneState = !gSwitchBlockGroupOneState;
        gSwitchBlockGroupOnePressCount++;
        break;
    case 2:
        valid = 1;
        gSwitchBlockGroupTwoState = !gSwitchBlockGroupTwoState;
        gSwitchBlockGroupTwoPressCount++;
        break;
    case 3:
        valid = 1;
        gSwitchBlockGroupThreeState = !gSwitchBlockGroupThreeState;
        gSwitchBlockGroupThreePressCount++;
        break;
    default:
        valid = 0;
        assert_fail(kScriptSwitchBlockNumberAssertionFormat, number);
        break;
    }
    if (valid && level && level->map) {
        const int xTile = static_cast<int>(gex::archive_word(level->map + 0x0c));
        const int yTile = static_cast<int>(gex::archive_word(level->map + 0x10));
        const int count = xTile * yTile;
        for (int b = 0; b < count; ++b) {
            unsigned char *block = gex::resolve_level_slot(*level, level->map + 0x2c + b * 4);
            if (!block)
                continue;
            unsigned char *cells = block + 8;
            for (int i = 0; i < 64; ++i) {
                const uint16_t index = gex::load_native_u16(cells + i * 2);
                unsigned char *wall = gex::block_for_tile(*level, index);
                const uint16_t attribute = gex::load_native_u16(wall + 6);
                if ((gex::tile_attribute_table()[attribute].flags & 0x300000) >> 20 == number) {
                    const uint16_t switched = gex::load_native_u16(wall + 10);
                    gex::store_native_u16(cells + i * 2, switched);
                }
            }
        }
    }
    return script;
}
}