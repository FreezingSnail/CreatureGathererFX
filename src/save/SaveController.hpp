#pragma once

#include "../engine/game/Gamestate.hpp"

// Sketch-facing save driver. Owns the compaction buffer and the save screen so
// the sketch only has to route its SAVING state here; callers never touch
// SaveFile, the journal, or the step machine directly.
namespace SaveController {

// Loads the latest committed save into persistent game/player state. Returns
// false and initializes a fresh store if neither checkpoint is usable.
bool load();
// Use the town spawn only for a new game.
void applyWorldStart(bool restored);
void seedParty();
// Empty-party initializer: every live slot becomes a canonical vacancy and
// the store resets to three 255 party slots with zero HP, so a following
// checkpoint publishes an empty party. The bag is left untouched.
void seedEmptyParty();

// Start a save from the collection menu after battle HP has returned to Player.
void begin(GameState_t returnState);

// Run once per SAVING frame after begin(). On completion restore returnState.
void advance();

// Paint the initial saving screen or the completed receipt on idle flash.
// The OLED retains the last displayed frame throughout asynchronous writes.
void drawStatus();

} // namespace SaveController
