#include "gex/engine/unaligned.h"
#include "gex/engine/font.h"
#include "gex/engine/image_cache.h"
#include "gex/engine/render_api.h"
#include "gex/platform/renderer.h"
extern "C" {
void TXT_LoadFont(void *level, void *fileHandle, int LEV) {
    auto *font = static_cast<GexFont *>(level);
    font->first = 0x20;
    font->last = 0x7f;
    font->spacing = -1;
    void *fileMemory = FNT_Load(fileHandle, LEV);
    font->data = static_cast<unsigned char *>(fileMemory);
    font->graphics = static_cast<char *>(fileMemory) + 4;
    if (gGraphicsTxtStateFlag == 0)
        gGraphicsTxtStateFlag = level;
    Rect16 drawCache;
    drawCache.x = 0x3f0;
    drawCache.y = 0x180;
    drawCache.w = gex::byte_offset_ref<short>((char *)fileMemory + 0x324) >> 2;
    drawCache.h = gex::byte_offset_ref<short>((char *)fileMemory + 0x326);
    gex_renderer_upload_vram(drawCache, static_cast<char *>(fileMemory) + 0x328, VramPixelEncoding::native);
    gFontAtlasUOffset = (char)drawCache.x << 2;
    gFontAtlasVOffset = (char)drawCache.y;
    unsigned short temp = drawCache.x;
    temp &= 0x3c0;
    temp >>= 2;
    temp |= drawCache.y & 0x100;
    gFontAtlasTexturePage = (short)temp >> 4;
    image_cache_evict_overlapping_slots(&drawCache, 1);
}
}