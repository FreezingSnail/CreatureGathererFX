#pragma once

#include <stddef.h>
#include "../../common.hpp"
#include "../../lib/FxRead.hpp"

// Observe only committed WORLD locations, including VM warps and recovery.
// Page zero is a valid destination. The first sample establishes a baseline
// on new game or save load, without inventing a crossing.
struct RegionCue {
    uint16_t tile;
    // The atlas supplies both the local tile and its position on the coast.
    uint8_t page, x, y, worldX, worldY;
    uint8_t remaining;

    void observe(uint16_t destination) {
        if (tile == destination) return;
        const uint24_t offset = destination;
        const uint8_t previous = page;
        static_assert(offsetof(RegionCue, worldY) == offsetof(RegionCue, page) + 4,
                      "atlas point layout");
        FxRead::bytes(atlasIndex + (offset << 2) + offset,
                      reinterpret_cast<uint8_t *>(this) + offsetof(RegionCue, page), 5);
        FxReadCounter::transitionExact(1);
        if (tile && previous != page) remaining = 48;
        tile = destination;
    }

    // Map frames begin with a full-width name strip. Overlay before dialogs,
    // without acquiring input, pushing a VM page or touching the RNG.
    void draw() {
        if (!remaining) return;
        --remaining;
        FX::readDataBytes(atlasPages + (uint24_t(page) << 10),
                          Arduboy2Base::sBuffer, 128);
    }
};

extern RegionCue regionCue;
