#include "gex/engine/unaligned.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/quarter_sine.h"
extern "C" {
extern int gGraphicsCurrentFont;

GXObject *GOB_FindWithWork0(int, int);
}

extern "C" void PrintWithFont(int x, int y, int drawStyle, int objectFrame, int glyphObjectType, int waveOffset,
                              char *text, GXObject *glyphObject)

{
    char *nextCharacterPtr;
    [[maybe_unused]] char currentCharacter;
    int savedXScale;
    int savedYScale;
    int savedX;
    int savedY;
    int savedLastDrawY;
    int savedFrameIndex;
    int savedRect;
    int glyphOrYOffset;
    unsigned int wavePhase;
    int waveCoordinate;
    [[maybe_unused]] int sineOrigin;
    unsigned int signMask;
    int cursorPosition;
    unsigned int characterAdvance;
    volatile int restoreValue;

    if (text != (char *)0x0) {
        if (drawStyle == 0x5a) {
            if (glyphObject == 0) {
                glyphObject = GOB_FindWithWork0(glyphObjectType, objectFrame);
            }
            characterAdvance = 0x100000;
        } else {
            if (glyphObject == 0) {
                glyphObject = GOB_FindWithWork0(glyphObjectType, objectFrame);
            }
            characterAdvance = 0xb0000;
        }
        savedXScale = glyphObject->gob_xScale;
        savedYScale = glyphObject->gob_yScale;
        wavePhase = ((unsigned int)glyphObject->gob_work7 >> 8) & 0xff;
        if ((wavePhase != 0) && (wavePhase != 10)) {
            glyphObject->gob_xScale = (int)(wavePhase * savedXScale) / 10;
            glyphObject->gob_yScale = (int)(glyphObject->gob_yScale * wavePhase) / 10;
            characterAdvance = (int)(wavePhase * characterAdvance) / 10;
        }
        savedX = glyphObject->gob_xpos;
        savedY = glyphObject->gob_ypos;
        savedLastDrawY = glyphObject->gob_lastDrawY;
        // The executable leaves this restore slot unwritten outside the animated path.
        restoreValue = savedLastDrawY;
        savedFrameIndex = glyphObject->gob_currentFrameIndex;
        glyphObject->gob_xpos = x;
        glyphObject->gob_ypos = y;
        if (((unsigned int)glyphObject->gob_work7 & 2) != 0) {
            savedRect = glyphObject->gob_rect;
            glyphObject->gob_rect = gex::byte_offset_ref<int>(
                (char *)&gGraphicsCurrentFont + (((unsigned int)glyphObject->gob_work7 & 0xf00000) >> 0x12));
            while (*text != '\0') {
                if (*text == 0x20) {
                    glyphObject->gob_xpos = ((int)characterAdvance >> 1) + 0x20000 + glyphObject->gob_xpos;
                    glyphObject->gob_lastDrawX = glyphObject->gob_lastDrawX + ((int)characterAdvance >> 1) + 0x20000;
                } else {
                    glyphObject->gob_currentFrameIndex = *text + -0x20;
                    glyphObject->gob_flags2 = glyphObject->gob_flags2 | 0x1000000;
                    GOB_DisplayObject(glyphObject);
                    glyphObject->gob_xpos = characterAdvance + 0x20000 + glyphObject->gob_xpos;
                    glyphObject->gob_lastDrawX = characterAdvance + 0x20000 + glyphObject->gob_lastDrawX;
                }
                nextCharacterPtr = text + 1;
                text = text + 1;
                currentCharacter = *nextCharacterPtr;
            }
            glyphObject->gob_rect = savedRect;
            characterAdvance = (unsigned int)glyphObject->gob_work7;
            if ((characterAdvance & 0xf00000) == 0xa00000) {
                glyphObject->gob_work7 = characterAdvance & 0xfffffffd;
            } else {
                glyphObject->gob_work7 = characterAdvance + 0x40000;
            }
        } else {
            if (waveOffset == -1) {
                while (*text != '\0') {
                    if (*text == 0x20) {
                        glyphObject->gob_xpos = ((int)characterAdvance >> 1) + 0x20000 + glyphObject->gob_xpos;
                        cursorPosition = glyphObject->gob_lastDrawX + ((int)characterAdvance >> 1) + 0x20000;
                    } else {
                        glyphObject->gob_currentFrameIndex = *text + -0x20;
                        glyphObject->gob_flags2 = glyphObject->gob_flags2 | 0x1000000;
                        GOB_DisplayObject(glyphObject);
                        glyphObject->gob_xpos = characterAdvance + 0x20000 + glyphObject->gob_xpos;
                        cursorPosition = characterAdvance + 0x20000 + glyphObject->gob_lastDrawX;
                    }
                    text = text + 1;
                    glyphObject->gob_lastDrawX = cursorPosition;
                    currentCharacter = *text;
                }
            } else {
                restoreValue = glyphObject->gob_rect;
                while (*text != '\0') {
                    if (*text == 0x20) {
                        glyphObject->gob_xpos = ((int)characterAdvance >> 1) + 0x20000 + glyphObject->gob_xpos;
                        glyphObject->gob_lastDrawX =
                            glyphObject->gob_lastDrawX + ((int)characterAdvance >> 1) + 0x20000;
                    } else {
                        glyphOrYOffset = *text + -0x20;
                        glyphObject->gob_currentFrameIndex = glyphOrYOffset;
                        cursorPosition = glyphObject->gob_ypos;
                        waveCoordinate = (glyphObject->gob_xpos + cursorPosition + waveOffset) * 0x17 >> 0x10;
                        wavePhase = glyphOrYOffset * 0xd + waveCoordinate;
                        const int glyphIndex = glyphOrYOffset;
                        glyphOrYOffset = [&]() {
                            int value;
                            bool negate = false;
                            if ((int)wavePhase < 0) {
                                if ((int)wavePhase < -0x100) {
                                    signMask = (int)-wavePhase >> 0x1f;
                                    wavePhase = ((((-wavePhase ^ signMask) - signMask) & 0xff) ^ signMask) - signMask;
                                    if ((int)wavePhase < 0x81) {
                                        if (0x40 < (int)wavePhase) {
                                            value = gex::quarter_sine(128, -(int)wavePhase);
                                        } else {
                                            value = gex::quarter_sine(0, wavePhase);
                                        }
                                    } else if ((int)(wavePhase - 0x80) < 0x41) {
                                        value = -gex::quarter_sine(-128, wavePhase);
                                    } else {
                                        value = -gex::quarter_sine(256, -(int)wavePhase);
                                    }
                                } else if ((int)wavePhase < -0x80) {
                                    if ((-0x80 - waveCoordinate) + glyphIndex * -0xd < 0x41) {
                                        value = -gex::quarter_sine(-128, -(int)wavePhase);
                                    } else {
                                        value = -gex::quarter_sine(256, wavePhase);
                                    }
                                } else if (-0x41 < (int)wavePhase) {
                                    value = gex::quarter_sine(0, -(int)wavePhase);
                                } else {
                                    value = gex::quarter_sine(128, wavePhase);
                                }
                                negate = true;
                            } else if ((int)wavePhase < 0x101) {
                                if (0x80 < (int)wavePhase) {
                                    if (0x40 < (int)(wavePhase - 0x80)) {
                                        value = gex::quarter_sine(256, -(int)wavePhase);
                                    } else {
                                        value = gex::quarter_sine(-128, wavePhase);
                                    }
                                    negate = true;
                                } else if ((int)wavePhase < 0x41) {
                                    value = gex::quarter_sine(0, wavePhase);
                                } else {
                                    value = gex::quarter_sine(128, -(int)wavePhase);
                                }
                            } else {
                                signMask = (int)wavePhase >> 0x1f;
                                wavePhase = ((((wavePhase ^ signMask) - signMask) & 0xff) ^ signMask) - signMask;
                                if (0x80 < (int)wavePhase) {
                                    if ((int)(wavePhase - 0x80) < 0x41) {
                                        value = gex::quarter_sine(-128, wavePhase);
                                    } else {
                                        value = gex::quarter_sine(256, -(int)wavePhase);
                                    }
                                    negate = true;
                                } else if ((int)wavePhase < 0x41) {
                                    value = gex::quarter_sine(0, wavePhase);
                                } else {
                                    value = gex::quarter_sine(128, -(int)wavePhase);
                                }
                            }
                            return negate ? -value : value;
                        }();
                        glyphOrYOffset = glyphOrYOffset * 3 + cursorPosition;
                        glyphObject->gob_ypos = glyphOrYOffset;
                        glyphObject->gob_lastDrawY = glyphOrYOffset;
                        glyphObject->gob_flags2 = glyphObject->gob_flags2 | 0x1000000;
                        GOB_DisplayObject(glyphObject);
                        glyphObject->gob_ypos = cursorPosition;
                        glyphObject->gob_xpos = characterAdvance + 0x20000 + glyphObject->gob_xpos;
                        glyphObject->gob_lastDrawX = characterAdvance + 0x20000 + glyphObject->gob_lastDrawX;
                    }
                    nextCharacterPtr = text + 1;
                    text = text + 1;
                    currentCharacter = *nextCharacterPtr;
                }
                glyphObject->gob_rect = restoreValue;
            }
        }
        glyphObject->gob_lastDrawX = savedLastDrawY;
        glyphObject->gob_xpos = savedX;
        glyphObject->gob_lastDrawY = restoreValue;
        glyphObject->gob_ypos = savedY;
        glyphObject->gob_xScale = savedXScale;
        glyphObject->gob_yScale = savedYScale;
        glyphObject->gob_currentFrameIndex = savedFrameIndex;
    }
    return;
}