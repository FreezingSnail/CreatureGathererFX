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
        uint8_t rowSpecies = 0;
        FxRead::bytes(Evolution::learnSpecies + i, &rowSpecies, 1);
        if (rowSpecies != species) continue;
        uint8_t rowLevel = 0;
        FxRead::bytes(Evolution::learnLevel + i, &rowLevel, 1);
        if (rowLevel > level) continue;
        uint8_t rowMask = 0;
        FxRead::bytes(Evolution::learnMask + i, &rowMask, 1);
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
        uint8_t threshold = 0;
        FxRead::bytes(Evolution::evolutionLevel + i, &threshold, 1);
        if (level < threshold) return NO_TARGET;
        uint8_t target = 0;
        FxRead::bytes(Evolution::evolutionTarget + i, &target, 1);
        return target;
    }
    return NO_TARGET;
}

} // namespace CreatureEvolution
