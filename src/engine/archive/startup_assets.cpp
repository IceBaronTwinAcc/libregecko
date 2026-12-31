#include "gex/engine/archive_api.h"
#include "gex/engine/archive_file.h"
#include "gex/engine/render_api.h"

namespace {
gex::ArchiveDirectory idl_directory{};
}

extern "C" {
gex::ArchiveDirectory *gArchiveIdlDirectory = &idl_directory;
char kStrArchiveStartupAssetsIdlGex000Idl[] = "IDL\\GEX000.IDL";
char kStrArchiveStartupAssetsCDIOHaveDOpenFilesOnClos[] = "CDIO: have %d open Files on CloseFileSystem\n";
const unsigned char *gIDL;
void *gGraphicsTxtStateFlag;
int gGraphicsTxtCounter, gGraphicsTxtStateFlagSlot2;
int *gObjectFloatingScoreTextMotionAnchor;
unsigned int gArchiveStartupAssetOffsets[23] = {
    0x1f001f00, 0x1f001f00, 0x1f001f00, 0x1f001f00, 0x80c080c0, 0x84c084c0, 0x88c088c0, 0x90c090c0,
    0x98c098c0, 0x93c093c0, 0x97c097c0, 0x9bc09bc0, 0x1f801f80, 0x1b801b80, 0x17801780, 0x13801380,
    0x18801880, 0x10801080, 0x08800880, 0x04800480, 0x00800080, 0x9f009f00, 0,
};
char gFontAtlasUOffset, gFontAtlasVOffset;
short gFontAtlasTexturePage;
void *gScriptCurrentGlob;
int GEX_IsResolving;
unsigned char **gArchiveCurrentObjectLoadBuffer;
unsigned char *pGlobOffset;
char kStrArchiveStartupAssetsLoadingGxData[] = "Loading GX Data";
char kStrArchiveStartupAssetsGlobP[] = "Glob = %p\n";
char kStrArchiveStartupAssetsAnimsScriptsPP[] = "anims & scripts = %p, %p\n";
char kStrArchiveStartupAssetsNumFramesP[] = "numFrames = %p\n";
char kStrArchiveStartupAssetsScriptsP[] = "scripts[%d] = %p\n";
char kStrArchiveStartupAssetsGxlobAnimsP[] = "gxlob_anims[%d] = %p\n";
extern const char kStrArchiveStartupAssetsResolvingGxData[] = "Resolving GX Data";
extern const char kStrArchiveStartupAssetsFreeBlocks[] = "Free blocks: %ld";
}
