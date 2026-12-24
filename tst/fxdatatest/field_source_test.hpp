#pragma once

#include "beta_area_fixture.hpp"
#include "flag_operand.hpp"
#include "journey_check.hpp"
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

void previewField(uint8_t *slot, uint8_t source) {
    slot[5] = source;
    WorldEngine::setInteractionScriptForTest(slot);
    pressA();
}

void triggerField(uint8_t *slot, uint8_t source = 0) {
    previewField(slot, source);
    pressA(); // fresh A accepts the pending roll
}

void triggerFish(uint8_t *slot) { triggerField(slot, 1); }

void test_field_source(FxTest &test) {
    // Real packed local face record on chunk 1 (player at 12,4 facing up to
    // 12,3): tag 2, x 12, y 3, body length 3, [Field=24, source 0, End], list
    // end. Keep the full script slot in static storage and reuse one record
    // across checks to limit stack use during the painted action paths.
    static uint8_t fieldSlot[128] = {
        2, 12, 3, 3,
        static_cast<uint8_t>(EventOpcode::Field), 0,
        static_cast<uint8_t>(EventOpcode::End),
        0,
    };
    StoreRecord scratch = {};
    freshGame();
    FieldSource::reset();
    FieldSource::setRngForTest(fixedRng);
    rngSlot = 2;
    rngCalls = 0;
    pressT(test); // dismiss start cue
    prepareWorld();
    previewField(fieldSlot, 0);
    JOURNEY_CHECK(FieldSource::outcome() == FieldSource::Preview &&
                  occupiedRecords() == 0 && FxReadCounter::count() == 3 &&
                  FxReadCounter::markUpdate()); // fossil preview
    memset(Arduboy2Base::sBuffer, 0, 1024);
    FxReadCounter::resetFrame();
    FieldSource::drawOverlay();
    JOURNEY_CHECK(FieldSource::previewSpecies() == 15 &&
                  regionLit(0, 0, 128, 8) && regionLit(2, 16, 50, 64) &&
                  regionLit(55, 48, 100, 56) && FxReadCounter::count() == 0); // preview pixels
    worldFrame(A_BUTTON, 0); // held input is not confirmation
    JOURNEY_CHECK(FieldSource::outcome() == FieldSource::Preview &&
                  occupiedRecords() == 0); // hold preview
    pressA();
    JOURNEY_CHECK((FieldSource::outcome()) == static_cast<uint8_t>(FieldSource::Stored)); // field fossil stores
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(1)); // field transition reads exact
    JOURNEY_CHECK(FxReadCounter::markUpdate()); // field transition update zero
    JOURNEY_CHECK(FxReadCounter::renderExact(0)); // field transition render zero
    JOURNEY_CHECK(storeRead(0, scratch)); // field record readable
    JOURNEY_CHECK((rngCalls) == static_cast<uint8_t>(1)); // no reroll
    JOURNEY_CHECK((scratch.id) == static_cast<uint8_t>(15)); // field species roll
    JOURNEY_CHECK((scratch.exp) == levelExpThreshold(4)); // field level min clamp
    JOURNEY_CHECK((scratch.attackMask) == readCreatureMask(15)); // field attack mask
    JOURNEY_CHECK((scratch.hpEncoded) == static_cast<uint8_t>(0)); // field full hp
    JOURNEY_CHECK((scratch.reserved[0] | scratch.reserved[1] | scratch.reserved[2]) == static_cast<uint8_t>(0)); // field reserved zero
    JOURNEY_CHECK(!(player.party[0].occupied())); // field party untouched
    JOURNEY_CHECK((occupiedRecords()) == static_cast<uint8_t>(1)); // field one record

    // Fresh B while the outcome page is open cannot open the root menu or
    // dismiss/re-trigger the field source.
    FxReadCounter::resetFrame();
    worldFrame(0, B_BUTTON);
    JOURNEY_CHECK(!(collectionMenuWorldOpen())); // field B cannot open root menu
    JOURNEY_CHECK(FieldSource::dialogOpen()); // field B keeps outcome page
    JOURNEY_CHECK((occupiedRecords()) == static_cast<uint8_t>(1)); // field B stores nothing
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(0)); // field B blocked frame zero reads

    // Outcome page render draws its fixed two-line bitmap page without FX
    // metadata reads.
    memset(Arduboy2Base::sBuffer, 0, 1024);
    FxReadCounter::resetFrame();
    FieldSource::drawOverlay();
    JOURNEY_CHECK(regionLit(0, 22, 72, 42)); // field outcome page pixels
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(0)); // field page draw zero reads
    JOURNEY_CHECK(FxReadCounter::markUpdate()); // field page draw update zero
    JOURNEY_CHECK(FxReadCounter::renderExact(0)); // field page draw render zero

    // Frozen page: held input/no fresh A reads nothing and never stores again.
    const uint16_t location = WorldEngine::location();
    FxReadCounter::resetFrame();
    worldFrame(RIGHT_BUTTON, 0);
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(0)); // field frozen frame zero reads
    JOURNEY_CHECK((WorldEngine::location()) == location); // field frozen no walk
    JOURNEY_CHECK((FieldSource::outcome()) == static_cast<uint8_t>(FieldSource::Stored)); // field page stays open
    JOURNEY_CHECK((occupiedRecords()) == static_cast<uint8_t>(1)); // field frozen stores nothing
    pressT(test); // fresh A dismisses only
    JOURNEY_CHECK(!(FieldSource::dialogOpen())); // field fresh A dismisses
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(0)); // field dismiss frame zero reads
    JOURNEY_CHECK((occupiedRecords()) == static_cast<uint8_t>(1)); // field dismiss stores nothing

    // Next fresh A repeats the source into stable slot 1; paint the free
    // stack around the real action/dispatch path and keep the 219 B reserve.
    prepareWorld();
    const uint16_t stackBase =
        reinterpret_cast<uint16_t>(&stack_fx_test_detail::__bss_end);
    const uint16_t stackTop = stack_fx_test_detail::paintStack();
    triggerField(fieldSlot);
    const uint16_t headroom =
        stack_fx_test_detail::lowWater(stackBase, stackTop) - stackBase;
    JOURNEY_CHECK(headroom >= stack_fx_test_detail::MIN_HEADROOM); // field action stack reserve
    Serial.print(F("field action headroom="));
    Serial.println(headroom);
    JOURNEY_CHECK((FieldSource::outcome()) == static_cast<uint8_t>(FieldSource::Stored)); // field repeat stores
    JOURNEY_CHECK((occupiedRecords()) == static_cast<uint8_t>(2)); // field repeat adds slot
    storeRead(1, scratch);
    JOURNEY_CHECK((scratch.id) == static_cast<uint8_t>(15)); // field repeat species
    FieldSource::dismiss();

    // JournalBlocked: 16 pending writes refuse with the save/retry page and
    // no partial state; SAVE then retry stores once.
    freshGame();
    FieldSource::reset();
    rngSlot = 0;
    FieldSource::setRngForTest(fixedRng);
    pressT(test);
    prepareWorld();
    scratch = {};
    scratch.id = 0;
    scratch.exp = 27;
    scratch.attackMask = 2;
    for (uint8_t i = 0; i < 16; ++i)
        JOURNEY_CHECK(storeWrite(i, scratch)); // field pending filler
    triggerField(fieldSlot);
    JOURNEY_CHECK((FieldSource::outcome()) == static_cast<uint8_t>(FieldSource::JournalBlocked)); // field journal refusal page
    JOURNEY_CHECK((journalCount()) == static_cast<uint16_t>(16)); // field journal refusal writes nothing
    storeRead(16, scratch);
    JOURNEY_CHECK((scratch.id) == static_cast<uint8_t>(255)); // field journal refusal no record
    JOURNEY_CHECK(beta_area_fx_test_detail::runSave()); // field save drains journal
    pressT(test);
    prepareWorld();
    triggerField(fieldSlot);
    JOURNEY_CHECK((FieldSource::outcome()) == static_cast<uint8_t>(FieldSource::Stored)); // field retry stores after save
    storeRead(16, scratch);
    JOURNEY_CHECK((scratch.id) == static_cast<uint8_t>(3)); // field retry species
    JOURNEY_CHECK((scratch.exp) == levelExpThreshold(4)); // field retry level min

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
    previewField(fieldSlot, 1);
    JOURNEY_CHECK(FieldSource::outcome() == FieldSource::Preview &&
                  FieldSource::previewSpecies() == 18 && rngCalls == 1 &&
                  FxReadCounter::count() == 3 &&
                  FxReadCounter::markUpdate()); // fish preview
    FxReadCounter::resetFrame();
    worldFrame(0, B_BUTTON);
    JOURNEY_CHECK(!FieldSource::dialogOpen() && !collectionMenuWorldOpen() &&
                  occupiedRecords() == 0 && journalCount() == 0 && rngCalls == 1 &&
                  lureCount(item::lureId(1, 2)) == 1 && FxReadCounter::count() == 0); // fish decline
    rngCalls = 0;
    prepareWorld();
    const uint16_t fishStackBase =
        reinterpret_cast<uint16_t>(&stack_fx_test_detail::__bss_end);
    const uint16_t fishStackTop = stack_fx_test_detail::paintStack();
    triggerFish(fieldSlot);
    const uint16_t fishHeadroom =
        stack_fx_test_detail::lowWater(fishStackBase, fishStackTop) -
        fishStackBase;
    JOURNEY_CHECK(fishHeadroom >= stack_fx_test_detail::MIN_HEADROOM); // fish stack
    Serial.print(F("fish headroom="));
    Serial.println(fishHeadroom);
    JOURNEY_CHECK((FieldSource::outcome()) == static_cast<uint8_t>(FieldSource::Stored)); // f t2 st
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(1)); // f reads
    JOURNEY_CHECK(FxReadCounter::markUpdate()); // f up0
    JOURNEY_CHECK(FxReadCounter::renderExact(0)); // f draw0
    JOURNEY_CHECK((rngCalls) == static_cast<uint8_t>(1)); // f rng1
    JOURNEY_CHECK((lureCount(item::lureId(1, 2))) == static_cast<uint8_t>(0)); // f t2 use
    JOURNEY_CHECK((lureCount(item::lureId(1, 1))) == static_cast<uint8_t>(1)); // f keep t1
    JOURNEY_CHECK((lureCount(item::lureId(1, 0))) == static_cast<uint8_t>(1)); // f keep t0
    JOURNEY_CHECK((lureCount(item::lureId(0, 2))) == static_cast<uint8_t>(5)); // f oth ign
    JOURNEY_CHECK(storeRead(0, scratch)); // f rec rd
    JOURNEY_CHECK((scratch.id) == static_cast<uint8_t>(18)); // f t2 sp
    JOURNEY_CHECK((scratch.exp) == levelExpThreshold(4)); // f min4
    JOURNEY_CHECK((scratch.attackMask) == readCreatureMask(18)); // f mask
    JOURNEY_CHECK((scratch.hpEncoded) == static_cast<uint8_t>(0)); // f hp0
    JOURNEY_CHECK(!(player.party[0].occupied())); // f party

    // Outcome page draws fixed pixels with zero reads; frozen frame zero
    // reads/no walk; fresh A dismisses only.
    memset(Arduboy2Base::sBuffer, 0, 1024);
    FxReadCounter::resetFrame();
    FieldSource::drawOverlay();
    JOURNEY_CHECK(regionLit(0, 22, 72, 42)); // f page px
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(0)); // f page rd0
    const uint16_t fishLoc = WorldEngine::location();
    FxReadCounter::resetFrame();
    worldFrame(RIGHT_BUTTON, 0);
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(0)); // f frz rd0
    JOURNEY_CHECK((WorldEngine::location()) == fishLoc); // f frz walk
    JOURNEY_CHECK((occupiedRecords()) == static_cast<uint8_t>(1)); // f frz st0
    pressT(test);
    JOURNEY_CHECK(!(FieldSource::dialogOpen())); // f A dis
    JOURNEY_CHECK((occupiedRecords()) == static_cast<uint8_t>(1)); // f dis st0

    // Next tier (tier1 row, clamps to max with high party), then tier0.
    player.party[0].id = 0;
    player.party[0].level = 10;
    rngCalls = 0;
    prepareWorld();
    triggerFish(fieldSlot);
    JOURNEY_CHECK((FieldSource::outcome()) == static_cast<uint8_t>(FieldSource::Stored)); // f t1 st
    JOURNEY_CHECK((lureCount(item::lureId(1, 1))) == static_cast<uint8_t>(0)); // f t1 use
    JOURNEY_CHECK((lureCount(item::lureId(1, 0))) == static_cast<uint8_t>(1)); // f keep t0
    JOURNEY_CHECK(storeRead(1, scratch)); // f t1 rd
    JOURNEY_CHECK((scratch.id) == static_cast<uint8_t>(17)); // f t1 sp
    JOURNEY_CHECK((scratch.exp) == levelExpThreshold(6)); // f max6
    FieldSource::dismiss();
    rngSlot = 9;
    rngCalls = 0;
    prepareWorld();
    triggerFish(fieldSlot);
    JOURNEY_CHECK((FieldSource::outcome()) == static_cast<uint8_t>(FieldSource::Stored)); // f t0 st
    JOURNEY_CHECK((lureCount(item::lureId(1, 0))) == static_cast<uint8_t>(0)); // f t0 use
    JOURNEY_CHECK(storeRead(2, scratch)); // f t0 rd
    JOURNEY_CHECK((scratch.id) == static_cast<uint8_t>(18)); // f t0 sp9
    JOURNEY_CHECK((rngCalls) == static_cast<uint8_t>(1)); // f t0 rng1
    FieldSource::dismiss();

    // Missing water lure: need-lure page, no RNG/store, distinct fixed page
    // region and frozen/dismissed zero reads.
    rngCalls = 0;
    prepareWorld();
    previewField(fieldSlot, 1);
    JOURNEY_CHECK((FieldSource::outcome()) == static_cast<uint8_t>(FieldSource::NeedLure)); // f need pg
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(2)); // f need rd
    JOURNEY_CHECK((rngCalls) == static_cast<uint8_t>(0)); // f need rng0
    JOURNEY_CHECK((occupiedRecords()) == static_cast<uint8_t>(3)); // f need st0
    memset(Arduboy2Base::sBuffer, 0, 1024);
    FxReadCounter::resetFrame();
    FieldSource::drawOverlay();
    JOURNEY_CHECK(regionLit(0, 22, 96, 42)); // f need px
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(0)); // f need dr0
    FxReadCounter::resetFrame();
    worldFrame(0, 0);
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(0)); // f need frz0
    pressT(test);
    JOURNEY_CHECK(!(FieldSource::dialogOpen())); // f need dis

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
        JOURNEY_CHECK(storeWrite(i, fill2)); // f pend wr
    triggerFish(fieldSlot);
    JOURNEY_CHECK((FieldSource::outcome()) == static_cast<uint8_t>(FieldSource::JournalBlocked)); // f jrnl pg
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(1)); // f jrnl rd
    JOURNEY_CHECK((journalCount()) == static_cast<uint16_t>(16)); // f jrnl wr0
    JOURNEY_CHECK((lureCount(item::lureId(1, 2))) == static_cast<uint8_t>(1)); // f jrnl t2
    JOURNEY_CHECK((lureCount(item::lureId(1, 1))) == static_cast<uint8_t>(2)); // f jrnl t1
    JOURNEY_CHECK((lureCount(item::lureId(1, 0))) == static_cast<uint8_t>(1)); // f jrnl t0
    memset(Arduboy2Base::sBuffer, 0, 1024);
    FxReadCounter::resetFrame();
    FieldSource::drawOverlay();
    JOURNEY_CHECK(regionLit(0, 22, 96, 42)); // f retry px
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(0)); // f retry rd0
    JOURNEY_CHECK(beta_area_fx_test_detail::runSave()); // f save jrnl
    pressT(test); // dismisses refusal page
    prepareWorld();
    triggerFish(fieldSlot);
    JOURNEY_CHECK((FieldSource::outcome()) == static_cast<uint8_t>(FieldSource::Stored)); // f retry st
    JOURNEY_CHECK((lureCount(item::lureId(1, 2))) == static_cast<uint8_t>(0)); // f retry use
    JOURNEY_CHECK((lureCount(item::lureId(1, 1))) == static_cast<uint8_t>(2)); // f retry t1
    JOURNEY_CHECK(storeRead(16, scratch)); // f retry rd
    JOURNEY_CHECK((scratch.id) == static_cast<uint8_t>(18)); // f retry sp
    JOURNEY_CHECK((scratch.exp) == levelExpThreshold(4)); // f retry min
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
    JOURNEY_CHECK(!(storeAdd(fullFill, overflowSlot))); // f full cap
    triggerFish(fieldSlot);
    JOURNEY_CHECK((FieldSource::outcome()) == static_cast<uint8_t>(FieldSource::CollectionFull)); // f full pg
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(1)); // f full rd
    JOURNEY_CHECK((lureCount(item::lureId(1, 2))) == static_cast<uint8_t>(2)); // f full t2
    JOURNEY_CHECK((lureCount(item::lureId(1, 1))) == static_cast<uint8_t>(1)); // f full t1
    JOURNEY_CHECK((lureCount(item::lureId(1, 0))) == static_cast<uint8_t>(2)); // f full t0
    JOURNEY_CHECK((journalCount()) == static_cast<uint16_t>(0)); // f full wr0
    memset(Arduboy2Base::sBuffer, 0, 1024);
    FxReadCounter::resetFrame();
    FieldSource::drawOverlay();
    JOURNEY_CHECK(regionLit(0, 22, 96, 42)); // f full px
    JOURNEY_CHECK((FxReadCounter::count()) == static_cast<uint8_t>(0)); // f full dr0
    JOURNEY_CHECK(FieldSource::dialogOpen()); // f full open
}

} // namespace field_source_fx_test_detail
