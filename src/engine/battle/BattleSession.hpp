#pragma once

#include "ActionResult.hpp"
#include "BattleRng.hpp"
#include "BattleState.hpp"
#include "BattleView.hpp"
#include "../menu/MenuIntent.hpp"
#include "DuelKernel.hpp"

namespace battle {

enum class SessionPhase : uint8_t {
    Choice,
    Concealed,   // duel: hidden commitment, 2 accepted frame updates
    Result,      // duel: up to 68 frames, repeat clashes can advance
    Ready,
    Presenting,
    Replacement,
    Terminal,
    Inactive,
};

struct TurnCursor {
    BattleAction playerAction;
    uint8_t next;
    uint8_t flags;
    SessionPhase phase;
};

static_assert(sizeof(TurnCursor) == 5, "turn cursor must remain five bytes");

class BattleSession {
  public:
    BattleSession();

    // P11 retired the guided deposit battle: the legacy `guided` argument
    // is ignored so callers keep their signature, and every wild uses the
    // ordinary resident draw-pair rule.
    void beginWild(uint8_t id, uint8_t level, bool gatherable, uint8_t tierRate,
                   bool guided = false);
    void beginTrainer(uint8_t id);

#if defined(TEST) || defined(FX_READ_COUNTER)
    // Instrumented builds only; shipping calls the production formula directly.
    void setRng(Rng rng);
#endif
    bool submitIntent(MenuIntent intent);
    bool advance(bool freshA = false);
    const ActionResult &result() const;
    void finishPresentation();

    bool isActive() const;
    bool awaitingPlayer() const;
    bool awaitingReplacement() const;
    bool isPresenting() const;
    bool exitReady() const;

    void syncPlayerHp();
    BattleView view() const;
    MoveSnapshot moves() const;
    PartySnapshot partyChoices() const;
    ReplacementChoices replacementChoices() const;

    const BattleState &state() const;
#ifdef TEST
    BattleState &stateForTest();
#endif

  private:
    BattleState state_;
    ActionResult result_;
    TurnCursor cursor_;
    Rng rng_;

    void resetCursor(SessionPhase phase);
    // Shared encounter-entry tail (result reset, resident chart load, round
    // state reset, Choice commit and exhausted-party terminal loss). Shared
    // across wild/trainer entry so the sequence exists once in flash.
    void finishEncounterEntry();
    void beginResultIfNeeded();
    bool needsReplacement(Side side) const;
    uint8_t firstLiveBenchSlot(Side side) const;
#ifndef CGFX_BATTLE_COMPACT_RESULT
    void captureState(ActionResult &out) const;
#endif
    bool submitPlayerAction(BattleAction action);
    void finishNormalResult();

    // Spike-inc.1 resident duel state (11 bytes). Options are derived on demand
    // from the active member's usable authored attack slots (status/utility/
    // empty filtered, original slot order), so no duplicate option maps are
    // stored; only the concealed opponent pick and the revealed history are
    // resident.
    // The opponent pick has already been copied before either combatant can
    // faint. The result dwell reuses its two bytes for the outgoing artwork.
    union {
        duel::Action duelCommittedOpponent_;
        uint8_t resultSpecies_[2];
    };
    uint8_t duelHistory_[duel::HISTORY_CAP];
    uint8_t duelHistoryCount_;
    // Authored heal amount of the UseItem committed for the pending round. The
    // def is read once on the Choice transition that accepts and takes the item;
    // the heal itself lands in the atomic round before the opponent's action.
    uint8_t duelItemHeal_;
    // P04: the accepted GATHER attempt awaiting its atomic round. Rolled and
    // granted (on a hit) exactly once on the Choice acceptance frame; the
    // round and feedback playback only ever read it, never re-grant.
    uint8_t duelGatherAttempt_;
    // Authored duel persona/rate for this encounter, read once at entry (one
    // transition): the trainer row's DuelData entry, or the demo preset under
    // CGFX_ARENA_DEMO. Wild encounters stay Random/0 without a read. Every
    // later Choice commit uses the stored pair, never the cart.
    duel::Persona duelPersona_;
    uint8_t duelReadRate_;

    void duelCommitOpponent();
    void duelRecordHistory(uint8_t type);
    bool duelResolveRound();

  public:
    // True once per fresh duel Choice so the flow can rebuild its menu on the
    // transition (transition-time FX reads only, never per frame).
    bool consumeChoiceEntry();
    // True once when the duel result dwell begins, so the flow can prepare the
    // feedback captions on the transition rather than per frame.
    bool consumeResultEntry();
    const uint8_t *resultSpecies() const { return resultSpecies_; }
    bool isResultDwell() const { return cursor_.phase == SessionPhase::Result; }
    // Elapsed Result-dwell frames (0..67), or 255 outside the dwell, for the
    // optional compact result presentation. Resident only.
    uint8_t duelResultTick() const {
        return cursor_.phase == SessionPhase::Result
            ? static_cast<uint8_t>(68u - cursor_.next) : 255u;
    }
    // Encounter persona/rate the Choice commit uses (pinned by the session
    // suites; inline so unused shipping calls cost nothing).
    duel::Persona duelPersona() const { return duelPersona_; }
    uint8_t duelReadRate() const { return duelReadRate_; }
    // True while the feedback UI arm must be drawn: the result dwell and the
    // pending terminal-exit frame (the menu arm is stale by then).
    bool duelFeedbackActive() const {
        return cursor_.phase == SessionPhase::Result ||
               cursor_.phase == SessionPhase::Terminal;
    }
};

#ifdef __AVR__
// The duel session keeps the existing overlay: BattleSession + 27-byte UI must
// stay within the 191-byte BattleMode / 193-byte ModeState union.
static_assert(sizeof(BattleSession) <= 164, "duel session must fit the battle overlay");
#endif

} // namespace battle
