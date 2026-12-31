#pragma once

#include "render_kernel.h"
#include "gex/engine/vram_uploads.h"
#include <cstddef>
#include <cstdint>

namespace gex::jaguar {

class RomReadCache {
  public:
    void map(const void *source, std::uint32_t size);
    void remember(const void *destination, const void *source, std::uint32_t size);
    const std::uint8_t *find(const void *pixels, std::uint32_t size) const;

  private:
    struct Read {
        std::uintptr_t destination{};
        const std::uint8_t *source{};
        std::uint32_t size{};
    };
    Read reads_[128]{};
    Read mapped_{};
    unsigned next_{};
};

class TextureMemory {
  public:
    using Transfer = void (*)(std::uint16_t *, const void *, unsigned, unsigned, unsigned, unsigned, VramPixelEncoding);
    using Resolve = const std::uint8_t *(*)(const JaguarTexturePage &);
    explicit TextureMemory(JaguarTexturePage *pages, Transfer transfer = nullptr, Resolve resolve = nullptr)
        : pages_(pages), transfer_(transfer), resolve_(resolve) {}
    bool upload(Rect16 rect, const void *pixels, VramPixelEncoding encoding, const RomReadCache &reads);
    void reset();
    void finish_frame(const std::uint32_t *protected_pages);
    std::size_t ram_bytes() const;
    std::size_t rom_bytes() const;

  private:
    struct Retired {
        std::uint16_t *words;
        Retired *next;
    };
    JaguarTexturePage *pages_;
    Transfer transfer_;
    Resolve resolve_;
    std::uint32_t protected_[JAG_PAGE_COUNT / 32]{};
    Retired *retired_{};
};

RomReadCache &rom_reads();
void upload_texture_on_dsp(std::uint16_t *destination, const void *source, unsigned width, unsigned height,
                           unsigned destination_stride, unsigned source_stride, VramPixelEncoding encoding);
} // namespace gex::jaguar
