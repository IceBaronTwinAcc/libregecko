#include "gex/game/level_api.h"
extern "C" char *gInputCheatCodeStrings[];
extern "C" char gCheatInputCharacter;
extern "C" unsigned char gCheatInputHistorySource;
extern "C" unsigned char gCheatInputHistoryDestination;
extern "C" int cheat_translate_input_code(int);

extern "C" void cheat_match_recent_input(char inputCode) {
    char *nextCheatCharacter;
    unsigned char currentByte;
    unsigned char *historySource;
    char *historyCursor;
    unsigned char *historyDestination;
    char *cheatStringCursor;
    int translatedInputCode;
    unsigned int cheatIndex;

    // Store the newest input first so each cheat can be checked against the start of the rolling history.
    historyDestination = &gCheatInputHistoryDestination;
    historySource = &gCheatInputHistorySource;
    translatedInputCode = 0x3f;
    do {
        currentByte = *historySource;
        historySource = historySource - 1;
        *historyDestination = currentByte;
        historyDestination = historyDestination - 1;
        translatedInputCode = translatedInputCode - 1;
    } while (translatedInputCode != 0);
    translatedInputCode = cheat_translate_input_code((int)inputCode);
    cheatIndex = 0;
    gCurrentCheatCode = 0xb;
    gCheatInputCharacter = (char)translatedInputCode;
    do {
        historyCursor = &gCheatInputCharacter;
        cheatStringCursor = gInputCheatCodeStrings[cheatIndex];
        if (*cheatStringCursor == '\0') {
            gCurrentCheatCode = (unsigned char)cheatIndex;
        } else {
            do {
                currentByte = *(volatile unsigned char *)historyCursor;
                if (currentByte != (unsigned char)*cheatStringCursor)
                    break;
                nextCheatCharacter = cheatStringCursor + 1;
                cheatStringCursor = cheatStringCursor + 1;
                historyCursor = historyCursor + 1;
            } while (*nextCheatCharacter != '\0');
            if (*cheatStringCursor == '\0') {
                gCurrentCheatCode = (unsigned char)cheatIndex;
            }
        }
        cheatIndex = cheatIndex + 1;
    } while (cheatIndex < 11);
}