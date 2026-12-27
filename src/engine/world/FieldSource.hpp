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
inline bool isField(uint8_t site) { return (site & 0xf0) == SITE_TAG; }
void loadBaits(uint8_t site, uint8_t *ids);
void loadOffers(uint8_t site, bool second);

} // namespace FieldSource
