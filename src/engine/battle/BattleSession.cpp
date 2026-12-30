#include "BattleSession.hpp"
#include <avr/pgmspace.h>
#include <string.h>

#include "BattleSetup.hpp"
#include "Resolve.hpp"
#include "../../item/ConsumableDef.hpp"
#include "../../item/Inventory.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../player/Player.hpp"
#include "DuelKernel.hpp"
#include "DuelView.hpp"
#if defined(CGFX_DUEL_BATTLE)
#include "../../lib/FxRead.hpp"
#include "../../fxdata.h"
#if defined(__AVR__)
// Resident chart cache for the canonical AVR duel route; loaded once per
// encounter.
namespace duel {
uint8_t duelChart[TYPE_COUNT * TYPE_COUNT];
}
#endif

// One folded-active-type accessor for play and display (declared in
// DuelView.hpp). The packed pair is precomputed by Tools (A06), so this only
// unpacks it: type1 keeps primary order in out[0], the secondary nibble is
// already collapsed/absent when 15, and NONE yields NO_TYPE.
namespace duel {
__attribute__((noinline)) uint8_t activeTypes(uint8_t pair, uint8_t *out)
{
    const uint8_t first = pair & 0x0F;
    const uint8_t second = pair >> 4;
    out[0] = first;
    // Tools already collapsed a duplicate secondary into 15.
    if (second == 0x0F) return 1;
    out[1] = second;
    return 2;
}
} // namespace duel
#endif

#ifndef CGFX_BATTLE_AUTO_REPLACE
#define CGFX_BATTLE_AUTO_REPLACE 0
#endif
#if CGFX_BATTLE_AUTO_REPLACE != 0 && CGFX_BATTLE_AUTO_REPLACE != 1
#error "CGFX_BATTLE_AUTO_REPLACE must be 0 or 1"
#endif

extern Player player;

namespace battle {
namespace {

constexpr uint8_t SIDE_COUNT = 2;
constexpr uint8_t NEXT_COMPLETE = 3;

uint8_t sideIndex(Side side)
{
    return static_cast<uint8_t>(side);
}

BattleAction skipAction()
{
    return {ActionKind::Skip, 255};
}

// Authored encounter persona/rate (jp8.11.28). The session reads the current
// trainer row's generated DuelData pair exactly once at encounter entry and
// keeps it for every Choice commit, so chooseAction stays pure and no frame
// re-reads the cart. Wild encounters never read: Random/0. The arena demo
// bootstrap installs its own authored demo preset at entry instead of a
// trainer row (its preset owns the demo window).
#if defined(CGFX_DUEL_BATTLE)
duel::Persona duelTrainerPersona(uint8_t trainerId)
{
#if defined(CGFX_ARENA_DEMO)
    (void)trainerId;
    const uint8_t persona = FxRead::indexed8(DuelData::duelDemoPersona, 0);
    return static_cast<duel::Persona>(persona);
#else
    const uint8_t persona = FxRead::indexed8(DuelData::duelTrainerPersona, trainerId);
    return static_cast<duel::Persona>(persona);
#endif
}

uint8_t duelTrainerReadRate(uint8_t trainerId)
{
#if defined(CGFX_ARENA_DEMO)
    (void)trainerId;
    const uint8_t rate = FxRead::indexed8(DuelData::duelDemoRate, 0);
    return rate;
#else
    const uint8_t rate = FxRead::indexed8(DuelData::duelTrainerRate, trainerId);
    return rate;
#endif
}
#endif // CGFX_DUEL_BATTLE

// The pick menu stays visible until reveal. At 52 FPS leave one steady
// update between commit and reveal (~38 ms total), then 1.31 s for feedback.
constexpr uint8_t DUEL_CONCEAL_TICKS = 2;
constexpr uint8_t DUEL_RESULT_TICKS = 68;
// Both 16-frame effects must finish before a repeat clash can be skipped.
constexpr uint8_t MIN_CLASH_TICKS = 32;

// Options are the active member's set mask bits in ascending type order.
uint8_t duelUsableOptionCount(const BattleState &state, uint8_t side)
{
    return duel::maskOptionCount(state.active[side].attackMask);
}

uint8_t duelOptionType(const BattleState &state, uint8_t side, uint8_t option)
{
    return duel::maskOptionType(state.active[side].attackMask, option);
}

} // namespace

BattleSession::BattleSession()
    : state_{}, result_{}, cursor_{}, rng_{},
      duelPersona_{duel::Persona::Random},
      duelReadRate_{0}
{
    cursor_.phase = SessionPhase::Inactive;
}

#if defined(TEST) || defined(FX_READ_COUNTER)
void BattleSession::setRng(Rng rng)
{
    rng_ = rng;
}
#endif

__attribute__((noinline)) void BattleSession::beginChoice()
{
    cursor_.phase = SessionPhase::Choice;
    cursor_.flags = 1u;
    state_.feedback = 0;
    state_.first = duel::firstMover(state_.active[0].speed,
                                    state_.active[1].speed, state_.round);
    state_.healed = 0;
    duelCommitOpponent();
}

void BattleSession::beginWild(uint8_t id, uint8_t level, bool gatherable,
                              uint8_t tierRate, bool guided)
{
    (void)guided; // P11 retired the guided deposit lesson
    ::battle::beginWild(state_, id, level, gatherable, tierRate);
    // P04: read the opponent's (item, percent) draw pair once at entry into
    // the gauge bytes setup just cleared; every later turn reuses the
    // resident pair and never touches the cart. Absent rows stay 255/0.
    state_.gather.drawItem = 255;
    state_.gather.drawChance = 0;
#if defined(CGFX_DUEL_BATTLE)
    if (!state_.over) {
        uint8_t pair[2];
        FxRead::bytes(Rewards::drawPair + static_cast<uint16_t>(id) * 2, pair, 2);
        state_.gather.drawItem = pair[0];
        state_.gather.drawChance = pair[1];
        FxReadCounter::transitionExact(1); // the one resident pair load
    }
#endif
    duelPersona_ = duel::Persona::Random; // wild never reads a persona
    duelReadRate_ = 0;
    finishEncounterEntry();
}

void BattleSession::beginTrainer(uint8_t id)
{
    ::battle::beginTrainer(state_, id);
    // Trainers never gather (plan: boss 24 included); pin the pair absent so
    // no acceptance path can roll or grant against a trainer row.
    state_.gather.drawItem = 255;
    state_.gather.drawChance = 0;
    // The authored persona/rate is read once here, at encounter entry, and
    // approved as its own transition lookup; every later Choice reuses the
    // stored pair. The arena demo reads its own preset pair instead of a row.
#if defined(CGFX_DUEL_BATTLE)
    duelPersona_ = duelTrainerPersona(state_.trainerId);
    duelReadRate_ = duelTrainerReadRate(state_.trainerId);
    FxReadCounter::transitionExact(2);
#endif
    finishEncounterEntry();
}

__attribute__((noinline)) void BattleSession::finishEncounterEntry()
{
    resetActionResult(result_);
#if defined(CGFX_DUEL_BATTLE) && defined(__AVR__)
    FxRead::bytes(duelChartFixture, duel::duelChart, sizeof(duel::duelChart));
    FxReadCounter::transitionExact(1); // the one resident chart load
#endif
    duelHistoryCount_ = 0; // history resets per encounter
    state_.round = 1;
    state_.reveal[0] = state_.reveal[1] = duel::NO_TYPE;
    if (state_.over) {
        // No living lead at entry. Return directly to defeat recovery.
        result_.outcome = Outcome::Lose;
        cursor_.flags = 0;
        cursor_.phase = SessionPhase::Terminal;
    } else beginChoice();
}

#ifndef CGFX_BATTLE_COMPACT_RESULT
void BattleSession::captureState(ActionResult &out) const
{
    for (uint8_t side = 0; side < SIDE_COUNT; ++side) {
        out.speciesBefore[side] = state_.active[side].id;
        out.maxHpBefore[side] = state_.active[side].maxHp;
        out.hpBefore[side] = state_.active[side].hp;
        out.hpAfter[side] = state_.active[side].hp;
    }
    out.progressBefore = state_.gather.progress;
    out.progressAfter = state_.gather.progress;
}
#endif

void BattleSession::beginResultIfNeeded()
{
    if (result_.kind != ResultKind::None) return;
    resetActionResult(result_);
#ifndef CGFX_BATTLE_COMPACT_RESULT
    captureState(result_);
#endif
    result_.kind = ResultKind::EndTurn;
    result_.actor = Side::Player;
    result_.outcome = Outcome::Lose;
    state_.over = true;
    cursor_.next = NEXT_COMPLETE;
}

bool BattleSession::needsReplacement(Side side) const
{
    const uint8_t index = sideIndex(side);
    if (index >= SIDE_COUNT || state_.active[index].hp != 0) return false;
    return !sideDefeated(state_, side);
}

uint8_t BattleSession::firstLiveBenchSlot(Side side) const
{
    const uint8_t index = sideIndex(side);
    const uint8_t active = state_.activeSlot[index];
    if (state_.partyCount[index] > 1 && state_.bench[index][0].hp)
        return active == 0;
    if (state_.partyCount[index] > 2 && state_.bench[index][1].hp)
        return active == 2 ? 1 : 2;
    return duel::NO_SLOT;
}

bool BattleSession::submitPlayerAction(BattleAction action)
{
    if (state_.over) return false;
    if (action.kind == ActionKind::UseItem) {
        // jp8.5.21: the committed Choice transition validates the authored
        // consumable, takes it exactly once and keeps its heal amount for the
        // round. Empty/default inventory rows, a KO or full-HP target, and the
        // retired Cure/Charge effects refuse the turn without spending the item
        // or letting the committed opponent action run. Lures and key items are
        // not battle consumables and never reach here.
        if (action.index >= item::CONSUMABLE_COUNT) return false;
        item::Inventory *bag = item::battleInventory();
        if (bag == nullptr || bag->consumables[action.index] == 0) return false;
        const uint8_t playerSide = static_cast<uint8_t>(Side::Player);
        const uint8_t hp = state_.active[playerSide].hp;
        // Full HP refuses by owner policy (2026-11-15); a KO active must never
        // be revived. Both refuse before the item metadata is even read.
        if (hp == 0 || hp >= state_.active[playerSide].maxHp) return false;
        const item::ConsumableDef def = item::readConsumableDef(action.index);
        FxReadCounter::transitionExact(1); // the one metadata read of this use
        if (def.kind != static_cast<uint8_t>(item::ConsumableKind::Heal))
            return false;
        --bag->consumables[action.index];
        const uint8_t missing = state_.active[playerSide].maxHp - hp;
        state_.healed = def.arg < missing ? def.arg : missing;
    }
    if (action.kind == ActionKind::Gather) {
        // P04: the accepted Choice input owns the whole gather transaction,
        // exactly like the UseItem take above. Eligibility and the full-stack
        // gate refuse here with no roll and no turn; a valid attempt takes
        // precisely one roll(100) against the resident pair and, on a hit,
        // grants one lure immediately (retained through the opponent reply,
        // escape or defeat). Feedback playback later only reads the attempt.
        const uint8_t itemId = state_.gather.drawItem;
        const uint8_t chance = state_.gather.drawChance;
        GatherAttempt refused = GatherAttempt::None;
        item::Inventory *bag = nullptr;
        if (state_.trainer || !state_.gatherable || state_.drawn != 0 ||
            itemId == 255 || chance == 0) {
            refused = GatherAttempt::Unavailable;
        } else if ((bag = item::battleInventory()) == nullptr) {
            refused = GatherAttempt::Unavailable;
        } else if (item::inventoryCount(*bag, item::ItemKind::Lure, itemId) >=
                   item::COUNT_MAX) {
            refused = GatherAttempt::Full;
        }
        if (refused != GatherAttempt::None) {
            resetActionResult(result_);
            result_.kind = ResultKind::Gather;
            result_.actor = Side::Player;
            result_.gatherAttempt = refused;
            return false;
        }
        if (rng_.roll(100) < chance) {
            // The gate above proved a free slot, so the add lands exactly one.
            item::inventoryAdd(*bag, item::ItemKind::Lure, itemId, 1);
            state_.drawn = 1; // one success per battle, then disabled
        }
    }
    cursor_.playerAction = action;
    cursor_.flags = 0;
    if (action.kind == ActionKind::Escape) {
        // Wild escape is immediate: resolve on the acceptance frame, no
        // concealed interval.
        duelCommittedOpponent_.kind = duel::ActionKind::Wait;
        duelResolveRound();
    } else {
        // Accept the pick, then hold the brief concealed interval before
        // revealing and resolving.
        cursor_.next = DUEL_CONCEAL_TICKS;
        cursor_.phase = SessionPhase::Concealed;
    }
    return true;
}

bool BattleSession::submitIntent(MenuIntent intent)
{
    if (cursor_.phase == SessionPhase::Choice) {
        BattleAction action = skipAction();
        switch (intent.kind) {
        case MenuIntentKind::SelectMove:
            // Duel has no PP: the pick-row index selects one of the active
            // member's set mask bits (ascending type order); an index past the
            // option count is not selectable.
            if (intent.index >= duelUsableOptionCount(
                                    state_, static_cast<uint8_t>(Side::Player)))
                return false;
            action = {ActionKind::Attack, intent.index};
            break;
        case MenuIntentKind::SelectParty:
            if (!canSwitch(state_, Side::Player, intent.index)) return false;
            action = {ActionKind::Switch, intent.index};
            break;
        case MenuIntentKind::SelectItem:
            // index is the consumable id; validation and the one-time take
            // happen on the committed transition in submitPlayerAction.
            action = {ActionKind::UseItem, intent.index};
            break;
        case MenuIntentKind::Pass:
            break;
        case MenuIntentKind::Gather:
            action = {ActionKind::Gather, 0};
            break;
        case MenuIntentKind::Escape:
            if (state_.trainer) return false;
            action = {ActionKind::Escape, 0};
            break;
        case MenuIntentKind::None:
        case MenuIntentKind::Back:
        default:
            return false;
        }
        return submitPlayerAction(action);
    }

// Duel always promotes during resolution and never enters Replacement.
#if !CGFX_BATTLE_AUTO_REPLACE && !defined(CGFX_DUEL_BATTLE)
    if (cursor_.phase == SessionPhase::Replacement &&
        needsReplacement(Side::Player) &&
        intent.kind == MenuIntentKind::SelectParty) {
#ifndef __AVR__
        // Keep direct native intent tests checked; the shipping replacement
        // menu only emits living original slots from this paused phase.
        if (!canSwitch(state_, Side::Player, intent.index)) return false;
#endif
        cursor_.playerAction = {ActionKind::Switch, intent.index};
        cursor_.phase = SessionPhase::Ready;
        return true;
    }
#endif
    return false;
}

void BattleSession::duelRecordHistory(uint8_t type)
{
    if (duelHistoryCount_ < duel::HISTORY_CAP) {
        duelHistory_[duelHistoryCount_++] = type;
        return;
    }
    for (uint8_t i = 1; i < duel::HISTORY_CAP; ++i)
        duelHistory_[i - 1] = duelHistory_[i];
    duelHistory_[duel::HISTORY_CAP - 1] = type;
}

// A non-attacking side deals zero damage. Unpack the target only when
// needed, after the first actor has had a chance to switch.
static uint8_t attackModifier(uint8_t move, uint8_t defender)
{
    if (move == duel::NO_TYPE) return 0;
    // Missing second type (15) is a neutral relation. Any win takes
    // precedence over a loss, otherwise both must be neutral for full damage.
    const uint8_t second = defender >> 4;
    const uint8_t primary = duel::relation(move, defender & 15);
    const uint8_t secondary = duel::relation(move, second);
    if ((primary | secondary) & duel::REL_WIN) return duel::MOD_BONUS;
    return 1 + (primary & secondary);
}

// Choose once on entering Choice, using only prior reveals and public teams.
void BattleSession::duelCommitOpponent()
{
    uint8_t mask = state_.active[1].attackMask;
    duelCommittedOpponent_ = {duel::ActionKind::Wait, duel::NO_SLOT};
    if (!mask) return;

    const bool reads = duelPersona_ != duel::Persona::Random &&
                       rng_.roll(100) < duelReadRate_;
    uint8_t counter = 0;
    if (reads) {
        const uint8_t guessed = duel::predictPlayerType(
            duelHistory_, duelHistoryCount_, duelPersona_, rng_);
        if (guessed != duel::NO_TYPE) counter = duel::counterMask(guessed);
        if (!(counter & mask)) {
            // The bench is already in original-slot order. No counter on
            // either reserve means a uniform draw over all active options.
            for (uint8_t i = 0; i < PARTY_SIZE - 1; ++i) {
                const BenchSlot &slot = state_.bench[1][i];
                if (slot.hp && (slot.attackMask & counter)) {
                    const uint8_t target = i + (i >= state_.activeSlot[1]);
                    duelCommittedOpponent_ = {duel::ActionKind::Switch, target};
                    return;
                }
            }
        }
    }

    // Both policies select uniformly from their highest tier, preserving
    // ascending option order and consuming just one bounded draw.
    uint8_t pool[duel::OPTION_CAP];
    uint8_t best = 0, count = 0, option = 0;
    for (uint8_t type = 0; mask; ++type, mask >>= 1, counter >>= 1) {
        if (!(mask & 1)) continue;
        const uint8_t tier = reads ? counter & 1
            : attackModifier(type, state_.active[0].duelTypes);
        if (tier > best) {
            best = tier;
            count = 0;
        }
        if (tier == best) pool[count++] = option;
        ++option;
    }
    duelCommittedOpponent_ = {duel::ActionKind::Attack, pool[rng_.roll(count)]};
}

void BattleSession::duelResolveRound()
{
    const BattleAction player = cursor_.playerAction;
    const duel::Action foe = duelCommittedOpponent_;
    // Items and Gather precede any foe action, including a voluntary switch.
    // Take the snapshot in that same order so the original foe stays visible
    // through the heal. Escape never grants the opponent an action.
    if (player.kind == ActionKind::UseItem || player.kind == ActionKind::Gather ||
        player.kind == ActionKind::Escape) state_.first = 0;
    const uint8_t first = state_.first;
    const uint8_t second = first ^ 1;
    state_.switched[0] = player.kind == ActionKind::Switch ? player.index + 1 : 0;
    state_.switched[1] = foe.kind == duel::ActionKind::Switch ? foe.index + 1 : 0;
    state_.active[0].hp += state_.healed;

    // Switch priority belongs to the outgoing member. Keep its original slot
    // for a fast switch that loses the incoming member.
    const uint8_t original = state_.activeSlot[first];
    if (state_.switched[first]) applySwitch(state_, first, state_.switched[first] - 1);

    resetActionResult(result_);
    result_.kind = ResultKind::Attack;
    result_.index = player.index;
    state_.reveal[0] = player.kind == ActionKind::Attack
        ? duelOptionType(state_, 0, player.index) : duel::NO_TYPE;
    state_.reveal[1] = foe.kind == duel::ActionKind::Attack
        ? duelOptionType(state_, 1, foe.index) : duel::NO_TYPE;
    if (state_.reveal[0] != duel::NO_TYPE) duelRecordHistory(state_.reveal[0]);

    const uint8_t pm = attackModifier(state_.reveal[0], state_.active[1].duelTypes);
    const uint8_t fm = attackModifier(state_.reveal[1], state_.active[0].duelTypes);
    uint8_t rel = duel::NO_TYPE;
    uint8_t playerBase = state_.switched[1] ? duel::DMG_SWITCH : duel::DMG_WIN;
    uint8_t foeBase = state_.switched[0] ? duel::DMG_SWITCH : duel::DMG_WIN;
    duel::Feedback feedback;
    if (pm && fm) {
        rel = duel::relation(state_.reveal[0], state_.reveal[1]);
        feedback = duel::Feedback::Trade;
        playerBase = duel::clashBase(rel);
        foeBase = duel::clashBase(duel::REL_WIN - rel);
    } else if (player.kind == ActionKind::Gather) {
        result_.kind = ResultKind::Gather;
        // Acceptance required a clear one-draw gate. Only this roll can set it.
        result_.gatherAttempt = state_.drawn ? GatherAttempt::Hit : GatherAttempt::Miss;
        if (state_.drawn) {
            result_.index = state_.gather.drawItem;
            feedback = duel::Feedback::Gathered;
        } else feedback = duel::Feedback::Gather;
    } else if (player.kind == ActionKind::Escape) {
        result_.kind = ResultKind::Escape;
        result_.outcome = Outcome::Escaped;
        state_.over = true;
        feedback = duel::Feedback::Escape;
    } else {
        if (player.kind == ActionKind::UseItem) result_.kind = ResultKind::UseItem;
        feedback = pm || fm ? duel::Feedback::DefaultWin
            : state_.switched[0] && state_.switched[1] ? duel::Feedback::Swap
            : duel::Feedback::Wait;
    }

    state_.damage[0] = duel::scaleDamage(foeBase, fm);
    state_.damage[1] = duel::scaleDamage(playerBase, pm);
#if CGFX_FAST_TYPE_WIN
    if (rel == (first ? duel::REL_LOSE : duel::REL_WIN)) state_.damage[first] = 0;
#endif

    memcpy(state_.hit, state_.active, sizeof(state_.hit));
    memcpy(state_.hitSlot, state_.activeSlot, sizeof(state_.hitSlot));
    // Hit the slower body first. A faint ends the exchange immediately,
    // even when a replacement is ready to take the next turn.
    for (uint8_t side = second; ; side = first) {
        Combatant &body = state_.active[side];
        const uint8_t hit = state_.damage[side];
        if (hit >= body.hp) {
            state_.damage[side] = body.hp;
            body.hp = 0;
            if (side == second) state_.damage[first] = 0;
            result_.flags = side ? OPPONENT_FAINTED : PLAYER_FAINTED;
            if (side == second && state_.switched[side]) break;
            const uint8_t next = state_.switched[side]
                ? original : firstLiveBenchSlot(static_cast<Side>(side));
            if (next != duel::NO_SLOT) applySwitch(state_, side, next);
            else {
                state_.over = true;
                result_.outcome = side ? Outcome::Win : Outcome::Lose;
                feedback = side ? duel::Feedback::Win : duel::Feedback::Lose;
            }
            break;
        }
        body.hp -= hit;
        if (side == first) break;
    }
    if (state_.switched[second]) applySwitch(state_, second, state_.switched[second] - 1);
    state_.feedback = static_cast<uint8_t>(feedback);
    cursor_.flags |= 2u;
    cursor_.next = DUEL_RESULT_TICKS;
    cursor_.phase = SessionPhase::Result;
}

bool BattleSession::consumeChoiceEntry()
{
    const bool fresh = (cursor_.flags & 1u) != 0;
    cursor_.flags &= static_cast<uint8_t>(~1u);
    return fresh;
}

bool BattleSession::consumeResultEntry()
{
    const bool entered = (cursor_.flags & 2u) != 0;
    cursor_.flags &= static_cast<uint8_t>(~2u);
    return entered;
}

bool BattleSession::advance(bool freshA)
{
    const bool concealed = cursor_.phase == SessionPhase::Concealed;
    if (!concealed && cursor_.phase != SessionPhase::Result) return false;
    // Trade covers all two-attack clashes. Keep the
    // first attack of each encounter and every faint at the full dwell.
    if (--cursor_.next &&
        !(freshA && !concealed && cursor_.next <= DUEL_RESULT_TICKS - MIN_CLASH_TICKS &&
          duelHistoryCount_ > 1 && !result_.flags &&
          state_.feedback == static_cast<uint8_t>(duel::Feedback::Trade)))
        return false;

    if (concealed) {
        duelResolveRound();
    } else if (result_.outcome != Outcome::None) {
        syncPlayerHp();
        cursor_.phase = SessionPhase::Terminal;
    } else {
        // Auto-promotion completed before the result dwell.
        ++state_.round;
        beginChoice();
    }
    // The duel has no sequential resolver/AI/status/PP loop to fall through to.
    return false;
}

void BattleSession::finishNormalResult()
{
    // Replacements after EndTurn complete before opening a fresh choice. The
    // cursor stays at COMPLETE while those switch results are presented.
    if (result_.kind == ResultKind::EndTurn || cursor_.next == NEXT_COMPLETE) {
        beginChoice();
        return;
    }
    cursor_.phase = SessionPhase::Ready;
}

void BattleSession::finishPresentation()
{
    if (cursor_.phase != SessionPhase::Presenting) return;

    if (result_.outcome != Outcome::None || state_.over) {
        syncPlayerHp();
        cursor_.phase = SessionPhase::Terminal;
        cursor_.next = NEXT_COMPLETE;
        return;
    }

    if (needsReplacement(Side::Player) || needsReplacement(Side::Opponent)) {
        cursor_.playerAction = skipAction();
        cursor_.phase = SessionPhase::Replacement;
        return;
    }

    finishNormalResult();
}

const ActionResult &BattleSession::result() const
{
    return result_;
}

bool BattleSession::isActive() const
{
    return cursor_.phase != SessionPhase::Inactive;
}

bool BattleSession::awaitingReplacement() const
{
#if CGFX_BATTLE_AUTO_REPLACE || defined(CGFX_DUEL_BATTLE)
    return false;
#else
    return cursor_.phase == SessionPhase::Replacement &&
           needsReplacement(Side::Player);
#endif
}

bool BattleSession::isPresenting() const
{
    return cursor_.phase == SessionPhase::Presenting;
}

bool BattleSession::awaitingPlayer() const
{
    return cursor_.phase == SessionPhase::Choice || awaitingReplacement();
}

bool BattleSession::exitReady() const
{
    return cursor_.phase == SessionPhase::Terminal;
}

void BattleSession::syncPlayerHp()
{
    const uint8_t side = static_cast<uint8_t>(Side::Player);
    const uint8_t count = state_.partyCount[side] > PARTY_SIZE
        ? PARTY_SIZE : state_.partyCount[side];
    const uint8_t activeSlot = state_.activeSlot[side];
    // Battle indices are dense over occupied members (see BattleSetup);
    // walk the real roster with the same occupancy scan so HP lands on the
    // real slots and vacancies keep their zero HP untouched.
    uint8_t bench = 0;
    uint8_t compact = 0;
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) {
        if (!player.party[slot].occupied()) continue;
        if (compact >= count) break;
        if (compact == activeSlot) {
            player.creatureHPs[slot] = state_.active[side].hp;
        } else {
            player.creatureHPs[slot] = state_.bench[side][bench].hp;
            ++bench;
        }
        ++compact;
    }
}

BattleView BattleSession::view() const
{
    BattleView out = {};
    for (uint8_t side = 0; side < SIDE_COUNT; ++side) {
        const Combatant &active = state_.active[side];
        out.partyCount[side] = state_.partyCount[side] > PARTY_SIZE
            ? PARTY_SIZE : state_.partyCount[side];
        out.activeSlot[side] = state_.activeSlot[side];
        if (out.partyCount[side] != 0 &&
            out.activeSlot[side] < out.partyCount[side]) {
            out.active[side] = {active.id, active.hp, active.maxHp};
        } else {
            out.active[side] = {255, 0, 0};
        }

        uint8_t bench = 0;
        for (uint8_t original = 0; original < out.partyCount[side]; ++original) {
            BenchSlot slot = {};
            if (original == out.activeSlot[side]) {
                slot = active;
            } else {
                slot = state_.bench[side][bench++];
            }
            out.party[side][original] = {
                slot.id, slot.hp, static_cast<uint8_t>(slot.hp != 0)
            };
        }
    }

    for (uint8_t slot = 0; slot < 4; ++slot) {
        // The duel has no legacy move slots; the pick row reads the resident
        // attack mask directly. Every legacy cell reads empty.
        out.moveIds[slot] = 255;
        out.remainingUses[slot] = 0;
    }
    out.gatherProgress = state_.gather.progress;
    out.gatherNeed = state_.gather.need;
    return out;
}

MoveSnapshot BattleSession::moves() const
{
    MoveSnapshot out = {};
    // The duel pick row reads the resident attack mask directly; the legacy
    // 4-slot move snapshot carries no duel meaning, so every cell is empty.
    for (uint8_t slot = 0; slot < 4; ++slot) out.moveIds[slot] = 255;
    return out;
}

PartySnapshot BattleSession::partyChoices() const
{
    PartySnapshot out = {};
    const uint8_t side = static_cast<uint8_t>(Side::Player);
    const uint8_t count = state_.partyCount[side] > PARTY_SIZE
        ? PARTY_SIZE : state_.partyCount[side];
    const uint8_t activeSlot = state_.activeSlot[side];
    uint8_t bench = 0;
    for (uint8_t original = 0; original < count; ++original) {
        if (original == activeSlot) continue;
        const BenchSlot &slot = state_.bench[side][bench++];
        if (out.count < 2 && slot.hp != 0) {
            out.choices[out.count++] = {slot.id, original, slot.hp};
        }
    }
    out.forced = static_cast<uint8_t>(needsReplacement(Side::Player));
    return out;
}

ReplacementChoices BattleSession::replacementChoices() const
{
    ReplacementChoices out = {};
    const uint8_t side = static_cast<uint8_t>(Side::Player);
    const uint8_t count = state_.partyCount[side] > PARTY_SIZE
        ? PARTY_SIZE : state_.partyCount[side];
    const uint8_t activeSlot = state_.activeSlot[side];
    if (count < 2 || activeSlot >= count) return out;

    uint8_t bench = 0;
    for (uint8_t original = 0; original < count; ++original) {
        if (original == activeSlot) continue;
        const BenchSlot &member = state_.bench[side][bench++];
        if (member.hp == 0) continue;
        out.slots[out.count] = original;
        out.ids[out.count] = member.id;
        ++out.count;
    }
    return out;
}

const BattleState &BattleSession::state() const
{
    return state_;
}

#ifdef TEST
BattleState &BattleSession::stateForTest()
{
    return state_;
}
#endif

} // namespace battle
