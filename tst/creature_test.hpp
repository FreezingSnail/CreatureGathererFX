#pragma once
#include "test.hpp"
#include "fxdatatest/generated/evolution_data.hpp"
#include "../src/creature/Creature.hpp"
#include "../src/creature/LevelCurve.hpp"
#include "../src/creature/Evolution.hpp"
#include "../src/lib/ReadData.hpp"
#include "fxdatatest/duel_test_pair.hpp"
#include "src/FXDataFake.hpp"
#include <string.h>
static_assert(sizeof(Effect) == sizeof(uint8_t), "Effect must use one byte");

void CreatureLoadTest(TestSuite &t) {
    Test test = Test(__func__);
    Creature creature = Creature();
    creature.load(getCreatureFromStore(0));
    test.assert(creature.id, 0, "Creature ID");
    test.assert(creature.level, LEVEL_MAX, "Creature Level is capped");
    // A06: wind folds to water (primary nibble), the absent secondary is 15.
    test.assert(duelPairPrimary(creature.duelTypes), 1, "Creature folded primary (wind->water)");
    test.assert(duelPairSecondary(creature.duelTypes), 15, "Creature has one folded type");
    test.assert(creature.attackMask, 2, "Creature attack mask (water)");
    test.assert(creature.hp, levelHP(getCreatureFromStore(0).hpSeed, LEVEL_MAX),
                "Creature HP follows capped curve");

    t.addTest(test);
}

void CreatureLoadFromOpponnetSeed(TestSuite &t) {
    Test test = Test(__func__);
    Creature creature = Creature();
    creature.loadFromOpponentSeed({0, 31, 2});
    test.assert(creature.id, 0, "Creature ID");
    test.assert(creature.level, LEVEL_MAX, "opponent level is capped");
    // A06: wind folds to water (primary nibble), the absent secondary is 15.
    test.assert(duelPairPrimary(creature.duelTypes), 1, "Creature folded primary (wind->water)");
    test.assert(duelPairSecondary(creature.duelTypes), 15, "Creature has one folded type");
    test.assert(creature.attackMask, 2, "Opponent seed attack mask");

    creature.loadFromOpponentSeed({0, 17, 4});
    test.assert(creature.level, 17, "Creature uses opponent seed level");
    test.assert(creature.attackMask, 4, "Opponent seed attack mask follows the seed");
    test.assert(creature.hp,
                levelHP(getCreatureFromStore(0).hpSeed, 17),
                "Opponent HP uses the seed level");

    t.addTest(test);
}

void CreatureStoredRecordTest(TestSuite &t) {
    Test test = Test(__func__);
    StoreRecord record = {0, 27, 2, {0, 0, 0}, 0};
    Creature creature;
    creature.load(record);
    test.assert(creature.id, record.id, "Stored creature ID");
    test.assert(creature.level, 3, "Stored experience derives level");
    test.assert(creature.attackMask, record.attackMask, "Stored mask overrides species default");
    test.assert(creature.hp, levelHP(getCreatureFromStore(0).hpSeed, 3),
                "Stored creature HP uses derived level");

    StoreRecord edge = {0, 0, 2, {0, 0, 0}, 0};
    creature.load(edge);
    test.assert(creature.level, 1, "Stored zero experience reloads level 1");
    edge.exp = 1;
    creature.load(edge);
    test.assert(creature.level, 1, "Stored one experience reloads level 1");
    edge.exp = 29790;
    creature.load(edge);
    test.assert(creature.level, LEVEL_MAX, "old high experience reloads at capped level");
    edge.exp = 29791;
    creature.load(edge);
    test.assert(creature.level, LEVEL_MAX, "old final threshold reloads at capped level");
    edge.exp = 65535;
    creature.load(edge);
    test.assert(creature.level, LEVEL_MAX, "stored saturation reloads at capped level");
    t.addTest(test);
}

void CreatureLevelCurveTest(TestSuite &t) {
    Test test = Test(__func__);
    test.assert(Creature::SPECIES_COUNT, static_cast<uint8_t>(128),
                "host supports the full species capacity");
    test.assert(levelFromExp(0), 1, "Zero experience has minimum level");
    test.assert(levelFromExp(1), 1, "One experience stays at minimum level");
    for (uint8_t level = 0; level < LEVEL_COUNT; ++level) {
        const uint16_t threshold = levelExpThreshold(level);
        const uint16_t expectedThreshold = static_cast<uint16_t>(level) * level * level;
        const uint8_t expectedLevel = level == 0 ? 1 : level;
        test.assert(threshold, expectedThreshold,
                    "Cubic threshold " + std::to_string(level));
        test.assert(levelFromExp(threshold), expectedLevel,
                    "At threshold " + std::to_string(level));
        if (threshold > 0) {
            const uint8_t previousLevel = level <= 2 ? 1 : level - 1;
            test.assert(levelFromExp(threshold - 1), previousLevel,
                        "Below threshold " + std::to_string(level));
        }
        if (threshold < 65535) {
            test.assert(levelFromExp(threshold + 1), expectedLevel,
                        "Above threshold " + std::to_string(level));
        }
    }
    test.assert(levelFromExp(65535), LEVEL_MAX,
                "Experience above the final threshold caps at maximum level");
    test.assert(scaledWildXpGain(8, 11, 8), static_cast<uint16_t>(256),
                "gap three earns full base XP");
    test.assert(scaledWildXpGain(8, 12, 8), static_cast<uint16_t>(128),
                "gap four earns half base XP");
    test.assert(scaledWildXpGain(8, 13, 8), static_cast<uint16_t>(64),
                "gap five earns quarter base XP");
    test.assert(scaledWildXpGain(8, 14, 8), static_cast<uint16_t>(0),
                "gap six earns no XP");
    test.assert(scaledWildXpGain(24, 1, 16), static_cast<uint16_t>(7),
                "one win cannot advance more than one cubic level");
    test.assert(scaledWildXpGain(99, 99, 99), static_cast<uint16_t>(1536),
                "XP arithmetic clamps input levels before calculating");
    t.addTest(test);
}

// A04: exhaustive level derivation. The reference is a literal copy of the
// accepted cumulative-XP contract plus a linear scan, so it is independent of
// whichever production representation supplies levelFromExp (the linked
// PROGMEM table or bounded 16-bit cubic arithmetic). Every experience value a
// StoreRecord can carry (uint16_t) must derive the same level as the contract.
constexpr uint16_t kReferenceLevelExp[LEVEL_COUNT] = {
    0, 1, 8, 27, 64, 125, 216, 343,
    512, 729, 1000, 1331, 1728, 2197, 2744, 3375,
    4096, 4913, 5832, 6859, 8000, 9261, 10648, 12167,
    13824,
};
constexpr bool referenceTableIsCubic() {
    for (uint8_t level = 0; level < LEVEL_COUNT; ++level) {
        const uint16_t cube = static_cast<uint16_t>(
            static_cast<uint16_t>(level) * level * level);
        if (kReferenceLevelExp[level] != cube) {
            return false;
        }
    }
    return true;
}
static_assert(referenceTableIsCubic(), "The reference thresholds are level cubed");

// Linear scan over the reference table: the highest level whose threshold is
// satisfied, never below level one.
constexpr uint8_t referenceLevelFromExp(uint16_t exp) {
    if (exp >= kReferenceLevelExp[LEVEL_MAX]) return LEVEL_MAX;
    uint8_t level = 1;
    for (uint8_t candidate = 2; candidate < LEVEL_COUNT; ++candidate) {
        if (exp >= kReferenceLevelExp[candidate]) {
            level = candidate;
        }
    }
    return level;
}

void CreatureCappedHpCurveTest(TestSuite &t) {
    Test test = Test(__func__);
    test.assert(levelHP(7, 8), static_cast<uint8_t>(30 + 16 + 7 * 2),
                "level 8 keeps authored HP exactly");
    test.assert(levelHP(7, 9), static_cast<uint8_t>(65),
                "first post-8 increment rounds up after halving");
    test.assert(levelHP(7, 24), static_cast<uint8_t>(97),
                "level 24 applies half incremental HP growth");
    test.assert(levelHP(16, clampLevel(31)), levelHP(16, 24),
                "old opponent level clamps to level-24 HP");
    t.addTest(test);
}

void CreatureLevelCurveExhaustiveTest(TestSuite &t) {
    Test test = Test(__func__);
    uint32_t mismatches = 0;
    uint16_t firstExp = 0;
    uint8_t firstGot = 0;
    uint8_t firstWant = 0;
    for (uint32_t exp = 0; exp <= 0xFFFFu; ++exp) {
        const uint8_t want = referenceLevelFromExp(static_cast<uint16_t>(exp));
        const uint8_t got = levelFromExp(static_cast<uint16_t>(exp));
        if (got != want) {
            if (mismatches == 0) {
                firstExp = static_cast<uint16_t>(exp);
                firstGot = got;
                firstWant = want;
            }
            ++mismatches;
        }
    }
    test.assert(static_cast<int>(mismatches), 0,
                "every exp 0..65535 derives the reference level");
    test.assert(static_cast<int>(firstExp), 0, "first mismatch experience");
    test.assert(static_cast<int>(firstGot), static_cast<int>(firstWant),
                "first mismatch value");
    t.addTest(test);
}

// jp8.11.12 / rhs7.4: the packed first-beta evolution mapping resolves only the
// authored chain edges at their authored threshold; species id adjacency is never
// inferred and no terminal or unrelated species ever matches. The packed arrays
// are declared contiguously (source, target, level), so the host fixture derives
// each column's offset from the published addresses rather than a literal.
void installEvolutionEdges() {
    const uint32_t targetOffset = static_cast<uint32_t>(
        Evolution::evolutionTarget - Evolution::evolutionSource);
    const uint32_t levelOffset = static_cast<uint32_t>(
        Evolution::evolutionLevel - Evolution::evolutionSource);
    fxDataFake::dataBase = Evolution::evolutionSource;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    static_assert(CreatureEvolution::kEdgeCount == EvolutionFixture::evolutionEdgeCount,
                  "all authored evolution edges must be packed");
    for (uint8_t i = 0; i < CreatureEvolution::kEdgeCount; ++i) {
        fxDataFake::dataBytes[i] = EvolutionFixture::evolutionSource[i];
        fxDataFake::dataBytes[targetOffset + i] = EvolutionFixture::evolutionTarget[i];
        fxDataFake::dataBytes[levelOffset + i] = EvolutionFixture::evolutionLevel[i];
    }
}

void CreatureEvolutionEdgeTest(TestSuite &t) {
    Test test = Test(__func__);
    installEvolutionEdges();
    test.assert(CreatureEvolution::kEdgeCount, static_cast<uint8_t>(49),
                "six starter edges and 43 regional edges");
    test.assert(CreatureEvolution::targetFor(0, 8), static_cast<uint8_t>(1),
                "the first link 0 -> 1 at its threshold");
    test.assert(CreatureEvolution::targetFor(1, 16), static_cast<uint8_t>(2),
                "the chain middle 1 -> 2 at its threshold");
    test.assert(CreatureEvolution::targetFor(3, 8), static_cast<uint8_t>(4),
                "the first link 3 -> 4 at its threshold");
    test.assert(CreatureEvolution::targetFor(4, 16), static_cast<uint8_t>(5),
                "the chain middle 4 -> 5 at its threshold");
    test.assert(CreatureEvolution::targetFor(6, 31), static_cast<uint8_t>(7),
                "the first link 6 -> 7 above its threshold");
    test.assert(CreatureEvolution::targetFor(7, 31), static_cast<uint8_t>(8),
                "the chain middle 7 -> 8 above its threshold");
    test.assert(CreatureEvolution::targetFor(0, 7), static_cast<uint8_t>(0xFF),
                "below the threshold no edge fires");
    test.assert(CreatureEvolution::targetFor(1, 15), static_cast<uint8_t>(0xFF),
                "a chain middle below its own threshold never fires");
    // Terminal and unrelated species never evolve: no inferred id adjacency.
    test.assert(CreatureEvolution::targetFor(2, 31), static_cast<uint8_t>(0xFF),
                "species 2 is terminal");
    test.assert(CreatureEvolution::targetFor(5, 31), static_cast<uint8_t>(0xFF),
                "species 5 is terminal");
    test.assert(CreatureEvolution::targetFor(8, 31), static_cast<uint8_t>(0xFF),
                "species 8 is terminal");
    test.assert(CreatureEvolution::targetFor(63, 31), static_cast<uint8_t>(0xFF),
                "an unrelated species has no authored edge");
    test.assert(CreatureEvolution::targetFor(15, 14), static_cast<uint8_t>(16),
                "later edge 15 -> 16 at its threshold");
    test.assert(CreatureEvolution::targetFor(15, 13), static_cast<uint8_t>(0xFF),
                "later edge below its threshold never fires");
    t.addTest(test);
}

void CreatureSuite(TestRunner &r) {
    TestSuite t = TestSuite("Creature Suite");
    CreatureLoadTest(t);
    CreatureLoadFromOpponnetSeed(t);
    CreatureStoredRecordTest(t);
    CreatureLevelCurveTest(t);
    CreatureCappedHpCurveTest(t);
    CreatureLevelCurveExhaustiveTest(t);
    CreatureEvolutionEdgeTest(t);
    r.addTestSuite(t);
}
