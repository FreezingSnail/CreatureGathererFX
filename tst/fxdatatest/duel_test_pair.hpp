#pragma once
// Test-only reference for the authored-to-duel type fold that Tools now
// precomputes into each creature record (A06, CreatureGathererFX-n2rv.6).
//
// The firmware no longer folds anything: it unpacks the record's packed pair.
// Host and device suites therefore build the pair here, from the retired
// runtime fold kept verbatim, so fixtures exercise the same authored types the
// old code consumed. Never include this from src/.
#include "src/lib/Type.hpp"
#include "src/engine/battle/DuelKernel.hpp"

// Packed folded duel pair: low nibble primary, high nibble secondary; 15 marks
// an absent secondary (NONE or a duplicate after folding).
inline uint8_t duelPairFromAuthored(Type first, Type second = Type::NONE)
{
    const uint8_t noType = 15;
    const uint8_t foldedFirst = duel::foldType(static_cast<uint8_t>(first));
    const uint8_t foldedSecond =
        second == Type::NONE ? noType : duel::foldType(static_cast<uint8_t>(second));
    const uint8_t secondary =
        (foldedSecond != noType && foldedSecond != foldedFirst) ? foldedSecond : noType;
    return static_cast<uint8_t>(foldedFirst | (secondary << 4));
}

// Unpack helpers mirroring the firmware read sites.
inline uint8_t duelPairPrimary(uint8_t pair) { return static_cast<uint8_t>(pair & 0x0F); }
inline uint8_t duelPairSecondary(uint8_t pair) { return static_cast<uint8_t>(pair >> 4); }
