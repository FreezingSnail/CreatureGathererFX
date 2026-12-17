// Host playback regression for the compact FX music player.
//
// Runs the real C engine against a mock oscillator/timer and checks every
// packed song for 20,000 ticks with looping and two pause/resume cycles. The
// per-sample stream (current tempo plus all four oscillator parameter sets,
// including the muted pause sample) is hashed and compared with a trace
// captured from the pre-fork ATMlib2FX reference player (compare_ticks.c).
// Update these digests only when the scores or reference player change.
#include "atm_synth.h"
#include "atm_fx_compact.h"

#if !ATM_FX_COMPACT_DIAG
#error "playback_test requires ATM_FX_COMPACT_DIAG=1"
#endif

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define SONG_TICKS 20000u
#define STREAM_CAPACITY 8192u
// Cross the 64 KiB bank boundary and exceed 16-bit offsets during playback.
#define STREAM_BASE 0x9FFF0UL

#define FNV_OFFSET 14695981039346656037ULL
#define FNV_PRIME 1099511628211ULL

struct expected_trace {
    const char *theme;
    unsigned long long digest;
};

// Keep the reference capture order (data/music/*.bin glob order): the mock
// harness, like compare_ticks.c, runs the songs through one setup.
static const struct expected_trace kTraces[] = {
    {"coast", 0xd5803b1862346d36ULL},
    {"combat", 0xf1d484fc96229a62ULL},
    {"defeat", 0xedcf83818cdf8e57ULL},
    {"exploration", 0x6364a40176c90e7dULL},
    {"forest", 0x81ff77e106e1baaeULL},
    {"marsh", 0xeb26b9a5f63ebfe4ULL},
    {"opening", 0x0338a359f90841f3ULL},
    {"overworld", 0x28850710866e2b00ULL},
    {"ruins", 0x511d44eb9ea100aaULL},
    {"victory", 0xe8782af5735326fdULL},
    {"village", 0xc89f57f1073585c6ULL},
};

// Mock oscillator platform for the real synth/player sources.
struct osc_params osc_params_array[OSC_CH_COUNT];
static osc_tick_callback music_tick;
static uint16_t music_tempo;
static uint8_t stream[STREAM_CAPACITY];
static size_t stream_length;
static unsigned fetch_count;

void osc_setup(void) {}

void osc_set_tick_rate(uint8_t index, uint16_t rate_hz) {
    assert(index == 0);
    music_tempo = rate_hz;
}

void osc_set_tick_callback(uint8_t index, osc_tick_callback callback,
                           const void *priv) {
    assert(index == 0 && priv == NULL);
    music_tick = callback;
}

void atm_fx_compact_fetch(uint32_t offset, uint8_t *dst, uint8_t size) {
    assert(offset >= STREAM_BASE);
    const size_t relative = (size_t)(offset - STREAM_BASE);
    assert(relative + size <= stream_length);
    memcpy(dst, stream + relative, size);
    ++fetch_count;
}

static unsigned long long hash_byte(unsigned long long hash, uint8_t byte) {
    return (hash ^ byte) * FNV_PRIME;
}

static unsigned long long hash_sample(unsigned long long hash) {
    hash = hash_byte(hash, (uint8_t)(music_tempo & 0xFF));
    hash = hash_byte(hash, (uint8_t)(music_tempo >> 8));
    for (unsigned channel = 0; channel < OSC_CH_COUNT; ++channel) {
        const struct osc_params *osc = &osc_params_array[channel];
        hash = hash_byte(hash, osc->mod);
        hash = hash_byte(hash, osc->vol);
        hash = hash_byte(hash, (uint8_t)(osc->phase_increment & 0xFF));
        hash = hash_byte(hash, (uint8_t)(osc->phase_increment >> 8));
    }
    return hash;
}

static int fail(const char *theme, const char *message) {
    fprintf(stderr, "%s: %s\n", theme, message);
    return 1;
}

static size_t load_stream(const char *root, const char *theme) {
    char path[256];
    const int written = snprintf(path, sizeof path, "%s/data/music/%s.bin",
                                 root, theme);
    assert(written > 0 && (size_t)written < sizeof path);
    FILE *input = fopen(path, "rb");
    if (!input) return 0;
    const size_t length = fread(stream, 1, sizeof stream, input);
    const int at_end = fgetc(input) == EOF && !ferror(input);
    fclose(input);
    return at_end ? length : 0;
}

int main(int argc, char **argv) {
    const char *root = argc > 1 ? argv[1] : ".";
    atm_synth_setup();
    for (unsigned song = 0; song < sizeof kTraces / sizeof kTraces[0]; ++song) {
        const char *theme = kTraces[song].theme;
        stream_length = load_stream(root, theme);
        if (stream_length < 5 || stream_length > sizeof stream)
            return fail(theme, "stream unreadable or oversized");
        fetch_count = 0;
        atm_fx_compact_play(STREAM_BASE, (uint32_t)stream_length);
        if (!atm_fx_compact_state.active || !music_tick ||
            atm_fx_compact_is_paused())
            return fail(theme, "play did not arm the player");

        unsigned long long digest = FNV_OFFSET;
        for (unsigned tick_index = 0; tick_index < SONG_TICKS; ++tick_index) {
            if (tick_index == 37 || tick_index == 7948) {
                struct osc_params saved[OSC_CH_COUNT];
                memcpy(saved, osc_params_array, sizeof saved);
                const uint16_t ticks_before = atm_fx_compact_state.ticks;
                const unsigned fetches_before = fetch_count;

                atm_fx_compact_pause();
                if (music_tick != NULL || !atm_fx_compact_is_paused() ||
                    !atm_fx_compact_state.active)
                    return fail(theme, "pause did not mute and disarm");
                for (unsigned channel = 0; channel < OSC_CH_COUNT; ++channel)
                    if (osc_params_array[channel].vol != 0)
                        return fail(theme, "pause left an audible voice");
                digest = hash_sample(digest);

                atm_fx_compact_service();
                if (atm_fx_compact_state.ticks != ticks_before ||
                    fetch_count != fetches_before)
                    return fail(theme, "paused player advanced or fetched");

                atm_fx_compact_resume();
                if (!music_tick || atm_fx_compact_is_paused())
                    return fail(theme, "resume did not rearm the player");
                if (memcmp(saved, osc_params_array, sizeof saved) != 0)
                    return fail(theme, "resume changed live oscillator state");
            }

            if (!music_tick) return fail(theme, "music callback not armed");
            music_tick(0, NULL);
            if (!atm_fx_compact_state.active || atm_fx_compact_state.error != 0)
                return fail(theme, "tick stopped or rejected the stream");
            digest = hash_sample(digest);

            // Foreground service runs at 52 fps even for the 100 Hz scores.
            if (music_tempo <= 52 || (tick_index & 1))
                atm_fx_compact_service();
        }

        if (digest != kTraces[song].digest) {
            fprintf(stderr,
                    "%s: trace %016llx, expected %016llx (error %u, underruns %u)\n",
                    theme, digest, kTraces[song].digest,
                    atm_fx_compact_state.error,
                    (unsigned)atm_fx_compact_state.underruns);
            return 1;
        }
        if (!atm_fx_compact_state.active ||
            atm_fx_compact_is_paused() || fetch_count == 0 ||
            atm_fx_compact_state.ticks != SONG_TICKS ||
            atm_fx_compact_state.error != 0 ||
            atm_fx_compact_state.underruns != 0)
            return fail(theme, "stream health or loop state failed");
    }

    atm_fx_compact_stop();
    if (music_tick != NULL || atm_fx_compact_state.active ||
        atm_fx_compact_is_paused())
        return fail("all", "stop did not unregister and mute");
    for (unsigned channel = 0; channel < OSC_CH_COUNT; ++channel)
        if (osc_params_array[channel].vol != 0)
            return fail("all", "stop left an audible voice");

    puts("music playback: 11 reference traces matched at 20000 ticks per song");
    return 0;
}
