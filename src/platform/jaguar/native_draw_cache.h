#pragma once

#include "object_processor.h"
#include "gex/engine/vram_uploads.h"

namespace gex::jaguar {

class NativeDrawCache {
  public:
    void clear() {
        for (auto &entry : entries_)
            entry.count = 0;
    }

    void discard(unsigned index) {
        if (index < capacity)
            entries_[index].count = 0;
    }

    void invalidate(Rect16 rect) {
        for (auto &entry : entries_) {
            if (!entry.count)
                continue;
            const int cx = (entry.clut & 63) * 16, cy = (entry.clut >> 6) & 511;
            const bool palette = cy < rect.y + rect.h && cy + 1 > rect.y && cx < rect.x + rect.w && cx + 16 > rect.x;
            if (palette || (overlaps((std::uint32_t(entry.v) >> 16) & 255, entry.height, (entry.material >> 25) & 1,
                                     (entry.tpage & 16) * 16, 1, rect.y, rect.h) &&
                            overlaps((std::uint32_t(entry.u) >> 16) & 255, entry.width, (entry.material >> 24) & 1,
                                     (entry.tpage & 15) * 64, 4, rect.x, rect.w)))
                entry.count = 0;
        }
    }

    unsigned reuse(unsigned index, const JaguarDraw &draw, const ObjectFrame &source, ObjectFrame &target) const {
        if (index >= capacity || !eligible(draw))
            return 0;
        const auto &entry = entries_[index];
        if (!entry.count || entry.u != draw.u || entry.v != draw.v || entry.material != material(draw) ||
            entry.tpage != draw.tpage || entry.clut != draw.clut || entry.width != draw.width ||
            entry.height != draw.height || entry.last > source.count || target.count + entry.count > 1024)
            return 0;
        const int dx = draw.x - entry.x, dy = (draw.y - entry.y) * 2;
        for (unsigned i = entry.first; i < entry.last; ++i) {
            const auto first = source.first[i][1];
            if (first & 7)
                continue;
            const auto next = target.count++;
            target.first[next][0] = source.first[i][0];
            target.first[next][1] = (first & ~0x3ff8u) | (unsigned(int((first >> 3) & 2047) + dy) << 3);
            target.objects[next][2] = source.objects[i][2];
            target.objects[next][3] = (source.objects[i][3] & ~4095u) | ((source.objects[i][3] + unsigned(dx)) & 4095);
        }
        return entry.draws;
    }

    void remember(unsigned index, const JaguarDraw &draw, unsigned first, unsigned last, unsigned draws) {
        if (index >= capacity)
            return;
        auto &entry = entries_[index];
        if (!eligible(draw) || first == last) {
            entry.count = 0;
            return;
        }
        entry = {draw.u,
                 draw.v,
                 material(draw),
                 draw.tpage,
                 draw.clut,
                 static_cast<std::uint16_t>(draw.width),
                 static_cast<std::uint16_t>(draw.height),
                 draw.x,
                 draw.y,
                 static_cast<std::uint16_t>(first),
                 static_cast<std::uint16_t>(last),
                 static_cast<std::uint16_t>(last - first),
                 static_cast<std::uint16_t>(draws)};
    }

    void retain(const std::uint16_t *prefix, unsigned draws) {
        for (unsigned i = 0; i < capacity; ++i) {
            auto &entry = entries_[i];
            if (i >= draws || (entry.count && prefix[entry.last] - prefix[entry.first] != entry.count)) {
                entry.count = 0;
                continue;
            }
            if (entry.count) {
                entry.first = prefix[entry.first];
                entry.last = prefix[entry.last];
            }
        }
    }

    void finish(bool grouped) {
        if (grouped)
            for (auto &entry : entries_)
                if (entry.count) {
                    entry.first += entry.first / 8 + 1;
                    entry.last += (entry.last - 1) / 8 + 1;
                }
    }

  private:
    static constexpr unsigned capacity = 256;
    struct Entry {
        std::int32_t u, v;
        std::uint32_t material;
        std::uint16_t tpage, clut, width, height;
        std::int16_t x, y;
        std::uint16_t first, last, count, draws;
    };
    static_assert(sizeof(Entry) == 32, "native command cache size");
    Entry entries_[capacity]{};

    static bool eligible(const JaguarDraw &draw) {
        return draw.flags == JAG_TEXTURED && draw.opacity == 255 && !((draw.tpage >> 7) & 3) && !draw.dv_dx &&
               !draw.du_dy && (draw.du_dx == 65536 || draw.du_dx == -65536) &&
               (draw.dv_dy == 65536 || draw.dv_dy == -65536);
    }

    static bool overlaps(unsigned start, unsigned count, bool reverse, int base, unsigned scale, int position,
                         int length) {
        if (!length)
            return false;
        if (count >= 256)
            return base < position + length && base + int(256 / scale) > position;
        const unsigned first = (reverse ? start - count + 1 : start) & 255, end = first + count;
        const unsigned stop = end < 256 ? end : 256;
        return (base + int(first / scale) < position + length && base + int((stop + scale - 1) / scale) > position) ||
               (end > 256 && base < position + length && base + int((end - 256 + scale - 1) / scale) > position);
    }

    static std::uint32_t material(const JaguarDraw &draw) {
        return (unsigned(draw.red) << 16) | (unsigned(draw.green) << 8) | draw.blue | (unsigned(draw.du_dx < 0) << 24) |
               (unsigned(draw.dv_dy < 0) << 25) | (unsigned(draw.x == 0) << 26) |
               (unsigned(draw.x + draw.width == 320) << 27);
    }
};

} // namespace gex::jaguar
