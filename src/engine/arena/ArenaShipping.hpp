#pragma once

#include <stdint.h>

namespace battle {
enum class Outcome : uint8_t;
}

// Market Tower owns the battle callback until the player returns to the world.
// The same counter accepts rental drafts and the player's current party.
namespace arena {
namespace shipping {

void request(uint8_t boutId);
void update(uint8_t edgeButtons);
void draw();
bool battleActive();
void finishBattle(battle::Outcome outcome);
void reset();

} // namespace shipping
} // namespace arena
