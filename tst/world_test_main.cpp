#include "test.hpp"
#include "world_test.hpp"

#include "../src/GameState.hpp"
#include "../src/engine/ModeState.hpp"
#include "../src/vm/ScriptVM.hpp"
#include "../src/plants/PlantGamestate.hpp"
#include "../src/player/Player.hpp"
#include "Arduboy2.h"

GameState gameState;
ModeState modeState;
PlantGameState plants;
Player player = Player();

// P13 host seams: the fake interaction/global source stands in for the packed
// map (one preset request, one recorded slot address) and the dialog fake
// stands in for the shipped pager, so the movement suite can drive the real
// WorldEngine frame loop, walk state machine and result dispatch without a
// scripted cart. This substitutes map data and text only; movement,
// collision, chunk and dispatch code are the shipping ones.
namespace world_move_detail {
EventRequest request = {};
uint24_t lastScriptAddress = 0;
uint8_t scriptReads = 0;
bool dialogActive = false;
bool justPressedA = false;
uint8_t movementButtons = 0;
// Captured inside the record read that precedes a dispatch: a walk that was
// still queued or mid-motion here would violate the single-result rule.
uint8_t stepsAtRead = 0xFF;
uint8_t movingAtRead = 0xFF;
} // namespace world_move_detail

bool worldInteractionJustPressedA() { return world_move_detail::justPressedA; }
bool worldInteractionDialogActive() { return world_move_detail::dialogActive; }
void worldInteractionPopDialog() { world_move_detail::dialogActive = false; }
void worldInteractionReadScript(uint24_t address, uint8_t *, uint8_t) {
    using namespace world_move_detail;
    lastScriptAddress = address;
    ++scriptReads;
    stepsAtRead = WorldEngine::scriptMoveStepsForTest();
    movingAtRead = (worldState().motion.directionAndFlags & 0x04) != 0;
}
EventRequest worldInteractionRunScript(uint8_t *, uint16_t, uint16_t) {
    return world_move_detail::request;
}
uint24_t worldInteractionScriptsBase() { return 0; }
uint8_t worldPickerButtons() { return 0; }
uint8_t worldMovementButtons() { return world_move_detail::movementButtons; }

int main() {
    TestRunner tests;
    WorldSuite(tests);
    tests.printSummary();
    return tests.fail() ? 1 : 0;
}
