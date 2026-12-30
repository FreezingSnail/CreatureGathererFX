#pragma once

#include "BattleView.hpp"
#include "../../lib/uint24.h"
#include "../menu/MenuIntent.hpp"
#include <stdint.h>
#include "BattleState.hpp"

#ifndef CGFX_BATTLE_AUTO_REPLACE
#define CGFX_BATTLE_AUTO_REPLACE 0
#endif
#if CGFX_BATTLE_AUTO_REPLACE != 0 && CGFX_BATTLE_AUTO_REPLACE != 1
#error "CGFX_BATTLE_AUTO_REPLACE must be 0 or 1"
#endif

namespace battle {

// Compact battle-only menu contract. Payload storage is reused between pages.
// Text addresses are prepared on page transitions; update/draw are RAM-only.
// The 27-byte object drives the compact duel pages: a single pick row (attack
// cells + SWAP + WAIT) whose geometry the duel scene draws from resident state,
// a two-row living-bench picker, a B action page (GATHER for a gatherable wild,
// ITEMS in every duel, ESCAPE for a wild), and a Heal-only four-row bag page
// cached in the battle arm of ModeState (the page storage is mutually
// exclusive with the live world overlay).
class BattleMenu {
  public:
    BattleMenu();
    bool initialized() const;

    // Duel entry: builds the pick row from resident state (cells render as type
    // icons, so no FX name reads) and opens the pick page. Packet .14:
    // `guidedCue` carries the resident lesson mark (BattleState::guided)
    // into the spare flags_ bit 6, so the object stays 27 bytes; it is
    // true only for the deposit lesson battle (cue 2), never for an
    // ordinary gatherable wild or a trainer.
    // A previous attack may be highlighted for this same active member.
    void beginDuel(const BattleState &state, bool allowGather, bool allowEscape,
                   bool guidedCue = false, uint8_t previousMove = 0);
    // Pick-cell cursor for the scene draw; -1 when the pick row is not shown.
    int8_t duelCursor() const;
    // Packet .14 guided-cue page/row predicates (resident only). cueB()
    // is the menu-side pick-page leg of the lesson sequence; the scene
    // draws the B glyph there and suppresses it during feedback.
    // cueA() is true only on the action page with the GATHER row
    // selected. Both also require the gather row to exist, so a
    // trainer or non-gatherable page can never show a prompt.
    bool guidedCue() const;
    bool cueB() const;
    bool cueA() const;

    // CHANGE transition: caches up to two living bench rows for switching.
    void beginParty(const battle::BattleView &view);
    void beginParty(const BattleState &state);
    bool partyPending() const;
    MenuIntent update(uint8_t freshButtonEdges);
    void draw() const;

  private:
    // Shared by the voluntary party page and forced replacement rows.
    struct PartyPayload {
        uint8_t slots[2];
        uint8_t count;
        uint24_t names[2];
        uint8_t widths[2];
    };
    // The duel pick row and bench picker share one payload so the cell model
    // survives a trip through the party page (options/slots stay intact).
    struct DuelPayload {
        uint8_t options;    // usable attack cells (0..5)
        uint8_t swap;       // 1 when the SWAP cell is offered
        uint8_t wait;       // 1 when the WAIT cell is offered
        PartyPayload party;
        // Pad to the fixed legacy menu payload so BattleUi stays 27 bytes (the
        // ModeState union ABI assert); ModeState is sized by WorldTransient.
        uint8_t reserved[11];
    };
    DuelPayload payload_;
    uint8_t cursor_;
    uint8_t flags_;
};

#ifdef __AVR__
static_assert(sizeof(BattleMenu) == 27, "battle menu must remain 27 bytes");
#endif

} // namespace battle
