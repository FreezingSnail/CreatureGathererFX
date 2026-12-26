#pragma once

#include <string.h>

#include "flag_operand.hpp"
#include "fxtest.hpp"
#include "src/save/SaveFile.hpp"
#include "src/vm/ScriptVM.hpp"

extern SaveFile saveState;

// biug.4 Lowering B device leg: the hand-encoded lowered face/win bodies
// (identical widths to the host VM golden fixture and the Tools builder
// emission) run through the real ScriptVm on device, exercising
// IfAllCaptains/IfDefeated -> progressBit and the trainer_win row guard.
namespace trainerlowering_fx_test_detail {

inline uint8_t op(EventOpcode value) { return static_cast<uint8_t>(value); }

inline void resetState() {
    gameState = GameState();
    memset(&saveState, 0, sizeof(saveState));
    dialogMenu.clear();
}

inline bool faceSelectsTrain(ScriptVm &vm, const uint8_t *body, uint8_t length,
                             uint8_t row) {
    EventRequest request = vm.runBody(body, length, EventFacts());
    return request.kind == static_cast<uint8_t>(EventRequestKind::Train) &&
           request.a == row;
}

inline void test_trainerlowering(FxTest &test) {
    ScriptVm vm;
    // Locked hint is the only unlocked branch: !bell(20) say+stop, then the
    // fallback battle row 0 (defeated pair, before-say, train 0).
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

    resetState();
    test.expectEq(faceSelectsTrain(vm, face, len, 0), false,
                  F("locked: no train before bell"));
    test.expectEq(dialogMenu.dialogCount, 1, F("locked: one hint page"));

    // Bell rung, row 0 unbeaten: loss/retry path re-selects the same fight.
    resetState();
    setFlagById(gameState, 20);
    test.expectEq(faceSelectsTrain(vm, face, len, 0), true,
                  F("first fight after bell"));

    // Win committed the defeat bit (as World dispatch does): revisit stops.
    resetState();
    setFlagById(gameState, 20);
    progressBit(0, true);
    test.expectEq(faceSelectsTrain(vm, face, len, 0), false,
                  F("revisit: defeated row does not retrain"));
    test.expectEq(dialogMenu.pageIndex[0], 11, F("revisit page"));

    // All-captains guard: Trail and bits 4..9 set selects rematch train 1.
    const uint8_t rematch[] = {
        op(EventOpcode::IfAllCaptains), 2, op(EventOpcode::Train), 1,
        op(EventOpcode::End),
    };
    resetState();
    test.expectEq(faceSelectsTrain(vm, rematch, sizeof(rematch), 1), false,
                  F("rematch blocked without all captains"));
    for (uint16_t id = 4; id <= 9; ++id) setFlagById(gameState, id);
    setFlagById(gameState, 10); // Orrery
    test.expectEq(faceSelectsTrain(vm, rematch, sizeof(rematch), 1), false,
                  F("Orrery cannot replace Trail"));
    clearFlagById(gameState, 10);
    setFlagById(gameState, 0); // Trail
    test.expectEq(faceSelectsTrain(vm, rematch, sizeof(rematch), 1), true,
                  F("rematch after all seven captains"));

    // trainer_win branch: only the copied winning row sets the flag.
    const uint8_t win[] = {op(EventOpcode::IfTrainer), 1, 3,
                           op(EventOpcode::SetFlag), 2, 0x40,
                           op(EventOpcode::End)};
    resetState();
    EventFacts unrelated = {};
    unrelated.trainer = 99;
    vm.runBody(win, sizeof(win), unrelated);
    test.expectEq(getFlagById(gameState, 22), false,
                  F("unrelated win sets no captain/outcome flag"));
    EventFacts winner = {};
    winner.trainer = 1;
    vm.runBody(win, sizeof(win), winner);
    test.expectEq(getFlagById(gameState, 22), true,
                  F("winning row sets declared flag"));

}

} // namespace trainerlowering_fx_test_detail
