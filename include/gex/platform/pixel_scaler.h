#pragma once

#include <cstdint>

namespace gex {

struct FitRect {
    int x{0};
    int y{0};
    int w{0};
    int h{0};
};

struct SharpPrescale {
    int sx{1};
    int sy{1};
};

// Computes the destination rectangle inside (out_w, out_h) for a logical framebuffer of (src_w, src_h)
// according to GexImageFit (Fit, Crop, or Integer).
FitRect compute_image_fit_rect(int src_w, int src_h, int out_w, int out_h, int image_fit);

// Computes integer prescale factors for Sharp Bilinear (nearest integer prescale -> linear final scale).
SharpPrescale compute_sharp_bilinear_scale(int src_w, int src_h, int dst_w, int dst_h);

// Applies guest(r)'s 2-pass Smart Bilateral filter (bilateral-2p, GPLv2+) to an ARGB8888 (0xFFRRGGBB)
// source image of size (w, h), writing the debanded result to dst. Intended to run before upscale_2x.
void deband_frame(const std::uint32_t *src, int w, int h, std::uint32_t *dst);

// Applies the selected 2x CPU upscaling filter (GEX_UPSCALE_XBRZ, GEX_UPSCALE_SUPER_XBR, GEX_UPSCALE_2XSAI)
// to an ARGB8888 (0xFFRRGGBB) source image of size (src_w, src_h), writing (src_w * 2) x (src_h * 2) pixels to dst.
// Returns true if upscaling was performed, false if upscale_filter is GEX_UPSCALE_NONE or invalid.
bool upscale_2x(int upscale_filter, const std::uint32_t *src, int src_w, int src_h, std::uint32_t *dst);

} // namespace gex
