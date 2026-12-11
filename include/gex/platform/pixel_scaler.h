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
// The expensive filters use a worker when available; parallel=false forces serial processing.
void deband_frame(const std::uint32_t *src, int w, int h, std::uint32_t *dst, bool parallel = true);

// Applies the selected 2x CPU upscaling filter (xBRZ or Scale2x)
// to an ARGB8888 (0xFFRRGGBB) source image of size (src_w, src_h), writing (src_w * 2) x (src_h * 2) pixels to dst.
// When provided, Scale2x compares pixels from the same-sized scale2x_edges image but takes output colors from src.
// Returns true if upscaling was performed, false if upscale_filter is GEX_UPSCALE_NONE or invalid.
bool upscale_2x(int upscale_filter, const std::uint32_t *src, int src_w, int src_h, std::uint32_t *dst,
                bool parallel = true, const std::uint32_t *scale2x_edges = nullptr);

} // namespace gex
