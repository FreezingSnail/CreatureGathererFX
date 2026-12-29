#include "World.hpp"
#include "Ice.hpp"
#include "WorldCollision.hpp"
#include "StepEvent.hpp"
#include "Encounter.hpp"
#include "LureZone.hpp"
#include "LureStation.hpp"
#include "FieldSource.hpp"
#include "../arena/ArenaShipping.hpp"
#include <string.h>
#include "../menu/CollectionMenu.hpp"
#include "../menu/InventoryMenu.hpp"
#include "TileProps.hpp"
#include "../../item/Inventory.hpp"
#include "../../item/ItemIds.hpp"
#include "../../lib/FxRead.hpp"
#include "../../player/Player.hpp"
#include "../../flags/flags.hpp"
#include "../../fxdata.h"
#include "../../vm/ScriptVM.hpp"
#include "../../save/SaveFile.hpp"

#ifndef TEST
#include "../../common.hpp"
#include "../../globals.hpp"
#else
#include <Arduboy2.h>
#include "../../GameState.hpp"
extern GameState gameState;
extern Player player;
#include "../menu/DialogMenu.hpp"
extern DialogMenu dialogMenu;
extern bool worldInteractionJustPressedA();
extern bool worldInteractionDialogActive();
extern void worldInteractionPopDialog();
extern void worldInteractionReadScript(uint24_t address, uint8_t *buffer, uint8_t length);
extern EventRequest worldInteractionRunScript(uint8_t *script, uint16_t currentTile, uint16_t targetTile);
extern uint24_t worldInteractionScriptsBase();
extern uint8_t worldMovementButtons();
extern uint8_t worldPickerButtons();
#endif

namespace {
constexpr uint8_t TILE_SIZE = 16;
constexpr uint8_t DIRECTION_MASK = 0x03;
constexpr uint8_t MOVING_MASK = 0x04;
constexpr uint8_t WALK_MASK_BITS = 0x38;
constexpr uint8_t GLIDE = 0x40;
constexpr uint8_t WALK_SHIFT = 3;

#ifndef WORLD_TEST
// One by-value battle result awaiting dispatch, kept outside the ModeState
// union because exitBattle reconstructs that union. Consumed exactly once
// at the top of the next world frame so the battle return edge cannot also
// be read as a world interaction or step. WorldEngine::init() clears it:
// a freshly constructed world (exitBattle, test freshGame) abandons any
// result queued for a previous construction, and BattleFlow queues only
// after exitBattle, never before.
BattleResultFacts pendingBattleResult = {BATTLE_RESULT_NONE, 0, 0};
#endif

// P13 authored-walk state: tiles still to walk, 0 = no scripted walk. The
// pending direction lives in motion.directionAndFlags -- input and
// interaction are locked out while a walk is queued or running, so nothing
// can overwrite it and no copy is needed. Cleared by WorldEngine::init() so
// a fresh world never inherits a stale walk.
uint8_t scriptSteps = 0;
bool openingSceneVisible;
#ifndef WORLD_TEST
// 0xFF means no challenge behind the popup; dense trainer rows start at
// 0, so row 0 must remain a valid pending challenge (biug.4). Trainer
// rows are < 128 (IfDefeated bound), so 0xFF can never name a real row.
uint8_t pendingTrainer = 0xFF;

void startChallenge(uint8_t row) {
    enterBattle();
    battleSession().beginTrainer(row);
    gameState.state = GameState_t::BATTLE;
}
#endif

// Default dispatch facts (no guard operand set): one shared object so the
// opening and scripted-move result dispatches need no per-call construction.
const EventFacts kNoFacts;
#if defined(TEST) || defined(FX_READ_COUNTER)
const uint8_t *testInteractionScript = nullptr;
uint8_t testInteractionBytes = 0;
EventRequest testInteractionRequest = {};
bool testInteractionRequestArmed = false;
#endif

enum WalkMaskIndex : uint8_t {
    WALK_NONE = 0,
    WALK_LEFT = 1,
    WALK_RIGHT = 2,
    WALK_UP = 3,
    WALK_DOWN = 4
};

Direction direction(const WorldMotion &motion) {
    return static_cast<Direction>(motion.directionAndFlags & DIRECTION_MASK);
}

// The map is exactly 256 by 256. Change only the selected coordinate,
// and report whether it wrapped before collision or facing can use it.
bool adjacentTile(uint16_t location, Direction facing, uint16_t &target) {
    static_assert(Chunk::MAP_WIDTH_TILES == 256 && Chunk::MAP_HEIGHT_TILES == 256,
                  "coordinate wrap must coincide with the map edge");
    uint8_t x = static_cast<uint8_t>(location);
    uint8_t y = location >> 8;
    bool valid;
    switch (facing) {
    case Direction::LEFT: valid = x-- != 0; break;
    case Direction::RIGHT: valid = ++x != 0; break;
    case Direction::UP: valid = y-- != 0; break;
    default: valid = ++y != 0; break;
    }
    target = static_cast<uint16_t>(y) << 8 | x;
    return valid;
}

bool moving(const WorldMotion &motion) {
    return (motion.directionAndFlags & MOVING_MASK) != 0;
}

void setDirection(WorldMotion &motion, Direction value) {
    motion.directionAndFlags = static_cast<uint8_t>(
        (motion.directionAndFlags & ~DIRECTION_MASK) | static_cast<uint8_t>(value));
}

void setMoving(WorldMotion &motion, bool value) {
    if (value) motion.directionAndFlags |= MOVING_MASK;
    else motion.directionAndFlags &= static_cast<uint8_t>(~MOVING_MASK);
}

void setWalkMask(WorldMotion &motion, WalkMaskIndex value) {
    motion.directionAndFlags = static_cast<uint8_t>(
        (motion.directionAndFlags & ~WALK_MASK_BITS) |
        (static_cast<uint8_t>(value) << WALK_SHIFT));
}

uint8_t walkMask(const WorldMotion &motion) {
    switch ((motion.directionAndFlags & WALK_MASK_BITS) >> WALK_SHIFT) {
    case WALK_LEFT: return 0b10000000;
    case WALK_RIGHT: return 0b01000000;
    case WALK_UP: return 0b00100000;
    case WALK_DOWN: return 0b00001000;
    default: return 0;
    }
}

WalkMaskIndex walkMaskFor(Direction value) {
    switch (value) {
    case Direction::LEFT: return WALK_LEFT;
    case Direction::RIGHT: return WALK_RIGHT;
    case Direction::UP: return WALK_UP;
    case Direction::DOWN: return WALK_DOWN;
    }
    return WALK_NONE;
}

uint16_t origin(const WorldMotion &motion) {
    return static_cast<uint16_t>(motion.originLow) |
           (static_cast<uint16_t>(motion.originHigh) << 8);
}

void setOrigin(WorldMotion &motion, uint16_t value) {
    motion.originLow = static_cast<uint8_t>(value & 0xFF);
    motion.originHigh = static_cast<uint8_t>(value >> 8);
}

__attribute__((noinline)) void clearStep(WorldMotion &motion, uint16_t newOrigin) {
    motion.step = 0;
#ifdef CGFX_DUNGEON_DEMO
    motion.directionAndFlags &= ~GLIDE;
#endif
    setMoving(motion, false);
    setWalkMask(motion, WALK_NONE);
    setOrigin(motion, newOrigin);
}

bool interactionJustPressedA() {
#ifdef TEST
    return worldInteractionJustPressedA();
#else
    return arduboy.justPressed(A_BUTTON);
#endif
}
bool interactionDialogActive() {
#ifdef TEST
    return worldInteractionDialogActive();
#elif CGFX_DIALOG_QUEUE_ENABLED
    return dialogMenu.peek();
#else
    return false;
#endif
}

void popInteractionDialog() {
#ifdef TEST
    worldInteractionPopDialog();
#elif CGFX_DIALOG_QUEUE_ENABLED
    dialogMenu.popMenu();
#endif
}

void readInteractionScript(uint24_t address, uint8_t *script, uint8_t length) {
#ifdef TEST
    worldInteractionReadScript(address, script, length);
#elif defined(FX_READ_COUNTER)
    if (testInteractionScript != nullptr) {
        // Short fixture records have implicit zero padding to a full slot.
        if (testInteractionBytes && testInteractionBytes < length) {
            memset(script + testInteractionBytes, 0, length - testInteractionBytes);
            length = testInteractionBytes;
        }
        memcpy(script, testInteractionScript, length);
        testInteractionScript = nullptr;
        FxReadCounter::record();
        FxReadCounter::transitionExact(1);
        return;
    }
    FxRead::bytes(address, script, length);
    FxReadCounter::transitionExact(1);
#else
    FxRead::bytes(address, script, length);
    FxReadCounter::transitionExact(1);
#endif
}

EventRequest runInteractionScript(uint8_t *script, uint16_t currentTile, uint16_t targetTile) {
#ifdef TEST
    return worldInteractionRunScript(script, currentTile, targetTile);
#else
    // World consumes the returned EventRequest directly (packet .8): no
    // staging wrapper applies a Warp or discards Picker/Train/Wild here.
    EventFacts facts;
#if defined(FX_READ_COUNTER)
    if (testInteractionRequestArmed) {
        testInteractionRequestArmed = false;
        return testInteractionRequest;
    }
#endif
    return vm.runLocal(script, currentTile, targetTile, facts);
#endif
}

EventRequest runInteractionGlobal(uint8_t *script, EventFacts facts) {
#ifdef TEST
    // Host fake seam: the preset request stands in for the real global
    // body's result, exactly as runInteractionScript presets runLocal.
    (void)facts;
    return worldInteractionRunScript(script, 0, 0);
#else
    return vm.runGlobal(script, facts);
#endif
}

uint24_t interactionScriptsBase() {
#ifdef TEST
    return worldInteractionScriptsBase();
#else
    return scripts;
#endif
}

// One returned request -> world effect, shared by the local (interaction) and
// global dispatch paths so Heal/Warp/Move exist once. Text and flag effects
// already ran during dispatch; Warp repositions and the caller that can see a
// defeat warp rebuilds the motion/property window at the new location; Move
// queues the bounded authored walk (P13).
void applyWorldRequest(WorldTransient &world, const EventRequest &request) {
    if (request.kind == static_cast<uint8_t>(EventRequestKind::Heal)) {
        player.healParty();
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Warp)) {
        gameState.playerLocation = To1D(request.a, request.b);
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Move)) {
        WorldEngine::queueScriptMove(world, static_cast<Direction>(request.a),
                                     request.b);
    }
#ifndef WORLD_TEST
    else if (request.kind == static_cast<uint8_t>(EventRequestKind::Shop)) {
        shopMenuOpen(request.a);
    }
    const uint8_t joined = LureZone::takeJoinedSpecies();
    if (joined != 255) collectionMenuShowJoined(joined);
#endif
}

EventRequest runGlobalSlot(WorldTransient &world, uint8_t globalSlot,
                           const EventFacts &facts) {
    // One world-owned global body: read its slot, run it, restore motion and
    // apply the single returned request through the shared consumer. The
    // 128-byte slot overlays WorldMotion; text and flag effects already ran
    // during dispatch. Used by the battle-result, box, opening and
    // scripted-move result paths. The request is returned so the defeat path
    // can rebuild the window after its warp.
    const WorldMotion savedMotion = world.motion;
    readInteractionScript(
        Chunk::globalScriptSlotAddr(interactionScriptsBase(), globalSlot),
        world.script, Chunk::SCRIPT_SLOT_BYTES);
    const EventRequest request = runInteractionGlobal(world.script, facts);
    world.motion = savedMotion;
    applyWorldRequest(world, request);
    return request;
}

#ifndef WORLD_TEST
// Packet .11 battle-result dispatch (design §§4.2, 4.4): the pending facts
// were copied by value before exitBattle and queued after the world was
// reconstructed. Consume them exactly once here, before any input: pending
// is cleared before the slot read, the 128-byte slot overlays WorldMotion
// so motion is preserved across the read, and the caller returns without
// processing input this frame. Refused and defeat queue from packet .11;
// packet .12 adds wild_win, whose copied species/level facts feed the
// XP operation in the authored body (the native grants are deleted,
// so nothing dual-fires). P11 retires the guided deposit battle: no battle
// result selects stored/missed any more (only the box dispatches chosen/
// refused), so this function handles wild_win, defeat and trainer_win.
// Packet .16 adds trainer_win: every trainer Win queues it with the copied
// trainer row as the identity fact, and the authored body sets
// flag_beta_complete and queues the ending say only under `if trainer 24`,
// so an unrelated trainer win dispatches to no effect and no ordinary loot
// path runs.
void dispatchBattleResult(WorldTransient &world) {
    const BattleResultFacts facts = pendingBattleResult;
    pendingBattleResult = {BATTLE_RESULT_NONE, 0, 0};
    EventFacts eventFacts;
    if (facts.globalSlot == GLOBAL_TRAINER_WIN) {
        eventFacts.trainer = facts.identity;
        if (facts.identity < 128)
            progressBit(facts.identity, true);
    }
    // Packet .12: defeated-foe level for the wild_win xp op. Only the
    // wild_win body may legally contain that operation.
    eventFacts.foeLevel = facts.level;
    const EventRequest request =
        runGlobalSlot(world, facts.globalSlot, eventFacts);
    if (facts.globalSlot == GLOBAL_TRAINER_WIN && facts.identity < 128 && !dialogMenu.peek()) {
        // The generated row carries six little-endian direct IDs and their
        // count. The world owns the dialog again, and the script gets priority.
        static_assert(offsetof(DialogMenu, pageIndex) == 0 &&
                      offsetof(DialogMenu, dialogCount) == 12, "trainer reply queue layout");
        FxRead::bytes(trainerReplies + (uint16_t(facts.identity) << 4),
                      reinterpret_cast<uint8_t *>(&dialogMenu), 13);
        FxReadCounter::transitionExact(1);
    }
    if (request.kind == static_cast<uint8_t>(EventRequestKind::Warp)) {
        // Defeat body: rebuild motion/property state at the authored start
        // before the caller returns, so no stale window survives the warp.
        WorldEngine::syncFromLocation(world);
    }
    // Say effects already queued during dispatch, and the wild_win
    // XP already applied in-dispatch (packet .12).
}

// P11 box transaction hand-off: LureZone recorded the P09 BoxResult of the
// confirmed commit; dispatch the authored chosen (success) or refused
// (every refusal) global exactly once and close the modal picker, so the
// script-owned flag/text is the visible outcome. The BoxResult travels as a
// copied VM fact (no refusal predicate exists yet; the authored body is
// generic). Held A through the transition is consumed by the picker edge, so
// it cannot also dismiss or advance the queued page.
void dispatchBoxEvent(WorldTransient &world, uint8_t result) {
    const uint8_t globalSlot =
        result == static_cast<uint8_t>(LureZone::BoxResult::Stored)
            ? GLOBAL_CHOSEN
            : GLOBAL_REFUSED;
    runGlobalSlot(world, globalSlot, EventFacts{});
}
#endif

// P13 authored-walk advance. Called once per world frame while scriptSteps is
// non-zero and no queued page is up. Arming the next tile reuses the ordinary
// movement cursor and walk mask, so facing, animation and collision are the
// normal ones; the step path itself suppresses encounter rolls (moveChar).
// The result body is dispatched through the shared global consumer after the
// walk state and motion are already cleared, so exactly one result runs and a
// handler that authors another terminal cannot re-enter this walk.
void stepScriptMove(WorldTransient &world) {
    WorldMotion &motion = world.motion;
    uint8_t result = 0;
    if (!moving(motion)) {
        if (!WorldEngine::moveable(world)) {
            scriptSteps = 0;
            result = GLOBAL_BLOCKED;
        } else {
            setMoving(motion, true);
            setWalkMask(motion, walkMaskFor(direction(motion)));
        }
    }
    if (result == 0) {
        WorldEngine::moveChar(world);
        if (!moving(motion) && --scriptSteps == 0) result = GLOBAL_MOVED;
    }
    if (result != 0) runGlobalSlot(world, result, kNoFacts);
}

uint8_t movementButtons() {
#ifdef TEST
    return worldMovementButtons();
#else
    return static_cast<uint8_t>(
        Arduboy2Core::buttonsState() &
        (LEFT_BUTTON | RIGHT_BUTTON | UP_BUTTON | DOWN_BUTTON));
#endif
}

uint8_t pickerButtons() {
#ifdef TEST
    return worldPickerButtons();
#else
    const uint8_t edges = static_cast<uint8_t>(
        arduboy.currentButtonState & ~arduboy.previousButtonState);
    uint8_t buttons = 0;
#ifndef WORLD_TEST
    if (collectionMenuWorldOpen()) {
        if (edges & LEFT_BUTTON) buttons |= INVENTORY_MENU_LEFT;
        if (edges & RIGHT_BUTTON) buttons |= INVENTORY_MENU_RIGHT;
    } else if ((edges & RIGHT_BUTTON) && LureStation::openOverlay()) {
        buttons |= LureZone::PICKER_BTN_RIGHT;
    }
#endif
    if (edges & UP_BUTTON) buttons |= LureZone::PICKER_BTN_UP;
    if (edges & DOWN_BUTTON) buttons |= LureZone::PICKER_BTN_DOWN;
    if (edges & A_BUTTON) buttons |= LureZone::PICKER_BTN_A;
    if (edges & B_BUTTON) buttons |= LureZone::PICKER_BTN_B;
    return buttons;
#endif
}

// The pocket box keeps its TSX props for art/collision; its interaction is
// the compiled face record dispatched in interact() below.
}

#if defined(TEST) || defined(FX_READ_COUNTER)
void WorldEngine::setInteractionScriptForTest(const uint8_t *slot, uint8_t bytes) {
    testInteractionBytes = bytes;
    testInteractionScript = slot;
}
void WorldEngine::clearInteractionScriptForTest() {
    testInteractionScript = nullptr;
}
void WorldEngine::setInteractionRequestForTest(const EventRequest &request) {
    testInteractionRequest = request;
    testInteractionRequestArmed = true;
}
#endif

void WorldEngine::init(WorldTransient &world) {
#ifndef WORLD_TEST
    pendingBattleResult = {BATTLE_RESULT_NONE, 0, 0};
    LureZone::takeJoinedSpecies();
    pendingTrainer = 0xFF;
#endif
#if defined(TEST) || defined(FX_READ_COUNTER)
    FieldSource::reset();
#ifndef WORLD_TEST
    shopMenuReset();
#endif
#endif
#if !defined(WORLD_TEST) && !defined(CGFX_ARENA_DEMO)
    arena::shipping::reset();
#endif
    scriptSteps = 0;
    openingSceneVisible = false;
    world.activateMotion();
    TilePropertyWindow::invalidate(world.propertyWindow);
    Encounter::invalidate(world.zoneTableCache);
    world.motion.directionAndFlags = static_cast<uint8_t>(Direction::DOWN);
    world.motion.step = 0;
    setMoving(world.motion, false);
    setOrigin(world.motion, gameState.playerLocation);
}

void WorldEngine::loadMap(WorldTransient &world, uint8_t mapIndex, uint8_t submapIndex) {
    // The FX image contains one canonical map; it occupies map/submap 0/0.
    (void)mapIndex;
    (void)submapIndex;
    TilePropertyWindow::invalidate(world.propertyWindow);
    onChunkChange(world, Chunk::chunkOfLocation(gameState.playerLocation));
}

void WorldEngine::setPos(WorldTransient &world, uint8_t x, uint8_t y) {
    const uint16_t oldChunk = Chunk::chunkOfLocation(gameState.playerLocation);
    gameState.playerLocation = static_cast<uint16_t>(x) |
                               (static_cast<uint16_t>(y) << 8);
    clearStep(world.motion, gameState.playerLocation);
    TilePropertyWindow::invalidate(world.propertyWindow);
    const uint16_t newChunk = Chunk::chunkOfLocation(gameState.playerLocation);
    if (Chunk::chunkChanged(oldChunk, newChunk)) onChunkChange(world, newChunk);
}

uint16_t WorldEngine::location() {
    return gameState.playerLocation;
}

ViewOffset WorldEngine::view(const WorldTransient &world) {
    const WorldMotion &motion = world.motion;
    int8_t x = 0;
    int8_t y = 0;
    switch (direction(motion)) {
    case Direction::UP: y = static_cast<int8_t>(motion.step); break;
    case Direction::DOWN: y = -static_cast<int8_t>(motion.step); break;
    case Direction::LEFT: x = static_cast<int8_t>(motion.step); break;
    case Direction::RIGHT: x = -static_cast<int8_t>(motion.step); break;
    }
    ViewOffset result = {x, y, walkMask(motion)};
    return result;
}

uint8_t WorldEngine::playerFrame(const WorldTransient &world) {
    const WorldMotion &motion = world.motion;
    const uint8_t base = static_cast<uint8_t>(direction(motion)) * 3;
#ifdef CGFX_DUNGEON_DEMO
    if (motion.directionAndFlags & GLIDE) return base;
#endif
    // Four equal beats per tile. A one-tick idle pose flashes visibly
    // between consecutive tiles, especially on the side-facing sprites.
    if (!(motion.step & 4)) return base;
    return static_cast<uint8_t>(base + 1 + (motion.step >= 8));
}

void WorldEngine::syncFromLocation(WorldTransient &world) {
    const uint16_t published = gameState.playerLocation;
    if (published == origin(world.motion)) return;
    const uint16_t oldChunk = Chunk::chunkOfLocation(origin(world.motion));
    clearStep(world.motion, published);
    TilePropertyWindow::invalidate(world.propertyWindow);
    const uint16_t newChunk = Chunk::chunkOfLocation(published);
    if (Chunk::chunkChanged(oldChunk, newChunk)) onChunkChange(world, newChunk);
}

void WorldEngine::input(WorldTransient &world) {
    inputFromButtons(world, movementButtons());
}

#ifndef CGFX_DUNGEON_DEMO
// Read from the rendered window before it is invalidated at the tile boundary.
// Scripted walks retain their authored step count and speed.
constexpr uint8_t PLATE_CELL = TilePropertyWindow::OCCUPIED_BIT | TileProps::PRESSURE_PLATE;
static uint8_t currentCell(const WorldTransient &world) {
    const uint16_t pos = gameState.playerLocation;
    return TilePropertyWindow(world.propertyWindow).cell(static_cast<uint8_t>(pos), pos >> 8);
}
#endif

void WorldEngine::inputFromButtons(WorldTransient &world, uint8_t buttons) {
#if !defined(WORLD_TEST) && !defined(CGFX_DUNGEON_DEMO)
    // Storage has no interior map. Leave the player at the approach and
    // require a release or direction change before another walk-in.
    static bool enteredStorage;
    if (!(buttons & UP_BUTTON)) enteredStorage = false;
#endif
    Direction requested;
    bool hasRequest = true;
    if (buttons & LEFT_BUTTON) {
        requested = Direction::LEFT;
    } else if (buttons & RIGHT_BUTTON) {
        requested = Direction::RIGHT;
    } else if (buttons & UP_BUTTON) {
        requested = Direction::UP;
    } else if (buttons & DOWN_BUTTON) {
        requested = Direction::DOWN;
    } else {
        hasRequest = false;
    }

    WorldMotion &motion = world.motion;
    if (!hasRequest) {
        setMoving(motion, false);
        return;
    }
    setDirection(motion, requested);
    if (moveable(world)) {
        setMoving(motion, true);
        setWalkMask(motion, walkMaskFor(requested));
#if !defined(WORLD_TEST) && !defined(CGFX_DUNGEON_DEMO)
    } else if (requested == Direction::UP && !enteredStorage) {
        const uint16_t door = gameState.playerLocation - 256;
        if (TilePropertyWindow(world.propertyWindow).cell(
                static_cast<uint8_t>(door), door >> 8) & TileProps::PROP_COLLECTION_DOOR) {
            enteredStorage = true;
            collectionMenuOpenStorage();
        }
#endif
    }
}

__attribute__((noinline)) void WorldEngine::runMap(WorldTransient &world) {
#ifndef WORLD_TEST
    if (pendingBattleResult.globalSlot != BATTLE_RESULT_NONE) {
        // Packet .11: dispatch the captured battle result exactly once,
        // before sync/input/menus, and consume this frame. The script
        // defeat global owns heal+warp-to-start now (the native sequence
        // is deleted); the refused global owns its say; the wild_win
        // global owns the ordinary XP award (packet
        // .12). Returning here
        // keeps the terminal return edge out of interaction, menu and
        // step on this frame; a following fresh A dismisses any queued
        // recovery/refusal dialog through the ordinary dialog branch.
        dispatchBattleResult(world);
        return;
    }
#endif
    const uint8_t edges = pickerButtons();
    syncFromLocation(world);
    // P13: an authored walk owns the world until it finishes. Queued text is
    // dismissed by the ordinary dialog branch below; once it is gone the walk
    // drives one tile per frame through the ordinary movement path. Menus,
    // interaction, encounter rolls and nested scripts are locked out for the
    // whole walk (see the menu allowance and the movement chain), so a held
    // button can neither steer it nor leak a queued step.
    // (The boot intro card retired at P10; no world-freeze branch remains.)
    // The modal box flow (P10) freezes world movement while it is open.
    // pickerInput owns every edge: preview spends nothing, a fresh confirm
    // A commits exactly once inside LureZone, and there is no deposit
    // dispatch (the replaced picker-spend path is deleted). P11 consumes the
    // one-shot P09 result: success dispatches the authored chosen global
    // (starter flag/teaching), every refusal the refused global, then closes
    // the picker before any input can reach the world.
    if (LureStation::openOverlay()) {
        LureStation::input(edges);
        const uint8_t stationResult = LureStation::takePendingResult();
        if (stationResult != LureZone::BOX_RESULT_NONE) {
#ifndef WORLD_TEST
            dispatchBoxEvent(world, stationResult);
#endif
        }
        return;
    }
    if (LureZone::pickerOpen()) {
        LureZone::pickerInput(edges);
        const uint8_t boxResult = LureZone::takePendingResult();
        if (boxResult != LureZone::BOX_RESULT_NONE) {
            LureZone::closePicker();
#ifndef WORLD_TEST
            dispatchBoxEvent(world, boxResult);
#endif
        }
        return;
    }
#ifndef WORLD_TEST
    if (shopMenuWorldOpen()) {
        shopMenuInput(edges);
        return;
    }
#endif
    const bool fieldOpen = FieldSource::dialogOpen();
    const bool dialogOpen = interactionDialogActive();
#ifndef WORLD_TEST
    // The root menu and its bag/collection pages own fresh edges and freeze
    // the world while they are up. They open only from an idle world, so a
    // held direction cannot pop the menu open mid-step; the world-test subset
    // binary has no menu renderer.
    if (collectionMenuWorldInput(edges,
                                 scriptSteps == 0 && !moving(world.motion) &&
                                     !dialogOpen && !fieldOpen,
                                 LureZone::inventory())) {
        // Consume a confirmed box-to-party choice here in WORLD, after the menu
        // has handled its own edges and before any world step can run.
        collectionMenuWorldApplyChoice(player);
        return;
    }
#endif
    if (dialogOpen || fieldOpen) {
        // P13: a walk queued behind text starts only after the last page is
        // dismissed; the dismissing A also never feeds a step or a menu.
        if (interactionJustPressedA()) {
            FieldSource::dismiss();
            popInteractionDialog();
            openingSceneVisible = false;
#ifndef WORLD_TEST
            if (pendingTrainer != 0xFF) {
                const uint8_t row = pendingTrainer;
                pendingTrainer = 0xFF;
                startChallenge(row);
                return;
            }
#endif
        }
    } else if (scriptSteps != 0) {
        stepScriptMove(world);
    } else if (moving(world.motion) && moveable(world)) {
        moveChar(world);
    } else {
        const uint16_t beforeInteract = gameState.playerLocation;
        interact();
        // A faced boss trigger starts a battle in this frame; the world union
        // storage now belongs to the battle, so no input/step may touch it.
        if (gameState.state != GameState_t::WORLD) return;
        if (gameState.playerLocation != beforeInteract) syncFromLocation(world);
        const bool modal = interactionDialogActive() || LureZone::pickerOpen() ||
                           LureStation::openOverlay() || FieldSource::dialogOpen()
#ifndef WORLD_TEST
                           || shopMenuWorldOpen() || collectionMenuWorldOpen()
#endif
            ;
        if (!modal) input(world);
        // Match the previous sketch path: the first animation pixel is applied
        // on the same frame that accepts the direction, for 16 ticks per tile.
        if (!modal && moving(world.motion) && moveable(world)) moveChar(world);
    }
}

void WorldEngine::queueScriptMove(WorldTransient &world, Direction direction,
                                  uint8_t steps) {
    scriptSteps = steps;
    setDirection(world.motion, direction);
}

#ifdef CGFX_DUNGEON_DEMO
void WorldEngine::setGliding(WorldTransient &world, bool enabled) {
    if (enabled) world.motion.directionAndFlags |= GLIDE;
    else world.motion.directionAndFlags &= ~GLIDE;
}
#endif

// Local scripts borrow the movement cursor. Restore it before the caller
// processes any returned action. On a plate, the stand record takes priority.
static EventRequest localEvent(WorldTransient &world, uint16_t playerTile, uint16_t targetTile) {
    const WorldMotion savedMotion = world.motion;
    const uint24_t slot = Chunk::scriptSlotAddr(interactionScriptsBase(), Chunk::chunkOfLocation(playerTile));
    readInteractionScript(slot, world.script, Chunk::SCRIPT_SLOT_BYTES);
    const EventRequest request =
        runInteractionScript(world.script, playerTile, targetTile);
    // Restore motion before any reposition, picker or mode change. Say and
    // flag effects were already applied by the VM during dispatch.
    world.motion = savedMotion;
    return request;
}

void WorldEngine::moveChar(WorldTransient &world) {
    WorldMotion &motion = world.motion;
    if (!moving(motion)) return;
    const Direction moveDirection = direction(motion);
#ifdef CGFX_DUNGEON_DEMO
    motion.step += (motion.directionAndFlags & GLIDE) ? Ice::STEP_PIXELS : 1;
#else
    ++motion.step;
#endif
    if (motion.step != TILE_SIZE) return;

    const uint16_t oldLocation = gameState.playerLocation;
    uint16_t newLocation;
    adjacentTile(oldLocation, moveDirection, newLocation);
    gameState.playerLocation = newLocation;
    clearStep(motion, newLocation);

    const uint16_t oldChunk = Chunk::chunkOfLocation(oldLocation);
    const uint16_t newChunk = Chunk::chunkOfLocation(newLocation);
    if (Chunk::chunkChanged(oldChunk, newChunk)) onChunkChange(world, newChunk);

    // The destination property window remains readable during dispatch. It is
    // invalidated only after the hook because encounter gating is RAM-only.
    // P13: scripted walking reuses this step path but never rolls an
    // encounter or fires a step effect; manual steps keep the ordinary path.
#ifndef CGFX_DUNGEON_DEMO
    if (scriptSteps == 0) {
        const uint8_t cell = currentCell(world);
        if (cell == PLATE_CELL) {
            // Closed gates and solved plates can redirect the arriving player.
            // Invalidate the property window below, just as for ordinary steps.
            applyWorldRequest(world, localEvent(world, newLocation, newLocation));
        }
        onStepCell(cell);
    }
#endif
    if (gameState.state == GameState_t::WORLD) {
        TilePropertyWindow::invalidate(world.propertyWindow);
    }
}

#ifdef TEST
void WorldEngine::beginMoveForTest(WorldTransient &world, Direction value) {
    setDirection(world.motion, value);
    setMoving(world.motion, true);
    setWalkMask(world.motion, walkMaskFor(value));
}
#endif

void WorldEngine::onChunkChange(WorldTransient &world, uint16_t newChunk) {
    // A lure belongs to the authored zones, not one chunk: crossing between the
    // pocket's chunk 1 and chunk 33 keeps it, while entering a chunk with no
    // authored zone (load() returns false) clears it before the new zone's
    // encounter table takes over.
    if (!Chunk::validChunkId(newChunk)) {
        Encounter::invalidate(world.zoneTableCache);
        LureZone::clear();
        return;
    }
    if (!Encounter::load(world.zoneTableCache, newChunk)) LureZone::clear();
}

void WorldEngine::encounter() {
    // Wild rolls belong to onStepCell(), which receives the destination properties.
    // Keep this legacy symbol inert so callers cannot create a second roll path.
}

#ifndef WORLD_TEST
void WorldEngine::queueBattleResult(const BattleResultFacts &facts) {
    pendingBattleResult = facts;
}
#if defined(TEST)
const BattleResultFacts *WorldEngine::pendingBattleResultForTest() {
    return pendingBattleResult.globalSlot == BATTLE_RESULT_NONE
               ? nullptr
               : &pendingBattleResult;
}
#endif
#endif

#if defined(TEST) || defined(FX_READ_COUNTER)
uint8_t WorldEngine::scriptMoveStepsForTest() { return scriptSteps; }
void WorldEngine::applyGlobalRequestForTest(const EventRequest &request) {
    applyWorldRequest(worldState(), request);
}
#endif

bool WorldEngine::showingOpening() { return openingSceneVisible; }

void WorldEngine::fireStart() {
    openingSceneVisible = true;
    // Design §5.1: global slot 0 (index 0 after the 2048 local chunks) is
    // the start event. Called once from ordinary fresh seeding only;
    // load, defeat recovery and battle return never reach here, so the
    // opening cue cannot replay. The shared consumer preserves motion
    // across the slot read exactly as in interact().
    runGlobalSlot(worldState(), 0, kNoFacts);
}

bool WorldEngine::moveable(const WorldTransient &world) {
#ifdef CGFX_DUNGEON_DEMO
    extern bool dungeonCanStep(Direction);
    return dungeonCanStep(direction(world.motion));
#else
    uint16_t target;
    return adjacentTile(gameState.playerLocation, direction(world.motion), target) &&
           WorldCollision::canEnter(static_cast<uint8_t>(target), target >> 8,
                                    Chunk::MAP_WIDTH_TILES, Chunk::MAP_HEIGHT_TILES,
                                    world.propertyWindow);
#endif
}

void WorldEngine::interact() {
    if (!interactionJustPressedA() || interactionDialogActive() ||
        FieldSource::dialogOpen()) return;

    WorldTransient &world = worldState();
#ifndef CGFX_DUNGEON_DEMO
    if (currentCell(world) == PLATE_CELL) return;
#endif
    const uint16_t playerTile = gameState.playerLocation;
    uint16_t targetTile;
    if (!adjacentTile(playerTile, direction(world.motion), targetTile)) return;

#ifndef WORLD_TEST
    // The collection house is a blocked, faced door. Its bit comes from the
    // same resident window as collision, independent of script chunk edges.
    if (TilePropertyWindow(world.propertyWindow).cell(
            static_cast<uint8_t>(targetTile), targetTile >> 8) & TileProps::PROP_COLLECTION_DOOR) {
        collectionMenuOpenStorage();
        return;
    }
#endif

    if (FieldSource::tryChest(targetTile)) {
#ifndef WORLD_TEST
        const uint8_t result = FieldSource::outcome();
        if (result >= FieldSource::Treasure)
            cacheTreasureRow(result - FieldSource::Treasure);
#endif
        return;
    }

    // The faced box tile falls through to the script dispatch below once
    // per fresh A; ordinary movement never reaches here.

    // Reconciliation (explicit and tested): since packet .16 the boss
    // face record falls through to this dispatch like every other
    // landmark. Its authored guards own the whole interaction: with
    // flag_beta_complete set it queues the reminder say and stops, and
    // otherwise it returns the Train request (row 24) consumed below
    // AFTER motion is restored, so no compiled record dual-executes
    // with a native path and re-interaction can never re-fight. Box and
    // rest face records also fall through to this dispatch from neighbours;
    // each compiled record executes once per fresh A.
    // Guide and door records likewise fall through to the VM. Of the
    // globals, start (fireStart, packet .9), the P11 box hand-off
    // (dispatchBoxEvent after pickerInput; chosen/refused, no deposit
    // dispatch remains) and the battle results wild_win/defeat/trainer_win
    // (dispatchBattleResult at the top of runMap) are dispatched once from
    // the copied facts. Ordinary wild rewards are script-owned
    // since packet .12 (the native grant calls at the battle terminal
    // are deleted). Defeat recovery is script-owned since packet .11:
    // the native heal/start sequencing is deleted.
    const EventRequest request = localEvent(world, playerTile, targetTile);
#if !defined(CGFX_VM_CART_PROFILE)
    if (request.kind == static_cast<uint8_t>(EventRequestKind::Picker) ||
               request.kind ==
                   static_cast<uint8_t>(EventRequestKind::PickerRegular)) {
        // Open the box on the selected lure's authored offer group; the P11
        // starter mode below picks the starter triple instead.
        LureZone::openPicker();
    } else
#endif
    if (request.kind == static_cast<uint8_t>(EventRequestKind::Station)) {
        LureStation::open(request.a);
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Field)) {
        FieldSource::action(request.a);
    } else if (request.kind ==
               static_cast<uint8_t>(EventRequestKind::PickerStarter)) {
        // P11: the box face record selects the starter triple when the
        // campaign has no starter yet; confirm still spends one lure.
        LureZone::openPickerStarter();
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Train)) {
#ifndef WORLD_TEST
        // Scripted battle entry guard: a trainer/boss fight never starts
        // with no member able to fight (rest/heal above still applies).
        // Regular trainers queue two standalone lines. Keep the greeting
        // or drop it to expose the reply. Captains script their own replies.
        if (request.a < 128 && progressBit(request.a)) {
            dialogMenu.popMenu();
            return;
        }
        if (!dialogMenu.peek()) {
            if (player.canFight()) startChallenge(request.a);
            return;
        }
        dialogMenu.dialogCount = 1;
        if (player.canFight()) pendingTrainer = request.a;
#endif
#if !defined(WORLD_TEST) && !defined(CGFX_ARENA_DEMO)
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Arena)) {
        arena::shipping::request(request.a);
#endif
    } else {
        // Heal, Warp and the P13 Move request are the world-wide effects the
        // global consumers also use; one shared consumer keeps them single.
        applyWorldRequest(world, request);
    }
    // None (End/Stop/no exact match), Wild (no local consumer yet: the
    // guard restricts wild to the deposit global, whose guided battle
    // entry is packet .13, and no shipped local record returns it) and
    // UnhandledEffect (VM stopped at an opcode with no consumer yet;
    // unreachable for shipped guide/door/rest/box records per
    // the reconciliation above) are explicit no-ops after restoration.
}
