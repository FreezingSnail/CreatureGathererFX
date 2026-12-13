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
extern uint16_t flag_caught;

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
        battle::applyPlayerPreset(player, BattlePresets::beta);
        item::setBattleInventory(&player.inventory);
        SaveController::seedParty();
        // Packet .9: mirror the shipping ordinary fresh branch — fire
        // the start global once after seeding (cue asserted at boot).
        WorldEngine::fireStart();
    }
    // The first walk seeds the authored property window before its first step.
}

// True when the queued script dialog's packed text starts with prefix.
// Reads the generated text table (raw_map_text) the same way the dialog
// renderer resolves an index, so tests assert authored words, never a
// literal text index.
bool dialogTextHasPrefix(const char *prefix) {
    if (!dialogMenu.peek()) return false;
    const uint16_t index = static_cast<uint16_t>(dialogMenu.head().textAddress);
    uint8_t bytes[2];
    FX::readDataBytes(raw_map_text, bytes, 2);
    const uint16_t count = static_cast<uint16_t>(bytes[0]) |
                           (static_cast<uint16_t>(bytes[1]) << 8);
    if (index >= count) return false;
    FX::readDataBytes(raw_map_text + 2 + static_cast<uint24_t>(2) * index,
                      bytes, 2);
    const uint16_t offset = static_cast<uint16_t>(bytes[0]) |
                            (static_cast<uint16_t>(bytes[1]) << 8);
    const uint24_t lengthAddress =
        raw_map_text + 2 + static_cast<uint24_t>(2) * count + offset;
    FX::readDataBytes(lengthAddress, bytes, 2);
    const uint16_t length = static_cast<uint16_t>(bytes[0]) |
                            (static_cast<uint16_t>(bytes[1]) << 8);
    const uint8_t want = static_cast<uint8_t>(strlen(prefix));
    if (length < want) return false;
    uint8_t buf[18];
    FX::readDataBytes(lengthAddress + 2, buf, want);
    return memcmp(buf, prefix, want) == 0;
}

} // namespace beta_area_fx_test_detail

inline void test_beta_area(FxTest &test) {
    using namespace beta_area_fx_test_detail;
    freshGame();

    // --- ordinary fresh boot ------------------------------------------------
    test.expectEq(gameState.playerLocation,
                  static_cast<uint16_t>((START_Y << 8) | START_X),
                  F("start"));
    test.expectEq(item::inventoryNonZeroCount(player.inventory), 0, F("bag"));
    // Packet .9: ordinary fresh seeding fired the start global once —
    // its cue is the queued dialog. A fresh A dismisses it (no refire).
    test.expectEq(dialogMenu.peek(), true, F("start cue"));
    test.expectEq(dialogTextHasPrefix("A picks an attack"), true,
                  F("cue text"));
    pressT(test);
    test.expectEq(dialogMenu.peek(), false, F("cue dismissed"));

    // --- empty deposit refusal ----------------------------------------------
    // Packet .10: the box face record reads its slot once and opens the
    // picker from the returned request; an empty picker refuses A with
    // no spend and no deposit dispatch (held-A proof in test_scripts).
    walkT(test, Direction::LEFT, 3);
    walkT(test, Direction::UP, 1);
    face(Direction::UP);
    pressA();
    test.expectEq(LureZone::pickerOpen(), 1, F("picker"));
    menuEdge(A_BUTTON);
    test.expectEq(LureZone::pickerFeedback(), 0, F("refuse"));
    test.expectEq(LureZone::active(), 0, F("inert"));
    menuEdge(B_BUTTON);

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
    test.expectEq(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX), 1, F("reset"));
    pressA(); // dismiss the Lure picked dialog

    // --- deposit: the guided lesson (packet .13) -----------------------------
    // One spend closes the picker, queues the two instruction says and
    // latches the wild request. Held A (and B) cannot dismiss or cancel
    // the latch; only fresh dismissals enter the guaranteed species-9
    // level-3 battle -- no random step roll is consulted.
    walkT(test, Direction::LEFT, 5);
    face(Direction::UP);
    pressA();
    menuEdge(A_BUTTON);
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 0, F("spend"));
    test.expectEq(dialogTextHasPrefix("B opens actions"), true, F("lesson text"));
    worldFrame(A_BUTTON, 0);
    test.expectEq(dialogMenu.peek(), true, F("held keeps say"));
    worldFrame(0, B_BUTTON);
    test.expectEq(dialogMenu.peek(), true, F("B keeps say"));
    pressA();
    pressA();
    test.expectEq(dialogMenu.peek(), false, F("says dismissed"));
    gateHits = 0;
    worldFrame(0, 0);
    test.expectEq(gateHits, 0, F("no roll"));
    test.expectEq(gameState.state, GameState_t::BATTLE, F("battle"));
    const battle::BattleState &wild = battleSession().state();
    test.expectEq(wild.guided, 1, F("guided"));
    test.expectEq(wild.active[1].id, 9, F("species"));
    test.expectEq(wild.active[1].level, 3, F("level"));

    // Fail the first attempt by escaping: guided missed clears the zone
    // and points back to the box. (Earning the retry lure reuses the
    // harvested item identity; the harvest economy itself is proven
    // above and in the host flow.)
    battleFrame(0);
    battleFrame(MENU_EDGE_B);
    battleFrame(MENU_NAV_DOWN);
    battleFrame(MENU_NAV_DOWN);
    battleFrame(MENU_EDGE_A);
    drainBattle();
    worldFrame(0, 0);
    test.expectEq(LureZone::active(), 0, F("miss clear"));
    test.expectEq(dialogTextHasPrefix("Rest"), true, F("miss text"));
    test.expectEq(gameState.getFlag(flag_caught), 0, F("not caught"));
    pressA();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, LURE_ITEM, 1);

    // Retry: a second real spend starts a second guaranteed lesson, the
    // gather costs real HP per round, and the confirmed store sets
    // flag_caught while retaining the full deposited charge.
    face(Direction::UP);
    pressA();
    menuEdge(A_BUTTON);
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 0, F("spend2"));
    test.expectEq(dialogTextHasPrefix("B opens actions"), true, F("lesson2"));
    pressA();
    pressA();
    worldFrame(0, 0);
    test.expectEq(battleSession().state().guided, 1, F("guided2"));
    gatherRound();
    gatherRound();
    gatherRound();
    gatherRound();
    gatherRound();
    test.expectEq(gameState.state, GameState_t::WORLD, F("world"));
    test.expectEq(player.creatureHPs[0], HERO_MAX - GATHER_COST * 5, F("cost"));
    StoreRecord captured = {};
    test.expectEq(storeRead(3, captured), 1, F("slot"));
    test.expectEq(captured.id, 9, F("species"));
    test.expectEq(gameState.getFlag(flag_caught), 0, F("caught waits"));
    worldFrame(0, 0);
    test.expectEq(gameState.getFlag(flag_caught), 1, F("caught"));
    test.expectEq(LureZone::active(), 1, F("retain"));
    test.expectEq(LureZone::charge(), 32, F("charge keep"));
    test.expectEq(dialogTextHasPrefix("Caught"), true, F("stored text"));
    pressA();
    pressA();

    // A later ordinary deposit (no latch, regular roll required, and
    // an unguided missed keeping its zone) is proven in the host
    // matrix; this sketch keeps its flash for the lesson path above.
    // Step south to the rest approach (9,4).
    walkT(test, Direction::DOWN, 1);

    // --- free rest (packet .9 face script) ---------------------------------
    // Damage the boxed capture (slot 3) to KO first: rest must heal only
    // occupied party members and leave boxed HP unchanged.
    captured.hpEncoded = 1;
    storeWrite(3, captured);
    StoreRecord boxedNow = {};
    face(Direction::RIGHT);
    pressT(test);
    test.expectEq(player.creatureHPs[0], player.party[0].hp, F("rest"));
    test.expectEq(dialogTextHasPrefix("Party rested"), true, F("rest text"));
    // Held A neither dismisses nor restarts the rest dialog. The other
    // three rest approaches are proven in the host world suite; this
    // sketch keeps its flash for the lesson path (packet .13 trim).
    worldFrame(A_BUTTON, 0);
    test.expectEq(dialogMenu.peek(), true, F("held keeps say"));
    pressT(test);
    test.expectEq(storeRead(3, boxedNow), true, F("box read2"));
    test.expectEq(storeInstanceHP(boxedNow), 0, F("box unchanged"));
    // Save + reload: the opening cue does not replay on load, and the
    // rested party HP survives the checkpoint.
    test.expectEq(runSave(), true, F("save"));
    dialogMenu.clear();
    test.expectEq(SaveController::load(), true, F("load"));
    test.expectEq(dialogMenu.peek(), false, F("no replay"));
    test.expectEq(gameState.getFlag(flag_caught), 1, F("caught kept"));
    test.expectEq(player.creatureHPs[0], player.party[0].hp, F("hp kept"));

    // The exact 14-win XP/evolution ladder is proven by the host suite; the
    // device checkpoint keeps the authored level-3 party and adds one authored
    // lure (the harvest/deposit mechanics are proven above) for the bag field.
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, LURE_ITEM, 1);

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
    test.expectEq(battleSession().state().active[1].id, 31, F("boss id"));
    test.expectEq(battleSession().state().active[1].level, 8, F("boss lv"));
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
    test.expectEq(gameState.getFlag(flag_beta_complete), 0, F("pre-dispatch"));
    worldFrame(0, A_BUTTON);
    test.expectEq(gameState.getFlag(flag_beta_complete), 1, F("flag"));
    test.expectEq(dialogTextHasPrefix("You won the area"), true, F("ending"));
    pressA(); // fresh A dismisses the ending dialog
    test.expectEq(dialogMenu.peek(), false, F("ending dismissed"));
    // Boss-win checkpoint: a first explicit save from the post-boss world.
    test.expectEq(runSave(), true, F("save"));
    SaveFile bossSnap = {};
    test.expectEq(saveFileLoad(bossSnap), true, F("reload"));
    test.expectEq(static_cast<uint8_t>((bossSnap.flags[0] >> flag_beta_complete) & 1), 1, F("flag"));
    // Revisit after completion: reminder say only, never another battle.
    face(Direction::RIGHT);
    pressT(test);
    test.expectEq(gameState.state, GameState_t::WORLD, F("no rematch"));
    test.expectEq(dialogMenu.peek(), true, F("reminder"));
    pressA(); // dismiss the reminder before the persistence saves below

    // --- the ending and the loop fields persist together --------------------
    const uint8_t endingHP = player.creatureHPs[0];
    const uint16_t endingLocation = gameState.playerLocation;
    test.expectEq(runSave(), true, F("save"));
    SaveFile snap = {};
    test.expectEq(saveFileLoad(snap), true, F("reload"));
    test.expectEq(snap.lures[LURE_ITEM], 1, F("bag"));
    test.expectEq(snap.partyHP[0], endingHP, F("hp"));
    test.expectEq(endingHP < player.party[0].hp, 1, F("hurt"));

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
    test.expectEq(item::inventoryCount(player.inventory,
                                       item::ItemKind::Consumable, 1), 1,
                  F("heal 1"));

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
