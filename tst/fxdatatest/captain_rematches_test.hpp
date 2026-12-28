#pragma once
// biug.10 captain rematches on the real packed cart: each rematch is
// reachable only with all seven captain flags, battles with its own
// appended row (crystal108 dewcap109 grotto110 huskfield111 market112
// trail114; shellstone113 covered by test_shellstone_rematch), loses
// independently, wins with no duplicate flags/coins/save records, and
// shows its revisit afterwards. Player position is placed directly
// (test-only substitution); scripts, rows and saves are production.
// Grotto's rematch revisit reuses the cleared text via the
// IfAllCaptainsNotDefeated dedupe lowering.
#include "shellstone_journey_test.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/lib/ReadData.hpp"

namespace captain_rematches_detail {
using namespace shellstone_journey_detail;

struct RematchCase {
    uint8_t flag;      // own captain-complete flag id
    uint8_t row;       // appended rematch row
    uint8_t x, y;      // captain tile
    uint8_t firstId;   // first rematch member species id
    uint8_t firstLvl;  // first rematch member level
};

inline void resetWorldForRematch() {
    if (battleSession().isActive()) exitBattle();
    dialogMenu.clear();
    memset(&saveState.progress, 0, sizeof(saveState.progress));
    memset(saveState.flags, 0, sizeof(saveState.flags));
    gameState.state = GameState_t::WORLD;
    player.coins = 7;
}

inline void setAllCaptainFlags() {
    setFlagById(gameState, flag_shellstone_complete);
    setFlagById(gameState, flag_huskfield_complete);
    setFlagById(gameState, flag_dewcap_complete);
    setFlagById(gameState, flag_market_complete);
    setFlagById(gameState, flag_crystal_complete);
    setFlagById(gameState, flag_fossil_complete);
    setFlagById(gameState, flag_beta_complete);
}

inline bool allCaptainFlagsSet() {
    return getFlagById(gameState, flag_shellstone_complete) &&
           getFlagById(gameState, flag_huskfield_complete) &&
           getFlagById(gameState, flag_dewcap_complete) &&
           getFlagById(gameState, flag_market_complete) &&
           getFlagById(gameState, flag_crystal_complete) &&
           getFlagById(gameState, flag_fossil_complete) &&
           getFlagById(gameState, flag_beta_complete);
}

inline void drainDialog() {
    for (uint8_t i = 0; i < 8 && dialogMenu.peek(); ++i) pressA();
}

inline void test_captain_rematches(FxTest &test) {
    bool ok = true;
    // Start from a booted world (party seeded by the harness setup path).
    eraseSaves();
    const bool restored = SaveController::load();
    SaveController::applyWorldStart(restored);
    enterBattle();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    item::setBattleInventory(&player.inventory);
    SaveController::seedEmptyParty();
    // One live species-0 member (arena_test seeding pattern): battle
    // entry refuses an empty party before Train can start.
    {
        StoreRecord record = {};
        record.id = 0;
        record.exp = levelExpThreshold(20);
        record.attackMask = readCreatureMask(0);
        uint8_t recordSlot = 255;
        storeAdd(record, recordSlot);
        player.party[0].load(record);
        player.creatureHPs[0] = player.party[0].hp;
        storeAssign(0, recordSlot, player.creatureHPs[0]);
        player.party[1].load(record);
        player.creatureHPs[1] = player.party[1].hp;
        storeAssign(1, recordSlot, player.creatureHPs[1]);
        player.party[2].load(record);
        player.creatureHPs[2] = player.party[2].hp;
        storeAssign(2, recordSlot, player.creatureHPs[2]);
    }

    static const RematchCase cases[] = {
        {flag_beta_complete, 114, 191, 18, 10, 24},        // trail
        {flag_huskfield_complete, 111, 191, 50, 39, 24},   // huskfield
        {flag_dewcap_complete, 109, 191, 66, 36, 23},       // dewcap
        {flag_market_complete, 112, 219, 18, 67, 24},     // market
        {flag_crystal_complete, 108, 219, 34, 52, 24},     // crystal
        {flag_fossil_complete, 110, 219, 50, 59, 23},      // grotto (dedupe)
    };
    for (const RematchCase &c : cases) {
        resetWorldForRematch();
        gameState.playerLocation = at(c.x, static_cast<uint8_t>(c.y + 1));
        drawMapFast(worldState());
        // Only the own captain flag: cleared reply, never the rematch.
        setFlagById(gameState, c.flag);
        face(Direction::UP);
        ok = pressA();
        JOURNEY_CHECK(ok); // pre-all-clears press stays world
        JOURNEY_CHECK(gameState.state == GameState_t::WORLD);
        JOURNEY_CHECK(dialogMenu.dialogCount == 1); // cleared reply queued
        JOURNEY_CHECK(dialogMenu.peek());
        drainDialog();
        JOURNEY_CHECK(!dialogMenu.peek()); // cleared reply closed
        // All seven flags: rematch battles with its own row/team.
        setAllCaptainFlags();
        face(Direction::UP);
        ok = greetTrainer<pressA>() && battleSession().isActive() &&
             battleSession().state().trainer;
        JOURNEY_CHECK(ok); // rematch entry after all clears: battle active
        JOURNEY_CHECK(battleSession().state().trainerId == c.row); // own rematch row
        JOURNEY_CHECK(battleSession().state().active[1].id == c.firstId); // lead species
        JOURNEY_CHECK(battleSession().state().active[1].level == c.firstLvl); // lead level
        // Loss commits nothing: progress bit clear, flags unchanged, retry.
        exitBattle();
        gameState.state = GameState_t::WORLD;
        WorldEngine::queueBattleResult({GLOBAL_DEFEAT, c.row, c.firstLvl});
        worldFrame(0, 0);
        ok = gameState.state == GameState_t::WORLD && allCaptainFlagsSet() &&
             !progressBit(c.row);
        JOURNEY_CHECK(ok); // rematch loss commits nothing
        drainDialog();
        // Defeat warps the player home; reposition (test-only) and retry.
        gameState.playerLocation = at(c.x, static_cast<uint8_t>(c.y + 1));
        drawMapFast(worldState());
        face(Direction::UP);
        ok = greetTrainer<pressA>() && battleSession().isActive() &&
             battleSession().state().trainerId == c.row;
        JOURNEY_CHECK(ok); // rematch retry after loss
        // Win: own defeat bit only — no duplicate flags, coins or records.
        const uint8_t records = occupiedRecords();
        const uint8_t coins = player.coins;
        exitBattle();
        gameState.state = GameState_t::WORLD;
        WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, c.row, c.firstLvl});
        worldFrame(0, 0);
        ok = gameState.state == GameState_t::WORLD && allCaptainFlagsSet() &&
             progressBit(c.row) && occupiedRecords() == records &&
             player.coins == coins;
        JOURNEY_CHECK(ok); // rematch win: no duplicate progression
        JOURNEY_CHECK(dialogMenu.peek()); // scripted or authored rematch reply
        drainDialog();
        // Revisit: dialog queued, no second battle.
        gameState.playerLocation = at(c.x, static_cast<uint8_t>(c.y + 1));
        drawMapFast(worldState());
        face(Direction::UP);
        ok = pressA();
        JOURNEY_CHECK(ok); // revisit press stays world
        JOURNEY_CHECK(gameState.state == GameState_t::WORLD);
        JOURNEY_CHECK(dialogMenu.dialogCount == 1); // revisit queued
        JOURNEY_CHECK(dialogMenu.peek());
        drainDialog();
        JOURNEY_CHECK(!dialogMenu.peek()); // revisit closed
    }
    // Reload persists the last rematch win (grotto row 110) + flags.
    ok = menuSave() && rebootLoad() && progressBit(110) && allCaptainFlagsSet();
    JOURNEY_CHECK(ok); // rematch win reload restores
    gameState.playerLocation = at(219, 51);
    drawMapFast(worldState());
    face(Direction::UP);
    ok = pressA();
    JOURNEY_CHECK(ok); // post-reload revisit stays world
    JOURNEY_CHECK(dialogMenu.dialogCount == 1);
    JOURNEY_CHECK(dialogMenu.peek());
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // post-reload revisit closed

    test.report(F("test_captain_rematches"));
}

} // namespace captain_rematches_detail
