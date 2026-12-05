#include "gex/engine/audio_api.h"
#include "gex/engine/render_api.h"
#include "gex/game/object_api.h"
#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include <cstdio>
#include <cstdlib>
#include "gex/engine/script_api.h"

extern "C" {

extern unsigned int gPlayerHudIconRectByFrame[17];
extern int gPlayerHudPickupIconFrames[];
extern int gPlayerHudIconRotation;
extern int gPlayerHudIconFrameIndex;
extern int gPlayerHudIconAnimationFrame;
}

extern "C" void HUDDraw(GXObject *hudObject) {
    int x, i, spacing;
    void *oldLoadData;
    char formattedText[20];
    const auto formatNumber = [&](int width, int value) {
        const int size = std::snprintf(formattedText, sizeof(formattedText), "%0*d", width, value);
        if (size < 0 || size >= static_cast<int>(sizeof(formattedText))) {
            std::fputs("GEX HUD number formatting failed\n", stderr);
            std::abort();
        }
    };
    if (gDebugVar != 0)
        return;

    struct HudOffsetGuard {
        int saved{gRenderCameraOffsetX};
        ~HudOffsetGuard() {
            gRenderCameraOffsetX = saved;
        }
    } hudOffsetGuard;

    const int vpLeft = gGraphicsRenderMode;
    const int vpRight = gGraphicsViewportWidth > vpLeft ? gGraphicsViewportWidth : 320;
    const int extraWidth = (vpRight - vpLeft) > 320 ? (vpRight - vpLeft - 320) : 0;
    const int leftOffset = vpLeft;
    const int centerOffset = vpLeft + extraWidth / 2;
    const int rightOffset = vpLeft + extraWidth;

    hudObject->gob_flags2 |= 0x1000000;
    gRenderCameraOffsetX = leftOffset;
    hudObject->gob_currentFrameGroup = 3;
    hudObject->gob_ypos = gCameraYPosition + 0x200000;
    if (player_transition_state > 9999999)
        player_transition_state = 9999999;
    formatNumber(7, player_transition_state);
    i = 0;
    x = 0;
    do {
        int xpos = gCameraXPosition + x;
        x += 0x90000;
        hudObject->gob_xpos = xpos + 0x1c0000;
        hudObject->gob_currentFrameIndex = formattedText[i] - '0';
        GOB_DisplayObject(reinterpret_cast<GXObject *>(hudObject));
        ++i;
    } while (x < 0x3f0000);

    gRenderCameraOffsetX = centerOffset;
    if (gGameFrameCounter & 1)
        ++gPlayerHudIconAnimationFrame;
    hudObject->gob_currentFrameGroup = 4;
    hudObject->gob_currentFrameIndex = gPlayerHudIconAnimationFrame;
    hudObject->gob_xpos = gCameraXPosition + 0xb00000;
    hudObject->gob_ypos = gCameraYPosition + 0x1f0000;
    hudObject->gob_xScale = 0xa000;
    hudObject->gob_yScale = 0xa000;
    hudObject->gob_angle = 0;
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(hudObject));
    gPlayerHudIconAnimationFrame = hudObject->gob_currentFrameIndex;

    hudObject->gob_currentFrameGroup = 3;
    hudObject->gob_ypos = gCameraYPosition + 0x200000;
    if (gCollectibleFlyCount > 99) {
        gCollectibleFlyCount = 0;
        SND_PlaySoundNoPosition(0x7b, 0x100);
        ++gPlayerExtraLifeCount;
    }
    formatNumber(2, gCollectibleFlyCount);
    i = 0;
    x = 0;
    do {
        hudObject->gob_xpos = gCameraXPosition + x + 0xbe0000;
        x += 0x90000;
        hudObject->gob_currentFrameIndex = formattedText[i] - '0';
        GOB_DisplayObject(reinterpret_cast<GXObject *>(hudObject));
        ++i;
    } while (x < 0x120000);

    hudObject->gob_currentFrameGroup = 1;
    hudObject->gob_currentFrameIndex = 0;
    hudObject->gob_xpos = gCameraXPosition + 0x900000;
    hudObject->gob_ypos = gCameraYPosition + 0x1e0000;
    GOB_DisplayObject(reinterpret_cast<GXObject *>(hudObject));
    hudObject->gob_currentFrameGroup = 3;
    hudObject->gob_ypos = gCameraYPosition + 0x200000;
    if (gPlayerExtraLifeCount > 99)
        gPlayerExtraLifeCount = 99;
    formatNumber(2, gPlayerExtraLifeCount);
    i = 0;
    x = 0x900000;
    do {
        hudObject->gob_xpos = gCameraXPosition + x;
        x += 0x90000;
        hudObject->gob_currentFrameIndex = formattedText[i] - '0';
        GOB_DisplayObject(reinterpret_cast<GXObject *>(hudObject));
        ++i;
    } while (x < 0xa20000);

    gRenderCameraOffsetX = rightOffset;
    spacing = 0x110000 - (gPlayerMaxHitPoints << 17);
    for (i = 2; i >= 0; --i) {
        if (gEatenObjectQueue[i] >= 0)
            spacing -= 2;
    }
    hudObject->gob_currentFrameGroup = 2;
    hudObject->gob_currentFrameIndex = 1;
    hudObject->gob_ypos = gCameraYPosition + 0x200000;
    hudObject->gob_xpos = gCameraXPosition + 0x1280000;
    if (gPlayerMaxHitPoints > 8)
        gPlayerMaxHitPoints = 8;
    if (gPlayerHitPointCount > 8)
        gPlayerHitPointCount = 8;
    for (i = 1; i <= gPlayerMaxHitPoints; ++i) {
        if (gPlayerHitPointCount < i)
            hudObject->gob_currentFrameIndex = 0;
        GOB_DisplayObject(reinterpret_cast<GXObject *>(hudObject));
        hudObject->gob_xpos -= spacing;
    }

    oldLoadData = hudObject->load_data();
    hudObject->set_load_data(gScriptCurrentGlob);
    hudObject->gob_currentFrameGroup = 0;
    hudObject->gob_xScale = 0x10000;
    hudObject->gob_yScale = 0x10000;
    for (i = 8; i >= 0; i -= 4) {
        int v = gex::byte_offset_ref<int>((char *)gEatenObjectQueue + i);
        if (v >= 0) {
            gex::byte_offset_ref<int>((char *)gPlayerHudPickupIconFrames + i) += 0x80000;
            hudObject->gob_currentFrameIndex = v;
            hudObject->gob_angle =
                gex::byte_offset_ref<unsigned int>((char *)gPlayerHudPickupIconFrames + i) & 0xff0000;
            GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(hudObject));
            hudObject->gob_xpos -= spacing;
        }
    }

    if (gPlayerPendingContactHudIcon >= 0) {
        if (gPlayerHudIconRectByFrame[gPlayerHudIconFrameIndex] == 0)
            gPlayerHudIconFrameIndex = 0;
        gPlayerHudIconRotation += 0x80000;
        if (gPlayerPendingContactHudIcon == 0xb1) {
            hudObject->gob_currentFrameIndex = 0xb;
            hudObject->gob_xScale = 0x8000;
            hudObject->gob_yScale = 0x8000;
        } else {
            hudObject->gob_currentFrameIndex = gPlayerPendingContactHudIcon;
            hudObject->gob_xScale = 0x10000;
            hudObject->gob_yScale = 0x10000;
        }
        hudObject->gob_angle = gPlayerHudIconRotation & 0xff0000;
        hudObject->gob_rect = gPlayerHudIconRectByFrame[gPlayerHudIconFrameIndex];
        ++gPlayerHudIconFrameIndex;
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(hudObject));
        hudObject->gob_rect = 0;
    }
    hudObject->set_load_data(oldLoadData);

    if (gObject307329PlayerHitFlashState != 0) {
        hudObject->gob_currentFrameGroup = 3;
        hudObject->gob_ypos = gCameraYPosition + 0xd20000;
        if (gHudCountdownValue < 0)
            gHudCountdownValue = 0;
        else if (gHudCountdownValue > 99)
            gHudCountdownValue = 99;
        formatNumber(2, gHudCountdownValue);
        i = 0;
        x = 0;
        do {
            hudObject->gob_xpos = gCameraXPosition + x + 0x1180000;
            x += 0x90000;
            ++i;
            hudObject->gob_currentFrameIndex = formattedText[i - 1] - '0';
            GOB_DisplayObject(reinterpret_cast<GXObject *>(hudObject));
        } while (x < 0x120000);
        hudObject->gob_currentFrameGroup = 1;
        hudObject->gob_currentFrameIndex = 0;
        gRenderCameraOffsetX = leftOffset;
        hudObject->gob_xpos = gCameraXPosition + 0x140000;
        hudObject->gob_ypos = gCameraYPosition + 0xd20000;
        GOB_DisplayObject(reinterpret_cast<GXObject *>(hudObject));
        hudObject->gob_currentFrameGroup = 3;
        hudObject->gob_ypos = gCameraYPosition + 0xd20000;
        if (gHudCollectedItemCount < 0)
            gHudCollectedItemCount = 0;
        else if (gHudCollectedItemCount > 999)
            gHudCollectedItemCount = 999;
        formatNumber(3, gHudCollectedItemCount);
        i = 0;
        x = 0;
        do {
            hudObject->gob_xpos = gCameraXPosition + x + 0x1e0000;
            x += 0x90000;
            ++i;
            hudObject->gob_currentFrameIndex = formattedText[i - 1] - '0';
            GOB_DisplayObject(reinterpret_cast<GXObject *>(hudObject));
        } while (x < 0x1b0000);
    }
}