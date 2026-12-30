#pragma once
// First-beta ordinary loop — independent refusal and replay device cases (n2rv.2).
//
// Split out of test_beta_area.ino so the end-to-end route keeps its device-flash
// margin. Every case here is independent of the route's authored position/bag
// chain and drives the same shipping code: the pre-gift box refusal, the gift
// repeat talk, the post-completion boss reminder, and the ordinary wild-win
// XP-only grant, then the existing Heal-page spend using a seeded tonic. The ordinary fresh boot
// pieces reused to obtain the same authored starter and bag are fixtures from
// beta_area_fixture.hpp (the route proves those steps once).
//
// Wired by tst/fxdatatest/test_beta_area_refusals.ino.

#include "src/engine/menu/CollectionMenu.hpp"
#include "beta_area_fixture.hpp"
#include "flag_operand.hpp"
#include "src/engine/draw.h"

// Trail captain at (191,18) combines actor GID 250 and floor GID 252.
// Pin the expected composite independently of the rendered map word.
static bool clubCaptainPixelsMatch(uint8_t screenX, uint8_t page0) {
    constexpr uint16_t captainFrame = 563 - 1;
    for (uint8_t page = 0; page < 2; ++page) {
        uint8_t row[16];
        FX::readDataBytes(tiles + captainFrame * 32u + page * 16u, row, sizeof(row));
        if (memcmp(row, Arduboy2Base::sBuffer + (page + page0) * 128 + screenX,
                   sizeof(row)) != 0) return false;
    }
    return true;
}

inline void test_beta_area_refusals(FxTest &test) {
    using namespace beta_area_fx_test_detail;
    freshGame();
    pressA(); // dismiss the start cue (asserted by the route sketch)

    // --- pre-starter boss face: guide cue, never a fight --------------------
    gameState.playerLocation =
        static_cast<uint16_t>(((BOSS_Y + 1) << 8) | BOSS_X);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::UP);
    test.expectEq(pressA(), true, F("boss prestarter"));
    test.expectEq(dialogMenu.peek(), true, F("boss prestarter cue"));
    pressA(); // dismiss the cue
    gameState.playerLocation =
        static_cast<uint16_t>((START_Y << 8) | START_X);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::DOWN);

    // --- box before the gift points at the guide ----------------------------
    walkT(test, Direction::LEFT, 10);
    face(Direction::UP);
    pressA();
    test.expectEq(LureZone::pickerOpen(), 0, F("no early box"));
    test.expectEq(dialogMenu.peek(), true, F("box gated"));

    pressT(test);
    test.expectEq(item::inventoryNonZeroCount(player.inventory), 0, F("no gift"));

    // --- gift repeat talk never duplicates -----------------------------------
    gameState.playerLocation = static_cast<uint16_t>((76 << 8) | 81);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    face(Direction::DOWN);
    pressT(test); // gift page 1
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("gift"));
    test.expectEq(dismissJourneyPages<pressA>(3), true, F("gift pages"));
    // Let both scripted steps finish. Return to the guide before testing
    // repeat talk so the fresh A cannot be consumed by the escort.
    for (uint8_t frame = 0; frame < 32; ++frame) worldFrame(0, 0);
    test.expectEq(gameState.playerLocation, static_cast<uint16_t>((76 << 8) | 83), F("escort"));
    walkT(test, Direction::LEFT, 2);
    face(Direction::DOWN);
    pressT(test);
    test.expectEq(dialogMenu.dialogCount, 1, F("repeat gift hint"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("no dup gift"));
    pressA(); // dismiss the explanation

    // --- drive the real box commit so the party below is the route's --------
    // No assertions here: the route's box leg owns that proof. This only
    // reproduces the authored starter/bag state for the independent cases.
    gameState.playerLocation = static_cast<uint16_t>((98 << 8) | 35);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    face(Direction::UP);
    pressA(); // picker
    menuEdge(A_BUTTON); // preview
    menuEdge(A_BUTTON); // confirm screen
    menuEdge(A_BUTTON); // commit: chosen dispatch + close
    test.expectEq(collectionMenuWorldPage() == CollectionPage::Joined, true, F("starter profile"));
    pressA(); // leave the profile before advancing the chosen text
    pressA(); // chosen page 2
    pressA(); // chosen dismissed

    // --- completion reminder say only, never another battle -----------------
    // The route proves the real boss win sets the flag; here the flag is set
    // directly (a fixture substitution) so the replay branch is the only path
    // under test. This leaves the same post-completion state the route's
    // independent wild-win case ran in.
    setFlagById(gameState, flag_beta_complete);
    gameState.playerLocation = static_cast<uint16_t>(((BOSS_Y + 1) << 8) | BOSS_X);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::UP);
    pressT(test);
    test.expectEq(gameState.state, GameState_t::WORLD, F("no rematch"));
    pressA(); // dismiss the reminder

    // --- club captain rendering/clipping/scroll (B3) ------------------------
    gameState.playerLocation =
        static_cast<uint16_t>((BOSS_Y << 8) | (BOSS_X - 1));
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags =
        static_cast<uint8_t>(Direction::RIGHT);
    drawMapFast(worldState());
    test.expectEq(WorldEngine::moveable(worldState()), false, F("boss blocked"));
    const struct {
        uint16_t loc;
        uint8_t flags;
        uint8_t step;
        uint8_t screenX;
    } bossViews[3] = {
        {static_cast<uint16_t>((BOSS_Y << 8) | (BOSS_X - 1)),
         static_cast<uint8_t>(Direction::RIGHT), 0, 64},
        {static_cast<uint16_t>((BOSS_Y << 8) | (BOSS_X - 4)), 0, 0, 112},
        {static_cast<uint16_t>((BOSS_Y << 8) | (BOSS_X - 1)),
         static_cast<uint8_t>(Direction::LEFT) | (1u << 3), 3, 67},
    };
    for (uint8_t v = 0; v < 3; ++v) {
        gameState.playerLocation = bossViews[v].loc;
        WorldEngine::init(worldState());
        if (bossViews[v].flags != 0)
            worldState().motion.directionAndFlags = bossViews[v].flags;
        worldState().motion.step = bossViews[v].step;
        memset(Arduboy2Base::sBuffer, 0xA5, 1024);
        drawMapFast(worldState());
        test.expectEq(clubCaptainPixelsMatch(bossViews[v].screenX, 4), true,
                      F("boss frame"));
    }

    // --- ordinary wild win remains XP-only ----------------------------------
    // The boss is a trainer win; this ordinary non-gatherable KO exercises the
    // wild_win dispatch and confirms it does not add inventory items.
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
    // Packet .12: the terminal queued the wild_win result; the grants run in
    // the authored body on the next world dispatch frame.
    worldFrame(0, 0);
    test.expectEq(item::inventoryCount(player.inventory,
                                       item::ItemKind::Consumable, 0), 0,
                  F("no heal item"));
    test.expectEq(item::inventoryCount(player.inventory,
                                       item::ItemKind::Consumable, 1), 0,
                  F("no second item"));

    // Ordinary wins do not supply medicine. Seed one tonic so this independent
    // page-use check still exercises the real battle item flow.
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 0, 1);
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
    battleFrame(MENU_EDGE_A); // use the seeded tonic
    drainBattle();
    test.expectEq(battleSession().state().active[0].hp,
                  static_cast<uint8_t>(duelMax - 20 + 16 -
                                       battleSession().state().damage[0]),
                  F("seeded tonic heals"));

    test.report(F("test_beta_area_refusals"));
}
