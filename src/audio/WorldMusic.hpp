#pragma once

#include "MusicTracks.hpp"

// Open Bay is one 256-wide map. The cuts below partition occupied tiles,
// including the room strip and detached dungeon floors. Derive from position
// so a save loaded indoors needs no remembered entry point.
inline MusicTrack worldMusic(uint16_t location) {
    const uint8_t x = location, y = location >> 8;
    // The detached Trail Club trial occupies x=184..199, y=18..25.
    if (y < 20 || (y < 26 && uint8_t(x - 184) < 16)) return MusicTrack_Overworld;
    if (y < 96) {
        if (y < 36 && x < 64) return MusicTrack_HuskfieldVillage;
        if (y < 40 && x >= 112) return MusicTrack_MarketCity;
        if (x < 40) return MusicTrack_ShellstoneBay;
        if (x >= 136) return MusicTrack_CrystalCavern;
        if (y < 68) return MusicTrack_DewcapGrove; // includes both island chains
        return x < 88 ? MusicTrack_Overworld : MusicTrack_FossilGrotto;
    }
    if (y < 104) {
        if (x < 64) return MusicTrack_Overworld;
        if (x < 96) return MusicTrack_ShellstoneBay;
        return x < 128 ? MusicTrack_HuskfieldVillage : MusicTrack_MarketCity;
    }
    if (x >= 176 && y >= 144 && y < 176) return MusicTrack_CrystalCavern;
    if (y == 138) return MusicTrack_Overworld; // Starter Town bridge deck
    if (x < 56) return MusicTrack_ShellstoneBay;
    if (x < 96) return MusicTrack_DewcapGrove;
    // Side chambers reached from the bell and Heartseed floors.
    if (y >= 200) return x < 128 ? MusicTrack_ShellstoneBay : MusicTrack_DewcapGrove;
    return MusicTrack_FossilGrotto; // Orrery and the two bridge tunnels
}
