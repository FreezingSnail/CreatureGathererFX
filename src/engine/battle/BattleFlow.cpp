#include "BattleFlow.hpp"

#include "BattleFeedback.hpp"
#include "BattleMenu.hpp"
#include "BattleScene.hpp"
#include "BattleSession.hpp"
#include "../ModeState.hpp"
#include "../../GameState.hpp"
#include "../../audio/Audio.hpp"
#include "../../globals.hpp"
#include "../../creature/LevelCurve.hpp"
#include "../../creature/Evolution.hpp"
#include "../../save/Compaction.hpp"
#include "../../item/Inventory.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/ReadData.hpp"
#include "../../fxdata.h"
#include "../world/World.hpp"

namespace BattleFlow {
namespace {

void beginMenu(battle::BattleMode &mode) {
    ::new (static_cast<void *>(&mode.ui.menu)) battle::BattleMenu();
}

// P05: the B-page GATHER row is populated from the foe draw rule read once
// at wild entry (P04): an ordinary wild battle offers GATHER only when the
// resident pair is present (item != 255, chance != 0); trainers never do.
// The guided deposit lesson (interim until P11/P12) keeps its gatherable
// gauge row because its entry never reads a pair.
bool allowGather(const battle::BattleState &state) {
    if (state.trainer) return false;
    if (state.guided) return state.gatherable != 0;
    return state.gatherable != 0 && state.gather.drawItem != 255 &&
           state.gather.drawChance != 0;
}

// Construct the correct UI union arm in the SAME update the session enters the
// phase, so the frame's draw never reads a stale arm. Returns true when a fresh
// arm was built this frame (the caller then consumes no button edge).
bool duelSyncUi(battle::BattleMode &mode, battle::BattleSession &session) {
    if (session.consumeResultEntry()) {
        // The result footer is drawn by BattleScene directly from the resident
        // round facts, so no feedback arm is constructed; the entry still owns
        // this frame's edge.
        return true;
    }
    if (session.consumeChoiceEntry()) {
        beginMenu(mode);
        const battle::BattleState &state = session.state();
        // Packet .14: the resident guided bit selects the lesson cue
        // sequence for this battle only; ordinary gathers pass false.
        mode.ui.menu.beginDuel(state, allowGather(state), !state.trainer,
                               state.guided != 0);
        return true;
    }
    return false;
}

// Commit a gathered wild instance to the existing 128-slot collection. The foe is
// read from the still-resident session before exitBattle destroys the battle
// union; a refused add (full 128 or a journal/index/log refusal) leaves the
// collection untouched. HP uses the pinned byte7 encoding: 0 is the legacy/full
// interpretation, otherwise the stored value is HP - 1. Returns the actual
// storeAdd result (packet .11): success feedback and the stored global are
// gated on a true return, a refusal routes to the refused global instead.
bool commitGathered(const battle::BattleSession &session) {
    const battle::BattleState &state = session.state();
    const battle::Combatant &foe =
        state.active[static_cast<uint8_t>(battle::Side::Opponent)];
    StoreRecord record = {};
    record.id = foe.id;
    record.exp = levelExpThreshold(foe.level);
    record.attackMask = foe.attackMask;
    record.hpEncoded =
        foe.hp >= foe.maxHp ? 0 : static_cast<uint8_t>(foe.hp + 1);
    uint8_t slot = 255;
    return storeAdd(record, slot);
}

} // namespace

namespace {

} // namespace

// rhs7 / packet .12: the same ordinary wild-win dispatch grants every
// authored [[reward.heal]] entry once through the live bag, so a fresh
// player reaches a non-empty Heal page by ordinary play. The entry count
// is the generated packed span between the two heal columns (the packer
// writes them back to back), never a hand-copied length; the host suite
// pins it to RewardFixture::healRewardCount, which also validates the
// ids/counts host-side. inventoryAdd owns the item-id bound and saturates
// at COUNT_MAX (99); packed heal drops are per-entry, so saturation of one
// entry never blocks the other.
constexpr uint8_t HEAL_REWARD_COUNT = static_cast<uint8_t>(
    static_cast<uint16_t>(Rewards::healCount) -
    static_cast<uint16_t>(Rewards::healItem));

void awardWildHeals() {
    item::Inventory *bag = item::battleInventory();
    if (bag == nullptr) return;
    for (uint8_t i = 0; i < HEAL_REWARD_COUNT; ++i) {
        uint8_t itemId = 0xFF;
        uint8_t count = 0;
        FxRead::bytes(Rewards::healItem + i, &itemId, 1);
        FxRead::bytes(Rewards::healCount + i, &count, 1);
        item::inventoryAdd(*bag, item::ItemKind::Consumable, itemId, count);
    }
    FxReadCounter::transitionExact(
        static_cast<uint8_t>(2 * HEAL_REWARD_COUNT));
}

namespace {

} // namespace

// jp8.11.10 / packet .12: the ordinary wild-win dispatch grants exactly
// 8 * foeLevel (the copied level fact, never a resident BattleState) to
// every living occupied party instance, once. A KO'd member never receives
// the reward. Each member's stable store slot is read once: the stored
// cumulative exp is the growth authority, saturates at the level-31
// threshold and derives the capped level. A level increase preserves the
// member's missing HP (the live HP grows by the maximum-HP delta, capped
// at the new maximum). Every mutation is journaled before the live
// creature is installed, so a refused write leaves the accepted
// per-instance state exactly as it was and never invents awarded exp.
// jp8.11.12: on the same dispatch, a member whose derived level has
// reached its authored evolution threshold replaces its species with the
// explicit target in the same stable record, keeping exp, stable slot and
// attack mask (moves); the target's stats/types are recomputed at the
// unchanged derived level and a living member keeps its missing HP (a KO
// member never reaches this path). A refused write leaves the old species
// in place, so the pending evolution stays derivable from exp and
// retryable on the next eligible transition.
void awardWildXp(uint8_t foeLevel) {
    const uint16_t gain = static_cast<uint16_t>(foeLevel) * 8u;
    const uint16_t cap = levelExpThreshold(LEVEL_COUNT - 1);
    for (uint8_t i = 0; i < PARTY_SIZE; ++i) {
        if (player.creatureHPs[i] == 0 || !player.party[i].occupied())
            continue; // vacancy or KO: no reward, no species-255 lookup
        const uint8_t slot = storePartySlot(i);
        StoreRecord record;
        // A 255/absent stable slot refuses here: storeRead's bound check.
        if (!storeRead(slot, record) || record.id == 255) continue;
        const uint8_t oldMax = player.party[i].hp;
        uint8_t newMax = oldMax;
        uint8_t newHP = player.creatureHPs[i];
        const uint16_t room = static_cast<uint16_t>(cap - record.exp);
        record.exp = room <= gain ? cap : static_cast<uint16_t>(record.exp + gain);
        Creature grown;
        grown.load(record); // derived level and stats (one species read)
        if (grown.level > player.party[i].level) {
            newMax = grown.hp;
            const uint16_t grownHp = static_cast<uint16_t>(newHP) +
                                     static_cast<uint16_t>(newMax - oldMax);
            newHP = grownHp > newMax ? newMax : static_cast<uint8_t>(grownHp);
        }
        const uint8_t target = CreatureEvolution::targetFor(record.id, grown.level);
        const bool evolved = target != CreatureEvolution::NO_TARGET &&
                             target != record.id;
        if (evolved) {
            const uint8_t missing = static_cast<uint8_t>(newMax - newHP);
            record.id = target;
            // Adopt the target species authored kit: its mask replaces the source
            // instance mask, so the record and the live member agree again.
            record.attackMask = readCreatureMask(target);
            grown.load(record); // target species at the same derived level
            newMax = grown.hp;
            newHP = missing >= newMax ? 0 : static_cast<uint8_t>(newMax - missing);
        }
        record.hpEncoded = newHP >= newMax ? 0 : static_cast<uint8_t>(newHP + 1);
        if (!storeWrite(slot, record)) continue; // refused: keep accepted state
        if (evolved || grown.level > player.party[i].level) {
            player.party[i] = grown;
            player.creatureHPs[i] = newHP;
        }
    }
    // Variable lookup count (per-member creature/evolution reads):
    // declare everything since the last allowance as this transition.
    FxReadCounter::transitionCurrent();
}

namespace {

void finishBattle(battle::BattleSession &session, TerminalCallback callback) {
    const battle::Outcome outcome = session.result().outcome;
    const battle::BattleState &state = session.state();
    const battle::Combatant &foe =
        state.active[static_cast<uint8_t>(battle::Side::Opponent)];
    // Packet .11: copy the result facts by value BEFORE exitBattle destroys
    // the battle union. Identity is the defeated species, or the trainer
    // row for a trainer battle; cue is the resident gather presentation
    // fact (packet .13: 2 when the resident guided bit marks the deposit
    // lesson battle, else 1 for an ordinary gatherable wild, else 0, so
    // the world dispatch can supply the script `guided` fact from the
    // copied cue alone). Refused and defeat select their globals here
    // (packet .11); packet .12 selects wild_win for an ordinary wild Win,
    // whose heals/xp grants run only from the authored wild_win body
    // during the world dispatch -- the native grant calls are gone, so
    // nothing dual-fires (P05 removed the material op from that body and
    // this helper). Packet .13 selected stored on an actual storeAdd
    // success and missed for a gatherable battle that ends without a
    // capture; P05 narrows both to the interim guided lesson only, so no
    // ordinary battle outcome reaches the capture commit. Packet .16: a
    // trainer Win
    // queues trainer_win with the trainer row as the identity fact;
    // the authored body owns the boss row-24 flag/ending (below).
    BattleResultFacts facts = {BATTLE_RESULT_NONE,
                               static_cast<uint8_t>(state.trainer ? state.trainerId
                                                                  : foe.id),
                               foe.level,
                               static_cast<uint8_t>(state.guided ? 2
                                                   : state.gatherable ? 1 : 0)};
    bool stored = true; // meaningful only for a Gathered outcome
    // P05: Outcome::Gathered is producible only by the interim guided
    // lesson gauge (the session's acquisition branch); ordinary play has
    // no capture commit here any more.
    if (outcome == battle::Outcome::Gathered) {
        stored = commitGathered(session);
        // Mutually exclusive (design §4.2): the stored global fires only
        // on the actual storeAdd result, so flag_caught can never be set
        // by a refused write; a refusal selects refused instead and
        // keeps the plain world theme below (no premature success).
        facts.globalSlot = stored ? GLOBAL_STORED : GLOBAL_REFUSED;
    } else if (outcome == battle::Outcome::Win) {
        // P05: capture classification is retired in ordinary play. The old
        // gatherable branch (a gatherable-target KO queued `missed` and was
        // denied the ordinary win) is gone: every ordinary wild Win queues
        // wild_win below, whose authored body grants heals/XP only -- no
        // lure and no creature. Only the guided deposit lesson (interim
        // until P11/P12) still routes its KO to missed.
        if (state.trainer) {
            // Packet .16: queue trainer_win exactly once, after the
            // terminal feedback dwell and only on Win, with the trainer
            // row copied into the identity fact. The authored body sets
            // flag_beta_complete and queues the ending only under
            // `if trainer 24`, so an unrelated trainer win is a quiet
            // no-op here. This branch is exclusive: a trainer win never
            // enters the ordinary wild_win loot path below. Lose/Draw
            // follow the defeat recovery instead (below). Callback-owned
            // battles discard the facts and queue nothing.
            facts.globalSlot = GLOBAL_TRAINER_WIN;
        } else if (!state.guided) {
            // Packet .12 as amended by P05: an ordinary wild Win queues the
            // wild_win result exactly once, gatherable or not -- a plain
            // win grants no lure (no material op in the authored body) and
            // adds no creature. The copied species/level facts travel by
            // value; the heals/XP grants themselves execute from the
            // authored body after exitBattle, in authored order, exactly
            // once. Callback-owned battles discard the facts below and
            // queue nothing.
            facts.globalSlot = GLOBAL_WILD_WIN;
        } else {
            // Interim guided lesson: a guided foe knocked out is a missed
            // lesson attempt (packet .13), never ordinary loot. P11/P12
            // retire this routing with the deposit battle.
            facts.globalSlot = GLOBAL_MISSED;
        }
    } else if (outcome == battle::Outcome::Fled ||
               outcome == battle::Outcome::Escaped) {
        // P05: ordinary escapes (and any ordinary flee, which the session
        // no longer produces) queue nothing and add nothing. Only the
        // interim guided lesson's flee/escape routes to missed.
        if (state.guided && state.gatherable) facts.globalSlot = GLOBAL_MISSED;
    } else if (outcome == battle::Outcome::Lose ||
               outcome == battle::Outcome::Draw) {
        // Defeat (design §4.2) takes priority over missed for every battle
        // kind, including a gatherable foe KO and a trainer/boss loss.
        facts.globalSlot = GLOBAL_DEFEAT;
    }
#if defined(TEST) || defined(FX_READ_COUNTER)
    menu.clear();
#endif
#if CGFX_DIALOG_QUEUE_ENABLED
    dialogMenu.clear();
#endif
    if (callback != nullptr) {
        // Callback-owned callers (arena demo) own the transition: the
        // captured facts are discarded, no world result is queued, and
        // the callback path is unchanged.
        callback(outcome);
        return;
    }
    exitBattle();
    gameState.state = GameState_t::WORLD;
    // Queue only after exitBattle reconstructs the world (init abandons a
    // stale pending result). The next world frame dispatches the facts
    // exactly once before input, keeping the single return edge out of a
    // fresh interaction or step.
    if (facts.globalSlot != BATTLE_RESULT_NONE)
        WorldEngine::queueBattleResult(facts);
    // Bounded result cue after the world theme is restored: it replaces the
    // overworld track and service() returns to it after kResultCueFrames.
    // A Gathered outcome earns the victory cue only on a confirmed store;
    // a refusal keeps the plain world theme and the world shows the
    // authored refusal message instead (no premature success). Fled and
    // Escaped likewise keep the plain world theme.
    if (outcome == battle::Outcome::Win ||
        (outcome == battle::Outcome::Gathered && stored))
        audio::playResult(MusicTrack_Victory, kResultCueFrames);
    else if (outcome == battle::Outcome::Lose || outcome == battle::Outcome::Draw)
        audio::playResult(MusicTrack_Defeat, kResultCueFrames);
}

} // namespace

bool update(uint8_t edgeButtons, TerminalCallback onFinished) {
    battle::BattleMode &mode = modeState.battle;
    battle::BattleSession &session = mode;

    if (!session.isActive()) return false;
    // A finished duel result dwell is terminal (the duel never enters the
    // Presenting phase).
    if (session.exitReady()) {
        finishBattle(session, onFinished);
        return true;
    }
    // Construct any pending duel UI arm (result feedback or a fresh Choice
    // menu) in this same update; consume no edge on a freshly built arm.
    if (duelSyncUi(mode, session)) return false;
#if CGFX_DIALOG_QUEUE_ENABLED
    if (dialogMenu.peek()) dialogMenu.clear();
#endif

    if (session.awaitingPlayer()) {
        if (!mode.ui.menu.initialized()) {
            const battle::BattleState &state = session.state();
            mode.ui.menu.beginDuel(state, allowGather(state), !state.trainer,
                                   state.guided != 0);
            return false;
        }

        const MenuIntent intent = mode.ui.menu.update(edgeButtons);
        // The party page caches its living rows on the CHANGE transition.
        if (mode.ui.menu.partyPending())
            mode.ui.menu.beginParty(session.view());
        if (intent.kind != MenuIntentKind::None && session.submitIntent(intent)) {
            // Resolving starts on the next frame; this edge belongs only to the
            // accepted selection and is never replayed into another phase.
            // An immediate Escape enters the result dwell on this frame, so
            // build its feedback arm now rather than a frame late.
            duelSyncUi(mode, session);
        }
        return false;
    }

    // Drive the duel timing phases (concealed interval / result dwell). In the
    // duel this never returns true: the dwell's terminal exit is detected by
    // exitReady() above on the following frame.
    session.advance();
    // advance() may have entered the result dwell this frame; build its arm now
    // (unless the dwell already finalized to terminal, whose feedback arm is
    // still the active one).
    if (!session.exitReady()) duelSyncUi(mode, session);
    return false;
}

} // namespace BattleFlow
