#pragma once
// W2-P permanent instrumented (FX_READ_COUNTER duel profile) proof: two-site
// plot harvest transition reads (3/3: slot + reward item + reward count),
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

uint8_t harvestAt(Direction dir) {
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
    uint8_t readsPlot0 = 0, readsPlot1 = 0, readsStation = 0;
    bool ok = false;
    freshGame();
    pressT(test); // start cue
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);

    // --- plot 0 harvest (town) -> item 1, transition reads 3 ----------------
    // Three transition lookups: the 128-byte slot read, the dispatch-time
    // reward identity probe (PlotReward::item), and the World consumer's
    // addition probe (PlotReward::count). Say enqueue is RAM-only.
    placeAt(PLOT_X, PLOT_Y + 1, Direction::UP);
    pressT(test); // plant
    test.expectEq(plants.plantStages.getStage(0), static_cast<uint8_t>(1),
                  F("reads plot0 plant stage1"));
    pressT(test); // dismiss Growing
    for (uint16_t tick = 0; tick < PlantGameState::GROWTH_STEPS * 2; ++tick)
        plants.tick();
    readsPlot0 = harvestAt(Direction::UP);
    test.expectEq(readsPlot0, static_cast<uint8_t>(3),
                  F("reads plot0 harvest transition"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("reads plot0 harvest declared"));
    test.expectEq(plants.plantStages.getStage(0), static_cast<uint8_t>(1),
                  F("reads plot0 harvest resets stage"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 1),
                  static_cast<uint8_t>(1), F("reads plot0 harvest item1"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 4),
                  static_cast<uint8_t>(0), F("reads plot0 harvest item4 clear"));
    pressT(test); // dismiss Lure picked
    Serial.print(F("p0=")); Serial.println(readsPlot0);

    // --- fresh-A crossing: quiet arrival ------------------------------------
    setFlagById(gameState, flag_beta_complete);
    placeAt(41, 74, Direction::DOWN);
    pressT(test);
    ok = WorldEngine::location() == To1D(38, 74);
    placeAt(38, 74, Direction::DOWN);
    pressT(test);
    ok &= WorldEngine::location() == To1D(38, 74) && !dialogMenu.peek();
    test.expectEq(ok, true, F("reads crossing quiet"));

    // --- plot 1 harvest (Bay) -> item 4, separate stage, reads 3 -----------
    placeAt(32, 76, Direction::UP);
    pressT(test); // plant plot 1
    ok = plants.plantStages.getStage(1) == 1 && plants.plantStages.getStage(0) == 1;
    test.expectEq(ok, true, F("reads Bay plant"));
    pressT(test); // dismiss Growing
    for (uint16_t tick = 0; tick < PlantGameState::GROWTH_STEPS * 2; ++tick)
        plants.tick();
    readsPlot1 = harvestAt(Direction::UP);
    test.expectEq(readsPlot1, static_cast<uint8_t>(3),
                  F("reads plot1 harvest transition"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("reads plot1 harvest declared"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 4),
                  static_cast<uint8_t>(1), F("reads plot1 harvest item4"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 1),
                  static_cast<uint8_t>(1), F("reads plot1 harvest item1 kept"));
    test.expectEq(plants.plantStages.getStage(1), static_cast<uint8_t>(1),
                  F("reads plot1 harvest resets stage"));
    test.expectEq(plants.plantStages.getStage(0), static_cast<uint8_t>(3),
                  F("reads plot1 plot0 stays mature"));
    pressT(test); // dismiss Lure picked
    Serial.print(F("p1=")); Serial.println(readsPlot1);

    // --- full-bag refusal probes item 4 and retry resets plot 1 only -------
    plants.plantStages.increment(1);
    plants.plantStages.increment(1);
    player.inventory.lures[4] = item::COUNT_MAX;
    face(Direction::UP);
    pressT(test); // refused Bag full
    ok = plants.plantStages.getStage(1) == 3 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 4) ==
             item::COUNT_MAX;
    pressT(test); // dismiss Bag full
    player.inventory.lures[4] = static_cast<uint8_t>(item::COUNT_MAX - 1);
    face(Direction::UP);
    pressT(test); // retry harvests
    ok &= item::inventoryCount(player.inventory, item::ItemKind::Lure, 4) ==
              item::COUNT_MAX &&
          plants.plantStages.getStage(1) == 1 &&
          plants.plantStages.getStage(0) == 3;
    test.expectEq(ok, true, F("reads plot1 refusal retry"));
    pressT(test); // dismiss Lure picked

    // --- fixture site 1: threshold 8/14, per-site boxes, busy elsewhere -----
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

    // Far-shore save captures v3 fields; reset + load restores exact site.
    player.coins = 42;
    gameState.playerLocation = To1D(30, 76);
    WorldEngine::init(worldState());
    ok = runSave();
    SaveFile snap = {};
    ok &= saveFileLoad(snap);
    ok &= snap.playerLocation == To1D(30, 76) &&
          snap.stationIdentity == ((1 << 5) | 2) &&
          snap.stationProgress == 14 && snap.coins == 42 &&
          snap.plantStages[0] == 0x07;
    test.expectEq(ok, true, F("reads save v3 offsets"));
    LureStation::reset();
    LureStation::close();
    player = Player();
    plants = PlantGameState{};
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
          plants.plantStages.getStage(0) == 3 &&
          plants.plantStages.getStage(1) == 1 &&
          player.coins == 42;
    test.expectEq(ok, true, F("reads reload exact site/stages/coins"));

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

    // Fresh-A return to town preserves plot/station.
    placeAt(39, 74, Direction::DOWN);
    pressT(test);
    ok = WorldEngine::location() == To1D(42, 74) &&
         LureStation::activeSite() == 1 &&
         plants.plantStages.getStage(0) == 3;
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
    pressA();
    ok = FieldSource::outcome() == static_cast<uint8_t>(FieldSource::Stored) &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, water) == 1 &&
         item::heldLure() == water && LureStation::activeSite() == 0 &&
         LureStation::activeSteps() == 0;
    test.expectEq(ok, true, F("fishing keeps held bait and visit"));
    FieldSource::dismiss();
    test.report(F("test_two_area_reads"));
}
} // namespace two_area_reads_detail
