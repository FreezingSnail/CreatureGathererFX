#pragma once
// A09 device proof for the single production battle draw formula.
//
// Shipping Rng::roll compiles `productionRoll` directly; instrumented builds
// route the same formula through an injected callback. This suite pins the
// arithmetic (including the no-draw zero bound), the seeded sequence against a
// direct randomRoll call, and the test callback seam. Gameplay call counts and
// order stay covered by the duel session suites.

#include <stdint.h>

#include "fxtest.hpp"
#include "src/lib/random.hpp"
#include "src/engine/battle/BattleRng.hpp"

namespace rng_order_detail {

constexpr uint16_t kSeed = 0x5A17;

uint8_t recordedBound[8];
uint8_t recordedCount;
uint8_t recordedValue;

uint8_t recordingRng(uint8_t bound)
{
    if (recordedCount < sizeof(recordedBound))
        recordedBound[recordedCount] = bound;
    ++recordedCount;
    return recordedValue;
}

} // namespace rng_order_detail

inline void test_rng_order(FxTest &test)
{
    using namespace rng_order_detail;

    // The production formula matches a direct bounded draw for every nonzero
    // bound after the same seed.
    const uint8_t bounds[] = {1, 2, 3, 5, 7, 100, 127, 255};
    for (uint8_t i = 0; i < sizeof(bounds); ++i) {
        const uint8_t bound = bounds[i];
        rngSeed(kSeed);
        const uint8_t production = battle::productionRoll(bound);
        rngSeed(kSeed);
        const uint8_t direct =
            randomRoll(0, static_cast<uint8_t>(bound - 1));
        test.expectEq(production, direct, F("production draw matches direct"));
    }

    // A zero bound returns zero without consuming a draw.
    rngSeed(kSeed);
    const uint8_t zero = battle::productionRoll(0);
    const uint8_t afterProduction = rngNext8();
    rngSeed(kSeed);
    const uint8_t afterDirect = rngNext8();
    test.expectEq(zero, 0, F("zero bound returns zero"));
    test.expectEq(afterProduction, afterDirect,
                  F("zero bound consumes no draw"));

    // A mixed sequence keeps the same order and values as the direct path.
    const uint8_t sequence[] = {100, 0, 3, 0, 1, 5, 0, 255};
    uint8_t productionSequence[sizeof(sequence)];
    uint8_t directSequence[sizeof(sequence)];
    rngSeed(kSeed);
    for (uint8_t i = 0; i < sizeof(sequence); ++i)
        productionSequence[i] = battle::productionRoll(sequence[i]);
    rngSeed(kSeed);
    for (uint8_t i = 0; i < sizeof(sequence); ++i)
        directSequence[i] = sequence[i] == 0
            ? 0
            : randomRoll(0, static_cast<uint8_t>(sequence[i] - 1));
    for (uint8_t i = 0; i < sizeof(sequence); ++i)
        test.expectEq(productionSequence[i], directSequence[i],
                      F("mixed sequence keeps draw order"));

    // The injected seam forwards the exact bound once and leaves a zero bound
    // entirely to the caller-side guard.
    battle::Rng rng;
    rng.next = recordingRng;
    recordedCount = 0;
    recordedValue = 42;
    test.expectEq(rng.roll(0), 0, F("seam zero bound returns zero"));
    test.expectEq(recordedCount, 0, F("seam zero bound calls no callback"));
    test.expectEq(rng.roll(7), 42, F("seam returns callback value"));
    test.expectEq(recordedCount, 1, F("seam draws exactly once"));
    test.expectEq(recordedBound[0], 7, F("seam forwards the bound"));
    test.expectEq(rng.roll(100), 42, F("seam forwards the next bound"));
    test.expectEq(recordedCount, 2, F("seam counts each draw"));
    test.expectEq(recordedBound[1], 100, F("seam preserves draw order"));
}
