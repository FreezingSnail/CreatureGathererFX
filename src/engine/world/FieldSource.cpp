#include "FieldSource.hpp"

#include "Encounter.hpp"
#include "LureZone.hpp"
#include "../../creature/LevelCurve.hpp"
#include "../../item/ItemIds.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../lib/ReadData.hpp"
#include "../../lib/random.hpp"
#include "../../player/Player.hpp"
#include "../../save/Compaction.hpp"
#include "../../save/StoreRecord.hpp"
#include <string.h>
#include <avr/pgmspace.h>
#include "TreasureData.hpp"
#if !defined(TEST) && !defined(FX_READ_COUNTER)
#include "../../fxdata.h"
#endif

extern Player player;

namespace FieldSource {
namespace {

uint8_t sOutcome = Closed;
LureZone::BoxOffer pending;
constexpr uint8_t chestCount = sizeof(treasureData) / sizeof(treasureData[0]);
static_assert(chestCount <= 64, "Too many saved chests");

uint8_t chestAt(uint16_t tile) {
    for (uint8_t i = 0; i < chestCount; ++i) {
        if (pgm_read_byte(&treasureData[i][0]) == static_cast<uint8_t>(tile) &&
            pgm_read_byte(&treasureData[i][1]) == (tile >> 8)) return i;
    }
    return chestCount;
}

#if defined(TEST) || defined(FX_READ_COUNTER)
Rng sRng = nullptr;
const uint8_t kFixtureDefs[8] PROGMEM = {
    1, 0, 1, 0, // source 0: fossil, row 0, one row
    0, 1, 3, 0, // source 1: fish, rows 1..3 (tiers 0..2)
};
const uint8_t kFixtureTables[48] PROGMEM = {
    3, 14, 15, 3, 14, 15, 9, 3, 14, 15, 4, 6, // row 0 fossil
    6, 6, 17, 6, 17, 18, 6, 24, 17, 18, 4, 6, // row 1 fish tier0
    6, 17, 18, 24, 7, 17, 18, 24, 17, 18, 4, 6, // row 2 fish tier1
    7, 18, 24, 17, 18, 7, 24, 18, 7, 24, 4, 6, // row 3 fish tier2
};

void copyFixture(uint8_t *dst, const uint8_t *src, uint8_t length) {
    while (length--) *dst++ = pgm_read_byte(src++);
}

void readDef(uint8_t id, uint8_t *dst) {
    FxReadCounter::record();
    copyFixture(dst, kFixtureDefs + (id << 2), 4);
}

void readRow(uint8_t row, uint8_t *dst) {
    FxReadCounter::record();
    copyFixture(dst, kFixtureTables + static_cast<uint16_t>(row) * 12u, 12);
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

bool chestOpened(uint16_t tile) {
    const uint8_t i = chestAt(tile);
    return i < chestCount && progressBit(CHEST_BIT_BASE + i);
}

bool tryChest(uint16_t tile) {
    const uint8_t i = chestAt(tile);
    if (i == chestCount) return false;
    if (!progressBit(CHEST_BIT_BASE + i)) {
        const uint8_t reward = pgm_read_byte(&treasureData[i][2]);
        const auto kind = reward & 128 ? item::ItemKind::Consumable : item::ItemKind::Lure;
        if (item::inventoryAdd(player.inventory, kind, reward & 127, 1)) {
            progressBit(CHEST_BIT_BASE + i, true);
            sOutcome = Treasure + reward;
        } else {
            sOutcome = BagFull;
        }
    }
    return true;
}

void reset() { sOutcome = Closed; }

uint8_t outcome() { return sOutcome; }
bool dialogOpen() { return sOutcome != Closed; }
void dismiss() { sOutcome = Closed; }

void action(uint8_t sourceId) {
    uint8_t row[12];
    readDef(sourceId, row);
    uint8_t fieldLure = LureZone::BOX_NO_SPECIES;
    uint8_t tableRow = row[1];
    if (row[0] == 0) {
        fieldLure = item::lureId(1, item::LURE_TIER_COUNT - 1);
        while (fieldLure >= item::lureId(1, 0) &&
               item::inventorySpendableCount(player.inventory,
                                             item::ItemKind::Lure,
                                             fieldLure) == 0)
            --fieldLure;
        if (fieldLure < item::lureId(1, 0)) {
            sOutcome = NeedLure;
            FxReadCounter::transitionCurrent();
            return;
        }
        tableRow = static_cast<uint8_t>(
            tableRow + fieldLure - item::lureId(1, 0));
    }
    readRow(tableRow, row);
    const uint8_t species = row[rollSlot()];
    uint8_t level = Encounter::partyAverageLevel(player.party);
    if (level < row[10]) level = row[10];
    else if (level > row[11]) level = row[11];
    pending = {LureZone::BOX_FIELD_LURE, species, level, fieldLure};
    sOutcome = Preview;
    FxReadCounter::transitionCurrent();
}

uint8_t previewSpecies() { return pending.group; }

void accept() {
    if (sOutcome != Preview) return;
    uint8_t slot;
    sOutcome = static_cast<uint8_t>(LureZone::boxCommit(pending, slot)) + 1;
    FxReadCounter::transitionCurrent();
}

#if defined(TEST) || defined(FX_READ_COUNTER)
void setRngForTest(Rng rng) { sRng = rng; }
#endif

} // namespace FieldSource
