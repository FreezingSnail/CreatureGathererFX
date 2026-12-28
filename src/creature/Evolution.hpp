#pragma once

#include <stdint.h>

#include "LevelCurve.hpp"
#include "../lib/FxRead.hpp"
#include "../fxdata.h"

// The original packed columns remain available to the fixture and cart
// parity tests. Growth transitions read one byte per resolved outcome.
namespace CreatureEvolution {

constexpr uint8_t NO_TARGET = 0xFF;

constexpr uint8_t kEdgeCount =
    static_cast<uint8_t>(Evolution::evolutionTarget - Evolution::evolutionSource);

static_assert(kEdgeCount > 0, "first-beta evolution mapping must not be empty");

constexpr uint8_t kLearnRowCount = static_cast<uint8_t>(
    Evolution::learnLevel - Evolution::learnSpecies);
constexpr uint8_t kMoveMaskCap = 4;

// Levels 0..24, species 0..127 and all 32 starting masks. Keep the bank
// displacement in the 24-bit base. ArduboyFX indexes within it by uint8_t.
inline uint8_t learnMaskFor(uint8_t species, uint8_t level, uint8_t mask) {
    if (species >= 128 || mask >= 32) return mask;
    const uint24_t bank = (static_cast<uint24_t>(clampLevel(level)) << 12) +
                          (static_cast<uint24_t>(species) << 5);
    return FxRead::indexed8(growthMasks + bank, mask);
}

inline uint8_t targetFor(uint8_t species, uint8_t level) {
    if (species >= 128) return NO_TARGET;
    return FxRead::indexed8(growthTargets + (static_cast<uint24_t>(clampLevel(level)) << 7), species);
}

} // namespace CreatureEvolution
