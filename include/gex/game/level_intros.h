#pragma once

#include "gex/engine/block_requests.h"
#include "gex/game/level_state.h"

namespace gex {
inline const unsigned char *intro_group_links(const LevelState &level) {
    return LINK_RESOLVE(level.sectors, archive_word(level.map + 0x24));
}

inline unsigned char *resolve_intro_group(const LevelState &level, const unsigned char *slot) {
    return LINK_RESOLVE(level.sectors, archive_word(slot));
}
} // namespace gex
