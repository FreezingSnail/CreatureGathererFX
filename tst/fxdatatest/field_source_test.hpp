#pragma once

#include "beta_area_fixture.hpp"
#include "flag_operand.hpp"
#include "stack_test.hpp"
#include "src/engine/world/FieldSource.hpp"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/lib/ReadData.hpp"
#include "src/save/Journal.hpp"
#include "src/vm/opcodes.hpp"

namespace field_source_fx_test_detail {
using namespace beta_area_fx_test_detail;

uint8_t rngSlot = 2;
uint8_t rngCalls = 0;
uint8_t fixedRng(uint8_t, uint8_t) {
    ++rngCalls;
    return rngSlot;
}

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

void triggerField(uint8_t *slot, uint8_t source = 0) {
    slot[5] = source;
    WorldEngine::setInteractionScriptForTest(slot);
    pressA();
}

void triggerFish(uint8_t *slot) { triggerField(slot, 1); }

void test_field_source(FxTest &test) {
    // Real packed local face record on chunk 1 (player at 12,4 facing up to
    // 12,3): tag 2, x 12, y 3, body length 3, [Field=24, source 0, End], list
    // end. Kept in the test frame rather than static RAM so the audio-enabled
    // profile stays within the 2160 B static budget; the painted stack top
    // moves with the frame so the measured headroom is unchanged.
    uint8_t fieldSlot[128] = {
        2, 12, 3, 3,
        static_cast<uint8_t>(EventOpcode::Field), 0,
        static_cast<uint8_t>(EventOpcode::End),
        0,
    };
    freshGame();
    FieldSource::reset();
    FieldSource::setRngForTest(fixedRng);
    rngSlot = 2;
    pressT(test); // dismiss start cue
    prepareWorld();
    triggerField(fieldSlot);
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::Stored),
                  F("field fossil stores"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(4),
                  F("field transition reads exact"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("field transition update zero"));
    test.expectEq(FxReadCounter::renderExact(0), true,
                  F("field transition render zero"));
    StoreRecord stored = {};
    test.expectEq(storeRead(0, stored), true, F("field record readable"));
    test.expectEq(stored.id, static_cast<uint8_t>(15), F("field species roll"));
    test.expectEq(stored.exp, levelExpThreshold(4), F("field level min clamp"));
    test.expectEq(stored.attackMask, readCreatureMask(15), F("field attack mask"));
    test.expectEq(stored.hpEncoded, static_cast<uint8_t>(0), F("field full hp"));
    test.expectEq(stored.reserved[0] | stored.reserved[1] | stored.reserved[2],
                  static_cast<uint8_t>(0), F("field reserved zero"));
    test.expectEq(player.party[0].occupied(), false, F("field party untouched"));
    test.expectEq(occupiedRecords(), static_cast<uint8_t>(1), F("field one record"));

    // Fresh B while the outcome page is open cannot open the root menu or
    // dismiss/re-trigger the field source.
    FxReadCounter::resetFrame();
    worldFrame(0, B_BUTTON);
    test.expectEq(collectionMenuWorldOpen(), false,
                  F("field B cannot open root menu"));
    test.expectEq(FieldSource::dialogOpen(), true,
                  F("field B keeps outcome page"));
    test.expectEq(occupiedRecords(), static_cast<uint8_t>(1),
                  F("field B stores nothing"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("field B blocked frame zero reads"));

    // Outcome page render draws its fixed two-line bitmap page without FX
    // metadata reads.
    memset(Arduboy2Base::sBuffer, 0, 1024);
    FxReadCounter::resetFrame();
    FieldSource::drawOverlay();
    test.expectEq(regionLit(0, 22, 72, 42), true, F("field outcome page pixels"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("field page draw zero reads"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("field page draw update zero"));
    test.expectEq(FxReadCounter::renderExact(0), true, F("field page draw render zero"));

    // Frozen page: held input/no fresh A reads nothing and never stores again.
    const uint16_t location = WorldEngine::location();
    FxReadCounter::resetFrame();
    worldFrame(RIGHT_BUTTON, 0);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("field frozen frame zero reads"));
    test.expectEq(WorldEngine::location(), location, F("field frozen no walk"));
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::Stored),
                  F("field page stays open"));
    test.expectEq(occupiedRecords(), static_cast<uint8_t>(1),
                  F("field frozen stores nothing"));
    pressT(test); // fresh A dismisses only
    test.expectEq(FieldSource::dialogOpen(), false, F("field fresh A dismisses"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("field dismiss frame zero reads"));
    test.expectEq(occupiedRecords(), static_cast<uint8_t>(1),
                  F("field dismiss stores nothing"));

    // Next fresh A repeats the source into stable slot 1; paint the free
    // stack around the real action/dispatch path and keep the 219 B reserve.
    prepareWorld();
    const uint16_t stackBase =
        reinterpret_cast<uint16_t>(&stack_fx_test_detail::__bss_end);
    const uint16_t stackTop = stack_fx_test_detail::paintStack();
    triggerField(fieldSlot);
    const uint16_t headroom =
        stack_fx_test_detail::lowWater(stackBase, stackTop) - stackBase;
    test.expectEq(headroom >= stack_fx_test_detail::MIN_HEADROOM, true,
                  F("field action stack reserve"));
    Serial.print(F("field action headroom="));
    Serial.println(headroom);
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::Stored),
                  F("field repeat stores"));
    test.expectEq(occupiedRecords(), static_cast<uint8_t>(2),
                  F("field repeat adds slot"));
    StoreRecord second = {};
    storeRead(1, second);
    test.expectEq(second.id, static_cast<uint8_t>(15), F("field repeat species"));
    FieldSource::dismiss();

    // JournalBlocked: 16 pending writes refuse with the save/retry page and
    // no partial state; SAVE then retry stores once.
    freshGame();
    FieldSource::reset();
    rngSlot = 0;
    FieldSource::setRngForTest(fixedRng);
    pressT(test);
    prepareWorld();
    StoreRecord filler = {};
    filler.id = 0;
    filler.exp = 27;
    filler.attackMask = 2;
    for (uint8_t i = 0; i < 16; ++i)
        test.expectEq(storeWrite(i, filler), true, F("field pending filler"));
    triggerField(fieldSlot);
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::JournalBlocked),
                  F("field journal refusal page"));
    test.expectEq(journalCount(), static_cast<uint16_t>(16),
                  F("field journal refusal writes nothing"));
    StoreRecord empty = {};
    storeRead(16, empty);
    test.expectEq(empty.id, static_cast<uint8_t>(255),
                  F("field journal refusal no record"));
    test.expectEq(beta_area_fx_test_detail::runSave(), true, F("field save drains journal"));
    pressT(test);
    prepareWorld();
    triggerField(fieldSlot);
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::Stored),
                  F("field retry stores after save"));
    StoreRecord retried = {};
    storeRead(16, retried);
    test.expectEq(retried.id, static_cast<uint8_t>(3), F("field retry species"));
    test.expectEq(retried.exp, levelExpThreshold(4), F("field retry level min"));

    // FF-3 fishing: tiers 0..2, highest-tier water lure selection, exact
    // consume, bounded roll, frozen/dismissed zero reads, and stack paint.
    freshGame();
    FieldSource::reset();
    FieldSource::setRngForTest(fixedRng);
    rngSlot = 1;
    rngCalls = 0;
    pressT(test);
    prepareWorld();
    addLure(item::lureId(1, 0), 1);
    addLure(item::lureId(1, 1), 1);
    addLure(item::lureId(1, 2), 1);
    addLure(item::lureId(0, 2), 5); // non-water stack ignored
    const uint16_t fishStackBase =
        reinterpret_cast<uint16_t>(&stack_fx_test_detail::__bss_end);
    const uint16_t fishStackTop = stack_fx_test_detail::paintStack();
    triggerFish(fieldSlot);
    const uint16_t fishHeadroom =
        stack_fx_test_detail::lowWater(fishStackBase, fishStackTop) -
        fishStackBase;
    test.expectEq(fishHeadroom >= stack_fx_test_detail::MIN_HEADROOM, true,
                  F("fish stack"));
    Serial.print(F("fish headroom="));
    Serial.println(fishHeadroom);
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::Stored),
                  F("f t2 st"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(4),
                  F("f reads"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("f up0"));
    test.expectEq(FxReadCounter::renderExact(0), true,
                  F("f draw0"));
    test.expectEq(rngCalls, static_cast<uint8_t>(1), F("f rng1"));
    test.expectEq(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(0),
                  F("f t2 use"));
    test.expectEq(lureCount(item::lureId(1, 1)), static_cast<uint8_t>(1),
                  F("f keep t1"));
    test.expectEq(lureCount(item::lureId(1, 0)), static_cast<uint8_t>(1),
                  F("f keep t0"));
    test.expectEq(lureCount(item::lureId(0, 2)), static_cast<uint8_t>(5),
                  F("f oth ign"));
    StoreRecord fishRec = {};
    test.expectEq(storeRead(0, fishRec), true, F("f rec rd"));
    test.expectEq(fishRec.id, static_cast<uint8_t>(18),
                  F("f t2 sp"));
    test.expectEq(fishRec.exp, levelExpThreshold(4),
                  F("f min4"));
    test.expectEq(fishRec.attackMask, readCreatureMask(18),
                  F("f mask"));
    test.expectEq(fishRec.hpEncoded, static_cast<uint8_t>(0),
                  F("f hp0"));
    test.expectEq(player.party[0].occupied(), false,
                  F("f party"));

    // Outcome page draws fixed pixels with zero reads; frozen frame zero
    // reads/no walk; fresh A dismisses only.
    memset(Arduboy2Base::sBuffer, 0, 1024);
    FxReadCounter::resetFrame();
    FieldSource::drawOverlay();
    test.expectEq(regionLit(0, 22, 72, 42), true, F("f page px"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("f page rd0"));
    const uint16_t fishLoc = WorldEngine::location();
    FxReadCounter::resetFrame();
    worldFrame(RIGHT_BUTTON, 0);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("f frz rd0"));
    test.expectEq(WorldEngine::location(), fishLoc,
                  F("f frz walk"));
    test.expectEq(occupiedRecords(), static_cast<uint8_t>(1),
                  F("f frz st0"));
    pressT(test);
    test.expectEq(FieldSource::dialogOpen(), false,
                  F("f A dis"));
    test.expectEq(occupiedRecords(), static_cast<uint8_t>(1),
                  F("f dis st0"));

    // Next tier (tier1 row, clamps to max with high party), then tier0.
    player.party[0].id = 0;
    player.party[0].level = 10;
    rngCalls = 0;
    prepareWorld();
    triggerFish(fieldSlot);
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::Stored),
                  F("f t1 st"));
    test.expectEq(lureCount(item::lureId(1, 1)), static_cast<uint8_t>(0),
                  F("f t1 use"));
    test.expectEq(lureCount(item::lureId(1, 0)), static_cast<uint8_t>(1),
                  F("f keep t0"));
    test.expectEq(storeRead(1, fishRec), true, F("f t1 rd"));
    test.expectEq(fishRec.id, static_cast<uint8_t>(17),
                  F("f t1 sp"));
    test.expectEq(fishRec.exp, levelExpThreshold(6),
                  F("f max6"));
    FieldSource::dismiss();
    rngSlot = 9;
    rngCalls = 0;
    prepareWorld();
    triggerFish(fieldSlot);
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::Stored),
                  F("f t0 st"));
    test.expectEq(lureCount(item::lureId(1, 0)), static_cast<uint8_t>(0),
                  F("f t0 use"));
    test.expectEq(storeRead(2, fishRec), true, F("f t0 rd"));
    test.expectEq(fishRec.id, static_cast<uint8_t>(18),
                  F("f t0 sp9"));
    test.expectEq(rngCalls, static_cast<uint8_t>(1),
                  F("f t0 rng1"));
    FieldSource::dismiss();

    // Missing water lure: need-lure page, no RNG/store, distinct fixed page
    // region and frozen/dismissed zero reads.
    rngCalls = 0;
    prepareWorld();
    triggerFish(fieldSlot);
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::NeedLure),
                  F("f need pg"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(2),
                  F("f need rd"));
    test.expectEq(rngCalls, static_cast<uint8_t>(0),
                  F("f need rng0"));
    test.expectEq(occupiedRecords(), static_cast<uint8_t>(3),
                  F("f need st0"));
    memset(Arduboy2Base::sBuffer, 0, 1024);
    FxReadCounter::resetFrame();
    FieldSource::drawOverlay();
    test.expectEq(regionLit(0, 22, 96, 42), true,
                  F("f need px"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("f need dr0"));
    FxReadCounter::resetFrame();
    worldFrame(0, 0);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("f need frz0"));
    pressT(test);
    test.expectEq(FieldSource::dialogOpen(), false,
                  F("f need dis"));

    // JournalBlocked fish refusal: exact lure restored, page draws, SAVE
    // drains journal then retry stores and consumes exactly one lure.
    freshGame();
    FieldSource::reset();
    FieldSource::setRngForTest(fixedRng);
    rngSlot = 1;
    rngCalls = 0;
    pressT(test);
    prepareWorld();
    addLure(item::lureId(1, 0), 1);
    addLure(item::lureId(1, 1), 2);
    addLure(item::lureId(1, 2), 1);
    StoreRecord fill2 = {};
    fill2.id = 0;
    fill2.exp = 27;
    fill2.attackMask = 2;
    for (uint8_t i = 0; i < 16; ++i)
        test.expectEq(storeWrite(i, fill2), true, F("f pend wr"));
    triggerFish(fieldSlot);
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::JournalBlocked),
                  F("f jrnl pg"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(4),
                  F("f jrnl rd"));
    test.expectEq(journalCount(), static_cast<uint16_t>(16),
                  F("f jrnl wr0"));
    test.expectEq(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(1),
                  F("f jrnl t2"));
    test.expectEq(lureCount(item::lureId(1, 1)), static_cast<uint8_t>(2),
                  F("f jrnl t1"));
    test.expectEq(lureCount(item::lureId(1, 0)), static_cast<uint8_t>(1),
                  F("f jrnl t0"));
    memset(Arduboy2Base::sBuffer, 0, 1024);
    FxReadCounter::resetFrame();
    FieldSource::drawOverlay();
    test.expectEq(regionLit(0, 22, 96, 42), true,
                  F("f retry px"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("f retry rd0"));
    test.expectEq(beta_area_fx_test_detail::runSave(), true,
                  F("f save jrnl"));
    pressT(test); // dismisses refusal page
    prepareWorld();
    triggerFish(fieldSlot);
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::Stored),
                  F("f retry st"));
    test.expectEq(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(0),
                  F("f retry use"));
    test.expectEq(lureCount(item::lureId(1, 1)), static_cast<uint8_t>(2),
                  F("f retry t1"));
    test.expectEq(storeRead(16, fishRec), true,
                  F("f retry rd"));
    test.expectEq(fishRec.id, static_cast<uint8_t>(18),
                  F("f retry sp"));
    test.expectEq(fishRec.exp, levelExpThreshold(4),
                  F("f retry min"));
    FieldSource::dismiss();

    // CollectionFull fish refusal: 128 occupied slots, exact lure restored,
    // full page draws without reads, collection and bag unchanged.
    freshGame();
    FieldSource::reset();
    FieldSource::setRngForTest(fixedRng);
    rngSlot = 1;
    pressT(test);
    prepareWorld();
    addLure(item::lureId(1, 0), 2);
    addLure(item::lureId(1, 1), 1);
    addLure(item::lureId(1, 2), 2);
    StoreRecord fullFill = {};
    fullFill.id = 0;
    fullFill.exp = 27;
    fullFill.attackMask = 2;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        uint8_t slot = 255;
        storeAdd(fullFill, slot);
        if ((i & 15) == 15) beta_area_fx_test_detail::runSave();
    }
    uint8_t overflowSlot = 255;
    test.expectEq(storeAdd(fullFill, overflowSlot), false,
                  F("f full cap"));
    triggerFish(fieldSlot);
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::CollectionFull),
                  F("f full pg"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(4),
                  F("f full rd"));
    test.expectEq(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(2),
                  F("f full t2"));
    test.expectEq(lureCount(item::lureId(1, 1)), static_cast<uint8_t>(1),
                  F("f full t1"));
    test.expectEq(lureCount(item::lureId(1, 0)), static_cast<uint8_t>(2),
                  F("f full t0"));
    test.expectEq(journalCount(), static_cast<uint16_t>(0),
                  F("f full wr0"));
    memset(Arduboy2Base::sBuffer, 0, 1024);
    FxReadCounter::resetFrame();
    FieldSource::drawOverlay();
    test.expectEq(regionLit(0, 22, 96, 42), true,
                  F("f full px"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("f full dr0"));
    test.expectEq(FieldSource::dialogOpen(), true,
                  F("f full open"));
}

} // namespace field_source_fx_test_detail
