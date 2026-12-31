#pragma once

#include "object_processor.h"
#include "gex/engine/vram_uploads.h"

namespace gex::jaguar {

class NativeAtlas {
  public:
    using Resolve = const std::uint8_t *(*)(const JaguarTexturePage &, const std::uint8_t *, unsigned, unsigned);
    explicit NativeAtlas(Resolve resolve = nullptr) : resolve_(resolve) {}
    bool mount(RomFile file);
    bool sample(const JaguarDraw &draw, const JaguarTexturePage *pages, NativeBitmap &bitmap);
    const std::uint8_t *resolve_page(const JaguarTexturePage &page) const;
    void invalidate(Rect16 rect);
    bool enabled() const {
        return count_ != 0;
    }
    unsigned cache_hits() const {
        return hits_;
    }
    unsigned cache_misses() const {
        return misses_;
    }
    const std::uint8_t *palette() const {
        return image_ ? image_ + 32 + count_ * 32 : nullptr;
    }

  private:
    enum : std::uint16_t { page_mask = 0x0fff, transparent_flag = 0x1000, mask_flag = 0x2000 };
    struct Entry {
        // Texture pages leave four bits available for immutable bitmap flags.
        std::uint16_t page_flags{}, clut{};
        std::uint32_t color{};
        const std::uint8_t *pixels{};
        std::uint32_t age{};
    };
    static_assert(JAG_PAGE_COUNT == page_mask + 1, "atlas cache page flags");
    const std::uint8_t *lookup(const std::uint16_t *words, std::uint32_t color) const;
    const std::uint8_t *image_{};
    std::uint32_t count_{}, age_{};
    std::uint32_t page_count_{}, page_index_{};
    Resolve resolve_;
    unsigned hits_{}, misses_{};
    Entry cache_[128][4]{};
    std::uint32_t dirty_pages_[JAG_PAGE_COUNT / 32]{};
    std::uint32_t dirty_palettes_[512 * 64 / 32]{};
    bool dirty_{};

    void invalidate_pending();
};

const std::uint8_t *resolve_texture_on_dsp(const JaguarTexturePage &page, const std::uint8_t *image, unsigned count,
                                           unsigned index);

} // namespace gex::jaguar
