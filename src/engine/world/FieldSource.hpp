#pragma once

#include <stdint.h>

// FF-2/FF-3 field source consumer: one terminal `field <source>` request
// resolves a fossil or fishing direct result at the interaction transition,
// stores one box-compatible record through storeAddDetailed and exposes one
// fixed outcome page. Fishing picks the highest-tier water lure, spends and
// restores it around the store transaction.
namespace FieldSource {

enum Outcome : uint8_t {
    Closed = 0,
    Stored = 1,
    NeedLure = 2,
    CollectionFull = 3,
    JournalBlocked = 4,
    BagFull = 5,
    Treasure = 6, // add packed reward ID (high bit selects consumables)
};

bool chestOpened(uint16_t tile);
bool tryChest(uint16_t tile);
void reset();
void action(uint8_t sourceId);
uint8_t outcome();
bool dialogOpen();
void dismiss();
void drawOverlay();

#if defined(TEST) || defined(FX_READ_COUNTER)
using Rng = uint8_t (*)(uint8_t, uint8_t);
void setRngForTest(Rng rng);
// Fixture source 0 is a fossil row [3,14,15,3,14,15,9,3,14,15] levels 4..6;
// source 1 is a fish def with tier rows 1..3 (tableBase 1) levels 4..6.
extern const uint8_t kFixtureDefs[8];
extern const uint8_t kFixtureTables[48];
#endif

} // namespace FieldSource
