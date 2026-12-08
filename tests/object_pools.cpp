#include "gex/game/object.h"
#include "gex/game/level_api.h"
#include "gex/game/input_api.h"
#include "gex/game/path_cursor.h"
#include "gex/engine/native_lists.h"
#include "gex/engine/glob_runtime.h"
#include "gex/game/encounter_scripts.h"
#include "gex/engine/block_requests.h"
#include "gex/game/level_blocks.h"
#include "gex/game/object_intro.h"
#include "gex/game/object_storage.h"
#include "gex/engine/parallax.h"
#include "gex/engine/script_native.h"
#include "gex/engine/script_images.h"
#include "gex/engine/render_api.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>

// Retail byte offsets map to canonical int32 slots. Offsets >= 0x68 are script scalar
// slots (slot = (offset - 0x68) / 4); the few named int fields and the 0x1f0..0x1fc
// scratch words used by these tests are mapped explicitly.
int32_t &scalar_at(GXObject &object, unsigned retailOffset) {
    switch (retailOffset) {
    case 0x08:
        return object.gob_type;
    case 0x50:
        return object.gob_currentFrameGroup;
    case 0x54:
        return object.gob_currentFrameIndex;
    case 0x1f0:
        return object.gob_extra118[0];
    case 0x1f4:
        return object.gob_extra118[1];
    case 0x1f8:
        return object.gob_extra118[2];
    case 0x1fc:
        return object.gob_extra118[3];
    default:
        return *object.scalar_field_ptr(static_cast<int>((retailOffset - 0x68) / 4));
    }
}

// Legacy int-array index N addressed retail byte offset 4 * N.
int32_t &word_at(GXObject &object, unsigned wordIndex) {
    return scalar_at(object, wordIndex * 4);
}

#ifdef GEX_HAS_RESULTS_UI
struct VoiceAnim {
    int group, limit, value, step;
};
#endif

extern "C" {
void encounter_event_controller_init(GXObject *, int);
extern GXObject *gPlayerObject;
extern int gObjectPalWaitFadeStateFlag;
void GOB_InitObjects();
void object_4_init(void *, int);
void ParaContainerDraw(const unsigned char *);
void PAR_ClearParallaxs();
extern int gLevelM1EnterLevelStateFlagSlot3, gLevelM1PlayLevelStateFlagSlot2;
void MapPlayerDoIt(void *);
void map_choose_shortest_turn_direction(void *);
void EnemyInitPath(GXObject *);
void map_step_player_along_motion_path(GXObject *, int);
void MapPlayerDraw(void *);
extern int gLevelTransitionProxyCoordinates[9][2], gLevelMapPlayerInitializationDone;
void CLD_InitCollides();
void CLD_ProcessCollisions();
void player_clear_face_crawl_support_samples();
int player_count_face_crawl_support_samples();
extern unsigned char gPlayerPlayerAirborneFaceCrawlTable[4], gPlayerPlayerAirborneFaceCrawlTableSlot2[4],
    gPlayerPlayerAirborneFaceCrawlTableSlot3[4], gPlayerPlayerAirborneFaceCrawlTableSlot4[4];
#ifdef GEX_HAS_ENCOUNTER_MOTION
void player_contact_orb_clid(GXObject *, int *);
extern int gPlayerOb271StateFlag, gPlayerOb271StateFlagSlot3, gPlayerPlayerFaceActionsDamageStateFlagSlot2,
    gObjectOb271Pointer, gObject271ContactXPosition, gPlayerOb271StateFlagSlot2;
void object_287_init(GXObject *);
void object_287_update();
int object_315_lookup_heading_for_grid_offset(int, int);
int turtle_boss_lookup_heading_with_quarter_turn(int, int);
void turtle_boss_choose_attack_from_player_offset(int *);
int turtle_boss_move_head_toward_target_along_curve(GXObject *);
extern GXObject *gPlayerObject;
extern int gTurtleBossAttackCurveType, gTurtleBossAttackOffsetX, gTurtleBossAttackOffsetY, gTurtleBossTargetSector,
    gTurtleBossAttackSelectionTick;
extern void *gObjectBossPointer;
extern int gObject287ParticleActive[64], gObject287ParticleX[64], gObject287ParticleY[64];
extern int gObject287ParticleVelocityX[64], gObject287ParticleVelocityY[64];
#endif
void object_305_init();
extern int gObject305FrameCount, gObject305SoundScheduleIndex, gObject305SoundScheduleFrames[4];
extern volatile int gCameraXPosition, gCameraYPosition;
void player_commit_pending_swallow();
void player_push_pending_contact_to_history();
void player_process_caught_object();
void player_clear_tongue_lash_flag();
extern void *current_rider_object;
extern int gPlayerPlayerStateFlag, gPlayerPendingContactHudIcon, gPlayerPickupSelector;
extern int gPlayerSwallowedObjectPending, gPlayerPickupContactPending, gPlayerLethalContactPending,
    gCollisionCollisionTileResolutionLethalContactsCounter, gGameWorldFreezeCount;
unsigned char *SCRIPT_ClearMidPoint(unsigned char *, void *);
unsigned char *SCRIPT_InitObject(unsigned char *, void *);
unsigned char *SCRIPT_SetCollisionType(unsigned char *, void *);
unsigned char *SCRIPT_AdjustPlut(unsigned char *, void *);
#ifdef GEX_HAS_STATE_NAMES
void InitPlayerComeOutTube(GXObject *);
void InitPlayerPlatSideGetup(GXObject *);
void InitPlayerOutside90Trans(GXObject *);
extern int gDebugVar;
#endif
#if defined(GEX_HAS_STATE_NAMES) || defined(GEX_HAS_RESULTS_UI)
extern void *gScriptCurrentGlob;
#endif
#ifdef GEX_HAS_RESULTS_UI
void main_menu_object_controller_init(GXObject *);
void main_menu_object_controller_draw(GXObject *);
void GOB_UpdateWorkState(GXObject *);
extern VoiceAnim gResultsVoiceAnimations[6];
extern int gLevelLoadedObjectListEnd, gLevelMainStateFlag, gLevelTransitionRequested;
extern int gLevelMusicState, gMusicEnabled, gObjectOb212VoiceAnimationTimer;
extern unsigned char gObjectTitleMusicPreviewPending;
#endif
#ifdef GEX_HAS_TITLE_DATA
unsigned char *SCRIPT_PrintWithFont(unsigned char *, void *);
#endif
extern int gTransitionLevelId;
void CLD_AddObjectCollision(GXObject *, int *, int *, int *);
extern int gCollisionQueryCount;
extern void *gPlayerPlayerMotionLevelUpdatesPointer, *platform_support_object;
void GOB_RemoveObject(void *);
void GOB_FreeRemovedObjects();
void MEM_DeInit();
void free_memory(void *);
extern int gArchiveFreeMemoryMarker;
extern int gScriptObiIntroduceAllImmediateStateFlag;
void InitPlayer();
extern unsigned char gLevelStartDoorFlags[144];
extern unsigned int object256_draw_palette_table[6];
extern int gPlayerHitPointCount, gPlayerMaxHitPoints, gPlayerExtraLifeCount;
extern int gCollectibleFlyCount, gPlayerCollisionTileResolutionLethalContactsState;
extern int gEatenObjectQueue[3];
extern int live_object_count, gGameFrameCounter;
extern void (*gLevelObjectUpdateCallback)(GXObject *);
extern void (*gLevelObjectDrawCallback)(GXObject *);
extern unsigned char gLevelRemoteCollectionFlags[0x90], gLevelRemoteDiscoveryFlags[0x90];
int GetRemoteStatus(unsigned);
unsigned int map_pop_pending_remote_reward();
void AdjustPlut(void *, void *, int, int, int);
void RezzifyPLUT(unsigned short *);
extern int gPlayerPaletteConversionFrame;
struct PlayerEffectPalette {
    unsigned int header;
    unsigned short entries[256];
};
extern PlayerEffectPalette gPlayerDamagePalette, gPlayerPowerupPalette;
extern int gPlayerDamageEffectBurstsRemaining;
#ifdef GEX_HAS_PLAYER_EFFECTS
extern int gCollisionTileContactTypeResponses[10][3];
extern void *gPlayerLevelResourcePointers[4], *gPlayerEffectResourcePointers[3], *gPlayerBubbleGlob, *gSplashGlob;
void level_clear_breakable_help_and_bubble_resources();
void player_effect_resource_loader_init(GXObject *);
#endif
int crt_generate_rand();
int crt_generate_rand();
void RezInit();
void orbiting_effect_particles_do_it();
void object_315_reset_segment_motion(int, int);
void object_315_record_segment_motion_history(void *);
extern void *gBossDiveObjectSlots[8];
extern int gObject307SegmentCoordinates[8][4], gObject307SegmentMotionTable[8][4],
    object_behavior_parameter_table[8][3];
extern int *gObject258TrackedEffectObjects[6];
extern void *gObjectOb258PointerSlot2;
extern int gObject258EffectActive, gObject258EffectPhase, gObject258EffectInitialized, gObject258EffectYPosition,
    gObjectOb261SwingAngle;
extern unsigned int gRandomStateSecondary;
extern volatile int gRezInitializationFrame;
extern RezNoisePalette gRezNoisePalette;
#ifdef GEX_HAS_VOICE_SITUATIONS
void VSIT_PlayVoiceSituation(int);
unsigned char *SCRIPT_ForceVoiceSituation(unsigned char *, void *);
void VSIT_UnforceVoiceSituation();
extern int gVoiceQueueStorage[65], gNumPlayingVoices, gAudioVoiceSituationHistoryCount;
#endif
void bobbing_scene_decoration_init(GXObject *);
extern "C" void *gScriptObjectToPlaceBehind;
extern int gScriptMathOperandA;
extern unsigned char gScriptMathLessThanFlag, gScriptMathOverflowFlag, gScriptMathZeroFlag, gScriptMathNegativeFlag;
unsigned char *SCRIPT_GetFieldFromParent(unsigned char *, void *);
unsigned char *SCRIPT_AddWorkField(unsigned char *, void *);
unsigned char *SCRIPT_SetFrameIndex(unsigned char *, void *);
unsigned char *GOB_RunScript(GXObject *, EncounterScript *, unsigned char *);
#ifdef GEX_HAS_SCRIPT_TABLES
unsigned char *SCRIPT_GetGlobalArrayValue(unsigned char *, void *);
#endif
extern unsigned int gGameRandomGeneratorSeed;
GXObject *GOB_FindWithWork0(int, int);
void score_set_zero_padded_display_value(int, int);
void object_233_init();
int camera_project_depth_scaled_x(int, unsigned);
int camera_project_depth_scaled_y(int, unsigned);
extern unsigned int gObject233CameraDepthScaleHistory[16];
void gex_mark_bonus_level_visited(int);
extern volatile int gBonusLevelState[7];
#ifdef GEX_HAS_PLAYER_STATES
extern GXObject *gPlayerObject;
extern int gAudioVoiceEffectsPlaybackEnabled, gCurrentLevelIsBonus, gCameraHorizontalScrollOffset,
    gPlayerBonusLevelDamageOccurred;
extern int gPlayerVoicePlaybackDelay, gPlayerCollisionType;
void collision_handle_damaging_nonsolid_tile(void **, void **);
void collision_handle_lethal_nonsolid_tile(void **, void **);
int camera_get_player_facing_index();
void CAMERA_UpdateFollow();
extern int gCameraLevelIntroEnabled, gObject259CameraScrollOffset, gCameraPlayerVerticalOffset,
    gCameraBarrierHorizontalCrossing, gCameraBarrierVerticalCrossing;
#endif
}

namespace {

bool test_face_crawl_support_samples() {
    gPlayerPlayerAirborneFaceCrawlTable[0] = 1;
    gPlayerPlayerAirborneFaceCrawlTableSlot2[1] = 1;
    gPlayerPlayerAirborneFaceCrawlTableSlot3[2] = 1;
    gPlayerPlayerAirborneFaceCrawlTableSlot4[0] = gPlayerPlayerAirborneFaceCrawlTableSlot4[3] = 1;
    const bool counted = player_count_face_crawl_support_samples() == 5;
    player_clear_face_crawl_support_samples();
    const bool cleared = player_count_face_crawl_support_samples() == 0;
    if (!counted || !cleared)
        std::fputs("recovered crawl support did not count and clear all four sides\n", stderr);
    return counted && cleared;
}

bool test_pending_remote_order() {
    unsigned int saved[6];
    std::copy_n(object256_draw_palette_table, 6, saved);
    std::fill_n(object256_draw_palette_table, 6, 4u);
    object256_draw_palette_table[0] = 3;
    object256_draw_palette_table[5] = 0x502;
    const bool ordered = map_pop_pending_remote_reward() == 0x502 && map_pop_pending_remote_reward() == 3 &&
                         map_pop_pending_remote_reward() == 4;
    std::copy_n(saved, 6, object256_draw_palette_table);
    if (!ordered)
        std::fputs("recovered reward scan did not prefer a new remote over the pending replay\n", stderr);
    return ordered;
}

bool test_object_271_contact_offset() {
#ifdef GEX_HAS_ENCOUNTER_MOTION
    GXObject object{};
    int hitBox = 8;
    object.gob_currentFrameIndex = 17;
    object.gob_xpos = 0x300000;
    object.gob_ypos = 0x400000;
    object.gob_work1 = 1;
    object.gob_work2 = 3;
    object.set_hit_box(&hitBox);
    int contact = 1;
    player_contact_orb_clid(&object, &contact);
    const bool ok = gPlayerOb271StateFlag == 1 && gPlayerOb271StateFlagSlot3 == 0 &&
                    gPlayerPlayerFaceActionsDamageStateFlagSlot2 == 1 && gObjectOb271Pointer == 3 &&
                    gObject271ContactXPosition == 0x300000 && gPlayerOb271StateFlagSlot2 == 0x2c0000 &&
                    object.gob_currentFrameIndex == 17;
    gPlayerOb271StateFlag = gPlayerPlayerFaceActionsDamageStateFlagSlot2 = gObjectOb271Pointer =
        gObject271ContactXPosition = gPlayerOb271StateFlagSlot2 = 0;
    if (!ok)
        std::fputs("recovered object 271 contact differs from retail offset or frame restore\n", stderr);
    return ok;
#else
    return true;
#endif
}

bool test_encounter_effect_storage() {
    gObject305FrameCount = 99;
    gObject305SoundScheduleIndex = 3;
    std::fill_n(gObject305SoundScheduleFrames, 4, 17);
    object_305_init();
    const bool scheduleReset =
        !gObject305FrameCount && !gObject305SoundScheduleIndex &&
        std::all_of(std::begin(gObject305SoundScheduleFrames), std::end(gObject305SoundScheduleFrames),
                    [](int frame) { return frame == 0; });
    bool particlesAdvanced = true;
    bool turtleLookupsMatch = true;
#ifdef GEX_HAS_ENCOUNTER_MOTION
    turtleLookupsMatch = object_315_lookup_heading_for_grid_offset(0, 0) == 0 &&
                         object_315_lookup_heading_for_grid_offset(-8, -8) == (362 << 16) &&
                         object_315_lookup_heading_for_grid_offset(8, 8) == (362 << 16) &&
                         turtle_boss_lookup_heading_with_quarter_turn(0, 0) == (64 << 16) &&
                         turtle_boss_lookup_heading_with_quarter_turn(-0x80000, -0x80000) == (160 << 16) &&
                         turtle_boss_lookup_heading_with_quarter_turn(0x80000, 0x80000) == (32 << 16);
    GXObject object{};
    scalar_at(object, 0x98) = -1;
    gObject287ParticleActive[63] = 1;
    object_287_init(&object);
    const bool cleared = gObject287ParticleActive[63] == 0;
    const int x = gCameraXPosition;
    const int y = gCameraYPosition;
    gObject287ParticleActive[0] = gObject287ParticleActive[63] = 1;
    gObject287ParticleX[0] = x - 0xa0000;
    gObject287ParticleY[0] = gObject287ParticleY[63] = y;
    gObject287ParticleVelocityX[0] = -1;
    gObject287ParticleX[63] = x + 0x300000;
    gObject287ParticleVelocityX[63] = -0x120000;
    gObject287ParticleVelocityY[63] = 0x120000;
    const unsigned int oldSeed = gGameRandomGeneratorSeed;
    object_287_update();
    gGameRandomGeneratorSeed = oldSeed;
    particlesAdvanced = cleared && !gObject287ParticleActive[0] && gObject287ParticleActive[63] &&
                        gObject287ParticleX[63] == x + 0x1e0000 && gObject287ParticleY[63] == y + 0x120000;
    scalar_at(object, 0x98) = 0;
    object_287_init(&object);
#endif
    if (!scheduleReset || !particlesAdvanced)
        std::fputs("recovered encounter effects did not reset the schedule or advance particle slots\n", stderr);
    if (!turtleLookupsMatch)
        std::fputs("recovered turtle distance or heading differs from retail lookup\n", stderr);
    return scheduleReset && particlesAdvanced && turtleLookupsMatch;
}

bool test_turtle_attack_selection() {
#ifdef GEX_HAS_ENCOUNTER_MOTION
    GXObject player{}, head{}, segment{};
    auto *const previousPlayer = gPlayerObject;
    auto *const previousHead = gObjectBossPointer;
    const int previousCycle = gTurtleBossTargetSector, previousTick = gTurtleBossAttackSelectionTick;
    const int previousAttack = gTurtleBossAttackCurveType, previousX = gTurtleBossAttackOffsetX,
              previousY = gTurtleBossAttackOffsetY;
    gPlayerObject = &player;
    gObjectBossPointer = &head;
    gTurtleBossAttackSelectionTick = 0;
    player.gob_ypos = -0x300000;
    head.gob_flags = -0x7fffffff - 1;
    turtle_boss_choose_attack_from_player_offset(reinterpret_cast<int *>(&head));
    const bool above = gTurtleBossAttackCurveType == 2 && gTurtleBossAttackOffsetX == -180 * 0x10000 &&
                       gTurtleBossAttackOffsetY == -70 * 0x10000;
    gTurtleBossTargetSector = 3;
    gTurtleBossAttackSelectionTick = 3;
    turtle_boss_choose_attack_from_player_offset(reinterpret_cast<int *>(&head));
    const bool scripted = gTurtleBossAttackCurveType == 4 && gTurtleBossAttackOffsetX == 20 * 0x10000 &&
                          gTurtleBossAttackOffsetY == 100 * 0x10000;
    segment.gob_flags = 0x100000;
    segment.gob_work7 = 7;
    const bool removed = turtle_boss_move_head_toward_target_along_curve(&segment) == 1 && segment.gob_work7 == 7;
    gPlayerObject = previousPlayer;
    gObjectBossPointer = previousHead;
    gTurtleBossTargetSector = previousCycle;
    gTurtleBossAttackSelectionTick = previousTick;
    gTurtleBossAttackCurveType = previousAttack;
    gTurtleBossAttackOffsetX = previousX;
    gTurtleBossAttackOffsetY = previousY;
    if (!above || !scripted || !removed)
        std::fputs("recovered turtle attack selection or removed-segment return differs from retail\n", stderr);
    return above && scripted && removed;
#else
    return true;
#endif
}

bool test_rez_palette() {
    struct Palette {
        unsigned short tags[2];
        unsigned short entries[16];
    };
    Palette palette{{0x1234, 0}, {}};
    palette.entries[0] = 0x2468;
    palette.entries[15] = 0x1357;
    const auto old_frame = gGameFrameCounter;
    const auto old_marker = gPlayerPaletteConversionFrame;
    gGameFrameCounter = gPlayerPaletteConversionFrame;
    RezzifyPLUT(palette.entries);
    const bool initial = palette.entries[1] == 0x0421 && palette.entries[14] == 0x5ad6;

    ++gGameFrameCounter;
    RezzifyPLUT(palette.entries);
    const bool rotated = palette.entries[1] == 0x1084 && palette.entries[4] == 0x0421 && palette.entries[5] == 0x2529 &&
                         palette.entries[14] == 0x6318;
    auto same_frame = palette;
    RezzifyPLUT(palette.entries);
    const bool held = std::equal(std::begin(palette.entries), std::end(palette.entries), same_frame.entries);
    for (int i = 0; i < 3; ++i) {
        ++gGameFrameCounter;
        RezzifyPLUT(palette.entries);
    }
    gGameFrameCounter = old_frame;
    gPlayerPaletteConversionFrame = old_marker;
    const bool bounded = palette.tags[0] == 0x1234 && palette.tags[1] == 0xffff && palette.entries[0] == 0x2468 &&
                         palette.entries[15] == 0x1357;
    if (!initial || !rotated || !held || !bounded)
        std::fputs("recovered rez palette did not rotate once per frame without altering adjacent colors\n", stderr);
    return initial && rotated && held && bounded;
}

bool test_script_palette() {
    struct Palette {
        unsigned int header;
        unsigned short entries[16];
    };
    Palette source{0, {0, 0x7fff}};
    GlobExtra cel{0, 0, nullptr, reinterpret_cast<unsigned char *>(source.entries), 0};
    GlobExtra *slices[] = {&cel};
    GXObFrame frame{};
    frame.extras = slices;
    GXObFrame *frames[] = {&frame};
    GXObFrame **groups[] = {frames};
    Glob load{};
    load.gxlob_anims = groups;
    GXObject object{};
    object.set_load_data(&load);
    unsigned char script[] = {0, 0, 0, 0, 0, 0, 0, 0, 0x9c, 0xff, 0xff, 0xff};
    const bool consumed = SCRIPT_AdjustPlut(script, &object) == script + sizeof(script);
    auto *palette = reinterpret_cast<const unsigned char *>(&object.gob_extra118[0]);
    unsigned int header;
    unsigned short darkened;
    std::memcpy(&header, palette, sizeof(header));
    std::memcpy(&darkened, palette + sizeof(header) + sizeof(unsigned short), sizeof(darkened));
    const bool adjusted = object.plut() == palette + sizeof(header) && header == 0xffffff00 && darkened == 0x8000;
    if (!consumed || !adjusted)
        std::fputs("recovered script palette did not use the frame palette and signed value adjustment\n", stderr);
    return consumed && adjusted;
}

#ifdef GEX_HAS_STATE_NAMES
bool test_player_transition_initializers() {
    GXObject player{};
    const auto reset = [&player](int state) {
        return player.gob_loadData == gScriptCurrentGlob && player.gob_state == state && player.gob_leftEdge == 0 &&
               player.gob_rightEdge == 0 && player.gob_topEdge == 0 && player.gob_bottomEdge == 0;
    };
    const auto dirty_edges = [&player] {
        player.gob_leftEdge = player.gob_rightEdge = player.gob_topEdge = player.gob_bottomEdge = 0x1234;
    };
    player.gob_state = 89;
    dirty_edges();
    const auto old_debug_level = gDebugVar;
    gDebugVar = 3;
    InitPlayerComeOutTube(&player);
    gDebugVar = old_debug_level;
    const bool tube = reset(88);
    dirty_edges();
    InitPlayerPlatSideGetup(&player);
    const bool getup = reset(0x4f);
    dirty_edges();
    InitPlayerOutside90Trans(&player);
    const bool outside = reset(0x51);
    if (!tube || !getup || !outside)
        std::fputs("recovered player transition initializers did not reset the object or select the retail states\n",
                   stderr);
    return tube && getup && outside;
}
#endif

#ifdef GEX_HAS_RESULTS_UI
bool test_results_voice_animation() {
    GXObject object{};
    object.gob_currentFrameGroup = 7;
    object.gob_currentFrameIndex = 2;
    object.gob_xpos = 100 << 16;
    object.gob_ypos = 60 << 16;
    auto *gob = &object;

    VoiceAnim saved[6];
    std::copy_n(gResultsVoiceAnimations, 6, saved);
    auto *const old_glob = gScriptCurrentGlob;
    const auto old_choice = gLevelLoadedObjectListEnd;
    const auto old_mode = gLevelMainStateFlag;
    const auto old_map = gLevelTransitionRequested;
    const auto old_track = gLevelMusicState;
    const auto old_music = gMusicEnabled;
    const auto old_counter = gObjectOb212VoiceAnimationTimer;
    const auto old_intro = gObjectTitleMusicPreviewPending;
    for (auto &animation : gResultsVoiceAnimations)
        animation.value = 0x18000;
    gScriptCurrentGlob = nullptr;
    gLevelLoadedObjectListEnd = 0;
    gObjectTitleMusicPreviewPending = 1;
    main_menu_object_controller_init(gob);
    const bool reset = !object.gob_work6 && !gObjectOb212VoiceAnimationTimer && !gObjectTitleMusicPreviewPending &&
                       std::all_of(std::begin(gResultsVoiceAnimations), std::end(gResultsVoiceAnimations),
                                   [](const auto &animation) { return !animation.value; });

    auto &animation = gResultsVoiceAnimations[5];
    animation.value = 0x18000;
    object.gob_work4 = 0x12;
    GOB_UpdateWorkState(gob);
    const bool switched = object.gob_work6 == 5 && !animation.value && animation.group == 0x26;
    main_menu_object_controller_draw(gob);
    const bool advanced = animation.value == 0x8000 && gObjectOb212VoiceAnimationTimer == 1;
    animation.value = 0x98000;
    main_menu_object_controller_draw(gob);
    const bool wrapped = !animation.value && gObjectOb212VoiceAnimationTimer == 2 &&
                         object.gob_currentFrameGroup == 7 && object.gob_currentFrameIndex == 2 &&
                         object.gob_xpos == 100 << 16 && object.gob_ypos == 60 << 16;

    std::copy_n(saved, 6, gResultsVoiceAnimations);
    gScriptCurrentGlob = old_glob;
    gLevelLoadedObjectListEnd = old_choice;
    gLevelMainStateFlag = old_mode;
    gLevelTransitionRequested = old_map;
    gLevelMusicState = old_track;
    gMusicEnabled = old_music;
    gObjectOb212VoiceAnimationTimer = old_counter;
    gObjectTitleMusicPreviewPending = old_intro;
    if (!reset || !switched || !advanced || !wrapped)
        std::fputs("recovered results voice animation did not reset, advance, or wrap the retail row\n", stderr);
    return reset && switched && advanced && wrapped;
}
#endif

#ifdef GEX_HAS_TITLE_DATA
bool test_script_font() {
    GXObject object{};
    char text[] = "G";
    object.set_field_ptr(0, text);
    object.gob_currentFrameIndex = 4;
    object.gob_xpos = 0x200000;
    object.gob_ypos = 0x300000;
    object.gob_work7 = 0xa00002;
    object.gob_rect = 0x1234;
    unsigned char script[] = {0x5a, 0};
    const bool consumed = SCRIPT_PrintWithFont(script, &object) == script + sizeof(script);
    const bool ok = consumed && object.gob_work7 == 0xa00000 && object.gob_rect == 0x1234 &&
                    object.gob_currentFrameIndex == 4 && object.gob_xpos == 0x200000 && object.gob_ypos == 0x300000;
    if (!ok)
        std::fputs("recovered script font did not complete its effect and restore the object state\n", stderr);
    return ok;
}
#endif

#ifdef GEX_HAS_SCRIPT_TABLES
bool test_script_global_array() {
    GXObject object{};
    unsigned char field[] = {7};
    unsigned char bonus_table_slot[] = {74, 0};
    SCRIPT_GetFieldFromParent(field, &object);
    *object.scalar_field_ptr(field[0]) = 3;
    SCRIPT_AddWorkField(field, &object);
    const int saved = gBonusLevelState[2];
    gBonusLevelState[2] = 0x6543;
    const bool advanced = SCRIPT_GetGlobalArrayValue(bonus_table_slot, nullptr) == bonus_table_slot + 2;
    SCRIPT_SetFrameIndex(field, &object);
    gBonusLevelState[2] = saved;
    if (advanced && object.gob_currentFrameIndex == 0x6543)
        return true;
    std::fputs("recovered indexed script global does not use native bonus-level state\n", stderr);
    return false;
}
#endif

bool test_script_work_register() {
    GXObject object{}, parent{};
    unsigned char field[] = {7};
    *parent.scalar_field_ptr(field[0]) = 5;
    *object.scalar_field_ptr(field[0]) = 4;
    gScriptObjectToPlaceBehind = &parent;
    const bool read = SCRIPT_GetFieldFromParent(field, &object) == field + 1;
    const bool added = SCRIPT_AddWorkField(field, &object) == field + 1;
    const bool wrote = SCRIPT_SetFrameIndex(field, &object) == field && object.gob_currentFrameIndex == 9;
    gScriptObjectToPlaceBehind = nullptr;
    SCRIPT_GetFieldFromParent(field, &object);
    SCRIPT_SetFrameIndex(field, &object);
    if (read && added && wrote && object.gob_currentFrameIndex == -1)
        return true;
    std::fputs("recovered script opcodes do not share the work register\n", stderr);
    return false;
}

bool test_packed_script_operands() {
    constexpr unsigned char local_word_script[]{
        0x98, 0x78, 0x56, 0x34, 0x12, 0x96, 0xf7, 0xff, 0x98, 0, 0, 0, 0, 0x95, 0xef, 0xff, 0xa7, 0, 0x81,
    };
    constexpr unsigned char branch_script[]{0x85, 4, 0, 0x81, 0, 0x8f, 0x34, 0x12, 0xff, 0x80, 0x81};
    constexpr unsigned char call_script[]{
        0x8a, 8, 0, 0x8f, 0x34, 0x12, 0xff, 0x80, 0x81, 0x8a, 5, 0, 0x8b, 0, 0, 0x82, 1, 0x8b,
    };
    alignas(int) unsigned char storage[0x10042]{};
    bool ok = true;
    for (unsigned base_shift = 0; base_shift < 2; ++base_shift) {
        auto *image_base = storage + base_shift;
        gex::ScopedScriptImage scoped(image_base, sizeof(storage) - base_shift);
        for (unsigned parity = 0; parity < 2; ++parity) {
            auto *script = image_base + 32 + parity;
            auto *word = script - 5 + (parity ? 0x10000 : 0);
            std::memcpy(script, local_word_script, sizeof(local_word_script));
            EncounterScript state{};
            GXObject object{};
            const auto *local_exit = GOB_RunScript(&object, &state, script);
            ok &= !local_exit && gex::archive_word(word) == 0x12345678 && word_at(object, 0x1a) == 0x12345678;

            std::memcpy(script, branch_script, sizeof(branch_script));
            const auto *branch_exit = GOB_RunScript(&object, &state, script);
            ok &= !branch_exit && word_at(object, 0x1e) == 0x12340000 &&
                  static_cast<unsigned int>(word_at(object, 0x1f)) == 0x80ff0000;

            std::memcpy(script, call_script, sizeof(call_script));
            auto *call_cursor = GOB_RunScript(&object, &state, script);
            ok &= call_cursor == script + 17 && state.state[1] == 2 && !state.state[3] && !state.state[4];
            call_cursor = GOB_RunScript(&object, &state, call_cursor);
            ok &= call_cursor == script + 17 && !state.state[0];
            ok &= !GOB_RunScript(&object, &state, call_cursor) && !state.state[1] &&
                  word_at(object, 0x1e) == 0x12340000 && static_cast<unsigned int>(word_at(object, 0x1f)) == 0x80ff0000;
        }
    }
    if (!ok)
        std::fputs("recovered script operand decoding or local-word offsets differ\n", stderr);
    return ok;
}

bool test_script_numeric_wrapping() {
    unsigned char arithmetic[]{
        0x98, 0xff, 0xff, 0xff, 0x7f, 0x9b, 1, 0, 0, 0, 0x9d, 0xff, 0xff, 0xff, 0xff, 0xa7, 0, 0x81,
    };
    EncounterScript state{};
    GXObject object{};
    bool ok = !GOB_RunScript(&object, &state, arithmetic) && word_at(object, 0x1a) == INT32_MIN &&
              !gScriptMathLessThanFlag && gScriptMathOverflowFlag && !gScriptMathZeroFlag && gScriptMathNegativeFlag;
    unsigned char movement[]{1, 0};
    word_at(object, 0x1e) = INT32_MAX;
    ok &= GOB_RunScript(&object, &state, movement) == movement + 2 &&
          static_cast<uint32_t>(word_at(object, 0x1e)) == UINT32_C(0x8000ffff);
    unsigned char frame[]{0xaa, 0x81};
    word_at(object, 0x15) = INT32_MAX;
    ok &= !GOB_RunScript(&object, &state, frame) && word_at(object, 0x15) == INT32_MIN;
    state.state[0] = INT32_MIN;
    ok &= GOB_RunScript(&object, &state, frame) == frame && state.state[0] == INT32_MAX;
    state.state[0] = 0;
    unsigned char end[]{0x81};
    ok &= !GOB_RunScript(nullptr, &state, end);
    if (!ok)
        std::fputs("recovered script arithmetic wrapping or flags differ\n", stderr);
    return ok;
}

#ifdef GEX_HAS_SCRIPT_TABLES
bool test_native_script_dispatch() {
    EncounterScript state{};
    GXObject object{};
    unsigned char script[]{0x8d, 63, 0, 0x8d, 59, 0, 0x81};
    const int saved_level = gTransitionLevelId;
    const auto saved_door = gLevelStartDoorFlags[0];
    gTransitionLevelId = 0;
    gLevelStartDoorFlags[0] = 23;
    const int saved_register = gScriptMathOperandA;
    gScriptMathOperandA = 37;
    const bool ok = !GOB_RunScript(&object, &state, script) && word_at(object, 0x14) == 37 && !gLevelStartDoorFlags[0];
    gScriptMathOperandA = saved_register;
    gTransitionLevelId = saved_level;
    gLevelStartDoorFlags[0] = saved_door;
    if (!ok)
        std::fputs("native script dispatch did not preserve cursor or object arguments\n", stderr);
    return ok;
}
#endif

#ifdef GEX_HAS_PLAYER_STATES
bool test_player_facing() {
    if (camera_get_player_facing_index() != 6)
        return false;
    GXObject player{};
    gPlayerObject = &player;
    bool ok = true;
    for (int state : {0, 10, 3}) {
        word_at(player, 28) = state;
        word_at(player, 27) = 0;
        ok &= camera_get_player_facing_index() == 6;
        word_at(player, 27) = INT32_MIN;
        ok &= camera_get_player_facing_index() == 10;
    }

    word_at(player, 28) = 58;
    word_at(player, 49) = 3 << 21;
    ok &= camera_get_player_facing_index() == 11;
    for (int state : {46, 87}) {
        word_at(player, 28) = state;
        word_at(player, 49) = 9 << 20;
        ok &= camera_get_player_facing_index() == 10;
    }
    gPlayerObject = nullptr;
    return ok;
}

bool test_camera_scroll() {
    GXObject player{};
    int map[] = {0, 640 << 16, 480 << 16};
    gex::LevelState level{};
    level.map = reinterpret_cast<unsigned char *>(map);
    word_at(player, 0x78 / 4) = 320 << 16;
    word_at(player, 0x7c / 4) = 240 << 16;
    gPlayerObject = &player;
    gBlockAnims = &level;
    gCameraLevelIntroEnabled = 1;
    gCameraXPosition = 300 << 16;
    gCameraYPosition = 10 << 16;
    gObject259CameraScrollOffset = 40 << 16;
    gCameraPlayerVerticalOffset = -(20 << 16);
    CAMERA_UpdateFollow();
    const bool ok = gCameraXPosition == (319 << 16) && gCameraYPosition == 0 &&
                    gCameraBarrierHorizontalCrossing == (19 << 16) && gCameraBarrierVerticalCrossing == -(10 << 16);
    gPlayerObject = nullptr;
    gBlockAnims = nullptr;
    gCameraYPosition = 0;
    gCameraXPosition = 0;
    gCameraLevelIntroEnabled = gObject259CameraScrollOffset = gCameraPlayerVerticalOffset = 0;
    return ok;
}
#endif

bool empty_list(const ObjectList &list) {
    return gex::list_pointer(&list, 0) == &list.tail && list.tail == nullptr && gex::list_pointer(&list, 2) == &list;
}

bool complete_pool(const ObjectList &list, std::size_t stride) {
    const auto first = reinterpret_cast<std::uintptr_t>(gex::list_pointer(&list, 0));
    if (!first || list.tail != nullptr ||
        reinterpret_cast<std::uintptr_t>(gex::list_pointer(&list, 2)) != first + 99 * stride)
        return false;
    for (unsigned i = 0; i < 100; ++i) {
        const auto *addr = reinterpret_cast<const void *>(first + i * stride);
        const auto *next =
            i == 99 ? static_cast<const void *>(&list.tail) : reinterpret_cast<const void *>(first + (i + 1) * stride);
        const auto *previous =
            i == 0 ? static_cast<const void *>(&list) : reinterpret_cast<const void *>(first + (i - 1) * stride);
        if (gex::list_pointer(addr, 0) != next || gex::list_pointer(addr, 1) != previous)
            return false;
    }
    return true;
}

template <class T> void write_field(void *object, unsigned offset, T value) {
    std::memcpy(static_cast<char *>(object) + offset, &value, sizeof(value));
}

int int_field(const void *object, unsigned offset) {
    int value;
    std::memcpy(&value, static_cast<const char *>(object) + offset, sizeof(value));
    return value;
}

bool test_tile_contour_lookup() {
    alignas(int) unsigned char storage[65]{}, block_storage[138]{};
    auto *map = storage + 1;
    auto *block = block_storage + 2;
    constexpr int extent = 0x2000000;
    map[7] = map[11] = 2;
    map[12] = 2;
    alignas(int) unsigned char descriptors[64]{}, contour_sector[64]{};
    unsigned char *sectors[]{descriptors, contour_sector, block_storage};
    const unsigned char row_links[]{1, 0, 0, 0, 33, 0, 0, 0, 0, 0, 0, 0};
    gex::LevelState level{};
    level.map = map;
    level.sectors = sectors;
    level.block_row_links = row_links;
    const bool empty = TILES_GetBlockAddress(&level, 0, 0) == descriptors;
    map[0x30] = 3;
    map[0x32] = 0x20;
    block[8] = 33;
    auto *selected = TILES_GetBlockAddress(&level, 0x1020000, 0x30000);
    const bool boundaries = int_field(TILES_GetBlockAddress(&level, -1, 0), 4) == 0x10000 &&
                            int_field(TILES_GetBlockAddress(&level, extent, 0), 4) == 0x10000 &&
                            int_field(TILES_GetBlockAddress(&level, 0, -1), 4) == 0 &&
                            int_field(TILES_GetBlockAddress(&level, 0, extent), 4) == 0x40000;
    auto *heights = contour_sector + 0x20;
    heights[2] = 11;
    heights[29] = 7;
    const unsigned char links[]{0, 0, 0, 0, 0x21, 0, 0x10, 0, 0, 0, 0, 0};
    descriptors[0x32] = 1;
    level.contour_links = links;
    const bool contour = collision_get_vertical_contour_distance(&level, 0x1020000, 0x30000) == 0x70000 &&
                         M1_GetContourDataFromID(&level, 0x4001, 0x20000) == 0x70000 &&
                         M1_GetContourDataFromID(&level, 0x8001, 0x20000) == 0x160000 &&
                         M1_GetContourDataFromID(&level, 2, 0x20000) == 0 &&
                         collision_get_vertical_contour_distance(&level, -1, 0) == -0x7f000000;
    if (empty && selected == descriptors + 48 && boundaries && contour)
        return true;
    std::fputs("recovered tile descriptor or contour lookup differs from retail\n", stderr);
    return false;
}

bool test_packed_block_animations() {
    alignas(int) unsigned char data[100]{}, storage[42]{};
    auto *anim = storage + 2;
    anim[0] = 3;
    anim[4] = 1;
    anim[18] = 1;
    auto *frames = data + 2;
    frames[0] = 7;
    frames[16] = 9;
    frames[31] = 0xa2;
    frames[32] = frames[33] = 0xff;
    auto *descriptor = data + 64 + 16;
    const unsigned char row_links[]{65, 0, 0, 0};
    unsigned char *sectors[]{data};
    gex::LevelState level{};
    level.sectors = sectors;
    level.block_row_links = row_links;
    level.block_animations = anim;

    M1_ProcessBlockAnims(&level);
    const bool held = gex::archive_word(anim + 12) == 0x10000 && !gex::archive_half(descriptor);
    M1_ProcessBlockAnims(&level);
    const bool advanced = gex::archive_word(anim + 8) == 1 && gex::archive_word(anim + 12) == 0x10000 &&
                          std::memcmp(descriptor, frames + 16, 16) == 0;
    M1_ProcessBlockAnims(&level);
    if (held && advanced && !gex::archive_word(anim + 8) && gex::archive_word(anim) == 3 &&
        std::memcmp(descriptor, frames, 16) == 0)
        return true;
    std::fputs("packed block animation failed to advance or wrap its frames\n", stderr);
    return false;
}

bool test_player_effect_palettes() {
    alignas(4) unsigned char raw_source[4 + 256 * 2]{};
    raw_source[0] = 1;
    const uint16_t white = 0x7fff;
    std::memcpy(raw_source + 4 + 1 * 2, &white, sizeof(white));
    std::memcpy(raw_source + 4 + 255 * 2, &white, sizeof(white));
    void *source_entries = raw_source + 4;
    gPlayerDamageEffectBurstsRemaining = 7;
    AdjustPlut(source_entries, gPlayerDamagePalette.entries, 0, 0, -100);
    const bool damage = !gPlayerDamagePalette.entries[0] && gPlayerDamagePalette.entries[1] == 0x8000 &&
                        gPlayerDamagePalette.entries[255] == 0x8000 && !gPlayerPowerupPalette.entries[255] &&
                        gPlayerDamageEffectBurstsRemaining == 7;
    AdjustPlut(source_entries, gPlayerPowerupPalette.entries, 0, 0, -100);
    const bool powerup = !gPlayerPowerupPalette.entries[0] && gPlayerPowerupPalette.entries[1] == 0x8000 &&
                         gPlayerPowerupPalette.entries[255] == 0x8000 && gPlayerDamageEffectBurstsRemaining == 7;
#ifdef GEX_HAS_PLAYER_EFFECTS
    const uint16_t red = 0x001f;
    std::memcpy(raw_source + 4 + 255 * 2, &red, sizeof(red));
    const auto &tint = gCollisionTileContactTypeResponses[4];
    AdjustPlut(source_entries, gPlayerPowerupPalette.entries, tint[0], tint[1], tint[2]);
    const bool color = gPlayerPowerupPalette.entries[255] == 0x83e5 && gPlayerDamagePalette.entries[255] == 0x8000;
#else
    const bool color = true;
#endif
    gPlayerDamageEffectBurstsRemaining = 0;
    if (damage && powerup && color)
        return true;
    std::fputs("recovered player effects did not update independent 256-color palettes\n", stderr);
    return false;
}

bool test_player_contact_history() {
    const int history[]{8, 6, 10};
    std::copy_n(history, 3, gEatenObjectQueue);
    gPlayerPendingContactHudIcon = 14;
    player_push_pending_contact_to_history();
    player_push_pending_contact_to_history();
    const bool consumed_once = gPlayerPendingContactHudIcon == -1 && gEatenObjectQueue[0] == 14 &&
                               gEatenObjectQueue[1] == 8 && gEatenObjectQueue[2] == 6;

    GXObject caught{};
    scalar_at(caught, 0x08) = 0x3c;
    current_rider_object = &caught;
    player_process_caught_object();
    const bool collected = !current_rider_object && (scalar_at(caught, 0x6c) & 0x100000) &&
                           gPlayerSwallowedObjectPending == 1 && gPlayerPickupSelector == 3;
    gPlayerPlayerStateFlag = 1;
    player_clear_tongue_lash_flag();
    const bool cleared_lash = !gPlayerPlayerStateFlag;
    gPlayerSwallowedObjectPending = gPlayerPickupSelector = 0;
    InitPlayer();
    if (consumed_once && collected && cleared_lash)
        return true;
    std::fputs("recovered player contact did not preserve history, collection, or lash state\n", stderr);
    return false;
}

#ifdef GEX_HAS_PLAYER_EFFECTS
bool test_level_effect_registration() {
    level_clear_breakable_help_and_bubble_resources();
    int resources[4]{};
    bool removed = true;
    for (int kind = 1; kind <= 4; ++kind) {
        GXObject object{};
        object.set_load_data(&resources[kind - 1]);
        scalar_at(object, 0x98) = kind;
        scalar_at(object, 0x9c) = kind == 1 ? 3 : 2;
        player_effect_resource_loader_init(&object);
        removed = removed && (scalar_at(object, 0x6c) & 0x100000);
    }
    const bool registered = gPlayerLevelResourcePointers[3] == &resources[0] && gSplashGlob == &resources[1] &&
                            gPlayerBubbleGlob == &resources[2] && gPlayerEffectResourcePointers[2] == &resources[3];
    level_clear_breakable_help_and_bubble_resources();
    const bool cleared =
        !gPlayerLevelResourcePointers[3] && !gSplashGlob && !gPlayerBubbleGlob && !gPlayerEffectResourcePointers[2];
    if (removed && registered && cleared)
        return true;
    std::fputs("recovered effect objects did not publish and clear resources at level boundaries\n", stderr);
    return false;
}
#endif

#ifdef GEX_HAS_PLAYER_STATES
bool test_tile_hazards() {
    GXObject player{};
    void *other[1]{};
    auto *saved_player = gPlayerObject;
    const int saved_voice = gAudioVoiceEffectsPlaybackEnabled;
    gPlayerObject = &player;
    gAudioVoiceEffectsPlaybackEnabled = 0;
    gCurrentLevelIsBonus = 0;
    gPlayerBonusLevelDamageOccurred = 0;
    gCameraHorizontalScrollOffset = gGameWorldFreezeCount = 0;
    gPlayerHitPointCount = gPlayerExtraLifeCount = 3;
    scalar_at(player, 0x70) = 0;

    auto *playerArg = reinterpret_cast<void **>(&player);
    collision_handle_damaging_nonsolid_tile(other, nullptr);
    collision_handle_lethal_nonsolid_tile(other, nullptr);
    const bool ignores_other = gPlayerHitPointCount == 3 && !scalar_at(player, 0xb8);
    collision_handle_damaging_nonsolid_tile(playerArg, nullptr);
    const bool damaged = gPlayerHitPointCount == 2 && scalar_at(player, 0xb8) == 90 && gPlayerCollisionType == 20 &&
                         scalar_at(player, 0xc8) == 0x10000;
    collision_handle_damaging_nonsolid_tile(playerArg, nullptr);
    const bool protected_by_flash = gPlayerHitPointCount == 2 && gCameraHorizontalScrollOffset == 1;
    collision_handle_lethal_nonsolid_tile(playerArg, nullptr);
    const bool killed = !gPlayerHitPointCount && gPlayerExtraLifeCount == 2 && gPlayerVoicePlaybackDelay == 118 &&
                        !gPlayerBonusLevelDamageOccurred;
    gPlayerObject = saved_player;
    gAudioVoiceEffectsPlaybackEnabled = saved_voice;
    gCameraHorizontalScrollOffset = gGameWorldFreezeCount = gPlayerVoicePlaybackDelay = gPlayerCollisionType = 0;
    InitPlayer();
    if (ignores_other && damaged && protected_by_flash && killed)
        return true;
    std::fputs("recovered tile hazards did not preserve player damage, flash immunity, or death\n", stderr);
    return false;
}
#endif

bool test_object_lookup() {
    auto &last = gLevelObjectLists[9];
    auto *object = static_cast<GXObject *>(LST_RemTail(&free_object_list_head));
    if (!object)
        return false;
    char digits[] = "9999";
    scalar_at(*object, 0x08) = 0x7b;
    scalar_at(*object, 0x98) = 3;
    object->set_work_ptr_slot(1, digits);
    LST_AddTail(&last, object);
    const bool found = GOB_FindWithWork0(0x7b, 3) == object;
    const bool absent = GOB_FindWithWork0(0x7b, 4) == nullptr;
    score_set_zero_padded_display_value(3, 42);
    const bool padded = std::strcmp(digits, "0042") == 0;
    score_set_zero_padded_display_value(3, INT32_MAX);
    const bool clipped = std::strcmp(digits, "3647") == 0;
    LST_AddTail(&free_object_list_head, LST_RemTail(&last));
    return found && absent && padded && clipped;
}

extern "C" {
GXObject *RemoteFindWithLevel(int);
GXObject *map_find_other_hub_tv();
GXObject *map_find_remote_by_id(unsigned);
}

bool test_hub_object_lookup() {
    auto &last = gLevelObjectLists[9];
    auto *object = static_cast<GXObject *>(LST_RemTail(&free_object_list_head));
    if (!object)
        return false;
    LST_AddTail(&last, object);
    const int level = gCurrentLevelIndex;
    gCurrentLevelIndex = 55;
    scalar_at(*object, 0x08) = 220;
    scalar_at(*object, 0x9c) = 49;
    const bool tv = RemoteFindWithLevel(49) == object && !RemoteFindWithLevel(127) && map_find_other_hub_tv() == object;
    gCurrentLevelIndex = 49;
    const bool not_current = !map_find_other_hub_tv();
    scalar_at(*object, 0x08) = 270;
    scalar_at(*object, 0x9c) = (49u << 16) | 3;
    const bool remote = map_find_remote_by_id(49) == object && !map_find_remote_by_id(127);
    gCurrentLevelIndex = level;
    LST_AddTail(&free_object_list_head, LST_RemTail(&last));
    if (!tv || !not_current || !remote)
        std::fputs("recovered hub lookup did not search the full object list array\n", stderr);
    return tv && not_current && remote;
}

bool test_parallax_cache_reuse() {
    auto *object = static_cast<GXObject *>(LST_RemTail(&free_object_list_head));
    if (!object)
        return false;
    LST_AddTail(&gLevelObjectLists[0], object);
    constexpr int index = 17;
    unsigned char parallax[28]{};
    gex::write_archive_word(parallax + 4, 0x10000);
    auto **sectors = gex::allocate_sector_table(0);
    auto &archive = gex::parallax_archives[gex::parallax_capacity - 1];
    archive = {sectors, parallax, index};
    scalar_at(*object, 0x98) = index;
    scalar_at(*object, 0x9c) = 2;
    if (sectors)
        object_4_init(object, 0);
    const bool reused = gex::list_pointer(&gLevelObjectLists[2], 0) == object &&
                        scalar_at(*object, 0xa0) == gex::parallax_capacity && archive.sectors == sectors;
    const int old_enabled = gLevelM1EnterLevelStateFlagSlot3, old_camera = gLevelM1PlayLevelStateFlagSlot2;
    gLevelM1EnterLevelStateFlagSlot3 = 1;
    gLevelM1PlayLevelStateFlagSlot2 = 0x30000;
    const auto *container = reinterpret_cast<const unsigned char *>(object);
    ParaContainerDraw(container);
    const bool drew = gex::archive_word(parallax + 12) == static_cast<uint32_t>(gLevelM1PlayLevelStateFlagSlot2);
    PAR_ClearParallaxs();
    ++gLevelM1PlayLevelStateFlagSlot2;
    ParaContainerDraw(container);
    const bool cleared = !archive.sectors && !archive.first && gex::archive_word(parallax + 12) == 0x30000;
    gLevelM1EnterLevelStateFlagSlot3 = old_enabled;
    gLevelM1PlayLevelStateFlagSlot2 = old_camera;
    auto *moved = LST_RemTail(&gLevelObjectLists[2]);
    if (!moved)
        moved = LST_RemTail(&gLevelObjectLists[0]);
    if (moved)
        LST_AddTail(&free_object_list_head, moved);
    if (!reused || !drew || !cleared)
        std::fputs("recovered parallax cache did not reuse, draw or invalidate the final slot\n", stderr);
    return reused && drew && cleared;
}

bool test_map_player_transition() {
    GXObject player{};
    auto &transition = gLevelTransitionProxyCoordinates[4][0];
    auto &entry = gLevelTransitionProxyCoordinates[5][0];
    auto &elapsed = gLevelTransitionProxyCoordinates[6][1];
    gLevelMapPlayerInitializationDone = 1;
    entry = 1;
    scalar_at(player, 0xa4) = -2;
    MapPlayerDoIt(&player);
    const bool entered =
        !entry && !scalar_at(player, 0xa4) && scalar_at(player, 0xc8) == 0x10000 && scalar_at(player, 0xcc) == 0x10000;
    transition = 2;
    elapsed = 20;
    MapPlayerDraw(&player);
    const bool finished = !transition && elapsed == 21;
    constexpr unsigned heading = 0xb4;
    scalar_at(player, heading) = 0x124567;
    scalar_at(player, 0xb0) = 7;
    map_choose_shortest_turn_direction(&player);
    const bool wrapped_turn = static_cast<unsigned>(scalar_at(player, heading)) == 0xff124567u;
    scalar_at(player, 0xac) = 7;
    map_choose_shortest_turn_direction(&player);
    const bool same_heading = scalar_at(player, heading) == 0x124567;
    gLevelMapPlayerInitializationDone = entry = elapsed = 0;
    if (!entered || !finished || !wrapped_turn || !same_heading)
        std::fputs("recovered hub-map transition or packed turn direction failed\n", stderr);
    return entered && finished && wrapped_turn && same_heading;
}

bool test_map_path_cursor() {
    alignas(2) unsigned char storage[0x110]{};
    const unsigned char *path = storage + 1;
    storage[1] = 8;
    storage[2] = 1;
    storage[1 + 4] = 0x81;
    storage[1 + 0x108] = 3;
    storage[1 + 0x109] = 0xfe;
    GXObject player{};
    const auto cursor = [&] { return player.path_cursor(); };
    player.set_path_start(path);
    scalar_at(player, 0xb4) = 8;
    EnemyInitPath(&player);
    const bool initialized = cursor() == path + 4 && !scalar_at(player, 0xb4);
    scalar_at(player, 0xb4) = 8;
    map_step_player_along_motion_path(&player, 1);
    const bool reversed = cursor() == path + 0x106 && scalar_at(player, 0xe0) == 0x20 &&
                          scalar_at(player, 0x78) == -3 * 0x10000 && scalar_at(player, 0x7c) == 2 * 0x10000;
    storage[1 + 4] = 0x40;
    storage[1 + 5] = 0xff;
    EnemyInitPath(&player);
    map_step_player_along_motion_path(&player, 1);
    const bool wrapped =
        cursor() == path + 6 && scalar_at(player, 0x78) == -67 * 0x10000 && scalar_at(player, 0x7c) == 0x10000;
    if (!initialized || !reversed || !wrapped)
        std::fputs("recovered rail cursor lost a reverse offset or fixed-point delta\n", stderr);
    return initialized && reversed && wrapped;
}

#ifdef GEX_HAS_HUB_TV
extern "C" {
void map_remote_animation_draw(GXObject *);
void map_draw_remote_selection(GXObject *);
int math_quantize_direction_between_points(int, int, int, int);
extern unsigned char gLevelMapDrawRemoteSelectionTableSlot2[0x90], gLevelMapDrawRemoteSelectionTable[0x90];
}

bool test_hub_tv_animation() {
    const bool directions = math_quantize_direction_between_points(0, 0, -3, -2) == 0xe00000 &&
                            math_quantize_direction_between_points(0, 0, 1, 4) == 0x800000 &&
                            math_quantize_direction_between_points(0, 0, -4, -1) == 0xc00000 &&
                            math_quantize_direction_between_points(0, 0, 4, 1) == 0x400000;
    GXObject tv{};
    scalar_at(tv, 0x54) = 51;
    scalar_at(tv, 0xa0) = (51 << 16) | 45;
    scalar_at(tv, 0xa4) = (51 << 16) | 0xc000;
    scalar_at(tv, 0xa8) = 0x4000;
    scalar_at(tv, 0xac) = 4;
    map_remote_animation_draw(&tv);
    const bool settled = scalar_at(tv, 0xac) == 5 && scalar_at(tv, 0x54) == 0 && scalar_at(tv, 0xa4) == 0 &&
                         scalar_at(tv, 0xa0) == (4 << 16);

    GXObject panel{};
    scalar_at(panel, 0x98) = -0x400000;
    scalar_at(panel, 0xa0) = 4;
    scalar_at(panel, 0xb4) = 1;
    scalar_at(panel, 0xb8) = -1;
    constexpr int level = 3;
    const auto old_availability = gLevelRemoteDiscoveryFlags[level];
    const auto old_frame = gLevelMapDrawRemoteSelectionTable[level];
    const auto old_timer = gLevelMapDrawRemoteSelectionTableSlot2[level];
    gLevelRemoteDiscoveryFlags[level] = 1;
    gLevelMapDrawRemoteSelectionTable[level] = 6;
    gLevelMapDrawRemoteSelectionTableSlot2[level] = 0;
    map_draw_remote_selection(&panel);
    const bool advanced =
        gLevelMapDrawRemoteSelectionTable[level] == 7 && gLevelMapDrawRemoteSelectionTableSlot2[level] == 2;
    map_draw_remote_selection(&panel);
    const bool waited =
        gLevelMapDrawRemoteSelectionTable[level] == 7 && gLevelMapDrawRemoteSelectionTableSlot2[level] == 1;
    gLevelRemoteDiscoveryFlags[level] = old_availability;
    gLevelMapDrawRemoteSelectionTable[level] = old_frame;
    gLevelMapDrawRemoteSelectionTableSlot2[level] = old_timer;
    if (directions && settled && advanced && waited)
        return true;
    std::fputs("recovered hub TV or remote animation did not advance through the retail frame ranges\n", stderr);
    return false;
}
#endif

#ifdef GEX_HAS_LEVEL_SELECTOR
struct SelectorEntry {
    const char *name;
    std::uint32_t level;
};
extern "C" const SelectorEntry *const gMenuLevelSelectNameTables[2];
extern "C" const std::uint32_t gMenuLevelSelectItemCounts[2];

bool test_level_selector_tables() {
    const auto *main = gMenuLevelSelectNameTables[0];
    const auto *bonus = gMenuLevelSelectNameTables[1];
    const bool ok = gMenuLevelSelectItemCounts[0] == 36 && gMenuLevelSelectItemCounts[1] == 10 &&
                    std::strcmp(main[0].name, "grave1") == 0 && main[0].level == 1 &&
                    std::strcmp(main[34].name, "glue7 (credits)") == 0 && main[34].level == 70 && !main[35].name &&
                    !main[35].level && std::strcmp(bonus[0].name, "scifi1") == 0 && bonus[0].level == 29 &&
                    std::strcmp(bonus[8].name, "sl69") == 0 && bonus[8].level == 139 && !bonus[9].name &&
                    !bonus[9].level;
    if (!ok)
        std::fputs("recovered retail level-selector categories differ\n", stderr);
    return ok;
}
#endif

#ifdef GEX_HAS_TITLE_DATA
struct PasswordBuffer {
    unsigned char low, high;
    char payload[7];
};
extern "C" {
void password_encode_game_progress(PasswordBuffer *);
int password_restore_level_progress(char *);
extern unsigned int gPlayerBonusRemoteCollectionMask;
}

bool test_password_round_trip() {
    PasswordBuffer pass{};
    gLevelRemoteCollectionFlags[3] = gLevelRemoteCollectionFlags[0] = 1;
    gCurrentLevelIndex = 55;
    gPlayerBonusRemoteCollectionMask = 17;
    password_encode_game_progress(&pass);
    auto *text = reinterpret_cast<char *>(&pass);
    gLevelRemoteCollectionFlags[3] = gLevelRemoteCollectionFlags[0] = 0;
    gCurrentLevelIndex = 0;
    gPlayerBonusRemoteCollectionMask = 0;
    const bool restored = password_restore_level_progress(text) && gCurrentLevelIndex == 55 && gCurrentLevelId == 54 &&
                          gPlayerBonusRemoteCollectionMask == 17 && gLevelRemoteCollectionFlags[3] == 3 &&
                          gLevelRemoteCollectionFlags[0] == 1;
    text[0] = '?';
    const bool rejected = !password_restore_level_progress(text) && gCurrentLevelIndex == 55;
    std::fill_n(gLevelRemoteCollectionFlags, 0x90, 0);
    std::fill_n(gLevelRemoteDiscoveryFlags, 0x90, 0);
    gCurrentLevelIndex = gCurrentLevelId = 0;
    gPlayerBonusRemoteCollectionMask = 0;
    if (!restored || !rejected)
        std::fputs("recovered menu password did not round-trip retail hub progress\n", stderr);
    return restored && rejected;
}
#endif

bool test_projection_origins() {
    constexpr int coordinate = 0x4000000;
    constexpr unsigned scale = 0x20000;
    const bool defaults = camera_project_depth_scaled_x(coordinate, scale) == 0x3980000 &&
                          camera_project_depth_scaled_y(coordinate, scale) == 0x3100000;
    object_233_init();
    return defaults && camera_project_depth_scaled_y(coordinate, scale) == 0x2c80000 &&
           std::all_of(gObject233CameraDepthScaleHistory, gObject233CameraDepthScaleHistory + 8,
                       [](unsigned n) { return n == 0x10000; }) &&
           std::all_of(gObject233CameraDepthScaleHistory + 8, gObject233CameraDepthScaleHistory + 16,
                       [](unsigned n) { return n == 0; });
}

void update_fixture_object(GXObject *object) {
    scalar_at(*object, 0x78) = 123;
}
void draw_fixture_object(GXObject *object) {
    scalar_at(*object, 0x7c) = 456;
}

bool test_object_dispatch() {
    auto &active = gLevelObjectLists[0];
    auto *removed = static_cast<GXObject *>(LST_RemTail(&free_object_list_head));
    auto *live = static_cast<GXObject *>(LST_RemTail(&free_object_list_head));
    if (!removed || !live)
        return false;
    LST_AddTail(&active, removed);
    LST_AddTail(&active, live);
    live_object_count = 2;
    gGameFrameCounter = 17;
    scalar_at(*removed, 0x6c) = 0x100000;
    live->set_init_fn(+[](GXObject *object, int reason) { scalar_at(*object, 0x1f0) = reason == 0 ? 1 : -1; });
    live->set_doit_fn(update_fixture_object);
    live->set_draw_fn(draw_fixture_object);
    unsigned char operand{};
    auto *cursor = &operand;
    const bool initialized = SCRIPT_InitObject(cursor, live) == cursor && scalar_at(*live, 0x1f0) == 1;
    gLevelObjectUpdateCallback(static_cast<GXObject *>(gex::list_pointer(&active, 0)));
    gLevelObjectDrawCallback(static_cast<GXObject *>(gex::list_pointer(&active, 0)));
    const bool dispatched = live_object_count == 1 && gex::list_pointer(&active, 0) == live &&
                            gex::list_pointer(&free_object_list_head, 2) == removed && live->gob_lastDrawFrame == 17 &&
                            live->gob_xpos == 123 && live->gob_ypos == 456;
    scalar_at(*live, 0x6c) = 0x100000;
    gLevelObjectDrawCallback(static_cast<GXObject *>(gex::list_pointer(&active, 0)));
    return initialized && dispatched && empty_list(active) && live_object_count == 0 &&
           gex::list_pointer(&free_object_list_head, 2) == live;
}

bool test_collision_lifecycle() {
    auto *object = static_cast<GXObject *>(LST_RemTail(&free_object_list_head));
    if (!object)
        return false;
    std::memset(object, 0, sizeof(GXObject));
    auto &active = gLevelObjectLists[4];
    LST_AddTail(&active, object);
    live_object_count = 1;
    gPlayerPlayerMotionLevelUpdatesPointer = platform_support_object = object;
    object->gob_flags = 0x41000005;
    auto *const tail = gex::list_pointer(&gFreeCollisionObjects, 2);
    auto *const entry = static_cast<unsigned int *>(tail);
    CLD_AddObjectCollision(object, nullptr, nullptr, nullptr);
    const bool disabled = !gCollisionQueryCount && !object->collide_node<void>() && empty_list(gCollisionObjects);

    CLD_AddObjectCollision(object, reinterpret_cast<int *>(2), reinterpret_cast<int *>(3), nullptr);
    const bool registered = gCollisionQueryCount == 1 && object->collide_node<void>() == tail &&
                            gex::list_pointer(entry, 2) == object && object->gob_collidePriority == 2 &&
                            object->gob_flags == 0x41000305 && gex::list_pointer(&gCollisionObjects, 0) == entry &&
                            gex::list_pointer(&gFreeCollisionObjects, 2) != tail;
    GOB_RemoveObject(object);
    const bool detached = gCollisionQueryCount == 1 && !gex::list_pointer(entry, 2) && !object->collide_node<void>() &&
                          !gPlayerPlayerMotionLevelUpdatesPointer && !platform_support_object &&
                          (object->gob_flags & 0x100000);
    GOB_FreeRemovedObjects();
    return disabled && registered && detached && !gCollisionQueryCount && !live_object_count && empty_list(active) &&
           gex::list_pointer(&free_object_list_head, 2) == object && empty_list(gCollisionObjects) &&
           complete_pool(gFreeCollisionObjects, 3 * sizeof(void *));
}

bool test_collision_type_opcode() {
    GXObject object{};
    object.gob_flags = 0x41000005;
    object.gob_collidePriority = 2;
    unsigned char script[]{3, 7, 0};
    auto *cursor = SCRIPT_SetCollisionType(script, &object);
    auto *first = object.collide_node<void>();
    if (cursor != script + 1 || !first || object.gob_flags != 0x41000305)
        return false;
    cursor = SCRIPT_SetCollisionType(cursor, &object);
    auto *second = object.collide_node<void>();
    if (cursor != script + 2 || !second || second == first || gex::list_pointer(first, 2) ||
        gex::list_pointer(second, 2) != &object || object.gob_flags != 0x41000705)
        return false;
    cursor = SCRIPT_SetCollisionType(cursor, &object);
    CLD_ProcessCollisions();
    return cursor == script + 3 && !object.collide_node<void>() && object.gob_flags == 0x41000005 &&
           object.gob_collidePriority == 2 && !gCollisionQueryCount && empty_list(gCollisionObjects);
}

void record_collision(GXObject *object, GXObject *other) {
    scalar_at(*object, 0x1f8) += 1;
    object->set_hit_object(other);
}

bool test_collision_priority_dispatch() {
    GXObject objects[3]{};
    void *registered[3]{};
    for (int i = 0; i < 3; ++i) {
        CLD_AddObjectCollision(&objects[i], nullptr, reinterpret_cast<int *>(i < 2 ? 1 : 7), nullptr);
        objects[i].set_check_clid_fn(record_collision);
        registered[i] = objects[i].collide_node<void>();
    }

    CLD_ProcessCollisions();
    const bool dispatched = gCollisionQueryCount == 3 && empty_list(gCollisionObjects) &&
                            !empty_list(gCollisionObjectsByType[1]) && !empty_list(gCollisionObjectsByType[7]) &&
                            scalar_at(objects[0], 0x1f8) + scalar_at(objects[1], 0x1f8) == 1 &&
                            (objects[0].hit_object() == &objects[1] || objects[1].hit_object() == &objects[0]) &&
                            !scalar_at(objects[2], 0x1f8);

    for (auto &object : objects)
        GOB_RemoveObject(&object);
    CLD_ProcessCollisions();
    const void *const sentinel = &gFreeCollisionObjects.tail;
    void *node = gex::list_pointer(&gFreeCollisionObjects, 0);
    unsigned recycled = 0;
    int count = 0;
    for (; node && node != sentinel && count < 100; ++count) {
        const auto *match = std::find(registered, registered + 3, node);
        if (match != registered + 3)
            recycled |= 1u << (match - registered);
        void *next = gex::list_pointer(node, 0);
        node = next;
    }
    const bool released = !gCollisionQueryCount && empty_list(gCollisionObjectsByType[1]) &&
                          empty_list(gCollisionObjectsByType[7]) && node == sentinel && count == 100 && recycled == 7;
    if (!dispatched || !released)
        std::fprintf(stderr, "recovered collision dispatch: pairs=%d,%d,%d dispatched=%d released=%d nodes=%d\n",
                     scalar_at(objects[0], 0x1f8), scalar_at(objects[1], 0x1f8), scalar_at(objects[2], 0x1f8),
                     dispatched, released, gCollisionQueryCount);
    return dispatched && released;
}

bool test_pending_swallow() {
    gPlayerSwallowedObjectPending = 1;
    gPlayerPickupContactPending = 3;
    player_commit_pending_swallow();
    player_commit_pending_swallow();
    const bool ok = !gPlayerSwallowedObjectPending && !gPlayerPickupContactPending &&
                    gPlayerLethalContactPending == 1 && gCollisionCollisionTileResolutionLethalContactsCounter == 1 &&
                    gGameWorldFreezeCount == 1;
    gPlayerLethalContactPending = gCollisionCollisionTileResolutionLethalContactsCounter = gGameWorldFreezeCount = 0;
    if (!ok)
        std::fputs("recovered pending swallow did not commit exactly once\n", stderr);
    return ok;
}

bool test_clear_midpoint_opcode() {
    gTransitionLevelId = 3;
    gLevelStartDoorFlags[2] = 7;
    gLevelStartDoorFlags[3] = 9;
    gLevelStartDoorFlags[4] = 11;
    unsigned char next_opcode = 0;
    auto *cursor = &next_opcode;
    const bool cleared = SCRIPT_ClearMidPoint(cursor, nullptr) == cursor && gLevelStartDoorFlags[2] == 7 &&
                         !gLevelStartDoorFlags[3] && gLevelStartDoorFlags[4] == 11;
    gTransitionLevelId = gLevelStartDoorFlags[2] = gLevelStartDoorFlags[3] = gLevelStartDoorFlags[4] = 0;
    if (!cleared)
        std::fputs("recovered midpoint opcode cleared the wrong level byte\n", stderr);
    return cleared;
}

unsigned intro_mask, immediate_mask, intro_calls;

void record_introduced_object(unsigned char *object, ObjectIntroTracker *) {
    const auto flags = gex::archive_word(object + 4);
    const unsigned bit = 1u << (flags & 0x3fff);
    intro_mask |= bit;
    if (gScriptObiIntroduceAllImmediateStateFlag)
        immediate_mask |= bit;
    ++intro_calls;
    gex::write_archive_word(object + 4, flags | 0x8000);
}

bool test_object_introductions() {
    unsigned int objects[] = {
        10u << 16 | 10, 0x4000, 0, 0, 170u << 16 | 20, 1u << 16 | 1, 0, 0, 500u << 16 | 30, 2u << 16 | 2, 0, 0,
    };
    auto *tracker = OBI_NewObjectIntroTracker(reinterpret_cast<unsigned char *>(objects), 3, record_introduced_object,
                                              320 << 16, 240 << 16, 0, 0, 0, 640 << 16);
    if (!tracker)
        return false;
    intro_mask = immediate_mask = intro_calls = 0;
    OBI_IntroduceAllImmediate(tracker);
    const bool immediate =
        intro_mask == 1 && immediate_mask == 1 && !gScriptObiIntroduceAllImmediateStateFlag && intro_calls == 1;
    OBI_IntroduceObjects(tracker, 0, 0, 1);
    const bool visible = intro_mask == 3 && intro_calls == 2;
    OBI_IntroduceObjects(tracker, 260 << 16, 0, 0);
    OBI_IntroduceObjects(tracker, 260 << 16, 0, 0);
    const bool scrolled = intro_mask == 7 && immediate_mask == 1 && intro_calls == 3;
    free_memory(tracker);
    unsigned int vertical_objects[] = {
        10u << 16 | 500, 1u << 16, 0, 0, 20u << 16 | 10, 2u << 16 | 1, 0, 0, 30u << 16 | 170, 2, 0, 0,
    };
    tracker = OBI_NewObjectIntroTracker(reinterpret_cast<unsigned char *>(vertical_objects), 3,
                                        record_introduced_object, 320 << 16, 240 << 16, 0, 0, 0, 640 << 16);
    if (!tracker)
        return false;
    intro_mask = immediate_mask = intro_calls = 0;
    OBI_IntroduceObjects(tracker, 0, 0, 1);
    const bool vertical_visible = intro_mask == 6 && intro_calls == 2;
    OBI_IntroduceObjects(tracker, 0, 260 << 16, 0);
    const bool vertical_forward = intro_mask == 7 && intro_calls == 3;
    vertical_objects[5] &= ~0x8000u;
    vertical_objects[9] &= ~0x8000u;
    OBI_IntroduceObjects(tracker, 0, 0, 0);
    const bool vertical_backward = intro_mask == 7 && intro_calls == 5 && tracker->xFirst == 0 && tracker->xLast == 2 &&
                                   tracker->yFirst == 0 && tracker->yLast == 1;
    free_memory(tracker);
    return immediate && visible && scrolled && vertical_visible && vertical_forward && vertical_backward &&
           !gArchiveFreeMemoryMarker;
}

bool test_remote_progress() {
    constexpr unsigned level = 0x8a;
    const bool clear = GetRemoteStatus(level) == 0;
    gLevelRemoteCollectionFlags[0x8a] = 3;
    const bool unlocked = GetRemoteStatus(level) == 1;
    gLevelRemoteCollectionFlags[level] = 0;
    gLevelRemoteDiscoveryFlags[level] = 2;
    const bool reward = GetRemoteStatus(level) == 1;
    gLevelRemoteDiscoveryFlags[level] = 0;
    return clear && unlocked && reward && GetRemoteStatus(level) == 0;
}

bool test_bonus_progress() {
    volatile int *const state[] = {
        &gBonusLevelState[0], &gBonusLevelState[1], &gBonusLevelState[2], &gBonusLevelState[3],
        &gBonusLevelState[4], &gBonusLevelState[5], &gBonusLevelState[6],
    };
    for (int level = 56; level <= 60; ++level) {
        gex_mark_bonus_level_visited(level);
        for (int slot = 0; slot < 7; ++slot) {
            if (*state[slot] != (slot == level - 56 ? 1 : 0))
                return false;
        }
        *state[level - 56] = 0;
    }
    return true;
}

bool test_retail_crt_random() {
    GXObject object{};
    const unsigned int original_seed = gGameRandomGeneratorSeed;
    gGameRandomGeneratorSeed = 1;
    const int first = crt_generate_rand();
    bobbing_scene_decoration_init(&object);
    const int third = crt_generate_rand();
    gGameRandomGeneratorSeed = original_seed;
    return first == 41 && scalar_at(object, 0xac) == 7 && scalar_at(object, 0xb0) == 3 && third == 6334;
}

bool test_rez_noise() {
    const auto fingerprint = [] {
        std::uint32_t hash = 2166136261u;
        for (const short sample : gRezNoisePalette.noise.samples) {
            const auto word = static_cast<std::uint16_t>(sample);
            hash = (hash ^ (word & 0xffu)) * 16777619u;
            hash = (hash ^ (word >> 8)) * 16777619u;
        }
        return hash;
    };
    const int saved_frame = gGameFrameCounter;
    gGameFrameCounter = 1;
    gRandomStateSecondary = 0;
    gRezInitializationFrame = 0;
    RezInit();
    const bool first =
        fingerprint() == 0x44dd1b31u && gRezNoisePalette.header == -255 && gRezNoisePalette.noise.cursor == 0;
    gRezNoisePalette.noise.cursor = 6;
    RezInit();
    const bool retained = gRezNoisePalette.noise.cursor == 6 && gRandomStateSecondary == 0x4a4e61a5u;
    gGameFrameCounter = 2;
    RezInit();
    const bool next =
        fingerprint() == 0xa27db5e3u && gRezNoisePalette.noise.cursor == 0 && gRezInitializationFrame == 2;
    gGameFrameCounter = saved_frame;
    return first && retained && next;
}

bool test_six_part_encounter() {
    GXObject pieces[6]{};
    GXObject head{};
    for (int i = 0; i < 6; ++i) {
        gObject258TrackedEffectObjects[i] = reinterpret_cast<int *>(&pieces[i]);
        scalar_at(pieces[i], 0x9c) = i * 20;
        scalar_at(pieces[i], 0xb8) = 999;
        scalar_at(pieces[i], 0x110) = 23;
        scalar_at(pieces[i], 0x114) = -1;
    }
    gObjectOb258PointerSlot2 = &head;
    gObject258EffectActive = 1;
    gObject258EffectYPosition = 0x20000;
    const int saved_frame = gGameFrameCounter;
    gGameFrameCounter = 1;
    orbiting_effect_particles_do_it();
    gGameFrameCounter = saved_frame;
    bool ok = gObject258EffectActive == 0 && gObject258EffectPhase == 1 && gObject258EffectInitialized == 1 &&
              gObject258EffectYPosition == 0 && gObjectOb261SwingAngle == -1 && scalar_at(head, 0xa4) == 201;
    for (int i = 0; i < 6; ++i) {
        ok &= scalar_at(pieces[i], 0x9c) == i * 20 + 4 && scalar_at(pieces[i], 0xa0) == i * 20 &&
              scalar_at(pieces[i], 0xb8) == 0 && scalar_at(pieces[i], 0x110) == 0 && scalar_at(pieces[i], 0x114) == -1;
        gObject258TrackedEffectObjects[i] = nullptr;
    }
    gObjectOb258PointerSlot2 = nullptr;
    gObject258EffectPhase = gObject258EffectInitialized = gObjectOb261SwingAngle = 0;
    return ok;
}

bool test_turtle_segment_history() {
    GXObject pieces[8]{};
    for (int i = 0; i < 8; ++i) {
        gBossDiveObjectSlots[i] = &pieces[i];
        scalar_at(pieces[i], 0x9c) = i;
        scalar_at(pieces[i], 0xa0) = 99;
        scalar_at(pieces[i], 0x54) = 7;
    }
    object_315_reset_segment_motion(0x120000, 0x340000);
    bool ok = true;
    for (auto &piece : pieces) {
        ok &= scalar_at(piece, 0x78) == 0x120000 && scalar_at(piece, 0x7c) == 0x340000 && scalar_at(piece, 0xa0) == 0 &&
              scalar_at(piece, 0x54) == 0;
    }
    auto &tail = pieces[7];
    scalar_at(tail, 0xa0) = 42;
    scalar_at(tail, 0x78) = 0x660000;
    scalar_at(tail, 0x7c) = 0x770000;
    object_behavior_parameter_table[6][2] = 77;
    gObject307SegmentMotionTable[6][3] = 23;
    gObject307SegmentCoordinates[6][2] = 0x220000;
    gObject307SegmentCoordinates[6][3] = 0x330000;
    object_315_record_segment_motion_history(&tail);
    std::fill_n(gBossDiveObjectSlots, 8, nullptr);
    return ok && scalar_at(tail, 0x78) == 0x220000 && scalar_at(tail, 0x7c) == 0x330000 &&
           scalar_at(tail, 0xd4) == 0x660000 && scalar_at(tail, 0xd8) == 0x770000 && scalar_at(tail, 0xa0) == 77 &&
           gObject307SegmentMotionTable[7][0] == 23 && object_behavior_parameter_table[7][0] == 42 &&
           gObject307SegmentCoordinates[7][0] == 0x120000 && gObject307SegmentCoordinates[7][1] == 0x340000;
}

#ifdef GEX_HAS_VOICE_SITUATIONS
bool test_voice_situation_queue() {
    unsigned char operand[]{1};
    const bool consumed = SCRIPT_ForceVoiceSituation(operand, nullptr) == operand + 1;
    VSIT_PlayVoiceSituation(10);
    const bool suppressed = gAudioVoiceSituationHistoryCount == 0;
    for (int i = 0; i < 8; ++i)
        VSIT_PlayVoiceSituation(1);
    const bool wrapped = gNumPlayingVoices == 0 && gAudioVoiceSituationHistoryCount == 32 &&
                         gVoiceQueueStorage[1 + 0] == 49 && gVoiceQueueStorage[1 + 31] == 52 &&
                         gVoiceQueueStorage[33 + 0] == 1 && gVoiceQueueStorage[33 + 31] == 1;
    VSIT_UnforceVoiceSituation();
    VSIT_PlayVoiceSituation(10);
    return consumed && suppressed && wrapped && gAudioVoiceSituationHistoryCount == 32 && gNumPlayingVoices == 7 &&
           gVoiceQueueStorage[1 + 0] == 124 && gVoiceQueueStorage[1 + 6] == 131 && gVoiceQueueStorage[33 + 6] == 10;
}
#endif

} // namespace

#if defined(GEX_HAS_TITLE_DATA) && defined(GEX_HAS_VOICE_SITUATIONS)
extern "C" {
void MainMenuControllerInit(GXObject *);
void MainMenuControllerDraw(GXObject *);
extern char *STRING_START, *STRING_PASSWORD, *STRING_EXIT;
extern int gGameLevelFlowState, gShowMapTutorials;
}

bool test_title_controller() {
    GOB_InitObjects();
    void *buttons[3]{};
    for (int i = 0; i < 3; ++i) {
        buttons[i] = LST_RemTail(&free_object_list_head);
        if (!buttons[i]) {
            std::fputs("recovered title fixture could not allocate menu buttons\n", stderr);
            MEM_DeInit();
            return false;
        }
        auto *button = static_cast<GXObject *>(buttons[i]);
        scalar_at(*button, 0x08) = 0x7b;
        scalar_at(*button, 0x98) = i + 1;
        LST_AddTail(&gLevelObjectLists[0], buttons[i]);
    }

    GXObject controller{};
    auto *gob = &controller;
    const auto text_at = [](void *button) { return static_cast<GXObject *>(button)->work_ptr_slot<const char>(1); };
    gGameFrameCounter = 10;
    MainMenuControllerInit(gob);
    const bool ready = STRING_START && STRING_PASSWORD && STRING_EXIT && text_at(buttons[0]) == STRING_START &&
                       text_at(buttons[1]) == STRING_PASSWORD && text_at(buttons[2]) == STRING_EXIT &&
                       scalar_at(*static_cast<GXObject *>(buttons[0]), 0xa0) == 2 &&
                       scalar_at(*static_cast<GXObject *>(buttons[0]), 0xa4) == 3;
    gGameFrameCounter += 14;
    MainMenuControllerDraw(gob);
    const bool waited = !scalar_at(controller, 0x70);
    ++gGameFrameCounter;
    scalar_at(controller, 0xb0) = 1;
    reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] = 1;
    MainMenuControllerDraw(gob);
    const bool started = scalar_at(controller, 0x70) == 1 && gGameLevelFlowState == 2 && gCurrentLevelIndex == 55 &&
                         gCurrentLevelId == 49 && gShowMapTutorials;
    reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] = 0;
    MEM_DeInit();
    if (!ready || !waited || !started)
        std::fputs("recovered title controller did not bind buttons, time the intro, or enter the hub\n", stderr);
    return ready && waited && started && !gArchiveFreeMemoryMarker;
}
#endif

bool test_encounter_script_initialization() {
    unsigned char scripts[3]{};
    constexpr unsigned target = encounter_secondary_scripts * 4;
    alignas(int) unsigned char asset[gex::retail_block_bytes]{};
    auto **sectors = gex::allocate_sector_table(1);
    if (!sectors) {
        std::fputs("could not allocate encounter script sector table\n", stderr);
        return false;
    }
    sectors[0] = asset;
    auto *load = asset + 8;
    auto *packed = asset + 0x20;
    for (unsigned i = 0; i < encounter_secondary_scripts; ++i)
        gex::write_archive_word(packed + i * 4, target + (i == encounter_secondary_scripts - 1));
    gex::write_archive_word(asset + 0x18, 0x21);
    gex::write_archive_word(load + 4, 0x19);
    GXObject player{};
    GXObject encounter{};
    encounter.set_load_data(load);
    scalar_at(encounter, 0x98) = 0x40;

    auto *oldPlayer = gPlayerObject;
    const int oldDrawState = gObjectPalWaitFadeStateFlag;
    auto *oldEmitter = gObjectEncounterEmitterCameraTarget;
    auto *oldTarget = gObjectEncounterController;
    gPlayerObject = &player;
    gObjectPalWaitFadeStateFlag = 1;
    encounter_scripts[0] = {&scripts[2], {31}};
    encounter_scripts[encounter_primary_scripts + 1] = {&scripts[2], {47}};
    gObjectEncounterEmitterCameraTarget = &encounter;
    encounter_event_controller_init(&encounter, 1);
    const bool resetOnly = gObjectEncounterEmitterCameraTarget == nullptr &&
                           encounter_scripts[encounter_primary_scripts].script == nullptr;
    encounter_event_controller_init(&encounter, 0);

    const EncounterScript active = from_entity_script(encounter.gob_scripts[0]);
    const bool loaded =
        encounter_scripts[encounter_primary_scripts].script == packed + target &&
        encounter_scripts[encounter_primary_scripts + encounter_secondary_scripts - 1].script == packed + target + 1 &&
        active.script == &scripts[2] && active.state[0] == 31 && gObjectEncounterController == &encounter &&
        (scalar_at(player, 0xe0) & 0x40) && (scalar_at(encounter, 0xe0) & 0x40);

    encounter_scripts[encounter_primary_scripts + 1] = {&scripts[2], {47}};
    gex::write_archive_word(packed + 4, 0);
    gex::write_archive_word(packed, target + 1);
    encounter_event_controller_init(&encounter, 0);
    const bool stopped = encounter_scripts[encounter_primary_scripts].script == packed + target + 1 &&
                         encounter_scripts[encounter_primary_scripts + 1].script == &scripts[2] &&
                         encounter_scripts[encounter_primary_scripts + 1].state[0] == 47;

    gPlayerObject = oldPlayer;
    gObjectPalWaitFadeStateFlag = oldDrawState;
    gObjectEncounterEmitterCameraTarget = oldEmitter;
    gObjectEncounterController = oldTarget;
    std::fill_n(encounter_scripts, encounter_primary_scripts + encounter_secondary_scripts, EncounterScript{});
    gex::release_sector_table(sectors);
    if (!resetOnly || !loaded || !stopped)
        std::fputs("recovered encounter did not initialize its script bank and camera targets\n", stderr);
    return resetOnly && loaded && stopped;
}

bool test_object_pools() {
    GOB_InitObjects();
    CLD_InitCollides();
    auto check = [](const char *name, bool value) {
        if (!value)
            std::fprintf(stderr, "test_object_pools failed: %s\n", name);
        return value;
    };
    const bool ok =
        check("FreeMemory==2", gArchiveFreeMemoryMarker == 2) &&
        check("ObjectsMem", GOB_ObjectsMem == gex::list_pointer(&free_object_list_head, 0)) &&
        check("complete_pool(GXObject)", complete_pool(free_object_list_head, sizeof(GXObject))) &&
        check("complete_pool(Collide)", complete_pool(gFreeCollisionObjects, 3 * sizeof(void *))) &&
        check("empty(gCollisionObjects)", empty_list(gCollisionObjects)) &&
        check("empty(objectLists)", std::all_of(gLevelObjectLists, gLevelObjectLists + 10, empty_list)) &&
        check("empty(CollideObject)", std::all_of(gCollisionObjectsByType, gCollisionObjectsByType + 12, empty_list)) &&
        check("test_object_lookup", test_object_lookup()) &&
        check("test_hub_object_lookup", test_hub_object_lookup()) &&
        check("test_tile_contour_lookup", test_tile_contour_lookup()) &&
        check("test_packed_block_animations", test_packed_block_animations()) &&
        check("test_player_effect_palettes", test_player_effect_palettes()) &&
        check("test_rez_palette", test_rez_palette()) && check("test_script_palette", test_script_palette()) &&
        check("test_player_contact_history", test_player_contact_history()) &&
        check("test_face_crawl_support_samples", test_face_crawl_support_samples()) &&
        check("test_pending_remote_order", test_pending_remote_order()) &&
        check("test_object_271_contact_offset", test_object_271_contact_offset()) &&
        check("test_encounter_effect_storage", test_encounter_effect_storage()) &&
        check("test_turtle_attack_selection", test_turtle_attack_selection()) &&
        check("test_parallax_cache_reuse", test_parallax_cache_reuse()) &&
        check("test_map_player_transition", test_map_player_transition()) &&
        check("test_map_path_cursor", test_map_path_cursor()) &&
        check("test_object_dispatch", test_object_dispatch()) &&
        check("test_collision_lifecycle", test_collision_lifecycle()) &&
        check("test_collision_type_opcode", test_collision_type_opcode()) &&
        check("test_collision_priority_dispatch", test_collision_priority_dispatch()) &&
        check("test_pending_swallow", test_pending_swallow()) &&
        check("test_clear_midpoint_opcode", test_clear_midpoint_opcode());
    MEM_DeInit();
    if (!ok || gArchiveFreeMemoryMarker) {
        std::fputs("recovered object or collision pool startup differs\n", stderr);
        return false;
    }
#ifdef GEX_HAS_LEVEL_SELECTOR
    if (!test_level_selector_tables())
        return false;
#endif
#ifdef GEX_HAS_TITLE_DATA
    if (!test_password_round_trip() || !test_script_font())
        return false;
#endif
#ifdef GEX_HAS_HUB_TV
    if (!test_hub_tv_animation())
        return false;
#endif
#ifdef GEX_HAS_STATE_NAMES
    if (!test_player_transition_initializers())
        return false;
#endif
#ifdef GEX_HAS_RESULTS_UI
    if (!test_results_voice_animation())
        return false;
#endif
#ifdef GEX_HAS_PLAYER_EFFECTS
    if (!test_level_effect_registration())
        return false;
#endif

    std::fill_n(gLevelStartDoorFlags, 144, 1);
    gPlayerHitPointCount = gPlayerMaxHitPoints = gPlayerExtraLifeCount = 1;
    gCollectibleFlyCount = gPlayerCollisionTileResolutionLethalContactsState = 1;
    InitPlayer();
    const bool player_ready =
        gPlayerHitPointCount == 3 && gPlayerMaxHitPoints == 3 && gPlayerExtraLifeCount == 3 &&
        gEatenObjectQueue[0] == -1 &&
        std::all_of(gEatenObjectQueue, gEatenObjectQueue + 3, [](int n) { return n == -1; }) &&
        gCollectibleFlyCount == 0 && gPlayerCollisionTileResolutionLethalContactsState == 0 &&
        std::all_of(gLevelStartDoorFlags, gLevelStartDoorFlags + 144, [](unsigned char n) { return n == 0; }) &&
        std::all_of(object256_draw_palette_table, object256_draw_palette_table + 6, [](unsigned n) { return n == 4; });
    if (!player_ready)
        std::fputs("recovered player startup state differs\n", stderr);
    const bool intros_ready = test_object_introductions();
    if (!intros_ready)
        std::fputs("recovered immediate or scrolling object introductions differ\n", stderr);
#ifdef GEX_HAS_PLAYER_STATES
    if (!test_tile_hazards())
        return false;
    if (!test_player_facing()) {
        std::fputs("recovered player facing differs from retail\n", stderr);
        return false;
    }
    if (!test_camera_scroll()) {
        std::fputs("recovered camera scroll overrides or bounds differ\n", stderr);
        return false;
    }
#endif
    const bool progress_ready = test_remote_progress();
    if (!progress_ready)
        std::fputs("recovered remote progress storage is not shared\n", stderr);
    const bool bonus_ready = test_bonus_progress();
    if (!bonus_ready)
        std::fputs("recovered bonus-level progress storage is not shared\n", stderr);
    const bool random_ready = test_retail_crt_random();
    if (!random_ready)
        std::fputs("recovered object did not use the retail CRT random sequence\n", stderr);
    if (!test_rez_noise()) {
        std::fputs("recovered rez noise differs from the retail per-frame sequence\n", stderr);
        return false;
    }
    if (!test_six_part_encounter()) {
        std::fputs("recovered encounter tick differs from the retail six-part object update\n", stderr);
        return false;
    }
    if (!test_turtle_segment_history()) {
        std::fputs("recovered turtle history differs from the retail last-segment update\n", stderr);
        return false;
    }
#ifdef GEX_HAS_VOICE_SITUATIONS
    if (!test_voice_situation_queue()) {
        std::fputs("recovered voice situations did not use the retail queue layout\n", stderr);
        return false;
    }
#endif
    const bool projection_ready = test_projection_origins();
    if (!projection_ready)
        std::fputs("recovered projection origins or zoom history differ\n", stderr);
    const bool scripts_ready =
        test_script_work_register() && test_packed_script_operands() && test_script_numeric_wrapping();
#ifdef GEX_HAS_SCRIPT_TABLES
    if (!test_script_global_array() || !test_native_script_dispatch())
        return false;
#endif
    return player_ready && intros_ready && progress_ready && bonus_ready && random_ready && projection_ready &&
           scripts_ready;
}
