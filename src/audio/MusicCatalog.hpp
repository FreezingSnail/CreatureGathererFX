#pragma once

// Creature Gatherer theme streams packaged as raw FX data entries.
// 0xD2 register-write streaming-loop compact streams (ring 64); see data/music/README.md.
// Device-only: the addresses come from the generated src/fxdata.h symbols.

#include <stdint.h>

#include "../fxdata.h"
#include "MusicTracks.hpp"

// Keep the table in packed order. music_combat is the original Clash of
// Gatherers reference. MusicTrack_Combat selects music_feint_and_pounce.
// The provisional Reliquary Steps stream has no world route.
struct MusicTrackEntry {
    uint24_t address;
    uint16_t length;
};

const MusicTrackEntry kMusicTracks[MusicTrack_Count] PROGMEM = {
    {music_overworld, 5187},
    {music_combat, 4811},
    {music_victory, 1083},
    {music_defeat, 551},
    {music_opening, 5929},
    {music_village, 1305},
    {music_forest, 4783},
    {music_coast, 2417},
    {music_marsh, 1147},
    {music_ruins, 5703},
    {music_exploration, 1531},
    {music_shellstone_bay, 6647},
    {music_huskfield_village, 5193},
    {music_dewcap_grove, 4759},
    {music_market_city, 9747},
    {music_crystal_cavern, 4003},
    {music_fossil_grotto, 6561},
    {music_feint_and_pounce, 11783},
    {music_reliquary_steps, 7623},
};
