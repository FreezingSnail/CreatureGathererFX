#include "Audio.hpp"

// The whole translation unit is absent from AUDIO=0 and host TEST builds.
#if CGFX_AUDIO && !defined(TEST)

#include <ArduboyFX.h>

// The vendored engine is C; both headers are C++-safe but only atm_fx_compact.h
// supplies its own extern "C" block.
extern "C" {
#include "atm/atm_synth.h"
#include "atm/atm_fx_compact.h"
}

#include "../fxdata.h"
#include "WorldMusic.hpp"
#include "../globals.hpp"
#include "../lib/FxReadCounter.hpp"

// Platform byte source for the compact decoder. Offsets are data-section
// relative; the FX library adds the data page exactly once. Called from the
// foreground service only, never from the timer.
extern "C" void atm_fx_compact_fetch(uint32_t offset, uint8_t *dst, uint8_t n) {
    // Music reads are accounted separately so they can never consume the
    // metadata update/render budget.
    FxReadCounter::recordAudio();
    FX::readDataBytes(static_cast<uint24_t>(offset), dst, n);
}

namespace audio {
namespace {

// The decoder owns the pause state, including during result cues.
MusicTrack current = MusicTrack_Overworld;
uint8_t resultFrames = 0;
bool ready = false;

} // namespace

void begin() {
    atm_synth_setup();
    ready = true;
    playTrack(worldMusic(gameState.playerLocation));
}

void service() {
    atm_fx_compact_service();
    // A defeat can warp home while the result cue plays. Resolve the live
    // location after the countdown, including on a warp or restored save.
    if (current == MusicTrack_Combat || atm_fx_compact_is_paused()) return;
    if (resultFrames && --resultFrames) return;
    playWorld();
}

void playWorld() {
    const MusicTrack next = worldMusic(gameState.playerLocation);
    if (next != current) playTrack(next);
}

void pause() { atm_fx_compact_pause(); }

void resume() { atm_fx_compact_resume(); }

void stop() {
    ready = false;
    resultFrames = 0;
    atm_fx_compact_stop();
}

bool isPaused() { return atm_fx_compact_is_paused() != 0; }

void playTrack(MusicTrack track) {
    if (!ready) return;
    resultFrames = 0;
    current = track;
    struct {
        uint24_t address;
        uint16_t length;
    } entry;
    static_assert(sizeof entry == 5, "FX music directory row");
    atm_fx_compact_fetch(musicDirectory + uint8_t(track) * sizeof entry,
                         reinterpret_cast<uint8_t *>(&entry), sizeof entry);
    atm_fx_compact_play(entry.address, entry.length);
}

void playResult(MusicTrack track, uint8_t frames) {
    if (!ready) return;
    playTrack(track);
    resultFrames = frames;
}

MusicTrack currentTrack() { return current; }

} // namespace audio

#endif // CGFX_AUDIO && !TEST
