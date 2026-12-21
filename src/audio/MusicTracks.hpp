#pragma once

// Theme identifiers shared by the music catalog and the runtime facade.
// Host-safe on purpose: Audio.hpp takes MusicTrack parameters in every build,
// including the AUDIO=0 no-op stubs, so this header must not pull in the
// device-only generated FX addresses.

#include <stdint.h>

// Order matches the generated FX catalog. Keep the original combat score
// available as Clash. Only the appended Feint & Pounce is used in battle.
enum MusicTrack : uint8_t {
    MusicTrack_Overworld,
    MusicTrack_Clash,
    MusicTrack_Victory,
    MusicTrack_Defeat,
    MusicTrack_Opening,
    MusicTrack_Village,
    MusicTrack_Forest,
    MusicTrack_Coast,
    MusicTrack_Marsh,
    MusicTrack_Ruins,
    MusicTrack_Exploration,
    MusicTrack_ShellstoneBay,
    MusicTrack_HuskfieldVillage,
    MusicTrack_DewcapGrove,
    MusicTrack_MarketCity,
    MusicTrack_CrystalCavern,
    MusicTrack_FossilGrotto,
    MusicTrack_Combat,
    MusicTrack_ReliquarySteps,
    MusicTrack_Count,
};

// Result dwell in frames at 52 fps: ~2 s of victory/defeat before the world
// theme returns.
constexpr uint8_t kResultCueFrames = 104;
