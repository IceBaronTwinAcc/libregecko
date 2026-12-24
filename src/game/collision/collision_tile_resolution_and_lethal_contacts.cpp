#include "gex/game/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/engine/block_requests.h"
#include "gex/game/gob.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include <stdint.h>
#include "gex/game/collision.h"
#include "gex/engine/color_hsv.h"
#include "gex/engine/archive_file.h"
#include "gex/engine/spatial_sound.h"
#include "gex/engine/glob_runtime.h"
#include "gex/game/level_state.h"
#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"

#include "gex/engine/script_api.h"

#include <cstring>

namespace {
int read_i32_le(const unsigned char *bytes) {
    uint32_t value = static_cast<uint32_t>(bytes[0]) | (static_cast<uint32_t>(bytes[1]) << 8) |
                     (static_cast<uint32_t>(bytes[2]) << 16) | (static_cast<uint32_t>(bytes[3]) << 24);
    int32_t result;
    std::memcpy(&result, &value, sizeof(result));
    return result;
}
} // namespace

// --- collision_handle_lethal_floor ---
extern "C" {

extern "C" void collision_handle_lethal_floor(void **objectArg, void *blockArg) {
    void *block = blockArg;
    void **object = objectArg;
    collision_kill_player_on_tile_touch(object);
    collision_resolve_floor_for_object(reinterpret_cast<GXObject *>(object), reinterpret_cast<unsigned short *>(block));
}
}

// --- collision_handle_lethal_left_wall ---
extern "C" {
extern int collision_resolve_left_wall_for_object(GXObject *, unsigned short *);
void collision_handle_lethal_left_wall(void *object, void *block) {
    collision_kill_player_on_tile_touch(object);
    collision_resolve_left_wall_for_object(reinterpret_cast<GXObject *>(object),
                                           reinterpret_cast<unsigned short *>(block));
}
}

// --- collision_handle_lethal_nonsolid_tile ---
extern "C" {
extern "C" void collision_handle_lethal_nonsolid_tile(void **objectArg, void **) {
    void **object = objectArg;
    collision_kill_player_on_tile_touch(object);
    collision_no_solid_contact();
}
}

// --- collision_handle_lethal_right_wall ---
extern "C" {
void collision_handle_lethal_right_wall(void *object, void *block) {
    collision_kill_player_on_tile_touch(object);
    collision_resolve_right_wall_for_object(reinterpret_cast<GXObject *>(object),
                                            reinterpret_cast<unsigned short *>(block));
}
}

// --- collision_kill_player_if_colliding_object ---
extern "C" {

void collision_kill_player_if_colliding_object(int, GXObject *object) {
    if (object == gPlayerObject)
        PlayerKill();
}
}

// --- collision_land_or_push_object_down ---
extern "C" {
void collision_land_or_push_object_down(GXObject *object, AngleEdges *block) {
    if (!draw_character(gBlockAnims, object)) {
        object->gob_ypos = static_cast<int32_t>(static_cast<uint32_t>(object->gob_ypos) +
                                                ((static_cast<unsigned int>(block->bottom) & 0x1fffff) + 0x10000));
    }
}
}

// --- collision_no_solid_contact ---
extern "C" {
extern "C" unsigned int collision_no_solid_contact(void) {
    return 0;
}
}

// --- collision_probe_object_motion_for_tile_hit ---
extern "C" {
extern void collision_probe_solid_tile_at_position(GXObject *, unsigned int, unsigned int);
extern int gObjectCollisionResponseMode;

int collision_probe_object_motion_for_tile_hit(GXObject *object) {
    if (collision_check_landing_at_current_position(object))
        return 1;
    if (object->gob_work2 > 0) {
        object->gob_work2--;
        collision_probe_solid_tile_at_position(object,
                                               object->gob_xpos - object->gob_xVel * gObjectCollisionResponseMode,
                                               object->gob_ypos - object->gob_yVel * gObjectCollisionResponseMode);
        if (gCollisionSolidTileFound)
            return 1;
    }
    collision_probe_solid_tile_at_position(object, object->gob_xpos, object->gob_ypos);
    return gCollisionSolidTileFound != 0;
}
}

// --- collision_process_contacts ---
extern "C" {
extern const unsigned char gPickupContactSelector[178];
extern const unsigned char gPickupPowerSelector[177];
extern const unsigned char gPickupCompletionSelector[177];
extern unsigned char *const gCollisionEffectPalettePointers[4];
extern const unsigned char gCollisionTileContactDirectionTable[];
extern const unsigned char gCollisionTileContactHandlerTable[];
extern int gCollisionTileContactFrameOffsets;
extern int gCollisionTileContactObjectPointers[];

extern const unsigned int gCollisionTilePlayerStateBackup[2];
extern int gCollisionTileContactHorizontalFrames;
extern int gCollisionTileContactVerticalFrames;
extern int gCollisionTileContactHorizontalOffsets;
extern int gCollisionTileContactVerticalOffsets;
extern int gCollisionTileContactHorizontalBounds;
extern int gCollisionTileContactVerticalBounds;
extern int gCollisionTileContactTypeResponses[10][3];
extern int gCollisionTileResetContactResponses[33];
extern int gCollisionTileContactDefaultOffset;
extern int gCollisionTileContourOffsets[4];
extern int gCollisionTileContactDamageEnabled;
extern int gCollisionTileContactAlternateOffset;

extern int gPlayerBubbleDriftVelocity;
extern int gPlayerCollisionResponseIndex;
extern void *gPlayerCollisionObjectCandidates[8];
extern int gPlayerCollisionRecoveryCountdown;
extern int gPlayerLethalContactRecoveryFrames;
extern int gPlayerKnockbackProgress;
extern int gPlayerDamageGraceCountdown;
extern int gPlayerCollisionResponseGroundBySurface[8];
extern int gPlayerTileContactEffectIndex;
extern int gPlayerTileContactAnimationPhase;
struct PlayerTintPaletteStorage {
    int header;
    unsigned short entries[256];
};
extern PlayerTintPaletteStorage gPlayerTintPalette;
extern int gPlayerCollisionResponseCeilingBySurface[8];
extern int gPlayerCollisionResponseLeftBySurface[8];
struct PlayerEffectPalette {
    unsigned int header;
    unsigned short entries[256];
};
extern PlayerEffectPalette gPlayerDamagePalette;
extern PlayerEffectPalette gPlayerPowerupPalette;
extern int gPlayerCollisionResponseRightBySurface[8];
extern int gPlayerLethalContactResponseByType[8];
extern int gPlayerTileImpactResponseByType[8];
extern int gPlayerCollisionRecoveryByType[8];
extern int gPlayerContactEffectByType[8];

extern int gCollisionCollisionTileResolutionLethalContactsStateFlag;

extern int gPlayerCollisionGraceFrames;
extern int gPlayerCollisionResetPending;

extern int gPlayerCollisionRecoveryPending;

void player_push_pending_contact_to_history(void);
}

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

extern "C" void collision_processing(GXObject *player)

{
    unsigned int paletteEntry;
    unsigned int pickupSelector;
    unsigned int paletteHeader;
    int savedPlayerXScale;
    int savedPlayerYScale;
    int savedPlayerFrameSlot;
    int pickupHandled;
    int shouldFlashPlayer;
    GXObject *spawnedEffect;
    unsigned int paletteColor;
    int contactOffset;
    int savedPlayerAnimationSlot;
    unsigned short *destinationPalette;
    unsigned int directionIndex;
    int contactIteration;
    [[maybe_unused]] GXObject *unusedObjectPointer;
    int contactValue;
    const unsigned char *sourcePalette;
    unsigned short *paletteEntries;
    int savedPlayerY;
    int savedPlayerValue;
    int savedPlayerFlagsOrX;
    int savedYpos;
    uint32_t savedRect;
    // Keep the aliases tied to fields in the same object copy.
    // The GXObject copy below is referenced through the named fields, which
    // must refer to that same copy rather than separate uninitialized variables.
    AngleEdges platformEdges;
    int &platformLeft = platformEdges.left;
    int &platformRight = platformEdges.right;
    int &platformTop = platformEdges.top;
    int &platformBottom = platformEdges.bottom;
    uint32_t savedFlashRect = 0;
    int savedTrailX = 0;
    GXObject effectObject;
    int32_t &effectFrameGroup = effectObject.gob_currentFrameGroup;
    int32_t &effectFrameIndex = effectObject.gob_currentFrameIndex;
    int32_t &effectX = effectObject.gob_xpos;
    int32_t &effectY = effectObject.gob_ypos;
    uint32_t &effectRect = effectObject.gob_rect;
    int32_t &effectAngle = effectObject.gob_angle;
    int32_t &effectXScale = effectObject.gob_xScale;
    int32_t &effectYScale = effectObject.gob_yScale;

    shouldFlashPlayer = 1;
    void *previousLoadData = player->load_data();
    if (gGameWorldFreezeCount != 0) {
        if (gPlayerLethalContactPending != 0) {
            pickupHandled = 0;
            contactValue = 0;
            pickupSelector = (unsigned int)gPlayerPickupSelector;
            if (pickupSelector <= 0xb1)
                pickupSelector = gPickupContactSelector[pickupSelector];
            else
                pickupSelector = 11;
            switch (pickupSelector) {
            case 0:
                if (gPlayerExtraLifeCount < 99) {
                    gPlayerExtraLifeCount = gPlayerExtraLifeCount + 1;
                }
                pickupHandled = 1;
                snd_play_object_sound_default(reinterpret_cast<void **>(player), 0x7b);
                break;
            case 1:
                VFX_Play(0x4b);
                contactValue = 0x73;
                break;
            case 2:
                VFX_Play(0x5d);
                contactValue = 0x73;
                break;
            case 4:
                contactValue = 0x73;
                break;
            case 5:
                contactValue = 0x73;
                break;
            case 6:
                contactValue = 0x73;
                break;
            case 8:
                contactValue = 0x73;
                break;
            case 10:
                contactValue = 0x73;
                break;
            case 3:
                break;
            case 7:
                if (gPlayerMaxHitPoints < 6) {
                    gPlayerMaxHitPoints = gPlayerMaxHitPoints + 1;
                    gPlayerHitPointCount = gPlayerMaxHitPoints;
                }
                pickupHandled = 1;
                SND_PlayObSound(player, 0x91, 0x80, 0x60);
                break;
            case 9:
                gPlayerHitPointCount = gPlayerMaxHitPoints;
                pickupHandled = 1;
                SND_PlayObSound(player, 0x93, 0x80, 0x60);
                break;
            default:
                SND_PlayObSound(player, 0x91, 0x80, 0x60);
                if (gPlayerHitPointCount < gPlayerMaxHitPoints) {
                    gPlayerHitPointCount = gPlayerHitPointCount + 1;
                }
                pickupHandled = 1;
            }
            if ((contactValue != 0) && (gPlayerPickupContactPending == 0)) {
                SND_PlayObSound(player, contactValue, 0x80, 0x60);
            }
            if ((gex::byte_offset_ref<int>((char *)&gCollisionTileContactHorizontalBounds +
                                           gPlayerPickupContactPending * 8) < 0) ||
                (pickupHandled)) {
                gGameWorldFreezeCount = gGameWorldFreezeCount - gCollisionCollisionTileResolutionLethalContactsCounter;
                gCollisionCollisionTileResolutionLethalContactsCounter = 0;
                gPlayerLethalContactPending = 0;
                pickupSelector = (unsigned int)gPlayerPickupSelector - 1u;
                if (pickupSelector <= 0xb0)
                    pickupSelector = gPickupCompletionSelector[pickupSelector];
                else
                    pickupSelector = 6;
                switch (pickupSelector) {
                case 0:
                    VFX_Play(0x5c);
                    break;
                case 1:
                    pickupHandled = 1;
                    break;
                case 2:
                    VFX_Play(0x4e);
                    VSIT_PlayVoiceSituation(0x4f);
                    break;
                case 3:
                    VFX_Play(0x52);
                    break;
                case 4:
                    snd_play_object_sound_default(reinterpret_cast<void **>(player), 0x75);
                    break;
                case 5:
                    pickupHandled = 1;
                    break;
                }
            } else {
                if ((gex::byte_offset_ref<unsigned int>((char *)&gCollisionTileContactVerticalBounds +
                                                        gPlayerPickupContactPending * 8) &
                     1) != 0) {
                    pickupSelector = (unsigned int)gPlayerPickupSelector - 1u;
                    if (pickupSelector <= 0xb0)
                        pickupSelector = gPickupPowerSelector[pickupSelector];
                    else
                        pickupSelector = 8;
                    switch (pickupSelector) {
                    case 0:
                        gPlayerCollisionResponsePending = 1;
                        gPlayerDamageGraceCountdown = 8;
                        gPlayerTileContactEffectIndex = 0;
                        break;
                    case 1:
                        gPlayerCollisionTileResolutionLethalContactsState = 1;
                        gPlayerKnockbackProgress = 0;
                        gPlayerLethalContactRecoveryFrames = 600;
                        break;
                    case 2:
                        player_push_pending_contact_to_history();
                        gPlayerPendingContactHudIcon = 4;
                        gPlayerTileCollisionPending = 1;
                        gPlayerTileContactType = 2;
                        gPlayerCollisionRecoveryPending = 0;
                        gPlayerCollisionResetPending = 0;
                        break;
                    case 3:
                        player_push_pending_contact_to_history();
                        gPlayerPendingContactHudIcon = 5;
                        gPlayerTileCollisionPending = 1;
                        gPlayerTileContactType = 0;
                        gPlayerCollisionRecoveryPending = 0;
                        gPlayerCollisionResetPending = 0;
                        break;
                    case 4:
                        player_push_pending_contact_to_history();
                        gPlayerPendingContactHudIcon = 6;
                        gPlayerTileCollisionPending = 1;
                        gPlayerTileContactType = 1;
                        gPlayerCollisionRecoveryPending = 0;
                        gPlayerCollisionResetPending = 0;
                        break;
                    case 5:
                        gPlayerBubbleDriftState = 1;
                        break;
                    case 6:
                        gPlayerPlayerStartStandingJumpState = 1;
                        gCollisionCollisionTileResolutionLethalContactsStateFlag = 0;
                        break;
                    case 7:
                        player_push_pending_contact_to_history();
                        gPlayerPendingContactHudIcon = 0xb1;
                        gPlayerTileCollisionPending = 1;
                        gPlayerTileContactType = 3;
                        gPlayerCollisionRecoveryPending = 0;
                        gPlayerCollisionResetPending = 0;
                    }
                }
                effectObject = *player;
                effectObject.set_load_data(gScriptCurrentGlob);
                effectFrameGroup = 0x15;
                contactOffset = gPlayerPickupContactPending * 8;
                effectFrameIndex =
                    gex::byte_offset_ref<int>((char *)&gCollisionTileContactHorizontalBounds + contactOffset);
                effectXScale = gex::byte_offset_ref<int>((char *)&gCollisionTileContactVerticalBounds + contactOffset);
                effectYScale = effectXScale;
                effectObject.set_plut(gPlayerPowerupPalette.entries);
                effectRect = gCollisionTileContactDefaultOffset;
                effectY =
                    effectY -
                    (gex::byte_offset_ref<int>((char *)&gCollisionTileContactFrameOffsets + player->gob_state * 4) == 0
                         ? 0x180000
                         : 0);
                if (GXObFrame *frame16 = GOB_GetCurrentFrame(&effectObject))
                    if (frame16->extras != nullptr) {
                        AdjustPlut(reinterpret_cast<unsigned short *>((*frame16->extras)->palette),
                                   (unsigned short *)gPlayerPowerupPalette.entries,
                                   gCollisionTileContactTypeResponses[gPlayerPickupSelector][0],
                                   gCollisionTileContactTypeResponses[gPlayerPickupSelector][1],
                                   gCollisionTileContactTypeResponses[gPlayerPickupSelector][2]);
                    }
                GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(&effectObject));
            }
        } else {
            if (gPlayerCollisionType != 0) {
                if ((gPlayerCollisionType < 10) && (player->gob_flashTime != 0)) {
                    savedPlayerValue = player->gob_xScale;
                    contactValue = player->gob_state * 4;
                    savedPlayerAnimationSlot = player->gob_currentFrameGroup;
                    savedPlayerFrameSlot = player->gob_currentFrameIndex;
                    if ((gex::byte_offset_ref<unsigned int>((char *)&kPlayerMotionStateFlags + contactValue) &
                         0xf0000000) == 0x10000000) {
                        player->gob_xScale = 0;
                    }
                    player->gob_currentFrameGroup = gCollisionTileContactObjectPointers[player->gob_state];
                    player->gob_currentFrameIndex = 0;
                    player->set_load_data(gScriptCurrentGlob);
                    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(player));
                    player->set_load_data(previousLoadData);
                    player->gob_xScale = savedPlayerValue;
                    player->gob_currentFrameGroup = savedPlayerAnimationSlot;
                    player->gob_currentFrameIndex = savedPlayerFrameSlot;
                }
            }
        }
    }
    if (gPlayerCollisionType == 0 || gPlayerLethalContactPending != 0) {
        if ((gGameWorldFreezeCount == 0) && (player->gob_flashTime != 0)) {
            player->gob_flashTime = player->gob_flashTime - 1;
        }
        savedPlayerValue = gCollisionTileContourOffsets[player->gob_flashTime & 3];
        player->gob_rect = static_cast<uint32_t>(savedPlayerValue);
        if (gPlayerPlayerFaceActionsDamageStateFlag != 0) {
            savedPlayerFlagsOrX = player->gob_xpos;
            contactValue = player->gob_ypos;
            player->gob_ypos = contactValue + 0x40000;
            player->gob_rect = 0x810081u;
            GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(player));
            player->gob_xpos = savedPlayerFlagsOrX;
            player->gob_ypos = contactValue;
            player->gob_rect = static_cast<uint32_t>(savedPlayerValue);
        }
        if ((gPlayerCollisionResponsePending != 0) && (gPlayerSwallowedObjectPending == 0)) {
            gPlayerTileContactAnimationPhase = gPlayerTileContactAnimationPhase + 1;
            directionIndex =
                gex::byte_offset_ref<unsigned int>((char *)&kPlayerMotionStateFlags + player->gob_state * 4) >> 0x1c;
            if (2 < gPlayerTileContactAnimationPhase) {
                gPlayerTileContactAnimationPhase = 0;
            }
            effectObject = *player;
            effectObject.set_load_data(gScriptCurrentGlob);
            effectFrameGroup = 0x24;
            effectFrameIndex = gPlayerTileContactAnimationPhase;
            effectRect = read_i32_le(gCollisionTileContactDirectionTable + gPlayerTileContactEffectIndex * 4);
            effectObject.set_plut(nullptr);
            contactValue = CLD_ComputeAngleEdges(player, &platformEdges);
            if (contactValue != 0) {
                effectX = (platformRight + platformLeft) >> 1;
                effectY = (platformBottom + platformTop) >> 1;
            } else {
                int xOffset =
                    gex::byte_offset_ref<int>((char *)&gCollisionTileContactHorizontalOffsets + directionIndex * 0x10);
                int yOffset =
                    gex::byte_offset_ref<int>((char *)&gCollisionTileContactVerticalOffsets + directionIndex * 0x10);
                effectX = effectX - xOffset;
                effectY = effectY - yOffset;
            }
            effectXScale =
                (gex::byte_offset_ref<int>((char *)&gCollisionTileContactHorizontalFrames + directionIndex * 0x10) >>
                 8) *
                (effectXScale >> 8);
            effectYScale =
                (gex::byte_offset_ref<int>((char *)&gCollisionTileContactVerticalFrames + directionIndex * 0x10) >> 8) *
                (effectYScale >> 8);
            if (directionIndex == 1) {
                effectAngle = 0;
            }
            GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(&effectObject));
        }
        player->set_plut(nullptr);
        if ((gCurrentLevelIsBonus == 0) && (gPlayerTileCollisionPending != 0)) {
            savedPlayerValue = player->gob_xpos;
            savedYpos = player->gob_ypos;
            shouldFlashPlayer = 0;
            savedFlashRect = player->gob_rect;
            contactValue = savedYpos;
            savedPlayerY = savedYpos;
            if (gPlayerTileContactType >= 0 && gPlayerTileContactType <= 3) {
                contactValue = 0;
                savedPlayerY = 1;
            }
            if (contactValue != 0) {
                if (static_cast<unsigned int>(gCollisionTileResetContactResponses[gPlayerCollisionResetPending]) ==
                    0x80000000u) {
                    gPlayerCollisionResetPending = 0;
                }
                player->gob_xpos = player->gob_xpos + gCollisionTileResetContactResponses[gPlayerCollisionResetPending];
                gPlayerCollisionResetPending = gPlayerCollisionResetPending + 1;
                player->gob_ypos = player->gob_ypos + gCollisionTileResetContactResponses[gPlayerCollisionResetPending];
                gPlayerCollisionResetPending = gPlayerCollisionResetPending + 1;
            }
            if (savedPlayerY != 0) {
                GXObFrame *playerFrame = GOB_GetCurrentFrameWithDefault(player);
                if (playerFrame != nullptr && playerFrame->extras != nullptr && playerFrame->extras[0] != nullptr) {
                    switch (gPlayerTileContactType) {
                    case 0:
                    case 2:
                    case 3:
                        directionIndex = gex::load_native_u16(gCollisionEffectPalettePointers[gPlayerTileContactType] +
                                                              gPlayerCollisionRecoveryPending * 2 + 4);
                        if (directionIndex == 0xffff) {
                            gPlayerCollisionRecoveryPending = 0;
                        }
                        if (directionIndex == 0xffff || directionIndex == 0) {
                            directionIndex =
                                gex::load_native_u16(gCollisionEffectPalettePointers[gPlayerTileContactType] + 6);
                        }
                        sourcePalette = playerFrame->extras[0]->palette;
                        gex::write_archive_word(reinterpret_cast<unsigned char *>(&gPlayerTintPalette.header),
                                                gex::archive_word(sourcePalette - 4) | 0xffffff00u);
                        contactValue = 0x100;
                        destinationPalette = gPlayerTintPalette.entries;
                        do {
                            paletteEntry = gex::archive_half(sourcePalette);
                            sourcePalette += 2;
                            contactValue = contactValue + -1;
                            *destinationPalette =
                                ((paletteEntry & 0x7bde) >> 1) + ((directionIndex >> 1 & 0x3def) | 0x8000);
                            destinationPalette = destinationPalette + 1;
                        } while (contactValue != 0);
                        gPlayerTintPalette.entries[0] = 0;
                        break;
                    case 1:
                        if (player->gob_currentFrameIndex >= 0) {
                            paletteColor =
                                gex::load_native_u16(gCollisionEffectPalettePointers[gPlayerTileContactType] +
                                                     gPlayerCollisionRecoveryPending * 2 + 4);
                            if (paletteColor == 0xffff) {
                                gPlayerCollisionRecoveryPending = 0;
                            }
                            if (paletteColor == 0xffff || paletteColor == 0) {
                                paletteColor =
                                    gex::load_native_u16(gCollisionEffectPalettePointers[gPlayerTileContactType] + 6);
                            }
                            destinationPalette = gPlayerTintPalette.entries;
                            sourcePalette = playerFrame->extras[0]->palette;
                            paletteHeader = gex::archive_word(sourcePalette - 4) | 0xffffff00u;
                            gex::write_archive_word(reinterpret_cast<unsigned char *>(&gPlayerTintPalette.header),
                                                    paletteHeader);
                            if ((unsigned char)paletteHeader == 0) {
                                contactValue = 0x20;
                                do {
                                    *destinationPalette = gex::archive_half(sourcePalette);
                                    sourcePalette += 2;
                                    destinationPalette = destinationPalette + 1;
                                    contactValue = contactValue + -1;
                                } while (contactValue != 0);
                            } else {
                                contactValue = 0x100;
                                do {
                                    *destinationPalette = gex::archive_half(sourcePalette);
                                    sourcePalette += 2;
                                    destinationPalette = destinationPalette + 1;
                                    contactValue = contactValue + -1;
                                } while (contactValue != 0);
                                paletteEntries = (unsigned short *)((char *)gPlayerTintPalette.entries +
                                                                    gPlayerCollisionResetPending * 8 + 2);
                                for (contactValue = 0; contactValue < 15; contactValue = contactValue + 1) {
                                    paletteEntries[contactValue] = (unsigned short)paletteColor;
                                }
                                gPlayerCollisionResetPending = gPlayerCollisionResetPending + 1;
                                gPlayerCollisionResetPending = gPlayerCollisionResetPending & 0x1f;
                            }
                        }
                    }
                    player->set_plut(gPlayerTintPalette.entries);
                }
                gPlayerCollisionRecoveryPending = gPlayerCollisionRecoveryPending + 1;
            } else {
                player->set_plut(gCollisionEffectPalettePointers[gPlayerTileContactType] + 4);
            }
            GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(player));
            player->gob_xpos = savedPlayerValue;
            player->gob_ypos = savedYpos;
            player->set_plut(nullptr);
            player->gob_rect = savedFlashRect;
        }
        if (gPlayerPlayerStartStandingJumpState != 0) {
            gCollisionCollisionTileResolutionLethalContactsStateFlag =
                gCollisionCollisionTileResolutionLethalContactsStateFlag + -1;
            if (gCollisionCollisionTileResolutionLethalContactsStateFlag <= 0) {
                contactValue = UTL_ReallyRandom(2);
                gCollisionCollisionTileResolutionLethalContactsStateFlag = contactValue + 2;
                spawnedEffect = GOB_AddObject(
                    0x5c, ((-(unsigned int)((UTL_ReallyRandom32() & 1) == 0) & 0x80000) - 0x40000) + player->gob_xpos,
                    player->gob_ypos, gScriptCurrentGlob);
                if (spawnedEffect != nullptr) {
                    spawnedEffect->gob_flags = spawnedEffect->gob_flags | 0xc000;
                    spawnedEffect->gob_maxxVel = 0x7fff0000;
                    contactValue = UTL_ReallyRandom(6);
                    spawnedEffect->gob_xVel = (3 - contactValue) * 0x10000 >> 1;
                    spawnedEffect->gob_maxyVel = 0x7fff0000;
                    contactValue = UTL_ReallyRandom(0x20000);
                    spawnedEffect->gob_yVel = -contactValue;
                    spawnedEffect->gob_yAccl = 0x1000;
                    spawnedEffect->gob_currentFrameGroup = 0x22;
                    spawnedEffect->gob_work0 = 6;
                    spawnedEffect->gob_state = 0x30;
                    GOB_PutObjectBehindObject(spawnedEffect, player);
                }
            }
            shouldFlashPlayer = 1;
        }
        if (gPlayerCollisionTileResolutionLethalContactsState != 0) {
            if ((gGameFrameCounter & 7) == 0) {
                snd_play_object_sound_default(reinterpret_cast<void **>(player), 0x74);
            }
            contactValue = gPlayerCollisionResponseIndex - gPlayerKnockbackProgress;
            if (contactValue < 0) {
                contactValue = contactValue + 8;
            }
            savedTrailX = player->gob_xpos;
            savedRect = player->gob_rect;
            savedPlayerY = player->gob_ypos;
            savedPlayerValue = player->gob_flags;
            savedPlayerFlagsOrX = player->gob_removeRadius;
            savedPlayerXScale = player->gob_xScale;
            savedPlayerYScale = player->gob_yScale;
            savedPlayerAnimationSlot = player->gob_currentFrameIndex;
            savedPlayerFrameSlot = player->gob_currentFrameGroup;
            const int savedLastDrawX = player->gob_lastDrawX;
            const int savedLastDrawY = player->gob_lastDrawY;
            contactIteration = 0;
            VFX_Play(0x4c);
            if (0 < gPlayerKnockbackProgress) {
                do {
                    player->gob_xpos = gPlayerCollisionRecoveryByType[contactValue];
                    player->gob_ypos = gPlayerTileImpactResponseByType[contactValue];
                    player->gob_lastDrawX = player->gob_xpos;
                    player->gob_lastDrawY = player->gob_ypos;
                    player->gob_rect =
                        static_cast<uint32_t>(read_i32_le(gCollisionTileContactHandlerTable + contactIteration * 4));
                    player->gob_xScale = gPlayerCollisionResponseRightBySurface[contactValue];
                    player->set_load_data(gPlayerCollisionObjectCandidates[contactValue]);
                    if (gCollisionTileContactDamageEnabled != 0) {
                        player->gob_flags = gPlayerContactEffectByType[contactValue];
                        player->gob_currentFrameIndex = gPlayerCollisionResponseGroundBySurface[contactValue];
                        player->gob_currentFrameGroup = gPlayerLethalContactResponseByType[contactValue];
                    }
                    contactValue = contactValue + 1;
                    if (contactValue == 8) {
                        contactValue = 0;
                    }
                    contactIteration = contactIteration + 1;
                    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(player));
                } while (contactIteration < gPlayerKnockbackProgress);
            }
            player->gob_xpos = savedTrailX;
            player->gob_ypos = savedPlayerY;
            player->gob_lastDrawX = savedLastDrawX;
            player->gob_lastDrawY = savedLastDrawY;
            player->gob_flags = savedPlayerValue;
            player->gob_rect = savedRect;
            player->gob_xScale = savedPlayerXScale;
            player->gob_yScale = savedPlayerYScale;
            player->gob_removeRadius = savedPlayerFlagsOrX;
            player->gob_currentFrameIndex = savedPlayerAnimationSlot;
            player->gob_currentFrameGroup = savedPlayerFrameSlot;
            player->set_load_data(previousLoadData);
            contactValue = gPlayerCollisionResponseIndex;
            gPlayerCollisionRecoveryCountdown = gPlayerCollisionRecoveryCountdown + -1;
            if (gPlayerCollisionRecoveryCountdown <= 0) {
                gPlayerCollisionRecoveryCountdown = static_cast<int>(gCollisionTilePlayerStateBackup[0]);
                contactIteration = gCollisionTileResetContactResponses[(gGameFrameCounter & 0xe) + 1];
                gPlayerCollisionRecoveryByType[gPlayerCollisionResponseIndex] =
                    gCollisionTileResetContactResponses[gGameFrameCounter & 0xe] + savedTrailX;
                gPlayerTileImpactResponseByType[contactValue] = contactIteration + savedPlayerY;
                gPlayerContactEffectByType[contactValue] = savedPlayerValue;
                gPlayerCollisionResponseGroundBySurface[contactValue] = savedPlayerAnimationSlot;
                gPlayerLethalContactResponseByType[contactValue] = savedPlayerFrameSlot;
                gPlayerCollisionResponseIndex = gPlayerCollisionResponseIndex + 1;
                gPlayerCollisionResponseRightBySurface[contactValue] = savedPlayerXScale;
                gPlayerCollisionResponseLeftBySurface[contactValue] = savedPlayerYScale;
                gPlayerCollisionResponseCeilingBySurface[contactValue] = savedPlayerFlagsOrX;
                gPlayerCollisionObjectCandidates[contactValue] = previousLoadData;
                if (gPlayerCollisionResponseIndex == 8) {
                    gPlayerCollisionResponseIndex = 0;
                }
                if (gPlayerKnockbackProgress < 8) {
                    gPlayerKnockbackProgress = gPlayerKnockbackProgress + 1;
                }
            }
            gPlayerLethalContactRecoveryFrames = gPlayerLethalContactRecoveryFrames + -1;
            if (gPlayerLethalContactRecoveryFrames < 0) {
                gPlayerCollisionTileResolutionLethalContactsState = 0;
            } else if (gPlayerLethalContactRecoveryFrames < 0x5a) {
                int trailCount = gPlayerLethalContactRecoveryFrames / 10;
                if (trailCount >= 8)
                    trailCount = 8;
                gPlayerKnockbackProgress = trailCount;
            }
        }
        if (shouldFlashPlayer) {
            GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(player));
        }
        if ((gPlayerCollisionResponsePending != 0) && (gPlayerSwallowedObjectPending == 0)) {
            if ((gGameFrameCounter & 3) == 0) {
                snd_play_object_sound_default(reinterpret_cast<void **>(player), 0x7a);
            }
            directionIndex =
                gex::byte_offset_ref<unsigned int>((char *)&kPlayerMotionStateFlags + player->gob_state * 4) >> 0x1c;
            effectObject = *player;
            effectObject.set_load_data(gScriptCurrentGlob);
            effectFrameGroup = 0x23;
            effectFrameIndex = gPlayerTileContactAnimationPhase;
            effectRect = read_i32_le(gCollisionTileContactDirectionTable + gPlayerTileContactEffectIndex * 4);
            effectObject.set_plut(nullptr);
            contactValue = CLD_ComputeAngleEdges(player, &platformEdges);
            if (contactValue != 0) {
                effectX = (platformRight + platformLeft) >> 1;
                effectY = (platformBottom + platformTop) >> 1;
            } else {
                int xOffset =
                    gex::byte_offset_ref<int>((char *)&gCollisionTileContactHorizontalOffsets + directionIndex * 0x10);
                int yOffset =
                    gex::byte_offset_ref<int>((char *)&gCollisionTileContactVerticalOffsets + directionIndex * 0x10);
                effectX = effectX - xOffset;
                effectY = effectY - yOffset;
            }
            effectXScale =
                (gex::byte_offset_ref<int>((char *)&gCollisionTileContactHorizontalFrames + directionIndex * 0x10) >>
                 8) *
                (effectXScale >> 8);
            effectYScale =
                (gex::byte_offset_ref<int>((char *)&gCollisionTileContactVerticalFrames + directionIndex * 0x10) >> 8) *
                (effectYScale >> 8);
            if (directionIndex == 1) {
                effectAngle = 0;
            }
            GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(&effectObject));
            if (gGameWorldFreezeCount == 0) {
                gPlayerDamageGraceCountdown = gPlayerDamageGraceCountdown + -1;
            }
            if (gPlayerDamageGraceCountdown == 0) {
                gPlayerDamageGraceCountdown = 8;
                gPlayerTileContactEffectIndex = gPlayerTileContactEffectIndex + 1;
                if (read_i32_le(gCollisionTileContactDirectionTable + gPlayerTileContactEffectIndex * 4) == 0) {
                    gPlayerCollisionResponsePending = 0;
                }
            }
        }
    }
    if (gGameWorldFreezeCount != 0) {
        if (gPlayerLethalContactPending != 0) {
            effectObject = *player;
            effectObject.set_load_data(gScriptCurrentGlob);
            effectFrameGroup = 0x16;
            contactOffset = gPlayerPickupContactPending * 8;
            effectFrameIndex =
                gex::byte_offset_ref<int>((char *)&gCollisionTileContactHorizontalBounds + contactOffset);
            effectXScale = gex::byte_offset_ref<int>((char *)&gCollisionTileContactVerticalBounds + contactOffset);
            effectYScale = effectXScale;
            effectObject.set_plut(gPlayerDamagePalette.entries);
            effectRect = gCollisionTileContactAlternateOffset;
            effectY =
                effectY -
                (gex::byte_offset_ref<int>((char *)&gCollisionTileContactFrameOffsets + player->gob_state * 4) == 0
                     ? 0x180000
                     : 0);
            if (GXObFrame *frame16 = GOB_GetCurrentFrame(&effectObject))
                if (frame16->extras != nullptr) {
                    AdjustPlut(reinterpret_cast<unsigned short *>((*frame16->extras)->palette),
                               (unsigned short *)gPlayerDamagePalette.entries,
                               gCollisionTileContactTypeResponses[gPlayerPickupSelector][0],
                               gCollisionTileContactTypeResponses[gPlayerPickupSelector][1],
                               gCollisionTileContactTypeResponses[gPlayerPickupSelector][2]);
                }
            GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(&effectObject));
            gPlayerCollisionGraceFrames = gPlayerCollisionGraceFrames + -1;
            if (gPlayerCollisionGraceFrames <= 0) {
                gPlayerCollisionGraceFrames = gPlayerBubbleDriftVelocity;
                gPlayerPickupContactPending = gPlayerPickupContactPending + 1;
                return;
            }
        } else {
            if ((player->gob_flashTime != 0) && (gPlayerCollisionType >= 10)) {
                GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(player));
            }
        }
    }
    return;
}

// --- collision_push_object_below_tile ---
extern "C" {
void collision_push_object_below_tile(GXObject *object, AngleEdges *source) {
    object->gob_ypos += 0x200000 - ((unsigned int)source->top & 0x1fffff);
}
}

// --- collision_record_motion_probe_hit ---
// The callback at 00431820 sets the gameplay flag and reports zero.
// inventory entry for this address.

extern "C" int collision_record_motion_probe_hit(GXObject *, unsigned char *) {
    gCollisionSolidTileFound = 1;
    return 0;
}

// --- collision_resolve_ceiling ---
extern "C" {
int collision_resolve_ceiling(GXObject *gob, unsigned char *block) {
    (void)block;
    if (gob != gPlayerObject)
        return collision_resolve_ceiling_for_object(gob);
    gob->gob_ypos += 0x1fffff - (gob->gob_extra180[2] & 0x1fffff);
    gob->gob_bottomEdge = (gob->gob_extra180[2] & 0xffe00000) + 0x1fffff;
    if (gob->gob_topEdge)
        collision_kill_player_if_colliding_object(0, gob);
    return 1;
}
}

// --- collision_resolve_floor_for_object ---
extern "C" {

int collision_resolve_floor_for_object(GXObject *gob, unsigned short *block) {
    unsigned int id;
    unsigned int xoffset;
    int yoffset;
    int height;
    id = gex::archive_half(reinterpret_cast<const unsigned char *>(block) + 2);
    xoffset = gob->gob_extra180[1] & 0x1fffff;
    yoffset = gob->gob_extra180[2] & 0x1fffff;
    if (!(id & 0xfff)) {
        gob->gob_ypos -= yoffset + 1;
        gob->gob_topEdge = (gob->gob_extra180[2] & 0xffe00000) - 1;
        if (gob->gob_bottomEdge)
            collision_kill_player_if_colliding_object(0, gob);
        return 1;
    }
    height = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), id, xoffset);
    if (height && height - 0x10000 <= yoffset) {
        gob->gob_ypos += height - yoffset;
        gob->gob_topEdge = (gob->gob_extra180[2] & 0xffe00000) + height;
        if (gob->gob_bottomEdge)
            collision_kill_player_if_colliding_object(0, gob);
        return 1;
    }
    return 0;
}
}
