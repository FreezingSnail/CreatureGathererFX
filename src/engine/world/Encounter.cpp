#include "Encounter.hpp"

#include "../../lib/FxRead.hpp"
#include "../../lib/random.hpp"
#include "../../fxdata.h"

namespace Encounter {
namespace {

#ifdef TEST
Rng testRng = nullptr;
#endif

Rng selectedRng(Rng requested) {
#ifdef TEST
    return requested != nullptr ? requested : testRng;
#else
    return requested;
#endif
}

uint8_t rollSlot(Rng rng) {
    return rng == nullptr ? randomRoll(0, SLOT_COUNT - 1)
                           : rng(0, SLOT_COUNT - 1);
}

} // namespace

void invalidate(uint8_t *cache) {
    for (uint8_t i = 0; i < CACHE_BYTES; ++i) cache[i] = 0;
}

bool load(uint8_t *cache, uint16_t chunkId) {
    invalidate(cache);

    // One transition read. The generated row owns the species, inclusive
    // level bounds and level offset, so the retired zone scan, span check and
    // table species check are enforced at generation and by the host/packed
    // validator instead of on the AVR. Widen before the shift: the last
    // authored chunk reaches 32,752 bytes into the row block.
    const uint24_t address = encounter_rows +
        (static_cast<uint24_t>(chunkId) << ROW_SHIFT);
    FxRead::bytes(address, cache, ROW_BYTES);
    FxReadCounter::transitionExact(1);
    if (cache[ROW_PRESENT_OFFSET] != 1) {
        invalidate(cache);
        return false;
    }
    cache[CACHE_VALID_OFFSET] = 1;
    return true;
}

uint8_t partyAverageLevel(const Creature party[PARTY_SIZE]) {
    uint16_t total = 0;
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) {
        // Occupied slots only: a lone level-3 member (species 0 included)
        // averages 3, and vacancies never dilute the divisor. An empty
        // party averages 0, which select() refuses.
        if (!party[slot].occupied()) continue;
        total = static_cast<uint16_t>(total + party[slot].level);
        ++count;
    }
    return count == 0 ? 0 : static_cast<uint8_t>(total / count);
}

bool select(const uint8_t *cache, const Creature party[PARTY_SIZE], Rng rng,
            Decision &out) {
    if (cache[CACHE_VALID_OFFSET] != 1) return false;
    // No occupied member (empty party) cannot enter combat: refuse before
    // any slot roll. Authored and packed validation prove every species ID,
    // level bound and offset, so the cache-valid state, the drawn slot and a
    // nonempty party are the only selection-time concerns left.
    const uint8_t average = partyAverageLevel(party);
    if (average == 0) return false;

    const uint8_t slot = rollSlot(selectedRng(rng));
    int16_t level = static_cast<int16_t>(average) +
        static_cast<int8_t>(cache[ROW_LEVEL_OFFSET]);
    if (level < cache[ROW_MIN_OFFSET]) level = cache[ROW_MIN_OFFSET];
    if (level > cache[ROW_MAX_OFFSET]) level = cache[ROW_MAX_OFFSET];
    if (level <= 0 || level > 255) return false;

    out.creatureId = cache[slot];
    out.level = static_cast<uint8_t>(level);
    out.slot = slot;
    return true;
}

#ifdef TEST
void setRngForTest(Rng rng) {
    testRng = rng;
}
#endif

} // namespace Encounter
