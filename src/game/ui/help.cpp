#include "gex/game/object_api.h"
#include "gex/game/collision_api.h"
#include "gex/game/globals.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include <cstdint>
#include "gex/game/object.h"
#include "gex/game/map_groups.h"

#include "gex/engine/glob_runtime.h"
#include "gex/engine/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/game/settings.h"

// --- help_box_clid ---
typedef unsigned int uint;

extern "C" {
void HelpBoxClid(GXObject *helpBox, int *shouldShowHelp) {
    if (*shouldShowHelp) {
        uint flags = (uint)helpBox->gob_work2;
        if ((flags & 0xf) == 0) {
            if ((*(uint32_t *)helpBox->hit_object()->hit_box() & 0xffff) == 1) {
                helpBox->gob_work3 = 0;
                helpBox->gob_work4 = 0;
                helpBox->gob_work2 = (flags & 0xfffffff1) | 1;
            }
        }
    }
    helpBox->gob_work2 = ((uint)helpBox->gob_work2 & 0xfffffef) | 0x10;
}
}

// --- help_box_compute_extents ---
extern "C" {

char *HelpBoxGetLine(char *text, unsigned int *flags);
int TXT_PixelLength(char *text);
void HelpBoxComputeExtents(GXObject *gob) {
    char *text;
    char *line;
    Glob *anim;
    int width;
    int height;
    int length;
    unsigned int flags;
    text = gob->work_ptr_slot<char>(0);
    anim = gob->maxx_vel_ptr<Glob>();
    GOB_SetObjectDisplayPriority(gob, 9);
    gob->gob_xVel |= 1;
    gob->gob_work2 &= 0xfffffff0;
    if (gLevelHelpBoxDisplayMode == 4 && anim) {
        const unsigned char *image = anim->gxlob_anims[0][0]->extras[0]->image;
        width = (static_cast<int32_t>(gex::load_native_u32(image)) >> 16) + 0x20;
        height = (static_cast<int32_t>(gex::load_native_u32(image + 4)) >> 16) + 0x20;
        if (width < 5 || height < 5) {
            width = 100;
            height = 100;
        }
    } else {
        width = 0;
        height = (static_cast<uint32_t>(gob->gob_work1) >> 16) * 2;
        while (*text) {
            line = text;
            text = HelpBoxGetLine(text, &flags);
            length = TXT_PixelLength(line) >> 16;
            if (length > width)
                width = length;
            if (!(flags & 1)) {
                *text = '\\';
                text += 2;
            }
            if (line != text)
                height += static_cast<uint32_t>(gob->gob_work2) >> 16;
        }
        width += (static_cast<uint32_t>(gob->gob_work1) & 0xffff) * 2;
        height = height - (static_cast<uint32_t>(gob->gob_work2) >> 16) + 7;
    }
    gob->gob_work7 = width | height << 16;
    gob->gob_work5 = (width << 16) / gObjectMenuButtonRemapKeys[0];
    gob->gob_work6 = (height << 16) / gObjectMenuButtonRemapKeys[0];
}
}

// --- help_box_do_it ---
extern "C" {

extern "C" void HelpBoxComputeExtents(GXObject *);
extern "C" void HelpBoxDoIt(GXObject *helpBox) {
    if (!OBI_CheckRemoveObject(helpBox) && !((unsigned int)helpBox->gob_xVel & 1))
        HelpBoxComputeExtents(helpBox);
}
}

// --- help_box_init ---
extern "C" {
void HelpBoxInit(void *gob) {
    GXObject *obj = static_cast<GXObject *>(gob);
    int isDataReady = 0;
    Glob *data = static_cast<Glob *>(obj->load_data());
    if (data && !gex_settings_hints_in_levels()) {
        GOB_RemoveObject(obj);
        return;
    }
    if (data && data->gxlob_version && data->gxlob_numAnims > 0 && data->gxlob_numFrames && data->gxlob_numFrames[0] == 1)
        isDataReady = 1;
    const uint32_t flashTime = static_cast<uint32_t>(obj->gob_flashTime);
    if (flashTime && isDataReady) {
        obj->set_maxx_vel_ptr(data);
        obj->set_flash_time_ptr(gLevelMapGroups[(flashTime & 0xffffu) - 1].glob);
    } else {
        obj->set_flash_time_ptr(data);
    }
    obj->set_load_data(obj->flash_time_ptr());
}
}

// --- help_box_new ---

extern "C" void HelpBoxComputeExtents(GXObject *);
extern "C" void HelpBoxNew(int x, int y, char *inputString, int effectResourceIndex) {
    GXObject *gOb = GOB_AddObject(0x160, x, y, 0);
    if (gOb != 0) {
        unsigned int *objectVelocityFlags;
        void *effectResource;
        gOb->set_work_ptr_slot(0, inputString);
        objectVelocityFlags = reinterpret_cast<unsigned int *>(&gOb->gob_xVel);
        gOb->gob_work1 = static_cast<int32_t>(0x6000a);
        gOb->gob_work2 = static_cast<int32_t>(0x70000);
        if (gCurrentLevelIndex == 0x3f) {
            *(volatile unsigned int *)objectVelocityFlags = 0xa;
        } else {
            *(volatile unsigned int *)objectVelocityFlags = 0xe;
        }
        effectResource = gPlayerEffectResourcePointers[effectResourceIndex];
        gOb->set_maxx_vel_ptr(effectResource);
        if (gLevelHelpBoxDisplayMode == 4 && effectResource == 0) {
            GOB_RemoveObject(reinterpret_cast<GXObject *>(gOb));
            return;
        }
        HelpBoxComputeExtents(gOb);
        gOb->gob_work2 = static_cast<int32_t>((((unsigned int)gOb->gob_work2 & 0xfffffff1) | 1));
        gOb->gob_work3 = 0;
        gOb->gob_work4 = 0;
        *objectVelocityFlags |= 8;
        CLD_RemoveObjectCollision(gOb);
        gOb->gob_clid = nullptr;
    }
}
