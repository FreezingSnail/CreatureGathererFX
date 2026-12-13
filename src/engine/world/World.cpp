#include "World.hpp"
#include "WorldCollision.hpp"
#include "StepEvent.hpp"
#include "Encounter.hpp"
#include "LureZone.hpp"
#include "../menu/CollectionMenu.hpp"
#include "TileProps.hpp"
#include "../../item/Inventory.hpp"
#include "../../item/ItemIds.hpp"
#include "../../lib/FxRead.hpp"
#include "../../player/Player.hpp"
#include "../../flags/flags.hpp"
#include "../../fxdata.h"
#include "../../vm/ScriptVM.hpp"

#ifndef TEST
#include "../../common.hpp"
#include "../../globals.hpp"
#else
#include <Arduboy2.h>
#include "../../GameState.hpp"
#include "../../plants/PlantGamestate.hpp"
extern GameState gameState;
extern Player player;
extern PlantGameState plants;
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
constexpr uint8_t WALK_SHIFT = 3;

// First-beta authored start from data/beta-area.toml (start_x/start_y =
// 12/4; the native authoring test pins this literal to the contract).
// Fresh seeding (CreatureGathererFX.ino) lands here; defeat recovery lands
// here through the defeat global's compiler-resolved `warp start` operand
// (packet .11), so no coordinate literal remains in this file. The (12,4)
// camera window x9..16/y2..5 shows box, plot, rest and guide on the first
// idle frame. The rest point needs no coordinate constant: its face script
// (id14 at 10,4) owns the interaction since packet .9, like the guide/door
// records.
#ifndef WORLD_TEST
// One by-value battle result awaiting dispatch, kept outside the ModeState
// union because exitBattle reconstructs that union. Consumed exactly once
// at the top of the next world frame so the battle return edge cannot also
// be read as a world interaction or step. WorldEngine::init() clears it:
// a freshly constructed world (exitBattle, test freshGame) abandons any
// result queued for a previous construction, and BattleFlow queues only
// after exitBattle, never before.
BattleResultFacts pendingBattleResult = {BATTLE_RESULT_NONE, 0, 0, 0};
// Packet .13: one latched deposit `wild` request, four bytes by value
// OUTSIDE the borrowed script slot and outside the ModeState union
// (the battle entry destroys both). Set only by dispatchDeposit when
// the VM returns the Wild request; consumed only by runMap after the
// queued instruction dialogs are dismissed with fresh A edges, and
// cleared BEFORE the lesson battle is entered. WorldEngine::init()
// abandons it like a pending battle result: the request is transient
// (design §5.4) and never checkpointed, so a reload before a manual
// SAVE simply replays from the last published bag and the player
// deposits again -- never a free battle.
EventRequest pendingWildRequest = {static_cast<uint8_t>(EventRequestKind::None),
                                   0, 0, 0};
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
    // Packet .10 supplies the one plot fact the plot record's stage
    // guards and plant/harvest operations read: the authored plot's
    // live stage. Other records claim no stage fact.
    EventFacts facts;
    facts.stagePlot = FIRST_BETA_PLOT_INDEX;
    facts.stage = plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX);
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

// Packet .10 deposit dispatch (design §4.2): a picker spend has already
// decremented the bag exactly once, activated the lure zone and closed
// the picker exactly once; only then is the deposit global (slot index
// 1 after start) dispatched. Packet .13: when the body (not caught yet)
// queues its two instruction says and returns `wild 9 3 gather`, the
// four-byte request is latched outside the borrowed slot above; runMap
// waits for the final fresh dismissal before clearing it and entering
// the lesson battle. After flag_caught the body stops instead, no
// request latches, and the zone simply stays normally active for
// ordinary step encounters. Motion is preserved across the overlay
// slot exactly as in fireStart/interact.
void dispatchDeposit(WorldTransient &world) {
    const WorldMotion savedMotion = world.motion;
    readInteractionScript(
        Chunk::globalScriptSlotAddr(interactionScriptsBase(), 1), world.script,
        Chunk::SCRIPT_SLOT_BYTES);
    const EventRequest request = runInteractionGlobal(world.script, EventFacts());
    world.motion = savedMotion;
    if (request.kind == static_cast<uint8_t>(EventRequestKind::Heal)) {
        player.healParty();
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Wild)) {
#ifndef WORLD_TEST
        pendingWildRequest = request;
#endif
    }
    // None/Stop (the post-caught deposit) leaves the zone untouched.
}

#ifndef WORLD_TEST
// Packet .11 battle-result dispatch (design §§4.2, 4.4): the pending facts
// were copied by value before exitBattle and queued after the world was
// reconstructed. Consume them exactly once here, before any input: pending
// is cleared before the slot read, the 128-byte slot overlays WorldMotion
// so motion is preserved across the read, and the caller returns without
// processing input this frame. Refused and defeat queue from packet .11;
// packet .12 adds wild_win, whose copied species/level facts feed the
// material/heals/xp operations in the authored body (the native grants
// are deleted, so nothing dual-fires). Packet .13 adds stored and
// missed, and supplies the guided fact they guard on: the copied cue is
// 2 exactly for the deposit lesson battle (BattleFlow), 1 for an
// ordinary gatherable wild and 0 otherwise, so `if guided clear_lure`
// clears the zone only on a failed lesson while ordinary gathers keep
// theirs. The stored body sets flag_caught only here, on the result
// BattleFlow queued from an actual storeAdd success. Packet .16 adds
// trainer_win: every trainer Win queues it with the copied trainer row
// as the identity fact, and the authored body sets flag_beta_complete
// and queues the ending say only under `if trainer 24`, so an unrelated
// trainer win dispatches to no effect and no ordinary loot path runs.
void dispatchBattleResult(WorldTransient &world) {
    const BattleResultFacts facts = pendingBattleResult;
    pendingBattleResult = {BATTLE_RESULT_NONE, 0, 0, 0};
    const WorldMotion savedMotion = world.motion;
    readInteractionScript(
        Chunk::globalScriptSlotAddr(interactionScriptsBase(), facts.globalSlot),
        world.script, Chunk::SCRIPT_SLOT_BYTES);
    EventFacts eventFacts;
    eventFacts.guided = facts.cue == 2 ? 1 : 0;
    if (facts.globalSlot == GLOBAL_TRAINER_WIN) eventFacts.trainer = facts.identity;
    // Packet .12: defeated-foe facts for the wild_win material/xp ops.
    // Identity/level are always the copied opponent facts; only the
    // wild_win body may legally contain those operations.
    eventFacts.foeSpecies = facts.identity;
    eventFacts.foeLevel = facts.level;
    const EventRequest request = runInteractionGlobal(world.script, eventFacts);
    world.motion = savedMotion;
    if (request.kind == static_cast<uint8_t>(EventRequestKind::Heal)) {
        player.healParty();
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Warp)) {
        // Defeat body: the VM already applied the preceding heal
        // in-dispatch (packet .9 pattern); the compiler resolved
        // `warp start` to the authored start operands. Reposition once
        // and rebuild motion/property state at the new location before
        // the caller returns, so no stale window survives the warp.
        gameState.playerLocation = To1D(request.a, request.b);
        WorldEngine::syncFromLocation(world);
    }
    // Say effects already queued during dispatch, and the wild_win
    // material/heals/xp grants already applied in-dispatch (packet .12).
    // Picker/Train/Wild/Plant/Harvest/UnhandledEffect are not produced
    // by the shipped refused/defeat/wild_win bodies and are explicit
    // no-ops here.
}
#endif

bool facedTile(uint16_t playerLocation, Direction facing, uint16_t &target) {
    int16_t x = static_cast<uint8_t>(playerLocation & 0xFF);
    int16_t y = static_cast<uint8_t>(playerLocation >> 8);
    switch (facing) {
    case Direction::UP: --y; break;
    case Direction::DOWN: ++y; break;
    case Direction::LEFT: --x; break;
    case Direction::RIGHT: ++x; break;
    }
    if (x < 0 || y < 0 || x >= Chunk::MAP_WIDTH_TILES || y >= Chunk::MAP_HEIGHT_TILES) {
        return false;
    }
    target = static_cast<uint16_t>((static_cast<uint16_t>(y) << 8) |
                                   static_cast<uint16_t>(x));
    return true;
}

uint8_t movementButtons() {
#ifdef TEST
    return worldMovementButtons();
#else
    uint8_t buttons = 0;
    if (arduboy.pressed(LEFT_BUTTON)) buttons |= LEFT_BUTTON;
    if (arduboy.pressed(RIGHT_BUTTON)) buttons |= RIGHT_BUTTON;
    if (arduboy.pressed(UP_BUTTON)) buttons |= UP_BUTTON;
    if (arduboy.pressed(DOWN_BUTTON)) buttons |= DOWN_BUTTON;
    return buttons;
#endif
}

uint8_t pickerButtons() {
#ifdef TEST
    return worldPickerButtons();
#else
    uint8_t buttons = 0;
    if (arduboy.justPressed(UP_BUTTON)) buttons |= LureZone::PICKER_BTN_UP;
    if (arduboy.justPressed(DOWN_BUTTON)) buttons |= LureZone::PICKER_BTN_DOWN;
    if (arduboy.justPressed(A_BUTTON)) buttons |= LureZone::PICKER_BTN_A;
    if (arduboy.justPressed(B_BUTTON)) buttons |= LureZone::PICKER_BTN_B;
    return buttons;
#endif
}

// The pocket box and plot tiles keep their TSX props for art/collision,
// but since packet .10 their interactions are the compiled face records
// dispatched in interact() below, not property-window hooks.
}

void WorldEngine::init(WorldTransient &world) {
#ifndef WORLD_TEST
    pendingBattleResult = {BATTLE_RESULT_NONE, 0, 0, 0};
    pendingWildRequest = {static_cast<uint8_t>(EventRequestKind::None), 0, 0, 0};
#endif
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
    return base + (motion.step == 0 ? 0 : motion.step < 8 ? 1 : 2);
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

void WorldEngine::inputFromButtons(WorldTransient &world, uint8_t buttons) {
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
    }
}

void WorldEngine::runMap(WorldTransient &world) {
#ifndef WORLD_TEST
    if (pendingBattleResult.globalSlot != BATTLE_RESULT_NONE) {
        // Packet .11: dispatch the captured battle result exactly once,
        // before sync/input/menus, and consume this frame. The script
        // defeat global owns heal+warp-to-start now (the native sequence
        // is deleted); the refused global owns its say; the wild_win
        // global owns the ordinary material/heals/xp grants (packet
        // .12). Returning here
        // keeps the terminal return edge out of interaction, menu and
        // step on this frame; a following fresh A dismisses any queued
        // recovery/refusal dialog through the ordinary dialog branch.
        dispatchBattleResult(world);
        return;
    }
#endif
    syncFromLocation(world);
#ifndef WORLD_TEST
    // Packet .13: a latched deposit wild request owns the frame until
    // its queued instruction dialogs are dismissed. While any dialog
    // remains, only a FRESH A edge pops one (the deposit spend edge and
    // a held A never dismiss, so deposit-then-held-A cannot skip the
    // lesson), and steps, the root menu (hence SAVE), the picker and
    // interactions are all blocked above their branches. The frame
    // that pops the last dialog still returns here, so that dismissal
    // edge is consumed in WORLD; on the next frame, with no dialog
    // left, the request is cleared BEFORE the real gatherable wild is
    // entered -- no random step roll, no second spend, no forced
    // input. The battle's own choice-entry frame consumes the next
    // edge, so the dismissal press can never select an action.
    if (pendingWildRequest.kind ==
        static_cast<uint8_t>(EventRequestKind::Wild)) {
        if (interactionDialogActive()) {
            if (interactionJustPressedA()) popInteractionDialog();
            return;
        }
        const EventRequest wild = pendingWildRequest;
        pendingWildRequest = {static_cast<uint8_t>(EventRequestKind::None),
                              0, 0, 0};
        const bool gatherCue = wild.c != 0;
        // The active tier rate is read once here, at entry (the same
        // snapshot StepEvent takes for a step encounter), never per
        // frame. Movement and steps were blocked while latched, so
        // the deposited charge has not decayed in the meantime.
        const uint8_t tierRate =
            gatherCue && LureZone::active()
                ? item::lureRateOf(LureZone::lureTier(LureZone::id()))
                : 0;
        // Scripted battle entry guard: an empty or all-fainted party never
        // starts the lesson battle (the request is already consumed).
        if (!player.canFight()) return;
        enterBattle();
        battleSession().beginWild(wild.a, wild.b, gatherCue, tierRate,
                                  gatherCue);
        gameState.state = GameState_t::BATTLE;
        return;
    }
#endif
    // The boot intro card freezes the world; any fresh button edge dismisses it.
    if (LureZone::introActive()) {
        LureZone::introInput(pickerButtons());
        return;
    }
    // A deposited material picker freezes world movement while it is open.
    // Only a real spend (pickerInput returns true) dispatches deposit;
    // B/cancel and a refused A never decrement and never dispatch.
    if (LureZone::pickerOpen()) {
        if (LureZone::pickerInput(pickerButtons())) dispatchDeposit(world);
        return;
    }
#ifndef WORLD_TEST
    // The root menu and its bag/collection pages own fresh edges and freeze
    // the world while they are up. They open only from an idle world, so a
    // held direction cannot pop the menu open mid-step; the world-test subset
    // binary has no menu renderer.
    if (collectionMenuWorldInput(pickerButtons(),
                                 !moving(world.motion) && !interactionDialogActive(),
                                 LureZone::inventory())) {
        // Consume a confirmed box-to-party choice here in WORLD, after the menu
        // has handled its own edges and before any world step can run.
        collectionMenuWorldApplyChoice(player);
        return;
    }
#endif
    if (interactionDialogActive()) {
        if (interactionJustPressedA()) popInteractionDialog();
    } else if (moving(world.motion) && moveable(world)) {
        moveChar(world);
    } else {
        const uint16_t beforeInteract = gameState.playerLocation;
        interact();
        // A faced boss trigger starts a battle in this frame; the world union
        // storage now belongs to the battle, so no input/step may touch it.
        if (gameState.state != GameState_t::WORLD) return;
        if (gameState.playerLocation != beforeInteract) syncFromLocation(world);
        if (!interactionDialogActive() && !LureZone::pickerOpen()) input(world);
        // Match the previous sketch path: the first animation pixel is applied
        // on the same frame that accepts the direction, for 16 ticks per tile.
        if (!interactionDialogActive() && !LureZone::pickerOpen() &&
            moving(world.motion) && moveable(world)) {
            moveChar(world);
        }
    }
}

void WorldEngine::moveChar(WorldTransient &world) {
    WorldMotion &motion = world.motion;
    if (!moving(motion)) return;
    const Direction moveDirection = direction(motion);
    ++motion.step;
    if (motion.step != TILE_SIZE) return;

    const uint16_t oldLocation = gameState.playerLocation;
    int16_t x = static_cast<uint8_t>(oldLocation & 0xFF);
    int16_t y = static_cast<uint8_t>(oldLocation >> 8);
    switch (moveDirection) {
    case Direction::UP: --y; break;
    case Direction::DOWN: ++y; break;
    case Direction::LEFT: --x; break;
    case Direction::RIGHT: ++x; break;
    }
    const uint16_t newLocation = static_cast<uint16_t>(x) |
                                 (static_cast<uint16_t>(y) << 8);
    gameState.playerLocation = newLocation;
    clearStep(motion, newLocation);

    const uint16_t oldChunk = Chunk::chunkOfLocation(oldLocation);
    const uint16_t newChunk = Chunk::chunkOfLocation(newLocation);
    if (Chunk::chunkChanged(oldChunk, newChunk)) onChunkChange(world, newChunk);

    // The destination property window remains readable during dispatch. It is
    // invalidated only after the hook because encounter gating is RAM-only.
    onStep(newLocation);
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
    // Wild rolls belong to onStep(), which receives the committed destination.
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
const EventRequest *WorldEngine::pendingWildForTest() {
    return pendingWildRequest.kind ==
                   static_cast<uint8_t>(EventRequestKind::None)
               ? nullptr
               : &pendingWildRequest;
}
#endif
#endif

void WorldEngine::fireStart() {
    // Design §5.1: global slot 0 (index 0 after the 2048 local chunks) is
    // the start event. Called once from ordinary fresh seeding only;
    // load, defeat recovery and battle return never reach here, so the
    // opening cue cannot replay. The script slot overlays WorldMotion,
    // so motion is preserved across dispatch exactly as in interact().
    WorldTransient &world = worldState();
    const WorldMotion savedMotion = world.motion;
    readInteractionScript(
        Chunk::globalScriptSlotAddr(interactionScriptsBase(), 0), world.script,
        Chunk::SCRIPT_SLOT_BYTES);
    const EventRequest request = runInteractionGlobal(world.script, EventFacts());
    world.motion = savedMotion;
    if (request.kind == static_cast<uint8_t>(EventRequestKind::Heal)) {
        player.healParty();
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Warp)) {
        gameState.playerLocation = To1D(request.a, request.b);
    }
    // Picker/Train/Wild are not produced by the shipped start body (a
    // say cue); None and UnhandledEffect are explicit no-ops here.
}

bool WorldEngine::moveable(const WorldTransient &world) {
    const uint16_t loc = gameState.playerLocation;
    int16_t x = static_cast<uint8_t>(loc & 0xFF);
    int16_t y = static_cast<uint8_t>(loc >> 8);
    switch (direction(world.motion)) {
    case Direction::UP: --y; break;
    case Direction::DOWN: ++y; break;
    case Direction::LEFT: --x; break;
    case Direction::RIGHT: ++x; break;
    }
    if (x == FIRST_BETA_NPC_X && y == FIRST_BETA_NPC_Y) return false;
    return WorldCollision::canEnter(x, y, Chunk::MAP_WIDTH_TILES,
                                    Chunk::MAP_HEIGHT_TILES, world.propertyWindow);
}

void WorldEngine::interact() {
    if (!interactionJustPressedA() || interactionDialogActive()) return;

    WorldTransient &world = worldState();
    const uint16_t playerTile = gameState.playerLocation;
    uint16_t targetTile;
    if (!facedTile(playerTile, direction(world.motion), targetTile)) return;

    const uint16_t playerChunk = Chunk::chunkOfLocation(playerTile);
    if (!Chunk::validChunkId(playerChunk)) return;

    // Packet .10: the box and plot native intercepts are gone. Their
    // faced tiles now fall through to the script dispatch below exactly
    // once per fresh A (box -> Picker request, plot -> stage guards with
    // Plant/Harvest requests), so no native sequencing can dual-execute
    // with the compiled handlers. Ordinary movement never reaches here,
    // so the migration adds no FX metadata read off the A press.

    // Reconciliation (explicit and tested): since packet .16 the boss
    // face record falls through to this dispatch like every other
    // landmark. Its authored guards own the whole interaction: with
    // flag_beta_complete set it queues the reminder say and stops, and
    // otherwise it returns the Train request (row 24) consumed below
    // AFTER motion is restored, so no compiled record dual-executes
    // with a native path and re-interaction can never re-fight. Box and
    // plot migrated at packet .10 and rest at packet .9: their face
    // records fall through to this dispatch from every neighbour and
    // the returned request below is their only effect, so each compiled
    // record executes exactly once per fresh A with no dual execution.
    // Guide and door records likewise fall through to the VM. Of the
    // globals, start (fireStart, packet .9), deposit (dispatchDeposit
    // after a picker spend, packet .10; its Wild request latches for
    // the packet .13 lesson) and the battle results refused + defeat
    // (dispatchBattleResult at the top of runMap, packet .11) are
    // dispatched; stored/missed joined them at packet .13 and
    // trainer_win joined at packet .16, each queued exactly once from
    // the copied result facts. Ordinary wild rewards are script-owned
    // since packet .12 (the native grant calls at the battle terminal
    // are deleted). Defeat recovery is script-owned since packet .11:
    // the native heal/start sequencing is deleted.
    //
    // The 128-byte script slot overlays WorldMotion. Preserve the movement
    // cursor and facing across execution; message dialogs can pause the world
    // after this call returns.
    const WorldMotion savedMotion = world.motion;
    const uint24_t slot = Chunk::scriptSlotAddr(interactionScriptsBase(), playerChunk);
    readInteractionScript(slot, world.script, Chunk::SCRIPT_SLOT_BYTES);
    const EventRequest request =
        runInteractionScript(world.script, playerTile, targetTile);
    // Restore motion before any reposition, picker or mode change. Say and
    // flag effects were already applied by the VM during dispatch.
    world.motion = savedMotion;
    if (request.kind == static_cast<uint8_t>(EventRequestKind::Heal)) {
        // Packet .9 rest consumer: the face script at (10,4) executed
        // `heal; say {Party rested}`; the say already queued during
        // dispatch, this applies the occupied-party heal. Boxed
        // instances keep their own HP (healParty touches party slots
        // only); persistence waits for the next explicit checkpoint.
        player.healParty();
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Warp)) {
        gameState.playerLocation = To1D(request.a, request.b);
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Picker)) {
        LureZone::openPicker();
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Plant)) {
        // Packet .10 plot consumer: the VM gated plant on the empty
        // stage; apply it to the live plot exactly once.
        if (plants.plantStages.getStage(request.a) == 0) {
            plants.plantStages.increment(request.a);
        }
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Harvest)) {
        // Packet .10 harvest consumer: the VM's ok fact is the actual
        // addition outcome (mature plot + bag room, probed in dispatch).
        // On success add exactly one authored lure and reset the plot
        // to planted (3->0->1 wrap increments); on refusal (full bag)
        // nothing is added and maturity is retained for a retry. The
        // authored say already queued in dispatch either way.
        if (request.b != 0 &&
            plants.plantStages.getStage(request.a) == 3) {
            item::inventoryAdd(LureZone::inventory(), item::ItemKind::Lure,
                               FIRST_BETA_HARVEST_ITEM, 1);
            plants.plantStages.increment(request.a);
            plants.plantStages.increment(request.a);
        }
    } else if (request.kind == static_cast<uint8_t>(EventRequestKind::Train)) {
#ifndef WORLD_TEST
        // Scripted battle entry guard: a trainer/boss fight never starts
        // with no member able to fight (rest/heal above still applies).
        if (player.canFight()) {
            enterBattle();
            battleSession().beginTrainer(request.a);
            gameState.state = GameState_t::BATTLE;
        }
#endif
    }
    // None (End/Stop/no exact match), Wild (no local consumer yet: the
    // guard restricts wild to the deposit global, whose guided battle
    // entry is packet .13, and no shipped local record returns it) and
    // UnhandledEffect (VM stopped at an opcode with no consumer yet;
    // unreachable for the shipped guide/door/rest/box/plot records per
    // the reconciliation above) are explicit no-ops after restoration.
}
