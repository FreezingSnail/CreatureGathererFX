#pragma once
// First-beta ordinary loop — independent refusal and replay device cases (n2rv.2).
//
// Split out of test_beta_area.ino so the end-to-end route keeps its device-flash
// margin. Every case here is independent of the route's authored position/bag
// chain and drives the same shipping code: the pre-gift box refusal, the gift
// repeat talk, the post-completion boss reminder, and the ordinary wild-win
// [[reward.heal]] grant with its real Heal-page spend. The ordinary fresh boot
// pieces reused to obtain the same authored starter and bag are fixtures from
// beta_area_fixture.hpp (the route proves those steps once).
//
// Wired by tst/fxdatatest/test_beta_area_refusals.ino.

#include "beta_area_fixture.hpp"
#include "flag_operand.hpp"

inline void test_beta_area_refusals(FxTest &test) {
    using namespace beta_area_fx_test_detail;
    freshGame();
    pressA(); // dismiss the start cue (asserted by the route sketch)

    // --- box before the gift points at the guide ----------------------------
    walkT(test, Direction::LEFT, 3);
    walkT(test, Direction::UP, 1);
    face(Direction::UP);
    pressA();
    test.expectEq(LureZone::pickerOpen(), 0, F("no early box"));
    test.expectEq(dialogMenu.peek(), true, F("box gated"));

    pressT(test);
    test.expectEq(item::inventoryNonZeroCount(player.inventory), 0, F("no gift"));

    // --- gift repeat talk never duplicates -----------------------------------
    gameState.playerLocation = static_cast<uint16_t>((5 << 8) | 16);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    face(Direction::UP);
    pressT(test); // gift page 1
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("gift"));
    pressA(); // gift page 2
    pressA(); // gift dismissed
    pressT(test); // repeat talk: the gifted branch explains, never duplicates
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("no dup gift"));
    pressA(); // dismiss the explanation

    // --- drive the real box commit so the party below is the route's --------
    // No assertions here: the route's box leg owns that proof. This only
    // reproduces the authored starter/bag state for the independent cases.
    gameState.playerLocation = static_cast<uint16_t>((3 << 8) | 9);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    face(Direction::UP);
    pressA(); // picker
    menuEdge(A_BUTTON); // preview
    menuEdge(A_BUTTON); // confirm screen
    menuEdge(A_BUTTON); // commit: chosen dispatch + close
    pressA(); // chosen page 2
    pressA(); // chosen dismissed

    // --- completion reminder say only, never another battle -----------------
    // The route proves the real boss win sets the flag; here the flag is set
    // directly (a fixture substitution) so the replay branch is the only path
    // under test. This leaves the same post-completion state the route's
    // independent wild-win case ran in.
    setFlagById(gameState, flag_beta_complete);
    gameState.playerLocation = static_cast<uint16_t>((9 << 8) | 20);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::RIGHT);
    pressT(test);
    test.expectEq(gameState.state, GameState_t::WORLD, F("no rematch"));
    pressA(); // dismiss the reminder

    // --- ordinary wild win banks and spends the authored heal ---------------
    // The boss is a trainer win and grants no heal; this ordinary non-gatherable
    // KO runs the real terminal edge and grants both authored [[reward.heal]]
    // entries through the live bag. A later duel then spends the first one from
    // the real Heal page.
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

    test.report(F("test_beta_area_refusals"));
}
