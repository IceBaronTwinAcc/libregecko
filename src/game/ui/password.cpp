#include "gex/game/object_api.h"
#include "gex/game/core_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/game/input_record.h"
#include "gex/engine/globals.h"

// --- password_decode_char_pairs ---
extern "C" {
extern const char gMenuPasswordEntryCharacters[16];
extern const char gPasswordXorMask[4];
}
extern "C" int password_decode_char_pairs(unsigned char *output, unsigned char *input) {
    unsigned int count = 0;
    if (*input != 0) {
        do {
            unsigned char firstChar;
            unsigned char secondChar;
            unsigned int decodedByte = 0;
            firstChar = *input;
            while (gMenuPasswordEntryCharacters[decodedByte] != firstChar)
                decodedByte++;
            secondChar = *++input;
            while (gMenuPasswordEntryCharacters[decodedByte >> 4] != secondChar)
                decodedByte += 0x10;
            input++;
            // Undo the encoder's repeating four-byte mask after recovering both nibbles.
            unsigned int maskIndex = count & 3;
            output++;
            count++;
            output[-1] = gPasswordXorMask[maskIndex] ^ (unsigned char)decodedByte;
        } while (*input != 0);
    }
    return count * 8;
}

// --- password_decode_get_bits ---
extern "C" {
extern const char gMenuPasswordStatusText[20];

int PasswordDecodeGetBits(unsigned char *bitStream, int bitOffset, int bitCount) {
    int bitsAvailableInByte;
    int bitsToRead;
    int rightShift;
    int decodedValue;
    int decodedBitCount;

    decodedValue = 0;
    decodedBitCount = 0;
    bitStream = bitStream + bitOffset / 8;
    while (bitCount != 0) {
        bitsAvailableInByte = 8 - (bitOffset & 7);
        rightShift = bitsAvailableInByte - bitCount;
        if (rightShift < 0) {
            rightShift = 0;
            bitsToRead = bitsAvailableInByte;
        } else {
            bitsToRead = bitCount;
        }
        bitOffset = bitOffset + bitsToRead;
        bitCount = bitCount - bitsToRead;
        decodedValue =
            decodedValue + (((unsigned int)(*bitStream >> rightShift) & ((1 << bitsToRead) - 1)) << decodedBitCount);
        decodedBitCount = decodedBitCount + bitsToRead;
        bitStream = bitStream + 1;
    }
    TracePrintf_Debug(gMenuPasswordStatusText, decodedValue);
    return decodedValue;
}
}

// --- password_encode_char_pairs ---
extern "C" {
extern const char gPasswordXorMask[4];
extern const char gMenuPasswordEntryCharacters[16];
}
extern "C" void password_encode_char_pairs(char *text, unsigned char *data, int bitCount) {
    int i = 0;
    if (bitCount > i) {
        bitCount += 7;
        bitCount = (unsigned int)bitCount >> 3;
        do {
            int encodedByte;
            encodedByte = gPasswordXorMask[i & 3] ^ *data++;
            ++text;
            ++text;
            ++i;
            // Use the same low-nibble-first alphabet as the password decoder.
            encodedByte = encodedByte & 0xff;
            text[-2] = gMenuPasswordEntryCharacters[encodedByte & 0xf];
            text[-1] = gMenuPasswordEntryCharacters[(encodedByte & 0xf0) >> 4];
        } while (--bitCount != 0);
        *text = 0;
        return;
    }
    *text = 0;
}

// --- password_enter_level ---
extern "C" {

void input_restore_saved_bindings(void);
int password_restore_level_progress(char *password);
void PasswordEnterLevel(void) {
    VFX_Play(1);
    gLevelTransitionRequested = 1;
    input_restore_saved_bindings();
    gGameLevelFlowState = 2;
    memset(gRemotesGained, 0, sizeof(gRemotesGained));
    memset(gLevelRemoteDiscoveryFlags, 0, sizeof(gLevelRemoteDiscoveryFlags));
    memset(gLevelRemoteCollectionFlags, 0, sizeof(gLevelRemoteCollectionFlags));
    CollectibleReset();
    if (!password_restore_level_progress(gPasswordEnter)) {
        gLevelRemoteCollectionFlags[49] = 1;
        gLevelRemoteCollectionFlags[3] = 1;
        gLevelRemoteCollectionFlags[62] = 1;
        gShowMapTutorials = 1;
        gCurrentLevelIndex = 0x37;
        gCurrentLevelId = 0x31;
        gPlayerBonusRemoteCollectionMask = 0;
    } else {
        gShowMapTutorials = 0;
        reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonRight = 0;
    }
    gLevelRemoteCollectionFlags[55] = 1;
}
}

// --- password_is_valid ---
extern "C" const char kPasswordCharacterSet[];
extern "C" {
int PasswordIsValid(char *password) {
    int characterIndex;
    unsigned int alphabetIndex;
    unsigned int checksumIndex;
    unsigned int sum;
    for (characterIndex = 0; characterIndex < 8; characterIndex++) {
        for (alphabetIndex = 0; alphabetIndex < 16; alphabetIndex++)
            if (kPasswordCharacterSet[alphabetIndex] == password[characterIndex])
                break;
        if (alphabetIndex == 16)
            return 0;
    }
    if (strlen(password) < 8)
        return 0;
    sum = 0;
    for (checksumIndex = 2; checksumIndex < strlen(password); checksumIndex++)
        sum += (unsigned char)password[checksumIndex];
    if (kPasswordCharacterSet[sum & 0xf] == password[0] && kPasswordCharacterSet[(sum & 0xf0) >> 4] == password[1])
        return 1;
    return 0;
}
}

// --- password_write_checksum ---
extern "C" const char kPasswordCharacterSet[];
extern "C" {
void password_write_checksum(unsigned char *password) {
    unsigned int sum = 0;
    unsigned char *character;
    // The leading two characters are reserved for the checksum, not part of its input.
    for (character = password + 2; *character; character++)
        sum += *character;
    password[0] = kPasswordCharacterSet[sum & 0xf];
    password[1] = kPasswordCharacterSet[(sum & 0xf0) >> 4];
}
}
