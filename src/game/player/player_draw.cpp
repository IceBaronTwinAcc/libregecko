#include "gex/game/object_api.h"
#include "gex/game/globals.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/object.h"
extern "C" {

extern int gPlayerLastDrawnFrameIndex;
extern int gPlayerLastDrawnFrameGroup;
extern int gPlayerBubbleFrameIndex;
extern int gPlayerBubblePaletteIndex;
extern int gPlayerBubbleVelocityMaxX;
extern int gPlayerBubbleVelocityMinX;
extern int gPlayerBubbleVelocityMaxY;
extern int gPlayerBubbleVelocityMinY;

void collision_processing(GXObject *);

GXObject *GOB_AddObject(int, int, int, void *);
void player_decrement_bubble_count(void);
void player_decrement_bubble_count_init(GXObject *, int);
void bubble_update_rise_and_drift(int *);

void PlayerDraw(GXObject *player) {
    int hotspotY;
    int hotspotX;
    int x;
    int y;
    int c8;
    unsigned int bits;
    int i;
    GXObject *bubbleObject;
    int randomVelocity;
    if (gPlayerVoicePlaybackDelay >= 0) {
        SND_PlayObSound(player, gPlayerVoicePlaybackDelay, 0x80, 0x60);
        gPlayerVoicePlaybackDelay = -1;
    }
    if (kPlayerMotionStateFlags[player->gob_state] & 4)
        return;
    if (player->gob_flags2 & 0x40) {
        x = player->gob_xpos;
        y = player->gob_ypos;
        c8 = player->gob_xScale;
        hotspotY = player->gob_yScale;
        object_apply_depth_scale_and_draw_offset(player);
        collision_processing(player);
        player->gob_xpos = x;
        player->gob_ypos = y;
        player->gob_xScale = c8;
        player->gob_yScale = hotspotY;
    } else {
        collision_processing(player);
    }
    if (gGameWorldFreezeCount == 1 && gPlayerCollisionType && !--gPlayerCollisionType) {
        gGameWorldFreezeCount -= gCameraHorizontalScrollOffset;
        gCameraHorizontalScrollOffset = 0;
    }
    if ((gPlayerCollisionType && !gPlayerLethalContactPending) || gPlayerCollisionType)
        return;
    if (!gPlayerBubbleGlob)
        return;
    if (!(player->gob_flags2 & 0x100))
        return;
    bits = kPlayerMotionStateFlags[player->gob_state];
    if (player->gob_currentFrameIndex == gPlayerLastDrawnFrameIndex &&
        player->gob_currentFrameGroup == gPlayerLastDrawnFrameGroup)
        return;
    if ((bits & 0x200) && (UTL_ReallyRandom32() & 3))
        return;
    gPlayerLastDrawnFrameIndex = player->gob_currentFrameIndex;
    gPlayerLastDrawnFrameGroup = player->gob_currentFrameGroup;
    for (i = 0; i < 2; i++) {
        if (!GOB_GetHotSpot(player, 2, i, &hotspotX, &hotspotY))
            return;
        if (gNumPlayerBubbles < 10) {
            bubbleObject =
                GOB_AddObject(0x5c, player->gob_xpos + hotspotX, player->gob_ypos + hotspotY, gPlayerBubbleGlob);
            if (bubbleObject) {
                bubbleObject->set_init_fn(player_decrement_bubble_count_init);
                bubbleObject->set_draw_fn(bubble_update_rise_and_drift);
                bubbleObject->gob_currentFrameIndex = gPlayerBubbleFrameIndex;
                bubbleObject->gob_rect = gPlayerBubblePaletteIndex;
                bubbleObject->gob_flags |= 0x800000;
                randomVelocity =
                    UTL_ReallyRandom((bits & 0x100 ? gPlayerBubbleVelocityMaxX : gPlayerBubbleVelocityMinX) +
                                     (bits & 0x100 ? gPlayerBubbleVelocityMaxY : gPlayerBubbleVelocityMinY))
                    << 16;
                if (bits & 0x400) {
                    bubbleObject->gob_yVel = -randomVelocity;
                } else {
                    if (bubbleObject->gob_xpos <= player->gob_xpos)
                        randomVelocity = -randomVelocity;
                    bubbleObject->gob_xVel = randomVelocity;
                }
                snd_play_object_sound_default(reinterpret_cast<void **>(player), 0xdc);
                GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(bubbleObject),
                                             reinterpret_cast<GXObject *>(player));
                gNumPlayerBubbles++;
            }
        }
    }
}
}
