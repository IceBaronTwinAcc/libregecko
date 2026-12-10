#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/password.h"
#include "gex/engine/debug.h"
typedef unsigned char byte;
typedef unsigned int uint;
extern "C" {
int password_decode_char_pairs(unsigned char *, unsigned char *);
int PasswordDecodeGetBits(byte *, int, int);

extern const char gMenuPasswordRestoreCompletionText[24];
extern const char gMenuPasswordRestoreLevelText[24];
extern const char gMenuPasswordRestoreErrorText[24];
}
extern "C" int password_restore_level_progress(char *password) {
    unsigned char c;
    int k;
    int i;
    uint j;
    uint bit;
    byte t;
    if (PasswordIsValid(password)) {
        password_decode_char_pairs(gLevelMapPasswordText, reinterpret_cast<unsigned char *>(password + 2));
        const int level = PasswordDecodeGetBits(gLevelMapPasswordText, 0, 3);
        const int remotes = PasswordDecodeGetBits(gLevelMapPasswordText, 3, 5);
        const int bonus = PasswordDecodeGetBits(gLevelMapPasswordText, 8, 4);
        TracePrintf_Debug(gMenuPasswordRestoreCompletionText, 7);
        // The password stores an index into the allowed start levels, not a raw level ID.
        gCurrentLevelIndex = kPasswordLevelNumberList[level];
        TracePrintf_Debug(gMenuPasswordRestoreLevelText, gCurrentLevelIndex);
        c = remotes;
        TracePrintf_Debug(gMenuPasswordRestoreErrorText, c);
        for (k = 0; k < c; k++)
            gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteObjectId[k])] |= 3;
        if (c < 0x13)
            gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteObjectId[c])] |= 1;
        bit = 8;
        c = bonus;
        bit += 4;
        for (i = 0; i < c; i++)
            gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteLevelObjectId[i])] |= 3;
        if (c < 8)
            gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteLevelObjectId[c])] |= 1;
        for (j = 0; j < 4; j++, bit++) {
            if (PasswordDecodeGetBits(gLevelMapPasswordText, bit, 1)) {
                t = gMenuPasswordDecodedBytes[j];
                gLevelRemoteCollectionFlags[t] |= 1;
                if (t != 0x34)
                    gLevelRemoteDiscoveryFlags[t] = 2;
            } else {
                gLevelRemoteCollectionFlags[static_cast<unsigned char>(gHubTelevisionIndex[j])] &= 0xfd;
            }
        }
        gPlayerBonusRemoteCollectionMask = PasswordDecodeGetBits(gLevelMapPasswordText, bit, 5);
        bit += 5;
        switch ((byte)PasswordDecodeGetBits(gLevelMapPasswordText, bit, 2)) {
        case 1:
            gLevelRemoteCollectionFlags[8] = 3;
            break;
        case 2:
            gLevelRemoteCollectionFlags[8] = 1;
            break;
        default:
            gLevelRemoteCollectionFlags[8] = 0;
            break;
        }
        if (!(gLevelRemoteCollectionFlags[8] & 3))
            gLevelRemoteCollectionFlags[9] &= 0xfd;
        gLevelRemoteCollectionFlags[0x31] = 1;
        if (gCurrentLevelIndex == 0x37) {
            gCurrentLevelId = 0x36;
            return 1;
        }
        gCurrentLevelId = 0x37;
        return 1;
    }
    return 0;
}