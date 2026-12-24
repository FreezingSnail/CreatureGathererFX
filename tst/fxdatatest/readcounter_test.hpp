#pragma once

#include "fxtest.hpp"
#include "flag_operand.hpp"
#include "src/lib/FxRead.hpp"
#include "src/lib/ReadData.hpp"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/battle/BattlePresets.hpp"
#include "src/engine/battle/BattleScene.hpp"
#include "src/engine/battle/DuelView.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/world/Chunk.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/World.hpp"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/save/Compaction.hpp"
#include "src/fxdata.h"
#include "src/engine/draw.h"
#include "src/vm/ScriptVM.hpp"

extern uint16_t flag_lesson;

inline void test_readcounter(FxTest &test) {
    uint8_t row[16];
    FxReadCounter::resetFrame();
    test.expectEq(FxReadCounter::markUpdate(), true, F("idle update has zero reads"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0), F("reset count"));

    for (uint8_t i = 0; i < 4; ++i) {
        const uint24_t rowAddress = raw_map_data + static_cast<uint24_t>(i) * 512;
        FxRead::bytes(rowAddress, row, sizeof(row));
    }
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(4), F("four row blocks"));
    test.expectEq(FxReadCounter::renderExact(4), true, F("four row budget"));
    test.expectEq(FxReadCounter::renderExact(5), false, F("four is not five"));

    FxRead::bytes(raw_map_data + static_cast<uint24_t>(4) * 512, row, sizeof(row));
    test.expectEq(FxReadCounter::renderExact(4), false, F("extra row fails exact four"));
    test.expectEq(FxReadCounter::renderExact(5), true, F("five row budget"));

    FxReadCounter::resetFrame();
    FxRead::indexed24(CreatureNames::CreatureNames, 0);
    test.expectEq(FxReadCounter::markUpdate(), false, F("lookup fails update budget"));

    FxReadCounter::resetFrame();
    FxRead::indexed24(CreatureNames::CreatureNames, 0);
    test.expectEq(FxReadCounter::transitionExact(1), true, F("table transition exact"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("transition leaves zero update"));

    // Several transitions can occur inside one update; each declaration covers
    // exactly its own reads and a steady frame leaves the allowance untouched.
    FxReadCounter::resetFrame();
    FxRead::indexed24(CreatureNames::CreatureNames, 0);
    test.expectEq(FxReadCounter::transitionExact(1), true, F("first transition exact"));
    FxRead::indexed24(CreatureNames::CreatureNames, 1);
    FxRead::indexed24(CreatureNames::CreatureNames, 2);
    test.expectEq(FxReadCounter::transitionExact(1), false,
                  F("second declaration counts only its delta"));
    FxReadCounter::resetFrame();
    FxRead::indexed24(CreatureNames::CreatureNames, 0);
    FxReadCounter::transitionExact(1);
    FxRead::indexed24(CreatureNames::CreatureNames, 1);
    FxRead::indexed24(CreatureNames::CreatureNames, 2);
    test.expectEq(FxReadCounter::transitionExact(2), true,
                  F("second transition exact"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("two declared transitions stay in the update budget"));
    test.expectEq(FxReadCounter::renderExact(0), true,
                  F("declared transitions leave the render budget empty"));
    FxReadCounter::resetFrame();
    FxRead::indexed24(CreatureNames::CreatureNames, 0);
    test.expectEq(FxReadCounter::transitionExact(0), false,
                  F("an undeclared transition read is visible"));
    FxReadCounter::resetFrame();
    test.expectEq(FxReadCounter::transitionExact(0), true,
                  F("a no-read transition is exact"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("a no-read transition stays steady"));

    // The store-backed swap declares a data-dependent lookup count as one
    // boundary; its device suite still asserts the exact totals.
    FxReadCounter::resetFrame();
    FxRead::indexed24(CreatureNames::CreatureNames, 0);
    FxRead::indexed24(CreatureNames::CreatureNames, 1);
    test.expectEq(FxReadCounter::transitionCurrent(), true,
                  F("variable transition declared"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("variable transition leaves steady zero"));
    test.expectEq(FxReadCounter::renderExact(0), true,
                  F("variable transition leaves render zero"));

    FxReadCounter::resetFrame();
    readCreatureNameAddress(0);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("read from another translation unit counted"));

    // Packet .12/P06: executing the packed wild_win body (slot read
    // declared exactly as readInteractionScript declares it; the
    // heals/xp reward-table reads and the say text-count read inside
    // dispatch declare their own transition shares) is transition work
    // only -- the update and render budgets stay empty, and a following
    // steady frame reads nothing. No battle is driven here; the full
    // dispatch through WorldEngine::runMap is proven by the
    // win_exp/beta_area suites. Global index 1 is wild_win in the P06
    // slot order (the GLOBAL_WILD_WIN constant still names the old
    // order; World wiring lands at P11).
    FxReadCounter::resetFrame();
    {
        uint8_t script[128];
        FxRead::bytes(Chunk::globalScriptSlotAddr(scripts, 1),
                      script, sizeof(script));
        FxReadCounter::transitionExact(1); // mirrors readInteractionScript
        EventFacts facts;
        facts.foeLevel = 3;
        ScriptVm vm;
        vm.runGlobal(script, facts);
    }
    test.expectEq(FxReadCounter::transitionCurrent(), true,
                  F("wild_win dispatch reads are transition reads"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("wild_win dispatch leaves the update budget"));
    test.expectEq(FxReadCounter::renderExact(0), true,
                  F("wild_win dispatch leaves the render budget"));
    FxReadCounter::resetFrame();
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("steady frame after wild_win dispatch reads nothing"));

    // Packet .13/P06, packet P08, packet P12: the packed battle_open body
    // queues its three lesson pages through the VM battle reader (FX-offset
    // stream, transition reads declared inside the dispatch, no world-slot
    // borrow); the packed draw_miss body executes its say the same way.
    // Steady frames after either dispatch read nothing. Indices are the
    // P06 slot order (battle_open = 6, draw_miss = 8). The lesson flag is
    // cleared first so the dispatch deterministically runs the first-lesson
    // path regardless of earlier suite state.
    FxReadCounter::resetFrame();
    dialogMenu.clear(); // drop the wild_win block's teaching say
    clearFlagById(gameState, flag_lesson);
    {
        ScriptVm vm;
        test.expectEq(vm.runBattleSlot(scripts, 6), static_cast<uint8_t>(3),
                      F("battle_open body queues its lesson pages"));
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(3),
                      F("battle_open queues three instruction pages"));
        dialogMenu.clear();
    }
    test.expectEq(FxReadCounter::transitionCurrent(), true,
                  F("battle_open dispatch reads are transition reads"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("battle_open dispatch leaves the update budget"));
    test.expectEq(FxReadCounter::renderExact(0), true,
                  F("battle_open dispatch leaves the render budget"));
    FxReadCounter::resetFrame();
    {
        ScriptVm vm;
        test.expectEq(vm.runBattleSlot(scripts, 8), static_cast<uint8_t>(1),
                      F("draw_miss body queues one page"));
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                      F("draw_miss queues its retry say"));
        dialogMenu.clear();
    }
    test.expectEq(FxReadCounter::transitionCurrent(), true,
                  F("draw_miss dispatch reads are transition reads"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("draw_miss dispatch leaves the update budget"));
    test.expectEq(FxReadCounter::renderExact(0), true,
                  F("draw_miss dispatch leaves the render budget"));
    FxReadCounter::resetFrame();
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("steady frame after lesson dispatches reads nothing"));

    // P10 box preview reads: raw lure labels need no lookup; offer options+names on
    // entry, commit lookups on confirm; moves, B edges, steady frames
    // read nothing (draw-side zero is proven in test_world_bag).
    {
        storeFresh();
        item::inventoryClear(LureZone::inventory());
        item::inventoryAdd(LureZone::inventory(), item::ItemKind::Lure,
                           item::lureId(1, 0), 2);
        FxReadCounter::resetFrame();
        LureZone::openPicker();
        test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                      F("box open uses raw label addresses"));
        FxReadCounter::resetFrame();
        LureZone::pickerInput(LureZone::PICKER_BTN_A);
        test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(4),
                      F("offer entry reads"));
        FxReadCounter::resetFrame();
        for (uint8_t frame = 0; frame < 3; ++frame) LureZone::pickerInput(0);
        LureZone::pickerInput(LureZone::PICKER_BTN_DOWN);
        test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                      F("steady offer zero"));
        FxReadCounter::resetFrame();
        LureZone::pickerInput(LureZone::PICKER_BTN_B);
        test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                      F("offer B zero"));
        LureZone::pickerInput(LureZone::PICKER_BTN_A);
        FxReadCounter::resetFrame();
        LureZone::pickerInput(LureZone::PICKER_BTN_A); // -> Confirm
        test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                      F("confirm entry zero"));
        FxReadCounter::resetFrame();
        LureZone::pickerInput(LureZone::PICKER_BTN_A); // commit
        test.expectEq(static_cast<uint8_t>(LureZone::boxResult()),
                      static_cast<uint8_t>(LureZone::BoxResult::Stored),
                      F("preview commit stores"));
        test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(2),
                      F("commit reads"));
        test.expectEq(FxReadCounter::markUpdate(), true,
                      F("commit declared"));
        LureZone::pickerInput(LureZone::PICKER_BTN_B);
        test.expectEq(LureZone::pickerOpen(), false, F("flash dismissed"));
        item::inventoryClear(LureZone::inventory());
        LureZone::closePicker();
    }
}
