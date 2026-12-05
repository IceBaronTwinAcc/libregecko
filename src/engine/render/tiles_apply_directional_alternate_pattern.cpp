extern "C" {
extern int gGraphicsDirectionalTilePatternOffsets[4][4][2];
extern int gGraphicsAlternateTilePatternRows[][4];
extern int gGraphicsDirectionalPatternOrigins[3][2];
void tiles_advance_alternate_variant(int x, int y, int patternTiles);
void tiles_apply_directional_alternate_pattern(int x, int y, int dir, int row, int col) {
    int n;
    int *directionOffsets;
    int *patternTiles;
    int *offsetCursor;
    int *tileCursor;

    directionOffsets = gGraphicsDirectionalTilePatternOffsets[dir][0];
    patternTiles = gGraphicsAlternateTilePatternRows[row * 3 + col];
    offsetCursor = directionOffsets;
    tileCursor = patternTiles;
    n = 4;
    do {
        tiles_advance_alternate_variant(offsetCursor[0] + x, offsetCursor[1] + y, *tileCursor);
        offsetCursor += 2;
        tileCursor++;
    } while (--n);
    if (dir != 3) {
        x += gGraphicsDirectionalPatternOrigins[dir][0];
        y += gGraphicsDirectionalPatternOrigins[dir][1];
        n = 4;
        do {
            tiles_advance_alternate_variant(directionOffsets[0] + x, directionOffsets[1] + y, *patternTiles);
            directionOffsets += 2;
            patternTiles++;
        } while (--n);
    }
}
}