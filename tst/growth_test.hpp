#pragma once
// GS-3 permanent host acceptance for post-beta growth (jp8.12.3.3):
// - packed learn-row resolution: exact/below level, other species, zero mask,
//   already-known, add, cap-4 lowest-bit replacement, row order, empty table;
// - all regional evolution edges at threshold and below;
// - wild-win evolve monitor: source learn rows are not applied, the target kit
//   replaces the stored mask, and the target learn row is applied after the kit
//   in the same write; level-up without evolve learns;
// - refused growth writes leave accepted state unchanged and retry applies;
// - trainer and arena victories award no exp, evolution or learn.
// Uses the published Evolution addresses and a fake cart buffer; fixture rows
// are mock data chosen to make ordering observable (the authored growth rows
// stay consistent with the authored species move lists).

#include <string.h>

#include "test.hpp"
#include "arena_test.hpp"
#include "fxdatatest/generated/evolution_data.hpp"
#include "src/FXDataFake.hpp"
#include "src/fxdata.h"
#include "src/creature/LevelCurve.hpp"
#include "src/creature/Evolution.hpp"
#include "src/lib/ReadData.hpp"
#include "src/globals.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/battle/BattleSession.hpp"
#include "src/engine/arena/ArenaShipping.hpp"
#include "src/engine/world/World.hpp"
#include "src/player/Player.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveFile.hpp"
#include "fxdatatest/duel_test_pair.hpp"
#include "fxdatatest/flag_operand.hpp"

extern uint16_t flag_beta_complete, flag_shellstone_complete, flag_huskfield_complete;
extern uint16_t flag_dewcap_complete, flag_market_complete, flag_crystal_complete;
extern uint16_t flag_fossil_complete, flag_started, flag_gift, flag_lesson;

namespace growth_test_detail {

constexpr uint8_t kSpirit = 1;
constexpr uint8_t kWater = 2;
constexpr uint8_t kEarth = 4;
constexpr uint8_t kFire = 8;
constexpr uint8_t kPlant = 16;

constexpr uint32_t sourceOffset = 0;
const uint32_t targetOffset =
    static_cast<uint32_t>(Evolution::evolutionTarget - Evolution::evolutionSource);
const uint32_t levelOffset =
    static_cast<uint32_t>(Evolution::evolutionLevel - Evolution::evolutionSource);
const uint32_t learnSpeciesOffset =
    static_cast<uint32_t>(Evolution::learnSpecies - Evolution::evolutionSource);
const uint32_t learnLevelOffset =
    static_cast<uint32_t>(Evolution::learnLevel - Evolution::evolutionSource);
const uint32_t learnMaskOffset =
    static_cast<uint32_t>(Evolution::learnMask - Evolution::evolutionSource);

static_assert(Evolution::learnLevel - Evolution::learnSpecies ==
                  Evolution::learnMask - Evolution::learnLevel,
              "learn columns are contiguous equal-length arrays");
static_assert(Evolution::learnLevel - Evolution::learnSpecies == 15,
              "fifteen authored learn rows");

void installGrowthTable() {
    fxDataFake::dataBase = Evolution::evolutionSource;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    static_assert(CreatureEvolution::kEdgeCount == EvolutionFixture::evolutionEdgeCount,
                  "all authored evolution edges must be packed");
    for (uint8_t i = 0; i < CreatureEvolution::kEdgeCount; ++i) {
        fxDataFake::dataBytes[i] = EvolutionFixture::evolutionSource[i];
        fxDataFake::dataBytes[targetOffset + i] = EvolutionFixture::evolutionTarget[i];
        fxDataFake::dataBytes[levelOffset + i] = EvolutionFixture::evolutionLevel[i];
    }
    for (uint8_t i = 0; i < CreatureEvolution::kLearnRowCount; ++i)
        fxDataFake::dataBytes[learnSpeciesOffset + i] = 0xFF;
}

void setLearnRow(uint8_t index, uint8_t species, uint8_t level, uint8_t mask) {
    fxDataFake::dataBytes[learnSpeciesOffset + index] = species;
    fxDataFake::dataBytes[learnLevelOffset + index] = level;
    fxDataFake::dataBytes[learnMaskOffset + index] = mask;
}

uint8_t storedSpecies(uint8_t slot) {
    StoreRecord record = {};
    storeRead(slot, record);
    return record.id;
}

uint16_t storedExp(uint8_t slot) {
    StoreRecord record = {};
    storeRead(slot, record);
    return record.exp;
}

uint8_t storedMask(uint8_t slot) {
    StoreRecord record = {};
    storeRead(slot, record);
    return record.attackMask;
}

bool sameRecord(const StoreRecord &a, const StoreRecord &b) {
    return a.id == b.id && a.exp == b.exp && a.attackMask == b.attackMask &&
           a.hpEncoded == b.hpEncoded && a.reserved[0] == b.reserved[0] &&
           a.reserved[1] == b.reserved[1] && a.reserved[2] == b.reserved[2];
}

StoreRecord readRecord(uint8_t slot) {
    StoreRecord record = {};
    storeRead(slot, record);
    return record;
}

void drainSave() {
    SaveFile state = {};
    memset(state.partySlots, 255, 3);
    saveBegin();
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) saveStepAdvance(state);
}

void resetGame() {
    flashFakeReset();
    storeFresh();
    player = Player();
    for (uint8_t i = 0; i < PARTY_SIZE; ++i) player.clearSlot(i);
    gameState = GameState();
    memset(saveState.flags, 0, sizeof(saveState.flags));
}

// Seed one living occupied party/store instance at the same stable slot.
void seedPartyMember(uint8_t slot, uint8_t species, uint16_t exp, uint8_t mask) {
    StoreRecord record = {};
    record.id = species;
    record.exp = exp;
    record.attackMask = mask;
    record.hpEncoded = 0; // full HP
    storeWrite(slot, record);
    player.party[slot].load(record);
    const uint8_t hp = player.party[slot].hp;
    player.creatureHPs[slot] = hp;
    storeAssign(slot, slot, hp);
}

void fillPendingIndex() {
    StoreRecord filler = {};
    filler.id = 9;
    filler.exp = levelExpThreshold(1);
    filler.attackMask = 1;
    uint8_t slot = 255;
    for (uint8_t i = 0; i < 16; ++i) storeAdd(filler, slot);
}

uint8_t scriptedRng(uint8_t bound) {
    return bound == 0 ? 0 : static_cast<uint8_t>(bound - 1);
}

void configureWin(battle::BattleSession &session) {
    battle::BattleState &state = session.stateForTest();
    state.active[0].duelTypes =
        duelPairFromAuthored(static_cast<Type>(Type::FIRE));
    state.active[0].attackMask = kSpirit;
    state.active[0].hp = state.active[0].maxHp = 100;
    state.active[1].duelTypes =
        duelPairFromAuthored(static_cast<Type>(Type::FIRE));
    state.active[1].attackMask = kFire;
    state.active[1].hp = 1;
    state.active[1].maxHp = 1;
    state.partyCount[1] = 1;
}

// --- pure learn resolution -------------------------------------------------

void GrowthLearnMaskTest(TestSuite &suite) {
    Test test(__func__);
    installGrowthTable();
    test.assert(CreatureEvolution::kLearnRowCount, static_cast<uint8_t>(15),
                "fifteen contiguous learn columns");
    setLearnRow(0, 20, 5, kFire);
    setLearnRow(1, 20, 10, kSpirit);
    setLearnRow(2, 30, 5, 0);
    setLearnRow(3, 13, 5, kPlant);
    setLearnRow(4, 13, 5, kSpirit);

    test.assert(CreatureEvolution::targetFor(128, 23), CreatureEvolution::NO_TARGET,
                "out-of-range species cannot borrow a later level's evolution");
    test.assert(CreatureEvolution::targetFor(255, 24), CreatureEvolution::NO_TARGET,
                "vacancy cannot read past the last target row");
    test.assert(CreatureEvolution::learnMaskFor(128, 24, 5), 5,
                "out-of-range species retains its original kit");
    test.assert(CreatureEvolution::learnMaskFor(127, 24, 32), 32,
                "invalid mask cannot read past the last learn row");
    test.assert(CreatureEvolution::learnMaskFor(20, 4, 0), 0,
                "below the authored level no row applies");
    test.assert(CreatureEvolution::learnMaskFor(20, 5, 0), kFire,
                "exact level row adds its bit");
    test.assert(CreatureEvolution::learnMaskFor(20, 9, 0), kFire,
                "above the first row keeps it");
    test.assert(CreatureEvolution::learnMaskFor(20, 10, 0), kFire | kSpirit,
                "both rows at or below the derived level apply");
    test.assert(CreatureEvolution::learnMaskFor(20, 31, 0), kFire | kSpirit,
                "rows apply once at any higher level");
    test.assert(CreatureEvolution::learnMaskFor(21, 31, 0), 0,
                "other species rows never apply");
    test.assert(CreatureEvolution::learnMaskFor(30, 5, kEarth), kEarth,
                "zero-mask row is a no-op");
    test.assert(CreatureEvolution::learnMaskFor(20, 5, kFire), kFire,
                "already-known bit is a no-op");

    // Generated (species, level) order matters when two same-level rows add
    // bits into a four-bit mask: the cap drops the lowest set bit each time.
    test.assert(CreatureEvolution::learnMaskFor(13, 5, 0x0E), 0x1D,
                "row order: plant then spirit drops the lowest bit");
    setLearnRow(3, 13, 5, kSpirit);
    setLearnRow(4, 13, 5, kPlant);
    test.assert(CreatureEvolution::learnMaskFor(13, 5, 0x0E), 0x1E,
                "row order: spirit then plant drops the lowest bit");

    setLearnRow(3, 31, 10, kPlant);
    test.assert(CreatureEvolution::learnMaskFor(31, 10, 0x0F), 0x1E,
                "cap-4 drops lowest set bit before adding plant");
    setLearnRow(3, 31, 10, kSpirit);
    test.assert(CreatureEvolution::learnMaskFor(31, 10, 0x1E), 0x1D,
                "cap-4 drops bit 1 before adding spirit");
    test.assert(CreatureEvolution::learnMaskFor(31, 10, 0x1E | kSpirit),
                0x1E | kSpirit, "already-known bit never triggers replacement");

    for (uint8_t i = 0; i < CreatureEvolution::kLearnRowCount; ++i)
        fxDataFake::dataBytes[learnSpeciesOffset + i] = 0xFF;
    test.assert(CreatureEvolution::learnMaskFor(20, 31, 0x1D), 0x1D,
                "table with no matching species is a no-op");
    suite.addTest(test);
}

void GrowthLaterEdgeTest(TestSuite &suite) {
    Test test(__func__);
    installGrowthTable();
    test.assert(CreatureEvolution::kEdgeCount, static_cast<uint8_t>(49),
                "six starter edges and 43 regional edges");
    for (uint8_t i = 6; i < CreatureEvolution::kEdgeCount; ++i) {
        const uint8_t id = EvolutionFixture::evolutionSource[i];
        const uint8_t level = EvolutionFixture::evolutionLevel[i];
        test.assert(CreatureEvolution::targetFor(id, level - 1),
                    CreatureEvolution::NO_TARGET, "wait for the authored threshold");
        test.assert(CreatureEvolution::targetFor(id, level),
                    EvolutionFixture::evolutionTarget[i], "fire at the authored threshold");
    }
    suite.addTest(test);
}

// --- wild-win growth terminal ----------------------------------------------

// Exercise the production dispatch with generated flag IDs, including unrelated
// flags in the same save bytes. A level-19 opponent pays 1,026 before scaling.
void GrowthCampaignXpTest(TestSuite &suite) {
    Test test(__func__);
    installGrowthTable();
    const uint16_t clears[] = {flag_beta_complete, flag_shellstone_complete,
        flag_huskfield_complete, flag_dewcap_complete, flag_market_complete,
        flag_crystal_complete, flag_fossil_complete};
    const uint8_t references[] = {5, 6, 8, 10, 12, 14, 16};
    for (uint8_t stage = 0; stage <= 7; ++stage) {
        resetGame();
        setFlagById(gameState, flag_started);
        setFlagById(gameState, flag_gift);
        setFlagById(gameState, flag_lesson);
        for (uint8_t j = 0; j < stage; ++j) setFlagById(gameState, clears[j]);
        const uint8_t level = stage == 7 ? 20 : references[stage] + 5;
        const uint16_t start = levelExpThreshold(level);
        seedPartyMember(0, 13, start, kPlant);
        seedPartyMember(1, 13, levelExpThreshold(3), kPlant);
        seedPartyMember(2, 13, levelExpThreshold(22), kPlant);
        BattleFlow::awardWildXp(19);
        test.assert(storedExp(0), static_cast<uint16_t>(start + (stage == 7 ? 1026 : 256)),
                    "campaign flags select the per-member taper and release it after Fossil");
        test.assert(storedExp(1), levelExpThreshold(4), "recruit advances at most one level");
        test.assert(storedExp(2), static_cast<uint16_t>(levelExpThreshold(22) +
                    (stage == 7 ? 1026 : 0)), "six levels ahead earns zero before Fossil");
    }
    suite.addTest(test);
}

void GrowthGroupedReportTest(TestSuite &suite) {
    Test test(__func__);
    installGrowthTable();
    resetGame();
    dialogMenu.clear();
    for (uint8_t i = 0; i < 3; ++i)
        seedPartyMember(i, 13, levelExpThreshold(5), kPlant);
    BattleFlow::awardWildXp(1);
    test.assert(dialogMenu.visibleCount(), 3, "ordinary XP fits one panel");
    for (uint8_t i = 0; i < 3; ++i) {
        test.assert(dialogMenu.pageIndex[i], uint16_t(0x8000u | (i << 13) | 9),
                    "a progress row identifies its own slot and exact award");
    }
    dialogMenu.popMenu();
    test.assert(dialogMenu.peek(), false, "one A clears all three routine awards");

    resetGame();
    setLearnRow(0, 10, 7, kFire);
    seedPartyMember(0, 13, levelExpThreshold(5), kPlant);
    seedPartyMember(1, 10, levelExpThreshold(7)-1, kPlant);
    seedPartyMember(2, 13, levelExpThreshold(5), kPlant);
    BattleFlow::awardWildXp(1);
    test.assert(dialogMenu.visibleCount(), 2, "routine rows group across a level up");
    test.assert(dialogMenu.pageIndex[1], 0xc009u, "third slot stays identified");
    dialogMenu.popMenu();
    test.assert(dialogMenu.dialogCount, 1, "level up keeps its own celebration");
    test.assert(dialogMenu.pageIndex[0], 0xa804u, "second slot earns its exact four XP");
    test.assert(dialogMenu.newMoves[1], kFire, "the report names only the newly learned move");
    dialogMenu.popMenu();
    test.assert(dialogMenu.peek(), false, "the next edge dismisses the celebration");
    suite.addTest(test);
}

void GrowthAuthoredLevelFourLearnTest(TestSuite &suite) {
    Test test(__func__);
    installGrowthTable();
    // The packed authored table has one level-4 unlock: species 9 learns
    // Spirit. Keep this bound to the generated fixture so a data edit updates
    // the regression alongside the firmware inputs.
    test.assert(EvolutionFixture::learnSpecies[0], static_cast<uint8_t>(9),
                "authored level-four learner is species 9");
    test.assert(EvolutionFixture::learnLevel[0], static_cast<uint8_t>(4),
                "species 9 unlocks at level 4");
    test.assert(EvolutionFixture::learnMask[0], kSpirit,
                "species 9 unlocks Spirit");
    setLearnRow(0, EvolutionFixture::learnSpecies[0], EvolutionFixture::learnLevel[0],
                EvolutionFixture::learnMask[0]);
    test.assert(CreatureEvolution::learnMaskFor(9, 3, 0), static_cast<uint8_t>(0),
                "level 3 does not learn early");
    test.assert(CreatureEvolution::learnMaskFor(9, 4, 0), kSpirit,
                "level 4 applies the authored unlock");
    suite.addTest(test);
}

void GrowthNoProgressTest(TestSuite &suite) {
    Test test(__func__);
    installGrowthTable();
    resetGame();
    dialogMenu.clear();
    seedPartyMember(0, 13, levelExpThreshold(10), kPlant);
    player.creatureHPs[0] = 0;
    BattleFlow::awardWildXp(1);
    test.assert(dialogMenu.peek(), false, "KO and vacant slots queue nothing");

    seedPartyMember(1, 13, LEVEL_EXP_CAP, kPlant);
    seedPartyMember(2, 13, LEVEL_EXP_CAP, kPlant);
    BattleFlow::awardWildXp(1);
    test.assert(dialogMenu.dialogCount, 1, "two capped survivors share a report");
    test.assert(dialogMenu.pageIndex[0], 0x9800u, "a KO cannot hide the maximum-level reason");

    dialogMenu.clear();
    player.creatureHPs[0] = player.party[0].hp;
    BattleFlow::awardWildXp(1);
    test.assert(dialogMenu.dialogCount, 1, "mixed no-gain survivors share a report");
    test.assert(dialogMenu.pageIndex[0], 0xb800u, "later capped survivors preserve tougher-foe advice");

    dialogMenu.clear();
    setFlagById(gameState, flag_fossil_complete);
    BattleFlow::awardWildXp(10);
    test.assert(dialogMenu.dialogCount, 1, "progress replaces the summary");
    test.assert(dialogMenu.pageIndex[0], 0x8000u | 331,
                "level-only gain stays in the grouped progress row");

    dialogMenu.clear();
    drainSave();
    fillPendingIndex();
    BattleFlow::awardWildXp(1);
    test.assert(dialogMenu.peek(), false, "refused writes cannot imply a level gap");

    resetGame();
    dialogMenu.clear();
    seedPartyMember(0, 13, LEVEL_EXP_CAP, kPlant);
    seedPartyMember(1, 13, levelExpThreshold(11), kPlant);
    BattleFlow::awardWildXp(24);
    test.assert(dialogMenu.dialogCount, 1, "even the toughest foe cannot raise the starting limit");
    test.assert(dialogMenu.pageIndex[0], 0xd800u, "send the player to the next captain");
    dialogMenu.clear();
    seedPartyMember(2, 13, levelExpThreshold(10), kPlant);
    BattleFlow::awardWildXp(1);
    test.assert(dialogMenu.pageIndex[0], 0xb800u, "the lowest survivor can still grow against a stronger foe");
    suite.addTest(test);
}

void GrowthWildWinKitThenLearnTest(TestSuite &suite) {
    Test test(__func__);
    installGrowthTable();
    // Source species 15 has its own row at the evolution threshold (plant,
    // not in the target kit); target species 16 has its row (spirit). The
    // stored source mask is fire only, so:
    // - applying the target kit first replaces it with species 16's 14;
    // - then the target row adds spirit -> 15;
    // - the source row is never applied (would otherwise yield 29 after cap).
    setLearnRow(0, 15, 14, kPlant);
    setLearnRow(1, 16, 14, kSpirit);

    resetGame();
    const uint16_t before = static_cast<uint16_t>(levelExpThreshold(14) - 1);
    seedPartyMember(0, 15, before, kFire);
    setFlagById(gameState, flag_dewcap_complete);
    BattleFlow::awardWildXp(10); // +360 crosses level 14 and the 15->16 edge

    test.assert(storedSpecies(0), static_cast<uint8_t>(16),
                "wild win evolves 15 to 16 at threshold 14");
    test.assert(storedExp(0), static_cast<uint16_t>(before + 360),
                "exp preserved exactly across evolution");
    test.assert(storedMask(0), static_cast<uint8_t>(0x0F),
                "target kit replaces stored mask, then target learn row applies");
    test.assert(player.party[0].id, static_cast<uint8_t>(16),
                "live member adopts the evolved target");
    test.assert(player.party[0].attackMask, static_cast<uint8_t>(0x0F),
                "live member mask matches the stored record");
    test.assert(player.party[0].level, static_cast<uint8_t>(14),
                "derived level reaches the later edge threshold");
    test.assert(player.creatureHPs[0], player.party[0].hp,
                "full HP stays full across evolution/learn");
    suite.addTest(test);
}

void GrowthWildWinLevelUpLearnTest(TestSuite &suite) {
    Test test(__func__);
    installGrowthTable();
    setLearnRow(0, 13, 6, kWater);
    setLearnRow(1, 13, 12, kFire);

    resetGame();
    const uint16_t below = static_cast<uint16_t>(levelExpThreshold(12) - 360);
    seedPartyMember(0, 13, below, kPlant);
    setFlagById(gameState, flag_dewcap_complete);
    BattleFlow::awardWildXp(10); // +360 crosses level 12, no evolution edge

    test.assert(storedSpecies(0), static_cast<uint8_t>(13),
                "species without an edge never evolves");
    test.assert(storedExp(0), levelExpThreshold(12),
                "exact exp lands on the level-12 threshold");
    test.assert(storedMask(0), static_cast<uint8_t>(kPlant | kWater | kFire),
                "level rise applies both below-level rows in order");
    test.assert(player.party[0].level, static_cast<uint8_t>(12),
                "derived level rises to 12");
    test.assert(player.party[0].attackMask,
                static_cast<uint8_t>(kPlant | kWater | kFire),
                "live member receives the learned mask");

    // No level rise: an authored row at the current derived level is not
    // applied until a later transition actually changes the level.
    installGrowthTable();
    setLearnRow(0, 10, 7, kFire);
    resetGame();
    seedPartyMember(0, 10, 400, kPlant); // level 7, below level 8 threshold 512
    BattleFlow::awardWildXp(3);           // +33 = 433, still level 7
    test.assert(storedExp(0), static_cast<uint16_t>(433),
                "exp still grows below the next level");
    test.assert(storedMask(0), kPlant,
                "no learn when neither level rose nor evolved");
    test.assert(player.party[0].attackMask, kPlant,
                "live member mask unchanged without a level rise");
    BattleFlow::awardWildXp(31); // capped foe level 24 still crosses level 8
    test.assert(storedMask(0), static_cast<uint8_t>(kPlant | kFire),
                "later level rise applies the level-7 row once");
    test.assert(player.party[0].attackMask,
                static_cast<uint8_t>(kPlant | kFire),
                "live mask updates on the later level rise");
    suite.addTest(test);
}

void GrowthWildWinRefusalRetryTest(TestSuite &suite) {
    Test test(__func__);
    installGrowthTable();
    setLearnRow(0, 15, 14, kPlant);
    setLearnRow(1, 16, 14, kSpirit);

    resetGame();
    const uint16_t before = static_cast<uint16_t>(levelExpThreshold(14) - 1);
    seedPartyMember(0, 15, before, kFire);
    setFlagById(gameState, flag_dewcap_complete);
    drainSave(); // drain the pending index into a checkpoint
    fillPendingIndex();
    const StoreRecord accepted = readRecord(0);
    const uint8_t liveId = player.party[0].id;
    const uint8_t liveMask = player.party[0].attackMask;
    const uint8_t liveLevel = player.party[0].level;
    const uint8_t liveHp = player.creatureHPs[0];

    dialogMenu.clear();
    BattleFlow::awardWildXp(10); // refused: accepted state must stay byte-identical
    test.assert(dialogMenu.peek(), false, "no report on refusal");
    const StoreRecord afterRefusal = readRecord(0);
    test.assert(sameRecord(afterRefusal, accepted), true,
                "refused wild growth leaves stored record unchanged");
    test.assert(player.party[0].id, liveId,
                "refused wild growth keeps live species");
    test.assert(player.party[0].attackMask, liveMask,
                "refused wild growth keeps live mask");
    test.assert(player.party[0].level, liveLevel,
                "refused wild growth keeps live level");
    test.assert(player.creatureHPs[0], liveHp,
                "refused wild growth keeps live HP");

    drainSave(); // persists the accepted pre-growth record and clears pending
    dialogMenu.clear();
    BattleFlow::awardWildXp(10); // retry recomputes and applies evolve+learn
    test.assert(dialogMenu.dialogCount, 1, "retry reports the occupied survivor once");
    test.assert(storedSpecies(0), static_cast<uint8_t>(16),
                "retry applies the pending evolution");
    test.assert(storedMask(0), static_cast<uint8_t>(0x0F),
                "retry applies target kit then target learn row");
    test.assert(player.party[0].attackMask, static_cast<uint8_t>(0x0F),
                "retry updates the live member mask");
    suite.addTest(test);
}

// --- storeEvolve collection transition -------------------------------------

void GrowthStoreEvolveTest(TestSuite &suite) {
    Test test(__func__);
    installGrowthTable();
    setLearnRow(0, 15, 5, kPlant);
    setLearnRow(1, 16, 14, kSpirit);

    resetGame();
    StoreRecord record = {};
    record.id = 15;
    record.exp = levelExpThreshold(14);
    record.attackMask = kFire;
    record.hpEncoded = 0;
    uint8_t slot = 255;
    test.assert(storeAdd(record, slot), true, "seed boxed edge instance");
    test.assert(storeEvolve(slot), true, "storeEvolve accepts the edge");
    StoreRecord evolved = readRecord(slot);
    test.assert(evolved.id, static_cast<uint8_t>(16),
                "storeEvolve rewrites species to the explicit target");
    test.assert(evolved.exp, levelExpThreshold(14),
                "storeEvolve preserves exp");
    test.assert(evolved.attackMask, static_cast<uint8_t>(0x0F),
                "storeEvolve adopts target kit then target learn row");
    test.assert(storeEvolve(slot), false,
                "the evolved target never re-evolves");

    // Below the edge: unchanged and refused.
    resetGame();
    record.exp = static_cast<uint16_t>(levelExpThreshold(14) - 1);
    slot = 255;
    test.assert(storeAdd(record, slot), true, "seed below-edge boxed instance");
    test.assert(storeEvolve(slot), false, "below the edge storeEvolve refuses");
    const StoreRecord unchanged = readRecord(slot);
    test.assert(unchanged.id, static_cast<uint8_t>(15),
                "below-edge species unchanged");
    test.assert(unchanged.attackMask, kFire,
                "below-edge mask unchanged");

    // Refusal/retry: saturated pending index leaves the old record; retry after
    // the journal drain applies kit-then-learn once.
    resetGame();
    record.exp = levelExpThreshold(14);
    slot = 255;
    test.assert(storeAdd(record, slot), true, "seed retry boxed instance");
    drainSave();
    fillPendingIndex();
    const StoreRecord accepted = readRecord(slot);
    test.assert(storeEvolve(slot), false,
                "saturated journal refuses storeEvolve");
    const StoreRecord refused = readRecord(slot);
    test.assert(sameRecord(refused, accepted), true,
                "refused storeEvolve leaves the old record byte-identical");
    test.assert(player.party[0].id, static_cast<uint8_t>(255),
                "live party untouched by boxed evolution");
    drainSave();
    test.assert(storeEvolve(slot), true,
                "retry after drain applies the boxed evolution");
    const StoreRecord retried = readRecord(slot);
    test.assert(retried.id, static_cast<uint8_t>(16),
                "retried boxed evolution changes species");
    test.assert(retried.attackMask, static_cast<uint8_t>(0x0F),
                "retried boxed evolution applies kit then learn");
    suite.addTest(test);
}

// --- trainer and arena victories award no growth ---------------------------

void GrowthNoTrainerArenaLearnTest(TestSuite &suite) {
    Test test(__func__);
    installGrowthTable();
    setLearnRow(0, 15, 14, kPlant);
    setLearnRow(1, 16, 14, kSpirit);

    // Trainer battle Win: drive the real BattleFlow terminal to the world.
    resetGame();
    const uint16_t before = static_cast<uint16_t>(levelExpThreshold(14) - 1);
    seedPartyMember(0, 15, before, kFire);
    const StoreRecord trainerBefore = readRecord(0);
    const uint8_t trainerLiveMask = player.party[0].attackMask;
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().setRng({scriptedRng});
    battleSession().beginTrainer(0);
    configureWin(battleSession());
    BattleFlow::update(0);
    BattleFlow::update(MENU_EDGE_A);
    for (uint16_t f = 0; f < 4096 && gameState.state == GameState_t::BATTLE; ++f)
        BattleFlow::update(0);
    test.assert(gameState.state, GameState_t::WORLD,
                "trainer win exits the battle to the world");
    const BattleResultFacts *trainerPending =
        WorldEngine::pendingBattleResultForTest();
    test.assert(trainerPending != nullptr, true, "trainer win queues a result");
    if (trainerPending != nullptr) {
        test.assert(trainerPending->globalSlot,
                    static_cast<uint8_t>(GLOBAL_TRAINER_WIN),
                    "trainer win queues trainer_win, never wild_win");
    }
    const StoreRecord trainerAfter = readRecord(0);
    test.assert(sameRecord(trainerAfter, trainerBefore), true,
                "trainer victory leaves stored exp/mask/species unchanged");
    test.assert(player.party[0].attackMask, trainerLiveMask,
                "trainer victory awards no learn to the live member");
    test.assert(player.party[0].id, static_cast<uint8_t>(15),
                "trainer victory never evolves the live member");
    // Consume the queued trainer result so it cannot leak into later suites.
    WorldEngine::init(worldState());
    WorldEngine::runMap(worldState());

    // An own-team Tower win must route through the shipping callback while
    // keeping this growth-eligible party member outside world progression.
    resetGame();
    seedPartyMember(0, 15, before, kFire);
    const StoreRecord arenaBefore = readRecord(0);
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = static_cast<uint16_t>((4U << 8) | 12U);
    arena::shipping::reset();
    test.assert(arena_shipping_test_detail::loadTowerCart(), true, "packed Tower prize data");
    player.coins = 250;
    arena::shipping::request(0);
    arena::shipping::update(RIGHT_BUTTON);
    test.assert(gameState.state, GameState_t::BATTLE,
                "arena bout enters the trainer battle");
    configureWin(battleSession());
    BattleFlow::update(0, arena::shipping::finishBattle);
    BattleFlow::update(MENU_EDGE_A, arena::shipping::finishBattle);
    for (uint16_t f = 0;
         f < 4096 && gameState.state == GameState_t::BATTLE; ++f)
        BattleFlow::update(0, arena::shipping::finishBattle);
    test.assert(gameState.state, GameState_t::ARENA,
                "arena win reaches its outcome page");
    test.assert(player.coins, static_cast<uint8_t>(255),
                "Tower first prize respects the wallet cap");
    test.assert(gameState.getFlag(1, 0x10), true,
                "Tower win sets the first prize flag");
    const StoreRecord arenaAfter = readRecord(0);
    test.assert(sameRecord(arenaAfter, arenaBefore), true,
                "arena victory leaves stored exp/mask/species unchanged");
    test.assert(player.party[0].id, static_cast<uint8_t>(15),
                "arena victory never evolves the live member");
    test.assert(player.party[0].attackMask, kFire,
                "arena victory awards no learn to the live member");
    arena::shipping::update(MENU_EDGE_B);
    test.assert(gameState.state, GameState_t::WORLD, "leave the Tower after the win");
    test.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "Tower callback never dispatches a global trainer victory");
    suite.addTest(test);
}

} // namespace growth_test_detail

inline void GrowthSuite(TestRunner &runner) {
    using namespace growth_test_detail;
    TestSuite suite("GS-3 growth permanent acceptance");
    GrowthLearnMaskTest(suite);
    GrowthLaterEdgeTest(suite);
    GrowthCampaignXpTest(suite);
    GrowthNoProgressTest(suite);
    GrowthGroupedReportTest(suite);
    GrowthAuthoredLevelFourLearnTest(suite);
    GrowthWildWinKitThenLearnTest(suite);
    GrowthWildWinLevelUpLearnTest(suite);
    GrowthWildWinRefusalRetryTest(suite);
    GrowthStoreEvolveTest(suite);
    GrowthNoTrainerArenaLearnTest(suite);
    runner.addTestSuite(suite);
}
