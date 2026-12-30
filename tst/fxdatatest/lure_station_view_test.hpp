#pragma once
// LS7 device render proof for the lure-station reveal/choice/join overlays.
// Split out of test_lure_station (which must not link the renderer and stays
// far below the sketch flash limit). Compares full 128x64 device framebuffers
// byte-for-byte against expected screens derived from LS4 source art and the
// packed name/text/font assets, and times reveal/join card frames through
// the shared frame_budget_test seam.

#include "fxtest.hpp"
#include "frame_budget_test.hpp"
#include "save_test.hpp"
#include "lure_station_view_expected.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/player/Player.hpp"
#include "src/save/SaveFile.hpp"
#include <string.h>

namespace lure_station_view_test_detail {

inline void paint() {
    memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
    LureStation::drawOverlay();
}

inline bool matchesExpected(const uint8_t *expected) {
    for (uint16_t i = 0; i < sizeof(Arduboy2Base::sBuffer); ++i)
        if (Arduboy2Base::sBuffer[i] != pgm_read_byte(expected + i))
            return false;
    return true;
}

inline bool matchesCard(uint16_t frame) {
    for (uint16_t i=0; i<1024; i+=16) {
        uint8_t chunk[16];
        FX::readDataBytes(fieldPages + (uint24_t(frame)<<10) + i, chunk, sizeof(chunk));
        if (memcmp(chunk, Arduboy2Base::sBuffer+i, sizeof(chunk))) return false;
    }
    return true;
}

inline bool matchesChoice() {
    // Remove just the stock count and SEEN/OWNED marks from the native
    // frame. The first Bell visitor in Trail selects card 476.
    auto *screen = Arduboy2Base::sBuffer;
    screen[112] ^= 36;
    screen[113] ^= 62;
    screen[114] ^= 32;
    for (uint8_t row = 0; row < 3; ++row) {
        uint8_t badge[40];
        FX::readDataBytes(lureDrawLabels + 23u * 128 + (row == 1 ? 40 : 0), badge, 40);
        for (uint8_t x = 0; x < 40; ++x)
            screen[(row+1)*128 + 88+x] ^= badge[x];
    }
    return matchesCard(476);
}

// One full render+display frame of the visible card (full-screen fill, 48px
// front, LS4 cue) timed with the shared 52 fps micros() seam.
inline void timeCardFrame(FxTest &test, const __FlashStringHelper *label) {
    frame_budget_test_detail::FrameBudget budget;
    budget.reset();
    budget.begin();
    LureStation::drawOverlay();
    FX::display(CLEAR_BUFFER);
    budget.end();
    Serial.print(label);
    Serial.print(F(" us="));
    Serial.println(static_cast<unsigned int>(budget.worst));
    test.expectEq(budget.worst <= frame_budget_test_detail::FRAME_BUDGET_US,
                  true, label);
}

inline void run(FxTest &test) {
    save_fx_test_detail::fresh();
    player = Player();
    recordOwned(0); // deliberately mark only the middle visitor
    item::inventoryClear(player.inventory);
    item::setHeldLure(LureStation::LURE_NONE);
    LureStation::reset();
    LureZone::closePicker();
    const uint8_t lure = item::lureId(0, 1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 1);
    LureStation::open(0);
    test.expectEq(LureZone::pickerOpen(), true, F("place list"));
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Reveal),
                  F("reveal page"));
    // Exact reveal step 0 (species 9 front + frame 8 reveal cue, black fill).
    paint();
    test.expectEq(matchesExpected(kExpectedReveal9), true,
                  F("reveal step0 exact framebuffer"));
    timeCardFrame(test, F("reveal card frame <= 19230 us"));

    // Skip: fresh A lands on the three-name Choice screen (no accidental
    // confirm), exact LS6/names layout with no front/cue card.
    LureStation::input(LureZone::PICKER_BTN_A);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Choice),
                  F("skip to choice"));
    paint();
    test.expectEq(matchesChoice(), true,
                  F("skip choice exact framebuffer"));
    // B cancels the session. Selecting again restarts the watch.
    LureStation::input(LureZone::PICKER_BTN_B);
    test.expectEq(LureStation::openOverlay(), false, F("choice B closes"));
    test.expectEq(LureStation::active(), false, F("choice B closes session"));
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    paint();
    test.expectEq(matchesExpected(kExpectedReveal9), true,
                  F("reentry reveal step0 exact framebuffer"));
    // Watched path: one front per 16 idle frames, exact frames each step.
    for (uint8_t i = 0; i < 16; ++i) LureStation::input(0);
    test.expectEq(LureStation::revealStep(), static_cast<uint8_t>(1),
                  F("second front staged"));
    paint();
    test.expectEq(matchesExpected(kExpectedReveal0), true,
                  F("reveal step1 exact framebuffer"));
    for (uint8_t i = 0; i < 16; ++i) LureStation::input(0);
    test.expectEq(LureStation::revealStep(), static_cast<uint8_t>(2),
                  F("third front staged"));
    paint();
    test.expectEq(matchesExpected(kExpectedReveal6), true,
                  F("reveal step2 exact framebuffer"));
    for (uint8_t i = 0; i < 16; ++i) LureStation::input(0);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Choice),
                  F("watched reveal lands on choice"));
    paint();
    test.expectEq(matchesChoice(), true,
                  F("watched choice exact framebuffer"));
    // Third row: select, commit -> joining cue.
    LureStation::input(LureZone::PICKER_BTN_DOWN);
    LureStation::input(LureZone::PICKER_BTN_DOWN);
    LureStation::input(LureZone::PICKER_BTN_A);
    test.expectEq(static_cast<uint8_t>(LureStation::page()),
                  static_cast<uint8_t>(LureStation::Page::Reveal),
                  F("join cue page"));
    test.expectEq(LureStation::active(), false, F("join clears visit"));
    test.expectEq(LureStation::openOverlay(), true, F("join cue open"));
    // Exact joining screen: chosen species 6 front, heart and assignment advice.
    paint();
    test.expectEq(matchesCard(318 + 6), true,
                  F("join exact framebuffer"));
    timeCardFrame(test, F("join card frame <= 19230 us"));
    // Fresh edge dismisses the cue and publishes Stored once.
    LureStation::input(LureZone::PICKER_BTN_A);
    test.expectEq(LureStation::openOverlay(), false, F("join dismissed"));
    test.expectEq(LureStation::takePendingResult(),
                  static_cast<uint8_t>(LureZone::BoxResult::Stored),
                  F("stored published"));
}

} // namespace lure_station_view_test_detail
