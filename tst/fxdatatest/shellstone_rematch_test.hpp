#pragma once
// biug.9 Shellstone rematch regression (split from test_shellstone_journey
// for sketch headroom). Reuses the journey setup through the Bay save/reload,
// then exercises the rematch stage only.
#include "shellstone_journey_test.hpp"

namespace shellstone_rematch_detail {
using namespace shellstone_journey_detail;

inline void test_shellstone_rematch(FxTest &test) {
    bool ok = true;
    const uint8_t bayHP = setup_through_bay_reboot(test);
    (void)bayHP;
    face(Direction::UP);
    JOURNEY_CHECK(pressA() && gameState.playerLocation == at(36, 10)); // enter from south
    // --- biug.9 Shellstone rematch: precedence, loss/retry, win, reload ---
    // An unrelated trainer win cannot consume or set the rematch: the
    // captain still answers with the cleared reply, never a battle.
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 92, 8});
    worldFrame(0, 0);
    ok = gameState.state == GameState_t::WORLD && dialogMenu.peek() &&
         getFlagById(gameState, flag_shellstone_complete) &&
         !getFlagById(gameState, flag_huskfield_complete) &&
         !getFlagById(gameState, flag_crystal_complete);
    JOURNEY_CHECK(ok); // unrelated win sets no captain flag
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // unrelated win say closed
    face(Direction::UP);
    ok = pressA();
    JOURNEY_CHECK(ok); // cleared reply press stays world
    JOURNEY_CHECK(gameState.state == GameState_t::WORLD); // cleared reply world state
    JOURNEY_CHECK(dialogMenu.dialogCount == 1); // cleared reply queued
    JOURNEY_CHECK(dialogMenu.peek()); // unrelated win leaves cleared reply
    JOURNEY_CHECK(getFlagById(gameState, flag_shellstone_complete)); // cleared reply flag
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // cleared reply closed

    // Postgame: with all seven captain flags set the rematch stage wins
    // precedence over the cleared reply and battles with its own row (102)
    // and harder trio (ShatterCrab 23 first).
    setFlagById(gameState, flag_huskfield_complete);
    setFlagById(gameState, flag_dewcap_complete);
    setFlagById(gameState, flag_market_complete);
    setFlagById(gameState, flag_crystal_complete);
    setFlagById(gameState, flag_fossil_complete);
    // Trail was won on the journey. The Orrery remains uncleared.
    JOURNEY_CHECK(getFlagById(gameState, flag_beta_complete) &&
                  !getFlagById(gameState, flag_reliquary_complete));
    face(Direction::UP);
    ok = greetTrainer<pressA>() &&
         battleSession().isActive() && battleSession().state().trainer &&
         battleSession().state().trainerId == 102 &&
         battleSession().state().active[1].id == 5 &&
         battleSession().state().active[1].level == 23;
    JOURNEY_CHECK(ok); // rematch entry precedence row102
    // Rematch loss is independent of the original battle: recovery home,
    // flags unchanged, and the rematch can be retried.
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_DEFEAT, 102, 23});
    worldFrame(0, 0);
    ok = gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(78, 76) && dialogMenu.peek() &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_huskfield_complete) &&
         getFlagById(gameState, flag_crystal_complete) &&
         getFlagById(gameState, flag_beta_complete) &&
         !getFlagById(gameState, flag_reliquary_complete);
    JOURNEY_CHECK(ok); // rematch loss commits nothing
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // rematch loss say closed
    ok = walk(Direction::UP, 2) && walkTrail() && walk(Direction::LEFT, 3);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(41, 74);
    JOURNEY_CHECK(ok); // rematch loss return board
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(38, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // rematch loss return crossing
    ok = walkToBayClub() && enterClub(36);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(36, 10) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // rematch loss return captain
    face(Direction::UP);
    ok = greetTrainer<pressA>() &&
         battleSession().isActive() && battleSession().state().trainer &&
         battleSession().state().trainerId == 102 &&
         battleSession().state().active[1].id == 5 &&
         battleSession().state().active[1].level == 23;
    JOURNEY_CHECK(ok); // rematch retry entry
    const uint8_t recordsRematch = occupiedRecords();
    const uint8_t coinsRematch = player.coins;
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 102, 23});
    worldFrame(0, 0);
    ok = getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_huskfield_complete) &&
         getFlagById(gameState, flag_dewcap_complete) &&
         getFlagById(gameState, flag_market_complete) &&
         getFlagById(gameState, flag_crystal_complete) &&
         getFlagById(gameState, flag_fossil_complete) &&
         getFlagById(gameState, flag_beta_complete) &&
         !getFlagById(gameState, flag_reliquary_complete) &&
         gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(36, 10) && dialogMenu.peek() &&
         occupiedRecords() == recordsRematch && player.coins == coinsRematch;
    JOURNEY_CHECK(ok); // rematch win no duplicate progression
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // rematch win say closed
    face(Direction::UP);
    ok = pressA();
    JOURNEY_CHECK(ok); // rematch revisit press stays world
    JOURNEY_CHECK(gameState.state == GameState_t::WORLD); // rematch revisit world state
    JOURNEY_CHECK(dialogMenu.dialogCount == 1); // rematch revisit queued
    JOURNEY_CHECK(dialogMenu.peek()); // rematch revisit no battle dialog
    JOURNEY_CHECK(getFlagById(gameState, flag_shellstone_complete)); // rematch revisit flag
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // rematch revisit closed
    // Reload after the rematch win persists its own defeat state.
    ok = menuSave() && rebootLoad() && gameState.playerLocation == at(36, 10) &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) &&
         !getFlagById(gameState, flag_reliquary_complete);
    JOURNEY_CHECK(ok); // rematch win reload restores
    face(Direction::UP);
    ok = pressA();
    JOURNEY_CHECK(ok); // reload revisit press stays world
    JOURNEY_CHECK(gameState.state == GameState_t::WORLD); // reload revisit world state
    JOURNEY_CHECK(dialogMenu.dialogCount == 1); // reload revisit queued
    JOURNEY_CHECK(dialogMenu.peek()); // rematch revisit after reload
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // rematch reload revisit closed

    test.report(F("test_shellstone_rematch"));
}

} // namespace shellstone_rematch_detail
