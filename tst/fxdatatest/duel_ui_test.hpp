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
#include "src/engine/battle/BattlePanels.hpp"
#include "src/engine/battle/BattlePresets.hpp"
#include "src/engine/battle/BattleScene.hpp"
#include "src/engine/battle/BattleSession.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/game/Gamestate.hpp"
#include "src/engine/menu/MenuV2.hpp"
#include "src/item/Inventory.hpp"
#include "src/fxdata.h"
#include "src/lib/FxReadCounter.hpp"
#include "src/player/Player.hpp"

// Packet P08/P12/P11 adjacency: HUD fixtures mark the battle_open lesson
// already seen (flag_lesson set, so entry queues just the name), keeping these
// frame-exact HUD sequences on their pre-P08 pick-row timing. Entry-text
// and lesson behavior itself is proven by test_mode_state and
// test_duel_session.
extern uint16_t flag_gift;
extern uint16_t flag_lesson;

namespace duel_ui_test_detail {

bool enterHudChoice() {
    if (BattleFlow::update(0)) return true;
    if (!dialogMenu.peek()) return false;
    BattleFlow::update(MENU_EDGE_A); // named encounter, lesson already seen
    return BattleFlow::update(0);
}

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
    setFlagById(gameState, flag_lesson); // only the encounter name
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
                              battleSession().result().kind);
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

__attribute__((noinline)) uint16_t duelPixelSignature(uint8_t x0, uint8_t x1,
                                                      uint8_t y0, uint8_t y1) {
    uint16_t signature = 0;
    for (uint8_t y = y0; y <= y1; ++y)
        for (uint8_t x = x0; x <= x1; ++x)
            signature = static_cast<uint16_t>(signature * 33u + duelPixel(x, y));
    return signature;
}

battle::BattleState &duelState() {
    return const_cast<battle::BattleState &>(battleSession().state());
}

// Match the displayed bytes to a known plate/label from the packed cart.
// Keep the oracle's scratch small on the AVR.
__attribute__((noinline)) bool stripAt(uint24_t address, uint16_t offset, uint8_t length) {
    uint8_t expected[16];
    for (uint8_t i = 0; i < length; i += 16) {
        FX::readDataBytes(address + i, expected, sizeof(expected));
        if (memcmp(expected, Arduboy2Base::sBuffer + offset + i, sizeof(expected))) return false;
    }
    return true;
}

bool markerIs(uint8_t frame) {
    return stripAt(duelPanels + 32u * frame, frame == 6 ? 304 : 688, 32);
}

bool lineIs(uint8_t row, uint8_t action, uint8_t amount, uint8_t side, bool lit) {
    return stripAt(duelLines + uint24_t(action) * 66560UL + uint24_t(amount) * 1024 +
                   row * 512u + side * 256u + lit * 128u, 768 + row * 128u, 128);
}

bool plateIs(uint8_t side, uint8_t hp, uint8_t maximum) {
    return stripAt(duelVital + uint24_t(side) * 1327104UL +
                   uint24_t(maximum) * 9216 + 64u * hp + 32, side ? 176 : 560, 32);
}

bool previewIs(uint16_t index, uint8_t page) {
    return stripAt(duelPanels + 256 + uint24_t(index) * 128, 128u * page, 128);
}

__attribute__((noinline)) bool showAt(uint8_t tick) {
    while (battleSession().duelResultTick() < tick) battleSession().advance();
    FxReadCounter::resetFrame();
    renderBattle();
    return battleSession().duelResultTick() == tick && !FxReadCounter::count();
}

bool resolve(MenuIntentKind kind, uint8_t index = 0) {
    uint16_t ticks = 0;
    duelClearBuffer();
    return battleSession().submitIntent({kind, index}) &&
           runToResult(battleSession(), ticks);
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


// Packet P11: the guided deposit timed flee is retired. A spent flee
// countdown never flees, even when the retired flag argument is passed;
// the round resolves None and the battle continues.
void duelDeviceFleeCaption(FxTest &test) {
    preparePlayer();
    beginWildDuel(true, 0, true);
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.gather.fleeTurns = 1;
    configureMatchup(FireAuthored, FireAuthored, FireAuthored, FireAuthored, 100, 100);

    test.expectEq(battleSession().submitIntent({MenuIntentKind::SelectMove, 0}), 1,
                  F("a wild attack submits"));
    uint16_t revealTicks = 0;
    test.expectEq(runToResult(battleSession(), revealTicks), 1, F("the round reveals"));
    test.expectEq(static_cast<uint32_t>(battleSession().result().outcome),
                  static_cast<uint32_t>(battle::Outcome::None),
                  F("a spent flee countdown does not flee"));
    test.expectEq(battleSession().state().over, 0,
                  F("the battle continues past the spent countdown"));
    test.expectEq(battleSession().state().gather.fleeTurns, 1,
                  F("the retired countdown byte is untouched"));
}

// The generated portraits carry badges, so use real species identities.
void duelDeviceBadgeAndHp(FxTest &test) {
    preparePlayer();
    beginWildDuel(false, 0);
    enterHudChoice();
    auto &s = duelState();
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelPixel(116, 36) && duelPixel(127, 47) &&
                  duelPixel(0, 36) && duelPixel(11, 47), true, F("badge frames"));
    test.expectEq(duelAnyPixel(49, 63, 0, 5) && duelAnyPixel(49, 63, 24, 29) &&
                  !duelAnyPixel(48, 79, 6, 6) && !duelAnyPixel(48, 79, 30, 30) &&
                  !duelAnyPixel(48, 79, 12, 12) && !duelAnyPixel(48, 79, 36, 36),
                  true, F("FOE and YOU stay above digits"));
    test.expectEq(plateIs(1, s.active[1].hp, s.active[1].maxHp) &&
                  plateIs(0, s.active[0].hp, s.active[0].maxHp) &&
                  duelPixelCount(50, 77, 14, 14) == 28 &&
                  duelPixelCount(50, 77, 38, 38) == 28, true, F("full HP plates"));
}

void duelDeviceThreeDigitHp(FxTest &test) {
    duelPrep(SpiritAuthored, SpiritAuthored, FireAuthored, SpiritAuthored, 143, 143);
    auto &s = duelState();
    s.partyCount[0] = s.partyCount[1] = 3;
    s.bench[1][0].hp = s.bench[1][1].hp = 10;
    enterHudChoice();
    duelClearBuffer();
    renderBattle();
    test.expectEq(plateIs(0, 143, 143) && plateIs(1, 143, 143) &&
                  duelAnyPixel(74, 77, 8, 12) && duelAnyPixel(74, 77, 32, 36),
                  true, F("three digits on both plates"));
    test.expectEq(duelPixelCount(68, 77, 1, 3) == 18 &&
                  duelPixelCount(68, 77, 25, 27) == 18 &&
                  duelPixel(68, 5) && duelPixel(68, 29), true, F("pips above digits"));
}

void duelDevicePickRowGeometry(FxTest &test) {
    duelPrep(SpiritAuthored, SpiritAuthored, FireAuthored, SpiritAuthored, 52, 52);
    auto &s = duelState();
    s.active[0].attackMask = 31;
    enterHudChoice();
    bool ok = true;
    for (uint8_t i = 0; i < 6; ++i) {
        duelClearBuffer();
        renderBattle();
        ok &= duelAnyPixel(2, 33, 49, 54) && duelAnyPixel(96, 125, 49, 54) &&
              markerIs(s.first) && !duelAnyPixel(122, 127, 56, 63);
        for (uint8_t c = 0; c < 6; ++c) {
            const uint8_t x = 4 + 20 * c;
            ok &= duelPixel(x, 56) == (i == c) && duelAnyPixel(x, x + 17, 56, 63) &&
                  !duelAnyPixel(x + 18, x + 19, 56, 63);
        }
        BattleFlow::update(MENU_NAV_RIGHT);
    }
    test.expectEq(ok && modeState.battle.ui.menu.duelCursor() == 0, true,
                  F("six choices, labels and two-pixel gaps"));
    s.first ^= 1;
    renderBattle();
    test.expectEq(markerIs(s.first), true, F("other actor leads"));
}

void duelDeviceGatherCue(FxTest &test) {
    preparePlayer();
    beginWildDuel(true, 0, false, 9, 3);
    auto &s = duelState();
    s.active[0].attackMask = 31;
    enterHudChoice();
    duelClearBuffer();
    renderBattle();
    test.expectEq(markerIs(6) && markerIs(s.first) && duelPixel(4, 56) &&
                  duelAnyPixel(104, 121, 56, 63), true, F("cue preserves choices and lead"));
    bool ok = true;
    for (uint8_t reason = 0; reason < 5; ++reason) {
        s.gatherable = reason != 0;
        s.trainer = reason == 1;
        s.drawn = reason == 2;
        s.gather.drawChance = reason == 3 ? 0 : 75;
        s.gather.drawItem = reason == 4 ? 255 : 2;
        duelClearBuffer();
        renderBattle();
        ok &= !duelAnyPixel(48, 79, 16, 23);
    }
    test.expectEq(ok, true, F("no false draw cue"));
}

// The B action page stays the selector: opening it and committing the first
// row issues the GATHER intent on an ordinary gatherable wild, rolling the
// resident draw pair once and showing the gathered caption on a hit.
__attribute__((noinline)) void duelDeviceGatherActionPage(FxTest &test) {
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    beginWildDuel(true, 0, false, 9, 3); // species 9: item 2 at 75%
    configureMatchup(SpiritAuthored, SpiritAuthored, FireAuthored, SpiritAuthored, 52, 52);

    test.expectEq(enterHudChoice(), 0, F("choice frame stays in battle"));
    test.expectEq(BattleFlow::update(MENU_EDGE_B), 0,
                  F("B opens the action page without resolving"));
    test.expectEq(BattleFlow::update(MENU_EDGE_A), 0,
                  F("A on the first action row commits gather"));
    test.expectEq(battleSession().isResultDwell(), 0,
                  F("the gather commit starts the concealed phase"));

    uint16_t frames = 0;
    while (!battleSession().isResultDwell() && frames < 400) {
        BattleFlow::update(0);
        ++frames;
    }
    test.expectEq(battleSession().isResultDwell(), 1, F("the gather round reveals"));
    test.expectEq(battleSession().state().feedback,
                  static_cast<uint8_t>(duel::Feedback::Gathered),
                  F("the reveal is a gathered round, not an attack"));
    test.expectEq(battleSession().state().drawn, 1,
                  F("the accepted gather grants one lure"));
}

// Each row identifies one attacker and the HP lost by its actual target.
void duelDeviceFeedback(FxTest &test) {
    duelPrep(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
             SpiritAuthored, 100, 100);
    auto &s = duelState();
    s.first = 0;
    test.expectEq(resolve(MenuIntentKind::SelectMove) && s.damage[1] == 1 &&
                  s.damage[0] == 21 && showAt(0) && markerIs(2) &&
                  lineIs(0, 3, 1, 0, true) && lineIs(1, 0, 64, 1, false) &&
                  showAt(16) && markerIs(3) && lineIs(0, 3, 1, 0, false) &&
                  lineIs(1, 0, 21, 1, true) && showAt(32) &&
                  lineIs(1, 0, 21, 1, false), true, F("ordered move rows and amounts"));
}

__attribute__((noinline)) bool actorIs(uint8_t side, uint8_t id, uint8_t recoil) {
    const uint16_t frame = 256u * recoil + 2u * id + !side;
    const uint24_t base = duelActors + uint24_t(frame) * 288;
    for (uint8_t p = 0; p < 6; ++p)
        if (!stripAt(base + 48u * p, 128u * p + (side ? 0 : 80), 48)) return false;
    return true;
}

// Advance a real session. Consecutive frames share the display buffer to
// catch trails when a shifted actor settles or a reserve enters.
__attribute__((noinline)) void duelDeviceTargetReaction(FxTest &test) {
    duelPrep(FireAuthored, FireAuthored, SpiritAuthored, SpiritAuthored, 20, 20);
    auto &s = duelState();
    s.active[0].hp = s.active[1].hp = 10;
    test.expectEq(resolve(MenuIntentKind::Escape) && showAt(0) &&
                  !(s.damage[0] | s.damage[1]) && actorIs(0, 0, 0) && actorIs(1, 4, 0) &&
                  plateIs(0, 10, 20) && plateIs(1, 10, 20) && showAt(4) &&
                  actorIs(0, 0, 0) && actorIs(1, 4, 0), true, F("escape stays still"));

    duelPrep(FireAuthored, FireAuthored, SpiritAuthored, SpiritAuthored, 100, 100);
    auto &wait = duelState();
    wait.first = 1;
    wait.active[0].attackMask = 0;
    test.expectEq(resolve(MenuIntentKind::Pass) && wait.damage[0] == 21 &&
                  !wait.damage[1] && showAt(0) && actorIs(0, 0, 2) && actorIs(1, 4, 0) &&
                  showAt(2) && actorIs(0, 0, 1) && actorIs(1, 4, 0) &&
                  showAt(4) && actorIs(0, 0, 0) && actorIs(1, 4, 0),
                  true, F("WAIT: heavy hit 2/1/0"));

    // A 2/65 lead drops to zero. The old maximum, art and selected slot
    // remain visible until the replacement appears on tick 48.
    duelPrep(FireAuthored, FireAuthored, SpiritAuthored, SpiritAuthored, 65, 100);
    auto &ko = duelState();
    ko.active[0].hp = 2;
    ko.first = 0;
    ko.bench[0][0].hp = ko.bench[0][0].maxHp = 70;
    test.expectEq(resolve(MenuIntentKind::Pass) && ko.activeSlot[0] == 1 &&
                  ko.damage[0] == 2 && showAt(16) && actorIs(0, 0, 1) &&
                  plateIs(0, 2, 65) && showAt(24) && plateIs(0, 1, 65) &&
                  showAt(32) && markerIs(3) && lineIs(1, 0, 2, 1, false) &&
                  showAt(47) && plateIs(0, 0, 65) && actorIs(0, 0, 0) &&
                  duelPixel(68, 29) && !duelPixel(68, 26) && !duelPixel(72, 29) &&
                  showAt(48) && markerIs(7) && previewIs(131, 7) &&
                  actorIs(0, 3, 0) && plateIs(0, 70, 70) &&
                  duelPixel(72, 29) && !duelPixel(68, 29), true, F("old KO plate through 47"));

    for (uint8_t first = 0; first < 2; ++first) {
        duelPrep(SpiritAuthored, SpiritAuthored, SpiritAuthored, SpiritAuthored, 65, 70);
        auto &end = duelState();
        end.active[0].hp = end.active[1].hp = 2;
        end.partyCount[0] = 1;
        end.first = first;
        test.expectEq(resolve(MenuIntentKind::SelectMove) && end.over &&
                      !end.damage[first] && end.damage[first ^ 1] == 2 &&
                      showAt(0) && lineIs(1, 0, 0, first ^ 1, false) &&
                      actorIs(first, end.hit[first].id, 0) && showAt(16) &&
                      plateIs(first ^ 1, 0, first ? 65 : 70) &&
                      showAt(32) && markerIs(first ? 5 : 4) &&
                      showAt(67) && plateIs(first, 2, first ? 70 : 65),
                      true, F("KO cancels reply and preserves winner"));
        battleSession().advance();
        test.expectEq(battleSession().exitReady() && battleSession().duelResultTick() == 67,
                      true, F("terminal holds final frame"));
    }

    for (uint8_t first = 0; first < 2; ++first) {
        duelPrep(FireAuthored, FireAuthored, SpiritAuthored, SpiritAuthored, 65, 100);
        auto &sw = duelState();
        sw.first = first;
        sw.bench[0][0].hp = sw.bench[0][0].maxHp = 50;
        sw.bench[0][0].duelTypes = duelPairFromAuthored(Type::WATER);
        const uint8_t exposed = first ? 0 : 3;
        test.expectEq(resolve(MenuIntentKind::SelectParty, 1) &&
                      sw.hit[0].id == exposed && sw.damage[0] == (first ? 9 : 3) &&
                      showAt(0) && actorIs(0, exposed, first ? 2 : 0) &&
                      previewIs(first ? 515 : 771, 6 + first) && showAt(15) && actorIs(0, exposed, 0) &&
                      showAt(16) && actorIs(0, 3, first ? 0 : 1) && plateIs(0, 50, 50) &&
                      showAt(32) && plateIs(0, first ? 50 : 47, 50) &&
                      plateIs(1, 100, 100) && sw.bench[0][0].hp == (first ? 56 : 65),
                      true, F("switch exposes exactly one partner"));
    }
}

__attribute__((noinline)) void duelDeviceHpDrain(FxTest &test) {
    for (uint8_t first = 0; first < 2; ++first) {
        duelPrep(SpiritAuthored, SpiritAuthored, SpiritAuthored, SpiritAuthored, 100, 100);
        auto &s = duelState();
        s.first = first;
        const uint8_t second = first ^ 1;
        bool ok = resolve(MenuIntentKind::SelectMove) && s.active[0].hp == 94 &&
                  s.active[1].hp == 94 && showAt(0) &&
                  actorIs(first, s.hit[first].id, 0) && actorIs(second, s.hit[second].id, 1) &&
                  plateIs(0, 100, 100) && plateIs(1, 100, 100) && showAt(4) &&
                  actorIs(second, s.hit[second].id, 0) && showAt(8) &&
                  plateIs(second, 97, 100) && plateIs(first, 100, 100) && showAt(16) &&
                  plateIs(second, 94, 100) && plateIs(first, 100, 100) &&
                  actorIs(first, s.hit[first].id, 1) && actorIs(second, s.hit[second].id, 0) &&
                  showAt(20) && actorIs(first, s.hit[first].id, 0) && showAt(24) &&
                  plateIs(first, 97, 100) && plateIs(second, 94, 100) &&
                  showAt(32) && plateIs(first, 94, 100) && showAt(67) &&
                  plateIs(0, 94, 100) && plateIs(1, 94, 100);
        battleSession().advance();
        test.expectEq(ok && battleSession().awaitingPlayer() &&
                      battleSession().duelResultTick() == 255, true, F("separate 16-tick drains"));
    }

    duelPrep(SpiritAuthored, SpiritAuthored, SpiritAuthored, SpiritAuthored, 100, 100);
    duelState().active[0].hp = duelState().active[1].hp = 7;
    test.expectEq(resolve(MenuIntentKind::SelectMove) && showAt(32) &&
                  duelPixelCount(50, 77, 38, 38) == 1 && duelPixelCount(50, 77, 14, 14) == 1,
                  true, F("one HP keeps a pixel"));

    duelPrep(FireAuthored, FireAuthored, SpiritAuthored, SpiritAuthored, 30, 100);
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 0, 1);
    item::setBattleInventory(&player.inventory);
    duelState().active[0].hp = 20;
    duelState().first = 1;
    test.expectEq(resolve(MenuIntentKind::SelectItem) && duelState().healed == 10 &&
                  duelState().active[0].hp == 9 && showAt(0) && plateIs(0, 20, 30) &&
                  lineIs(0, 6, 10, 0, true) && showAt(8) && plateIs(0, 25, 30) &&
                  showAt(16) && plateIs(0, 30, 30) && showAt(24) && plateIs(0, 20, 30) &&
                  showAt(32) && plateIs(0, 9, 30) && plateIs(1, 100, 100),
                  true, F("effective heal before incoming damage"));

    preparePlayer();
    player.party[0].duelTypes = duelPairFromAuthored(Type::FIRE);
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    beginWildDuel(true, 0, false, 9, 3);
    configureMatchup(FireAuthored, FireAuthored, SpiritAuthored, SpiritAuthored, 100, 100);
    test.expectEq(resolve(MenuIntentKind::Gather) && duelState().drawn &&
                  showAt(0) && plateIs(0, 100, 100) && actorIs(0, 0, 0) &&
                  showAt(16) && plateIs(0, 100, 100) && actorIs(0, 0, 2) &&
                  actorIs(1, 9, 0) && showAt(24) && plateIs(0, 90, 100) &&
                  showAt(32) && plateIs(0, 79, 100) && plateIs(1, 100, 100),
                  true, F("draw before foe response"));
}

void duelDeviceDualBadges(FxTest &test) {
    preparePlayer();
    player.party[0].loadSpecies(2, 24); // Water and Plant
    player.creatureHPs[0] = player.party[0].hp;
    beginWildDuel(false, 0);
    enterHudChoice();
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelPixelCount(104, 127, 36, 36) == 24 && actorIs(0, 2, 0),
                  true, F("dual portrait keeps both badges"));
    duelState().active[0].id = 0;
    renderBattle();
    test.expectEq(duelPixelCount(104, 115, 36, 36) < 12 && actorIs(0, 0, 0),
                  true, F("single portrait clears second badge"));
}

void duelDeviceKoPips(FxTest &test) {
    duelPrep(SpiritAuthored, SpiritAuthored, FireAuthored, SpiritAuthored, 52, 52);
    duelState().bench[0][0].hp = 0;
    enterHudChoice();
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelPixel(68, 25) && duelPixel(68, 29) &&
                  !duelPixel(72, 25) && duelPixel(76, 25), true, F("healthy and fainted pips"));
}

void duelDeviceWaitRow(FxTest &test) {
    duelPrep(SpiritAuthored, SpiritAuthored, FireAuthored, SpiritAuthored, 52, 52);
    duelState().active[0].attackMask = 0;
    enterHudChoice();
    duelClearBuffer();
    renderBattle();
    bool ok = duelPixel(4, 56) && duelAnyPixel(64, 121, 56, 63) &&
              !duelAnyPixel(122, 127, 56, 63);
    BattleFlow::update(MENU_NAV_RIGHT);
    renderBattle();
    test.expectEq(ok && !duelPixel(4, 56) && duelPixel(64, 56) &&
                  duelAnyPixel(4, 61, 56, 63), true, F("SWAP and WAIT selectable"));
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

// The preview follows the highlighted reserve only while the lead is faster.
__attribute__((noinline)) void duelDevicePartyStripColors(FxTest &test) {
    for (uint8_t first = 0; first < 2; ++first) {
        duelPrep(SpiritAuthored, SpiritAuthored, FireAuthored, SpiritAuthored, 52, 52);
        duelState().first = first;
        enterHudChoice();
        BattleFlow::update(MENU_NAV_RIGHT);
        FxReadCounter::resetFrame();
        BattleFlow::update(MENU_EDGE_A);
        duelClearBuffer();
        renderBattle();
        bool ok = previewIs(first ? 0 : 3, 5) && duelPixel(0, 50) && duelPixel(127, 50) &&
                  !duelPixel(0, 58) && !duelPixel(127, 58) &&
                  duelAnyPixel(73, 100, 49, 53) && duelAnyPixel(73, 100, 57, 61);
        BattleFlow::update(MENU_NAV_DOWN);
        renderBattle();
        ok &= previewIs(first ? 0 : 6, 5) && !duelPixel(0, 50) && duelPixel(127, 58) &&
              FxReadCounter::count() == 0;
        BattleFlow::update(MENU_EDGE_B);
        test.expectEq(ok && modeState.battle.ui.menu.duelCursor() == 1 &&
                      battleSession().awaitingPlayer(), true, F("switch risk, HP and cancel"));
    }
}

bool selectedAction(uint8_t row) {
    const uint8_t top = 40 + row * 8;
    return duelPixel(0, top) && duelPixel(127, top + 7);
}

__attribute__((noinline)) void duelDeviceActionStripColors(FxTest &test) {
    preparePlayer();
    beginWildDuel(true, 1, false, 0);
    enterHudChoice();
    BattleFlow::update(MENU_EDGE_B);
    bool ok = true;
    for (uint8_t row = 0; row < 3; ++row) {
        duelClearBuffer();
        renderBattle();
        for (uint8_t i = 0; i < 3; ++i)
            ok &= selectedAction(i) == (i == row);
        ok &= stripAt(duelActions + (6 + row) * 384u, 640, 128);
        BattleFlow::update(MENU_NAV_DOWN);
    }
    test.expectEq(ok && battleSession().awaitingPlayer(), true, F("full-width action pages"));
}

// jp8.5.19: the ITEMS row opens the Heal bag over the duel and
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

    enterHudChoice();           // choice entry
    BattleFlow::update(MENU_EDGE_B); // action page (ITEMS first)
    FxReadCounter::resetFrame();
    test.expectEq(BattleFlow::update(MENU_EDGE_A), 0,
                  F("A opens the bag without an action"));
    test.expectEq(FxReadCounter::markUpdate() && !FxReadCounter::count(), 1,
                  F("bag opens without metadata"));
    test.expectEq(item::inventoryCount(player.inventory,
                                       item::ItemKind::Consumable, 0),
                  static_cast<uint8_t>(1), F("opening the bag takes nothing"));
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelAnyPixel(3, 52, 18, 24) && duelAnyPixel(65, 72, 19, 23) &&
                  duelAnyPixel(18, 25, 47, 51) && duelAnyPixel(42, 49, 47, 51) &&
                  duelAnyPixel(85, 92, 47, 51) && !FxReadCounter::count(), 1,
                  F("tonic count and effective heal preview"));
    const uint16_t precommitPickerCount = duelPixelSignature(65, 75, 19, 24);

    test.expectEq(BattleFlow::update(MENU_EDGE_A), 0,
                  F("A confirms the cached tonic"));
    test.expectEq(item::inventoryCount(player.inventory,
                                       item::ItemKind::Consumable, 0),
                  static_cast<uint8_t>(0), F("the tonic is taken once"));
    duelClearBuffer();
    renderBattle();
    const uint16_t pickerCount = duelPixelSignature(65, 75, 19, 24);
    const bool acceptedCountStayedVisible = pickerCount == precommitPickerCount;
    BattleFlow::update(0);
    duelClearBuffer();
    renderBattle();
    test.expectEq(acceptedCountStayedVisible &&
                  pickerCount == duelPixelSignature(65, 75, 19, 24) &&
                  player.inventory.consumables[0] == 0 && !battleSession().isResultDwell(),
                  true, F("picker count stays frozen through concealment"));
    uint16_t frames = 0;
    while (!battleSession().isResultDwell() && frames < 400) {
        BattleFlow::update(0);
        ++frames;
    }
    test.expectEq(battleSession().isResultDwell(), 1, F("the item round reveals"));
    test.expectEq(state.active[0].hp, static_cast<uint8_t>(9),
                  F("the clamped heal lands before the committed hit"));
}

// A retired lesson flag must not replace normal controls. Check both
// directions around the action page, the empty bag and a full-HP refusal.
__attribute__((noinline)) void duelDeviceGuidedCueMatrix(FxTest &test) {
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    beginWildDuel(true, 1, true, 9, 3);
    configureMatchup(SpiritAuthored, SpiritAuthored, FireAuthored, SpiritAuthored, 52, 52);
    enterHudChoice();
    FxReadCounter::resetFrame();
    duelClearBuffer();
    renderBattle();
    bool ok = !modeState.battle.ui.menu.cueB() && markerIs(6) &&
              duelAnyPixel(96, 125, 49, 54) && !FxReadCounter::count();
    BattleFlow::update(0);
    BattleFlow::update(MENU_EDGE_B);
    renderBattle();
    ok &= !modeState.battle.ui.menu.cueA() && selectedAction(0);
    BattleFlow::update(MENU_NAV_UP);
    renderBattle();
    ok &= selectedAction(2);
    BattleFlow::update(MENU_NAV_UP);
    BattleFlow::update(MENU_EDGE_A);
    renderBattle();
    ok &= duelAnyPixel(24, 104, 24, 29) && duelAnyPixel(34, 93, 34, 39) &&
          duelAnyPixel(3, 121, 56, 61) && !FxReadCounter::count();
    BattleFlow::update(MENU_EDGE_A);
    BattleFlow::update(MENU_EDGE_B);
    renderBattle();
    test.expectEq(ok && selectedAction(1) && battleSession().awaitingPlayer(), true,
                  F("empty bag backs to Items without a turn"));
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 0, 1);
    BattleFlow::update(MENU_EDGE_A);
    BattleFlow::update(MENU_EDGE_A);
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelAnyPixel(46, 80, 46, 51) && duelAnyPixel(41, 85, 56, 61) &&
                  player.inventory.consumables[0] == 1 && battleSession().awaitingPlayer() &&
                  duelState().round == 1 && !FxReadCounter::count(), true,
                  F("full HP explains refusal and keeps item"));
    BattleFlow::update(MENU_EDGE_B);
    BattleFlow::update(MENU_EDGE_B);
    renderBattle();
    ok = !modeState.battle.ui.menu.cueB() && markerIs(6);
    BattleFlow::update(MENU_EDGE_A);
    ok &= duelPump(true);
    duelClearBuffer();
    renderBattle();
    ok &= !duelAnyPixel(48, 79, 16, 23) && markerIs(2);
    ok &= duelPump(false);
    duelClearBuffer();
    renderBattle();
    test.expectEq(ok && markerIs(6) && !modeState.battle.ui.menu.cueB(), true,
                  F("ordinary attack preserves draw availability"));
}

// Packet P12 ordinary draw results on the real cart pair (species 9:
// item 2 at 75%): one dialog names the lure and its new count, the
// miss footer keeps the in-progress caption with the foe reply figure,
// and a full stack refuses without spending the turn. Deterministic RNG
// seams: zero always hits, bound-1 always misses at these chances.
uint8_t duelHitRng(uint8_t) { return 0; }
uint8_t duelMissRng(uint8_t bound) { return bound == 0 ? 0 : static_cast<uint8_t>(bound - 1); }

__attribute__((noinline)) void duelDeviceDrawResults(FxTest &test) {
    // --- Hit: named lure and new count in dialogue -------------------
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    player.party[0].duelTypes = duelPairFromAuthored(Type::FIRE);
    beginWildDuel(true, 0, false, 9, 3);
    battleSession().setRng({duelHitRng});
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 52, 52);
    enterHudChoice(); // choice entry (lesson flag set by the fixture)
    duelClearBuffer();
    renderBattle();
    test.expectEq(markerIs(6), 1,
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
    duelClearBuffer();
    renderBattle();
    test.expectEq(lineIs(0, 8, 0, 0, true) && lineIs(1, 0, 64, 1, false), true,
                  F("Drew +1 and reply, no minus zero"));
    test.expectEq(battleSession().state().damage[0] > 0, true,
                  F("the foe reply dealt damage"));

    bool sawHitPages = false;
    for (uint16_t frame = 0; frame < 600; ++frame) {
        if (dialogMenu.peek()) {
            test.expectEq(sawHitPages, false, F("single notification"));
            sawHitPages = dialogMenu.dialogCount == 1 &&
                          dialogMenu.pageIndex[0] == BattlePanels::Hit + 2;
            dialogMenu.drawPopMenu();
            test.expectEq(duelAnyPixel(56, 58, 53, 57), 1, F("bag count"));
        }
        if (battleSession().awaitingPlayer() &&
            modeState.battle.ui.menu.duelCursor() >= 0 && !dialogMenu.peek())
            break;
        BattleFlow::update(dialogMenu.peek() ? MENU_EDGE_A : 0);
    }
    test.expectEq(sawHitPages, true, F("one named hit page"));
    test.expectEq(duelPump(false), true, F("choice returns after the ack"));
    duelClearBuffer();
    renderBattle();
    test.expectEq(duelAnyPixel(48, 79, 16, 23), false, F("spent cue removed"));
    BattleFlow::update(MENU_EDGE_B);
    renderBattle();
    test.expectEq(stripAt(duelActions + 4u * 384, 640, 128), true, F("Items replaces Gather"));

    // --- Miss: caption kept, cache invalid, retry page --------------------
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    player.party[0].duelTypes = duelPairFromAuthored(Type::FIRE);
    beginWildDuel(true, 0, false, 9, 3);
    battleSession().setRng({duelMissRng});
    configureMatchup(FireAuthored, FireAuthored, static_cast<uint8_t>(Type::WATER),
                     SpiritAuthored, 52, 52);
    enterHudChoice();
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
    test.expectEq(lineIs(0, 7, 0, 0, true) && lineIs(1, 0, 64, 1, false), true,
                  F("miss caption and reply"));
    test.expectEq(battleSession().state().damage[0] > 0, true,
                  F("the foe reply lands after the miss"));

    bool sawMissPage = false;
    for (uint16_t frame = 0; frame < 400 && !sawMissPage; ++frame) {
        BattleFlow::update(dialogMenu.peek() ? MENU_EDGE_A : 0);
        if (dialogMenu.peek() && dialogMenu.dialogCount == 1) sawMissPage = true;
    }
    test.expectEq(sawMissPage, true, F("draw_miss queues its retry page"));
    test.expectEq(duelPump(false), true, F("choice returns after the miss ack"));
    duelClearBuffer();
    renderBattle();
    test.expectEq(markerIs(6), true, F("miss keeps draw cue"));

    // --- Full stack: refusal page, no turn, no stale name -----------------
    preparePlayer();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 2, 99);
    player.party[0].duelTypes = duelPairFromAuthored(Type::FIRE);
    beginWildDuel(true, 0, false, 9, 3);
    battleSession().setRng({duelHitRng});
    enterHudChoice();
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

// The obsolete capture track cannot cover the first-mover strip, even
// with stale progress bytes. The draw cue has its own row.
void duelDeviceGatherTrack(FxTest &test) {
    preparePlayer();
    beginWildDuel(true, 0, false, 9, 3);
    enterHudChoice();
    auto &s = duelState();
    bool ok = true;
    for (uint8_t i = 0; i < 4; ++i) {
        s.guided = i == 1;
        s.trainer = i == 2;
        s.gather.progress = i == 3 ? 0 : 4;
        s.gather.need = 8;
        duelClearBuffer();
        renderBattle();
        ok &= markerIs(s.first) && markerIs(6) == (i != 2) && duelPixel(4, 56);
    }
    test.expectEq(ok, true, F("no stale gauge over lead or choice"));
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
    duelDeviceFeedback(test);
    duelDeviceExhaustedEntryLoses(test);
    duelDeviceEmptyEntryRender(test);
    duelDeviceGatherTrack(test);
    duelDeviceDrawResults(test); // packet P12: named hit / miss / full frames
}

#endif // CGFX_DUEL_BATTLE
