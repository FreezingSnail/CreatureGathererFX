#pragma once

#include <stdint.h>
#include <cstring>

#include "test.hpp"
#include "../src/common.hpp"
#include "../src/engine/PpGlyph.hpp"
#include "../src/save/Compaction.hpp"
#include "../src/save/FlashBackend.hpp"
#include "../src/save/SaveController.hpp"
#include "../src/lib/MoveIds.hpp"
#include "../src/plants/PlantGamestate.hpp"

namespace renderer_test_detail {
inline uint16_t litPixels()
{
    uint16_t count = 0;
    for (uint8_t y = 0; y < HEIGHT; ++y) {
        for (uint8_t x = 0; x < WIDTH; ++x) {
            count += Arduboy2Base::getPixel(x, y);
        }
    }
    return count;
}

inline void expectedGlyphBuffer(uint8_t expected[Arduboy2Base::BUFFER_BYTES],
                                uint16_t bits, uint8_t x, uint8_t y)
{
    std::memset(expected, 0, Arduboy2Base::BUFFER_BYTES);
    for (uint8_t row = 0; row < 5; ++row) {
        for (uint8_t col = 0; col < 3; ++col) {
            if ((bits & (1u << (row * 3 + col))) == 0) continue;
            const uint8_t px = static_cast<uint8_t>(x + col);
            const uint8_t py = static_cast<uint8_t>(y + row);
            expected[static_cast<uint16_t>(py >> 3) * WIDTH + px] |=
                static_cast<uint8_t>(1u << (py & 7));
        }
    }
}

inline void compareGlyphBuffer(Test &test, const uint8_t *expected,
                               uint16_t bits, uint8_t x, uint8_t y,
                               const char *message)
{
    const uint8_t *actual = Arduboy2Base::sBuffer;
    if (std::memcmp(actual, expected, Arduboy2Base::BUFFER_BYTES) == 0) {
        test.assert(true, true, message);
        return;
    }
    for (uint8_t py = 0; py < HEIGHT; ++py) {
        for (uint8_t px = 0; px < WIDTH; ++px) {
            const uint8_t mask = static_cast<uint8_t>(1u << (py & 7));
            const uint16_t index =
                static_cast<uint16_t>(py >> 3) * WIDTH + px;
            const bool have = (actual[index] & mask) != 0;
            const bool want = (expected[index] & mask) != 0;
            if (have != want) {
                std::string detail = std::string(message) +
                                     " first mismatch at pixel (" +
                                     std::to_string(px) + "," +
                                     std::to_string(py) + ") for bits=" +
                                     std::to_string(bits) + " x=" +
                                     std::to_string(x) + " y=" +
                                     std::to_string(y);
                test.assert(have ? 1 : 0, want ? 1 : 0, detail);
                return;
            }
        }
    }
    test.assert(1, 0, message);
}

inline void assertPpGlyph(Test &test, uint16_t bits, uint8_t x, uint8_t y,
                          const char *message)
{
    uint8_t expected[Arduboy2Base::BUFFER_BYTES];
    expectedGlyphBuffer(expected, bits, x, y);
    Arduboy2Base::clear();
    PpGlyph::draw(x, y, bits);
    compareGlyphBuffer(test, expected, bits, x, y, message);
}

inline void assertPpDigit(Test &test, uint8_t digit, uint16_t bits)
{
    uint8_t expected[Arduboy2Base::BUFFER_BYTES];
    expectedGlyphBuffer(expected, bits, 12, 4);
    Arduboy2Base::clear();
    PpGlyph::digit(12, 4, digit);
    compareGlyphBuffer(test, expected, bits, 12, 4,
                       "compact digit selector matches authored pixels");
}

inline void PpGlyphPixelEquivalenceTest(TestSuite &suite)
{
    Test test = Test(__func__);
    const uint16_t digits[10] = {
        0b111101101101111, 0b111010010011010,
        0b111001111100111, 0b111100111100111,
        18925, 31183, 31695, 9383, 31727, 31215,
    };
    for (uint8_t digit = 0; digit < 10; ++digit) {
        if (digit < 4)
            assertPpGlyph(test, digits[digit], 12, 4, "PP digit matches original pixels");
        assertPpDigit(test, digit, digits[digit]);
    }
    test.assert(validMoveId(LEGACY_EMPTY_MOVE_ID), false,
                "legacy empty slot takes PP suppression branch");
    test.assert(validMoveId(EMPTY_MOVE_ID), false,
                "absent slot takes PP suppression branch");
    assertPpGlyph(test, 0b001001111101111, 30, 4, "PP label matches original pixels");
    assertPpGlyph(test, 0b001001010100100, 40, 4, "PP slash matches original pixels");
    assertPpGlyph(test, 0b010111010, 50, 5, "unlimited star matches original pixels");

    suite.addTest(test);
}
}

inline void PocketPropsFrameTest(TestSuite &suite)
{
    Test test = Test(__func__);
    // The authored plot at GID 551 selects its frame from the RAM plant stage;
    // the deposit box at GID 545 uses the appended frame 4. Every other tile
    // keeps the shared tile sheet.
    plants = PlantGameState{};
    test.assert(pocketPropsFrame(551, 0), static_cast<uint8_t>(0),
                "empty plot selects pocketProps frame 0");
    for (uint8_t stage = 1; stage <= 3; ++stage) {
        plants.plantStages.increment(FIRST_BETA_PLOT_INDEX);
        test.assert(pocketPropsFrame(551,
                                     plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX)),
                    stage, "plot frame tracks the RAM plant stage");
    }
    test.assert(pocketPropsFrame(545, 0), static_cast<uint8_t>(4),
                "lure box selects pocketProps frame 4");
    test.assert(pocketPropsFrame(550, 0), POCKET_PROPS_NONE,
                "other tiles keep the shared tile sheet");
    test.assert(pocketPropsFrame(0, 0), POCKET_PROPS_NONE,
                "empty GID keeps the shared tile sheet");
    plants = PlantGameState{};
    suite.addTest(test);
}

inline void Arduboy2NativeRendererTest(TestSuite &suite)
{
    Test test = Test(__func__);
    Arduboy2Base::resetForTest();

    Arduboy2Base::fillScreen(WHITE);
    test.assert(renderer_test_detail::litPixels(), static_cast<uint16_t>(WIDTH * HEIGHT),
                "native 1bpp fill lights every pixel");

    Arduboy2Base::clear();
    Arduboy2Base::drawPixel(0, 0, WHITE);
    Arduboy2Base::drawPixel(127, 63, WHITE);
    Arduboy2Base::drawPixel(-1, 0, WHITE);
    Arduboy2Base::drawPixel(128, 63, WHITE);
    test.assert(Arduboy2Base::getPixel(0, 0), WHITE,
                "native renderer sets first pixel");
    test.assert(Arduboy2Base::getPixel(127, 63), WHITE,
                "native renderer sets bottom-right pixel");
    test.assert(Arduboy2Base::sBuffer[0], static_cast<uint8_t>(0x01),
                "native buffer uses page-major first byte");
    test.assert(Arduboy2Base::sBuffer[7 * WIDTH + 127], static_cast<uint8_t>(0x80),
                "native buffer uses page-major last byte");
    Arduboy2Base::drawPixel(0, 0, BLACK);
    test.assert(Arduboy2Base::getPixel(0, 0), BLACK,
                "native renderer clears a pixel");

    test.assert(FRAME(0), static_cast<uint16_t>(0),
                "final 1bpp frame starts at zero");
    test.assert(FRAME(2), static_cast<uint16_t>(2),
                "final 1bpp frame has one entry per frame");
    suite.addTest(test);
}

inline void NativeFrameSavePathTest(TestSuite &suite)
{
    Test test = Test(__func__);
    flashFakeReset();
    Arduboy2Base::resetForTest();
    arduboy.setFrameRate(52);
    test.assert(arduboy.frameDurationForTest(), static_cast<uint8_t>(19),
                "native frame rate is 52 Hz");

    gameState.state = GameState_t::WORLD;
    SaveController::begin(GameState_t::WORLD);
    test.assert(gameState.state, GameState_t::SAVING,
                "save path enters SAVING state");
    test.assert(saveInProgress(), true, "save path starts its flash operation");

    Arduboy2Base::setFrameReadyForTest(true);
    const bool frameAccepted = arduboy.nextFrame();
    test.assert(frameAccepted, true, "one ready update accepts one frame");
    if (frameAccepted) {
        arduboy.pollButtons();
        SaveController::drawStatus();
    }
    test.assert(renderer_test_detail::litPixels(), static_cast<uint16_t>(0),
                "save path draws no status screen in the bare firmware");
    test.assert(Arduboy2Base::pollCountForTest(), static_cast<uint16_t>(1),
                "frame polls buttons once");

    arduboy.display(CLEAR_BUFFER);
    test.assert(renderer_test_detail::litPixels(), static_cast<uint16_t>(0),
                "display with CLEAR_BUFFER clears after one frame");
    test.assert(Arduboy2Base::displayCountForTest(), static_cast<uint16_t>(1),
                "frame displays once");
    test.assert(arduboy.nextFrame(), false,
                "second update does not render without a new frame");

    for (uint8_t step = 0; step < 160 && saveInProgress(); ++step) {
        SaveController::advance();
    }
    test.assert(saveInProgress(), false, "save path completes through frame advances");
    test.assert(gameState.state, GameState_t::WORLD,
                "save path restores its return state");
    suite.addTest(test);
}

inline void NativeRendererSuite(TestRunner &runner)
{
    TestSuite suite("Native Arduboy2Base renderer integration");
    Arduboy2NativeRendererTest(suite);
    PocketPropsFrameTest(suite);
    renderer_test_detail::PpGlyphPixelEquivalenceTest(suite);
    NativeFrameSavePathTest(suite);
    runner.addTestSuite(suite);
}
