#include "ReadData.hpp"
#include "FxRead.hpp"
#include <avr/pgmspace.h>
#include "../fxdata.h"

namespace {
// Two name lengths per byte, low nibble first. Each glyph including the
// leading space is five pixels wide. Keep these in flash for read-free draws.
const uint8_t nameWidths[] PROGMEM = {
    0xDE, 0xCE, 0xCC, 0x96, 0x5D, 0x86, 0x66, 0xB5,
    0xAB, 0x78, 0x95, 0x49, 0xA4, 0xB7, 0x78, 0x56,
    0xBA, 0x7E, 0xAC, 0x9C, 0xB8, 0xBA, 0xBA, 0xB9,
    0xD9, 0xAE, 0x9B, 0xB9, 0xAA, 0xAA, 0xCC, 0xBC,
    0x98, 0xB8, 0xA8, 0x97, 0x98, 0x88, 0x79, 0xA9,
    0xAA, 0x99, 0xA9, 0x8A, 0x99, 0x89, 0xA8, 0x98,
    0x9B, 0x87, 0x8B, 0x98, 0x99, 0xA8, 0x97, 0x99,
    0x87, 0x9A, 0x89, 0x88, 0x89, 0xAA, 0x68, 0x98,
};
static_assert(sizeof(nameWidths) * 2 == Creature::SPECIES_COUNT, "one width per species");
static_assert(battleSprites48Frames == 2 * Creature::SPECIES_COUNT, "front and back for every species");
const uint8_t moveNameWidths[] PROGMEM = {
    30, 40, 35, 30, 35, 35, 25, 40, 35, 35, 40, 25, 50, 45, 45, 40, 25,
    25, 30, 30, 25, 35, 25, 20, 35, 60, 45, 25, 30, 55, 25, 50, 0,
    40, 25, 0, 40, 40, 40, 30, 50, 45, 60, 55, 35,
};

uint8_t bitmapWidth(const uint8_t *widths, uint8_t count, uint16_t id) {
    if (id >= count) {
        return 0;
    }
    return pgm_read_byte(widths + id);
}
} // namespace

uint8_t readCreatureNameWidth(uint8_t id) {
    if (id >= Creature::SPECIES_COUNT) return 0;
    uint8_t pair = pgm_read_byte(nameWidths + (id >> 1));
    if (id & 1) pair >>= 4;
    return static_cast<uint8_t>(pair & 15) * 5;
}

uint8_t readMoveNameWidth(uint16_t id) {
    return bitmapWidth(moveNameWidths, sizeof(moveNameWidths), id);
}

uint8_t readEffectStringWidth() {
    // EffectStrings contains only the "applied effect" entry.
    return 75;
}

uint24_t readCreatureNameAddress(uint8_t id) {
    return FxRead::indexed24(CreatureNames::CreatureNames, id);
}

uint24_t readMoveNameAddress(uint16_t id) {
    return FxRead::indexed24(MoveNames::MoveNames, id);
}

uint24_t readEffectStringAddress() {
    return FxRead::indexed24(EffectStrings::EffectStrings, 0);
}

uint8_t getEffectRateFX(uint8_t id) {
    return 100;
}
OpponentSeed readOpponentSeed(uint8_t index) {
    OpponentSeed seed;
    static_assert(sizeof(OpponentSeed) == 9, "packed trainer stride");
    const uint24_t rowAddress = opponent_seeds + sizeof(OpponentSeed) * index;
    FxRead::object(rowAddress, seed);
    return seed;
}

// Multiple battle and field callers share this packed read on AVR.
__attribute__((noinline)) CreatureData_t getCreatureFromStore(uint8_t id) {
    CreatureData_t cseed;
    uint24_t rowAddress = CreatureData::creatureData + (sizeof(CreatureData_t) * id);
    FxRead::object(rowAddress, cseed);
    return cseed;
}

uint8_t readCreatureMask(uint8_t id) {
    // The authored per-species duel kit mask is a single byte in the packed
    // AttackMasks table; read it directly instead of the whole species record.
    return FxRead::indexed8(AttackMasks::attackMask, id);
}

uint16_t ReadFXu16(uint24_t addr) {
    return FxRead::littleEndian16(addr);
}
