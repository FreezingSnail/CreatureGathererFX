#pragma once

// Guided-lesson battle frame read-budget check split from test_readcounter
// so the AUDIO=1 device build stays within the flash and static-RAM budgets.
#include "fxtest.hpp"
#include "flag_operand.hpp"
#include "src/common.hpp"
#include "src/globals.hpp"
#include "src/lib/FxRead.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/battle/BattlePanels.hpp"
#include "src/engine/battle/BattlePresets.hpp"
#include "src/engine/battle/BattleScene.hpp"
#include "src/engine/battle/DuelView.hpp"
#include "src/item/Inventory.hpp"

// Packet P12/P11: every frame of an ordinary gatherable wild battle
// (choice, action page, the GATHER commit, the concealed interval, the
// result-entry lure cache and the feedback dwell) is a zero-metadata
// battle frame: transition reads happen only at their approved boundaries
// and the render budget is exactly zero, so no interpreter or FX metadata
// fetch runs per frame (sprite/text/glyph raster transfers are outside
// this budget). The retained GATHER cue pixels themselves are proven in
// duel_ui_test.
extern uint16_t flag_lesson;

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
                              battleSession().result().flags, battleSession().resultSpecies());
    if (battleSession().state().feedback == 0 &&
        modeState.battle.ui.menu.initialized())
        modeState.battle.ui.menu.draw();
}

bool frame(uint8_t edge) {
    FxReadCounter::resetFrame();
    BattleFlow::update(edge);
    const bool updateOk = FxReadCounter::markUpdate();
    renderBattle();
    if (dialogMenu.peek()) dialogMenu.drawPopMenu();
    return updateOk && FxReadCounter::renderExact(0);
}

inline void run(FxTest &test) {
    battle::applyPlayerPreset(player, BattlePresets::opening);
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    setFlagById(gameState, flag_lesson); // entry lesson already seen
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(9, 3, true, 4); // species 9: item 2 at 75%

    bool ok = frame(0) && dialogMenu.dialogCount == 1 &&
              dialogMenu.pageIndex[0] == BattlePanels::Wild + 9;
    ok = frame(MENU_EDGE_A) && ok;
    ok = frame(0) && ok;
    ok = frame(MENU_EDGE_B) && ok;
    ok = frame(MENU_EDGE_A) && ok; // gather commit: deterministic hit
    for (uint16_t frames = 0; frames < 400 && !battleSession().isResultDwell();
         ++frames)
        ok = frame(0) && ok;
    ok = ok && battleSession().isResultDwell() &&
         battleSession().state().feedback ==
             static_cast<uint8_t>(duel::Feedback::Gathered) &&
         battleSession().state().drawn == 1;
    for (uint8_t i = 0; i < 80 && !dialogMenu.peek(); ++i) ok = frame(0) && ok;
    ok = ok && dialogMenu.dialogCount == 1 && dialogMenu.pageIndex[0] == BattlePanels::Hit + 2;
    ok = frame(MENU_EDGE_A) && ok;
    test.expectEq(ok && !dialogMenu.peek(), 1, F("gather and report read 0"));
}

} // namespace readcounter_battle_detail
