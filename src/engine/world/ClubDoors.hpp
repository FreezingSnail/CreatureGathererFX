#pragma once

#include "TileProps.hpp"

// Resolve both the artwork and the cached collision before drawing a row.
inline uint16_t worldDoorTile(uint16_t word, const uint8_t *flags) {
    const uint16_t offset = TileProps::tileId(word) - 640u;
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
