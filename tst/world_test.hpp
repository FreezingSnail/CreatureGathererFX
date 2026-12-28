#pragma once

#include "test.hpp"
#include "fxdatatest/flag_operand.hpp"
#include "tile_props_test.hpp"
#include "../src/engine/world/World.hpp"
#include "../src/engine/world/TileProps.hpp"
#include "../src/engine/world/TilePropertyWindow.hpp"
#include "../src/GameState.hpp"
#include "../src/vm/ScriptVM.hpp"
#include "Arduboy2.h"

extern GameState gameState;

static void fillWorldWindow(WorldTransient &world, int16_t originX, int16_t originY,
                            const uint16_t cells[TilePropertyWindow::WINDOW_HEIGHT]
                                               [TilePropertyWindow::WINDOW_WIDTH]) {
    TilePropertyWindow window(world.propertyWindow);
    window.begin(originX, originY);
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row) {
        window.writeRow(row, cells[row]);
    }
}

void WorldTest(TestSuite &suite) {
    Test test(__func__);
    WorldTransient world = {};
    WorldEngine::init(world);
    WorldEngine::loadMap(world, 0, 0);

    WorldEngine::setPos(world, 3, 2);
    test.assert(WorldEngine::location(), static_cast<uint16_t>(0x0203),
                "setPos publishes packed location");
    ViewOffset view = WorldEngine::view(world);
    test.assert(view.x, static_cast<int8_t>(0), "setPos clears x view offset");
    test.assert(view.y, static_cast<int8_t>(0), "setPos clears y view offset");
    test.assert(view.mask, static_cast<uint8_t>(0), "setPos clears walk mask");

    WorldEngine::beginMoveForTest(world, Direction::RIGHT);
    for (uint8_t i = 0; i < 8; ++i) WorldEngine::moveChar(world);
    view = WorldEngine::view(world);
    test.assert(view.x, static_cast<int8_t>(-8), "mid-step view offset is signed");
    test.assert(view.mask, static_cast<uint8_t>(0b01000000), "mid-step retains direction mask");
    test.assert(WorldEngine::location(), static_cast<uint16_t>(0x0203),
                "logical position stays put during animation");

    for (uint8_t i = 0; i < 8; ++i) WorldEngine::moveChar(world);
    test.assert(WorldEngine::location(), static_cast<uint16_t>(0x0204),
                "completed move publishes one tile");
    view = WorldEngine::view(world);
    test.assert(view.x, static_cast<int8_t>(0), "completed move clears x offset");
    test.assert(view.y, static_cast<int8_t>(0), "completed move clears y offset");
    test.assert(view.mask, static_cast<uint8_t>(0), "completed move clears walk mask");

    gameState.playerLocation = 0x0408;
    WorldEngine::syncFromLocation(world);
    test.assert(WorldEngine::location(), static_cast<uint16_t>(0x0408),
                "sync retains externally published teleport");
    view = WorldEngine::view(world);
    test.assert(view.x, static_cast<int8_t>(0), "teleport sync clears x offset");
    test.assert(view.y, static_cast<int8_t>(0), "teleport sync clears y offset");
    test.assert(view.mask, static_cast<uint8_t>(0), "teleport sync clears walk mask");

    suite.addTest(test);
}

void WorldCollisionTest(TestSuite &suite) {
    Test test(__func__);
    WorldTransient world = {};
    WorldEngine::init(world);
    WorldEngine::setPos(world, 3, 2);

    uint16_t cells[TilePropertyWindow::WINDOW_HEIGHT][TilePropertyWindow::WINDOW_WIDTH];
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row) {
        for (uint8_t col = 0; col < TilePropertyWindow::WINDOW_WIDTH; ++col) {
            cells[row][col] = TileProps::packTile(1, TileProps::PROP_WALKABLE);
        }
    }
    fillWorldWindow(world, 0, 0, cells);

    const Direction directions[] = {
        Direction::UP, Direction::RIGHT, Direction::DOWN, Direction::LEFT
    };
    for (Direction direction : directions) {
        WorldEngine::beginMoveForTest(world, direction);
        test.assert(WorldEngine::moveable(world), true,
                    "loaded walkable neighbor can be entered in every direction");
    }

    WorldEngine::setPos(world, 3, 2);
    test.assert(WorldEngine::moveable(world), false,
                "invalidated cache blocks a movement query");

    cells[2][4] = TileProps::packTile(0, TileProps::PROP_WALKABLE);
    fillWorldWindow(world, 0, 0, cells);
    WorldEngine::beginMoveForTest(world, Direction::RIGHT);
    test.assert(WorldEngine::moveable(world), false,
                "empty GID blocks movement even if property bits are inconsistent");
    cells[2][4] = TileProps::packTile(2, 0);
    fillWorldWindow(world, 0, 0, cells);
    test.assert(WorldEngine::moveable(world), false,
                "non-walkable wall blocks movement");
    cells[2][4] = TileProps::packTile(3, TileProps::PROP_WATER);
    fillWorldWindow(world, 0, 0, cells);
    test.assert(WorldEngine::moveable(world), false,
                "water without walkable property blocks movement");
    cells[2][4] = TileProps::packTile(4, TileProps::PROP_WALKABLE);
    fillWorldWindow(world, 0, 0, cells);
    test.assert(WorldEngine::moveable(world), true,
                "walkable land permits movement");

    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row) {
        for (uint8_t col = 0; col < TilePropertyWindow::WINDOW_WIDTH; ++col) {
            cells[row][col] = TileProps::packTile(1, TileProps::PROP_WALKABLE);
        }
    }
    WorldEngine::setPos(world, 0, 0);
    fillWorldWindow(world, -3, -2, cells);
    WorldEngine::beginMoveForTest(world, Direction::LEFT);
    test.assert(WorldEngine::moveable(world), false, "left map edge blocks movement");
    WorldEngine::beginMoveForTest(world, Direction::UP);
    test.assert(WorldEngine::moveable(world), false, "top map edge blocks movement");
    WorldEngine::beginMoveForTest(world, Direction::RIGHT);
    test.assert(WorldEngine::moveable(world), true, "rightward movement stays in map at origin");
    WorldEngine::beginMoveForTest(world, Direction::DOWN);
    test.assert(WorldEngine::moveable(world), true, "downward movement stays in map at origin");

    WorldEngine::setPos(world, 255, 255);
    fillWorldWindow(world, 252, 253, cells);
    WorldEngine::beginMoveForTest(world, Direction::RIGHT);
    test.assert(WorldEngine::moveable(world), false, "right map edge blocks movement");
    WorldEngine::beginMoveForTest(world, Direction::DOWN);
    test.assert(WorldEngine::moveable(world), false, "bottom map edge blocks movement");
    WorldEngine::beginMoveForTest(world, Direction::LEFT);
    test.assert(WorldEngine::moveable(world), true, "leftward movement stays in map at far edge");
    WorldEngine::beginMoveForTest(world, Direction::UP);
    test.assert(WorldEngine::moveable(world), true, "upward movement stays in map at far edge");
    suite.addTest(test);
}

void WorldPlayerFrameTest(TestSuite &suite) {
    Test test("World player frame selection");
    // The 6x2 source sheet is row-major: UP, RIGHT, DOWN, LEFT, three
    // consecutive poses per direction (idle, first half-step, second half-step).
    constexpr uint8_t sourceBase[] = {0, 3, 6, 9};
    constexpr uint8_t poses[] = {0,0,0,0, 1,1,1,1, 0,0,0,0, 2,2,2,2};
    WorldTransient world{};
    for (uint8_t d = 0; d < 4; ++d) {
        const Direction facing = static_cast<Direction>(d);
        const uint8_t base = sourceBase[d];
        world.motion.directionAndFlags = d;
        test.assert(WorldEngine::playerFrame(world), base, "idle follows source facing order");
        WorldEngine::setPos(world, 10, 10);
        WorldEngine::beginMoveForTest(world, facing);
        for (uint8_t step = 1; step < 16; ++step) {
            WorldEngine::moveChar(world);
            test.assert(WorldEngine::playerFrame(world),
                        static_cast<uint8_t>(base + poses[step]),
                        "every half-step selects its deterministic source pose");
        }
        WorldEngine::moveChar(world);
        test.assert(WorldEngine::playerFrame(world), base,
                    "tile boundary resumes directional idle");

        const Direction turned = static_cast<Direction>((d + 1) & 3);
        WorldEngine::beginMoveForTest(world, turned);
        for (uint8_t i = 0; i < 4; ++i) WorldEngine::moveChar(world);
        test.assert(WorldEngine::playerFrame(world),
                    static_cast<uint8_t>(sourceBase[(d + 1) & 3] + 1),
                    "turning selects the new facing step pose");
        WorldEngine::setPos(world, static_cast<uint8_t>(20 + d), 20);
        test.assert(WorldEngine::playerFrame(world), sourceBase[(d + 1) & 3],
                    "warp interruption resets to facing idle");
    }
    suite.addTest(test);
}

namespace world_move_detail {
constexpr uint8_t kMovedSlot = 10;
constexpr uint8_t kBlockedSlot = 11;

// Host fake state owned by world_test_main.cpp: one preset interaction
// request, the last slot address read, the dialog/input knobs, and the walk
// state captured while the result dispatch is reading its slot.
extern EventRequest request;
extern uint24_t lastScriptAddress;
extern uint8_t scriptReads;
extern bool dialogActive;
extern bool justPressedA;
extern uint8_t movementButtons;
extern uint8_t stepsAtRead;
extern uint8_t movingAtRead;

inline uint8_t lastSlot() {
    return static_cast<uint8_t>(lastScriptAddress >> 7) - 2048;
}

inline void fillCells(
    uint16_t (&cells)[TilePropertyWindow::WINDOW_HEIGHT]
                     [TilePropertyWindow::WINDOW_WIDTH]) {
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row) {
        for (uint8_t col = 0; col < TilePropertyWindow::WINDOW_WIDTH; ++col) {
            cells[row][col] =
                TileProps::packTile(1, TileProps::PROP_WALKABLE);
        }
    }
}

inline void resetWorld(WorldTransient &world,
                       uint16_t (&cells)[TilePropertyWindow::WINDOW_HEIGHT]
                                     [TilePropertyWindow::WINDOW_WIDTH]) {
    fillCells(cells);
    WorldEngine::init(world);
    gameState = GameState();
    request = EventRequest{};
    lastScriptAddress = 0;
    scriptReads = 0;
    dialogActive = false;
    justPressedA = false;
    movementButtons = 0;
    stepsAtRead = 0xFF;
    movingAtRead = 0xFF;
    setFlagById(gameState, 0);
    gameState.state = GameState_t::WORLD;
}

// Publish the player tile and seed the RAM property window the render path
// would normally fill. setPos invalidates the window, so the fill comes after.
inline void place(WorldTransient &world,
                  uint16_t (&cells)[TilePropertyWindow::WINDOW_HEIGHT]
                                   [TilePropertyWindow::WINDOW_WIDTH],
                  uint8_t x, uint8_t y) {
    WorldEngine::setPos(world, x, y);
    fillWorldWindow(world, 0, 0, cells);
}

// One fresh A through the shipped interaction path; the faked record returns
// the authored move for the caller to queue. The shipped moved/blocked bodies
// are `stop;` stubs, so the preset is cleared again for the result dispatch.
inline void queueMove(WorldTransient &world, uint8_t direction,
                      uint8_t steps) {
    request.kind = static_cast<uint8_t>(EventRequestKind::Move);
    request.a = direction;
    request.b = steps;
    justPressedA = true;
    WorldEngine::runMap(world);
    justPressedA = false;
    request = EventRequest{};
}

// One world frame per call, re-seeding the RAM property window the render
// path would fill each frame (the host suite has no renderer). Wall cells in
// `cells` therefore reach collision exactly as on device.
inline void frames(WorldTransient &world, uint16_t count,
                   uint16_t (&cells)[TilePropertyWindow::WINDOW_HEIGHT]
                                   [TilePropertyWindow::WINDOW_WIDTH]) {
    for (uint16_t i = 0; i < count; ++i) {
        fillWorldWindow(world, 0, 0, cells);
        WorldEngine::runMap(world);
    }
}

} // namespace world_move_detail

void PressurePlateTest(TestSuite &suite) {
    using namespace world_move_detail;
    Test test("Campaign floor plates");
    auto &world = worldState();
    uint16_t cells[TilePropertyWindow::WINDOW_HEIGHT][TilePropertyWindow::WINDOW_WIDTH];
    resetWorld(world, cells);
    cells[2][4] = TileProps::packTile(500, TileProps::PRESSURE_PLATE);
    place(world, cells, 3, 2);
    movementButtons = RIGHT_BUTTON;
    frames(world, 15, cells);
    test.assert(scriptReads, uint8_t(0), "no activation before arrival");
    movementButtons = 0;
    frames(world, 1, cells);
    test.assert(scriptReads, uint8_t(1), "step reads plate once without A");
    test.assert(WorldEngine::location(), uint16_t(0x0204), "plate preserves position");
    justPressedA = true;
    frames(world, 1, cells);
    justPressedA = false;
    frames(world, 5, cells);
    test.assert(scriptReads, uint8_t(1), "A and idle do not repeat the plate");
    movementButtons = LEFT_BUTTON;
    frames(world, 16, cells);
    test.assert(scriptReads, uint8_t(1), "ordinary steps do not read scripts");
    request.kind = static_cast<uint8_t>(EventRequestKind::Warp);
    request.a = 3;
    request.b = 2;
    movementButtons = RIGHT_BUTTON;
    frames(world, 16, cells);
    test.assert(scriptReads, uint8_t(2), "reentry triggers a second time");
    test.assert(WorldEngine::location(), uint16_t(0x0203), "closed gate bounces on entry without A");
    movementButtons = 0;
    frames(world, 2, cells);
    test.assert(scriptReads, uint8_t(2), "idle after bounce does not dispatch again");
    resetWorld(world, cells);
    cells[2][4] = TileProps::packTile(500, TileProps::PRESSURE_PLATE);
    place(world, cells, 3, 2);
    WorldEngine::queueScriptMove(world, Direction::RIGHT, 1);
    frames(world, 16, cells);
    test.assert(scriptReads, uint8_t(1), "scripted movement only dispatches completion");
    test.assert(lastSlot(), kMovedSlot, "plate does not interrupt scripted walk");
    suite.addTest(test);
}

void WorldScriptMoveTest(TestSuite &suite) {
    // P13 host matrix: the real runMap frame loop, the real walk state
    // machine, the real collision/chunk path and the real single result
    // dispatch. Map bytes and the dialog pager are substituted by the host
    // fake in world_test_main.cpp; encounter rolls and step effects are
    // compiled out of this WORLD_TEST binary (device suites cover them).
    Test test("World scripted movement (P13)");
    WorldTransient &world = worldState();
    using namespace world_move_detail;
    uint16_t cells[TilePropertyWindow::WINDOW_HEIGHT]
                  [TilePropertyWindow::WINDOW_WIDTH];

    // One step per direction: facing, camera offset and the committed tile
    // follow the authored request, and exactly one `moved` result dispatches.
    const Direction directions[] = {Direction::UP, Direction::RIGHT,
                                    Direction::DOWN, Direction::LEFT};
    const uint8_t ex[] = {4, 5, 4, 3};
    const uint8_t ey[] = {1, 2, 3, 2};
    for (uint8_t index = 0; index < 4; ++index) {
        resetWorld(world, cells);
        place(world, cells, 4, 2);
        queueMove(world, static_cast<uint8_t>(directions[index]), 1);
        test.assert(WorldEngine::scriptMoveStepsForTest(),
                    static_cast<uint8_t>(1), "queued one tile");
        test.assert(scriptReads, static_cast<uint8_t>(1),
                    "queueing reads the record once");
        frames(world, 15, cells);
        test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(4, 2)),
                    "logical tile waits for the sixteenth frame");
        test.assert(WorldEngine::scriptMoveStepsForTest(),
                    static_cast<uint8_t>(1), "step in progress stays queued");
        frames(world, 1, cells);
        test.assert(WorldEngine::location(),
                    static_cast<uint16_t>(To1D(ex[index], ey[index])),
                    "one authored step lands on the next tile");
        test.assert(WorldEngine::scriptMoveStepsForTest(),
                    static_cast<uint8_t>(0), "completed walk clears its state");
        test.assert(scriptReads, static_cast<uint8_t>(2),
                    "one moved dispatch after the walk");
        test.assert(lastSlot(), static_cast<uint8_t>(kMovedSlot),
                    "completion dispatches moved");
        test.assert(stepsAtRead, static_cast<uint8_t>(0),
                    "walk state is cleared before the result dispatch");
        test.assert(movingAtRead, static_cast<uint8_t>(0),
                    "motion is cleared before the result dispatch");
        frames(world, 4, cells);
        test.assert(scriptReads, static_cast<uint8_t>(2),
                    "a finished walk never dispatches twice");
    }

    // Eight steps east: the bound is walked tile by tile and dispatches once.
    {
        resetWorld(world, cells);
        place(world, cells, 0, 2);
        queueMove(world, 1, 8);
        frames(world, 8 * 16, cells);
        test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(8, 2)),
                    "eight authored steps reach the last tile");
        test.assert(lastSlot(), static_cast<uint8_t>(kMovedSlot),
                    "eight steps dispatch moved once");
        test.assert(scriptReads, static_cast<uint8_t>(2),
                    "eight steps dispatch one result");
    }

    // Blocked first tile: no movement, position unchanged, one `blocked`.
    {
        resetWorld(world, cells);
        cells[2][3] = TileProps::packTile(1, 0); // wall east of (2,2)
        place(world, cells, 2, 2);
        queueMove(world, 1, 2);
        frames(world, 1, cells);
        test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(2, 2)),
                    "a blocked first tile never moves");
        test.assert(lastSlot(), static_cast<uint8_t>(kBlockedSlot),
                    "an illegal first tile dispatches blocked");
        test.assert(WorldEngine::scriptMoveStepsForTest(), static_cast<uint8_t>(0),
                    "blocked at step zero clears the walk");
        test.assert(stepsAtRead, static_cast<uint8_t>(0),
                    "blocked dispatch also sees cleared state");
        frames(world, 20, cells);
        test.assert(scriptReads, static_cast<uint8_t>(2),
                    "blocked dispatches exactly once");
    }

    // Mid-walk obstruction: stops on the last legal tile, dispatches blocked.
    {
        resetWorld(world, cells);
        cells[2][4] = TileProps::packTile(1, 0); // wall at (4,2)
        place(world, cells, 2, 2);
        queueMove(world, 1, 3);
        frames(world, 16 + 16, cells);
        test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(3, 2)),
                    "mid-walk obstruction stops on the last legal tile");
        test.assert(lastSlot(), static_cast<uint8_t>(kBlockedSlot),
                    "an early stop dispatches blocked, not moved");
        test.assert(WorldEngine::scriptMoveStepsForTest(), static_cast<uint8_t>(0),
                    "blocked mid-walk clears the remaining steps");
        frames(world, 20, cells);
        test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(3, 2)),
                    "no further tile after a blocked stop");
        test.assert(scriptReads, static_cast<uint8_t>(2),
                    "blocked mid-walk dispatches once");
    }

    // Chunk seam: crossing x=8 loads the next chunk and still dispatches once.
    {
        resetWorld(world, cells);
        place(world, cells, 7, 2);
        queueMove(world, 1, 1);
        frames(world, 16, cells);
        test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(8, 2)),
                    "chunk seam step commits across the seam");
        test.assert(Chunk::chunkOfLocation(WorldEngine::location()),
                    static_cast<uint16_t>(1), "the step crosses the chunk");
        test.assert(lastSlot(), static_cast<uint8_t>(kMovedSlot),
                    "seam-crossing walk dispatches moved once");
    }

    // Held input is ignored: a perpendicular hold neither steers the walk
    // nor leaks a queued step after the result.
    {
        resetWorld(world, cells);
        place(world, cells, 2, 2);
        queueMove(world, 1, 3);
        movementButtons = DOWN_BUTTON;
        justPressedA = true;
        frames(world, 3 * 16, cells);
        test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(5, 2)),
                    "held direction and A never steer the walk");
        test.assert(scriptReads, static_cast<uint8_t>(2),
                    "A during the walk never opens a nested record");
        movementButtons = 0;
        justPressedA = false;
        frames(world, 3, cells);
        test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(5, 2)),
                    "released input does not resume a queued step");
    }

    // Dialog wait: the walk stays queued until the pages are dismissed, then
    // runs; the dismissing A costs no frame and no nested interaction.
    {
        resetWorld(world, cells);
        place(world, cells, 2, 2);
        queueMove(world, 1, 1);
        dialogActive = true;
        frames(world, 5, cells);
        test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(2, 2)),
                    "queued walk waits for dialog dismissal");
        test.assert(WorldEngine::scriptMoveStepsForTest(),
                    static_cast<uint8_t>(1), "walk stays queued behind text");
        test.assert(scriptReads, static_cast<uint8_t>(1),
                    "a waiting walk dispatches nothing");
        justPressedA = true;
        frames(world, 1, cells);
        justPressedA = false;
        test.assert(dialogActive, false, "fresh A dismisses the page");
        test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(2, 2)),
                    "dismissing A never also steps");
        frames(world, 16, cells);
        test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(3, 2)),
                    "the walk runs after the final dismissal");
        test.assert(lastSlot(), static_cast<uint8_t>(kMovedSlot),
                    "the waited walk dispatches moved");
    }

    // No handler for the result: control still returns, flags untouched, and
    // the next manual input moves normally. A nested Move in the result body
    // is not executed.
    {
        resetWorld(world, cells);
        place(world, cells, 2, 2);
        queueMove(world, 1, 1);
        request = EventRequest{}; // result body has no effect
        frames(world, 16, cells);
        test.assert(scriptReads, static_cast<uint8_t>(2),
                    "no-handler result still dispatches once");
        test.assert(getFlagById(gameState, 0), true, "walk keeps unrelated flags");
        test.assert(getFlagById(gameState, 1), false, "walk sets no flag itself");
        test.assert(WorldEngine::scriptMoveStepsForTest(),
                    static_cast<uint8_t>(0), "control restored with no handler");
        // Manual movement works again immediately.
        request = EventRequest{};
        movementButtons = RIGHT_BUTTON;
        frames(world, 16, cells);
        movementButtons = 0;
        test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(4, 2)),
                    "manual movement resumes after the walk");
    }

    suite.addTest(test);
}

void WorldGlobalMoveTest(TestSuite &suite) {
    // P13 global-hook walk: the real opening dispatch (fireStart) reads the
    // start slot, the global consumer returns a `move`, and the shared
    // consumer queues it. The walk then waits for dialog, steps through the
    // ordinary movement path and dispatches `moved` exactly once.
    Test test("World global-hook scripted movement (P13)");
    WorldTransient &world = worldState();
    using namespace world_move_detail;
    uint16_t cells[TilePropertyWindow::WINDOW_HEIGHT]
                  [TilePropertyWindow::WINDOW_WIDTH];
    resetWorld(world, cells);
    place(world, cells, 2, 2);
    request.kind = static_cast<uint8_t>(EventRequestKind::Move);
    request.a = static_cast<uint8_t>(Direction::RIGHT);
    request.b = 2;
    WorldEngine::fireStart();
    request = EventRequest{};
    test.assert(WorldEngine::scriptMoveStepsForTest(), static_cast<uint8_t>(2),
                "a global body queues the authored walk");
    test.assert(scriptReads, static_cast<uint8_t>(1),
                "the opening reads its slot once");
    dialogActive = true;
    frames(world, 5, cells);
    test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(2, 2)),
                "a global walk waits for queued text");
    test.assert(WorldEngine::scriptMoveStepsForTest(), static_cast<uint8_t>(2),
                "the global walk stays queued behind text");
    justPressedA = true;
    frames(world, 1, cells);
    justPressedA = false;
    test.assert(dialogActive, false, "fresh A dismisses the page");
    test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(2, 2)),
                "the dismissing A never also steps");
    frames(world, 32, cells);
    test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(4, 2)),
                "the global walk executes both authored tiles");
    test.assert(WorldEngine::scriptMoveStepsForTest(), static_cast<uint8_t>(0),
                "the global walk clears its state");
    test.assert(lastSlot(), static_cast<uint8_t>(kMovedSlot),
                "the global walk dispatches moved");
    test.assert(stepsAtRead, static_cast<uint8_t>(0),
                "global result dispatch sees cleared state");
    test.assert(scriptReads, static_cast<uint8_t>(2),
                "the global walk dispatches exactly one result");
    frames(world, 4, cells);
    test.assert(scriptReads, static_cast<uint8_t>(2),
                "a finished global walk never dispatches twice");
    movementButtons = RIGHT_BUTTON;
    frames(world, 16, cells);
    movementButtons = 0;
    test.assert(WorldEngine::location(), static_cast<uint16_t>(To1D(5, 2)),
                "manual control resumes after a global walk");
    suite.addTest(test);
}

void WorldSuite(TestRunner &runner) {
    TestSuite suite("World Suite");
    TilePropsEncodingTest(suite);
    TilePropertyWindowTest(suite);
    TileCollisionHelperTest(suite);
    WorldTest(suite);
    PressurePlateTest(suite);
    WorldCollisionTest(suite);
    WorldPlayerFrameTest(suite);
    WorldScriptMoveTest(suite);
    WorldGlobalMoveTest(suite);
    runner.addTestSuite(suite);
}
