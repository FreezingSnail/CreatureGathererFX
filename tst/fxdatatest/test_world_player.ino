#include "harness/fx_globals.hpp"
#include "flag_operand.hpp"
#include "src/engine/draw.h"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/StepEvent.hpp"
#include "src/engine/world/TileProps.hpp"
#include "src/engine/world/TilePropertyWindow.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/save/Compaction.hpp"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "fxtest.hpp"
#include "frame_budget_test.hpp"
#include "stack_test.hpp"

// WorldEngine::runMap reaches the world VM; the shipping sketch defines this
// global, so this suite must too once it drives a world frame.
ScriptVm vm;

// Generated flag id (defined once by World.cpp's flags mirror include).
extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_started;

// The host world/interaction/step/duel suites own the full logic matrix. This
// device suite keeps the world/player/clue/box checks that are not host-proven:
// pixel rendering, stack reserves, the real frame budget, the real A-button
// clue sign's declared transition slot read, and the faced boss trigger/ending.
static bool pocketFramePixelsMatch(uint8_t frame) {
    for (uint8_t page = 0; page < 2; ++page)
        for (uint8_t col = 0; col < 16; ++col) {
            uint8_t expected;
            FX::readDataBytes(pocketProps + 4 +
                                  static_cast<uint24_t>(frame) * 32 +
                                  page * 16 + col,
                              &expected, 1);
            if (Arduboy2Base::sBuffer[page * 128 + col] != expected) return false;
        }
    return true;
}

static bool npcSpritePixelsMatch() {
    // Player at (78,77) puts the guide (81,77) at screen (96,32). The NPC
    // is masked over terrain, so uncovered bits retain the already-drawn map.
    for (uint8_t page = 0; page < 2; ++page)
        for (uint8_t col = 0; col < 16; ++col) {
            uint8_t bytes[2];
            FX::readDataBytes(npcSprites + 4 +
                                  static_cast<uint24_t>(page * 16 + col) * 2,
                              bytes, 2);
            const uint8_t actual =
                Arduboy2Base::sBuffer[(page + 4) * 128 + 96 + col];
            const uint8_t expected =
                (actual & ~bytes[1]) | (bytes[0] & bytes[1]);
            if (actual != expected) return false;
        }
    return true;
}

// P13 device walk counters: the encounter RNG seam counts rolls so the
// scripted walk can prove it never consults the roller while a manual step
// still does.
namespace walk_device_detail {
uint8_t rngCalls = 0;
uint8_t countRng(uint8_t, uint8_t) {
    ++rngCalls;
    return 0;
}
} // namespace walk_device_detail

void setup() {
    fxTestSetup();
    FxTest test;
    test.expectEq(worldPlayerSpritesWidth, 16, F("player width"));
    test.expectEq(worldPlayerSpritesHeight, 16, F("player height"));
    test.expectEq(worldPlayerSpritesFrames, 12, F("four directions times three poses"));
    uint16_t minimumHeadroom = 65535;
    // The source PNG is row-major with three horizontally adjacent poses per
    // row group: UP, RIGHT, DOWN, LEFT. Probe every rendered direction/pose.
    constexpr uint8_t sourceBase[] = {0, 3, 6, 9};
    for (uint8_t d = 0; d < 4; ++d) for (uint8_t pose = 0; pose < 3; ++pose) {
        WorldTransient &world = worldState();
        world.activateMotion(); world.motion.directionAndFlags = d;
        world.motion.step = pose == 0 ? 0 : pose == 1 ? 4 : 12;
        const uint8_t frame = sourceBase[d] + pose;
        test.expectEq(WorldEngine::playerFrame(world), frame, F("direction and phase select ordered source frame"));
        memset(Arduboy2Base::sBuffer, 0xA5, 1024);
        const uint16_t base = reinterpret_cast<uint16_t>(&stack_fx_test_detail::__bss_end);
        const uint16_t top = stack_fx_test_detail::paintStack();
        drawPlayer(world);
        const uint16_t headroom = stack_fx_test_detail::lowWater(base, top) - base;
        if (headroom < minimumHeadroom) minimumHeadroom = headroom;
        bool pixelsMatch = true;
        // The player is viewport cell (3,2): pages 4-5, columns 48-63.
        for (uint8_t page = 0; page < 2; ++page) for (uint8_t col = 0; col < 16; ++col) {
            uint8_t bytes[2];
            FX::readDataBytes(worldPlayerSprites + 4 + static_cast<uint24_t>(frame) * 64 + (page * 16 + col) * 2, bytes, 2);
            const uint8_t expected = (0xA5 & ~bytes[1]) | (bytes[0] & bytes[1]);
            if (Arduboy2Base::sBuffer[(page + 4) * 128 + 48 + col] != expected) pixelsMatch = false;
        }
        test.expectEq(pixelsMatch, true, F("all masked columns match over terrain pattern"));
        bool outsideUnchanged = true;
        for (uint16_t i = 0; i < 1024; ++i) {
            const uint8_t page = i / 128, col = i % 128;
            if ((page < 4 || page > 5 || col < 48 || col > 63) && Arduboy2Base::sBuffer[i] != 0xA5) outsideUnchanged = false;
        }
        test.expectEq(outsideUnchanged, true, F("outside player slot unchanged"));
    }
    test.expectEq(minimumHeadroom >= stack_fx_test_detail::MIN_HEADROOM, true, F("player render preserves stack reserve"));
    Serial.print(F("player render headroom=")); Serial.println(minimumHeadroom);

    // Keep the pixel probe for the deposit box.
    test.expectEq(pocketPropsWidth, 16, F("pocket props width"));
    test.expectEq(pocketPropsHeight, 16, F("pocket props height"));
    test.expectEq(pocketPropsFrames, 10, F("pocket props frame count"));
    {
        // Player at (71,77) puts the deposit box (68,75) at screen (0,0).
        gameState.playerLocation = static_cast<uint16_t>((77u << 8) | 71u);
        WorldEngine::init(worldState());
        memset(Arduboy2Base::sBuffer, 0xA5, 1024);
        drawMapFast(worldState());
        test.expectEq(pocketFramePixelsMatch(4), true,
                      F("deposit box renders the lure-box frame"));
    }

    // The authored guide is visible on the floor cell and its fixed collision
    // guard keeps the player from walking through the sprite.
    test.expectEq(npcSpritesWidth, 16, F("npc width"));
    test.expectEq(npcSpritesHeight, 16, F("npc height"));
    test.expectEq(npcSpritesFrames, 2, F("guide and boss frames"));
    gameState.playerLocation = static_cast<uint16_t>((77u << 8) | 78u);
    WorldEngine::init(worldState());
    memset(Arduboy2Base::sBuffer, 0xA5, 1024);
    drawMapFast(worldState());
    test.expectEq(npcSpritePixelsMatch(), true,
                  F("guide NPC renders over its floor tile"));
    gameState.playerLocation = static_cast<uint16_t>((78u << 8) | 81u);
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags =
        static_cast<uint8_t>(Direction::UP);
    test.expectEq(WorldEngine::moveable(worldState()), false,
                  F("guide NPC blocks its authored cell"));

    // Frame-budget proof on the real world step: runMap + map/player/overlay
    // render + the real FX display, using the shared micros() instrumentation.
    // The deliberately slowed frame proves the assertion is non-vacuous.
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = static_cast<uint16_t>((76u << 8) | 78u);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    drawMapFast(worldState());
    {
        frame_budget_test_detail::FrameBudget budget;
        budget.reset();
        budget.armSlowFrame();
        budget.begin();
        WorldEngine::runMap(worldState());
        drawMapFast(worldState());
        drawPlayer(worldState());
        LureZone::drawOverlay();
        FX::display(CLEAR_BUFFER);
        budget.end();
        budget.expectDetectsSlowFrame(
            test, F("negative control: slowed world frame exceeds budget"));

        budget.reset();
        for (uint8_t frame = 0; frame < 8 && gameState.state == GameState_t::WORLD; ++frame) {
            budget.begin();
            WorldEngine::runMap(worldState());
            drawMapFast(worldState());
            drawPlayer(worldState());
            LureZone::drawOverlay();
            FX::display(CLEAR_BUFFER);
            budget.end();
        }
        test.expectEq(gameState.state == GameState_t::WORLD, true,
                      F("world frames stay in the world state"));
        budget.expectWithinBudget(test, F("worst world frame <= 19230 us"));
    }

    // Walking within the Trail lobby only consults the rendered property cache.
    WorldEngine::setPos(worldState(), 20, 10);
    drawMapFast(worldState());
    FxReadCounter::resetFrame();
    WorldEngine::inputFromButtons(worldState(), LEFT_BUTTON);
    for (uint8_t frame = 0; frame < 16; ++frame)
        WorldEngine::moveChar(worldState());
    test.expectEq(gameState.playerLocation, To1D(19, 10), F("walk across lobby"));
    test.expectEq(FxReadCounter::count(), 0, F("ordinary lobby step metadata"));
    drawMapFast(worldState());
    const uint8_t mat = TilePropertyWindow(worldState().propertyWindow).cell(19, 11);
    test.expectEq(mat, TilePropertyWindow::OCCUPIED_BIT | TileProps::PRESSURE_PLATE,
                  F("lobby exit cached as pressure tile"));

    // Drive the real A edge at the authored clue sign from its west neighbor.
    {
        dialogMenu.clear();
        item::inventoryClear(LureZone::inventory());
        setFlagById(gameState, flag_gift);
        setFlagById(gameState, flag_started);
        gameState.playerLocation = static_cast<uint16_t>((73u << 8) | 80u);
        WorldEngine::init(worldState());
        worldState().motion.directionAndFlags =
            static_cast<uint8_t>(Direction::RIGHT);
        TilePropertyWindow window(worldState().propertyWindow);
        window.begin(77, 71);
        uint16_t row[TilePropertyWindow::WINDOW_WIDTH] = {};
        row[4] = TileProps::packTile(776, 0);
        window.writeRow(2, row);

        arduboy.currentButtonState = A_BUTTON;
        arduboy.previousButtonState = 0;
        FxReadCounter::resetFrame();
        WorldEngine::interact();
        arduboy.currentButtonState = arduboy.previousButtonState = 0;
        test.expectEq(dialogMenu.peek(), true, F("device clue queues dialog"));
        test.expectEq(item::inventoryNonZeroCount(LureZone::inventory()),
                      static_cast<uint8_t>(0), F("device clue leaves bag empty"));
        test.expectEq(FxReadCounter::count(), static_cast<uint16_t>(1),
                      F("device clue reads one script slot"));
        test.expectEq(FxReadCounter::markUpdate(), true,
                      F("device clue read is transition-declared"));
        dialogMenu.clear();
    }

    // The Trail Captain greets the player before the fight. Once complete
    // the same interaction shows the ending without a rematch.
    {
        auto faceBoss = []() {
            gameState.playerLocation = static_cast<uint16_t>((19u << 8) | 191u);
            WorldEngine::init(worldState());
            worldState().motion.directionAndFlags =
                static_cast<uint8_t>(Direction::UP);
        };
        auto pressA = []() {
            arduboy.currentButtonState = A_BUTTON;
            arduboy.previousButtonState = 0;
            WorldEngine::interact();
            arduboy.currentButtonState = arduboy.previousButtonState = 0;
        };

        clearFlagById(gameState, flag_beta_complete);
        setFlagById(gameState, flag_gift);
        setFlagById(gameState, flag_started);
        player.basic();
        gameState.state = GameState_t::WORLD;
        faceBoss();
        pressA();
        test.expectEq(gameState.state == GameState_t::WORLD && dialogMenu.dialogCount == 1,
                      true, F("captain greeting"));
        arduboy.currentButtonState = arduboy.previousButtonState = A_BUTTON;
        WorldEngine::runMap(worldState());
        test.expectEq(gameState.state == GameState_t::WORLD && dialogMenu.peek(),
                      true, F("held A keeps greeting"));
        arduboy.previousButtonState = 0;
        WorldEngine::runMap(worldState());
        arduboy.currentButtonState = 0;
        test.expectEq(gameState.state, GameState_t::BATTLE,
                      F("device boss trigger starts the fight"));
        test.expectEq(battleSession().state().partyCount[1], 3,
                      F("device boss is trio"));
        test.expectEq(battleSession().state().active[1].id, 10,
                      F("device boss is ember"));
        test.expectEq(battleSession().state().active[1].level, 4,
                      F("device boss is level 4"));
        exitBattle();
        gameState.state = GameState_t::WORLD;

        setFlagById(gameState, flag_beta_complete);
        faceBoss();
        pressA();
        test.expectEq(gameState.state, GameState_t::WORLD,
                      F("device completed boss stays in world"));
        // Packet .16 forced adaptation: the ending is now the script
        // reminder dialog from the boss face record, not the native
        // LureZone message.
        test.expectEq(dialogMenu.peek(), true,
                      F("device completed boss shows the ending"));
        dialogMenu.clear();
    }

    // P10 held A through the real justPressed path: a fresh A edge walks
    // picker -> offers -> confirm -> commit/result -> world exactly once
    // per transition; holding A (previous == current) across runMap
    // frames neither advances, spends, dismisses nor double-commits.
    {
        storeFresh();
        player = Player();
        item::inventoryClear(LureZone::inventory());
        item::inventoryAdd(LureZone::inventory(), item::ItemKind::Lure,
                           item::lureId(1, 0), 1);
        LureZone::closePicker();
        LureZone::clear();
        setFlagById(gameState, flag_gift);
        setFlagById(gameState, flag_started);
        gameState.state = GameState_t::WORLD;
        gameState.playerLocation = static_cast<uint16_t>((76u << 8) | 78u);
        WorldEngine::init(worldState());
        WorldEngine::loadMap(worldState(), 0, 0);
        LureZone::openPicker();
        auto freshFrame = []() {
            arduboy.currentButtonState = A_BUTTON;
            arduboy.previousButtonState = 0;
            WorldEngine::runMap(worldState());
            arduboy.currentButtonState = 0;
            arduboy.previousButtonState = 0;
        };
        auto holdFrame = []() {
            arduboy.currentButtonState = A_BUTTON;
            arduboy.previousButtonState = A_BUTTON;
            WorldEngine::runMap(worldState());
            arduboy.currentButtonState = 0;
            arduboy.previousButtonState = 0;
        };
        const uint8_t offersPage =
            static_cast<uint8_t>(LureZone::BoxPage::Offers);
        const uint8_t confirmPage =
            static_cast<uint8_t>(LureZone::BoxPage::Confirm);
        freshFrame();
        test.expectEq(static_cast<uint8_t>(LureZone::boxPage()), offersPage,
                      F("P10 fresh A opens offers"));
        for (uint8_t i = 0; i < 3; ++i) holdFrame();
        test.expectEq(static_cast<uint8_t>(LureZone::boxPage()), offersPage,
                      F("P10 held A stays on offers"));
        freshFrame();
        test.expectEq(static_cast<uint8_t>(LureZone::boxPage()), confirmPage,
                      F("P10 fresh A opens confirm"));
        for (uint8_t i = 0; i < 2; ++i) holdFrame();
        test.expectEq(item::inventoryCount(LureZone::inventory(),
                                           item::ItemKind::Lure,
                                           item::lureId(1, 0)),
                      static_cast<uint8_t>(1), F("P10 held A spends nothing"));
        freshFrame();
        test.expectEq(static_cast<uint8_t>(LureZone::boxResult()),
                      static_cast<uint8_t>(LureZone::BoxResult::Stored),
                      F("P10 fresh confirm stores once"));
        for (uint8_t i = 0; i < 2; ++i) holdFrame();
        test.expectEq(collectionMenuWorldPage() == CollectionPage::Joined,
                      true, F("held A keeps profile"));
        freshFrame(); // Dismiss the recruit profile before scripted movement.
        test.expectEq(collectionMenuWorldOpen(), false, F("profile dismissed"));
        dialogMenu.clear(); // the chosen page is script-owned
        test.expectEq(LureZone::pickerOpen(), false,
                      F("P11 commit closes the box"));
        test.expectEq(item::inventoryCount(LureZone::inventory(),
                                           item::ItemKind::Lure,
                                           item::lureId(1, 0)),
                      static_cast<uint8_t>(0),
                      F("P10 held A never double-spends"));
        test.expectEq(gameState.state, GameState_t::WORLD,
                      F("P10 dismissal returns to world"));
        LureZone::closePicker();
        item::inventoryClear(LureZone::inventory());
    }

    // P13 scripted walking on the real frame loop: one and eight authored
    // tiles, blocked first tile, mid-walk obstruction, chunk seam, A/held
    // input locked out, no encounter roll on a scripted step while the
    // manual control step still rolls, and painted stack headroom across
    // the whole walk path.
    {
        // VM decode on device: all four directions at the 8-step bound
        // round-trip into one by-value request. Out-of-range dir/steps are
        // not a live state: the compiler bounds them at parse time and the
        // packed-profile checker re-decodes dir 0..3 / steps 1..8 before
        // packing, so the shipping VM copies authored operands as-is and the
        // suite asserts no runtime refusal.
        for (uint8_t dir = 0; dir < 4; ++dir) {
            const uint8_t body[4] = {
                static_cast<uint8_t>(EventOpcode::Move), dir, 8,
                static_cast<uint8_t>(EventOpcode::End)};
            const EventRequest request =
                vm.runBody(body, sizeof(body), EventFacts());
            test.expectEq(request.kind,
                          static_cast<uint8_t>(EventRequestKind::Move),
                          F("move kind"));
            test.expectEq(request.a, dir, F("move dir"));
            test.expectEq(request.b, static_cast<uint8_t>(8),
                          F("move steps"));
        }
        auto beginWalk = [](uint8_t x, uint8_t y, uint8_t direction,
                            uint8_t steps) {
            gameState.state = GameState_t::WORLD;
            gameState.playerLocation = To1D(x, y);
            WorldEngine::init(worldState());
            WorldEngine::queueScriptMove(worldState(),
                                         static_cast<Direction>(direction),
                                         steps);
            dialogMenu.clear();
            arduboy.currentButtonState = arduboy.previousButtonState = 0;
        };
        auto walkFrames = [](uint8_t encounterX, uint8_t wallX,
                             uint8_t count) {
            for (uint8_t i = 0; i < count; ++i) {
                TilePropertyWindow window(worldState().propertyWindow);
                window.begin(0, 0);
                for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT;
                     ++row) {
                    uint16_t cells[TilePropertyWindow::WINDOW_WIDTH] = {};
                    for (uint8_t col = 0;
                         col < TilePropertyWindow::WINDOW_WIDTH; ++col) {
                        uint8_t props = TileProps::PROP_WALKABLE;
                        if (col == encounterX)
                            props |= TileProps::PROP_ENCOUNTER;
                        if (col == wallX) props = 0;
                        cells[col] = TileProps::packTile(1, props);
                    }
                    window.writeRow(row, cells);
                }
                WorldEngine::runMap(worldState());
            }
        };

        walk_device_detail::rngCalls = 0;
        StepEventTest::setEncounterRng(walk_device_detail::countRng);

        beginWalk(2, 2, static_cast<uint8_t>(Direction::RIGHT), 1);
        walkFrames(3, 0xFF, 16);
        test.expectEq(WorldEngine::location(), To1D(3, 2),
                      F("walk1 land"));
        test.expectEq(WorldEngine::scriptMoveStepsForTest(),
                      static_cast<uint8_t>(0),
                      F("walk1 clear"));
        test.expectEq(walk_device_detail::rngCalls, static_cast<uint8_t>(0),
                      F("walk no roll"));
        test.expectEq(gameState.state, GameState_t::WORLD,
                      F("walk no battle"));

        beginWalk(0, 2, static_cast<uint8_t>(Direction::RIGHT), 8);
        walkFrames(0xFF, 0xFF, 8 * 16);
        test.expectEq(WorldEngine::location(), To1D(8, 2),
                      F("walk8 land"));
        test.expectEq(WorldEngine::scriptMoveStepsForTest(),
                      static_cast<uint8_t>(0),
                      F("walk8 clear"));

        beginWalk(7, 2, static_cast<uint8_t>(Direction::RIGHT), 1);
        walkFrames(0xFF, 6, 16);
        test.expectEq(WorldEngine::location(), To1D(8, 2),
                      F("seam land"));
        test.expectEq(Chunk::chunkOfLocation(WorldEngine::location()),
                      static_cast<uint16_t>(1),
                      F("seam chunk"));

        beginWalk(2, 2, static_cast<uint8_t>(Direction::RIGHT), 2);
        walkFrames(0xFF, 3, 1);
        test.expectEq(WorldEngine::location(), To1D(2, 2),
                      F("block no move"));
        test.expectEq(WorldEngine::scriptMoveStepsForTest(),
                      static_cast<uint8_t>(0),
                      F("block clear"));

        beginWalk(2, 2, static_cast<uint8_t>(Direction::RIGHT), 3);
        walkFrames(0xFF, 4, 16 + 16);
        test.expectEq(WorldEngine::location(), To1D(3, 2),
                      F("mid land"));
        test.expectEq(WorldEngine::scriptMoveStepsForTest(),
                      static_cast<uint8_t>(0),
                      F("mid clear"));

        // A fresh A during the walk opens no nested record and does not
        // steer; the authored walk still completes.
        beginWalk(2, 2, static_cast<uint8_t>(Direction::RIGHT), 2);
        arduboy.currentButtonState = A_BUTTON | DOWN_BUTTON;
        arduboy.previousButtonState = 0;
        walkFrames(0xFF, 0xFF, 1);
        test.expectEq(dialogMenu.peek(), false,
                      F("walk no dialog"));
        arduboy.currentButtonState = arduboy.previousButtonState = 0;
        walkFrames(0xFF, 0xFF, 31);
        test.expectEq(WorldEngine::location(), To1D(4, 2),
                      F("walk held"));

        // Manual control: the ordinary step path still rolls an encounter,
        // proving the scripted suppression above is meaningful.
        walk_device_detail::rngCalls = 0;
        gameState.state = GameState_t::WORLD;
        player.basic();
        player.creatureHPs[0] = player.party[0].hp;
        gameState.playerLocation = To1D(2, 2);
        WorldEngine::init(worldState());
        worldState().motion.directionAndFlags =
            static_cast<uint8_t>(Direction::RIGHT) | 0x04;
        for (uint8_t i = 0; i < 16; ++i) {
            if (i == 15) {
                TilePropertyWindow window(worldState().propertyWindow);
                window.begin(0, 0);
                for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT;
                     ++row) {
                    uint16_t cells[TilePropertyWindow::WINDOW_WIDTH] = {};
                    for (uint8_t col = 0;
                         col < TilePropertyWindow::WINDOW_WIDTH; ++col) {
                        const uint8_t props =
                            col == 3 ? (TileProps::PROP_WALKABLE |
                                        TileProps::PROP_ENCOUNTER)
                                     : TileProps::PROP_WALKABLE;
                        cells[col] = TileProps::packTile(1, props);
                    }
                    window.writeRow(row, cells);
                }
            }
            WorldEngine::moveChar(worldState());
        }
        test.expectEq(walk_device_detail::rngCalls, static_cast<uint8_t>(1),
                      F("manual roll"));
        StepEventTest::setEncounterRng(nullptr);

        // P13 global-hook walk: the shared consumer queues a walk returned by
        // a global body (applied by value; the VM half is proven above and in
        // test_scripts), waits for a queued page, walks two tiles and
        // dispatches exactly one `moved` read. This segment carries the
        // painted stack headroom for the whole walk path.
        gameState.state = GameState_t::WORLD;
        gameState.playerLocation = To1D(2, 2);
        WorldEngine::init(worldState());
        dialogMenu.clear();
        arduboy.currentButtonState = arduboy.previousButtonState = 0;
        EventRequest globalMove = {};
        globalMove.kind = static_cast<uint8_t>(EventRequestKind::Move);
        globalMove.a = static_cast<uint8_t>(Direction::RIGHT);
        globalMove.b = 2;
        const uint16_t base =
            reinterpret_cast<uint16_t>(&stack_fx_test_detail::__bss_end);
        const uint16_t top = stack_fx_test_detail::paintStack();
        WorldEngine::applyGlobalRequestForTest(globalMove);
        test.expectEq(WorldEngine::scriptMoveStepsForTest(),
                      static_cast<uint8_t>(2),
                      F("gmove queue"));
        dialogMenu.pushScriptPage(0);
        walkFrames(0xFF, 0xFF, 5);
        test.expectEq(WorldEngine::location(), To1D(2, 2),
                      F("gmove wait"));
        arduboy.currentButtonState = A_BUTTON;
        arduboy.previousButtonState = 0;
        walkFrames(0xFF, 0xFF, 1);
        arduboy.currentButtonState = arduboy.previousButtonState = 0;
        test.expectEq(dialogMenu.peek(), false, F("gmove dismiss"));
        walkFrames(0xFF, 0xFF, 31);
        FxReadCounter::resetFrame();
        walkFrames(0xFF, 0xFF, 1);
        test.expectEq(WorldEngine::location(), To1D(4, 2),
                      F("gmove land"));
        test.expectEq(WorldEngine::scriptMoveStepsForTest(),
                      static_cast<uint8_t>(0),
                      F("gmove clear"));
        test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                      F("gmove read"));
        const uint16_t headroom =
            stack_fx_test_detail::lowWater(base, top) - base;
        test.expectEq(headroom >= stack_fx_test_detail::MIN_HEADROOM, true,
                      F("gmove stack"));
        Serial.print(F("gwalk headroom=")); Serial.println(headroom);
        dialogMenu.clear();
        gameState.state = GameState_t::WORLD;
        gameState.playerLocation = To1D(78, 76);
        WorldEngine::init(worldState());
    }

    test.report(F("test_world_player"));
}
void loop() { exit(0); }
