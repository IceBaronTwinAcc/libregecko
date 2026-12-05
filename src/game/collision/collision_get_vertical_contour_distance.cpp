#include "gex/game/level_blocks.h"

extern "C" int collision_get_vertical_contour_distance(const gex::LevelState *level, int x, int y) {
    constexpr int no_contour = -0x7f000000;
    if (x < 0 || y < 0 || x >= gex::map_width(*level) || y >= gex::map_height(*level))
        return no_contour;

    const auto *block = check_wall_collision_inner(level, x, y);
    const auto height = M1_GetContourDataFromID(level, gex::archive_half(block + 2), x);
    return height ? height - 0x10000 - (y & 0x1f0000) : no_contour;
}
