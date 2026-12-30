#pragma once
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/arena/ArenaShipping.hpp"
#include "src/engine/battle/BattleSession.hpp"
#include "src/engine/menu/MenuV2.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/fxdata.h"
#include "src/lib/FxReadCounter.hpp"
#include "src/lib/ReadData.hpp"
#include "src/lib/random.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveController.hpp"

namespace arena_fx_test_detail {
namespace tower = arena::shipping;

bool cleanFrame() {
    return FxReadCounter::markUpdate() && FxReadCounter::renderExact(0);
}

void edge(FxTest &test, uint8_t button) {
    FxReadCounter::resetFrame();
    tower::update(button);
    test.expectEqIdx(cleanFrame(), true, F("tower update reads"), button);
}

void page(FxTest &test) {
    edge(test, 0);
    test.expectEq(FxReadCounter::count(), 0, F("idle reads"));
    memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
    tower::draw();
    bool any = false;
    for (uint16_t i = 0; i < sizeof(Arduboy2Base::sBuffer); ++i)
        if (Arduboy2Base::sBuffer[i]) any = true;
    test.expectEq(any && FxReadCounter::renderExact(0), true, F("raster only"));
}

void enter(FxTest &test) {
    FxReadCounter::resetFrame();
    tower::request(0);
    test.expectEq(cleanFrame() && gameState.state == GameState_t::ARENA &&
                  !tower::battleActive(), true, F("lobby"));
    page(test);
}

bool save() {
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t frame = 0; frame < 4096 && saveInProgress(); ++frame) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    return gameState.state == GameState_t::WORLD;
}

// Both the incoming and outgoing selection are cancellable. Select the
// first new species actually present in the trainer's packed line-up.
void chooseOpponent(FxTest &test, uint8_t index) {
    edge(test, MENU_EDGE_A);
    page(test);
    for (uint8_t i = 0; i < index; ++i) edge(test, DOWN_BUTTON);
    edge(test, MENU_EDGE_A);
    page(test);
}

void test_arena(FxTest &test) {
    for (uint8_t page = 32; page <= 48; page += 16) {
        flash.eraseSector(page);
        while (flash.busy()) {}
    }
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = 147u | (98u << 8);
    memset(saveState.flags, 0, sizeof(saveState.flags));
    SaveController::seedEmptyParty();

    // The next XP point would trigger a level and a learn check. Start
    // with an injured member so restoring full health would also be visible.
    StoreRecord member = {};
    member.id = 31;
    member.exp = levelExpThreshold(10) - 1;
    member.attackMask = 30;
    member.hpEncoded = 8;
    uint8_t slot = 255;
    test.expectEq(storeAdd(member, slot), true, F("store member"));
    player.party[0].load(member);
    player.creatureHPs[0] = 7;
    storeAssign(0, slot, 7);
    player.coins = 250;
    test.expectEq(save(), true, F("baseline"));
    uint8_t original[offsetof(Player, inventory)];
    memcpy(original, &player, sizeof(original));

    enter(test);
    edge(test, MENU_EDGE_B);
    test.expectEq(gameState.state == GameState_t::WORLD &&
                  !memcmp(original, &player, sizeof(original)), true, F("cancel lobby"));
    enter(test);
    edge(test, MENU_EDGE_A);
    page(test);
    edge(test, DOWN_BUTTON);
    test.expectEq(FxReadCounter::count(), 0, F("cycle without reads"));
    edge(test, MENU_EDGE_A);
    edge(test, MENU_EDGE_B);
    test.expectEq(gameState.state == GameState_t::WORLD &&
                  !memcmp(original, &player, sizeof(original)), true, F("cancel draft"));

    enter(test);
    edge(test, RIGHT_BUTTON);
    test.expectEq(tower::battleActive() && battleSession().state().partyCount[0] == 1 &&
                  battleSession().state().active[0].id == 31 &&
                  battleSession().state().active[0].attackMask == 30 &&
                  battleSession().state().active[0].level == 9, true, F("own member"));
    FxReadCounter::resetFrame();
    tower::finishBattle(battle::Outcome::Win);
    test.expectEq(cleanFrame() && gameState.flags[1] == 0x10 && player.coins == 255,
                  true, F("first win clamp"));
    page(test);
    edge(test, MENU_EDGE_B);
    test.expectEq(!memcmp(original, &player, sizeof(original)), true, F("no growth"));

    // Seed 109 selects the first packed six. Picking the first three in
    // sequence exercises the shrinking list and its automatic cursor step.
    uint8_t offers[6];
    FX::readDataBytes(Tower::deck, offers, sizeof(offers));
    rngSeed(109);
    enter(test);
    edge(test, MENU_EDGE_A);
    // Reverse from zero wraps, and the opposite direction undoes it.
    edge(test, LEFT_BUTTON);
    edge(test, RIGHT_BUTTON);
    edge(test, DOWN_BUTTON);
    edge(test, UP_BUTTON);
    for (uint8_t i = 0; i < 3; ++i) {
        page(test);
        // Frequency row 128 shares two species with the first draft.
        if (i == 2) rngSeed(24);
        edge(test, MENU_EDGE_A);
        test.expectEqIdx(player.party[i].id == offers[i] &&
                         player.party[i].level == 24, true, F("rental"), i);
    }
    test.expectEq(tower::battleActive() && battleSession().state().partyCount[0] == 3 &&
                  player.party[0].id != player.party[1].id &&
                  player.party[0].id != player.party[2].id &&
                  player.party[1].id != player.party[2].id, true, F("distinct three"));
    const battle::BattleState &state = battleSession().state();
    test.expectEq(state.trainerId == 128 && state.active[1].id == offers[2] &&
                  state.bench[1][0].id == offers[0], true, F("two duplicates offered"));
    const uint8_t incoming = state.bench[1][1].id;
    const uint8_t moves = state.bench[1][1].attackMask;
    FxReadCounter::resetFrame();
    tower::finishBattle(battle::Outcome::Win);
    test.expectEq(cleanFrame() && gameState.state == GameState_t::ARENA,
                  true, F("trade offer reads"));
    page(test);
    edge(test, MENU_EDGE_A);
    page(test);
    uint8_t footer[5]; // "on" begins in an otherwise blank action gap
    memcpy(footer, Arduboy2Base::sBuffer + 896 + 43, sizeof(footer));
    edge(test, MENU_EDGE_A); // duplicate opponent must not enter Give
    page(test);
    test.expectEq(memcmp(footer, Arduboy2Base::sBuffer + 896 + 43, sizeof(footer)) != 0,
                  true, F("duplicate explained"));
    edge(test, MENU_EDGE_A);
    test.expectEq(gameState.state == GameState_t::ARENA && !tower::battleActive(),
                  true, F("duplicate refused"));
    edge(test, MENU_EDGE_B);
    chooseOpponent(test, 2);
    edge(test, MENU_EDGE_B);
    test.expectEq(gameState.state == GameState_t::ARENA && player.party[1].id == offers[1],
                  true, F("trade cancelled"));
    edge(test, MENU_EDGE_A); // Give backed up to Take, preserving slot 2
    edge(test, UP_BUTTON);   // wrap to the third member
    edge(test, LEFT_BUTTON); // return to the second member
    edge(test, MENU_EDGE_A);
    test.expectEq(tower::battleActive() && player.party[0].id == offers[0] &&
                  player.party[1].id == incoming && player.party[1].level == 24 &&
                  player.party[1].attackMask == moves &&
                  player.party[2].id == offers[2], true, F("trade and restart"));

    FxReadCounter::resetFrame();
    tower::finishBattle(battle::Outcome::Lose);
    test.expectEq(cleanFrame() && !tower::battleActive(), true, F("loss reads"));
    page(test);
    edge(test, MENU_EDGE_B);
    StoreRecord after = {};
    test.expectEq(gameState.state == GameState_t::WORLD &&
                  !memcmp(original, &player, sizeof(original)) &&
                  storeRead(slot, after) && !memcmp(&member, &after, sizeof(member)) &&
                  storeRead(1, after) && after.id == 255, true, F("no rental or XP stored"));
    test.expectEq(SaveController::load() && player.coins == 250 &&
                  gameState.flags[1] == 0 && !memcmp(original, &player, sizeof(original)),
                  true, F("no auto save"));
}

} // namespace arena_fx_test_detail
