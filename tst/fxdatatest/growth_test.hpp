#pragma once
// GS-3 permanent device acceptance for post-beta growth (jp8.12.3.3).
// Exercises the real packed cart learn columns and authored growth rows
// through the real VM/World/store wild-win transition, storeEvolve, trainer
// and arena battle terminals, plus transition-only FX read counts. Host
// suite tst/growth_test.hpp owns arbitrary mock-row ordering/cap-4 oracles;
// here the authored rows are consistent with species kits, so the packed
// checks confirm generation and the real transitions, while target learn rows
// on evolution are already-known no-ops after kit adoption (disclosed).

#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "flag_operand.hpp"
extern uint16_t flag_dewcap_complete, flag_fossil_complete;
#include "duel_session_fixture.hpp"
#include "generated/evolution_data.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/creature/Evolution.hpp"
#include "src/lib/ReadData.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/world/World.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/SaveFile.hpp"

namespace growth_fx_test_detail {
using namespace duel_session_fixture;

static_assert(CreatureEvolution::kLearnRowCount == EvolutionFixture::learnRowCount,
              "packed learn columns match the generated model fixture count");

void checkLearnTable(FxTest &test) {
    const uint8_t rows = EvolutionFixture::learnRowCount;
    test.expectEq(CreatureEvolution::kLearnRowCount, rows, F("rows n"));
    uint8_t species[rows];
    uint8_t levels[rows];
    uint8_t masks[rows];
    FX::readDataBytes(Evolution::learnSpecies, species, rows);
    FX::readDataBytes(Evolution::learnLevel, levels, rows);
    FX::readDataBytes(Evolution::learnMask, masks, rows);
    bool rowsMatch = true;
    bool sorted = true;
    bool consistent = true;
    uint16_t previous = 0;
    for (uint8_t i = 0; i < rows; ++i) {
        const uint8_t wantSpecies = pgm_read_byte(EvolutionFixture::learnSpecies + i);
        const uint8_t wantLevel = pgm_read_byte(EvolutionFixture::learnLevel + i);
        const uint8_t wantMask = pgm_read_byte(EvolutionFixture::learnMask + i);
        if (species[i] != wantSpecies || levels[i] != wantLevel || masks[i] != wantMask)
            rowsMatch = false;
        const uint16_t key = static_cast<uint16_t>(species[i] * 32u + levels[i]);
        if (i > 0 && key < previous) sorted = false;
        previous = key;
        if (levels[i] < 2 || species[i] < 9 || species[i] > 31 ||
            species[i] == 21 || species[i] == 22)
            consistent = false;
        if ((readCreatureMask(species[i]) & masks[i]) == 0) consistent = false;
    }
    test.expectEq(rowsMatch, true, F("rows match"));
    test.expectEq(sorted, true, F("rows sort"));
    test.expectEq(consistent, true, F("rows valid"));
}

__attribute__((noinline)) void seedParty(const uint8_t *species,
                                         const uint8_t *masks,
                                         const uint16_t *exps, uint8_t count) {
    storeFresh();
    player = Player();
    for (uint8_t i = 0; i < PARTY_SIZE; ++i) player.clearSlot(i);
    for (uint8_t i = 0; i < count; ++i) {
        StoreRecord record = {};
        record.id = species[i];
        record.exp = exps[i];
        record.attackMask = masks[i];
        record.hpEncoded = 0;
        storeWrite(i, record);
        player.party[i].load(record);
        const uint8_t hp = player.party[i].hp;
        player.creatureHPs[i] = hp;
        storeAssign(i, i, hp);
    }
}

__attribute__((noinline)) void beginWin(uint8_t foeLevel) {
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(0, foeLevel, false, 0);
    BattleFlow::update(0);
    while (dialogMenu.peek()) BattleFlow::update(MENU_EDGE_A);
    configureMatchup(FireAuthored, SpiritAuthored, FireAuthored, FireAuthored,
                     player.party[0].hp, 1);
}

__attribute__((noinline)) void winToWorld() {
    BattleFlow::update(0);
    BattleFlow::update(MENU_EDGE_A);
    for (uint16_t f = 0; f < 4096 && gameState.state != GameState_t::WORLD; ++f)
        BattleFlow::update(0);
}

__attribute__((noinline)) SaveStep drainSave() {
    SaveFile state = {};
    memset(state.partySlots, 255, 3);
    saveBegin();
    SaveStep step = SaveStep::Idle;
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
        step = saveStepAdvance(state);
        FX::waitWhileBusy();
    }
    return step;
}

StoreRecord readRecord(uint8_t slot) {
    StoreRecord record = {};
    storeRead(slot, record);
    return record;
}

bool sameRecord(const StoreRecord &a, const StoreRecord &b) {
    return a.id == b.id && a.exp == b.exp && a.attackMask == b.attackMask &&
           a.hpEncoded == b.hpEncoded && a.reserved[0] == b.reserved[0] &&
           a.reserved[1] == b.reserved[1] && a.reserved[2] == b.reserved[2];
}

void test_growth(FxTest &test) {
    checkLearnTable(test);

    // A level-24 bank lies 98,304 bytes into the mask table. Exercise the
    // AVR address calculation above 64 KiB with both changed and unchanged kits.
    FxReadCounter::resetFrame();
    const uint32_t started = micros();
    const uint8_t late = CreatureEvolution::learnMaskFor(31, 24, 30);
    const uint8_t finalMask = CreatureEvolution::learnMaskFor(127, 24, 31);
    const uint8_t below = CreatureEvolution::targetFor(15, 13);
    const uint8_t at = CreatureEvolution::targetFor(15, 14);
    const uint32_t elapsed = micros() - started;
    test.expectEq(late, 29, F("high bank cap"));
    test.expectEq(finalMask, 31, F("last mask"));
    test.expectEq(below, 255, F("below threshold"));
    test.expectEq(at, 16, F("at threshold"));
    test.expectEq(FxReadCounter::count(), 4, F("one read per outcome"));
    Serial.print(F("growth four reads us="));
    Serial.println(elapsed);
    FxReadCounter::resetFrame();

    // --- real wild-win transition: evolve kit + cap-4 + multi-row learn -----
    // slot0: 15 level 13 -> 14 evolves to 16, source mask 8 -> target kit 15;
    // slot1: 31 level 9 -> 10 cap-4 learns spirit (mask 30 -> 29);
    // slot2: 13 level 11 -> 12 learns water@6 and fire@12 (mask 16 -> 26).
    const uint8_t species[3] = {15, 31, 13};
    const uint8_t masks[3] = {8, 30, 16};
    const uint16_t exps[3] = {
        static_cast<uint16_t>(levelExpThreshold(14) - 1), 999,
        static_cast<uint16_t>(levelExpThreshold(12) - 360)};
    seedParty(species, masks, exps, 3);
    setFlagById(gameState, flag_dewcap_complete);
    beginWin(10); // +360 for levels 11 and 13
    winToWorld();
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::WORLD), F("wild w"));
    // The transition frame executes the authored wild_win body: its reads must
    // all be declared as transitions (no per-frame metadata leak).
    FxReadCounter::resetFrame();
    const uint32_t transitionStart = micros();
    WorldEngine::runMap(worldState());
    const uint32_t transitionTime = micros() - transitionStart;
    Serial.print(F("wild win three survivors us="));
    Serial.print(transitionTime);
    Serial.print(F(" reads="));
    Serial.println(FxReadCounter::count());
    test.expectEq(FxReadCounter::markUpdate(), true, F("trans decl"));
    test.expectEq(FxReadCounter::count() > 0, true, F("trans reads"));
    test.expectEq(dialogMenu.dialogCount, 3, F("XP summaries"));
    while (dialogMenu.peek()) {
        dialogMenu.drawPopMenu();
        dialogMenu.popMenu();
    }
    test.expectEq(FxReadCounter::renderExact(0), true, F("trans rnd"));

    StoreRecord r0 = readRecord(0);
    StoreRecord r1 = readRecord(1);
    StoreRecord r2 = readRecord(2);
    test.expectEq(r0.id, static_cast<uint8_t>(16), F("15->16"));
    test.expectEq(r0.exp, static_cast<uint16_t>(exps[0] + 360), F("exp kept"));
    test.expectEq(r0.attackMask, static_cast<uint8_t>(15), F("kit mask"));
    test.expectEq(r1.exp, 999 + 271, F("level step capped"));
    test.expectEq(r1.id, static_cast<uint8_t>(31), F("31 id"));
    test.expectEq(r1.attackMask, static_cast<uint8_t>(29), F("cap4 29"));
    test.expectEq(r2.attackMask, static_cast<uint8_t>(26), F("multi mask"));
    test.expectEq(player.party[0].id, static_cast<uint8_t>(16), F("live id"));
    test.expectEq(player.party[0].attackMask, static_cast<uint8_t>(15),
                  F("live kit"));
    test.expectEq(player.party[1].attackMask, static_cast<uint8_t>(29),
                  F("live cap4"));
    test.expectEq(player.party[2].attackMask, static_cast<uint8_t>(26),
                  F("live mul"));
    test.expectEq(r2.exp, static_cast<uint16_t>(levelExpThreshold(12)),
                  F("multi exp"));

    // Steady world frame after the transition performs no metadata reads.
    WorldEngine::init(worldState());
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    test.expectEq(FxReadCounter::markUpdate(), true, F("steady upd"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("steady 0"));

    // A foe six levels behind pays zero. A KO member stays untouched and
    // a level-24 member cannot exceed the cumulative experience ceiling.
    const uint16_t limits[] = {levelExpThreshold(10), 400, LEVEL_EXP_CAP};
    seedParty(species, masks, limits, 3);
    player.creatureHPs[1] = 0;
    const StoreRecord knockedOut = readRecord(1);
    BattleFlow::awardWildXp(4);
    test.expectEq(readRecord(0).exp, limits[0], F("zero gain"));
    setFlagById(gameState, flag_fossil_complete);
    BattleFlow::awardWildXp(255);
    clearFlagById(gameState, flag_fossil_complete);
    test.expectEq(sameRecord(readRecord(1), knockedOut), true, F("KO unchanged"));
    test.expectEq(readRecord(2).exp, LEVEL_EXP_CAP, F("ceiling"));
    test.expectEq(readRecord(0).exp, 1331, F("foe clamped"));

    // --- level-up learn without evolve; none without a level rise -----------
    const uint8_t s10[1] = {10};
    const uint8_t m16[1] = {16};
    const uint16_t e400[1] = {400};
    seedParty(s10, m16, e400, 1);
    beginWin(3); // 400 + 33 = 433, still level 7: no learn
    winToWorld();
    WorldEngine::runMap(worldState());
    StoreRecord r10 = readRecord(0);
    test.expectEq(r10.exp, static_cast<uint16_t>(433), F("flat exp"));
    test.expectEq(r10.attackMask, static_cast<uint8_t>(16), F("flat mask"));
    test.expectEq(player.party[0].attackMask, static_cast<uint8_t>(16),
                  F("flat live"));
    beginWin(31); // +169 = 602 crosses level 8: applies row 10@7 fire
    winToWorld();
    WorldEngine::runMap(worldState());
    r10 = readRecord(0);
    test.expectEq(r10.attackMask, static_cast<uint8_t>(24), F("rise mask"));
    test.expectEq(player.party[0].attackMask, static_cast<uint8_t>(24),
                  F("rise live"));

    // --- storeEvolve path and refusal/retry ---------------------------------
    storeFresh();
    StoreRecord edge = {};
    edge.id = 15;
    edge.exp = levelExpThreshold(14);
    edge.attackMask = 8;
    edge.hpEncoded = 0;
    storeWrite(0, edge);
    test.expectEq(storeEvolve(0), true, F("se ok"));
    StoreRecord evolved = readRecord(0);
    test.expectEq(evolved.id, static_cast<uint8_t>(16), F("se id"));
    test.expectEq(evolved.attackMask, static_cast<uint8_t>(15),
                  F("se kit"));
    test.expectEq(evolved.exp, levelExpThreshold(14), F("se exp"));
    test.expectEq(storeEvolve(0), false, F("se term"));

    storeFresh();
    storeWrite(0, edge);
    test.expectEq(static_cast<uint8_t>(drainSave()),
                  static_cast<uint8_t>(SaveStep::Done), F("base save"));
    StoreRecord filler = {};
    filler.id = 9;
    filler.exp = levelExpThreshold(1);
    filler.attackMask = 1;
    for (uint8_t i = 1; i <= 16; ++i) storeWrite(i, filler);
    const StoreRecord accepted = readRecord(0);
    player = Player();
    player.party[0].load(accepted);
    player.creatureHPs[0] = player.party[0].hp;
    storeAssign(0, 0, player.creatureHPs[0]);
    dialogMenu.clear();
    BattleFlow::awardWildXp(24);
    test.expectEq(dialogMenu.peek(), false, F("no refused XP report"));
    test.expectEq(sameRecord(readRecord(0), accepted), true, F("XP refused"));
    test.expectEq(player.party[0].id, accepted.id, F("live refused"));
    test.expectEq(storeEvolve(0), false, F("se refuse"));
    const StoreRecord refused = readRecord(0);
    test.expectEq(sameRecord(refused, accepted), true, F("se same"));
    test.expectEq(static_cast<uint8_t>(drainSave()),
                  static_cast<uint8_t>(SaveStep::Done), F("drain"));
    test.expectEq(storeEvolve(0), true, F("se retry"));
    evolved = readRecord(0);
    test.expectEq(evolved.id, static_cast<uint8_t>(16), F("retry id"));
    test.expectEq(evolved.attackMask, static_cast<uint8_t>(15), F("retry kit"));

    // --- trainer victory awards no growth -----------------------------------
    // (The matching arena no-growth device proof lives in test_arena, which
    // already links ArenaShipping; growth_test keeps the VM/World/store/
    // trainer paths inside the duel sketch budget.)
    const uint8_t s15[1] = {15};
    const uint8_t m8[1] = {8};
    const uint16_t eEdge[1] = {
        static_cast<uint16_t>(levelExpThreshold(14) - 1)};
    seedParty(s15, m8, eEdge, 1);
    const StoreRecord trainerBefore = readRecord(0);
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginTrainer(0);
    configureMatchup(FireAuthored, SpiritAuthored, FireAuthored, FireAuthored,
                     player.party[0].hp, 1);
    const_cast<battle::BattleState &>(battleSession().state()).partyCount[1] = 1;
    BattleFlow::update(0);
    BattleFlow::update(MENU_EDGE_A);
    for (uint16_t f = 0; f < 4096 && gameState.state == GameState_t::BATTLE; ++f)
        BattleFlow::update(0);
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::WORLD), F("trainer w"));
    const StoreRecord trainerAfter = readRecord(0);
    test.expectEq(sameRecord(trainerAfter, trainerBefore), true,
                  F("trainer no"));
    test.expectEq(player.party[0].attackMask, static_cast<uint8_t>(8),
                  F("tr mask"));
    test.expectEq(player.party[0].id, static_cast<uint8_t>(15),
                  F("tr id"));
    WorldEngine::runMap(worldState());
}

} // namespace growth_fx_test_detail
