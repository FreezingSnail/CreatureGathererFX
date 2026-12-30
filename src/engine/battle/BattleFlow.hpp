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
// P05: an ordinary win grants no lure (the material op/helper is gone);
// only the authored heals and XP below survive.
void awardWildHeals();
void awardWildXp(uint8_t foeLevel);

#ifdef TEST
// Host regression isolation for the one-time first-clash lesson latch.
void resetDefeatLessonForTest();
#endif

} // namespace BattleFlow
