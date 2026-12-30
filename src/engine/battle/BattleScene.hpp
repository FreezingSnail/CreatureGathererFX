#pragma once

#include "BattleState.hpp"
#include "ActionResult.hpp"

namespace battle {
namespace BattleScene {

// Draw the hit recipient from the committed snapshot until its beat ends.
// Elapsed result frames are 0..67. A non-result frame uses 255.
void draw(const BattleState &state, int8_t duelCursor = -1,
          uint8_t resultTick = 255, ResultKind kind = ResultKind::None);

// Fixed 128x8 name strips for the switch picker and the result sequence.
void nameStrip(uint16_t frame, uint8_t page);

// Packet .14 lesson sequence, choice-page leg: the resident guided bit
// (deposit lesson battle only, reset at every battle entry) on a
// gatherable wild whose capture track is still incomplete. Ordinary
// gatherable wilds (guided == 0), trainers, a completed track
// (progress == need, the terminal Gathered round) and a zero-need
// synthetic state all hide the prompt. Feedback frames never reach
// the choice draw, so no prompt can leak onto a result footer.
// Packet P12: the predicate is retained (host contract), but its B-glyph
// draw is retired with the guided gauge presentation -- no production
// entry creates a guided battle since P11.
inline bool guidedGatherCue(const BattleState &state)
{
    return state.guided != 0 && state.gatherable != 0 &&
           state.trainer == 0 && state.gather.progress < state.gather.need;
}

} // namespace BattleScene
} // namespace battle
