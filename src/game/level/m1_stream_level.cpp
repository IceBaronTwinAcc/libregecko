#include "gex/game/globals.h"
#include "gex/game/level_entry.h"
#include "gex/engine/debug.h"

#include "gex/engine/block_requests.h"
#include "gex/game/level_state.h"
#include "gex/engine/audio_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/string_resources.h"
#ifdef __EMSCRIPTEN__
#include "gex/platform/timer.h"
#endif
extern "C" {
extern int gLevelStreamingResourceIndex;
extern unsigned char **gLevelStreamingResourcePointerTable;
extern unsigned char *gLevelStreamingResourceCursor;
extern char kStrLevelRuntimeLoadingSfxSamples[];
extern char kStrLevelRuntimeWaitingSoundLoad[];
extern char kStrLevelRuntimeWaitingTilesLoad[];
extern char kStrLevelRuntimeWaitingPreloadedLoad[];
extern char kStrLevelRuntimeWaitingLevelLoad[];
extern char kStrLevelRuntimeWaitingMusicLoad[];
extern char kStrLevelRuntimeWaitingSpeechLoad[];
extern char kStrLevelRuntimeWaitingGxLoad[];
extern char kStrLevelRuntimeWaitingGxIdleLoad[];
extern char kStrLevelRuntimeFinishedLoading[];

extern int gLevelBonusMusicTracks[], gLevelStandardMusicTracks[];

extern const int kLevelStreamingRetryResourceIndexes[3];
extern int gLevelBonusVoiceTracks[], gLevelLevelVoiceTracks[], gLevLoadingUnk, gSpeechRelated,
    gLevelResultsMusicTracks[], gLevelTitleMusicTracks[];

void snd_release_level_sound_blocks(unsigned char **);
void rm_load_textures(void *, unsigned int);
void gob_load_textures(void *, unsigned int);
int MUS_QueuePlay(int);
int music_readiness_stub(void);
void VFX_Update(void);
int GX_Resolve(void);
void IDL_SetIdle(int);
int IDL_Resolve(void);

int M1_StreamLevel(gex::LevelState *level) {
    int isComplete = 0, trackId, isReady;
    unsigned char **table;
    uint32_t link;
    UTL_ReallyRandom(2);
    UTL_ReallyRandom32();
    switch (gLevelStreamLoadStage) {
    case 0:
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeLoadingSfxSamples));
        // Section 1 holds unused PlayStation SPU sound banks (PC/DC use SFX/gex.sfx),
        // which stage 1 immediately frees via snd_release_level_sound_blocks(); skip loading it.
        gLevelStreamingResourceIndex = 0;
        gLevelStreamLoadStage++;
        break;
    case 1:
        gLevelM1StreamLevelPointer = kStrLevelRuntimeWaitingSoundLoad;
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntime), kStrLevelRuntimeWaitingSoundLoad);
        if (gLevelStreamingResourceIndex) {
            if (!gLevelStreamingResourceCursor)
                break;
            gLevelStreamingResourceIndex = 0;
            table = gLevelStreamingResourcePointerTable;
            gLevelStreamingResourceIndex = M1_OpenLevelFile(level->directory, 2, &gLevelStreamingResourcePointerTable,
                                                            &gLevelStreamingResourceCursor);
            snd_release_level_sound_blocks(table);
            gLevelStreamLoadStage++;
            break;
        }
        gLevelStreamingResourceIndex =
            M1_OpenLevelFile(level->directory, 2, &gLevelStreamingResourcePointerTable, &gLevelStreamingResourceCursor);
        gLevelStreamLoadStage++;
        break;
    case 2:
        gLevelM1StreamLevelPointer = kStrLevelRuntimeWaitingTilesLoad;
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntime), kStrLevelRuntimeWaitingTilesLoad);
        if (gLevelStreamingResourceIndex) {
            if (!gLevelStreamingResourceCursor)
                break;
            gLevelStreamingResourceIndex = 0;
            table = gLevelStreamingResourcePointerTable;
            link = gex::archive_word(gLevelStreamingResourceCursor);
            gLevelStreamingResourceIndex = M1_OpenLevelFile(level->directory, 3, &gLevelStreamingResourcePointerTable,
                                                            &gLevelStreamingResourceCursor);
            rm_load_textures(table, link);
            gLevelStreamLoadStage++;
            break;
        }
        gLevelStreamingResourceIndex =
            M1_OpenLevelFile(level->directory, 3, &gLevelStreamingResourcePointerTable, &gLevelStreamingResourceCursor);
        gLevelStreamLoadStage++;
        break;
    case 3:
        gLevelM1StreamLevelPointer = kStrLevelRuntimeWaitingPreloadedLoad;
        if (gLevelStreamingResourceIndex) {
            if (!gLevelStreamingResourceCursor)
                break;
            gLevelStreamingResourceIndex = 0;
            table = gLevelStreamingResourcePointerTable;
            link = gex::archive_word(gLevelStreamingResourceCursor);
            gob_load_textures(table, link);
            BLOC_LoadBlocks(level->directory, 4, &level->sectors, &level->map);
            gLevelStreamLoadStage++;
            break;
        }
        BLOC_LoadBlocks(level->directory, 4, &level->sectors, &level->map);
        gLevelStreamLoadStage++;
        break;
    case 4:
        gLevelM1StreamLevelPointer = kStrLevelRuntimeWaitingLevelLoad;
        if (!level->map)
            break;
        if (gLevelStreamingLevelIndex == 0x3f) {
            gMenuMainStateFlag = gAudioSoundEffectsPlaybackEnabled;
            gAudioSoundEffectsPlaybackEnabled = 1;
            gLevelObjectListEnd = gAudioVoiceEffectsPlaybackEnabled;
            gAudioVoiceEffectsPlaybackEnabled = 1;
            gLevelLoadedObjectListEnd = gAudioMusicPlaybackEnabled;
            gAudioMusicPlaybackEnabled = 1;
        }
        if (!M1_IsLoadingMapLevel && !gLevelMusicLoadState) {
            switch (gLevelStreamingLevelIndex) {
            case 0x42:
                trackId = gLevelBonusMusicTracks[gLevelEntryMetadataTable[gCurrentLevelId].info & 0xf];
                break;
            case 0x44:
                trackId = gLevelStandardMusicTracks[gLevelEntryMetadataTable[gCurrentLevelId].info & 0xf];
                break;
            default:
                trackId = gLevelEntryMetadataTable[gLevelStreamingLevelIndex].rest[2];
                break;
            }
            if (trackId) {
                M1_MusicTrack = trackId;
                MUS_QueuePlay(trackId);
                M1_NextMusicTrack = gLevelEntryMetadataTable[gLevelStreamingLevelIndex].rest[3];
            }
        }
        gLevelStreamLoadStage++;
        break;
    case 5:
        gLevelM1StreamLevelPointer = kStrLevelRuntimeWaitingMusicLoad;
        if (M1_MusicTrack && !music_readiness_stub())
            break;
        if (!M1_IsLoadingMapLevel) {
            if (gDemoQueued) {
                ASYNC_LoadFileToMem(gArchiveIdlDirectory,
                                    kLevelStreamingRetryResourceIndexes[gLevelStreamingRetryCount],
                                    gLevelDemoSequenceReadRequest, gLevelGexTable, 0x3800);
                gDemoQueued = 0;
                gDemoShowing = 1;
            } else {
                if (gLevelStreamingLevelIndex == 0x44) {
                    if (gLevelEntryMetadataTable[gLevelStreamingLevelIndex].info & 0x200) {
                        gLevLoadingUnk = UTL_ReallyRandom(3);
                        gSpeechRelated = gLevelBonusVoiceTracks[gLevLoadingUnk];
                    } else {
                        gSpeechRelated = gLevelLevelVoiceTracks[gLevelEntryMetadataTable[gCurrentLevelId].info & 0xf];
                    }
                } else {
                    gSpeechRelated = gLevelEntryMetadataTable[gLevelStreamingLevelIndex].rest[4];
                }
                if (gSpeechRelated) {
                    VSIT_ForceVoiceSituation(gSpeechRelated);
                    VFX_Update();
                }
            }
        }
        gLevelStreamLoadStage++;
        break;
    case 6:
        gLevelM1StreamLevelPointer = kStrLevelRuntimeWaitingSpeechLoad;
        if (gDemoShowing)
            isReady = ASYNC_DoneLoading(gLevelDemoSequenceReadRequest);
        else if (gSpeechRelated) {
            VFX_Update();
            isReady = VSIT_ForcedVoiceSituationReady();
        } else
            isReady = 1;
        if (!isReady) {
#ifdef __EMSCRIPTEN__
            // Yield so the cooperative sound worker and WebAudio can finish the active voice clip.
            gex_sleep(1);
#endif
            break;
        }
        gSpeechRelated = 0;
        if (gLevelEntryMetadataTable[gLevelStreamingLevelIndex].info & 0x10)
            LoadGex();
        gLevelStreamLoadStage++;
        break;
    case 7:
        gLevelM1StreamLevelPointer = kStrLevelRuntimeWaitingGxLoad;
        if (!GX_Resolve())
            break;
        if (!M1_IsLoadingMapLevel) {
            if (gLevelStreamingLevelIndex == 0x44) {
                if (gLevelEntryMetadataTable[gLevelStreamingLevelIndex].info & 0x200)
                    trackId = gLevelResultsMusicTracks[gLevLoadingUnk];
                else
                    trackId = gLevelTitleMusicTracks[gLevelEntryMetadataTable[gCurrentLevelId].info & 0xf];
            } else {
                trackId = gLevelEntryMetadataTable[gLevelStreamingLevelIndex].rest[5];
            }
            if (gLevelPlayerStandTable || trackId)
                IDL_SetIdle(gLevelPlayerStandTable ? gLevelPlayerStandTable : trackId);
        }
        gLevelStreamLoadStage++;
        break;
    case 8:
        gLevelM1StreamLevelPointer = kStrLevelRuntimeWaitingGxIdleLoad;
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntime), kStrLevelRuntimeWaitingGxIdleLoad);
        if (!IDL_Resolve())
            break;
        gLevelStreamLoadStage++;
        break;
    case 9:
        gLevelM1StreamLevelPointer = kStrLevelRuntimeFinishedLoading;
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntime), kStrLevelRuntimeFinishedLoading);
        isComplete = 1;
        gLevelEntryMetadataTable[0x44].info &= ~0x200;
        break;
    }
    return isComplete;
}
}
