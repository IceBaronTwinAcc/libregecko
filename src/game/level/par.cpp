#include "gex/engine/parallax.h"
#include "gex/game/level_state.h"

#include "gex/engine/level_api.h"
#include "gex/engine/block_requests.h"
#include "gex/engine/debug.h"

// --- par_clear_parallaxs ---
extern "C" void PAR_ClearParallaxs() {
    for (auto &archive : gex::parallax_archives) {
        PAR_FreeParallaxs(archive.sectors);
        archive = {};
    }
}

// --- par_free_parallaxs ---
extern "C" {
extern "C" void PAR_FreeParallaxs(unsigned char **sectors) {
    if (sectors)
        BLOC_FreeBlocks(sectors);
}
}

// --- par_load_parallaxs ---
extern "C" {
void BLOC_WaitForBlocksToLoad();

void PAR_LoadParallaxs(int parallaxId, gex::ParallaxArchive *result) {
    unsigned char **base = nullptr;
    unsigned char *root = nullptr;
    BLOC_LoadBlocks(gBlockAnims->directory, parallaxId, &base, &root);
    BLOC_WaitForBlocksToLoad();
    if (!base || !root) {
        assert_fail("Could not load parallax %d", parallaxId);
        PAR_FreeParallaxs(base);
        return;
    }
    auto *entry = LINK_RESOLVE(base, gex::archive_word(root));
    unsigned char *first = nullptr;
    for (auto link = gex::archive_word(entry); link; link = gex::archive_word(entry += 4)) {
        auto *parallax = PAR_ResolveParallax(base, link);
        if (!first)
            first = parallax;
    }
    if (!first) {
        assert_fail("Parallax %d has no layers to draw", parallaxId);
        PAR_FreeParallaxs(base);
        return;
    }
    *result = {base, first, parallaxId};
}
}

// --- par_resolve_parallax ---
extern "C" {

extern "C" unsigned char *PAR_ResolveParallax(unsigned char **sectors, uint32_t offset) {
    auto *parallax = LINK_RESOLVE(sectors, offset);
    for (const auto *slot = parallax + 0x18; gex::archive_word(slot); slot += 4) {
        const auto *layer = LINK_RESOLVE(sectors, gex::archive_word(slot));
        for (const auto *entry = layer + 0x30; gex::archive_word(entry); entry += 4) {
            const auto *tile = LINK_RESOLVE(sectors, gex::archive_word(entry));
            GOB_ResolveLoadObject(sectors, gex::archive_word(tile + 4));
        }
    }
    return parallax;
}
}
