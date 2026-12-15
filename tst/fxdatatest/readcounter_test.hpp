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

#if CGFX_AUDIO
#include "src/audio/Audio.hpp"
#include "src/globals.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/SaveController.hpp"
// The vendored engine is C; atm_synth.h supplies the state structs that
// atm_fx_compact.h requires.
extern "C" {
#include "src/audio/atm/atm_synth.h"
#include "src/audio/atm/atm_fx_compact.h"
}
#endif

namespace readcounter_audio_detail {
#if CGFX_AUDIO
inline void run(FxTest &test) {
    audio::begin();

    bool audioReadsSeen = false;
    bool metadataDirty = false;
    for (uint8_t i = 0; i < 100; ++i) {
        FX::display(CLEAR_BUFFER);
        FxReadCounter::resetFrame();
        audio::service();
        if (FxReadCounter::audioCount() != 0) audioReadsSeen = true;
        if (FxReadCounter::count() != 0) metadataDirty = true;
        delay(20);
    }
    test.expectEq(audioReadsSeen, true, F("audio service reads FX data"));
    test.expectEq(metadataDirty, false, F("audio reads stay out of metadata budget"));

    Serial.print(F("audio ticks="));
    Serial.print(atm_fx_compact_state.ticks);
    Serial.print(F(" serviced="));
    Serial.print(atm_fx_compact_state.serviced);
    Serial.print(F(" underruns="));
    Serial.print(atm_fx_compact_state.underruns);
    Serial.print(F(" error="));
    Serial.print(atm_fx_compact_state.error);
    Serial.print(F(" max_service_gap="));
    Serial.println(atm_fx_compact_state.max_service_gap);

    test.expectEq(atm_fx_compact_state.active, 1, F("audio player stays armed"));
    test.expectEq(atm_fx_compact_state.underruns, 0, F("audio loop has no underruns"));
    test.expectEq(atm_fx_compact_state.error, 0, F("audio stream format accepted"));
    test.expectEq(atm_fx_compact_state.max_service_gap <= 10, true,
                  F("audio service gap stays sane"));

    // Blank save sectors: partySlots are 255, so capture needs no store setup.
    gameState.state = GameState_t::WORLD;
    SaveController::begin(GameState_t::WORLD);
    test.expectEq(audio::isPaused(), true, F("save begin pauses audio"));
    for (uint16_t i = 0; i < 256 && gameState.state == GameState_t::SAVING; ++i) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    test.expectEq(gameState.state == GameState_t::SAVING, false,
                  F("save sequence completes"));
    test.expectEq(audio::isPaused(), false, F("save completion resumes audio"));

    // Routing smoke test (not a battle): state transitions select the intended
    // themes, and a bounded result cue falls back to the world theme on its own.
    enterBattle();
    test.expectEq(audio::currentTrack(), MusicTrack_Combat, F("battle entry selects combat"));
    exitBattle();
    test.expectEq(audio::currentTrack(), MusicTrack_Overworld,
                  F("battle exit selects overworld"));
    audio::playResult(MusicTrack_Victory, 2);
    test.expectEq(audio::currentTrack(), MusicTrack_Victory, F("result cue starts"));
    audio::service();
    delay(20);
    audio::service();
    test.expectEq(audio::currentTrack(), MusicTrack_Overworld,
                  F("result cue returns to overworld"));

    audio::playResult(MusicTrack_Defeat, 2);
    test.expectEq(audio::currentTrack(), MusicTrack_Defeat, F("defeat cue starts"));
    audio::service();
    delay(20);
    audio::service();
    test.expectEq(audio::currentTrack(), MusicTrack_Overworld,
                  F("defeat cue returns to overworld"));

    audio::stop();
}
#else
inline void run(FxTest &) {}
#endif
} // namespace readcounter_audio_detail

// Packet .14: every frame of a guided lesson battle (choice with the
// B cue, action page with the A cue, the gather commit, the concealed
// interval and the feedback dwell) is a zero-metadata battle frame:
// the update budget stays at the steady zero and the render budget is
// exactly zero, so no interpreter or FX metadata fetch runs per frame
// (sprite/text/glyph raster transfers are outside this budget). The
// framebuffer cue pixels themselves are proven in duel_ui_test.
namespace readcounter_battle_detail {

uint8_t rngDraws = 0;
uint8_t scriptedRng(uint8_t bound) {
    ++rngDraws;
    return bound == 0 ? 0 : static_cast<uint8_t>((rngDraws - 1) % bound);
}

void renderBattle() {
    battle::BattleScene::draw(battleSession().state(),
                              modeState.battle.ui.menu.duelCursor(),
                              battleSession().duelResultTick(),
                              battleSession().result().flags);
    if (battleSession().state().feedback == 0 &&
        modeState.battle.ui.menu.initialized())
        modeState.battle.ui.menu.draw();
}

bool frame(uint8_t edge) {
    FxReadCounter::resetFrame();
    BattleFlow::update(edge);
    const bool updateOk = FxReadCounter::markUpdate();
    renderBattle();
    return updateOk && FxReadCounter::renderExact(0);
}

inline void run(FxTest &test) {
    battle::applyPlayerPreset(player, BattlePresets::opening);
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(9, 3, true, 4, true); // guided, tier-2 rate

    bool ok = frame(0) && modeState.battle.ui.menu.cueB();
    ok = frame(MENU_EDGE_B) && ok && modeState.battle.ui.menu.cueA();
    ok = frame(MENU_EDGE_A) && ok; // gather commit
    for (uint16_t frames = 0; frames < 400 && !battleSession().isResultDwell();
         ++frames)
        ok = frame(0) && ok;
    ok = ok && battleSession().isResultDwell() &&
         battleSession().state().feedback ==
             static_cast<uint8_t>(duel::Feedback::Gather) &&
         battleSession().state().gather.progress == 4;
    test.expectEq(ok, 1, F("guided battle frames read 0"));
}

} // namespace readcounter_battle_detail

inline void test_readcounter(FxTest &test) {
    uint8_t row[16];
    FxReadCounter::resetFrame();
    test.expectEq(FxReadCounter::markUpdate(), true, F("idle update has zero reads"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0), F("reset count"));

    for (uint8_t i = 0; i < 4; ++i) {
        const uint24_t rowAddress = raw_map_data + static_cast<uint24_t>(i) * 512;
        fx_read_data_bytes(rowAddress, row, sizeof(row));
    }
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(4), F("four row blocks"));
    test.expectEq(FxReadCounter::renderExact(4), true, F("four row budget"));
    test.expectEq(FxReadCounter::renderExact(5), false, F("four is not five"));

    fx_read_data_bytes(raw_map_data + static_cast<uint24_t>(4) * 512, row, sizeof(row));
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
        facts.foeSpecies = 9;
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

    // P10 box preview reads: lure names on open, offer options+names on
    // entry, commit lookups on confirm; moves, B edges, steady frames
    // read nothing (draw-side zero is proven in test_world_bag).
    {
        storeFresh();
        item::inventoryClear(LureZone::inventory());
        item::inventoryAdd(LureZone::inventory(), item::ItemKind::Lure,
                           item::lureId(1, 0), 2);
        FxReadCounter::resetFrame();
        LureZone::openPicker();
        test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(2),
                      F("box open row reads"));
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

    readcounter_battle_detail::run(test);
    readcounter_audio_detail::run(test);
}
