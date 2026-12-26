#pragma once

#include <stdint.h>

// Fishing and digging share the station picker and KEEP flow. Only
// treasure chests use FieldSource's own modal result.
namespace FieldSource {

enum Outcome : uint8_t {
    Closed = 0,
    BagFull = 5,
    Treasure = 7, // add packed reward ID (high bit selects consumables)
};

bool chestOpened(uint16_t tile);
bool tryChest(uint16_t tile);
void reset();
void action(uint8_t sourceId);
uint8_t outcome();
bool dialogOpen();
void dismiss();
void drawOverlay();

// The high bit distinguishes field sites from the seven ordinary stations.
// Authored IDs fit in four bits, so 0xff remains the ordinary picker sentinel.
constexpr uint8_t SITE_TAG = 0x80;
constexpr uint8_t GROTTO_DIG = SITE_TAG | 3;
constexpr uint8_t TOOTH = 18;
constexpr uint8_t FIRST_SPONGE = 3;
constexpr uint8_t SLOT_COUNT = 10;
inline bool isField(uint8_t site) { return (site & 0xf0) == SITE_TAG; }
uint8_t loadOffers(uint8_t site, uint8_t lure, uint8_t *row);

} // namespace FieldSource
