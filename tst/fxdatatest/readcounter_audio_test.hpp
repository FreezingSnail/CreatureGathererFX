#pragma once

// Audio service, save pause/resume and stream-selection smoke checks split from
// test_readcounter so the AUDIO=1 device build stays within the flash budget.
// AUDIO=1 is required; there is no silent-build stub.
#include "fxtest.hpp"
#include "flag_operand.hpp"
#include "src/common.hpp"
#include "src/globals.hpp"
#include "src/audio/Audio.hpp"
#include "src/lib/FxRead.hpp"
#include "src/save/SaveController.hpp"

#if !CGFX_AUDIO
#error "test_readcounter_audio requires AUDIO=1 (CGFX_AUDIO=1)"
#endif

#if CGFX_AUDIO
#include "src/audio/MusicCatalog.hpp"

// The vendored engine is C; atm_synth.h supplies the state structs that
// atm_fx_compact.h requires.
extern "C" {
#include "src/audio/atm/atm_synth.h"
#include "src/audio/atm/atm_fx_compact.h"
}
#endif

namespace readcounter_audio_detail {
#if CGFX_AUDIO
inline uint32_t catalogBase(MusicTrack track) {
    MusicTrackEntry entry;
    memcpy_P(&entry, &kMusicTracks[track], sizeof entry);
    return static_cast<uint32_t>(entry.address);
}

inline void expectStreamBase(FxTest &test, MusicTrack track,
                             const __FlashStringHelper *label) {
    test.expectEq(static_cast<uint32_t>(atm_fx_compact_state.stream_base),
                  catalogBase(track), label);
}

inline void run(FxTest &test) {
    audio::begin();
    const uint16_t startTicks = atm_fx_compact_state.ticks;
    const uint16_t startServiced = atm_fx_compact_state.serviced;

    bool audioReadsSeen = false;
    bool metadataDirty = false;
    for (uint8_t i = 0; i < 100; ++i) {
        FX::display(CLEAR_BUFFER);
        FxReadCounter::resetFrame();
        audio::service();
        if (FxReadCounter::audioCount() != 0) audioReadsSeen = true;
        if (FxReadCounter::count() != 0) metadataDirty = true;
        delay(20);
    }
    test.expectEq(audioReadsSeen, true, F("audio service reads FX data"));
    test.expectEq(metadataDirty, false, F("audio reads stay out of metadata budget"));

    Serial.print(F("audio ticks="));
    Serial.print(atm_fx_compact_state.ticks);
    Serial.print(F(" serviced="));
    Serial.print(atm_fx_compact_state.serviced);
    Serial.print(F(" underruns="));
    Serial.print(atm_fx_compact_state.underruns);
    Serial.print(F(" error="));
    Serial.print(atm_fx_compact_state.error);
    Serial.print(F(" max_service_gap="));
    Serial.println(atm_fx_compact_state.max_service_gap);

    test.expectEq(atm_fx_compact_state.ticks > startTicks, true,
                  F("audio ticks progress"));
    test.expectEq(atm_fx_compact_state.serviced > startServiced, true,
                  F("audio service progresses"));
    test.expectEq(atm_fx_compact_state.active, 1, F("audio player stays armed"));
    test.expectEq(atm_fx_compact_state.underruns, 0, F("audio loop has no underruns"));
    test.expectEq(atm_fx_compact_state.error, 0, F("audio stream format accepted"));
    test.expectEq(atm_fx_compact_state.max_service_gap <= 10, true,
                  F("audio service gap stays sane"));
    expectStreamBase(test, MusicTrack_Overworld, F("startup selects overworld stream"));

    // Blank save sectors: partySlots are 255, so capture needs no store setup.
    gameState.state = GameState_t::WORLD;
    SaveController::begin(GameState_t::WORLD);
    test.expectEq(audio::isPaused(), true, F("save begin pauses audio"));
    test.expectEq(atm_fx_compact_state.active, 1, F("pause keeps player armed"));
    expectStreamBase(test, MusicTrack_Overworld, F("pause retains overworld stream"));
    for (uint16_t i = 0; i < 256 && gameState.state == GameState_t::SAVING; ++i) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    test.expectEq(gameState.state == GameState_t::SAVING, false,
                  F("save sequence completes"));
    test.expectEq(audio::isPaused(), false, F("save completion resumes audio"));
    test.expectEq(atm_fx_compact_state.active, 1, F("save resume keeps player armed"));
    expectStreamBase(test, MusicTrack_Overworld, F("save resume retains overworld stream"));
    const uint16_t ticksAfterSave = atm_fx_compact_state.ticks;
    for (uint8_t i = 0; i < 3; ++i) {
        audio::service();
        delay(20);
    }
    test.expectEq(atm_fx_compact_state.ticks > ticksAfterSave, true,
                  F("audio ticks resume after save"));
    test.expectEq(atm_fx_compact_state.underruns, 0,
                  F("resumed audio has no underruns"));
    test.expectEq(atm_fx_compact_state.error, 0,
                  F("resumed audio stays accepted"));

    // Routing smoke test (not a battle): observe the actually selected stream
    // base rather than the requested-track enum.
    enterBattle();
    expectStreamBase(test, MusicTrack_Combat, F("battle entry starts combat stream"));
    test.expectEq(atm_fx_compact_state.error, 0, F("combat stream accepted"));
    for (uint8_t i = 0; i < 3; ++i) {
        audio::service();
        delay(20);
    }
    expectStreamBase(test, MusicTrack_Combat, F("combat stream remains selected"));
    test.expectEq(atm_fx_compact_state.ticks > 0, true,
                  F("combat stream ticks progress"));
    test.expectEq(atm_fx_compact_state.error, 0, F("combat stream stays accepted"));
    test.expectEq(atm_fx_compact_state.underruns, 0, F("combat stream has no underruns"));
    exitBattle();
    expectStreamBase(test, MusicTrack_Overworld, F("battle exit starts overworld stream"));

    const MusicTrack resultTracks[2] = {MusicTrack_Victory, MusicTrack_Defeat};
    for (uint8_t i = 0; i < 2; ++i) {
        audio::playResult(resultTracks[i], 2);
        expectStreamBase(test, resultTracks[i], F("result cue starts selected stream"));
        test.expectEq(atm_fx_compact_state.error, 0, F("result stream accepted"));
        audio::service();
        delay(20);
        test.expectEq(atm_fx_compact_state.error, 0, F("result stream stays accepted"));
        test.expectEq(atm_fx_compact_state.underruns, 0,
                      F("result stream has no underruns"));
        audio::service();
        expectStreamBase(test, MusicTrack_Overworld,
                         F("result cue returns to overworld stream"));
        test.expectEq(atm_fx_compact_state.error, 0, F("overworld stream accepted"));
    }
    test.expectEq(atm_fx_compact_state.underruns, 0, F("transitions have no underruns"));

    audio::stop();
}
#endif
} // namespace readcounter_audio_detail
