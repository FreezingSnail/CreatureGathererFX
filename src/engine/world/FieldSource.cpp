#include "FieldSource.hpp"

#include "Encounter.hpp"
#include "LureZone.hpp"
#include "../../creature/LevelCurve.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../lib/ReadData.hpp"
#include "../../lib/random.hpp"
#include "../../player/Player.hpp"
#include "../../save/Compaction.hpp"
#include "../../save/StoreRecord.hpp"
#include <string.h>
#if !defined(TEST) && !defined(FX_READ_COUNTER)
#include "../../fxdata.h"
#endif

extern Player player;

namespace FieldSource {
namespace {

uint8_t sOutcome = Closed;

#if defined(TEST) || defined(FX_READ_COUNTER)
Rng sRng = nullptr;
const uint8_t kFixtureDefs[8] = {
    1, 0, 1, 0, // source 0: fossil, row 0, one row
    0, 1, 1, 0, // source 1: fish (not resolved in the fossil slice)
};
const uint8_t kFixtureTables[24] = {
    3, 14, 15, 3, 14, 15, 9, 3, 14, 15, 4, 6, // row 0 fossil
    6, 6, 17, 6, 17, 18, 6, 24, 17, 18, 4, 6, // row 1 fish
};

void readDef(uint8_t id, uint8_t *dst) {
    FxReadCounter::record();
    memcpy(dst, kFixtureDefs + (id << 2), 4);
}

void readRow(uint8_t row, uint8_t *dst) {
    FxReadCounter::record();
    memcpy(dst, kFixtureTables + static_cast<uint16_t>(row) * 12u, 12);
}

uint8_t rollSlot() {
    return sRng != nullptr ? sRng(0, 9) : randomRoll(0, 9);
}
#else
__attribute__((noinline)) void readBytes(uint24_t address, uint8_t *dst,
                                         uint8_t length) {
    FxRead::bytes(address, dst, length);
}

void readDef(uint8_t id, uint8_t *dst) {
    const uint16_t offset = static_cast<uint16_t>(id) << 2;
    readBytes(FieldSources::fieldSourceDefs + offset, dst, 4);
}

void readRow(uint8_t row, uint8_t *dst) {
    const uint16_t offset = static_cast<uint16_t>(row) * 12u;
    readBytes(FieldSources::fieldSourceTables + offset, dst, 12);
}

uint8_t rollSlot() { return randomRoll(0, 9); }
#endif

} // namespace

void reset() { sOutcome = Closed; }

uint8_t outcome() { return sOutcome; }
bool dialogOpen() { return sOutcome != Closed; }
void dismiss() { sOutcome = Closed; }

void action(uint8_t sourceId) {
    uint8_t row[12];
    readDef(sourceId, row);
    if (row[0] == 1) {
        readRow(row[1], row);
        const uint8_t species = row[rollSlot()];
        uint8_t level = Encounter::partyAverageLevel(player.party);
        if (level < row[10]) level = row[10];
        else if (level > row[11]) level = row[11];
        const LureZone::BoxResult result = LureZone::boxCommit(
            LureZone::BoxOffer{LureZone::BOX_FIELD_LURE, species, level,
                               LureZone::BOX_NO_SPECIES},
            row[0]);
        sOutcome = static_cast<uint8_t>(result) + 1;
    }
    FxReadCounter::transitionCurrent();
}

#if defined(TEST) || defined(FX_READ_COUNTER)
void setRngForTest(Rng rng) { sRng = rng; }
#endif

} // namespace FieldSource
