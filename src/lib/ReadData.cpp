#include "ReadData.hpp"
#include "FxRead.hpp"
#include <avr/pgmspace.h>
#include "../fxdata.h"

namespace {
// Precomputed exact bitmap pixel widths: five pixels per glyph, retaining the
// leading blank cell the legacy string parser keeps; 0 for an empty entry.
const uint8_t creatureNameWidths[] PROGMEM = {
    70, 65, 70, 60, 60, 60, 30, 45, 65, 25, 30, 45, 30, 30, 25, 55,
    55, 50, 40, 35, 25, 25, 30, 20, 20, 45, 35, 55, 40, 40, 30, 25,
};
#ifdef CGFX_TRAINER_DEMO_EXPANSION
const uint8_t expansionCreatureNameWidths[] PROGMEM = {
    50, 55, 70, 35, 60, 50, 60, 45,
    40, 55, 50, 55, 50, 55, 45, 55,
    45, 65, 70, 50, 55, 45, 45, 55,
    50, 50, 50, 50, 60, 60, 60, 55,
};
#endif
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
#ifdef CGFX_TRAINER_DEMO_EXPANSION
    if (id >= 32 && id < 64)
        return bitmapWidth(expansionCreatureNameWidths,
                           sizeof(expansionCreatureNameWidths), id - 32);
#endif
    return bitmapWidth(creatureNameWidths, sizeof(creatureNameWidths), id);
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
    OpponentSeed seed = OpponentSeed{0, 0, 1};
    uint24_t rowAddress = FxRead::indexed24(opts, index);
    FxRead::object(rowAddress, seed);
    return seed;
}

CreatureData_t getCreatureFromStore(uint8_t id) {
    CreatureData_t cseed;
    uint24_t rowAddress = CreatureData::creatureData + (sizeof(CreatureData_t) * id);
    FxRead::object(rowAddress, cseed);
    return cseed;
}

uint8_t readCreatureMask(uint8_t id) {
    // The authored per-species duel kit mask is a single byte in the packed
    // AttackMasks table; read it directly instead of the whole species record.
    uint8_t mask = 0;
    FxRead::bytes(AttackMasks::attackMask + id, &mask, 1);
    return mask;
}

uint16_t ReadFXu16(uint24_t addr) {
    return FxRead::littleEndian16(addr);
}
