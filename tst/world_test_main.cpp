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

bool worldInteractionJustPressedA() { return false; }
bool worldInteractionDialogActive() { return false; }
void worldInteractionPopDialog() {}
void worldInteractionReadScript(uint24_t, uint8_t *, uint8_t) {}
EventRequest worldInteractionRunScript(uint8_t *, uint16_t, uint16_t) {
    EventRequest request = {};
    return request;
}
uint24_t worldInteractionScriptsBase() { return 0; }
uint8_t worldPickerButtons() { return 0; }
uint8_t worldMovementButtons() { return 0; }

int main() {
    TestRunner tests;
    WorldSuite(tests);
    tests.printSummary();
    return tests.fail() ? 1 : 0;
}
