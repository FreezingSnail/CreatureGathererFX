#pragma once

#include "fxtest.hpp"
#include "src/engine/world/Encounter.hpp"
#include "src/engine/world/Chunk.hpp"
#include "src/fxdata.h"
#include "src/lib/FxReadCounter.hpp"
#include "src/lib/ReadData.hpp"

// Focused packed-device coverage for the validated wild-encounter path. It
// reads the real cart through Encounter::load/select and proves the runtime
// assumptions the authored/packed validator establishes: an authored zone
// caches its base table in one transition, the inert step path stays RAM-only,
// (the lure-biased fetch branch was deleted at P10-repair; selection is RAM-only), and a
// missing zone or a wholly empty party refuses without rolling.
namespace encounterDeviceTest {
uint8_t rngCalls = 0;
uint8_t rngLower = 0;
uint8_t rngUpper = 0;

uint8_t chooseFirstSlot(uint8_t lower, uint8_t upper) {
    ++rngCalls;
    rngLower = lower;
    rngUpper = upper;
    return 0;
}
} // namespace encounterDeviceTest

inline void test_encounter(FxTest &test) {
    using namespace encounterDeviceTest;
    uint8_t cache[Encounter::CACHE_BYTES];
    Creature party[PARTY_SIZE] = {};
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) party[slot].level = 0;
    party[0].level = 9;
    Encounter::Decision decision = {};

    // Read expectations independently through the generated row addresses,
    // before starting the production metadata-read counter assertions.
    uint8_t zone[Encounter::ZONE_BYTES];
    FX::readDataBytes(EncounterFXData::zoneDefs, zone, sizeof(zone));
    const uint16_t chunk = static_cast<uint16_t>(zone[0]) |
        (static_cast<uint16_t>(zone[1]) << 8);
    uint8_t expected[Encounter::ROW_BYTES];
    FX::readDataBytes(encounter_rows +
        (static_cast<uint24_t>(chunk) << Encounter::ROW_SHIFT),
        expected, sizeof(expected));
    test.expectEq(expected[Encounter::ROW_PRESENT_OFFSET], 1,
                  F("authored row carries presence"));
    // Lone occupied member: the occupied-only average is its own level.
    int16_t expectedLevel = party[0].level +
        static_cast<int8_t>(expected[Encounter::ROW_LEVEL_OFFSET]);
    if (expectedLevel < expected[Encounter::ROW_MIN_OFFSET])
        expectedLevel = expected[Encounter::ROW_MIN_OFFSET];
    if (expectedLevel > expected[Encounter::ROW_MAX_OFFSET])
        expectedLevel = expected[Encounter::ROW_MAX_OFFSET];

    // The authored chunk caches its derived row with one transition read.
    FxReadCounter::resetFrame();
    const bool loaded = Encounter::load(cache, chunk);
    test.expectEq(loaded, true, F("published encounter chunk loads"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("one derived row read on load"));
    test.expectEq(FxReadCounter::transitionExact(0), true,
                  F("load owns the transition reads"));

    // Inert lure: the cached base table answers with no further FX read.
    rngCalls = 0;
    const bool selected = Encounter::select(cache, party, chooseFirstSlot,
                                            decision);
    test.expectEq(selected, true, F("cached base table selects an encounter"));
    test.expectEq(decision.slot, static_cast<uint8_t>(0),
                  F("injected roll selects slot zero"));
    test.expectEq(decision.creatureId, expected[0],
                  F("base selection matches the published table"));
    test.expectEq(decision.creatureId, expected[0],
                  F("base first slot follows the published table"));
    test.expectEq(decision.level, static_cast<uint8_t>(expectedLevel),
                  F("party average uses occupied slots only"));
    test.expectEq(rngCalls, static_cast<uint8_t>(1), F("selection rolls once"));
    test.expectEq(rngLower, static_cast<uint8_t>(0), F("slot roll lower bound"));
    test.expectEq(rngUpper, static_cast<uint8_t>(Encounter::SLOT_COUNT - 1),
                  F("slot roll upper bound"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("inert selection reads only the RAM cache"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("inert step stays within the transition budget"));

    // Town chunk 617 keeps species zero selectable from its packed base row.
    test.expectEq(Encounter::load(cache, 617), true,
                  F("town chunk loads"));
    rngCalls = 0;
    test.expectEq(Encounter::select(cache, party, chooseFirstSlot, decision),
                  true, F("town base table selects"));
    test.expectEq(decision.creatureId, static_cast<uint8_t>(0),
                  F("species zero remains selectable"));
    test.expectEq(decision.level, static_cast<uint8_t>(5),
                  F("town base row clamps party level to authored ceiling"));

    // Find a valid map chunk with no authored zone through the published table.
    uint16_t missingChunk = 0;
    bool found;
    do {
        found = false;
        for (uint16_t index = 0; index < Chunk::CHUNK_COUNT; ++index) {
            uint8_t id[2];
            FX::readDataBytes(EncounterFXData::zoneDefs +
                static_cast<uint24_t>(index) * Encounter::ZONE_BYTES, id, sizeof(id));
            const uint16_t authored = static_cast<uint16_t>(id[0]) |
                (static_cast<uint16_t>(id[1]) << 8);
            if (authored == 0xFFFF) break;
            if (authored == missingChunk) found = true;
        }
        if (found) ++missingChunk;
    } while (found);
    test.expectEq(Chunk::validChunkId(missingChunk), true,
                  F("missing zone is still a valid map chunk"));

    // A chunk with no authored zone reads one absence row and invalidates
    // the cache, so selection refuses without rolling.
    FxReadCounter::resetFrame();
    const bool missing = Encounter::load(cache, missingChunk);
    test.expectEq(missing, false, F("missing authored chunk has no encounter"));
    test.expectEq(cache[Encounter::CACHE_VALID_OFFSET], static_cast<uint8_t>(0),
                  F("missing chunk invalidates the previous cache"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("missing chunk reads one absence row"));
    test.expectEq(FxReadCounter::transitionExact(0), true,
                  F("absence row fits the transition contract"));
    rngCalls = 0;
    test.expectEq(Encounter::select(cache, party, chooseFirstSlot,
                                    decision),
                  false, F("invalidated cache skips selection"));
    test.expectEq(rngCalls, static_cast<uint8_t>(0),
                  F("invalid cache does not roll"));

    // A wholly empty party refuses a valid cached zone without rolling.
    test.expectEq(Encounter::load(cache, chunk), true,
                  F("published zone reloads for the empty party"));
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) party[slot].level = 0;
    rngCalls = 0;
    test.expectEq(Encounter::select(cache, party, chooseFirstSlot,
                                    decision),
                  false, F("empty party has no encounter"));
    test.expectEq(rngCalls, static_cast<uint8_t>(0), F("empty party has no roll"));

    // Crystal chunk 259: shipping base table row 25 (species [32,3,39,...]),
    // party level 12 clamps to the authored 6..8 band and selects species 32.
    party[0].level = 12;
    test.expectEq(Encounter::load(cache, 259), true,
                  F("Crystal chunk loads"));
    test.expectEq(Encounter::select(cache, party, chooseFirstSlot,
                                    decision),
                  true, F("Crystal chunk selects"));
    test.expectEq(decision.creatureId, static_cast<uint8_t>(32),
                  F("Crystal base row species 32"));
    test.expectEq(decision.level, static_cast<uint8_t>(8),
                  F("Crystal level band 8"));
    // Shipping Crystal draw pairs: species 9/10 draw material 2 at 75/50%;
    // species 14/15 draw material 11 at 50/50%.
    uint8_t draws[14] = {};
    FX::readDataBytes(Rewards::drawPair + 18, draws, sizeof(draws));
    test.expectEq(draws[0] == 2 && draws[1] == 75 && draws[2] == 2 &&
                  draws[3] == 50 && draws[10] == 11 && draws[11] == 50 &&
                  draws[12] == 11 && draws[13] == 50,
                  true, F("Crystal draw pairs"));
    const OpponentSeed row29 = readOpponentSeed(10); // crystal dense row
    test.expectEq(row29.firstCreature.id == 49 &&
                  row29.firstCreature.lvl == 18 &&
                  row29.secondCreature.id == 52 &&
                  row29.secondCreature.lvl == 19 &&
                  row29.thirdCreature.id == 50 &&
                  row29.thirdCreature.lvl == 21, true,
                  F("Crystal boss row10"));

    // Fossil chunk 262: shipping base table row 30 (levels 6..8,
    // species [32,3,39,...]); party level 14 clamps to 8 and selects 32.
    party[0].level = 14;
    test.expectEq(Encounter::load(cache, 262), true,
                  F("Fossil chunk loads"));
    test.expectEq(Encounter::select(cache, party, chooseFirstSlot,
                                    decision),
                  true, F("Fossil chunk selects"));
    test.expectEq(decision.creatureId, static_cast<uint8_t>(32),
                  F("Fossil base row species 32"));
    test.expectEq(decision.level, static_cast<uint8_t>(8),
                  F("Fossil level band 8"));
    uint8_t draw3[2] = {};
    FX::readDataBytes(Rewards::drawPair + 6, draw3, sizeof(draw3));
    test.expectEq(draw3[0] == 11 && draw3[1] == 75, true,
                  F("Fossil shared draw pair species 3"));
    const OpponentSeed row30 = readOpponentSeed(31); // grotto dense row
    test.expectEq(row30.firstCreature.id == 58 &&
                  row30.firstCreature.lvl == 21 &&
                  row30.secondCreature.id == 62 &&
                  row30.secondCreature.lvl == 22 &&
                  row30.thirdCreature.id == 47 &&
                  row30.thirdCreature.lvl == 23, true,
                  F("Fossil boss row31"));
}
