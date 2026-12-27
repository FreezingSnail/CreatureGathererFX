#pragma once
#include <iostream>
#include "test.hpp"

#include "../src/lib/ReadData.hpp"
#include "../src/engine/battle/BattlePresets.hpp"
#include "../src/creature/Creature.hpp"
#include "../src/creature/LevelCurve.hpp"

void OpponentTest(TestSuite &t) {
    Test test = Test(__func__);
    const auto opening = BattlePresets::copyPreset(BattlePresets::opening);
    OpponentSeed seed = readOpponentSeed(opening.trainerId);
    test.addToLog("creature 1 id: " + std::to_string(seed.firstCreature.id) + " lvl " + std::to_string(seed.firstCreature.lvl) + " mask " +
                  std::to_string(seed.firstCreature.attackMask));
    test.addToLog("creature 2 id: " + std::to_string(seed.secondCreature.id) + " lvl " + std::to_string(seed.secondCreature.lvl) +
                  " mask " + std::to_string(seed.secondCreature.attackMask));
    Creature first;
    Creature second;
    Creature third;
    first.loadFromOpponentSeed(seed.firstCreature);
    second.loadFromOpponentSeed(seed.secondCreature);
    third.loadFromOpponentSeed(seed.thirdCreature);
    test.assert(first.id, 0, "Opponent Creature 1 ID");
    test.assert(second.id, 3, "Opponent Creature 2 ID");
    test.assert(third.id, 6, "Opponent Creature 3 ID");
    test.assert(first.level, LEVEL_MAX, "Opponent Creature 1 Level is capped");
    test.assert(second.level, LEVEL_MAX, "Opponent Creature 2 Level is capped");
    test.assert(third.level, LEVEL_MAX, "Opponent Creature 3 Level is capped");

    for (uint8_t id = 32; id < Creature::SPECIES_COUNT; ++id) {
        const CreatureData_t data = getCreatureFromStore(id);
        Creature member;
        member.loadFromOpponentSeed({id, 18, 5});
        test.assert(member.id, id, "Expansion trainer species");
        test.assert(member.hp, levelHP(data.hpSeed, 18), "Expansion trainer HP");
        test.assert(member.attackMask, 5, "Trainer keeps authored attacks");
    }

    constexpr uint8_t encounterCreature = 4;
    constexpr uint8_t encounterLevel = 17;
    Creature encounter;
    CreatureData_t encounterSeed = getCreatureFromStore(encounterCreature);
    encounter.id = encounterSeed.id;
    encounter.level = encounterLevel;
    encounter.loadDuelTypes(encounterSeed);
    encounter.setStats(encounterSeed);
    encounter.attackMask = encounterSeed.attackMask;
    test.assert(encounter.id, encounterCreature, "Encounter Creature ID");
    test.assert(encounter.level, encounterLevel, "Encounter Creature Level");
    test.assert(encounter.hp,
                levelHP(encounterSeed.hpSeed, encounterLevel),
                "Encounter Creature HP");

    t.addTest(test);
}

void OpponentSuite(TestRunner &r) {
    TestSuite t = TestSuite("Opponent Suite");
    OpponentTest(t);
    r.addTestSuite(t);
}
