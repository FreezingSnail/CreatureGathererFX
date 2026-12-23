#pragma once

#include <stdint.h>

#include "../lib/FxRead.hpp"
#include "../fxdata.h"

// jp8.11.12: resolve the authored first-stage evolution mapping for one stable
// instance. Only the explicitly authored edges are consulted; species id
// adjacency is never inferred. The mapping is three parallel packed arrays
// (source, target, level) emitted contiguously in fxlayout declaration order, so
// the address delta between the first two is the authored edge count. That
// declaration order is a permanent ABI, and the native authoring tool rejects
// duplicate sources, self targets, missing targets and cycles before packing.
namespace CreatureEvolution {

constexpr uint8_t NO_TARGET = 0xFF;

constexpr uint8_t kEdgeCount =
    static_cast<uint8_t>(Evolution::evolutionTarget - Evolution::evolutionSource);

static_assert(kEdgeCount > 0, "first-beta evolution mapping must not be empty");

// GS-2(b): learn rows are three parallel packed columns emitted contiguously
// in fxlayout declaration order after the evolution columns. The address delta
// between the first two columns is the authored row count. Reads happen only on
// growth/evolution transitions, never per frame or per step.
constexpr uint8_t kLearnRowCount = static_cast<uint8_t>(
    Evolution::learnLevel - Evolution::learnSpecies);
constexpr uint8_t kMoveMaskCap = 4;

// Apply every authored learn row for `species` at or below `level` to the
// initial 5-bit `mask`, in generated (species, level) order. The generator
// validates each row's single folded move (exactly one set bit), so a row adds
// its bit or no-ops when already known/zero. Adding a fifth bit
// deterministically drops the lowest-numbered set bit before adding. Each
// needed cell is read in place (no full-table stack copy) via FxRead.
inline uint8_t learnMaskFor(uint8_t species, uint8_t level, uint8_t mask) {
    for (uint8_t i = 0; i < kLearnRowCount; ++i) {
        const uint8_t rowSpecies = FxRead::indexed8(Evolution::learnSpecies, i);
        if (rowSpecies != species) continue;
        const uint8_t rowLevel = FxRead::indexed8(Evolution::learnLevel, i);
        if (rowLevel > level) continue;
        const uint8_t rowMask = FxRead::indexed8(Evolution::learnMask, i);
        const uint8_t added = static_cast<uint8_t>(rowMask & ~mask);
        if (added == 0) continue;
        // Four or more set bits leaves a nonzero value after three clears.
        uint8_t bits = mask;
        bits &= static_cast<uint8_t>(bits - 1);
        bits &= static_cast<uint8_t>(bits - 1);
        bits &= static_cast<uint8_t>(bits - 1);
        if (bits != 0) mask &= static_cast<uint8_t>(mask - 1);
        mask |= added;
    }
    return mask;
}

// Returns the explicit target species for `species` at its already-derived
// `level`, or NO_TARGET when the species has no authored edge or has not reached
// its authored threshold. The whole source column is read once, then the matched
// row's threshold and target; this runs only on a growth/collection transition,
// never per frame or per step.
inline uint8_t targetFor(uint8_t species, uint8_t level) {
    uint8_t sources[kEdgeCount];
    FxRead::bytes(Evolution::evolutionSource, sources, kEdgeCount);
    for (uint8_t i = 0; i < kEdgeCount; ++i) {
        if (sources[i] != species) continue;
        const uint8_t threshold = FxRead::indexed8(Evolution::evolutionLevel, i);
        if (level < threshold) return NO_TARGET;
        const uint8_t target = FxRead::indexed8(Evolution::evolutionTarget, i);
        return target;
    }
    return NO_TARGET;
}

} // namespace CreatureEvolution
