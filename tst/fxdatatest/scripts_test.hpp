#pragma once
// Open Bay packed-script device proof: real authored face/stand records
// dispatched through WorldEngine::interact on the shipping cart. Covers the
// guide gift/repeat, starter box and clue signs, rest heal, boss entry and
// reminder, the four flag_beta_complete doors/ferry gates and their return
// mats, plus the fixed ferry gates after each regional captain flag.
#include "src/engine/menu/CollectionMenu.hpp"
#include <string.h>
#include "flag_operand.hpp"

#include "fxtest.hpp"
#include "src/save/SaveFile.hpp"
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

extern uint16_t flag_lighthouse_cache_open;
extern uint16_t flag_lighthouse_code_1;
extern uint16_t flag_lighthouse_code_2;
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

// Walk a real packed floor cell, retaining its property row until arrival.
inline void walkPlate(FxTest &test, uint8_t from, uint8_t to) {
    dialogMenu.clear();
    releaseButtons();
    facePlayer(from, 220, Direction::RIGHT);
    uint16_t row[TilePropertyWindow::WINDOW_WIDTH];
    FX::readDataBytes(raw_map_data + (220UL * 256 + 9) * 2,
                      reinterpret_cast<uint8_t *>(row), sizeof(row));
    TilePropertyWindow window(worldState().propertyWindow);
    window.begin(9, 220);
    window.writeRow(0, row);
    test.expectEq(TileProps::tileProps(row[to - 9]), TileProps::PRESSURE_PLATE,
                  F("packed plate terrain"));
    WorldEngine::inputFromButtons(worldState(), to > from ? RIGHT_BUTTON : LEFT_BUTTON);
    FxReadCounter::resetFrame();
    for (uint8_t i = 0; i < 16; ++i) WorldEngine::moveChar(worldState());
    test.expectEq(WorldEngine::location(), static_cast<uint16_t>(220U * 256U + to), F("plate reached"));
    // Crossing x=15 to x=16 also loads the next chunk's encounter row.
    const uint8_t reads = (from / 8 == to / 8) ? 1 : 2;
    test.expectEq(FxReadCounter::count(), reads, F("one plate slot plus chunk if crossed"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("plate transition budget"));
    dialogMenu.clear();
    window.begin(9, 220);
    window.writeRow(0, row);
    pressInteract();
    test.expectEq(FxReadCounter::count(), 0, F("A cannot replay a plate"));
    releaseButtons();
}

} // namespace scripts_test_detail

inline void test_scripts(FxTest &test) {
    using namespace scripts_test_detail;

    clearFlags();
    facePlayer(78, 76, Direction::RIGHT);
    WorldEngine::fireStart();
    bool splash = WorldEngine::showingOpening() && dialogMenu.dialogCount == 1;
    drawMenuFrame(openingScene, 0);
    dialogMenu.drawPopMenu();
    uint8_t sample[16];
    for (uint16_t off = 0; off < 1024; off += sizeof(sample)) {
        const uint24_t base = off < 640 ? openingScene + off :
            dialogPanels + uint24_t(dialogMenu.pageIndex[0]) * 384 + off - 640;
        FX::readDataBytes(base, sample, sizeof(sample));
        splash &= memcmp(sample, Arduboy2Base::sBuffer + off, sizeof(sample)) == 0;
    }
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = 0;
    WorldEngine::runMap(worldState());
    releaseButtons();
    test.expectEq(splash && !WorldEngine::showingOpening(), true, F("opening framebuffer"));

    // --- guide gift, reminder and survey after choosing -----------------------
    clearFlags();
    item::inventoryClear(player.inventory);
    facePlayer(81, 76, Direction::DOWN);
    pressInteract();
    bool ok = dialogMenu.dialogCount == 3 &&
              item::inventoryCount(player.inventory, item::ItemKind::Lure, 2) == 1 &&
              getFlagById(gameState, flag_gift) && !getFlagById(gameState, flag_started);
    test.expectEq(ok, true, F("guide gives one lure before starter"));
    releaseButtons();
    dialogMenu.clear();
    facePlayer(81, 76, Direction::DOWN);
    pressInteract();
    ok = dialogMenu.dialogCount == 1 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 2) == 1;
    releaseButtons();
    dialogMenu.clear();
    setFlagById(gameState, flag_started);
    pressInteract();
    ok &= dialogMenu.dialogCount == 2 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, 2) == 1;
    releaseButtons();
    dialogMenu.clear();
    test.expectEq(ok, true, F("guide reminder and survey"));

    // --- starter box, clue sign and rest landmarks on the packed map -------
    clearFlags();
    LureZone::closePicker();
    setFlagById(gameState, flag_gift);
    facePlayer(35, 98, Direction::UP);
    pressInteract();
    ok = LureZone::pickerOpen() && !dialogMenu.peek();
    releaseButtons();
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    ok &= !LureZone::pickerOpen() && !getFlagById(gameState, flag_started);
    pressInteract();
    ok &= LureZone::pickerOpen();
    releaseButtons();
    LureZone::closePicker();
    test.expectEq(ok, true, F("box opens starter picker"));

    clearFlags();
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    facePlayer(81, 74, Direction::UP);
    pressInteract();
    ok = dialogMenu.dialogCount == 3;
    releaseButtons();
    dialogMenu.clear();
    test.expectEq(ok, true, F("town sign has three pages"));

    clearFlags();
    player.basic();
    player.creatureHPs[0] = 0;
    facePlayer(18, 10, Direction::UP);
    pressInteract();
    ok = player.creatureHPs[0] == player.party[0].hp && dialogMenu.peek();
    releaseButtons();
    dialogMenu.clear();
    test.expectEq(ok, true, F("rest heals and says"));
    test.expectEq(saveState.lastHealer, To1D(18,10), F("rest records approach"));
    WorldEngine::queueBattleResult({GLOBAL_DEFEAT, 0, 0});
    WorldEngine::runMap(worldState());
    test.expectEq(gameState.playerLocation, To1D(18,10), F("rest return"));
    dialogMenu.clear();
    WorldEngine::runMap(worldState());
    test.expectEq(dialogMenu.peek(), false, F("no nested rest"));

    // Enter the Trail club through the trophy door before the first win.
    facePlayer(44, 74, Direction::UP);
    pressInteract();
    test.expectEq(gameState.playerLocation, uint16_t((10U << 8) | 20U), F("Trail club door"));
    releaseButtons();

    // Place at the Trail captain for the battle and reminder checks.
    clearFlags();
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    facePlayer(191, 19, Direction::UP);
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
    test.expectEq(ok, true, F("Trail captain starts"));

    clearFlags();
    setFlagById(gameState, flag_beta_complete);
    facePlayer(191, 19, Direction::UP);
    pressInteract();
    ok = gameState.state == GameState_t::WORLD && dialogMenu.peek();
    releaseButtons();
    dialogMenu.clear();
    test.expectEq(ok, true, F("completed boss reminder"));

    // Last island chest exercises a Scale, a nonzero progress byte,
    // full-stack refusal and retry through the ordinary A-button path.
    worldProgress() = {};
    player.inventory.lures[21] = item::COUNT_MAX;
    facePlayer(116, 51, Direction::UP);
    pressInteract();
    releaseButtons();
    test.expectEq(FieldSource::outcome(), FieldSource::BagFull, F("full chest"));
    test.expectEq(FieldSource::chestOpened(116u | (50u << 8)), false, F("retry chest"));
    FieldSource::dismiss();
    player.inventory.lures[21] = 0;
    pressInteract();
    releaseButtons();
    test.expectEq(FieldSource::chestOpened(116u | (50u << 8)), true, F("open chest"));
    test.expectEq(player.inventory.lures[21], 1, F("crater Scale"));
    FieldSource::dismiss();
    pressInteract();
    releaseButtons();
    test.expectEq(player.inventory.lures[21], 1, F("no repeat loot"));

    // Ordinary buildings open on a fresh save and stay open after Trail.
    for (uint8_t cleared = 0; cleared < 2; ++cleared) {
        clearFlags();
        if (cleared) setFlagById(gameState, flag_beta_complete);
        for (uint8_t i = 0; i < 3; ++i) {
            facePlayer(i == 0 ? 75 : i == 1 ? 83 : 53,
                       i == 0 ? 74 : i == 1 ? 73 : 75, Direction::UP);
            pressInteract();
            ok = gameState.playerLocation == To1D(19 + 16 * i, 98) && !dialogMenu.peek();
            releaseButtons();
            test.expectEq(ok, true, F("ordinary door entry"));
        }
        facePlayer(75, 73, Direction::DOWN);
        pressInteract();
        ok = gameState.playerLocation == To1D(19, 98) && !dialogMenu.peek();
        releaseButtons();
        test.expectEq(ok, true, F("door stand record"));
    }
    expectGate(test, 76, 82, Direction::UP, 21, 74, flag_beta_complete,
               F("ferry gate"));

    expectReturn(test, 19, 99, 75, 74, F("town door return"));
    expectReturn(test, 35, 99, 83, 73, F("mill door return"));
    expectReturn(test, 51, 99, 53, 75, F("transit house return"));
    expectReturn(test, 112, 80, 52, 34, F("river return"));
    expectGate(test, 83, 80, Direction::UP, 124, 37, flag_market_complete,
               F("Market ferry gate"));
    expectGate(test, 18, 76, Direction::UP, 227, 157, flag_crystal_complete,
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
    dialogMenu.pushScriptPage(0);
    facePlayer(75, 74, Direction::UP);
    FxReadCounter::resetFrame();
    pressInteract();
    const bool popupBlocked =
        gameState.playerLocation == static_cast<uint16_t>((74 << 8) | 75) &&
        dialogMenu.peek() && FxReadCounter::count() == 0;
    releaseButtons();
    dialogMenu.clear();
    test.expectEq(popupBlocked, true, F("popup blocks world script"));

    // Re-entry resets the prefix. Only 3,1,2 opens the shortcut.
    gameState.state = GameState_t::WORLD;
    clearFlagById(gameState, flag_lighthouse_cache_open);
    expectReturn(test, 31, 124, 31, 220, F("enter cellar"));
    walkPlate(test, 15, 16);
    walkPlate(test, 13, 12);
    walkPlate(test, 13, 12);
    walkPlate(test, 13, 14);
    test.expectEq(getFlagById(gameState, flag_lighthouse_cache_open), false, F("repeat resets"));
    facePlayer(29, 218, Direction::UP);
    pressInteract();
    test.expectEq(WorldEngine::location(), uint16_t(218U * 256U + 29), F("shortcut locked"));
    releaseButtons();
    walkPlate(test, 15, 16);
    expectReturn(test, 111, 214, 17, 215, F("return via side room"));
    walkPlate(test, 13, 12);
    walkPlate(test, 13, 14);
    test.expectEq(getFlagById(gameState, flag_lighthouse_cache_open), false, F("reentry resets"));
    walkPlate(test, 15, 16);
    walkPlate(test, 13, 12);
    walkPlate(test, 13, 14);
    test.expectEq(getFlagById(gameState, flag_lighthouse_cache_open), true, F("312 unlocks"));
    expectReturn(test, 31, 124, 31, 220, F("revisit cellar"));
    walkPlate(test, 13, 14);
    expectReturn(test, 29, 218, 15, 218, F("shortcut remains open"));
    expectReturn(test, 31, 219, 31, 125, F("leave cellar"));
    test.expectEq(getFlagById(gameState, flag_lighthouse_code_1), false, F("clear first prefix"));
    test.expectEq(getFlagById(gameState, flag_lighthouse_code_2), false, F("clear second prefix"));
    test.expectEq(getFlagById(gameState, flag_lighthouse_cache_open), true, F("keep shortcut"));
    clearFlagById(gameState, flag_lighthouse_cache_open);
    clearFlagById(gameState, flag_lighthouse_code_1);
    clearFlagById(gameState, flag_lighthouse_code_2);
    clearFlags();
    dialogMenu.clear();
}
