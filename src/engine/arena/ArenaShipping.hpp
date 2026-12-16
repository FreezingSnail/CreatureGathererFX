#pragma once

#include <stdint.h>

namespace battle {
enum class Outcome : uint8_t;
}

// AR-2 shipping arena: a bout request shows a pre-battle page, starts one
// ordinary trainer duel with the live party, and pays/sets the bout flag once
// on the first Win. Empty/all-fainted parties show a refusal page in WORLD.
namespace arena {
namespace shipping {

void request(uint8_t boutId);
bool worldOverlayOpen();
void worldOverlayInput(uint8_t edges);
void worldOverlayDraw();
void update(uint8_t edgeButtons);
void draw();
bool battleActive();
void finishBattle(battle::Outcome outcome);
void reset();

} // namespace shipping
} // namespace arena
