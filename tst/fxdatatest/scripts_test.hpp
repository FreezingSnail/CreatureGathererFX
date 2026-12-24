#pragma once
// Open Bay packed-script device proof: real authored face/stand records
// dispatched through WorldEngine::interact on the shipping cart. Covers the
// guide gift/repeat, starter box and clue signs, rest heal, boss entry and
// reminder, the four flag_beta_complete doors/ferry gates and their return
// mats, plus the fixed ferry gates after each regional captain flag.
#include <string.h>
#include "flag_operand.hpp"

#include "fxtest.hpp"
#include "src/fxdata.h"
#include "src/engine/world/Chunk.hpp"
#include "src/engine/world/FieldSource.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/TilePropertyWindow.hpp"
#include "src/engine/world/TileProps.hpp"
#include "src/engine/world/World.hpp"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/save/Compaction.hpp"
#include "src/engine/menu/DialogMenu.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/vm/ScriptVM.hpp"

extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_started;
extern uint16_t flag_huskfield_complete;
extern uint16_t flag_dewcap_complete;
extern uint16_t flag_market_complete;
extern uint16_t flag_crystal_complete;
extern uint16_t flag_fossil_complete;

namespace scripts_test_detail {

inline void clearFlags() {
    for (uint8_t flag = 0; flag <= 10; ++flag) clearFlagById(gameState, flag);
    dialogMenu.clear();
}

inline void facePlayer(uint8_t x, uint8_t y, Direction facing) {
    gameState.playerLocation = static_cast<uint16_t>(x) |
                               (static_cast<uint16_t>(y) << 8);
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags = static_cast<uint8_t>(facing);
}

inline void pressInteract() {
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = 0;
    FxReadCounter::resetFrame();
    WorldEngine::interact();
}

inline void releaseButtons() {
    arduboy.currentButtonState = arduboy.previousButtonState = 0;
}

inline void expectGate(FxTest &test, uint8_t x, uint8_t y, Direction dir,
                       uint8_t wx, uint8_t wy, uint16_t flag,
                       const __FlashStringHelper *label) {
    clearFlags();
    facePlayer(x, y, dir);
    pressInteract();
    const bool locked = gameState.playerLocation ==
                            (static_cast<uint16_t>(x) |
                             (static_cast<uint16_t>(y) << 8)) &&
                        dialogMenu.peek();
    releaseButtons();
    dialogMenu.clear();
    setFlagById(gameState, flag);
    facePlayer(x, y, dir);
    pressInteract();
    const bool opened = gameState.playerLocation ==
                            (static_cast<uint16_t>(wx) |
                             (static_cast<uint16_t>(wy) << 8)) &&
                        !dialogMenu.peek();
    releaseButtons();
    test.expectEq(locked, true, label);
    test.expectEq(opened, true, label);
}

inline void expectReturn(FxTest &test, uint8_t x, uint8_t y,
                         uint8_t wx, uint8_t wy,
                         const __FlashStringHelper *label) {
    clearFlags();
    facePlayer(x, y, Direction::DOWN);
    pressInteract();
    const bool ok = gameState.playerLocation ==
                        (static_cast<uint16_t>(wx) |
                         (static_cast<uint16_t>(wy) << 8)) &&
                    !dialogMenu.peek();
    releaseButtons();
    test.expectEq(ok, true, label);
}

} // namespace scripts_test_detail

inline void test_scripts(FxTest &test) {
    using namespace scripts_test_detail;

    // --- guide gift, repeat talk and paged dismissal -----------------------
    clearFlags();
    item::inventoryClear(player.inventory);
    facePlayer(81, 76, Direction::DOWN);
    pressInteract();
    bool ok = dialogMenu.dialogCount == 4 &&
              item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1 &&
              getFlagById(gameState, flag_gift);
    releaseButtons();
    dialogMenu.clear();
    pressInteract();
    ok &= dialogMenu.dialogCount == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1;
    releaseButtons();
    dialogMenu.clear();
    pressInteract();
    ok &= dialogMenu.dialogCount == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1;
    releaseButtons();
    dialogMenu.clear();
    test.expectEq(ok, true, F("guide gift and repeat"));

    // --- starter box, clue sign and rest landmarks on the packed map -------
    clearFlags();
    LureZone::closePicker();
    setFlagById(gameState, flag_gift);
    facePlayer(78, 74, Direction::UP);
    pressInteract();
    ok = LureZone::pickerOpen() && !dialogMenu.peek();
    releaseButtons();
    LureZone::closePicker();
    test.expectEq(ok, true, F("box opens starter picker"));

    clearFlags();
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    facePlayer(81, 74, Direction::UP);
    pressInteract();
    ok = dialogMenu.peek();
    releaseButtons();
    dialogMenu.clear();
    test.expectEq(ok, true, F("clue sign opens dialog"));

    clearFlags();
    player.basic();
    player.creatureHPs[0] = 0;
    facePlayer(75, 75, Direction::DOWN);
    pressInteract();
    ok = player.creatureHPs[0] == player.party[0].hp && dialogMenu.peek();
    releaseButtons();
    dialogMenu.clear();
    test.expectEq(ok, true, F("rest heals and says"));

    // --- boss face: entry when unmet, reminder when complete ---------------
    clearFlags();
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    facePlayer(44, 74, Direction::UP);
    pressInteract();
    ok = gameState.state == GameState_t::WORLD && dialogMenu.dialogCount == 1;
    releaseButtons();
    arduboy.currentButtonState = A_BUTTON;
    WorldEngine::runMap(worldState());
    ok &= gameState.state == GameState_t::BATTLE && !dialogMenu.peek() &&
         battleSession().state().active[1].id == 10 &&
         battleSession().state().active[1].level == 4;
    releaseButtons();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    test.expectEq(ok, true, F("boss face starts trainer 24"));

    clearFlags();
    setFlagById(gameState, flag_beta_complete);
    facePlayer(44, 74, Direction::UP);
    pressInteract();
    ok = gameState.state == GameState_t::WORLD && dialogMenu.peek();
    releaseButtons();
    dialogMenu.clear();
    test.expectEq(ok, true, F("completed boss reminder"));

    // Last island chest exercises a consumable, a nonzero progress byte,
    // full-stack refusal and retry through the ordinary A-button path.
    worldProgress() = {};
    player.inventory.consumables[7] = item::COUNT_MAX;
    facePlayer(116, 51, Direction::UP);
    pressInteract();
    releaseButtons();
    test.expectEq(FieldSource::outcome(), FieldSource::BagFull, F("full chest"));
    test.expectEq(FieldSource::chestOpened(116u | (50u << 8)), false, F("retry chest"));
    FieldSource::dismiss();
    player.inventory.consumables[7] = 0;
    pressInteract();
    releaseButtons();
    test.expectEq(FieldSource::chestOpened(116u | (50u << 8)), true, F("open chest"));
    test.expectEq(player.inventory.consumables[7], 1, F("crater crystal"));
    FieldSource::dismiss();
    pressInteract();
    releaseButtons();
    test.expectEq(player.inventory.consumables[7], 1, F("no repeat loot"));

    // --- flag_beta_complete doors: town building, mill, house and ferry ----
    expectGate(test, 75, 74, Direction::UP, 19, 98, flag_beta_complete,
               F("town door gate"));
    expectGate(test, 83, 73, Direction::UP, 35, 98, flag_beta_complete,
               F("mill door gate"));
    expectGate(test, 53, 75, Direction::UP, 51, 98, flag_beta_complete,
               F("transit house gate"));
    clearFlags();
    facePlayer(75, 73, Direction::DOWN);
    pressInteract();
    ok = gameState.playerLocation == static_cast<uint16_t>((73 << 8) | 75) &&
         dialogMenu.peek();
    releaseButtons();
    dialogMenu.clear();
    setFlagById(gameState, flag_beta_complete);
    facePlayer(75, 73, Direction::DOWN);
    pressInteract();
    ok &= gameState.playerLocation == static_cast<uint16_t>((98 << 8) | 19) &&
          !dialogMenu.peek();
    releaseButtons();
    test.expectEq(ok, true, F("door stand record gate"));
    expectGate(test, 76, 82, Direction::UP, 21, 74, flag_beta_complete,
               F("ferry gate"));

    expectReturn(test, 19, 99, 75, 74, F("town door return"));
    expectReturn(test, 35, 99, 83, 73, F("mill door return"));
    expectReturn(test, 51, 99, 53, 75, F("transit house return"));
    expectReturn(test, 112, 80, 52, 34, F("river return"));
    expectGate(test, 83, 80, Direction::UP, 124, 37, flag_market_complete,
               F("Market ferry gate"));
    expectGate(test, 18, 76, Direction::UP, 139, 51, flag_crystal_complete,
               F("Crystal ferry gate"));
    expectGate(test, 52, 35, Direction::UP, 113, 80, flag_fossil_complete,
               F("Fossil ferry gate"));
    expectGate(test, 14, 138, Direction::UP, 90, 74, flag_fossil_complete,
               F("west bridge gate"));
    expectGate(test, 116, 74, Direction::LEFT, 114, 74, flag_fossil_complete,
               F("east bridge gate"));
    facePlayer(112, 80, Direction::UP);
    FxReadCounter::resetFrame();
    pressInteract();
    ok = FxReadCounter::markUpdate();
    releaseButtons();
    test.expectEq(ok, true, F("gate transition declared"));

    // An open dialog blocks world interaction without reading a slot.
    clearFlags();
    dialogMenu.pushScriptPage(0, false);
    facePlayer(75, 74, Direction::UP);
    FxReadCounter::resetFrame();
    pressInteract();
    const bool popupBlocked =
        gameState.playerLocation == static_cast<uint16_t>((74 << 8) | 75) &&
        dialogMenu.peek() && FxReadCounter::count() == 0;
    releaseButtons();
    dialogMenu.clear();
    test.expectEq(popupBlocked, true, F("popup blocks world script"));

    clearFlags();
    dialogMenu.clear();
}
