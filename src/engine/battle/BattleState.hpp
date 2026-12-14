#pragma once

#include "BattleTypes.hpp"
#include "../../lib/Type.hpp"
#include "../../values.hpp"

namespace battle {

// UseItem carries a consumable id in index. Append only: serialized action
// values Attack through Skip remain stable; item kind is implicit.
enum class ActionKind : uint8_t {
    Attack, Switch, Gather, Escape, Skip, UseItem
};

struct BattleAction {
    ActionKind kind;
    uint8_t index;
};

struct TurnPlan {
    BattleAction action[2];
};

// Active combatant. The duel keeps only the fields it reads: the creature's
// folded 5-type attack mask (bit i = duel type i; 0 = no usable attack), built
// from the authored kit at the setup transition, and the precomputed folded
// duel type pair (A06; low nibble primary, high nibble secondary, 15 = absent).
struct Combatant {
    uint8_t id;
    uint8_t duelTypes;
    uint8_t level, hp, maxHp;
    uint8_t attackMask;
};

// Cached bench member. The duel reads only identity/level/HP (SWAP availability,
// pips, roster).
struct BenchSlot {
    uint8_t id, level, hp;
};

// P04 (piaw.5): the capture gauge bytes are reused for the opponent-dependent
// lure draw. `drawItem`/`drawChance` hold the pair read once at wild entry
// (255/0 = absent); the one-success-per-battle gate is the `drawn` spare
// flag bit below. `tierRate`/`fleeTurns` keep their bytes for the guided
// lesson gauge, which P05 retires. The legacy gauge names alias the pair
// bytes so the not-yet-retired presentation reads in
// DuelView/BattleScene/BattlePresenter keep compiling unchanged.
struct GatherState {
    union { uint8_t progress; uint8_t drawItem; };
    union { uint8_t need; uint8_t drawChance; };
    uint8_t fleeTurns;
    uint8_t tierRate;
};

struct BattleState {
    Combatant active[2];
    BenchSlot bench[2][PARTY_SIZE - 1];
    uint8_t partyCount[2], activeSlot[2];
    // Two bits per move slot, indexed by original party slot (not bench order).
    // The duel aliases it for per-member attack-type masks.
    uint8_t moveUsesSpent[2][PARTY_SIZE] = {};
    GatherState gather;
    uint8_t gatherable : 1;
    // Packet .13: the deposit `wild ... gather` lesson battle. Resident
    // for this battle only (clearState resets it at every entry); copied
    // by value into the result facts at finish so the world dispatch can
    // supply the script `guided` fact. Uses a spare bit of the existing
    // flag byte, so the 46-byte AVR contract is unchanged.
    uint8_t guided : 1;
    uint8_t trainer : 1;
    uint8_t over : 1;
    // Opponent-only guard: set when the AI switches, cleared when it acts.
    uint8_t switchLockMask : 2;
    // P04: one successful lure draw per battle. A spare bit of the existing
    // flag byte, so the 46-byte AVR contract is unchanged.
    uint8_t drawn : 1;
    uint8_t trainerId;
    // Duel compact-UI facts (CreatureGathererFX-d73i.2): the 1-based round, the
    // result caption kind (duel::Feedback), and the last round's two damage
    // amounts and two revealed move types (folded; 255 = duel::NO_TYPE).
    uint8_t round;
    uint8_t feedback;
    uint8_t damage[2];
    uint8_t reveal[2];
};

#ifdef __AVR__
static_assert(sizeof(Combatant) == 6, "duel active combatant AVR contract");
static_assert(sizeof(BenchSlot) == 3, "duel bench slot AVR contract");
static_assert(sizeof(BattleState) == 46, "duel battle state AVR contract");
#endif

} // namespace battle
