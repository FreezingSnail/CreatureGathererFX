#include "FieldSource.hpp"

#include "Encounter.hpp"
#include "../menu/InventoryMenu.hpp"
#include "LureStation.hpp"
#include "LureZone.hpp"
#include "../../item/ItemIds.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../player/Player.hpp"
#include "../../save/SaveFile.hpp"
#include <avr/pgmspace.h>
#include "TreasureData.hpp"
#if !defined(TEST) && !defined(FX_READ_COUNTER)
#include "../../fxdata.h"
#endif

extern Player player;

namespace FieldSource {
namespace {

uint8_t sOutcome = Closed;
constexpr uint8_t chestCount = sizeof(treasureData) / sizeof(treasureData[0]);
static_assert(chestCount <= 64, "Too many saved chests");

uint8_t chestAt(uint16_t tile) {
    for (uint8_t i = 0; i < chestCount; ++i) {
#ifdef __AVR__
        // Rows are 3 bytes, so this word read is unaligned in address terms;
        // AVR pgm_read_word tolerates it byte-wise, and one 16-bit compare
        // replaces two byte compares. Host keeps portable byte reads below.
        if (pgm_read_word(&treasureData[i][0]) == tile) return i;
#else
        if (pgm_read_byte(&treasureData[i][0]) == static_cast<uint8_t>(tile) &&
            pgm_read_byte(&treasureData[i][1]) == (tile >> 8)) return i;
#endif
    }
    return chestCount;
}

struct FieldRow {
    uint8_t baits[2];
    FieldOfferCache pool[2];
};
static_assert(sizeof(FieldRow) == 16, "fieldChoices row stride");
#if defined(TEST) || defined(FX_READ_COUNTER)
const FieldRow kFixtureChoices[] PROGMEM = {
    {{5, 13}, {{{3, 14, 15, 9}, 4, 4, 6}, {{81, 255, 255, 255}, 1, 7, 8}}},
    {{5, 255}, {{{7, 18, 24, 255}, 3, 4, 6}, {{255, 255, 255, 255}, 0, 0, 0}}},
    {{5, 21}, {{{6, 17, 18, 255}, 3, 14, 16}, {{100, 102, 255, 255}, 2, 14, 16}}},
};
#endif

void readField(uint8_t site, uint8_t offset, uint8_t *dst, uint8_t size) {
    const uint8_t id = site & 0x0f;
#if defined(TEST) || defined(FX_READ_COUNTER)
    FxReadCounter::record();
    const uint8_t *src = reinterpret_cast<const uint8_t *>(&kFixtureChoices[id]);
    for (uint8_t i = 0; i < size; ++i) dst[i] = pgm_read_byte(src + offset + i);
#else
    FxRead::bytes(FieldSources::fieldChoices + id * sizeof(FieldRow) + offset, dst, size);
#endif
}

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
    reset();
    LureStation::reset();
#if defined(TEST) || defined(FX_READ_COUNTER)
    constexpr uint8_t count = sizeof(kFixtureChoices) / sizeof(FieldRow);
#else
    constexpr uint8_t count = 11;
    static_assert(FieldSources::fieldSourceTables - FieldSources::fieldSourceDefs == 4 * count,
                  "field source count must match packed descriptors");
#endif
    if (sourceId < count) LureZone::openStationPicker(SITE_TAG | sourceId, 0, 0xFF);
}

// Read the bait IDs once on open. Selection reads only that bait's pool.
void loadBaits(uint8_t site, uint8_t *ids) {
    readField(site, 0, ids, 2);
}

void loadOffers(uint8_t site, bool second) {
    auto &field = worldOverlayRows.field;
    readField(site, second ? 9 : 2, reinterpret_cast<uint8_t *>(&field), sizeof(field));
    const uint8_t level = Encounter::partyAverageLevel(player.party);
    if (level > field.level) field.level = level > field.maxLevel ? field.maxLevel : level;
}

} // namespace FieldSource
