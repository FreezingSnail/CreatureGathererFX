#pragma once

#include <stdint.h>

// FF-2 field source consumer: one terminal `field <source>` request resolves
// a fossil direct result at the interaction transition, stores one
// box-compatible record through storeAddDetailed and exposes one fixed
// outcome page. Fishing bait/refund is FF-3.
namespace FieldSource {

enum Outcome : uint8_t {
    Closed = 0,
    Stored = 1,
    CollectionFull = 3,
    JournalBlocked = 4,
};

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
// source 1 is a fish def (ignored by the fossil-only FF-2 slice).
extern const uint8_t kFixtureDefs[8];
extern const uint8_t kFixtureTables[24];
#endif

} // namespace FieldSource
