#pragma once

#include <avr/pgmspace.h>
#include <string.h>

#include "fxtest.hpp"
#include "generated/creature_data.hpp"
#include "generated/creature_boundary.hpp"
#include "generated/evolution_data.hpp"
#include "duel_test_pair.hpp"
#include "src/fxdata.h"
#include "src/lib/ReadData.hpp"
#include "src/engine/battle/BattleLayout.hpp"
#include "src/engine/battle/BattleSetup.hpp"

static_assert(sizeof(Effect) == sizeof(uint8_t), "Effect must be one byte on AVR");
static_assert(creatureFixtureCount == 64,
              "model fixture covers 32 original and 32 expansion species");
static_assert(CreatureBoundaryFixture::totalSpecies == creatureFixtureCount,
              "boundary fixture count matches the model fixture");
static_assert(battleSprites48Frames == creatureFixtureCount * 2,
              "packed 48px catalogue holds front/back frames for every species");
static_assert(battle_layout::species48 == creatureFixtureCount,
              "shipping 48px species count matches the generated roster");

namespace creatures_detail {

uint8_t flashStringLength(const char *text) {
    uint8_t length = 0;
    while (pgm_read_byte(text + length) != 0) ++length;
    return length;
}

bool hasNonZeroBytes(uint24_t address, uint8_t count) {
    uint8_t bytes[16];
    if (count > sizeof(bytes)) count = sizeof(bytes);
    FX::readDataBytes(address, bytes, count);
    for (uint8_t index = 0; index < count; ++index)
        if (bytes[index] != 0) return true;
    return false;
}

// Inspect one packed 48x48 masked frame in small chunks so the check never
// needs a full-frame stack buffer. A valid frame has opaque mask bits, white
// (ink) pixels inside the mask, and a content hash distinct from its mate.
void inspectBattleFrame(uint16_t frame, bool &hasMask, bool &hasInk, uint16_t &hash) {
    const uint16_t stride =
        static_cast<uint16_t>(battleSprites48Width) *
        static_cast<uint16_t>((battleSprites48Height + 7) / 8) * 2u;
    uint24_t address = battleSprites48 + 4u +
                       static_cast<uint24_t>(frame) * stride;
    hasMask = false;
    hasInk = false;
    hash = 0;
    uint8_t bytes[16];
    for (uint16_t offset = 0; offset < stride; offset += sizeof(bytes)) {
        const uint8_t count = static_cast<uint8_t>(
            stride - offset < sizeof(bytes) ? stride - offset : sizeof(bytes));
        FX::readDataBytes(address + offset, bytes, count);
        for (uint8_t index = 0; index + 1 < count; index += 2) {
            const uint8_t pixels = bytes[index];
            const uint8_t mask = bytes[index + 1];
            if (mask != 0) hasMask = true;
            if ((pixels & mask) != 0) hasInk = true;
            hash = static_cast<uint16_t>((hash * 33u) ^ pixels ^
                                         (static_cast<uint16_t>(mask) << 8));
        }
    }
}

} // namespace creatures_detail

// A06: record byte 1 packs the authored types (high nibble type1, low nibble
// type2, 15 = none); byte 2 is the Tools-precomputed folded duel pair. The
// reference fold below is the runtime body A06 retired, kept here so the
// shipped roster is still compared against the original fold semantics.
void test_creatureData(FxTest &test, const CreatureData_t &actual,
                       const CreatureData_t &expected, uint8_t index) {
    test.expectEqIdx(actual.id, expected.id, F("creature.id"), index);
    test.expectEqIdx(actual.types, expected.types, F("creature.types"), index);
    test.expectEqIdx(actual.duelTypes, expected.duelTypes, F("creature.duelTypes"), index);
    test.expectEqIdx(actual.evoLevel, expected.evoLevel, F("creature.evoLevel"), index);
    test.expectEqIdx(actual.hpSeed, expected.hpSeed, F("creature.hpSeed"), index);
    test.expectEqIdx(actual.attackMask, expected.attackMask, F("creature.attackMask"), index);

    const Type first = static_cast<Type>(expected.types >> 4);
    const uint8_t secondByte = static_cast<uint8_t>(expected.types & 0x0F);
    const Type second =
        secondByte == 15 ? Type::NONE : static_cast<Type>(secondByte);
    test.expectEqIdx(actual.duelTypes, duelPairFromAuthored(first, second),
                     F("creature.duelPairFold"), index);
}

// First-stage evolution edges (jp8.11.11). The packed Evolution mapping must
// match the model fixture, name distinct endpoints, and carry the same
// threshold as the packed source creature's evoLevel.
void test_evolution_edges(FxTest &test) {
    constexpr uint8_t kEdgeCount = EvolutionFixture::evolutionEdgeCount;
    static_assert(kEdgeCount > 0, "first-beta evolution mapping must not be empty");

    uint8_t source[kEdgeCount];
    uint8_t target[kEdgeCount];
    uint8_t level[kEdgeCount];
    uint8_t expectedSource[kEdgeCount];
    uint8_t expectedTarget[kEdgeCount];
    uint8_t expectedLevel[kEdgeCount];
    FX::readDataBytes(Evolution::evolutionSource, source, sizeof(source));
    FX::readDataBytes(Evolution::evolutionTarget, target, sizeof(target));
    FX::readDataBytes(Evolution::evolutionLevel, level, sizeof(level));
    memcpy_P(expectedSource, EvolutionFixture::evolutionSource, sizeof(expectedSource));
    memcpy_P(expectedTarget, EvolutionFixture::evolutionTarget, sizeof(expectedTarget));
    memcpy_P(expectedLevel, EvolutionFixture::evolutionLevel, sizeof(expectedLevel));

    for (uint8_t index = 0; index < kEdgeCount; ++index) {
        test.expectEqIdx(source[index], expectedSource[index], F("evolution.source"), index);
        test.expectEqIdx(target[index], expectedTarget[index], F("evolution.target"), index);
        test.expectEqIdx(level[index], expectedLevel[index], F("evolution.level"), index);
        test.expectEqIdx(source[index] != target[index], true, F("evolution.distinct"), index);
        test.expectEqIdx(level[index] >= 1, true, F("evolution.threshold"), index);
        const CreatureData_t seed = getCreatureFromStore(source[index]);
        test.expectEqIdx(seed.evoLevel, level[index], F("evolution.evoLevel"), index);
    }
}

// Expansion boundary proof (CreatureGathererFX-ed7.1): ids 31 (last original),
// 32 (first expansion) and 63 (last expansion) carry the authored names, move
// masks and 48px front/back sprites in the packed cart, and all 64 records
// stay indexed by their original ids. Values come from the generated model
// fixture and symbolic FX symbols, never literal packed offsets.
void test_expansion_boundaries(FxTest &test) {
    test.expectEq(CreatureBoundaryFixture::totalSpecies, 64,
                  F("boundary roster count"));
    test.expectEq(CreatureBoundaryFixture::originalSpecies, 32,
                  F("original species count"));
    test.expectEq(CreatureBoundaryFixture::firstExpansionId, 32,
                  F("first expansion id"));
    test.expectEq(battleSprites48Width, 48, F("48px sprite width"));
    test.expectEq(battleSprites48Height, 48, F("48px sprite height"));
    test.expectEq(battleSprites48Frames, creatureFixtureCount * 2u,
                  F("48px frame count matches species count"));

    uint8_t header[4];
    FX::readDataBytes(battleSprites48, header, sizeof(header));
    test.expectEq(header[0], 0, F("48px header width high"));
    test.expectEq(header[1], 48, F("48px header width low"));
    test.expectEq(header[2], 0, F("48px header height high"));
    test.expectEq(header[3], 48, F("48px header height low"));

    const uint8_t ids[] = {31, 32, 63};
    const char *const names[] = {
        CreatureBoundaryFixture::name31,
        CreatureBoundaryFixture::name32,
        CreatureBoundaryFixture::name63,
    };
    for (uint8_t slot = 0; slot < sizeof(ids); ++slot) {
        const uint8_t id = ids[slot];
        CreatureData_t expected;
        memcpy_P(&expected, creatureFixtures + id, sizeof(expected));
        const CreatureData_t actual = getCreatureFromStore(id);

        test.expectEqIdx(expected.id, id, F("boundary.fixtureId"), id);
        test.expectEqIdx(actual.id, id, F("boundary.packedId"), id);
        test.expectEqIdx(actual.types, expected.types, F("boundary.types"), id);
        test.expectEqIdx(actual.duelTypes, expected.duelTypes,
                         F("boundary.duelTypes"), id);
        test.expectEqIdx(actual.evoLevel, expected.evoLevel,
                         F("boundary.evoLevel"), id);
        test.expectEqIdx(actual.hpSeed, expected.hpSeed, F("boundary.hpSeed"), id);
        test.expectEqIdx(actual.attackMask, expected.attackMask,
                         F("boundary.attackMask"), id);
        test.expectEqIdx(readCreatureMask(id), expected.attackMask,
                         F("boundary.packedMoveMask"), id);
        test.expectEqIdx(expected.attackMask != 0, true,
                         F("boundary.movesPresent"), id);

        const uint8_t nameLength = creatures_detail::flashStringLength(names[slot]);
        test.expectEqIdx(nameLength > 0, true, F("boundary.nameAuthored"), id);
#ifdef CGFX_TRAINER_DEMO_EXPANSION
        test.expectEqIdx(readCreatureNameWidth(id),
                         static_cast<uint8_t>(5 * (nameLength + 1)),
                         F("boundary.nameWidth"), id);
#else
        // The shipping name-width table intentionally covers the original 32
        // ids until ed7.2; boundary 31 still proves the symbolic label width.
        if (id < 32) {
            test.expectEqIdx(readCreatureNameWidth(id),
                             static_cast<uint8_t>(5 * (nameLength + 1)),
                             F("boundary.nameWidth"), id);
        }
#endif
        const uint24_t expectedName =
            id == 31 ? creature31 : (id == 32 ? creature32 : creature63);
        test.expectEqIdx(readCreatureNameAddress(id) == expectedName, true,
                         F("boundary.nameSymbol"), id);
        test.expectEqIdx(
            creatures_detail::hasNonZeroBytes(readCreatureNameAddress(id), 16),
            true, F("boundary.nameRaster"), id);

        bool frontMask = false;
        bool frontInk = false;
        uint16_t frontHash = 0;
        creatures_detail::inspectBattleFrame(static_cast<uint16_t>(id) * 2u,
                                             frontMask, frontInk, frontHash);
        bool backMask = false;
        bool backInk = false;
        uint16_t backHash = 0;
        creatures_detail::inspectBattleFrame(static_cast<uint16_t>(id) * 2u + 1u,
                                             backMask, backInk, backHash);
        test.expectEqIdx(frontMask && frontInk, true, F("boundary.front48"), id);
        test.expectEqIdx(backMask && backInk, true, F("boundary.back48"), id);
        test.expectEqIdx(frontHash != backHash, true, F("boundary.frontBackDistinct"), id);
    }
}

void test_creatures(FxTest &test) {
    // Keep one fixture and one FX record on the stack while traversing all records.
    for (uint8_t index = 0; index < creatureFixtureCount; ++index) {
        CreatureData_t expected;
        memcpy_P(&expected, creatureFixtures + index, sizeof(expected));
        const CreatureData_t actual = getCreatureFromStore(index);
        test.expectEqIdx(actual.id, index, F("creature.id.index"), index);
        test_creatureData(test, actual, expected, index);
    }

    test_expansion_boundaries(test);

    constexpr uint8_t encounterLevel = 5;
    // The shipped encounter table remains limited to the original roster;
    // exercise its upper edge while the loop above checks all packed records.
    const uint8_t encounterIds[] = {0, 31};
    for (uint8_t fixtureIndex = 0; fixtureIndex < sizeof(encounterIds); ++fixtureIndex) {
        const uint8_t id = encounterIds[fixtureIndex];
        CreatureData_t expected;
        memcpy_P(&expected, creatureFixtures + id, sizeof(expected));

        // The current wild setup stores one active combatant and empty bench
        // slots. Provide a living player so setup can reach the FX load path.
        player.party[0].load(expected);
        player.creatureHPs[0] = player.party[0].hp;
        for (uint8_t slot = 1; slot < PARTY_SIZE; ++slot)
            player.party[slot].level = 0;
        battle::BattleState encounter;
        battle::beginWild(encounter, id, encounterLevel, true, 1);
        const uint8_t side = static_cast<uint8_t>(battle::Side::Opponent);
        const battle::Combatant &active = encounter.active[side];

        test.expectEqIdx(active.id, expected.id, F("encounter.id"), id);
        test.expectEqIdx(static_cast<uint8_t>(active.duelTypes), expected.duelTypes,
                         F("encounter.duelTypes"), id);
        test.expectEqIdx(active.attackMask, expected.attackMask,
                         F("encounter.attackMask"), id);

        // The requested level initializes both encounter metadata and creature stats.
        test.expectEqIdx(active.level, encounterLevel, F("encounter.level0"), id);
        test.expectEqIdx(encounter.bench[side][0].level, 0, F("encounter.level1"), id);
        test.expectEqIdx(encounter.bench[side][1].level, 0, F("encounter.level2"), id);
        test.expectEqIdx(encounter.partyCount[side], 1, F("encounter.partyCount"), id);
    }

    test_evolution_edges(test);
}
