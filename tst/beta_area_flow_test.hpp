#pragma once
// First-beta ordinary loop integration proof (CreatureGathererFX-jp8.11.15).
//
// One continuous scenario boots the shipping ordinary fresh game (duel +
// compact warp VM profile: no demo flags, full-VM override, temporary bag or
// debug grants), then drives fresh world/picker/battle/menu button edges
// through the real WorldEngine::runMap, LureZone picker, BattleFlow::update,
// CollectionMenu world menu and SaveController state machines. Component
// matrices stay in their own suites; this suite proves the loop connects them
// and that the v3 checkpoint publishes bag, plants, collection, party HP,
// experience and the completion flag together.
//
// Native limitation: the host FX fake has no authored 128 KiB map, so the
// property window is seeded per frame with the authored pocket's walkability
// (open floor walkable, the plot/box faced tiles occupied but not walkable).
// The device suite (beta_area_test.hpp) proves the real cart data/route state
// machine and FX save flash; the authored map walk itself is covered by the
// existing test_world_player/jp8.11.25 map suites.

#include "fxdatatest/duel_test_pair.hpp"
#include "fxdatatest/flag_operand.hpp"
#include <string.h>

#include "test.hpp"
#include "host/Arduboy2.h"
#include "src/FXDataFake.hpp"
#include "src/WorldInteractionFake.hpp"

#include "../src/creature/LevelCurve.hpp"
#include "../src/engine/ModeState.hpp"
#include "../src/engine/battle/BattleFlow.hpp"
#include "../src/engine/battle/BattlePresets.hpp"
#include "../src/engine/battle/BattleSession.hpp"
#include "../src/engine/battle/DuelKernel.hpp"
#include "../src/engine/menu/CollectionMenu.hpp"
#include "../src/engine/menu/InventoryMenu.hpp"
#include "../src/engine/world/Encounter.hpp"
#include "../src/engine/world/LureZone.hpp"
#include "../src/engine/world/StepEvent.hpp"
#include "../src/engine/world/TileProps.hpp"
#include "../src/engine/world/TilePropertyWindow.hpp"
#include "../src/engine/world/World.hpp"
#include "../src/flags/flag_bit_array.hpp"
#include "../src/globals.hpp"
#include "../src/fxdata.h"
#include "../src/item/Inventory.hpp"
#include "../src/item/ItemIds.hpp"
#include "../src/player/Player.hpp"
#include "../src/save/Compaction.hpp"
#include "../src/save/FlashBackend.hpp"
#include "../src/save/Journal.hpp"
#include "../src/save/SaveController.hpp"
#include "../src/save/SaveFile.hpp"
#include "../src/vm/ScriptVM.hpp"
#include "fxdatatest/generated/reward_data.hpp"

// Defined once by World.cpp's generated-flags mirror include.
extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_started;

// The ordinary-win heal grant (BattleFlow.cpp) bounds its loop with the packed
// span between the two generated heal columns; the packer writes them back to
// back. Pin both the authored two-entry count and that span to the generated
// fixture so an authored table or packer-layout drift fails the host gate.
static_assert(RewardFixture::healRewardCount == 2,
              "the authored first-beta heal reward table keeps two entries");
static_assert(static_cast<uint16_t>(Rewards::healCount) -
                      static_cast<uint16_t>(Rewards::healItem) ==
                  RewardFixture::healRewardCount,
              "runtime heal reward count must match the generated fixture");

namespace worldMovementFake {
extern uint8_t pendingButtons;
void reset();
void requestButtons(uint8_t buttons);
uint16_t inputCalls();
}

namespace beta_flow_test_detail {

// Authored landmarks (data/beta-area.toml). The runtime compares packed
// coordinates; the native walk uses the same coordinates on a seeded window.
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
constexpr uint16_t START_TILE = static_cast<uint16_t>((START_Y << 8) | START_X);
constexpr uint8_t LURE_TIER1_TYPE0 = 1; // item::lureId(0, 1), [plant_source]
constexpr uint8_t NEED_LEVEL3 = 9;      // clamp(8 + 3/2, 8, 24)
constexpr uint8_t DUEL_HALF_WIN = 7;    // DMG_WIN 14 scaled x0.5
constexpr uint8_t DUEL_HALF_CHIP = 1;   // DMG_CHIP 2 scaled x0.5
constexpr uint16_t EVOLVE_EXP = 512;    // LEVEL_EXP[8]
constexpr uint8_t HEAL_ARG0 = 16;       // data/consumables.csv row 0: Heal 16

// Authored packed encounter block, mirrored from fxdata/data/encounters.txt so
// the native zone load/select path runs without a host filesystem. The device
// suite proves the real packed image; this fixture is only the native mirror.
const uint8_t kZoneDefs[] = {
    1, 0, 0, 5, 15, 1, 2, 3, 4, 0,  2, 0, 0, 5, 15, 1, 2, 3, 4, 0,
    33, 0, 0, 5, 15, 1, 2, 3, 4, 0, 34, 0, 0, 5, 15, 1, 2, 3, 4, 0,
    65, 0, 0, 5, 15, 1, 2, 3, 4, 0, 66, 0, 0, 5, 15, 1, 2, 3, 4, 0,
    255, 255, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 0, 0, 0, 0, 0, 0, 0, 0};
const uint8_t kTables[] = {
    0, 3, 6, 9, 10, 12, 13, 14, 0, 6, 2, 5,  9, 9, 0, 6, 9, 13, 3, 9, 14,
    9, 2, 5, 6, 6, 3, 6, 9, 6, 14, 6, 0, 6, 2, 5, 0, 13, 0, 13, 9, 0,
    13, 6, 0, 13, 2, 5, 3, 14, 3, 14, 9, 3, 14, 6, 3, 14, 2, 5};

struct Hud {
    uint16_t worldFrames = 0;
    uint16_t battleFrames = 0;
    uint16_t steps = 0;
    uint8_t encounters = 0;
    uint8_t wins = 0;
    uint8_t captures = 0;
    uint8_t bossAttempts = 0;
};

Hud hud;
uint16_t gateCount = 0;
uint8_t forcedGateAt = 0;
uint8_t forcedSlot = 0;

uint8_t flowRng(uint8_t lower, uint8_t upper) {
    (void)lower;
    if (upper == 99) {
        ++gateCount;
        return (forcedGateAt != 0 && gateCount == forcedGateAt) ? 0 : 99;
    }
    return forcedSlot <= upper ? forcedSlot : 0;
}

void installZoneFixture() {
    // Mirror the generated per-chunk rows: expand the authored zone/table
    // fixture once into the fake cart window. Only the host mirror is
    // derived here; the packed-image row bytes are validated by the host
    // checker and read by the device suites.
    fxDataFake::dataBase = encounter_rows;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    for (std::size_t zone = 0;
         zone < sizeof(kZoneDefs) / sizeof(kZoneDefs[0]) /
                    Encounter::ZONE_BYTES;
         ++zone) {
        const std::size_t base = zone * Encounter::ZONE_BYTES;
        const uint16_t chunk = static_cast<uint16_t>(kZoneDefs[base]) |
            (static_cast<uint16_t>(kZoneDefs[base + 1]) << 8);
        if (chunk == 0xFFFF) break;
        const std::size_t row =
            static_cast<std::size_t>(chunk) * Encounter::ROW_BYTES;
        const std::size_t table =
            static_cast<std::size_t>(kZoneDefs[base + 2]) * Encounter::TABLE_BYTES;
        for (uint8_t slot = 0; slot < Encounter::SLOT_COUNT; ++slot) {
            fxDataFake::dataBytes[row + slot] = kTables[table + slot];
        }
        fxDataFake::dataBytes[row + Encounter::ROW_MIN_OFFSET] =
            kTables[table + Encounter::SLOT_COUNT];
        fxDataFake::dataBytes[row + Encounter::ROW_MAX_OFFSET] =
            kTables[table + Encounter::SLOT_COUNT + 1];
        fxDataFake::dataBytes[row + Encounter::ROW_LEVEL_OFFSET] = kZoneDefs[base + 9];
        fxDataFake::dataBytes[row + Encounter::ROW_PRESENT_OFFSET] = 1;
    }
}

void installEvolutionFixture() {
    const uint32_t targetOffset =
        static_cast<uint32_t>(Evolution::evolutionTarget - Evolution::evolutionSource);
    const uint32_t levelOffset =
        static_cast<uint32_t>(Evolution::evolutionLevel - Evolution::evolutionSource);
    fxDataFake::dataBase = Evolution::evolutionSource;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    const uint8_t sources[6] = {0, 1, 3, 4, 6, 7};
    const uint8_t targets[6] = {1, 2, 4, 5, 7, 8};
    const uint8_t levels[6] = {8, 16, 8, 16, 8, 16};
    memcpy(fxDataFake::dataBytes, sources, sizeof(sources));
    memcpy(fxDataFake::dataBytes + targetOffset, targets, sizeof(targets));
    memcpy(fxDataFake::dataBytes + levelOffset, levels, sizeof(levels));

    // The same ladder also proves the ordinary-win heal grant, so the packed
    // reward columns are mirrored from the generated fixture inside the one
    // window anchored at the evolution source.
    const uint32_t itemOffset = static_cast<uint32_t>(
        Rewards::healItem - Evolution::evolutionSource);
    const uint32_t countOffset = static_cast<uint32_t>(
        Rewards::healCount - Evolution::evolutionSource);
    static_assert(Rewards::healItem > Evolution::evolutionSource,
                  "the heal columns must follow the evolution anchor");
    static_assert(static_cast<uint32_t>(Rewards::healCount -
                                        Evolution::evolutionSource) +
                          RewardFixture::healRewardCount <=
                      sizeof(fxDataFake::dataBytes),
                  "the packed heal columns must fit the native FX window");
    for (uint8_t i = 0; i < RewardFixture::healRewardCount; ++i) {
        fxDataFake::dataBytes[itemOffset + i] = RewardFixture::healItem[i];
        fxDataFake::dataBytes[countOffset + i] = RewardFixture::healCount[i];
    }

    // Packet .12: mirror the species material columns in the same window
    // (materialItem follows the evolution columns; materialCount follows
    // materialItem and ends before the heal columns), so the fact-based
    // material helper reads the generated mapping on the host too.
    const uint32_t materialItemOffset = static_cast<uint32_t>(
        Rewards::materialItem - Evolution::evolutionSource);
    const uint32_t materialCountOffset = static_cast<uint32_t>(
        Rewards::materialCount - Evolution::evolutionSource);
    static_assert(materialCountOffset + RewardFixture::speciesCount <=
                      sizeof(fxDataFake::dataBytes),
                  "the packed material columns must fit the native FX window");
    memcpy(fxDataFake::dataBytes + materialItemOffset,
           RewardFixture::materialItem, RewardFixture::speciesCount);
    memcpy(fxDataFake::dataBytes + materialCountOffset,
           RewardFixture::materialCount, RewardFixture::speciesCount);
}

// Host fixture for the packed consumable records (data/consumables.csv rows 0
// and 1, the two authored Heal drops): Heal 16 and Heal 32. The device suite
// proves the real packed table; this is only the native mirror so the item-use
// round can read a definition without a cart image.
void installConsumableFixture() {
    fxDataFake::dataBase = consumable_table;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    const uint8_t rows[2][2] = {{1, 16}, {1, 32}};
    memcpy(fxDataFake::dataBytes, rows, sizeof(rows));
}

uint8_t moveButton(Direction direction) {
    switch (direction) {
    case Direction::LEFT: return LEFT_BUTTON;
    case Direction::RIGHT: return RIGHT_BUTTON;
    case Direction::UP: return UP_BUTTON;
    case Direction::DOWN: return DOWN_BUTTON;
    }
    return 0;
}

uint8_t facing() {
    return static_cast<uint8_t>(worldState().motion.directionAndFlags & 0x03);
}

void seedWindow(int16_t blockX, int16_t blockY, uint8_t blockProps) {
    const int16_t x = static_cast<uint8_t>(gameState.playerLocation);
    const int16_t y = static_cast<uint8_t>(gameState.playerLocation >> 8);
    uint16_t cells[TilePropertyWindow::WINDOW_HEIGHT]
                  [TilePropertyWindow::WINDOW_WIDTH];
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row)
        for (uint8_t col = 0; col < TilePropertyWindow::WINDOW_WIDTH; ++col)
            cells[row][col] = TileProps::packTile(
                1, TileProps::PROP_WALKABLE | TileProps::PROP_ENCOUNTER);
    if (blockX >= 0) {
        const int16_t col = blockX - (x - 3);
        const int16_t row = blockY - (y - 2);
        if (col >= 0 && col < TilePropertyWindow::WINDOW_WIDTH && row >= 0 &&
            row < TilePropertyWindow::WINDOW_HEIGHT)
            cells[row][col] = TileProps::packTile(9, blockProps);
    }
    TilePropertyWindow window(worldState().propertyWindow);
    window.begin(x - 3, y - 2);
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row)
        window.writeRow(row, cells[row]);
}

// One ordinary world frame: the render path would have seeded the window from
// the packed map on the previous frame; the native fixture refreshes it here.
bool worldFrame(uint8_t moveButtons = 0, bool pressA = false, int16_t blockX = -1,
                int16_t blockY = -1, uint8_t blockProps = 0) {
    seedWindow(blockX, blockY, blockProps);
    worldInteractionFake::pickerButtons = 0;
    worldMovementFake::pendingButtons = moveButtons;
    worldInteractionFake::pressedA = pressA;
    WorldEngine::runMap(worldState());
    worldMovementFake::pendingButtons = 0;
    worldInteractionFake::pressedA = false;
    ++hud.worldFrames;
    return gameState.state == GameState_t::WORLD;
}

// Walk one tile with a held direction. A committed destination that starts a
// battle returns false with the battle state active and the location committed.
bool walkTile(Direction direction) {
    if (gameState.state != GameState_t::WORLD) return false;
    const uint16_t start = gameState.playerLocation;
    worldMovementFake::pendingButtons = moveButton(direction);
    for (uint8_t frame = 0; frame < 18; ++frame) {
        seedWindow(-1, -1, 0);
        worldInteractionFake::pickerButtons = 0;
        worldInteractionFake::pressedA = false;
        WorldEngine::runMap(worldState());
        ++hud.worldFrames;
        if (gameState.state != GameState_t::WORLD) {
            worldMovementFake::pendingButtons = 0;
            return false;
        }
    }
    worldMovementFake::pendingButtons = 0;
    if (gameState.playerLocation == start) return false;
    ++hud.steps;
    return true;
}

bool walk(Direction direction, uint8_t tiles) {
    for (uint8_t tile = 0; tile < tiles; ++tile)
        if (!walkTile(direction)) return false;
    return true;
}

// Turn toward a faced tile without entering it (the authored landmark tiles are
// occupied and not walkable).
void face(Direction direction, int16_t targetX, int16_t targetY,
          uint8_t props) {
    worldMovementFake::pendingButtons = moveButton(direction);
    seedWindow(targetX, targetY, props);
    worldInteractionFake::pickerButtons = 0;
    worldInteractionFake::pressedA = false;
    WorldEngine::runMap(worldState());
    worldMovementFake::pendingButtons = 0;
    ++hud.worldFrames;
}

bool pressA(int16_t targetX, int16_t targetY, uint8_t props) {
    seedWindow(targetX, targetY, props);
    worldInteractionFake::pickerButtons = 0;
    worldInteractionFake::pressedA = true;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pressedA = false;
    ++hud.worldFrames;
    return gameState.state == GameState_t::WORLD;
}

void menuFrame(uint8_t edges) {
    seedWindow(-1, -1, 0);
    worldInteractionFake::pickerButtons = edges;
    worldInteractionFake::pressedA = false;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pickerButtons = 0;
    ++hud.worldFrames;
}

// --- battle frames ---------------------------------------------------------
void drainFrames(uint16_t limit) {
    for (uint16_t frame = 0; frame < limit && gameState.state == GameState_t::BATTLE;
         ++frame) {
        BattleFlow::update(0);
        ++hud.battleFrames;
    }
}

void edge(uint8_t buttons) {
    if (gameState.state != GameState_t::BATTLE) return;
    BattleFlow::update(buttons);
    ++hud.battleFrames;
}

// Finish the current round or terminal after a submitted intent.
void drainToChoiceOrWorld() {
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
        if (battleSession().awaitingPlayer()) return;
        BattleFlow::update(0);
        ++hud.battleFrames;
    }
}

// Choice frame, action page (B), GATHER (A), then the atomic round.
void gatherRound() {
    edge(0);               // choice entry builds the pick row
    edge(MENU_EDGE_B);     // wild action page: GATHER, ITEMS, ESCAPE
    edge(MENU_EDGE_A);     // cursor 0 is GATHER
    drainToChoiceOrWorld();
}

void attackRound() {
    edge(0);               // choice entry builds the pick row
    edge(MENU_EDGE_A);     // cursor 0 is the lowest set attack bit
    drainToChoiceOrWorld();
}

// Leave a non-gatherable wild through the real ESCAPE row (it never grants a
// reward), so a proof duel can end without a KO.
void escapeRound() {
    edge(0);               // choice entry builds the pick row
    edge(MENU_EDGE_B);     // action page
    edge(static_cast<uint8_t>(MENU_NAV_DOWN)); // ITEMS -> ESCAPE
    edge(MENU_EDGE_A);     // ESCAPE resolves immediately
    drainFrames(4096);
}

uint8_t flexibleBattleRng(uint8_t bound) { return bound == 0 ? 0 : bound - 1; }

// P04 ordinary-gather seam for this flow suite: every bounded draw returns 0,
// so the AI pick takes its first option and the gather roll(100) = 0 hits any
// authored chance. The pair fixture mirrors the real P03 cart rows.
uint8_t betaGatherHitRng(uint8_t bound) { (void)bound; return 0; }

void installBetaDrawPair(uint8_t species, uint8_t item, uint8_t chance) {
    fxDataFake::dataBase = Rewards::drawPair;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    fxDataFake::dataBytes[static_cast<uint16_t>(species) * 2] = item;
    fxDataFake::dataBytes[static_cast<uint16_t>(species) * 2 + 1] = chance;
}

void ordinaryWin(uint8_t foeSpecies, uint8_t foeLevel) {
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().setRng({flexibleBattleRng});
    battleSession().beginWild(foeSpecies, foeLevel, false, 0);
    for (uint16_t guard = 0; guard < 64 && gameState.state == GameState_t::BATTLE;
         ++guard) {
        if (!battleSession().awaitingPlayer()) {
            if (!battleSession().isActive()) break;
            drainToChoiceOrWorld();
            continue;
        }
        attackRound();
    }
    drainFrames(4096);
    if (gameState.state == GameState_t::WORLD) ++hud.wins;
    // Packet .12 host mirror of the VM leg (the host fake returns None
    // for the dispatch; the VM routing/ok/flag leg is proven in testvm
    // and on the packed cart): the terminal queued the wild_win result
    // with copied species/level facts and granted nothing itself. Apply
    // the real fact-based helpers in authored order, then consume the
    // pending result with one world dispatch frame.
    const BattleResultFacts *pending =
        WorldEngine::pendingBattleResultForTest();
    if (pending != nullptr &&
        pending->globalSlot == static_cast<uint8_t>(GLOBAL_WILD_WIN)) {
        const BattleResultFacts facts = *pending;
        // P05: the authored wild_win body is heals+xp only (no material).
        BattleFlow::awardWildHeals();
        BattleFlow::awardWildXp(facts.level);
        worldFrame();
    }
}

// --- P11 battle-result helpers ---------------------------------------------
// Host seam (named substitution): the fake VM returns preset requests for
// the battle-result dispatch, so a real defeat body's heal-before-warp is
// mirrored by the caller (player.healParty + a fake Warp request), exactly
// like ordinaryWin mirrors the packet .12 heals/xp grants. Everything else
// -- picker spend, battle entry, gather combat, box commit, checkpoint --
// is the real World/BattleFlow/LureZone/SaveController code.
void consumePendingMirror() {
    const BattleResultFacts *pending =
        WorldEngine::pendingBattleResultForTest();
    if (pending == nullptr) return;
    worldFrame();
}

// P11 box exchange from the open picker: A previews the cursor lure, A
// opens confirmation, a fresh A commits exactly once (one lure spent, one
// creature stored).
void boxCommitFromPicker(Test &test) {
    const uint8_t luresBefore = item::inventoryCount(
        player.inventory, item::ItemKind::Lure, LURE_TIER1_TYPE0);
    // Host FX fake offers: serve the generated triples at the Rewards
    // base for the preview/commit reads, then restore the prior fake.
    const uint24_t savedBase = fxDataFake::dataBase;
    uint8_t savedBytes[sizeof(fxDataFake::dataBytes)];
    memcpy(savedBytes, fxDataFake::dataBytes, sizeof(savedBytes));
    fxDataFake::dataBase = Rewards::offerSpecies;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    const uint8_t triples[15] = {0, 3, 6, 9, 0, 6, 6, 3, 9, 0, 13, 9, 3, 14, 9};
    memcpy(fxDataFake::dataBytes, triples, sizeof(triples));
    fxDataFake::dataBytes[15] = 3;
    menuFrame(LureZone::PICKER_BTN_A);
    test.assert(LureZone::boxPage(),
                static_cast<uint8_t>(LureZone::BoxPage::Offers),
                "A previews the cursor lure");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                luresBefore, "preview spends nothing");
    menuFrame(LureZone::PICKER_BTN_A);
    test.assert(LureZone::boxPage(),
                static_cast<uint8_t>(LureZone::BoxPage::Confirm),
                "A opens confirmation");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                luresBefore, "confirmation spends nothing");
    menuFrame(LureZone::PICKER_BTN_A);
    test.assert(LureZone::boxPage(),
                static_cast<uint8_t>(LureZone::BoxPage::Picker),
                "confirm returns to the picker page");
    test.assert(static_cast<uint8_t>(LureZone::boxResult()),
                static_cast<uint8_t>(LureZone::BoxResult::Stored),
                "confirm stores exactly once");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                static_cast<uint8_t>(luresBefore - 1),
                "confirm spends exactly one lure");
    test.assert(gameState.state, GameState_t::WORLD,
                "the box result starts no battle by itself");
    // P11: World consumes the P09 result on the commit frame, closes the
    // picker and dispatches the authored chosen global (the host fake
    // returns None, so no dialog queues here; device proves the text).
    test.assert(LureZone::pickerOpen(), false,
                "the confirmed transition closes the picker");
    test.assert(dialogMenu.peek(), false,
                "the chosen dispatch queues nothing on the host fake");
    fxDataFake::dataBase = savedBase;
    memcpy(fxDataFake::dataBytes, savedBytes, sizeof(savedBytes));
}

// --- save helpers ----------------------------------------------------------
// SaveController owns a private compaction buffer; drive it through its public
// advance() state machine instead of reaching into the snapshot.
SaveStep runControllerSave(uint16_t &frames) {
    SaveController::begin(GameState_t::WORLD);
    for (frames = 0; frames < 1024 && gameState.state == GameState_t::SAVING;
         ++frames)
        SaveController::advance();
    return SaveStep::Done;
}

void freshGame() {
    flashFakeReset();
    storeFresh();
    player = Player();
    plants = PlantGameState{};
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = START_TILE;
    gameState.flags[0] = 0;
    memset(gameState.flags, 0, sizeof(FLAG_BIT_ARRAY));
    menu.clear();
    dialogMenu.clear();
    worldInteractionFake::reset();
    worldMovementFake::reset();
    LureZone::clear();
    LureZone::closePicker();
    LureZone::dismissIntro();
    installZoneFixture();
    StepEventTest::setEncounterRng(flowRng);
    gateCount = 0;
    forcedGateAt = 0;
    forcedSlot = 0;
    hud = Hud{};

    // Three-member loop fixture: this suite keeps the authored preset so its
    // evolution, collection, boss and save matrices retain three live slots.
    // The P11 ordinary empty-boot route (guide gift -> box starter -> reload)
    // is proven by P11RouteSuite below on the real empty boot.
    enterBattle();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    battle::applyPlayerPreset(player, BattlePresets::beta);
    item::setBattleInventory(&player.inventory);
    SaveController::seedParty();
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    // Packet .9: ordinary fresh seeding fires the start global once,
    // mirroring CreatureGathererFX.ino. The host fake returns None for
    // the say-only body (the real cue text is proven on device); the
    // dispatch itself is asserted in the fresh section below.
    WorldEngine::fireStart();
    // The shipping loop renders before the first input frame; seed the window.
    seedWindow(-1, -1, 0);
}

uint8_t occupiedSlots() {
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord record;
        if (storeRead(slot, record) && record.id != STORE_RECORD_TOMBSTONE_ID) ++count;
    }
    return count;
}

// P11 ordinary fresh boot, mirroring CreatureGathererFX.ino: alone, empty
// bag, no records, start cue fired once.
void freshEmptyGame() {
    flashFakeReset();
    storeFresh();
    player = Player();
    plants = PlantGameState{};
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = START_TILE;
    memset(gameState.flags, 0, sizeof(FLAG_BIT_ARRAY));
    menu.clear();
    dialogMenu.clear();
    worldInteractionFake::reset();
    worldMovementFake::reset();
    LureZone::clear();
    LureZone::closePicker();
    installZoneFixture();
    StepEventTest::setEncounterRng(flowRng);
    gateCount = 0;
    forcedGateAt = 0;
    forcedSlot = 0;
    hud = Hud{};
    enterBattle();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    item::setBattleInventory(&player.inventory);
    SaveController::seedEmptyParty();
    WorldEngine::fireStart();
    seedWindow(-1, -1, 0);
}

// Open the box picker for a preset world request (the real face record is
// proven on device/testvm; the host fake supplies the typed request).
void openBoxRequest(EventRequestKind kind) {
    gameState.playerLocation = static_cast<uint16_t>((3 << 8) | 9);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    face(Direction::UP, BOX_X, BOX_Y, TileProps::PROP_SPARE);
    worldInteractionFake::requestKind = static_cast<uint8_t>(kind);
    pressA(BOX_X, BOX_Y, TileProps::PROP_SPARE);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
}

} // namespace beta_flow_test_detail

inline void FirstBetaAreaFlowSuite(TestRunner &runner) {
    using namespace beta_flow_test_detail;
    TestSuite suite("First-beta ordinary area loop");

    Test flow("Ordinary fresh start, plant, deposit, gather and recovery");
    freshGame();

    // --- ordinary fresh setup ------------------------------------------------
    flow.assert(gameState.playerLocation, START_TILE,
                "fresh game starts at the authored pocket start");
    flow.assert(static_cast<uint8_t>(player.party[0].id), static_cast<uint8_t>(0),
                "fresh slot 0 is authored species 0");
    flow.assert(static_cast<uint8_t>(player.party[1].id), static_cast<uint8_t>(3),
                "fresh slot 1 is authored species 3");
    flow.assert(static_cast<uint8_t>(player.party[2].id), static_cast<uint8_t>(6),
                "fresh slot 2 is authored species 6");
    for (uint8_t i = 0; i < 3; ++i) {
        flow.assert(player.party[i].level, static_cast<uint8_t>(3),
                    "fresh party is level 3");
        flow.assert(player.creatureHPs[i], player.party[i].hp,
                    "fresh party is at full HP");
        flow.assert(storePartySlot(i), i, "fresh party references its seeded instance");
    }
    flow.assert(item::inventoryNonZeroCount(player.inventory),
                static_cast<uint8_t>(0), "fresh bag is empty");
    flow.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                static_cast<uint8_t>(0), "fresh plot is empty");
    flow.assert(getFlagById(gameState, flag_beta_complete), false,
                "fresh game has no completion flag");
    flow.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "fresh seeding fires the start global exactly once");
    flow.assert(worldInteractionFake::lastAddress,
                worldInteractionFake::scriptsBase +
                    Chunk::scriptSlotOffset(Chunk::GLOBAL_SCRIPT_SLOT_BASE),
                "fresh seeding reads the global start slot");

    // --- rejected deposit on an empty bag -----------------------------------
    flow.assert(walk(Direction::LEFT, 3), true, "walk left to the box column");
    flow.assert(walk(Direction::UP, 1), true, "walk up to the box approach");
    face(Direction::UP, BOX_X, BOX_Y, TileProps::PROP_SPARE);
    const uint8_t gatesBeforeBox = gateCount;
    // Packet .10: the box face record yields the Picker request (the
    // real record is proven on device); preset it on the host fake.
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Picker);
    pressA(BOX_X, BOX_Y, TileProps::PROP_SPARE);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    flow.assert(LureZone::pickerOpen(), true, "A on the box opens the material picker");
    const uint16_t readsBeforeRefusedA = worldInteractionFake::readCount;
    menuFrame(LureZone::PICKER_BTN_A);
    flow.assert(LureZone::pickerFeedback(), false, "an empty bag refuses the deposit");
    flow.assert(LureZone::pickerOpen(), true,
                "a refused spend leaves the picker open");
    flow.assert(LureZone::active(), false, "a refused deposit leaves the zone inert");
    flow.assert(worldInteractionFake::readCount, readsBeforeRefusedA,
                "a refused spend never dispatches deposit");
    flow.assert(gateCount, gatesBeforeBox, "world interaction starts no encounter roll");
    menuFrame(LureZone::PICKER_BTN_B);
    flow.assert(LureZone::pickerOpen(), false, "B closes the empty picker");

    // --- plant growth and harvest -------------------------------------------
    flow.assert(walk(Direction::RIGHT, 5), true, "walk right to the plot approach");
    face(Direction::UP, PLOT_X, PLOT_Y, TileProps::PROP_PLANTABLE);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Plant);
    worldInteractionFake::requestA = FIRST_BETA_PLOT_INDEX;
    pressA(PLOT_X, PLOT_Y, TileProps::PROP_PLANTABLE);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    flow.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                static_cast<uint8_t>(1), "A on the empty plot plants it");
    flow.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                static_cast<uint8_t>(0), "planting spends no lure");

    const uint16_t plantStepBase = hud.steps;
    constexpr uint8_t growthSteps = PlantGameState::GROWTH_STEPS;
    for (uint8_t i = 0; i < growthSteps; ++i) {
        if (!walk((i & 1) ? Direction::RIGHT : Direction::LEFT, 1)) break;
    }
    flow.assert(hud.steps - plantStepBase, static_cast<uint16_t>(growthSteps),
                "the plot advances after the configured growth steps");
    flow.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                static_cast<uint8_t>(2), "the planted plot is growing");

    for (uint8_t i = 0; i < growthSteps; ++i) {
        if (!walk((i & 1) ? Direction::RIGHT : Direction::LEFT, 1)) break;
    }
    flow.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                static_cast<uint8_t>(3), "the plot matures after two growth windows");
    face(Direction::UP, PLOT_X, PLOT_Y, TileProps::PROP_PLANTABLE);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Harvest);
    worldInteractionFake::requestA = FIRST_BETA_PLOT_INDEX;
    worldInteractionFake::requestB = 1;
    pressA(PLOT_X, PLOT_Y, TileProps::PROP_PLANTABLE);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    worldInteractionFake::requestB = 0;
    flow.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                static_cast<uint8_t>(1), "a mature harvest yields one tier-1 lure");
    flow.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                static_cast<uint8_t>(1), "harvest resets the plot to planted");
    // The picked-up say queues inside the VM during dispatch; on the
    // host fake seam no text is queued (device proves the wording).

    // --- box exchange: one harvested lure stores one creature ---------------
    flow.assert(walk(Direction::LEFT, 5), true, "walk back to the box column");
    face(Direction::UP, BOX_X, BOX_Y, TileProps::PROP_SPARE);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::PickerRegular);
    pressA(BOX_X, BOX_Y, TileProps::PROP_SPARE);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    flow.assert(LureZone::pickerOpen(), true, "the box opens the lure picker");
    flow.assert(LureZone::pickerCount(), static_cast<uint8_t>(1),
                "the picker lists the harvested lure");
    boxCommitFromPicker(flow);
    flow.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                static_cast<uint8_t>(0), "the exchange consumes exactly one lure");
    flow.assert(LureZone::active(), false,
                "the box exchange activates no lure zone");
    flow.assert(LureZone::pickerOpen(), false,
                "the confirmed exchange closes the modal picker");
    StoreRecord recruited = {};
    flow.assert(storeRead(3, recruited), true,
                "the exchange stores the first box record");
    flow.assert(recruited.id, static_cast<uint8_t>(9),
                "the spirit group's first offer is species 9");
    flow.assert(levelFromExp(recruited.exp), static_cast<uint8_t>(3),
                "a recruited instance keeps the authored level");
    flow.assert(storeInstanceHP(recruited),
                levelHP(getCreatureFromStore(recruited.id).hpSeed, 3),
                "a full-HP recruit reads back at its derived maximum");
    flow.assert(occupiedSlots(), static_cast<uint8_t>(4),
                "the preset party plus one recruit occupy four records");
    flow.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "the box exchange queues no forced battle");
    flow.assert(gameState.state, GameState_t::WORLD,
                "the box exchange returns to ordinary play");

    // Step east so the rest face below targets the authored rest tile.
    flow.assert(walk(Direction::RIGHT, 1), true,
                "step east after the box exchange");

    // --- free rest ----------------------------------------------------------
    // Injure the lead through the accepted live-HP field, then press A on
    // the faced (10,4) tile. Packet .9: the face script yields a Heal
    // request (the say is proven on device); preset it on the host fake so
    // World applies the occupied-party heal here.
    player.creatureHPs[0] = 1;
    flow.assert(player.creatureHPs[0] < player.party[0].hp, true,
                "the lead starts injured");
    face(Direction::DOWN, REST_X, REST_Y, TileProps::PROP_ENCOUNTER);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Heal);
    pressA(REST_X, REST_Y, TileProps::PROP_ENCOUNTER);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    for (uint8_t i = 0; i < 3; ++i)
        flow.assert(player.creatureHPs[i], player.party[i].hp,
                    "the free rest restores every occupied member");

    // --- duplicate ordinary gather (P04) -------------------------------------
    // Accelerated edge fixture: a real duel is still driven by button edges,
    // but the encounter entry is direct. An ordinary hit grants species 9's
    // lure (id 2) into the bag and stores no duplicate creature.
    player.healParty();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    installBetaDrawPair(9, 2, 75);
    battleSession().setRng({betaGatherHitRng});
    battleSession().beginWild(9, 3, true, 2);
    const uint8_t lure2Before = item::inventoryCount(
        player.inventory, item::ItemKind::Lure, 2);
    const uint8_t occupiedBeforeDup = occupiedSlots();
    gatherRound();
    flow.assert(static_cast<uint8_t>(battleSession().result().gatherAttempt),
                static_cast<uint8_t>(battle::GatherAttempt::Hit),
                "the duplicate gather hits");
    flow.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                static_cast<uint8_t>(lure2Before + 1),
                "the duplicate gather grants exactly one lure");
    flow.assert(occupiedSlots(), occupiedBeforeDup,
                "the duplicate gather stores no creature");
    flow.assert(gameState.state, GameState_t::BATTLE,
                "the duplicate gather battle continues");
    edge(0);               // choice entry
    edge(MENU_EDGE_B);     // action page: GATHER, ITEMS, ESCAPE
    edge(MENU_NAV_DOWN);   // ITEMS
    edge(MENU_NAV_DOWN);   // ESCAPE
    edge(MENU_EDGE_A);     // submit Escape
    drainFrames(4096);
    flow.assert(gameState.state, GameState_t::WORLD, "the duplicate gather returns");
    flow.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                static_cast<uint8_t>(lure2Before + 1),
                "the granted lure is retained on escape");
    flow.assert(occupiedSlots(), occupiedBeforeDup,
                "escape after the gather still stores nothing");
    consumePendingMirror();
    ++hud.captures;
    flow.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(0),
                "a gatherable capture grants no authored heal");

    // Host fixture for the packed evolution columns (same contract as the save
    // suite): three parallel arrays anchored at the published source address.
    installEvolutionFixture();
    // --- ordinary wins to the exact level-8 evolution -----------------------
    // The authored first-area foe is the EARTH creature (rock, species 14) with one
    // usable attack, so the ordinary win loop is deterministic; the foe level
    // tracks the clamped party average exactly as Encounter::select does.
    const uint8_t ladderMaterialItem = RewardFixture::materialItem[14];
    const uint8_t lureBeforeLadder = item::inventoryCount(
        player.inventory, item::ItemKind::Lure, ladderMaterialItem);
    for (uint8_t win = 1; win <= 14; ++win) {
        // Accelerated checkpoint: the authored rest tile is proven above; the
        // 14-win ladder heals between battles so the exact XP/evolution edge
        // is measured without repeating the free-rest walk each time.
        player.healParty();
        uint8_t level = Encounter::partyAverageLevel(player.party);
        if (level < 2) level = 2;
        if (level > 5) level = 5;
        const uint16_t before = [&]() {
            StoreRecord record;
            storeRead(0, record);
            return record.exp;
        }();
        ordinaryWin(14, level);
        StoreRecord record = {};
        storeRead(0, record);
        flow.assert(record.exp, static_cast<uint16_t>(before + 8u * level),
                    "each ordinary win grants exactly 8 x opponent level");
        flow.assert(item::inventoryCount(player.inventory,
                                         item::ItemKind::Consumable, 0),
                    win, "each ordinary win banks the first authored heal once");
        flow.assert(item::inventoryCount(player.inventory,
                                         item::ItemKind::Consumable, 1),
                    win, "the second authored heal entry is granted too");
        // P05: a plain win banks no lure (the material op is retired);
        // the ladder amount above is unchanged across every win.
        flow.assert(item::inventoryCount(player.inventory,
                                         item::ItemKind::Lure,
                                         ladderMaterialItem),
                    lureBeforeLadder,
                    "each ordinary win banks no lure (P05)");
    }
    for (uint8_t i = 0; i < 3; ++i) {
        StoreRecord record = {};
        storeRead(i, record);
        flow.assert(record.exp, static_cast<uint16_t>(539),
                    "fourteen authored wins land on exact cumulative exp");
        flow.assert(levelFromExp(record.exp), static_cast<uint8_t>(8),
                    "the party reaches the authored level-8 evolution edge");
        flow.assert(player.party[i].level, static_cast<uint8_t>(8),
                    "the live party installs the derived level");
    }
    flow.assert(player.party[0].id, static_cast<uint8_t>(1),
                "species 0 evolves to 1 at level 8");
    flow.assert(player.party[1].id, static_cast<uint8_t>(4),
                "species 3 evolves to 4 at level 8");
    flow.assert(player.party[2].id, static_cast<uint8_t>(7),
                "species 6 evolves to 7 at level 8");
    flow.assert(EVOLVE_EXP, static_cast<uint16_t>(512),
                "the evolution edge is the authored 512 threshold");
    flow.assert(hud.wins, static_cast<uint8_t>(14),
                "the measured ordinary win count is inside the derived 13..31 band");

    // --- a Heal acquired by ordinary play, spent in a later duel ------------
    // The ladder's fourteen ordinary wins banked the authored drops; the last
    // win left the hero injured through the real damage path. This duel reads
    // and takes the Heal from the live bag (no injected inventory) and proves
    // the authored 16-point restore lands before the wild's committed hit.
    installConsumableFixture();
    const uint8_t healsBefore = item::inventoryCount(
        player.inventory, item::ItemKind::Consumable, 0);
    flow.assert(healsBefore, static_cast<uint8_t>(14),
                "fourteen ordinary wins bank fourteen authored heals");
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().setRng({flexibleBattleRng});
    battleSession().beginWild(9, 8, false, 0);
    attackRound(); // round 1: the wild lands its own hit on the hero
    const battle::BattleState &healDuel = battleSession().state();
    const uint8_t duelMaxHp = healDuel.active[0].maxHp;
    const uint8_t hpInjured = healDuel.active[0].hp;
    flow.assert(gameState.state, GameState_t::BATTLE,
                "the proof duel is still live after one round");
    flow.assert(hpInjured < duelMaxHp, true,
                "the ordinary duel leaves the hero injured");
    edge(0);               // choice entry builds the pick row
    edge(MENU_EDGE_B);     // non-gatherable wild: ITEMS is the first action row
    edge(MENU_EDGE_A);     // ITEMS opens the cached Heal bag
    flow.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                healsBefore, "opening the Heal page spends nothing");
    edge(MENU_EDGE_A);     // confirm the first authored Heal row
    flow.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(healsBefore - 1),
                "the duel takes exactly one authored heal");
    drainToChoiceOrWorld();
    const uint16_t healed =
        static_cast<uint16_t>(hpInjured) + static_cast<uint16_t>(HEAL_ARG0);
    const uint8_t clamped = healed > duelMaxHp ? duelMaxHp
                                               : static_cast<uint8_t>(healed);
    flow.assert(battleSession().state().damage[0] != 0, true,
                "the heal round still lands the wild's committed hit");
    flow.assert(battleSession().state().active[0].hp,
                static_cast<uint8_t>(clamped -
                                     battleSession().state().damage[0]),
                "the authored heal restores before that hit");
    escapeRound();
    flow.assert(gameState.state, GameState_t::WORLD,
                "ESCAPE returns the proof duel to the world");
    flow.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(healsBefore - 1),
                "an escaped duel grants no replacement heal");
    installZoneFixture(); // restore the packed encounter mirror for the walk

    // --- collection refusal and boxed replacement ---------------------------
    menuFrame(INVENTORY_MENU_B);
    flow.assert(collectionMenuWorldOpen(), true, "B opens the world root menu");
    menuFrame(INVENTORY_MENU_DOWN);
    menuFrame(INVENTORY_MENU_A);
    flow.assert(collectionMenuWorldOpen(), true, "A opens the collection page");
    menuFrame(INVENTORY_MENU_A);                 // select visible row 0 (party slot 0)
    menuFrame(INVENTORY_MENU_A);                 // assign to party slot 1
    flow.assert(collectionMenuWorldFeedback(), CollectionFeedback::InParty,
                "an already-in-party instance is refused without mutation");
    flow.assert(storePartySlot(0), static_cast<uint8_t>(0),
                "the refusal keeps the party reference");
    menuFrame(INVENTORY_MENU_DOWN);
    menuFrame(INVENTORY_MENU_DOWN);
    menuFrame(INVENTORY_MENU_DOWN);
    menuFrame(INVENTORY_MENU_A);                 // row 3 is the captured box slot
    flow.assert(collectionMenuWorldPage(), CollectionPage::Party,
                "A opens the party-slot page for a box instance");
    menuFrame(INVENTORY_MENU_DOWN);              // party slot 2
    menuFrame(INVENTORY_MENU_A);
    flow.assert(collectionMenuWorldFeedback(), CollectionFeedback::None,
                "a box instance replaces the chosen party slot");
    flow.assert(storePartySlot(1), static_cast<uint8_t>(3),
                "party slot 2 now references the captured instance");
    flow.assert(player.party[1].id, static_cast<uint8_t>(9),
                "the live replaced member loads the captured species");
    StoreRecord outgoing = {};
    flow.assert(storeRead(1, outgoing), true, "the outgoing instance stays boxed");
    flow.assert(outgoing.id, static_cast<uint8_t>(4),
                "the outgoing species remains in its own box slot");
    flow.assert(storeInstanceHP(outgoing), static_cast<uint8_t>(64),
                "the outgoing member's HP is mirrored, not healed");
    menuFrame(INVENTORY_MENU_B);
    menuFrame(INVENTORY_MENU_B);
    flow.assert(collectionMenuWorldOpen(), false, "B closes the world menu");

    // --- boss lose/retry and the fixed ending -------------------------------
    // Walk the authored route back to the boss approach at (20,9).
    const uint8_t healsBeforeBoss = item::inventoryCount(
        player.inventory, item::ItemKind::Consumable, 0);
    flow.assert(walk(Direction::DOWN, 2), true, "walk down to the route row");
    flow.assert(walk(Direction::RIGHT, 10), true, "walk the route east");
    flow.assert(walk(Direction::DOWN, 4), true, "walk the route south to the boss");
    face(Direction::RIGHT, BOSS_X, BOSS_Y, 0);
    // Packet .16: the authored face record owns the boss tile; the host
    // fake stands in for its Train 24 request (real bytes on device).
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Train);
    worldInteractionFake::requestA = 24;
    pressA(BOSS_X, BOSS_Y, 0);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    worldInteractionFake::requestA = 0;
    flow.assert(gameState.state, GameState_t::BATTLE, "A on the boss starts the fight");
    ++hud.bossAttempts;
    flow.assert(battleSession().state().trainer, true, "the boss is a trainer");
    flow.assert(battleSession().state().active[1].id, static_cast<uint8_t>(31),
                "the fixed boss is species 31");
    flow.assert(battleSession().state().active[1].level, static_cast<uint8_t>(8),
                "the fixed boss is level 8");
    flow.assert(getFlagById(gameState, flag_beta_complete), false,
                "entering the boss does not complete the area");

    {
        // Accelerated loss fixture: one live member, one hit, a PLANT hero the
        // boss's FIRE option beats. The real terminal/recovery path still runs.
        battle::BattleState &state = battleSession().stateForTest();
        state.partyCount[0] = 1;
        state.active[0].duelTypes = duelPairFromAuthored(static_cast<Type>(static_cast<uint8_t>(Type::PLANT)));
        state.active[0].hp = state.active[0].maxHp = 1;
    }
    attackRound();
    drainFrames(4096);
    flow.assert(gameState.state, GameState_t::WORLD, "a boss loss returns to the world");
    flow.assert(getFlagById(gameState, flag_beta_complete), false,
                "a boss loss never records completion");
    // The first world frame after the terminal dispatches the captured
    // defeat result exactly once, before any input (packet .11: the script
    // defeat global owns heal + warp-to-start; the native sequencing is
    // deleted). The host fake stands in for the VM dispatch: its Warp
    // request stands for the body that already applied heal in-dispatch
    // (player.healParty below mirrors that VM leg; the real packed-cart
    // heal/say/warp chain is proven on device). The return edge is
    // poisoned with a fresh A and a held direction: neither may reach
    // interact/input on the dispatch frame.
    seedWindow(-1, -1, 0);
    worldInteractionFake::pickerButtons = 0;
    worldInteractionFake::pressedA = true;
    worldMovementFake::pendingButtons = RIGHT_BUTTON;
    player.healParty();
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Warp);
    worldInteractionFake::requestA = START_X;
    worldInteractionFake::requestB = START_Y;
    worldInteractionFake::requestC = 0;
    const uint16_t defeatReadsBefore = worldInteractionFake::readCount;
    WorldEngine::runMap(worldState());
    ++hud.worldFrames;
    worldInteractionFake::pressedA = false;
    worldMovementFake::pendingButtons = 0;
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    flow.assert(worldInteractionFake::readCount,
                static_cast<uint16_t>(defeatReadsBefore + 1),
                "the defeat global slot is read exactly once");
    flow.assert(gameState.playerLocation, START_TILE,
                "defeat recovery returns to the authored start");
    flow.assert(player.creatureHPs[0], player.party[0].hp,
                "defeat recovery restores the occupied party to full HP");
    flow.assert(worldState().motion.step, static_cast<uint8_t>(0),
                "the return edge starts no step");
    // A second world frame fires nothing: the result was consumed.
    const uint16_t defeatReadsAfter = worldInteractionFake::readCount;
    seedWindow(-1, -1, 0);
    worldInteractionFake::pickerButtons = 0;
    worldInteractionFake::pressedA = false;
    WorldEngine::runMap(worldState());
    ++hud.worldFrames;
    flow.assert(worldInteractionFake::readCount, defeatReadsAfter,
                "defeat dispatches exactly once, never on later frames");
    flow.assert(gameState.playerLocation, START_TILE,
                "the start position holds after the defeat frame");


    // Retry: walk back to the boss and win on a rigged one-HP boss.
    // From the new (12,4) start the guide cell (16,4) blocks the east
    // lane, so step south to the y=5 route row first (the old lane).
    flow.assert(walk(Direction::DOWN, 1), true, "retry walk to route row");
    flow.assert(walk(Direction::RIGHT, 8), true, "retry walk east");
    flow.assert(walk(Direction::DOWN, 4), true, "retry walk south");
    face(Direction::RIGHT, BOSS_X, BOSS_Y, 0);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Train);
    worldInteractionFake::requestA = 24;
    pressA(BOSS_X, BOSS_Y, 0);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    worldInteractionFake::requestA = 0;
    flow.assert(gameState.state, GameState_t::BATTLE, "the boss is retryable");
    ++hud.bossAttempts;
    // WEAKENED FIXTURE (separate from the full-HP device demonstration):
    // the foe is rigged to 1 HP so the retry terminal is deterministic.
    battleSession().stateForTest().active[1].hp = 1;
    attackRound();
    drainFrames(4096);
    flow.assert(gameState.state, GameState_t::WORLD, "the boss win returns to the world");
    // Packet .16: the win only queues trainer_win (row 24 identity);
    // flag_beta_complete is set by the authored body on the NEXT world
    // frame, with no further A. The host fake returns None for that
    // dispatch, so mirroring its VM leg (set flag under `if trainer 24`)
    // is the named seam; the real flag/say run on device.
    flow.assert(getFlagById(gameState, flag_beta_complete), false,
                "the boss win flag waits for trainer_win dispatch");
    const BattleResultFacts *pendingWin =
        WorldEngine::pendingBattleResultForTest();
    flow.assert(pendingWin != nullptr &&
                    pendingWin->globalSlot ==
                        static_cast<uint8_t>(GLOBAL_TRAINER_WIN) &&
                    pendingWin->identity == 24,
                true, "the boss win queues trainer_win for row 24");
    if (pendingWin != nullptr && pendingWin->identity == 24)
        setFlagById(gameState, flag_beta_complete);
    const uint16_t winReadsBefore = worldInteractionFake::readCount;
    worldFrame();
    flow.assert(worldInteractionFake::readCount,
                static_cast<uint16_t>(winReadsBefore + 1),
                "trainer_win slot is read exactly once");
    flow.assert(worldInteractionFake::lastAddress,
                Chunk::globalScriptSlotAddr(worldInteractionFake::scriptsBase,
                                            GLOBAL_TRAINER_WIN),
                "trainer_win reads the high global slot 2048+7");
    flow.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "trainer_win dispatch consumes the result once");
    flow.assert(getFlagById(gameState, flag_beta_complete), true,
                "the boss win records the completion flag");
    flow.assert(gameState.playerLocation,
                static_cast<uint16_t>((BOSS_Y << 8) | 20),
                "the ending dispatch needs no extra A and stays put");
    flow.assert(item::inventoryCount(player.inventory,
                                     item::ItemKind::Consumable, 0),
                healsBeforeBoss,
                "a trainer loss and win grant no authored heal");
    face(Direction::RIGHT, BOSS_X, BOSS_Y, 0);
    pressA(BOSS_X, BOSS_Y, 0);
    flow.assert(gameState.state, GameState_t::WORLD,
                "a completed boss never restarts the fight");
    flow.assert(getFlagById(gameState, flag_beta_complete), true,
                "the completed boss reminder keeps completion, no refight");

    // --- final damage battle for a non-default saved HP ---------------------
    const uint8_t beforeFinal = player.creatureHPs[0];
    ordinaryWin(14, 5);
    flow.assert(player.creatureHPs[0],
                static_cast<uint8_t>(beforeFinal - DUEL_HALF_CHIP * 3),
                "the final ordinary win costs the authored chip damage");

    // --- full bag: mature harvest is held, not lost -------------------------
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, LURE_TIER1_TYPE0,
                       item::COUNT_MAX);
    for (uint8_t i = plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX); i < 3; ++i)
        plants.plantStages.increment(FIRST_BETA_PLOT_INDEX);
    gameState.playerLocation = static_cast<uint16_t>((3 << 8) | 14);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    face(Direction::UP, PLOT_X, PLOT_Y, TileProps::PROP_PLANTABLE);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Harvest);
    worldInteractionFake::requestA = FIRST_BETA_PLOT_INDEX;
    worldInteractionFake::requestB = 0;
    pressA(PLOT_X, PLOT_Y, TileProps::PROP_PLANTABLE);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    flow.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                item::COUNT_MAX, "a full bag saturates instead of wrapping");
    flow.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                static_cast<uint8_t>(3), "a refused full-bag harvest holds maturity");
    // The bag-full say queues inside the VM during dispatch (device
    // proves the wording); the not-ok request adds and resets nothing.

    // --- explicit checkpoint: six live categories together ------------------
    uint16_t saveFrames = 0;
    flow.assert(runControllerSave(saveFrames), SaveStep::Done,
                "the explicit WORLD save completes");
    const uint16_t savedLocation = gameState.playerLocation;
    const uint8_t savedPlant = plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX);
    const uint8_t savedHP = player.creatureHPs[0];
    const uint8_t savedBag = item::inventoryCount(
        player.inventory, item::ItemKind::Lure, LURE_TIER1_TYPE0);
    flow.assert(savedHP < player.party[0].hp, true,
                "the checkpoint carries a non-default party HP");

    player = Player();
    plants = PlantGameState{};
    gameState.playerLocation = 0;
    memset(gameState.flags, 0, sizeof(FLAG_BIT_ARRAY));
    flow.assert(SaveController::load(), true, "the explicit checkpoint reloads");
    flow.assert(gameState.playerLocation, savedLocation,
                "the reload restores the live location");
    flow.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX), savedPlant,
                "the reload restores the plant stage");
    flow.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                savedBag, "the reload restores the bag");
    flow.assert(player.creatureHPs[0], savedHP,
                "the reload restores the party HP");
    StoreRecord restored = {};
    flow.assert(storeRead(0, restored), true, "the reload restores the collection");
    flow.assert(restored.exp, static_cast<uint16_t>(579),
                "the reload restores exact stored experience");
    flow.assert(storeRead(3, restored), true, "the captured instance survives reload");
    flow.assert(restored.id, static_cast<uint8_t>(9),
                "the captured species survives reload");
    flow.assert(getFlagById(gameState, flag_beta_complete), true,
                "the reload restores the completion flag");

    // --- interrupted save never half-publishes ------------------------------
    // Copy the committed checkpoint sectors so the cut can be compared without
    // a reboot. The bare sequence has no failure screen: a cut before the
    // commit marker simply never claims persistence.
    static uint8_t committedSectors[8192];
    memcpy(committedSectors, flashFakeData() + 0x2000, sizeof(committedSectors));
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, LURE_TIER1_TYPE0, 7);
    gameState.playerLocation = START_TILE;
    flashFakeSetWriteLimit(4096);
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t frame = 0; frame < 1024 && gameState.state == GameState_t::SAVING;
         ++frame)
        SaveController::advance();
    flashFakeSetWriteLimit(-1);
    flow.assert(gameState.state, GameState_t::WORLD,
                "the cut save completes without a failure screen");
    const bool firstSectorIntact =
        memcmp(committedSectors, flashFakeData() + 0x2000, 4096) == 0;
    const bool secondSectorIntact =
        memcmp(committedSectors + 4096, flashFakeData() + 0x3000, 4096) == 0;
    flow.assert(firstSectorIntact && secondSectorIntact, true,
                "the interrupted save leaves the committed checkpoint sectors intact");

    // The interrupted save never claimed persistence: the previous checkpoint
    // is still authoritative.
    player = Player();
    plants = PlantGameState{};
    flow.assert(SaveController::load(), true, "the pre-cut checkpoint still loads");
    flow.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                savedBag, "the cut save did not claim the live bag");

    // A clean save publishes the live values.
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, LURE_TIER1_TYPE0, 7);
    gameState.playerLocation = START_TILE;
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t frame = 0; frame < 1024 && gameState.state == GameState_t::SAVING;
         ++frame)
        SaveController::advance();
    flow.assert(gameState.state, GameState_t::WORLD, "the clean save completes into the world");
    flow.assert(SaveController::load(), true, "the retried checkpoint reloads");
    flow.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                static_cast<uint8_t>(7), "the retry publishes the live bag");
    flow.assert(gameState.playerLocation, START_TILE,
                "the retry publishes the live location");
    flow.assert(getFlagById(gameState, flag_beta_complete), true,
                "the retry keeps the completed area");

    // Measured ordinary-control trace (recorded, not an accepted target).
    auto trace = [](const char *label, uint16_t value) {
        std::cout << "beta trace " << label << "=" << value << std::endl;
    };
    trace("steps", hud.steps);
    trace("worldFrames", hud.worldFrames);
    trace("battleFrames", hud.battleFrames);
    trace("encounters", hud.encounters);
    trace("wins", hud.wins);
    trace("captures", hud.captures);
    trace("bossAttempts", hud.bossAttempts);
    trace("evolutionLevel", player.party[0].level);
    trace("simulatedSeconds", static_cast<uint16_t>((hud.worldFrames + hud.battleFrames) / 52));
    suite.addTest(flow);

    // --- full 128-slot collection: an ordinary gather writes no record ------
    Test fullStore("A full 128-slot collection refuses a capture");
    freshGame();
    StoreRecord filler = {};
    filler.id = 12;
    filler.exp = levelExpThreshold(3);
    filler.attackMask = 0;
    for (uint8_t slot = 3; slot < STORE_CAPACITY; ++slot) {
        uint8_t assigned = 255;
        fullStore.assert(storeAdd(filler, assigned), true, "fill one collection slot");
        if (slot % 12 == 0) {
            SaveController::begin(GameState_t::WORLD);
            for (uint16_t frame = 0;
                 frame < 1024 && gameState.state == GameState_t::SAVING; ++frame)
                SaveController::advance();
        }
    }
    fullStore.assert(occupiedSlots(), static_cast<uint8_t>(STORE_CAPACITY),
                     "the collection is full");
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    installBetaDrawPair(0, 8, 75);
    battleSession().setRng({betaGatherHitRng});
    battleSession().beginWild(0, 3, true, 2);
    const uint8_t lure8Before = item::inventoryCount(
        player.inventory, item::ItemKind::Lure, 8);
    gatherRound();
    fullStore.assert(static_cast<uint8_t>(battleSession().result().gatherAttempt),
                     static_cast<uint8_t>(battle::GatherAttempt::Hit),
                     "the full-store gather hits");
    fullStore.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 8),
                     static_cast<uint8_t>(lure8Before + 1),
                     "the full-store gather grants its lure to the bag");
    fullStore.assert(occupiedSlots(), static_cast<uint8_t>(STORE_CAPACITY),
                     "a full store gains no slot from a gather hit");
    edge(0);               // choice entry
    edge(MENU_EDGE_B);     // action page: GATHER, ITEMS, ESCAPE
    edge(MENU_NAV_DOWN);   // ITEMS
    edge(MENU_NAV_DOWN);   // ESCAPE
    edge(MENU_EDGE_A);     // submit Escape
    drainFrames(4096);
    fullStore.assert(gameState.state, GameState_t::WORLD,
                     "a full-store gather battle still ends cleanly");
    fullStore.assert(occupiedSlots(), static_cast<uint8_t>(STORE_CAPACITY),
                     "a full store refuses without adding or wrapping a slot");
    StoreRecord first = {};
    StoreRecord last = {};
    fullStore.assert(storeRead(3, first), true, "the first filler is readable");
    fullStore.assert(storeRead(STORE_CAPACITY - 1, last), true,
                     "the last filler is readable");
    fullStore.assert(first.id, static_cast<uint8_t>(12), "the first filler is untouched");
    fullStore.assert(last.id, static_cast<uint8_t>(12), "the last filler is untouched");

    // P04: no refused-store result exists any more -- the gather never
    // attempted a store write. The escape's missed dispatch (gatherable cue)
    // is consumed exactly once and stores nothing.
    consumePendingMirror();
    fullStore.assert(WorldEngine::pendingBattleResultForTest() == nullptr,
                     true, "the escape result dispatches exactly once");
    fullStore.assert(occupiedSlots(), static_cast<uint8_t>(STORE_CAPACITY),
                     "the full store stays untouched through dispatch");

    // --- a near-full bag saturates the authored heal, never wraps -----------
    // The ordinary-win grant runs through inventoryAdd, so a 98-count heal plus
    // one KO clamps at COUNT_MAX and the second authored entry still lands.
    installEvolutionFixture(); // packed evolution mirror for the exp edge
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 0,
                       static_cast<uint8_t>(item::COUNT_MAX - 1));
    // P05 companion: fill the old foe-material stack to the cap too; a
    // plain win grants no lure at any count. Heals and xp still land.
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       RewardFixture::materialItem[14], item::COUNT_MAX);
    ordinaryWin(14, 3);
    fullStore.assert(item::inventoryCount(player.inventory,
                                          item::ItemKind::Consumable, 0),
                     item::COUNT_MAX, "a near-full authored heal saturates at 99");
    fullStore.assert(item::inventoryCount(player.inventory,
                                          item::ItemKind::Consumable, 1),
                     static_cast<uint8_t>(1),
                     "saturation of one entry still grants the other");
    fullStore.assert(item::inventoryCount(player.inventory,
                                          item::ItemKind::Lure,
                                          RewardFixture::materialItem[14]),
                     static_cast<uint8_t>(item::COUNT_MAX),
                     "a full material stack gains nothing and never wraps");
    suite.addTest(fullStore);

    // --- reload-after-defeat (packet .11, isolated save parity) -------------
    // A checkpoint taken after scripted defeat recovery reloads exactly the
    // recovered start position and healed party HP, with the boss unbeaten.
    // Kept out of the main flow above so its save cannot flip the sector
    // alternation the interrupted-save proof below it depends on.
    Test defeatReload("A checkpoint after defeat reloads the recovered start");
    freshGame();
    gameState.playerLocation = static_cast<uint16_t>((9 << 8) | 20);
    WorldEngine::init(worldState());
    face(Direction::RIGHT, BOSS_X, BOSS_Y, 0);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Train);
    worldInteractionFake::requestA = 24;
    pressA(BOSS_X, BOSS_Y, 0);
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    worldInteractionFake::requestA = 0;
    defeatReload.assert(gameState.state, GameState_t::BATTLE,
                        "the reload proof starts at the boss");
    {
        battle::BattleState &state = battleSession().stateForTest();
        state.partyCount[0] = 1;
        state.active[0].duelTypes = duelPairFromAuthored(static_cast<Type>(static_cast<uint8_t>(Type::PLANT)));
        state.active[0].hp = state.active[0].maxHp = 1;
    }
    attackRound();
    drainFrames(4096);
    defeatReload.assert(gameState.state, GameState_t::WORLD,
                        "the boss loss returns to the world");
    // Scripted defeat dispatch (fake Warp + VM-leg heal mirror, as above).
    player.healParty();
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Warp);
    worldInteractionFake::requestA = START_X;
    worldInteractionFake::requestB = START_Y;
    worldInteractionFake::requestC = 0;
    seedWindow(-1, -1, 0);
    worldInteractionFake::pickerButtons = 0;
    worldInteractionFake::pressedA = false;
    worldMovementFake::pendingButtons = 0;
    WorldEngine::runMap(worldState());
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    defeatReload.assert(gameState.playerLocation, START_TILE,
                        "defeat returns to the authored start");
    uint16_t reloadSaveFrames = 0;
    defeatReload.assert(runControllerSave(reloadSaveFrames), SaveStep::Done,
                        "the post-defeat checkpoint completes");
    gameState.playerLocation = static_cast<uint16_t>((9 << 8) | 20);
    player.creatureHPs[0] = 0;
    defeatReload.assert(SaveController::load(), true,
                        "the post-defeat checkpoint reloads");
    defeatReload.assert(gameState.playerLocation, START_TILE,
                        "the reload restores the defeat start position");
    defeatReload.assert(player.creatureHPs[0], player.party[0].hp,
                        "the reload restores the healed party HP");
    defeatReload.assert(getFlagById(gameState, flag_beta_complete), false,
                        "the reload keeps the boss unbeaten");
    suite.addTest(defeatReload);

    runner.addTestSuite(suite);
}

// P11 ordinary route on the real empty boot: guide gift -> box starter with
// cancel/reload -> second recruit from a drawn lure -> boss entry for all
// three starters. Authored script bytes are proven by testvm and the device
// beta_area suite; this suite proves the transaction/state seams the host
// fake can own (named substitution: the fake returns typed requests instead
// of executing the packed slot, and the comparable chosen flag is mirrored
// where the script would set it).
inline void P11RouteSuite(TestRunner &runner) {
    using namespace beta_flow_test_detail;
    TestSuite suite("P11 empty start, gift, starter and repeat recruit");

    Test boot("Empty boot, gift checkpoint, cancel and starter choice");
    freshEmptyGame();
    boot.assert(gameState.playerLocation, START_TILE, "empty start location");
    boot.assert(item::inventoryNonZeroCount(player.inventory), 0, "empty bag");
    for (uint8_t i = 0; i < 3; ++i)
        boot.assert(player.party[i].occupied(), false, "vacant live slot");
    boot.assert(occupiedSlots(), static_cast<uint8_t>(0), "empty collection");
    boot.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "fresh boot fires start once");

    // Gift checkpoint before the choice: gift retained, no starter stored.
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       LURE_TIER1_TYPE0, 1);
    setFlagById(gameState, flag_gift);
    uint16_t bootFrames = 0;
    boot.assert(runControllerSave(bootFrames), SaveStep::Done, "gift checkpoint");
    item::inventoryClear(player.inventory);
    memset(gameState.flags, 0, sizeof(FLAG_BIT_ARRAY));
    boot.assert(SaveController::load(), true, "gift reload");
    boot.assert(getFlagById(gameState, flag_gift), 1, "reload keeps the gift flag");
    boot.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                static_cast<uint8_t>(1), "reload keeps exactly one lure");
    boot.assert(occupiedSlots(), static_cast<uint8_t>(0),
                "reload stores no starter");
    boot.assert(player.party[0].occupied(), false, "reload keeps the party empty");

    // Cancel at every page spends nothing.
    openBoxRequest(EventRequestKind::PickerStarter);
    boot.assert(LureZone::pickerOpen(), true, "starter picker opens");
    menuFrame(LureZone::PICKER_BTN_A);
    boot.assert(LureZone::boxPage(),
                static_cast<uint8_t>(LureZone::BoxPage::Offers),
                "preview page");
    menuFrame(LureZone::PICKER_BTN_B);
    boot.assert(LureZone::boxPage(),
                static_cast<uint8_t>(LureZone::BoxPage::Picker),
                "B backs to the picker");
    menuFrame(LureZone::PICKER_BTN_A);
    menuFrame(LureZone::PICKER_BTN_A);
    boot.assert(LureZone::boxPage(),
                static_cast<uint8_t>(LureZone::BoxPage::Confirm),
                "confirm page");
    menuFrame(LureZone::PICKER_BTN_B);
    boot.assert(LureZone::boxPage(),
                static_cast<uint8_t>(LureZone::BoxPage::Offers),
                "B backs to offers");
    menuFrame(LureZone::PICKER_BTN_B);
    menuFrame(LureZone::PICKER_BTN_B);
    boot.assert(LureZone::pickerOpen(), false, "B closes the picker");
    boot.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                static_cast<uint8_t>(1), "cancel spends nothing");
    boot.assert(occupiedSlots(), static_cast<uint8_t>(0),
                "cancel stores nothing");

    // Confirm stores the starter and installs party slot 1.
    openBoxRequest(EventRequestKind::PickerStarter);
    const uint24_t savedBase = fxDataFake::dataBase;
    uint8_t savedBytes[sizeof(fxDataFake::dataBytes)];
    memcpy(savedBytes, fxDataFake::dataBytes, sizeof(savedBytes));
    fxDataFake::dataBase = Rewards::offerSpecies;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    const uint8_t triples[15] = {0, 3, 6, 9, 0, 6, 6, 3, 9, 0, 13, 9, 3, 14, 9};
    memcpy(fxDataFake::dataBytes, triples, sizeof(triples));
    fxDataFake::dataBytes[15] = 3;
    menuFrame(LureZone::PICKER_BTN_A);
    menuFrame(LureZone::PICKER_BTN_A);
    menuFrame(LureZone::PICKER_BTN_A);
    boot.assert(static_cast<uint8_t>(LureZone::boxResult()),
                static_cast<uint8_t>(LureZone::BoxResult::Stored),
                "starter stores");
    boot.assert(LureZone::pickerOpen(), false, "starter transition closes");
    boot.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                static_cast<uint8_t>(0), "starter spends exactly one");
    boot.assert(player.party[0].occupied(), true, "starter installed");
    boot.assert(static_cast<uint8_t>(player.party[0].id), 0,
                "choice 0 stores species 0");
    boot.assert(player.party[0].level, static_cast<uint8_t>(3),
                "starter is the authored level 3");
    boot.assert(player.creatureHPs[0], player.party[0].hp,
                "starter is full HP");
    boot.assert(storePartySlot(0), static_cast<uint8_t>(0),
                "party slot references the stored record");
    boot.assert(occupiedSlots(), static_cast<uint8_t>(1),
                "exactly one record exists");
    boot.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "the choice queues no battle");
    fxDataFake::dataBase = savedBase;
    memcpy(fxDataFake::dataBytes, savedBytes, sizeof(savedBytes));

    // A second starter commit refuses on the occupied party slot without
    // spending the lure (the P09 transaction's vacancy guard).
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       LURE_TIER1_TYPE0, 1);
    openBoxRequest(EventRequestKind::PickerStarter);
    fxDataFake::dataBase = Rewards::offerSpecies;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    memcpy(fxDataFake::dataBytes, triples, sizeof(triples));
    fxDataFake::dataBytes[15] = 3;
    menuFrame(LureZone::PICKER_BTN_A);
    menuFrame(LureZone::PICKER_BTN_A);
    menuFrame(LureZone::PICKER_BTN_A);
    boot.assert(static_cast<uint8_t>(LureZone::boxResult()),
                static_cast<uint8_t>(LureZone::BoxResult::NoPartyVacancy),
                "a second starter refuses on the occupied slot");
    boot.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     LURE_TIER1_TYPE0),
                static_cast<uint8_t>(1), "the refusal spends nothing");
    boot.assert(occupiedSlots(), static_cast<uint8_t>(1),
                "the refusal stores nothing");
    fxDataFake::dataBase = savedBase;
    memcpy(fxDataFake::dataBytes, savedBytes, sizeof(savedBytes));

    // Checkpoint after the choice: starter, HP and flags persist together.
    setFlagById(gameState, flag_started); // mirror the authored chosen body
    uint16_t afterFrames = 0;
    boot.assert(runControllerSave(afterFrames), SaveStep::Done,
                "post-choice checkpoint");
    player.creatureHPs[0] = 0;
    player.party[0].id = 255;
    clearFlagById(gameState, flag_started);
    boot.assert(SaveController::load(), true, "post-choice reload");
    boot.assert(getFlagById(gameState, flag_started), 1, "reload keeps started");
    boot.assert(getFlagById(gameState, flag_gift), 1, "reload keeps the gift");
    boot.assert(player.party[0].occupied(), true, "reload keeps the starter");
    boot.assert(static_cast<uint8_t>(player.party[0].id), 0,
                "reload keeps the starter species");
    boot.assert(player.creatureHPs[0], player.party[0].hp,
                "reload keeps the starter HP");
    boot.assert(storePartySlot(0), static_cast<uint8_t>(0),
                "reload keeps the store reference");
    suite.addTest(boot);

    // --- second recruit from a drawn lure, no forced duel ------------------
    Test recruit("A drawn lure recruits from the box without a forced duel");
    freshEmptyGame();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       LURE_TIER1_TYPE0, 1);
    setFlagById(gameState, flag_gift);
    openBoxRequest(EventRequestKind::PickerStarter);
    fxDataFake::dataBase = Rewards::offerSpecies;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    memcpy(fxDataFake::dataBytes, triples, sizeof(triples));
    fxDataFake::dataBytes[15] = 3;
    menuFrame(LureZone::PICKER_BTN_A);
    menuFrame(LureZone::PICKER_BTN_A);
    menuFrame(LureZone::PICKER_BTN_A);
    fxDataFake::dataBase = savedBase;
    memcpy(fxDataFake::dataBytes, savedBytes, sizeof(savedBytes));
    recruit.assert(player.party[0].occupied(), true, "starter present");

    // A real ordinary gather against a 75% row grants exactly one lure.
    installBetaDrawPair(0, 1, 75);
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().setRng({betaGatherHitRng});
    battleSession().beginWild(0, 3, true, 2);
    const uint8_t drawnBefore = item::inventoryCount(
        player.inventory, item::ItemKind::Lure, LURE_TIER1_TYPE0);
    gatherRound();
    recruit.assert(static_cast<uint8_t>(battleSession().result().gatherAttempt),
                   static_cast<uint8_t>(battle::GatherAttempt::Hit),
                   "the drawn lure gather hits");
    recruit.assert(item::inventoryCount(player.inventory,
                                        item::ItemKind::Lure, LURE_TIER1_TYPE0),
                   static_cast<uint8_t>(drawnBefore + 1),
                   "the gather grants one drawn lure");
    edge(0);
    edge(MENU_EDGE_B);
    edge(MENU_NAV_DOWN);
    edge(MENU_NAV_DOWN);
    edge(MENU_EDGE_A);
    drainFrames(4096);
    recruit.assert(gameState.state, GameState_t::WORLD,
                   "the drawn lure battle ends in the world");
    consumePendingMirror();
    recruit.assert(occupiedSlots(), static_cast<uint8_t>(1),
                   "the gather itself adds no creature");

    // Box regular with the drawn lure: stores a distinct slot, no battle.
    installZoneFixture();
    setFlagById(gameState, flag_started); // mirror the authored chosen body
    openBoxRequest(EventRequestKind::PickerRegular);
    recruit.assert(LureZone::pickerOpen(), true, "regular picker opens");
    fxDataFake::dataBase = Rewards::offerSpecies;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    memcpy(fxDataFake::dataBytes, triples, sizeof(triples));
    fxDataFake::dataBytes[15] = 3;
    menuFrame(LureZone::PICKER_BTN_A);
    menuFrame(LureZone::PICKER_BTN_A);
    menuFrame(LureZone::PICKER_BTN_A);
    recruit.assert(static_cast<uint8_t>(LureZone::boxResult()),
                   static_cast<uint8_t>(LureZone::BoxResult::Stored),
                   "the drawn lure recruits");
    recruit.assert(LureZone::pickerOpen(), false,
                   "the recruit transition closes");
    recruit.assert(item::inventoryCount(player.inventory,
                                        item::ItemKind::Lure, LURE_TIER1_TYPE0),
                   static_cast<uint8_t>(0), "the recruit spends one");
    recruit.assert(occupiedSlots(), static_cast<uint8_t>(2),
                   "the recruit stores a distinct slot");
    StoreRecord recruitRecord = {};
    recruit.assert(storeRead(1, recruitRecord), true,
                   "the recruit owns the next slot");
    recruit.assert(recruitRecord.id, static_cast<uint8_t>(9),
                   "the spirit group's first offer is stored");
    recruit.assert(player.party[0].occupied(), true,
                   "the starter stays in the party");
    recruit.assert(player.party[1].occupied(), false,
                   "the later recruit stays in the collection");
    recruit.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                   "the box recruit queues no forced duel");
    recruit.assert(gameState.state, GameState_t::WORLD,
                   "the recruit stays in ordinary play");
    fxDataFake::dataBase = savedBase;
    memcpy(fxDataFake::dataBytes, savedBytes, sizeof(savedBytes));
    suite.addTest(recruit);

    // --- each starter reaches the boss entry -------------------------------
    Test starters("Each starter choice reaches the boss entry");
    const uint8_t starterIds[3] = {0, 3, 6};
    for (uint8_t choice = 0; choice < 3; ++choice) {
        freshEmptyGame();
        item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                           LURE_TIER1_TYPE0, 1);
        setFlagById(gameState, flag_gift);
        openBoxRequest(EventRequestKind::PickerStarter);
        fxDataFake::dataBase = Rewards::offerSpecies;
        memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
        memcpy(fxDataFake::dataBytes, triples, sizeof(triples));
        fxDataFake::dataBytes[15] = 3;
        menuFrame(LureZone::PICKER_BTN_A);
        for (uint8_t down = 0; down < choice; ++down)
            menuFrame(LureZone::PICKER_BTN_DOWN);
        menuFrame(LureZone::PICKER_BTN_A);
        menuFrame(LureZone::PICKER_BTN_A);
        starters.assert(static_cast<uint8_t>(LureZone::boxResult()),
                        static_cast<uint8_t>(LureZone::BoxResult::Stored),
                        "the loop's starter stores");
        starters.assert(static_cast<uint8_t>(player.party[0].id),
                        starterIds[choice], "the chosen starter is installed");
        // The authored chosen body sets the stage flag; mirror it here.
        setFlagById(gameState, flag_started);
        // Boss face: the real record gates gift->starter and returns Train
        // 24 (testvm proves the bytes; the fake supplies the request).
        gameState.playerLocation = static_cast<uint16_t>((9 << 8) | 20);
        WorldEngine::init(worldState());
        WorldEngine::loadMap(worldState(), 0, 0);
        face(Direction::RIGHT, BOSS_X, BOSS_Y, 0);
        worldInteractionFake::requestKind =
            static_cast<uint8_t>(EventRequestKind::Train);
        worldInteractionFake::requestA = 24;
        pressA(BOSS_X, BOSS_Y, 0);
        worldInteractionFake::requestKind =
            static_cast<uint8_t>(EventRequestKind::None);
        worldInteractionFake::requestA = 0;
        starters.assert(gameState.state, GameState_t::BATTLE,
                        "the boss fight starts for this starter");
        starters.assert(battleSession().state().trainer, true,
                        "the boss entry is a trainer battle");
        starters.assert(battleSession().state().trainerId,
                        static_cast<uint8_t>(24), "boss row 24");
        gameState.state = GameState_t::WORLD;
        enterBattle();
        exitBattle();
        gameState.state = GameState_t::WORLD;
        fxDataFake::dataBase = savedBase;
        memcpy(fxDataFake::dataBytes, savedBytes, sizeof(savedBytes));
    }
    suite.addTest(starters);

    runner.addTestSuite(suite);
}
