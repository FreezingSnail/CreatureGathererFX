#include "StepEvent.hpp"

#include "TilePropertyWindow.hpp"
#include "LureStation.hpp"
#include "../ModeState.hpp"
#include "../../GameState.hpp"
#include "../../engine/game/Gamestate.hpp"
#include "../../player/Player.hpp"
#include "../../lib/random.hpp"

extern GameState gameState;
extern Player player;

namespace {
#ifdef CGFX_WILD_DEMO
bool wildDemoEncounterPending = true;
#endif

// FX_READ_COUNTER marks the instrumented device-test builds, which need the
// deterministic roll seam just like the host TEST build; shipping has neither.
#if defined(TEST) || defined(FX_READ_COUNTER)
Encounter::Rng testRng = nullptr;
#endif

// One in ten encounter-prop steps rolls a wild encounter.
constexpr uint8_t ENCOUNTER_STEP_PERCENT = 10;

uint8_t rollRange(uint8_t lower, uint8_t upper) {
#if defined(TEST) || defined(FX_READ_COUNTER)
    if (testRng != nullptr) return testRng(lower, upper);
#endif
    return randomRoll(lower, upper);
}

Encounter::Rng encounterRng() {
#if defined(TEST) || defined(FX_READ_COUNTER)
    return testRng;
#else
    return nullptr;
#endif
}

void rollEncounterOnStep(uint8_t cell) {
#ifdef WORLD_TEST
    (void)cell;
    return;
#else
    if (gameState.state != GameState_t::WORLD) return;
    // Empty or all-fainted party cannot enter combat: refuse the encounter
    // before any step roll, table selection or battle entry.
    if (!player.canFight()) return;

    WorldTransient &world = worldState();
#ifdef CGFX_WILD_DEMO
    // Production map data currently has no encounter tiles. The opt-in demo
    // substitutes one first-step trigger while preserving normal world
    // movement, encounter selection, and BattleSession setup.
    if (wildDemoEncounterPending) {
        wildDemoEncounterPending = false;
    } else {
        return;
    }
#else
    constexpr uint8_t required = TilePropertyWindow::OCCUPIED_BIT | TileProps::PROP_ENCOUNTER;
    if ((cell & required) != required) return;
    // Gate the roll before any table selection so most encounter-prop steps
    // stay free of encounter work.
    if (rollRange(0, 99) >= ENCOUNTER_STEP_PERCENT) return;
#endif

    // P05: no lure-zone table bias in ordinary play -- the zone's base table
    // always selects, whether or not a deposit charge is resident.
    Encounter::Decision decision = {};
    if (!Encounter::select(world.zoneTableCache, player.party, encounterRng(),
                           decision)) {
        return;
    }

    // P05: an ordinary wild battle is gather-eligible from the first turn
    // without an active lure zone. Whether GATHER is offered is then the
    // foe's authored draw pair (read by BattleSession at entry and applied
    // by BattleFlow's menu wiring), never zone state, and there is no tier
    // rate: the gauge rate belongs to the guided deposit lesson only
    // (interim until P11/P12 retire it).
    // The world member is destroyed by enterBattle(). Do not touch `world`
    // or any other WorldTransient field after this call.
    enterBattle();
    battleSession().beginWild(decision.creatureId, decision.level, true, 0);
    gameState.state = GameState_t::BATTLE;
#endif
}
}

#ifdef TEST
void onStep(uint16_t tile) {
    const uint8_t cell = gameState.state == GameState_t::WORLD
        ? TilePropertyWindow(worldState().propertyWindow).cell(static_cast<uint8_t>(tile), tile >> 8)
        : TilePropertyWindow::MISSING;
    onStepCell(cell);
}
#endif

void onStepCell(uint8_t cell) {
    // Completed manual steps advance the active station before any battle
    // entry from this same step, so the battle-starting step counts.
    LureStation::onManualStep();
    // P05: no lure-zone decay on steps in ordinary play (a resident charge
    // no longer gates availability, gathers or table selection).
    rollEncounterOnStep(cell);
}

#if defined(TEST) || defined(FX_READ_COUNTER)
namespace StepEventTest {
void setEncounterRng(Encounter::Rng rng) {
    testRng = rng;
}
}
#endif
