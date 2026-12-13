#pragma once

#include <stdint.h>
#include "ActionResult.hpp"

namespace BattleFlow {

// Route one frame's fresh button edges to the resident battle. Returns true
// only after terminal feedback has completed and the world mode is restored.
using TerminalCallback = void (*)(battle::Outcome);
bool update(uint8_t edgeButtons, TerminalCallback onFinished = nullptr);

// Packet .12: ordinary wild-win reward helpers consuming copied foe facts
// (defeated species / level, captured by value before exitBattle), never a
// resident BattleState. The scripted wild_win global invokes them in
// authored order during the world dispatch that follows battle teardown;
// BattleFlow itself grants nothing on the world-owned path any more.
// awardWildMaterial returns true only when the bag count actually
// increased (authored material present and room below the cap).
bool awardWildMaterial(uint8_t foeSpecies);
void awardWildHeals();
void awardWildXp(uint8_t foeLevel);

} // namespace BattleFlow
