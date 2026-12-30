#pragma once

#include "test.hpp"
#include "src/WorldInteractionFake.hpp"
#include "src/FXDataFake.hpp"
#include "../src/fxdata.h"
#include "../src/GameState.hpp"
#include "../src/engine/game/Gamestate.hpp"
#include "../src/engine/ModeState.hpp"
#include "../src/engine/arena/ArenaShipping.hpp"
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
#include "../src/lib/ReadData.hpp"
#include "../src/player/Player.hpp"
#include "../src/save/Compaction.hpp"
#include "../src/save/FlashBackend.hpp"
#include "../src/save/SaveController.hpp"
#include "../src/save/SaveFile.hpp"
#include "../src/vm/ScriptVM.hpp"
#include "../src/vm/opcodes.hpp"
#include <Arduboy2.h>
#include <string.h>
#include <fstream>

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
    memset(saveState.flags, 0, sizeof(saveState.flags));
    saveState.lastHealer = (10U << 8) | 18U;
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

void saveAll() {
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 512 && gameState.state == GameState_t::SAVING; ++i)
        SaveController::advance();
}

void seedParty() {
    StoreRecord record = {};
    record.id = 0;
    record.exp = levelExpThreshold(8) + 7;
    record.attackMask = 5;
    record.hpEncoded = 4;
    storeWrite(0, record);
    storeAssign(0, 0, 3);
    player.party[0].load(record);
    player.creatureHPs[0] = 3;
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

// The host reads opponent and creature fixtures via tst/src/ReadData.cpp.
// Mirror the real cart window for the remaining Tower reads.
bool loadTowerCart() {
    constexpr uint24_t base = ArenaBouts::rows;
    constexpr uint24_t end = music_shellstone_bay; // first asset after the Tower labels
    static_assert(end - base <= sizeof(fxDataFake::dataBytes), "Tower fits the host cart window");
    fxDataFake::dataBase = base;
    std::ifstream cart("dist/fxdata-data.bin", std::ios::binary);
    cart.seekg(base);
    return static_cast<bool>(cart.read(
        reinterpret_cast<char *>(fxDataFake::dataBytes), end - base));
}

void checkReturn(Test &test, const Player &original) {
    test.assert(saveState.lastHealer, (10U << 8) | 18U, "Tower preserves rest checkpoint");
    test.assert(gameState.state, GameState_t::WORLD, "Tower exit returns to the world");
    test.assert(gameState.playerLocation, (4U << 8) | 12U, "counter location unchanged");
    test.assert(memcmp(&player, &original, offsetof(Player, inventory)), 0,
                "party order, moves, stats, vacancies and HP return exactly");
    test.assert(WorldEngine::pendingBattleResultForTest() == nullptr, true,
                "Tower exit queues no world battle result");
}

void lobbyAndDraft(Test &test) {
    using arena::shipping::update;
    resetAll();
    faceArena();
    const Player empty = player;
    const uint8_t body[] = {static_cast<uint8_t>(EventOpcode::Arena), 2, 0};
    ScriptVm vm = {};
    const EventRequest request = vm.runBody(body, sizeof(body), EventFacts());
    test.assert(request.kind, static_cast<uint8_t>(EventRequestKind::Arena),
                "arena opcode emits the counter request");
    test.assert(request.a, 2, "arena opcode preserves counter ID");
    arenaRequest(request.a);
    worldMovementFake::requestButtons(RIGHT_BUTTON);
    freshFrame();
    test.assert(gameState.state, GameState_t::ARENA, "the world counter opens the lobby");
    test.assert(worldMovementFake::inputCalls(), 0, "counter input consumes the frame");
    arena::shipping::draw();
    test.assert(anyPixel(), true, "lobby draws even without an owned creature");
    update(0);
    update(RIGHT_BUTTON);
    test.assert(gameState.state, GameState_t::ARENA, "empty team cannot start an own run");
    update(MENU_EDGE_A);
    update(MENU_EDGE_A);
    test.assert(player.party[0].occupied(), true, "empty party can pick a rental");
    update(MENU_EDGE_B);
    checkReturn(test, empty);

    seedParty();
    player.creatureHPs[0] = 0;
    const Player fainted = player;
    arena::shipping::request(0);
    update(RIGHT_BUTTON);
    test.assert(gameState.state, GameState_t::ARENA, "all-KO party cannot start an own run");
    update(MENU_EDGE_B);
    checkReturn(test, fainted);

    // The deterministic host RNG selects the first six-species offer.
    const auto *offers = fxDataFake::dataBytes + (Tower::deck - fxDataFake::dataBase);
    for (uint8_t i = 0; i <= 6; ++i) {
        arena::shipping::request(0);
        update(MENU_EDGE_A);
        for (uint8_t step = 0; step < i; ++step) update(DOWN_BUTTON);
        update(MENU_EDGE_A);
        test.assert(player.party[0].id, offers[i % 6], "cycle through the six offers and wrap");
        test.assert(player.party[0].level, 24, "draft loads rentals at level 24");
        if (i == 1) {
            update(LEFT_BUTTON);
            update(MENU_EDGE_A);
            test.assert(player.party[1].id, offers[0], "picking card two does not also scroll");
        }
        update(MENU_EDGE_B);
        checkReturn(test, fainted);
    }
}

void ownRun(Test &test) {
    using arena::shipping::update;
    resetAll();
    faceArena();
    seedParty();
    const Player original = player;
    arena::shipping::request(0);
    update(RIGHT_BUTTON);
    arena::shipping::finishBattle(battle::Outcome::Draw);
    test.assert(gameState.state, GameState_t::ARENA, "draw ends the run at the summary");
    update(RIGHT_BUTTON);
    test.assert(gameState.state, GameState_t::ARENA, "draw cannot advance to a new fight");
    update(MENU_EDGE_B);
    checkReturn(test, original);
    test.assert(player.coins, 0, "draw pays nothing");
    saveAll();
    StoreRecord before{};
    test.assert(storeRead(0, before), true, "stored party member exists");
    memcpy(savedFlash, flashFakeData(), sizeof(savedFlash));
    arena::shipping::request(0);
    update(RIGHT_BUTTON);
    for (uint8_t floor = 1; floor < 5; ++floor) {
        arena::shipping::finishBattle(battle::Outcome::Win);
        update(RIGHT_BUTTON);
    }
    arena::shipping::finishBattle(battle::Outcome::Lose);
    update(MENU_EDGE_B);
    test.assert(gameState.flags[2], 0, "losing to the champion earns no headline");
    checkReturn(test, original);
    test.assert(SaveController::load(), true, "retry from before the first run");
    arena::shipping::request(0);
    update(RIGHT_BUTTON);
    const uint8_t payout[] = {20, 50, 110, 110, 110, 110};
    for (uint8_t floor = 1; floor <= 6; ++floor) {
        test.assert(gameState.state, GameState_t::BATTLE, "own team starts each floor");
        test.assert(arena::shipping::battleActive(), true, "Tower owns the battle callback");
        const auto &state = battleSession().state();
        test.assert(state.trainer, true, "Tower uses trainer battles");
        test.assert(state.trainerId, floor == 5 ? 134 : 122, "champion only on the fifth floor");
        test.assert(state.partyCount[1], 3, "opposing team has three creatures");
        test.assert(state.active[1].level, 24, "opposing lead is level 24");
        test.assert(state.partyCount[0], 1, "own run preserves empty slots");
        test.assert(state.active[0].id, original.party[0].id, "own team keeps its lead");
        test.assert(state.active[0].level, 8, "own team keeps its level");
        test.assert(state.active[0].attackMask, 5, "own team keeps its learned moves");
        test.assert(state.active[0].hp, original.party[0].hp, "each floor begins healed");
        player.creatureHPs[0] = 1;
        arena::shipping::finishBattle(battle::Outcome::Win);
        test.assert(gameState.state, GameState_t::ARENA, "victory returns to the Tower");
        test.assert(arena::shipping::battleActive(), false, "no battle callback on the win page");
        test.assert(gameState.flags[2], floor >= 5 ? 8 : 0, "first champion earns the headline");
        test.assert(player.coins, payout[floor - 1], "one-time floor prizes");
        if (floor == 1) {
            memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
            arena::shipping::draw();
            test.assert(anyPixel(), true, "win page draws the streak");
            update(MENU_EDGE_A);
            test.assert(gameState.state, GameState_t::ARENA, "own run has no rental swaps");
        }
        update(RIGHT_BUTTON);
    }
    bool schedule = true;
    for (uint16_t floor = 7; floor <= 255; ++floor) {
        if (!arena::shipping::battleActive()) {
            schedule = false;
            break;
        }
        schedule &= battleSession().state().trainerId == (floor % 5 == 0 ? 134 : 122);
        arena::shipping::finishBattle(battle::Outcome::Win);
        update(RIGHT_BUTTON);
    }
    test.assert(schedule, true, "every fifth floor through 255 is a champion");
    test.assert(arena::shipping::battleActive(), false, "final floor ends the run");
    test.assert(gameState.state, GameState_t::ARENA, "final score stays until B");
    update(MENU_EDGE_B);
    checkReturn(test, original);
    test.assert(gameState.flags[1], 0x70, "all three arena prize flags are set");
    test.assert(memcmp(savedFlash, flashFakeData(), sizeof(savedFlash)), 0,
                "no journal or checkpoint write during a run");

    saveAll();
    player = Player();
    gameState.flags[1] = 0;
    gameState.flags[2] = 0;
    test.assert(SaveController::load(), true, "party and prizes reload from an explicit save");
    test.assert(player.creatureHPs[0], 3, "Tower healing never leaks into a save");
    test.assert(player.coins, 110, "saved balance includes all three prizes");
    test.assert(gameState.flags[1], 0x70, "prize flags survive reload");
    test.assert(gameState.flags[2], 8, "champion headline survives reload");
    StoreRecord after{};
    test.assert(storeRead(0, after) && sameRecord(before, after), true,
                "stored HP, fractional XP and learned moves survive the run");
}

// Continue from the reloaded own run to verify prize sharing across modes.
void rentalRun(Test &test) {
    using arena::shipping::update;
    // Force one duplicate of the first opponent's lead in the first offer.
    // All six are real rental species. The trade list still comes from the cart.
    const uint8_t offer[] = {45, 41, 46, 79, 99, 85};
    memcpy(fxDataFake::dataBytes + (Tower::deck - fxDataFake::dataBase), offer, sizeof(offer));
    const Player original = player;
    memcpy(savedFlash, flashFakeData(), sizeof(savedFlash));
    arena::shipping::request(0);
    update(MENU_EDGE_A);
    for (uint8_t i = 0; i < 3; ++i) {
        test.assert(gameState.state, GameState_t::ARENA, "draft awaits three picks");
        update(MENU_EDGE_A);
    }
    test.assert(gameState.state, GameState_t::BATTLE, "third pick starts a rental battle");
    test.assert(battleSession().state().partyCount[0], 3, "draft supplies a full party");
    const Player rented = player;
    for (uint8_t i = 0; i < 3; ++i) {
        const auto &member = rented.party[i];
        test.assert(member.level, 24, "each rental is level 24");
        test.assert(member.attackMask, readCreatureMask(member.id), "rental has the species kit");
        for (uint8_t j = 0; j < i; ++j)
            test.assert(member.id != rented.party[j].id, true, "draft removes chosen species");
    }
    const auto &foe = battleSession().state();
    test.assert(foe.active[1].id, rented.party[0].id, "fixture has a duplicate lead");
    const uint8_t incoming = foe.bench[1][0].id;
    arena::shipping::finishBattle(battle::Outcome::Win);
    test.assert(player.coins, 110, "own and rental modes share one-time prizes");
    update(MENU_EDGE_A); // choose opponent
    update(MENU_EDGE_B);
    update(MENU_EDGE_A);
    update(DOWN_BUTTON);
    update(MENU_EDGE_A); // choose outgoing member
    update(MENU_EDGE_B);
    test.assert(gameState.state, GameState_t::ARENA, "back from outgoing returns to opponent");
    test.assert(memcmp(&player, &rented, offsetof(Player, inventory)), 0,
                "cancelling a trade changes no rental");

    update(LEFT_BUTTON); // resumed on slot two, move back to duplicate lead
    update(MENU_EDGE_A);
    update(MENU_EDGE_A);
    test.assert(gameState.state, GameState_t::ARENA, "duplicate opponent cannot be rented twice");
    update(RIGHT_BUTTON);
    update(MENU_EDGE_A); // opponent two, outgoing cursor starts at one
    update(DOWN_BUTTON);
    update(MENU_EDGE_A);
    test.assert(gameState.state, GameState_t::BATTLE, "swapping starts the next fight");
    test.assert(player.party[0].id, rented.party[0].id, "trade keeps slot one");
    test.assert(player.party[1].id, incoming, "trade replaces slot two with the opponent");
    test.assert(player.party[1].attackMask, readCreatureMask(incoming), "trade keeps the kit");
    test.assert(player.party[2].id, rented.party[2].id, "trade keeps slot three");
    for (uint8_t i = 0; i < 3; ++i)
        test.assert(player.creatureHPs[i], player.party[i].hp, "post-trade party starts healed");
    arena::shipping::finishBattle(battle::Outcome::Win);
    update(RIGHT_BUTTON);
    test.assert(gameState.state, GameState_t::BATTLE, "declining a trade continues the streak");
    test.assert(player.party[1].id, incoming, "the traded rental stays until the run ends");
    arena::shipping::finishBattle(battle::Outcome::Lose);
    test.assert(gameState.state, GameState_t::ARENA, "loss reaches run summary");
    update(MENU_EDGE_B);
    checkReturn(test, original);
    test.assert(memcmp(savedFlash, flashFakeData(), sizeof(savedFlash)), 0,
                "renting and trading never write collection records");
    test.assert(speciesStatus(incoming) != 'O', true, "a trade does not grant ownership");
}

} // namespace arena_shipping_test_detail

inline void ArenaShippingSuite(TestRunner &runner) {
    using namespace arena_shipping_test_detail;
    TestSuite suite("Market Tower");
    Test test("Counter, rental swaps and own team streaks");
    const bool loaded = loadTowerCart();
    test.assert(loaded, true, "packed Tower tables are readable");
    if (loaded) {
        lobbyAndDraft(test);
        ownRun(test);
        rentalRun(test);
    }
    suite.addTest(test);
    runner.addTestSuite(suite);
}
