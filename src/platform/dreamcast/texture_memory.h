#pragma once

#include "gex/engine/vram_uploads.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace gex::dc {

using TextureBlockMask = std::array<std::uint64_t, 4>;
TextureBlockMask sampled_texture_blocks(const std::uint16_t *u, const std::uint16_t *v);

inline std::uint16_t ps1_to_argb1555(std::uint16_t color) {
    if (color == 0)
        return 0;
    return static_cast<std::uint16_t>(0x8000u | ((color & 0x001fu) << 10) | (color & 0x03e0u) |
                                      ((color >> 10) & 0x001fu));
}

// The authoritative image is already a PVR PAL4 texture, not a CPU framebuffer.
// Each 64-word x 256-row page is independently resident and cannot be evicted.
class NativeTextureMemory {
  public:
    static constexpr int width = 1024;
    static constexpr int height = 512;
    static constexpr std::size_t page_bytes = 32768;
    static constexpr std::size_t block_bytes = 128;

    class Storage {
      public:
        virtual ~Storage() = default;
        virtual void *allocate(std::size_t bytes) = 0;
        virtual void release(void *page) = 0;
        // Called once before a changed upload; newly allocated pages have no readers.
        virtual void prepare_write(Rect16 rect) = 0;
        // Destination, source and length are 32-byte aligned for SH-4 store queues.
        // The caller has already synchronized existing GPU readers.
        virtual void write(void *destination, const void *source, std::size_t bytes) = 0;
        // Use aligned 32-bit bus stores, never byte/halfword stores.
        virtual void write_pair(void *destination, std::uint32_t first, std::uint32_t second) = 0;
    };

    explicit NativeTextureMemory(Storage &storage) : storage_(storage) {}
    ~NativeTextureMemory();
    NativeTextureMemory(const NativeTextureMemory &) = delete;
    NativeTextureMemory &operator=(const NativeTextureMemory &) = delete;

    bool upload(Rect16 rect, const void *pixels, VramPixelEncoding encoding, bool &changed);
    void *ensure_page(int x, int y);
    void *page(int x, int y) const {
        return pages_[y * 16 + x];
    }
    std::uint16_t word(int x, int y) const;
    void read_words(int x, int y, int w, int h, std::uint16_t *out, int pitch) const;
    // Reconstruct a 16x16 Morton block of a disposable 8-/15-bit texture view.
    void read_indexed8_block(int page_x, int page_y, int bx, int by, std::uint8_t *out) const;
    void read_argb1555_block(int page_x, int page_y, int bx, int by, std::uint16_t *out) const;
    // The renderer synchronizes this disposable destination; untouched blocks stay dirty.
    unsigned update_view(int mode, int page_x, int page_y, void *destination, TextureBlockMask &dirty,
                         const TextureBlockMask &needed) const;
    const std::uint16_t *palette(std::uint32_t offset, unsigned count);
    void clear_palette_cache() {
        palettes_.clear();
    }

  private:
    static std::size_t word_byte_offset(unsigned x, unsigned y);
    void update_palettes(Rect16 rect, const void *pixels, VramPixelEncoding encoding);

    Storage &storage_;
    std::array<void *, 32> pages_{};
    std::map<std::uint32_t, std::vector<std::uint16_t>> palettes_;
};

} // namespace gex::dc
