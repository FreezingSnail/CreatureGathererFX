#pragma once

// Music runtime facade. With CGFX_AUDIO=0 or a host TEST build,
// every entry point is an empty inline call: no audio headers, no AVR
// dependency and no program-flash cost.
#include "MusicConfig.hpp"
#include "MusicTracks.hpp"

#if CGFX_AUDIO && !defined(TEST)

namespace audio {
void begin();
void service();
void pause();
void resume();
void stop();
bool isPaused();
void setMuted(bool muted);
bool isMuted();
// No-op until begin() has run, so state routing calls placed in ModeState are
// harmless during setup.
void playWorld();
void impact(uint8_t damage);
void playTrack(MusicTrack track);
// Play a bounded result cue; service() counts it down and returns to
// the current region at zero.
void playResult(MusicTrack track, uint8_t frames);
MusicTrack currentTrack();
} // namespace audio

#else

namespace audio {
inline void begin() {}
inline void service() {}
inline void pause() {}
inline void resume() {}
inline void stop() {}
inline bool isPaused() { return false; }
inline void setMuted(bool) {}
inline bool isMuted() { return false; }
inline void playWorld() {}
inline void impact(uint8_t) {}
inline void playTrack(MusicTrack) {}
inline void playResult(MusicTrack, uint8_t) {}
inline MusicTrack currentTrack() { return MusicTrack_Overworld; }
} // namespace audio

#endif
