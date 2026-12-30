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
// The track index lives on FX. Idle decoder ticks need no region lookup.
uint16_t lastWorldTile = 0;
uint8_t resultFrames = 0;
bool ready = false;
bool muted = false;
bool savePaused = false;

} // namespace

void begin() {
    atm_synth_setup();
    ready = true;
    savePaused = false;
    if (muted) {
        atm_fx_compact_pause();
        return;
    }
    playTrack(worldMusic(gameState.playerLocation));
}

void service() {
    if (muted || savePaused) return;
    atm_fx_compact_service();
    // A defeat can warp home while the result cue plays. Resolve the live
    // location after the countdown, including on a warp or restored save.
    if (current == MusicTrack_Combat || atm_fx_compact_is_paused()) return;
    if (resultFrames) {
        if (--resultFrames) return;
    } else if (lastWorldTile == gameState.playerLocation) return;
    playWorld();
}

void impact(uint8_t damage) {
#if ATM_HAS_OSC_CH3 && ATM_HAS_NOISE
    // Brief unpitched hits. Reactions follow HP actually removed, so an
    // avoided counter, switch, draw or heal never sounds like a strike.
    if (damage && atm_fx_compact_is_active() && !atm_fx_compact_is_paused())
        osc_impact = damage > 6 ? 86 : 52;
#endif
}

void playWorld() {
    if (muted || savePaused) return;
    lastWorldTile = gameState.playerLocation;
    const MusicTrack next = worldMusic(lastWorldTile);
    if (next != current) playTrack(next);
}

void pause() {
    savePaused = true;
    if (!muted) atm_fx_compact_pause();
}

void resume() {
    savePaused = false;
    if (muted) return;
    atm_fx_compact_resume();
}

void stop() {
    ready = false;
    savePaused = false;
    resultFrames = 0;
    atm_fx_compact_stop();
}

bool isPaused() { return muted || savePaused || atm_fx_compact_is_paused() != 0; }
bool isMuted() { return muted; }

void setMuted(bool value) {
    if (muted == value) return;
    muted = value;
    if (muted) {
        // Victory and defeat cues are music streams too; muting cuts them.
        resultFrames = 0;
        if (ready && !savePaused) atm_fx_compact_pause();
        return;
    }
    if (ready && !savePaused) {
        atm_fx_compact_resume();
        // Start the current region even if its id matches the last unmuted one:
        // begin() may have happened while muted and intentionally skipped reads.
        playTrack(worldMusic(gameState.playerLocation));
    }
}

void playTrack(MusicTrack track) {
    if (!ready || muted || savePaused) return;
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
    if (!ready || muted || savePaused) return;
    playTrack(track);
    resultFrames = frames;
}

MusicTrack currentTrack() { return current; }

} // namespace audio

#endif // CGFX_AUDIO && !TEST
