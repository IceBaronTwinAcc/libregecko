#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
extern "C" int gMenuHelpBoxTextOriginX;
extern "C" int gMenuHelpBoxTextOriginY;
extern "C" void GFX_DrawRectHelper(int, int, int, int, int, int);
extern "C" int TXT_PixelLength(char *);
extern "C" void TXT_DrawPrintFP(int, int, const char *, ...);
extern "C" char *HelpBoxGetLine(char *, unsigned int *);
extern "C" void help_box_draw(GXObject *helpBox) {
    int a, b, c;
    int32_t x, z;
    char character;
    unsigned int tmp[0x81];
    x = helpBox->gob_work2;
    if (((unsigned)x & 15) == 3) {
        if (((unsigned)helpBox->gob_xVel & 2) != 0) {
            if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x17] ||
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] ||
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] ||
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] ||
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x19] || gInputCharacterCode) {
                helpBox->gob_work2 = static_cast<int32_t>((static_cast<uint32_t>(x) & 0xfffffff4) | 4);
                helpBox->gob_work3 = static_cast<int32_t>(helpBox->gob_work7) << 16;
                helpBox->gob_work4 =
                    static_cast<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(helpBox->gob_work7)) & 0xffff0000);
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x19] = 0;
            }
        } else if (((unsigned)x & 0x10) == 0) {
            helpBox->gob_work2 = static_cast<int32_t>((static_cast<uint32_t>(x) & 0xfffffff4) | 4);
            helpBox->gob_work3 = static_cast<int32_t>(helpBox->gob_work7) << 16;
            helpBox->gob_work4 =
                static_cast<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(helpBox->gob_work7)) & 0xffff0000);
        }
    }
    helpBox->gob_work2 =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(helpBox->gob_work2)) & 0xfffffef);
    if (helpBox->load_data()) {
        x = static_cast<int32_t>(helpBox->gob_yAccl) + static_cast<int32_t>(helpBox->gob_yVel);
        helpBox->gob_yAccl = x;
        if ((int)x >= 0x10000) {
            helpBox->gob_yAccl = x - 0x10000;
            helpBox->gob_currentFrameIndex = static_cast<int32_t>(helpBox->gob_currentFrameIndex) + 1;
        }
        GOB_DisplayObject(reinterpret_cast<GXObject *>(helpBox));
    }
    x = helpBox->gob_work2;
    switch ((unsigned)x & 15) {
    case 0:
        return;
    case 1:
        if (((unsigned)helpBox->gob_xVel & 4) != 0)
            gGameWorldFreezeCount = gGameWorldFreezeCount + 1;
        helpBox->gob_work2 =
            static_cast<int32_t>((static_cast<uint32_t>(static_cast<int32_t>(helpBox->gob_work2)) & 0xfffffff2) | 2);
        break;
    case 2: {
        int32_t u = static_cast<int32_t>(helpBox->gob_work3) + static_cast<int32_t>(helpBox->gob_work5);
        int32_t v = helpBox->gob_work7;
        helpBox->gob_work3 = u;
        z = v * 0x10000;
        if (z <= u)
            helpBox->gob_work3 = z;
        u = static_cast<int32_t>(helpBox->gob_work4) + static_cast<int32_t>(helpBox->gob_work6);
        helpBox->gob_work4 = u;
        if (static_cast<int32_t>(static_cast<uint32_t>(v) & 0xffff0000) <= u)
            helpBox->gob_work4 = static_cast<int32_t>(static_cast<uint32_t>(v) & 0xffff0000);
        if (static_cast<int32_t>(helpBox->gob_work3) == z &&
            static_cast<int32_t>(helpBox->gob_work4) == static_cast<int32_t>(static_cast<uint32_t>(v) & 0xffff0000))
            helpBox->gob_work2 = static_cast<int32_t>((static_cast<uint32_t>(x) & 0xfffffff3) | 3);
        break;
    }
    case 4: {
        int32_t v = helpBox->gob_work5, u = helpBox->gob_work3;
        helpBox->gob_work3 = u - v;
        if (u - v <= v)
            helpBox->gob_work3 = v;
        u = helpBox->gob_work6;
        int32_t w = helpBox->gob_work4;
        helpBox->gob_work4 = w - u;
        if (w - u <= u)
            helpBox->gob_work4 = u;
        if (static_cast<int32_t>(helpBox->gob_work3) == v && static_cast<int32_t>(helpBox->gob_work4) == u) {
            helpBox->gob_maxyVel = 0x14;
            helpBox->gob_work2 = static_cast<int32_t>((static_cast<uint32_t>(x) & 0xfffffff5) | 5);
            if (((unsigned)helpBox->gob_xVel & 4) != 0)
                gGameWorldFreezeCount = gGameWorldFreezeCount - 1;
            if (((unsigned)helpBox->gob_xVel & 8) == 0)
                return;
            GOB_RemoveObject(reinterpret_cast<GXObject *>(reinterpret_cast<int **>(helpBox)));
            return;
        }
        break;
    }
    case 5: {
        int32_t v = static_cast<int32_t>(helpBox->gob_maxyVel) - 1;
        helpBox->gob_maxyVel = v;
        if (v < 1) {
            helpBox->gob_work2 = static_cast<int32_t>(static_cast<uint32_t>(x) & 0xfffffff0);
            return;
        }
        return;
    }
    }
    a = (0x1400000 - (int)helpBox->gob_work3) >> 1;
    b = (0xf00000 - (int)helpBox->gob_work4) >> 1;
    GFX_DrawRectHelper(a, b, (int)helpBox->gob_work3, (int)helpBox->gob_work4, gMenuHelpBoxTextOriginX,
                       gMenuHelpBoxTextOriginY);
    if (((unsigned)helpBox->gob_work2 & 15) == 3) {
        void *icon = helpBox->maxx_vel_ptr();
        if (icon && gLevelHelpBoxDisplayMode == 4) {
            GXObject iconObj{};
            iconObj.gob_xpos = gCameraXPosition + 0xa00000;
            iconObj.gob_ypos = gCameraYPosition + 0x780000;
            iconObj.set_load_data(icon);
            GOB_DisplayObject(reinterpret_cast<GXObject *>(&iconObj));
            return;
        }
        b += ((unsigned)helpBox->gob_work1 & 0xffff0000);
        a += (int)helpBox->gob_work1 * 0x10000;
        char *line = helpBox->work_ptr_slot<char>(0);
        character = *line;
        while (character) {
            char *nextLine = HelpBoxGetLine(line, tmp);
            c = a;
            if (((unsigned)tmp[0] & 4) != 0) {
                c = TXT_PixelLength(line);
                c = (((int)helpBox->gob_work7 * 0x10000 - c) >> 1) + (int)helpBox->gob_work1 * -0x10000 + a;
            }
            TXT_DrawPrintFP(c, b, line);
            if (((unsigned)tmp[0] & 1) == 0) {
                *nextLine = 0x5c;
                nextLine += 2;
                b += ((unsigned)helpBox->gob_work2 & 0xffff0000);
            }
            line = nextLine;
            character = *line;
        }
    }
}