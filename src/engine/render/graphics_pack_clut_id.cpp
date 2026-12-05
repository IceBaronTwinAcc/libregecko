typedef unsigned int uint;

extern "C" unsigned short graphics_pack_clut_id(uint clutX, uint clutY) {
    unsigned short index = (unsigned short)(clutX >> 4);
    index &= 0x3f;
    index |= (unsigned short)(clutY << 6);
    return index;
}
