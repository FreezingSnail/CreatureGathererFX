#pragma once
// Device framebuffer + outcome-caption proof for the compact duel HUD
// (CreatureGathererFX-d73i.2). Split out of the backend/session suite so
// test_battle_duel keeps program-flash headroom; wired by
// tst/fxdatatest/test_duel_ui.ino, which the Makefile builds with the shipping
// compact duel profile (CGFX_DUEL_BATTLE + COMPACT_RESULT + NO_FACTS +
// FX_READ_COUNTER). Shares the fixture helpers in duel_session_integration_test.
#ifdef CGFX_DUEL_BATTLE

#include "duel_test_pair.hpp"
#include "flag_operand.hpp"
#include "fxtest.hpp"
#include "src/engine/battle/DuelView.hpp"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/battle/BattlePresets.hpp"
#include "src/engine/battle/BattleScene.hpp"
#include "src/engine/battle/BattleSession.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/game/Gamestate.hpp"
#include "src/engine/menu/MenuV2.hpp"
#include "src/item/Inventory.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/player/Player.hpp"

// Packet P08/P12 adjacency: HUD fixtures mark the battle_open lesson
// already seen (flag_lesson set, so entry queues no pages), keeping these
// frame-exact HUD sequences on their pre-P08 pick-row timing. Entry-text
// and lesson behavior itself is proven by test_mode_state and
// test_duel_session.
extern uint16_t flag_gift;
extern uint16_t flag_lesson;

namespace duel_ui_test_detail {

// Self-contained framebuffer fixtures. The boss-focused device session header
// owns only its own proof, so this suite carries the framing helpers it needs.

const uint8_t SpiritAuthored = static_cast<uint8_t>(Type::SPIRIT);
const uint8_t FireAuthored = static_cast<uint8_t>(Type::FIRE);

uint8_t rngDraws = 0;

uint8_t scriptedRng(uint8_t bound) {
    ++rngDraws;
    return bound == 0 ? 0 : static_cast<uint8_t>((rngDraws - 1) % bound);
}

void preparePlayer() {
    battle::applyPlayerPreset(player, BattlePresets::opening);
}

// Packet .14 lesson entries pass species 9 / level 3 (need 9) with
// guided=true here: the authored deposit foe entered at the session
// boundary. The full deposit -> latch -> entry path is proven by the
// beta_area suite.
void beginWildDuel(bool gatherable, uint8_t tierRate, bool guided = false,
                   uint8_t species = 4, uint8_t level = 1) {
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_lesson); // lesson already seen: no entry pages
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    FxReadCounter::resetFrame();
    battleSession().beginWild(species, level, gatherable, tierRate, guided);
}

// Known matchup on the resident session; only the packed move TYPE is retyped.
__attribute__((noinline)) void configureMatchup(uint8_t playerType, uint8_t playerMove,
                                                uint8_t opponentType, uint8_t opponentMove,
                                                uint8_t playerHp, uint8_t opponentHp) {
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    battle::Combatant &hero = state.active[static_cast<uint8_t>(battle::Side::Player)];
    hero.duelTypes = duelPairFromAuthored(static_cast<Type>(playerType));
    hero.hp = hero.maxHp = playerHp;
    hero.attackMask = static_cast<uint8_t>(1u << duel::foldType(playerMove));

    battle::Combatant &foe = state.active[static_cast<uint8_t>(battle::Side::Opponent)];
    foe.duelTypes = duelPairFromAuthored(static_cast<Type>(opponentType));
    foe.hp = foe.maxHp = opponentHp;
    if (foe.attackMask != 0)
        foe.attackMask = static_cast<uint8_t>(1u << duel::foldType(opponentMove));
}

bool runToResult(battle::BattleSession &session, uint16_t &ticks) {
    for (ticks = 0; ticks < 400; ++ticks) {
        if (session.isResultDwell()) return true;
        session.advance();
    }
    return session.isResultDwell();
}

// Mirror the production BATTLE draw dispatch: the scene owns the pick row,
// centre and footer; the menu paints only its own pages.
__attribute__((noinline)) void renderBattle() {
    battle::BattleScene::draw(battleSession().state(),
                              modeState.battle.ui.menu.duelCursor(),
                              battleSession().duelResultTick(),
                              battleSession().result().flags);
    if (battleSession().state().feedback == 0 &&
        modeState.battle.ui.menu.initialized())
        modeState.battle.ui.menu.draw();
}

// Shared framing prologue for the framebuffer/HUD tests: a non-gatherable wild
// duel with a fully known matchup, so the fixtures stay small.
__attribute__((noinline)) void duelPrep(uint8_t playerType, uint8_t playerMove,
                                        uint8_t foeType, uint8_t foeMove,
                                        uint8_t playerHp, uint8_t foeHp) {
    preparePlayer();
    beginWildDuel(false, 0);
    configureMatchup(playerType, playerMove, foeType, foeMove, playerHp, foeHp);
}

void duelClearBuffer() {
    for (uint16_t i = 0; i < sizeof(Arduboy2Base::sBuffer); ++i)
        Arduboy2Base::sBuffer[i] = 0;
}

bool duelPixel(uint8_t x, uint8_t y) {
    return ((arduboy.getBuffer()[x + static_cast<uint16_t>(y >> 3) * 128u] >>
             (y & 7)) & 1) != 0;
}

__attribute__((noinline)) bool duelAnyPixel(uint8_t x0, uint8_t x1, uint8_t y0,
                                           uint8_t y1) {
    for (uint8_t y = y0; y <= y1; ++y)
        for (uint8_t x = x0; x <= x1; ++x)
            if (duelPixel(x, y)) return true;
    return false;
}

__attribute__((noinline)) uint8_t duelPixelCount(uint8_t x0, uint8_t x1,
                                                 uint8_t y0, uint8_t y1) {
    uint8_t count = 0;
    for (uint8_t y = y0; y <= y1; ++y)
        for (uint8_t x = x0; x <= x1; ++x)
            if (duelPixel(x, y)) ++count;
    return count;
}

// Packet .14 cue glyph regions (framebuffer assertions, not visual
// proof): B is a 5x6 glyph in the pick-row right margin; A is a 5x6
// dark glyph on the white selected GATHER cell right of its label.
// A present glyph lights some but not all of its 30px box (its ink
// differs from the cell background); an absent glyph is uniform.
__attribute__((noinline)) bool duelCueBShown() {
    const uint8_t count = duelPixelCount(122, 126, 53, 58);
    return count != 0 && count != 30;
}
__attribute__((noinline)) bool duelCueAShown() {
    const uint8_t count = duelPixelCount(42, 46, 41, 46);
    return count != 0 && count != 30;
}

__attribute__((noinline)) bool duelPump(bool toDwell) {
    for (uint16_t frames = 0; frames < 600; ++frames) {
        if (toDwell ? battleSession().isResultDwell()
                    : (battleSession().awaitingPlayer() &&
                       modeState.battle.ui.menu.duelCursor() >= 0))
            return true;
        // Packet P12: battle-owned draw pages freeze the flow after the
        // dwell; one fresh A per page acknowledges them before the menu
        // rebuilds (guided rounds queue none and pass straight through).
        BattleFlow::update(dialogMenu.peek() ? MENU_EDGE_A : 0);
    }
    return toDwell ? battleSession().isResultDwell()
                   : battleSession().awaitingPlayer();
}


// A surviving guided-lesson round whose flee countdown hits zero is Fled
// (P05 retired the timed flee in ordinary play; host-proven in
// duelFleeCaption's ordinary leg), and the footer shows the fled caption.
void duelDeviceFleeCaption(FxTest &test) {
    preparePlayer();
    beginWildDuel(true, 0, true); // guided, tierRate 0 -> progress never reaches need
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.gather.need = 8;
    state.gather.fleeTurns = 1;
    configureMatchup(FireAuthored, FireAuthored, FireAuthored, FireAuthored, 100, 100);

    test.expectEq(battleSession().submitIntent({MenuIntentKind::SelectMove, 0}), 1,
                  F("a wild attack submits"));
    uint16_t revealTicks = 0;
    test.expectEq(runToResult(battleSession(), revealTicks), 1, F("the round reveals"));
    test.expectEq(static_cast<uint32_t>(battleSession().result().outcome),
                  static_cast<uint32_t>(battle::Outcome::Fled),
                  F("a spent flee countdown flees"));
    test.expectEq(battleSession().state().feedback,
                  static_cast<uint8_t>(duel::Feedback::Fled),
                  F("the footer shows the fled caption"));
    test.expectEq(battleSession().state().gather.progress, 0,
                  F("an attack round banks no gather progress"));
}

// Badge ownership + disjoint HP numerals/bar. Player active spirit (icon 0), foe
// water (icon 1): the two icons differ at icon-local (0,2) and (1,2), so a
// swapped badge side fails.
void duelDeviceBadgeAndHp(FxTest &test) {
    duelPrep(SpiritAuthored, SpiritAuthored, static_cast<uint8_t>(Type::WATER),
             SpiritAuthored, 52, 52);
    BattleFlow::update(0); // choice entry -> pick row
    duelClearBuffer();
    renderBattle();

    // Player chips read bottom-right (x = 113 - i*12), foe bottom-left (1 + i*12).
    test.expectEq(duelPixel(114, 40), 1, F("player badge shows its own type icon"));
    test.expectEq(duelPixel(115, 40), 0, F("player badge glyph is spirit, not water"));
    test.expectEq(duelPixel(2, 40), 0, F("foe badge glyph is water, not spirit"));
    test.expectEq(duelPixel(3, 40), 1, F("foe badge shows its own type icon"));

    // Foe numerals hug the panel top (rows 1..5); the y=10 bar is disjoint.
    test.expectEq(duelAnyPixel(50, 57, 1, 5), 1, F("foe numerals are drawn"));
    test.expectEq(duelAnyPixel(50, 57, 6, 9), 0, F("foe numerals stay clear of the bar"));
    test.expectEq(duelPixel(50, 11), 1, F("foe HP bar is drawn"));
    test.expectEq(duelAnyPixel(50, 57, 27, 31), 1, F("player numerals are drawn"));
    test.expectEq(duelPixel(50, 36), 1, F("player HP bar is drawn"));
}

// Three-digit HP numerals (up to x77) stay legible while all three pips are
// drawn on the free rows (foe y13, player y21).
void duelDeviceThreeDigitHp(FxTest &test) {
    duelPrep(SpiritAuthored, SpiritAuthored, static_cast<uint8_t>(Type::WATER),
             SpiritAuthored, 254, 254);
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.partyCount[0] = 3;
    state.partyCount[1] = 3; // render-only: give the foe two living bench cells
    state.bench[0][0].hp = 10;
    state.bench[0][1].hp = 10;
    state.bench[1][0].hp = 10;
    state.bench[1][1].hp = 10;
    BattleFlow::update(0);
    duelClearBuffer();
    renderBattle();

    test.expectEq(duelAnyPixel(74, 77, 1, 5), 1, F("foe three-digit numerals drawn"));
    test.expectEq(duelAnyPixel(72, 79, 13, 17), 1, F("foe pips drawn below the numerals"));
    test.expectEq(duelAnyPixel(72, 79, 6, 9), 0, F("foe numeral/pip rows stay disjoint"));
    test.expectEq(duelPixel(72, 21), 1, F("player first pip drawn"));
    test.expectEq(duelPixel(78, 21), 1, F("player third pip drawn"));
    test.expectEq(duelAnyPixel(74, 77, 27, 31), 1, F("player three-digit numerals drawn"));
}

// Six-cell worst case + centre strip geometry: five attacks + SWAP, no overlap.
void duelDevicePickRowGeometry(FxTest &test) {
    duelPrep(SpiritAuthored, SpiritAuthored, static_cast<uint8_t>(Type::WATER),
             SpiritAuthored, 52, 52);
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.partyCount[0] = 3;
    state.bench[0][0].hp = 10;
    state.bench[0][1].hp = 10;
    // All five set mask bits -> five attack cells plus the SWAP cell.
    state.active[0].attackMask = 0x1F;
    BattleFlow::update(0); // choice entry -> pick row
    duelClearBuffer();
    renderBattle();

    // Five attacks + SWAP = six cells: cell = 20, boxes at x = 4, 24, 44, 64, 84,
    // 104 with an 18px white box, so adjacent boxes keep a 2px black gap.
    test.expectEq(duelPixel(5, 49), 1, F("selected first cell is a white box"));
    test.expectEq(duelPixel(22, 49), 0, F("gap between cell 0 and cell 1 stays black"));
    test.expectEq(duelPixel(42, 49), 0, F("gap between cell 1 and cell 2 stays black"));
    test.expectEq(duelPixel(62, 49), 0, F("gap between cell 2 and cell 3 stays black"));
    test.expectEq(duelPixel(82, 49), 0, F("gap between cell 3 and cell 4 stays black"));
    test.expectEq(duelPixel(102, 49), 0, F("gap between cell 4 and SWAP stays black"));
    test.expectEq(duelAnyPixel(104, 121, 48, 61), 1, F("SWAP cell draws its label"));
    test.expectEq(duelAnyPixel(122, 127, 48, 61), 0, F("row stays inside 122px"));
    // Centre strip stays within x48..79; the selected icon ends by x65.
    test.expectEq(duelAnyPixel(48, 56, 41, 45), 1, F("centre R# is drawn"));
    test.expectEq(duelAnyPixel(57, 64, 40, 47), 1, F("centre selected type icon drawn"));
    test.expectEq(duelAnyPixel(68, 79, 41, 47), 0,
                  F("ordinary wild centre stays left of the sprite"));
}

// The persistent GATHER cue: present iff the encounter is a gatherable wild,
// replacing the round/type content at x48/y41 and keeping y47 clear.
__attribute__((noinline)) void duelDeviceGatherCue(FxTest &test) {
    duelPrep(SpiritAuthored, SpiritAuthored, static_cast<uint8_t>(Type::WATER),
             SpiritAuthored, 52, 52);
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.partyCount[0] = 3;
    state.bench[0][0].hp = 10;
    state.bench[0][1].hp = 10;
    state.active[0].attackMask = 0x1F; // six-cell worst case
    BattleFlow::update(0);
    duelClearBuffer();
    renderBattle();

    // Ordinary wild: round/type content only, no cue tail.
    test.expectEq(duelAnyPixel(68, 77, 41, 46), 0, F("no cue ordinary"));

    // Same geometry in a real gatherable wild: the cue replaces the content.
    beginWildDuel(true, 0);
    battle::BattleState &gatherable =
        const_cast<battle::BattleState &>(battleSession().state());
    gatherable.partyCount[0] = 3;
    gatherable.bench[0][0].hp = 10;
    gatherable.bench[0][1].hp = 10;
    gatherable.active[0].attackMask = 0x1F; // six-cell worst case
    gatherable.gather.need = 8; // render-only: draw pair aliased need to 0
    gatherable.gather.progress = 0; // render-only: pair aliased progress to item 255
    BattleFlow::update(0);
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelAnyPixel(48, 77, 41, 46), 1, F("centre cue"));
    test.expectEq(duelAnyPixel(68, 77, 41, 46), 1, F("cue replaces"));
    test.expectEq(duelAnyPixel(48, 79, 47, 47), 0, F("progress row clear"));
    test.expectEq(duelAnyPixel(78, 79, 40, 47), 0,
                  F("the cue stays left of the player sprite"));
    // The six-cell row is unaffected by the cue.
    test.expectEq(duelPixel(5, 49), 1, F("sel cell kept"));
    test.expectEq(duelAnyPixel(104, 121, 48, 61), 1, F("cue keeps the SWAP cell"));
    test.expectEq(duelAnyPixel(122, 127, 48, 61), 0, F("cue keeps the row inside 122px"));
}

// The B action page stays the selector: opening it and committing the first
// row issues the Gather intent and banks tier progress in the guided
// lesson (interim gauge). Ordinary B-page draws are in test_duel_session.
__attribute__((noinline)) void duelDeviceGatherActionPage(FxTest &test) {
    preparePlayer();
    beginWildDuel(true, 1, true); // guided wild, tierRate 1 (need is 8 at level 1)
    configureMatchup(SpiritAuthored, SpiritAuthored, FireAuthored, SpiritAuthored, 52, 52);

    test.expectEq(BattleFlow::update(0), 0, F("choice frame stays in battle"));
    test.expectEq(BattleFlow::update(MENU_EDGE_B), 0,
                  F("B opens the action page without resolving"));
    test.expectEq(BattleFlow::update(MENU_EDGE_A), 0,
                  F("A on the first action row commits gather"));
    test.expectEq(battleSession().isResultDwell(), 0,
                  F("the gather commit starts the concealed phase"));
    test.expectEq(battleSession().state().gather.progress, 0,
                  F("progress waits for the reveal"));

    uint16_t frames = 0;
    while (!battleSession().isResultDwell() && frames < 400) {
        BattleFlow::update(0);
        ++frames;
    }
    test.expectEq(battleSession().isResultDwell(), 1, F("the gather round reveals"));
    test.expectEq(battleSession().state().feedback,
                  static_cast<uint8_t>(duel::Feedback::Gather),
                  F("the reveal is a gather round, not an attack"));
    test.expectEq(battleSession().state().gather.progress, 1,
                  F("the action page issued the Gather intent"));
}

// Result footer: both revealed move icons, the caption, and the player-outgoing
// damage figure printed before the foe-outgoing one.
void duelDeviceFeedback(FxTest &test) {
    preparePlayer();
    beginWildDuel(false, 0);
    // Player creature fire / move fire; foe creature water / move spirit. Fire
    // loses to spirit, so the foe wins: 14 x1.5 (spirit beats fire) = 21 to the
    // player, while the player's chip 4 x0.5 (fire loses to water) = 2.
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 100, 100);
    test.expectEq(battleSession().submitIntent({MenuIntentKind::SelectMove, 0}), 1,
                  F("the losing attack submits"));
    uint16_t revealTicks = 0;
    test.expectEq(runToResult(battleSession(), revealTicks), 1, F("the round reveals"));
    test.expectEq(battleSession().state().damage[1], 2, F("player dealt 2 (foe slot)"));
    test.expectEq(battleSession().state().damage[0], 21, F("foe dealt 21 (player slot)"));
    duelClearBuffer();
    renderBattle();

    test.expectEq(duelAnyPixel(6, 13, 50, 57), 1, F("player revealed move icon drawn"));
    test.expectEq(duelAnyPixel(30, 37, 50, 57), 1, F("foe revealed move icon drawn"));
    test.expectEq(duelAnyPixel(42, 96, 48, 55), 1, F("feedback caption drawn"));
    // First figure (player outgoing 2) is one digit: nothing past x=48.
    test.expectEq(duelAnyPixel(50, 58, 56, 60), 0, F("first figure is the one-digit player hit"));
    // Second figure (foe outgoing 21) has a second digit near x=73.
    test.expectEq(duelAnyPixel(72, 80, 56, 60), 1, F("second figure is the two-digit foe hit"));
}

// Combined optional Result presentation: target-only recoil and HP drain share
// the single elapsed Result tick and faint flags from the resident session.
// These regions exclude the HP panels, footer and badges so hashes prove the
// 50px sprite-union reaction alone.
__attribute__((noinline)) uint16_t duelRegionHash(uint8_t x0, uint8_t x1,
                                                  uint8_t y0, uint8_t y1) {
    uint16_t h = 0;
    for (uint8_t page = y0 >> 3; page <= (y1 >> 3); ++page)
        for (uint8_t x = x0; x <= x1; ++x)
            h = static_cast<uint16_t>((h << 1) ^ (h >> 15) ^
                arduboy.getBuffer()[page * 128u + x]);
    return h;
}

__attribute__((noinline)) void duelReactionHashes(uint16_t &foe,
                                                  uint16_t &player) {
    foe = duelRegionHash(0, 49, 0, 35);
    player = duelRegionHash(78, 127, 0, 35);
}

// Target-only recoil at ticks 0/2/4: living damaged sides inset 2px then 1px
// inward and settle at tick 4; zero-damage, faint/forced-promotion, switch and
// GATHER reply only move/keep the correct side. The trade renders consecutive
// ticks without clearing the buffer, proving the widened clear removes stale
// inset columns.
__attribute__((noinline)) void duelDeviceTargetReaction(FxTest &test) {
    uint16_t foe0, foe2, foe4, player0, player2, player4;
    int ok;

    // Zero-damage escape: neither sprite shifts and the settled bars show at
    // once (no interpolation without damage); the dwell continues.
    preparePlayer();
    beginWildDuel(true, 0);
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 100, 100);
    battle::BattleState &zero =
        const_cast<battle::BattleState &>(battleSession().state());
    zero.active[0].hp = zero.active[1].hp = 10;
    zero.active[0].maxHp = zero.active[1].maxHp = 20;
    ok = battleSession().submitIntent({MenuIntentKind::Escape, 0}) == 1 &&
         battleSession().duelResultTick() == 0 &&
         (zero.damage[0] | zero.damage[1]) == 0;
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe0, player0);
    ok = ok && duelPixel(63, 36) && !duelPixel(64, 36) &&
         duelPixel(63, 11) && !duelPixel(64, 11);
    for (uint8_t i = 0; i < 4; ++i) battleSession().advance();
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe4, player4);
    test.expectEq(ok && foe0 == foe4 && player0 == player4 &&
                  battleSession().duelResultTick() == 4 &&
                  battleSession().isResultDwell(), 1,
                  F("zero-damage round stays put and settled"));

    // Both-target trade: both sprites inset 2px at tick 0, 1px at tick 2 and
    // settle at tick 4. Concrete pixels distinguish all three offsets on both
    // sides; consecutive renders share the buffer to prove the union clear.
    preparePlayer();
    beginWildDuel(false, 0);
    configureMatchup(SpiritAuthored, SpiritAuthored, SpiritAuthored,
                     SpiritAuthored, 100, 100);
    ok = battleSession().submitIntent({MenuIntentKind::SelectMove, 0}) == 1;
    uint16_t ticks = 0;
    ok = ok && runToResult(battleSession(), ticks);
    battle::BattleState &trade =
        const_cast<battle::BattleState &>(battleSession().state());
    ok = ok && trade.damage[0] == 6 && trade.damage[1] == 6 &&
         trade.active[0].hp == 94 && trade.active[1].hp == 94 &&
         battleSession().duelResultTick() == 0;
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe0, player0);
    ok = ok && !duelPixel(4, 8) && !duelPixel(5, 8) &&
         duelPixel(82, 17) && !duelPixel(88, 17);
    for (uint8_t i = 0; i < 2; ++i) battleSession().advance();
    renderBattle();
    duelReactionHashes(foe2, player2);
    ok = ok && battleSession().duelResultTick() == 2 &&
         !duelPixel(4, 8) && duelPixel(5, 8) &&
         !duelPixel(82, 17) && !duelPixel(88, 17);
    for (uint8_t i = 0; i < 2; ++i) battleSession().advance();
    renderBattle();
    duelReactionHashes(foe4, player4);
    test.expectEq(ok && battleSession().duelResultTick() == 4 &&
                  duelPixel(4, 8) && duelPixel(5, 8) &&
                  !duelPixel(82, 17) && duelPixel(88, 17) &&
                  foe0 != foe2 && foe2 != foe4 && foe0 != foe4 &&
                  player0 != player2 && player2 != player4 &&
                  player0 != player4, 1,
                  F("trade recoils 2px then 1px then settles both"));

    // Player-only damage (WAIT vs foe attack): only the player target shifts.
    preparePlayer();
    beginWildDuel(false, 0);
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 100, 100);
    const_cast<battle::BattleState &>(battleSession().state())
        .active[static_cast<uint8_t>(battle::Side::Player)].attackMask = 0;
    ok = battleSession().submitIntent({MenuIntentKind::Pass, 0}) == 1;
    ticks = 0;
    ok = ok && runToResult(battleSession(), ticks);
    ok = ok && battleSession().state().damage[0] > 0 &&
         battleSession().state().damage[1] == 0;
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe0, player0);
    for (uint8_t i = 0; i < 4; ++i) battleSession().advance();
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe4, player4);
    test.expectEq(ok && foe0 == foe4 && player0 != player4 &&
                  battleSession().duelResultTick() == 4 &&
                  battleSession().isResultDwell(), 1,
                  F("wait damages and recoils only the player"));

    // KO promotion (living bench): the fainted lead auto-promotes, its faint
    // flag suppresses both reactions, and the promoted active stays final.
    preparePlayer();
    beginWildDuel(false, 0);
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 100, 100);
    battle::BattleState &promo =
        const_cast<battle::BattleState &>(battleSession().state());
    promo.active[0].hp = 1;
    promo.partyCount[0] = 2;
    promo.activeSlot[0] = 0;
    promo.bench[0][0].id = 4;
    promo.bench[0][0].level = 1;
    promo.bench[0][0].hp = 50;
    ok = battleSession().submitIntent({MenuIntentKind::Pass, 0}) == 1;
    ticks = 0;
    ok = ok && runToResult(battleSession(), ticks);
    ok = ok && (battleSession().result().flags & battle::PLAYER_FAINTED) != 0 &&
         promo.activeSlot[0] == 1 && promo.active[0].hp == 50;
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe0, player0);
    uint16_t hp0 = duelRegionHash(48, 79, 20, 39);
    for (uint8_t i = 0; i < 4; ++i) battleSession().advance();
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe4, player4);
    test.expectEq(ok && foe0 == foe4 && player0 == player4 &&
                  hp0 == duelRegionHash(48, 79, 20, 39), 1,
                  F("KO promotion suppresses recoil and drain"));

    // KO with no living bench: player faint suppresses recoil and drain.
    preparePlayer();
    beginWildDuel(false, 0);
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 1, 100);
    battle::BattleState &ko =
        const_cast<battle::BattleState &>(battleSession().state());
    ko.partyCount[0] = 1;
    ko.activeSlot[0] = 0;
    ko.active[0].attackMask = 0;
    ok = battleSession().submitIntent({MenuIntentKind::Pass, 0}) == 1;
    ticks = 0;
    ok = ok && runToResult(battleSession(), ticks);
    ok = ok && (battleSession().result().flags & battle::PLAYER_FAINTED) != 0 &&
         ko.damage[0] > 0 && ko.damage[1] == 0;
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe0, player0);
    ok = ok && !duelPixel(50, 36);
    for (uint8_t i = 0; i < 4; ++i) battleSession().advance();
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe4, player4);
    test.expectEq(ok && foe0 == foe4 && player0 == player4, 1,
                  F("KO target stays put with empty bar"));

    // Switch-in takes the foe hit: the incoming player target reacts.
    preparePlayer();
    beginWildDuel(false, 0);
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 100, 100);
    battle::BattleState &sw =
        const_cast<battle::BattleState &>(battleSession().state());
    sw.partyCount[0] = 2;
    sw.activeSlot[0] = 0;
    sw.bench[0][0].id = 4;
    sw.bench[0][0].level = 1;
    sw.bench[0][0].hp = 50;
    ok = battleSession().submitIntent({MenuIntentKind::SelectParty, 1}) == 1;
    ticks = 0;
    ok = ok && runToResult(battleSession(), ticks);
    ok = ok && sw.damage[0] > 0 && sw.damage[1] == 0;
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe0, player0);
    for (uint8_t i = 0; i < 4; ++i) battleSession().advance();
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe4, player4);
    test.expectEq(ok && foe0 == foe4 && player0 != player4 &&
                  battleSession().duelResultTick() == 4, 1,
                  F("switch-in damaged player recoils only"));

    // GATHER reply: only the player receives damage, so only the player
    // recoils while the foe stays put.
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    beginWildDuel(true, 0, false, 9, 3);
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 100, 100);
    ok = battleSession().submitIntent({MenuIntentKind::Gather, 0}) == 1;
    ticks = 0;
    ok = ok && runToResult(battleSession(), ticks);
    ok = ok && battleSession().state().damage[0] > 0 &&
         battleSession().state().damage[1] == 0 &&
         battleSession().state().feedback ==
             static_cast<uint8_t>(duel::Feedback::Gathered);
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe0, player0);
    for (uint8_t i = 0; i < 4; ++i) battleSession().advance();
    duelClearBuffer();
    renderBattle();
    duelReactionHashes(foe4, player4);
    test.expectEq(ok && foe0 == foe4 && player0 != player4, 1,
                  F("gather replies react only on the player"));
}

// Combined 16-step Result HP drain: displayed numbers and bars interpolate
// from clamped pre-hit HP at tick 0 to exact final HP at tick 16 and stay
// settled through tick 67 (52 frames before the 68-tick boundary). Resident
// HP/outcome are final at entry; faint/zero-damage sides show final at once.
// Covers both sides, low HP, heal-then-hit, switch, GATHER reply and metadata
// freedom.
__attribute__((noinline)) void duelDeviceHpDrain(FxTest &test) {
    int ok;

    // Both-target trade: both bars drain in sync at 0/8/16 and stay settled at
    // tick 67; resident HP is final throughout and the render is metadata-free.
    preparePlayer();
    beginWildDuel(false, 0);
    configureMatchup(SpiritAuthored, SpiritAuthored, SpiritAuthored,
                     SpiritAuthored, 100, 100);
    ok = battleSession().submitIntent({MenuIntentKind::SelectMove, 0}) == 1;
    uint16_t revealTicks = 0;
    ok = ok && runToResult(battleSession(), revealTicks);
    battle::BattleState &trade =
        const_cast<battle::BattleState &>(battleSession().state());
    ok = ok && trade.active[0].hp == 94 && trade.active[1].hp == 94 &&
         battleSession().duelResultTick() == 0;
    FxReadCounter::resetFrame();
    duelClearBuffer();
    renderBattle();
    ok = ok && FxReadCounter::count() == 0 && duelPixel(77, 36) &&
         duelPixel(77, 11) && duelAnyPixel(42, 96, 48, 55);
    for (uint8_t i = 0; i < 8; ++i) battleSession().advance();
    FxReadCounter::resetFrame();
    duelClearBuffer();
    renderBattle();
    ok = ok && battleSession().duelResultTick() == 8 &&
         FxReadCounter::count() == 0 && duelPixel(76, 36) &&
         !duelPixel(77, 36) && duelPixel(76, 11) && !duelPixel(77, 11);
    for (uint8_t i = 0; i < 8; ++i) battleSession().advance();
    FxReadCounter::resetFrame();
    duelClearBuffer();
    renderBattle();
    ok = ok && battleSession().duelResultTick() == 16 &&
         FxReadCounter::count() == 0 && duelPixel(75, 36) &&
         !duelPixel(76, 36) && duelPixel(75, 11) && !duelPixel(76, 11) &&
         trade.active[0].hp == 94 && trade.active[1].hp == 94;
    for (uint8_t i = 0; i < 51; ++i) battleSession().advance();
    ok = ok && battleSession().duelResultTick() == 67 &&
         battleSession().isResultDwell();
    duelClearBuffer();
    renderBattle();
    ok = ok && duelPixel(75, 36) && !duelPixel(76, 36) &&
         duelPixel(75, 11) && !duelPixel(76, 11) &&
         trade.active[0].hp == 94 && trade.active[1].hp == 94;
    battleSession().advance();
    ok = ok && !battleSession().isResultDwell() &&
         battleSession().duelResultTick() == 255 &&
         battleSession().awaitingPlayer();
    test.expectEq(ok, 1, F("trade drain 0/8/16/67 metadata-free and 68 dwell"));

    // Synthetic edge fixtures: zero damage settles immediately, a faint flag
    // draws promoted/final HP at once, and a living 1/100 HP keeps one pixel.
    battle::BattleState synthetic = {};
    synthetic.active[0].id = synthetic.active[1].id = 4;
    synthetic.active[0].level = synthetic.active[1].level = 1;
    synthetic.active[0].hp = synthetic.active[1].hp = 10;
    synthetic.active[0].maxHp = synthetic.active[1].maxHp = 20;
    synthetic.damage[0] = 5;
    duelClearBuffer();
    battle::BattleScene::draw(synthetic, -1, 0, 0);
    ok = duelPixel(70, 36) && !duelPixel(71, 36);
    duelClearBuffer();
    battle::BattleScene::draw(synthetic, -1, 0, 8);
    ok = ok && duelPixel(63, 36) && !duelPixel(64, 36);
    synthetic.damage[0] = 0;
    duelClearBuffer();
    battle::BattleScene::draw(synthetic, -1, 0, 0);
    ok = ok && duelPixel(63, 36) && !duelPixel(64, 36) &&
         duelPixel(63, 11) && !duelPixel(64, 11);
    synthetic.active[0].hp = synthetic.active[1].hp = 1;
    synthetic.active[0].maxHp = synthetic.active[1].maxHp = 100;
    synthetic.damage[0] = synthetic.damage[1] = 9;
    duelClearBuffer();
    battle::BattleScene::draw(synthetic, -1, 0, 0);
    ok = ok && duelPixel(51, 36) && duelPixel(51, 11);
    duelClearBuffer();
    battle::BattleScene::draw(synthetic, -1, 16, 0);
    ok = ok && duelPixel(50, 36) && !duelPixel(51, 36) &&
         duelPixel(50, 11) && !duelPixel(51, 11);
    test.expectEq(ok, 1, F("drain zero/faint/low-HP edges"));

    // Heal-then-hit: tonic heals 20->30, foe hits 21 to 9; tick 0 starts at
    // the clamped post-heal pre-hit 30 (not the pre-heal 20) and drains to 9.
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 0, 1);
    item::setBattleInventory(&player.inventory);
    beginWildDuel(false, 0);
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 100, 100);
    battle::BattleState &heal =
        const_cast<battle::BattleState &>(battleSession().state());
    heal.active[0].maxHp = 30;
    heal.active[0].hp = 20;
    ok = battleSession().submitIntent({MenuIntentKind::SelectItem, 0}) == 1;
    revealTicks = 0;
    ok = ok && runToResult(battleSession(), revealTicks);
    ok = ok && heal.active[0].hp == 9 && heal.damage[0] == 21 &&
         heal.damage[1] == 0;
    duelClearBuffer();
    renderBattle();
    ok = ok && duelPixel(77, 36) && duelPixel(77, 11);
    for (uint8_t i = 0; i < 8; ++i) battleSession().advance();
    duelClearBuffer();
    renderBattle();
    ok = ok && duelPixel(67, 36) && !duelPixel(68, 36) && duelPixel(77, 11);
    for (uint8_t i = 0; i < 8; ++i) battleSession().advance();
    duelClearBuffer();
    renderBattle();
    test.expectEq(ok && duelPixel(57, 36) && !duelPixel(58, 36) &&
                  heal.active[0].hp == 9, 1,
                  F("heal-then-hit drains clamped post-heal HP"));

    // Switch-in receives the foe hit: the incoming player's HP region drains
    // while the zero-damage foe panel is identical at tick 0 and tick 16.
    preparePlayer();
    beginWildDuel(false, 0);
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 100, 100);
    battle::BattleState &sw =
        const_cast<battle::BattleState &>(battleSession().state());
    sw.partyCount[0] = 2;
    sw.activeSlot[0] = 0;
    sw.bench[0][0].id = 4;
    sw.bench[0][0].level = 1;
    sw.bench[0][0].hp = 50;
    ok = battleSession().submitIntent({MenuIntentKind::SelectParty, 1}) == 1;
    revealTicks = 0;
    ok = ok && runToResult(battleSession(), revealTicks);
    ok = ok && sw.damage[0] > 0 && sw.damage[1] == 0;
    uint16_t switchPlayerHp = sw.active[0].hp;
    duelClearBuffer();
    renderBattle();
    uint16_t swHp0 = duelRegionHash(48, 79, 20, 39);
    uint16_t swFoe0 = duelRegionHash(48, 79, 0, 15);
    for (uint8_t i = 0; i < 16; ++i) battleSession().advance();
    duelClearBuffer();
    renderBattle();
    test.expectEq(ok && swHp0 != duelRegionHash(48, 79, 20, 39) &&
                  swFoe0 == duelRegionHash(48, 79, 0, 15) &&
                  sw.active[0].hp == switchPlayerHp &&
                  battleSession().duelResultTick() == 16, 1,
                  F("switch incoming HP drains, zero-damage foe unchanged"));

    // GATHER reply: only the player's received damage interpolates; the foe
    // bar stays full through every tick.
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    beginWildDuel(true, 0, false, 9, 3);
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 100, 100);
    ok = battleSession().submitIntent({MenuIntentKind::Gather, 0}) == 1;
    revealTicks = 0;
    ok = ok && runToResult(battleSession(), revealTicks);
    battle::BattleState &gather =
        const_cast<battle::BattleState &>(battleSession().state());
    ok = ok && gather.active[0].hp == 79 && gather.active[1].hp == 100 &&
         gather.damage[0] == 21 && gather.damage[1] == 0;
    duelClearBuffer();
    renderBattle();
    ok = ok && duelPixel(77, 36) && duelPixel(77, 11);
    for (uint8_t i = 0; i < 8; ++i) battleSession().advance();
    duelClearBuffer();
    renderBattle();
    ok = ok && duelPixel(74, 36) && !duelPixel(75, 36) && duelPixel(77, 11);
    for (uint8_t i = 0; i < 8; ++i) battleSession().advance();
    duelClearBuffer();
    renderBattle();
    test.expectEq(ok && duelPixel(71, 36) && !duelPixel(72, 36) &&
                  duelPixel(77, 11) && gather.active[0].hp == 79, 1,
                  F("gather reply drains player only"));
}

// Dual-type badges: spirit+water draws two chips; wind+water folds to water and
// deduplicates to a single chip. Player chips read bottom-right at x=113 (i=0)
// and x=101 (i=1), so pixel(100,36) distinguishes two chips from one.
void duelDeviceDualBadges(FxTest &test) {
    duelPrep(SpiritAuthored, SpiritAuthored, static_cast<uint8_t>(Type::WATER),
             SpiritAuthored, 52, 52);
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    // Clear the player sprite art so the badge region is a black background a
    // chip frame alone can light up (the sprite mask would otherwise set pixels).
    state.active[0].id = 255;
    state.active[0].duelTypes = duelPairFromAuthored(Type::SPIRIT, Type::WATER);
    BattleFlow::update(0);
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelPixel(100, 36), 1, F("dual type draws a second player chip"));

    state.active[0].duelTypes = duelPairFromAuthored(Type::WIND, Type::WATER);
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelPixel(100, 36), 0, F("wind+water deduplicates to one chip"));
}

// Empty/KO pips: a living active draws its pip and the active underline, a KO'd
// bench cell draws nothing, and a living bench cell draws its own pip.
void duelDeviceKoPips(FxTest &test) {
    duelPrep(SpiritAuthored, SpiritAuthored, static_cast<uint8_t>(Type::WATER),
             SpiritAuthored, 52, 52);
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.partyCount[0] = 3;
    state.bench[0][0].hp = 0; // KO'd original slot 1
    state.bench[0][1].hp = 10;
    BattleFlow::update(0);
    duelClearBuffer();
    renderBattle();

    test.expectEq(duelPixel(72, 21), 1, F("active member draws a pip"));
    test.expectEq(duelPixel(72, 25), 1, F("active member draws its underline"));
    test.expectEq(duelPixel(75, 21), 0, F("KO'd bench cell draws no pip"));
    test.expectEq(duelPixel(78, 21), 1, F("living bench cell draws its pip"));
}

// Zero-attack kit: the pick row collapses to SWAP + WAIT (two cells at x=4 and
// x=64), the WAIT cell is reachable, and the selected cell is a white box.
void duelDeviceWaitRow(FxTest &test) {
    duelPrep(SpiritAuthored, SpiritAuthored, static_cast<uint8_t>(Type::WATER),
             SpiritAuthored, 52, 52);
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.partyCount[0] = 3;
    state.bench[0][0].hp = 10;
    state.bench[0][1].hp = 10;
    state.active[0].attackMask = 0; // no usable attack -> SWAP + WAIT
    BattleFlow::update(0);
    duelClearBuffer();
    renderBattle();

    // cell = 120/2 = 60: SWAP box at x=4, WAIT box at x=64.
    test.expectEq(duelAnyPixel(4, 61, 48, 61), 1, F("SWAP cell draws its label"));
    test.expectEq(duelAnyPixel(64, 121, 48, 61), 1, F("WAIT cell draws its label"));
    test.expectEq(duelAnyPixel(122, 127, 48, 61), 0, F("WAIT row stays inside 122px"));
}

// An exhausted player party fails real setup. The duel must terminate at entry
// as a loss through the normal Flow defeat recovery: no opponent action, no
// reward, and the world resumes. Drives the resident battleSession() so the real
// Flow path (not just the session) is exercised.
__attribute__((noinline)) void duelDeviceExhaustedEntryLoses(FxTest &test) {
    preparePlayer();
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) player.creatureHPs[slot] = 0;

    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(4, 1, false, 0);

    test.expectEq(battleSession().isActive(), 1, F("exhausted entry stays active"));
    test.expectEq(battleSession().awaitingPlayer(), 0, F("exhausted entry takes no input"));
    test.expectEq(battleSession().exitReady(), 1, F("exhausted entry is terminal"));

    // The terminal frame finishes the battle: defeat recovery returns to world.
    test.expectEq(BattleFlow::update(0), 1, F("the terminal frame finishes the flow"));
    test.expectEq(static_cast<uint32_t>(gameState.state),
                  static_cast<uint32_t>(GameState_t::WORLD),
                  F("defeat recovery returns to the world"));
}

// Render immediately after World->BATTLE, before the first Flow update closes
// the terminal. A drained active must not paint a species-0 sprite or a type-255
// badge; species 0 at a real level still draws (other tests cover that).
__attribute__((noinline)) void duelDeviceEmptyEntryRender(FxTest &test) {
    preparePlayer();
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) player.creatureHPs[slot] = 0;

    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(4, 1, false, 0);
    test.expectEq(battleSession().exitReady(), 1, F("exhausted entry is terminal"));

    // Render before any Flow update (the first BATTLE frame's scene draw).
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelAnyPixel(0, 47, 0, 47), 0,
                  F("empty foe slot leaves its sprite area black"));
    test.expectEq(duelAnyPixel(80, 127, 0, 47), 0,
                  F("empty player slot leaves its sprite area black"));
}

// The duel SWAP bench picker shares the pick row's convention: a BLACK strip
// whose selected row is a WHITE cell (dark text) with white text on the other
// row. Fails on the pre-fix inverted strip (white band, black selected row).
__attribute__((noinline)) void duelDevicePartyStripColors(FxTest &test) {
    preparePlayer();
    beginWildDuel(false, 0);
    configureMatchup(SpiritAuthored, SpiritAuthored, FireAuthored, SpiritAuthored, 52, 52);
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    // Two living bench members -> the SWAP cell is offered and both picker rows
    // cache a real creature name.
    state.partyCount[0] = 3;
    state.bench[0][0].id = player.party[1].id;
    state.bench[0][0].level = player.party[1].level;
    state.bench[0][0].hp = 10;
    state.bench[0][1].id = player.party[2].id;
    state.bench[0][1].level = player.party[2].level;
    state.bench[0][1].hp = 10;

    BattleFlow::update(0);              // choice entry -> pick row
    BattleFlow::update(MENU_NAV_RIGHT); // cursor -> SWAP cell (one attack + SWAP)
    BattleFlow::update(MENU_EDGE_A);    // SWAP -> the two-row bench picker
    duelClearBuffer();
    renderBattle();

    // x=100 is clear of the names (they start at x=4); x=2 proves the full width.
    test.expectEq(duelPixel(100, 50), 1, F("picker selected row is a white cell"));
    test.expectEq(duelPixel(2, 50), 1, F("picker selected cell spans the row width"));
    test.expectEq(duelPixel(100, 58), 0, F("picker strip stays black below the selection"));
    test.expectEq(duelPixel(2, 58), 0, F("unselected picker row stays on the black strip"));
}

// The wild action page (GATHER/ITEMS/ESCAPE) matches the same convention as
// the pick row: a BLACK strip with a WHITE selected cell. The three-row page
// narrows to the left column so the player sprite stays visible.
__attribute__((noinline)) void duelDeviceActionStripColors(FxTest &test) {
    preparePlayer();
    beginWildDuel(true, 1, false, 0); // species 0 pair present -> GATHER + ITEMS + ESCAPE rows (P05 foe rule)
    configureMatchup(SpiritAuthored, SpiritAuthored, FireAuthored, SpiritAuthored, 52, 52);

    BattleFlow::update(0);           // choice entry -> pick row
    BattleFlow::update(MENU_EDGE_B); // open the action page (cursor on GATHER)
    duelClearBuffer();
    renderBattle();

    test.expectEq(duelPixel(2, 42), 1, F("sel row white"));
    // Packet .14 repair trim: this ordinary (guided=false) selected
    // GATHER cell is uniformly white in the A-glyph box (no prompt);
    // the ordinary B absence is the x122..127 assert in GatherCue and
    // the ordinary Gather commit is duelDeviceGatherActionPage.
    test.expectEq(duelPixel(70, 42) && duelPixelCount(42, 46, 41, 46) == 30, 1,
                  F("selected cell spans"));
    test.expectEq(duelPixel(2, 50), 0, F("ITEMS black"));
    test.expectEq(duelPixel(2, 58), 0, F("ESCAPE black"));
}

// jp8.5.19: the ITEMS row opens the cached four-row Heal bag over the duel and
// the confirmed selection heals once through the real Flow.
__attribute__((noinline)) void duelDeviceItemPage(FxTest &test) {
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 0, 1);
    item::setBattleInventory(&player.inventory);
    beginWildDuel(false, 0); // non-gatherable -> ITEMS first on the B page
    configureMatchup(FireAuthored, FireAuthored, SpiritAuthored, SpiritAuthored,
                     100, 100);
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.active[0].maxHp = 30;
    state.active[0].hp = 20;

    BattleFlow::update(0);           // choice entry
    BattleFlow::update(MENU_EDGE_B); // action page (ITEMS first)
    FxReadCounter::resetFrame();
    test.expectEq(BattleFlow::update(MENU_EDGE_A), 0,
                  F("A opens the bag without an action"));
    test.expectEq(FxReadCounter::markUpdate(), 1,
                  F("bag-open reads are transition-only"));
    test.expectEq(item::inventoryCount(player.inventory,
                                       item::ItemKind::Consumable, 0),
                  static_cast<uint8_t>(1), F("opening the bag takes nothing"));
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelAnyPixel(17, 48, 8, 14), 1, F("the tonic row is drawn"));

    test.expectEq(BattleFlow::update(MENU_EDGE_A), 0,
                  F("A confirms the cached tonic"));
    test.expectEq(item::inventoryCount(player.inventory,
                                       item::ItemKind::Consumable, 0),
                  static_cast<uint8_t>(0), F("the tonic is taken once"));
    uint16_t frames = 0;
    while (!battleSession().isResultDwell() && frames < 400) {
        BattleFlow::update(0);
        ++frames;
    }
    test.expectEq(battleSession().isResultDwell(), 1, F("the item round reveals"));
    test.expectEq(state.active[0].hp, static_cast<uint8_t>(9),
                  F("the clamped heal lands before the committed hit"));
}

// Packet .14 guided sequence on one real Flow battle (compact expects
// for sketch flash; the fine page/row/intent matrix is host-proven in
// duel_menu_test). Packet P12 retired the guided B/A glyph draws with the
// gauge presentation, so the cue matrix now asserts the retained
// predicates (menu.cueB()/cueA()) and the absence of glyph pixels.
__attribute__((noinline)) void duelDeviceGuidedCueMatrix(FxTest &test) {
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    beginWildDuel(true, 1, true);
    configureMatchup(SpiritAuthored, SpiritAuthored, FireAuthored, SpiritAuthored, 52, 52);

    bool ok = BattleFlow::update(0) == 0;
    duelClearBuffer();
    renderBattle();
    ok = ok && modeState.battle.ui.menu.cueB() && !duelCueBShown();
    // Battle-frame reads: rendering the choice frame is raster only.
    FxReadCounter::resetFrame();
    duelClearBuffer();
    renderBattle();
    ok = ok && FxReadCounter::count() == 0 && FxReadCounter::renderExact(0);
    BattleFlow::update(0); // held/no-edge frame never advances
    duelClearBuffer();
    renderBattle();
    test.expectEq(ok && modeState.battle.ui.menu.cueB() && !duelCueBShown(), 1,
                  F("choice B predicate, no glyph"));

    FxReadCounter::resetFrame();
    ok = BattleFlow::update(MENU_EDGE_B) == 0 && FxReadCounter::markUpdate();
    duelClearBuffer();
    renderBattle();
    ok = ok && modeState.battle.ui.menu.cueA() && !duelCueAShown() &&
         !duelCueBShown() &&
         FxReadCounter::count() == 0 && FxReadCounter::renderExact(0);

    // The A predicate follows only the GATHER row through cycling (incl.
    // wraps); no glyph is drawn on any row.
    BattleFlow::update(MENU_NAV_DOWN);
    duelClearBuffer();
    renderBattle();
    ok = ok && !modeState.battle.ui.menu.cueA() && !duelCueAShown();
    BattleFlow::update(MENU_NAV_DOWN); // ITEMS -> ESCAPE (rendered after wrap below)
    BattleFlow::update(MENU_NAV_DOWN); // wraps to GATHER
    duelClearBuffer();
    renderBattle();
    ok = ok && modeState.battle.ui.menu.cueA() && !duelCueAShown();
    BattleFlow::update(MENU_NAV_UP); // wraps to ESCAPE
    duelClearBuffer();
    renderBattle();
    ok = ok && !modeState.battle.ui.menu.cueA() && !duelCueAShown();

    BattleFlow::update(MENU_NAV_UP); // ESCAPE -> ITEMS
    ok = BattleFlow::update(MENU_EDGE_A) == 0;
    duelClearBuffer();
    renderBattle();
    ok = ok && duelPixelCount(42, 46, 41, 46) == 0 && !duelCueBShown() &&
         !modeState.battle.ui.menu.cueA();
    BattleFlow::update(MENU_EDGE_B); // bag -> action (ITEMS row)
    duelClearBuffer();
    renderBattle();
    ok = ok && !duelCueAShown();
    BattleFlow::update(MENU_EDGE_B); // action -> pick (back)
    duelClearBuffer();
    renderBattle();
    ok = ok && modeState.battle.ui.menu.cueB() && !duelCueBShown();
    test.expectEq(ok, 1, F("pages"));

    // Attack stays legal; feedback hides every cue, choice restores the
    // B predicate (still no glyph, packet P12).
    ok = BattleFlow::update(MENU_EDGE_A) == 0;
    ok = duelPump(true) && ok;
    duelClearBuffer();
    renderBattle();
    ok = ok && !duelCueBShown() && !duelAnyPixel(48, 77, 40, 46);
    ok = duelPump(false) && ok;
    duelClearBuffer();
    renderBattle();
    test.expectEq(ok && modeState.battle.ui.menu.cueB() && !duelCueBShown(), 1,
                  F("atk fb+B predicate"));
}

// Progress after a faint: a guided gather banks progress, the foe
// faints the lead and the bench promotes; the next choice page keeps
// the B predicate, guided intact, with no track fill or glyph (P12).
__attribute__((noinline)) void duelDeviceGuidedFaintProgress(FxTest &test) {
    preparePlayer();
    beginWildDuel(true, 1, true);
    // Fire lead (10 HP) vs water creature throwing spirit: the proven
    // 21-damage matchup from duelDeviceFeedback faints the lead.
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 10, 100);
    const uint8_t originalSlot = battleSession().state().activeSlot[0];

    bool ok = BattleFlow::update(0) == 0;
    BattleFlow::update(MENU_EDGE_B);
    duelClearBuffer();
    renderBattle();
    ok = ok && modeState.battle.ui.menu.cueA() && !duelCueAShown();
    BattleFlow::update(MENU_EDGE_A);
    ok = duelPump(true) && ok &&
         battleSession().state().gather.progress == 1 &&
         battleSession().state().feedback ==
             static_cast<uint8_t>(duel::Feedback::Gather) &&
         battleSession().state().activeSlot[0] != originalSlot &&
         battleSession().state().active[0].hp != 0;
    ok = duelPump(false) && ok &&
         battleSession().state().gather.progress == 1;
    duelClearBuffer();
    renderBattle();
    test.expectEq(ok && modeState.battle.ui.menu.cueB() && !duelCueBShown() &&
                      !duelAnyPixel(48, 79, 47, 47),
                  1, F("faint"));
}

// KO-blocked completion (repair): a tier-8 gather banks the final
// progress (need 8, level 1) but faints the lead the same round, so
// acquisition blocks and the reserve promotes. The next Choice sits
// at progress == need: no B pixel, no A pixel on the GATHER row, and
// the reserve's next Gather acquires. Bench HP is fixture-set so the
// reserve survives that final round (all other state is the preset's).
__attribute__((noinline)) void duelDeviceGuidedKoBlockedCompletion(FxTest &test) {
    preparePlayer();
    beginWildDuel(true, 8, true);
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 10, 100);
    battle::BattleState &st =
        const_cast<battle::BattleState &>(battleSession().state());
    st.bench[0][0].hp = 100;
    const uint8_t originalSlot = battleSession().state().activeSlot[0];

    bool ok = BattleFlow::update(0) == 0;
    duelClearBuffer();
    renderBattle();
    ok = ok && modeState.battle.ui.menu.cueB() && !duelCueBShown();
    BattleFlow::update(MENU_EDGE_B);
    duelClearBuffer();
    renderBattle();
    ok = ok && modeState.battle.ui.menu.cueA() && !duelCueAShown();
    BattleFlow::update(MENU_EDGE_A);
    ok = duelPump(true) && ok && battleSession().state().gather.progress == 8 &&
         battleSession().state().feedback ==
             static_cast<uint8_t>(duel::Feedback::Gather) &&
         battleSession().state().activeSlot[0] != originalSlot;
    test.expectEq(ok, 1, F("ko blk"));

    ok = duelPump(false) && ok && battleSession().state().gather.progress == 8;
    duelClearBuffer();
    renderBattle();
    ok = ok && !duelCueBShown() && !modeState.battle.ui.menu.cueB();
    BattleFlow::update(MENU_EDGE_B);
    duelClearBuffer();
    renderBattle();
    ok = ok && duelPixelCount(42, 46, 41, 46) == 30;
    ok = BattleFlow::update(MENU_EDGE_A) == 0 && ok && duelPump(true);
    test.expectEq(ok && battleSession().state().feedback ==
                            static_cast<uint8_t>(duel::Feedback::Gathered) &&
                      battleSession().result().outcome ==
                          battle::Outcome::Gathered,
                  1, F("ko done"));
}

// Design section 7.1 tier evidence on the real lesson foe (species 9,
// level 3, need 9) with the preset lead untouched: tier-2 rate 4
// completes in 3 gathers, tier-1 rate 2 in 5. Each round walks the
// B -> A -> progress -> B sequence through the real Flow edges.
__attribute__((noinline)) void duelDeviceLessonGathers(FxTest &test,
                                                       uint8_t tierRate,
                                                       uint8_t gathers) {
    preparePlayer();
    beginWildDuel(true, tierRate, true, 9, 3);
    for (uint8_t gather = 1; gather <= gathers; ++gather) {
        bool ok = duelPump(false);
        duelClearBuffer();
        renderBattle();
        ok = ok && modeState.battle.ui.menu.cueB() && !duelCueBShown() &&
             !duelAnyPixel(48, 79, 47, 47);
        test.expectEq(ok, 1, F("lesson B predicate"));
        ok = BattleFlow::update(MENU_EDGE_B) == 0;
        duelClearBuffer();
        renderBattle();
        ok = ok && modeState.battle.ui.menu.cueA() && !duelCueAShown();
        ok = BattleFlow::update(MENU_EDGE_A) == 0 && ok && duelPump(true);
        const uint16_t want =
            static_cast<uint16_t>(gather) * tierRate > 9
                ? 9
                : static_cast<uint16_t>(gather) * tierRate;
        ok = ok && battleSession().state().gather.progress == want;
        duelClearBuffer();
        renderBattle();
        ok = ok && !duelCueBShown();
        if (gather < gathers) {
            ok = ok && battleSession().state().feedback ==
                           static_cast<uint8_t>(duel::Feedback::Gather);
        } else {
            ok = ok && battleSession().state().feedback ==
                           static_cast<uint8_t>(duel::Feedback::Gathered) &&
                 battleSession().result().outcome == battle::Outcome::Gathered &&
                 battleSession().state().active[0].hp != 0;
        }
        test.expectEq(ok, 1, F("round"));
    }
}

// Packet P12 ordinary draw results on the real cart pair (species 9:
// item 2 at 75%): the hit footer names the lure and its new count, the
// miss footer keeps the in-progress caption with the foe reply figure,
// and a full stack refuses without spending the turn. Deterministic RNG
// seams: zero always hits, bound-1 always misses at these chances.
uint8_t duelHitRng(uint8_t) { return 0; }
uint8_t duelMissRng(uint8_t bound) { return bound == 0 ? 0 : static_cast<uint8_t>(bound - 1); }

__attribute__((noinline)) void duelDeviceDrawResults(FxTest &test) {
    // --- Hit: named lure + new count in the caption row -------------------
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    beginWildDuel(true, 0, false, 9, 3);
    battleSession().setRng({duelHitRng});
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 52, 52);
    BattleFlow::update(0); // choice entry (lesson flag set by the fixture)
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelAnyPixel(48, 77, 41, 46), 1,
                  F("retained GATHER cue after the lesson"));

    BattleFlow::update(MENU_EDGE_B);
    BattleFlow::update(MENU_EDGE_A); // committed GATHER, zero roll hits
    test.expectEq(duelPump(true), true, F("the hit round reveals"));
    test.expectEq(battleSession().state().feedback,
                  static_cast<uint8_t>(duel::Feedback::Gathered),
                  F("hit footer caption kind"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                  static_cast<uint8_t>(1), F("hit grants exactly one lure"));
    const duel::DrawLureResult &lure = duel::drawLureCache();
    test.expectEq(lure.itemId, static_cast<uint8_t>(2), F("cache names item 2"));
    test.expectEq(lure.count, static_cast<uint8_t>(1),
                  F("cache holds the post-grant count"));
    test.expectEq(lure.addr[0] != 0 && lure.addr[1] != 0 && lure.width[1] != 0,
                  true, F("cache holds both name parts"));

    duelClearBuffer();
    renderBattle();
    const uint8_t w0 = lure.width[0];
    const uint8_t w1 = lure.width[1];
    test.expectEq(duelAnyPixel(42, static_cast<uint8_t>(41 + w0), 48, 55), 1,
                  F("tier name part drawn in the caption row"));
    test.expectEq(duelAnyPixel(static_cast<uint8_t>(42 + w0),
                                static_cast<uint8_t>(41 + w0 + w1), 48, 55),
                  1, F("type name part drawn in the caption row"));
    test.expectEq(duelAnyPixel(static_cast<uint8_t>(42 + w0 + w1), 127, 48, 55),
                  1, F("lure count drawn after the name"));
    test.expectEq(duelAnyPixel(42, 65, 56, 63), 0,
                  F("no zero damage figure on a gather round"));
    test.expectEq(battleSession().state().damage[0] > 0, true,
                  F("the foe reply dealt damage"));

    bool sawHitPages = false;
    for (uint16_t frame = 0; frame < 600; ++frame) {
        if (dialogMenu.peek() && dialogMenu.dialogCount == 2) sawHitPages = true;
        if (battleSession().awaitingPlayer() &&
            modeState.battle.ui.menu.duelCursor() >= 0 && !dialogMenu.peek())
            break;
        BattleFlow::update(dialogMenu.peek() ? MENU_EDGE_A : 0);
    }
    test.expectEq(sawHitPages, true, F("draw_hit queues its two pages"));
    test.expectEq(duelPump(false), true, F("choice returns after the ack"));

    // --- Miss: caption kept, cache invalid, retry page --------------------
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    beginWildDuel(true, 0, false, 9, 3);
    battleSession().setRng({duelMissRng});
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 52, 52);
    BattleFlow::update(0);
    BattleFlow::update(MENU_EDGE_B);
    BattleFlow::update(MENU_EDGE_A); // committed GATHER, bound-1 misses
    test.expectEq(duelPump(true), true, F("the miss round reveals"));
    test.expectEq(battleSession().state().feedback,
                  static_cast<uint8_t>(duel::Feedback::Gather),
                  F("miss keeps the gather caption"));
    test.expectEq(duel::drawLureCache().itemId, static_cast<uint8_t>(255),
                  F("miss invalidates the lure cache"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                  static_cast<uint8_t>(0), F("miss grants nothing"));
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelAnyPixel(42, 76, 48, 55), 1,
                  F("miss caption drawn in the footer"));
    test.expectEq(battleSession().state().damage[0] > 0, true,
                  F("the foe reply lands after the miss"));

    bool sawMissPage = false;
    for (uint16_t frame = 0; frame < 400 && !sawMissPage; ++frame) {
        BattleFlow::update(dialogMenu.peek() ? MENU_EDGE_A : 0);
        if (dialogMenu.peek() && dialogMenu.dialogCount == 1) sawMissPage = true;
    }
    test.expectEq(sawMissPage, true, F("draw_miss queues its retry page"));
    test.expectEq(duelPump(false), true, F("choice returns after the miss ack"));

    // --- Full stack: refusal page, no turn, no stale name -----------------
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 2, 99);
    beginWildDuel(true, 0, false, 9, 3);
    battleSession().setRng({duelHitRng});
    BattleFlow::update(0);
    BattleFlow::update(MENU_EDGE_B);
    BattleFlow::update(MENU_EDGE_A); // GATHER refused: stack full
    test.expectEq(battleSession().state().round, static_cast<uint8_t>(1),
                  F("full refusal spends no turn"));
    test.expectEq(dialogMenu.peek() && dialogMenu.dialogCount == 1, true,
                  F("draw_full queues its refusal page"));
    test.expectEq(duel::drawLureCache().itemId, static_cast<uint8_t>(255),
                  F("full refusal caches no lure"));
    BattleFlow::update(MENU_EDGE_A); // ack the refusal page
    test.expectEq(dialogMenu.peek(), false, F("draw_full page acked"));
    test.expectEq(battleSession().state().round, static_cast<uint8_t>(1),
                  F("draw_full ack spends no turn"));
    test.expectEq(battleSession().awaitingPlayer(), true,
                  F("full refusal returns to choice"));
}

// Capture-progress track (CreatureGathererFX-jp8.11.32, retired by packet
// P12): the gauge fill is gone on every side, so a stale progress byte --
// ordinary, guided, trainer or fresh -- never lights the y47 row below the
// GATHER cue, and the y48 pick row stays clear. The DuelView width
// predicate itself stays host-contracted in duel_view_contract_test.
__attribute__((noinline)) void duelDeviceGatherTrack(FxTest &test) {
    duelPrep(SpiritAuthored, SpiritAuthored, static_cast<uint8_t>(Type::WATER),
             SpiritAuthored, 52, 52);
    battle::BattleState &ordinary =
        const_cast<battle::BattleState &>(battleSession().state());
    ordinary.gather.need = 8;
    ordinary.gather.progress = 4; // render-only stale byte: banks none in play
    BattleFlow::update(0);
    duelClearBuffer();
    renderBattle();
    // Tail only: the centre type icon legitimately lights y47 at x48..65
    // on a non-cue centre; a track fill would extend to x79.
    test.expectEq(duelAnyPixel(68, 79, 47, 47), 0,
                  F("an ordinary wild shows no capture track"));

    beginWildDuel(true, 0); // gatherable wild, need 8 at level 1
    battle::BattleState &gatherable =
        const_cast<battle::BattleState &>(battleSession().state());
    gatherable.active[0].id = 255; // render-only: clear player sprite ink at y47
    gatherable.active[0].level = 0; // and the player badge frame at y47
    gatherable.gather.need = 8; // render-only: entry's draw pair aliased need to chance 0
    gatherable.gather.progress = 4;
    BattleFlow::update(0);
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelAnyPixel(48, 79, 47, 47), 0,
                  F("an ordinary gatherable shows no stale track"));
    test.expectEq(duelAnyPixel(48, 77, 41, 46), 1,
                  F("the retained GATHER cue stays drawn"));
    test.expectEq(duelPixel(5, 49), 1, F("the selected pick cell stays drawn"));

    gatherable.guided = 1; // render-only: guided fill retired with the gauge
    gatherable.gather.progress = 8;
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelAnyPixel(48, 79, 47, 47), 0,
                  F("a guided wild shows no track fill"));

    gatherable.trainer = 1; // render-only: trainers never own the track
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelAnyPixel(68, 79, 47, 47), 0,
                  F("a gatherable trainer shows no capture track"));

    gatherable.trainer = 0;
    gatherable.gather.progress = 0; // a fresh capture has no fill
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelAnyPixel(48, 79, 47, 47), 0,
                  F("a fresh capture shows no capture track"));
}


} // namespace duel_ui_test_detail

inline void test_duel_ui(FxTest &test) {
    using namespace duel_ui_test_detail;
    // duelDeviceGatherAcquisition relocated out: the guided Gathered
    // caption is covered by GuidedKoBlockedCompletion + LessonGathers
    // final legs (sketch flash headroom, P05).
    // Packet P08 split: the remaining blocks moved to test_duel_ui_part2
    // (test_duel_ui2.ino) after the battle-text reader pushed this sketch
    // past the flashable image; every block keeps its device oracle.
    duelDeviceFleeCaption(test);
    duelDeviceBadgeAndHp(test);
    duelDeviceDualBadges(test);
    duelDeviceKoPips(test);
    duelDeviceWaitRow(test);
    duelDeviceThreeDigitHp(test);
    duelDevicePickRowGeometry(test);
    duelDeviceGatherCue(test);
    duelDeviceTargetReaction(test);
    duelDeviceHpDrain(test);
}

inline void test_duel_ui_part2(FxTest &test) {
    using namespace duel_ui_test_detail;
    duelDeviceGatherActionPage(test);
    duelDevicePartyStripColors(test);
    duelDeviceActionStripColors(test);
    duelDeviceItemPage(test);
    duelDeviceGuidedCueMatrix(test);
    duelDeviceGuidedFaintProgress(test);
    duelDeviceGuidedKoBlockedCompletion(test);
    duelDeviceLessonGathers(test, 4, 3); // tier 2 (rate 1<<2): three gathers
    duelDeviceLessonGathers(test, 2, 5); // tier 1 (rate 1<<1): five gathers
    duelDeviceFeedback(test);
    duelDeviceExhaustedEntryLoses(test);
    duelDeviceEmptyEntryRender(test);
    duelDeviceGatherTrack(test);
    duelDeviceDrawResults(test); // packet P12: named hit / miss / full frames
}

#endif // CGFX_DUEL_BATTLE
