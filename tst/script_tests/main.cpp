#include "../test.hpp"
#include "../../src/save/SaveFile.hpp"
SaveFile saveState = {};
// testvm does not link SaveFile.cpp; this mirrors its progressBit body over
// the fixture saveState above so the VM guard leg can be exercised on host.
// The real implementation is proven by the host-full and device suites.
bool progressBit(uint8_t index, bool mark) {
    const uint8_t byte = index >> 3;
    uint8_t &bits = reinterpret_cast<uint8_t *>(&saveState.progress)[byte];
    const uint8_t mask = 1u << (index & 7);
    if (mark) bits |= mask;
    return (bits & mask) != 0;
}
#include "../../src/GameState.hpp"
#include "../../src/globals.hpp"

#include "action_test.hpp"
#include "movement_test.hpp"
#include "warp_test.hpp"
#include "open_bay_test.hpp"
#include "club_routes_test.hpp"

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
