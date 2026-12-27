#include "gex/platform/pixel_scaler.h"
#include "gex/game/settings.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#ifdef __WIIU__
#include <coreinit/core.h>
#endif

#ifdef GEX_WIIU
#include "sdl2/thread_local.h"
// CafeOS RPX files do not support the compiler's native TLS relocations.
#define GEX_FILTER_LOCAL(type, name, ...)                                                                              \
    static gex::SdlThreadLocal<type> name##_storage;                                                                   \
    auto &name = name##_storage.get(__VA_ARGS__)
#else
#define GEX_FILTER_LOCAL(type, name, ...)                                                                              \
    static thread_local type name {                                                                                    \
        __VA_ARGS__                                                                                                    \
    }
#endif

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
EM_ASYNC_JS(void, await_filter, (void *address, int expected), {
    const result = Atomics.waitAsync(HEAP32, address / 4, expected);
    if (result.async)
        await result.value;
});

class FilterWorker {
  public:
    explicit FilterWorker(int total_threads) {
        const int helpers = std::max(0, total_threads - 1);
        for (int i = 0; i < helpers; ++i) {
            pthread_t thread;
            const int error = pthread_create(&thread, nullptr, work, this);
            if (error != 0) {
                std::fprintf(stderr, "GEX postprocessing worker unavailable: pthread_create returned %d\n", error);
                break;
            }
            pthread_detach(thread);
            ++worker_count_;
        }
    }

    template <typename Rows> void run(int height, const Rows &rows) {
        if (worker_count_ == 0) {
            rows(0, height);
            return;
        }
        const int total_threads = worker_count_ + 1;
        // The helpers may still be reading the job when Asyncify unwinds the caller.
        static std::optional<Rows> job;
        context_ = &job.emplace(rows);
        height_ = height;
        chunk_ = std::max(8, std::min(16, (height + total_threads * 4 - 1) / (total_threads * 4)));
        task_ = [](const void *context, int first, int last) { (*static_cast<const Rows *>(context))(first, last); };
        next_row_.store(0, std::memory_order_relaxed);
        remaining_.store(worker_count_, std::memory_order_relaxed);
        generation_.fetch_add(1, std::memory_order_release);
        emscripten_futex_wake(&generation_, worker_count_);

        run_chunks();

        // Yield through Asyncify instead of blocking the browser's main thread.
        int rem = remaining_.load(std::memory_order_acquire);
        while (rem != 0) {
            await_filter(&remaining_, rem);
            rem = remaining_.load(std::memory_order_acquire);
        }
    }

  private:
    void run_chunks() {
        const int h = height_;
        const int c = chunk_;
        const auto fn = task_;
        const void *ctx = context_;
        for (;;) {
            const int first = next_row_.fetch_add(c, std::memory_order_relaxed);
            if (first >= h)
                break;
            const int last = std::min(first + c, h);
            fn(ctx, first, last);
        }
    }

    static void *work(void *context) {
        auto &worker = *static_cast<FilterWorker *>(context);
        int seen_gen = 0;
        for (;;) {
            while (worker.generation_.load(std::memory_order_acquire) == seen_gen)
                emscripten_futex_wait(&worker.generation_, seen_gen, INFINITY);
            seen_gen = worker.generation_.load(std::memory_order_acquire);
            worker.run_chunks();
            if (worker.remaining_.fetch_sub(1, std::memory_order_acq_rel) == 1)
                emscripten_futex_wake(&worker.remaining_, 1);
        }
    }

    std::atomic<int> generation_{0};
    std::atomic<int> next_row_{0};
    std::atomic<int> remaining_{0};
    void (*task_)(const void *, int, int){};
    const void *context_{};
    int height_{};
    int chunk_{16};
    int worker_count_{0};
};

FilterWorker *filter_worker() {
    if (!emscripten_is_main_browser_thread())
        return nullptr;
    const int target_threads = std::min(2, emscripten_num_logical_cores());
    if (target_threads < 2)
        return nullptr;
    // The browser tears down these detached workers with the page.
    static FilterWorker worker(target_threads);
    return &worker;
}
#elif !defined(__DREAMCAST__) && !defined(__EMSCRIPTEN__)
int available_cpus() {
#ifdef __WIIU__
    // devkitPPC's hardware_concurrency() returns zero despite the three Espresso cores.
    return std::max(1, static_cast<int>(OSGetCoreCount()));
#elif defined(__linux__)
    cpu_set_t allowed;
    if (sched_getaffinity(0, sizeof(allowed), &allowed) == 0) {
        const int count = CPU_COUNT(&allowed);
        if (count > 0)
            return count;
    }
#elif defined(_WIN32) && !defined(GEX_UWP)
    DWORD_PTR allowed = 0, system = 0;
    if (GetProcessAffinityMask(GetCurrentProcess(), &allowed, &system) && allowed != 0) {
        int count = 0;
        for (DWORD_PTR m = allowed; m != 0; m &= (m - 1))
            ++count;
        if (count > 0)
            return count;
    }
#endif
    const unsigned hw = std::thread::hardware_concurrency();
    return hw > 0 ? static_cast<int>(hw) : 1;
}

class FilterWorker {
  public:
    explicit FilterWorker(int total_threads) {
        const int helpers = std::max(0, total_threads - 1);
        threads_.reserve(static_cast<std::size_t>(helpers));
        for (int i = 0; i < helpers; ++i) {
            try {
                threads_.emplace_back([this] { work(); });
            } catch (const std::system_error &error) {
                std::fprintf(stderr, "GEX postprocessing worker unavailable: %s\n", error.what());
                break;
            }
        }
    }

    ~FilterWorker() {
        if (threads_.empty())
            return;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
            ++generation_;
        }
        changed_.notify_all();
        for (auto &t : threads_) {
            if (t.joinable())
                t.join();
        }
    }

    template <typename Rows> void run(int height, const Rows &rows) {
        if (threads_.empty()) {
            rows(0, height);
            return;
        }
        const int total_threads = static_cast<int>(threads_.size()) + 1;
        // Dynamic row chunks prevent big.LITTLE or preempted cores from stalling the frame.
        const int chunk = std::max(8, std::min(16, (height + total_threads * 4 - 1) / (total_threads * 4)));
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            context_ = &rows;
            height_ = height;
            chunk_ = chunk;
            task_ = [](const void *context, int first, int last) {
                (*static_cast<const Rows *>(context))(first, last);
            };
            next_row_.store(0, std::memory_order_relaxed);
            remaining_.store(static_cast<int>(threads_.size()), std::memory_order_relaxed);
            ++generation_;
        }
        changed_.notify_all();

        run_chunks();

        if (remaining_.load(std::memory_order_acquire) != 0) {
            std::unique_lock<std::mutex> lock(mutex_);
            done_.wait(lock, [this] { return remaining_.load(std::memory_order_acquire) == 0; });
        }
    }

  private:
    void run_chunks() {
        const int h = height_;
        const int c = chunk_;
        const auto fn = task_;
        const void *ctx = context_;
        for (;;) {
            const int first = next_row_.fetch_add(c, std::memory_order_relaxed);
            if (first >= h)
                break;
            const int last = std::min(first + c, h);
            fn(ctx, first, last);
        }
    }

    void work() {
        std::uint64_t seen_gen = 0;
        std::unique_lock<std::mutex> lock(mutex_);
        for (;;) {
            changed_.wait(lock, [this, seen_gen] { return generation_ != seen_gen || stop_; });
            if (stop_) {
#ifdef GEX_WIIU
                SDL_TLSCleanup();
#endif
                return;
            }
            seen_gen = generation_;
            lock.unlock();
            run_chunks();
            if (remaining_.fetch_sub(1, std::memory_order_acq_rel) == 1) {
                lock.lock();
                done_.notify_one();
            } else {
                lock.lock();
            }
        }
    }

    std::mutex mutex_;
    std::condition_variable changed_;
    std::condition_variable done_;
    void (*task_)(const void *, int, int){};
    const void *context_{};
    int height_{};
    int chunk_{16};
    std::uint64_t generation_{0};
    std::atomic<int> next_row_{0};
    std::atomic<int> remaining_{0};
    bool stop_{};
    std::vector<std::thread> threads_;
};

FilterWorker *filter_worker() {
#ifdef __WIIU__
    constexpr int max_threads = 3;
#else
    constexpr int max_threads = 2;
#endif
    GEX_FILTER_LOCAL(const int, target_threads, std::min(max_threads, available_cpus()));
    if (target_threads < 2)
        return nullptr;
    GEX_FILTER_LOCAL(FilterWorker, worker, target_threads);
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
    GEX_FILTER_LOCAL(std::vector<std::uint32_t>, padded);
    GEX_FILTER_LOCAL(std::vector<std::uint32_t>, padded_colors);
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
    std::memset(bm + static_cast<std::size_t>(first) * w, 0, static_cast<std::size_t>(last - first) * w);

    // Pass 1: evaluate each 2x2 corner {E, F, H, I} once per stripe.
    // Bit packing in blend_mask[y * w + x]:
    //   bits 0..1 = z (bottom-right), bits 2..3 = w (bottom-left),
    //   bits 4..5 = y (top-right),    bits 6..7 = x (top-left).
    // Precompute NE and SE diagonal distances in a 3-row rolling L1 buffer so each
    // diagonal pair is evaluated once instead of 5x per corner.
    const int diag_stride = w + 3; // dx in [-2..w] -> index dx + 2
    GEX_FILTER_LOCAL(std::vector<std::int16_t>, diag_buf);
    const std::size_t need_diag = static_cast<std::size_t>(diag_stride) * 6;
    if (diag_buf.size() < need_diag)
        diag_buf.resize(need_diag);
    std::int16_t *ne_ring[3] = {
        diag_buf.data(),
        diag_buf.data() + diag_stride,
        diag_buf.data() + diag_stride * 2,
    };
    std::int16_t *se_ring[3] = {
        diag_buf.data() + diag_stride * 3,
        diag_buf.data() + diag_stride * 4,
        diag_buf.data() + diag_stride * 5,
    };

    auto fill_diag_row = [&](int dy, std::int16_t *ne_out, std::int16_t *se_out) {
        const std::uint32_t *r0 = pbase + dy * pw - 2;
        const std::uint32_t *r1 = pbase + (dy + 1) * pw - 2;
        for (int i = 0; i < diag_stride; ++i) {
            ne_out[i] = static_cast<std::int16_t>(dist_ycbcr_i(r1[i], r0[i + 1]));
            se_out[i] = static_cast<std::int16_t>(dist_ycbcr_i(r0[i], r1[i + 1]));
        }
    };

    fill_diag_row(first - 2, ne_ring[0], se_ring[0]);
    fill_diag_row(first - 1, ne_ring[1], se_ring[1]);

    // Include the corner row above this stripe, but update only its own mask rows.
    for (int y = first - 1, step = 0; y < last; ++y, ++step) {
        const int prev_slot = step % 3;
        const int cur_slot = (step + 1) % 3;
        const int next_slot = (step + 2) % 3;
        fill_diag_row(y + 1, ne_ring[next_slot], se_ring[next_slot]);

        const std::int16_t *ne_prev = ne_ring[prev_slot];
        const std::int16_t *ne_cur = ne_ring[cur_slot];
        const std::int16_t *ne_next = ne_ring[next_slot];
        const std::int16_t *se_prev = se_ring[prev_slot];
        const std::int16_t *se_cur = se_ring[cur_slot];
        const std::int16_t *se_next = se_ring[next_slot];

        const std::uint32_t *r_0 = pbase + y * pw;
        const std::uint32_t *r_p1 = pbase + (y + 1) * pw;

        for (int x = -1; x < w; ++x) {
            const std::uint32_t E = r_0[x];
            const std::uint32_t F = r_0[x + 1];
            const std::uint32_t H = r_p1[x];
            const std::uint32_t I = r_p1[x + 1];
            if ((E == F && H == I) || (E == H && F == I))
                continue;

            const int xi = x + 2;
            const int dist_H_F = ne_cur[xi - 1] + ne_prev[xi] + ne_next[xi] + ne_cur[xi + 1] + 4 * ne_cur[xi];
            const int dist_E_I = se_cur[xi - 1] + se_next[xi] + se_prev[xi] + se_cur[xi + 1] + 4 * se_cur[xi];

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
    GEX_FILTER_LOCAL(std::vector<std::uint32_t>, padded);
    GEX_FILTER_LOCAL(std::vector<std::uint8_t>, blend_mask);
    build_padded_source(src, w, h, padded);
    blend_mask.resize(static_cast<std::size_t>(w) * h);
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
const std::array<float, 1786> &bilateral_inv_sum_lut() {
    static const std::array<float, 1786> lut = [] {
        std::array<float, 1786> t{};
        t[0] = 0.0f;
        for (int i = 1; i < 1786; ++i)
            t[i] = 1.0f / static_cast<float>(i);
        return t;
    }();
    return lut;
}

inline float bilateral2p_wt(int cr, int cg, int cb, int csum, int sr, int sg, int sb, const float *inv_sum) {
    const int diff = iabs(cr - sr) + iabs(cg - sg) + iabs(cb - sb);
    const int sum = csum + sr + sg + sb;
    const int d233 = 233 * diff;
    if (d233 >= 35 * sum)
        return 0.0f;
    if (d233 <= 10 * sum)
        return 0.25f;
    return 0.35f - 2.33f * (static_cast<float>(diff) * inv_sum[sum]);
}

// Spatial weights: pow(1 - |d| / FRANGE, 1 / FSIGMA) for FRANGE = 3.0, FSIGMA = 0.65.
constexpr float kSpatial2 = 0.18448740f;
constexpr float kSpatial1 = 0.53590624f;

inline void deband_accum_tap(std::uint32_t s, std::uint32_t c, int cr, int cg, int cb, int csum, float spatial,
                             const float *inv_sum, float &same_w, float &sum_r, float &sum_g, float &sum_b,
                             float &wsum) {
    if (s == c) {
        same_w += spatial * 0.25f;
        return;
    }
    const int sr = static_cast<int>((s >> 16) & 0xffu);
    const int sg = static_cast<int>((s >> 8) & 0xffu);
    const int sb = static_cast<int>(s & 0xffu);
    const float wt = bilateral2p_wt(cr, cg, cb, csum, sr, sg, sb, inv_sum);
    if (wt <= 0.0f)
        return;
    const float weight = spatial * wt;
    sum_r += weight * static_cast<float>(sr);
    sum_g += weight * static_cast<float>(sg);
    sum_b += weight * static_cast<float>(sb);
    wsum += weight;
}

inline std::uint32_t deband_eval_5tap(std::uint32_t s0, std::uint32_t s1, std::uint32_t c, std::uint32_t s3,
                                      std::uint32_t s4, const float *inv_sum) {
    if (s0 == c && s1 == c && s3 == c && s4 == c)
        return c;

    const int cr = static_cast<int>((c >> 16) & 0xffu);
    const int cg = static_cast<int>((c >> 8) & 0xffu);
    const int cb = static_cast<int>(c & 0xffu);
    const int csum = cr + cg + cb + 255;

    // Center tap (d = 0): spatial = 1.0, wt(c, c) = 0.25.
    float same_w = 0.25f;
    float sum_r = 0.0f, sum_g = 0.0f, sum_b = 0.0f;
    float wsum = 0.0f;

    deband_accum_tap(s0, c, cr, cg, cb, csum, kSpatial2, inv_sum, same_w, sum_r, sum_g, sum_b, wsum);
    deband_accum_tap(s1, c, cr, cg, cb, csum, kSpatial1, inv_sum, same_w, sum_r, sum_g, sum_b, wsum);
    deband_accum_tap(s3, c, cr, cg, cb, csum, kSpatial1, inv_sum, same_w, sum_r, sum_g, sum_b, wsum);
    deband_accum_tap(s4, c, cr, cg, cb, csum, kSpatial2, inv_sum, same_w, sum_r, sum_g, sum_b, wsum);

    if (wsum == 0.0f)
        return c;

    const float inv = 1.0f / (wsum + same_w);
    const int out_r = static_cast<int>((sum_r + same_w * static_cast<float>(cr)) * inv + 0.5f);
    const int out_g = static_cast<int>((sum_g + same_w * static_cast<float>(cg)) * inv + 0.5f);
    const int out_b = static_cast<int>((sum_b + same_w * static_cast<float>(cb)) * inv + 0.5f);
    return 0xff000000u | (static_cast<std::uint32_t>(std::clamp(out_r, 0, 255)) << 16) |
           (static_cast<std::uint32_t>(std::clamp(out_g, 0, 255)) << 8) |
           static_cast<std::uint32_t>(std::clamp(out_b, 0, 255));
}

void deband_horizontal(const std::uint32_t *src, int w, std::uint32_t *mid, int first, int last) {
    const float *inv_sum = bilateral_inv_sum_lut().data();
    const int interior_end = std::max(2, w - 2);
    for (int y = first; y < last; ++y) {
        const std::uint32_t *srow = src + y * w;
        std::uint32_t *mrow = mid + y * w;

        const int left_end = std::min(2, w);
        for (int x = 0; x < left_end; ++x) {
            mrow[x] = deband_eval_5tap(srow[clamp_coord(x - 2, w)], srow[clamp_coord(x - 1, w)], srow[x],
                                       srow[clamp_coord(x + 1, w)], srow[clamp_coord(x + 2, w)], inv_sum);
        }
        for (int x = 2; x < interior_end; ++x) {
            mrow[x] = deband_eval_5tap(srow[x - 2], srow[x - 1], srow[x], srow[x + 1], srow[x + 2], inv_sum);
        }
        for (int x = interior_end; x < w; ++x) {
            mrow[x] = deband_eval_5tap(srow[clamp_coord(x - 2, w)], srow[clamp_coord(x - 1, w)], srow[x],
                                       srow[clamp_coord(x + 1, w)], srow[clamp_coord(x + 2, w)], inv_sum);
        }
    }
}

void deband_vertical(const std::uint32_t *mid, int w, int h, std::uint32_t *dst, int first, int last) {
    const float *inv_sum = bilateral_inv_sum_lut().data();
    for (int y = first; y < last; ++y) {
        const std::uint32_t *r0 = mid + clamp_coord(y - 2, h) * w;
        const std::uint32_t *r1 = mid + clamp_coord(y - 1, h) * w;
        const std::uint32_t *r2 = mid + y * w;
        const std::uint32_t *r3 = mid + clamp_coord(y + 1, h) * w;
        const std::uint32_t *r4 = mid + clamp_coord(y + 2, h) * w;
        std::uint32_t *drow = dst + y * w;

        for (int x = 0; x < w; ++x) {
            drow[x] = deband_eval_5tap(r0[x], r1[x], r2[x], r3[x], r4[x], inv_sum);
        }
    }
}

} // namespace

void deband_frame(const std::uint32_t *src, int w, int h, std::uint32_t *dst, bool parallel) {
    if (!src || !dst || w <= 0 || h <= 0)
        return;

    GEX_FILTER_LOCAL(std::vector<std::uint32_t>, tmp);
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
