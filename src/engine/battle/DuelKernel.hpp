#pragma once
// RPS duel battle kernel (CreatureGathererFX-d73i.1, spike step 1).
//
// Hidden-simultaneous-pick, 5-type full-tournament duel over teams of three.
// Pure fixed-integer logic: no FX reads, no globals, no float. Includes the
// kernel header directly under CGFX_DUEL_BATTLE only, so legacy builds are
// byte-identical. Rules are pinned by docs/duel-system-spike-plan.md and the
// mock reference (mock/battle-mock.js, mock/matrices.js id "5").

#include <stdint.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#endif
#include "BattleRng.hpp"

namespace duel {

constexpr uint8_t TYPE_COUNT = 5;
constexpr uint8_t PARTY_MAX = 3;
constexpr uint8_t HISTORY_CAP = 8;
constexpr uint8_t OPTION_CAP = 5;

// Duel types in mock/matrices.js id "5" order.
enum class DType : uint8_t {
    Spirit = 0,
    Water = 1,
    Earth = 2,
    Fire = 3,
    Plant = 4,
    None = 255,
};

// Fold an authored 8-type id (src/lib/Type.hpp order: SPIRIT0 WATER1 WIND2
// EARTH3 FIRE4 LIGHTNING5 PLANT6 ELDER7) to the 5 duel types.
// lightning->fire, wind->water, elder->spirit; the rest stay.
inline uint8_t foldType(uint8_t authoredType)
{
    static const uint8_t fold[8] = {0, 1, 1, 2, 3, 3, 4, 0};
    return authoredType < 8 ? fold[authoredType] : static_cast<uint8_t>(DType::None);
}

enum : uint8_t { REL_LOSE = 0, REL_TRADE = 1, REL_WIN = 2 };

#if defined(CGFX_DUEL_BATTLE) && defined(__AVR__)
// Canonical AVR duel relation source (selected by the step-1 whole-image A/B):
// the 25-cell chart is loaded once at encounter entry into a resident buffer and
// every lookup reads RAM. Semantics are identical to the PROGMEM win masks,
// which remain for host/native kernel tests. Evidence in build/reports/d73i/.
extern uint8_t duelChart[TYPE_COUNT * TYPE_COUNT];
__attribute__((noinline)) inline uint8_t relation(uint8_t moveType, uint8_t defendType)
{
    if (moveType >= TYPE_COUNT || defendType >= TYPE_COUNT) return REL_TRADE;
    return duelChart[static_cast<uint8_t>(moveType * TYPE_COUNT + defendType)];
}
#else
// Five PROGMEM win masks: bit b of entry t is set when type t beats type b.
// Relation is the full tournament's 10 edges; the lose relation is the mirror.
#ifdef __AVR__
constexpr uint8_t WIN_MASKS[TYPE_COUNT] PROGMEM = {0x08, 0x0D, 0x19, 0x10, 0x03};
inline uint8_t winMask(uint8_t type)
{
    return type < TYPE_COUNT ? pgm_read_byte(&WIN_MASKS[type]) : 0;
}
#else
constexpr uint8_t WIN_MASKS[TYPE_COUNT] = {0x08, 0x0D, 0x19, 0x10, 0x03};
inline uint8_t winMask(uint8_t type)
{
    return type < TYPE_COUNT ? WIN_MASKS[type] : 0;
}
#endif

// Relation of a move type against a defending creature type (0/1/2).
inline uint8_t relation(uint8_t moveType, uint8_t defendType)
{
    if (moveType >= TYPE_COUNT || defendType >= TYPE_COUNT) return REL_TRADE;
    if ((winMask(moveType) >> defendType) & 1u) return REL_WIN;
    if ((winMask(defendType) >> moveType) & 1u) return REL_LOSE;
    return REL_TRADE;
}
#endif

// Columns of the win chart. Bit t marks an attack that beats the guess.
inline uint8_t counterMask(uint8_t guessed)
{
#ifdef __AVR__
    static const uint8_t counters[] PROGMEM = {0x16, 0x10, 0x02, 0x07, 0x0c};
    return pgm_read_byte(counters + guessed);
#else
    constexpr uint8_t counters[] = {0x16, 0x10, 0x02, 0x07, 0x0c};
    return counters[guessed];
#endif
}

// All bases are positive and even. Count modifiers in half units so every
// product is exact and fits in a byte, including 14 x 1.5.
enum : uint8_t { DMG_WIN = 14, DMG_CHIP = 2, DMG_TRADE = 6, DMG_SWITCH = 6 };
enum : uint8_t { MOD_HALF = 1, MOD_SAME = 2, MOD_BONUS = 3 };

inline uint8_t scaleDamage(uint8_t base, uint8_t halfUnits)
{
    return static_cast<uint8_t>((base / 2) * halfUnits);
}

// Advantage-first creature-type matchup: any beaten defender type gives x1.5,
// otherwise any losing type gives x0.5, otherwise x1. No multiplied dual
// weakness, matching the mock.
inline uint8_t creatureModifier(uint8_t moveType, const uint8_t *types,
                                uint8_t typeCount)
{
    uint8_t mod = MOD_SAME;
    for (uint8_t i = 0; i < typeCount; ++i) {
        const uint8_t rel = relation(moveType, types[i]);
        if (rel == REL_WIN) return MOD_BONUS;
        if (rel == REL_LOSE) mod = MOD_HALF;
    }
    return mod;
}

struct Member {
    uint8_t id;
    uint8_t typeCount;      // 1 or 2 distinct folded types
    uint8_t types[2];
    uint8_t hp;
    uint8_t maxHp;
    // Folded 5-type attack mask (bit i = duel type i). 0 = no usable attack.
    uint8_t attackMask;
    uint8_t speed;
};

struct Side {
    Member members[PARTY_MAX];
    uint8_t count;
    uint8_t active;         // original slot index of the active member
};

enum class ActionKind : uint8_t { Attack = 0, Switch = 1, Wait = 2 };

struct Action {
    ActionKind kind;
    uint8_t index; // attack: option index; switch: target original slot
};

enum class Persona : uint8_t { Random = 0, Reader = 1, Frequency = 2, AntiRepeat = 3 };

enum class Outcome : uint8_t {
    None = 0, Win = 1, Lose = 2, Draw = 3, Gathered = 4, Escaped = 5, Fled = 6
};

struct State {
    Side sides[2];
    uint8_t history[HISTORY_CAP]; // last revealed player attack types
    uint8_t historyCount;
    Outcome outcome;
    uint8_t round;
};

enum : uint8_t { NO_TYPE = 255, NO_SLOT = 255 };

// One option per set bit of a folded attack mask, in ascending type order
// (bits 0..4 = [spirit, water, earth, fire, plant]). A member with a cleared
// mask has no usable attack (WAIT).
#ifdef __AVR__
__attribute__((noinline))
#endif
inline uint8_t maskOptionCount(uint8_t attackMask)
{
    attackMask &= 0x1Fu;
    uint8_t count = 0;
    while (attackMask != 0) {
        count = static_cast<uint8_t>(count + (attackMask & 1u));
        attackMask >>= 1;
    }
    return count;
}

#ifdef __AVR__
__attribute__((noinline))
#endif
inline uint8_t maskOptionType(uint8_t attackMask, uint8_t option)
{
    attackMask &= 0x1Fu;
    for (uint8_t bit = 0; attackMask; ++bit, attackMask >>= 1) {
        if (!(attackMask & 1)) continue;
        if (option == 0) return bit;
        --option;
    }
    return NO_TYPE;
}

struct RoundResult {
    uint8_t first;
    uint8_t kind[2];            // ActionKind value per side
    uint8_t damage[2];          // pre-hit HP removed from the resolving member
    uint8_t hpBefore[2];        // struck member HP before the hit
    uint8_t activeId[2];        // struck member species/preset id
    uint8_t previousActive[2];  // outgoing original slot when the side switched
    uint8_t relation;           // REL_* when both attacked, else NO_TYPE
};

inline bool sideAlive(const State &state, uint8_t side)
{
    for (uint8_t i = 0; i < state.sides[side].count; ++i)
        if (state.sides[side].members[i].hp != 0) return true;
    return false;
}

inline uint8_t firstLivingSlot(const State &state, uint8_t side)
{
    for (uint8_t i = 0; i < state.sides[side].count; ++i)
        if (state.sides[side].members[i].hp != 0) return i;
    return NO_SLOT;
}

// Promote after a faint. `preferred` restores a KO'd incoming swap when it is
// still living; otherwise the first living original slot is promoted.
inline void syncActive(State &state, uint8_t side, uint8_t preferred)
{
    Side &s = state.sides[side];
    if (s.members[s.active].hp != 0) return;
    if (preferred != NO_SLOT && preferred < s.count &&
        s.members[preferred].hp != 0) {
        s.active = preferred;
        return;
    }
    const uint8_t slot = firstLivingSlot(state, side);
    if (slot != NO_SLOT) s.active = slot;
}

inline void recordPlayerHistory(State &state, uint8_t type)
{
    if (state.historyCount < HISTORY_CAP) {
        state.history[state.historyCount] = type;
        ++state.historyCount;
        return;
    }
    for (uint8_t i = 1; i < HISTORY_CAP; ++i)
        state.history[i - 1] = state.history[i];
    state.history[HISTORY_CAP - 1] = type;
}

// Priority belongs to the two members that made the choices.
inline uint8_t firstMover(uint8_t playerSpeed, uint8_t foeSpeed, uint8_t round)
{
    return playerSpeed == foeSpeed ? !(round & 1) : foeSpeed > playerSpeed;
}

inline uint8_t clashBase(uint8_t rel)
{
    return rel == REL_WIN ? DMG_WIN : rel == REL_LOSE ? DMG_CHIP : DMG_TRADE;
}

inline bool cancelReply(uint8_t first, uint8_t rel, uint8_t hit, uint8_t hp)
{
#if CGFX_FAST_TYPE_WIN
    if (rel == (first ? REL_LOSE : REL_WIN)) return true;
#else
    (void)first;
    (void)rel;
#endif
    return hit >= hp;
}

// Reveal both picks, then hit the exposed body. A slower switch completes
// even if that body faints. Only a fast switch can lose the incoming member.
inline Outcome resolveRound(State &state, const Action actions[2],
                            battle::Rng &rng, RoundResult &out)
{
    (void)rng;
    if (!state.round) state.round = 1;
    const uint8_t first = out.first = firstMover(
        state.sides[0].members[state.sides[0].active].speed,
        state.sides[1].members[state.sides[1].active].speed, state.round);
    if (++state.round == 0) state.round = 2;
    const uint8_t second = first ^ 1;
    uint8_t move[2] = {NO_TYPE, NO_TYPE};
    for (uint8_t side = 0; side < 2; ++side) {
        Side &team = state.sides[side];
        const Action pick = actions[side];
        out.kind[side] = static_cast<uint8_t>(pick.kind);
        out.previousActive[side] = NO_SLOT;
        if (pick.kind == ActionKind::Switch && pick.index < team.count &&
            pick.index != team.active && team.members[pick.index].hp) {
            out.previousActive[side] = team.active;
            if (side == first) team.active = pick.index;
        }
        const Member &body = team.members[team.active];
        out.hpBefore[side] = body.hp;
        out.activeId[side] = body.id;
        if (pick.kind == ActionKind::Attack)
            move[side] = maskOptionType(body.attackMask, pick.index);
    }

    out.relation = NO_TYPE;
    if (move[0] != NO_TYPE && move[1] != NO_TYPE)
        out.relation = relation(move[0], move[1]);
    for (uint8_t target = 0; target < 2; ++target) {
        const uint8_t attack = move[target ^ 1];
        const Side &team = state.sides[target];
        const Member &body = team.members[team.active];
        const uint8_t base = out.relation != NO_TYPE
            ? clashBase(target ? out.relation : REL_WIN - out.relation)
            : out.previousActive[target] != NO_SLOT ? DMG_SWITCH : DMG_WIN;
        const uint8_t hit = attack == NO_TYPE ? 0 : scaleDamage(
            base, creatureModifier(attack, body.types, body.typeCount));
        out.damage[target] = hit > body.hp ? body.hp : hit;
    }
    if (cancelReply(first, out.relation, out.damage[second], out.hpBefore[second]))
        out.damage[first] = 0;
    for (uint8_t side = 0; side < 2; ++side) {
        Side &team = state.sides[side];
        team.members[team.active].hp -= out.damage[side];
        if (side == second && out.previousActive[side] != NO_SLOT)
            team.active = actions[side].index;
        else
            syncActive(state, side, out.previousActive[side]);
    }
    if (!sideAlive(state, 0)) state.outcome = Outcome::Lose;
    else if (!sideAlive(state, 1)) state.outcome = Outcome::Win;
    return state.outcome;
}

// Persona history model. Returns the guessed player type or NO_TYPE.
inline uint8_t predictPlayerType(const uint8_t *history, uint8_t historyCount,
                                 Persona persona, battle::Rng &rng)
{
    if (historyCount == 0) return NO_TYPE;
    if (persona == Persona::Reader)
        return history[historyCount - 1];

    // Only revealed attacks enter history. Anti-repeat omits the newest
    // one unless it is the sole sample. Preserve the tie draw even for
    // a single modal type, matching the shared RNG stream.
    if (persona == Persona::AntiRepeat && --historyCount == 0) return history[0];
    uint8_t counts[TYPE_COUNT] = {};
    for (uint8_t i = 0; i < historyCount; ++i) ++counts[history[i]];

    uint8_t tied[TYPE_COUNT];
    uint8_t tiedCount = 0, bestCount = 0;
    for (uint8_t t = 0; t < TYPE_COUNT; ++t) {
        if (counts[t] > bestCount) {
            bestCount = counts[t];
            tiedCount = 0;
        }
        if (counts[t] == bestCount) tied[tiedCount++] = t;
    }
    return tied[rng.roll(tiedCount)];
}

inline uint8_t benchCounterSlot(const State &state, uint8_t guessed)
{
    const Side &s = state.sides[1];
    for (uint8_t slot = 0; slot < s.count; ++slot) {
        if (slot == s.active || s.members[slot].hp == 0) continue;
        const Member &m = s.members[slot];
        const uint8_t options = maskOptionCount(m.attackMask);
        for (uint8_t o = 0; o < options; ++o)
            if (relation(maskOptionType(m.attackMask, o), guessed) == REL_WIN)
                return slot;
    }
    return NO_SLOT;
}

// Opponent pick. Reads cached public state and revealed history only; consumes
// no FX data and no hidden pick, so navigation consumes no extra RNG.
inline Action chooseAction(const State &state, Persona persona, uint8_t readRate,
                           battle::Rng &rng)
{
    const Member &active = state.sides[1].members[state.sides[1].active];
    const uint8_t options = maskOptionCount(active.attackMask);
    if (options == 0) return {ActionKind::Wait, NO_SLOT};

    const bool reads = persona != Persona::Random &&
                       rng.roll(100) < readRate;
    if (reads) {
        const uint8_t guessed =
            predictPlayerType(state.history, state.historyCount, persona, rng);
        if (guessed != NO_TYPE) {
            uint8_t counters[OPTION_CAP];
            uint8_t count = 0;
            for (uint8_t o = 0; o < options; ++o)
                if (relation(maskOptionType(active.attackMask, o), guessed) == REL_WIN)
                    counters[count++] = o;
            if (count != 0)
                return {ActionKind::Attack, counters[rng.roll(count)]};
            const uint8_t bench = benchCounterSlot(state, guessed);
            if (bench != NO_SLOT) return {ActionKind::Switch, bench};
        }
        // A fired read with no counter falls back uniformly across every
        // attack slot; the matchup preference applies only when no read fires.
        return {ActionKind::Attack, rng.roll(options)};
    }

    // No read: prefer the best creature-matchup tier so the AI never feeds a
    // weak pick, then fall back to uniform choice across attack slots.
    const Side &player = state.sides[0];
    const Member &target = player.members[player.active];
    uint8_t bestTier = 0;
    for (uint8_t o = 0; o < options; ++o) {
        const uint8_t tier = creatureModifier(
            maskOptionType(active.attackMask, o), target.types, target.typeCount);
        if (tier > bestTier) bestTier = tier;
    }
    uint8_t pool[OPTION_CAP];
    uint8_t count = 0;
    for (uint8_t o = 0; o < options; ++o)
        if (creatureModifier(maskOptionType(active.attackMask, o), target.types,
                             target.typeCount) == bestTier)
            pool[count++] = o;
    return {ActionKind::Attack, pool[rng.roll(count)]};
}

} // namespace duel
