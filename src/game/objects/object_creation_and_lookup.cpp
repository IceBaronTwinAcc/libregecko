#include "gex/game/globals.h"
#include "gex/engine/render_records.h"
#include "gex/engine/render_commands.h"
#include "gex/engine/unaligned.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "gex/game/object.h"
#include "gex/game/level_state.h"
#include "gex/game/map_groups.h"
#include "gex/engine/native_lists.h"
#include "gex/game/object_definitions.h"
#include "gex/game/object_intro.h"
#include "gex/game/object_storage.h"
#include "gex/engine/palette_source.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/engine/direct_draw.h"
#include "gex/engine/native_draw_cache.h"
#include "gex/game/level_blocks.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/sprite_image.h"

#include "gex/engine/level_api.h"
#include "gex/engine/debug.h"
#include "gex/engine/image_cache.h"
#include "gex/engine/render_api.h"
#include "gex/game/object_api.h"

// --- gob_add_map_object ---
namespace {
const std::vector<gex::MapProperty> *find_intro_properties(const unsigned char *intro) {
    if (gMainLevelState && gMainLevelState->resolved_map) {
        if (const auto *props = gMainLevelState->resolved_map->find_intro_properties(intro))
            return props;
    }
    if (gTransitionLevelState && gTransitionLevelState->resolved_map) {
        if (const auto *props = gTransitionLevelState->resolved_map->find_intro_properties(intro))
            return props;
    }
    return nullptr;
}

void store_map_property(GXObject *object, const gex::MapProperty &prop) {
    int32_t *field = object->scalar_field_ptr(static_cast<int>(prop.field_code & 0xffffu));
    if (field == nullptr)
        return;
    if ((prop.field_code & 0x80000000u) != 0)
        object->set_field_ptr(static_cast<int>(prop.field_code & 0xffffu), prop.ptr_value);
    else
        *field = prop.int_value;
}
} // namespace

extern "C" {
extern char kStrObjectRuntimeObjectTypeHasTooHigh[];
void CLD_AddObjectCollision(GXObject *, int *, int *, int *);
void GOB_CallInit(GXObject *, int);
int CLD_CheckCollisionNormal(GXObject *, GXObject *);

void GOB_AddMapObject(unsigned char *introWords, ObjectIntroTracker *introTracker) {
    const auto position = gex::archive_word(introWords);
    const auto introFlags = gex::archive_word(introWords + 4);
    const auto groupFlags = gex::archive_word(introWords + 8);
    GXObject *object;
    unsigned int groupIndex;
    unsigned int displayPriority;
    int displayFlags;
    unsigned char *childIntro;
    int value;
    ObjectIntroTracker *childTracker;
    const gex::ObjectDefinition *objectDefinition;

    object = static_cast<GXObject *>(LST_RemTail(&free_object_list_head));
    if (object != nullptr) {
        std::memset(object, 0, sizeof(GXObject));
        displayPriority = ((groupFlags & 0xf000000) >> 0x18) + 1;
        if (displayPriority >= 9) {
            assert_fail(kStrObjectRuntimeObjectTypeHasTooHigh, introFlags & 0x3fff, (int)displayPriority);
            LST_AddTail(&free_object_list_head, object);
            live_object_count = live_object_count - 1;
            return;
        }
        LST_AddTail(&gLevelObjectLists[displayPriority], object);
        value = introFlags & 0x3fff;
        object->gob_type = value;
        objectDefinition = &kGameObjectDefinitions[value];
        groupIndex = groupFlags & 0xffff;
        if (groupIndex != 0) {
            object->set_load_data(gLevelMapGroups[groupIndex - 1].glob);
        }
        object->gob_xpos = position & 0xffff0000;
        object->gob_ypos = position << 0x10;
        object->gob_xold = object->gob_xpos;
        object->gob_yold = object->gob_ypos;
        object->gob_oldContourDist = 0x7fffffff;
        displayFlags = (objectDefinition->flags & 0xfffffff0) | displayPriority;
        object->gob_flags = (groupFlags & 0xc0000000) | displayFlags;
        object->gob_xScale = 0x10000;
        object->gob_yScale = 0x10000;
        object->gob_removeRadius = introTracker->remove_radius;
        object->set_init_fn(objectDefinition->init);
        object->set_clid_fn(objectDefinition->clid);
        object->set_doit_fn(objectDefinition->doit);
        object->set_draw_fn(objectDefinition->draw);
        object->set_intro(introWords);
        object->set_intro_tracker(introTracker);
        gex::write_archive_word(introWords + 4, introFlags | 0x8000);
        CLD_AddObjectCollision(object, reinterpret_cast<int *>((objectDefinition->flags & 0xf0) >> 4),
                               reinterpret_cast<int *>((objectDefinition->flags & 0xf00) >> 8),
                               reinterpret_cast<int *>(&CLD_CheckCollisionNormal));
        if (groupIndex != 0) {
            for (const auto &prop : gLevelMapGroups[groupIndex - 1].properties)
                store_map_property(object, prop);
        }
        if (const auto *props = find_intro_properties(introWords)) {
            for (const auto &prop : *props) {
                const uint32_t fieldCode = prop.field_code;
                if ((fieldCode & 0x10000000u) != 0) {
                    const uint32_t ref = static_cast<uint32_t>(prop.int_value);
                    childTracker = M1_ObjectIntroTrackerTable[ref >> 0x10];
                    childIntro = childTracker->objects + (ref & 0xffffu) * 16;
                    if ((gex::archive_word(childIntro + 4) & 0x8000) == 0) {
                        GOB_AddMapObject(childIntro, childTracker);
                    }
                } else {
                    store_map_property(object, prop);
                }
            }
        }
        GOB_CallInit(object, 0);
        live_object_count = live_object_count + 1;
    }
}
}

// --- gob_add_object ---
extern "C" {
int CLD_CheckCollisionNormal(GXObject *, GXObject *);
void CLD_AddObjectCollision(GXObject *, int *, int *, int *);
void GOB_CallInit(GXObject *, int);

GXObject *GOB_AddObject(int objectType, int xpos, int ypos, void *gOb) {
    GXObject *object = static_cast<GXObject *>(LST_RemTail(&free_object_list_head));
    if (object != nullptr) {
        const gex::ObjectDefinition *objectData = &kGameObjectDefinitions[objectType];
        uint32_t listIndex = (objectData->flags & 0xf) + 1;
        std::memset(object, 0, sizeof(GXObject));
        LST_AddTail(&gLevelObjectLists[listIndex], object);
        object->set_load_data(gOb);
        object->gob_xpos = static_cast<int32_t>(xpos);
        object->gob_ypos = static_cast<int32_t>(ypos);
        object->gob_xold = static_cast<int32_t>(xpos);
        object->gob_yold = static_cast<int32_t>(ypos);
        object->gob_oldContourDist = 0x7fffffff;
        object->gob_flags = (objectData->flags & 0xfffffff0) | listIndex;
        object->gob_type = objectType;
        object->gob_xScale = 0x10000;
        object->gob_yScale = 0x10000;
        object->gob_removeRadius = 0xc00000;
        object->set_init_fn(objectData->init);
        object->set_clid_fn(objectData->clid);
        object->set_doit_fn(objectData->doit);
        object->set_draw_fn(objectData->draw);
        CLD_AddObjectCollision(object, reinterpret_cast<int *>((objectData->flags & 0xf0) >> 4),
                               reinterpret_cast<int *>((objectData->flags & 0xf00) >> 8),
                               reinterpret_cast<int *>(&CLD_CheckCollisionNormal));
        GOB_CallInit(object, 0);
        ++live_object_count;
    }
    return object;
}
}

// --- gob_add_object_by_index ---
extern "C" {
int CLD_CheckCollisionNormal(GXObject *, GXObject *);
void CLD_AddObjectCollision(GXObject *, int *, int *, int *);
void GOB_CallInit(GXObject *, int);

GXObject *GOB_AddObjectByIndex(int type, int x, int y, uint32_t group) {
    GXObject *object = static_cast<GXObject *>(LST_RemTail(&free_object_list_head));
    if (object) {
        int groupIdx = (group & 0xffffU) - 1;
        const gex::ObjectDefinition *definition = &kGameObjectDefinitions[type];
        uint32_t list = (definition->flags & 15U) + 1;

        std::memset(object, 0, sizeof(GXObject));
        LST_AddTail(&gLevelObjectLists[list], object);

        object->set_load_data(gLevelMapGroups[groupIdx].glob);
        object->gob_xpos = x;
        object->gob_ypos = y;
        object->gob_xold = x;
        object->gob_yold = y;
        object->gob_oldContourDist = 0x7fffffff;
        object->gob_flags = (definition->flags & 0xfffffff0U) | list;
        object->gob_type = type;
        object->gob_xScale = 0x10000;
        object->gob_yScale = 0x10000;
        object->gob_removeRadius = 0xc00000;
        object->set_init_fn(definition->init);
        object->set_clid_fn(definition->clid);
        object->set_doit_fn(definition->doit);
        object->set_draw_fn(definition->draw);

        CLD_AddObjectCollision(object, reinterpret_cast<int *>((definition->flags & 0xf0U) >> 4),
                               reinterpret_cast<int *>((definition->flags & 0xf00U) >> 8),
                               reinterpret_cast<int *>(&CLD_CheckCollisionNormal));

        for (const auto &prop : gLevelMapGroups[groupIdx].properties) {
            int32_t *field = object->scalar_field_ptr(static_cast<int>(prop.field_code & 0xffffu));
            if (field == nullptr)
                continue;
            if ((prop.field_code & 0x80000000u) != 0)
                object->set_field_ptr(static_cast<int>(prop.field_code & 0xffffu), prop.ptr_value);
            else
                *field = prop.int_value;
        }

        GOB_CallInit(object, 0);
        ++live_object_count;
    }
    return object;
}
}

// --- gob_call_init ---
extern "C" {
void GOB_CallInit(GXObject *object, int initArgument) {
    if (auto init = object->init_fn()) {
        init(object, initArgument);
    }
}
}

// --- gob_display_cel_to_quad ---
typedef unsigned char byte;
typedef unsigned short ushort;
typedef unsigned int uint;

extern "C" {
GXObFrame *GOB_GetCurrentFrameOrReset(GXObject *);
uint graphics_resolve_sprite_modulation_color(uint);
DrawCacheEntry *image_clean_one(unsigned char *);
DrawCacheEntry *image_operation(unsigned char *);
}
struct Point2S {
    short x, y;
};

extern "C" void GOB_DisplayCelToQuad(GXObject *object, int index, uint x1, uint y1, uint x2, uint y2, uint x3, uint y3,
                                     uint x4, uint y4) {
    Point2S a, b, c, d, t0, t1, t2, t3;
    short sx, sy, sxEnd, syEnd;
    int width, height, px, py;
    if (object->gob_currentFrameIndex < 0)
        return;
    auto *frame = GOB_GetCurrentFrameOrReset(object);
    if (!frame)
        return;
    void *textureOverride = object->plut();
    const bool direct = gex_renderer_uses_direct_submission();
    if (!frame->extras || index < 0)
        return;
    auto **extras = frame->extras;
    while (index > 0 && *extras) {
        --index;
        ++extras;
    }
    if (!*extras)
        return;
    auto *extra = *extras;
    const auto image = gex::read_sprite_image_header(extra->image);
    void *palette_source = extra->palette;
    uint draw_color = extra->color;
    const auto *imageSegmentCursor = extra->image + 20;
    if (!gex::archive_half(imageSegmentCursor))
        return;
    width = image.width >> 16;
    height = image.height >> 16;
    int uvkind = image.flags & 3;
    uint color = object->gob_rect ? object->gob_rect : draw_color;
    uint pixel = graphics_resolve_sprite_modulation_color(color);
    DrawCacheEntry *imageDataCursor = nullptr;
    const ImageCacheEntry *textureCursor = nullptr;
    gex::DirectTextureCursor direct_texture;
    if (image.flags & 0x40) {
        if (direct)
            direct_texture.tile = gGobTextureCacheEntries + image.cache_slot;
        else
            textureCursor = gGobTextureCacheEntries + image.cache_slot;
    } else {
        auto *cache = image.expanded ? image_operation(extra->image) : image_clean_one(extra->image);
        if (direct)
            direct_texture.image = cache;
        else
            imageDataCursor = cache;
    }
    ushort palette = 0;
    if (uvkind != 2)
        palette = (ushort)select_tile_clean_one(textureOverride ? textureOverride : palette_source,
                                                textureOverride ? gex::palette_override_encoding(textureOverride)
                                                                : VramPixelEncoding::little_endian);
    a.x = (short)((int)x1 >> 16);
    a.y = (short)((int)y1 >> 16);
    b.x = (short)((int)x2 >> 16);
    b.y = (short)((int)y2 >> 16);
    c.x = (short)((int)x3 >> 16);
    c.y = (short)((int)y3 >> 16);
    d.x = (short)((int)x4 >> 16);
    d.y = (short)((int)y4 >> 16);
    pixel |= ((color & 0x8080) < 1 ? 0xfe000000 : 0) + 0x2e000000;
    do {
        alignas(int) byte scratch[40];
        auto *command = direct ? scratch : reserve_draw_bytes(80);
        *(uint *)(command + 4) = pixel;
        *(ushort *)(command + 14) = palette;
        const auto segment = gex::read_sprite_image_segment(imageSegmentCursor);
        sx = segment.x;
        sy = segment.y;
#define LERP_X(out, from, to, num, den)                                                                                \
    do {                                                                                                               \
        if (!(num)) {                                                                                                  \
            out = from;                                                                                                \
        } else if ((den) == (num)) {                                                                                   \
            out = to;                                                                                                  \
        } else {                                                                                                       \
            if (from.x != to.x)                                                                                        \
                out.x = (short)(from.x + (int)((to.x - from.x) * (int)(num) / (int)(den)));                            \
            else                                                                                                       \
                out.x = from.x;                                                                                        \
            if (from.y != to.y)                                                                                        \
                out.y = (short)(from.y + (int)((to.y - from.y) * (int)(num) / (int)(den)));                            \
            else                                                                                                       \
                out.y = from.y;                                                                                        \
        }                                                                                                              \
    } while (0)
        LERP_X(t0, a, b, sx, width);
        LERP_X(t1, d, c, sx, width);
        if (!sy) {
            *(Point2S *)(command + 8) = t0;
        } else if (height == sy) {
            *(Point2S *)(command + 8) = t1;
        } else {
            px = (int)t0.x;
            if (t1.x != t0.x)
                px += (t1.x - t0.x) * sy / height;
            py = (int)t0.y;
            if (t1.y != t0.y)
                py += (t1.y - t0.y) * sy / height;
            *(short *)(command + 8) = (short)px;
            *(short *)(command + 10) = (short)py;
        }
        sxEnd = sx + segment.width;
        LERP_X(t0, a, b, sxEnd, width);
        LERP_X(t1, d, c, sxEnd, width);
        if (!sy) {
            *(Point2S *)(command + 16) = t0;
        } else if (height == sy) {
            *(Point2S *)(command + 16) = t1;
        } else {
            px = t0.x;
            if (t1.x != t0.x)
                px += (t1.x - t0.x) * sy / height;
            py = t0.y;
            if (t1.y != t0.y)
                py += (t1.y - t0.y) * sy / height;
            *(short *)(command + 16) = (short)px;
            *(short *)(command + 18) = (short)py;
        }
        syEnd = sy + segment.height;
        LERP_X(t2, a, b, sx, width);
        LERP_X(t3, d, c, sx, width);
        if (!syEnd) {
            *(Point2S *)(command + 24) = t2;
        } else if (height == syEnd) {
            *(Point2S *)(command + 24) = t3;
        } else {
            px = t2.x;
            if (t3.x != t2.x)
                px += (t3.x - t2.x) * syEnd / height;
            py = t2.y;
            if (t3.y != t2.y)
                py += (t3.y - t2.y) * syEnd / height;
            *(short *)(command + 24) = (short)px;
            *(short *)(command + 26) = (short)py;
        }
        LERP_X(t2, a, b, sxEnd, width);
        LERP_X(t3, d, c, sxEnd, width);
        if (!syEnd) {
            *(Point2S *)(command + 32) = t2;
        } else if (height == syEnd) {
            *(Point2S *)(command + 32) = t3;
        } else {
            px = t2.x;
            if (t3.x != t2.x)
                px += (t3.x - t2.x) * syEnd / height;
            py = t2.y;
            if (t3.y != t2.y)
                py += (t3.y - t2.y) * syEnd / height;
            *(short *)(command + 32) = (short)px;
            *(short *)(command + 34) = (short)py;
        }
#undef LERP_X
        if (direct) {
            direct_texture.write_quad_texture(command, segment.width, segment.height, color);
            gex::draw_quad_payload(command, pixel, 0, 0, &direct_texture);
            imageSegmentCursor += 8;
            continue;
        }
        ushort textureMode;
        byte u, v;
        if (image.flags & 0x40) {
            const auto id = static_cast<uint32_t>(textureCursor++->id);
            textureMode = static_cast<ushort>(id);
            u = static_cast<byte>(id >> 16);
            v = static_cast<byte>(id >> 24);
        } else {
            textureMode = imageDataCursor->clut;
            u = imageDataCursor->field12;
            v = imageDataCursor->field13;
            imageDataCursor = imageDataCursor->prev;
        }
        if (!(color & 1))
            textureMode |= 0x20;
        *(ushort *)(command + 22) = textureMode;
        gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = textureMode;
        command[12] = u;
        command[13] = v;
        command[20] = (byte)(u + segment.width - 1);
        command[21] = v;
        command[28] = u;
        command[29] = (byte)(v + segment.height - 1);
        command[36] = command[20];
        command[37] = command[29];
        gex::store_native_u16(command + gex::kTexturedQuadOpacityOffset, 0);
        *(QuadPacket *)(command + 40) = *(const QuadPacket *)command;
        *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(command + 40);
        gGraphicsGraphicsQueueSpriteDrawPacketsTable = (int *)(command + 40);
        imageSegmentCursor += 8;
    } while (gex::archive_half(imageSegmentCursor));
}

// --- gob_display_object_at_pos ---
extern "C" void GOB_DisplayObjectAtPos(GXObject *gob, int a, int b, int x, int y) {
    int oldA = gob->gob_currentFrameGroup;
    int oldB = gob->gob_currentFrameIndex;
    int oldX = gob->gob_xpos;
    int oldY = gob->gob_ypos;
    gob->gob_xpos = x;
    gob->gob_ypos = y;
    gob->gob_currentFrameIndex = b;
    gob->gob_currentFrameGroup = a;
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
    gob->gob_xpos = oldX;
    gob->gob_ypos = oldY;
    gob->gob_currentFrameIndex = oldB;
    gob->gob_currentFrameGroup = oldA;
}

// --- gob_do_it ---

extern "C" void GOB_DoIt(GXObject *object) {
    while (gex::list_pointer(object, 0) != nullptr) {
        if ((object->gob_flags & 0x100000) != 0) {
            GXObject *current = object;
            object = static_cast<GXObject *>(gex::list_pointer(object, 0));
            LST_Remove(current);
            LST_AddTail(&free_object_list_head, current);
            --live_object_count;
        } else {
            if (auto doit = object->doit_fn())
                doit(object);
            object = static_cast<GXObject *>(gex::list_pointer(object, 0));
        }
    }
}

// --- gob_draw_list ---

extern "C" void GOB_DrawList(GXObject *object) {
    while (gex::list_pointer(object, 0) != nullptr) {
        if ((object->gob_flags & 0x100000) != 0) {
            GXObject *current = object;
            object = static_cast<GXObject *>(gex::list_pointer(object, 0));
            LST_Remove(current);
            LST_AddTail(&free_object_list_head, current);
            --live_object_count;
        } else {
            if (auto draw = object->draw_fn())
                draw(object);
            if ((object->gob_flags2 & 0x2000000) == 0) {
                object->gob_lastDrawX = object->gob_xpos;
                object->gob_lastDrawY = object->gob_ypos;
            }
            object->gob_lastDrawFrame = gGameFrameCounter;
            object = static_cast<GXObject *>(gex::list_pointer(object, 0));
        }
    }
}

// --- gob_find_first_with_type ---
extern "C" GXObject *GOB_FindFirstWithType(int type) {
    ObjectList *list = gLevelObjectLists;
    do {
        GXObject *object = static_cast<GXObject *>(gex::list_pointer(list, 0));
        while (object && object->next()) {
            if (object->gob_type == type)
                return object;
            object = object->next();
        }
        ++list;
    } while (list < gLevelObjectLists + 10);
    return 0;
}

// --- gob_find_with_work0 ---
extern "C" {
GXObject *GOB_FindWithWork0(int type, int work0) {
    int found = 0;
    ObjectList *list = gLevelObjectLists;
    GXObject *gob;
    do {
        gob = static_cast<GXObject *>(list->head);
        while (gob && gob->next()) {
            if (gob->gob_type == type && gob->gob_work0 == work0) {
                found = 1;
                break;
            }
            gob = gob->next();
        }
        if (found)
            break;
        list++;
    } while (list != gLevelObjectLists + 10);
    return found ? gob : 0;
}
}

// --- gob_free_removed_objects ---
extern "C" {

extern void cld_free_removed_objects_from_all_lists();

void GOB_FreeRemovedObjects() {
    GXObject *object;
    GXObject *nextObject;
    ObjectList *listCursor;

    listCursor = gLevelObjectLists;
    cld_free_removed_objects_from_all_lists();
    do {
        object = static_cast<GXObject *>(gex::list_pointer(listCursor, 0));
        if (object->next() != nullptr) {
            do {
                nextObject = object->next();
                if ((object->gob_flags & 0x100000) != 0) {
                    LST_Remove(object);
                    LST_AddTail(&free_object_list_head, object);
                    live_object_count = live_object_count - 1;
                }
                object = nextObject;
            } while (nextObject->next() != nullptr);
        }
        ++listCursor;
    } while (listCursor < gLevelObjectLists + 10);
}
}

// --- gob_get_block_address ---
extern "C" {

const unsigned char *GOB_GetBlockAddress(const gex::LevelState *tile, int x, unsigned int y) {
    if (x >= 0 && x < gex::map_width(*gBlockAnims) && (int)y >= 0 && gex::map_height(*gBlockAnims) > (int)y) {
        return check_wall_collision_inner(tile, x, y);
    }
    return gex::block_row(*tile, 0);
}
}

// --- gob_get_current_frame ---
typedef struct GXObFrame GXObFrame;

using GXLoadObject = Glob;

extern "C" {
GXObFrame *GOB_GetCurrentFrame(GXObject *gob) {
    GXObFrame *frame;
    GXLoadObject *lob;
    frame = 0;
    lob = static_cast<GXLoadObject *>(gob->load_data());
    if (lob && gob->gob_currentFrameIndex >= 0 && gob->gob_currentFrameGroup >= 0) {
        if (lob->gxlob_version) {
            if (gob->gob_currentFrameGroup >= lob->gxlob_numAnims) {
                assert_fail(reinterpret_cast<const char *>(kStrObjectRuntimeCurrentFrameGroupOutRangeObType),
                            gob->gob_type);
                return frame;
            }
            if (gob->gob_currentFrameIndex > lob->gxlob_numFrames[gob->gob_currentFrameGroup]) {
                assert_fail(reinterpret_cast<const char *>(kStrObjectRuntimeCurrentFrameIndexOutRangeObType),
                            gob->gob_type);
                return frame;
            }
        }
        frame = lob->gxlob_anims[gob->gob_currentFrameGroup][gob->gob_currentFrameIndex];
    }
    return frame;
}
}

// --- gob_get_current_frame_with_default ---
typedef struct GXObFrame GXObFrame;

using GXLoadObject = Glob;

extern "C" {
GXObFrame *GOB_GetCurrentFrameWithDefault(GXObject *gob) {
    GXObFrame *frame = 0;
    GXLoadObject *lob = static_cast<GXLoadObject *>(gob->load_data());
    if (lob && gob->gob_currentFrameIndex >= 0 && gob->gob_currentFrameGroup >= 0) {
        if (lob->gxlob_version) {
            if (gob->gob_currentFrameGroup >= lob->gxlob_numAnims) {
                assert_fail(reinterpret_cast<const char *>(kStrObjectRuntimeCurrentFrameGroupOutRangeObType),
                            gob->gob_type);
                return frame;
            }
            if (gob->gob_currentFrameIndex > lob->gxlob_numFrames[gob->gob_currentFrameGroup]) {
                assert_fail(reinterpret_cast<const char *>(kStrObjectRuntimeCurrentFrameIndexOutRangeObType),
                            gob->gob_type);
                return frame;
            }
        }
        frame = lob->gxlob_anims[gob->gob_currentFrameGroup][gob->gob_currentFrameIndex];
        if (!frame)
            frame = lob->gxlob_anims[gob->gob_currentFrameGroup][0];
    }
    return frame;
}
}

// --- gob_get_old_frame ---
typedef struct GXObFrame GXObFrame;

using GXLoadObject = Glob;

extern "C" {
extern char gObjectCreationUnknownTypeErrorText[];
extern char gObjectCreationMissingBehaviorErrorText[];
GXObFrame *GOB_GetOldFrame(GXObject *gob) {
    GXObFrame *frame;
    GXLoadObject *lob;
    frame = 0;
    lob = static_cast<GXLoadObject *>(gob->load_data());
    if (lob && gob->gob_oldIndex >= 0 && gob->gob_oldGroup >= 0) {
        if (lob->gxlob_version) {
            if (gob->gob_oldGroup >= lob->gxlob_numAnims) {
                assert_fail(reinterpret_cast<const char *>(gObjectCreationMissingBehaviorErrorText), gob->gob_type);
                return frame;
            }
            if (gob->gob_oldIndex > lob->gxlob_numFrames[gob->gob_oldGroup]) {
                assert_fail(reinterpret_cast<const char *>(gObjectCreationUnknownTypeErrorText), gob->gob_type);
                return frame;
            }
        }
        frame = lob->gxlob_anims[gob->gob_oldGroup][gob->gob_oldIndex];
        if (!frame) {
            frame = lob->gxlob_anims[gob->gob_oldGroup][0];
        }
    }
    return frame;
}
}
