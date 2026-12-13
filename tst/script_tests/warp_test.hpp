#pragma once

#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include "../test.hpp"
#include "../../src/vm/ScriptVM.hpp"
#include "../../src/vm/opcodes.hpp"
#include "../../src/engine/world/Chunk.hpp"
#include "../../src/globals.hpp"
#include "../../src/flags/flag_bit_array.hpp"

// Real candidate-compiler execution (packets mmgg.6/.8): guide/door bytes
// are read from fxdata/generated/scripts.bin (263168 B / 2056 slots) and
// text indices resolved through the real fxdata/generated/text.bin framing
// (u16LE count, u16LE offsets, then u16LE length + bytes per entry).
// Packet .13: the recording LureZone::clear stand-in lives in
// action_test.cpp (same testvm binary); guided clear_lure cases read it.
extern uint8_t stubClearLureCalls;

// Coordinates/flags mirror the generated EventFixture / flags.hpp constants
// (guide (16,4), flag_beta_complete=0, flag_caught=1), which cannot be
// #included on host (avr/pgmspace.h) -- the same mirroring the .5 profile
// guard uses. Shipped globals are stop placeholders at .8; their semantic
// coverage below uses synthetic bodies built from the same opcodes.

namespace event_fixture_detail {

constexpr uint8_t kFlagBetaComplete = 0;
constexpr uint8_t kFlagCaught = 1;
constexpr uint8_t kFlagTold = 3; // generated flags.hpp (packet .12)
constexpr uint16_t kGuide = To1D(16, 4);
constexpr uint16_t kDoorOut = To1D(12, 7); // stand -> warp (12,9)
constexpr uint16_t kDoorIn = To1D(12, 9);  // stand -> warp (12,7)

inline void resetState(uint16_t location) {
    gameState = GameState();
    std::memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    dialogMenu.clear();
    gameState.playerLocation = location;
}

inline bool loadSlot(Test &test, uint16_t slotId, uint8_t (&slot)[128]) {
    std::ifstream image("fxdata/generated/scripts.bin", std::ios::binary);
    test.assert(image.good(), true, "packed scripts.bin is available");
    if (!image.good()) return false;
    const std::streamoff offset =
        static_cast<std::streamoff>(Chunk::scriptSlotOffset(slotId));
    image.seekg(offset);
    image.read(reinterpret_cast<char *>(slot), sizeof(slot));
    test.assert(image.gcount(), static_cast<std::streamsize>(sizeof(slot)),
                "packed slot length");
    return image.gcount() == static_cast<std::streamsize>(sizeof(slot));
}

inline std::string textString(uint16_t index) {
    std::ifstream text("fxdata/generated/text.bin", std::ios::binary);
    if (!text.good()) return std::string();
    const std::vector<char> bytes((std::istreambuf_iterator<char>(text)),
                                  std::istreambuf_iterator<char>());
    if (bytes.size() < 2) return std::string();
    const auto u16le = [&bytes](std::size_t at) {
        return static_cast<uint16_t>(
            static_cast<uint8_t>(bytes[at]) |
            (static_cast<uint16_t>(static_cast<uint8_t>(bytes[at + 1])) << 8));
    };
    const uint16_t count = u16le(0);
    if (index >= count) return std::string();
    const std::size_t blobStart = 2 + static_cast<std::size_t>(count) * 2;
    const std::size_t entry = blobStart + u16le(2 + index * 2);
    if (entry + 2 > bytes.size()) return std::string();
    const uint16_t length = u16le(entry);
    if (entry + 2 + length > bytes.size()) return std::string();
    return std::string(bytes.data() + entry + 2, length);
}

inline uint16_t dialogText(uint8_t index) {
    return static_cast<uint16_t>(dialogMenu.popDialogStack[index].textAddress);
}

inline void assertRequest(Test &test, const EventRequest &request,
                          EventRequestKind kind, uint8_t a, uint8_t b,
                          uint8_t c, const char *message) {
    test.assert(request.kind, static_cast<uint8_t>(kind), message);
    test.assert(request.a, a, message);
    test.assert(request.b, b, message);
    test.assert(request.c, c, message);
}

inline void assertClaimed(Test &test, const EventRequest &request,
                          const char *message) {
    // A claimed fixture path must be fully consumed by this packet: an
    // UnhandledEffect value is a failure, not a silent pass.
    test.assert(request.kind ==
                    static_cast<uint8_t>(EventRequestKind::UnhandledEffect),
                false, message);
}

} // namespace event_fixture_detail

inline void EventFixtureTest(TestRunner &runner) {
    using namespace event_fixture_detail;
    TestSuite suite("Event fixture VM (real compiler output)");

    // ---- Guide: face (16,4) from all four valid approaches, both flag
    // paths, in the player chunks the compiler fanned the record into.
    Test guide("guide fixture: four approaches, both guard paths");
    {
        const uint16_t approaches[] = {To1D(15, 4), To1D(17, 4), To1D(16, 3),
                                       To1D(16, 5)};
        // Player chunks holding the guide record: north approach chunk and
        // the guide's own chunk (west approach is covered via chunk 33
        // below, which also carries the door stand record).
        const uint16_t guideChunks[] = {
            Chunk::chunkOfLocation(To1D(16, 3)),
            Chunk::chunkOfLocation(To1D(17, 4)),
        };
        ScriptVm vm = {};
        for (uint16_t chunk : guideChunks) {
            uint8_t slot[128];
            if (!loadSlot(guide, chunk, slot)) break;
            uint8_t before[128];
            std::memcpy(before, slot, sizeof(slot));
            for (uint8_t caught = 0; caught < 2; ++caught) {
                for (uint16_t current : approaches) {
                    resetState(current);
                    if (caught) gameState.setFlag(kFlagCaught);
                    const EventRequest request =
                        vm.runLocal(slot, current, kGuide, EventFacts());
                    assertClaimed(guide, request,
                                  "guide path fully consumed by this packet");
                    assertRequest(guide, request, EventRequestKind::None, 0,
                                  0, 0, "guide returns no terminal request");
                    guide.assert(dialogMenu.dialogCount,
                                 static_cast<uint8_t>(1),
                                 "guide queues exactly one dialogue");
                    const uint16_t expectedText = caught ? 0 : 1;
                    guide.assert(dialogText(0), expectedText,
                                 caught ? "caught: text 0" : "uncaught: text 1");
                    guide.assert(textString(expectedText) ==
                                     (caught
                                          ? std::string("Try your catch    "
                                                        "Go southeast")
                                          : std::string("Win a wild duel   "
                                                        "Use lure at box")),
                                 true,
                                 "guide text resolves in real text.bin");
                    guide.assert(gameState.playerLocation, current,
                                 "guide leaves caller location intact");
                    guide.assert(gameState.getFlag(kFlagCaught),
                                 caught != 0, "guide does not mutate flags");
                }
            }
            guide.assert(std::memcmp(before, slot, sizeof(slot)), 0,
                         "guide execution does not mutate the slot");
        }
        // Wrong-facing A and standing on the guide tile facing away: the
        // faced tile does not match, so no unrelated dialogue may queue.
        uint8_t slot[128];
        if (loadSlot(guide, guideChunks[1], slot)) {
            resetState(To1D(15, 4));
            EventRequest request =
                vm.runLocal(slot, To1D(15, 4), To1D(14, 4), EventFacts());
            assertRequest(guide, request, EventRequestKind::None, 0, 0, 0,
                          "wrong-facing A: no request");
            guide.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "wrong-facing A: no dialogue");
            resetState(kGuide);
            request = vm.runLocal(slot, kGuide, To1D(15, 4), EventFacts());
            assertRequest(guide, request, EventRequestKind::None, 0, 0, 0,
                          "standing on guide facing away: no request");
            guide.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "faced tile, not current tile, selects face records");
        }
    }
    suite.addTest(guide);

    // ---- Doors: stand warps both directions, exactly one returned warp,
    // caller state intact; stand priority inside chunk 33. Applying the
    // warp is World's job at .8 (device scripts suite proves it there);
    // the core leaves the caller location intact, asserted below.
    Test doors("door fixture: both directions, stand priority, one warp");
    {
        ScriptVm vm = {};
        uint8_t slot33[128];
        uint8_t slot65[128];
        const uint16_t chunk33 = Chunk::chunkOfLocation(kDoorOut);
        const uint16_t chunk65 = Chunk::chunkOfLocation(kDoorIn);
        if (loadSlot(doors, chunk33, slot33)) {
            uint8_t before[128];
            std::memcpy(before, slot33, sizeof(slot33));
            resetState(kDoorOut);
            EventRequest request =
                vm.runLocal(slot33, kDoorOut, To1D(12, 8), EventFacts());
            assertClaimed(doors, request, "door path fully consumed");
            assertRequest(doors, request, EventRequestKind::Warp, 12, 9, 0,
                          "door out returns exactly one warp to (12,9)");
            doors.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "door warp queues no dialogue");
            doors.assert(gameState.playerLocation, kDoorOut,
                         "core warp leaves caller location intact");
            doors.assert(std::memcmp(before, slot33, sizeof(slot33)), 0,
                         "door execution does not mutate the slot");

            // Same slot: stand on the door facing the guide tile. The
            // stand warp must win and the guide face record must not run.
            resetState(kDoorOut);
            request = vm.runLocal(slot33, kDoorOut, kGuide, EventFacts());
            assertRequest(doors, request, EventRequestKind::Warp, 12, 9, 0,
                          "stand priority over guide face in chunk 33");
            doors.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "stand priority: guide dialogue does not queue");

            // Facing the rest tile (10,4) in the same slot must not run
            // its heal+say face record either: stand still wins.
            resetState(kDoorOut);
            request = vm.runLocal(slot33, kDoorOut, To1D(10, 4),
                                  EventFacts());
            assertRequest(doors, request, EventRequestKind::Warp, 12, 9, 0,
                          "stand priority over rest face in chunk 33");
            doors.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "stand priority: rest dialogue does not queue");

            // West approach to the guide through chunk 33 (no stand match).
            resetState(To1D(15, 4));
            request = vm.runLocal(slot33, To1D(15, 4), kGuide, EventFacts());
            assertRequest(doors, request, EventRequestKind::None, 0, 0, 0,
                          "chunk 33 west guide approach: no request");
            doors.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                         "chunk 33 west guide approach queues");
            doors.assert(dialogText(0), static_cast<uint16_t>(1),
                         "chunk 33 west guide approach text 1 (uncaught)");
        }
        if (loadSlot(doors, chunk65, slot65)) {
            resetState(kDoorIn);
            EventRequest request =
                vm.runLocal(slot65, kDoorIn, To1D(12, 8), EventFacts());
            assertClaimed(doors, request, "return door path fully consumed");
            assertRequest(doors, request, EventRequestKind::Warp, 12, 7, 0,
                          "door in returns exactly one warp to (12,7)");
            doors.assert(gameState.playerLocation, kDoorIn,
                         "core return warp leaves caller intact");

            resetState(kDoorOut);
            request = vm.runLocal(slot65, kDoorOut, kDoorIn, EventFacts());
            assertRequest(doors, request, EventRequestKind::None, 0, 0, 0,
                          "wrong stand tile in door chunk: no warp");
            doors.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "wrong stand tile: no dialogue");
        }
        // Empty slot 0: no record matches anything.
        uint8_t slot0[128];
        if (loadSlot(doors, 0, slot0)) {
            resetState(To1D(0, 0));
            const EventRequest request =
                vm.runLocal(slot0, To1D(0, 0), To1D(0, 1), EventFacts());
            assertRequest(doors, request, EventRequestKind::None, 0, 0, 0,
                          "empty slot: no request");
            doors.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "empty slot: no dialogue");
        }
    }
    suite.addTest(doors);

    // ---- Real terminal records beyond guide+door: box picker (chunk of
    // (9,2)) and boss train (chunk of (21,9)) return typed requests; the
    // world consumers land in packets .10/.16. The boss record also proves
    // its guarded say+stop pair both ways on real bytes.
    Test terminals("real terminal records: picker and train requests");
    {
        ScriptVm vm = {};
        uint8_t slot[128];
        if (loadSlot(terminals, Chunk::chunkOfLocation(To1D(9, 2)), slot)) {
            resetState(To1D(8, 2));
            const EventRequest request =
                vm.runLocal(slot, To1D(8, 2), To1D(9, 2), EventFacts());
            assertClaimed(terminals, request,
                          "box picker consumed as typed request");
            assertRequest(terminals, request, EventRequestKind::Picker, 0,
                          0, 0, "box face returns picker request");
            terminals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                             "picker queues no dialogue");
            terminals.assert(gameState.playerLocation, To1D(8, 2),
                             "picker leaves caller intact");
        }
        if (loadSlot(terminals, Chunk::chunkOfLocation(To1D(21, 9)), slot)) {
            resetState(To1D(20, 9));
            EventRequest request =
                vm.runLocal(slot, To1D(20, 9), To1D(21, 9), EventFacts());
            assertClaimed(terminals, request,
                          "boss train consumed as typed request");
            assertRequest(terminals, request, EventRequestKind::Train, 24,
                          0, 0, "boss face returns train 24 when incomplete");
            terminals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                             "incomplete boss queues no dialogue");

            resetState(To1D(20, 9));
            gameState.setFlag(kFlagBetaComplete);
            request = vm.runLocal(slot, To1D(20, 9), To1D(21, 9),
                                  EventFacts());
            assertRequest(terminals, request, EventRequestKind::None, 0, 0,
                          0, "complete boss stops before train");
            terminals.assert(dialogMenu.dialogCount,
                             static_cast<uint8_t>(1),
                             "complete boss queues its text");
            terminals.assert(dialogText(0), static_cast<uint16_t>(6),
                             "complete boss text 6");
        }
    }
    suite.addTest(terminals);

    // ---- Globals at high slot offsets: shipped stop placeholders on the
    // real cart, plus synthetic real-opcode bodies for global semantics
    // (trainer guard, stored flag+order, deposit wild, guided refused
    // unhandled) that packets .09-.16 will make live one by one.
    Test globals("global fixture: high offsets, trainer guard, typed wild");
    {
        ScriptVm vm = {};
        globals.assert(static_cast<uint16_t>(Chunk::scriptSlotOffset(2055)),
                       static_cast<uint16_t>(263040u & 0xFFFFu),
                       "slot 2055 offset low word (full value below)");
        globals.assert(Chunk::scriptSlotOffset(2055),
                       static_cast<uint24_t>(263040u),
                       "slot 2055 byte offset is 263040 (24-bit, unwrapped)");
        globals.assert(Chunk::globalScriptSlotAddr(0, 7),
                       static_cast<uint24_t>(263040u),
                       "global slot 7 address matches slot 2055");
        globals.assert(Chunk::SCRIPT_SLOT_COUNT, static_cast<uint16_t>(2056),
                       "2056 script slots total");

        uint8_t slot[128];
        // Shipped candidate globals: start (2048) is the live packet .9
        // cue body (say; reached only from ordinary fresh seeding via
        // WorldEngine::fireStart); refused (2052) and defeat (2054) are
        // the live packet .11 bodies dispatched by World after a real
        // battle result; wild_win (2050) is the live packet .12 body
        // (material; heals; xp; ...; set flag_told) dispatched by World
        // after an ordinary wild Win; deposit (2049), stored (2051) and
        // missed (2053) are the live packet .13 bodies. Only trainer_win
        // (2055) remains the explicit stop placeholder (packet .16).
        // Real global-body semantics are exercised synthetically below
        // (the .6 fixture bodies these cases used to load are no longer
        // the shipped map).
        for (uint8_t index = 0; index < 8; ++index) {
            if (!loadSlot(globals, Chunk::GLOBAL_SCRIPT_SLOT_BASE + index,
                          slot))
                break;
            resetState(To1D(12, 4));
            if (index == 6) resetState(To1D(20, 9)); // warp leaves the VM intact
            const EventRequest request = vm.runGlobal(slot, EventFacts());
            if (index == 0) {
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::Say),
                               "shipped start global starts with say");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped start returns no request");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "shipped start queues its cue");
                continue;
            }
            if (index == 4) {
                // `if guided clear_lure; say ...;` with guided supplied
                // false (no .11 battle entry sets the deposit gather cue),
                // so the guarded clear skips and the refusal say queues.
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::IfGuided),
                               "shipped refused global starts with guided guard");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped refused returns no request");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "shipped refused queues its message");
                globals.assert(gameState.getFlag(kFlagBetaComplete), false,
                               "shipped refused sets no beta flag");
                globals.assert(gameState.getFlag(kFlagCaught), false,
                               "shipped refused sets no caught flag");
                continue;
            }
            if (index == 6) {
                // `if guided clear_lure; heal; say ...; warp start;`:
                // heal applies in-dispatch, the VM returns the resolved
                // start warp and never moves the player itself.
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::IfGuided),
                               "shipped defeat global starts with guided guard");
                assertRequest(globals, request, EventRequestKind::Warp, 12, 4,
                              0, "shipped defeat returns warp to start");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "shipped defeat queues its recovery message");
                globals.assert(gameState.playerLocation, To1D(20, 9),
                               "defeat warp is the caller's to apply");
                globals.assert(gameState.getFlag(kFlagBetaComplete), false,
                               "shipped defeat sets no beta flag");
                globals.assert(gameState.getFlag(kFlagCaught), false,
                               "shipped defeat sets no caught flag");
                continue;
            }
            if (index == 2) {
                // Packet .12 live wild_win body:
                // material; heals; xp; if flag_told stop; if
                // flag_caught stop; if !ok say {8}; if !ok stop;
                // say {9}; set flag_told;  Executed here with the
                // default facts (testvm reward stubs report a material
                // increase), so the won say queues text 9 and flag_told
                // sets; the real grants are proven on device.
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::Material),
                               "shipped wild_win global starts with material");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped wild_win returns no request");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "shipped wild_win queues the won say");
                globals.assert(dialogText(0), static_cast<uint16_t>(11),
                               "shipped wild_win won text index");
                globals.assert(gameState.getFlag(kFlagTold), true,
                               "shipped wild_win sets flag_told after increase");
                globals.assert(gameState.getFlag(kFlagBetaComplete), false,
                               "shipped wild_win sets no beta flag");
                globals.assert(gameState.getFlag(kFlagCaught), false,
                               "shipped wild_win sets no caught flag");
                continue;
            }
            if (index == 1) {
                // Packet .13 live deposit body with flag_caught clear:
                // if flag stop; say; say; wild 9 3 gather. The VM leg
                // returns the typed Wild request and queues both
                // instruction texts; World latches and enters battle.
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::IfFlag),
                               "shipped deposit starts with caught guard");
                assertRequest(globals, request, EventRequestKind::Wild, 9, 3,
                              1, "shipped deposit returns wild 9 3 gather");
                assertClaimed(globals, request,
                              "shipped deposit path fully consumed");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(2),
                               "shipped deposit queues its two instructions");
                globals.assert(
                    textString(dialogText(0)).compare(0, 15, "B opens actions"),
                    0, "shipped deposit first instruction text");
                globals.assert(
                    textString(dialogText(1)).compare(0, 14, "Repeat to fill"),
                    0, "shipped deposit second instruction text");
                continue;
            }
            if (index == 3) {
                // Packet .13 live stored body with flag_caught clear:
                // if flag stop; set flag; say; say. Executing it sets
                // the lesson flag (BattleFlow queues this slot only on
                // an actual storeAdd success).
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::IfFlag),
                               "shipped stored starts with caught guard");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped stored returns no request");
                globals.assert(gameState.getFlag(kFlagCaught), true,
                               "shipped stored sets flag_caught");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(2),
                               "shipped stored queues its two prompts");
                globals.assert(
                    textString(dialogText(0)).compare(0, 6, "Caught"),
                    0, "shipped stored first prompt text");
                globals.assert(
                    textString(dialogText(1)).compare(0, 12, "Swap in your"),
                    0, "shipped stored second prompt text");
                continue;
            }
            if (index == 5) {
                // Packet .13 live missed body. Unguided (the loop's
                // default facts): both guarded ops skip -- no clear,
                // no dialog. Guided rerun: clear fires once (stub)
                // and the retry say queues.
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::IfGuided),
                               "shipped missed starts with guided guard");
                assertRequest(globals, request, EventRequestKind::None, 0,
                              0, 0, "shipped missed unguided returns none");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(0),
                               "shipped missed unguided queues nothing");
                globals.assert(stubClearLureCalls, static_cast<uint8_t>(0),
                               "unguided missed clears nothing");
                resetState(To1D(12, 4));
                stubClearLureCalls = 0;
                EventFacts guidedFacts;
                guidedFacts.guided = 1;
                const EventRequest guidedRequest =
                    vm.runGlobal(slot, guidedFacts);
                assertRequest(globals, guidedRequest, EventRequestKind::None,
                              0, 0, 0, "shipped missed guided returns none");
                globals.assert(stubClearLureCalls, static_cast<uint8_t>(1),
                               "guided missed clears the zone once");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "shipped missed guided queues its retry say");
                globals.assert(
                    textString(dialogText(0)).compare(0, 4, "Rest"),
                    0, "shipped missed guided retry text");
                continue;
            }
            if (index == 7) {
                // Packet .16 live trainer_win body: `if trainer 24 set
                // flag_beta_complete; if trainer 24 say {You won the
                // area|B then SAVE};`. The loop ran it with default
                // facts (trainer row 0): both guards skip, nothing
                // queues. Rerun with the boss row fact: flag sets and
                // the ending say queues.
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::IfTrainer),
                               "shipped trainer_win starts with trainer guard");
                globals.assert(slot[1], static_cast<uint8_t>(24),
                               "shipped trainer_win guards the boss row");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped trainer_win ungated returns none");
                globals.assert(gameState.getFlag(kFlagBetaComplete), false,
                               "other trainer: guarded set skipped");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(0),
                               "other trainer: guarded say skipped");
                EventFacts bossFacts;
                bossFacts.trainer = 24;
                const EventRequest bossRequest = vm.runGlobal(slot, bossFacts);
                assertRequest(globals, bossRequest, EventRequestKind::None, 0,
                              0, 0, "shipped trainer_win returns no request");
                globals.assert(gameState.getFlag(kFlagBetaComplete), true,
                               "boss trainer_win sets flag_beta_complete");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "boss trainer_win queues the ending");
                globals.assert(
                    textString(dialogText(0)).compare(0, 16, "You won the area"),
                    0, "boss trainer_win ending text");
                continue;
            }
            globals.assert(slot[0],
                           static_cast<uint8_t>(EventOpcode::Stop),
                           "shipped global slot starts with stop");
            globals.assert(slot[1],
                           static_cast<uint8_t>(EventOpcode::End),
                           "shipped global stop body ends");
            assertRequest(globals, request, EventRequestKind::None, 0, 0, 0,
                          "shipped global stop returns no request");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                           "shipped global stop queues no dialogue");
            globals.assert(gameState.getFlag(kFlagBetaComplete), false,
                           "shipped global stop sets no beta flag");
            globals.assert(gameState.getFlag(kFlagCaught), false,
                           "shipped global stop sets no caught flag");
        }
        // Synthetic trainer_win-shaped body (shipped slot is the stop
        // placeholder above): `if trainer 24 set flag_beta_complete;
        // if trainer 24 say 0;` encoded with design SS5.2 skip widths.
        {
            const uint8_t body[] = {20, 24, 2, 2, kFlagBetaComplete,
                                    20, 24, 3, 1, 0, 0, 0};
            std::memcpy(slot, body, sizeof(body));
            EventFacts facts;
            facts.trainer = 24;
            resetState(To1D(11, 5));
            EventRequest request = vm.runGlobal(slot, facts);
            assertClaimed(globals, request,
                          "trainer_win (matching) fully consumed");
            globals.assert(gameState.getFlag(kFlagBetaComplete), true,
                           "matching trainer sets flag_beta_complete");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                           "matching trainer queues ending text");
            globals.assert(dialogText(0), static_cast<uint16_t>(0),
                           "synthetic trainer_win text 0");

            facts.trainer = 23;
            resetState(To1D(11, 5));
            request = vm.runGlobal(slot, facts);
            assertRequest(globals, request, EventRequestKind::None, 0, 0, 0,
                          "other trainer: no request");
            globals.assert(gameState.getFlag(kFlagBetaComplete), false,
                           "other trainer: guarded set skipped");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                           "other trainer: guarded say skipped");
        }
        // Synthetic stored-shaped body: `if flag_caught stop;
        // set flag_caught; say 0; say 1;` in text order.
        {
            const uint8_t body[] = {16, kFlagCaught, 1, 4,
                                    2,  kFlagCaught, 1, 0,
                                    0,  1,           0, 1, 0, 0};
            std::memset(slot, 0, sizeof(slot));
            std::memcpy(slot, body, sizeof(body));
            resetState(To1D(11, 5));
            const EventRequest request =
                vm.runGlobal(slot, EventFacts());
            assertClaimed(globals, request, "stored path fully consumed");
            globals.assert(gameState.getFlag(kFlagCaught), true,
                           "stored sets flag_caught");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(2),
                           "stored queues two dialogues");
            globals.assert(dialogText(0), static_cast<uint16_t>(0),
                           "stored text order first");
            globals.assert(dialogText(1), static_cast<uint16_t>(1),
                           "stored text order second");
            // Second dispatch: if flag_caught stop; -- no repeat dialogue.
            dialogMenu.clear();
            vm.runGlobal(slot, EventFacts());
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                           "stored repeats stop with no dialogue");
        }
        // Synthetic deposit-shaped body: `say 0; say 1; wild 9 3 gather;`
        // returning the typed terminal request (no battle entered).
        {
            const uint8_t body[] = {1, 0, 0, 1, 0, 1, 9, 9, 3, 1, 0};
            std::memset(slot, 0, sizeof(slot));
            std::memcpy(slot, body, sizeof(body));
            resetState(To1D(9, 2));
            const EventRequest request = vm.runGlobal(slot, EventFacts());
            assertClaimed(globals, request,
                          "deposit path consumed as typed wild request");
            assertRequest(globals, request, EventRequestKind::Wild, 9, 3, 1,
                          "deposit returns wild 9 3 gather, no battle entered");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(2),
                           "deposit queues its two instructions");
            globals.assert(dialogText(0), static_cast<uint16_t>(0),
                           "deposit text order first");
            globals.assert(dialogText(1), static_cast<uint16_t>(1),
                           "deposit text order second");
            globals.assert(gameState.playerLocation, To1D(9, 2),
                           "deposit leaves caller intact");
        }
        // Synthetic refused-shaped body: `if guided clear_lure; say 0;`
        // with guided=false the say runs and nothing clears; guided=true
        // executes clear_lure in dispatch (packet .13 consumer, stub
        // count) and the say still queues. (Material-first wild_win
        // unhandled semantics are covered synthetically by
        // action_test's material case.)
        {
            const uint8_t body[] = {22, 1, 10, 1, 0, 0, 0};
            std::memset(slot, 0, sizeof(slot));
            std::memcpy(slot, body, sizeof(body));
            resetState(To1D(11, 5));
            EventRequest request = vm.runGlobal(slot, EventFacts());
            assertClaimed(globals, request,
                          "refused (not guided) fully consumed");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                           "refused not guided queues its text");
            globals.assert(dialogText(0), static_cast<uint16_t>(0),
                           "refused synthetic text 0");

            EventFacts facts;
            facts.guided = 1;
            resetState(To1D(11, 5));
            stubClearLureCalls = 0;
            request = vm.runGlobal(slot, facts);
            assertRequest(globals, request, EventRequestKind::None, 0, 0, 0,
                          "guided refused clear_lure handled (.13)");
            globals.assert(stubClearLureCalls, static_cast<uint8_t>(1),
                           "guided refused clears the zone once");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                           "guided refused still queues its text");
        }
    }
    suite.addTest(globals);

    std::memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    runner.addTestSuite(suite);
}
