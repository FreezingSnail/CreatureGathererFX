#pragma once

#include "../../src/lib/uint24.h"
#include <stddef.h>
#include <cstdio>
#include <stdint.h>

// Let the generated AVR header publish its real symbols in host tests.
using __uint24 = uint32_t;
#include "../../src/fxdata.h"
#include "../../src/creature/LevelCurve.hpp"

namespace fxDataFake {
inline uint32_t readCount = 0;
inline uint24_t dataBase = 0;
inline uint24_t lastDataAddress = 0;
inline size_t lastDataLength = 0;
// Host-only window. The Tower test loads its deck, species cards and
// lobby together. Other suites use the same buffer for their own fixtures.
inline uint8_t dataBytes[music_shellstone_bay - ArenaBouts::rows] = {};
static_assert(sizeof(dataBytes) >= 2048 * 16 + 16, "room for the encounter rows");

// Growth tests edit the original packed columns, including synthetic rows
// with tied levels. Resolve only the requested cell from that live window.
inline uint8_t growthByte(uint24_t address) {
    const bool learn = address >= growthMasks;
    const uint32_t offset = address - (learn ? growthMasks : growthTargets);
    const uint32_t cell = learn ? offset / 32 : offset;
    const uint8_t species = cell % 128;
    const uint8_t level = cell / 128;
    uint8_t result = learn ? offset % 32 : 255;
    if (dataBase != Evolution::evolutionSource) return result;
    const auto column = [](uint24_t base) { return dataBytes + (base - dataBase); };
    if (!learn) {
        for (unsigned i = 0; i < Evolution::evolutionTarget - Evolution::evolutionSource; ++i) {
            if (column(Evolution::evolutionSource)[i] != species) continue;
            const uint8_t threshold = column(Evolution::evolutionLevel)[i];
            return threshold && level >= threshold ? column(Evolution::evolutionTarget)[i] : 255;
        }
        return 255;
    }
    for (unsigned i = 0; i < Evolution::learnLevel - Evolution::learnSpecies; ++i) {
        if (column(Evolution::learnSpecies)[i] != species ||
            column(Evolution::learnLevel)[i] > level) continue;
        const uint8_t added = column(Evolution::learnMask)[i] & ~result;
        if (!added) continue;
        uint8_t bits = result;
        for (unsigned j = 0; j < 3; ++j) bits &= bits - 1;
        if (bits) result &= result - 1;
        result |= added;
    }
    return result;
}
}

namespace FX {
// Decode the selected cart row so the campaign and store tests exercise
// the same addressing as the firmware with the native formula as oracle.
inline uint16_t readIndexedUInt16(uint24_t base, uint8_t index) {
    ++fxDataFake::readCount;
    fxDataFake::lastDataAddress = base + 2u * index;
    fxDataFake::lastDataLength = 2;
    if (base >= worldTreasure && base < worldTreasure + 131072UL) {
        // Use the generated lookup so host interaction tests also exercise
        // the 17-bit byte offset and the big-endian hardware read.
        static auto *file = std::fopen("fxdata/generated/worldTreasure.bin", "rb");
        uint8_t bytes[2];
        if (!file || std::fseek(file, fxDataFake::lastDataAddress - worldTreasure, SEEK_SET) ||
            std::fread(bytes, 1, 2, file) != 2) return 0;
        return static_cast<uint16_t>(bytes[0]) << 8 | bytes[1];
    }
    const uint32_t offset = base - wildXp;
    if (offset >= 51200 || offset % 64 || index > LEVEL_MAX) return UINT16_MAX;
    return scaledWildXpGain((offset / 64) % 32, index, offset / 2048);
}

// Return the requested table byte address so callers' table selection and
// on-cart three-byte stride can be asserted independently of pixel data.
inline uint24_t readIndexedUInt24(uint24_t address, uint8_t index)
{
    ++fxDataFake::readCount;
    return address + static_cast<uint24_t>(index) * 3;
}

inline void readDataBytes(uint24_t address, uint8_t *buffer, size_t length)
{
    ++fxDataFake::readCount;
    fxDataFake::lastDataAddress = address;
    fxDataFake::lastDataLength = length;
    if (length == 1 && address >= growthTargets && address < growthMasks + 102400UL) {
        *buffer = fxDataFake::growthByte(address);
        return;
    }
    const uint32_t offset = address >= fxDataFake::dataBase
        ? address - fxDataFake::dataBase
        : UINT32_MAX;
    // A multi-byte read below the active window must not wrap UINT32_MAX
    // into the first encounter row and interpret its species as evolutions.
    const size_t available = offset < sizeof(fxDataFake::dataBytes)
        ? sizeof(fxDataFake::dataBytes) - offset : 0;
    for (size_t i = 0; i < length; ++i) {
        buffer[i] = i < available
            ? fxDataFake::dataBytes[offset + i]
            : 0;
    }
}
} // namespace FX
