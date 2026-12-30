#include "../test.hpp"
#include "../../src/save/SaveFile.hpp"
// saveState and progressBit come from the real src/save/SaveFile.cpp, which
// TESTVM_SOURCES now links: GameState::flags points into saveState.flags, so
// the VM suites exercise the shipping unified store, not a fixture copy.
#include "../../src/GameState.hpp"
#include "../../src/globals.hpp"

#include "action_test.hpp"
#include "movement_test.hpp"
#include "warp_test.hpp"
#include "open_bay_test.hpp"
#include "club_routes_test.hpp"
#include "travel_puzzles_test.hpp"

GameState gameState;
uint8_t sBuffer[1024];
DialogMenu dialogMenu;
Player player;

int main() {
    std::cout << "Starting Runner" << std::endl;
    TestRunner tests;
    std::cout << "Starting Tests" << std::endl;

    // Run test suites
    ScriptVmTest(tests);
    ScriptMoveTest(tests);
    EventFixtureTest(tests);
    OpenBayTest(tests);
    ClubRoutesTest(tests);
    TravelPuzzlesTest(tests);
    std::cout << "Event VM suites finished" << std::endl;

    std::cout << "Tests Finished" << std::endl;
    tests.printSummary();
    if (tests.fail()) {
        std::cout << "Tests failed!" << std::endl;
        return 1;
    } else {
        std::cout << "All tests passed!" << std::endl;
    }
    return 0;
}
