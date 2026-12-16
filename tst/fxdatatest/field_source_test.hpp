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

// Real packed local face record on chunk 1 (player at 12,4 facing up to
// 12,3): tag 2, x 12, y 3, body length 3, [Field=24, source 0, End], list end.
const uint8_t kFieldSlot[128] = {
    2, 12, 3, 3,
    static_cast<uint8_t>(EventOpcode::Field), 0,
    static_cast<uint8_t>(EventOpcode::End),
    0,
};

uint8_t rngSlot = 2;
uint8_t fixedRng(uint8_t, uint8_t) { return rngSlot; }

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

void triggerField() {
    WorldEngine::setInteractionScriptForTest(kFieldSlot);
    pressA();
}

void test_field_source(FxTest &test) {
    freshGame();
    FieldSource::reset();
    FieldSource::setRngForTest(fixedRng);
    rngSlot = 2;
    pressT(test); // dismiss start cue
    prepareWorld();
    triggerField();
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
    triggerField();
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
    triggerField();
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
    triggerField();
    test.expectEq(FieldSource::outcome(),
                  static_cast<uint8_t>(FieldSource::Stored),
                  F("field retry stores after save"));
    StoreRecord retried = {};
    storeRead(16, retried);
    test.expectEq(retried.id, static_cast<uint8_t>(3), F("field retry species"));
    test.expectEq(retried.exp, levelExpThreshold(4), F("field retry level min"));
}

} // namespace field_source_fx_test_detail
