#pragma once

#include "BattleState.hpp"

namespace battle {
namespace BattleScene {

// Draw the two active creatures and their RAM-resident HP directly from state.
// This also draws the type badges, team pips and either the compact pick row +
// centre (duelCursor >= 0, no result) or the result feedback footer
// (state.feedback != 0). duelCursor is ignored otherwise. resultTick is the
// elapsed Result-dwell frame (0..67, or 255 outside Result) and resultFlags
// carries the round's faint flags; both drive the optional compact recoil and
// HP-drain treatments and default to resting/final rendering.
void draw(const BattleState &state, int8_t duelCursor = -1,
          uint8_t resultTick = 255, uint8_t resultFlags = 0,
          const uint8_t *resultSpecies = nullptr);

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
