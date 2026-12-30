#pragma once

// Enter from the real Market counter and use the packed opponents and prizes.
// test_arena covers frame reads and trades. test_stack_arena drives the
// terminal callback through BattleFlow.
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "src/GameState.hpp"
#include "src/common.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/arena/ArenaShipping.hpp"
#include "src/engine/battle/BattleSession.hpp"
#include "src/engine/menu/MenuV2.hpp"
#include "src/engine/world/World.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/fxdata.h"
#include "src/item/Inventory.hpp"
#include "src/player/Player.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveController.hpp"

namespace market_arena_detail {
namespace tower = arena::shipping;

constexpr uint16_t COUNTER = 147u | (98u << 8);
constexpr uint8_t PARTY_BYTES = offsetof(Player, inventory);

void worldFrame(uint8_t edge) {
    arduboy.currentButtonState = edge;
    arduboy.previousButtonState = 0;
    WorldEngine::runMap(worldState());
    arduboy.currentButtonState = 0;
}

bool enterCounter() {
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = COUNTER;
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    worldState().motion.directionAndFlags = static_cast<uint8_t>(Direction::UP);
    worldFrame(A_BUTTON);
    return gameState.state == GameState_t::ARENA &&
           !tower::battleActive() && gameState.playerLocation == COUNTER;
}

void freshBoot() {
    for (uint8_t page = 32; page <= 48; page += 16) {
        flash.eraseSector(page);
        while (flash.busy()) {}
    }
    player = Player();
    memset(saveState.flags, 0, sizeof(saveState.flags));
    dialogMenu.clear();
    item::setBattleInventory(&player.inventory);
    SaveController::seedEmptyParty();
}

bool runSave() {
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t frame = 0; frame < 4096 && gameState.state == GameState_t::SAVING;
         ++frame) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    return gameState.state == GameState_t::WORLD;
}

bool atCounter() {
    return gameState.state == GameState_t::WORLD && !tower::battleActive() &&
           gameState.playerLocation == COUNTER && !dialogMenu.peek();
}

bool fullParty() {
    for (uint8_t i = 0; i < 3; ++i)
        if (player.creatureHPs[i] != player.party[i].hp) return false;
    return true;
}

bool fighting(bool champion) {
    if (gameState.state != GameState_t::BATTLE || !tower::battleActive())
        return false;
    const battle::BattleState &state = battleSession().state();
    return state.trainer && !state.over && state.partyCount[1] == 3 &&
           (champion ? state.trainerId >= 134 && state.trainerId < 138
                     : state.trainerId >= 122 && state.trainerId < 134) &&
           state.active[1].level == 24 && state.bench[1][0].level == 24 &&
           state.bench[1][1].level == 24 &&
           battleSession().duelPersona() == duel::Persona::Frequency &&
           battleSession().duelReadRate() == 74 &&
           state.gather.drawItem == 255 && fullParty();
}

void test_market_arena(FxTest &test) {
    freshBoot();
    uint8_t original[PARTY_BYTES];
    memcpy(original, &player, PARTY_BYTES);

    // Renting is available even without a usable party. The same visitor
    // cannot choose the own-party challenge or leave with a rental.
    test.expectEq(enterCounter(), true, F("empty lobby"));
    tower::update(RIGHT_BUTTON);
    test.expectEq(gameState.state == GameState_t::ARENA && !tower::battleActive(),
                  true, F("empty own refused"));
    tower::update(MENU_EDGE_A);
    for (uint8_t i = 0; i < 3; ++i) tower::update(MENU_EDGE_A);
    test.expectEq(fighting(false) && battleSession().state().partyCount[0] == 3,
                  true, F("empty can rent"));
    tower::finishBattle(battle::Outcome::Lose);
    test.expectEq(gameState.state == GameState_t::ARENA && !tower::battleActive(),
                  true, F("loss result"));
    tower::update(MENU_EDGE_B);
    worldFrame(0);
    test.expectEq(atCounter() && memcmp(original, &player, PARTY_BYTES) == 0 &&
                  !player.coins && !gameState.flags[1], true, F("no loss warp or rentals"));

    player.basic();
    memset(player.creatureHPs, 0, sizeof(player.creatureHPs));
    test.expectEq(enterCounter(), true, F("KO lobby"));
    tower::update(RIGHT_BUTTON);
    test.expectEq(gameState.state == GameState_t::ARENA && !player.canFight(),
                  true, F("KO own refused"));
    tower::update(MENU_EDGE_B);
    test.expectEq(atCounter() && !player.canFight(), true, F("KO stays KO"));

    // One injured, one KO, one healthy. The chosen party keeps its levels
    // and move masks. Trial healing must not leak into a world save.
    player.party[0].loadSpecies(0, 13);
    player.party[0].attackMask = 6;
    player.creatureHPs[0] = 7;
    player.creatureHPs[2] = player.party[2].hp;
    SaveController::seedParty();
    memcpy(original, &player, PARTY_BYTES);
    test.expectEq(enterCounter(), true, F("own lobby"));
    tower::update(RIGHT_BUTTON);
    test.expectEq(fighting(false) && battleSession().state().partyCount[0] == 3 &&
                  battleSession().state().active[0].id == 0 &&
                  battleSession().state().active[0].level == 13 &&
                  battleSession().state().active[0].attackMask == 6,
                  true, F("own party level and moves"));
    player.creatureHPs[0] = 1;
    tower::finishBattle(battle::Outcome::Win);
    test.expectEq(gameState.state == GameState_t::ARENA &&
                  player.coins == 20 && gameState.flags[1] == 0x10,
                  true, F("own floor 1 pays 20"));
    // A cannot start a trade with a permanent team. Right must still start
    // the next fight with the same healed roster.
    tower::update(MENU_EDGE_A);
    tower::update(RIGHT_BUTTON);
    test.expectEq(fighting(false) &&
                  memcmp(original, player.party, sizeof(player.party)) == 0,
                  true, F("own no trade"));
    tower::finishBattle(battle::Outcome::Lose);
    tower::update(MENU_EDGE_B);
    test.expectEq(atCounter() && memcmp(original, &player, PARTY_BYTES) == 0 &&
                  player.coins == 20, true, F("own loss restores party"));

    test.expectEq(enterCounter(), true, F("rental lobby"));
    tower::update(MENU_EDGE_A);
    for (uint8_t i = 0; i < 3; ++i) tower::update(MENU_EDGE_A);
    // Both challenges share the same first-clear prizes. The fifth floor
    // draws from the four champions and the sixth returns to regular teams.
    for (uint8_t floor = 1; floor <= 6; ++floor) {
        test.expectEqIdx(fighting(floor == 5), true, F("tower opponent"), floor);
        player.creatureHPs[0] = 1;
        tower::finishBattle(battle::Outcome::Win);
        const uint8_t coins = floor == 1 ? 20 : floor == 2 ? 50 : 110;
        const uint8_t flags = floor == 1 ? 0x10 : floor == 2 ? 0x30 : 0x70;
        test.expectEqIdx(gameState.state == GameState_t::ARENA &&
                         !tower::battleActive() && player.coins == coins &&
                         gameState.flags[1] == flags && !gameState.flags[0] &&
                         gameState.flags[2] == (floor >= 5 ? 8 : 0),
                         true, F("first clears only"), floor);
        tower::update(floor == 6 ? MENU_EDGE_B : RIGHT_BUTTON);
    }
    test.expectEq(atCounter() && memcmp(original, &player, PARTY_BYTES) == 0,
                  true, F("rental restores party"));

    test.expectEq(runSave(), true, F("save after exit"));
    player = Player();
    memset(saveState.flags, 0, sizeof(saveState.flags));
    gameState.playerLocation = 0;
    test.expectEq(SaveController::load() && atCounter() &&
                  player.coins == 110 && gameState.flags[1] == 0x70 && gameState.flags[2] == 8 &&
                  memcmp(original, &player, PARTY_BYTES) == 0,
                  true, F("reload own party and prizes"));
    test.expectEq(enterCounter(), true, F("repeat lobby"));
    tower::update(RIGHT_BUTTON);
    test.expectEq(fighting(false), true, F("repeat starts on floor 1"));
    tower::finishBattle(battle::Outcome::Win);
    tower::update(MENU_EDGE_B);
    test.expectEq(atCounter() && player.coins == 110 &&
                  gameState.flags[1] == 0x70, true, F("repeat prize suppressed"));
}

} // namespace market_arena_detail
