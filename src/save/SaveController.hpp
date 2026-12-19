#pragma once

#include "../engine/game/Gamestate.hpp"

// Sketch-facing save driver. Owns the compaction buffer and the save screen so
// the sketch only has to route its SAVING state here; callers never touch
// SaveFile, the journal, or the step machine directly.
namespace SaveController {

// Loads the latest committed save into persistent game/player state. Returns
// false when the save sector is blank or incompatible, leaving live state unchanged.
bool load();
// Apply the world map spawn or migrate a restored pre-coast checkpoint.
void applyWorldStart(bool restored);
void seedParty();
// Empty-party initializer: every live slot becomes a canonical vacancy and
// the store resets to three 255 party slots with zero HP, so a following
// checkpoint publishes an empty party. Ordinary boot does not call this yet
// (deferred to the P11 boot switch); the bag is left untouched.
void seedEmptyParty();

// Snapshots live RAM and enters the multi-frame save sequence. returnState is
// the state to restore once the sequence finishes.
void begin(GameState_t returnState);

// Advances the save one step per frame and restores the pre-save state when the
// sequence completes. Starts a WORLD-returning save if none is in progress.
void advance();

// The save sequence runs without a status screen; the render hook stays so the
// SAVING state keeps its own frame path.
void drawStatus();

} // namespace SaveController
