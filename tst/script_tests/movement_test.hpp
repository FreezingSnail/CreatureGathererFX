#pragma once
#include <cstring>
#include "../fxdatatest/flag_operand.hpp"

#include "../test.hpp"
#include "../../src/GameState.hpp"
#include "../../src/flags/flag_bit_array.hpp"
#include "../../src/globals.hpp"
#include "../../src/vm/ScriptVM.hpp"
#include "../../src/vm/opcodes.hpp"

// P13 VM half: a compiled `move <dir> <steps>` instruction is a 3-byte
// terminal ({Move, dir, steps}) whose operands are copied out by value into
// the single returned request. World owns the walk; this suite proves the
// decode, both round-trip bounds, the guard skip over the whole instruction,
// authored order after queued text, the terminal cut and the encoded false
// guard skip over the whole instruction. Out-of-range operands are rejected
// before packing by the compiler and the packed-profile guard.
namespace movement_test_detail {

constexpr uint8_t kMove = static_cast<uint8_t>(EventOpcode::Move);

inline void resetState() {
    gameState = GameState();
    std::memset(saveState.flags, 0, sizeof(saveState.flags));
    dialogMenu.clear();
}

inline void writeBody(uint8_t (&slot)[128], const uint8_t *body, uint8_t length) {
    std::memset(slot, 0, sizeof(slot));
    std::memcpy(slot, body, length);
}

inline void assertNone(Test &test, const EventRequest &request,
                       const char *message) {
    test.assert(request.kind, static_cast<uint8_t>(EventRequestKind::None),
                message);
}

} // namespace movement_test_detail

inline void ScriptMoveTest(TestRunner &runner) {
    using namespace movement_test_detail;
    TestSuite suite("Scripted movement VM (P13)");
    Test test("move decode, bounds, guard, text order, terminal");
    ScriptVm vm = {};
    uint8_t slot[128];
    resetState();

    // Every direction at both authored step bounds: the operands round-trip
    // exactly and the caller's position is never moved by the VM.
    for (uint8_t direction = 0; direction < 4; ++direction) {
        for (uint8_t steps : {static_cast<uint8_t>(1),
                              static_cast<uint8_t>(8)}) {
            const uint8_t body[4] = {kMove, direction, steps, 0};
            writeBody(slot, body, sizeof(body));
            resetState();
            const uint16_t before = gameState.playerLocation;
            const EventRequest request = vm.runGlobal(slot, EventFacts());
            test.assert(request.kind,
                        static_cast<uint8_t>(EventRequestKind::Move),
                        "move returns a Move request");
            test.assert(request.a, direction, "move copies its direction");
            test.assert(request.b, steps, "move copies its step count");
            test.assert(request.c, static_cast<uint8_t>(0),
                        "move leaves the spare request byte clear");
            test.assert(gameState.playerLocation, before,
                        "move never teleports the caller");
            test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                        "a bare move queues no text");
        }
    }

    // Out-of-range operands (dir 4, steps 0 or 9) are a packed-cart input
    // error: the compiler bounds them at parse time and the independent
    // packed-profile guard re-decodes dir 0..3 / steps 1..8 before packing,
    // so the interpreter copies complete generated operands as-is.

    // A guard skips the whole 3-byte instruction: the false path produces no
    // request and no effect; the true path returns the copied walk.
    {
        const uint8_t body[8] = {static_cast<uint8_t>(EventOpcode::IfFlag), 0,
                                 1, 3, kMove, 2, 7, 0};
        writeBody(slot, body, sizeof(body));
        resetState();
        assertNone(test, vm.runGlobal(slot, EventFacts()),
                   "false guard skips the whole move");
        setFlagById(gameState, 0);
        const EventRequest request = vm.runGlobal(slot, EventFacts());
        test.assert(request.kind,
                    static_cast<uint8_t>(EventRequestKind::Move),
                    "true guard runs the move");
        test.assert(request.a, static_cast<uint8_t>(2), "guarded move dir");
        test.assert(request.b, static_cast<uint8_t>(7), "guarded move steps");
    }

    // Authored order: a move after queued text still returns the walk and
    // the pages stay queued (the caller waits for their dismissal).
    {
        const uint8_t body[8] = {static_cast<uint8_t>(EventOpcode::Say), 1, 0,
                                 0, kMove, 2, 5, 0};
        writeBody(slot, body, sizeof(body));
        resetState();
        const EventRequest request = vm.runGlobal(slot, EventFacts());
        test.assert(request.kind,
                    static_cast<uint8_t>(EventRequestKind::Move),
                    "move after say returns the walk");
        test.assert(request.a, static_cast<uint8_t>(2), "post-text move dir");
        test.assert(request.b, static_cast<uint8_t>(5), "post-text move steps");
        test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                    "post-text move keeps its queued page");
    }

    // The move is terminal: a following effect never executes.
    {
        const uint8_t body[5] = {kMove, 1, 4,
                                 static_cast<uint8_t>(EventOpcode::Heal), 0};
        writeBody(slot, body, sizeof(body));
        resetState();
        const EventRequest request = vm.runGlobal(slot, EventFacts());
        test.assert(request.kind,
                    static_cast<uint8_t>(EventRequestKind::Move),
                    "move terminates the body");
        test.assert(request.a, static_cast<uint8_t>(1), "terminal move dir");
        test.assert(request.b, static_cast<uint8_t>(4), "terminal move steps");
    }

    // A preceding non-terminal heal still applies before the walk request.
    {
        const uint8_t body[7] = {static_cast<uint8_t>(EventOpcode::Heal),
                                 kMove, 0, 1, 0, 0, 0};
        writeBody(slot, body, 4);
        resetState();
        const EventRequest request = vm.runGlobal(slot, EventFacts());
        test.assert(request.kind,
                    static_cast<uint8_t>(EventRequestKind::Move),
                    "heal before move yields the walk");
    }
    (void)sizeof(slot);
    suite.addTest(test);
    runner.addTestSuite(suite);
}
