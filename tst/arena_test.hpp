#pragma once

#include "test.hpp"
#include "src/WorldInteractionFake.hpp"
#include "fxdatatest/duel_test_pair.hpp"
#include "../src/GameState.hpp"
#include "../src/engine/game/Gamestate.hpp"
#include "../src/engine/ModeState.hpp"
#include "../src/engine/arena/ArenaShipping.hpp"
#include "../src/engine/battle/BattleFlow.hpp"
#include "../src/engine/battle/BattleSession.hpp"
#include "../src/engine/menu/CollectionMenu.hpp"
#include "../src/engine/menu/InventoryMenu.hpp"
#include "../src/engine/world/FieldSource.hpp"
#include "../src/engine/world/LureStation.hpp"
#include "../src/engine/world/LureZone.hpp"
#include "../src/engine/world/World.hpp"
#include "../src/creature/LevelCurve.hpp"
#include "../src/flags/flag_bit_array.hpp"
#include "../src/item/Inventory.hpp"
#include "../src/lib/FxReadCounter.hpp"
#include "../src/lib/ReadData.hpp"
#include "../src/lib/Type.hpp"
#include "../src/player/Player.hpp"
#include "../src/save/Compaction.hpp"
#include "../src/save/FlashBackend.hpp"
#include "../src/save/SaveController.hpp"
#include "../src/save/SaveFile.hpp"
#include "../src/vm/ScriptVM.hpp"
#include "../src/vm/opcodes.hpp"
#include <Arduboy2.h>
#include <string.h>

namespace arena_shipping_test_detail {

uint8_t savedFlash[32768];

void resetAll() {
    flashFakeReset();
    storeFresh();
    player = Player();
    for (uint8_t i = 0; i < 3; ++i) player.clearSlot(i);
    item::inventoryClear(player.inventory);
    item::keyItemsClear(player.keyItems);
    FieldSource::reset();
    LureStation::reset();
    LureZone::closePicker();
    LureZone::clear();
    shopMenuReset();
    dialogMenu.clear();
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    gameState = GameState();
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = static_cast<uint16_t>((4U << 8) | 12U);
    for (uint8_t i = 0; i < 6 && collectionMenuWorldOpen(); ++i)
        collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    worldInteractionFake::reset();
    worldMovementFake::reset();
    arena::shipping::reset();
}

void faceArena() {
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags =
        static_cast<uint8_t>(Direction::RIGHT);
}

void arenaRequest(uint8_t boutId) {
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Arena);
    worldInteractionFake::requestA = boutId;
}

void freshFrame() {
    worldInteractionFake::pressedA = true;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pressedA = false;
}

void buttonFrame(uint8_t edges) {
    worldInteractionFake::pickerButtons = edges;
    worldInteractionFake::pressedA = false;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pickerButtons = 0;
}

void saveAll() {
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 512 && gameState.state == GameState_t::SAVING; ++i)
        SaveController::advance();
}

void liveParty(uint8_t species, uint8_t level, bool assignStore) {
    StoreRecord record = {};
    record.id = species;
    record.exp = levelExpThreshold(level);
    record.attackMask = readCreatureMask(species);
    if (assignStore) {
        uint8_t slot = 255;
        storeAdd(record, slot);
        storeAssign(0, slot, 0);
    }
    player.party[0].load(record);
    player.creatureHPs[0] = player.party[0].hp;
    player.clearSlot(1);
    player.clearSlot(2);
    if (assignStore) storeAssign(0, 0, player.creatureHPs[0]);
}

bool sameRecord(const StoreRecord &a, const StoreRecord &b) {
    return a.id == b.id && a.exp == b.exp && a.attackMask == b.attackMask &&
           a.hpEncoded == b.hpEncoded && a.reserved[0] == b.reserved[0] &&
           a.reserved[1] == b.reserved[1] && a.reserved[2] == b.reserved[2];
}

bool anyPixel() {
    for (uint16_t i = 0; i < 1024; ++i)
        if (Arduboy2Base::sBuffer[i] != 0) return true;
    return false;
}

} // namespace arena_shipping_test_detail

inline void ArenaShippingSuite(TestRunner &runner) {
    using namespace arena_shipping_test_detail;
    TestSuite suite("AR-2 arena shipping runtime");
    Test test("AR-2 arena runtime outcomes");

    // Opcode/request decode plus World transition through the shared World
    // request seam: the world location survives entry and pre-battle B exit.
    resetAll();
    faceArena();
    liveParty(0, 8, false);
    {
        const uint8_t body[] = {
            static_cast<uint8_t>(EventOpcode::Arena), 3, 0};
        ScriptVm vm = {};
        EventRequest request = vm.runBody(body, sizeof(body), EventFacts());
        test.assert(request.kind, static_cast<uint8_t>(EventRequestKind::Arena),
                    "arena opcode decodes to Arena request");
        test.assert(request.a, static_cast<uint8_t>(3),
                    "arena request carries bout id");
        test.assert(request.b, static_cast<uint8_t>(0),
                    "arena request b zero");
        test.assert(request.c, static_cast<uint8_t>(0),
                    "arena request c zero");
    }
    const uint16_t entryLocation = gameState.playerLocation;
    const uint8_t entryCoins = player.coins;
    const uint8_t entryFlags = gameState.flags[0];
    arenaRequest(0);
    freshFrame();
    test.assert(static_cast<uint8_t>(gameState.state),
                static_cast<uint8_t>(GameState_t::ARENA),
                "world arena request enters ARENA");
    test.assert(arena::shipping::worldOverlayOpen(), false,
                "accepted arena request is pre-battle, not refusal");
    test.assert(gameState.playerLocation, entryLocation,
                "arena entry keeps overworld location");
    arena::shipping::update(MENU_EDGE_B);
    test.assert(static_cast<uint8_t>(gameState.state),
                static_cast<uint8_t>(GameState_t::WORLD),
                "pre-battle B returns to world");
    test.assert(gameState.playerLocation, entryLocation,
                "pre-battle B keeps overworld location");
    test.assert(player.coins, entryCoins, "pre-battle B keeps coins");
    test.assert(gameState.flags[0], entryFlags, "pre-battle B keeps flags");
    test.assert(player.party[0].id, static_cast<uint8_t>(0),
                "pre-battle B keeps party");
    test.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "pre-battle B queues no battle result");

    // Empty and all-KO parties refuse with a world-owned page and no state,
    // movement, mode or save mutation. A held direction cannot leak through
    // the request frame, and a fresh A/B dismisses the page.
    resetAll();
    faceArena();
    const uint16_t refusalLocation = gameState.playerLocation;
    const uint8_t refusalFlags = gameState.flags[0];
    const uint8_t refusalCoins = player.coins;
    worldMovementFake::requestButtons(RIGHT_BUTTON);
    arenaRequest(0);
    freshFrame();
    test.assert(static_cast<uint8_t>(gameState.state),
                static_cast<uint8_t>(GameState_t::WORLD),
                "empty party refusal stays in WORLD");
    test.assert(arena::shipping::worldOverlayOpen(), true,
                "empty party shows refusal page");
    test.assert(worldMovementFake::inputCalls(), static_cast<uint16_t>(0),
                "refusal frame consumes no movement input");
    test.assert(gameState.playerLocation, refusalLocation,
                "empty party refusal keeps location");
    test.assert(player.coins, refusalCoins, "empty party refusal keeps coins");
    test.assert(gameState.flags[0], refusalFlags,
                "empty party refusal keeps flags");
    test.assert(player.canFight(), false, "refusal leaves party empty");
    arena::shipping::worldOverlayDraw();
    buttonFrame(LureZone::PICKER_BTN_B);
    test.assert(arena::shipping::worldOverlayOpen(), false,
                "fresh A/B dismisses refusal page");
    test.assert(static_cast<uint8_t>(gameState.state),
                static_cast<uint8_t>(GameState_t::WORLD),
                "dismissed refusal stays in WORLD");
    test.assert(gameState.playerLocation, refusalLocation,
                "dismissed refusal keeps location");

    resetAll();
    faceArena();
    liveParty(0, 8, false);
    for (uint8_t i = 0; i < 3; ++i) player.creatureHPs[i] = 0;
    arenaRequest(0);
    freshFrame();
    test.assert(arena::shipping::worldOverlayOpen(), true,
                "all-KO party shows refusal page");
    test.assert(static_cast<uint8_t>(gameState.state),
                static_cast<uint8_t>(GameState_t::WORLD),
                "all-KO refusal stays in WORLD");
    test.assert(gameState.playerLocation, refusalLocation,
                "all-KO refusal keeps location");
    buttonFrame(LureZone::PICKER_BTN_A);
    test.assert(arena::shipping::worldOverlayOpen(), false,
                "all-KO refusal dismisses");

    // Start uses the player's actual party and the fixture bout's trainer row;
    // first Win sets its flag and pays reward clamped at 255; repeat rematch is
    // allowed, pays 0 and leaves the flag set; no XP/evolution or save occurs.
    resetAll();
    faceArena();
    liveParty(0, 8, true);
    SaveController::seedParty();
    player.coins = 250;
    saveAll();
    SaveFile beforeSave = {};
    test.assert(saveFileLoad(beforeSave), true, "arena baseline save loads");
    StoreRecord storedBefore = {};
    storeRead(0, storedBefore);
    memcpy(savedFlash, flashFakeData(), sizeof(savedFlash));
    const uint16_t arenaReturnLocation = gameState.playerLocation;
    arena::shipping::request(0);
    test.assert(static_cast<uint8_t>(gameState.state),
                static_cast<uint8_t>(GameState_t::ARENA),
                "arena request enters ARENA");
    arena::shipping::update(MENU_EDGE_A);
    test.assert(static_cast<uint8_t>(gameState.state),
                static_cast<uint8_t>(GameState_t::BATTLE),
                "pre-battle A starts battle");
    test.assert(battleSession().state().trainer, static_cast<uint8_t>(1),
                "arena duel is a trainer battle");
    test.assert(battleSession().state().trainerId, static_cast<uint8_t>(0),
                "bout 0 uses fixture trainer row 0");
    test.assert(battleSession().state().partyCount[0], static_cast<uint8_t>(1),
                "arena uses actual player party");
    test.assert(battleSession().state().active[0].id, static_cast<uint8_t>(0),
                "arena active member is live party species");
    test.assert(arena::shipping::battleActive(), true,
                "arena owns the active battle callback");
    arena::shipping::finishBattle(battle::Outcome::Win);
    test.assert(static_cast<uint8_t>(gameState.state),
                static_cast<uint8_t>(GameState_t::ARENA),
                "first win shows arena outcome page");
    test.assert(gameState.getFlag(0, 0x20), true,
                "first win sets bout flag");
    test.assert(player.coins, static_cast<uint8_t>(255),
                "first win clamps reward at 255");
    test.assert(arena::shipping::battleActive(), false,
                "outcome page is not battle-active");
    memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
    arena::shipping::draw();
    test.assert(anyPixel(), true, "outcome page draws pixels");
    test.assert(memcmp(savedFlash, flashFakeData(), sizeof(savedFlash)), 0,
                "no save write inside ARENA outcome");
    test.assert(static_cast<uint8_t>(gameState.state) !=
                    static_cast<uint8_t>(GameState_t::SAVING),
                true, "ARENA never enters SAVING");
    StoreRecord storedAfterWin = {};
    storeRead(0, storedAfterWin);
    test.assert(sameRecord(storedBefore, storedAfterWin), true,
                "arena win grants no XP and no evolution");
    test.assert(player.party[0].id, static_cast<uint8_t>(0),
                "arena win leaves species unchanged");
    test.assert(player.party[0].level, static_cast<uint8_t>(8),
                "arena win leaves level unchanged");
    arena::shipping::update(MENU_EDGE_A);
    test.assert(static_cast<uint8_t>(gameState.state),
                static_cast<uint8_t>(GameState_t::WORLD),
                "outcome A returns to world");
    test.assert(memcmp(savedFlash, flashFakeData(), sizeof(savedFlash)), 0,
                "return to world performs no save");
    test.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "arena win queues no world result");

    // Rematch: flag already set, pays 0 and leaves flag/state unchanged.
    player.coins = 80;
    arena::shipping::request(0);
    arena::shipping::update(MENU_EDGE_A);
    test.assert(battleSession().isActive(), true,
                "arena rematch starts a new duel");
    test.assert(player.coins, static_cast<uint8_t>(80),
                "rematch start pays nothing");
    arena::shipping::finishBattle(battle::Outcome::Win);
    test.assert(player.coins, static_cast<uint8_t>(80),
                "repeat win pays zero");
    test.assert(gameState.getFlag(0, 0x20), true,
                "repeat win keeps bout flag set");
    test.assert(static_cast<uint8_t>(gameState.state),
                static_cast<uint8_t>(GameState_t::ARENA),
                "repeat win shows outcome page");
    test.assert(memcmp(savedFlash, flashFakeData(), sizeof(savedFlash)), 0,
                "repeat win performs no save");
    arena::shipping::update(MENU_EDGE_B);
    test.assert(static_cast<uint8_t>(gameState.state),
                static_cast<uint8_t>(GameState_t::WORLD),
                "repeat outcome B returns to world");
    test.assert(gameState.playerLocation, arenaReturnLocation,
                "arena return keeps overworld location");

    // Explicit world save after arena reflects exactly flags, coins and
    // the fixture lead opponent's seen-status byte.
    saveAll();
    SaveFile afterSave = {};
    test.assert(saveFileLoad(afterSave), true, "post-arena save loads");
    uint8_t beforeBytes[SAVE_SNAPSHOT_BYTES];
    uint8_t afterBytes[SAVE_SNAPSHOT_BYTES];
    saveFileEncode(beforeSave, 0, beforeBytes, SAVE_SNAPSHOT_BYTES);
    saveFileEncode(afterSave, 0, afterBytes, SAVE_SNAPSHOT_BYTES);
    uint8_t diffs = 0;
    bool onlyExpected = true;
    for (uint8_t i = 0; i < SAVE_SNAPSHOT_BYTES; ++i) {
        if (beforeBytes[i] == afterBytes[i]) continue;
        ++diffs;
        // Check species[6] seen-status: the fixture bout's lead
        // opponent (packed row 0 lead) is recorded seen on entry.
        if (i != 2 && i != offsetof(SaveFile, coins) &&
            i != offsetof(SaveFile, progress) + offsetof(WorldProgress, species) + 6) onlyExpected = false;
    }
    test.assert(onlyExpected, true,
                "post-arena save changes only flags byte 0, coins and lead seen-status");
    test.assert(diffs, static_cast<uint8_t>(3),
                "flags, coins and seen-status are the snapshot diffs");
    test.assert(beforeBytes[2], static_cast<uint8_t>(0),
                "baseline flag byte clear");
    test.assert(afterBytes[2], static_cast<uint8_t>(0x20),
                "saved flag byte has bout bit");
    test.assert(beforeBytes[offsetof(SaveFile, coins)], static_cast<uint8_t>(250),
                "baseline coins snapshot");
    test.assert(afterBytes[offsetof(SaveFile, coins)], static_cast<uint8_t>(80),
                "saved coins snapshot");
    StoreRecord storedAfterSave = {};
    storeRead(0, storedAfterSave);
    test.assert(sameRecord(storedBefore, storedAfterSave), true,
                "explicit save keeps arena-untouched store record");

    // Second fixture bout pays its own 30 coins and sets its own bit; repeat
    // flag bits stay independent.
    resetAll();
    faceArena();
    liveParty(0, 8, true);
    player.coins = 5;
    arena::shipping::request(1);
    arena::shipping::update(MENU_EDGE_A);
    test.assert(battleSession().state().trainerId, static_cast<uint8_t>(1),
                "bout 1 uses fixture trainer row 1");
    arena::shipping::finishBattle(battle::Outcome::Win);
    test.assert(player.coins, static_cast<uint8_t>(35),
                "bout 1 pays its own reward");
    test.assert(gameState.getFlag(0, 0x40), true,
                "bout 1 sets its own flag bit");
    test.assert(gameState.getFlag(0, 0x20), false,
                "bout 1 leaves bout 0 flag clear");
    arena::shipping::update(MENU_EDGE_B);

    // Defeat and Draw dispatch through the existing world defeat result with
    // no coin reward and no flag change; dispatch consumes exactly once.
    for (uint8_t draw = 0; draw < 2; ++draw) {
        resetAll();
        faceArena();
        liveParty(0, 8, true);
        player.coins = 40;
        arenaRequest(0);
        freshFrame();
        arena::shipping::update(MENU_EDGE_A);
        test.assert(static_cast<uint8_t>(gameState.state),
                    static_cast<uint8_t>(GameState_t::BATTLE),
                    "loss setup enters battle");
        arena::shipping::finishBattle(draw ? battle::Outcome::Draw
                                           : battle::Outcome::Lose);
        test.assert(static_cast<uint8_t>(gameState.state),
                    static_cast<uint8_t>(GameState_t::WORLD),
                    "arena loss returns to world immediately");
        test.assert(player.coins, static_cast<uint8_t>(40),
                    "arena loss pays no coins");
        test.assert(gameState.getFlag(0, 0x20), false,
                    "arena loss sets no bout flag");
        const BattleResultFacts *facts =
            WorldEngine::pendingBattleResultForTest();
        test.assert(facts != nullptr, true, "arena loss queues defeat result");
        if (facts != nullptr) {
            test.assert(facts->globalSlot, static_cast<uint8_t>(GLOBAL_DEFEAT),
                        "arena loss queues GLOBAL_DEFEAT");
            test.assert(facts->identity, static_cast<uint8_t>(0),
                        "arena loss defeat identity");
            test.assert(facts->level, static_cast<uint8_t>(0),
                        "arena loss defeat level");
        }
        const uint16_t readBefore = worldInteractionFake::readCount;
        WorldEngine::runMap(worldState());
        test.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                    "defeat dispatch consumes the queued result");
        test.assert(worldInteractionFake::readCount > readBefore, true,
                    "defeat dispatch reads the global slot once");
        const uint16_t readAfter = worldInteractionFake::readCount;
        worldInteractionFake::pressedA = false;
        WorldEngine::runMap(worldState());
        test.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                    "defeat result stays consumed");
        test.assert(worldInteractionFake::readCount, readAfter,
                    "defeat fires once");
    }

    // BattleFlow terminal callback path: a real trainer duel driven to Win
    // invokes the arena callback, pays once, and queues no world result/XP.
    resetAll();
    faceArena();
    liveParty(0, 8, true);
    StoreRecord flowBefore = {};
    storeRead(0, flowBefore);
    arena::shipping::request(0);
    arena::shipping::update(MENU_EDGE_A);
    battle::BattleState &state = battleSession().stateForTest();
    state.active[0].duelTypes = duelPairFromAuthored(Type::FIRE);
    state.active[0].attackMask = static_cast<uint8_t>(
        1u << duel::foldType(static_cast<uint8_t>(Type::SPIRIT)));
    state.active[0].hp = state.active[0].maxHp = 100;
    state.active[1].hp = 1;
    state.partyCount[1] = 1;
    BattleFlow::update(0, arena::shipping::finishBattle);
    BattleFlow::update(MENU_EDGE_A, arena::shipping::finishBattle);
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame)
        BattleFlow::update(0, arena::shipping::finishBattle);
    test.assert(static_cast<uint8_t>(gameState.state),
                static_cast<uint8_t>(GameState_t::ARENA),
                "BattleFlow terminal reaches arena outcome");
    test.assert(gameState.getFlag(0, 0x20), true,
                "BattleFlow arena win sets flag once");
    test.assert(player.coins, static_cast<uint8_t>(20),
                "BattleFlow arena win pays reward once");
    test.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "BattleFlow arena win queues no world result");
    StoreRecord flowAfter = {};
    storeRead(0, flowAfter);
    test.assert(sameRecord(flowBefore, flowAfter), true,
                "BattleFlow arena win awards no XP/evolution");

    suite.addTest(test);
    runner.addTestSuite(suite);
}
