#pragma once

#include "TileProps.hpp"

// Resolve both the artwork and the cached collision before drawing a row.
inline uint16_t worldDoorTile(uint16_t word, const uint8_t *flags) {
    // The west winch (54) drops the short gangway. Aligning the Orrery
    // (10) lights five more stars on the pond. The battery (103) lights
    // Una's lamp, and the Heartseed (21) makes the grove bloom.
    const uint16_t gid = TileProps::tileId(word);
    if (gid == 625) return flags[6] & 64 ? TileProps::packTile(357, TileProps::PROP_WALKABLE) : 363;
    if (gid == 626) return flags[1] & 4 ? 475 : 13;
    if (gid == 627) return flags[12] & 128 ? 475 : 607;
    if (gid == 628) return flags[2] & 32 ? 427 : 31;
    const uint16_t offset = gid - 640u;
    if (offset >= 19) return word;
    const uint8_t index = offset;
    if (index < 12) {
        // Paired shutters use bits 145..150. Odd IDs invert the switch.
        const bool raised = (flags[18] >> (1 + (index >> 1))) & 1;
        if (raised != (index & 1)) return TileProps::packTile(252, TileProps::PROP_WALKABLE);
    } else {
        // Route thresholds 652..658 use Trail flag 0 and then flags 4..9.
        // Only the two outer crossings are bridges.
        const uint8_t flag = index == 12 ? 0 : index - 9;
        if (flags[flag >> 3] & (1u << (flag & 7)))
            return TileProps::packTile(index == 12 ? 56 : index == 18 ? 476 : 28,
                                       TileProps::PROP_WALKABLE);
    }
    return TileProps::packTile(363, 0);
}
