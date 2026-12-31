#include "gex/engine/glob_runtime.h"
#include "gex/engine/block_requests.h"
#include "gex/engine/fixed_arithmetic.h"
#include "gex/engine/glob_scripts.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

#include <cstdlib>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <type_traits>
#include <unordered_map>
#include <vector>

extern "C" {
void assert_fail(const char *, ...);
void gob_resolve_extra_texture_materials(unsigned char *);
}

namespace {
enum class Kind { glob, frame, extra, frame_links, hit_boxes, contour, hotspots, array };
struct AllocationKey {
    const unsigned char *asset;
    Kind kind;

    bool operator==(const AllocationKey &other) const {
        return asset == other.asset && kind == other.kind;
    }
};
struct AllocationHash {
    size_t operator()(const AllocationKey &key) const {
        const std::hash<const void *> hash;
        return (hash(key.asset) << 1) ^ static_cast<size_t>(key.kind);
    }
};
struct alignas(std::max_align_t) Slab {
    Slab *next;
    size_t used, capacity;
};
struct Runtime {
    Runtime *next;
    unsigned char **sectors;
    Slab *slabs;
    std::unordered_map<AllocationKey, void *, AllocationHash> index;
    std::vector<Glob *> globs;
};
Runtime *runtimes;
constexpr size_t glob_cache_slots = 256;
struct CachedGlob {
    const void *address;
    Glob *glob;
};
CachedGlob glob_cache[glob_cache_slots];

void clear_glob_cache() {
    for (auto &entry : glob_cache)
        entry = {};
}

[[noreturn]] void invalid(const char *message) {
    assert_fail("%s", message);
    gex_debug_break();
    std::abort();
}

Runtime *runtime_for(unsigned char **sectors) {
    for (auto *runtime = runtimes; runtime; runtime = runtime->next)
        if (runtime->sectors == sectors)
            return runtime;
    return nullptr;
}

template <class T> T *allocate(unsigned char **sectors, const unsigned char *asset, Kind kind, size_t count = 1) {
    static_assert(std::is_trivially_destructible<T>::value, "GLOB arena records must be trivially destructible");
    if (count > SIZE_MAX / sizeof(T))
        invalid("GLOB runtime allocation size overflow");
    auto *runtime = runtime_for(sectors);
    if (!runtime) {
        runtime = new (std::nothrow) Runtime{runtimes, sectors, nullptr, {}, {}};
        if (!runtime)
            invalid("GLOB runtime ownership allocation failed");
        runtimes = runtime;
    }
    const size_t bytes = count ? count * sizeof(T) : sizeof(T);
    auto *slab = runtime->slabs;
    size_t offset = slab ? (slab->used + alignof(T) - 1) & ~(alignof(T) - 1) : 0;
    if (!slab || offset > slab->capacity || bytes > slab->capacity - offset) {
        const size_t capacity = bytes > 4096 ? bytes : 4096;
        if (capacity > SIZE_MAX - sizeof(Slab))
            invalid("GLOB runtime allocation size overflow");
        auto *storage = std::malloc(sizeof(Slab) + capacity);
        if (!storage)
            invalid("GLOB runtime allocation failed");
        slab = new (storage) Slab{runtime->slabs, 0, capacity};
        runtime->slabs = slab;
        offset = 0;
    }
    auto *data = reinterpret_cast<T *>(reinterpret_cast<unsigned char *>(slab) + sizeof(Slab) + offset);
    for (size_t i = 0; i < count; ++i)
        new (data + i) T{};
    slab->used = offset + bytes;
    if (asset)
        runtime->index.emplace(AllocationKey{asset, kind}, data);
    return data;
}

template <class T> T *existing(unsigned char **sectors, const unsigned char *asset, Kind kind) {
    auto *runtime = runtime_for(sectors);
    if (!runtime)
        return nullptr;
    const auto found = runtime->index.find({asset, kind});
    return found == runtime->index.end() ? nullptr : static_cast<T *>(found->second);
}

unsigned char *reference(unsigned char **sectors, const unsigned char *field) {
    const auto link = gex::archive_word(field);
    return link ? LINK_RESOLVE(sectors, link) : nullptr;
}

size_t list_length(const unsigned char *list) {
    if (!list)
        return 0;
    size_t count = 0;
    while (gex::archive_word(list + count * 4) & 1u) {
        if (++count >= gex::retail_block_bytes / 4)
            invalid("Unterminated GLOB link list");
    }
    return count;
}

unsigned char *hit_boxes(unsigned char **sectors, const unsigned char *asset) {
    if (!asset)
        return nullptr;
    if (auto *result = existing<int32_t>(sectors, asset, Kind::hit_boxes))
        return reinterpret_cast<unsigned char *>(result);
    size_t count = 0;
    while (gex::archive_word(asset + count * 16) != 0x80000000u) {
        if (++count >= gex::retail_block_bytes / 16)
            invalid("Invalid GLOB animation frame");
    }
    const size_t words = count * 4 + 1;
    auto *result = allocate<int32_t>(sectors, asset, Kind::hit_boxes, words);
    for (size_t i = 0; i < words; ++i)
        result[i] = gex::signed_word_value(gex::archive_word(asset + i * 4));
    return reinterpret_cast<unsigned char *>(result);
}

unsigned char *contour(unsigned char **sectors, const unsigned char *asset) {
    if (!asset)
        return nullptr;
    if (auto *result = existing<uint32_t>(sectors, asset, Kind::contour))
        return reinterpret_cast<unsigned char *>(result);
    const auto width = gex::archive_word(asset + 8);
    if (width > gex::retail_block_bytes - 13)
        invalid("Invalid GLOB animation frame");
    const size_t bytes = 12 + width + 1;
    auto *result = allocate<uint32_t>(sectors, asset, Kind::contour, (bytes + 3) / 4);
    for (unsigned i = 0; i < 3; ++i)
        result[i] = gex::archive_word(asset + i * 4);
    auto *data = reinterpret_cast<unsigned char *>(result);
    std::memcpy(data + 12, asset + 12, width + 1);
    return data;
}

unsigned char *hotspots(unsigned char **sectors, const unsigned char *asset) {
    if (!asset)
        return nullptr;
    if (auto *result = existing<int32_t>(sectors, asset, Kind::hotspots))
        return reinterpret_cast<unsigned char *>(result);
    const auto count = gex::archive_word(asset);
    if (count >= gex::retail_block_bytes / 8)
        invalid("Invalid GLOB animation frame");
    const size_t words = count * 2 + 1;
    auto *result = allocate<int32_t>(sectors, asset, Kind::hotspots, words);
    for (size_t i = 0; i < words; ++i)
        result[i] = gex::signed_word_value(gex::archive_word(asset + i * 4));
    return reinterpret_cast<unsigned char *>(result);
}

GlobExtra *extra(unsigned char **sectors, const unsigned char *asset) {
    if (auto *result = existing<GlobExtra>(sectors, asset, Kind::extra))
        return result;
    auto *result = allocate<GlobExtra>(sectors, asset, Kind::extra);
    result->offset = gex::archive_word(asset);
    result->flags = gex::archive_word(asset + 4);
    result->image = reference(sectors, asset + 8);
    result->palette = reference(sectors, asset + 12);
    if (result->palette)
        result->palette += 4;
    result->color = gex::archive_word(asset + 16);
    if (result->image)
        gob_resolve_extra_texture_materials(result->image);
    return result;
}

GXObFrame *frame(unsigned char **sectors, const unsigned char *asset) {
    if (auto *result = existing<GXObFrame>(sectors, asset, Kind::frame))
        return result;
    auto *result = allocate<GXObFrame>(sectors, asset, Kind::frame);
    result->flags = gex::archive_word(asset);
    result->word4 = gex::archive_word(asset + 4);
    result->word8 = gex::archive_word(asset + 8);
    result->word12 = gex::archive_word(asset + 12);
    result->data = hit_boxes(sectors, reference(sectors, asset + 16));
    const auto *links = reference(sectors, asset + 20);
    if (links) {
        auto *runtime = existing<GlobFrameLinks>(sectors, links, Kind::frame_links);
        if (!runtime) {
            runtime = allocate<GlobFrameLinks>(sectors, links, Kind::frame_links);
            runtime->last = gex::signed_word_value(gex::archive_word(links));
            const auto *entries = reference(sectors, links + 4);
            if (entries) {
                if (runtime->last >= static_cast<int32_t>(gex::retail_block_bytes / 4))
                    invalid("Invalid GLOB frame link count");
                const size_t count = runtime->last < 0 ? 0 : static_cast<size_t>(runtime->last) + 1;
                runtime->frames = allocate<unsigned char *>(sectors, nullptr, Kind::array, count + 1);
                for (size_t i = 0; i < count; ++i)
                    runtime->frames[i] = hotspots(sectors, reference(sectors, entries + i * 4));
            }
        }
        result->frames = runtime;
    }
    const auto *parts = reference(sectors, asset + 24);
    if (parts) {
        const auto count = list_length(parts);
        result->extras = allocate<GlobExtra *>(sectors, nullptr, Kind::array, count + 1);
        for (size_t i = 0; i < count; ++i)
            result->extras[i] = extra(sectors, reference(sectors, parts + i * 4));
    }
    if (result->flags & 1u)
        result->hotspot_a = reference(sectors, asset + 28);
    if (result->flags & 2u)
        result->hotspot_b = contour(sectors, reference(sectors, asset + 32));
    return result;
}
} // namespace

Glob *gex::build_glob(unsigned char **sectors, const unsigned char *asset) {
    if (auto *result = existing<Glob>(sectors, asset, Kind::glob))
        return result;
    auto *result = allocate<Glob>(sectors, asset, Kind::glob);
    // Different archives can register the same packed address with distinct ownership.
    clear_glob_cache();
    runtime_for(sectors)->globs.push_back(result);
    result->asset = asset;
    result->sectors = sectors;
    result->gxlob_version = archive_word(asset + 8);
    result->gxlob_numAnims = signed_word_value(archive_word(asset + 12));
    const auto *groups = reference(sectors, asset);
    result->group_count = list_length(groups);
    result->gxlob_anims = allocate<GXObFrame **>(sectors, nullptr, Kind::array, result->group_count + 1);
    result->frame_counts = allocate<size_t>(sectors, nullptr, Kind::array, result->group_count);
    for (size_t group = 0; group < result->group_count; ++group) {
        const auto *entries = reference(sectors, groups + group * 4);
        const auto count = list_length(entries);
        auto **frames = allocate<GXObFrame *>(sectors, nullptr, Kind::array, count + 1);
        result->frame_counts[group] = count + 1;
        result->gxlob_anims[group] = frames;
        for (size_t i = 0; i < count; ++i)
            frames[i] = frame(sectors, reference(sectors, entries + i * 4));
    }
    const auto *scripts = reference(sectors, asset + 4);
    if (scripts) {
        const auto count = list_length(scripts);
        result->gxlob_scripts = allocate<unsigned char *>(sectors, nullptr, Kind::array, count + 1);
        for (size_t i = 0; i < count; ++i)
            result->gxlob_scripts[i] = reference(sectors, scripts + i * 4);
    }
    if (result->gxlob_version) {
        const auto *counts = reference(sectors, asset + 16);
        if (result->group_count && !counts)
            invalid("Missing GLOB frame counts");
        result->gxlob_numFrames = allocate<int32_t>(sectors, nullptr, Kind::array, result->group_count);
        for (size_t i = 0; i < result->group_count; ++i)
            result->gxlob_numFrames[i] = signed_word_value(archive_word(counts + i * 4));
    }
    return result;
}

Glob *gex::find_glob(const void *address) {
    const auto key = reinterpret_cast<std::uintptr_t>(address);
    auto &cached = glob_cache[((key >> 4) ^ (key >> 12)) & (glob_cache_slots - 1)];
    if (cached.glob && cached.address == address)
        return cached.glob;
    for (auto *runtime = runtimes; runtime; runtime = runtime->next)
        for (auto *glob : runtime->globs)
            if (glob->asset == address || glob == address) {
                cached = {address, glob};
                return glob;
            }
    return nullptr;
}

GXObFrame *gex::glob_frame(Glob *glob, int32_t group, int32_t index) {
    if (!glob || group < 0 || static_cast<size_t>(group) >= glob->group_count)
        invalid("Invalid GLOB animation group");
    if (index < 0 || static_cast<size_t>(index) >= glob->frame_counts[group])
        invalid("Invalid GLOB animation frame");
    return glob->gxlob_anims[group][index];
}

void gex::release_glob_runtime(unsigned char **sectors) {
    auto **link = &runtimes;
    while (*link && (*link)->sectors != sectors)
        link = &(*link)->next;
    if (!*link)
        return;
    clear_glob_cache();
    auto *runtime = *link;
    *link = runtime->next;
    for (auto *slab = runtime->slabs; slab;) {
        auto *next = slab->next;
        std::free(slab);
        slab = next;
    }
    delete runtime;
}

unsigned char *gex::first_glob_script_set(const void *address) {
    if (!address)
        return nullptr;
    if (const auto *glob = find_glob(address))
        return glob->gxlob_scripts ? glob->gxlob_scripts[0] : nullptr;
    auto **sectors = find_sector_table(address);
    if (!sectors) {
        gex_cdio_debug("GLOB script lookup outside a loaded archive\n");
        return nullptr;
    }
    const auto link = archive_word(static_cast<const unsigned char *>(address) + 4);
    if (!link)
        return nullptr;
    const auto *entry = LINK_RESOLVE(sectors, link);
    return (archive_word(entry) & 1u) ? reference(sectors, entry) : nullptr;
}
