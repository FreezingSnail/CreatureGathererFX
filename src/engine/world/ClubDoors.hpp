#pragma once

#include "TileProps.hpp"

// Each pair of shutter tiles shares one saved switch. Even IDs open
// when set, odd IDs when clear. The two vault shortcuts use only even IDs.
// Bits 145..150 in flags.hpp are garden, market, sun, moon, west and east.
// Resolve before caching so the displayed door and collision always agree.
inline uint16_t clubDoorTile(uint16_t word, uint8_t switches) {
    const uint16_t index = TileProps::tileId(word) - 640u;
    if (index >= 12) return word;
    const bool raised = (switches >> (1 + (index >> 1))) & 1;
    return raised != (index & 1) ? TileProps::packTile(252, TileProps::PROP_WALKABLE)
                                 : TileProps::packTile(363, 0);
}
