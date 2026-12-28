#pragma once
#include <string.h>
#include "fxtest.hpp"
#include "src/fxdata.h"
#include "src/lib/Blit.hpp"
#include "src/lib/FxRead.hpp"
#include "src/engine/PpGlyph.hpp"

namespace blit_test {
struct DrawCase { int16_t x, y; uint8_t w, h; uint24_t image; uint16_t frame; uint8_t mode; };
constexpr uint16_t lastTile = (maskedFont - tiles) / 32 - 1;
#define TILE_CASES(f) {0,0,16,16,tiles,f,0}, {-15,0,16,16,tiles,f,0}, \
 {127,0,16,16,tiles,f,0}, {0,-7,16,16,tiles,f,0}, {0,3,16,16,tiles,f,0}, \
 {0,60,16,16,tiles,f,0}, {-15,-15,16,16,tiles,f,0}
const DrawCase draws[] PROGMEM = {
    TILE_CASES(0), TILE_CASES(847), TILE_CASES(lastTile),
    {56,24,16,16,characterSheet,0,0},
    {0,0,32,32,NewecreatureSprites,0,1}, {96,0,32,32,NewecreatureSprites,0,1},
    {-31,5,32,32,NewecreatureSprites,0,1}, {100,40,32,32,NewecreatureSprites,0,1},
    {0,40,128,24,battleMenu,0,0}, {10,57,75,8,doubled,0,0},
    {-3,-3,60,32,moveInfo,0,0},
    {0,0,5,6,fontTrimmed,17,0}, {3,61,5,6,fontTrimmed,17,0}
};
#undef TILE_CASES
struct RectCase { int16_t x,y; uint8_t w,h,color; };
const RectCase rects[] PROGMEM = {
    {0,0,128,64,WHITE}, {-5,-5,10,10,BLACK}, {120,60,20,20,WHITE},
    {10,10,0,5,WHITE}, {10,3,7,13,BLACK}
};
inline uint16_t crc() {
    uint16_t value = 0xFFFF;
    for (uint16_t i = 0; i < 1024; ++i) {
        value ^= Arduboy2Base::sBuffer[i];
        for (uint8_t bit = 0; bit < 8; ++bit)
            value = (value >> 1) ^ ((value & 1) ? 0xA001 : 0);
    }
    return value;
}
// CRC-16/Modbus, initial 0xFFFF, captured from full-buffer SpritesU parity.
// The second set draws the pool at GID 848. The third clips the final
// white frame of the Market sheet against the screen edges.
// Fractional-height glyph cases use the independent pixel reference
// because the retired renderer discarded h < 8 (including the frame stride).
const uint16_t drawCrcs[] PROGMEM = {
    54462,54462,54462,54462,54462,54462,54462,
    63019,44539,54712,28013,10907,40131,30847,
    55553,44539,58685,37533,45721,26178,30847,
    62304,21188,13354,45998,19120,23821,29400,4863,48110,34405
};
const uint16_t rectCrcs[] PROGMEM = {45310,33433,2296,16460,26057};
inline bool numberParity() {
    auto *screen = Arduboy2Base::sBuffer;
    for (uint16_t frame = 0; frame <= 512; ++frame) {
        const uint8_t y = frame & 7;
        for (uint8_t page = 0; page < 2; ++page)
            memset(screen + page * 128, 0x55, 32);
        // Reference in the left half, packed PLUSMASK on the right.
        uint8_t x = 0;
        if (frame == 512) {
            PpGlyph::draw(0, y, 9389);
            PpGlyph::draw(4, y, 31599);
            PpGlyph::draw(8, y, 31597);
        } else {
            uint8_t n = frame;
            if (frame >= 256) {
                PpGlyph::draw(0, y, 0b001001010100100);
                x = 4;
            }
            for (uint8_t d = n >= 100 ? 100 : n >= 10 ? 10 : 1; d; d /= 10) {
                PpGlyph::digit(x, y, n / d);
                n %= d;
                x += 4;
            }
        }
        if (frame < 256) {
            if (PpGlyph::number(16, y, frame) != 16 + x) return false;
        } else PpGlyph::run(16, y, frame);
        for (uint8_t page = 0; page < 2; ++page)
            if (memcmp(screen + page * 128, screen + page * 128 + 16, 16)) return false;
    }
    return true;
}
inline void run(FxTest &test) {
    test.expectEq(numberParity(), true, F("all compact digit and HP labels"));
    memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
    PpGlyph::digit(10, 4, 0);
    test.expectEq(Arduboy2Base::getPixel(10, 4), WHITE, F("PP zero first pixel"));
    test.expectEq(Arduboy2Base::getPixel(11, 4), WHITE, F("PP zero second pixel"));
    test.expectEq(Arduboy2Base::getPixel(11, 5), BLACK, F("PP zero internal paper"));
    memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
    PpGlyph::draw(10, 5, 0b010111010);
    test.expectEq(Arduboy2Base::getPixel(11, 5), WHITE, F("unlimited star top ink"));
    test.expectEq(Arduboy2Base::getPixel(10, 6), WHITE, F("unlimited star ink"));
    for (uint8_t i = 0; i < sizeof(draws) / sizeof(draws[0]); ++i) {
        DrawCase c;
        memcpy_P(&c, draws + i, sizeof(c));
        const uint8_t background = c.mode ? 0xA5 : 0;
        memset(Arduboy2Base::sBuffer, background, 1024);
        Blit::draw(c.x,c.y,c.w,c.h,c.image,c.frame,c.mode);
        test.expectEqIdx(crc(), pgm_read_word(drawCrcs + i), F("draw CRC"), i);
    }
    for (uint8_t i = 0; i < sizeof(rects) / sizeof(rects[0]); ++i) {
        RectCase c;
        memcpy_P(&c, rects + i, sizeof(c));
        memset(Arduboy2Base::sBuffer, 0xA5, 1024);
        Blit::fillRect(c.x,c.y,c.w,c.h,c.color);
        test.expectEqIdx(crc(), pgm_read_word(rectCrcs + i), F("rectangle CRC"), i);
    }
}
}
