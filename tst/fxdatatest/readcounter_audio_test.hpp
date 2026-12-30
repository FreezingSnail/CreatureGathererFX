#pragma once

// Audio service, save pause/resume and stream-selection smoke checks split from
// test_readcounter so the AUDIO=1 device build stays within the flash budget.
// AUDIO=1 is required; there is no silent-build stub.
#include "fxtest.hpp"
#include "src/save/SaveFile.hpp"
#include "flag_operand.hpp"
#include "src/common.hpp"
#include "src/globals.hpp"
#include "src/audio/Audio.hpp"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
#include "src/engine/world/LureZone.hpp"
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

// Feed the same published positions as steps and script warps. Check the
// decoder itself, including revisiting each boundary in reverse order.
struct Stop { uint8_t x, y; MusicTrack track; };
const Stop route[] PROGMEM = {
    {191, 36, MusicTrack_ShellstoneBay}, {219, 20, MusicTrack_MarketCity},
    {36, 10, MusicTrack_ShellstoneBay}, {191, 56, MusicTrack_HuskfieldVillage},
    {191, 72, MusicTrack_DewcapGrove}, {219, 44, MusicTrack_CrystalCavern},
    {219, 60, MusicTrack_FossilGrotto}, {119, 28, MusicTrack_MarketCity},
    {186, 114, MusicTrack_MarketCity}, {203, 113, MusicTrack_MarketCity},
    {131, 98, MusicTrack_MarketCity}, {195, 109, MusicTrack_MarketCity},
    {235, 117, MusicTrack_MarketCity}, {214, 110, MusicTrack_MarketCity},
    {44, 74, MusicTrack_Overworld}, {20, 10, MusicTrack_Overworld},
    {191, 24, MusicTrack_Overworld}, {194, 21, MusicTrack_Overworld},
    {195, 20, MusicTrack_Overworld}, {191, 19, MusicTrack_Overworld},
    {78, 76, MusicTrack_Overworld}, {19, 98, MusicTrack_Overworld},
    {41, 74, MusicTrack_Overworld}, {38, 74, MusicTrack_ShellstoneBay},
    {67, 98, MusicTrack_ShellstoneBay}, {13, 124, MusicTrack_ShellstoneBay},
    {111, 213, MusicTrack_ShellstoneBay}, {28, 37, MusicTrack_ShellstoneBay},
    {28, 34, MusicTrack_HuskfieldVillage}, {115, 98, MusicTrack_HuskfieldVillage},
    {62, 30, MusicTrack_HuskfieldVillage}, {65, 30, MusicTrack_DewcapGrove},
    {71, 124, MusicTrack_DewcapGrove}, {143, 213, MusicTrack_DewcapGrove},
    {110, 28, MusicTrack_DewcapGrove}, {113, 28, MusicTrack_MarketCity},
    {147, 98, MusicTrack_MarketCity}, {150, 38, MusicTrack_MarketCity},
    {150, 41, MusicTrack_CrystalCavern}, {137, 80, MusicTrack_CrystalCavern},
    {187, 157, MusicTrack_CrystalCavern}, {220, 148, MusicTrack_CrystalCavern},
    {235, 151, MusicTrack_CrystalCavern}, {211, 173, MusicTrack_CrystalCavern},
    {134, 80, MusicTrack_FossilGrotto}, {111, 124, MusicTrack_FossilGrotto},
    {151, 165, MusicTrack_FossilGrotto}, {113, 80, MusicTrack_FossilGrotto},
    {52, 34, MusicTrack_HuskfieldVillage}, {37, 53, MusicTrack_ShellstoneBay},
    {99, 50, MusicTrack_DewcapGrove}, {121, 50, MusicTrack_DewcapGrove},
    {74, 64, MusicTrack_DewcapGrove}, {54, 52, MusicTrack_DewcapGrove},
    {139, 61, MusicTrack_CrystalCavern}, {18, 75, MusicTrack_ShellstoneBay},
    {21, 74, MusicTrack_ShellstoneBay}, {76, 82, MusicTrack_Overworld},
    {83, 80, MusicTrack_Overworld}, {124, 37, MusicTrack_MarketCity},
    {86, 76, MusicTrack_Overworld}, {10, 138, MusicTrack_Overworld},
    {90, 74, MusicTrack_FossilGrotto}, {100, 196, MusicTrack_FossilGrotto},
    {91, 57, MusicTrack_DewcapGrove}, {149, 184, MusicTrack_FossilGrotto},
};

// Cross y=20 in both directions along the Pip and captain columns.
inline void checkTrailWalk(FxTest &test) {
    const uint16_t before = atm_fx_compact_state.serviced;
    for (uint8_t i = 0; i < 16; ++i) {
        const uint8_t y = i < 8 ? 25 - i : 18 + (i - 8);
        gameState.playerLocation = To1D(i < 8 ? 195 : 191, y);
        audio::service();
        delay(19);
    }
    test.expectEq(atm_fx_compact_state.serviced, before + 16, F("Trail walk keeps stream"));
    expectStreamBase(test, MusicTrack_Overworld, F("Trail walk theme"));
}

inline void checkRoute(FxTest &test) {
    constexpr uint8_t count = sizeof(route) / sizeof(route[0]);
    for (uint8_t i = 0; i < 2 * count; ++i) {
        Stop stop;
        memcpy_P(&stop, &route[i < count ? i : 2 * count - i - 1], sizeof stop);
        const bool same = audio::currentTrack() == stop.track;
        const uint16_t before = atm_fx_compact_state.serviced;
        gameState.playerLocation = To1D(stop.x, stop.y);
        FxReadCounter::resetFrame();
        audio::service();
        expectStreamBase(test, stop.track, F("route stream"));
        if (same) test.expectEq(atm_fx_compact_state.serviced, before + 1, F("no restart"));
        test.expectEq(FxReadCounter::count(), 0, F("no metadata on music change"));
        delay(20);
        test.expectEq(atm_fx_compact_state.error | atm_fx_compact_state.underruns,
                      0, F("region playback healthy"));
    }
}

#ifdef CGFX_AUDIO_SOAK
// Long pass beyond the short gate. Drive the real timer and display until
// the decoder has refilled past the loop and consumed the prefetched tail.
inline void checkLoop(FxTest &test, MusicTrack track) {
    audio::playTrack(track);
    uint16_t previous = atm_fx_compact_state.next_offset;
    uint16_t wrapped = 0;
    uint8_t loops = (track == MusicTrack_Overworld || track == MusicTrack_ShellstoneBay) ? 2 : 1;
    const uint32_t started = millis();
    bool metadataDirty = false;
    for (uint16_t frame = 1; frame <= 11000; ++frame) {
        FX::display(CLEAR_BUFFER);
        FxReadCounter::resetFrame();
        audio::service();
        metadataDirty |= FxReadCounter::count() != 0;
        const uint16_t offset = atm_fx_compact_state.next_offset;
        if (offset < previous && loops) {
            Serial.print(F(" elapsed_ms=")); Serial.println(millis() - started);
            if (!--loops) wrapped = frame;
        }
        if (wrapped && frame >= wrapped + 100) break;
        previous = offset;
        delay(19);
    }
    Serial.print(F("music track=")); Serial.print(uint8_t(track));
    Serial.print(F(" wrap=")); Serial.print(wrapped);
    Serial.print(F(" underruns=")); Serial.println(atm_fx_compact_state.underruns);
    expectStreamBase(test, track, F("loop stays on track"));
    test.expectEq(wrapped != 0 && wrapped <= 10900, true, F("stream wraps"));
    test.expectEq(atm_fx_compact_state.underruns, 0, F("loop underruns"));
    test.expectEq(atm_fx_compact_state.error, 0, F("loop format"));
    test.expectEq(metadataDirty, false, F("loop metadata"));
}
#endif

inline void run(FxTest &test) {
    gameState.playerLocation = To1D(78, 76);
    audio::begin();
    for (uint8_t id = 0; id < MusicTrack_Count; ++id) {
        MusicTrackEntry expected, packed;
        memcpy_P(&expected, &kMusicTracks[id], sizeof expected);
        atm_fx_compact_fetch(musicDirectory + id * sizeof packed,
                             reinterpret_cast<uint8_t *>(&packed), sizeof packed);
        test.expectEq(uint32_t(packed.address), uint32_t(expected.address), F("directory address"));
        test.expectEq(packed.length, expected.length, F("directory length"));
    }
    const uint16_t startTicks = atm_fx_compact_state.ticks;
    const uint16_t startServiced = atm_fx_compact_state.serviced;

    bool audioReadsSeen = false;
    bool idleReadFree = false;
    bool metadataDirty = false;
    for (uint8_t i = 0; i < 100; ++i) {
        FX::display(CLEAR_BUFFER);
        FxReadCounter::resetFrame();
        audio::service();
        if (FxReadCounter::audioCount() != 0) audioReadsSeen = true;
        else idleReadFree = true;
        if (FxReadCounter::count() != 0) metadataDirty = true;
        delay(20);
    }
    test.expectEq(audioReadsSeen, true, F("audio service reads FX data"));
    test.expectEq(idleReadFree, true, F("idle region cached"));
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
    test.expectEq(audio::isMuted(), false, F("music starts enabled"));

#ifdef CGFX_AUDIO_SOAK
    checkLoop(test, MusicTrack_Overworld);
    for (uint8_t id = MusicTrack_ShellstoneBay; id <= MusicTrack_FossilGrotto; ++id) {
        for (uint8_t i = 0; i < sizeof(route) / sizeof(route[0]); ++i) {
            Stop stop;
            memcpy_P(&stop, &route[i], sizeof stop);
            if (stop.track != id) continue;
            gameState.playerLocation = To1D(stop.x, stop.y);
            checkLoop(test, stop.track);
            break;
        }
    }
    checkLoop(test, MusicTrack_Combat);
    audio::playWorld();
    // The normal audio-smoke run exercises routing and save transitions.
    // Keep the long decoder soak in its own device image.
    return;
#endif
    checkRoute(test);
    gameState.playerLocation = To1D(194, 21);
    audio::service();
    const item::Inventory &bag = LureZone::inventory();
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_B, true, bag), true,
                  F("open music menu"));
    collectionMenuWorldDraw(bag);
    const auto statusChecksum = []() {
        uint16_t checksum = 0;
        // The fixed MUSIC shortcut occupies the right half of the footer.
        for (uint16_t i = 7 * 128 + 66; i < 8 * 128; ++i)
            checksum = static_cast<uint16_t>((checksum * 33u) ^ Arduboy2Base::sBuffer[i]);
        return checksum;
    };
    const uint16_t musicOnStatus = statusChecksum();
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_RIGHT, false, bag);
    test.expectEq(audio::isMuted(), true, F("RIGHT mutes music"));
    test.expectEq(audio::isPaused(), true, F("user mute is a pause"));
    audio::service();
    test.expectEq(FxReadCounter::audioCount(), 0, F("muted reads"));
    collectionMenuWorldDraw(bag);
    const uint16_t musicOffStatus = statusChecksum();
    test.expectEq(musicOnStatus != musicOffStatus, true,
                  F("mute indicator"));

    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_RIGHT, false, bag);
    test.expectEq(audio::isMuted(), false, F("RIGHT restores music"));
    test.expectEq(audio::isPaused(), false, F("music resumes after unmute"));
    // Region tile, directory entry, stream header and the initial ring fill.
    constexpr uint8_t unmuteReads = 3 + ATM_FX_COMPACT_RING / ATM_FX_COMPACT_CHUNK;
    test.expectEq(FxReadCounter::audioCount(), unmuteReads, F("unmute reads"));
    expectStreamBase(test, MusicTrack_Overworld, F("unmute starts Trail Club"));
    collectionMenuWorldInput(INVENTORY_MENU_RIGHT, false, bag);
    test.expectEq(audio::isMuted(), true, F("second mute"));
    collectionMenuWorldInput(INVENTORY_MENU_RIGHT, false, bag);
    test.expectEq(audio::isMuted(), false, F("second unmute"));
    collectionMenuWorldInput(INVENTORY_MENU_RIGHT, false, bag);
    test.expectEq(audio::isMuted(), true, F("mute before save"));
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);

    gameState.playerLocation = To1D(194, 21);
    audio::service();
    // Blank save sectors: partySlots are 255, so capture needs no store setup.
    gameState.state = GameState_t::WORLD;
    saveState.lastHealer = STARTER_HOME;
    SaveController::begin(GameState_t::WORLD);
    test.expectEq(audio::isMuted(), true, F("save mute"));
    test.expectEq(audio::isPaused(), true, F("save pause"));
    test.expectEq(atm_fx_compact_state.active, 1, F("pause keeps player armed"));
    expectStreamBase(test, MusicTrack_Overworld, F("pause retains Trail Club music"));
    bool saveReadAudio = false;
    for (uint16_t i = 0; i < 256 && gameState.state == GameState_t::SAVING; ++i) {
        FxReadCounter::resetFrame();
        SaveController::advance();
        audio::service();
        saveReadAudio |= FxReadCounter::audioCount() != 0;
        FX::waitWhileBusy();
    }
    test.expectEq(saveReadAudio, false, F("muted save reads"));
    test.expectEq(gameState.state == GameState_t::SAVING, false,
                  F("save sequence completes"));
    test.expectEq(audio::isMuted(), true, F("mute after save"));
    audio::impact(6);
    test.expectEq(osc_impact, 0, F("muted combat stays silent"));
    test.expectEq(audio::isPaused(), true, F("paused after save"));
    test.expectEq(atm_fx_compact_state.active, 1, F("save resume keeps player armed"));
    expectStreamBase(test, MusicTrack_Overworld, F("stream after save"));
    const uint16_t ticksAfterSave = atm_fx_compact_state.ticks;
    FxReadCounter::resetFrame();
    for (uint8_t i = 0; i < 3; ++i) {
        audio::service();
        delay(20);
    }
    test.expectEq(atm_fx_compact_state.ticks, ticksAfterSave,
                  F("paused recovery"));
    test.expectEq(FxReadCounter::audioCount(), 0,
                  F("recovery reads"));

    audio::stop();
    gameState.playerLocation = To1D(78, 76);
    test.expectEq(SaveController::load(), true, F("reload saved interior"));
    audio::begin();
    test.expectEq(audio::isMuted(), true, F("reload mute"));
    FxReadCounter::resetFrame();
    audio::service();
    test.expectEq(FxReadCounter::audioCount(), 0, F("reload reads"));

    const MusicTrack beforeMutedBattle = audio::currentTrack();
    enterBattle();
    audio::playResult(MusicTrack_Victory, kResultCueFrames);
    audio::service();
    test.expectEq(audio::currentTrack(), beforeMutedBattle,
                  F("muted victory"));
    exitBattle();
    enterBattle();
    audio::playResult(MusicTrack_Defeat, kResultCueFrames);
    audio::service();
    test.expectEq(audio::currentTrack(), beforeMutedBattle,
                  F("muted defeat"));
    exitBattle();
    test.expectEq(FxReadCounter::audioCount(), 0,
                  F("muted battle reads"));

    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_B, true, bag), true,
                  F("menu after reload"));
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_RIGHT, false, bag);
    test.expectEq(audio::isMuted(), false, F("unmute after reload"));
    expectStreamBase(test, MusicTrack_Overworld, F("unmute restarts current region"));
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);

    audio::service();
    checkTrailWalk(test);
    const uint16_t beforeExit = atm_fx_compact_state.serviced;
    exitBattle(); // cancelling an arena lobby also uses this edge
    test.expectEq(atm_fx_compact_state.serviced, beforeExit, F("world reentry keeps music"));

    // Routing smoke test (not a battle): observe the actually selected stream
    // base rather than the requested-track enum.
    enterBattle();
    expectStreamBase(test, MusicTrack_Combat, F("battle entry starts combat stream"));
    test.expectEq(atm_fx_compact_state.error, 0, F("combat stream accepted"));
    audio::impact(0);
    test.expectEq(osc_impact, 0, F("no noise on a canceled reply"));
    audio::impact(21);
    test.expectEq(osc_impact > 0, true, F("impact begins during combat"));
    for (uint8_t i = 0; i < 3; ++i) {
        audio::service();
        delay(20);
    }
    test.expectEq(osc_impact, 0, F("impact decays within 60 ms"));
    expectStreamBase(test, MusicTrack_Combat, F("combat stream remains selected"));
    test.expectEq(atm_fx_compact_state.ticks > 0, true,
                  F("combat stream ticks progress"));
    test.expectEq(atm_fx_compact_state.error, 0, F("combat stream stays accepted"));
    test.expectEq(atm_fx_compact_state.underruns, 0, F("combat stream has no underruns"));
    audio::impact(3);
    audio::pause();
    audio::impact(21);
    test.expectEq(osc_impact, 0, F("pause silences and blocks impacts"));
    audio::resume();
    exitBattle();
    expectStreamBase(test, MusicTrack_Overworld, F("direct exit returns to Trail Club"));

    checkTrailWalk(test);
    const MusicTrack resultTracks[2] = {MusicTrack_Victory, MusicTrack_Defeat};
    for (uint8_t i = 0; i < 2; ++i) {
        if (i == 1) {
            checkTrailWalk(test);
            gameState.playerLocation = To1D(67, 98);
            audio::service();
            expectStreamBase(test, MusicTrack_ShellstoneBay, F("defeat origin"));
        }
        audio::playResult(resultTracks[i], kResultCueFrames);
        if (i == 1) {
            WorldEngine::queueBattleResult({GLOBAL_DEFEAT, 0, 0});
            WorldEngine::runMap(worldState());
            test.expectEq(gameState.playerLocation, To1D(78, 76), F("defeat warp home"));
        }
        expectStreamBase(test, resultTracks[i], F("result cue starts selected stream"));
        test.expectEq(atm_fx_compact_state.error, 0, F("result stream accepted"));
        audio::pause();
        audio::service();
        audio::resume();
        for (uint8_t frame = 1; frame < kResultCueFrames; ++frame) {
            audio::service();
            delay(19);
        }
        expectStreamBase(test, resultTracks[i], F("cue still playing at frame 103"));
        test.expectEq(atm_fx_compact_state.error, 0, F("result stream stays accepted"));
        test.expectEq(atm_fx_compact_state.underruns, 0,
                      F("result stream has no underruns"));
        audio::service();
        expectStreamBase(test, MusicTrack_Overworld,
                         F("frame 104 selects current region"));
        test.expectEq(atm_fx_compact_state.error, 0, F("overworld stream accepted"));
    }
    test.expectEq(atm_fx_compact_state.underruns, 0, F("transitions have no underruns"));

    audio::stop();
}
#endif
} // namespace readcounter_audio_detail
