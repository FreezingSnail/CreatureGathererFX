#pragma once

#include "beta_area_fixture.hpp"
#include "flag_operand.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/lib/FxReadCounter.hpp"

namespace lure_station_fx_test_detail {
using namespace beta_area_fx_test_detail;

// Fixture local face record at the box (9,2): LS1 fixture bytes
// [IfStation(0,phase4,skip1), Stop, Station(0), End] = 8 bytes. The slot read
// is substituted while VM Station/IfStation execution binds in LS6; the
// armed request supplies the decoded terminal `station 0` interaction.
const uint8_t kStationSlot[128] = {
    2, 9, 2, 8,
    28, 0, 4, 1, 4,
    27, 0,
    0,
};

void faceBox() {
    gameState.playerLocation = To1D(BOX_X, BOX_Y + 1);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    face(Direction::UP);
    seedWindow();
}

void armStation(uint8_t site) {
    WorldEngine::setInteractionScriptForTest(kStationSlot);
    EventRequest request = {};
    request.kind = static_cast<uint8_t>(EventRequestKind::Station);
    request.a = site;
    WorldEngine::setInteractionRequestForTest(request);
}

void stationPress(FxTest &test, const __FlashStringHelper *label) {
    armStation(0);
    test.expectEq(pressA(), true, label);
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

    // --- immediate starter path (real cart scripts) -------------------------
    pressT(test); // dismiss start cue
    gameState.playerLocation = To1D(16, 5);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::UP);
    pressT(test); // guide gift
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("gift lure"));
    pressT(test);
    pressT(test);
    gameState.playerLocation = To1D(9, 3);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    face(Direction::UP);
    seedWindow();
    pressT(test); // starter picker
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    test.expectEq(player.party[0].occupied(), true, F("starter immediate"));
    pressT(test);
    pressT(test);

    // --- regular lure from the real plant -----------------------------------
    gameState.playerLocation = To1D(PLOT_X, PLOT_Y + 1);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::UP);
    pressT(test); // plant
    pressT(test); // dismiss growing
    for (uint16_t tick = 0; tick < PlantGameState::GROWTH_STEPS * 2; ++tick)
        plants.tick();
    face(Direction::UP);
    pressT(test); // harvest
    pressT(test); // dismiss lure picked
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("harvest regular lure"));

    // --- place regular lure at isolated fixture station ---------------------
    faceBox();
    armStation(0);
    FxReadCounter::resetFrame();
    setButtons(RIGHT_BUTTON | A_BUTTON, RIGHT_BUTTON);
    WorldEngine::runMap(worldState());
    setButtons(0, 0);
    if (gameState.state == GameState_t::WORLD) seedWindow();
    test.expectEq(gameState.state, GameState_t::WORLD, F("station place world"));
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Place), F("place page"));
    test.expectEq(worldState().motion.step, static_cast<uint8_t>(0),
                  F("opening frame holds direction without moving"));
    test.expectEq(WorldEngine::location(), static_cast<uint16_t>(To1D(BOX_X, BOX_Y + 1)),
                  F("opening frame stays on face"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("place open transition reads"));
    {
        const uint32_t t = micros();
        LureStation::drawOverlay();
        const uint32_t us = static_cast<uint32_t>(micros() - t);
        Serial.print(F("place render us="));
        Serial.println(static_cast<unsigned int>(us));
        test.expectEq(us <= 19230u, true, F("place render within 52 fps"));
    }
    menuEdge(A_BUTTON); // A confirms placement (single valid lure type)
    test.expectEq(LureStation::openOverlay(), false, F("place closes"));
    test.expectEq(LureStation::activeSite(), 0, F("site 0 active"));
    test.expectEq(LureStation::activeLure(), LURE_ITEM, F("regular lure held"));
    test.expectEq(LureStation::boxFrame(), 5, F("baited LS4 frame"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("held stays in total"));
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure,
                                                LURE_ITEM), 0, F("held not spendable"));

    // --- walk, blocked and scripted moves -----------------------------------
    walkT(test, Direction::RIGHT, 2);
    walkT(test, Direction::LEFT, 2);
    test.expectEq(LureStation::activeSteps(), 4, F("four manual steps"));
    face(Direction::UP);
    test.expectEq(walk(Direction::UP, 1), false, F("box blocks movement"));
    test.expectEq(LureStation::activeSteps(), 4, F("blocked step no advance"));
    WorldEngine::queueScriptMove(worldState(), Direction::RIGHT, 1);
    for (uint16_t frame = 0; frame < 64 && WorldEngine::scriptMoveStepsForTest() != 0; ++frame) {
        seedWindow();
        worldFrame(0, 0);
    }
    test.expectEq(WorldEngine::scriptMoveStepsForTest(), 0, F("scripted move done"));
    test.expectEq(LureStation::activeSteps(), 4, F("scripted move no advance"));

    // --- save during visit, inspect bytes and reload ------------------------
    const uint8_t partyId = player.party[0].id;
    test.expectEq(runSave(), true, F("save during visit"));
    SaveFile snap = {};
    test.expectEq(saveFileLoad(snap), true, F("snapshot loads"));
    test.expectEq(snap.stationIdentity, 2, F("offset 8 station identity"));
    test.expectEq(snap.stationProgress, 4, F("offset 9 progress"));
    test.expectEq(snap.lures[LURE_ITEM], 1, F("held lure stays saved total"));
    uint8_t wire[SAVE_SNAPSHOT_BYTES];
    saveFileEncode(snap, 0, wire, SAVE_SNAPSHOT_BYTES);
    test.expectEq(wire[8], 2, F("wire byte 8"));
    test.expectEq(wire[9], 4, F("wire byte 9"));
    LureStation::reset();
    player.inventory.lures[LURE_ITEM] = 0;
    test.expectEq(SaveController::load(), true, F("load visit"));
    test.expectEq(LureStation::activeSite(), 0, F("site restored"));
    test.expectEq(LureStation::activeLure(), LURE_ITEM, F("lure restored"));
    test.expectEq(LureStation::activeSteps(), 4, F("progress restored"));
    test.expectEq(LureStation::boxFrame(), 5, F("baited restored"));
    test.expectEq(item::heldLure(), LURE_ITEM, F("hold cache rebuilt"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("reload keeps raw total"));
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure,
                                                LURE_ITEM), 0, F("restored hold spendable"));
    test.expectEq(player.party[0].id, partyId, F("reload keeps party lead"));
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();

    // --- demo: interactive withdrawal after reload keeps the total ----------
    faceBox();
    stationPress(test, F("status open after reload"));
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Status), F("status page"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("status open transition reads"));
    menuEdge(B_BUTTON);
    test.expectEq(LureStation::openOverlay(), false, F("status B closes"));
    test.expectEq(LureStation::active(), true, F("status B preserves visit"));
    test.expectEq(LureStation::activeSteps(), 4, F("status B keeps progress"));
    faceBox();
    stationPress(test, F("status reopen"));
    menuEdge(A_BUTTON);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::WithdrawConfirm),
                  F("withdraw confirmation page"));
    menuEdge(B_BUTTON);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Status),
                  F("withdraw B returns to status"));
    test.expectEq(LureStation::active(), true, F("withdraw cancel preserves visit"));
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    test.expectEq(LureStation::active(), false, F("confirmed withdraw clears visit"));
    test.expectEq(LureStation::openOverlay(), false, F("withdraw closes overlay"));
    test.expectEq(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE),
                  F("withdraw releases hold"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("withdraw keeps raw total"));
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure,
                                                LURE_ITEM), 1, F("withdraw frees spendable"));
    test.expectEq(runSave(), true, F("save idle after withdraw"));
    SaveFile idle = {};
    test.expectEq(saveFileLoad(idle), true, F("idle snapshot loads"));
    test.expectEq(idle.stationIdentity, 0, F("idle identity zero"));
    test.expectEq(idle.stationProgress, 0, F("idle progress zero"));
    test.expectEq(idle.lures[LURE_ITEM], 1, F("withdraw total persists"));
    test.expectEq(SaveController::load(), true, F("reload idle save"));
    test.expectEq(LureStation::active(), false, F("reload station idle"));
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure,
                                                LURE_ITEM), 1, F("reload keep spendable"));

    // --- re-place and walk to ready, then recruit exactly once --------------
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    faceBox();
    stationPress(test, F("re-place open"));
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Place), F("place page again"));
    menuEdge(A_BUTTON);
    test.expectEq(LureStation::activeSite(), 0, F("re-placed site"));
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure,
                                                LURE_ITEM), 0, F("re-placed hold"));
    walkT(test, Direction::RIGHT, 1);
    walkT(test, Direction::LEFT, 1);
    walkT(test, Direction::LEFT, 1);
    walkT(test, Direction::RIGHT, 1);
    test.expectEq(LureStation::activeSteps(), 4, F("second visit step 4"));
    walkT(test, Direction::RIGHT, 1);
    walkT(test, Direction::LEFT, 1);
    walkT(test, Direction::LEFT, 2);
    walkT(test, Direction::RIGHT, 3);
    walkT(test, Direction::LEFT, 1);
    test.expectEq(LureStation::activeSteps(), 12, F("step 12"));
    test.expectEq(LureStation::boxFrame(), 7, F("ready LS4 frame"));
    test.expectEq(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Ready),
                  F("ready phase"));
    test.expectEq(LureStation::phase(1), static_cast<uint8_t>(LureStation::Phase::Busy),
                  F("second site busy"));

    // --- return to changed box: reveal, skip, offer cache, recruit ----------
    faceBox();
    armStation(0);
    FxReadCounter::resetFrame();
    setButtons(LEFT_BUTTON | A_BUTTON, LEFT_BUTTON);
    WorldEngine::runMap(worldState());
    setButtons(0, 0);
    if (gameState.state == GameState_t::WORLD) seedWindow();
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Reveal), F("reveal page"));
    test.expectEq(worldState().motion.step, static_cast<uint8_t>(0),
                  F("ready opening frame holds direction without moving"));
    test.expectEq(WorldEngine::location(), static_cast<uint16_t>(To1D(BOX_X, BOX_Y + 1)),
                  F("ready opening frame stays on face"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(5),
                  F("slot plus offer cache transition reads"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("offer cache transition declared"));
    uint8_t species0 = 0, species1 = 0, species2 = 0;
    uint24_t name0 = 0, name1 = 0, name2 = 0;
    LureZone::boxOfferName(0, species0, name0);
    LureZone::boxOfferName(1, species1, name1);
    LureZone::boxOfferName(2, species2, name2);
    test.expectEq(species0, 9, F("spirit offer 0"));
    test.expectEq(species1, 0, F("spirit offer 1"));
    test.expectEq(species2, 6, F("spirit offer 2"));
    test.expectEq(name0 != 0 && name1 != 0 && name2 != 0, true, F("names cached"));
    test.expectEq(LureZone::boxOfferLure(), LURE_ITEM, F("cache lure identity"));
    test.expectEq(LureZone::boxOfferGroup(), 1, F("cache group"));
    FxReadCounter::resetFrame();
    worldFrame(0, 0);
    test.expectEq(FxReadCounter::count(), 0, F("reveal frame zero metadata"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("reveal steady update"));
    menuEdge(A_BUTTON); // skip animation and consume the edge
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Choice), F("skip to choice"));
    test.expectEq(FxReadCounter::count(), 0, F("skip zero metadata"));
    test.expectEq(countRecords(), 1, F("skip spends nothing"));
    menuEdge(A_BUTTON); // fresh A selects first offer
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Confirm), F("select needs fresh A"));
    menuEdge(B_BUTTON); // B backs out to choice, no spend
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Choice), F("B backs to choice"));
    test.expectEq(countRecords(), 1, F("cancel stores nothing"));
    menuEdge(A_BUTTON);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Confirm), F("re-select"));
    const uint32_t commitStart = micros();
    menuEdge(A_BUTTON); // separate confirmation recruits once
    const uint32_t commitUs = static_cast<uint32_t>(micros() - commitStart);
    Serial.print(F("commit frame us="));
    Serial.println(static_cast<unsigned int>(commitUs));
    test.expectEq(commitUs <= 19230u, true, F("commit frame within 52 fps"));
    test.expectEq(LureStation::active(), false, F("station cleared after recruit"));
    test.expectEq(LureStation::openOverlay(), false, F("overlay closed"));
    test.expectEq(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE),
                  F("hold released after spend"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 0, F("single lure spent"));
    test.expectEq(countRecords(), 2, F("exactly one recruit stored"));
    StoreRecord recruited = {};
    test.expectEq(storeRead(1, recruited), true, F("regular recruit slot 1"));
    test.expectEq(recruited.id, 9, F("recruit species is offered"));
    test.expectEq(static_cast<uint8_t>(player.party[0].id), partyId, F("starter unchanged"));
    test.expectEq(player.party[1].occupied(), false, F("regular recruit stays in collection"));
    pressT(test); // dismiss chosen page from real global hook

    // --- empty station after recruit, save/reload idle ----------------------
    faceBox();
    stationPress(test, F("empty station no lure"));
    test.expectEq(LureStation::openOverlay(), false, F("no lure leaves overlay closed"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 0, F("empty bag unchanged"));
    test.report(F("test_lure_station"));
}

} // namespace lure_station_fx_test_detail
