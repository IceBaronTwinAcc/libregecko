#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_record.h"
#include "gex/game/level_blocks.h"
#include "gex/game/object.h"

#include "gex/engine/level_api.h"

extern "C" {

int player_set_collision_edges_for_orientation(GXObject *);
int player_check_and_adjust_side_crawl_support(GXObject *);
void InitPlayerSideJump(GXObject *);
void InitPlayerSideTongueLash(GXObject *);
void InitPlayerSideSpin(GXObject *);
int collision_get_wall_tile_flags(void *level, int x, int y);
void player_init_inside_corner_turn_on_platform(GXObject *, int, int);
void player_init_inside_corner_turn(GXObject *, int, int);
void InitPlayerSideInside45Trans(GXObject *);
void InitPlayerSideOutside45Trans(GXObject *);
void InitPlayerSideGetup(GXObject *);
void InitPlayerSideOutside90Trans(GXObject *);
void player_init_inside_corner_turn_from_floor(GXObject *);
void InitPlayerDuck(GXObject *);
void InitPlayerSideUTurn(GXObject *);

void PlayerSideCrawl(GXObject *gob) {
    int direction;
    int didMove;
    int idle;
    int speed;
    int x;
    int y;
    int nx;
    int ny;
    int by;
    int tx;
    int d;
    int contour;
    unsigned short block;

    if (!player_set_collision_edges_for_orientation(gob))
        return;
    direction = (gob->gob_flags & 0x80000000 ? 8 : 0) | gob->gob_angle >> 21;
    if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonB &&
        !gPlayerButtonUnk10 && (direction == 6 || direction == 10 || player_check_and_adjust_side_crawl_support(gob))) {
        if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonA) {
            if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonC) {
                InitPlayerSideSpin(gob);
                return;
            }
            didMove = 0;
            speed =
                reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonL ? 0x70000 : 0x50000;
            idle = 0;
            x = gob->gob_xpos;
            y = gob->gob_ypos;
            switch (direction) {
            case 0:
                if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonUp) {
                    if (gPlayerPlayerSideCrawlPointer && gCollisionPlatformStateFlag == 3) {
                        platform_support_object = gPlayerPlayerSideCrawlPointer;
                        player_init_inside_corner_turn_on_platform(gob, 0, 1);
                    } else {
                        y -= speed;
                        ny = y - 0x180000;
                        switch (static_cast<unsigned int>(collision_get_wall_tile_flags(gBlockAnims, x, ny))) {
                        case 0xc0000000:
                            if (static_cast<unsigned int>(
                                    collision_get_wall_tile_flags(gBlockAnims, x + 0x10000, ny)) == 0xc0000000u)
                                player_init_inside_corner_turn(gob, 1, 1);
                            else {
                                gob->gob_xpos = x;
                                gob->gob_ypos = y;
                                didMove = 1;
                            }
                            break;
                        case 0xc0008000:
                            player_init_inside_corner_turn(gob, 1, 1);
                            break;
                        case 0xc2000000:
                            InitPlayerSideInside45Trans(gob);
                            break;
                        case 0xc8000000:
                            InitPlayerSideOutside45Trans(gob);
                            break;
                        case 0:
                            x += 0x10000;
                            if (static_cast<unsigned int>(collision_get_wall_tile_flags(gBlockAnims, x, ny)) ==
                                0xc0000000u)
                                player_init_inside_corner_turn(gob, 1, 1);
                            else
                                InitPlayerSideGetup(gob);
                            break;
                        }
                    }
                } else if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonDown)
                    InitPlayerSideUTurn(gob);
                else
                    idle = 1;
                break;
            case 1:
                if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonUp &&
                    !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonRight) {
                    if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonDown &&
                        !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonLeft)
                        idle = 1;
                    else
                        InitPlayerSideUTurn(gob);
                } else {
                    x += speed;
                    y -= speed;
                    switch (static_cast<unsigned int>(
                        collision_get_wall_tile_flags(gBlockAnims, x + 0x180000, y - 0x180000))) {
                    case 0xc0000000:
                        InitPlayerSideInside45Trans(gob);
                        break;
                    case 0xc2000000:
                        gob->gob_xpos = x;
                        gob->gob_ypos = y;
                        didMove = 1;
                        break;
                    case 0:
                        InitPlayerSideOutside45Trans(gob);
                        break;
                    }
                }
                break;
            case 2:
                if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonRight) {
                    if (gPlayerPlayerSideCrawlPointer && gCollisionPlatformStateFlag == 1) {
                        platform_support_object = gPlayerPlayerSideCrawlPointer;
                        player_init_inside_corner_turn_on_platform(gob, 1, 0);
                    } else {
                        x += speed;
                        nx = x + 0x180000;
                        switch (static_cast<unsigned int>(collision_get_wall_tile_flags(gBlockAnims, nx, y))) {
                        case 0xc0000000:
                            if (static_cast<unsigned int>(
                                    collision_get_wall_tile_flags(gBlockAnims, nx, y + 0x10000)) == 0xc0000000u)
                                player_init_inside_corner_turn(gob, 1, 1);
                            else {
                                gob->gob_xpos = x;
                                gob->gob_ypos = y;
                                didMove = 1;
                            }
                            break;
                        case 0xc0008000:
                            player_init_inside_corner_turn(gob, 1, 1);
                            break;
                        case 0xc1000000:
                            InitPlayerSideInside45Trans(gob);
                            break;
                        case 0xc2000000:
                            InitPlayerSideOutside45Trans(gob);
                            break;
                        case 0:
                            y += 0x10000;
                            if (static_cast<unsigned int>(collision_get_wall_tile_flags(gBlockAnims, nx, y)) ==
                                0xc0000000u)
                                player_init_inside_corner_turn(gob, 1, 1);
                            else
                                InitPlayerSideOutside90Trans(gob);
                            break;
                        }
                    }
                } else if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonLeft)
                    InitPlayerSideUTurn(gob);
                else
                    idle = 1;
                break;
            case 3:
                if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonDown &&
                    !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonRight) {
                    if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonUp &&
                        !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonLeft)
                        idle = 1;
                    else
                        InitPlayerSideUTurn(gob);
                } else {
                    x += speed;
                    y += speed;
                    switch (static_cast<unsigned int>(
                        collision_get_wall_tile_flags(gBlockAnims, x + 0x180000, y + 0x180000))) {
                    case 0xc0000000:
                        InitPlayerSideInside45Trans(gob);
                        break;
                    case 0xc1000000:
                        gob->gob_xpos = x;
                        gob->gob_ypos = y;
                        didMove = 1;
                        break;
                    case 0:
                        InitPlayerSideOutside45Trans(gob);
                        break;
                    }
                }
                break;
            case 4:
                if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonDown) {
                    y += speed;
                    by = y + 0x180000;
                    switch (static_cast<unsigned int>(collision_get_wall_tile_flags(gBlockAnims, x, by))) {
                    case 0xc0000000:
                        tx = x - 0x10000;
                        block = gex::object_block_contour(gBlockAnims, tx, by);
                        if (block && (contour = M1_GetContourDataFromID(gBlockAnims, block, tx & 0x1f0000)) != 0 &&
                            (by & 0x1f0000) >= contour - 0x10000) {
                            player_init_inside_corner_turn_from_floor(gob);
                            return;
                        }
                        by = y - 0x80000;
                        block = gex::object_block_contour(gBlockAnims, tx, by);
                        if (block && (contour = M1_GetContourDataFromID(gBlockAnims, block, tx & 0x1f0000)) != 0 &&
                            (d = y - (by & 0xffe00000) - contour + 0x190000) > 0 && d < 0x100000) {
                            player_init_inside_corner_turn_from_floor(gob);
                            return;
                        }
                        gob->gob_xpos = x;
                        gob->gob_ypos = y;
                        didMove = 1;
                        break;
                    case 0xc0008000:
                        player_init_inside_corner_turn(gob, 1, 1);
                        break;
                    case 0xc1000000:
                        InitPlayerSideOutside45Trans(gob);
                        break;
                    case 0xc4000000:
                        InitPlayerSideInside45Trans(gob);
                        break;
                    case 0:
                        if (static_cast<unsigned int>(
                                d = collision_get_wall_tile_flags(gBlockAnims, x - 0x10000, by)) != 0xc0000000u &&
                            static_cast<unsigned int>(d) != 0x80000000u &&
                            !gex::object_block_contour(gBlockAnims, x, by))
                            InitPlayerSideOutside90Trans(gob);
                        break;
                    }
                } else if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonUp)
                    InitPlayerSideUTurn(gob);
                else
                    idle = 1;
                break;
            case 5:
                if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonDown &&
                    !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonLeft) {
                    if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonUp &&
                        !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonRight)
                        idle = 1;
                    else
                        InitPlayerSideUTurn(gob);
                } else {
                    x -= speed;
                    y += speed;
                    switch (static_cast<unsigned int>(
                        collision_get_wall_tile_flags(gBlockAnims, x - 0x180000, y + 0x180000))) {
                    case 0xc0000000:
                        InitPlayerSideInside45Trans(gob);
                        break;
                    case 0xc4000000:
                        gob->gob_xpos = x;
                        gob->gob_ypos = y;
                        didMove = 1;
                        break;
                    case 0:
                        InitPlayerSideOutside45Trans(gob);
                        break;
                    }
                }
                break;
            case 6:
                InitPlayerStand(reinterpret_cast<GXObject *>(gob));
                break;
            case 7:
                if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonUp &&
                    !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonLeft) {
                    if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonDown &&
                        !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonRight)
                        idle = 1;
                    else
                        InitPlayerSideUTurn(gob);
                } else {
                    x -= speed;
                    y -= speed;
                    switch (static_cast<unsigned int>(
                        collision_get_wall_tile_flags(gBlockAnims, x - 0x180000, y - 0x180000))) {
                    case 0xc0000000:
                        InitPlayerSideInside45Trans(gob);
                        break;
                    case 0xc8000000:
                        gob->gob_xpos = x;
                        gob->gob_ypos = y;
                        didMove = 1;
                        break;
                    case 0:
                        InitPlayerSideOutside45Trans(gob);
                        break;
                    }
                }
                break;
            case 8:
                if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonUp) {
                    if (gPlayerPlayerSideCrawlPointer && gCollisionPlatformStateFlag == 3) {
                        platform_support_object = gPlayerPlayerSideCrawlPointer;
                        player_init_inside_corner_turn_on_platform(gob, 0, 1);
                    } else {
                        y -= speed;
                        ny = y - 0x180000;
                        switch (static_cast<unsigned int>(collision_get_wall_tile_flags(gBlockAnims, x, ny))) {
                        case 0xc0000000:
                            if (static_cast<unsigned int>(
                                    collision_get_wall_tile_flags(gBlockAnims, x - 0x10000, ny)) == 0xc0000000u)
                                player_init_inside_corner_turn(gob, 1, 1);
                            else {
                                gob->gob_xpos = x;
                                gob->gob_ypos = y;
                                didMove = 1;
                            }
                            break;
                        case 0xc0008000:
                            player_init_inside_corner_turn(gob, 1, 1);
                            break;
                        case 0xc1000000:
                            InitPlayerSideInside45Trans(gob);
                            break;
                        case 0xc4000000:
                            InitPlayerSideOutside45Trans(gob);
                            break;
                        case 0:
                            x -= 0x10000;
                            if (static_cast<unsigned int>(collision_get_wall_tile_flags(gBlockAnims, x, ny)) ==
                                0xc0000000u)
                                player_init_inside_corner_turn(gob, 1, 1);
                            else
                                InitPlayerSideGetup(gob);
                            break;
                        }
                    }
                } else if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonDown)
                    InitPlayerSideUTurn(gob);
                else
                    idle = 1;
                break;
            case 9:
                if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonUp &&
                    !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonRight) {
                    if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonDown &&
                        !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonLeft)
                        idle = 1;
                    else
                        InitPlayerSideUTurn(gob);
                } else {
                    x += speed;
                    y -= speed;
                    switch (static_cast<unsigned int>(
                        collision_get_wall_tile_flags(gBlockAnims, x + 0x180000, y - 0x180000))) {
                    case 0xc0000000:
                        InitPlayerSideInside45Trans(gob);
                        break;
                    case 0xc4000000:
                        gob->gob_xpos = x;
                        gob->gob_ypos = y;
                        didMove = 1;
                        break;
                    case 0:
                        InitPlayerSideOutside45Trans(gob);
                        break;
                    }
                }
                break;
            case 10:
                InitPlayerDuck(gob);
                break;
            case 11:
                if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonDown &&
                    !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonRight) {
                    if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonUp &&
                        !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonLeft)
                        idle = 1;
                    else
                        InitPlayerSideUTurn(gob);
                } else {
                    x += speed;
                    y += speed;
                    switch (static_cast<unsigned int>(
                        collision_get_wall_tile_flags(gBlockAnims, x + 0x180000, y + 0x180000))) {
                    case 0xc0000000:
                        InitPlayerSideInside45Trans(gob);
                        break;
                    case 0xc8000000:
                        gob->gob_xpos = x;
                        gob->gob_ypos = y;
                        didMove = 1;
                        break;
                    case 0:
                        InitPlayerSideOutside45Trans(gob);
                        break;
                    }
                }
                break;
            case 12:
                if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonDown) {
                    y += speed;
                    by = y + 0x180000;
                    switch (static_cast<unsigned int>(collision_get_wall_tile_flags(gBlockAnims, x, by))) {
                    case 0xc0000000:
                        tx = x + 0x10000;
                        block = gex::object_block_contour(gBlockAnims, tx, by);
                        if (block && (contour = M1_GetContourDataFromID(gBlockAnims, block, tx & 0x1f0000)) != 0 &&
                            (by & 0x1f0000) >= contour - 0x10000) {
                            player_init_inside_corner_turn_from_floor(gob);
                            return;
                        }
                        by = y - 0x80000;
                        block = gex::object_block_contour(gBlockAnims, tx, by);
                        if (block && (contour = M1_GetContourDataFromID(gBlockAnims, block, tx & 0x1f0000)) != 0 &&
                            (d = y - (by & 0xffe00000) - contour + 0x190000) > 0 && d < 0x100000) {
                            player_init_inside_corner_turn_from_floor(gob);
                            return;
                        }
                        gob->gob_xpos = x;
                        gob->gob_ypos = y;
                        didMove = 1;
                        break;
                    case 0xc0008000:
                        player_init_inside_corner_turn(gob, 1, 1);
                        break;
                    case 0xc2000000:
                        InitPlayerSideOutside45Trans(gob);
                        break;
                    case 0xc8000000:
                        InitPlayerSideInside45Trans(gob);
                        break;
                    case 0:
                        if (static_cast<unsigned int>(
                                d = collision_get_wall_tile_flags(gBlockAnims, x + 0x10000, by)) != 0xc0000000u &&
                            static_cast<unsigned int>(d) != 0x80000000u &&
                            !gex::object_block_contour(gBlockAnims, x, by))
                            InitPlayerSideOutside90Trans(gob);
                        break;
                    }
                } else if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonUp)
                    InitPlayerSideUTurn(gob);
                else
                    idle = 1;
                break;
            case 13:
                if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonDown &&
                    !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonLeft) {
                    if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonUp &&
                        !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonRight)
                        idle = 1;
                    else
                        InitPlayerSideUTurn(gob);
                } else {
                    x -= speed;
                    y += speed;
                    nx = x - 0x180000;
                    ny = y + 0x180000;
                    switch (static_cast<unsigned int>(collision_get_wall_tile_flags(gBlockAnims, nx, ny))) {
                    case 0xc0000000:
                        InitPlayerSideInside45Trans(gob);
                        break;
                    case 0xc2000000:
                        gob->gob_xpos = x;
                        gob->gob_ypos = y;
                        didMove = 1;
                        break;
                    case 0:
                        InitPlayerSideOutside45Trans(gob);
                        break;
                    }
                }
                break;
            case 14:
                if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonLeft) {
                    if (gPlayerPlayerSideCrawlPointer && gCollisionPlatformStateFlag == 2) {
                        platform_support_object = gPlayerPlayerSideCrawlPointer;
                        player_init_inside_corner_turn_on_platform(gob, 1, 0);
                    } else {
                        x -= speed;
                        nx = x - 0x180000;
                        switch (static_cast<unsigned int>(collision_get_wall_tile_flags(gBlockAnims, nx, y))) {
                        case 0xc0000000:
                            if (static_cast<unsigned int>(
                                    collision_get_wall_tile_flags(gBlockAnims, nx, y + 0x10000)) == 0xc0000000u)
                                player_init_inside_corner_turn(gob, 1, 1);
                            else {
                                gob->gob_xpos = x;
                                gob->gob_ypos = y;
                                didMove = 1;
                            }
                            break;
                        case 0xc0008000:
                            player_init_inside_corner_turn(gob, 1, 1);
                            break;
                        case 0xc2000000:
                            InitPlayerSideInside45Trans(gob);
                            break;
                        case 0xc1000000:
                            InitPlayerSideOutside45Trans(gob);
                            break;
                        case 0:
                            y += 0x10000;
                            if (static_cast<unsigned int>(collision_get_wall_tile_flags(gBlockAnims, nx, y)) ==
                                0xc0000000u)
                                player_init_inside_corner_turn(gob, 1, 1);
                            else
                                InitPlayerSideOutside90Trans(gob);
                            break;
                        }
                    }
                } else if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonRight)
                    InitPlayerSideUTurn(gob);
                else
                    idle = 1;
                break;
            case 15:
                if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonUp &&
                    !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonLeft) {
                    if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonDown &&
                        !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonRight)
                        idle = 1;
                    else
                        InitPlayerSideUTurn(gob);
                } else {
                    x -= speed;
                    y -= speed;
                    switch (static_cast<unsigned int>(
                        collision_get_wall_tile_flags(gBlockAnims, x - 0x180000, y - 0x180000))) {
                    case 0xc0000000:
                        InitPlayerSideInside45Trans(gob);
                        break;
                    case 0xc1000000:
                        gob->gob_xpos = x;
                        gob->gob_ypos = y;
                        didMove = 1;
                        break;
                    case 0:
                        InitPlayerSideOutside45Trans(gob);
                        break;
                    }
                }
                break;
            }
            if (idle) {
                if (gob->gob_currentFrameGroup != 0x58) {
                    gob->gob_currentFrameGroup = 0x58;
                    gob->gob_currentFrameIndex = 0;
                    gob->gob_work0 = 0;
                }
                gob->gob_work0 += 0x4000;
                if (gob->gob_work0 > 0x10000) {
                    gob->gob_work0 -= 0x10000;
                    gob->gob_currentFrameIndex++;
                }
            } else if (didMove) {
                if (gob->gob_currentFrameGroup != 0x49) {
                    gob->gob_currentFrameGroup = 0x49;
                    gob->gob_currentFrameIndex = 0;
                    gob->gob_work0 = 0;
                }
                gob->gob_work0 += 0x10000;
                if (gob->gob_work0 > 0x10000) {
                    gob->gob_work0 -= 0x10000;
                    gob->gob_currentFrameIndex += didMove;
                    if (gob->gob_currentFrameIndex < 0) {
                        gPlayerVoicePlaybackDelay = 0x6b;
                        gob->gob_currentFrameIndex = 7;
                    }
                    if (gob->gob_currentFrameIndex > 7)
                        gPlayerVoicePlaybackDelay = 0x6b;
                }
            }
        } else
            InitPlayerSideTongueLash(gob);
    } else
        InitPlayerSideJump(gob);
}
}