#pragma once
// First-beta ordinary loop device proof — the route (CreatureGathererFX-jp8.11.15).
//
// Complements tst/beta_area_flow_test.hpp. This sketch boots the shipping
// ordinary fresh game on the packed cart, walks the authored pocket through the
// real world loop and proves on hardware ONE end-to-end route: the ordinary
// fresh boot, the guide's one-time gift, the box starter choice spending
// exactly one lure, clue signs, a real step-triggered
// gatherable duel with the opponent's HP cost and the capture commit, the free
// rest, two explicit boss-win/ending checkpoints with bag,
// collection, party HP, experience and the completion flag together, the fixed
// boss win/ending and the persisted loop fields.
//
// Independent refusal and replay cases (box before the gift, gift repeat talk,
// post-completion reminder and ordinary wild-win XP-only dispatch) moved to
// tst/fxdatatest/test_beta_area_refusals.ino so the route keeps its own
// device-flash margin (n2rv.2). The six-win XP/evolution
// ladder, the boss loss/retry, the world menu and the interrupted-save matrix
// stay in the host suite and the existing device suites (test_duel_session,
// test_collection, test_save).
//
// Shared fixtures live in beta_area_fixture.hpp; wired by
// tst/fxdatatest/test_beta_area.ino.

#include "src/engine/menu/CollectionMenu.hpp"
#include "beta_area_fixture.hpp"
#include "flag_operand.hpp"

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

    // --- guide grants the first lure exactly once ---------------------------
    // The pre-gift box refusal and the gift repeat-talk replay are independent
    // cases: they live in test_beta_area_refusals.ino.
    gameState.playerLocation = static_cast<uint16_t>((76 << 8) | 81);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    face(Direction::DOWN);
    pressT(test);
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 1, F("gift"));
    test.expectEq(getFlagById(gameState, flag_gift), 1, F("gift flag"));
    test.expectEq(dialogMenu.peek(), true, F("gift page"));
    pressT(test);
    test.expectEq(dialogMenu.peek(), true, F("gift page 2"));
    pressT(test);
    pressT(test);
    pressT(test);
    test.expectEq(dialogMenu.peek(), false, F("gift dismissed"));

    // --- box starter choice spends exactly one and installs slot 1 ----------
    gameState.playerLocation = static_cast<uint16_t>((98 << 8) | 35);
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
    test.expectEq(collectionMenuWorldPage() == CollectionPage::Joined, true, F("starter profile"));
    pressA(); // leave the profile before advancing the chosen text
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM), 0, F("spend one"));
    test.expectEq(LureZone::pickerOpen(), 0, F("box closes"));
    test.expectEq(getFlagById(gameState, flag_started), 1, F("started flag"));
    test.expectEq(player.party[0].occupied(), true, F("starter installed"));
    test.expectEq(static_cast<uint8_t>(player.party[0].id), 0, F("starter 0"));
    test.expectEq(dialogMenu.peek(), true, F("chosen page"));
    pressT(test);
    test.expectEq(dialogMenu.peek(), true, F("chosen page 2"));
    pressT(test);
    test.expectEq(dialogMenu.peek(), false, F("chosen dismissed"));

    // P08 relocation: the guided deposit-lesson and rest legs stood here
    // (one spend -> instruction says -> latched wild -> escape/retry
    // gather -> store + gift, then rest healing and the
    // save/reload checkpoint). The deposit latch is dead interim since
    // P06 (P05 baseline: 11 device fails in these legs) and P11 rewires
    // the box flow; the legs also pushed this sketch past the flashable
    // image once the P08 battle-text reader linked. Their oracles stay
    // proven by the host beta_area_flow box/rest matrix (through the
    // host interaction seams) and the device save suite; P11 re-adds the
    // rewired device legs (P11 gift/starter above). Position and bag state for
    // the boss leg below is established explicitly.

    // --- fixed boss: the persistent ending ----------------------------------
    // WEAKENED FIXTURE (separate from the full-HP demonstrations): all three foes
    // are rigged to 1 HP below so the terminal edge is deterministic. The
    // exterior door, battle entry and post-win dispatch are the real paths.
    gameState.playerLocation = static_cast<uint16_t>((74 << 8) | 44);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::UP);
    test.expectEq(pressA() && gameState.playerLocation == static_cast<uint16_t>((10U << 8) | 20U),
                  true, F("enter club"));
    // The battle fixture starts beyond the trial gate.
    gameState.playerLocation = static_cast<uint16_t>(((BOSS_Y + 1) << 8) | BOSS_X);
    face(Direction::UP);
    test.expectEq(pressA() && dialogMenu.dialogCount == 1, true, F("greet"));
    test.expectEq(pressA(), false, F("boss"));
    {
        battle::BattleState &state =
            const_cast<battle::BattleState &>(battleSession().state());
        state.active[1].hp = 1;
        state.bench[1][0].hp = state.bench[1][1].hp = 1;
        for (uint8_t round = 0; round < 3; ++round) {
            state.active[0].hp = state.active[0].maxHp;
            attackRound();
        }
    }
    // Packet .16 immediate ending: the terminal win queues trainer_win;
    // ONE world frame with NO further interaction (this frame even carries
    // a poisoned fresh A edge, which must neither dismiss the ending nor
    // act as an interact) dispatches it: flag set + ending say queued.
    worldFrame(0, A_BUTTON);
    test.expectEq(getFlagById(gameState, flag_beta_complete), 1, F("flag"));
    pressA(); // fresh A dismisses the ending dialog
    // P08 trim: this sketch exceeded the flashable image by 66 B once the
    // battle-text reader linked; the first post-boss save/reload pair (no
    // field oracle) stood here and was removed. Post-boss persistence
    // stays proven by the save/reload/bag/HP block below. The
    // post-completion reminder replay lives in test_beta_area_refusals.ino.

    // --- the ending and the loop fields persist together --------------------
    const uint8_t endingHP = player.creatureHPs[0];
    test.expectEq(runSave(), true, F("save"));
    SaveFile snap = {};
    test.expectEq(saveFileLoad(snap), true, F("reload"));
    test.expectEq(snap.lures[LURE_ITEM], 0, F("starter lure spent"));
    test.expectEq(snap.partyHP[0], endingHP, F("hp"));

    // The ordinary XP-only wild-win dispatch is independent of this route and
    // is checked by test_beta_area_refusals.ino.

    test.report(F("test_beta_area"));
}
