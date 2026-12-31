#include "gex/engine/globals.h"
#include "gex/engine/level_api.h"
#include "gex/engine/render_api.h"
#include "gex/engine/render_commands.h"
#include "gex/engine/render_records.h"
#include "gex/engine/unaligned.h"
#include "gex/engine/debug.h"
#include <cstddef>
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/game/tile_attributes.h"
#include "gex/game/level_blocks.h"
#include "gex/engine/palette_source.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/engine/terrain_tiles.h"
#include "gex/engine/native_draw_cache.h"

#include "gex/game/globals.h"
#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/platform/renderer.h"
#include <vector>

// --- tiles_advance_alternate_variant ---
extern "C" {

extern "C" void tiles_advance_alternate_variant(unsigned int tileX, unsigned int tileY, int variantCount) {
    for (; variantCount != 0; variantCount--)
        SetTileToAlternate(tileX, tileY);
}
}

// --- tiles_check_horiz_forced_scroll ---
extern "C" {
void collision_kill_player_if_colliding_object(int, GXObject *);

int TILES_CheckHorizForcedScroll(GXObject *object, int (*callback)(GXObject *, unsigned char *)) {
    AngleEdges edges;
    if (gObject259CameraScrollOffset != 0) {
        if (CLD_ComputeAngleEdges(object, &edges) == 0)
            return 0;
        int delta = edges.right - gCameraXPosition;
        if (delta >= 0x1300000) {
            gPlayerTileCollisionContacted = 1;
            object->gob_xpos += 0x12f0000 - delta;
            if (callback != nullptr)
                callback(object, nullptr);
            object->gob_leftEdge = gCameraXPosition + 0x12f0000;
            if (object->gob_rightEdge != 0)
                collision_kill_player_if_colliding_object(0, object);
        }
        delta = edges.left - gCameraXPosition;
        if (delta < 0x100000) {
            gPlayerTileCollisionContacted = 1;
            object->gob_xpos += 0x110000 - delta;
            if (callback != nullptr)
                callback(object, nullptr);
            object->gob_rightEdge = gCameraXPosition + 0x110000;
            if (object->gob_leftEdge != 0)
                collision_kill_player_if_colliding_object(0, object);
        }
    }
    return 0;
}
}

// --- tiles_check_one_x_point ---
typedef int (*TileFunction)(GXObject *, unsigned char *);
extern "C" {}
extern "C" int TILES_CheckOneXPoint(void *unused, GXObject *object, TileFunction callback, int yOffset) {
    AngleEdges edges;
    int x, y, right, type;
    unsigned char *block;
    gex::TileHandler handler;
    if (!CLD_ComputeAngleEdges(object, &edges))
        return 0;
    right = (object->gob_xpos - object->gob_xold) >= 0;
    gPlayerTileCollisionContacted = 0;
    x = right ? edges.right : edges.left;
    y = object->gob_ypos + yOffset;
    block = TILES_GetBlockAddress(gBlockAnims, x, y);
    if (block) {
        object->gob_extra180[1] = x;
        object->gob_extra180[2] = y;
        type = gex::archive_half(block + 6);
        if (type <= 125) {
            if (right)
                handler = gex_tile_attributes[type].handlers[2];
            else
                handler = gex_tile_attributes[type].handlers[1];
            if (handler && handler(object, block)) {
                gPlayerTileCollisionContacted = 1;
                if (callback)
                    callback(object, block);
            }
        }
    }
    gPlayerTileCollisionContacted = 0;
    if (gObject259CameraScrollOffset) {
        if (!CLD_ComputeAngleEdges(object, &edges))
            return 0;
        x = (right ? edges.right : edges.left) - gCameraXPosition;
        if (right) {
            if (x >= 0x1300000) {
                object->gob_xpos += 0x12f0000 - x;
                gPlayerTileCollisionContacted = 1;
                if (callback) {
                    callback(object, 0);
                    return 0;
                }
            }
        } else if (x < 0x100000) {
            object->gob_xpos += 0x110000 - x;
            gPlayerTileCollisionContacted = 1;
            if (callback)
                callback(object, 0);
        }
    }
    return 0;
}

// --- tiles_check_vert_forced_scroll ---
extern "C" {
int TILES_CheckVertForcedScroll(GXObject *object, int (*callback)(GXObject *, unsigned char *)) {
    AngleEdges local;
    int deltaY;

    if (gCameraPlayerVerticalOffset != 0) {
        if (CLD_ComputeAngleEdges(object, &local) == 0)
            return 0;

        deltaY = local.bottom - gCameraYPosition;
        if (deltaY >= 0xf00000) {
            object->gob_ypos += deltaY - 0xf00001;
            if (callback != 0)
                callback(object, 0);
            object->gob_topEdge = gCameraXPosition + 0xf00000;
            if (object->gob_bottomEdge != 0)
                collision_kill_player_if_colliding_object(0, object);
        }

        deltaY = local.top - gCameraYPosition;
        if (deltaY < 0) {
            object->gob_ypos -= deltaY;
            if (callback != 0)
                callback(object, 0);
            object->gob_bottomEdge = gCameraYPosition;
            if (object->gob_topEdge != 0)
                collision_kill_player_if_colliding_object(0, object);
        }
    }

    return 0;
}
}

// --- tiles_check_x_tile_clid ---
typedef int (*TileFunction)(GXObject *, unsigned char *);
extern "C" {
int TILES_CheckHorizForcedScroll(GXObject *, TileFunction);

extern int gTileDrawPendingUpdate;
}
extern "C" int TILES_CheckXTileClid(void *unused, GXObject *object, TileFunction callback) {
    int endY;
    int right;
    AngleEdges edges;
    int x, y, type;
    unsigned char *block;
    gex::TileHandler handler;
    gTileDrawAlternateMode = 0;
    gTileDrawPendingUpdate = 0;
    gPlayerTileCollisionContacted = 0;
    gPlayerTileCollisionSurfaceHeight = -1;
    if (!CLD_ComputeAngleEdges(object, &edges))
        return 0;
    right = (object->gob_xpos - object->gob_xold) >= 0;
    y = edges.top + 0x80000;
    endY = edges.bottom - 0x80000;
    for (;;) {
        gTileDrawAlternateMode++;
        CLD_ComputeAngleEdges(object, &edges);
        if (right)
            x = edges.right;
        else
            x = edges.left;
        block = TILES_GetBlockAddress(gBlockAnims, x, y);
        if (block) {
            object->gob_extra180[1] = x;
            object->gob_extra180[2] = y;
            type = gex::archive_half(block + 6);
            if (type <= 125) {
                if (right)
                    handler = gex_tile_attributes[type].handlers[2];
                else
                    handler = gex_tile_attributes[type].handlers[1];
                if (handler && handler(object, block) && callback) {
                    gPlayerTileCollisionContacted = 1;
                    if (!callback(object, block))
                        break;
                }
            }
        }
        if (gTileDrawAlternateMode == 1 && !gPlayerTileCollisionContactCount)
            gTileDrawPendingUpdate = 1;
        if (y == endY)
            break;
        y += 0x200000;
        if (y > endY)
            y = endY;
    }
    y = edges.top + 0x80000;
    for (;;) {
        CLD_ComputeAngleEdges(object, &edges);
        if (right)
            x = edges.left;
        else
            x = edges.right;
        block = TILES_GetBlockAddress(gBlockAnims, x, y);
        if (block) {
            object->gob_extra180[1] = x;
            object->gob_extra180[2] = y;
            type = gex::archive_half(block + 6);
            if (type <= 125) {
                if (right)
                    handler = gex_tile_attributes[type].handlers[1];
                else
                    handler = gex_tile_attributes[type].handlers[2];
                if (handler && handler(object, block) && callback)
                    callback(object, block);
            }
        }
        if (y == endY)
            break;
        y += 0x200000;
        if (y > endY)
            y = endY;
    }
    gPlayerTileCollisionContacted = 0;
    CLD_ComputeAngleEdges(object, &edges);
    if (right)
        object->gob_extra180[1] = edges.right;
    else
        object->gob_extra180[1] = edges.left;
    TILES_CheckHorizForcedScroll(object, callback);
    return 0;
}

// --- tiles_check_y_tile_clid ---
typedef int (*TileFunction)(GXObject *, unsigned char *);
extern "C" {
int TILES_CheckVertForcedScroll(GXObject *, TileFunction);
}
extern "C" int TILES_CheckYTileClid(void *unused, GXObject *object, TileFunction callback) {
    int endY;
    int movingDown;
    AngleEdges edges;
    int x, y, tileType;
    unsigned char *block;
    gex::TileHandler tileHandler;
    gTileDrawAlternateMode = 0;
    if (!CLD_ComputeAngleEdges(object, &edges))
        return 0;
    movingDown = (object->gob_ypos - object->gob_yold) >= 0;
    y = edges.left + 0x80000;
    endY = edges.right - 0x80000;
    for (;;) {
        gTileDrawAlternateMode++;
        CLD_ComputeAngleEdges(object, &edges);
        if (movingDown)
            x = edges.top;
        else
            x = edges.bottom;
        block = TILES_GetBlockAddress(gBlockAnims, y, x);
        if (block) {
            object->gob_extra180[1] = y;
            object->gob_extra180[2] = x;
            tileType = gex::archive_half(block + 6);
            if (tileType <= 125) {
                if (movingDown)
                    tileHandler = gex_tile_attributes[tileType].handlers[3];
                else
                    tileHandler = gex_tile_attributes[tileType].handlers[4];
                if (tileHandler && tileHandler(object, block) && callback && !callback(object, block))
                    break;
            }
        }
        if (y == endY)
            break;
        y += 0x200000;
        if (endY < y)
            y = endY;
    }
    y = edges.left + 0x80000;
    for (;;) {
        gTileDrawAlternateMode++;
        CLD_ComputeAngleEdges(object, &edges);
        if (movingDown)
            x = edges.bottom;
        else
            x = edges.top;
        block = TILES_GetBlockAddress(gBlockAnims, y, x);
        if (block) {
            object->gob_extra180[1] = y;
            object->gob_extra180[2] = x;
            tileType = gex::archive_half(block + 6);
            if (tileType <= 125) {
                if (movingDown)
                    tileHandler = gex_tile_attributes[tileType].handlers[4];
                else
                    tileHandler = gex_tile_attributes[tileType].handlers[3];
                if (tileHandler && tileHandler(object, block) && callback && !callback(object, block))
                    break;
            }
        }
        if (y == endY)
            break;
        y += 0x200000;
        if (endY < y)
            y = endY;
    }
    CLD_ComputeAngleEdges(object, &edges);
    if (movingDown)
        object->gob_extra180[2] = edges.bottom;
    else
        object->gob_extra180[2] = edges.top;
    TILES_CheckVertForcedScroll(object, callback);
    return 0;
}

// --- tiles_get_alternate_tile_slot ---
// VC4 orders commutative operands/registers by internal symbol numbering,

extern "C" {
extern "C" unsigned char *tiles_get_alternate_tile_slot(const gex::LevelState *level, unsigned int xPos,
                                                        unsigned int yPos) {
    auto *block = gex::resolve_level_slot(*level, gex::terrain_grid_slot(*level, xPos, yPos));
    return block ? block + gex::terrain_cell_offset(xPos, yPos) : nullptr;
}
}

// --- tiles_get_block_address ---
extern "C" {
extern unsigned char gLevelBoundaryLeftBlock[16], gLevelBoundaryRightBlock[16], gLevelBoundaryTopBlock[16],
    gLevelBoundaryBottomBlock[16];
unsigned char *TILES_GetBlockAddress(const gex::LevelState *level, int tileX, int tileY) {
    if (tileX < 0)
        return gLevelBoundaryLeftBlock;
    if (gex::map_width(*level) <= tileX)
        return gLevelBoundaryRightBlock;
    if (tileY < 0)
        return gLevelBoundaryTopBlock;
    if (gex::map_height(*level) <= tileY)
        return gLevelBoundaryBottomBlock;
    return check_wall_collision_inner(level, tileX, tileY);
}
}

// --- tiles_lookup_block_descriptor ---
extern "C" unsigned char *check_wall_collision_inner(const gex::LevelState *level, unsigned int x, unsigned int y) {
    const auto *block = gex::resolve_level_slot(*level, gex::terrain_grid_slot(*level, x, y));
    if (!block)
        return gex::block_row(*level, 0);

    const auto tile = gex::archive_half(block + gex::terrain_cell_offset(x, y));
    return gex::block_for_tile(*level, tile);
}

// --- tiles_queue_clipped_draw_packets ---
extern "C" int abs(int);
struct SpritePacket {
    unsigned words[5];
};
extern "C" void tiles_set_packet_vram_offset(void *, int, int, unsigned int);

namespace {
struct TerrainDraw {
    union {
        gex::SpriteDraw sprite;
        gex::TexturedQuadDraw quad;
    };
    bool is_quad;

    explicit TerrainDraw(gex::SpriteDraw draw) : sprite(draw), is_quad(false) {}
    explicit TerrainDraw(gex::TexturedQuadDraw draw) : quad(draw), is_quad(true) {}
};

// Match the two insertion points used by RM_LinkLoPriCels and RM_LinkHiPriCels.
auto &direct_terrain() {
    static std::vector<TerrainDraw> queues[2];
    return queues;
}
} // namespace

void reset_direct_terrain() {
    for (auto &queue : direct_terrain())
        queue.clear();
}

void submit_direct_terrain(bool high_priority) {
    auto &queue = direct_terrain()[high_priority];
    for (const auto &draw : queue) {
        if (draw.is_quad)
            gex_renderer_draw_textured_quad(&draw.quad);
        else
            gex_renderer_draw_sprite(&draw.sprite);
    }
    queue.clear();
}

extern "C" void draw_tiles_inner(const unsigned char *tileData, const gex::LevelState *level, int xPos, int yPos)

{
    unsigned char boolean_1;
    unsigned short packetPalette;
    short signed_1;
    int cameraClipOffset;
    int horizontalCameraClip;
    int verticalCameraClip;
    int verticalCameraClipLimit;
    int cleanTileId;
    [[maybe_unused]] int unusedTileValue;
    int clippedTileCount;
    unsigned short spriteWidth;
    unsigned short tileFlagsOrIndex;
    int *packetWords;
    int *packetHeader;
    int *packetTail;
    int *quadPacketTail;
    unsigned short tilePacketScratch[4];
    const unsigned char *tileMapCell;
    int *packetPayload;
    int **packetListTail;
    int screenX;
    int visibleColumns;
    int visibleRows;
    unsigned int spriteHeight;
    unsigned short *materialSlot;
    unsigned int drawColor;
    int remainingColumns;
    int rowSkip;
    short signed_2;

    auto *direct_queues = gex_renderer_uses_direct_submission() ? direct_terrain() : nullptr;
    cameraClipOffset = abs((int)gCameraPreviousFrameXPosition);
    horizontalCameraClip = cameraClipOffset * 0x20000;
    verticalCameraClip = abs((int)gGraphicsTilesStateFlagSlot3);
    verticalCameraClipLimit = verticalCameraClip * 0x20000;
    drawColor = ((unsigned int)gPaletteFadeInitialRed * 0x100 + (unsigned int)gPaletteFadeInitialGreen) * 0x100 +
                (unsigned int)gPaletteFadeInitialBlue;
    tilePacketScratch[0] = 0xffff;
    tilePacketScratch[1] = 0xffff;
    const int viewportLeftFixed = gGraphicsRenderMode << 16;
    const int viewportRightFixed = (gGraphicsViewportWidth > 0 ? gGraphicsViewportWidth : 320) << 16;
    const int rightBlockClipFixed = viewportRightFixed - 0x1000000;
    if ((xPos < horizontalCameraClip + viewportRightFixed) && (yPos < verticalCameraClipLimit + 0xf00000)) {
        tileMapCell = tileData + 8;
        visibleColumns = 8;
        visibleRows = 8;
        if (xPos < viewportLeftFixed - horizontalCameraClip) {
            clippedTileCount = (horizontalCameraClip + xPos - viewportLeftFixed + 0x1f0000) >> 0x15;
            tileMapCell = tileMapCell - 2 * clippedTileCount;
            visibleColumns = clippedTileCount + 8;
            xPos = xPos + clippedTileCount * -0x200000;
        }
        if (horizontalCameraClip + rightBlockClipFixed <= xPos) {
            visibleColumns = visibleColumns - ((xPos + cameraClipOffset * -0x20000 - rightBlockClipFixed) >> 0x15);
        }
        if (yPos < -verticalCameraClipLimit) {
            cameraClipOffset = (yPos + verticalCameraClipLimit + 0x1f0000) >> 0x15;
            tileMapCell = tileMapCell - cameraClipOffset * 16;
            visibleRows = cameraClipOffset + 8;
            yPos = yPos + cameraClipOffset * -0x200000;
        }
        if (verticalCameraClipLimit + -0x100000 <= yPos) {
            visibleRows = visibleRows - ((yPos + verticalCameraClip * -0x20000 + 0x100000) >> 0x15);
        }
        rowSkip = 8 - visibleColumns;
        do {
            remainingColumns = visibleColumns;
            screenX = xPos;
            do {
                const auto tileId = gex::archive_half(tileMapCell);
                tileFlagsOrIndex = tileId;
                if (tileFlagsOrIndex != 0) {
                    const auto *descriptor = gex::block_for_tile(*level, tileId);
                    tilePacketScratch[2] = 2;
                    tileFlagsOrIndex = gex::archive_half(descriptor);
                    do {
                        const auto &spriteRecord = level->tiles[tileFlagsOrIndex & 0xfff];
                        const auto *asset = spriteRecord.asset;
                        if (asset && gex::archive_half(asset + 0x14) && !(gex::archive_word(asset + 8) & 0x80000000u)) {
                            boolean_1 = asset[0x16];
                            spriteHeight = (unsigned int)asset[0x17];
                            const auto slot = static_cast<int16_t>(gex::archive_half(gex::cache_tag(asset + 0x12)));
                            const auto cacheKey = static_cast<uint32_t>(gGraphicsRmTextureCacheEntries[slot].id);
                            const auto material = static_cast<uint16_t>(cacheKey);
                            const auto uv = static_cast<uint16_t>(cacheKey >> 16);
                            const auto row = static_cast<uint8_t>(cacheKey >> 24);
                            const bool high_priority = (tileFlagsOrIndex & 0x2000) != 0;
                            if (!direct_queues) {
                                packetListTail = high_priority ? &gDrawunk4Data : &gDraw4Data;
                                materialSlot = tilePacketScratch + (high_priority ? 0 : 1);
                            }
                            if ((asset[0x10] & 3) != 2) {
                                cleanTileId =
                                    select_tile_clean_one(spriteRecord.data, VramPixelEncoding::little_endian);
                                tilePacketScratch[3] = (unsigned short)cleanTileId;
                            }
                            spriteWidth = (unsigned short)boolean_1;
                            signed_1 = (short)((unsigned int)yPos >> 0x10);
                            signed_2 = (short)((unsigned int)screenX >> 0x10);
                            if (direct_queues) {
                                const bool flip_x = (tileFlagsOrIndex & 0x4000) != 0;
                                const bool flip_y = (tileFlagsOrIndex & 0x8000) != 0;
                                const auto offset_x = static_cast<int16_t>(gex::archive_half(asset + 0x18));
                                const auto offset_y = static_cast<int16_t>(gex::archive_half(asset + 0x1a));
                                const int x =
                                    signed_2 + gCameraPreviousFrameXPosition + (flip_x ? 0x20 - offset_x : offset_x);
                                const int y =
                                    signed_1 + gGraphicsTilesStateFlagSlot3 + (flip_y ? 0x20 - offset_y : offset_y);
                                const auto u = static_cast<uint8_t>(uv);
                                const auto clut =
                                    static_cast<uint16_t>((asset[0x10] & 3) == 2 ? 0 : tilePacketScratch[3]);
                                const auto blend = static_cast<uint8_t>((material >> 5) & 3);
                                const bool semi = (spriteRecord.flags & 0x8080u) != 0;
                                const auto step_dx = static_cast<int16_t>(-gCameraPreviousFrameXPosition);
                                const auto step_dy = static_cast<int16_t>(-gGraphicsTilesStateFlagSlot3);
                                auto &queue = direct_queues[high_priority];
                                if (!flip_x && !flip_y) {
                                    queue.emplace_back(gex::SpriteDraw{static_cast<int16_t>(x), static_cast<int16_t>(y),
                                                                       boolean_1, static_cast<int16_t>(spriteHeight), u,
                                                                       row, material, clut, gPaletteFadeInitialBlue,
                                                                       gPaletteFadeInitialGreen, gPaletteFadeInitialRed,
                                                                       blend, semi, true, step_dx, step_dy});
                                } else {
                                    const auto x0 = static_cast<int16_t>(x);
                                    const auto y0 = static_cast<int16_t>(y);
                                    const auto x1 = static_cast<int16_t>(x + (flip_x ? -spriteWidth : spriteWidth));
                                    const auto y1 = static_cast<int16_t>(y + (flip_y ? -static_cast<int>(spriteHeight)
                                                                                     : static_cast<int>(spriteHeight)));
                                    const auto u0 = static_cast<uint16_t>(u);
                                    const auto v0 = static_cast<uint16_t>(row);
                                    const auto u1 = static_cast<uint16_t>(static_cast<unsigned>(u) + boolean_1);
                                    const auto v1 = static_cast<uint16_t>(static_cast<unsigned>(row) + spriteHeight);
                                    queue.emplace_back(gex::TexturedQuadDraw{{x0, x1, x0, x1},
                                                                             {y0, y0, y1, y1},
                                                                             {u0, u1, u0, u1},
                                                                             {v0, v0, v1, v1},
                                                                             material,
                                                                             clut,
                                                                             gPaletteFadeInitialBlue,
                                                                             gPaletteFadeInitialGreen,
                                                                             gPaletteFadeInitialRed,
                                                                             blend,
                                                                             semi,
                                                                             step_dx,
                                                                             step_dy,
                                                                             255,
                                                                             true});
                                }
                            } else if ((tileFlagsOrIndex & 0xc000) == 0) {
                                packetWords = reserve_draw_words(10);
                                packetPayload = packetWords + 5;
                                auto &sprite = *reinterpret_cast<gex::SpriteCommand *>(packetWords);
                                sprite = {};
                                gex::set_packet_color(
                                    sprite,
                                    ((-(unsigned int)((spriteRecord.flags & 0x8080U) == 0) & 0xfe000000) + 0x66000000) |
                                        drawColor);
                                *(short *)(packetWords + 2) =
                                    signed_2 + static_cast<int16_t>(gex::archive_half(asset + 0x18));
                                gex::byte_offset_ref<short>((char *)packetWords + 10) =
                                    signed_1 + static_cast<int16_t>(gex::archive_half(asset + 0x1a));
                                *(unsigned short *)(packetWords + 4) = spriteWidth;
                                gex::byte_offset_ref<short>((char *)packetWords + 0x12) = (short)spriteHeight;
                                sprite.u = static_cast<std::uint8_t>(uv);
                                sprite.v = row;
                                gex::byte_offset_ref<unsigned short>((char *)packetWords + 0xe) = tilePacketScratch[3];
                                packetHeader = packetWords;
                                packetTail = packetPayload;
                                *(SpritePacket *)packetTail = *(const SpritePacket *)packetHeader;
                                *(short *)(packetWords + 7) += gCameraPreviousFrameXPosition;
                                gex::byte_offset_ref<short>((char *)packetWords + 0x1e) =
                                    gex::byte_offset_ref<short>((char *)packetWords + 0x1e) +
                                    gGraphicsTilesStateFlagSlot3;
                                if (*materialSlot == material) {
                                    **packetListTail = tile_packet_link(packetPayload);
                                    *packetListTail = packetPayload;
                                } else {
                                    packetHeader = reserve_draw_words(6);
                                    *materialSlot = material;
                                    tiles_set_packet_vram_offset(packetHeader, 0, 1, material);
                                    packetTail = packetHeader + 3;
                                    packetHeader[4] = packetHeader[1];
                                    packetHeader[5] = packetHeader[2];
                                    *packetTail = tile_packet_link(packetPayload);
                                    **packetListTail = tile_packet_link(packetTail);
                                    *packetListTail = packetPayload;
                                }
                            } else {
                                packetPalette = tilePacketScratch[3];
                                packetWords = reserve_draw_words(0x14);
                                auto &quad = *reinterpret_cast<gex::TexturedQuadCommand *>(packetWords);
                                quad = {};
                                gex::set_packet_color(
                                    quad,
                                    ((-(unsigned int)((spriteRecord.flags & 0x8080U) == 0) & 0xfe000000) + 0x2e000000) |
                                        drawColor);
                                if ((tileFlagsOrIndex & 0x4000) == 0) {
                                    *(short *)(packetWords + 2) =
                                        static_cast<int16_t>(gex::archive_half(asset + 0x18)) + signed_2;
                                    gex::byte_offset_ref<short>((char *)packetWords + 10) =
                                        (signed_1 - static_cast<int16_t>(gex::archive_half(asset + 0x1a))) + 0x20;
                                    *(unsigned short *)(packetWords + 4) =
                                        static_cast<int16_t>(gex::archive_half(asset + 0x18)) + signed_2 + spriteWidth;
                                    gex::byte_offset_ref<short>((char *)packetWords + 0x12) =
                                        (signed_1 - static_cast<int16_t>(gex::archive_half(asset + 0x1a))) + 0x20;
                                    *(short *)(packetWords + 6) =
                                        static_cast<int16_t>(gex::archive_half(asset + 0x18)) + signed_2;
                                    gex::byte_offset_ref<short>((char *)packetWords + 0x1a) =
                                        ((signed_1 - static_cast<int16_t>(gex::archive_half(asset + 0x1a))) -
                                         (short)spriteHeight) +
                                        0x20;
                                    *(unsigned short *)(packetWords + 8) =
                                        static_cast<int16_t>(gex::archive_half(asset + 0x18)) + signed_2 + spriteWidth;
                                    gex::byte_offset_ref<short>((char *)packetWords + 0x22) =
                                        ((signed_1 - static_cast<int16_t>(gex::archive_half(asset + 0x1a))) -
                                         (short)spriteHeight) +
                                        0x20;
                                } else {
                                    if ((tileFlagsOrIndex & 0x8000) != 0) {
                                        *(short *)(packetWords + 2) =
                                            (signed_2 - static_cast<int16_t>(gex::archive_half(asset + 0x18))) + 0x20;
                                        gex::byte_offset_ref<short>((char *)packetWords + 10) =
                                            (signed_1 - static_cast<int16_t>(gex::archive_half(asset + 0x1a))) + 0x20;
                                        *(unsigned short *)(packetWords + 4) =
                                            ((signed_2 - static_cast<int16_t>(gex::archive_half(asset + 0x18))) -
                                             spriteWidth) +
                                            0x20;
                                        gex::byte_offset_ref<short>((char *)packetWords + 0x12) =
                                            (signed_1 - static_cast<int16_t>(gex::archive_half(asset + 0x1a))) + 0x20;
                                        *(short *)(packetWords + 6) =
                                            (signed_2 - static_cast<int16_t>(gex::archive_half(asset + 0x18))) + 0x20;
                                        gex::byte_offset_ref<short>((char *)packetWords + 0x1a) =
                                            ((signed_1 - static_cast<int16_t>(gex::archive_half(asset + 0x1a))) -
                                             (short)spriteHeight) +
                                            0x20;
                                        *(unsigned short *)(packetWords + 8) =
                                            ((signed_2 - static_cast<int16_t>(gex::archive_half(asset + 0x18))) -
                                             spriteWidth) +
                                            0x20;
                                        gex::byte_offset_ref<short>((char *)packetWords + 0x22) =
                                            ((signed_1 - static_cast<int16_t>(gex::archive_half(asset + 0x1a))) -
                                             (short)spriteHeight) +
                                            0x20;
                                    } else {
                                        *(short *)(packetWords + 2) =
                                            (signed_2 - static_cast<int16_t>(gex::archive_half(asset + 0x18))) + 0x20;
                                        gex::byte_offset_ref<short>((char *)packetWords + 10) =
                                            static_cast<int16_t>(gex::archive_half(asset + 0x1a)) + signed_1;
                                        *(unsigned short *)(packetWords + 4) =
                                            ((signed_2 - static_cast<int16_t>(gex::archive_half(asset + 0x18))) -
                                             spriteWidth) +
                                            0x20;
                                        gex::byte_offset_ref<short>((char *)packetWords + 0x12) =
                                            static_cast<int16_t>(gex::archive_half(asset + 0x1a)) + signed_1;
                                        *(short *)(packetWords + 6) =
                                            (signed_2 - static_cast<int16_t>(gex::archive_half(asset + 0x18))) + 0x20;
                                        gex::byte_offset_ref<short>((char *)packetWords + 0x1a) =
                                            static_cast<int16_t>(gex::archive_half(asset + 0x1a)) + signed_1 +
                                            (short)spriteHeight;
                                        *(unsigned short *)(packetWords + 8) =
                                            ((signed_2 - static_cast<int16_t>(gex::archive_half(asset + 0x18))) -
                                             spriteWidth) +
                                            0x20;
                                        gex::byte_offset_ref<short>((char *)packetWords + 0x22) =
                                            static_cast<int16_t>(gex::archive_half(asset + 0x1a)) + signed_1 +
                                            (short)spriteHeight;
                                    }
                                }
                                tileFlagsOrIndex = material;
                                gex::byte_offset_ref<unsigned short>((char *)packetWords + 0x16) = tileFlagsOrIndex;
                                *materialSlot = tileFlagsOrIndex;
                                gex::byte_offset_ref<unsigned short>((char *)packetWords + 0xe) = packetPalette;
                                *(char *)(packetWords + 3) = (char)uv;
                                gex::byte_offset_ref<unsigned char>((char *)packetWords + 0xd) = row;
                                *(unsigned char *)(packetWords + 5) = (char)uv + boolean_1 + -1;
                                gex::byte_offset_ref<unsigned char>((char *)packetWords + 0x15) = row;
                                *(char *)(packetWords + 7) = (char)uv;
                                gex::byte_offset_ref<char>((char *)packetWords + 0x1d) =
                                    static_cast<char>(row) + (char)spriteHeight + -1;
                                *(unsigned char *)(packetWords + 9) = (char)uv + boolean_1 + -1;
                                gex::byte_offset_ref<char>((char *)packetWords + 0x25) =
                                    static_cast<char>(row) + (char)spriteHeight + -1;
                                gex::store_native_u16(reinterpret_cast<unsigned char *>(packetWords) +
                                                          gex::kTexturedQuadOpacityOffset,
                                                      0);
                                packetHeader = packetWords + 10;
                                packetTail = packetWords;
                                quadPacketTail = packetHeader;
                                *(QuadPacket *)quadPacketTail = *(const QuadPacket *)packetTail;
                                if (gCameraPreviousFrameXPosition != 0) {
                                    *(short *)(packetWords + 0xc) += gCameraPreviousFrameXPosition;
                                    *(short *)(packetWords + 0xe) += gCameraPreviousFrameXPosition;
                                    *(short *)(packetWords + 0x10) += gCameraPreviousFrameXPosition;
                                    *(short *)(packetWords + 0x12) += gCameraPreviousFrameXPosition;
                                }
                                if (gGraphicsTilesStateFlagSlot3 != 0) {
                                    gex::byte_offset_ref<short>((char *)packetWords + 0x32) =
                                        gex::byte_offset_ref<short>((char *)packetWords + 0x32) +
                                        gGraphicsTilesStateFlagSlot3;
                                    gex::byte_offset_ref<short>((char *)packetWords + 0x3a) =
                                        gex::byte_offset_ref<short>((char *)packetWords + 0x3a) +
                                        gGraphicsTilesStateFlagSlot3;
                                    gex::byte_offset_ref<short>((char *)packetWords + 0x42) =
                                        gex::byte_offset_ref<short>((char *)packetWords + 0x42) +
                                        gGraphicsTilesStateFlagSlot3;
                                    gex::byte_offset_ref<short>((char *)packetWords + 0x4a) =
                                        gex::byte_offset_ref<short>((char *)packetWords + 0x4a) +
                                        gGraphicsTilesStateFlagSlot3;
                                }
                                **packetListTail = tile_packet_link(packetHeader);
                                *packetListTail = packetHeader;
                            }
                        }
                        tilePacketScratch[2] = tilePacketScratch[2] + -1;
                        tileFlagsOrIndex = gex::archive_half(descriptor + 8);
                    } while (tilePacketScratch[2] != 0);
                }
                screenX = screenX + 0x200000;
                tileMapCell = tileMapCell + 2;
                remainingColumns = remainingColumns + -1;
            } while (remainingColumns != 0);
            yPos = yPos + 0x200000;
            tileMapCell = tileMapCell + 2 * rowSkip;
            visibleRows = visibleRows + -1;
        } while (visibleRows != 0);
    }
    return;
}

// --- tiles_set_packet_vram_offset ---
typedef unsigned int uint;
extern "C" {
void tiles_set_packet_vram_offset(void *tilePacket, int tileRow, int baseOffset, uint tileColumn)

{

    auto &command = *static_cast<gex::DrawModeCommand *>(tilePacket);
    const unsigned mode = static_cast<unsigned>(baseOffset - 0xf8000 + tileRow * 2) * 0x200 + (tileColumn & 0x1ff);
    command.mode = static_cast<std::uint16_t>(mode);
    command.flags = static_cast<std::uint8_t>(mode >> 16);
    command.opcode = static_cast<std::uint8_t>(mode >> 24);
    command.reserved = 0;
    return;
}
}

// --- tiles_trace_removal_coordinates ---

extern "C" const char kGraphicsTilesRemovalCoordinatesFormat[];

extern "C" int tiles_trace_removal_coordinates(GXObject *object) {
    TracePrintf_Debug(kGraphicsTilesRemovalCoordinatesFormat, object->gob_extra180[1] / 2097152,
                      object->gob_extra180[2] / 2097152);
    return 0;
}
