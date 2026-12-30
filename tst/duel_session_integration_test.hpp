#pragma once
// Real-session regression coverage for the RPS duel battle
// (CreatureGathererFX-d73i.5, spike step 1).
//
// These suites drive the ACTUAL battle::BattleSession shipped by the duel build:
// the Choice-entry concealed commitment, the 2 Concealed frame updates, the default 68
// Result dwell frames, the ordered round, original-slot HP
// ownership, WAIT and the gather/escape ordering. The pure kernel relations and
// personas stay in tst/duel_kernel_test.hpp; this file proves the session/flow
// wiring around them.
//
// Compiled only in duel host runs: `make test CPPFLAGS='-I. -DCGFX_DUEL_BATTLE'`
// (registered from tst/main.cpp under the same macro).
//
// Fixtures are built from authored BattlePresets kits (applyPlayerPreset) and
// their real loaded Move/id pairs; only the packed move TYPE is retyped, which
// the plan allows as a demo fixture. No literal record indices are invented and
// no forged empty/status intents are sent — the normal menu route supplies Pass.

#ifdef CGFX_DUEL_BATTLE

#include "fxdatatest/duel_test_pair.hpp"
#include <string.h>
#include "test.hpp"
#include "src/FXDataFake.hpp"
#include "../src/engine/battle/DuelView.hpp"
#include "../src/engine/battle/BattlePanels.hpp"
#include "../src/engine/battle/BattleSession.hpp"
#include "../src/engine/battle/BattleFlow.hpp"
#include "../src/engine/battle/BattlePresets.hpp"
#include "../src/engine/battle/BattleSetup.hpp"
#include "../src/engine/ModeState.hpp"
#include "../src/engine/world/World.hpp"
#include "../src/engine/game/Gamestate.hpp"
#include "src/WorldInteractionFake.hpp"
#include "../src/engine/menu/MenuV2.hpp"
#include "../src/lib/MoveIds.hpp"
#include "../src/lib/FxReadCounter.hpp"
#include "../src/player/Player.hpp"
#include "../src/globals.hpp"
#include "../src/save/Compaction.hpp"
#include "../src/save/FlashBackend.hpp"
#include "../src/creature/LevelCurve.hpp"
#include "../src/creature/Evolution.hpp"
#include "../src/lib/ReadData.hpp"
#include "../src/fxdata.h"
#include "fxdatatest/generated/duel_data.hpp"
#include "fxdatatest/generated/arena_demo_data.hpp"

#include "fxdatatest/flag_operand.hpp"
extern uint16_t flag_fossil_complete;

namespace worldMovementFake {
extern uint8_t pendingButtons;
}

namespace duel_session_test_detail {

inline bool openWildChoice() {
    if (BattleFlow::update(0)) return true;
    while (dialogMenu.peek()) BattleFlow::update(MENU_EDGE_A);
    return BattleFlow::update(0);
}

// Spirit beats Fire, both into Fire bodies. The optional variant
// suppresses the two-point Fire reply only when Spirit attacks first.
uint8_t hpAfterSpiritWin(const battle::BattleState &state) {
#if CGFX_FAST_TYPE_WIN
    if (state.first == 0) return 100;
#else
    (void)state;
#endif
    return 98;
}

// Default duel timing owned by BattleSession (see its DUEL_*_TICKS).
constexpr uint16_t kConcealTicks = 2;
constexpr uint16_t kResultTicks = 68;

uint8_t rngDraws = 0;

uint8_t scriptedRng(uint8_t bound) {
    ++rngDraws;
    return bound == 0 ? 0 : static_cast<uint8_t>((rngDraws - 1) % bound);
}

// P04 gather RNG seam: every bound is recorded, AI picks (bound = option or
// switch count) return 0, and the one player gather roll is the bound==100
// call directly after the Choice-entry AI commit -- so AI rolls and the
// gather roll are distinguished by construction and by the recorded bounds.
uint8_t gatherRollValue = 0;
uint8_t gatherRolls = 0;
uint8_t rngBounds[16] = {};
uint8_t rngBoundCount = 0;

uint8_t scriptedGatherRng(uint8_t bound) {
    if (rngBoundCount < 16) rngBounds[rngBoundCount++] = bound;
    if (bound == 100) {
        ++gatherRolls;
        return gatherRollValue;
    }
    return 0;
}

void resetGatherRng(uint8_t value) {
    gatherRollValue = value;
    gatherRolls = 0;
    rngBoundCount = 0;
}

// Host mirror of the P03 packed pair for one species (values match the real
// cart rows: species 0 -> item 8 @75%, species 10 -> item 2 @50%). On device
// the fake is never consulted and the real Rewards::drawPair row is read.
void installDrawPairFixture(uint8_t species, uint8_t item, uint8_t chance) {
    fxDataFake::dataBase = Rewards::drawPair;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    fxDataFake::dataBytes[static_cast<uint16_t>(species) * 2] = item;
    fxDataFake::dataBytes[static_cast<uint16_t>(species) * 2 + 1] = chance;
}

uint8_t lureCount(uint8_t id) {
    return item::inventoryCount(player.inventory, item::ItemKind::Lure, id);
}

// Authored 8-type ids; the session folds SPIRIT->Spirit, FIRE->Fire.
const uint8_t SpiritAuthored = static_cast<uint8_t>(Type::SPIRIT);
const uint8_t FireAuthored = static_cast<uint8_t>(Type::FIRE);

// Three authored species with full persistent HP, matching a real party that
// enters an encounter. Party ids/levels/moves stay real for every later switch.
void preparePlayer() {
    player = Player();
    battle::applyPlayerPreset(player, BattlePresets::opening);
}

// Fully known matchup on a session. The MEANINGFUL player slot keeps its
// authored move id; only its packed type changes (retype fixture). The foe's
// authored-usable slots are all retyped to one type, so whichever option the
// Choice-entry commit picked maps here. No record indices are invented.
void configureMatchup(battle::BattleSession &session, uint8_t playerType,
                      uint8_t playerMove, uint8_t opponentType, uint8_t opponentMove,
                      uint8_t playerHp, uint8_t opponentHp) {
    battle::BattleState &state = session.stateForTest();
    battle::Combatant &hero = state.active[static_cast<uint8_t>(battle::Side::Player)];
    hero.duelTypes = duelPairFromAuthored(static_cast<Type>(playerType));
    hero.hp = hero.maxHp = playerHp;
    // One attack option: its folded type is option 0 (the lowest set bit).
    hero.attackMask = static_cast<uint8_t>(1u << duel::foldType(playerMove));

    battle::Combatant &foe = state.active[static_cast<uint8_t>(battle::Side::Opponent)];
    foe.duelTypes = duelPairFromAuthored(static_cast<Type>(opponentType));
    foe.hp = foe.maxHp = opponentHp;
    // Collapse the foe's authored kit to one type so whichever option the
    // Choice-entry commit picked maps here; an unusable kit stays WAIT.
    if (foe.attackMask != 0)
        foe.attackMask = static_cast<uint8_t>(1u << duel::foldType(opponentMove));
}

// Advance through the Concealed phase to the reveal (Result phase begins).
bool runToResult(battle::BattleSession &session, uint16_t &ticks) {
    for (ticks = 0; ticks < 400; ++ticks) {
        if (session.isResultDwell()) return true;
        session.advance();
    }
    return session.isResultDwell();
}

// Advance the Result dwell to its boundary (next Choice or Terminal).
bool runToBoundary(battle::BattleSession &session, uint16_t &ticks) {
    for (ticks = 0; ticks < 400; ++ticks) {
        if (!session.isResultDwell()) return true;
        session.advance();
    }
    return !session.isResultDwell();
}

// The concealed opponent pick commits once on entry to Choice, before the
// player's input; navigation consumes no RNG and a submission never rerolls.
// P04: the gather acceptance itself then takes exactly one further draw --
// its own roll(100) -- and never rerolls the concealed pick.
void duelCommitBeforeSubmission(Test &test) {
    preparePlayer();
    for (uint8_t i = 0; i < 3; ++i) {
        player.party[i] = player.party[0];
        player.party[i].id = i + 1;
        player.creatureHPs[i] = 0;
    }
    battle::BattleState exhausted = {};
    battle::beginWild(exhausted, 0, 1, false, 0);
    test.assert(exhausted.over, true, "three KO members cannot start a battle");
    test.assert(exhausted.partyCount[0], uint8_t(3), "still counts the last KO member");
    test.assert(exhausted.bench[1][0].id, uint8_t(0), "no overflow into opposing bench");
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    installDrawPairFixture(0, 8, 75);
    battle::BattleSession session;
    session.setRng({scriptedRng});
    rngDraws = 0;
    worldProgress().species[0] = 0;
    session.beginWild(0, 1, true, 1);
    test.assert(speciesStatus(0), uint8_t('S'), "wild encounter counts before gathering");

    test.assert(session.isActive(), true, "wild duel session is active");
    test.assert(session.awaitingPlayer(), true, "wild duel opens at a choice");
    test.assert(rngDraws, static_cast<uint8_t>(1),
                "choice entry commits exactly one bounded draw");
    test.assert(session.submitIntent({MenuIntentKind::None, 0}), false,
                "None is never a battle action");
    test.assert(session.submitIntent({MenuIntentKind::Back, 0}), false,
                "Back is never a battle action");
    test.assert(rngDraws, static_cast<uint8_t>(1),
                "navigation commits no new hidden RNG");
    test.assert(session.submitIntent({MenuIntentKind::Gather, 0}), true,
                "a wild gather submits");
    test.assert(rngDraws, static_cast<uint8_t>(2),
                "acceptance takes exactly one gather roll after the AI commit");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "the scripted hit grants on the acceptance frame");
    test.assert(session.isResultDwell(), false,
                "accepting a pick opens the concealed interval");
}

// End-to-end flow timing: exactly 2 concealed frame updates before the reveal,
// a held edge cannot skip them, no HP changes before the reveal, and exactly 68
// result dwell updates before a fresh choice.
void duelConcealAndDwellFlow(Test &test) {
    preparePlayer();
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(4, 1, false, 0);
    configureMatchup(battleSession(), FireAuthored, SpiritAuthored, FireAuthored,
                     FireAuthored, 100, 100);

    test.assert(openWildChoice(), false, "choice frame stays in battle");
    test.assert(modeState.battle.ui.menu.initialized(), true, "pick row opens");
    BattleFlow::update(MENU_EDGE_A); // pick row: commit the selected attack cell
    test.assert(battleSession().isResultDwell(), false,
                "selection never resolves on its own edge");
    test.assert(battleSession().result().kind, battle::ResultKind::None,
                "no result is published before the reveal");
    test.assert(rngDraws, static_cast<uint8_t>(1),
                "the committed pick is not rerolled by the flow");

    const uint8_t playerHp = battleSession().state().active[0].hp;
    const uint8_t opponentHp = battleSession().state().active[1].hp;
    uint16_t conceal = 0;
    while (!battleSession().isResultDwell() && conceal < 200) {
        test.assert(battleSession().state().active[0].hp, playerHp,
                    "no player damage before the reveal");
        test.assert(battleSession().state().active[1].hp, opponentHp,
                    "no foe damage before the reveal");
        BattleFlow::update(MENU_EDGE_A); // a held edge must not skip the interval
        ++conceal;
    }
    test.assert(conceal, kConcealTicks, "exactly 2 concealed frame updates");
    test.assert(battleSession().isResultDwell(), true, "reveal begins the result dwell");
    test.assert(battleSession().result().kind, battle::ResultKind::Attack,
                "the reveal publishes the round");
    test.assert(battleSession().state().active[1].hp, static_cast<uint8_t>(79),
                "winning hit lands 21 at the reveal");
    test.assert(battleSession().state().active[0].hp, hpAfterSpiritWin(battleSession().state()),
                "correct chip rule at the reveal");

    uint16_t dwell = 0;
    bool dwellReads = true;
    bool boundaryConsumed = false;
    while (battleSession().isResultDwell() && dwell < 400) {
        FxReadCounter::resetFrame();
        BattleFlow::update(dwell == 31 ? MENU_EDGE_A : 0);
        if (battleSession().isResultDwell() &&
            gameState.state == GameState_t::BATTLE) {
            // A steady result frame (still Result after the update) performs no
            // metadata reads; captions were prepared on the reveal transition.
            if (FxReadCounter::count() != 0) dwellReads = false;
        } else {
            // The 68th update transitions to Choice and legitimately reads
            // move-name metadata to build the next menu. It must also have
            // consumed the choice UI entry on that same frame.
            boundaryConsumed = !battleSession().consumeChoiceEntry();
        }
        ++dwell;
    }
    test.assert(dwell, kResultTicks, "exactly 68 result frame updates");
    test.assert(dwellReads, true, "steady result frames stay metadata-free");
    test.assert(boundaryConsumed, true, "the boundary frame consumes the choice entry");
    test.assert(battleSession().awaitingPlayer(), true,
                "the round returns to a fresh choice");

    // A new edge on the second clash may advance only after the 16-frame
    // HP animation and 16 settled frames. Never feed that edge to Choice.
    BattleFlow::update(MENU_EDGE_A);
    BattleFlow::update(0);
    BattleFlow::update(0);
    for (uint8_t i = 0; i < 31; ++i)
        BattleFlow::update(i == 28 ? MENU_EDGE_A : 0);
    test.assert(battleSession().duelResultTick(), uint8_t(31), "early A is discarded");
    test.assert(battleSession().state().damage[1], uint8_t(21),
                "repeat retains the full bonus hit");
    BattleFlow::update(MENU_EDGE_A);
    test.assert(battleSession().awaitingPlayer(), true, "fresh A ends repeat at 32");
    test.assert(battleSession().state().active[1].hp, uint8_t(58), "only two hits land");
    test.assert(battleSession().consumeChoiceEntry(), false, "picker built on dismissal");
    BattleFlow::update(0);
    test.assert(battleSession().awaitingPlayer(), true, "held dismissal cannot attack");

    // The handheld passes zero fresh edges while A stays held.
    configureMatchup(battleSession(), SpiritAuthored, SpiritAuthored, SpiritAuthored,
                     SpiritAuthored, 100, 100);
    BattleFlow::update(MENU_EDGE_A);
    BattleFlow::update(0);
    BattleFlow::update(0);
    for (uint8_t i = 0; i < 67; ++i) BattleFlow::update(0);
    test.assert(battleSession().duelResultTick(), uint8_t(67), "held A keeps full result");
    test.assert(battleSession().state().feedback, uint8_t(duel::Feedback::Trade),
                "trade stays visible until last frame");
    BattleFlow::update(0);
    test.assert(battleSession().awaitingPlayer(), true, "repeat timeout opens choice");
    exitBattle();
    gameState.state = GameState_t::WORLD;
}

// Attack indices belong to one combatant, even with identical reserves.
void duelRepeatCursor(Test &test) {
    preparePlayer();
    for (uint8_t i = 0; i < 3; ++i) {
        player.party[i] = player.party[0];
        player.party[i].attackMask = 7;
        player.creatureHPs[i] = 50;
    }
    auto open = [&]() {
        menu.clear();
        dialogMenu.clear();
        enterBattle();
        gameState.state = GameState_t::BATTLE;
        battleSession().setRng({scriptedRng});
        battleSession().beginWild(4, 1, false, 0);
        configureMatchup(battleSession(), FireAuthored, SpiritAuthored,
                         FireAuthored, FireAuthored, 100, 100);
        battleSession().stateForTest().active[0].attackMask = 7;
        openWildChoice();
        test.assert(modeState.battle.ui.menu.duelCursor(), int8_t(0), "fresh battle starts at zero");
    };
    auto accept = [&](uint8_t frames, int8_t expected) {
        BattleFlow::update(MENU_EDGE_A);
        BattleFlow::update(0);
        BattleFlow::update(0);
        for (uint8_t i = 0; i < frames; ++i)
            BattleFlow::update(i == 31 ? MENU_EDGE_A : 0);
        test.assert(battleSession().awaitingPlayer(), true, "cursor recall never commits");
        test.assert(modeState.battle.ui.menu.duelCursor(), expected, "next picker selection");
    };
    open();
    BattleFlow::update(MENU_NAV_RIGHT);
    accept(68, 1);
    accept(32, 1);
    test.assert(battleSession().result().index, uint8_t(1), "same move used on fresh A");
    BattleFlow::update(MENU_EDGE_B);
    BattleFlow::update(MENU_EDGE_B);
    test.assert(modeState.battle.ui.menu.duelCursor(), int8_t(1), "cancel restores the selected attack");
    BattleFlow::update(MENU_NAV_LEFT);
    BattleFlow::update(MENU_NAV_LEFT);
    BattleFlow::update(MENU_EDGE_A);
    BattleFlow::update(MENU_NAV_DOWN);
    accept(68, 0);
    test.assert(battleSession().state().activeSlot[0], uint8_t(2), "same species swap");
    battleSession().stateForTest().active[0].hp = 1;
    BattleFlow::update(MENU_NAV_RIGHT);
    accept(68, 0);
    test.assert(battleSession().state().activeSlot[0], uint8_t(0), "same species promotion");
    BattleFlow::update(MENU_NAV_RIGHT);
    accept(32, 1);
    exitBattle();
    open();
    exitBattle();
    gameState.state = GameState_t::WORLD;
}

// Transition-entry ownership: the flow must consume the result entry on the
// same frame the reveal happens (so the feedback union arm is built before that
// frame's draw) and the choice entry on the same frame the dwell boundary opens
// the next choice. Correct code leaves both flags cleared at the boundary.
void duelEntryFlagsConsumedSameFrame(Test &test) {
    preparePlayer();
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(4, 1, false, 0);
    configureMatchup(battleSession(), FireAuthored, SpiritAuthored, FireAuthored,
                     FireAuthored, 100, 100);

    openWildChoice();            // choice entry -> pick row
    BattleFlow::update(MENU_EDGE_A);  // commit the selected attack cell
    uint16_t conceal = 0;
    while (!battleSession().isResultDwell() && conceal < 200) {
        BattleFlow::update(0);
        ++conceal;
    }
    test.assert(conceal, kConcealTicks, "the reveal is 2 updates later");
    test.assert(battleSession().consumeResultEntry(), false,
                "result entry is consumed on the reveal frame");

    uint16_t dwell = 0;
    while (battleSession().isResultDwell() && dwell < 400) {
        BattleFlow::update(0);
        ++dwell;
    }
    test.assert(dwell, kResultTicks, "the dwell is 68 updates");
    test.assert(battleSession().consumeChoiceEntry(), false,
                "choice entry is consumed on the boundary frame");
    test.assert(battleSession().awaitingPlayer(), true, "the next choice is open");
    exitBattle();
    gameState.state = GameState_t::WORLD;
}

// Immediate wild escape resolves straight into the Result phase; the flow must
// still build the feedback union arm on that same submit update.
void duelEscapeEntryConsumedSameFrame(Test &test) {
    preparePlayer();
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(4, 1, true, 1);

    // Species 4 has no authored draw pair, so the foe rule (P05) offers no
    // GATHER row here: the action page is ITEMS -> ESCAPE.
    openWildChoice();              // choice entry -> pick row
    BattleFlow::update(MENU_EDGE_B);    // open the wild action page
    BattleFlow::update(MENU_NAV_DOWN);  // cursor -> ESCAPE
    BattleFlow::update(MENU_EDGE_A);    // submit Escape -> immediate Result
    test.assert(battleSession().isResultDwell(), true,
                "escape enters the result dwell immediately");
    test.assert(battleSession().result().kind, battle::ResultKind::Escape,
                "the escape result is published");
    test.assert(battleSession().consumeResultEntry(), false,
                "escape constructs feedback on the same update");
    exitBattle();
    gameState.state = GameState_t::WORLD;
}

// One atomic round at the session level: concealed first, then a single shared
// result. The first hit leaves the defender alive to reply.
void duelAtomicAttackRound(Test &test) {
    preparePlayer();
    battle::BattleSession session;
    session.setRng({scriptedRng});
    rngDraws = 0;
    session.beginWild(4, 1, false, 0);
    configureMatchup(session, FireAuthored, SpiritAuthored, FireAuthored,
                     FireAuthored, 100, 100);

    test.assert(session.submitIntent({MenuIntentKind::SelectMove, 0}), true,
                "an authored attack slot submits");
    test.assert(session.isResultDwell(), false, "the round starts concealed");
    test.assert(session.result().kind, battle::ResultKind::None,
                "no result is published while concealed");

    uint16_t revealTicks = 0;
    test.assert(runToResult(session, revealTicks), true, "the concealed round reveals");
    test.assert(revealTicks, kConcealTicks, "the reveal is 2 updates later");
    test.assert(session.result().kind, battle::ResultKind::Attack,
                "the revealed result is the shared attack");
    test.assert(session.state().active[0].hp, hpAfterSpiritWin(session.state()),
                "winning player takes any eligible chip");
    test.assert(session.state().active[1].hp, static_cast<uint8_t>(79),
                "winning hit lands 21");

    uint16_t dwellTicks = 0;
    test.assert(runToBoundary(session, dwellTicks), true, "the result dwell settles");
    test.assert(dwellTicks, kResultTicks, "the dwell is 68 updates");
}

// A lethal first hit cancels even a matching move, with no overkill.
void duelFirstHitCancelsReply(Test &test) {
    preparePlayer();
    player.creatureHPs[1] = 0;
    player.creatureHPs[2] = 0;
    battle::BattleSession session;
    session.setRng({scriptedRng});
    rngDraws = 0;
    player.party[0].loadSpecies(4, 9);
    session.beginWild(4, 1, false, 0);
    configureMatchup(session, SpiritAuthored, SpiritAuthored, SpiritAuthored,
                     SpiritAuthored, 5, 5);
    test.assert(session.state().first, uint8_t(0), "odd tie favors player");

    test.assert(session.submitIntent({MenuIntentKind::SelectMove, 0}), true,
                "the mirror trade submits");
    uint16_t revealTicks = 0;
    test.assert(runToResult(session, revealTicks), true, "the trade reveals");
    test.assert(session.state().active[0].hp, uint8_t(5), "no reply");
    test.assert(session.state().damage[0], uint8_t(0), "canceled hit removes zero");
    test.assert(session.state().damage[1], uint8_t(5), "display clamps overkill");
    test.assert(session.state().reveal[1], uint8_t(0), "canceled move still revealed");
    test.assert(session.result().outcome, battle::Outcome::Win, "first hit wins");
    test.assert(session.result().flags, uint8_t(battle::OPPONENT_FAINTED),
                "only opponent fainted");
    uint16_t dwellTicks = 0;
    test.assert(runToBoundary(session, dwellTicks), true, "the win dwell settles");
    test.assert(session.exitReady(), true, "the win is terminal");
    test.assert(player.creatureHPs[0], uint8_t(5), "winner keeps all HP");
    test.assert(session.state().feedback, uint8_t(duel::Feedback::Win), "win caption");
}

// An unusable kit carries empty sentinels in the shipping move snapshot and its
// WAIT (Pass) route commits no attack and receives the opponent default win.
void duelWaitReceivesDefaultWin(Test &test) {
    preparePlayer();
    battle::BattleSession session;
    session.setRng({scriptedRng});
    rngDraws = 0;
    session.beginWild(4, 1, false, 0);

    battle::BattleState &state = session.stateForTest();
    state.active[0].attackMask = 0;
    state.active[0].duelTypes = duelPairFromAuthored(static_cast<Type>(FireAuthored));
    state.active[0].hp = state.active[0].maxHp = 100;
    state.active[1].duelTypes = duelPairFromAuthored(static_cast<Type>(FireAuthored));
    state.active[1].hp = state.active[1].maxHp = 100;
    state.active[1].attackMask = static_cast<uint8_t>(1u << duel::foldType(SpiritAuthored));

    test.assert(duel::usableOptionCount(state, 0), static_cast<uint8_t>(0),
                "an unusable kit has no attack options");
    const battle::MoveSnapshot snapshot = session.moves();
    bool allEmpty = true;
    for (uint8_t slot = 0; slot < 4; ++slot)
        if (snapshot.moveIds[slot] != EMPTY_MOVE_ID) allEmpty = false;
    test.assert(allEmpty, true, "an unusable kit exposes only empty cells");

    test.assert(session.submitIntent({MenuIntentKind::Pass}), true,
                "the WAIT route submits");
    uint16_t revealTicks = 0;
    test.assert(runToResult(session, revealTicks), true, "WAIT reveals");
    // Spirit beats Fire -> 14 x1.5 = 21 into the waiting side, zero back.
    test.assert(session.state().active[0].hp, static_cast<uint8_t>(79),
                "the waiter takes the default win");
    test.assert(session.state().active[1].hp, static_cast<uint8_t>(100),
                "WAIT deals no damage");
}

// A voluntary swap that gets the incoming member KO'd must restore the outgoing
// original slot (2) when it still lives — not the first living slot (1).
void duelSwapKoRevertsToOutgoing(Test &test) {
    preparePlayer();
    battle::BattleSession session;
    session.setRng({scriptedRng});
    rngDraws = 0;
    session.beginWild(4, 1, false, 0);

    battle::BattleState &state = session.stateForTest();
    // Physically real post-switch shape: a 0 -> 2 switch leaves original slot 2
    // active with originals 0 and 1 living on the bench in party order. The
    // cached incoming creature keeps its authored id/level; only its type is
    // retyped (demo retype fixture).
    const uint8_t slot0Id = player.party[0].id;
    const uint8_t slot0Level = player.party[0].level;
    state.first = 0;
    state.bench[0][0].duelTypes = duelPairFromAuthored(static_cast<Type>(FireAuthored));

    state.partyCount[0] = 3;
    state.activeSlot[0] = 2;
    state.active[0].id = player.party[2].id;
    state.active[0].level = player.party[2].level;
    state.active[0].duelTypes = duelPairFromAuthored(static_cast<Type>(SpiritAuthored));
    state.active[0].hp = state.active[0].maxHp = 50;

    state.bench[0][0].id = slot0Id;
    state.bench[0][0].level = slot0Level;
    state.bench[0][0].hp = 9; // incoming: dies to the bonus switch hit
    state.bench[0][1].id = player.party[1].id;
    state.bench[0][1].level = player.party[1].level;
    state.bench[0][1].hp = 50; // living first-live slot that must NOT be chosen

    state.activeSlot[1] = 0;
    state.active[1].duelTypes = duelPairFromAuthored(static_cast<Type>(SpiritAuthored));
    state.active[1].hp = state.active[1].maxHp = 100;
    state.active[1].attackMask = static_cast<uint8_t>(1u << duel::foldType(SpiritAuthored));

    test.assert(session.submitIntent({MenuIntentKind::SelectParty, 0}), true,
                "the living incoming slot is selectable");
    uint16_t revealTicks = 0;
    test.assert(runToResult(session, revealTicks), true, "the swap round reveals");
    test.assert(state.activeSlot[0], static_cast<uint8_t>(2),
                "incoming KO restores the outgoing original slot");
    test.assert(state.active[0].id, player.party[2].id,
                "the restored member is the outgoing creature");
    test.assert(state.active[0].hp, static_cast<uint8_t>(50),
                "the restored member keeps its original-slot HP");
    test.assert(state.damage[0], static_cast<uint8_t>(9),
                "incoming switch damage uses base 6 with the type bonus");
    test.assert(state.feedback, static_cast<uint8_t>(duel::Feedback::DefaultWin),
                "switch hit keeps the default-win feedback caption");
}

// Neither level nor damage changes a tie. On round two, a lethal hit on
// the outgoing lead must still bring in the selected duplicate exactly once.
void duelLateSwitch(Test &test) {
    CreatureData_t seed = {};
    seed.hpSeed = 4;
    Creature partner;
    partner.level = 3;
    partner.setStats(seed);
    test.assert(partner.speed, uint8_t(12), "speed uses inverse HP seed");
    partner.level = 9;
    partner.setStats(seed);
    test.assert(partner.speed, uint8_t(12), "leveling preserves speed");
    seed.hpSeed = 7;
    partner.setStats(seed);
    test.assert(partner.speed, uint8_t(9), "a new form can change speed");

    preparePlayer();
    player.party[0].loadSpecies(4, 9);
    player.party[2] = player.party[0];
    player.creatureHPs[2] = 30;
    battle::BattleSession session;
    rngDraws = 0;
    session.setRng({scriptedRng});
    session.beginWild(4, 1, false, 0);
    configureMatchup(session, FireAuthored, SpiritAuthored, SpiritAuthored,
                     SpiritAuthored, 15, 80);
    battle::BattleState &state = session.stateForTest();
    test.assert(state.active[0].speed, state.active[1].speed, "level independent speed");
    test.assert(state.first, uint8_t(0), "player leads first tie");
    uint16_t ticks = 0;
    test.assert(session.submitIntent({MenuIntentKind::SelectMove, 0}), true, "open trade");
    runToResult(session, ticks);
    runToBoundary(session, ticks);
    test.assert(state.active[0].hp, uint8_t(6), "first trade leaves six HP");
    test.assert(state.first, uint8_t(1), "foe leads even tie");
    test.assert(session.submitIntent({MenuIntentKind::SelectParty, 2}), true, "late switch");
    runToResult(session, ticks);
    test.assert(state.first, uint8_t(1), "original priority retained");
    test.assert(state.hitSlot[0], uint8_t(0), "old slot identified");
    test.assert(state.hit[0].maxHp, uint8_t(15), "old maximum retained");
    test.assert(state.hit[0].hp, uint8_t(6), "old HP retained");
    test.assert(state.hit[0].duelTypes, duelPairFromAuthored(Type::FIRE), "old badges retained");
    test.assert(state.damage[0], uint8_t(6), "switch damage capped");
    test.assert(state.bench[0][0].hp, uint8_t(0), "outgoing partner fainted");
    test.assert(state.activeSlot[0], uint8_t(2), "selected duplicate enters");
    test.assert(state.active[0].hp, uint8_t(30), "incoming unharmed");
    test.assert(session.result().flags, uint8_t(battle::PLAYER_FAINTED), "faint reported");
    session.syncPlayerHp();
    test.assert(player.creatureHPs[0], uint8_t(0), "original slot synced");
    test.assert(player.creatureHPs[2], uint8_t(30), "selected slot synced");
}

// A switch does not create an attack when the opponent is waiting or has an
// unusable kit; that turn keeps the no-damage result.
void duelSwitchAgainstWaitDealsNoDamage(Test &test) {
    preparePlayer();
    battle::BattleSession session;
    session.setRng({scriptedRng});
    rngDraws = 0;
    session.beginWild(4, 1, false, 0);
    battle::BattleState &state = session.stateForTest();
    state.active[1].attackMask = 0;
    const uint8_t incomingSlot = 1;
    const uint8_t hpBefore = state.bench[0][0].hp;

    test.assert(session.submitIntent({MenuIntentKind::SelectParty, incomingSlot}), true,
                "switch against waiting opponent submits");
    uint16_t revealTicks = 0;
    test.assert(runToResult(session, revealTicks), true,
                "switch against waiting opponent resolves");
    test.assert(state.damage[0], static_cast<uint8_t>(0),
                "WAIT does no damage to incoming member");
    test.assert(state.active[0].hp, hpBefore,
                "incoming member keeps its HP against WAIT");
}

// An ordinary KO promotes the lowest living original slot.
void duelOrdinaryKoPromotesFirstLiving(Test &test) {
    preparePlayer();
    battle::BattleSession session;
    session.setRng({scriptedRng});
    rngDraws = 0;
    session.beginWild(4, 1, false, 0);
    configureMatchup(session, FireAuthored, FireAuthored, SpiritAuthored,
                     SpiritAuthored, 5, 100);
    test.assert(session.state().partyCount[0], static_cast<uint8_t>(3),
                "three player originals loaded");
    test.assert(session.submitIntent({MenuIntentKind::SelectMove, 0}), true,
                "an authored attack submits");
    uint16_t revealTicks = 0;
    test.assert(runToResult(session, revealTicks), true, "the knockout reveals");
    test.assert(session.state().activeSlot[0], static_cast<uint8_t>(1),
                "ordinary KO promotes the first living original slot");
    test.assert(session.state().active[0].hp != 0, true,
                "the promoted member is alive");
}

// P04 boundary + KO reply: at 75% a roll of 74 hits. The lure is granted on
// the acceptance frame, so the opponent's KO reply still loses the battle but
// never takes the lure back. Exactly one bound==100 roll is taken, after the
// Choice-entry AI commit (bound = option count).
void duelGatherHitKoReplyStillGrants(Test &test) {
    preparePlayer();
    player.creatureHPs[1] = 0;
    player.creatureHPs[2] = 0;
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    installDrawPairFixture(0, 8, 75);
    resetGatherRng(74);
    battle::BattleSession session;
    session.setRng({scriptedGatherRng});
    session.beginWild(0, 1, true, 1);
    configureMatchup(session, FireAuthored, FireAuthored, FireAuthored,
                     SpiritAuthored, 5, 100);

    test.assert(session.submitIntent({MenuIntentKind::Gather, 0}), true,
                "a wild gather submits");
    test.assert(gatherRolls, static_cast<uint8_t>(1),
                "the attempt takes exactly one gather roll");
    test.assert(rngBoundCount >= 2 && rngBounds[1] == 100, true,
                "the gather roll follows the AI commit roll");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "the hit grants one lure at acceptance, before the reply");
    uint16_t revealTicks = 0;
    test.assert(runToResult(session, revealTicks), true, "the gather round reveals");
    test.assert(revealTicks, kConcealTicks,
                "the attempt costs exactly one concealed turn");
    test.assert(session.result().kind, battle::ResultKind::Gather,
                "the revealed result is the gather");
    test.assert(static_cast<uint8_t>(session.result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Hit),
                "the attempt result is a hit, separate from the outcome");
    test.assert(session.result().index, static_cast<uint8_t>(8),
                "the hit result names the granted lure");
    test.assert(session.result().outcome, battle::Outcome::Lose,
                "the reply KOs the lone active and ends the battle");
    test.assert((session.result().flags & battle::PLAYER_FAINTED) != 0, true,
                "the gathering active is flagged faint");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "the KO reply never takes the granted lure back");
    test.assert(session.state().feedback,
                static_cast<uint8_t>(duel::Feedback::Lose),
                "a terminal gather KO shows the defeat caption");
}

// A hit gather whose reply KOs the active while a living reserve stands in:
// the reserve promotes, the countdown pauses on the KO round, the battle
// continues, and the granted lure stays granted.
void duelGatherHitPromotesReserve(Test &test) {
    preparePlayer();
    player.creatureHPs[0] = 1;
    player.creatureHPs[1] = 50;
    player.creatureHPs[2] = 0;
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    installDrawPairFixture(0, 8, 75);
    resetGatherRng(74);
    battle::BattleSession session;
    session.setRng({scriptedGatherRng});
    session.beginWild(0, 1, true, 1);
    battle::BattleState &state = session.stateForTest();
    state.gather.fleeTurns = 1;
    configureMatchup(session, FireAuthored, FireAuthored, FireAuthored,
                     SpiritAuthored, 1, 100);

    test.assert(session.state().active[0].hp, static_cast<uint8_t>(1),
                "active enters on one HP");
    test.assert(session.submitIntent({MenuIntentKind::Gather, 0}), true,
                "a wild gather submits");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "the hit grants at acceptance, before the KO reply");
    uint16_t revealTicks = 0;
    test.assert(runToResult(session, revealTicks), true, "the gather round reveals");
    test.assert(session.result().outcome, battle::Outcome::None,
                "an active KO neither ends nor flees while a reserve lives");
    test.assert(session.state().gather.fleeTurns, static_cast<uint8_t>(1),
                "the flee countdown pauses on an active KO");
    test.assert(session.state().activeSlot[0], static_cast<uint8_t>(1),
                "the living reserve promotes");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "promotion keeps the granted lure");
    test.assert(session.state().feedback,
                static_cast<uint8_t>(duel::Feedback::Gathered),
                "a non-terminal hit shows the gathered caption");
}

// Exercise the special-result guards after enough attacks to allow
// dismissal. A first-round fixture alone would mask a missing guard.
void duelProtectedRepeatResults(Test &test) {
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    installDrawPairFixture(0, 8, 75);
    resetGatherRng(74);
    battle::BattleSession session;
    session.setRng({scriptedGatherRng});
    session.beginWild(0, 1, true, 1);
    auto round = [&](MenuIntentKind kind, uint8_t hp, uint8_t foeHp, uint8_t expected) {
        configureMatchup(session, SpiritAuthored, SpiritAuthored, SpiritAuthored,
                         SpiritAuthored, hp, foeHp);
        test.assert(session.submitIntent({kind, 0}), true, "repeat submits");
        session.advance(true);
        test.assert(session.isResultDwell(), false, "A never skips concealment");
        session.advance();
        uint8_t frames = 0;
        while (session.isResultDwell() && frames < 80)
            session.advance(++frames == 32);
        test.assert(frames, expected, "only an ordinary repeat can advance");
    };
    round(MenuIntentKind::SelectMove, 100, 100, 68);
    round(MenuIntentKind::SelectMove, 100, 100, 32);
    round(MenuIntentKind::Gather, 100, 100, 68);
    test.assert(lureCount(8), uint8_t(1), "gather grants once");
    round(MenuIntentKind::SelectMove, 1, 100, 68);
    test.assert(session.awaitingPlayer(), true, "faint promotes a reserve");
    round(MenuIntentKind::SelectMove, 100, 1, 68);
    test.assert(session.exitReady(), true, "terminal result finishes in full");
}

// A surviving hit grants exactly one lure and the battle continues (no
// capture outcome). One success per battle: a second GATHER acceptance is
// refused as Unavailable with no roll and no further grant.
void duelGatherHitGrantsAndBattleContinues(Test &test) {
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    installDrawPairFixture(0, 8, 75);
    resetGatherRng(74);
    battle::BattleSession session;
    session.setRng({scriptedGatherRng});
    session.beginWild(0, 1, true, 1);
    configureMatchup(session, SpiritAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 100, 100);

    test.assert(session.submitIntent({MenuIntentKind::Gather, 0}), true,
                "a wild gather submits");
    uint16_t revealTicks = 0;
    test.assert(runToResult(session, revealTicks), true, "the surviving gather reveals");
    test.assert(session.result().outcome, battle::Outcome::None,
                "a hit is not a battle outcome");
    test.assert(session.state().over, false, "the encounter continues after a hit");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "exactly one lure is granted");
    test.assert(session.state().feedback,
                static_cast<uint8_t>(duel::Feedback::Gathered),
                "the footer shows the gathered caption on a hit");
    uint16_t dwellTicks = 0;
    test.assert(runToBoundary(session, dwellTicks), true, "the hit dwell settles");
    test.assert(dwellTicks, kResultTicks, "the hit dwell is 68 updates");
    test.assert(session.awaitingPlayer(), true, "a fresh choice follows the hit");
    test.assert(session.state().round, static_cast<uint8_t>(2),
                "the hit consumed exactly one round");

    test.assert(session.submitIntent({MenuIntentKind::Gather, 0}), false,
                "a second gather after a success is refused");
    test.assert(gatherRolls, static_cast<uint8_t>(1),
                "the refused second attempt takes no roll");
    test.assert(static_cast<uint8_t>(session.result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Unavailable),
                "the second attempt reports Unavailable");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "a second success never grants more");
    test.assert(session.awaitingPlayer(), true,
                "the refused attempt costs no turn");
}

// P04 boundaries at 50% (species 10 fold: item 2): 49 hits, 50 misses. A miss
// grants nothing, costs its turn, and a retry rolls independently.
void duelGatherBoundary50AndRetry(Test &test) {
    // 49 hits at 50%.
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    installDrawPairFixture(10, 2, 50);
    resetGatherRng(49);
    battle::BattleSession hit;
    hit.setRng({scriptedGatherRng});
    hit.beginWild(10, 1, true, 1);
    test.assert(hit.submitIntent({MenuIntentKind::Gather, 0}), true,
                "the 50% gather submits");
    test.assert(gatherRolls, static_cast<uint8_t>(1), "one roll at 50%");
    test.assert(lureCount(2), static_cast<uint8_t>(1), "49 hits at 50%");
    uint16_t ticks = 0;
    test.assert(runToResult(hit, ticks), true, "the 49-hit round reveals");
    test.assert(static_cast<uint8_t>(hit.result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Hit),
                "49 is a hit at 50%");
    test.assert(hit.result().index, static_cast<uint8_t>(2),
                "the hit names the folded species-10 lure");

    // 50 misses at 50%, then an independent retry hits.
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    installDrawPairFixture(10, 2, 50);
    resetGatherRng(50);
    battle::BattleSession miss;
    miss.setRng({scriptedGatherRng});
    miss.beginWild(10, 1, true, 1);
    configureMatchup(miss, SpiritAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 100, 100);
    test.assert(miss.submitIntent({MenuIntentKind::Gather, 0}), true,
                "the miss-boundary gather submits");
    test.assert(lureCount(2), static_cast<uint8_t>(0), "50 misses at 50%");
    test.assert(runToResult(miss, ticks), true, "the miss round reveals");
    test.assert(ticks, kConcealTicks, "a miss costs exactly one turn");
    test.assert(static_cast<uint8_t>(miss.result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Miss),
                "50 is a miss at 50%");
    test.assert(miss.result().outcome, battle::Outcome::None,
                "a miss leaves the battle running");
    test.assert(miss.state().feedback,
                static_cast<uint8_t>(duel::Feedback::Gather),
                "a miss keeps the gather caption");
    test.assert(runToBoundary(miss, ticks), true, "the miss dwell settles");
    test.assert(miss.state().round, static_cast<uint8_t>(2),
                "the miss consumed exactly one round");
    gatherRollValue = 49;
    test.assert(miss.submitIntent({MenuIntentKind::Gather, 0}), true,
                "a miss may be retried");
    test.assert(gatherRolls, static_cast<uint8_t>(2),
                "the retry takes its own independent roll");
    test.assert(lureCount(2), static_cast<uint8_t>(1),
                "the retry hit grants exactly one");
}

// P04 boundary at 75%: 75 misses (74 hits are proven by the KO-reply test).
void duelGatherBoundary75Miss(Test &test) {
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    installDrawPairFixture(0, 8, 75);
    resetGatherRng(75);
    battle::BattleSession session;
    session.setRng({scriptedGatherRng});
    session.beginWild(0, 1, true, 1);
    configureMatchup(session, SpiritAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 100, 100);

    test.assert(session.submitIntent({MenuIntentKind::Gather, 0}), true,
                "the 75% gather submits");
    test.assert(lureCount(8), static_cast<uint8_t>(0),
                "no grant on the acceptance frame for a miss");
    uint16_t ticks = 0;
    test.assert(runToResult(session, ticks), true, "the miss round reveals");
    test.assert(static_cast<uint8_t>(session.result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Miss),
                "75 misses at 75%");
    test.assert(session.result().outcome, battle::Outcome::None,
                "a 75% miss leaves the battle running");
    test.assert(lureCount(8), static_cast<uint8_t>(0), "a miss grants nothing");
}

// P04 full stack: a 99-count blocks the attempt distinctly (Full) with no
// roll and no turn; freeing one slot lets the same attempt roll and grant.
void duelGatherFullStackBlocks(Test &test) {
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 8, 99);
    installDrawPairFixture(0, 8, 75);
    resetGatherRng(74);
    battle::BattleSession session;
    session.setRng({scriptedGatherRng});
    session.beginWild(0, 1, true, 1);

    test.assert(session.submitIntent({MenuIntentKind::Gather, 0}), false,
                "a full stack refuses the gather");
    test.assert(gatherRolls, static_cast<uint8_t>(0),
                "the full stack takes no roll");
    test.assert(static_cast<uint8_t>(session.result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Full),
                "the full stack reports Full, distinct from a miss");
    test.assert(session.awaitingPlayer(), true, "the full stack costs no turn");
    test.assert(session.state().round, static_cast<uint8_t>(1),
                "the round counter is untouched by the refusal");
    test.assert(lureCount(8), static_cast<uint8_t>(99), "the stack stays at 99");

    player.inventory.lures[8] = 98;
    test.assert(session.submitIntent({MenuIntentKind::Gather, 0}), true,
                "one free slot admits the gather again");
    test.assert(gatherRolls, static_cast<uint8_t>(1),
                "the admitted attempt rolls exactly once");
    test.assert(lureCount(8), static_cast<uint8_t>(99),
                "the hit fills the freed slot exactly once");
}

// P04 unavailable refusals: an absent draw pair, a trainer battle, and an
// inactive session all refuse with no roll and no turn.
void duelGatherUnavailableRefusals(Test &test) {
    // Absent pair (species 4 row 255/0 on the real cart).
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    installDrawPairFixture(4, 255, 0);
    resetGatherRng(0);
    battle::BattleSession wild;
    wild.setRng({scriptedGatherRng});
    wild.beginWild(4, 1, true, 1);
    test.assert(wild.submitIntent({MenuIntentKind::Gather, 0}), false,
                "an absent pair refuses the gather");
    test.assert(gatherRolls, static_cast<uint8_t>(0), "no roll without a pair");
    test.assert(static_cast<uint8_t>(wild.result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Unavailable),
                "an absent pair reports Unavailable");
    test.assert(wild.awaitingPlayer(), true, "the refusal costs no turn");

    // Trainer battles never gather, boss row included.
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    battle::BattleSession trainer;
    trainer.setRng({scriptedGatherRng});
    trainer.beginTrainer(ArenaDemoFixture::trainer_champion);
    resetGatherRng(0); // discard any entry-commit probes; count from here
    test.assert(trainer.submitIntent({MenuIntentKind::Gather, 0}), false,
                "a trainer gather is refused");
    test.assert(gatherRolls, static_cast<uint8_t>(0),
                "a trainer refusal takes no gather roll");
    test.assert(static_cast<uint8_t>(trainer.result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Unavailable),
                "a trainer refusal reports Unavailable");

    // Inactive session: invalid state never consumes or rolls.
    battle::BattleSession inactive;
    inactive.setRng({scriptedGatherRng});
    resetGatherRng(0);
    test.assert(inactive.submitIntent({MenuIntentKind::Gather, 0}), false,
                "an inactive gather is refused");
    test.assert(gatherRolls, static_cast<uint8_t>(0),
                "an inactive refusal takes no roll");
}

// P04 replay proof: feedback playback (dwell advance spam, repeated submits
// during the concealed interval, result reads) never re-rolls or re-grants.
void duelGatherReplayNeverRegrants(Test &test) {
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    installDrawPairFixture(0, 8, 75);
    resetGatherRng(74);
    battle::BattleSession session;
    session.setRng({scriptedGatherRng});
    session.beginWild(0, 1, true, 1);
    configureMatchup(session, SpiritAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 100, 100);

    test.assert(session.submitIntent({MenuIntentKind::Gather, 0}), true,
                "the gather submits");
    test.assert(session.submitIntent({MenuIntentKind::Gather, 0}), false,
                "a duplicate submit inside the concealed interval is refused");
    test.assert(gatherRolls, static_cast<uint8_t>(1), "still exactly one roll");
    test.assert(lureCount(8), static_cast<uint8_t>(1), "still exactly one grant");
    uint16_t ticks = 0;
    test.assert(runToResult(session, ticks), true, "the round reveals");
    // Replay the whole dwell three times over: playback reads only.
    for (uint16_t replay = 0; replay < 3; ++replay) {
        for (uint16_t f = 0; f < 160 && session.isResultDwell(); ++f)
            session.advance();
        (void)session.result();
        (void)session.view();
        session.finishPresentation();
    }
    test.assert(gatherRolls, static_cast<uint8_t>(1),
                "replayed feedback never re-rolls");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "replayed feedback never re-grants");
    test.assert(session.awaitingPlayer(), true,
                "playback settles back to a fresh choice");
}

// Wild escape is immediate (no concealed interval) and cancels the round.
void duelEscapeCancelsRound(Test &test) {
    preparePlayer();
    battle::BattleSession session;
    session.setRng({scriptedRng});
    rngDraws = 0;
    session.beginWild(4, 1, true, 8);
    const uint8_t playerHp = session.state().active[0].hp;
    const uint8_t opponentHp = session.state().active[1].hp;

    test.assert(session.submitIntent({MenuIntentKind::Escape, 0}), true,
                "wild escape submits");
    test.assert(session.isResultDwell(), true,
                "escape resolves immediately into the result dwell");
    test.assert(session.result().kind, battle::ResultKind::Escape,
                "the result is the escape");
    test.assert(session.result().outcome, battle::Outcome::Escaped,
                "escape is terminal");
    test.assert(session.state().over, true, "escape closes the encounter");
    test.assert(session.state().active[0].hp, playerHp,
                "escape cancels the pending round (player HP unchanged)");
    test.assert(session.state().active[1].hp, opponentHp,
                "escape cancels the pending round (opponent HP unchanged)");
    test.assert(session.state().feedback,
                static_cast<uint8_t>(duel::Feedback::Escape),
                "the footer shows the escaped caption");

    uint16_t dwellTicks = 0;
    test.assert(runToBoundary(session, dwellTicks), true, "the escape dwell settles");
    test.assert(dwellTicks, kResultTicks, "the terminal dwell is 68 updates");
    test.assert(session.exitReady(), true, "escape is terminal after the dwell");
}

// The terminal sync writes every participating original slot back to the
// persistent roster, not just the active member.
void duelOriginalSlotHpSync(Test &test) {
    preparePlayer();
    battle::BattleSession session;
    session.setRng({scriptedRng});
    rngDraws = 0;
    session.beginWild(4, 1, false, 0);
    configureMatchup(session, FireAuthored, SpiritAuthored, FireAuthored,
                     FireAuthored, 100, 1); // one winning hit ends the fight
    session.stateForTest().first = 1; // foe chips before the winning reply

    test.assert(session.submitIntent({MenuIntentKind::SelectMove, 0}), true,
                "an authored attack submits");
    uint16_t revealTicks = 0;
    test.assert(runToResult(session, revealTicks), true, "the winning round reveals");
    test.assert(session.result().outcome, battle::Outcome::Win, "the foe is defeated");
    test.assert(session.state().feedback, static_cast<uint8_t>(duel::Feedback::Win),
                "a terminal win shows the win caption");
    const uint8_t bench1Hp = session.state().bench[0][0].hp;
    const uint8_t bench2Hp = session.state().bench[0][1].hp;

    uint16_t dwellTicks = 0;
    test.assert(runToBoundary(session, dwellTicks), true, "the win dwell settles");
    test.assert(session.exitReady(), true, "win is terminal");
    test.assert(player.creatureHPs[0], static_cast<uint8_t>(98),
                "active original slot syncs its post-round HP");
    test.assert(player.creatureHPs[1], bench1Hp, "living bench original slot 1 syncs");
    test.assert(player.creatureHPs[2], bench2Hp, "living bench original slot 2 syncs");
}

// P11 retired the guided deposit timed flee: a spent flee countdown never
// flees, even when the retired guided flag is passed, the round resolves
// None and play continues.
void duelFleeCaption(Test &test) {
    preparePlayer();
    battle::BattleSession session;
    session.setRng({scriptedRng});
    rngDraws = 0;
    session.beginWild(4, 1, true, 0, true);
    battle::BattleState &ostate = session.stateForTest();
    ostate.gather.fleeTurns = 1;
    configureMatchup(session, FireAuthored, FireAuthored, FireAuthored,
                     FireAuthored, 100, 100);
    test.assert(session.submitIntent({MenuIntentKind::SelectMove, 0}), true,
                "an ordinary attack submits");
    uint16_t oticks = 0;
    test.assert(runToResult(session, oticks), true, "the ordinary round reveals");
    test.assert(session.result().outcome, battle::Outcome::None,
                "ordinary play has no timed capture flee (P05)");
    test.assert(session.state().over, static_cast<uint8_t>(0),
                "the battle continues past the spent countdown");
    test.assert(static_cast<uint8_t>(session.result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::None),
                "an attack round carries no gather attempt");
    test.assert(session.state().drawn, static_cast<uint8_t>(0),
                "an attack round draws no lure");
}

// jp8.11.28: the Choice commit uses the authored persona/rate of the current
// trainer row, read exactly once at encounter entry. Rows here are the
// data/duel.toml authored trainer entries; an un-authored row and wild both
// stay Random/0.
void installAuthoredPersonaFixture() {
    fxDataFake::dataBase = DuelData::duelTrainerPersona;
    const uint32_t rateOffset = static_cast<uint32_t>(
        DuelData::duelTrainerRate - DuelData::duelTrainerPersona);
    for (uint8_t row = 0; row < DuelFixture::trainerCount; ++row) {
        fxDataFake::dataBytes[row] = DuelFixture::duelTrainerPersona[row];
        fxDataFake::dataBytes[rateOffset + row] = DuelFixture::duelTrainerRate[row];
    }
}

void duelAuthoredPersonaRows(Test &test) {
    struct Row { uint8_t id; uint8_t persona; uint8_t rate; };
    const Row rows[] = {
        {BattlePresets::copyPreset(BattlePresets::opening).trainerId, 1, 25},
        {ArenaDemoFixture::trainer_fortress, 1, 50}, // demo-fortress, reader override
        {ArenaDemoFixture::trainer_tricks,   2, 50}, // demo-tricks, frequency
        {ArenaDemoFixture::trainer_champion, 3, 50}, // demo-champion, anti-repeat
        {ArenaDemoFixture::trainer_starter,  0, 0},  // demo-starter, random
    };
    const uint8_t rowCount = sizeof(rows) / sizeof(rows[0]);
    installAuthoredPersonaFixture();
    for (uint8_t i = 0; i < rowCount; ++i) {
        test.assert(DuelFixture::duelTrainerPersona[rows[i].id], rows[i].persona,
                    "the generated persona table pins this row");
        test.assert(DuelFixture::duelTrainerRate[rows[i].id], rows[i].rate,
                    "the generated rate table pins this row");

        preparePlayer();
        menu.clear();
        dialogMenu.clear();
        enterBattle();
        gameState.state = GameState_t::BATTLE;
        rngDraws = 0;
        battleSession().setRng({scriptedRng});
        FxReadCounter::resetFrame();
        battleSession().beginTrainer(rows[i].id);
        test.assert(battleSession().isActive(), true,
                    "the authored row starts a duel");
        test.assert(static_cast<uint8_t>(battleSession().duelPersona()),
                    rows[i].persona, "the row's authored persona owns the choice");
        test.assert(battleSession().duelReadRate(), rows[i].rate,
                    "the row's authored rate owns the choice");
        test.assert(FxReadCounter::count(), static_cast<uint8_t>(2),
                    "the authored pair reads exactly once at entry");
        FxReadCounter::resetFrame();
        for (uint8_t frame = 0; frame < 4; ++frame) BattleFlow::update(0);
        test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                    "steady choice frames read nothing");
        exitBattle();
    }

    // Repeated entry and repeated Choice entries: one read set per entry, and
    // every later round reuses the stored pair without touching the cart.
    preparePlayer();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    FxReadCounter::resetFrame();
    battleSession().beginTrainer(ArenaDemoFixture::trainer_champion);
    const uint8_t firstEntryReads = FxReadCounter::count();
    test.assert(firstEntryReads, static_cast<uint8_t>(2),
                "the first entry reads the pair once");
    configureMatchup(battleSession(), FireAuthored, FireAuthored, FireAuthored,
                     FireAuthored, 200, 200);
    bool roundClean = true;
    for (uint8_t round = 0; round < 2; ++round) {
        test.assert(battleSession().submitIntent({MenuIntentKind::Pass, 0}), true,
                    "the repeated-entry round submits");
        uint16_t ticks = 0;
        while (!battleSession().awaitingPlayer() &&
               !battleSession().exitReady() && ticks++ < 200) {
            FxReadCounter::resetFrame();
            battleSession().advance();
            if (!battleSession().awaitingPlayer() && !battleSession().exitReady() &&
                FxReadCounter::count() != 0)
                roundClean = false;
        }
        test.assert(static_cast<uint8_t>(battleSession().duelPersona()),
                    static_cast<uint8_t>(3),
                    "a fresh Choice keeps the entry persona without a re-read");
        test.assert(battleSession().duelReadRate(), static_cast<uint8_t>(50),
                    "a fresh Choice keeps the entry rate");
    }
    test.assert(roundClean, true, "round frames never read the persona table");
    test.assert(battleSession().awaitingPlayer(), true,
                "the repeated rounds return to a fresh choice");
    FxReadCounter::resetFrame();
    battleSession().beginTrainer(ArenaDemoFixture::trainer_champion);
    test.assert(FxReadCounter::count(), firstEntryReads,
                "re-entry performs the same single entry read set");
    test.assert(battleSession().duelReadRate(), static_cast<uint8_t>(50),
                "re-entry restores the same authored rate");
    exitBattle();
    fxDataFake::dataBase = 0; // leave the shared fake unbound
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
}

// Trainer entry reveals only the active opponent. Bringing a bench opponent
// in later reveals that species at the switch transition, while preserving an
// already-owned progress marker.
void duelTrainerOpponentSeenOnEntry(Test &test) {
    preparePlayer();
    for (uint8_t id = 0; id < 64; ++id) worldProgress().species[id] = 0;
    recordOwned(1);

    battle::BattleSession session;
    session.setRng({scriptedRng});
    session.beginTrainer(0);
    const battle::BattleState &state = session.state();
    const uint8_t activeId = state.active[static_cast<uint8_t>(battle::Side::Opponent)].id;
    test.assert(session.isActive(), true, "trainer duel starts for seen tracking");
    test.assert(speciesStatus(activeId), uint8_t('S'),
                "active trainer opponent is marked seen on entry");
    test.assert(speciesStatus(1), uint8_t('O'),
                "trainer entry preserves an owned species marker");
    for (uint8_t slot = 0; slot < state.partyCount[1]; ++slot) {
        const uint8_t id = slot == state.activeSlot[1]
            ? state.active[1].id : state.bench[1][slot < state.activeSlot[1] ? slot : slot - 1].id;
        if (id != activeId && id != 1)
            test.assert(speciesStatus(id), uint8_t(0),
                        "inactive trainer opponent stays unseen on entry");
    }

    if (state.partyCount[1] > 1) {
        battle::applySwitch(session.stateForTest(), 1, 1);
        test.assert(session.state().activeSlot[1], uint8_t(1),
                    "bench trainer opponent can switch in for coverage");
        const uint8_t incomingId = session.state().active[1].id;
        test.assert(speciesStatus(incomingId), uint8_t('S'),
                    "incoming trainer opponent is marked seen on switch");
    }
}

// An empty or fully KO'd player party fails real setup. The duel has no Ready
// transition, so it must terminate at entry as a loss; the Flow then runs its
// normal defeat recovery (no opponent action, no win, no reward).
void duelExhaustedEntryIsLose(Test &test) {
    // Empty party: no occupied slot at all.
    player = Player();
    battle::BattleSession wildEmpty;
    wildEmpty.setRng({scriptedRng});
    wildEmpty.beginWild(4, 1, false, 0);
    test.assert(wildEmpty.isActive(), true, "empty-party wild entry stays active");
    test.assert(wildEmpty.awaitingPlayer(), false, "empty-party wild entry takes no input");
    test.assert(wildEmpty.exitReady(), true, "empty-party wild entry is terminal");
    test.assert(wildEmpty.result().outcome, battle::Outcome::Lose,
                "empty-party wild entry resolves as a loss");

    battle::BattleSession trainerEmpty;
    trainerEmpty.setRng({scriptedRng});
    trainerEmpty.beginTrainer(0);
    test.assert(trainerEmpty.exitReady(), true, "empty-party trainer entry is terminal");
    test.assert(trainerEmpty.result().outcome, battle::Outcome::Lose,
                "empty-party trainer entry resolves as a loss");

    // All-KO party: occupied slots but every stored HP is zero.
    preparePlayer();
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) player.creatureHPs[slot] = 0;
    battle::BattleSession wildKo;
    wildKo.setRng({scriptedRng});
    wildKo.beginWild(4, 1, false, 0);
    test.assert(wildKo.exitReady(), true, "all-KO wild entry is terminal");
    test.assert(wildKo.result().outcome, battle::Outcome::Lose,
                "all-KO wild entry resolves as a loss");

    battle::BattleSession trainerKo;
    trainerKo.setRng({scriptedRng});
    trainerKo.beginTrainer(0);
    test.assert(trainerKo.exitReady(), true, "all-KO trainer entry is terminal");
    test.assert(trainerKo.result().outcome, battle::Outcome::Lose,
                "all-KO trainer entry resolves as a loss");
}

// Gapped party (P01): vacancies at any position never enter the battle
// party; dense battle indices map back to the real party slots at switch
// and HP-sync boundaries, and a vacant lead promotes the first real member.
void duelGappedPartyEntryAndSync(Test &test) {
    preparePlayer();
    const uint8_t leadSpecies = player.party[0].id;
    const uint8_t tailSpecies = player.party[2].id;
    const uint8_t leadHp = player.creatureHPs[0];
    player.party[1].clearVacancy();
    player.creatureHPs[1] = 0;
    battle::BattleSession session;
    session.setRng({scriptedRng});
    session.beginWild(4, 1, false, 0);
    battle::BattleState &state = session.stateForTest();
    test.assert(state.partyCount[static_cast<uint8_t>(battle::Side::Player)],
                static_cast<uint8_t>(2), "gap party counts occupied only");
    test.assert(state.active[static_cast<uint8_t>(battle::Side::Player)].id,
                leadSpecies, "gap party lead is real slot 0");
    test.assert(state.bench[static_cast<uint8_t>(battle::Side::Player)][0].id,
                tailSpecies, "gap party bench is real slot 2");
    battle::applySwitch(state, 0, 1);
    test.assert(state.activeSlot[0], uint8_t(1), "gap bench switch applies");
    test.assert(state.active[static_cast<uint8_t>(battle::Side::Player)].id,
                tailSpecies, "switched-in member is real slot 2");
    state.active[static_cast<uint8_t>(battle::Side::Player)].hp = 3;
    session.syncPlayerHp();
    test.assert(player.creatureHPs[2], static_cast<uint8_t>(3),
                "HP sync writes the real tail slot");
    test.assert(player.creatureHPs[1], static_cast<uint8_t>(0),
                "HP sync leaves the vacancy at zero");
    test.assert(player.creatureHPs[0], leadHp,
                "HP sync writes the benched lead slot");

    // Vacant lead: real slot 1 leads the battle.
    preparePlayer();
    const uint8_t midSpecies = player.party[1].id;
    player.party[0].clearVacancy();
    player.creatureHPs[0] = 0;
    battle::BattleSession vacantLead;
    vacantLead.setRng({scriptedRng});
    vacantLead.beginWild(4, 1, false, 0);
    test.assert(vacantLead.stateForTest().active[static_cast<uint8_t>(battle::Side::Player)].id,
                midSpecies, "vacant lead promotes real slot 1");
    test.assert(vacantLead.stateForTest().partyCount[static_cast<uint8_t>(battle::Side::Player)],
                static_cast<uint8_t>(2), "vacant lead counts occupied only");

    // Lone species 0 battles as a real one-member party.
    player = Player();
    player.loadCreature(0, 0);
    player.party[0].level = 3;
    player.creatureHPs[0] = 10;
    player.party[1].clearVacancy();
    player.party[2].clearVacancy();
    battle::BattleSession lone;
    lone.setRng({scriptedRng});
    lone.beginWild(4, 1, false, 0);
    test.assert(lone.stateForTest().active[static_cast<uint8_t>(battle::Side::Player)].id,
                static_cast<uint8_t>(0), "lone species 0 leads");
    test.assert(lone.stateForTest().partyCount[static_cast<uint8_t>(battle::Side::Player)],
                static_cast<uint8_t>(1), "lone species 0 counts one");
}

// The bench attack-type mask is the member's authored field verbatim; an empty
// kit carries mask zero. A phantom spirit bit would invent a spirit counter
// (spirit beats fire) that the authored set never grants.
void duelBenchMaskSkipsEmptySlots(Test &test) {
    preparePlayer();
    // Two-member party: original slot 0 active, slot 1 the sole bench member.
    for (uint8_t slot = 2; slot < PARTY_SIZE; ++slot) player.party[slot].level = 0;
    player.party[0].level = 5;
    player.party[1].level = 5;
    player.creatureHPs[0] = 40;
    player.creatureHPs[1] = 40;

    const uint8_t plantBit =
        static_cast<uint8_t>(1u << duel::foldType(static_cast<uint8_t>(Type::PLANT)));
    player.party[1].attackMask = plantBit;

    battle::BattleSession session;
    session.setRng({scriptedRng});
    rngDraws = 0;
    session.beginWild(4, 1, false, 0);

    const uint8_t mask =
        session.state().bench[0][0].attackMask;
    test.assert(mask, plantBit, "bench mask is exactly the real plant attack");
    test.assert(static_cast<uint8_t>(mask & 1u), static_cast<uint8_t>(0),
                "no phantom spirit bench bit");
    test.assert(static_cast<uint8_t>(mask & static_cast<uint8_t>(1u << 3)),
                static_cast<uint8_t>(0), "no phantom fire-counter bench bit");

    // Empty kit: the mask must be zero, and WAIT stays the only option.
    player.party[1].attackMask = 0;
    battle::BattleSession emptyKit;
    emptyKit.setRng({scriptedRng});
    emptyKit.beginWild(4, 1, false, 0);
    test.assert(emptyKit.state().bench[0][0].attackMask,
                static_cast<uint8_t>(0), "empty bench mask is zero");
}

// A trade scales each side's OUTGOING hit by its own matchup: damage is what the
// side RECEIVES. Player Fire vs foe Water, both Spirit: player outgoing weak (3),
// foe outgoing bonus (9), so the player takes 9 and the foe takes 3.
void duelTradeScalesOutgoing(Test &test) {
    preparePlayer();
    battle::BattleSession session;
    session.setRng({scriptedRng});
    rngDraws = 0;
    session.beginWild(4, 1, false, 0);
    configureMatchup(session, FireAuthored, SpiritAuthored,
                     static_cast<uint8_t>(Type::WATER), SpiritAuthored, 100, 100);

    test.assert(session.submitIntent({MenuIntentKind::SelectMove, 0}), true,
                "the spirit mirror trade submits");
    uint16_t revealTicks = 0;
    test.assert(runToResult(session, revealTicks), true, "the trade reveals");
    test.assert(session.state().active[0].hp, static_cast<uint8_t>(91),
                "player receives the foe's bonus outgoing");
    test.assert(session.state().active[1].hp, static_cast<uint8_t>(97),
                "foe receives the player's weak outgoing");
    test.assert(session.state().damage[0], static_cast<uint8_t>(9),
                "footer damage[player] is the received bonus");
    test.assert(session.state().damage[1], static_cast<uint8_t>(3),
                "footer damage[foe] is the received weak");
    test.assert(session.state().feedback, static_cast<uint8_t>(duel::Feedback::Trade),
                "trade caption");
}

// --- P04: gather grants a lure in the bag, never a creature in the store ---

// Empty store with a cold journal, then a real gatherable wild session against
// species 0 (real pair: item 8 @75%) driven through the live flow.
void beginCommitSession() {
    flashFakeReset();
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    installDrawPairFixture(0, 8, 75);
    resetGatherRng(74);
    battleSession().setRng({scriptedGatherRng});
    battleSession().beginWild(0, 1, true, 1);
}

void drainBattleResultFrame();

// Submit GATHER through the live B action page.
void submitGatherFlow() {
    openWildChoice();              // choice entry -> pick row
    BattleFlow::update(MENU_EDGE_B);    // open the wild action page (GATHER first)
    BattleFlow::update(MENU_EDGE_A);    // submit GATHER
}

// Run frames until the battle returns to a fresh choice (post-dwell).
void settleToChoiceFlow() {
    for (uint16_t f = 0; f < 4096 && !battleSession().awaitingPlayer() &&
                         gameState.state == GameState_t::BATTLE; ++f)
        BattleFlow::update(0);
    if (dialogMenu.peek()) openWildChoice();
}

// ESCAPE is the last wild action with or without a remaining draw.
void escapeFlowToWorld() {
    BattleFlow::update(MENU_EDGE_B);    // wild action page
    BattleFlow::update(MENU_NAV_UP);    // wrap to ESCAPE
    BattleFlow::update(MENU_EDGE_A);    // submit Escape
    for (uint16_t f = 0; f < 4096 && gameState.state != GameState_t::WORLD; ++f)
        BattleFlow::update(0);
}

uint8_t occupiedSlots() {
    uint8_t count = 0;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        StoreRecord record;
        storeRead(i, record);
        if (record.id != 255) ++count;
    }
    return count;
}

// P04 flow hit: exactly one lure lands in the bag on the acceptance frame,
// the collection is untouched, the battle continues, and neither escape nor
// later frames add anything.
void duelGatherHitGrantsLureNoStore(Test &test) {
    beginCommitSession();
    configureMatchup(battleSession(), SpiritAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 100, 100);

    submitGatherFlow();
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "the hit grants one lure at acceptance through the live flow");
    test.assert(gatherRolls, static_cast<uint8_t>(1), "exactly one gather roll");
    test.assert(occupiedSlots(), static_cast<uint8_t>(0),
                "no creature is stored by a gather hit");
    settleToChoiceFlow();
    test.assert(battleSession().awaitingPlayer(), true,
                "the battle continues after the hit");
    test.assert(static_cast<uint8_t>(battleSession().result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Hit),
                "the flow round reports the hit attempt");
    test.assert(battleSession().result().outcome, battle::Outcome::None,
                "the hit is not a battle outcome");

    escapeFlowToWorld();
    test.assert(gameState.state, GameState_t::WORLD,
                "the escape terminal returns to the world");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "the lure is retained on escape");
    test.assert(occupiedSlots(), static_cast<uint8_t>(0),
                "escape stores no creature");
    drainBattleResultFrame();

    for (uint8_t i = 0; i < 8; ++i) BattleFlow::update(0);
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "later frames never re-grant");
    test.assert(occupiedSlots(), static_cast<uint8_t>(0),
                "later frames never store");
}

// P04 flow miss at the 75 boundary (roll 75): nothing is granted or stored,
// the foe's HP is irrelevant, and the battle continues to a fresh choice.
void duelGatherMissFlowNoGrant(Test &test) {
    beginCommitSession();
    gatherRollValue = 75;
    configureMatchup(battleSession(), SpiritAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 100, 100);

    submitGatherFlow();
    test.assert(lureCount(8), static_cast<uint8_t>(0),
                "a miss grants nothing at acceptance");
    for (uint16_t f = 0; f < 4096 && !battleSession().isResultDwell(); ++f)
        BattleFlow::update(0);
    test.assert(battleSession().state().feedback,
                static_cast<uint8_t>(duel::Feedback::Gather),
                "a miss keeps the gather caption at the reveal");
    settleToChoiceFlow();
    test.assert(battleSession().awaitingPlayer(), true,
                "the battle continues after a miss");
    test.assert(modeState.battle.ui.menu.duelCursor(), int8_t(0), "GATHER resets cursor");
    test.assert(static_cast<uint8_t>(battleSession().result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Miss),
                "the flow round reports the miss attempt");

    escapeFlowToWorld();
    test.assert(gameState.state, GameState_t::WORLD,
                "the escape terminal returns to the world");
    test.assert(lureCount(8), static_cast<uint8_t>(0), "a miss stores no lure");
    test.assert(occupiedSlots(), static_cast<uint8_t>(0),
                "a miss stores no creature");
    drainBattleResultFrame();
}

// P04: the granted lure is ordinary bag state -- it survives an explicit
// checkpoint and reload exactly once, and the store stays empty throughout.
void duelGatherHitSurvivesCheckpoint(Test &test) {
    beginCommitSession();
    configureMatchup(battleSession(), SpiritAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 100, 100);

    submitGatherFlow();
    settleToChoiceFlow();
    escapeFlowToWorld();
    drainBattleResultFrame();
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "the hit granted exactly one lure before the checkpoint");

    SaveController::begin(GameState_t::WORLD);
    for (uint16_t s = 0; s < 256 && saveInProgress(); ++s)
        SaveController::advance();
    test.assert(saveInProgress(), false, "the gather checkpoint completes");

    SaveFile reboot = {};
    memset(reboot.partySlots, 255, 3);
    test.assert(storeBoot(reboot), true, "the gather checkpoint reboots");
    test.assert(occupiedSlots(), static_cast<uint8_t>(0),
                "no creature was stored across the checkpoint");
    item::inventoryClear(player.inventory);
    test.assert(SaveController::load(), true, "the gather checkpoint loads");
    test.assert(player.inventory.lures[8], static_cast<uint8_t>(1),
                "the granted lure survives save/reload exactly once");
}

// P04: a gather hit writes no store record even when the collection is
// completely full -- bag +1, all 128 records untouched.
void duelGatherHitNoStoreWriteFullStore(Test &test) {
    beginCommitSession();
    SaveFile save = {};
    memset(save.partySlots, 255, 3);
    StoreRecord filler = {};
    filler.id = 0;
    filler.exp = levelExpThreshold(3);
    filler.attackMask = 2;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        uint8_t slot = 255;
        test.assert(storeAdd(filler, slot), true, "fill the 128-slot collection");
        if (i % 16 == 15) {
            saveBegin();
            SaveStep step = SaveStep::Idle;
            for (uint16_t s = 0; s < 256 && saveInProgress(); ++s)
                step = saveStepAdvance(save);
            test.assert(step, SaveStep::Done, "the full collection checkpoint completes");
        }
    }
    test.assert(occupiedSlots(), static_cast<uint8_t>(STORE_CAPACITY),
                "the collection is full");

    configureMatchup(battleSession(), SpiritAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 100, 100);
    test.assert(battleSession().submitIntent({MenuIntentKind::Gather, 0}), true,
                "the full-store gather submits");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "the hit grants its lure into the bag");
    uint16_t ticks = 0;
    test.assert(runToResult(battleSession(), ticks), true, "the gather round reveals");
    test.assert(static_cast<uint8_t>(battleSession().result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Hit),
                "the full-store round still reports the hit");
    test.assert(occupiedSlots(), static_cast<uint8_t>(STORE_CAPACITY),
                "a gather hit adds no slot to a full store");
    StoreRecord first = {};
    StoreRecord last = {};
    test.assert(storeRead(0, first), true, "the first record is readable");
    test.assert(storeRead(STORE_CAPACITY - 1, last), true, "the last record is readable");
    test.assert(first.id, static_cast<uint8_t>(0), "the first record is untouched");
    test.assert(last.id, static_cast<uint8_t>(0), "the last record is untouched");

    test.assert(runToBoundary(battleSession(), ticks), true, "the dwell settles");
    test.assert(battleSession().submitIntent({MenuIntentKind::Escape, 0}), true,
                "the wild escape submits after the gather");
    for (uint16_t f = 0; f < 4096 && gameState.state != GameState_t::WORLD; ++f)
        BattleFlow::update(0);
    test.assert(gameState.state, GameState_t::WORLD,
                "the full-store gather battle still ends cleanly");
    test.assert(occupiedSlots(), static_cast<uint8_t>(STORE_CAPACITY),
                "battle end adds no slot to the full store");
    drainBattleResultFrame();
    test.assert(occupiedSlots(), static_cast<uint8_t>(STORE_CAPACITY),
                "dispatch adds no slot to the full store");
}

// One world frame with no buttons: consumes a queued battle result through
// the fake VM seam (the runMap dispatch returns before input).
void drainBattleResultFrame() {
    worldInteractionFake::pressedA = false;
    worldInteractionFake::pickerButtons = 0;
    worldMovementFake::pendingButtons = 0;
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    WorldEngine::runMap(worldState());
}

// P04: with the journal under pressure (pending entries at the cap, where a
// store write would be refused), a gather hit still grants its lure and
// writes no store record at all -- there is no commit left to refuse.
void duelGatherHitNoStoreWriteJournal(Test &test) {
    beginCommitSession();
    StoreRecord probe = {};
    probe.id = 9;
    probe.exp = levelExpThreshold(1);
    probe.attackMask = 2;
    uint8_t slot = 255;
    uint8_t probes = 0;
    while (storeAdd(probe, slot)) ++probes; // fills distinct pending entries
    test.assert(probes > 0, true, "the journal seam filled pending entries");
    const uint8_t occupiedBefore = occupiedSlots();

    configureMatchup(battleSession(), SpiritAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 100, 100);
    test.assert(battleSession().submitIntent({MenuIntentKind::Gather, 0}), true,
                "the journal-pressure gather submits");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "the hit grants into the bag under journal pressure");
    test.assert(occupiedSlots(), occupiedBefore,
                "a gather hit writes no store record under journal pressure");
    uint16_t ticks = 0;
    test.assert(runToResult(battleSession(), ticks), true, "the gather round reveals");
    test.assert(occupiedSlots(), occupiedBefore,
                "the revealed round still wrote nothing");
    test.assert(runToBoundary(battleSession(), ticks), true, "the dwell settles");
    test.assert(battleSession().submitIntent({MenuIntentKind::Escape, 0}), true,
                "the wild escape submits after the gather");
    for (uint16_t f = 0; f < 4096 && gameState.state != GameState_t::WORLD; ++f)
        BattleFlow::update(0);
    test.assert(gameState.state, GameState_t::WORLD,
                "the journal-pressure gather battle still ends cleanly");
    drainBattleResultFrame();
    test.assert(occupiedSlots(), occupiedBefore,
                "dispatch commits nothing after a gather hit");
}

// A faster foe queues defeat once, after the dwell completes.
void duelFasterFoeQueuesDefeatOnce(Test &test) {
    flashFakeReset();
    BattleFlow::resetDefeatLessonForTest();
    // Exhaustion is a non-attack loss. It must leave the first-clash lesson
    // available for the actual losing move matchup below.
    player = Player();
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(4, 1, false, 0);
    BattleFlow::update(0);
    test.assert(gameState.state, GameState_t::WORLD,
                "empty-party defeat returns through the flow");
    drainBattleResultFrame();
    test.assert(dialogMenu.pageIndex[0] != BattlePanels::Recovery + 3, true,
                "non-attack defeat does not show a matchup lesson");

    preparePlayer();
    player.creatureHPs[1] = 0;
    player.creatureHPs[2] = 0;
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(4, 1, false, 0);
    configureMatchup(battleSession(), FireAuthored, FireAuthored, SpiritAuthored,
                     SpiritAuthored, 5, 5);

    battleSession().stateForTest().first = 1;
    openWildChoice();              // choice entry -> pick row
    // The menu is now built from the live combatant. Pin its exact authored
    // choice mask after entry so the selected index resolves to Fire (3).
    battleSession().stateForTest().active[0].attackMask =
        static_cast<uint8_t>(1u << duel::foldType(FireAuthored));
    battleSession().stateForTest().active[1].attackMask =
        static_cast<uint8_t>(1u << duel::foldType(SpiritAuthored));
    BattleFlow::update(MENU_EDGE_A);    // commit the single attack cell
    bool queuedDuringDwell = false;
    uint8_t revealPlayer = duel::NO_TYPE;
    uint8_t revealFoe = duel::NO_TYPE;
    for (uint16_t f = 0; f < 4096 && gameState.state == GameState_t::BATTLE; ++f) {
        BattleFlow::update(0);
        if (battleSession().isResultDwell()) {
            revealPlayer = battleSession().state().reveal[0];
            revealFoe = battleSession().state().reveal[1];
        }
        if (gameState.state == GameState_t::BATTLE &&
            WorldEngine::pendingBattleResultForTest() != nullptr)
            queuedDuringDwell = true;
    }
    test.assert(queuedDuringDwell, false,
                "no result is queued during the terminal dwell");
    test.assert(gameState.state, GameState_t::WORLD,
                "the loss returns to the world");
    test.assert(revealPlayer, duel::foldType(FireAuthored),
                "player Fire move is in the reveal");
    test.assert(revealFoe, duel::foldType(SpiritAuthored),
                "foe Spirit move is in the reveal");
    test.assert(duel::relation(revealPlayer, revealFoe),
                static_cast<uint8_t>(duel::REL_LOSE),
                "the actual revealed matchup is a player loss");
    const BattleResultFacts *pending = WorldEngine::pendingBattleResultForTest();
    test.assert(pending != nullptr, true, "a loss queues a world result");
    if (pending != nullptr) {
        test.assert(pending->globalSlot, static_cast<uint8_t>(GLOBAL_DEFEAT),
                    "a loss routes to the defeat global");
        test.assert(pending->identity, static_cast<uint8_t>(4),
                    "the defeat facts carry the foe species by value");
        test.assert(pending->level, static_cast<uint8_t>(1),
                    "the defeat facts carry the foe level by value");
        test.assert(pending->lesson, static_cast<uint8_t>(4),
                    "the copied first-clash lesson encodes Spirit versus Fire");
    }
    // TEST routes global scripts through WorldInteractionFake, which records
    // the request but does not execute the script's `say`. Seed the authored
    // defeat body's first say page so dispatchBattleResult can prove it
    // replaces that page with the copied matchup lesson.
    dialogMenu.pushScriptPage(BattlePanels::Wild + 4);
    drainBattleResultFrame();
    test.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "the defeat dispatches exactly once");
    test.assert(dialogMenu.peek(), true, "defeat body page remains visible");
    test.assert(dialogMenu.pageIndex[0],
                static_cast<uint16_t>(BattlePanels::Recovery + 3),
                "one lost Fire versus Spirit clash reports both types");

    // A later lost clash in the same boot gets the ordinary defeat text only.
    preparePlayer();
    player.creatureHPs[1] = 0;
    player.creatureHPs[2] = 0;
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(4, 1, false, 0);
    configureMatchup(battleSession(), FireAuthored, FireAuthored, SpiritAuthored,
                     SpiritAuthored, 5, 5);
    battleSession().stateForTest().first = 1;
    openWildChoice();
    battleSession().stateForTest().active[0].attackMask =
        static_cast<uint8_t>(1u << duel::foldType(FireAuthored));
    battleSession().stateForTest().active[1].attackMask =
        static_cast<uint8_t>(1u << duel::foldType(SpiritAuthored));
    BattleFlow::update(MENU_EDGE_A);
    for (uint16_t f = 0; f < 4096 && gameState.state == GameState_t::BATTLE; ++f)
        BattleFlow::update(0);
    drainBattleResultFrame();
    test.assert(dialogMenu.pageIndex[0] != BattlePanels::Recovery + 3, true,
                "the matchup lesson is shown once per boot");
}

bool callbackSeen = false;
battle::Outcome callbackOutcome = battle::Outcome::None;
void recordingTerminalCallback(battle::Outcome outcome) {
    callbackSeen = true;
    callbackOutcome = outcome;
}

// Packet .11 callback isolation: an arena-style terminal callback still
// receives the outcome (and the gather commit still precedes it), but the
// captured facts are discarded -- the world queues nothing.
void duelCallbackOwnsTerminal(Test &test) {
    beginCommitSession();
    configureMatchup(battleSession(), SpiritAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 100, 100);
    callbackSeen = false;
    callbackOutcome = battle::Outcome::None;
    BattleFlow::update(0, recordingTerminalCallback);            // choice entry
    BattleFlow::update(MENU_EDGE_B, recordingTerminalCallback);  // action page
    BattleFlow::update(MENU_EDGE_A, recordingTerminalCallback);  // GATHER (hit)
    test.assert(dialogMenu.peek(), false, "callback battle skips the wild intro");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "the hit grants at acceptance, before any terminal");
    for (uint16_t f = 0; f < 4096 && !battleSession().awaitingPlayer(); ++f)
        BattleFlow::update(0, recordingTerminalCallback);
    test.assert(callbackSeen, false,
                "a gather hit is not a terminal callback");
    BattleFlow::update(MENU_EDGE_B, recordingTerminalCallback);    // action page
    BattleFlow::update(MENU_NAV_DOWN, recordingTerminalCallback);  // ESCAPE after successful draw
    BattleFlow::update(MENU_EDGE_A, recordingTerminalCallback);    // Escape
    for (uint16_t f = 0; f < 4096 && !callbackSeen; ++f)
        BattleFlow::update(0, recordingTerminalCallback);

    test.assert(callbackSeen, true, "the callback owns the terminal");
    test.assert(static_cast<uint8_t>(callbackOutcome),
                static_cast<uint8_t>(battle::Outcome::Escaped),
                "the callback receives the escape outcome, never a gather outcome");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "the gather grant precedes and survives the callback terminal");
    test.assert(occupiedSlots(), static_cast<uint8_t>(0),
                "a gather hit stores no creature");
    test.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "a callback-owned battle queues no world result");
    exitBattle(); // harness cleanup: the callback owner transitions itself
    gameState.state = GameState_t::WORLD;
}

// Packet .11 interruption: abandoning a battle during its result dwell (no
// terminal finish) queues nothing and stores nothing. P04: the lure was
// granted on the acceptance frame, so it is already in the bag (retained,
// like escape/defeat) -- interruption cannot half-grant or duplicate it.
// The abandonment itself is the substitution -- a power cut mid-battle cannot
// be driven on the host -- but the no-finish/no-store invariant is real.
void duelInterruptedBattleQueuesNothing(Test &test) {
    beginCommitSession();
    configureMatchup(battleSession(), SpiritAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 100, 100);
    openWildChoice();              // choice entry -> pick row
    BattleFlow::update(MENU_EDGE_B);    // wild action page (GATHER first)
    BattleFlow::update(MENU_EDGE_A);    // submit GATHER (scripted hit)
    for (uint16_t f = 0; f < 4096 && !battleSession().isResultDwell(); ++f)
        BattleFlow::update(0);
    test.assert(battleSession().isResultDwell(), true,
                "the interruption lands inside the result dwell");

    exitBattle(); // interruption: reconstruct without finishBattle
    gameState.state = GameState_t::WORLD;
    test.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "an interrupted battle queues no result");
    test.assert(occupiedSlots(), static_cast<uint8_t>(0),
                "an interrupted battle stores no creature");
    test.assert(lureCount(8), static_cast<uint8_t>(1),
                "the acceptance-frame grant is whole or absent, never partial");
    drainBattleResultFrame();
    test.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "no result appears on the world frame after interruption");
}

// P04: a missed gather (75 at 75%) grants and stores nothing; escaping
// afterwards leaves bag and collection exactly as they were.
void duelGatherMissThenEscapeNoStore(Test &test) {
    beginCommitSession();
    gatherRollValue = 75;
    configureMatchup(battleSession(), SpiritAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 100, 100);

    submitGatherFlow();
    settleToChoiceFlow();
    test.assert(static_cast<uint8_t>(battleSession().result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Miss),
                "the missed attempt reports Miss");
    test.assert(lureCount(8), static_cast<uint8_t>(0),
                "a miss banks no partial grant");

    escapeFlowToWorld();
    test.assert(gameState.state, GameState_t::WORLD, "the escape terminal returns to the world");
    test.assert(lureCount(8), static_cast<uint8_t>(0), "a miss grants no lure");
    test.assert(occupiedSlots(), static_cast<uint8_t>(0),
                "a miss stores no creature");
    drainBattleResultFrame();
}

// --- jp8.11.4: ordinary wild KO material award ------------------------------

// Install a two-array material fixture into the host FX fake: materialItem at
// `Rewards::materialItem` (0xFF = no authored material) and materialCount
// immediately after it, exactly as the packed Rewards mapping is laid out. The
// count offset is derived from the published addresses, never hardcoded.
void installMaterialFixture(uint8_t species, uint8_t itemId, uint8_t count) {
    const uint32_t countOffset =
        static_cast<uint32_t>(Rewards::materialCount - Rewards::materialItem);
    fxDataFake::dataBase = Rewards::materialItem;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    fxDataFake::dataBytes[species] = itemId;
    fxDataFake::dataBytes[countOffset + species] = count;
}

// A live wild session ready for a one-hit Win: the player keeps its authored kit,
// the foe is a 1-HP Fire creature, and the player's Fire kit picks Spirit
// (spirit beats fire, 21 > 1) so the foe is KO'd on the reveal with no flee or
// gather path. `gatherable` selects the ordinary vs lure-zone encounter shape.
void beginWildKoSession(uint8_t foeSpecies, bool gatherable) {
    flashFakeReset();
    // preparePlayer() already installs the preset party over a freshly cleared
    // bag, so the duel has a real roster to enter with.
    preparePlayer();
    item::setBattleInventory(&player.inventory);
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(foeSpecies, 1, gatherable, gatherable ? 1 : 0);
    configureMatchup(battleSession(), FireAuthored, SpiritAuthored, FireAuthored,
                     FireAuthored, 100, 1);
}

// Drive the live flow through the Win dwell to the world terminal.
void wildKoToWorld() {
    openWildChoice();              // choice entry -> pick row
    BattleFlow::update(MENU_EDGE_A);    // commit the single attack cell
    for (uint16_t f = 0; f < 4096 && gameState.state != GameState_t::WORLD; ++f)
        BattleFlow::update(0);
    // Packet .12 host mirror of the VM leg: the terminal now only queues
    // the wild_win result (copied species/level facts); the grants execute
    // in the authored wild_win body during the next world dispatch. The
    // host fake returns None for that dispatch (the VM leg is proven in
    // testvm and on the packed cart), so apply the real fact-based
    // helpers here in authored order, then consume the pending result
    // with one dispatch frame. Non-wild_win pendings (refused/defeat)
    // are left for their own tests.
    const BattleResultFacts *pending =
        WorldEngine::pendingBattleResultForTest();
    if (pending != nullptr &&
        pending->globalSlot == static_cast<uint8_t>(GLOBAL_WILD_WIN)) {
        const BattleResultFacts facts = *pending;
        BattleFlow::awardWildXp(facts.level);
        drainBattleResultFrame();
    } else if (pending != nullptr &&
               pending->globalSlot ==
                   static_cast<uint8_t>(GLOBAL_TRAINER_WIN)) {
        // Packet .16 forced adaptation: a trainer win now queues
        // trainer_win (the authored body guards row 24; here the row
        // is not the boss, so the fake dispatch is a no-op). Consume
        // it so no stale result leaks into later suites.
        drainBattleResultFrame();
    }
}

// P05: an ordinary wild KO awards no lure at all (the authored wild_win
// body is XP only); later world frames never grant one either. The
// material fixture stays installed so a stray material read would show.
void duelWildKoAwardsNoLureOnce(Test &test) {
    installMaterialFixture(0, 8, 1); // species 0 -> old material lure id 8
    beginWildKoSession(0, false);
    wildKoToWorld();

    test.assert(gameState.state, GameState_t::WORLD,
                "the wild KO terminal returns to the world");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 8),
                static_cast<uint8_t>(0), "a plain win grants no lure (P05)");
    test.assert(item::inventoryNonZeroCount(player.inventory), static_cast<uint8_t>(0),
                "the win leaves the bag empty");

    for (uint8_t i = 0; i < 8; ++i) BattleFlow::update(0);
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 8),
                static_cast<uint8_t>(0), "later world frames never grant a lure");
}

// A 0xFF item sentinel species likewise awards no lure on a plain win and
// leaves the bag empty: no phantom item.
void duelWildKoSentinelAwardsNothing(Test &test) {
    installMaterialFixture(4, 0xFF, 0); // no authored material for this species
    beginWildKoSession(4, false);
    wildKoToWorld();

    test.assert(gameState.state, GameState_t::WORLD, "the sentinel KO still exits");
    test.assert(item::inventoryNonZeroCount(player.inventory), static_cast<uint8_t>(0),
                "a sentinel species awards no phantom item");
}

// P05: a gatherable-target KO is an ordinary wild win now -- the capture
// classification that queued `missed` and denied the win is retired for
// unguided battles. It grants XP through wild_win (the mirror in
// wildKoToWorld runs only on a wild_win pending, which is also what
// consumed it), grants no lure, and adds no creature.
void duelGatherableKoIsOrdinaryWin(Test &test) {
    installMaterialFixture(0, 8, 1);
    beginWildKoSession(0, true); // gatherable: a lure zone was deposited
    // Drive the KO without wildKoToWorld's mirror drain so the queued
    // classification is observable: it must be wild_win, never missed.
    openWildChoice();              // choice entry -> pick row
    BattleFlow::update(MENU_EDGE_A);    // commit the single attack cell
    for (uint16_t f = 0; f < 4096 && gameState.state != GameState_t::WORLD; ++f)
        BattleFlow::update(0);

    test.assert(gameState.state, GameState_t::WORLD, "the gatherable KO still exits");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 8),
                static_cast<uint8_t>(0), "a gatherable KO grants no lure (P05)");
    {
        const BattleResultFacts *pending =
            WorldEngine::pendingBattleResultForTest();
        test.assert(pending != nullptr, true,
                    "a gatherable KO queues a result");
        if (pending != nullptr)
            test.assert(pending->globalSlot,
                        static_cast<uint8_t>(GLOBAL_WILD_WIN),
                        "a gatherable KO queues wild_win, not missed (P05)");
    }
    drainBattleResultFrame();
}

// A trainer/boss victory is an explicit exclusion even for the same authored
// species mapping.
void duelTrainerWinAwardsNothing(Test &test) {
    installMaterialFixture(0, 8, 1);
    beginWildKoSession(0, false);
    battleSession().stateForTest().trainer = true; // boss/trainer exclusion flag
    wildKoToWorld();

    test.assert(gameState.state, GameState_t::WORLD, "the trainer KO still exits");
    test.assert(item::inventoryNonZeroCount(player.inventory), static_cast<uint8_t>(0),
                "a trainer/boss victory awards nothing");
}

// A non-Win terminal awards nothing: a wild escape leaves the bag untouched.
void duelNonWinTerminalAwardsNothing(Test &test) {
    installMaterialFixture(0, 8, 1);
    beginWildKoSession(0, true); // gatherable wild offers Escape
    // The host fake draw pair is chance 0, so the foe rule (P05) offers no
    // GATHER row here: ITEMS -> ESCAPE is one DOWN.
    openWildChoice();              // choice entry -> pick row
    BattleFlow::update(MENU_EDGE_B);    // wild action page
    BattleFlow::update(MENU_NAV_DOWN);  // cursor -> ESCAPE
    BattleFlow::update(MENU_EDGE_A);    // submit Escape -> terminal
    for (uint16_t f = 0; f < 4096 && gameState.state != GameState_t::WORLD; ++f)
        BattleFlow::update(0);

    test.assert(gameState.state, GameState_t::WORLD, "the escape terminal returns to the world");
    test.assert(item::inventoryNonZeroCount(player.inventory), static_cast<uint8_t>(0),
                "a non-Win terminal awards nothing");
}

// At the 99-count cap the terminal still completes and the stack saturates: no
// wrap, no corruption and no extra stack.
void duelFullBagSaturatesOnAward(Test &test) {
    installMaterialFixture(0, 8, 1);
    beginWildKoSession(0, false);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 8, 99); // fill to cap
    wildKoToWorld();

    test.assert(gameState.state, GameState_t::WORLD, "the full-bag KO still exits");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 8),
                static_cast<uint8_t>(99), "a full bag stays at the cap");
    test.assert(item::inventoryNonZeroCount(player.inventory), static_cast<uint8_t>(1),
                "a full bag gains no phantom stack");
}

// --- jp8.11.10: ordinary wild-win experience and bounded level growth --------

// Install a real three-member beta party as stable store instances (slots 0..2)
// and mirror the same instances into the live Player, so an ordinary win has
// living occupied slots to grow. `exps` pins each member's stored cumulative
// experience; `missing` pins the HP missing from its derived maximum (0 = full,
// >= maximum = KO). Level/stats follow the stored exp through the existing model.
void seedPartyInstances(const uint16_t (&exps)[PARTY_SIZE],
                        const uint8_t (&missing)[PARTY_SIZE]) {
    flashFakeReset();
    battle::applyPlayerPreset(player, BattlePresets::beta);
    for (uint8_t i = 0; i < PARTY_SIZE; ++i) {
        player.party[i].level = levelFromExp(exps[i]);
        player.party[i].setStats(getCreatureFromStore(player.party[i].id));
        const uint8_t maxHp = player.party[i].hp;
        const uint8_t curHp = missing[i] >= maxHp ? 0 : static_cast<uint8_t>(maxHp - missing[i]);
        player.creatureHPs[i] = curHp;
        StoreRecord record = {};
        record.id = player.party[i].id;
        record.exp = exps[i];
        record.attackMask = static_cast<uint8_t>(player.party[i].attackMask & 0x1F);
        record.hpEncoded = curHp >= maxHp ? 0 : static_cast<uint8_t>(curHp + 1);
        storeWrite(i, record);
        storeAssign(i, i, curHp);
    }
}

// A wild session at a known foe level, ready for a one-hit Win: the foe is a
// 1-HP Fire creature and the player's Fire kit picks Spirit (spirit beats fire,
// 21 > 1) so the foe is KO'd on the reveal. `gatherable` selects the ordinary vs
// lure-zone encounter shape; the living hero starts at its derived maximum so a
// later checkpoint stays inside the model.
void beginWildWinSession(uint8_t foeLevel, bool gatherable) {
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(0, foeLevel, gatherable, gatherable ? 1 : 0);
    configureMatchup(battleSession(), FireAuthored, SpiritAuthored, FireAuthored,
                     FireAuthored, player.party[0].hp, 1);
}

uint16_t storedExp(uint8_t slot) {
    StoreRecord record;
    storeRead(slot, record);
    return record.exp;
}

const uint8_t kFull[PARTY_SIZE] = {0, 0, 0};

// An ordinary wild Win grants the scaled award to every living occupied
// member with no rounding drift; a member that stays below the next threshold
// keeps its level, its stored exp grows exactly, and its HP is untouched.
void duelWildWinAwardsExactExp(Test &test) {
    const uint16_t start = levelExpThreshold(3); // level 3
    const uint16_t exps[PARTY_SIZE] = {start, start, start};
    seedPartyInstances(exps, kFull);
    beginWildWinSession(1, false); // gain = 18
    wildKoToWorld();

    test.assert(gameState.state, GameState_t::WORLD, "the ordinary win returns to the world");
    const uint16_t expected = static_cast<uint16_t>(start + 18);
    test.assert(levelExpThreshold(4), static_cast<uint16_t>(64),
                "the next threshold is 64: the pinned total stays unrounded");
    for (uint8_t i = 0; i < PARTY_SIZE; ++i) {
        test.assert(storedExp(i), expected, "a level-1 foe awards 18 XP");
        test.assert(player.party[i].level, static_cast<uint8_t>(3),
                    "a member below the next threshold keeps its level");
    }
    test.assert(player.creatureHPs[1], player.party[1].hp,
                "a full member below the threshold keeps its current HP");
}

// The three threshold boundaries: one below, exactly at, and over the next
// threshold. A level increase installs the new derived level, and a member that
// levels up from full HP reaches its new derived maximum; a damaged member
// preserves its missing HP across the increase.
void duelWildWinLevelUpBoundaries(Test &test) {
    const uint16_t exps[PARTY_SIZE] = {
        45,   // +18 = 63 = threshold(4) - 1: no level up
        46,   // +18 = 64 = threshold(4): level 3 -> 4
        114,  // +18 = 132 > threshold(5): level 4 -> 5, remainder 7
    };
    const uint8_t missing[PARTY_SIZE] = {0, 0, 5};
    seedPartyInstances(exps, missing);
    beginWildWinSession(1, false); // gain = 18
    wildKoToWorld();

    test.assert(storedExp(0), static_cast<uint16_t>(63),
                "one below the threshold: the exact total is stored");
    test.assert(player.party[0].level, static_cast<uint8_t>(3),
                "one below the threshold: no level change");

    test.assert(storedExp(1), static_cast<uint16_t>(64),
                "exactly at the threshold: the exact total is stored");
    test.assert(player.party[1].level, static_cast<uint8_t>(4),
                "exactly at the threshold: the derived level increases");
    test.assert(player.creatureHPs[1], player.party[1].hp,
                "a full member that levels up reaches its new derived maximum");

    test.assert(storedExp(2), static_cast<uint16_t>(132),
                "over the threshold: the exact total keeps the remainder");
    test.assert(player.party[2].level, static_cast<uint8_t>(5),
                "over the threshold: the derived level increases");
    test.assert(player.creatureHPs[2],
                static_cast<uint8_t>(player.party[2].hp - 5),
                "a damaged member that levels up preserves its missing HP");
}

// Bounded growth: stored experience saturates at the level-24 threshold and
// old maximum-level records remain capped.
void duelWildWinLevelCapAt24(Test &test) {
    const uint16_t cap = levelExpThreshold(LEVEL_COUNT - 1);
    const uint16_t exps[PARTY_SIZE] = {
        static_cast<uint16_t>(cap - 1), // level 23, one XP below cap
        cap,                            // already at the cap
        levelExpThreshold(3),
    };
    seedPartyInstances(exps, kFull);
    setFlagById(gameState, flag_fossil_complete);
    beginWildWinSession(24, false);
    wildKoToWorld();

    test.assert(storedExp(0), cap, "exp saturates exactly at the level-24 threshold");
    test.assert(player.party[0].level, static_cast<uint8_t>(LEVEL_COUNT - 1),
                "the derived level caps at 24");
    test.assert(storedExp(1), cap, "an already-capped member stays at the threshold");
    test.assert(player.party[1].level, static_cast<uint8_t>(LEVEL_COUNT - 1),
                "an already-capped member stays at level 24");
    test.assert(storedExp(2), levelExpThreshold(4),
                "the level-3 party member gains a single level");
    clearFlagById(gameState, flag_fossil_complete);
}

// XP and promotion with a middle vacancy (P01): only the real members at
// slots 0 and 2 grow; the vacant slot gains no exp, no level and no species.
void duelWildWinXpWithGap(Test &test) {
    const uint16_t exps[PARTY_SIZE] = {45, levelExpThreshold(3), 46};
    seedPartyInstances(exps, kFull);
    player.party[1].clearVacancy();
    player.creatureHPs[1] = 0;
    storeAssign(1, 255, 0);
    BattleFlow::awardWildXp(1); // gain = 18
    test.assert(storedExp(0), static_cast<uint16_t>(63),
                "gap XP: slot 0 grows by the exact amount");
    test.assert(player.party[0].level, static_cast<uint8_t>(3),
                "gap XP: slot 0 below threshold keeps level");
    test.assert(storedExp(2), static_cast<uint16_t>(64),
                "gap XP: slot 2 grows by the exact amount");
    test.assert(player.party[2].level, static_cast<uint8_t>(4),
                "gap promotion: slot 2 levels across the vacancy");
    test.assert(storedExp(1), exps[1],
                "gap XP: vacant slot record is untouched");
    test.assert(player.party[1].occupied(), false,
                "gap XP: vacant slot stays vacant");
    test.assert(player.creatureHPs[1], static_cast<uint8_t>(0),
                "gap XP: vacant slot HP stays zero");
}

// The award is a single terminal edge: later world frames never grow exp again.
void duelWildWinAwardsOnce(Test &test) {
    const uint16_t start = levelExpThreshold(3);
    const uint16_t exps[PARTY_SIZE] = {start, start, start};
    seedPartyInstances(exps, kFull);
    beginWildWinSession(4, false); // gain = 37
    wildKoToWorld();

    const uint16_t once = static_cast<uint16_t>(start + 37);
    test.assert(storedExp(0), once, "the first terminal awards once");
    for (uint8_t f = 0; f < 16; ++f) BattleFlow::update(0);
    for (uint8_t i = 0; i < PARTY_SIZE; ++i)
        test.assert(storedExp(i), once, "later world frames never re-award");
}

// Packet .12: the terminal itself grants nothing. An ordinary wild Win
// queues the wild_win result exactly once (copied species/level, cue 0);
// bag and exp are untouched until the world dispatch executes the
// authored body. Driven raw here (no wildKoToWorld mirror) so the
// deferred state is observable; the mirror leg then applies the real
// helpers from the copied facts.
void duelWildWinQueuesScriptResultOnce(Test &test) {
    installMaterialFixture(0, 8, 1);
    const uint16_t start = levelExpThreshold(3);
    const uint16_t exps[PARTY_SIZE] = {start, start, start};
    seedPartyInstances(exps, kFull);
    item::inventoryClear(player.inventory);
    beginWildWinSession(4, false);
    openWildChoice();
    BattleFlow::update(MENU_EDGE_A);
    for (uint16_t f = 0; f < 4096 && gameState.state != GameState_t::WORLD; ++f)
        BattleFlow::update(0);

    test.assert(gameState.state, GameState_t::WORLD, "the wild win returns to the world");
    const BattleResultFacts *pending =
        WorldEngine::pendingBattleResultForTest();
    test.assert(pending != nullptr, true,
                "an ordinary wild win queues the wild_win result");
    BattleResultFacts facts = {BATTLE_RESULT_NONE, 0, 0};
    if (pending != nullptr) {
        facts = *pending;
        test.assert(facts.globalSlot, static_cast<uint8_t>(GLOBAL_WILD_WIN),
                    "the queued result is the wild_win global");
        test.assert(facts.identity, static_cast<uint8_t>(0),
                    "the wild_win facts carry the foe species");
        test.assert(facts.level, static_cast<uint8_t>(4),
                    "the wild_win facts carry the foe level");
    }
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 8),
                static_cast<uint8_t>(0),
                "no native material grant at the terminal (packet .12)");
    test.assert(storedExp(0), start,
                "no native exp grant at the terminal (packet .12)");

    drainBattleResultFrame();
    test.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "the wild_win result dispatches exactly once");

    // Mirror the XP-only wild_win body using the copied foe level.
    BattleFlow::awardWildXp(facts.level);
    test.assert(item::inventoryNonZeroCount(player.inventory), uint8_t(0),
                "a plain win grants no items");
    test.assert(storedExp(0), static_cast<uint16_t>(start + 37),
                "exp granted once from facts");

    drainBattleResultFrame();
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 8),
                static_cast<uint8_t>(0), "a later frame grants no lure either");
    test.assert(storedExp(0), static_cast<uint16_t>(start + 37),
                "a later frame grants no second exp");
}

// Packet .12: a refused XP store write (journal pending cap, the .11
// seam) leaves every member's accepted exp/level exactly as it was -- no
// partial award. P05: the win grants no lure either (XP only).
void duelWildWinRefusedXpKeepsAcceptedState(Test &test) {
    installMaterialFixture(0, 8, 1);
    const uint16_t start = levelExpThreshold(3);
    const uint16_t exps[PARTY_SIZE] = {start, start, start};
    seedPartyInstances(exps, kFull);
    item::inventoryClear(player.inventory);
    // Checkpoint-compact first (the ExpSurvivesSave pattern): compaction
    // clears the pending index, so the party slots carry no pending entry.
    // Filling sixteen distinct probe entries afterwards then makes the xp
    // storeWrite refuse for every party slot (a present entry would be
    // reused and the write would land, which is the non-refused path the
    // exact-exp tests above already prove).
    {
        SaveFile save = {};
        memset(save.partySlots, 255, 3);
        saveBegin();
        for (uint16_t s = 0; s < 256 && saveInProgress(); ++s)
            saveStepAdvance(save);
        SaveFile reboot = {};
        memset(reboot.partySlots, 255, 3);
        test.assert(storeBoot(reboot), true, "the compaction checkpoint reboots");
    }
    StoreRecord probe = {};
    probe.id = 9;
    probe.exp = levelExpThreshold(1);
    probe.attackMask = 2;
    uint8_t slot = 255;
    uint8_t probes = 0;
    while (storeAdd(probe, slot)) ++probes; // fills distinct pending entries
    test.assert(probes > 0, true, "the journal seam filled pending entries");

    beginWildWinSession(4, false);
    wildKoToWorld();

    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 8),
                static_cast<uint8_t>(0),
                "a plain win grants no lure even when the xp write refuses (P05)");
    for (uint8_t i = 0; i < PARTY_SIZE; ++i) {
        test.assert(storedExp(i), start,
                    "a refused xp write invents no awarded exp");
        test.assert(player.party[i].level, static_cast<uint8_t>(3),
                    "a refused xp write keeps the accepted level");
    }
}

// Only an ordinary win grows exp: escape and trainer/boss terminals leave
// the stored experience exactly where it was. P05: a gatherable-target KO
// is an ordinary win, so it grows exp like any other wild win.
void duelNonWinAwardsNoExp(Test &test) {
    const uint16_t start = levelExpThreshold(3);
    const uint16_t exps[PARTY_SIZE] = {start, start, start};

    // Wild Escape: a gatherable wild offers Escape on the action page.
    // (Host fake pair chance 0 -> no GATHER row under the foe rule.)
    seedPartyInstances(exps, kFull);
    beginWildWinSession(4, true);
    openWildChoice();              // choice entry -> pick row
    BattleFlow::update(MENU_EDGE_B);    // wild action page
    BattleFlow::update(MENU_NAV_DOWN);  // cursor -> ESCAPE
    BattleFlow::update(MENU_EDGE_A);    // submit Escape -> terminal
    for (uint16_t f = 0; f < 4096 && gameState.state != GameState_t::WORLD; ++f)
        BattleFlow::update(0);
    test.assert(gameState.state, GameState_t::WORLD, "the escape terminal returns to the world");
    for (uint8_t i = 0; i < PARTY_SIZE; ++i)
        test.assert(storedExp(i), start, "an escape terminal awards no exp");

    // Gatherable-target KO is an ordinary wild win (P05): it grants exp,
    // and still no lure and no creature.
    seedPartyInstances(exps, kFull);
    beginWildWinSession(4, true);
    wildKoToWorld();
    for (uint8_t i = 0; i < PARTY_SIZE; ++i)
        test.assert(storedExp(i), static_cast<uint16_t>(start + 37),
                    "a gatherable-target KO awards ordinary-win exp (P05)");

    // Trainer/boss victory is not an ordinary wild win.
    seedPartyInstances(exps, kFull);
    beginWildWinSession(4, false);
    battleSession().stateForTest().trainer = true;
    wildKoToWorld();
    for (uint8_t i = 0; i < PARTY_SIZE; ++i)
        test.assert(storedExp(i), start, "a trainer/boss victory awards no exp");
}

// A KO'd party instance receives no reward and is never revived.
void duelWildWinKoMemberAwardsNothing(Test &test) {
    const uint16_t start = levelExpThreshold(3);
    const uint16_t exps[PARTY_SIZE] = {start, start, start};
    const uint8_t missing[PARTY_SIZE] = {0, 0, 255}; // member 2 is KO
    seedPartyInstances(exps, missing);
    beginWildWinSession(4, false);
    wildKoToWorld();

    test.assert(storedExp(0), static_cast<uint16_t>(start + 37), "a living member grows");
    test.assert(storedExp(2), start, "a KO member receives no exp");
    test.assert(player.creatureHPs[2], static_cast<uint8_t>(0), "a KO member is never revived");
}

// Accepted growth survives a v3 checkpoint and reboot exactly.
void duelWildWinExpSurvivesSave(Test &test) {
    const uint16_t exps[PARTY_SIZE] = {27, 27, 27}; // each levels 3 -> 4
    seedPartyInstances(exps, kFull);
    beginWildWinSession(4, false); // gain = 37 -> 64 = threshold(4)
    wildKoToWorld();

    SaveFile save = {};
    memset(save.partySlots, 255, 3);
    saveBegin();
    SaveStep step = SaveStep::Idle;
    for (uint16_t s = 0; s < 256 && saveInProgress(); ++s) step = saveStepAdvance(save);
    test.assert(step, SaveStep::Done, "the win checkpoint completes");

    SaveFile reboot = {};
    memset(reboot.partySlots, 255, 3);
    test.assert(storeBoot(reboot), true, "the win checkpoint reboots");
    for (uint8_t i = 0; i < PARTY_SIZE; ++i) {
        test.assert(storedExp(i), static_cast<uint16_t>(64),
                    "the accepted exact exp survives reboot");
    }
}

// --- jp8.11.12: apply a pending evolution to its stable instance ------------

// Host fixture for the packed mapping. Evolution's parallel arrays are declared
// contiguously (source, target, level) and end exactly where Rewards begins, so
// one buffer anchored at Evolution::evolutionSource feeds both the edge reads
// and the (here zeroed, so no-material) reward reads. Offsets come from the
// published addresses, never a literal.
void installEvolutionFixture() {
    const uint32_t targetOffset = static_cast<uint32_t>(
        Evolution::evolutionTarget - Evolution::evolutionSource);
    const uint32_t levelOffset = static_cast<uint32_t>(
        Evolution::evolutionLevel - Evolution::evolutionSource);
    fxDataFake::dataBase = Evolution::evolutionSource;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    // Authored chains 0->1->2, 3->4->5, 6->7->8 at levels 8, 16, 8, 16, 8, 16.
    fxDataFake::dataBytes[0] = 0;
    fxDataFake::dataBytes[1] = 1;
    fxDataFake::dataBytes[2] = 3;
    fxDataFake::dataBytes[3] = 4;
    fxDataFake::dataBytes[4] = 6;
    fxDataFake::dataBytes[5] = 7;
    fxDataFake::dataBytes[targetOffset + 0] = 1;
    fxDataFake::dataBytes[targetOffset + 1] = 2;
    fxDataFake::dataBytes[targetOffset + 2] = 4;
    fxDataFake::dataBytes[targetOffset + 3] = 5;
    fxDataFake::dataBytes[targetOffset + 4] = 7;
    fxDataFake::dataBytes[targetOffset + 5] = 8;
    fxDataFake::dataBytes[levelOffset + 0] = 8;
    fxDataFake::dataBytes[levelOffset + 1] = 16;
    fxDataFake::dataBytes[levelOffset + 2] = 8;
    fxDataFake::dataBytes[levelOffset + 3] = 16;
    fxDataFake::dataBytes[levelOffset + 4] = 8;
    fxDataFake::dataBytes[levelOffset + 5] = 16;
}

// Install explicit species/exp/missing fixtures into stable slots 0..2 and
// mirror them into the live Player, so the stable record and the party member
// agree on the same instance (evolution rewrites the record, not a battle copy).
void seedSpeciesInstances(const uint8_t (&species)[PARTY_SIZE],
                          const uint16_t (&exps)[PARTY_SIZE],
                          const uint8_t (&missing)[PARTY_SIZE]) {
    flashFakeReset();
    for (uint8_t i = 0; i < PARTY_SIZE; ++i) {
        player.party[i].id = species[i];
        player.party[i].level = levelFromExp(exps[i]);
        player.party[i].attackMask = 2;
        player.party[i].setStats(getCreatureFromStore(species[i]));
        const uint8_t maxHp = player.party[i].hp;
        const uint8_t curHp = missing[i] >= maxHp ? 0
                                                   : static_cast<uint8_t>(maxHp - missing[i]);
        player.creatureHPs[i] = curHp;
        StoreRecord record = {};
        record.id = species[i];
        record.exp = exps[i];
        record.attackMask = 2;
        record.hpEncoded = curHp >= maxHp ? 0 : static_cast<uint8_t>(curHp + 1);
        storeWrite(i, record);
        storeAssign(i, i, curHp);
    }
}

uint8_t storedSpecies(uint8_t slot) {
    StoreRecord record;
    storeRead(slot, record);
    return record.id;
}

// Crossing the level-8 edge on the growth terminal rewrites each stable
// instance to its explicit target in place: species id changes, the derived
// level/exp and the stable slot are preserved, and the evolved instance adopts
// the target species authored kit (crab mask 4 -> 12).
void duelWildWinEvolvesAtEdge(Test &test) {
    installEvolutionFixture();
    const uint16_t before = static_cast<uint16_t>(levelExpThreshold(8) - 1); // level 7
    const uint8_t species[PARTY_SIZE] = {0, 3, 6};
    const uint16_t exps[PARTY_SIZE] = {before, before, before};
    seedSpeciesInstances(species, exps, kFull);
    beginWildWinSession(3, false); // gain 33 crosses the level-8 edge
    wildKoToWorld();

    test.assert(player.party[0].id, static_cast<uint8_t>(1), "species 0 evolves to 1");
    test.assert(player.party[1].id, static_cast<uint8_t>(4), "species 3 evolves to 4");
    test.assert(player.party[2].id, static_cast<uint8_t>(7), "species 6 evolves to 7");
    test.assert(storedSpecies(0), static_cast<uint8_t>(1), "the stable slot holds the target");
    test.assert(storedSpecies(2), static_cast<uint8_t>(7), "the third stable slot evolves");
    test.assert(player.party[0].level, static_cast<uint8_t>(8),
                "the derived level reaches the edge");
    test.assert(storedExp(0), static_cast<uint16_t>(before + 33),
                "exp is preserved exactly across evolution");
    test.assert(player.party[0].attackMask, static_cast<uint8_t>(18),
                "species 1 adopts water and plant");
    test.assert(player.party[1].attackMask, static_cast<uint8_t>(12),
                "species 4 adopts the earth/fire kit (mask 4 -> 12)");
    StoreRecord crab = {};
    test.assert(storeRead(1, crab), true, "the evolved crab slot is readable");
    test.assert(crab.attackMask, static_cast<uint8_t>(12),
                "the stable crab record stores the target kit mask");
}

// The second link of each starter chain is reachable at its authored level-16
// threshold and adopts the target kit mask: snail 1 -> 2 (2 -> 18) and squid
// 7 -> 8 (2 -> 10); a terminal species at 16 never evolves.
void duelWildWinEvolutionChainMask(Test &test) {
    installEvolutionFixture();
    const uint16_t before = static_cast<uint16_t>(levelExpThreshold(16) - 1); // level 15
    const uint8_t species[PARTY_SIZE] = {1, 7, 2};
    const uint16_t exps[PARTY_SIZE] = {before, before, before};
    seedSpeciesInstances(species, exps, kFull);
    setFlagById(gameState, flag_fossil_complete);
    beginWildWinSession(14, false); // crosses the level-16 edge
    wildKoToWorld();
    clearFlagById(gameState, flag_fossil_complete);

    test.assert(player.party[0].id, static_cast<uint8_t>(2), "snail 1 evolves to 2");
    test.assert(player.party[0].attackMask, static_cast<uint8_t>(18),
                "snail 2 adopts the water/plant kit (mask 2 -> 18)");
    test.assert(player.party[1].id, static_cast<uint8_t>(8), "squid 7 evolves to 8");
    test.assert(player.party[1].attackMask, static_cast<uint8_t>(19),
                "squid 8 adopts spirit, water and plant");
    test.assert(player.party[2].id, static_cast<uint8_t>(2),
                "a terminal species at level 16 never evolves");
    StoreRecord snail = {};
    test.assert(storeRead(0, snail), true, "the evolved snail slot is readable");
    test.assert(snail.attackMask, static_cast<uint8_t>(18),
                "the stable snail record stores the target kit mask");
}

// A below-edge level-up changes no species, and a species without an authored
// edge never evolves even at a high level (no inferred id adjacency).
void duelWildWinNoEdgeNoEvolution(Test &test) {
    installEvolutionFixture();

    // Species 0 one below its threshold after the gain: no evolution.
    const uint16_t below = static_cast<uint16_t>(levelExpThreshold(8) - 34); // +33 stays level 7
    const uint8_t edgeSpecies[PARTY_SIZE] = {0, 3, 6};
    const uint16_t exps[PARTY_SIZE] = {below, below, below};
    seedSpeciesInstances(edgeSpecies, exps, kFull);
    beginWildWinSession(3, false);
    wildKoToWorld();
    test.assert(player.party[0].id, static_cast<uint8_t>(0),
                "below the edge the species is unchanged");
    test.assert(storedExp(0), static_cast<uint16_t>(below + 33),
                "below the edge the exact exp is stored");

    // Non-edge species at level 8 still level up but never evolve.
    const uint16_t atEdge = levelExpThreshold(8);
    const uint8_t plainSpecies[PARTY_SIZE] = {2, 5, 9};
    const uint16_t plainExps[PARTY_SIZE] = {atEdge, atEdge, atEdge};
    seedSpeciesInstances(plainSpecies, plainExps, kFull);
    beginWildWinSession(3, false);
    wildKoToWorld();
    for (uint8_t i = 0; i < PARTY_SIZE; ++i)
        test.assert(player.party[i].id, plainSpecies[i],
                    "a species without an authored edge never evolves");
    test.assert(player.party[0].level, static_cast<uint8_t>(8),
                "a non-edge species still keeps its derived level");
}

// Evolution happens once per accepted threshold: below the chain's next edge a
// later eligible win keeps the target and only grows exp.
void duelWildWinEvolutionOnce(Test &test) {
    installEvolutionFixture();
    const uint16_t before = static_cast<uint16_t>(levelExpThreshold(8) - 1);
    const uint8_t species[PARTY_SIZE] = {0, 3, 6};
    const uint16_t exps[PARTY_SIZE] = {before, before, before};
    seedSpeciesInstances(species, exps, kFull);
    beginWildWinSession(3, false);
    wildKoToWorld();
    test.assert(player.party[0].id, static_cast<uint8_t>(1), "the first eligible win evolves");
    const uint16_t afterFirst = storedExp(0);

    beginWildWinSession(3, false);
    wildKoToWorld();
    test.assert(player.party[0].id, static_cast<uint8_t>(1),
                "the evolved target never re-evolves");
    test.assert(storedSpecies(1), static_cast<uint8_t>(4), "the second edge stays evolved");
    test.assert(storedExp(0), static_cast<uint16_t>(afterFirst + 16),
                "the target still grows exp");
}

// Evolution preserves a living member's missing HP, leaves a KO member KO and
// never evolves it. The damaged and KO members are non-active party slots so the
// battle's HP sync on the active slot cannot mask the preservation.
void duelWildWinEvolutionPreservesHP(Test &test) {
    installEvolutionFixture();
    const uint16_t before = static_cast<uint16_t>(levelExpThreshold(8) - 1);
    const uint8_t species[PARTY_SIZE] = {0, 3, 6};
    const uint16_t exps[PARTY_SIZE] = {before, before, before};
    const uint8_t missing[PARTY_SIZE] = {0, 5, 255}; // member 2 KO
    seedSpeciesInstances(species, exps, missing);
    beginWildWinSession(3, false);
    wildKoToWorld();

    test.assert(player.party[1].id, static_cast<uint8_t>(4), "the damaged member evolves");
    const uint8_t newMax = player.party[1].hp;
    test.assert(player.creatureHPs[1], static_cast<uint8_t>(newMax - 5),
                "evolution preserves the damaged member's missing HP");
    test.assert(player.party[2].id, static_cast<uint8_t>(6),
                "a KO member does not evolve");
    test.assert(player.creatureHPs[2], static_cast<uint8_t>(0),
                "a KO member is never revived");
}

// The evolved stable instance survives an explicit v3 checkpoint and reload.
void duelWildWinEvolutionSurvivesSave(Test &test) {
    installEvolutionFixture();
    const uint16_t before = static_cast<uint16_t>(levelExpThreshold(8) - 1);
    const uint8_t species[PARTY_SIZE] = {0, 3, 6};
    const uint16_t exps[PARTY_SIZE] = {before, before, before};
    seedSpeciesInstances(species, exps, kFull);
    beginWildWinSession(3, false);
    wildKoToWorld();

    SaveFile save = {};
    memset(save.partySlots, 255, 3);
    saveBegin();
    SaveStep step = SaveStep::Idle;
    for (uint16_t s = 0; s < 256 && saveInProgress(); ++s) step = saveStepAdvance(save);
    test.assert(step, SaveStep::Done, "the evolution checkpoint completes");

    SaveFile reboot = {};
    memset(reboot.partySlots, 255, 3);
    test.assert(storeBoot(reboot), true, "the evolution checkpoint reboots");
    test.assert(storedSpecies(0), static_cast<uint8_t>(1),
                "the evolved species survives reboot");
    test.assert(storedSpecies(2), static_cast<uint8_t>(7),
                "the third evolved species survives reboot");
    test.assert(storedExp(0), static_cast<uint16_t>(before + 33),
                "the exact exp survives reboot");

    for (uint8_t i = 0; i < PARTY_SIZE; ++i) player.party[i].id = 255;
    test.assert(SaveController::load(), true, "the evolution checkpoint loads");
    test.assert(player.party[0].id, static_cast<uint8_t>(1),
                "the live party reloads the evolved species");
}

// --- jp8.5.21: consumable healing in the shipping duel session ---------------

// Authored consumable records for the host FX fake. The bytes mirror
// data/consumables.csv (kind None/Heal/Cure/Charge, arg); the permanent device
// items suite pins the same authored table.
void installConsumableFixture() {
    static const uint8_t kinds[] = {1, 1, 1, 2, 2, 2, 3, 3};
    static const uint8_t args[] = {16, 32, 64, 1, 2, 3, 16, 32};
    fxDataFake::dataBase = consumable_table;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    for (uint8_t id = 0; id < 8; ++id) {
        fxDataFake::dataBytes[static_cast<uint16_t>(id) * 2] = kinds[id];
        fxDataFake::dataBytes[static_cast<uint16_t>(id) * 2 + 1] = args[id];
    }
}

// A live wild duel whose foe kit is collapsed to one option. One WAIT round
// consumes the beginWild commitment and re-commits on a fresh Choice against
// the collapsed kit, so the item round's opponent action is deterministic
// (one option -> index 0). The caller installs the HP window it wants to test.
void beginItemDuel(uint8_t itemId, uint8_t count) {
    installConsumableFixture();
    preparePlayer();
    item::inventoryClear(player.inventory);
    if (count != 0)
        item::inventoryAdd(player.inventory, item::ItemKind::Consumable,
                           itemId, count);
    item::setBattleInventory(&player.inventory);
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(4, 1, false, 0);
    configureMatchup(battleSession(), FireAuthored, SpiritAuthored,
                     FireAuthored, SpiritAuthored, 100, 100);

    battleSession().submitIntent({MenuIntentKind::Pass, 0});
    uint16_t ticks = 0;
    runToResult(battleSession(), ticks);
    runToBoundary(battleSession(), ticks);
}

// A valid Heal is taken once on the committed transition, lands before the
// already-committed opponent action (clamped), and the player's round carries
// no attack. Metadata is read only on that transition.
void duelItemHealBeforeOpponent(Test &test) {
    beginItemDuel(0, 1); // tonic: Heal 16
    battle::BattleState &state = battleSession().stateForTest();
    state.active[0].maxHp = 30;
    state.active[0].hp = 20;

    FxReadCounter::resetFrame();
    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 0}),
                true, "a damaged active accepts an authored Heal");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(1),
                "the committed use reads the consumable record once");
    test.assert(FxReadCounter::markUpdate(), true,
                "the item read owns the submission transition");
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(0), "a successful use takes exactly one");
    test.assert(state.active[0].hp, static_cast<uint8_t>(20),
                "the heal never lands during the concealed interval");
    test.assert(battleSession().isResultDwell(), false,
                "the use starts the 2-frame concealed interval");
    // A second submission in the same turn neither resolves nor spends again.
    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 0}),
                false, "a repeated frame cannot re-submit the item");
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(0), "the refused repeat cannot double-spend");

    uint16_t ticks = 0;
    bool cleanConceal = true;
    for (; ticks < 400 && !battleSession().isResultDwell(); ++ticks) {
        if (state.active[0].hp != 20) cleanConceal = false;
        FxReadCounter::resetFrame();
        battleSession().advance();
        if (!battleSession().isResultDwell() && FxReadCounter::count() != 0)
            cleanConceal = false;
    }
    test.assert(ticks, kConcealTicks, "the item round reveals after 2 frames");
    test.assert(cleanConceal, true,
                "concealed item frames leak neither HP nor metadata");

    // Heal 16 clamps 20 -> 30 before the foe's Spirit-vs-Fire default win (21).
    test.assert(state.first, uint8_t(0), "heal shown before reply");
    test.assert(state.healed, uint8_t(10), "only effective healing is displayed");
    test.assert(state.hit[0].hp, uint8_t(30), "hit starts at clamped HP");
    test.assert(state.active[0].hp, static_cast<uint8_t>(9),
                "the clamped heal lands before the committed opponent hit");
    test.assert(state.damage[0], static_cast<uint8_t>(21),
                "the opponent's damage is unchanged by the heal");
    test.assert(state.active[1].hp, static_cast<uint8_t>(100),
                "the item round carries no player attack");
    test.assert(static_cast<uint8_t>(battleSession().result().kind),
                static_cast<uint8_t>(battle::ResultKind::UseItem),
                "the compact result names the item round");
    test.assert(battleSession().result().index, static_cast<uint8_t>(0),
                "the result keeps the consumable id");
    test.assert(state.feedback,
                static_cast<uint8_t>(duel::Feedback::DefaultWin),
                "the opponent's committed action still owns the round caption");
}

// Repeated turns take exactly one item each; a fresh Choice can use the next
// stack, and every item round still takes the opponent's committed action.
void duelItemOnePerTurn(Test &test) {
    beginItemDuel(0, 2); // two tonics
    battle::BattleState &state = battleSession().stateForTest();
    state.active[0].maxHp = 30;
    state.active[0].hp = 20;

    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 0}),
                true, "the first tonic submits");
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(1), "the first turn takes one");
    uint16_t ticks = 0;
    test.assert(runToResult(battleSession(), ticks), true, "the first use reveals");
    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 0}),
                false, "the result dwell cannot consume the second tonic");
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(1), "the dwell spends nothing");
    test.assert(runToBoundary(battleSession(), ticks), true,
                "the first item round returns to a choice");
    test.assert(state.active[0].hp, static_cast<uint8_t>(9),
                "round one: clamp to 30 then the 21 opponent hit");

    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 0}),
                true, "a fresh choice takes the second tonic");
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(0), "the second turn takes the last one");
    test.assert(runToResult(battleSession(), ticks), true,
                "the second use reveals");
    test.assert(state.active[0].hp, static_cast<uint8_t>(4),
                "round two: 9 + 16 - 21, the opponent still acts");
}

// Owner policy (2026-11-15): a full-HP target refuses without spending the item,
// the turn, the opponent action or any FX read.
void duelItemFullHpRefuses(Test &test) {
    beginItemDuel(0, 1);
    battle::BattleState &state = battleSession().stateForTest();
    state.active[0].maxHp = 30;
    state.active[0].hp = 30;
    const uint8_t round = state.round;
    const uint8_t priorKind =
        static_cast<uint8_t>(battleSession().result().kind);

    FxReadCounter::resetFrame();
    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 0}),
                false, "a full-HP target refuses the heal");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "the full-HP refusal reads no item metadata");
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(1), "the refused heal spends nothing");
    test.assert(battleSession().awaitingPlayer(), true,
                "a refusal keeps the player's choice");
    test.assert(static_cast<uint8_t>(battleSession().result().kind), priorKind,
                "a refusal commits no new round");
    for (uint8_t frame = 0; frame < 8; ++frame) battleSession().advance();
    test.assert(state.active[0].hp, static_cast<uint8_t>(30),
                "the refusal never heals");
    test.assert(state.active[1].hp, static_cast<uint8_t>(100),
                "the refusal never triggers the opponent action");
    test.assert(state.round, round, "the refusal never advances the turn");
}

// An empty bag and a KO target refuse before any metadata read: no phantom
// item, no revival, no turn.
void duelItemEmptyAndKoRefuse(Test &test) {
    beginItemDuel(0, 0); // empty stack
    battle::BattleState &state = battleSession().stateForTest();
    state.active[0].maxHp = 30;
    state.active[0].hp = 20;
    const uint8_t round = state.round;

    FxReadCounter::resetFrame();
    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 0}),
                false, "an empty stack refuses the heal");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "the empty-stack refusal reads no metadata");
    test.assert(battleSession().awaitingPlayer(), true,
                "the empty stack keeps the player's choice");

    state.active[0].hp = 0; // a KO active is a real refusal state, never revival
    FxReadCounter::resetFrame();
    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 0}),
                false, "a KO target refuses the heal");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "the KO refusal reads no metadata");
    test.assert(state.active[0].hp, static_cast<uint8_t>(0),
                "the refusal never revives the KO target");
    test.assert(state.round, round, "the refusals never advance the turn");
}

// Cure and Charge are outside beta: they refuse without consumption, and only
// the one deciding metadata read touches FX.
void duelItemUnsupportedRefuses(Test &test) {
    beginItemDuel(3, 1); // remedy: Cure 1
    battle::BattleState &state = battleSession().stateForTest();
    state.active[0].maxHp = 30;
    state.active[0].hp = 20;
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 6, 1);
    const uint8_t round = state.round;

    FxReadCounter::resetFrame();
    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 3}),
                false, "an authored Cure refuses in the duel");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(1),
                "the Cure decision reads its record once");
    test.assert(FxReadCounter::markUpdate(), true,
                "the Cure read owns the submission transition");
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 3),
                static_cast<uint8_t>(1), "the refused Cure is not consumed");
    test.assert(battleSession().awaitingPlayer(), true,
                "the Cure refusal keeps the player's choice");

    FxReadCounter::resetFrame();
    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 6}),
                false, "an authored Charge refuses in the duel");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(1),
                "the Charge decision reads its record once");
    test.assert(FxReadCounter::markUpdate(), true,
                "the Charge read owns the submission transition");
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 6),
                static_cast<uint8_t>(1), "the refused Charge is not consumed");
    test.assert(state.active[0].hp, static_cast<uint8_t>(20),
                "no unsupported effect invents HP");
    test.assert(state.round, round, "unsupported effects never advance the turn");
}

// A consumable id outside the authored table, or a missing target, refuses
// without a read, a take or a turn.
void duelItemMissingTargetRefuses(Test &test) {
    beginItemDuel(0, 1);
    battle::BattleState &state = battleSession().stateForTest();
    state.active[0].maxHp = 30;
    state.active[0].hp = 20;
    const uint8_t round = state.round;

    FxReadCounter::resetFrame();
    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 200}),
                false, "an id outside the authored table refuses");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "the out-of-table id reads no metadata");
    state.active[0].maxHp = 0; // missing target: no max HP to restore
    state.active[0].hp = 0;
    FxReadCounter::resetFrame();
    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 0}),
                false, "a missing target refuses the heal");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "the missing-target refusal reads no metadata");
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(1), "missing targets never consume");
    test.assert(state.round, round, "missing targets never advance the turn");
}

// The healed HP and the one-time decrement reach the live Player and survive a
// real v3 checkpoint and reload.
void duelItemHealPersists(Test &test) {
    const uint16_t exps[PARTY_SIZE] = {levelExpThreshold(3), levelExpThreshold(3),
                                       levelExpThreshold(3)};
    seedPartyInstances(exps, kFull);
    installConsumableFixture();
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 0, 1);
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 1, 3);
    item::setBattleInventory(&player.inventory);
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(4, 1, false, 0);
    configureMatchup(battleSession(), FireAuthored, SpiritAuthored,
                     FireAuthored, SpiritAuthored, 100, 100);
    battleSession().submitIntent({MenuIntentKind::Pass, 0});
    uint16_t ticks = 0;
    runToResult(battleSession(), ticks);
    runToBoundary(battleSession(), ticks);

    battle::BattleState &state = battleSession().stateForTest();
    const uint8_t maxHp = player.party[0].hp;
    state.active[0].maxHp = maxHp;
    state.active[0].hp = static_cast<uint8_t>(maxHp - 20);
    test.assert(battleSession().submitIntent({MenuIntentKind::SelectItem, 0}),
                true, "the persistence fixture uses the tonic");
    test.assert(runToResult(battleSession(), ticks), true, "the use reveals");
    test.assert(state.active[0].hp, static_cast<uint8_t>(maxHp - 25),
                "20 missing + 16 heal clamps into the window, then 21 lands");
    test.assert(runToBoundary(battleSession(), ticks), true,
                "the item round returns to a choice");

    // A wild escape then finishes the battle so the session syncs Player HP.
    test.assert(battleSession().submitIntent({MenuIntentKind::Escape, 0}), true,
                "the wild escape submits after the item round");
    for (uint16_t f = 0; f < 4096 && gameState.state != GameState_t::WORLD; ++f)
        BattleFlow::update(0);
    test.assert(gameState.state, GameState_t::WORLD,
                "the item session reaches the world terminal");
    test.assert(player.creatureHPs[0], static_cast<uint8_t>(maxHp - 25),
                "the live Player owns the healed-and-hit HP");
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(0), "the live bag owns the decrement");

    SaveController::begin(GameState_t::WORLD);
    for (uint16_t s = 0; s < 256 && saveInProgress(); ++s)
        SaveController::advance();
    test.assert(saveInProgress(), false, "the item checkpoint completes");

    SaveFile reboot = {};
    memset(reboot.partySlots, 255, 3);
    test.assert(storeBoot(reboot), true, "the item checkpoint reboots");
    item::inventoryClear(player.inventory);
    player.creatureHPs[0] = 0;
    test.assert(SaveController::load(), true, "the item checkpoint loads");
    test.assert(player.creatureHPs[0], static_cast<uint8_t>(maxHp - 25),
                "the healed HP survives the save/reload seam");
    test.assert(player.inventory.consumables[0], static_cast<uint8_t>(0),
                "the spent stack stays spent across the save/reload seam");
    test.assert(player.inventory.consumables[1], static_cast<uint8_t>(3),
                "the untouched stack survives the save/reload seam");
}

// jp8.5.19: the shipping B action page exposes ITEMS. Opening, browsing and
// canceling spend no item, turn or RNG; the confirmed selection goes through
// BattleFlow -> BattleSession, decrements once and heals after the reveal.
void duelItemPageFlow(Test &test) {
    installConsumableFixture();
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 0, 2);
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 3, 1); // Cure
    item::setBattleInventory(&player.inventory);
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(4, 1, false, 0); // ITEMS first (not gatherable)
    configureMatchup(battleSession(), FireAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 30, 100);
    battle::BattleState &state = battleSession().stateForTest();
    state.active[0].hp = 20;
    openWildChoice(); // choice entry constructs the pick menu
    BattleFlow::update(0); // steady pick row
    const uint8_t round = state.round;
    const uint8_t draws = rngDraws;

    // B opens the action page (ITEMS first for a non-gatherable wild); B again
    // cancels back to the pick row. Neither edge acts.
    test.assert(BattleFlow::update(MENU_EDGE_B), false,
                "B opens the action page without resolving");
    test.assert(modeState.battle.ui.menu.duelCursor(), static_cast<int8_t>(-1),
                "the action page owns the frame");
    BattleFlow::update(MENU_EDGE_B);
    test.assert(modeState.battle.ui.menu.duelCursor(), static_cast<int8_t>(0),
                "B returns to the pick row");
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(2), "cancel spends no item");
    test.assert(state.round, round, "cancel spends no turn");
    test.assert(rngDraws, draws, "cancel spends no RNG");

    // Open the bag; browsing and canceling are inert.
    BattleFlow::update(MENU_EDGE_B);
    BattleFlow::update(MENU_EDGE_A); // ITEMS row -> the four-row Heal page
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(2), "opening spends no item");
    test.assert(modeState.battle.ui.menu.duelCursor(), static_cast<int8_t>(-1),
                "the bag page replaces the pick row");
    BattleFlow::update(0);
    BattleFlow::update(MENU_EDGE_B); // bag -> action page
    BattleFlow::update(MENU_EDGE_B); // action -> pick
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(2), "browsing spends no item");
    test.assert(state.round, round, "browsing spends no turn");
    test.assert(rngDraws, draws, "browsing spends no RNG");

    // Reopen and confirm the tonic: exactly one take, then the conceal window.
    BattleFlow::update(MENU_EDGE_B);
    BattleFlow::update(MENU_EDGE_A);
    BattleFlow::update(MENU_EDGE_A);
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(1), "confirmation takes exactly one tonic");
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 3),
                static_cast<uint8_t>(1), "the Cure stack is untouched");
    test.assert(state.active[0].hp, static_cast<uint8_t>(20),
                "the heal waits for the reveal");
    test.assert(battleSession().isResultDwell(), false,
                "the confirmed item starts the concealed interval");
    BattleFlow::update(MENU_EDGE_A); // held selection cannot spend again
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(1), "the held edge cannot re-spend");

    uint16_t ticks = 0;
    while (!battleSession().isResultDwell() && ticks++ < 400)
        BattleFlow::update(0);
    test.assert(battleSession().isResultDwell(), true,
                "the item round reveals after the conceal interval");
    test.assert(state.active[0].hp, static_cast<uint8_t>(9),
                "the clamped heal lands before the committed opponent hit");
    for (ticks = 0; ticks < 400 && !battleSession().awaitingPlayer() &&
                    !battleSession().exitReady(); ++ticks)
        BattleFlow::update(0);
    test.assert(battleSession().awaitingPlayer(), true,
                "the item round returns to a fresh choice");
    test.assert(modeState.battle.ui.menu.duelCursor(), int8_t(0), "ITEMS resets cursor");
    BattleFlow::update(MENU_EDGE_A); // cursor 0 is the attack cell
    test.assert(battleSession().awaitingPlayer(), false,
                "the pick row still attacks after the bag round");
    exitBattle();
    gameState.state = GameState_t::WORLD;
}

// A trainer reaches the same ITEMS page (its only B row) through real Flow.
void duelTrainerItemPageFlow(Test &test) {
    installConsumableFixture();
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 1, 1);
    item::setBattleInventory(&player.inventory);
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginTrainer(0);
    configureMatchup(battleSession(), FireAuthored, SpiritAuthored, FireAuthored,
                     SpiritAuthored, 30, 100);
    battle::BattleState &state = battleSession().stateForTest();
    state.active[0].hp = 20;
    BattleFlow::update(0);
    BattleFlow::update(0);

    BattleFlow::update(MENU_EDGE_B); // trainer action page: ITEMS only
    test.assert(modeState.battle.ui.menu.duelCursor(), static_cast<int8_t>(-1),
                "the trainer B page is the ITEMS page");
    BattleFlow::update(MENU_EDGE_A); // open the bag
    BattleFlow::update(MENU_EDGE_A); // select salve (semantic id 1)
    test.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 1),
                static_cast<uint8_t>(0), "the trainer item takes once");
    test.assert(battleSession().isResultDwell(), false,
                "the trainer item starts the concealed interval");
    exitBattle();
    gameState.state = GameState_t::WORLD;
}

} // namespace duel_session_test_detail

inline void DuelSessionIntegrationSuite(TestRunner &runner) {    using namespace duel_session_test_detail;
    TestSuite suite("Duel session integration");

    Test commit("duelCommitBeforeSubmission");
    duelCommitBeforeSubmission(commit);
    suite.addTest(commit);

    Test flow("duelConcealAndDwellFlow");
    duelConcealAndDwellFlow(flow);
    suite.addTest(flow);

    Test protectedResults("duelProtectedRepeatResults");
    duelProtectedRepeatResults(protectedResults);
    suite.addTest(protectedResults);

    Test recall("duelRepeatCursor");
    duelRepeatCursor(recall);
    suite.addTest(recall);

    Test entries("duelEntryFlagsConsumedSameFrame");
    duelEntryFlagsConsumedSameFrame(entries);
    suite.addTest(entries);

    Test escapeEntry("duelEscapeEntryConsumedSameFrame");
    duelEscapeEntryConsumedSameFrame(escapeEntry);
    suite.addTest(escapeEntry);

    Test round("duelAtomicAttackRound");
    duelAtomicAttackRound(round);
    suite.addTest(round);

    Test finish("duelFirstHitCancelsReply");
    duelFirstHitCancelsReply(finish);
    suite.addTest(finish);

    Test wait("duelWaitReceivesDefaultWin");
    duelWaitReceivesDefaultWin(wait);
    suite.addTest(wait);

    Test lateSwitch("duelLateSwitch");
    duelLateSwitch(lateSwitch);
    suite.addTest(lateSwitch);

    Test swapKo("duelSwapKoRevertsToOutgoing");
    duelSwapKoRevertsToOutgoing(swapKo);
    suite.addTest(swapKo);

    Test swapWait("duelSwitchAgainstWaitDealsNoDamage");
    duelSwitchAgainstWaitDealsNoDamage(swapWait);
    suite.addTest(swapWait);

    Test promote("duelOrdinaryKoPromotesFirstLiving");
    duelOrdinaryKoPromotesFirstLiving(promote);
    suite.addTest(promote);

    Test gatherKo("duelGatherHitKoReplyStillGrants");
    duelGatherHitKoReplyStillGrants(gatherKo);
    suite.addTest(gatherKo);

    Test gatherPause("duelGatherHitPromotesReserve");
    duelGatherHitPromotesReserve(gatherPause);
    suite.addTest(gatherPause);

    Test gather("duelGatherHitGrantsAndBattleContinues");
    duelGatherHitGrantsAndBattleContinues(gather);
    suite.addTest(gather);

    Test gather50("duelGatherBoundary50AndRetry");
    duelGatherBoundary50AndRetry(gather50);
    suite.addTest(gather50);

    Test gather75Miss("duelGatherBoundary75Miss");
    duelGatherBoundary75Miss(gather75Miss);
    suite.addTest(gather75Miss);

    Test gatherFull("duelGatherFullStackBlocks");
    duelGatherFullStackBlocks(gatherFull);
    suite.addTest(gatherFull);

    Test gatherUnavail("duelGatherUnavailableRefusals");
    duelGatherUnavailableRefusals(gatherUnavail);
    suite.addTest(gatherUnavail);

    Test gatherReplay("duelGatherReplayNeverRegrants");
    duelGatherReplayNeverRegrants(gatherReplay);
    suite.addTest(gatherReplay);

    Test flee("duelFleeCaption");
    duelFleeCaption(flee);
    suite.addTest(flee);

    Test escape("duelEscapeCancelsRound");
    duelEscapeCancelsRound(escape);
    suite.addTest(escape);

    Test sync("duelOriginalSlotHpSync");
    duelOriginalSlotHpSync(sync);
    suite.addTest(sync);

    Test exhausted("duelExhaustedEntryIsLose");
    duelExhaustedEntryIsLose(exhausted);
    suite.addTest(exhausted);

    Test persona("duelAuthoredPersonaRows");
    duelAuthoredPersonaRows(persona);
    suite.addTest(persona);
    Test benchMask("duelBenchMaskSkipsEmptySlots");
    duelBenchMaskSkipsEmptySlots(benchMask);
    suite.addTest(benchMask);

    Test gapped("duelGappedPartyEntryAndSync");
    duelGappedPartyEntryAndSync(gapped);
    suite.addTest(gapped);

    Test trade("duelTradeScalesOutgoing");
    duelTradeScalesOutgoing(trade);
    suite.addTest(trade);

    Test gatherCommit("duelGatherHitGrantsLureNoStore");
    duelGatherHitGrantsLureNoStore(gatherCommit);
    suite.addTest(gatherCommit);
    Test commitFull("duelGatherMissFlowNoGrant");
    duelGatherMissFlowNoGrant(commitFull);
    suite.addTest(commitFull);

    Test persistence("duelGatherHitSurvivesCheckpoint");
    duelGatherHitSurvivesCheckpoint(persistence);
    suite.addTest(persistence);

    Test commitFullStore("duelGatherHitNoStoreWriteFullStore");
    duelGatherHitNoStoreWriteFullStore(commitFullStore);
    suite.addTest(commitFullStore);

    Test journalRefusal("duelGatherHitNoStoreWriteJournal");
    duelGatherHitNoStoreWriteJournal(journalRefusal);
    suite.addTest(journalRefusal);

    Test fastDefeat("duelFasterFoeQueuesDefeatOnce");
    duelFasterFoeQueuesDefeatOnce(fastDefeat);
    suite.addTest(fastDefeat);

    Test callbackOwns("duelCallbackOwnsTerminal");
    duelCallbackOwnsTerminal(callbackOwns);
    suite.addTest(callbackOwns);

    Test interrupted("duelInterruptedBattleQueuesNothing");
    duelInterruptedBattleQueuesNothing(interrupted);
    suite.addTest(interrupted);

    Test incomplete("duelGatherMissThenEscapeNoStore");
    duelGatherMissThenEscapeNoStore(incomplete);
    suite.addTest(incomplete);

    Test koAward("duelWildKoAwardsNoLureOnce");
    duelWildKoAwardsNoLureOnce(koAward);
    suite.addTest(koAward);

    Test koSentinel("duelWildKoSentinelAwardsNothing");
    duelWildKoSentinelAwardsNothing(koSentinel);
    suite.addTest(koSentinel);

    Test koGatherable("duelGatherableKoIsOrdinaryWin");
    duelGatherableKoIsOrdinaryWin(koGatherable);
    suite.addTest(koGatherable);

    Test koTrainer("duelTrainerWinAwardsNothing");
    duelTrainerWinAwardsNothing(koTrainer);
    suite.addTest(koTrainer);

    Test koNonWin("duelNonWinTerminalAwardsNothing");
    duelNonWinTerminalAwardsNothing(koNonWin);
    suite.addTest(koNonWin);

    Test koFullBag("duelFullBagSaturatesOnAward");
    duelFullBagSaturatesOnAward(koFullBag);
    suite.addTest(koFullBag);

    Test xpExact("duelWildWinAwardsExactExp");
    duelWildWinAwardsExactExp(xpExact);
    Test xpGap("duelWildWinXpWithGap");
    duelWildWinXpWithGap(xpGap);
    suite.addTest(xpGap);
    suite.addTest(xpExact);

    Test xpBoundary("duelWildWinLevelUpBoundaries");
    duelWildWinLevelUpBoundaries(xpBoundary);
    suite.addTest(xpBoundary);

    Test xpCap("duelWildWinLevelCapAt24");
    duelWildWinLevelCapAt24(xpCap);
    suite.addTest(xpCap);

    Test xpOnce("duelWildWinAwardsOnce");
    duelWildWinAwardsOnce(xpOnce);
    suite.addTest(xpOnce);

    Test wildWinQueue("duelWildWinQueuesScriptResultOnce");
    duelWildWinQueuesScriptResultOnce(wildWinQueue);
    suite.addTest(wildWinQueue);

    Test wildWinRefusedXp("duelWildWinRefusedXpKeepsAcceptedState");
    duelWildWinRefusedXpKeepsAcceptedState(wildWinRefusedXp);
    suite.addTest(wildWinRefusedXp);

    Test xpNonWin("duelNonWinAwardsNoExp");
    duelNonWinAwardsNoExp(xpNonWin);
    suite.addTest(xpNonWin);

    Test xpKo("duelWildWinKoMemberAwardsNothing");
    duelWildWinKoMemberAwardsNothing(xpKo);
    suite.addTest(xpKo);

    Test xpSave("duelWildWinExpSurvivesSave");
    duelWildWinExpSurvivesSave(xpSave);
    suite.addTest(xpSave);

    Test evoEdge("duelWildWinEvolvesAtEdge");
    duelWildWinEvolvesAtEdge(evoEdge);
    suite.addTest(evoEdge);

    Test evoChain("duelWildWinEvolutionChainMask");
    duelWildWinEvolutionChainMask(evoChain);
    suite.addTest(evoChain);

    Test evoNone("duelWildWinNoEdgeNoEvolution");
    duelWildWinNoEdgeNoEvolution(evoNone);
    suite.addTest(evoNone);

    Test evoOnce("duelWildWinEvolutionOnce");
    duelWildWinEvolutionOnce(evoOnce);
    suite.addTest(evoOnce);

    Test evoHp("duelWildWinEvolutionPreservesHP");
    duelWildWinEvolutionPreservesHP(evoHp);
    suite.addTest(evoHp);

    Test evoSave("duelWildWinEvolutionSurvivesSave");
    duelWildWinEvolutionSurvivesSave(evoSave);
    suite.addTest(evoSave);

    Test itemHeal("duelItemHealBeforeOpponent");
    duelItemHealBeforeOpponent(itemHeal);
    suite.addTest(itemHeal);

    Test itemOnce("duelItemOnePerTurn");
    duelItemOnePerTurn(itemOnce);
    suite.addTest(itemOnce);

    Test itemFull("duelItemFullHpRefuses");
    duelItemFullHpRefuses(itemFull);
    suite.addTest(itemFull);

    Test itemEmptyKo("duelItemEmptyAndKoRefuse");
    duelItemEmptyAndKoRefuse(itemEmptyKo);
    suite.addTest(itemEmptyKo);

    Test itemUnsupported("duelItemUnsupportedRefuses");
    duelItemUnsupportedRefuses(itemUnsupported);
    suite.addTest(itemUnsupported);

    Test itemMissing("duelItemMissingTargetRefuses");
    duelItemMissingTargetRefuses(itemMissing);
    suite.addTest(itemMissing);

    Test itemSave("duelItemHealPersists");
    duelItemHealPersists(itemSave);
    suite.addTest(itemSave);

    Test itemPage("duelItemPageFlow");
    duelItemPageFlow(itemPage);
    suite.addTest(itemPage);

    Test itemTrainer("duelTrainerItemPageFlow");
    duelTrainerItemPageFlow(itemTrainer);
    suite.addTest(itemTrainer);

    Test trainerSeen("duelTrainerOpponentSeenOnEntry");
    duelTrainerOpponentSeenOnEntry(trainerSeen);
    suite.addTest(trainerSeen);

    runner.addTestSuite(suite);
}

#endif // CGFX_DUEL_BATTLE
