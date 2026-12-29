#pragma once

#include "../../common.hpp"
#include "../../lib/FxRead.hpp"

// Observe only committed WORLD locations, including VM warps and recovery.
// Page zero is a valid destination. The first sample establishes a baseline
// on new game or save load, without inventing a crossing.
struct RegionCue {
    uint16_t tile;
    uint8_t page;
    uint8_t remaining;

    void observe(uint16_t destination) {
        if (tile == destination) return;
        const uint24_t offset = destination;
        const uint8_t next = FxRead::indexed8(atlasIndex + (offset << 1) + offset, 0);
        FxReadCounter::transitionExact(1);
        if (tile && next != page) remaining = 48;
        tile = destination;
        page = next;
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
