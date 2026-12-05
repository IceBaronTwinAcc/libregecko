#include "gex/game/globals.h"
#include "gex/game/encounter_scripts.h"
#include "gex/game/object_intro.h"
#include "gex/game/object_storage.h"
#include "gex/game/collision_records.h"
#include "gex/engine/render_api.h"

struct GXObject;

extern "C" {
ObjectList free_object_list_head;
ObjectList gLevelObjectLists[10];
ObjectList gFreeCollisionObjects;
ObjectList gCollisionObjects;
ObjectList gCollisionObjectsByType[12];
void *GOB_ObjectsMem;
int live_object_count, gGameFrameCounter;
int gScriptObiIntroduceAllImmediateStateFlag;
int gCollisionQueryCount;
int gCollisionCandidatePairCount, gCollisionAngleCheckState, gCollisionNormalCheckState, gCollisionProcessState;
unsigned int gObjectCollisionShapeByType[12] = {0, 0x26, 0x75a, 0x804, 4, 0xc02, 4, 0, 0x406, 4, 0x24, 0x2c};
int gPlayerTileCollisionContactCount, gPlayerTileCollisionContacted, gPlayerTileCollisionSurfaceHeight,
    gTileDrawAlternateMode, gTileDrawPendingUpdate;
int gScriptWorkRegister;
void *gScriptObjectToPlaceBehind;
unsigned char *gObjectOb229ItPointer;
EncounterScript encounter_scripts[encounter_primary_scripts + encounter_secondary_scripts];
GXObject *gObjectEncounterEmitterCameraTarget, *gObjectEncounterController;
int gObjectInitializationState = -1;
char gObjectScriptRunningState, gObjectScriptCompletionState;
int gObjectEncounterInitialWaitFrames;
EncounterScript gEncounterEventScriptState;
unsigned char *gObjectEncounterBranchTarget, *gObjectEncounterLoopTarget;
int gObjectBehaviorUpdateState;
int gObjectCollisionResponseMode = 2;
int gObjectOb261EffectScale = 0x180000, gObject261EffectActive, gObjectOb261SwingAngle, gObjectEffectUpdateState;
int gObject258EffectTimer, gObject258EffectFrame, gObject258EffectActive, gObject258EffectLoopState,
    gObject258EffectDrawState, gObject258EffectPhase;
int gObjectOb259StateValue, gObject258EffectOffsetX, gObject258EffectOffsetY, gObject258EffectScale,
    gObject258EffectVisible;
int *gObject258TrackedEffectObjects[6];
int gObject258EffectWorkValue, gObject258EffectInitialized, gObject258EffectElapsedTime;
void *gObjectOb259Pointer, *gObjectOb258Pointer, *gObjectOb258PointerSlot2;
int gObject258EffectEnabled, gObject258EffectYPosition, gObject258EffectVariant, gObject258EffectDrawCount;
void *gObjectTurtlePointer, *gObjectBossPointer;
void *gBossTrackedObjects[10];
int gObject315DiveFrameCounter, gObject315DiveHeading, gObject307SegmentCoordinates[8][4], gObject315DiveReturnHeading,
    gObject315DiveState;
int object_behavior_parameter_table[8][3];
void *gBossDiveObjectSlots[8];
int gObject307MotionPairTable[5][2], gObject307DiveProgress, gObject307DiveAcceleration,
    gObject307SegmentMotionTable[8][4];
int gObject315DivePhase, gObject307SegmentMotionPhase, gObject315DiveHitSide;
int gObject305FrameCount, gObject305SoundScheduleIndex, gObject305SoundScheduleFrames[4];
int gObject307VisibleEffectCount, gObject307VisibleObjectCount;
void *gObject306TrackedObject, *gObject307FadeController;
int gObject287ParticleFrame[64], gObject287ParticleVelocityY[64], gObject287ParticleX[64];
int gObject287ParticleVelocityX[64], gObject287ParticleY[64], gObject287ParticleActive[64];
int gObject234UpdateTicks;
GXObject *gObjectEncounterFocusTarget;
int gBeamSegmentEndX, gBeamSegmentStartX, gBeamSegmentEndY, gBeamSegmentStartY;
int gObject315DiveOriginX, gObject315DiveOriginY, gObject315Timer;
void *gObject315Head;
int gEventWaitFrames, gObject229UpdateTicks, gObject229BeamEnabled;
EncounterScript GXAniScript, gEncounterScriptHitEventState, gEncounterScriptEventState;
int gScriptObjectTypeFilterEnabled, gScriptObjectTypeFilter;
int gEncounterScriptMotionOffset, gCollectibleAnimationFrame, gCollectibleAnimationDelay, gCollectibleAnimationTicks;
int *gObjectCurrentCollisionHitArea;
unsigned char gScriptMathLessThanFlag, gScriptMathOverflowFlag, gScriptMathZeroFlag, gScriptMathNegativeFlag;
int gScriptMathOperandA, gScriptMathOperandB;
int gRezAnimationFrame, gRezAnimationStartFrame;
unsigned int gRandomStatePrimary, gRandomStateSecondary;
volatile int gRezInitializationFrame;
RezNoisePalette gRezNoisePalette;
char kStrObjectRuntimeDamageGex[] = "Damage To GEX\n";
extern const char *const gScriptEventNames[] = {
    "SCRIPT 2",
    "SCRIPT 1",
    "EVENT_GXHIT",
    "EVENT_HITRIGHT",
    "EVENT_HITLEFT",
    "EVENT_HITGROUND",
    "EVENT_HIT45UP",
    "EVENT_HIT45DOWN",
    "EVENT_LEDGERIGHT",
    "EVENT_LEDGELEFT",
    "EVENT_45RIGHT",
    "EVENT_45LEFT",
    "EVENT_PCALL",
    "EVENT_HITCEILING",
    "EVENT_HITGX",
    "EVENT_TOPWALL",
    "EVENT_GOTSPIT",
    "EVENT_HITPLAT",
    "EVENT_ENDPATH",
    "EVENT_WHACKED",
    "EVENT_HITMONSTER",
    "EVENT_HITCONTOUR",
    "EVENT_CONTOURGONE",
    "EVENT_FLAMED",
    "EVENT_BUTTONPRESSED",
    "EVENT_VOICEFINISHED",
    "EVENT_WALLBREAK",
    "EVENT_REMOVED",
};
extern const char kStrObjectRuntimeScriptP[] = "Script for '%s' at %p\n";
char kStrObjectRuntimeObjectType[] = "Object Type #%d: ";
char kStrObjectRuntimeEventHitright[] = "event_hitright\n";
extern const char kStrObjectRuntimeEventHitleft[] = "event_hitleft\n";
char kStrObjectRuntimeEventHitground[] = "event_hitground\n";
extern const char kStrObjectRuntimeEventHit45Up[] = "event_hit45up\n";
extern const char kStrObjectRuntimeEventHit45Down[] = "event_hit45down\n";
char kStrObjectRuntimeEventLedgeright[] = "event_ledgeright\n";
char kStrObjectRuntimeEventLedgeleft[] = "event_ledgeleft\n";
char kStrObjectRuntimeEvent45Right[] = "event_45right\n";
char kStrObjectRuntimeEvent45Left[] = "event_45left\n";
char kStrObjectRuntimeEventPCall[] = "event_pCall\n";
char kStrObjectRuntimeEventHitCeiling[] = "event_hitCeiling\n";
char kStrObjectRuntimeEventTopWall[] = "event_topWall\n";
char kStrObjectRuntimeEventGotSpit[] = "event_gotSpit\n";
char kStrObjectRuntimeEventEndPath[] = "event_endPath\n";
char kStrObjectRuntimeEventHitContour[] = "event_hitContour\n";
char kStrObjectRuntimeEventContourGone[] = "event_contourGone\n";
char kStrObjectRuntimeEventFlamed[] = "event_flamed\n";
extern const char kStrObjectRuntimeEventButtonpressed[] = "event_buttonpressed\n";
extern const char kStrObjectRuntimeEventVoicefinished[] = "event_voicefinished\n";
extern const char kStrObjectRuntimeEventWallBreak[] = "event_wallBreak\n";
char kStrObjectRuntimeSCRIPTMESSAGE[] = "SCRIPT MESSAGE : %s\n";
char kStrObjectRuntimeSPAWN[] = "SPAWN";
char kStrObjectRuntimeSCRIPT[] = "SCRIPT ERROR: %s\n";
void *gPlayerPlayerSideCrawlPointer, *gPlayerPlayerFaceSupportTransitionsPointer,
    *gPlayerPlayerMotionLevelUpdatesPointer, *platform_support_object, *gPlayerPlayerFaceSupportTransitionsPointerSlot2,
    *current_rider_object;
void *gTileAnimationObjects[4];
char kStrObjectRuntimeObjectTypeHasTooHigh[] = "Error: Object type %ld has too high a priority %ld\n";
char kStrObjectRuntimeCurrentFrameIndexOutRangeObType[] = "ERROR: currentFrameIndex out of range for ob type #%ld\n";
char kStrObjectRuntimeCurrentFrameGroupOutRangeObType[] = "ERROR: currentFrameGroup out of range for ob type #%ld\n";
extern const char kStrObjectRuntimeObjectTypCollideMarkedRemoval[] =
    "Error: Object Typ %ld with collide is marked for removal!!!\n";
extern const char kStrObjectRuntimeProcessingCollisionsFreeList[] = "Error: Processing collisions on free list #%ld\n";
char kStrObjectRuntimeObjectMOVEListTypCollide[] =
    "Error: Object on MOVE list of Typ %ld with collide is marked for removal!!!\n";
extern const char kStrObjectRuntimeOutCollisionObjects[] = "Out of Collision Objects\n";
extern const char kStrObjectRuntimeTryingAddCollisionRemovedObject[] =
    "Error: Trying to add collision to removed object type #%ld\n";
ObjectIntroTracker **M1_ObjectIntroTrackerTable;
}
