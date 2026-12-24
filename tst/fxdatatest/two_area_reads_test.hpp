#pragma once
// W2-P permanent instrumented (FX_READ_COUNTER duel profile) proof: two-site
// clue sign transition reads (1 each for the script slot),
// station ready offer reads (5), steady far-shore world frame reads (0),
// synthetic fixture site-1 thresholds/frames, busy elsewhere, both crossings
// and save/reload on the actual packed cart.
#include "beta_area_fixture.hpp"
#include "flag_operand.hpp"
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
    test.expectEq(readsClue0, static_cast<uint8_t>(1), F("clue0 slot"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("clue0 declared"));
    test.expectEq(dialogMenu.peek(), true, F("clue0 dialog"));
    test.expectEq(item::inventoryNonZeroCount(player.inventory),
                  static_cast<uint8_t>(0), F("clue0 empty bag"));
    pressT(test); // recruitment hint
    pressT(test); // dismiss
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
    test.expectEq(readsClue1, static_cast<uint8_t>(1), F("clue1 slot"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("clue1 declared"));
    test.expectEq(dialogMenu.peek(), true, F("clue1 dialog"));
    test.expectEq(item::inventoryNonZeroCount(player.inventory),
                  static_cast<uint8_t>(0), F("clue1 empty bag"));
    pressT(test); // local lure
    pressT(test); // recruit
    pressT(test); // dismiss
    Serial.print(F("clue1=")); Serial.println(readsClue1);

    // --- fixture site 1: threshold 8/14, per-site boxes, busy elsewhere -----
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 1, 1);
    placeAt(30, 76, Direction::UP);
    pressT(test); // station 1 picker (mask group 0 -> item 1)
    ok = LureZone::pickerOpen() && !LureStation::active();
    menuEdge(A_BUTTON); // place item 1 at fixture site 1
    ok &= LureStation::activeSite() == 1 &&
          LureStation::activeLure() == 1 &&
          LureStation::boxFrameForSite(1) == 5 &&
          LureStation::boxFrameForSite(0) == 4 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, 1) == 0 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1;
    test.expectEq(ok, true, F("reads site1 placement frames"));
    for (uint8_t i = 0; i < 7; ++i) LureStation::onManualStep();
    ok = static_cast<uint8_t>(LureStation::phase(1)) ==
             static_cast<uint8_t>(LureStation::Phase::Baited) &&
         LureStation::boxFrameForSite(1) == 5;
    for (uint8_t i = 0; i < 1; ++i) LureStation::onManualStep();
    ok &= static_cast<uint8_t>(LureStation::phase(1)) ==
              static_cast<uint8_t>(LureStation::Phase::Tracks) &&
          LureStation::boxFrameForSite(1) == 6;
    for (uint8_t i = 0; i < 6; ++i) LureStation::onManualStep();
    ok &= static_cast<uint8_t>(LureStation::phase(1)) ==
              static_cast<uint8_t>(LureStation::Phase::Ready) &&
          LureStation::boxFrameForSite(1) == 7 &&
          LureStation::boxFrameForSite(0) == 4 &&
          LureStation::activeSteps() == 14;
    test.expectEq(ok, true, F("reads site1 thresholds"));

    // Town box busy message and direct Busy page retain active site 1.
    placeAt(BOX_X, BOX_Y + 1, Direction::UP);
    pressT(test);
    ok = LureStation::activeSite() == 1 && dialogMenu.peek();
    test.expectEq(ok, true, F("reads town busy say"));
    pressT(test); // dismiss busy say
    LureStation::open(0);
    ok = static_cast<uint8_t>(LureStation::page()) ==
             static_cast<uint8_t>(LureStation::Page::Busy) &&
         LureStation::activeSite() == 1;
    menuEdge(B_BUTTON);
    ok &= !LureStation::openOverlay() && LureStation::activeSite() == 1;
    test.expectEq(ok, true, F("reads busy view retains site1"));

    // Ready offer open on site 1: 5 transition reads (slot + triple + 3 names).
    placeAt(30, 76, Direction::UP);
    face(Direction::UP);
    FxReadCounter::resetFrame();
    setButtons(A_BUTTON, 0);
    WorldEngine::runMap(worldState());
    setButtons(0, 0);
    readsStation = FxReadCounter::count();
    if (gameState.state == GameState_t::WORLD) seedWindow();
    ok = static_cast<uint8_t>(LureStation::page()) ==
             static_cast<uint8_t>(LureStation::Page::Reveal) &&
         readsStation == 5;
    test.expectEq(ok, true, F("reads station offers"));
    Serial.print(F("st=")); Serial.println(readsStation);
    menuEdge(B_BUTTON); // close ready view; keep the active visit

    // Far-shore save captures fields; reset + load restores exact site.
    player.coins = 42;
    gameState.playerLocation = To1D(30, 76);
    WorldEngine::init(worldState());
    ok = runSave();
    SaveFile snap = {};
    ok &= saveFileLoad(snap);
    ok &= snap.playerLocation == To1D(30, 76) &&
          snap.stationIdentity == ((1 << 5) | 2) &&
          snap.stationProgress == 14 && snap.coins == 42;
    test.expectEq(ok, true, F("reads save offsets"));
    LureStation::reset();
    LureStation::close();
    player = Player();
    memset(gameState.flags, 0, sizeof(FLAG_BIT_ARRAY));
    gameState.playerLocation = 0;
    dialogMenu.clear();
    ok = SaveController::load();
    ok &= WorldEngine::location() == To1D(30, 76) &&
          getFlagById(gameState, flag_beta_complete) &&
          LureStation::activeSite() == 1 &&
          LureStation::activeSteps() == 14 &&
          LureStation::boxFrameForSite(1) == 7 &&
          LureStation::boxFrameForSite(0) == 4 &&
          item::heldLure() == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, 1) == 0 &&
          player.coins == 42;
    test.expectEq(ok, true, F("reads reload exact site/coins"));

    // Reopen ready offers after reload and confirm steady frames read 0.
    placeAt(30, 76, Direction::UP);
    face(Direction::UP);
    pressT(test);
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
    ok = !LureStation::openOverlay() && LureStation::activeSite() == 1;
    test.expectEq(ok, true, F("reads reload ready close"));

    // Fresh-A return to town preserves station.
    placeAt(39, 74, Direction::DOWN);
    pressT(test);
    ok = WorldEngine::location() == To1D(42, 74) &&
         LureStation::activeSite() == 1;
    test.expectEq(ok, true, F("reads ungated return"));

    // Held station bait is preserved against fishing (fixture source 1).
    freshGame();
    LureStation::reset();
    LureStation::close();
    pressT(test);
    FieldSource::reset();
    FieldSource::setRngForTest(+[](uint8_t, uint8_t) -> uint8_t { return 1; });
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    const uint8_t water = item::lureId(1, 2);
    player.inventory.lures[water] = 1; // held-only water stack
    placeAt(BOX_X, BOX_Y + 1, Direction::UP);
    pressT(test); // station 0 picker (mask 0x0F offers water lure)
    menuEdge(A_BUTTON);
    ok = LureStation::activeSite() == 0 &&
         LureStation::activeLure() == water &&
         LureStation::boxFrameForSite(0) == 5 &&
         LureStation::boxFrameForSite(1) == 4 &&
         item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                       water) == 0;
    test.expectEq(ok, true, F("reads held station bait"));
    static const uint8_t kFishSlot[128] = {
        2, 17, 73, 3, static_cast<uint8_t>(EventOpcode::Field), 1,
        static_cast<uint8_t>(EventOpcode::End), 0,
    };
    placeAt(17, 74, Direction::UP);
    WorldEngine::setInteractionScriptForTest(kFishSlot);
    pressA();
    ok = FieldSource::outcome() == static_cast<uint8_t>(FieldSource::NeedLure) &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, water) == 1 &&
         item::heldLure() == water && LureStation::activeSite() == 0;
    test.expectEq(ok, true, F("fishing refuses held-only bait"));
    FieldSource::dismiss();
    player.inventory.lures[water] = 2; // one more spendable unit
    placeAt(17, 74, Direction::UP);
    WorldEngine::setInteractionScriptForTest(kFishSlot);
    ok = pressA() && FieldSource::outcome() == FieldSource::Preview &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, water) == 2 &&
         item::heldLure() == water && LureStation::activeSite() == 0;
    ok &= pressA() && FieldSource::outcome() == static_cast<uint8_t>(FieldSource::Stored) &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, water) == 1 &&
         item::heldLure() == water && LureStation::activeSite() == 0 &&
         LureStation::activeSteps() == 0;
    test.expectEq(ok, true, F("fishing keeps held bait and visit"));
    FieldSource::dismiss();
    test.report(F("test_two_area_reads"));
}
} // namespace two_area_reads_detail
