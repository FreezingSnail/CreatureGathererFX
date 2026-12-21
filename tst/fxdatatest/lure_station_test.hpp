#pragma once

#include "beta_area_fixture.hpp"
#include "flag_operand.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/lib/FxReadCounter.hpp"

extern SaveFile saveState;

namespace lure_station_fx_test_detail {
using namespace beta_area_fx_test_detail;

// Scripted local face records (real packed bytecode):
//   box (78,73): if !flag_gift stop; if !flag_started picker starter;
//                if station 0 busy stop; station 0;
//   site 1 (30,75): station 1;
// Generated flag operands: flag_gift = byte 0 mask 0x02, flag_started =
// byte 0 mask 0x08; Station=27 [site], IfStation=28 [site, phase, skip].
const uint8_t kStationSlot[128] = {
    2, 78, 73, 18,
    15, 0, 0x02, 1, 4,
    15, 0, 0x08, 1, 21,
    28, 0, 4, 1, 4,
    27, 0, 0,
    2, 30, 75, 3,
    27, 1, 0,
    0,
};

void faceBox() {
    gameState.playerLocation = To1D(BOX_X, BOX_Y + 1);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    face(Direction::UP);
    seedWindow();
}

bool boxScript(uint8_t held) {
    faceBox();
    WorldEngine::setInteractionScriptForTest(kStationSlot);
    FxReadCounter::resetFrame();
    setButtons(static_cast<uint8_t>(held | A_BUTTON), held);
    WorldEngine::runMap(worldState());
    setButtons(0, 0);
    if (gameState.state == GameState_t::WORLD) seedWindow();
    return gameState.state == GameState_t::WORLD;
}

void boxPress(FxTest &test, uint8_t held) {
    test.expectEq(boxScript(held), true, F("world"));
}

uint8_t countRecords() {
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < 4; ++slot) {
        StoreRecord record = {};
        if (storeRead(slot, record) && record.id != 255) ++count;
    }
    return count;
}

void test_lure_station(FxTest &test) {
    freshGame();
    LureStation::reset();
    pressT(test); // dismiss start cue
    gameState.playerLocation = To1D(81, 78); // Open Bay guide
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::UP);
    pressT(test); // guide gift
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("gift"));
    test.expectEq(getFlagById(gameState, flag_gift), 1, F("gift flag"));
    pressT(test);
    pressT(test);
    pressT(test);
    pressT(test);

    // --- immediate starter through scripted box (real VM request) -----------
    boxPress(test, RIGHT_BUTTON);
    test.expectEq(LureZone::pickerOpen(), true, F("starter"));
    test.expectEq(LureStation::openOverlay(), false, F("station idle"));
    test.expectEq(worldState().motion.step, static_cast<uint8_t>(0),
                  F("frame hold"));
    test.expectEq(player.party[0].occupied(), false, F("empty party"));
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    test.expectEq(LureZone::pickerOpen(), false, F("starter closes"));
    test.expectEq(player.party[0].occupied(), true, F("starter set"));
    test.expectEq(getFlagById(gameState, flag_started), 1, F("started"));
    test.expectEq(countRecords(), 1, F("one starter"));
    const uint8_t starterId = static_cast<uint8_t>(player.party[0].id);
    test.expectEq(starterId, 0, F("starter id"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 0, F("starter spend"));
    pressT(test);
    pressT(test);

    // Second press: station placement list, never an immediate regular offer.
    boxPress(test, 0);
    test.expectEq(LureZone::pickerOpen(), true, F("place list"));
    test.expectEq(static_cast<uint8_t>(LureZone::boxPage()),
                  static_cast<uint8_t>(LureZone::BoxPage::Picker),
                  F("not offers"));
    test.expectEq(LureZone::pickerCount(), static_cast<uint8_t>(0),
                  F("no lure"));
    test.expectEq(LureStation::openOverlay(), false, F("no overlay"));
    test.expectEq(countRecords(), 1, F("starter once"));
    test.expectEq(static_cast<uint8_t>(player.party[0].id), starterId,
                  F("starter kept"));
    menuEdge(A_BUTTON);
    test.expectEq(LureZone::pickerOpen(), false, F("explain close"));
    test.expectEq(LureStation::active(), false, F("idle"));

    // --- regular lure from the real plant -----------------------------------
    gameState.playerLocation = To1D(81, 74); // Open Bay plot 0
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::UP);
    pressT(test); // plant
    pressT(test); // growing
    for (uint16_t tick = 0; tick < PlantGameState::GROWTH_STEPS * 2; ++tick)
        plants.tick();
    face(Direction::UP);
    pressT(test); // harvest
    pressT(test); // lure picked
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("harvest"));
    test.expectEq(item::inventoryNonZeroCount(player.inventory),
                  static_cast<uint8_t>(1), F("bag one"));

    // --- placement list: cancel, then place ---------------------------------
    boxPress(test, RIGHT_BUTTON);
    test.expectEq(LureZone::pickerOpen(), true, F("place open"));
    test.expectEq(LureZone::pickerCount(), static_cast<uint8_t>(1),
                  F("place one"));
    test.expectEq(worldState().motion.step, static_cast<uint8_t>(0),
                  F("place hold"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("place reads"));
    menuEdge(B_BUTTON);
    test.expectEq(LureZone::pickerOpen(), false, F("place cancel"));
    test.expectEq(LureStation::active(), false, F("cancel idle"));
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure,
                                                LURE_ITEM), 1, F("cancel lure"));
    boxPress(test, 0);
    menuEdge(A_BUTTON);
    test.expectEq(LureStation::activeSite(), 0, F("site0"));
    test.expectEq(LureStation::activeLure(), LURE_ITEM, F("held lure"));
    test.expectEq(LureStation::boxFrame(), 5, F("bait frame"));
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure,
                                                LURE_ITEM), 0, F("reserved"));

    // --- busy elsewhere: second site request preserves active site ----------
    gameState.playerLocation = To1D(30, 76);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::UP);
    WorldEngine::setInteractionScriptForTest(kStationSlot);
    test.expectEq(pressA(), true, F("world"));
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Busy), F("busy"));
    test.expectEq(LureStation::activeSite(), 0, F("busy keeps"));
    menuEdge(B_BUTTON);
    test.expectEq(LureStation::openOverlay(), false, F("busy close"));

    // --- manual steps, blocked and scripted moves ---------------------------
    faceBox();
    walkT(test, Direction::RIGHT, 2);
    walkT(test, Direction::LEFT, 2);
    test.expectEq(LureStation::activeSteps(), 4, F("steps4"));
    face(Direction::UP);
    test.expectEq(walk(Direction::UP, 1), false, F("blocked"));
    test.expectEq(LureStation::activeSteps(), 4, F("blocked no clock"));
    WorldEngine::queueScriptMove(worldState(), Direction::RIGHT, 1);
    for (uint16_t frame = 0; frame < 64 && WorldEngine::scriptMoveStepsForTest() != 0; ++frame) {
        seedWindow();
        worldFrame(0, 0);
    }
    test.expectEq(LureStation::activeSteps(), 4, F("script no clock"));

    // --- save/reload progress + hold ----------------------------------------
    test.expectEq(runSave(), true, F("save"));
    test.expectEq(saveFileLoad(::saveState), true, F("load snap"));
    test.expectEq(::saveState.stationIdentity, 2, F("id byte"));
    test.expectEq(::saveState.stationProgress, 4, F("step byte"));
    test.expectEq(::saveState.lures[LURE_ITEM], 1, F("held in save"));
    LureStation::reset();
    player.inventory.lures[LURE_ITEM] = 0;
    test.expectEq(SaveController::load(), true, F("reload"));
    test.expectEq(LureStation::activeSteps(), 4, F("reload steps"));
    test.expectEq(item::heldLure(), LURE_ITEM, F("reload hold"));
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure,
                                                LURE_ITEM), 0, F("reload reserved"));
    test.expectEq(static_cast<uint8_t>(player.party[0].id), starterId,
                  F("starter kept2"));
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();

    // --- status/withdraw: B preserves, confirmed withdraw keeps total -------
    boxPress(test, 0);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Status), F("status"));
    menuEdge(B_BUTTON);
    test.expectEq(LureStation::openOverlay(), false, F("status B"));
    test.expectEq(LureStation::active(), true, F("visit kept"));
    boxPress(test, 0);
    menuEdge(A_BUTTON);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::WithdrawConfirm),
                  F("confirm withdraw"));
    menuEdge(B_BUTTON);
    test.expectEq(LureStation::active(), true, F("withdraw B kept"));
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    test.expectEq(LureStation::active(), false, F("withdrawn"));
    test.expectEq(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE),
                  F("hold released"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("raw kept"));
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure,
                                                LURE_ITEM), 1, F("spendable freed"));
    test.expectEq(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE,
                  F("no hook"));
    test.expectEq(runSave(), true, F("idle save"));
    test.expectEq(SaveController::load(), true, F("idle reload"));
    test.expectEq(saveFileLoad(::saveState), true, F("idle snapshot"));
    test.expectEq(::saveState.stationIdentity, 0, F("idle saved"));
    test.expectEq(LureStation::active(), false, F("idle loaded"));

    // --- re-place and walk to ready -----------------------------------------
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    boxPress(test, 0);
    test.expectEq(LureZone::pickerOpen(), true, F("replace list"));
    menuEdge(A_BUTTON);
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure,
                                                LURE_ITEM), 0, F("rehold"));
    walkT(test, Direction::RIGHT, 1);
    walkT(test, Direction::LEFT, 1);
    walkT(test, Direction::LEFT, 1);
    walkT(test, Direction::RIGHT, 1);
    walkT(test, Direction::RIGHT, 1);
    walkT(test, Direction::LEFT, 1);
    walkT(test, Direction::LEFT, 2);
    walkT(test, Direction::RIGHT, 3);
    walkT(test, Direction::LEFT, 1);
    test.expectEq(LureStation::activeSteps(), 12, F("steps12"));
    test.expectEq(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Ready),
                  F("ready"));
    test.expectEq(LureStation::boxFrame(), 7, F("ready frame"));

    // --- return ready: reveal, stable re-entry, skip, confirm once ----------
    boxPress(test, LEFT_BUTTON);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Reveal), F("reveal"));
    test.expectEq(worldState().motion.step, static_cast<uint8_t>(0),
                  F("reveal hold"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(5),
                  F("offer reads"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("offer reads ok"));
    uint8_t s0 = 0, s1 = 0, s2 = 0;
    uint24_t n0 = 0, n1 = 0, n2 = 0;
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    test.expectEq(s0, 9, F("offer0"));
    test.expectEq(s1, 0, F("offer1"));
    test.expectEq(s2, 6, F("offer2"));
    test.expectEq(n0 != 0 && n1 != 0 && n2 != 0, true, F("names"));
    FxReadCounter::resetFrame();
    worldFrame(0, 0);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("steady 0 reads"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("steady ok"));
    menuEdge(B_BUTTON);
    test.expectEq(LureStation::active(), true, F("reveal B kept"));
    boxPress(test, 0);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Reveal), F("reentry"));
    uint8_t r0 = 0, r1 = 0, r2 = 0;
    LureZone::boxOfferName(0, r0, n0);
    LureZone::boxOfferName(1, r1, n1);
    LureZone::boxOfferName(2, r2, n2);
    test.expectEq(r0 == s0 && r1 == s1 && r2 == s2, true, F("stable triple"));
    menuEdge(A_BUTTON); // skip -> choice, edge consumed (no selection)
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Choice), F("choice"));
    test.expectEq(countRecords(), 1, F("skip no spend"));
    menuEdge(A_BUTTON);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Confirm), F("confirm"));
    menuEdge(B_BUTTON);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Choice), F("confirm back"));
    test.expectEq(countRecords(), 1, F("cancel no spend"));
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    test.expectEq(LureStation::active(), false, F("recruited"));
    // LS7: success stages the joining cue; a fresh edge dismisses it and
    // only then does World's chosen dispatch queue.
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Reveal), F("join cue"));
    test.expectEq(LureStation::active(), false, F("join visit cleared"));
    test.expectEq(LureStation::openOverlay(), true, F("join open"));
    menuEdge(A_BUTTON);
    test.expectEq(LureStation::openOverlay(), false, F("closed"));
    test.expectEq(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE),
                  F("spent hold"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 0, F("single spent"));
    test.expectEq(countRecords(), 2, F("one recruit"));
    StoreRecord recruited = {};
    test.expectEq(storeRead(1, recruited), true, F("slot1"));
    test.expectEq(recruited.id, 9, F("recruit id"));
    test.expectEq(static_cast<uint8_t>(player.party[0].id), starterId,
                  F("starter kept3"));
    test.expectEq(player.party[1].occupied(), false, F("collection only"));
    test.expectEq(dialogMenu.peek(), true, F("chosen queued"));
    pressT(test); // chosen page
    face(Direction::DOWN);
    pressT(test); // fresh A does not duplicate outcome or interaction
    test.expectEq(countRecords(), 2, F("no duplicate"));
    test.expectEq(LureStation::active(), false, F("no dup interact"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 0, F("no dup spend"));

    // --- empty station after recruit -----------------------------------------
    boxPress(test, 0);
    test.expectEq(LureZone::pickerOpen(), true, F("empty list"));
    test.expectEq(LureZone::pickerCount(), static_cast<uint8_t>(0),
                  F("empty count"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 0, F("empty bag kept"));
    menuEdge(B_BUTTON);
    test.report(F("test_lure_station"));
}

} // namespace lure_station_fx_test_detail
