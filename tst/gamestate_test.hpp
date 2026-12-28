#pragma once
#include "test.hpp"

#include "../src/GameState.hpp"
#include "../src/macros.hpp"
#include "../src/flags/flag_bit_array.hpp"
#include "../src/save/SaveFile.hpp"

// The saved-flag accessors take the compiler-emitted (byte, mask) pair, so
// this suite drives that API directly. The saved layout itself is unchanged:
// flag n is bit n%8 of byte n/8. The last test crosses bit 7 into the next
// saved byte with a two-byte fixture buffer, because the shipping allocation
// currently fits one byte.
void GameStateFlagTest(TestSuite &t) {
    Test test = Test(__func__);
    GameState gs = GameState();
    for (uint8_t i = 0; i < sizeof(saveState.flags); ++i) {
        saveState.flags[i] = 0;
    }

    // Test initial state - flags should be cleared
    test.assert(gs.getFlag(0, 0x01), false, "bit 0 initially false");
    test.assert(gs.getFlag(0, 0x02), false, "bit 1 initially false");
    test.assert(gs.getFlag(0, 0x80), false, "bit 7 initially false");

    // Test setting flags
    gs.setFlag(0, 0x01);
    test.assert(gs.getFlag(0, 0x01), true, "bit 0 set to true");
    test.assert(gs.getFlag(0, 0x02), false, "bit 1 still false after setting bit 0");

    gs.setFlag(0, 0x80);
    test.assert(gs.getFlag(0, 0x80), true, "bit 7 set to true");
    test.assert(gs.getFlag(0, 0x01), true, "bit 0 still true after setting bit 7");

    // Test clearing flags
    gs.clearFlag(0, 0x01);
    test.assert(gs.getFlag(0, 0x01), false, "bit 0 cleared to false");
    test.assert(gs.getFlag(0, 0x80), true, "bit 7 still true after clearing bit 0");

    gs.clearFlag(0, 0x80);
    test.assert(gs.getFlag(0, 0x80), false, "bit 7 cleared to false");

    t.addTest(test);
}

void GameStateBitManipulationTest(TestSuite &t) {
    Test test = Test(__func__);
    GameState gs = GameState();
    // Fixture buffer: the accessors address the saved byte named by the
    // operand, so bit 7 of byte 0 and bit 0 of byte 1 stay independent.
    uint8_t twoBytes[2] = {0, 0};
    gs.flags = twoBytes;

    // Test setting multiple flags in same byte
    gs.setFlag(0, 0x01);
    gs.setFlag(0, 0x02);
    gs.setFlag(0, 0x04);
    gs.setFlag(0, 0x80);

    test.assert(gs.getFlag(0, 0x01), true, "bit 0 set in multi-flag byte");
    test.assert(gs.getFlag(0, 0x02), true, "bit 1 set in multi-flag byte");
    test.assert(gs.getFlag(0, 0x04), true, "bit 2 set in multi-flag byte");
    test.assert(gs.getFlag(0, 0x08), false, "bit 3 not set in multi-flag byte");
    test.assert(gs.getFlag(0, 0x80), true, "bit 7 set in multi-flag byte");

    // Clear one flag and verify others remain
    gs.clearFlag(0, 0x02);
    test.assert(gs.getFlag(0, 0x01), true, "bit 0 still set after clearing bit 1");
    test.assert(gs.getFlag(0, 0x02), false, "bit 1 cleared");
    test.assert(gs.getFlag(0, 0x04), true, "bit 2 still set after clearing bit 1");
    test.assert(gs.getFlag(0, 0x80), true, "bit 7 still set after clearing bit 1");

    // Crossing bit 7: the next flag is bit 0 of the next saved byte.
    test.assert(gs.getFlag(1, 0x01), false, "bit 7 of byte 0 does not touch byte 1");
    gs.setFlag(1, 0x01);
    test.assert(gs.getFlag(1, 0x01), true, "byte 1 bit 0 set");
    test.assert(gs.getFlag(0, 0x80), true, "byte 0 bit 7 still set");
    test.assert(twoBytes[1], static_cast<uint8_t>(0x01),
                "byte 1 holds only its own bit");
    gs.clearFlag(1, 0x01);
    test.assert(gs.getFlag(1, 0x01), false, "byte 1 bit 0 cleared");
    test.assert(gs.getFlag(0, 0x80), true, "byte 0 bit 7 survives byte 1 clear");

    // Test setting and clearing same flag multiple times
    gs.setFlag(0, 0x40);
    test.assert(gs.getFlag(0, 0x40), true, "mask set first time");
    gs.clearFlag(0, 0x40);
    test.assert(gs.getFlag(0, 0x40), false, "mask cleared first time");
    gs.setFlag(0, 0x40);
    test.assert(gs.getFlag(0, 0x40), true, "mask set second time");
    gs.setFlag(0, 0x40);   // Set again - should remain true
    test.assert(gs.getFlag(0, 0x40), true, "mask still true after double set");

    gs.flags = saveState.flags;
    t.addTest(test);
}

void GameControlFlagTest(TestSuite &t) {
    Test test = Test(__func__);
    GameState gs = GameState();
    test.assert(IS_SET_FLAG(WALKINGFLAG, gs.gameControlFlags), 0, "walking flag shouldn't be set");
    SET_FLAG(WALKINGFLAG, gs.gameControlFlags);
    test.assert(IS_SET_FLAG(WALKINGFLAG, gs.gameControlFlags), 1, "walking flag should be set");
    CLEAR_FLAG(WALKINGFLAG, gs.gameControlFlags);
    test.assert(IS_SET_FLAG(WALKINGFLAG, gs.gameControlFlags), 0, "walking flag shouldn't be set");
}

void GameStateSuite(TestRunner &r) {
    TestSuite t = TestSuite("GameState Suite");
    GameStateFlagTest(t);
    GameStateBitManipulationTest(t);
    GameControlFlagTest(t);
    r.addTestSuite(t);
}
