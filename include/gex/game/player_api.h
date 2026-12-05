#pragma once

#include "gex/game/globals.h"
#include "gex/game/object.h"

typedef struct TurnStep {
    int dx;
    int dy;
} TurnStep;

extern "C" {
extern TurnStep gPlayerSideCrawlMotionOffsets[16];
extern unsigned char gLevelStartDoorFlags[144];
extern unsigned int gNumPlayerBubbles;
extern unsigned int gPlayerBonusRemoteCollectionMask;
extern GXObject *gPlayerObject;
extern int gPlayerWallBounceVelocity;
void GX_ResetRotAndScale(GXObject *object);
void InitPlayerBounceFall(GXObject *player);
void InitPlayerDuckSpin(GXObject *player);
void InitPlayerFaceStick(GXObject *player);
void InitPlayerFalling(void **player);
void InitPlayerGoThruTube(GXObject *player);
void InitPlayerJumpTongueLash(GXObject *player);
void InitPlayerJumpTongueLashUp(GXObject *player);
void InitPlayerPlatSideCrawl(GXObject *player);
void InitPlayerRun(GXObject *player);
void InitPlayerStand(GXObject *gob);
void InitPlayerStandJump(void **player);
void InitPlayerStandJumpStart(GXObject *player);
void InitPlayerTailSlash(GXObject *player);
void InitPlayerTongueLash(GXObject *player);
void InitPlayerTongueUp(GXObject *player);
void InitPlayerUnDucking(GXObject *player);
void InitPlayerWalk(GXObject *player);
void LoadGex(void);
void PlayerBounceUnFall(void *player);
unsigned int PlayerBreakSomething(GXObject *playerObject);
void PlayerDamage(void);
void PlayerDucking(GXObject *player);
void PlayerGoThruTube(GXObject *player);
void PlayerJumpTongueLash(GXObject *player);
void PlayerKill(void);
void PlayerLaunchTailBounce(GXObject *player);
void PlayerRunFall(GXObject *player);
void PlayerRunJumpStart(GXObject *player);
void PlayerRunTurn(GXObject *player);
void PlayerShrinkToTube(GXObject *player);
void PlayerSkid(void *player);
void PlayerSlide45(GXObject *player);
void PlayerSlide45Jump(GXObject *player);
void PlayerStandJump(GXObject *player);
void PlayerStandJumpStart(GXObject *player);
void PlayerStartFromCamera(GXObject *player);
void PlayerStartTailSlashImpl(GXObject *player);
void PlayerTongueUp(GXObject *player);
void PlayerWalk(GXObject *player);
void ResetPlayerHP();
void player_apply_horizontal_target_correction(GXObject *playerObject);
int player_check_face_crawl_support(void **playerObject);
void player_collect_face_crawl_support_samples(void *player);
int player_get_face_crawl_input_angle(GXObject *gexAddress);
int player_has_full_face_crawl_support_left(GXObject *player);
int player_has_full_face_crawl_support_right(GXObject *player);
int player_has_full_face_crawl_support_top(GXObject *playerObject);
void player_init_falling_motion(GXObject *player);
int player_play_voice_clip_if_enabled(int voice);
void player_position_caught_object_at_mouth(GXObject *playerObject);
void player_probe_face_crawl_support(void *player);
int player_probe_facing_tile_attribute_57(GXObject *player);
void player_process_caught_object(void);
void player_reset_powerups(GXObject *player);
void player_start_standing_jump(GXObject *gex);
int player_try_air_to_face_crawl(GXObject *playerObject);
int player_try_air_tongue_lash(GXObject *playerObject);
int player_try_ground_action(GXObject *player);
}
