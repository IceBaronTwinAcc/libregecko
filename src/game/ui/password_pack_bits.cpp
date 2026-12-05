#include "gex/engine/debug.h"
extern "C" {
extern const char kStrMenuPasswordPackPutValueDDD2XAddr[36];
extern const char kStrMenuPasswordPackErrorNumbitsDTooSmallForV[44];
extern const char kStrMenuPasswordPackStreamValueNow2X[24];

void password_pack_bits(unsigned char *stream, int value, int bitpos, int numbits) {
    unsigned char *bytePointer;
    int bitsToWriteNow;
    int shift;
    bytePointer = stream + bitpos / 8;
    TracePrintf_Debug(kStrMenuPasswordPackPutValueDDD2XAddr, value, bitpos, numbits, *bytePointer, bytePointer);
    if ((1 << numbits) <= value)
        TracePrintf_Debug(kStrMenuPasswordPackErrorNumbitsDTooSmallForV, numbits, value);
    // Merge into the existing stream so neighboring fields in a partially occupied byte are preserved.
    while (numbits) {
        bitsToWriteNow = 8 - (bitpos & 7);
        shift = bitsToWriteNow - numbits;
        if (shift < 0)
            shift = 0;
        else
            bitsToWriteNow = numbits;
        bitpos += bitsToWriteNow;
        numbits -= bitsToWriteNow;
        *bytePointer++ |= (unsigned char)((unsigned char)((1 << bitsToWriteNow) - 1) & (unsigned char)value) << shift;
        value >>= bitsToWriteNow;
    }
    TracePrintf_Debug(kStrMenuPasswordPackStreamValueNow2X, bytePointer[-1]);
}
}
