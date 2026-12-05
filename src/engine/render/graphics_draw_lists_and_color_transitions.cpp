#include "gex/engine/render_api.h"
#include "gex/engine/graphics_storage.h"

// --- graphics_request_transition_backdrop ---
extern "C" volatile unsigned char gTransitionBackdropRequested;
extern "C" void graphics_request_transition_backdrop(void) {
    gTransitionBackdropRequested = 1;
}

// --- graphics_reset_draw_packet_pool ---
extern "C" {

void graphics_reset_draw_packet_pool(void) {
    gTileDrawArenaStart = gex::draw_packets;
    gTileDrawArenaEnd = gex::draw_packets + gex::draw_packet_words;
    gTileDrawPacketCursor = gex::draw_packets;
}
}

// --- graphics_reset_neutral_modulation ---
extern "C" {
extern "C" void graphics_reset_neutral_modulation() {
    int c = 0x808080;
    gGraphicsGraphicsResolveSpriteModulationColorStateFlag = c;
    c = 0x80;
    gPaletteFadeInitialRed = (unsigned char)c;
    gPaletteFadeInitialGreen = (unsigned char)c;
    gPaletteFadeInitialBlue = (unsigned char)c;
    c = 0x800000;
    gPaletteFadeCurrentBlue = c;
    gPaletteFadeCurrentGreen = c;
    gPaletteFadeCurrentRed = c;
}
}

// --- graphics_step_color_transition ---
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

void graphics_step_color_transition(void) {
    int changed;
    if (!gObjectPalWaitFadeStateFlag)
        return;
    changed = 0;
    if (gPaletteFadeCurrentRed < gFadeTargetRedFixed) {
        changed = 1;
        gPaletteFadeCurrentRed += gFadeStepRedFixed;
        if (gPaletteFadeCurrentRed > gFadeTargetRedFixed)
            gPaletteFadeCurrentRed = gFadeTargetRedFixed;
        gPaletteFadeInitialBlue = gPaletteFadeCurrentRed >> 16;
    } else if (gPaletteFadeCurrentRed > gFadeTargetRedFixed) {
        changed = 1;
        gPaletteFadeCurrentRed += gFadeStepRedFixed;
        if (gPaletteFadeCurrentRed < gFadeTargetRedFixed)
            gPaletteFadeCurrentRed = gFadeTargetRedFixed;
        gPaletteFadeInitialBlue = gPaletteFadeCurrentRed >> 16;
    }
    if (gPaletteFadeCurrentGreen < gFadeTargetGreenFixed) {
        changed = 1;
        gPaletteFadeCurrentGreen += gFadeStepGreenFixed;
        if (gPaletteFadeCurrentGreen > gFadeTargetGreenFixed)
            gPaletteFadeCurrentGreen = gFadeTargetGreenFixed;
        gPaletteFadeInitialGreen = gPaletteFadeCurrentGreen >> 16;
    } else if (gPaletteFadeCurrentGreen > gFadeTargetGreenFixed) {
        changed = 1;
        gPaletteFadeCurrentGreen += gFadeStepGreenFixed;
        if (gPaletteFadeCurrentGreen < gFadeTargetGreenFixed)
            gPaletteFadeCurrentGreen = gFadeTargetGreenFixed;
        gPaletteFadeInitialGreen = gPaletteFadeCurrentGreen >> 16;
    }
    if (gPaletteFadeCurrentBlue < gFadeTargetBlueFixed) {
        changed = 1;
        gPaletteFadeCurrentBlue += gFadeStepBlueFixed;
        if (gPaletteFadeCurrentBlue > gFadeTargetBlueFixed)
            gPaletteFadeCurrentBlue = gFadeTargetBlueFixed;
        gPaletteFadeInitialRed = gPaletteFadeCurrentBlue >> 16;
    } else if (gPaletteFadeCurrentBlue > gFadeTargetBlueFixed) {
        changed = 1;
        gPaletteFadeCurrentBlue += gFadeStepBlueFixed;
        if (gPaletteFadeCurrentBlue < gFadeTargetBlueFixed)
            gPaletteFadeCurrentBlue = gFadeTargetBlueFixed;
        gPaletteFadeInitialRed = gPaletteFadeCurrentBlue >> 16;
    }
    gGraphicsGraphicsResolveSpriteModulationColorStateFlag =
        (gPaletteFadeInitialRed * 256 + gPaletteFadeInitialGreen) * 256 + gPaletteFadeInitialBlue;
    if (!changed)
        gObjectPalWaitFadeStateFlag = 0;
}
}

// --- graphics_swap_frame_buffers ---
extern "C" {
void *graphics_pass_through_buffer_index(void *);
}
extern "C" {
void *graphics_present_and_invalidate_palette_cache(void *);
}

extern "C" {
void graphics_swap_frame_buffers(void) {
    gGraphicsActiveBufferIndex = gGraphicsActiveBufferIndex ^ 1;
    graphics_present_and_invalidate_palette_cache(gGraphicsDisplayViewports[gGraphicsActiveBufferIndex]);
    graphics_pass_through_buffer_index(gGraphicsDrawEnvironments[gGraphicsActiveBufferIndex]);
    return;
}
}

// --- graphics_terminate_draw_lists ---
extern "C" {

void graphics_terminate_draw_lists(void) {
    *gGraphicsGraphicsPrepareBackgroundPacketsPointer |= 0xffffff;
}
}
