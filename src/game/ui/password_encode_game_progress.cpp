#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/engine/debug.h"
typedef struct passwordStruct {
    unsigned char checksumLowNibbleCharacter;
    unsigned char checksumHighNibbleCharacter;
    char encodedPayload[1];
} passwordStruct;
extern "C" {

extern const char gMenuPasswordEncodingCharacters[20];
void password_pack_bits(unsigned char *bits, unsigned int value, unsigned int at, int width);
void password_encode_char_pairs(char *encodedPayload, unsigned char *bits, unsigned int count);
void password_write_checksum(passwordStruct *password);

void password_encode_game_progress(passwordStruct *password) {
    unsigned int i;
    unsigned int bit = 0;
    unsigned int last = 0;
    unsigned int value;
    memset(gLevelMapPasswordText, 0, 10);
    for (i = 0; i < 7; i++) {
        if (kPasswordLevelNumberList[i] == gCurrentLevelIndex) {
            password_pack_bits(gLevelMapPasswordText, i, 0, 3);
            bit = 3;
            break;
        }
    }
    for (i = 0; i < 19; i++)
        if ((gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteObjectId[i])] & 1) ||
            gLevelRemoteDiscoveryFlags[static_cast<unsigned char>(gRemoteObjectId[i])])
            last = i;
    password_pack_bits(gLevelMapPasswordText, last, bit, 5);
    bit += 5;
    for (i = 0; i < 8; i++)
        if (!(gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteLevelObjectId[i])] & 2))
            break;
    password_pack_bits(gLevelMapPasswordText, i, bit, 4);
    bit += 4;
    for (i = 0; i < 4; i++) {
        value = (gLevelRemoteCollectionFlags[static_cast<unsigned char>(gHubTelevisionIndex[i])] & 2) ||
                        gLevelRemoteDiscoveryFlags[static_cast<unsigned char>(gMenuPasswordDecodedBytes[i])]
                    ? 1
                    : 0;
        password_pack_bits(gLevelMapPasswordText, value, bit, 1);
        bit++;
    }
    password_pack_bits(gLevelMapPasswordText, gPlayerBonusRemoteCollectionMask, bit, 5);
    bit += 5;
    value = (gLevelRemoteCollectionFlags[8] & 2)                                      ? 1
            : (gLevelRemoteDiscoveryFlags[8] || (gLevelRemoteCollectionFlags[8] & 1)) ? 2
                                                                                      : 0;
    password_pack_bits(gLevelMapPasswordText, value, bit, 2);
    bit += 2;
    password_encode_char_pairs(password->encodedPayload, gLevelMapPasswordText, bit);
    password_write_checksum(password);
    TracePrintf_Debug(gMenuPasswordEncodingCharacters, password);
}
}