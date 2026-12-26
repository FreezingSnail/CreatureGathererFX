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
        if (pgm_read_byte(&treasureData[i][0]) == static_cast<uint8_t>(tile) &&
            pgm_read_byte(&treasureData[i][1]) == (tile >> 8)) return i;
    }
    return chestCount;
}

#if defined(TEST) || defined(FX_READ_COUNTER)
const FieldOfferCache kFixtureChoices[] PROGMEM = {
    {{3, 14, 15, 3, 14, 15, 9, 3, 14, 15,
      255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
      255, 255, 255, 255, 255, 255, 255, 255, 255, 255}, 10, 4, 6},
    {{7, 18, 24, 17, 6, 255, 255, 255, 255, 255,
      255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
      255, 255, 255, 255, 255, 255, 255, 255, 255, 255}, 5, 4, 6},
};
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
    reset();
    LureStation::reset();
#if defined(TEST) || defined(FX_READ_COUNTER)
    constexpr uint8_t count = sizeof(kFixtureChoices) / sizeof(FieldOfferCache);
#else
    constexpr uint8_t count =
        (FieldSources::fieldSourceTables - FieldSources::fieldSourceDefs) / 4;
#endif
    if (sourceId < count) LureZone::openStationPicker(SITE_TAG | sourceId, 0, 0xFF);
}

// The compiler merges each site's catches in discovery order. One read
// replaces the picker rows and supplies all subsequent scrolling and KEEP.
void loadOffers(uint8_t site) {
    const uint8_t id = site & 0x0f;
    auto &field = worldOverlayRows.field;
    uint8_t *dst = reinterpret_cast<uint8_t *>(&field);
#if defined(TEST) || defined(FX_READ_COUNTER)
    FxReadCounter::record();
    const uint8_t *src = reinterpret_cast<const uint8_t *>(&kFixtureChoices[id]);
    for (uint8_t i = 0; i < sizeof(field); ++i) dst[i] = pgm_read_byte(src + i);
#else
    FxRead::bytes(FieldSources::fieldChoices + id * sizeof(field), dst, sizeof(field));
#endif
    const uint8_t level = Encounter::partyAverageLevel(player.party);
    if (level > field.level) field.level = level > field.maxLevel ? field.maxLevel : level;
}

} // namespace FieldSource
