#pragma once

#include "fxdatatest/duel_test_pair.hpp"
#include "fxdatatest/flag_operand.hpp"
#include "test.hpp"
#include "src/WorldInteractionFake.hpp"
#include "../src/engine/world/World.hpp"
#include "../src/engine/world/FieldSource.hpp"
#include "../src/engine/world/TileProps.hpp"
#include "../src/engine/world/TilePropertyWindow.hpp"
#include "../src/engine/world/LureZone.hpp"
#include "../src/engine/battle/BattleFlow.hpp"
#include "../src/engine/menu/CollectionMenu.hpp"
#include "../src/engine/menu/InventoryMenu.hpp"
#include "../src/item/Inventory.hpp"
#include "../src/item/ItemIds.hpp"
#include "../src/fxdata.h"
#include "../src/lib/Effect.hpp"
#include "../src/creature/LevelCurve.hpp"
#include "../src/save/Compaction.hpp"
#include "../src/save/FlashBackend.hpp"
#include "../src/save/Journal.hpp"
#include "../src/save/SaveController.hpp"
#include "../src/globals.hpp"
#include "fxdatatest/generated/duel_data.hpp"
#include <cstring>

// Generated flag ids (defined once by the World.cpp include of the flags
// mirror); tests must use the generated symbols, never literal indices.
extern uint16_t flag_shellstone_complete;
extern uint16_t flag_beta_complete;

namespace {
// Seed the RAM property window the way the render path would, so the faced
// tile resolves to the given properties without any FX read on the A press.
void seedFacedProps(WorldTransient &world, int16_t x, int16_t y, uint8_t props) {
    TilePropertyWindow window(world.propertyWindow);
    window.begin(x - 1, y - 1);
    uint16_t row[TilePropertyWindow::WINDOW_WIDTH] = {};
    row[1] = TileProps::packTile(9, props);
    window.writeRow(1, row);
}
}

void WorldInteractionSuite(TestRunner &runner) {
    TestSuite suite = TestSuite("World Interaction");
    Test test = Test(__func__);
    dialogMenu.clear();
    worldInteractionFake::reset();

    gameState.playerLocation = static_cast<uint16_t>((64U << 8) | 7U);
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags = static_cast<uint8_t>(Direction::RIGHT);
    worldInteractionFake::slotBytes[0] = 0xA5;
    worldInteractionFake::pressedA = false;
    WorldEngine::interact();
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(0),
                "A release does not read a script slot");

    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    const uint16_t playerTile = static_cast<uint16_t>((64U << 8) | 7U);
    const uint16_t playerChunk = Chunk::chunkOfLocation(playerTile);
    test.assert(playerChunk, static_cast<uint16_t>(512), "player location selects chunk 512");
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "one A trigger performs one slot read");
    test.assert(worldInteractionFake::lastAddress,
                Chunk::scriptSlotAddr(worldInteractionFake::scriptsBase, playerChunk),
                "slot address comes from player chunk");
    test.assert(worldInteractionFake::lastAddress > 0x010000, true,
                "high script slot address remains above 16 bits");
    test.assert(worldInteractionFake::lastLength, static_cast<uint8_t>(128),
                "trigger reads exactly one full slot");
    test.assert(worldInteractionFake::lastScript == worldState().script, true,
                "slot read targets the world union buffer");
    test.assert(worldInteractionFake::runFirstByte, static_cast<uint8_t>(0xA5),
                "VM receives bytes injected into the world buffer");
    test.assert(worldState().motion.directionAndFlags,
                static_cast<uint8_t>(Direction::RIGHT),
                "interaction restores persistent facing after slot use");
    test.assert(worldInteractionFake::currentTile, playerTile,
                "VM receives the player tile");
    test.assert(worldInteractionFake::targetTile,
                static_cast<uint16_t>((64U << 8) | 8U),
                "right-facing target increments x without changing row");

    worldInteractionFake::reset();
    dialogMenu.clear();
    gameState.playerLocation = static_cast<uint16_t>((64U << 8) | 15U);
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags = static_cast<uint8_t>(Direction::UP);
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "up-facing interaction reads a slot");
    test.assert(worldInteractionFake::targetTile,
                static_cast<uint16_t>((63U << 8) | 15U),
                "up-facing target decrements y");

    worldInteractionFake::reset();
    gameState.playerLocation = static_cast<uint16_t>((64U << 8) | 7U);
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags = static_cast<uint8_t>(Direction::DOWN);
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "down-facing interaction reads a slot");
    test.assert(worldInteractionFake::targetTile,
                static_cast<uint16_t>((65U << 8) | 7U),
                "down-facing target increments y");

    worldInteractionFake::reset();
    gameState.playerLocation = static_cast<uint16_t>((64U << 8) | 7U);
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags = static_cast<uint8_t>(Direction::LEFT);
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "left-facing interaction reads a slot");
    test.assert(worldInteractionFake::targetTile,
                static_cast<uint16_t>((64U << 8) | 6U),
                "left-facing target decrements x");

    worldInteractionFake::reset();
    gameState.playerLocation = 0;
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags = static_cast<uint8_t>(Direction::LEFT);
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(0),
                "signed edge bounds reject a wrapped left target");

    worldInteractionFake::reset();
    gameState.playerLocation = static_cast<uint16_t>((20U << 8) | 20U);
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags = static_cast<uint8_t>(Direction::DOWN);
    dialogMenu.pushScriptPage(1, false);
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(0),
                "open dialog prevents retriggering a script");
    WorldEngine::runMap(worldState());
    test.assert(dialogMenu.peek(), false, "A pops an active dialog");
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(0),
                "A-pop does not read another script slot");

    // The pump locker shares the same A edge as scripted encounters.
    worldInteractionFake::reset();
    worldProgress() = {};
    player.inventory.consumables[0] = 0;
    gameState.playerLocation = (124u << 8) | 23u;
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags = static_cast<uint8_t>(Direction::UP);
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(FieldSource::dialogOpen(), true, "chest opens a result page");
    test.assert(player.inventory.consumables[0], 1, "A grants the locker reward");
    test.assert(worldOverlayRows.bag.view.itemCount, 1, "reward page caches one item");
    test.assert(worldInteractionFake::readCount, 0, "chest consumes the face edge");
    FieldSource::dismiss();
    WorldEngine::interact();
    test.assert(player.inventory.consumables[0], 1, "repeat A cannot duplicate loot");
    worldProgress() = {};

    // --- Packet .8: World consumes the VM EventRequest directly ------------
    // The fake seam returns one preset request per dispatch; World must
    // apply Warp/Picker/Train itself (after restoring motion) and treat
    // None, Wild and UnhandledEffect as explicit no-ops. These cases prove
    // the consumption switch, not the shipped map records: the device
    // scripts suite proves guide/door records on the real cart, and the
    // box/plant/rest sections below preset the requests their records
    // yield (packet .10 migrated box/plant; the boss still intercepts
    // natively and never reaches this switch).
    {
        constexpr uint8_t requestTrainerId =
            static_cast<uint8_t>((opponent_seed_24 - opponent_seeds) / 9);
        auto faceOpenTile = []() {
            gameState.playerLocation = static_cast<uint16_t>((64U << 8) | 7U);
            WorldEngine::init(worldState());
            worldState().motion.directionAndFlags =
                static_cast<uint8_t>(Direction::RIGHT);
        };
        auto dispatchRequest = []() {
            worldInteractionFake::pressedA = true;
            WorldEngine::interact();
        };

        // Warp: applied by World after motion restoration.
        dialogMenu.clear();
        LureZone::closePicker();
        worldInteractionFake::reset();
        faceOpenTile();
        worldInteractionFake::requestKind =
            static_cast<uint8_t>(EventRequestKind::Warp);
        worldInteractionFake::requestA = 3;
        worldInteractionFake::requestB = 4;
        dispatchRequest();
        test.assert(gameState.playerLocation,
                    static_cast<uint16_t>((4U << 8) | 3U),
                    "World applies a returned warp request");
        test.assert(worldState().motion.directionAndFlags,
                    static_cast<uint8_t>(Direction::RIGHT),
                    "warp restores persistent facing");
        test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                    "warp dispatch read exactly one slot");

        // Picker: opened by World from the returned request.
        worldInteractionFake::reset();
        faceOpenTile();
        worldInteractionFake::requestKind =
            static_cast<uint8_t>(EventRequestKind::Picker);
        dispatchRequest();
        test.assert(LureZone::pickerOpen(), true,
                    "World opens the picker from a picker request");
        test.assert(gameState.playerLocation,
                    static_cast<uint16_t>((64U << 8) | 7U),
                    "picker request does not move the player");
        LureZone::closePicker();

        // Train: battle entered by World with the requested trainer row.
        worldInteractionFake::reset();
        gameState.state = GameState_t::WORLD;
        player = Player();
        player.basic();
        faceOpenTile();
        worldInteractionFake::requestKind =
            static_cast<uint8_t>(EventRequestKind::Train);
        worldInteractionFake::requestA = requestTrainerId;
        dispatchRequest();
        test.assert(gameState.state, GameState_t::BATTLE,
                    "World enters battle from a train request");
        test.assert(static_cast<uint8_t>(battleSession().state().trainerId),
                    requestTrainerId,
                    "train request keeps the requested trainer row");
        exitBattle();
        gameState.state = GameState_t::WORLD;

        // UnhandledEffect and Wild: explicit no-ops at .8 (no location,
        // picker, battle or dialog change; motion restored).
        for (uint8_t kind = 0; kind < 2; ++kind) {
            worldInteractionFake::reset();
            faceOpenTile();
            worldInteractionFake::requestKind = kind == 0
                ? static_cast<uint8_t>(EventRequestKind::UnhandledEffect)
                : static_cast<uint8_t>(EventRequestKind::Wild);
            worldInteractionFake::requestA = 6;
            worldInteractionFake::requestB = 3;
            worldInteractionFake::requestC = 1;
            dispatchRequest();
            test.assert(gameState.playerLocation,
                        static_cast<uint16_t>((64U << 8) | 7U),
                        kind == 0 ? "unhandled effect is an explicit no-op"
                                  : "wild has no consumer at .8 and is a no-op");
            test.assert(LureZone::pickerOpen(), false,
                        "no-op request opens no picker");
            test.assert(gameState.state, GameState_t::WORLD,
                        "no-op request enters no battle");
            test.assert(dialogMenu.peek(), false,
                        "no-op request queues no dialog");
            test.assert(worldState().motion.directionAndFlags,
                        static_cast<uint8_t>(Direction::RIGHT),
                        "no-op request restores facing");
        }
    }

    // Packet .10: box and plot are script-owned. Their TSX props no
    // longer intercept anything — with a None preset (the fake VM
    // standing in for a record that yields no request) a faced
    // PROP_SPARE/PROP_PLANTABLE tile reads its script slot once and
    // does nothing, which pins the removal of the native hooks. The
    // cases below preset exactly the requests the real VM yields for
    // the shipped box/plot records (proven on device and in testvm).
    dialogMenu.clear();
    LureZone::closePicker();
    item::inventoryClear(LureZone::inventory());
    worldInteractionFake::reset();
    gameState.playerLocation = static_cast<uint16_t>((64U << 8) | 7U);
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags = static_cast<uint8_t>(Direction::RIGHT);
    seedFacedProps(worldState(), 8, 64, TileProps::PROP_SPARE);
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(LureZone::pickerOpen(), false,
                "spare prop alone no longer opens the picker");
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "box target reads its script slot exactly once");

    // --- First-beta renewable plant plot (packet .10 script) ----------------
    // The authored plot record yields Plant on an empty plot, None while
    // growing (its say+stop runs in the VM), and Harvest(plot, ok) at
    // maturity with ok from the actual bag outcome. World applies those
    // requests here; the real record bytes and say texts are proven in
    // testvm and on device. A mature success adds one authored tier-1
    // lure (FIRST_BETA_HARVEST_ITEM) and resets to planted; a full-bag
    // refusal adds nothing and holds maturity for a retry.
    auto facePlant = []() {
        gameState.playerLocation = static_cast<uint16_t>((64U << 8) | 7U);
        WorldEngine::init(worldState());
        worldState().motion.directionAndFlags = static_cast<uint8_t>(Direction::RIGHT);
        seedFacedProps(worldState(), 8, 64, TileProps::PROP_PLANTABLE);
    };
    auto pressPlant = [](uint8_t kind, uint8_t ok) {
        worldInteractionFake::reset();
        worldInteractionFake::requestKind = kind;
        worldInteractionFake::requestA = FIRST_BETA_PLOT_INDEX;
        worldInteractionFake::requestB = ok;
        worldInteractionFake::pressedA = true;
        WorldEngine::interact();
    };
    auto plantAges = [](uint8_t increments) {
        for (uint8_t i = 0; i < increments; ++i)
            plants.plantStages.increment(FIRST_BETA_PLOT_INDEX);
    };

    // Empty plot: the Plant request plants stage1 at no item cost; the
    // target reads its script slot exactly once (no native shortcut).
    dialogMenu.clear();
    LureZone::closePicker();
    plants = PlantGameState{};
    item::inventoryClear(LureZone::inventory());
    facePlant();
    pressPlant(static_cast<uint8_t>(EventRequestKind::Plant), 0);
    test.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                static_cast<uint8_t>(1), "A on an empty plot plants stage1");
    test.assert(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                     item::lureId(0, 1)),
                static_cast<uint8_t>(0), "planting costs no lure");
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "empty plot reads its script slot once");

    // Growing plot: A is inert (no item, stage held).
    plants = PlantGameState{};
    plantAges(2);
    facePlant();
    pressPlant(static_cast<uint8_t>(EventRequestKind::None), 0);
    test.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                static_cast<uint8_t>(2), "A on a growing plot is inert");
    test.assert(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                     item::lureId(0, 1)),
                static_cast<uint8_t>(0), "growing plot grants nothing");
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "growing plot reads its script slot once");

    // Mature plot: a Harvest(ok) request adds one authored tier-1 lure
    // and resets to planted. The retired base lure is not granted. (The
    // picked-up say itself queues in the VM; device proves its text.)
    plants = PlantGameState{};
    plantAges(3);
    facePlant();
    pressPlant(static_cast<uint8_t>(EventRequestKind::Harvest), 1);
    test.assert(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                     item::lureId(0, 1)),
                static_cast<uint8_t>(1), "mature harvest grants one tier-1 lure");
    test.assert(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                     item::lureId(0, 0)),
                static_cast<uint8_t>(0), "harvest no longer grants the base lure");
    test.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                static_cast<uint8_t>(1), "harvest resets the plot to planted");
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "mature harvest reads its script slot once");

    // Full bag: a Harvest(not-ok) request adds nothing and holds
    // maturity for a retry; the count stays at max. With room again the
    // same mature plot harvests.
    plants = PlantGameState{};
    plantAges(3);
    item::inventoryClear(LureZone::inventory());
    item::inventoryAdd(LureZone::inventory(), item::ItemKind::Lure,
                       item::lureId(0, 1), item::COUNT_MAX);
    facePlant();
    pressPlant(static_cast<uint8_t>(EventRequestKind::Harvest), 0);
    test.assert(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                     item::lureId(0, 1)),
                static_cast<uint8_t>(item::COUNT_MAX), "full bag leaves the count at max");
    test.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                static_cast<uint8_t>(3), "full bag holds the mature plot for retry");
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "full-bag harvest reads its script slot once");

    item::inventoryClear(LureZone::inventory());
    item::inventoryAdd(LureZone::inventory(), item::ItemKind::Lure,
                       item::lureId(0, 1), static_cast<uint8_t>(item::COUNT_MAX - 1));
    pressPlant(static_cast<uint8_t>(EventRequestKind::Harvest), 1);
    test.assert(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                     item::lureId(0, 1)),
                static_cast<uint8_t>(item::COUNT_MAX), "retry after room harvests");
    test.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                static_cast<uint8_t>(1), "retry resets the plot to planted");

    // Two-site plot 1: World consumes the VM's encoded reward (item 4) and
    // count from the generated table; plot 0 state stays independent. A full
    // item-4 bag holds maturity, then a retry with room harvests once.
    plants = PlantGameState{};
    item::inventoryClear(LureZone::inventory());
    for (uint8_t i = 0; i < 3; ++i) plants.plantStages.increment(1);
    facePlant();
    worldInteractionFake::reset();
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Harvest);
    worldInteractionFake::requestA = 1;
    worldInteractionFake::requestB = 1;
    worldInteractionFake::requestC = 5; // plot 1 reward item 4 + 1
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                     item::lureId(1, 1)),
                static_cast<uint8_t>(1), "plot 1 harvest grants item 4");
    test.assert(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                     item::lureId(0, 1)),
                static_cast<uint8_t>(0), "plot 1 harvest grants no item 1");
    test.assert(plants.plantStages.getStage(1), static_cast<uint8_t>(1),
                "plot 1 harvest resets plot 1");
    test.assert(plants.plantStages.getStage(0), static_cast<uint8_t>(0),
                "plot 1 harvest never resets plot 0");

    // Refusal keeps maturity and adds nothing, then retry resets.
    plants = PlantGameState{};
    for (uint8_t i = 0; i < 3; ++i) plants.plantStages.increment(1);
    item::inventoryClear(LureZone::inventory());
    item::inventoryAdd(LureZone::inventory(), item::ItemKind::Lure,
                       item::lureId(1, 1), item::COUNT_MAX);
    facePlant();
    worldInteractionFake::reset();
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Harvest);
    worldInteractionFake::requestA = 1;
    worldInteractionFake::requestB = 0;
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(plants.plantStages.getStage(1), static_cast<uint8_t>(3),
                "plot 1 full-bag refusal holds maturity");
    test.assert(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                     item::lureId(1, 1)),
                static_cast<uint8_t>(item::COUNT_MAX),
                "plot 1 refusal leaves bag at max");
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       item::lureId(1, 1), static_cast<uint8_t>(item::COUNT_MAX - 1));
    worldInteractionFake::reset();
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Harvest);
    worldInteractionFake::requestA = 1;
    worldInteractionFake::requestB = 1;
    worldInteractionFake::requestC = 5;
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                     item::lureId(1, 1)),
                static_cast<uint8_t>(item::COUNT_MAX),
                "plot 1 retry harvests once");
    test.assert(plants.plantStages.getStage(1), static_cast<uint8_t>(1),
                "plot 1 retry resets the plot");
    item::inventoryClear(LureZone::inventory());
    plants = PlantGameState{};
    worldInteractionFake::reset();
    gameState.playerLocation = static_cast<uint16_t>((64U << 8) | 7U);
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags = static_cast<uint8_t>(Direction::RIGHT);
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "ordinary target keeps the VM script read");

    // --- First-beta free rest (faced tile 10,4) -----------------------------
    // Packet .9: rest is the authored face script id14 (`heal; say`), not
    // a native coordinate branch. The player stands at (10,5) facing UP so
    // the target is (10,4). The host fake presets the Heal request the
    // real VM yields for that record (proven on device and in testvm);
    // World consumption here proves the occupied-party heal, boxed-HP
    // preservation and checkpoint interplay end to end on the host seam.
    auto faceRest = []() {
        gameState.playerLocation = static_cast<uint16_t>((5U << 8) | 10U);
        WorldEngine::init(worldState());
        worldState().motion.directionAndFlags = static_cast<uint8_t>(Direction::UP);
    };
    auto presetRestHeal = []() {
        worldInteractionFake::requestKind =
            static_cast<uint8_t>(EventRequestKind::Heal);
    };

    // Empty party: scripted rest heals nobody and reads its slot once.
    dialogMenu.clear();
    LureZone::closePicker();
    worldInteractionFake::reset();
    presetRestHeal();
    player = Player();
    for (uint8_t i = 0; i < 3; ++i) {
        player.party[i].id = 255;
        player.creatureHPs[i] = 0;
    }
    faceRest();
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "rest target reads its VM script slot once");
    test.assert(worldInteractionFake::targetTile,
                static_cast<uint16_t>((4U << 8) | 10U),
                "rest dispatch faces the authored rest tile");
    for (uint8_t i = 0; i < 3; ++i)
        test.assert(player.creatureHPs[i], static_cast<uint8_t>(0),
                    "empty party slot stays empty after rest");

    // One occupied member: only that slot heals to its derived maxHP.
    worldInteractionFake::reset();
    presetRestHeal();
    player = Player();
    for (uint8_t i = 0; i < 3; ++i) {
        player.party[i].id = 255;
        player.creatureHPs[i] = 0;
    }
    player.loadCreature(0, 0);
    player.creatureHPs[0] = 0;
    faceRest();
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(player.creatureHPs[0], player.party[0].hp,
                "single KO member heals to derived maxHP");
    test.assert(player.creatureHPs[1], static_cast<uint8_t>(0),
                "unoccupied slot is not touched");
    test.assert(player.creatureHPs[2], static_cast<uint8_t>(0),
                "second unoccupied slot is not touched");

    // Gapped party: rest heals the occupied slots on both sides of the
    // vacancy and leaves the empty middle slot at zero HP (P01).
    worldInteractionFake::reset();
    presetRestHeal();
    player = Player();
    player.loadCreature(0, 0);
    player.loadCreature(2, 6);
    player.party[1].clearVacancy();
    player.creatureHPs[0] = 0;
    player.creatureHPs[1] = 0;
    player.creatureHPs[2] = 1;
    faceRest();
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    test.assert(player.creatureHPs[0], player.party[0].hp,
                "gap rest heals the member before the vacancy");
    test.assert(player.creatureHPs[1], static_cast<uint8_t>(0),
                "gap rest leaves the vacancy at zero HP");
    test.assert(player.party[1].id, static_cast<uint8_t>(255),
                "gap rest keeps the vacancy identity");
    test.assert(player.creatureHPs[2], player.party[2].hp,
                "gap rest heals the member after the vacancy");

    // Three occupied, partial KO: all heal.
    worldInteractionFake::reset();
    presetRestHeal();
    player = Player();
    player.loadCreature(0, 0);
    player.loadCreature(1, 3);
    player.loadCreature(2, 6);
    player.creatureHPs[0] = 0;
    player.creatureHPs[1] = 1;
    player.creatureHPs[2] = static_cast<uint8_t>(player.party[2].hp - 1);
    faceRest();
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    for (uint8_t i = 0; i < 3; ++i)
        test.assert(player.creatureHPs[i], player.party[i].hp,
                    "every occupied member rests to full HP");

    // Repeated rest is idempotent and still reads its slot exactly once.
    worldInteractionFake::reset();
    presetRestHeal();
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    for (uint8_t i = 0; i < 3; ++i)
        test.assert(player.creatureHPs[i], player.party[i].hp,
                    "repeated rest keeps full HP");
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "repeated rest reads its script slot once");

    // Explicit checkpoint mirrors rested HP; a boxed instance never heals and
    // rest itself consumes no journal capacity.
    flashFakeReset();
    storeFresh();
    player = Player();
    player.basic();
    SaveController::seedParty();
    player.creatureHPs[0] = 0;
    player.creatureHPs[1] = 1;
    player.creatureHPs[2] = static_cast<uint8_t>(player.party[2].hp - 1);
    StoreRecord boxed = {};
    boxed.id = player.party[0].id;
    boxed.exp = levelExpThreshold(player.party[0].level);
    boxed.hpEncoded = 1; // KO boxed instance
    uint8_t boxedSlot = 255;
    test.assert(storeAdd(boxed, boxedSlot), true, "seed boxed KO instance");
    test.assert(storeInstanceHP(boxed), 0, "boxed instance starts KO");
    const uint8_t journalBefore = journalCount();
    faceRest();
    worldInteractionFake::reset();
    presetRestHeal();
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    for (uint8_t i = 0; i < 3; ++i)
        test.assert(player.creatureHPs[i], player.party[i].hp,
                    "rest heals the live party before the checkpoint");
    test.assert(journalCount(), journalBefore,
                "rest consumes no journal capacity");
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) SaveController::advance();
    test.assert(saveInProgress(), false, "rest checkpoint completes");
    for (uint8_t i = 0; i < 3; ++i) player.creatureHPs[i] = 0;
    test.assert(SaveController::load(), true, "rested checkpoint reloads");
    for (uint8_t i = 0; i < 3; ++i)
        test.assert(player.creatureHPs[i], player.party[i].hp,
                    "reloaded party keeps rested full HP");
    StoreRecord restored = {};
    test.assert(storeRead(boxedSlot, restored), true, "boxed instance reloads");
    test.assert(storeInstanceHP(restored), 0,
                "boxed instance never heals from rest");

    // Step 3: a refused instance-record write must not be claimed. Saturate the
    // live pending index so any fresh record write is refused, then prove rest
    // still recovers live HP, publishes no record, and that the next explicit
    // checkpoint mirrors the recovered party HP.
    flashFakeReset();
    storeFresh();
    player = Player();
    player.basic();
    SaveController::seedParty();
    StoreRecord filler = {};
    filler.id = player.party[0].id;
    filler.exp = levelExpThreshold(player.party[0].level);
    filler.hpEncoded = 1;
    for (uint8_t n = 0; n < 13; ++n) {
        uint8_t filled = 255;
        test.assert(storeAdd(filler, filled), true, "fill pending record index");
    }
    StoreRecord refused = filler;
    test.assert(storeWrite(16, refused), false,
                "a fresh instance write is refused at capacity");
    const uint8_t journalAtCapacity = journalCount();
    player.creatureHPs[0] = 0;
    player.creatureHPs[1] = 1;
    player.creatureHPs[2] = static_cast<uint8_t>(player.party[2].hp - 1);
    faceRest();
    worldInteractionFake::reset();
    presetRestHeal();
    worldInteractionFake::pressedA = true;
    WorldEngine::interact();
    for (uint8_t i = 0; i < 3; ++i)
        test.assert(player.creatureHPs[i], player.party[i].hp,
                    "rest recovers live HP while a write would be refused");
    test.assert(journalCount(), journalAtCapacity,
                "rest publishes no instance record under refusal");
    test.assert(storeWrite(16, refused), false,
                "rest leaves the record write still refused");
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) SaveController::advance();
    test.assert(saveInProgress(), false, "checkpoint after refusal completes");
    for (uint8_t i = 0; i < 3; ++i) player.creatureHPs[i] = 0;
    test.assert(SaveController::load(), true, "checkpoint after refusal reloads");
    for (uint8_t i = 0; i < 3; ++i)
        test.assert(player.creatureHPs[i], player.party[i].hp,
                    "next explicit checkpoint mirrors recovered HP");

    dialogMenu.clear();
    worldInteractionFake::pressedA = false;

    // --- packet .9: start global dispatch seam ----------------------------
    // fireStart reads global slot 2048 (start) exactly once and consumes
    // its request. A preset Heal request heals the occupied party (the
    // World consumer), while a None result — the shape load, defeat
    // recovery and battle return leave behind because they never call
    // fireStart — heals nothing. The shipped say-only body and its
    // fresh-only wiring are proven on device / by the beta-area pin.
    player = Player();
    player.loadCreature(0, 0);
    player.creatureHPs[0] = 0;
    worldInteractionFake::reset();
    presetRestHeal();
    WorldEngine::fireStart();
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "fireStart reads exactly one script slot");
    test.assert(worldInteractionFake::runCount, static_cast<uint16_t>(1),
                "fireStart runs exactly one global body");
    test.assert(worldInteractionFake::lastAddress,
                worldInteractionFake::scriptsBase +
                    Chunk::scriptSlotOffset(Chunk::GLOBAL_SCRIPT_SLOT_BASE),
                "fireStart reads the global start slot");
    test.assert(player.creatureHPs[0], player.party[0].hp,
                "fireStart applies a Heal request");
    worldInteractionFake::reset();
    player.creatureHPs[0] = 0;
    WorldEngine::fireStart();
    test.assert(player.creatureHPs[0], static_cast<uint8_t>(0),
                "fireStart with no Heal request heals nothing");

    // --- jp8.11.23: button-driven explicit SAVE from the ordinary world menu --
    // A fresh B opens the root on an idle world, two downs reach SAVE, and A
    // closes the menu and enters SAVING once. The controller then owns the
    // frame until Done returns to WORLD with the menu closed; held A cannot
    // repeat the save and a later fresh B reopens the root.
    flashFakeReset();
    player = Player();
    player.basic();
    SaveController::seedParty();
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = static_cast<uint16_t>((9U << 8) | 12U);
    WorldEngine::init(worldState());
    worldInteractionFake::pickerButtons = 0;
    LureZone::closePicker();
    worldInteractionFake::pickerButtons = INVENTORY_MENU_B;
    WorldEngine::runMap(worldState());
    test.assert(collectionMenuWorldOpen(), true, "fresh B opens the world menu frame");
    worldInteractionFake::pickerButtons = INVENTORY_MENU_DOWN;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pickerButtons = INVENTORY_MENU_DOWN;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pickerButtons = INVENTORY_MENU_A;
    WorldEngine::runMap(worldState());
    test.assert(gameState.state, GameState_t::SAVING, "menu A enters SAVING");
    test.assert(collectionMenuWorldOpen(), false, "menu A closes the world menu");
    test.assert(saveInProgress(), true, "menu A starts the explicit save");
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i)
        SaveController::advance();
    test.assert(saveInProgress(), false, "menu save completes");
    test.assert(gameState.state, GameState_t::WORLD, "menu save returns to WORLD");
    test.assert(collectionMenuWorldOpen(), false, "menu stays closed after the save");
    player = Player();
    test.assert(SaveController::load(), true, "menu save reloads");
    test.assert(gameState.playerLocation, static_cast<uint16_t>((9U << 8) | 12U),
                "menu save reloads the live location");
    worldInteractionFake::pickerButtons = INVENTORY_MENU_B;
    WorldEngine::runMap(worldState());
    test.assert(collectionMenuWorldOpen(), true, "a later fresh B reopens the menu");
    WorldEngine::runMap(worldState());
    test.assert(collectionMenuWorldOpen(), false, "B closes without a save");
    worldInteractionFake::pickerButtons = 0;

    // --- jp8.11.13: fixed first-beta boss and persistent ending --------------
    // The boss is the faced coordinate (21,9) from the only walkable approach
    // (20,9). The appended one-member ardu opponent row is addressed through
    // generated symbols, never a hardcoded packed row.
    constexpr uint8_t bossTrainerId =
        static_cast<uint8_t>((opponent_seed_24 - opponent_seeds) / 9);
    auto faceBoss = []() {
        gameState.playerLocation = static_cast<uint16_t>((9U << 8) | 20U);
        WorldEngine::init(worldState());
        worldState().motion.directionAndFlags =
            static_cast<uint8_t>(Direction::RIGHT);
    };
    auto pressBoss = []() {
        worldInteractionFake::reset();
        worldInteractionFake::pressedA = true;
        WorldEngine::interact();
    };
    // Packet .16: the authored face record owns the boss tile. The host
    // fake stands in for its result — Train(row) while unmet, None
    // (say+stop) once completed; the real bytes run on device.
    auto pressBossTrain = [&]() {
        worldInteractionFake::reset();
        worldInteractionFake::requestKind =
            static_cast<uint8_t>(EventRequestKind::Train);
        worldInteractionFake::requestA = bossTrainerId;
        worldInteractionFake::pressedA = true;
        WorldEngine::interact();
    };

    dialogMenu.clear();
    LureZone::closePicker();
    gameState.state = GameState_t::WORLD;
    clearFlagById(gameState, flag_beta_complete);
    player = Player();
    player.basic();
    player.creatureHPs[0] = static_cast<uint8_t>(player.party[0].hp - 1);
    faceBoss();
    pressBossTrain();
    test.assert(gameState.state, GameState_t::BATTLE,
                "unmet boss starts the fixed trainer fight");
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "boss face slot is read exactly once");
    {
        const battle::BattleState &boss = battleSession().state();
        test.assert(boss.trainer, true, "boss is a trainer");
        test.assert(boss.gatherable, false, "boss gather is unavailable");
        test.assert(static_cast<uint8_t>(boss.trainerId), bossTrainerId,
                    "boss uses the generated ardu trainer row");
        test.assert(boss.partyCount[1], static_cast<uint8_t>(1),
                    "boss party is exactly one member");
        test.assert(boss.active[1].id, static_cast<uint8_t>(31),
                    "boss species is authored ardu");
        test.assert(boss.active[1].level, static_cast<uint8_t>(8),
                    "boss level is authored level 8");
        test.assert(boss.active[0].hp, player.creatureHPs[0],
                    "boss fight uses the current party HP");
        test.assert(DuelFixture::duelTrainerPersona[bossTrainerId],
                    static_cast<uint8_t>(1), "boss row has the authored reader persona");
        test.assert(DuelFixture::duelTrainerRate[bossTrainerId],
                    static_cast<uint8_t>(25), "boss row has the authored read rate");
    }

    // Win: terminal feedback completes before the one-shot flag is recorded.
    {
        battle::BattleState &boss = battleSession().stateForTest();
        boss.active[0].duelTypes = duelPairFromAuthored(static_cast<Type>(Type::FIRE));
        boss.active[0].attackMask = static_cast<uint8_t>(
            1u << duel::foldType(static_cast<uint8_t>(Type::SPIRIT)));
        boss.active[0].hp = boss.active[0].maxHp = 100;
        boss.active[1].hp = 1;
        BattleFlow::update(0); // choice entry owns the pick row
        test.assert(modeState.battle.ui.menu.duelCursor() >= 0, true,
                    "boss pick row is shown");
        BattleFlow::update(MENU_EDGE_B); // trainer: ITEMS action page opens
        test.assert(modeState.battle.ui.menu.duelCursor(), static_cast<int8_t>(-1),
                    "the trainer ITEMS page owns B");
        BattleFlow::update(MENU_EDGE_B); // back to the pick row
        test.assert(modeState.battle.ui.menu.duelCursor(), static_cast<int8_t>(0),
                    "B returns the trainer to the pick row");
        test.assert(getFlagById(gameState, flag_beta_complete), false,
                    "entry and choice do not set completion");
        // The living bench offers SWAP; opening and cancelling the party page
        // must return to the pick row without starting a round.
        uint8_t options = 0;
        for (uint8_t bit = 0; bit < 8; ++bit)
            if (boss.active[0].attackMask & (1u << bit)) ++options;
        test.assert(options, static_cast<uint8_t>(1),
                    "the rigged boss player has one attack option");
        for (uint8_t step = 0; step < options; ++step)
            BattleFlow::update(MENU_NAV_RIGHT);
        BattleFlow::update(MENU_EDGE_A); // open the SWAP party page
        BattleFlow::update(MENU_EDGE_B); // cancel back to the pick row
        test.assert(modeState.battle.ui.menu.duelCursor(),
                    static_cast<int8_t>(options),
                    "cancel returns to the SWAP cell");
        test.assert(battleSession().isResultDwell(), false,
                    "cancel starts no battle round");
        BattleFlow::update(MENU_NAV_RIGHT); // wrap to the attack cell
        BattleFlow::update(MENU_EDGE_A);
        bool flagBeforeTerminal = false;
        for (uint16_t frame = 0;
             frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
            BattleFlow::update(0);
            if (gameState.state == GameState_t::BATTLE &&
                getFlagById(gameState, flag_beta_complete))
                flagBeforeTerminal = true;
        }
        test.assert(flagBeforeTerminal, false,
                    "completion flag waits for terminal feedback");
        test.assert(gameState.state, GameState_t::WORLD,
                    "boss win returns to the world");
        // Packet .16: the win queues trainer_win; the flag is set by the
        // authored body on the next world frame with no further A (the
        // dispatch frame below even carries a poisoned fresh A edge).
        // Mirror the VM leg for the fake None dispatch; real flag/say
        // on device.
        test.assert(getFlagById(gameState, flag_beta_complete), false,
                    "boss win flag waits for trainer_win dispatch");
        const BattleResultFacts *pendingWin =
            WorldEngine::pendingBattleResultForTest();
        test.assert(pendingWin != nullptr &&
                        pendingWin->globalSlot ==
                            static_cast<uint8_t>(GLOBAL_TRAINER_WIN) &&
                        pendingWin->identity == bossTrainerId,
                    true, "boss win queues trainer_win with its row");
        if (pendingWin != nullptr && pendingWin->identity == bossTrainerId)
            setFlagById(gameState, flag_beta_complete);
        worldInteractionFake::reset();
        worldInteractionFake::requestKind =
            static_cast<uint8_t>(EventRequestKind::None);
        worldInteractionFake::pressedA = true; // poisoned return edge
        WorldEngine::runMap(worldState());
        test.assert(WorldEngine::pendingBattleResultForTest() == nullptr,
                    true, "trainer_win dispatched exactly once");
        test.assert(getFlagById(gameState, flag_beta_complete), true,
                    "boss win records completion once");
        test.assert(WorldEngine::location(),
                    static_cast<uint16_t>((9U << 8) | 20U),
                    "ending dispatch needs no extra A and stays put");
    }

    // Completed: the same interaction shows the reminder say and never
    // restarts the fight or repeats the reward (fake None stands for
    // the real say+stop; the packed say runs on device).
    faceBoss();
    pressBoss();
    test.assert(gameState.state, GameState_t::WORLD,
                "completed boss does not restart the trainer fight");
    test.assert(worldInteractionFake::readCount, static_cast<uint16_t>(1),
                "reminder interaction reads the boss slot once");
    pressBoss();
    test.assert(gameState.state, GameState_t::WORLD,
                "repeated completed interaction stays in the world");
    test.assert(getFlagById(gameState, flag_beta_complete), true,
                "completion stays set on repeat");

    test.assert((worldProgress().defeated[bossTrainerId >> 3] & (1u << (bossTrainerId & 7))) != 0,
                true, "trainer victory records the winning row");
    faceBoss();
    pressBossTrain();
    test.assert(gameState.state, GameState_t::WORLD, "a defeated trainer cannot restart");

    // Saving the first victory must leave the next region incomplete.
    flashFakeReset();
    storeFresh();
    player = Player();
    player.basic();
    SaveController::seedParty();
    setFlagById(gameState, flag_beta_complete);
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i)
        SaveController::advance();
    test.assert(saveInProgress(), false, "completion checkpoint completes");
    clearFlagById(gameState, flag_beta_complete);
    test.assert(SaveController::load(), true, "completion checkpoint reloads");
    test.assert(getFlagById(gameState, flag_beta_complete), true,
                "explicit save persists the completion flag");
    test.assert(getFlagById(gameState, flag_shellstone_complete), false,
                "flag_shellstone_complete stays unset after a boss-completion save");
    test.assert(flag_shellstone_complete != flag_beta_complete, true,
                "flag_shellstone_complete is a distinct generated flag from flag_beta_complete");

    // Lose: no flag, existing recovery returns to the authored start, and the
    // same interaction can retry the fight.
    clearFlagById(gameState, flag_beta_complete);
    player = Player();
    player.basic();
    gameState.state = GameState_t::WORLD;
    faceBoss();
    pressBossTrain();
    test.assert(gameState.state, GameState_t::BATTLE,
                "retry after a completed save starts the boss again");
    {
        battle::BattleState &boss = battleSession().stateForTest();
        boss.active[0].duelTypes = duelPairFromAuthored(static_cast<Type>(Type::FIRE));
        boss.active[0].attackMask = static_cast<uint8_t>(
            1u << duel::foldType(static_cast<uint8_t>(Type::FIRE)));
        boss.active[0].hp = boss.active[0].maxHp = 1;
        boss.active[1].hp = boss.active[1].maxHp = 100;
        // A one-member live party makes the first faint terminal instead of
        // promoting a bench member into a winnable fight.
        boss.partyCount[0] = 1;
        for (uint16_t frame = 0; frame < 4096 &&
                                 gameState.state == GameState_t::BATTLE; ++frame) {
            // Keep offering the single authored attack until the boss round
            // finally lands; a WAIT round must not strand the fixture.
            BattleFlow::update(battleSession().awaitingPlayer() ? MENU_EDGE_A : 0);
        }
    }
    test.assert(gameState.state, GameState_t::WORLD, "boss loss returns to world");
    test.assert(getFlagById(gameState, flag_beta_complete), false,
                "loss never sets completion");
    // Packet .11: recovery is the script defeat global dispatched once on
    // the next world frame. The fake Warp request stands for the VM body
    // that already applied heal in-dispatch (mirrored by healParty here;
    // the packed-cart chain is proven on device).
    player.healParty();
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Warp);
    worldInteractionFake::requestA = 12;
    worldInteractionFake::requestB = 4;
    worldInteractionFake::requestC = 0;
    WorldEngine::runMap(worldState());
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    test.assert(WorldEngine::location(), static_cast<uint16_t>((4U << 8) | 12U),
                "boss loss reuses the authored defeat recovery");
    test.assert(player.creatureHPs[0], player.party[0].hp,
                "boss loss recovery heals the occupied party");
    faceBoss();
    pressBossTrain();
    test.assert(gameState.state, GameState_t::BATTLE,
                "the recovered player can retry the same boss");
    exitBattle();
    gameState.state = GameState_t::WORLD;
    // Hygiene: the Train preset + pressed A above must not leak into
    // the next suite's first runMap interact (it would enter a battle).
    worldInteractionFake::reset();

    suite.addTest(test);
    runner.addTestSuite(suite);
}
