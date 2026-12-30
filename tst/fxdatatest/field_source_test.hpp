#pragma once

#include "beta_area_fixture.hpp"
#include "journey_dialog.hpp"
#include "flag_operand.hpp"
#include "journey_check.hpp"
#include "stack_test.hpp"
#include "src/engine/world/FieldSource.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/lib/ReadData.hpp"
#include "src/save/Journal.hpp"
#include "src/vm/opcodes.hpp"

namespace field_source_fx_test_detail {
using namespace beta_area_fx_test_detail;

uint8_t lureCount(uint8_t id) {
    return item::inventoryCount(player.inventory, item::ItemKind::Lure, id);
}

void addLure(uint8_t id, uint8_t count) {
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, id, count);
}

bool regionLit(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1) {
    for (uint8_t y = y0; y < y1; ++y)
        for (uint8_t x = x0; x < x1; ++x)
            if (Arduboy2Base::sBuffer[(y >> 3) * 128 + x] != 0) return true;
    return false;
}

uint8_t occupiedRecords() {
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < 8; ++slot) {
        StoreRecord record = {};
        if (storeRead(slot, record) && record.id != 255) ++count;
    }
    return count;
}

void prepareWorld() {
    gameState.playerLocation = To1D(12, 4);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::UP);
}

// Real face slot at (12,3), reached by interacting from below.
void beginSource(uint8_t source) {
    static uint8_t fieldSlot[128] = {
        2, 12, 3, 3, static_cast<uint8_t>(EventOpcode::Field), 0,
        static_cast<uint8_t>(EventOpcode::End), 0,
    };
    fieldSlot[5] = source;
    WorldEngine::setInteractionScriptForTest(fieldSlot);
    pressA();
}

void startFieldTest() {
    freshGame();
    FieldSource::reset();
    LureStation::reset();
    pressA();
    setFlagById(gameState, flag_started);
    prepareWorld();
}

using Page = LureStation::Page;

bool keep(uint8_t source) {
    beginSource(source);
    return LureZone::pickerOpen() && pressA() && LureStation::page() == Page::Reveal &&
           pressA() && LureStation::page() == Page::Choice &&
           pressA() && !LureStation::active() && item::heldLure() == LureStation::LURE_NONE;
}

// KEEP first dismisses the joining cue. Its profile owns the next edge
// while the three pre-Trail storage instructions remain queued underneath.
bool dismissKeep() {
    return pressA() && !LureStation::openOverlay() &&
           collectionMenuWorldPage() == CollectionPage::Joined && dialogMenu.peek() &&
           pressA() && !collectionMenuWorldOpen() && dialogMenu.peek() &&
           dismissJourneyPages<pressA>(3);
}

void test_field_source(FxTest &test) {
    const uint8_t sponge = item::lureId(1, 2);
    StoreRecord scratch = {};
    for (uint8_t source = 0; source < 2; ++source) {
        startFieldTest();
        addLure(item::lureId(0, 2), 2);
        beginSource(source);
        JOURNEY_CHECK(LureZone::pickerOpen() && !LureZone::pickerCount());
        pressA();
        JOURNEY_CHECK(!LureStation::active() && !occupiedRecords());
        if (LureZone::pickerOpen()) menuEdge(B_BUTTON);
        JOURNEY_CHECK(!collectionMenuWorldOpen() && !LureZone::pickerOpen());
        addLure(sponge, 2);
        beginSource(source);
        JOURNEY_CHECK(LureZone::pickerCount() == 1 && FxReadCounter::markUpdate());
        JOURNEY_CHECK(pressA() && LureStation::page() == Page::Reveal &&
                      LureStation::activeLure() == sponge &&
                      LureZone::boxOfferCount() == (source ? 3 : 4) &&
                      FxReadCounter::exact(1) && FxReadCounter::markUpdate());
        memset(Arduboy2Base::sBuffer, 0, 1024);
        FxReadCounter::resetFrame();
        LureStation::drawOverlay();
        JOURNEY_CHECK(regionLit(0, 0, 128, 64) && FxReadCounter::exact(0));
        FxReadCounter::resetFrame();
        worldFrame(A_BUTTON, 0);
        JOURNEY_CHECK(LureStation::page() == Page::Reveal && FxReadCounter::exact(0));
        JOURNEY_CHECK(pressA() && LureStation::page() == Page::Choice &&
                      !LureStation::drawAvailable() && !occupiedRecords());
        FxReadCounter::resetFrame();
        menuEdge(UP_BUTTON); // Wrap to the last slot of the packed row.
        JOURNEY_CHECK(FxReadCounter::exact(0) && FxReadCounter::markUpdate());
        uint8_t id = 255;
        uint24_t name = 0;
        JOURNEY_CHECK(LureZone::boxOfferName(LureStation::cursor(), id, name) && id == (source ? 24 : 9));
        menuEdge(RIGHT_BUTTON);
        JOURNEY_CHECK(LureStation::page() == Page::Choice);
        menuEdge(B_BUTTON);
        JOURNEY_CHECK(!LureStation::openOverlay() && !collectionMenuWorldOpen() &&
                      !journalCount() && !occupiedRecords() && lureCount(sponge) == 2 &&
                      item::heldLure() == LureStation::LURE_NONE && gameState.playerLocation == To1D(12,4));

        const uint16_t stackBase = reinterpret_cast<uint16_t>(&stack_fx_test_detail::__bss_end);
        const uint16_t stackTop = stack_fx_test_detail::paintStack();
        const bool committed = keep(source);
        const uint16_t headroom = stack_fx_test_detail::lowWater(stackBase, stackTop) - stackBase;
        JOURNEY_CHECK(headroom >= stack_fx_test_detail::MIN_HEADROOM);
        Serial.print(F("field action headroom="));
        Serial.println(headroom);
        JOURNEY_CHECK(committed && LureStation::page() == Page::Reveal);
        JOURNEY_CHECK(occupiedRecords() == 1 && !player.party[0].occupied() &&
                      lureCount(sponge) == 1 && lureCount(item::lureId(0, 2)) == 2);
        JOURNEY_CHECK(storeRead(0, scratch) && scratch.id == (source ? 7 : 3) &&
                      scratch.exp == levelExpThreshold(4) &&
                      scratch.attackMask == readCreatureMask(scratch.id) && !scratch.hpEncoded &&
                      !(scratch.reserved[0] | scratch.reserved[1] | scratch.reserved[2]));
        JOURNEY_CHECK(dismissKeep());
        JOURNEY_CHECK(occupiedRecords() == 1);
        JOURNEY_CHECK(keep(source) && occupiedRecords() == 2 && !lureCount(sponge));
        JOURNEY_CHECK(dismissKeep());

        startFieldTest();
        addLure(sponge, 1);
        scratch = {};
        scratch.id = 0;
        scratch.exp = 27;
        scratch.attackMask = 2;
        for (uint8_t i = 0; i < 16; ++i) JOURNEY_CHECK(storeWrite(i, scratch));
        JOURNEY_CHECK(keep(source) && dialogMenu.peek() && !LureStation::openOverlay() &&
                      journalCount() == 16 && lureCount(sponge) == 1);
        storeRead(16, scratch);
        JOURNEY_CHECK(scratch.id == 255);
        JOURNEY_CHECK(pressA() && dialogMenu.peek() && pressA() && !dialogMenu.peek() && beta_area_fx_test_detail::runSave() && journalCount() == 0);
        prepareWorld();
        JOURNEY_CHECK(keep(source) && !lureCount(sponge) && storeRead(16, scratch) &&
                      scratch.id == (source ? 7 : 3) && scratch.exp == levelExpThreshold(4));
        JOURNEY_CHECK(dismissKeep());
    }

    // At capacity the refusal must leave the selected stack untouched.
    startFieldTest();
    scratch = {};
    scratch.id = 0;
    scratch.exp = 27;
    scratch.attackMask = 2;
    uint8_t slot = 255;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        JOURNEY_CHECK(storeAdd(scratch, slot));
        if ((i & 15) == 15) JOURNEY_CHECK(beta_area_fx_test_detail::runSave());
    }
    prepareWorld();
    addLure(sponge, 1);
    JOURNEY_CHECK(keep(1) && !LureStation::openOverlay() && dialogMenu.peek() &&
                  !journalCount() && lureCount(sponge) == 1);
}

} // namespace field_source_fx_test_detail
