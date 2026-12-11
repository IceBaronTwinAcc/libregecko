#include "gex/platform/pixel_scaler.h"
#include "gex/game/settings.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#if defined(__EMSCRIPTEN_PTHREADS__)
#include <atomic>
#include <cstdio>
#include <emscripten.h>
#include <emscripten/threading.h>
#include <optional>
#include <pthread.h>
#elif !defined(__DREAMCAST__) && !defined(__EMSCRIPTEN__)
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <system_error>
#include <thread>
#ifdef __linux__
#include <sched.h>
#elif defined(_WIN32) && !defined(GEX_UWP)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#endif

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

#if defined(__EMSCRIPTEN_PTHREADS__)
EM_ASYNC_JS(void, await_filter, (void *address), {
    const result = Atomics.waitAsync(HEAP32, address / 4, 1);
    if (result.async)
        await result.value;
});

class FilterWorker {
  public:
    FilterWorker() {
        pthread_t thread;
        const int error = pthread_create(&thread, nullptr, work, this);
        if (error != 0) {
            std::fprintf(stderr, "GEX postprocessing worker unavailable: pthread_create returned %d\n", error);
            return;
        }
        pthread_detach(thread);
        started_ = true;
    }

    template <typename Rows> void run(int height, const Rows &rows) {
        if (!started_) {
            rows(0, height);
            return;
        }
        const int split = height / 2;
        // The helper may still be reading the job when Asyncify unwinds the caller.
        static std::optional<Rows> job;
        context_ = &job.emplace(rows);
        first_ = split;
        last_ = height;
        task_ = [](const void *context, int first, int last) { (*static_cast<const Rows *>(context))(first, last); };
        pending_.store(1, std::memory_order_release);
        emscripten_futex_wake(&pending_, 1);
        rows(0, split);

        // Yield through Asyncify instead of blocking the browser's main thread.
        while (pending_.load(std::memory_order_acquire) != 0)
            await_filter(&pending_);
    }

  private:
    static void *work(void *context) {
        auto &worker = *static_cast<FilterWorker *>(context);
        for (;;) {
            while (worker.pending_.load(std::memory_order_acquire) == 0)
                emscripten_futex_wait(&worker.pending_, 0, INFINITY);
            worker.task_(worker.context_, worker.first_, worker.last_);
            worker.pending_.store(0, std::memory_order_release);
            emscripten_futex_wake(&worker.pending_, 1);
        }
    }

    std::atomic<int> pending_{0};
    void (*task_)(const void *, int, int){};
    const void *context_{};
    int first_{}, last_{};
    bool started_{};
};

FilterWorker *filter_worker() {
    if (!emscripten_is_main_browser_thread() || emscripten_num_logical_cores() < 2)
        return nullptr;
    // The browser tears down this detached worker with the page.
    static FilterWorker worker;
    return &worker;
}
#elif !defined(__DREAMCAST__) && !defined(__EMSCRIPTEN__)
bool can_parallelize() {
#ifdef __linux__
    cpu_set_t allowed;
    if (sched_getaffinity(0, sizeof(allowed), &allowed) == 0)
        return CPU_COUNT(&allowed) > 1;
#elif defined(_WIN32) && !defined(GEX_UWP)
    DWORD_PTR allowed = 0, system = 0;
    if (GetProcessAffinityMask(GetCurrentProcess(), &allowed, &system) && allowed != 0)
        return (allowed & (allowed - 1)) != 0;
#endif
    return std::thread::hardware_concurrency() > 1;
}

class FilterWorker {
  public:
    FilterWorker() {
        try {
            thread_ = std::thread([this] { work(); });
        } catch (const std::system_error &error) {
            std::fprintf(stderr, "GEX postprocessing worker unavailable: %s\n", error.what());
        }
    }

    ~FilterWorker() {
        if (!thread_.joinable())
            return;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
        }
        changed_.notify_one();
        thread_.join();
    }

    template <typename Rows> void run(int height, const Rows &rows) {
        if (!thread_.joinable()) {
            rows(0, height);
            return;
        }
        const int split = height / 2;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            context_ = &rows;
            first_ = split;
            last_ = height;
            task_ = [](const void *context, int first, int last) {
                (*static_cast<const Rows *>(context))(first, last);
            };
        }
        changed_.notify_all();
        rows(0, split);
        std::unique_lock<std::mutex> lock(mutex_);
        changed_.wait(lock, [this] { return task_ == nullptr; });
    }

  private:
    void work() {
        std::unique_lock<std::mutex> lock(mutex_);
        for (;;) {
            changed_.wait(lock, [this] { return task_ || stop_; });
            if (stop_)
                return;
            lock.unlock();
            task_(context_, first_, last_);
            lock.lock();
            task_ = nullptr;
            changed_.notify_all();
        }
    }

    std::mutex mutex_;
    std::condition_variable changed_;
    void (*task_)(const void *, int, int){};
    const void *context_{};
    int first_{}, last_{};
    bool stop_{};
    std::thread thread_;
};

FilterWorker *filter_worker() {
    static thread_local const bool multiple_cpus = can_parallelize();
    if (!multiple_cpus)
        return nullptr;
    static thread_local FilterWorker worker;
    return &worker;
}
#endif

template <typename Rows> void filter_rows(int w, int h, bool parallel, const Rows &rows) {
#if defined(__EMSCRIPTEN_PTHREADS__) || (!defined(__DREAMCAST__) && !defined(__EMSCRIPTEN__))
    if (parallel && h >= 4 && static_cast<std::size_t>(w) * h >= 16384) {
        if (auto *worker = filter_worker()) {
            worker->run(h, rows);
            return;
        }
    }
#else
    (void)w;
    (void)parallel;
#endif
    rows(0, h);
}

inline int clamp_coord(int v, int limit) {
    return (v < 0) ? 0 : (v >= limit ? limit - 1 : v);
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

// Build a clamped-border copy with stride w + 2 * Border.
template <int Border = 2>
void build_padded_source(const std::uint32_t *src, int w, int h, std::vector<std::uint32_t> &padded) {
    const int pw = w + 2 * Border;
    const int ph = h + 2 * Border;
    padded.resize(static_cast<std::size_t>(pw) * static_cast<std::size_t>(ph));
    for (int y = 0; y < h; ++y) {
        const std::uint32_t *srow = src + y * w;
        std::uint32_t *drow = padded.data() + (y + Border) * pw;
        std::fill_n(drow, Border, srow[0]);
        std::copy_n(srow, w, drow + Border);
        std::fill_n(drow + Border + w, Border, srow[w - 1]);
    }
    const std::uint32_t *top = padded.data() + Border * pw;
    const std::uint32_t *bottom = top + (h - 1) * pw;
    for (int i = 0; i < Border; ++i) {
        std::copy_n(top, pw, padded.data() + i * pw);
        std::copy_n(bottom, pw, padded.data() + (h + Border + i) * pw);
    }
}

// Scale2x (EPX) rules adapted from the MMPX paper's C++ supplement:
// https://jcgt.org/published/0010/02/04/
// EPX/Scale2x algorithm by Eric Johnston and Andrea Mazzoleni.
//
// Copyright 2020 Morgan McGuire & Mara Gagiu
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of
// this software and associated documentation files (the "Software"), to deal in
// the Software without restriction, including without limitation the rights to use,
// copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the
// Software, and to permit persons to whom the Software is furnished to do so,
// subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
// WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
// CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
inline void scale2x_block(const std::uint32_t *edges, const std::uint32_t *colors, int pitch, std::uint32_t *top,
                          std::uint32_t *bottom) {
    const auto b = edges[-pitch], d = edges[-1], f = edges[1], h = edges[pitch];
    const bool corner = b != h && d != f;
    top[0] = colors[corner && d == b ? -1 : 0];
    top[1] = colors[corner && f == b ? 1 : 0];
    bottom[0] = colors[corner && d == h ? -1 : 0];
    bottom[1] = colors[corner && f == h ? 1 : 0];
}

void upscale_scale2x(const std::uint32_t *src, const std::uint32_t *edges, int w, int h, std::uint32_t *dst) {
    constexpr int border = 1;
    static thread_local std::vector<std::uint32_t> padded;
    static thread_local std::vector<std::uint32_t> padded_colors;
    build_padded_source<border>(edges ? edges : src, w, h, padded);
    const auto *color_base = padded.data();
    if (edges && edges != src) {
        build_padded_source<border>(src, w, h, padded_colors);
        color_base = padded_colors.data();
    }
    const int pitch = w + 2 * border;
    const int dst_pitch = 2 * w;
    for (int y = 0; y < h; ++y) {
        const int offset = (y + border) * pitch + border;
        const auto *center = padded.data() + offset;
        const auto *colors = color_base + offset;
        auto *top = dst + 2 * y * dst_pitch;
        auto *bottom = top + dst_pitch;
        for (int x = 0; x < w; ++x)
            scale2x_block(center + x, colors + x, pitch, top + 2 * x, bottom + 2 * x);
    }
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

void upscale_xbrz_rows(const std::uint32_t *pbase, int w, std::uint8_t *bm, std::uint32_t *dst, int first, int last) {
    constexpr std::uint8_t kBlendNone = 0;
    constexpr std::uint8_t kBlendNormal = 1;
    constexpr std::uint8_t kBlendDominant = 2;

    // Precomputed 2x subpixel blend weights [0..256] for [noline, normal, shallow, steep, both].
    static constexpr int kWeights_z[5][4] = {
        {0, 0, 0, 53}, {0, 0, 0, 128}, {0, 0, 69, 187}, {0, 69, 0, 187}, {0, 40, 40, 216},
    };
    static constexpr int kWeights_w[5][4] = {
        {0, 0, 53, 0}, {0, 0, 128, 0}, {69, 0, 187, 0}, {0, 0, 187, 69}, {40, 0, 216, 40},
    };
    static constexpr int kWeights_y[5][4] = {
        {0, 53, 0, 0}, {0, 128, 0, 0}, {0, 187, 0, 69}, {69, 187, 0, 0}, {40, 216, 0, 40},
    };
    static constexpr int kWeights_x[5][4] = {
        {53, 0, 0, 0}, {128, 0, 0, 0}, {187, 69, 0, 0}, {187, 0, 69, 0}, {216, 40, 40, 0},
    };

    const int pw = w + 4;

    // Pass 1: evaluate each 2x2 corner {E, F, H, I} once per stripe.
    // Bit packing in blend_mask[y * w + x]:
    //   bits 0..1 = z (bottom-right), bits 2..3 = w (bottom-left),
    //   bits 4..5 = y (top-right),    bits 6..7 = x (top-left).
    // Include the corner row above this stripe, but update only its own mask rows.
    for (int y = first - 1; y < last; ++y) {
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

            const int dist_H_F = dist_ycbcr_i(G, E) + dist_ycbcr_i(E, C) + dist_ycbcr_i(p02, I) + dist_ycbcr_i(I, p20) +
                                 4 * dist_ycbcr_i(H, F);
            const int dist_E_I = dist_ycbcr_i(D, H) + dist_ycbcr_i(H, p12) + dist_ycbcr_i(B, F) + dist_ycbcr_i(F, p21) +
                                 4 * dist_ycbcr_i(E, I);

            if (dist_H_F < dist_E_I) {
                const std::uint8_t mode = (18 * dist_H_F < 5 * dist_E_I) ? kBlendDominant : kBlendNormal;
                if (x >= 0 && y >= first && E != F && E != H)
                    bm[y * w + x] |= mode; // z
                if (x + 1 < w && y + 1 < last && I != F && I != H)
                    bm[(y + 1) * w + (x + 1)] |= static_cast<std::uint8_t>(mode << 6); // x
            } else if (dist_H_F > dist_E_I) {
                const std::uint8_t mode = (18 * dist_E_I < 5 * dist_H_F) ? kBlendDominant : kBlendNormal;
                if (x + 1 < w && y >= first && F != E && F != I)
                    bm[y * w + (x + 1)] |= static_cast<std::uint8_t>(mode << 2); // w
                if (x >= 0 && y + 1 < last && H != E && H != I)
                    bm[(y + 1) * w + x] |= static_cast<std::uint8_t>(mode << 4); // y
            }
        }
    }

    // Pass 2: emit 2x2 subpixels, skipping pixels with zero active corners.
    const int dst_stride = w * 2;
    for (int y = first; y < last; ++y) {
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
                    (blend_z == kBlendDominant) || !((blend_y != kBlendNone && !is_pix_equal(E, G)) ||
                                                     (blend_w != kBlendNone && !is_pix_equal(E, C)) ||
                                                     (is_pix_equal(G, H) && is_pix_equal(H, I) && is_pix_equal(I, F) &&
                                                      is_pix_equal(F, C) && !is_pix_equal(E, I)));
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
                    (blend_w == kBlendDominant) || !((blend_z != kBlendNone && !is_pix_equal(E, A)) ||
                                                     (blend_x != kBlendNone && !is_pix_equal(E, I)) ||
                                                     (is_pix_equal(A, D) && is_pix_equal(D, G) && is_pix_equal(G, H) &&
                                                      is_pix_equal(H, I) && !is_pix_equal(E, G)));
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
                    (blend_y == kBlendDominant) || !((blend_x != kBlendNone && !is_pix_equal(E, I)) ||
                                                     (blend_z != kBlendNone && !is_pix_equal(E, A)) ||
                                                     (is_pix_equal(I, F) && is_pix_equal(F, C) && is_pix_equal(C, B) &&
                                                      is_pix_equal(B, A) && !is_pix_equal(E, C)));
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
                    (blend_x == kBlendDominant) || !((blend_w != kBlendNone && !is_pix_equal(E, C)) ||
                                                     (blend_y != kBlendNone && !is_pix_equal(E, G)) ||
                                                     (is_pix_equal(C, B) && is_pix_equal(B, A) && is_pix_equal(A, D) &&
                                                      is_pix_equal(D, G) && !is_pix_equal(E, A)));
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

void upscale_xbrz_2x(const std::uint32_t *src, int w, int h, std::uint32_t *dst, bool parallel) {
    static thread_local std::vector<std::uint32_t> padded;
    static thread_local std::vector<std::uint8_t> blend_mask;
    build_padded_source(src, w, h, padded);
    blend_mask.assign(static_cast<std::size_t>(w) * h, 0);
    const std::uint32_t *pbase = padded.data() + 2 * (w + 4) + 2;
    std::uint8_t *bm = blend_mask.data();
    filter_rows(w, h, parallel, [=](int first, int last) { upscale_xbrz_rows(pbase, w, bm, dst, first, last); });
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

// Spatial weights: pow(1 - |d| / FRANGE, 1 / FSIGMA) for FRANGE = 3.0, FSIGMA = 0.65.
constexpr float kSpatial[5] = {0.18448740f, 0.53590624f, 1.0f, 0.53590624f, 0.18448740f};

void deband_horizontal(const std::uint32_t *src, int w, std::uint32_t *mid, int first, int last) {
    for (int y = first; y < last; ++y) {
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
}

void deband_vertical(const std::uint32_t *mid, int w, int h, std::uint32_t *dst, int first, int last) {
    for (int y = first; y < last; ++y) {
        const std::uint32_t *rows[5] = {
            mid + clamp_coord(y - 2, h) * w, mid + clamp_coord(y - 1, h) * w, mid + y * w,
            mid + clamp_coord(y + 1, h) * w, mid + clamp_coord(y + 2, h) * w,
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

} // namespace

void deband_frame(const std::uint32_t *src, int w, int h, std::uint32_t *dst, bool parallel) {
    if (!src || !dst || w <= 0 || h <= 0)
        return;

    static thread_local std::vector<std::uint32_t> tmp;
    tmp.resize(static_cast<std::size_t>(w) * h);
    std::uint32_t *mid = tmp.data();

    filter_rows(w, h, parallel, [=](int first, int last) { deband_horizontal(src, w, mid, first, last); });
    // Vertical sampling crosses the split, so it starts only after both horizontal stripes finish.
    filter_rows(w, h, parallel, [=](int first, int last) { deband_vertical(mid, w, h, dst, first, last); });
}

bool upscale_2x(int upscale_filter, const std::uint32_t *src, int src_w, int src_h, std::uint32_t *dst, bool parallel,
                const std::uint32_t *scale2x_edges) {
    if (!src || !dst || src_w <= 0 || src_h <= 0)
        return false;
    switch (upscale_filter) {
    case GEX_UPSCALE_XBRZ:
        upscale_xbrz_2x(src, src_w, src_h, dst, parallel);
        return true;
    case GEX_UPSCALE_SCALE2X:
        upscale_scale2x(src, scale2x_edges, src_w, src_h, dst);
        return true;
    case GEX_UPSCALE_NONE:
    default:
        return false;
    }
}

} // namespace gex
