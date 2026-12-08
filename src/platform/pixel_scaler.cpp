#include "gex/platform/pixel_scaler.h"
#include "gex/game/settings.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gex {

FitRect compute_image_fit_rect(int src_w, int src_h, int out_w, int out_h, int image_fit) {
    if (src_w <= 0 || src_h <= 0 || out_w <= 0 || out_h <= 0)
        return {0, 0, out_w > 0 ? out_w : 0, out_h > 0 ? out_h : 0};

    if (image_fit == GEX_IMAGE_FIT_INTEGER) {
        const int scale = std::min(out_w / src_w, out_h / src_h);
        if (scale >= 1) {
            const int dst_w = src_w * scale;
            const int dst_h = src_h * scale;
            return {(out_w - dst_w) / 2, (out_h - dst_h) / 2, dst_w, dst_h};
        }
        // Fall back to Fit when output is smaller than 1x source.
    }

    const double sx = static_cast<double>(out_w) / static_cast<double>(src_w);
    const double sy = static_cast<double>(out_h) / static_cast<double>(src_h);
    const double scale = (image_fit == GEX_IMAGE_FIT_CROP) ? std::max(sx, sy) : std::min(sx, sy);

    const int dst_w = std::max(1, static_cast<int>(std::lround(static_cast<double>(src_w) * scale)));
    const int dst_h = std::max(1, static_cast<int>(std::lround(static_cast<double>(src_h) * scale)));
    return {(out_w - dst_w) / 2, (out_h - dst_h) / 2, dst_w, dst_h};
}

SharpPrescale compute_sharp_bilinear_scale(int src_w, int src_h, int dst_w, int dst_h) {
    if (src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0)
        return {1, 1};
    const int sx = std::clamp(dst_w / src_w, 1, 6);
    const int sy = std::clamp(dst_h / src_h, 1, 6);
    return {sx, sy};
}

namespace {

inline int clamp_coord(int v, int limit) {
    return (v < 0) ? 0 : (v >= limit ? limit - 1 : v);
}

inline std::uint32_t sample_clamped(const std::uint32_t *src, int w, int h, int x, int y) {
    return src[clamp_coord(y, h) * w + clamp_coord(x, w)];
}

inline int pix_r(std::uint32_t c) {
    return static_cast<int>((c >> 16) & 0xFFu);
}
inline int pix_g(std::uint32_t c) {
    return static_cast<int>((c >> 8) & 0xFFu);
}
inline int pix_b(std::uint32_t c) {
    return static_cast<int>(c & 0xFFu);
}

inline std::uint32_t pack_rgb(int r, int g, int b) {
    r = (r < 0) ? 0 : (r > 255 ? 255 : r);
    g = (g < 0) ? 0 : (g > 255 ? 255 : g);
    b = (b < 0) ? 0 : (b > 255 ? 255 : b);
    return 0xFF000000u | (static_cast<std::uint32_t>(r) << 16) | (static_cast<std::uint32_t>(g) << 8) |
           static_cast<std::uint32_t>(b);
}

// Fast integer alpha blend: weight in [0..256], 0 = a, 256 = b.
inline std::uint32_t blend_rgb_256(std::uint32_t a, std::uint32_t b, int w) {
    if (w <= 0 || a == b)
        return a;
    if (w >= 256)
        return b;
    const int inv = 256 - w;
    const std::uint32_t rb = (((a & 0x00FF00FFu) * static_cast<std::uint32_t>(inv) +
                               (b & 0x00FF00FFu) * static_cast<std::uint32_t>(w) + 0x00800080u) >>
                              8) &
                             0x00FF00FFu;
    const std::uint32_t g = (((a & 0x0000FF00u) * static_cast<std::uint32_t>(inv) +
                              (b & 0x0000FF00u) * static_cast<std::uint32_t>(w) + 0x00008000u) >>
                             8) &
                            0x0000FF00u;
    return 0xFF000000u | rb | g;
}

// -----------------------------------------------------------------------------
// 2xSaI (GPLv2-or-later, Derek Liauw Kie Fa)
// -----------------------------------------------------------------------------
inline std::uint32_t interp2(std::uint32_t a, std::uint32_t b) {
    if (a == b)
        return a;
    return 0xFF000000u | (((a & 0x00FEFEFEu) >> 1) + ((b & 0x00FEFEFEu) >> 1) + (a & b & 0x00010101u));
}

inline std::uint32_t interp4(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
    const std::uint32_t x = ((a & 0x00FCFCFCu) >> 2) + ((b & 0x00FCFCFCu) >> 2) + ((c & 0x00FCFCFCu) >> 2) +
                            ((d & 0x00FCFCFCu) >> 2);
    const std::uint32_t y = (((a & 0x00030303u) + (b & 0x00030303u) + (c & 0x00030303u) + (d & 0x00030303u)) >> 2) &
                            0x00030303u;
    return 0xFF000000u | (x + y);
}

inline int sai_get_result(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
    int x = 0;
    int y = 0;
    int r = 0;
    if (a == c)
        ++x;
    else if (b == c)
        ++y;
    if (a == d)
        ++x;
    else if (b == d)
        ++y;
    if (x <= 1)
        ++r;
    if (y <= 1)
        --r;
    return r;
}

void upscale_2xsai(const std::uint32_t *src, int w, int h, std::uint32_t *dst) {
    const int dst_stride = w * 2;
    for (int y = 0; y < h; ++y) {
        std::uint32_t *row0 = dst + (y * 2) * dst_stride;
        std::uint32_t *row1 = row0 + dst_stride;
        for (int x = 0; x < w; ++x) {
            const std::uint32_t cI = sample_clamped(src, w, h, x - 1, y - 1);
            const std::uint32_t cE = sample_clamped(src, w, h, x, y - 1);
            const std::uint32_t cF = sample_clamped(src, w, h, x + 1, y - 1);
            const std::uint32_t cJ = sample_clamped(src, w, h, x + 2, y - 1);

            const std::uint32_t cG = sample_clamped(src, w, h, x - 1, y);
            const std::uint32_t cA = sample_clamped(src, w, h, x, y);
            const std::uint32_t cB = sample_clamped(src, w, h, x + 1, y);
            const std::uint32_t cK = sample_clamped(src, w, h, x + 2, y);

            const std::uint32_t cH = sample_clamped(src, w, h, x - 1, y + 1);
            const std::uint32_t cC = sample_clamped(src, w, h, x, y + 1);
            const std::uint32_t cD = sample_clamped(src, w, h, x + 1, y + 1);
            const std::uint32_t cL = sample_clamped(src, w, h, x + 2, y + 1);

            const std::uint32_t cM = sample_clamped(src, w, h, x - 1, y + 2);
            const std::uint32_t cN = sample_clamped(src, w, h, x, y + 2);
            const std::uint32_t cO = sample_clamped(src, w, h, x + 1, y + 2);

            std::uint32_t p0 = cA;
            std::uint32_t p1 = cA;
            std::uint32_t p2 = cA;
            std::uint32_t p3 = cA;

            if (cA == cD && cB != cC) {
                if ((cA == cE && cB == cL) || (cA == cC && cA == cF && cB != cE && cB == cJ)) {
                    p1 = cA;
                } else {
                    p1 = interp2(cA, cB);
                }

                if ((cA == cG && cC == cO) || (cA == cB && cA == cH && cG != cC && cC == cM)) {
                    p2 = cA;
                } else {
                    p2 = interp2(cA, cC);
                }
                p3 = cA;
            } else if (cB == cC && cA != cD) {
                if ((cB == cF && cA == cH) || (cB == cE && cB == cD && cA != cF && cA == cI)) {
                    p1 = cB;
                } else {
                    p1 = interp2(cA, cB);
                }

                if ((cC == cH && cA == cF) || (cC == cG && cC == cD && cA != cH && cA == cI)) {
                    p2 = cC;
                } else {
                    p2 = interp2(cA, cC);
                }
                p3 = cB;
            } else if (cA == cD && cB == cC) {
                if (cA == cB) {
                    p1 = cA;
                    p2 = cA;
                    p3 = cA;
                } else {
                    int r = 0;
                    p1 = interp2(cA, cB);
                    p2 = interp2(cA, cC);
                    r += sai_get_result(cA, cB, cG, cE);
                    r -= sai_get_result(cB, cA, cK, cF);
                    r -= sai_get_result(cB, cA, cH, cN);
                    r += sai_get_result(cA, cB, cL, cO);
                    if (r > 0)
                        p3 = cA;
                    else if (r < 0)
                        p3 = cB;
                    else
                        p3 = interp4(cA, cB, cC, cD);
                }
            } else {
                p3 = interp4(cA, cB, cC, cD);
                if (cA == cC && cA == cF && cB != cE && cB == cJ) {
                    p1 = cA;
                } else if (cB == cE && cB == cD && cA != cF && cA == cI) {
                    p1 = cB;
                } else {
                    p1 = interp2(cA, cB);
                }

                if (cA == cB && cA == cH && cG != cC && cC == cM) {
                    p2 = cA;
                } else if (cC == cG && cC == cD && cA != cH && cA == cI) {
                    p2 = cC;
                } else {
                    p2 = interp2(cA, cC);
                }
            }

            row0[x * 2 + 0] = p0;
            row0[x * 2 + 1] = p1;
            row1[x * 2 + 0] = p2;
            row1[x * 2 + 1] = p3;
        }
    }
}

// Build a 2-pixel clamped-border copy of src into `padded` with stride (w + 4).
void build_padded_source(const std::uint32_t *src, int w, int h, std::vector<std::uint32_t> &padded) {
    const int pw = w + 4;
    const int ph = h + 4;
    padded.resize(static_cast<std::size_t>(pw) * static_cast<std::size_t>(ph));
    for (int y = 0; y < h; ++y) {
        const std::uint32_t *srow = src + y * w;
        std::uint32_t *drow = padded.data() + (y + 2) * pw;
        drow[0] = srow[0];
        drow[1] = srow[0];
        std::copy(srow, srow + w, drow + 2);
        drow[w + 2] = srow[w - 1];
        drow[w + 3] = srow[w - 1];
    }
    const std::uint32_t *top = padded.data() + 2 * pw;
    const std::uint32_t *bot = padded.data() + (h + 1) * pw;
    std::copy(top, top + pw, padded.data() + 0 * pw);
    std::copy(top, top + pw, padded.data() + 1 * pw);
    std::copy(bot, bot + pw, padded.data() + (h + 2) * pw);
    std::copy(bot, bot + pw, padded.data() + (h + 3) * pw);
}

// -----------------------------------------------------------------------------
// xBRZ 2x (GPLv2-or-later, adapted from DeSmuME / libretro xbrz-freescale
//          and Hyllian's MIT-licensed xBR texel mapping)
// -----------------------------------------------------------------------------
inline int iabs(int v) {
    return (v < 0) ? -v : v;
}

// Fast integer Rec.2020 YCbCr L1 distance (no float, no libm sqrt).
inline int dist_ycbcr_i(std::uint32_t pixA, std::uint32_t pixB) {
    if (pixA == pixB)
        return 0;
    const int dr = pix_r(pixA) - pix_r(pixB);
    const int dg = pix_g(pixA) - pix_g(pixB);
    const int db = pix_b(pixA) - pix_b(pixB);
    const int y = (67 * dr + 174 * dg + 15 * db) >> 8;
    const int cb = (136 * (db - y)) >> 8;
    const int cr = (174 * (dr - y)) >> 8;
    return iabs(y) + iabs(cb) + iabs(cr);
}

inline bool is_pix_equal(std::uint32_t pixA, std::uint32_t pixB) {
    return dist_ycbcr_i(pixA, pixB) < 36;
}

inline void apply_xbrz_corner(std::uint32_t out[4], std::uint32_t blend_pix, const int weights[4]) {
    if (weights[0])
        out[0] = blend_rgb_256(out[0], blend_pix, weights[0]);
    if (weights[1])
        out[1] = blend_rgb_256(out[1], blend_pix, weights[1]);
    if (weights[2])
        out[2] = blend_rgb_256(out[2], blend_pix, weights[2]);
    if (weights[3])
        out[3] = blend_rgb_256(out[3], blend_pix, weights[3]);
}

void upscale_xbrz_2x(const std::uint32_t *src, int w, int h, std::uint32_t *dst) {
    constexpr std::uint8_t kBlendNone = 0;
    constexpr std::uint8_t kBlendNormal = 1;
    constexpr std::uint8_t kBlendDominant = 2;

    // Precomputed 2x subpixel blend weights [0..256] for [noline, normal, shallow, steep, both].
    static constexpr int kWeights_z[5][4] = {
        {0, 0, 0, 53},
        {0, 0, 0, 128},
        {0, 0, 69, 187},
        {0, 69, 0, 187},
        {0, 40, 40, 216},
    };
    static constexpr int kWeights_w[5][4] = {
        {0, 0, 53, 0},
        {0, 0, 128, 0},
        {69, 0, 187, 0},
        {0, 0, 187, 69},
        {40, 0, 216, 40},
    };
    static constexpr int kWeights_y[5][4] = {
        {0, 53, 0, 0},
        {0, 128, 0, 0},
        {0, 187, 0, 69},
        {69, 187, 0, 0},
        {40, 216, 0, 40},
    };
    static constexpr int kWeights_x[5][4] = {
        {53, 0, 0, 0},
        {128, 0, 0, 0},
        {187, 69, 0, 0},
        {187, 0, 69, 0},
        {216, 40, 40, 0},
    };

    static thread_local std::vector<std::uint32_t> padded;
    static thread_local std::vector<std::uint8_t> blend_mask;
    build_padded_source(src, w, h, padded);
    const int pw = w + 4;
    const std::uint32_t *pbase = padded.data() + 2 * pw + 2;

    blend_mask.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0);
    std::uint8_t *bm = blend_mask.data();

    // Pass 1: evaluate each 2x2 corner {E, F, H, I} ONCE instead of 4 times per pixel.
    // Bit packing in blend_mask[y * w + x]:
    //   bits 0..1 = z (bottom-right), bits 2..3 = w (bottom-left),
    //   bits 4..5 = y (top-right),    bits 6..7 = x (top-left).
    for (int y = -1; y < h; ++y) {
        const std::uint32_t *r_m1 = pbase + (y - 1) * pw;
        const std::uint32_t *r_0 = pbase + y * pw;
        const std::uint32_t *r_p1 = pbase + (y + 1) * pw;
        const std::uint32_t *r_p2 = pbase + (y + 2) * pw;

        for (int x = -1; x < w; ++x) {
            const std::uint32_t E = r_0[x];
            const std::uint32_t F = r_0[x + 1];
            const std::uint32_t H = r_p1[x];
            const std::uint32_t I = r_p1[x + 1];
            if ((E == F && H == I) || (E == H && F == I))
                continue;

            const std::uint32_t B = r_m1[x];
            const std::uint32_t C = r_m1[x + 1];
            const std::uint32_t D = r_0[x - 1];
            const std::uint32_t G = r_p1[x - 1];
            const std::uint32_t p20 = r_0[x + 2];
            const std::uint32_t p21 = r_p1[x + 2];
            const std::uint32_t p02 = r_p2[x];
            const std::uint32_t p12 = r_p2[x + 1];

            const int dist_H_F =
                dist_ycbcr_i(G, E) + dist_ycbcr_i(E, C) + dist_ycbcr_i(p02, I) + dist_ycbcr_i(I, p20) +
                4 * dist_ycbcr_i(H, F);
            const int dist_E_I =
                dist_ycbcr_i(D, H) + dist_ycbcr_i(H, p12) + dist_ycbcr_i(B, F) + dist_ycbcr_i(F, p21) +
                4 * dist_ycbcr_i(E, I);

            if (dist_H_F < dist_E_I) {
                const std::uint8_t mode = (18 * dist_H_F < 5 * dist_E_I) ? kBlendDominant : kBlendNormal;
                if (x >= 0 && y >= 0 && E != F && E != H)
                    bm[y * w + x] |= mode; // z
                if (x + 1 < w && y + 1 < h && I != F && I != H)
                    bm[(y + 1) * w + (x + 1)] |= static_cast<std::uint8_t>(mode << 6); // x
            } else if (dist_H_F > dist_E_I) {
                const std::uint8_t mode = (18 * dist_E_I < 5 * dist_H_F) ? kBlendDominant : kBlendNormal;
                if (x + 1 < w && y >= 0 && F != E && F != I)
                    bm[y * w + (x + 1)] |= static_cast<std::uint8_t>(mode << 2); // w
                if (x >= 0 && y + 1 < h && H != E && H != I)
                    bm[(y + 1) * w + x] |= static_cast<std::uint8_t>(mode << 4); // y
            }
        }
    }

    // Pass 2: emit 2x2 subpixels, skipping pixels with zero active corners.
    const int dst_stride = w * 2;
    for (int y = 0; y < h; ++y) {
        const std::uint32_t *r_m1 = pbase + (y - 1) * pw;
        const std::uint32_t *r_0 = pbase + y * pw;
        const std::uint32_t *r_p1 = pbase + (y + 1) * pw;
        const std::uint8_t *bmrow = bm + y * w;
        std::uint32_t *row0 = dst + (y * 2) * dst_stride;
        std::uint32_t *row1 = row0 + dst_stride;

        for (int x = 0; x < w; ++x) {
            const std::uint32_t E = r_0[x];
            const std::uint8_t mask = bmrow[x];
            if (mask == 0) {
                row0[x * 2 + 0] = E;
                row0[x * 2 + 1] = E;
                row1[x * 2 + 0] = E;
                row1[x * 2 + 1] = E;
                continue;
            }

            const std::uint32_t A = r_m1[x - 1];
            const std::uint32_t B = r_m1[x];
            const std::uint32_t C = r_m1[x + 1];
            const std::uint32_t D = r_0[x - 1];
            const std::uint32_t F = r_0[x + 1];
            const std::uint32_t G = r_p1[x - 1];
            const std::uint32_t H = r_p1[x];
            const std::uint32_t I = r_p1[x + 1];

            const std::uint8_t blend_z = mask & 3u;
            const std::uint8_t blend_w = (mask >> 2) & 3u;
            const std::uint8_t blend_y = (mask >> 4) & 3u;
            const std::uint8_t blend_x = (mask >> 6) & 3u;

            std::uint32_t out[4] = {E, E, E, E};

            if (blend_z != kBlendNone) {
                const bool do_line =
                    (blend_z == kBlendDominant) ||
                    !((blend_y != kBlendNone && !is_pix_equal(E, G)) || (blend_w != kBlendNone && !is_pix_equal(E, C)) ||
                      (is_pix_equal(G, H) && is_pix_equal(H, I) && is_pix_equal(I, F) && is_pix_equal(F, C) &&
                       !is_pix_equal(E, I)));
                int shape = 0;
                if (do_line) {
                    const int dist_F_G = dist_ycbcr_i(F, G);
                    const int dist_H_C = dist_ycbcr_i(H, C);
                    const bool shallow = (11 * dist_F_G <= 5 * dist_H_C) && E != G && D != G;
                    const bool steep = (11 * dist_H_C <= 5 * dist_F_G) && E != C && B != C;
                    shape = 1 + (shallow ? 1 : 0) + (steep ? 2 : 0);
                }
                const std::uint32_t blend_pix = (dist_ycbcr_i(E, F) <= dist_ycbcr_i(E, H)) ? F : H;
                apply_xbrz_corner(out, blend_pix, kWeights_z[shape]);
            }

            if (blend_w != kBlendNone) {
                const bool do_line =
                    (blend_w == kBlendDominant) ||
                    !((blend_z != kBlendNone && !is_pix_equal(E, A)) || (blend_x != kBlendNone && !is_pix_equal(E, I)) ||
                      (is_pix_equal(A, D) && is_pix_equal(D, G) && is_pix_equal(G, H) && is_pix_equal(H, I) &&
                       !is_pix_equal(E, G)));
                int shape = 0;
                if (do_line) {
                    const int dist_H_A = dist_ycbcr_i(H, A);
                    const int dist_D_I = dist_ycbcr_i(D, I);
                    const bool shallow = (11 * dist_H_A <= 5 * dist_D_I) && E != A && B != A;
                    const bool steep = (11 * dist_D_I <= 5 * dist_H_A) && E != I && F != I;
                    shape = 1 + (shallow ? 1 : 0) + (steep ? 2 : 0);
                }
                const std::uint32_t blend_pix = (dist_ycbcr_i(E, D) <= dist_ycbcr_i(E, H)) ? D : H;
                apply_xbrz_corner(out, blend_pix, kWeights_w[shape]);
            }

            if (blend_y != kBlendNone) {
                const bool do_line =
                    (blend_y == kBlendDominant) ||
                    !((blend_x != kBlendNone && !is_pix_equal(E, I)) || (blend_z != kBlendNone && !is_pix_equal(E, A)) ||
                      (is_pix_equal(I, F) && is_pix_equal(F, C) && is_pix_equal(C, B) && is_pix_equal(B, A) &&
                       !is_pix_equal(E, C)));
                int shape = 0;
                if (do_line) {
                    const int dist_B_I = dist_ycbcr_i(B, I);
                    const int dist_F_A = dist_ycbcr_i(F, A);
                    const bool shallow = (11 * dist_B_I <= 5 * dist_F_A) && E != I && H != I;
                    const bool steep = (11 * dist_F_A <= 5 * dist_B_I) && E != A && D != A;
                    shape = 1 + (shallow ? 1 : 0) + (steep ? 2 : 0);
                }
                const std::uint32_t blend_pix = (dist_ycbcr_i(E, B) <= dist_ycbcr_i(E, F)) ? B : F;
                apply_xbrz_corner(out, blend_pix, kWeights_y[shape]);
            }

            if (blend_x != kBlendNone) {
                const bool do_line =
                    (blend_x == kBlendDominant) ||
                    !((blend_w != kBlendNone && !is_pix_equal(E, C)) || (blend_y != kBlendNone && !is_pix_equal(E, G)) ||
                      (is_pix_equal(C, B) && is_pix_equal(B, A) && is_pix_equal(A, D) && is_pix_equal(D, G) &&
                       !is_pix_equal(E, A)));
                int shape = 0;
                if (do_line) {
                    const int dist_D_C = dist_ycbcr_i(D, C);
                    const int dist_B_G = dist_ycbcr_i(B, G);
                    const bool shallow = (11 * dist_D_C <= 5 * dist_B_G) && E != C && F != C;
                    const bool steep = (11 * dist_B_G <= 5 * dist_D_C) && E != G && H != G;
                    shape = 1 + (shallow ? 1 : 0) + (steep ? 2 : 0);
                }
                const std::uint32_t blend_pix = (dist_ycbcr_i(E, B) <= dist_ycbcr_i(E, D)) ? B : D;
                apply_xbrz_corner(out, blend_pix, kWeights_x[shape]);
            }

            row0[x * 2 + 0] = out[0];
            row0[x * 2 + 1] = out[1];
            row1[x * 2 + 0] = out[2];
            row1[x * 2 + 1] = out[3];
        }
    }
}

// -----------------------------------------------------------------------------
// Super-xBR 2x (MIT License, Hyllian 2015)
// -----------------------------------------------------------------------------
inline int lum_rgb_i(std::uint32_t c) {
    // 8-bit fixed-point Rec.709 luminance in [0..65280] (256 * luma).
    return 54 * pix_r(c) + 183 * pix_g(c) + 19 * pix_b(c);
}

inline int idf(int a, int b) {
    return iabs(a - b);
}

// Evaluate winning diagonal and HV filters and blend by edge_strength (0..256).
// Weights are Q8 fixed-point (scaled by 256).
inline std::uint32_t sxbr_combine_channels(const std::uint32_t c[4][4], int d_edge, int hv_edge, int w1a, int w1b,
                                           int w2a, int w2b) {
    // smoothstep(0, 2 * 255 * 256, |d_edge|) in Q8 [0..256].
    constexpr int kLimits = 2 * 255 * 256;
    const int ad = iabs(d_edge);
    int es;
    if (ad >= kLimits) {
        es = 256;
    } else if (ad <= 0) {
        es = 0;
    } else {
        // t in [0..256], smoothstep = t^2 * (3*256 - 2*t) >> 16
        const int t = static_cast<int>((static_cast<std::int64_t>(ad) << 8) / kLimits);
        es = (t * t * (768 - 2 * t)) >> 16;
    }
    const int inv_es = 256 - es;

    const std::uint32_t c11 = c[1][1], c12 = c[1][2], c21 = c[2][1], c22 = c[2][2];
    const std::uint32_t d0 = (d_edge >= 0) ? c[0][0] : c[3][0];
    const std::uint32_t d1 = (d_edge >= 0) ? c11 : c21;
    const std::uint32_t d2 = (d_edge >= 0) ? c22 : c12;
    const std::uint32_t d3 = (d_edge >= 0) ? c[3][3] : c[0][3];

    const std::uint32_t h0a = (hv_edge >= 0) ? c[0][1] : c[1][0];
    const std::uint32_t h0b = (hv_edge >= 0) ? c[0][2] : c[2][0];
    const std::uint32_t h1a = c11;
    const std::uint32_t h1b = (hv_edge >= 0) ? c12 : c21;
    const std::uint32_t h2a = (hv_edge >= 0) ? c21 : c12;
    const std::uint32_t h2b = c22;
    const std::uint32_t h3a = (hv_edge >= 0) ? c[3][1] : c[1][3];
    const std::uint32_t h3b = (hv_edge >= 0) ? c[3][2] : c[2][3];

    auto eval_shift = [&](int shift) -> int {
        const int v11 = static_cast<int>((c11 >> shift) & 0xFFu);
        const int v12 = static_cast<int>((c12 >> shift) & 0xFFu);
        const int v21 = static_cast<int>((c21 >> shift) & 0xFFu);
        const int v22 = static_cast<int>((c22 >> shift) & 0xFFu);

        const int lo = std::min(std::min(v11, v12), std::min(v21, v22));
        const int hi = std::max(std::max(v11, v12), std::max(v21, v22));
        if (lo == hi)
            return lo;

        const int d_col = w1a * static_cast<int>(((d0 >> shift) & 0xFFu) + ((d3 >> shift) & 0xFFu)) +
                          w1b * static_cast<int>(((d1 >> shift) & 0xFFu) + ((d2 >> shift) & 0xFFu));
        const int hv_col = w2a * static_cast<int>(((h0a >> shift) & 0xFFu) + ((h0b >> shift) & 0xFFu) +
                                                  ((h3a >> shift) & 0xFFu) + ((h3b >> shift) & 0xFFu)) +
                           w2b * static_cast<int>(((h1a >> shift) & 0xFFu) + ((h1b >> shift) & 0xFFu) +
                                                  ((h2a >> shift) & 0xFFu) + ((h2b >> shift) & 0xFFu));

        const int blended = (d_col * es + hv_col * inv_es + 32768) >> 16;
        return (blended < lo) ? lo : (blended > hi ? hi : blended);
    };

    return pack_rgb(eval_shift(16), eval_shift(8), eval_shift(0));
}

inline std::uint32_t sxbr_blend_pass1(const std::uint32_t c[4][4], const int y[4][4]) {
    if (c[1][1] == c[1][2] && c[1][1] == c[2][1] && c[1][1] == c[2][2])
        return c[1][1];

    // wp = (2, 1, -1, 4, -1, 1)
    const int d_edge =
        (2 * (idf(y[2][1], y[0][2]) + idf(y[2][1], y[2][0]) + idf(y[1][2], y[3][1]) + idf(y[1][2], y[1][3])) +
         (idf(y[1][2], y[0][3]) + idf(y[3][0], y[2][1])) -
         (idf(y[2][1], y[0][3]) + idf(y[3][0], y[1][2])) + 4 * idf(y[2][1], y[1][2]) -
         (idf(y[2][0], y[0][2]) + idf(y[3][1], y[1][3])) +
         (idf(y[1][0], y[0][1]) + idf(y[3][2], y[2][3]))) -
        (2 * (idf(y[1][2], y[0][1]) + idf(y[1][2], y[2][3]) + idf(y[2][1], y[1][0]) + idf(y[2][1], y[3][2])) +
         (idf(y[2][2], y[3][3]) + idf(y[0][0], y[1][1])) -
         (idf(y[1][1], y[3][3]) + idf(y[0][0], y[2][2])) + 4 * idf(y[1][1], y[2][2]) -
         (idf(y[0][1], y[2][3]) + idf(y[1][0], y[3][2])) +
         (idf(y[0][2], y[1][3]) + idf(y[2][0], y[3][1])));

    const int hv_edge =
        (4 * (idf(y[1][2], y[2][2]) + idf(y[1][1], y[2][1])) +
         2 * (idf(y[1][2], y[0][2]) + idf(y[2][2], y[3][2]) + idf(y[1][1], y[0][1]) + idf(y[2][1], y[3][1]))) -
        (4 * (idf(y[1][1], y[1][2]) + idf(y[2][1], y[2][2])) +
         2 * (idf(y[1][1], y[1][0]) + idf(y[1][2], y[1][3]) + idf(y[2][1], y[2][0]) + idf(y[2][2], y[2][3])));

    // w1_base = 0.129633 -> Q8: w1a = -33, w1b = 161; w2_base = 0.087534 -> Q8: w2a = -22, w2b = 86.
    return sxbr_combine_channels(c, d_edge, hv_edge, -33, 161, -22, 86);
}

inline std::uint32_t sxbr_blend_pass2(const std::uint32_t c[4][4], const int y[4][4]) {
    if (c[1][1] == c[1][2] && c[1][1] == c[2][1] && c[1][1] == c[2][2])
        return c[1][1];

    // Pass 2 has wp1 = 8 and wp2..wp6 = 0.
    const int d_edge =
        8 * ((idf(y[2][1], y[0][2]) + idf(y[2][1], y[2][0]) + idf(y[1][2], y[3][1]) + idf(y[1][2], y[1][3])) -
             (idf(y[1][2], y[0][1]) + idf(y[1][2], y[2][3]) + idf(y[2][1], y[1][0]) + idf(y[2][1], y[3][2])));

    const int hv_edge =
        (idf(y[1][2], y[0][2]) + idf(y[2][2], y[3][2]) + idf(y[1][1], y[0][1]) + idf(y[2][1], y[3][1])) -
        (idf(y[1][1], y[1][0]) + idf(y[1][2], y[1][3]) + idf(y[2][1], y[2][0]) + idf(y[2][2], y[2][3]));

    // w1_base = 0.175068 -> Q8: w1a = -45, w1b = 173; w2_base = 0.0648165 -> Q8: w2a = -17, w2b = 81.
    return sxbr_combine_channels(c, d_edge, hv_edge, -45, 173, -17, 81);
}

void upscale_super_xbr_2x(const std::uint32_t *src, int w, int h, std::uint32_t *dst) {
    const int dst_w = w * 2;
    const int dst_h = h * 2;

    static thread_local std::vector<std::uint32_t> padded;
    static thread_local std::vector<int> pad_y;
    static thread_local std::vector<int> dst_y;

    build_padded_source(src, w, h, padded);
    const int pw = w + 4;
    const int ph = h + 4;
    pad_y.resize(static_cast<std::size_t>(pw) * static_cast<std::size_t>(ph));
    for (int i = 0; i < pw * ph; ++i)
        pad_y[static_cast<std::size_t>(i)] = lum_rgb_i(padded[static_cast<std::size_t>(i)]);

    const std::uint32_t *pbase = padded.data() + 2 * pw + 2;
    const int *ybase = pad_y.data() + 2 * pw + 2;

    // Pass 1: place original pixels at (2x, 2y) and compute diagonal centers at (2x+1, 2y+1).
    dst_y.resize(static_cast<std::size_t>(dst_w) * static_cast<std::size_t>(dst_h));
    int *dy_ptr = dst_y.data();

    for (int y = 0; y < h; ++y) {
        const std::uint32_t *pr0 = pbase + (y - 1) * pw;
        const std::uint32_t *pr1 = pr0 + pw;
        const std::uint32_t *pr2 = pr1 + pw;
        const std::uint32_t *pr3 = pr2 + pw;
        const int *yr0 = ybase + (y - 1) * pw;
        const int *yr1 = yr0 + pw;
        const int *yr2 = yr1 + pw;
        const int *yr3 = yr2 + pw;

        std::uint32_t *drow0 = dst + (y * 2) * dst_w;
        std::uint32_t *drow1 = drow0 + dst_w;
        int *dyrow0 = dy_ptr + (y * 2) * dst_w;
        int *dyrow1 = dyrow0 + dst_w;

        for (int x = 0; x < w; ++x) {
            const std::uint32_t orig = pr1[x];
            drow0[x * 2] = orig;
            dyrow0[x * 2] = yr1[x];

            // Fast path before filling 4x4 window when center 2x2 is uniform.
            if (orig == pr1[x + 1] && orig == pr2[x] && orig == pr2[x + 1]) {
                drow1[x * 2 + 1] = orig;
                dyrow1[x * 2 + 1] = yr1[x];
                continue;
            }

            std::uint32_t c[4][4] = {
                {pr0[x - 1], pr0[x], pr0[x + 1], pr0[x + 2]},
                {pr1[x - 1], orig, pr1[x + 1], pr1[x + 2]},
                {pr2[x - 1], pr2[x], pr2[x + 1], pr2[x + 2]},
                {pr3[x - 1], pr3[x], pr3[x + 1], pr3[x + 2]},
            };
            int l[4][4] = {
                {yr0[x - 1], yr0[x], yr0[x + 1], yr0[x + 2]},
                {yr1[x - 1], yr1[x], yr1[x + 1], yr1[x + 2]},
                {yr2[x - 1], yr2[x], yr2[x + 1], yr2[x + 2]},
                {yr3[x - 1], yr3[x], yr3[x + 1], yr3[x + 2]},
            };
            const std::uint32_t diag = sxbr_blend_pass1(c, l);
            drow1[x * 2 + 1] = diag;
            dyrow1[x * 2 + 1] = lum_rgb_i(diag);
        }
    }

    // Pass 2: compute cardinal neighbors (2x+1, 2y) and (2x, 2y+1) on the 45-degree rotated grid.
    auto clamp_parity = [](int v, int limit) -> int {
        const int odd = v & 1;
        if (v < odd)
            return odd;
        const int hi = limit - 2 + odd;
        return (v > hi) ? hi : v;
    };

    auto eval_cardinal_clamped = [&](int cx, int cy, int mode) -> std::uint32_t {
        const int sx0 = clamp_parity(cx - (mode == 0 ? 1 : 0), dst_w);
        const int sy0 = clamp_parity(cy - (mode == 0 ? 0 : 1), dst_h);
        const int sx1 = clamp_parity(cx + (mode == 0 ? 1 : 0), dst_w);
        const int sy1 = clamp_parity(cy + (mode == 0 ? 0 : 1), dst_h);
        const int sx2 = clamp_parity(cx - (mode == 0 ? 0 : 1), dst_w);
        const int sy2 = clamp_parity(cy - (mode == 0 ? 1 : 0), dst_h);
        const int sx3 = clamp_parity(cx + (mode == 0 ? 0 : 1), dst_w);
        const int sy3 = clamp_parity(cy + (mode == 0 ? 1 : 0), dst_h);
        const std::uint32_t k0 = dst[sy0 * dst_w + sx0];
        if (k0 == dst[sy1 * dst_w + sx1] && k0 == dst[sy2 * dst_w + sx2] && k0 == dst[sy3 * dst_w + sx3])
            return k0;

        std::uint32_t c[4][4];
        int l[4][4];
        for (int r = 0; r < 4; ++r) {
            for (int k = 0; k < 4; ++k) {
                const int u = k + r - 3;
                const int v = r - k;
                const int gx = clamp_parity(cx + (mode == 0 ? u : v), dst_w);
                const int gy = clamp_parity(cy + (mode == 0 ? v : u), dst_h);
                const int idx = gy * dst_w + gx;
                c[r][k] = dst[idx];
                l[r][k] = dy_ptr[idx];
            }
        }
        return sxbr_blend_pass2(c, l);
    };

    auto eval_cardinal_fast = [&](int cx, int cy, int mode) -> std::uint32_t {
        const int base = cy * dst_w + cx;
        // Center diamond: (cx-1, cy), (cx+1, cy), (cx, cy-1), (cx, cy+1).
        const std::uint32_t k0 = dst[base - 1];
        if (k0 == dst[base + 1] && k0 == dst[base - dst_w] && k0 == dst[base + dst_w])
            return k0;

        std::uint32_t c[4][4];
        int l[4][4];
        if (mode == 0) {
            for (int r = 0; r < 4; ++r) {
                for (int k = 0; k < 4; ++k) {
                    const int idx = base + (r - k) * dst_w + (k + r - 3);
                    c[r][k] = dst[idx];
                    l[r][k] = dy_ptr[idx];
                }
            }
        } else {
            for (int r = 0; r < 4; ++r) {
                for (int k = 0; k < 4; ++k) {
                    const int idx = base + (k + r - 3) * dst_w + (r - k);
                    c[r][k] = dst[idx];
                    l[r][k] = dy_ptr[idx];
                }
            }
        }
        return sxbr_blend_pass2(c, l);
    };

    for (int y = 0; y < h; ++y) {
        const bool y_in = (y >= 2 && y < h - 2);
        for (int x = 0; x < w; ++x) {
            const bool interior = y_in && (x >= 2 && x < w - 2);
            const int cx0 = x * 2 + 1;
            const int cy0 = y * 2;
            const int cx1 = x * 2;
            const int cy1 = y * 2 + 1;
            if (interior) {
                dst[cy0 * dst_w + cx0] = eval_cardinal_fast(cx0, cy0, 0);
                dst[cy1 * dst_w + cx1] = eval_cardinal_fast(cx1, cy1, 1);
            } else {
                dst[cy0 * dst_w + cx0] = eval_cardinal_clamped(cx0, cy0, 0);
                dst[cy1 * dst_w + cx1] = eval_cardinal_clamped(cx1, cy1, 1);
            }
        }
    }
}

// ============================================================================
// Bilateral - Smart - 2-Pass (Horizontal + Vertical)
// Ported from libretro/slang-shaders/denoisers/bilateral-2p.slangp
//   (bilateral-horizontal.slang + bilateral-vertical.slang)
// Copyright (C) 2024 guest(r) — GPLv2 or later.
//
// Default shader parameters: FRANGE = 3.0, FBSMOOTH = 0.35, FSIGMA = 0.65.
// At 1:1 source scale (f = 0), |d| = 3 has spatial weight 0, leaving 5 taps
// (-2..+2) per pass with brightness-adaptive L1 color weighting.
// ============================================================================
inline float bilateral2p_wt(int ar, int ag, int ab, int br, int bg, int bb) {
    constexpr float kFbSmooth = 0.35f;
    const float diff = static_cast<float>(std::abs(ar - br) + std::abs(ag - bg) + std::abs(ab - bb));
    const float sum = static_cast<float>(ar + ag + ab + br + bg + bb) + 255.0f;
    const float w = kFbSmooth - 2.33f * (diff / sum);
    if (w <= 0.0f)
        return 0.0f;
    return (w < 0.25f) ? w : 0.25f;
}

} // namespace

void deband_frame(const std::uint32_t *src, int w, int h, std::uint32_t *dst) {
    if (!src || !dst || w <= 0 || h <= 0)
        return;

    // Spatial weights: pow(1 - |d| / FRANGE, 1 / FSIGMA) for FRANGE = 3.0, FSIGMA = 0.65.
    // d = 0 -> 1.0, |d| = 1 -> (2/3)^(1/0.65), |d| = 2 -> (1/3)^(1/0.65), |d| = 3 -> 0.0.
    constexpr float kW0 = 1.0f;
    constexpr float kW1 = 0.53590624f;
    constexpr float kW2 = 0.18448740f;
    constexpr float kSpatial[5] = {kW2, kW1, kW0, kW1, kW2};

    static thread_local std::vector<std::uint32_t> tmp;
    tmp.resize(static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
    std::uint32_t *mid = tmp.data();

    // Pass 1: Horizontal (src -> mid).
    for (int y = 0; y < h; ++y) {
        const std::uint32_t *srow = src + y * w;
        std::uint32_t *mrow = mid + y * w;

        for (int x = 0; x < w; ++x) {
            const std::uint32_t c = srow[x];
            const int cr = static_cast<int>((c >> 16) & 0xffu);
            const int cg = static_cast<int>((c >> 8) & 0xffu);
            const int cb = static_cast<int>(c & 0xffu);

            // Center tap (d = 0): spatial = 1.0, wt(c, c) = 0.25.
            float same_w = 0.25f;
            float sum_r = 0.0f, sum_g = 0.0f, sum_b = 0.0f;
            float wsum = 0.0f;

            if (x >= 2 && x < w - 2) {
                for (int k = 0; k < 5; ++k) {
                    if (k == 2)
                        continue;
                    const std::uint32_t s = srow[x + k - 2];
                    if (s == c) {
                        same_w += kSpatial[k] * 0.25f;
                        continue;
                    }
                    const int sr = static_cast<int>((s >> 16) & 0xffu);
                    const int sg = static_cast<int>((s >> 8) & 0xffu);
                    const int sb = static_cast<int>(s & 0xffu);
                    const float wt = bilateral2p_wt(cr, cg, cb, sr, sg, sb);
                    if (wt <= 0.0f)
                        continue;
                    const float weight = kSpatial[k] * wt;
                    sum_r += weight * static_cast<float>(sr);
                    sum_g += weight * static_cast<float>(sg);
                    sum_b += weight * static_cast<float>(sb);
                    wsum += weight;
                }
            } else {
                for (int k = 0; k < 5; ++k) {
                    if (k == 2)
                        continue;
                    const std::uint32_t s = srow[clamp_coord(x + k - 2, w)];
                    if (s == c) {
                        same_w += kSpatial[k] * 0.25f;
                        continue;
                    }
                    const int sr = static_cast<int>((s >> 16) & 0xffu);
                    const int sg = static_cast<int>((s >> 8) & 0xffu);
                    const int sb = static_cast<int>(s & 0xffu);
                    const float wt = bilateral2p_wt(cr, cg, cb, sr, sg, sb);
                    if (wt <= 0.0f)
                        continue;
                    const float weight = kSpatial[k] * wt;
                    sum_r += weight * static_cast<float>(sr);
                    sum_g += weight * static_cast<float>(sg);
                    sum_b += weight * static_cast<float>(sb);
                    wsum += weight;
                }
            }

            if (wsum == 0.0f) {
                mrow[x] = c;
            } else {
                const float inv = 1.0f / (wsum + same_w);
                const int out_r = static_cast<int>((sum_r + same_w * static_cast<float>(cr)) * inv + 0.5f);
                const int out_g = static_cast<int>((sum_g + same_w * static_cast<float>(cg)) * inv + 0.5f);
                const int out_b = static_cast<int>((sum_b + same_w * static_cast<float>(cb)) * inv + 0.5f);
                mrow[x] = 0xff000000u | (static_cast<std::uint32_t>(std::clamp(out_r, 0, 255)) << 16) |
                          (static_cast<std::uint32_t>(std::clamp(out_g, 0, 255)) << 8) |
                          static_cast<std::uint32_t>(std::clamp(out_b, 0, 255));
            }
        }
    }

    // Pass 2: Vertical (mid -> dst).
    for (int y = 0; y < h; ++y) {
        const std::uint32_t *rows[5] = {
            mid + clamp_coord(y - 2, h) * w,
            mid + clamp_coord(y - 1, h) * w,
            mid + y * w,
            mid + clamp_coord(y + 1, h) * w,
            mid + clamp_coord(y + 2, h) * w,
        };
        std::uint32_t *drow = dst + y * w;

        for (int x = 0; x < w; ++x) {
            const std::uint32_t c = rows[2][x];
            const int cr = static_cast<int>((c >> 16) & 0xffu);
            const int cg = static_cast<int>((c >> 8) & 0xffu);
            const int cb = static_cast<int>(c & 0xffu);

            float same_w = 0.25f;
            float sum_r = 0.0f, sum_g = 0.0f, sum_b = 0.0f;
            float wsum = 0.0f;

            for (int k = 0; k < 5; ++k) {
                if (k == 2)
                    continue;
                const std::uint32_t s = rows[k][x];
                if (s == c) {
                    same_w += kSpatial[k] * 0.25f;
                    continue;
                }
                const int sr = static_cast<int>((s >> 16) & 0xffu);
                const int sg = static_cast<int>((s >> 8) & 0xffu);
                const int sb = static_cast<int>(s & 0xffu);
                const float wt = bilateral2p_wt(cr, cg, cb, sr, sg, sb);
                if (wt <= 0.0f)
                    continue;
                const float weight = kSpatial[k] * wt;
                sum_r += weight * static_cast<float>(sr);
                sum_g += weight * static_cast<float>(sg);
                sum_b += weight * static_cast<float>(sb);
                wsum += weight;
            }

            if (wsum == 0.0f) {
                drow[x] = c;
            } else {
                const float inv = 1.0f / (wsum + same_w);
                const int out_r = static_cast<int>((sum_r + same_w * static_cast<float>(cr)) * inv + 0.5f);
                const int out_g = static_cast<int>((sum_g + same_w * static_cast<float>(cg)) * inv + 0.5f);
                const int out_b = static_cast<int>((sum_b + same_w * static_cast<float>(cb)) * inv + 0.5f);
                drow[x] = 0xff000000u | (static_cast<std::uint32_t>(std::clamp(out_r, 0, 255)) << 16) |
                          (static_cast<std::uint32_t>(std::clamp(out_g, 0, 255)) << 8) |
                          static_cast<std::uint32_t>(std::clamp(out_b, 0, 255));
            }
        }
    }
}

bool upscale_2x(int upscale_filter, const std::uint32_t *src, int src_w, int src_h, std::uint32_t *dst) {
    if (!src || !dst || src_w <= 0 || src_h <= 0)
        return false;
    switch (upscale_filter) {
    case GEX_UPSCALE_XBRZ:
        upscale_xbrz_2x(src, src_w, src_h, dst);
        return true;
    case GEX_UPSCALE_SUPER_XBR:
        upscale_super_xbr_2x(src, src_w, src_h, dst);
        return true;
    case GEX_UPSCALE_2XSAI:
        upscale_2xsai(src, src_w, src_h, dst);
        return true;
    case GEX_UPSCALE_NONE:
    default:
        return false;
    }
}

} // namespace gex
