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
#include "BattlePanels.hpp"
#include "DuelView.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/ReadData.hpp"
#include "../../fxdata.h"
#include "../../vm/ScriptVM.hpp"
#include "../world/World.hpp"

namespace BattleFlow {
namespace {

// P05: the B-page GATHER row is populated from the foe draw rule read once
// at wild entry (P04): an ordinary wild battle offers GATHER only when the
// resident pair is present (item != 255, chance != 0); trainers never do.
// P11 retired the guided deposit lesson, so every wild uses this rule.
bool allowGather(const battle::BattleState &state) {
    return duel::gatherCue(state);
}

// Only world-owned wild encounters use battle dialogue.
constexpr uint8_t kBattleOpenGlobal = 6;
constexpr uint8_t kDrawMissGlobal = 8;
constexpr uint8_t kDrawFullGlobal = 9;

bool battleTextEligible(const battle::BattleState &state,
                        bool callbackOwned) {
    return !callbackOwned && !state.trainer;
}

// Entry text for the next battle is pending from boot and re-armed by every
// terminal finish (and by observing the session inactive), so the first
// BattleFlow update of a battle is the dispatch transition. While battle
// owned pages show, update() is frozen and only a fresh A edge pops one:
// held A, timers and menu input can neither select an action nor advance
// the duel, and the acknowledging frame is consumed before the next choice
// or terminal return.
bool battleEntryPending = true;
bool battleTextShowing = false;
bool taughtClash = false;

// Run one battle global through the VM battle reader at this transition.
// Stale world pages are dropped first: the dialog queue is battle-owned
// while a battle runs, and the world overlay that produced them is gone.
uint8_t dispatchBattleText(uint8_t globalIndex) {
#if CGFX_DIALOG_QUEUE_ENABLED
    dialogMenu.clear();
    ScriptVm vm;
    const uint8_t pages = vm.runBattleSlot(scripts, globalIndex);
    battleTextShowing = pages != 0 && dialogMenu.peek();
    return pages;
#else
    (void)globalIndex;
    return 0;
#endif
}

// Construct the correct UI union arm in the SAME update the session enters the
// phase, so the frame's draw never reads a stale arm. Returns true when a fresh
// arm was built this frame (the caller then consumes no button edge).
bool duelSyncUi(battle::BattleMode &mode, battle::BattleSession &session) {
    if (session.consumeResultEntry()) {
        // Snapshot the granted item and spendable count before the dwell ends.
        duel::drawLureCache().itemId = 255;
        const battle::ActionResult &result = session.result();
        if (result.gatherAttempt == battle::GatherAttempt::Hit &&
            result.index < item::LURE_COUNT) {
            item::Inventory *bag = item::battleInventory();
            if (bag != nullptr) {
                duel::DrawLureResult &cache = duel::drawLureCache();
                // The id was bounded above; the held lure stays reserved.
                cache.count = item::inventorySpendableCount(
                    *bag, item::ItemKind::Lure, result.index);
                cache.itemId = result.index;
                FxReadCounter::transitionExact(0);
            }
        }
        // The result footer is drawn by BattleScene directly from the resident
        // round facts, so no feedback arm is constructed; the entry still owns
        // this frame's edge.
        return true;
    }
    if (session.consumeChoiceEntry()) {
        // BattleMode constructs the menu at encounter entry. Feedback draws
        // directly from state, so that menu remains alive throughout the duel.
        const auto &state = session.state();
        const auto &result = session.result();
        const uint8_t move = state.reveal[0] == duel::NO_TYPE ||
                             (result.flags & battle::PLAYER_FAINTED) ? 0 : result.index;
        mode.ui.menu.beginDuel(state, allowGather(state), !state.trainer, false, move);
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
// P11: the interim guided deposit battle is retired from ordinary play, so no
// battle outcome reaches a capture commit any more; only the box adds
// creatures (the P09 transaction). This helper and its latch are deleted.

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
static_assert(static_cast<uint16_t>(Rewards::healCount) ==
                  static_cast<uint16_t>(Rewards::healItem) + HEAL_REWARD_COUNT,
              "heal item/count columns are contiguous");

void awardWildHeals() {
    item::Inventory *bag = item::battleInventory();
    if (bag == nullptr) return;
    uint8_t rewards[2 * HEAL_REWARD_COUNT];
    FxRead::bytes(Rewards::healItem, rewards, sizeof(rewards));
    for (uint8_t i = 0; i < HEAL_REWARD_COUNT; ++i) {
        item::inventoryAdd(*bag, item::ItemKind::Consumable, rewards[i],
                           rewards[HEAL_REWARD_COUNT + i]);
    }
    FxReadCounter::transitionExact(1);
}

namespace {
// Highest completed captain wins, including during revisits and dungeon trips.
// GrowthCampaignXpTest checks these masks against the generated flag IDs.
__attribute__((noinline)) uint8_t mainlandXpMax() {
    const uint8_t later = gameState.flags[1];
    if (later & 0x02) return LEVEL_MAX; // Fossil
    const uint8_t earlier = gameState.flags[0];
    // Shellstone through Crystal occupy five consecutive bits. Each
    // completed region advances the frontier by two from Trail's six.
    uint8_t regions = (earlier >> 4) | ((later & 1) << 4);
    if (!regions) return earlier & 1 ? 6 : 5;
    uint8_t frontier = 6;
    do {
        frontier += 2;
        regions >>= 1;
    } while (regions);
    return frontier;
}
} // namespace

// The wild_win script passes the copied foe level after battle exit. Award
// each survivor separately. Resolve the final species and its kit before
// loading stats, keep missing HP, and journal before updating the live party.
// A refused write leaves the accepted record intact for the next attempt.
__attribute__((noinline)) void awardWildXp(uint8_t foeLevel) {
    foeLevel = clampLevel(foeLevel);
    // The row is shared by all survivors. Only its displacement fits in
    // 16 bits, the cart base stays 24-bit and the member level is 0..24.
    const uint8_t frontier = mainlandXpMax();
    const uint16_t row = (static_cast<uint16_t>(frontier) << 11) |
                         (static_cast<uint16_t>(foeLevel) << 6);
    const uint24_t awards = wildXp + row;
    uint8_t lowest = 255;
    uint16_t celebration[PARTY_SIZE];
    uint8_t special = 0;
    for (uint8_t i = 0; i < PARTY_SIZE; ++i) {
        if (player.creatureHPs[i] == 0 || !player.party[i].occupied())
            continue; // vacancy or KO: no reward, no species-255 lookup
        const uint8_t slot = storePartySlot(i);
        StoreRecord record;
        if (!storeRead(slot, record) || record.id == 255) continue;
        Creature &member = player.party[i];
        const uint16_t before = record.exp;
        const uint16_t gain = FxRead::indexed16(awards, member.level);
        record.exp = clampLevelExp(before + gain);
        const uint8_t level = levelFromExp(record.exp);
        const uint8_t target = CreatureEvolution::targetFor(record.id, level);
        // The kind doubles as the branch condition and the report frame.
        uint8_t kind = level > member.level ? 1 : 0;
        if (target != CreatureEvolution::NO_TARGET && target != record.id) {
            record.id = target;
            kind = 2;
        }
        Creature grown = member;
        uint8_t newHP = player.creatureHPs[i];
        if (kind) {
            const uint8_t missing = member.hp - newHP;
            grown.loadSpecies(record.id, level);
            newHP = missing >= grown.hp ? 0 : grown.hp - missing;
            // loadSpecies already read the target's authored starter kit.
            const uint8_t kit = kind == 2 ? grown.attackMask : record.attackMask;
            record.attackMask = CreatureEvolution::learnMaskFor(record.id, level, kit);
            grown.attackMask = record.attackMask;
        }
        record.hpEncoded = newHP >= grown.hp ? 0 : static_cast<uint8_t>(newHP + 1);
        if (!storeWrite(slot, record)) continue;
        dialogMenu.newMoves[i] = grown.attackMask & ~member.attackMask;
        // The ordinary row already shows the new level. Give a separate
        // panel only to a changed kit or a new form.
        if (kind == 1 && !dialogMenu.newMoves[i]) kind = 0;
        member = grown;
        player.creatureHPs[i] = newHP;
        // If nobody grows, the lowest surviving level distinguishes a
        // weak foe from the six-level campaign limit and the level cap.
        const uint16_t delta = record.exp - before;
        if (!kind && !delta) {
            if (level < lowest) lowest = level;
            continue;
        }
        // Bit 15 tags a report, bits 14..13 name the party slot, bits 12..11
        // select progress/level-up/evolution, and bits 10..0 hold 0..1536 XP.
        const uint8_t tag = 0x80 | (i << 5) | (kind << 3);
        const uint16_t entry = (uint16_t(tag) << 8) | delta;
        if (kind) celebration[special++] = entry;
        else dialogMenu.pushScriptPage(entry);
    }
    for (uint8_t i = 0; i < special; ++i) dialogMenu.pushScriptPage(celebration[i]);
    if (lowest != 255 && !dialogMenu.peek()) {
        // Kind 3 selects the static messages in frames 3, 11 and 7.
        const uint8_t summary = lowest == LEVEL_MAX ? 0x98 :
            lowest >= uint8_t(frontier + 6) ? 0xd8 : 0xb8;
        dialogMenu.pushScriptPage(uint16_t(summary) << 8);
    }
    FxReadCounter::transitionCurrent();
}

namespace {

void finishBattle(battle::BattleSession &session, TerminalCallback callback) {
    // Terminal return happens only after any battle text was acknowledged
    // (the freeze branch owns those frames), so the queue is already empty;
    // re-arm entry text for the next battle here, before any world dispatch.
    battleEntryPending = true;
    battleTextShowing = false;
    const battle::Outcome outcome = session.result().outcome;
    const battle::BattleState &state = session.state();
    const battle::Combatant &foe =
        state.active[static_cast<uint8_t>(battle::Side::Opponent)];
    // Copy the defeated species or trainer row before exitBattle destroys
    // the battle state. World scripts consume these facts on the next frame.
    BattleResultFacts facts = {BATTLE_RESULT_NONE,
                               static_cast<uint8_t>(state.trainer ? state.trainerId
                                                                  : foe.id),
                               foe.level};
    if (outcome == battle::Outcome::Win) {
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
        } else {
            // The wild_win script awards XP once. Only GATHER adds a lure.
            facts.globalSlot = GLOBAL_WILD_WIN;
        }
    } else if (outcome == battle::Outcome::Fled ||
               outcome == battle::Outcome::Escaped) {
        // P05/P11: ordinary escapes queue nothing and add nothing; the
        // retired guided lesson has no capture outcome to report.
    } else if (outcome == battle::Outcome::Lose ||
               outcome == battle::Outcome::Draw) {
        // Defeat (design §4.2) takes priority over every battle kind,
        // including a gatherable foe KO and a trainer/boss loss.
        facts.globalSlot = GLOBAL_DEFEAT;
    }
    // Outcome::Gathered is no longer producible by ordinary play (P11);
    // a session-level guided fixture still reports it but never stores a
    // creature or selects a result global here.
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
    // The first loss to a superior move this play session teaches the
    // actual pair. The relation of a non-attack (255) cannot be a loss.
    if (facts.globalSlot == GLOBAL_DEFEAT && !taughtClash &&
        duel::relation(state.reveal[0], state.reveal[1]) == duel::REL_LOSE) {
        facts.lesson = 1 + 5 * state.reveal[1] + state.reveal[0];
        taughtClash = true;
    }
    exitBattle();
    gameState.state = GameState_t::WORLD;
    // Queue only after exitBattle reconstructs the world (init abandons a
    // stale pending result). The next world frame dispatches the facts
    // exactly once before input, keeping the single return edge out of a
    // fresh interaction or step.
    if (facts.globalSlot != BATTLE_RESULT_NONE)
        WorldEngine::queueBattleResult(facts);
    // The result cue lasts kResultCueFrames. Audio service then resolves
    // the region again in case the defeat script warped the player home.
    // Fled and Escaped keep the plain world theme; the retired guided
    // lesson's Gathered outcome earns no victory cue without a store.
    if (outcome == battle::Outcome::Win)
        audio::playResult(MusicTrack_Victory, kResultCueFrames);
    else if (outcome == battle::Outcome::Lose || outcome == battle::Outcome::Draw)
        audio::playResult(MusicTrack_Defeat, kResultCueFrames);
}

} // namespace

#ifdef TEST
void resetDefeatLessonForTest() {
    taughtClash = false;
}
#endif

bool update(uint8_t edgeButtons, TerminalCallback onFinished) {
    battle::BattleMode &mode = modeState.battle;
    battle::BattleSession &session = mode;

    if (!session.isActive()) {
        battleEntryPending = true;
        battleTextShowing = false;
        return false;
    }
#if CGFX_DIALOG_QUEUE_ENABLED
    // Battle text freeze (packet P08): while battle-owned pages show, no
    // menu input, concealed/result timer or terminal return advances. One
    // fresh A edge pops exactly one page (held A carries no edge and pops
    // nothing); the frame that pops the last page is consumed here, so no
    // dismissal edge can select an action or finish the battle.
    if (battleTextShowing) {
        if (!dialogMenu.peek()) {
            battleTextShowing = false;
        } else {
            if (edgeButtons & MENU_EDGE_A) dialogMenu.popMenu();
            if (!dialogMenu.peek()) battleTextShowing = false;
            return false;
        }
    }
#endif
    // A finished duel result dwell is terminal (the duel never enters the
    // Presenting phase). Reached only with no battle text showing.
    if (session.exitReady()) {
        finishBattle(session, onFinished);
        return true;
    }
    if (battleEntryPending) {
        battleEntryPending = false;
        const auto &state = session.state();
        if (battleTextEligible(state, onFinished != nullptr) && session.awaitingPlayer()) {
            dialogMenu.clear();
            dialogMenu.pushScriptPage(BattlePanels::Wild + state.active[1].id);
            // Append the guarded first lesson only for a usable GATHER rule.
            if (allowGather(state)) {
                ScriptVm vm;
                vm.runBattleSlot(scripts, kBattleOpenGlobal);
            }
            battleTextShowing = true;
            return false;
        }
    }
    // Construct any pending duel UI arm (result feedback or a fresh Choice
    // menu) in this same update; consume no edge on a freshly built arm.
    if (duelSyncUi(mode, session)) return false;
#if CGFX_DIALOG_QUEUE_ENABLED
    // Stale world pages (none are battle-owned here: those froze above) are
    // dropped once at the battle-owned queue, as before packet P08.
    if (dialogMenu.peek()) dialogMenu.clear();
#endif

    if (session.awaitingPlayer()) {
        // Every Choice entry initializes the picker in duelSyncUi above.
        const MenuIntent intent = mode.ui.menu.update(edgeButtons);
        // The party page caches its living rows on the CHANGE transition.
        if (mode.ui.menu.partyPending())
            mode.ui.menu.beginParty(session.state());
        const bool submitted =
            intent.kind != MenuIntentKind::None && session.submitIntent(intent);
        if (!submitted && intent.kind == MenuIntentKind::Gather &&
            battleTextEligible(session.state(), onFinished != nullptr) &&
            session.result().kind == battle::ResultKind::Gather &&
            session.result().gatherAttempt == battle::GatherAttempt::Full &&
            dispatchBattleText(kDrawFullGlobal) != 0) {
            // Packet P08: a full-stack refusal shows draw_full before the
            // next choice; the refusal cost no turn and no item, and the
            // freeze above owns input until the pages are acknowledged.
            return false;
        }
        if (submitted) {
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
    // Capture the attempt before advance can replace the action result.
    const bool wasResultDwell = session.isResultDwell();
    const battle::GatherAttempt drawAttempt = session.result().gatherAttempt;
    // The result owns this edge. Sync may open Choice below, but its
    // menu cannot process input until the next update.
    session.advance(edgeButtons & MENU_EDGE_A);
    const uint8_t impactTick = session.duelResultTick();
    if (impactTick == 0 || impactTick == 16) {
        const auto &s = session.state();
        audio::impact(s.damage[s.first ^ (impactTick == 0)]);
    }
    if (wasResultDwell && !session.isResultDwell() &&
        battleTextEligible(session.state(), onFinished != nullptr)) {
        if (drawAttempt == battle::GatherAttempt::Hit) {
            dialogMenu.clear();
            battleTextShowing = dialogMenu.pushScriptPage(
                BattlePanels::Hit + duel::drawLureCache().itemId);
            return false;
        }
        if (drawAttempt == battle::GatherAttempt::Miss &&
            dispatchBattleText(kDrawMissGlobal) != 0)
            return false;
    }
    // advance() may have entered the result dwell this frame; build its arm now
    // (unless the dwell already finalized to terminal, whose feedback arm is
    // still the active one).
    if (!session.exitReady()) duelSyncUi(mode, session);
    return false;
}

} // namespace BattleFlow
