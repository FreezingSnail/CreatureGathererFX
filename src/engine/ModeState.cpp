#include "ModeState.hpp"

#include "../audio/Audio.hpp"
#include "world/World.hpp"

#if (defined(TEST) || defined(FX_READ_COUNTER)) && !defined(CGFX_BATTLE_COMPACT_RESULT)
battle::BattlePresenter testBattlePresenter;
#endif

#if defined(TEST) || defined(FX_READ_COUNTER)
namespace {

// Instrumented builds bind the same production formula the shipping Rng::roll
// compiles directly, so scripted suites prove the shipping draw arithmetic.
uint8_t battleRandomRoll(uint8_t bound)
{
    return battle::productionRoll(bound);
}

} // namespace
#endif

uint8_t battleCover;

void ModeState::enterBattle() {
    battleCover = 128;
    // BattleSession is trivially destructible; placement construction starts a
    // fresh active member without reading or clearing inactive world data.
    ::new (static_cast<void *>(&battle)) battle::BattleMode();
#if defined(TEST) || defined(FX_READ_COUNTER)
    battle.setRng({battleRandomRoll});
#endif
    audio::playTrack(MusicTrack_Combat);
#if (defined(TEST) || defined(FX_READ_COUNTER)) && !defined(CGFX_BATTLE_COMPACT_RESULT)
    testBattlePresenter.reset();
#endif
}

void ModeState::exitBattle() {
    // Value initialization clears the world buffers and makes the script slot
    // active. WorldEngine then activates its compact movement overlay.
    ::new (static_cast<void *>(&world)) WorldTransient{};
    WorldEngine::init(world);
    WorldEngine::loadMap(world, 0, 0);
    WorldEngine::syncFromLocation(world);
    audio::playWorld();
}

#if defined(CGFX_ARENA_DEMO) || defined(CGFX_ARENA_SHIPPING) || defined(TEST) || defined(FX_READ_COUNTER)
void ModeState::enterArena() {
    ::new (static_cast<void *>(&arena)) arena::ArenaMode;
}
#endif
