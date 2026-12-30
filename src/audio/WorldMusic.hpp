#pragma once

#include "MusicTracks.hpp"
#include "../fxdata.h"
#include "../lib/FxReadCounter.hpp"
#include <ArduboyFX.h>

// The atlas compiler assigns each tile the theme of its parent region,
// including detached rooms and trials. A warp or reload needs no entry history.
inline MusicTrack worldMusic(uint16_t location) {
    FxReadCounter::recordAudio();
    return static_cast<MusicTrack>(FX::readIndexedUInt8(worldTracks + location, 0));
}
