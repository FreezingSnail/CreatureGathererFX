#pragma once
// W2-P permanent instrumented (FX_READ_COUNTER duel profile) proof: two-site
// clue sign transition reads (one treasure lookup and one script slot each),
// picker selection reads (2), steady far-shore world frame reads (0),
// cancellation, both crossings
// and save/reload on the actual packed cart.
#include "beta_area_fixture.hpp"
#include "journey_dialog.hpp"
#include "flag_operand.hpp"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/engine/world/FieldSource.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/vm/ScriptVM.hpp"

extern uint16_t flag_shellstone_complete;

namespace two_area_reads_detail {
using namespace beta_area_fx_test_detail;

void placeAt(uint8_t x, uint8_t y, Direction dir) {
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = static_cast<uint16_t>(x) |
                               (static_cast<uint16_t>(y) << 8);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    worldState().motion.directionAndFlags = static_cast<uint8_t>(dir);
}

uint8_t readClueAt(Direction dir) {
    face(dir);
    FxReadCounter::resetFrame();
    setButtons(A_BUTTON, 0);
    WorldEngine::runMap(worldState());
    setButtons(0, 0);
    const uint8_t reads = FxReadCounter::count();
    if (gameState.state == GameState_t::WORLD) seedWindow();
    return reads;
}

void test_two_area_reads(FxTest &test) {
    uint8_t readsClue0 = 0, readsClue1 = 0, readsStation = 0;
    bool ok = false;
    freshGame();
    pressT(test); // start cue
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);

    // Each clue queues a dialog from one script slot without granting items.
    placeAt(CLUE_X, CLUE_Y + 1, Direction::UP);
    readsClue0 = readClueAt(Direction::UP);
    test.expectEq(readsClue0, static_cast<uint8_t>(2), F("clue0 chest and slot"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("clue0 declared"));
    test.expectEq(dialogMenu.peek(), true, F("clue0 dialog"));
    test.expectEq(item::inventoryNonZeroCount(player.inventory),
                  static_cast<uint8_t>(0), F("clue0 empty bag"));
    test.expectEq(dismissJourneyPages<pressA>(4), true, F("rest, KEEP and Collection directions"));
    Serial.print(F("clue0=")); Serial.println(readsClue0);

    // --- fresh-A crossing: quiet arrival ------------------------------------
    setFlagById(gameState, flag_beta_complete);
    placeAt(41, 74, Direction::DOWN);
    pressT(test);
    ok = WorldEngine::location() == To1D(38, 74);
    placeAt(38, 74, Direction::DOWN);
    pressT(test);
    ok &= WorldEngine::location() == To1D(38, 74) && !dialogMenu.peek();
    test.expectEq(ok, true, F("reads crossing quiet"));

    // Each clue queues a dialog from one script slot without granting items.
    placeAt(32, 76, Direction::UP);
    readsClue1 = readClueAt(Direction::UP);
    test.expectEq(readsClue1, static_cast<uint8_t>(2), F("clue1 chest and slot"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("clue1 declared"));
    test.expectEq(dialogMenu.peek(), true, F("clue1 dialog"));
    test.expectEq(item::inventoryNonZeroCount(player.inventory),
                  static_cast<uint8_t>(0), F("clue1 empty bag"));
    test.expectEq(dismissJourneyPages<pressA>(3), true, F("Sponge, Acorn and BorerBit clues"));
    Serial.print(F("clue1=")); Serial.println(readsClue1);

    // Selection reads the route and level. Label addresses are computed.
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 2, 1);
    placeAt(32, 63, Direction::UP);
    pressT(test); // station 1 picker (mask group 0 -> Bell)
    ok = LureZone::pickerOpen() && !LureStation::active();
    test.expectEq(ok, true, F("reads site1 picker"));
    FxReadCounter::resetFrame();
    menuEdge(A_BUTTON);
    readsStation = FxReadCounter::count();
    ok = static_cast<uint8_t>(LureStation::page()) ==
             static_cast<uint8_t>(LureStation::Page::Reveal) &&
         LureZone::boxOfferCount() == 3 && LureStation::activeSite() == 1 &&
         LureStation::boxFrameForSite(1) == 4 &&
         LureStation::boxFrameForSite(0) == 4;
    test.expectEq(readsStation, uint8_t(2), F("route and level"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("selection declared"));
    test.expectEq(ok, true, F("reads station offers"));
    Serial.print(F("st=")); Serial.println(readsStation);
    menuEdge(B_BUTTON);
    test.expectEq(item::heldLure(), LureStation::LURE_NONE, F("release site1"));

    // Far-shore save captures fields; reset + load restores exact site.
    player.coins = 42;
    gameState.playerLocation = To1D(32, 63);
    WorldEngine::init(worldState());
    ok = runSave();
    SaveFile snap = {};
    ok &= saveFileLoad(snap);
    ok &= snap.playerLocation == To1D(32, 63) &&
          snap.coins == 42;
    test.expectEq(ok, true, F("reads save offsets"));
    LureStation::reset();
    LureStation::close();
    player = Player();
    memset(gameState.flags, 0, sizeof(saveState.flags));
    gameState.playerLocation = 0;
    dialogMenu.clear();
    ok = SaveController::load();
    ok &= WorldEngine::location() == To1D(32, 63) &&
          getFlagById(gameState, flag_beta_complete) &&
          !LureStation::active() &&
          LureStation::boxFrameForSite(1) == 4 &&
          LureStation::boxFrameForSite(0) == 4 &&
          item::heldLure() == LureStation::LURE_NONE &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, 2) == 1 &&
          player.coins == 42;
    test.expectEq(ok, true, F("reads reload exact site/coins"));

    // Reopen offers after reload and confirm steady frames read 0.
    placeAt(32, 63, Direction::UP);
    face(Direction::UP);
    pressT(test);
    test.expectEq(LureZone::pickerOpen(), true, F("reload picker"));
    FxReadCounter::resetFrame();
    menuEdge(A_BUTTON);
    test.expectEq(FxReadCounter::exact(2) && FxReadCounter::markUpdate(), true, F("reload selection reads"));
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Reveal),
                  F("reads reload offers page"));
    FxReadCounter::resetFrame();
    worldFrame(0, 0);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("reads reload steady 0 reads"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("reads reload steady update ok"));
    menuEdge(B_BUTTON);
    ok = !LureStation::openOverlay() && !LureStation::active();
    test.expectEq(ok, true, F("reads reload close"));

    // Fresh-A return to town leaves stations idle.
    placeAt(39, 74, Direction::DOWN);
    pressT(test);
    ok = WorldEngine::location() == To1D(42, 74) &&
         !LureStation::active();
    test.expectEq(ok, true, F("reads ungated return"));

    // Cancelled bait can be used for fishing (fixture source 1).
    freshGame();
    LureStation::reset();
    LureStation::close();
    pressT(test);
    FieldSource::reset();
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    const uint8_t water = item::lureId(1, 2);
    player.inventory.lures[water] = 1;
    placeAt(68, 76, Direction::UP);
    pressT(test); // station 0 picker (mask 0x0F offers water lure)
    menuEdge(A_BUTTON);
    ok = LureStation::activeSite() == 0 &&
         LureStation::activeLure() == water &&
         LureStation::boxFrameForSite(0) == 4 &&
         LureStation::boxFrameForSite(1) == 4 &&
         item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                       water) == 0;
    test.expectEq(ok, true, F("reads held station bait"));
    menuEdge(B_BUTTON);
    static const uint8_t kFishSlot[128] = {
        2, 17, 73, 3, static_cast<uint8_t>(EventOpcode::Field), 1,
        static_cast<uint8_t>(EventOpcode::End), 0,
    };
    placeAt(17, 74, Direction::UP);
    WorldEngine::setInteractionScriptForTest(kFishSlot);
    ok = pressA() && LureZone::pickerOpen() && LureZone::pickerCount() == 1 &&
         pressA() && LureStation::page() == LureStation::Page::Reveal &&
         FxReadCounter::exact(1) && FxReadCounter::markUpdate() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, water) == 1 &&
         item::heldLure() == water && LureStation::active();
    FxReadCounter::resetFrame();
    worldFrame(0, 0);
    ok &= FxReadCounter::exact(0) && FxReadCounter::markUpdate();
    ok &= pressA() && LureStation::page() == LureStation::Page::Choice &&
          pressA() && !LureStation::active() && item::heldLure() == LureStation::LURE_NONE &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, water) == 0 &&
          pressA() && collectionMenuWorldPage() == CollectionPage::Joined && dialogMenu.peek() &&
          pressA() && !collectionMenuWorldOpen() && dialogMenu.peek() &&
          dismissJourneyPages<pressA>(3);
    test.expectEq(ok, true, F("fishing uses released bait"));
    test.report(F("test_two_area_reads"));
}
} // namespace two_area_reads_detail
