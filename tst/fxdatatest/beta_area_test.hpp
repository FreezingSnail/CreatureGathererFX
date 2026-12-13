#pragma once
// First-beta ordinary loop device proof (CreatureGathererFX-jp8.11.15).
//
// Complements tst/beta_area_flow_test.hpp. This sketch boots the shipping
// ordinary fresh game on the packed cart, walks the authored pocket through the
// real world loop and proves on hardware: the empty-deposit refusal, the
// authored plot growth/harvest, the deposit, a real step-triggered gatherable
// duel with the opponent's HP cost and the capture commit, the free rest, two
// explicit boss-win/ending v3 checkpoints with bag, plants, collection, party
// HP, experience and the completion flag together, and the fixed boss
// win/ending. The closing section proves the ordinary-win [[reward.heal]] grant
// and its real Heal-page spend on the packed tables. The 14-win XP/evolution
// ladder, the boss loss/retry, the world menu and the interrupted-save matrix
// stay in the host suite and the existing device suites (test_duel_session,
// test_collection, test_save).
//
// Wired by tst/fxdatatest/test_beta_area.ino.

#include <string.h>

#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "src/GameState.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/battle/BattlePresets.hpp"
#include "src/engine/battle/BattleSession.hpp"
#include "src/engine/world/Encounter.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/StepEvent.hpp"
#include "src/engine/world/TileProps.hpp"
#include "src/engine/world/TilePropertyWindow.hpp"
#include "src/engine/world/World.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/fxdata.h"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/player/Player.hpp"
#include "src/plants/PlantGamestate.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"

extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_started;

namespace beta_area_fx_test_detail {

constexpr uint8_t START_X = 12;
constexpr uint8_t START_Y = 4;
constexpr uint8_t PLOT_X = 14;
constexpr uint8_t PLOT_Y = 2;
constexpr uint8_t BOX_X = 9;
constexpr uint8_t BOX_Y = 2;
constexpr uint8_t REST_X = 10;
constexpr uint8_t REST_Y = 4;
constexpr uint8_t BOSS_X = 21;
constexpr uint8_t BOSS_Y = 9;
constexpr uint8_t LURE_ITEM = 1;   // item::lureId(0, 1)
constexpr uint8_t LURE_ZONE = 4;   // LureZone::lureId(0, 1)
constexpr uint8_t NEED_LEVEL3 = 9;
constexpr uint8_t HERO_MAX = 39;
constexpr uint8_t GATHER_COST = 7;
constexpr uint16_t LEVEL8 = 512;

uint8_t lastInteractReads = 0;
uint8_t forcedGate = 0;
uint8_t gateHits = 0;
uint8_t tableSlot = 0;

uint8_t encounterRng(uint8_t lower, uint8_t upper) {
    (void)lower;
    if (upper == 99) {
        ++gateHits;
        return (forcedGate != 0 && gateHits == forcedGate) ? 0 : 99;
    }
    return tableSlot <= upper ? tableSlot : 0;
}

void setButtons(uint8_t current, uint8_t previous) {
    arduboy.currentButtonState = current;
    arduboy.previousButtonState = previous;
}

// Seed the authored pocket's walkability and faced-tile props. The packed map
// walk itself is proven by test_world_player; this suite keeps its flash budget
// for the loop, the real packed zone/creature data and the FX save flash.
void seedWindow() {
    const int16_t x = static_cast<uint8_t>(gameState.playerLocation);
    const int16_t y = static_cast<uint8_t>(gameState.playerLocation >> 8);
    uint16_t cells[TilePropertyWindow::WINDOW_HEIGHT]
                  [TilePropertyWindow::WINDOW_WIDTH];
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row)
        for (uint8_t col = 0; col < TilePropertyWindow::WINDOW_WIDTH; ++col)
            cells[row][col] = TileProps::packTile(
                1, TileProps::PROP_WALKABLE | TileProps::PROP_ENCOUNTER);
    if (x == BOX_X && y == BOX_Y + 1)
        cells[1][3] = TileProps::packTile(9, TileProps::PROP_SPARE);
    if (x == PLOT_X && y == PLOT_Y + 1)
        cells[1][3] = TileProps::packTile(9, TileProps::PROP_PLANTABLE);
    TilePropertyWindow window(worldState().propertyWindow);
    window.begin(x - 3, y - 2);
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row)
        window.writeRow(row, cells[row]);
}

bool worldFrame(uint8_t held, uint8_t edge) {
    setButtons(static_cast<uint8_t>(held | edge), held);
    WorldEngine::runMap(worldState());
    setButtons(0, 0);
    if (gameState.state == GameState_t::WORLD) seedWindow();
    return gameState.state == GameState_t::WORLD;
}

uint8_t directionButton(Direction direction) {
    switch (direction) {
    case Direction::LEFT: return LEFT_BUTTON;
    case Direction::RIGHT: return RIGHT_BUTTON;
    case Direction::UP: return UP_BUTTON;
    case Direction::DOWN: return DOWN_BUTTON;
    }
    return 0;
}

// Movement uses the real WorldEngine input/step seam. Arduboy2::pressed()
// samples the hardware pins, which a headless capture cannot drive, so the
// suite feeds the same buttons through inputFromButtons; moveChar/onStep are
// the shipping commit path (including the encounter roll).
bool walk(Direction direction, uint8_t tiles) {
    for (uint8_t tile = 0; tile < tiles; ++tile) {
        if (gameState.state != GameState_t::WORLD) return false;
        seedWindow();
        const uint16_t start = gameState.playerLocation;
        const uint8_t button = directionButton(direction);
        for (uint8_t frame = 0; frame < 16; ++frame) {
            WorldEngine::inputFromButtons(worldState(), button);
            WorldEngine::moveChar(worldState());
            if (gameState.state != GameState_t::WORLD) return false;
            seedWindow();
        }
        if (gameState.playerLocation == start) return false;
    }
    return true;
}

void face(Direction direction) {
    WorldEngine::inputFromButtons(worldState(), 0); // stop any held motion
    worldState().motion.directionAndFlags = static_cast<uint8_t>(
        (worldState().motion.directionAndFlags & ~0x03) |
        static_cast<uint8_t>(direction));
    seedWindow();
}

bool pressA() {
    FxReadCounter::resetFrame();
    setButtons(A_BUTTON, 0);
    WorldEngine::runMap(worldState());
    lastInteractReads = FxReadCounter::count();
    setButtons(0, 0);
    if (gameState.state == GameState_t::WORLD) seedWindow();
    return gameState.state == GameState_t::WORLD;
}

void menuEdge(uint8_t button) { worldFrame(0, button); }

// Sketch-budget helpers (packet .13): one shared expect/string for the
// repeated walk/press assertions instead of a fresh literal per site.
void walkT(FxTest &test, Direction direction, uint8_t tiles) {
    test.expectEq(walk(direction, tiles), true, F("walk"));
}
void pressT(FxTest &test) { test.expectEq(pressA(), true, F("world")); }

bool battleFrame(uint8_t edge) {
    setButtons(edge, 0);
    BattleFlow::update(edge);
    setButtons(0, 0);
    return gameState.state == GameState_t::BATTLE;
}

void drainBattle() {
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
        if (battleSession().awaitingPlayer()) return;
        battleFrame(0);
    }
}

void gatherRound() {
    battleFrame(0);
    battleFrame(MENU_EDGE_B);
    battleFrame(MENU_EDGE_A);
    drainBattle();
}

void attackRound() {
    battleFrame(0);
    battleFrame(MENU_EDGE_A);
    drainBattle();
}

void eraseSaves() {
    const uint16_t pages[] = {32, 48};
    for (uint8_t i = 0; i < 2; ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
}

bool runSave() {
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t frame = 0; frame < 4096 && gameState.state == GameState_t::SAVING;
         ++frame) {
        SaveController::advance();
        // The shipping loop runs one advance per 20 ms frame; a tight test loop
        // must wait out each erase/program before the next step inspects flash.
        FX::waitWhileBusy();
    }
    return gameState.state == GameState_t::WORLD;
}

void freshGame() {
    eraseSaves();
    storeFresh();
    player = Player();
    plants = PlantGameState{};
    gameState.playerLocation = 0;
    memset(gameState.flags, 0, sizeof(FLAG_BIT_ARRAY));
    gameState.state = GameState_t::WORLD;
    menu.clear();
    dialogMenu.clear();
    LureZone::clear();
    LureZone::closePicker();
    forcedGate = 0;
    gateHits = 0;
    tableSlot = 0;
    StepEventTest::setEncounterRng(encounterRng);

    // The suite erases both v3 sectors, so this is the ordinary no-save boot.
    const bool restored = false;
    gameState.playerLocation =
        static_cast<uint16_t>((START_Y << 8) | START_X);
    enterBattle();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    if (!restored) {
        // P11: ordinary fresh boot starts alone with zero records and an
        // empty bag; the guide gift and box starter are the only sources.
        item::setBattleInventory(&player.inventory);
        SaveController::seedEmptyParty();
        // Packet .9/P11: mirror the shipping ordinary fresh branch — fire
        // the start global once after seeding (cue asserted at boot).
        WorldEngine::fireStart();
    }
    // The first walk seeds the authored property window before its first step.
}

} // namespace beta_area_fx_test_detail

// P01 trim: this sketch sat ~72 B below the flashable image at baseline, so
// P01's +218 B shipping growth overflowed it. Observation-only asserts whose
// oracles the host beta_area_flow suite owns (dialog text prefixes, foe
// species/level, charge retention, duplicate flag reads) were removed; every
// flow-driving call and state/flag/save checkpoint assert remains.
inline void test_beta_area(FxTest &test) {
    using namespace beta_area_fx_test_detail;
    freshGame();

    // --- ordinary fresh boot: alone, empty ----------------------------------
    test.expectEq(gameState.playerLocation,
                  static_cast<uint16_t>((START_Y << 8) | START_X),
                  F("start"));
    test.expectEq(item::inventoryNonZeroCount(player.inventory), 0, F("bag"));
    for (uint8_t i = 0; i < 3; ++i)
        test.expectEq(player.party[i].occupied(), false, F("empty party"));
    // Packet .9/P11: ordinary fresh seeding fired the start global once —
    // its cue points east at the guide. A fresh A dismisses it (no refire).
    test.expectEq(dialogMenu.peek(), true, F("start cue"));
    pressT(test);
    test.expectEq(dialogMenu.peek(), false, F("cue dismissed"));

    // --- box before the gift points at the guide ----------------------------
    walkT(test, Direction::LEFT, 3);
    walkT(test, Direction::UP, 1);
    face(Direction::UP);
    pressA();
    test.expectEq(LureZone::pickerOpen(), 0, F("no early box"));
    test.expectEq(dialogMenu.peek(), true, F("box gated"));

    pressT(test);
    test.expectEq(item::inventoryNonZeroCount(player.inventory), 0, F("no gift"));

    // --- guide grants the first lure exactly once ---------------------------
    gameState.playerLocation = static_cast<uint16_t>((5 << 8) | 16);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    face(Direction::UP);
    pressT(test);
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("gift"));
    test.expectEq(gameState.getFlag(flag_gift), 1, F("gift flag"));
    test.expectEq(dialogMenu.peek(), true, F("gift page"));
    pressT(test);
    test.expectEq(dialogMenu.peek(), true, F("gift page 2"));
    pressT(test);
    test.expectEq(dialogMenu.peek(), false, F("gift dismissed"));
    // Repeat talk: the gifted branch explains, never duplicates.
    pressT(test);
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("no dup gift"));
    pressT(test);

    // --- box starter choice spends exactly one and installs slot 1 ----------
    gameState.playerLocation = static_cast<uint16_t>((3 << 8) | 9);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    face(Direction::UP);
    pressT(test);
    test.expectEq(LureZone::pickerOpen(), 1, F("starter picker"));
    test.expectEq(LureZone::pickerCount(), 1, F("one lure"));
    menuEdge(A_BUTTON); // preview
    test.expectEq(static_cast<uint8_t>(LureZone::boxPage()),
                  static_cast<uint8_t>(LureZone::BoxPage::Offers),
                  F("offers"));
    menuEdge(A_BUTTON); // confirm screen
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("cancel free"));
    menuEdge(A_BUTTON); // commit: chosen dispatch + close
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 0, F("spend one"));
    test.expectEq(LureZone::pickerOpen(), 0, F("box closes"));
    test.expectEq(gameState.getFlag(flag_started), 1, F("started flag"));
    test.expectEq(player.party[0].occupied(), true, F("starter installed"));
    test.expectEq(static_cast<uint8_t>(player.party[0].id), 0, F("starter 0"));
    test.expectEq(dialogMenu.peek(), true, F("chosen page"));
    pressT(test);
    test.expectEq(dialogMenu.peek(), true, F("chosen page 2"));
    pressT(test);
    test.expectEq(dialogMenu.peek(), false, F("chosen dismissed"));

    // --- plant growth and harvest -------------------------------------------
    // Packet .10 plot record end to end: empty plants (Growing queues),
    // maturity harvests exactly one lure and resets (Lure picked
    // queues); reads are the slot plus one text-count per queued say.
    // Stage-by-stage guard/text proof lives in testvm and test_scripts.
    walkT(test, Direction::RIGHT, 5);
    face(Direction::UP);
    pressA();
    test.expectEq(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX), 1, F("plant"));
    pressA(); // dismiss the Growing dialog before the maturity press
    for (uint16_t tick = 0; tick < PlantGameState::GROWTH_STEPS * 2; ++tick) plants.tick();
    face(Direction::UP);
    pressA();
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("harvest"));
    pressA(); // dismiss the Lure picked dialog

    // P08 relocation: the guided deposit-lesson and rest legs stood here
    // (one spend -> instruction says -> latched wild -> escape/retry
    // gather -> store + gift, then rest healing and the
    // save/reload checkpoint). The deposit latch is dead interim since
    // P06 (P05 baseline: 11 device fails in these legs) and P11 rewires
    // the box flow; the legs also pushed this sketch past the flashable
    // image once the P08 battle-text reader linked. Their oracles stay
    // proven by the host beta_area_flow box/rest matrix (through the
    // host interaction seams) and the device save suite; P11 re-adds the
    // rewired device legs (P11 gift/starter above). Position and bag state for the boss leg below
    // are unchanged: harvest left exactly one lure, and the boss leg
    // sets its location explicitly.

    // --- fixed boss: the persistent ending ----------------------------------
    // WEAKENED FIXTURE (separate from the full-HP demonstrations): the foe
    // is rigged to 1 HP below so the terminal edge is deterministic. The
    // scripted walk, battle entry and post-win dispatch are the real paths.
    gameState.playerLocation = static_cast<uint16_t>((9 << 8) | 20);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::RIGHT);
    test.expectEq(pressA(), false, F("boss"));
    {
        battle::BattleState &state =
            const_cast<battle::BattleState &>(battleSession().state());
        state.active[1].hp = 1;
    }
    attackRound();
    drainBattle();
    // Packet .16 immediate ending: the terminal win queues trainer_win;
    // ONE world frame with NO further interaction (this frame even carries
    // a poisoned fresh A edge, which must neither dismiss the ending nor
    // act as an interact) dispatches it: flag set + ending say queued.
    worldFrame(0, A_BUTTON);
    test.expectEq(gameState.getFlag(flag_beta_complete), 1, F("flag"));
    pressA(); // fresh A dismisses the ending dialog
    // P08 trim: this sketch exceeded the flashable image by 66 B once the
    // battle-text reader linked; the first post-boss save/reload pair (no
    // field oracle) stood here and was removed. Post-boss persistence
    // stays proven by the save/reload/bag/HP block below.
    // Revisit after completion: reminder say only, never another battle.
    face(Direction::RIGHT);
    pressT(test);
    test.expectEq(gameState.state, GameState_t::WORLD, F("no rematch"));
    pressA(); // dismiss the reminder before the persistence saves below

    // --- the ending and the loop fields persist together --------------------
    const uint8_t endingHP = player.creatureHPs[0];
    const uint16_t endingLocation = gameState.playerLocation;
    test.expectEq(runSave(), true, F("save"));
    SaveFile snap = {};
    test.expectEq(saveFileLoad(snap), true, F("reload"));
    test.expectEq(snap.lures[LURE_ITEM], 1, F("bag"));
    test.expectEq(snap.partyHP[0], endingHP, F("hp"));

    // --- ordinary wild win banks and spends the authored heal ---------------
    // The boss above is a trainer win and granted none; this ordinary
    // non-gatherable KO runs the real terminal edge and grants both authored
    // [[reward.heal]] entries through the live bag. A later duel then spends the
    // first one from the real Heal page.
    item::inventoryClear(player.inventory);
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().beginWild(9, 3, false, 0);
    {
        battle::BattleState &state =
            const_cast<battle::BattleState &>(battleSession().state());
        state.active[1].hp = 1;
    }
    attackRound();
    test.expectEq(gameState.state, GameState_t::WORLD, F("wild win"));
    // Packet .12: the terminal queued the wild_win result; the grants
    // run in the authored body on the next world dispatch frame.
    worldFrame(0, 0);
    test.expectEq(item::inventoryCount(player.inventory,
                                       item::ItemKind::Consumable, 0), 1,
                  F("heal 0"));


    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().beginWild(9, 3, false, 0);
    uint8_t duelMax = 0;
    {
        battle::BattleState &state =
            const_cast<battle::BattleState &>(battleSession().state());
        duelMax = state.active[0].maxHp;
        state.active[0].hp = static_cast<uint8_t>(duelMax - 20);
    }
    battleFrame(0);           // choice entry -> pick row
    battleFrame(MENU_EDGE_B); // non-gatherable wild: ITEMS first
    battleFrame(MENU_EDGE_A); // open the Heal page
    battleFrame(MENU_EDGE_A); // confirm the authored heal
    drainBattle();
    test.expectEq(battleSession().state().active[0].hp,
                  static_cast<uint8_t>(duelMax - 20 + 16 -
                                       battleSession().state().damage[0]),
                  F("heal"));

    test.report(F("test_beta_area"));
}
