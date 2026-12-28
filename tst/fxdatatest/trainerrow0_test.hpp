#pragma once

#include <string.h>

#include "fxtest.hpp"
#include "src/engine/world/World.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"
#include "src/vm/ScriptVM.hpp"
#include "trainerlowering_test.hpp"

extern SaveFile saveState;

// biug.4 review legs (findings 1 and 4), split from trainerlowering so
// that sketch keeps its original include/link shape: the row-0 greeting
// encounter through WorldEngine::interact, and a real save
// commit -> wipe -> reload round-trip followed by the lowered face.
namespace trainerrow0_fx_test_detail {
using namespace trainerlowering_fx_test_detail;

inline void test_trainerrow0(FxTest &test) {
    ScriptVm vm;
    const uint8_t face[] = {
        op(EventOpcode::IfNotFlag), 2, 0x10, 4, op(EventOpcode::Say), 1, 0, 10,
        op(EventOpcode::IfNotFlag), 2, 0x10, 1, op(EventOpcode::Stop),
        op(EventOpcode::IfDefeated), 0, 4, op(EventOpcode::Say), 1, 0, 11,
        op(EventOpcode::IfDefeated), 0, 1, op(EventOpcode::Stop),
        op(EventOpcode::Say), 1, 0, 12,
        op(EventOpcode::Train), 0,
        op(EventOpcode::End),
    };
    uint8_t len = static_cast<uint8_t>(sizeof(face));
    const uint8_t win[] = {op(EventOpcode::IfTrainer), 1, 3,
                           op(EventOpcode::SetFlag), 2, 0x40,
                           op(EventOpcode::End)};

    // Row-0 greeting encounter (finding 1): dense allocation starts at
    // row 0, so pendingTrainer==0 must still mean "challenge queued".
    // Drive the real WorldEngine::interact with a lowered face record
    // (Say greeting, Train 0) through the test-script seam, dismiss the
    // greeting via runMap, and confirm startChallenge(0) entered battle.
    {
        // Reuse the resident world script buffer as the test slot (the
        // seam memcpy's it onto itself) to keep this sketch's static RAM
        // inside the fxtest limit: face record at (12,3), body =
        // Say page 12, Train 0, End, zero-terminated record list.
        resetState();
        player.basic();
        gameState.state = GameState_t::WORLD;
        gameState.playerLocation =
            static_cast<uint16_t>(12u | (4u << 8));
        WorldEngine::init(worldState());
        worldState().motion.directionAndFlags =
            static_cast<uint8_t>(Direction::UP);
        // Slot storage reuses the (already reset) saveState image:
        // world.script overlays motion, so slot[0] would clobber
        // directionAndFlags before facedTile reads it; a static or stack
        // 128 B slot busts this sketch's RAM/stack budgets. Only the
        // first 12 bytes are written (rest zero), so progressBit(0) —
        // which reads saveState.progress at offset 80 — still reads 0.
        uint8_t *row0Slot = reinterpret_cast<uint8_t *>(&saveState);
        memset(row0Slot, 0, 128);
        row0Slot[0] = 2; row0Slot[1] = 12; row0Slot[2] = 3; row0Slot[3] = 5;
        row0Slot[4] = op(EventOpcode::Say); row0Slot[5] = 1;
        row0Slot[6] = 0; row0Slot[7] = 12;
        row0Slot[8] = op(EventOpcode::Train); row0Slot[9] = 0;
        row0Slot[10] = op(EventOpcode::End); row0Slot[11] = 0;
        WorldEngine::setInteractionScriptForTest(row0Slot);
        test.expectEq(gameState.state == GameState_t::WORLD, true,
                      F("row0: world state before interact"));
        arduboy.currentButtonState = A_BUTTON;
        arduboy.previousButtonState = 0;
        WorldEngine::interact();
        arduboy.currentButtonState = arduboy.previousButtonState = 0;
        test.expectEq(gameState.state == GameState_t::WORLD, true,
                      F("row0: greeting queued, battle not yet started"));
        test.expectEq(dialogMenu.peek(), true, F("row0: greeting page kept"));
        // Dismiss the greeting: the queued row-0 challenge must start.
        arduboy.currentButtonState = A_BUTTON;
        arduboy.previousButtonState = 0;
        WorldEngine::runMap(worldState());
        arduboy.currentButtonState = arduboy.previousButtonState = 0;
        test.expectEq(gameState.state == GameState_t::BATTLE, true,
                      F("row0: dismissal starts challenge 0"));
        WorldEngine::clearInteractionScriptForTest();
        exitBattle();
    }

    {
        resetState();
        gameState.state = GameState_t::WORLD;
        WorldEngine::init(worldState());
        WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 0, 1});
        arduboy.previousButtonState = 0;
        arduboy.currentButtonState = A_BUTTON;
        WorldEngine::runMap(worldState());
        const uint8_t pages = dialogMenu.dialogCount;
        test.expectEq(pages > 0 && progressBit(0), true, F("row0: victory queues its reply"));
        arduboy.previousButtonState = A_BUTTON;
        WorldEngine::runMap(worldState());
        test.expectEq(dialogMenu.dialogCount, pages, F("row0: held win edge keeps reply"));
        test.expectEq(gameState.state, GameState_t::WORLD, F("row0: no repeat fight"));
        arduboy.previousButtonState = arduboy.currentButtonState = 0;
        dialogMenu.clear();
    }

    // Reload leg (finding 4): commit a win through the real save path
    // (SaveController snapshot -> flash -> SaveController::load), wipe
    // RAM, reload, and confirm the lowered face revisits with no Train
    // and the declared flag preserved.
    {
        FX::eraseSaveBlock(32);
        FX::waitWhileBusy();
        FX::eraseSaveBlock(48);
        FX::waitWhileBusy();
        storeFresh();
        resetState();
        setFlagById(gameState, 20); // bell
        progressBit(0, true);       // committed defeat bit
        EventFacts winFacts = {};
        winFacts.trainer = 1;
        vm.runBody(win, sizeof(win), winFacts); // declared flag 22
        test.expectEq(saveState.flags[2], static_cast<uint8_t>(0x50),
                      F("reload: bell+declared flags set before save"));
        gameState.state = GameState_t::WORLD;
        SaveController::begin(GameState_t::WORLD);
        for (uint16_t i = 0; i < 4096 && saveInProgress(); ++i) {
            SaveController::advance();
            FX::waitWhileBusy();
        }
        test.expectEq(saveInProgress(), false, F("reload: save completes"));
        // Wipe RAM authority, then reload from flash.
        resetState();
        test.expectEq(progressBit(0), false, F("reload: RAM wiped before load"));
        test.expectEq(SaveController::load(), true, F("reload: save loads"));
        test.expectEq(progressBit(0), true, F("reload: defeat bit preserved"));
        test.expectEq(getFlagById(gameState, 22), true,
                      F("reload: declared flag preserved"));
        test.expectEq(getFlagById(gameState, 20), true,
                      F("reload: bell flag preserved"));
        // Lowered face after reload: revisit page, no Train request.
        dialogMenu.clear();
        test.expectEq(faceSelectsTrain(vm, face, len, 0), false,
                      F("reload: revisit does not retrain"));
        test.expectEq(dialogMenu.pageIndex[0], 11, F("reload: revisit page"));
        // The loaded snapshot itself carries the committed win.
        SaveFile snap = {};
        test.expectEq(saveFileLoad(snap), true, F("reload: snapshot loads"));
        test.expectEq(snap.flags[2], static_cast<uint8_t>(0x50),
                      F("reload: snapshot carries flags"));
        test.expectEq(snap.progress.defeated[0] & 1, 1,
                      F("reload: snapshot keeps defeat bit"));
    }
}

} // namespace trainerrow0_fx_test_detail
