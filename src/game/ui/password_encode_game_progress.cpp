#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/password.h"
#include "gex/engine/debug.h"
extern "C" {

extern const char gMenuPasswordEncodingCharacters[20];
void password_pack_bits(unsigned char *bits, int value, int at, int width);
void password_encode_char_pairs(char *encodedPayload, unsigned char *bits, int count);
void password_write_checksum(unsigned char *password);
}

void gex::encode_password(char *out, int level_index, const unsigned char *collection, const unsigned char *discovery,
                          int bonus_mask) {
    unsigned char bits[3]{};
    int start_level = 6; // Use the hub when a save's level has no password index.
    for (int i = 0; i < 7; ++i) {
        if (kPasswordLevelNumberList[i] == level_index) {
            start_level = i;
            break;
        }
    }
    password_pack_bits(bits, start_level, 0, 3);
    int last = 0;
    for (int i = 0; i < 19; ++i)
        if ((collection[static_cast<unsigned char>(gRemoteObjectId[i])] & 1) ||
            discovery[static_cast<unsigned char>(gRemoteObjectId[i])])
            last = i;
    password_pack_bits(bits, last, 3, 5);
    int bonus_levels = 0;
    while (bonus_levels < 8 && (collection[static_cast<unsigned char>(gRemoteLevelObjectId[bonus_levels])] & 2))
        ++bonus_levels;
    password_pack_bits(bits, bonus_levels, 8, 4);
    for (int i = 0; i < 4; ++i) {
        const bool collected = (collection[static_cast<unsigned char>(gHubTelevisionIndex[i])] & 2) ||
                               discovery[static_cast<unsigned char>(gMenuPasswordDecodedBytes[i])];
        password_pack_bits(bits, collected, 12 + i, 1);
    }
    password_pack_bits(bits, bonus_mask & 31, 16, 5);
    const int special = (collection[8] & 2) ? 1 : ((discovery[8] || (collection[8] & 1)) ? 2 : 0);
    password_pack_bits(bits, special, 21, 2);
    password_encode_char_pairs(out + 2, bits, 23);
    password_write_checksum(reinterpret_cast<unsigned char *>(out));
}

extern "C" void password_encode_game_progress(char *password) {
    gex::encode_password(password, gCurrentLevelIndex, gLevelRemoteCollectionFlags, gLevelRemoteDiscoveryFlags,
                         gPlayerBonusRemoteCollectionMask);
    TracePrintf_Debug(gMenuPasswordEncodingCharacters, password);
}