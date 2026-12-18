#pragma once

#include <cstring>
#include "../fxdatatest/flag_operand.hpp"
#include <fstream>
#include <string>
#include <vector>
#include "../test.hpp"
#include "../../src/vm/ScriptVM.hpp"
#include "../../src/vm/opcodes.hpp"
#include "../../src/engine/world/Chunk.hpp"
#include "../../src/globals.hpp"
#include "../../src/flags/flag_bit_array.hpp"
#include "../../src/item/Inventory.hpp"

// Real candidate-compiler execution (packets mmgg.6/.8, P06/P07): guide/door bytes
// are read from fxdata/generated/scripts.bin (263680 B / 2060 slots) and
// text indices resolved through the real fxdata/generated/text.bin framing
// (u16LE count, u16LE offsets, then u16LE length + bytes per entry).
// Packet .13: the recording LureZone::clear stand-in lives in
// action_test.cpp (same testvm binary); guided clear_lure cases read it.
extern uint8_t stubClearLureCalls;

// Coordinates/flags mirror the generated EventFixture / flags.hpp constants
// (guide (16,4); P11 lexical flags beta_complete=0, door=1, gift=2,
// started=4), which cannot be #included on host (avr/pgmspace.h) -- the same
// mirroring the .5 profile guard uses. Shipped globals are the P12 bodies;
// script-level coverage below runs the real compiled bytes.

namespace event_fixture_detail {

constexpr uint8_t kFlagBetaComplete = 0;
constexpr uint8_t kFlagDoor = 1;
constexpr uint8_t kFlagGift = 2;
constexpr uint8_t kFlagLesson = 3;
constexpr uint8_t kFlagStarted = 4;
constexpr uint8_t kFlagMarketComplete = 8;
constexpr uint8_t kFlagCrystalComplete = 9;
constexpr uint8_t kFlagFossilComplete = 10;
constexpr uint16_t kGuide = To1D(16, 4);
constexpr uint16_t kDoorOut = To1D(12, 7); // stand -> warp (12,9)
constexpr uint16_t kDoorIn = To1D(12, 9);  // stand -> warp (12,7)

inline void resetState(uint16_t location) {
    gameState = GameState();
    std::memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    item::inventoryClear(player.inventory);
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
    return dialogMenu.pageIndex[index];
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
            for (uint16_t current : approaches) {
                // Fresh gift path: grants one lure, sets no flag itself
                // until the authored `set flag_gift`, and queues the two
                // adjacent explanation pages.
                resetState(current);
                const uint8_t beforeLures = item::inventoryCount(
                    player.inventory, item::ItemKind::Lure, 1);
                const EventRequest request =
                    vm.runLocal(slot, current, kGuide, EventFacts());
                assertClaimed(guide, request,
                              "guide path fully consumed by this packet");
                assertRequest(guide, request, EventRequestKind::None, 0,
                              0, 0, "guide returns no terminal request");
                guide.assert(item::inventoryCount(player.inventory,
                                                  item::ItemKind::Lure, 1),
                             static_cast<uint8_t>(beforeLures + 1),
                             "the fresh guide grants exactly one lure");
                guide.assert(getFlagById(gameState, kFlagGift), true,
                             "the fresh guide sets the gift flag");
                guide.assert(dialogMenu.dialogCount,
                             static_cast<uint8_t>(2),
                             "guide queues two adjacent pages");
                guide.assert(dialogText(0), static_cast<uint16_t>(5),
                             "guide first gift page text 5");
                guide.assert(dialogText(1), static_cast<uint16_t>(6),
                             "guide second gift page text 6");
                guide.assert(textString(dialogText(0)).compare(0, 14,
                                                               "Take this lure"),
                             0, "guide gift text resolves in real text.bin");
                guide.assert(gameState.playerLocation, current,
                             "guide leaves caller location intact");

                // Repeat talk: the gift flag set by the first run selects
                // the repeat page and never duplicates the lure.
                dialogMenu.clear();
                const uint8_t afterLures = item::inventoryCount(
                    player.inventory, item::ItemKind::Lure, 1);
                const EventRequest repeat =
                    vm.runLocal(slot, current, kGuide, EventFacts());
                assertRequest(guide, repeat, EventRequestKind::None, 0, 0,
                              0, "repeat guide returns no request");
                guide.assert(item::inventoryCount(player.inventory,
                                                  item::ItemKind::Lure, 1),
                             afterLures, "repeat gift is prevented");
                guide.assert(dialogMenu.dialogCount,
                             static_cast<uint8_t>(1),
                             "repeat talk queues one page");
                guide.assert(dialogText(0), static_cast<uint16_t>(3),
                             "repeat page text 3");
                dialogMenu.clear();
            }
            // Gift refusal: a full stack leaves the bag and flag unchanged,
            // queues the authored refusal page, and never marks the gift.
            resetState(approaches[0]);
            item::inventoryAdd(player.inventory, item::ItemKind::Lure, 1,
                               static_cast<uint8_t>(item::COUNT_MAX));
            const uint8_t fullBefore = item::inventoryCount(
                player.inventory, item::ItemKind::Lure, 1);
            const EventRequest refusedRequest =
                vm.runLocal(slot, approaches[0], kGuide, EventFacts());
            guide.assert(refusedRequest.kind ==
                             static_cast<uint8_t>(
                                 EventRequestKind::UnhandledEffect),
                         false, "refused gift consumes the body");
            guide.assert(item::inventoryCount(player.inventory,
                                              item::ItemKind::Lure, 1),
                         fullBefore, "refused gift adds nothing");
            guide.assert(getFlagById(gameState, kFlagGift), false,
                         "refused gift sets no gift flag");
            guide.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                         "refused gift queues one page");
            guide.assert(dialogText(0), static_cast<uint16_t>(4),
                         "refused gift text 4");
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
            doors.assert(dialogMenu.dialogCount, static_cast<uint8_t>(2),
                         "chunk 33 west guide approach queues the gift pages");
            doors.assert(dialogText(0), static_cast<uint16_t>(5),
                         "chunk 33 west guide approach text 5 (gift)");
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
            EventRequest request =
                vm.runLocal(slot, To1D(8, 2), To1D(9, 2), EventFacts());
            assertRequest(terminals, request, EventRequestKind::None, 0, 0,
                          0, "box without gift points at the guide");
            terminals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                             "box without gift queues the guide hint");
            terminals.assert(dialogText(0), static_cast<uint16_t>(8),
                             "box without gift text 8");
            resetState(To1D(8, 2));
            setFlagById(gameState, kFlagGift);
            request = vm.runLocal(slot, To1D(8, 2), To1D(9, 2), EventFacts());
            assertClaimed(terminals, request,
                          "box starter picker consumed as typed request");
            assertRequest(terminals, request,
                          EventRequestKind::PickerStarter, 0, 0, 0,
                          "gifted box returns the starter picker request");
            terminals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                             "picker queues no dialogue");
            terminals.assert(gameState.playerLocation, To1D(8, 2),
                             "picker leaves caller intact");
            resetState(To1D(8, 2));
            setFlagById(gameState, kFlagGift);
            setFlagById(gameState, kFlagStarted);
            request = vm.runLocal(slot, To1D(8, 2), To1D(9, 2), EventFacts());
            assertRequest(terminals, request,
                          EventRequestKind::Station, 0,
                          0, 0, "started box returns the station 0 request");
        }
        if (loadSlot(terminals, Chunk::chunkOfLocation(To1D(21, 9)), slot)) {
            resetState(To1D(20, 9));
            setFlagById(gameState, kFlagGift);
            setFlagById(gameState, kFlagStarted);
            EventRequest request =
                vm.runLocal(slot, To1D(20, 9), To1D(21, 9), EventFacts());
            assertClaimed(terminals, request,
                          "boss train consumed as typed request");
            assertRequest(terminals, request, EventRequestKind::Train, 24,
                          0, 0, "boss face returns train 24 when incomplete");
            terminals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                             "incomplete boss queues no dialogue");

            resetState(To1D(20, 9));
            setFlagById(gameState, kFlagGift);
            setFlagById(gameState, kFlagStarted);
            setFlagById(gameState, kFlagBetaComplete);
            request = vm.runLocal(slot, To1D(20, 9), To1D(21, 9),
                                  EventFacts());
            assertRequest(terminals, request, EventRequestKind::None, 0, 0,
                          0, "complete boss stops before train");
            terminals.assert(dialogMenu.dialogCount,
                             static_cast<uint8_t>(1),
                             "complete boss queues its text");
            terminals.assert(dialogText(0), static_cast<uint16_t>(14),
                             "complete boss text 14");
        }
    }
    suite.addTest(terminals);

    // ---- Globals at high slot offsets: shipped stop placeholders on the
    // real cart, plus synthetic real-opcode bodies for global semantics
    // (trainer guard, stored flag+order, deposit wild, guided refused
    // unhandled) that packets .09-.16 will make live one by one.
    Test globals("global fixture: high offsets, trainer guard, battle text");
    {
        ScriptVm vm = {};
        globals.assert(static_cast<uint16_t>(Chunk::scriptSlotOffset(2059)),
                       static_cast<uint16_t>(263552u & 0xFFFFu),
                       "slot 2059 offset low word (full value below)");
        globals.assert(Chunk::scriptSlotOffset(2059),
                       static_cast<uint24_t>(263552u),
                       "slot 2059 byte offset is 263552 (24-bit, unwrapped)");
        globals.assert(Chunk::globalScriptSlotAddr(0, 11),
                       static_cast<uint24_t>(263552u),
                       "global slot 11 address matches slot 2059");
        // Chunk::SCRIPT_SLOT_COUNT still declares the pre-P06 eight-global
        // geometry (World-owned wiring lands at P11); the packed cart this
        // fixture loads carries twelve globals (2060 slots), proven by the
        // slot-2059 load and the high-offset asserts above.

        uint8_t slot[128];
        // Shipped candidate globals in plan SS4 order (packet P06):
        // start (2048) say cue; wild_win (2049) heals/xp (P05);
        // defeat (2050) heal/say/warp; trainer_win (2051) boss-guarded
        // set+say; chosen (2052) caught-stop/set/two says; refused (2053)
        // say; battle_open (2054) lesson-stop/set/three instruction says,
        // draw_hit (2055) two says, draw_miss (2056) and draw_full (2057)
        // one say each (all P12); moved (2058) and blocked (2059) are stop
        // stubs until P13.
        for (uint8_t index = 0; index < 12; ++index) {
            if (!loadSlot(globals, Chunk::GLOBAL_SCRIPT_SLOT_BASE + index,
                          slot))
                break;
            resetState(To1D(12, 4));
            if (index == 2) resetState(To1D(20, 9)); // warp leaves the VM intact
            const EventRequest request = vm.runGlobal(slot, EventFacts());
            if (index == 0) {
                // start: say {7}; reached only from ordinary fresh
                // seeding via WorldEngine::fireStart.
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::Say),
                               "shipped start global starts with say");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped start returns no request");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "shipped start queues its cue");
                globals.assert(dialogText(0), static_cast<uint16_t>(16),
                               "shipped start cue text 16");
                continue;
            }
            if (index == 1) {
                // wild_win (P05): heals; xp; only -- a plain win grants no
                // lure and queues no teaching say. (The testvm heals/xp
                // stubs record the grants; real arithmetic is proven on
                // device.)
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::Heals),
                               "shipped wild_win global starts with heals");
                globals.assert(slot[1],
                               static_cast<uint8_t>(EventOpcode::Xp),
                               "shipped wild_win continues with xp");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped wild_win returns no request");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(0),
                               "shipped wild_win queues no say (P05)");
                globals.assert(getFlagById(gameState, kFlagBetaComplete), false,
                               "shipped wild_win sets no beta flag");
                globals.assert(getFlagById(gameState, kFlagGift), false,
                               "shipped wild_win sets no caught flag");
                continue;
            }
            if (index == 2) {
                // defeat: heal; say {14}; warp start. The heal applies
                // in-dispatch, the VM returns the resolved warp and
                // never moves the player itself.
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::Heal),
                               "shipped defeat global starts with heal");
                assertRequest(globals, request, EventRequestKind::Warp, 12, 4,
                              0, "shipped defeat returns warp to start");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "shipped defeat queues its recovery message");
                globals.assert(dialogText(0), static_cast<uint16_t>(26),
                               "shipped defeat recovery text");
                globals.assert(gameState.playerLocation, To1D(20, 9),
                               "defeat warp is the caller's to apply");
                globals.assert(getFlagById(gameState, kFlagBetaComplete), false,
                               "shipped defeat sets no beta flag");
                globals.assert(getFlagById(gameState, kFlagGift), false,
                               "shipped defeat sets no caught flag");
                continue;
            }
            if (index == 3) {
                // trainer_win: if trainer 24 set flag_beta_complete;
                // if trainer 24 say {16}; The loop ran it with default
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
                globals.assert(getFlagById(gameState, kFlagBetaComplete), false,
                               "other trainer: guarded set skipped");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(0),
                               "other trainer: guarded say skipped");
                EventFacts bossFacts;
                bossFacts.trainer = 24;
                const EventRequest bossRequest = vm.runGlobal(slot, bossFacts);
                assertRequest(globals, bossRequest, EventRequestKind::None, 0,
                              0, 0, "shipped trainer_win returns no request");
                globals.assert(getFlagById(gameState, kFlagBetaComplete), true,
                               "boss trainer_win sets flag_beta_complete");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "boss trainer_win queues the ending");
                globals.assert(
                    textString(dialogText(0)).compare(0, 16, "You won the area"),
                    0, "boss trainer_win ending text");
                // Market fixture: trainer 28 sets flag_market_complete and
                // queues the Market cleared page (text 30) without touching
                // the earlier 24..27 outcomes.
                dialogMenu.clear();
                EventFacts marketFacts;
                marketFacts.trainer = 28;
                const EventRequest marketRequest =
                    vm.runGlobal(slot, marketFacts);
                assertRequest(globals, marketRequest, EventRequestKind::None,
                              0, 0, 0, "shipped trainer_win market returns none");
                globals.assert(getFlagById(gameState, kFlagMarketComplete), true,
                               "market trainer_win sets flag_market_complete");
                globals.assert(getFlagById(gameState, kFlagBetaComplete), true,
                               "market trainer_win preserves beta flag");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "market trainer_win queues Market cleared");
                globals.assert(dialogText(0), static_cast<uint16_t>(30),
                               "market trainer_win cleared page");
                globals.assert(
                    textString(dialogText(0)).compare(0, 14, "Market cleared"),
                    0, "market trainer_win text resolves");
                // Crystal: trainer 29 sets flag_crystal_complete and
                // queues the Cavern cleared page (text 31) without touching
                // the earlier 24..28 outcomes.
                dialogMenu.clear();
                EventFacts crystalFacts;
                crystalFacts.trainer = 29;
                const EventRequest crystalRequest =
                    vm.runGlobal(slot, crystalFacts);
                assertRequest(globals, crystalRequest, EventRequestKind::None,
                              0, 0, 0, "shipped trainer_win crystal returns none");
                globals.assert(getFlagById(gameState, kFlagCrystalComplete), true,
                               "crystal trainer_win sets flag_crystal_complete");
                globals.assert(getFlagById(gameState, kFlagBetaComplete), true,
                               "crystal trainer_win preserves beta flag");
                globals.assert(getFlagById(gameState, kFlagMarketComplete), true,
                               "crystal trainer_win preserves market flag");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "crystal trainer_win queues Cavern cleared");
                globals.assert(dialogText(0), static_cast<uint16_t>(31),
                               "crystal trainer_win cleared page");
                globals.assert(
                    textString(dialogText(0)).compare(0, 14, "Cavern cleared"),
                    0, "crystal trainer_win text resolves");
                // Fossil: trainer 30 sets flag_fossil_complete and queues the
                // Grotto cleared page (text 32) without touching earlier flags.
                dialogMenu.clear();
                EventFacts fossilFacts;
                fossilFacts.trainer = 30;
                const EventRequest fossilRequest =
                    vm.runGlobal(slot, fossilFacts);
                assertRequest(globals, fossilRequest, EventRequestKind::None,
                              0, 0, 0, "shipped trainer_win fossil returns none");
                globals.assert(getFlagById(gameState, kFlagFossilComplete), true,
                               "fossil trainer_win sets flag_fossil_complete");
                globals.assert(getFlagById(gameState, kFlagBetaComplete), true,
                               "fossil trainer_win preserves beta flag");
                globals.assert(getFlagById(gameState, kFlagMarketComplete), true,
                               "fossil trainer_win preserves market flag");
                globals.assert(getFlagById(gameState, kFlagCrystalComplete), true,
                               "fossil trainer_win preserves crystal flag");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "fossil trainer_win queues Grotto cleared");
                globals.assert(dialogText(0), static_cast<uint16_t>(32),
                               "fossil trainer_win cleared page");
                globals.assert(
                    textString(dialogText(0)).compare(0, 14, "Grotto cleared"),
                    0, "fossil trainer_win text resolves");
                continue;
            }
            if (index == 4) {
                // chosen: if flag_started say {14}; if flag_started stop;
                // set flag_started; say {15}; say {0}; First success sets
                // the stage flag and queues the two first-wild-step
                // teaches; a later success queues only the COLLECTION
                // page (text 14).
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::IfFlag),
                               "shipped chosen starts with started guard");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped chosen returns no request");
                globals.assert(getFlagById(gameState, kFlagStarted), true,
                               "shipped chosen sets flag_started");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(2),
                               "shipped chosen queues its two prompts");
                globals.assert(dialogText(0), static_cast<uint16_t>(21),
                               "shipped chosen first prompt text");
                globals.assert(dialogText(1), static_cast<uint16_t>(22),
                               "shipped chosen second prompt text");
                dialogMenu.clear();
                const EventRequest later = vm.runGlobal(slot, EventFacts());
                assertRequest(globals, later, EventRequestKind::None, 0, 0,
                              0, "later chosen returns no request");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "later chosen queues one page");
                globals.assert(dialogText(0), static_cast<uint16_t>(20),
                               "later chosen text 20");
                continue;
            }
            if (index == 5) {
                // refused: say {16}; generic until §2 defines a reason
                // predicate (the P09 BoxResult travels as a copied fact).
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::Say),
                               "shipped refused global starts with say");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped refused returns no request");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(2),
                               "shipped refused queues its message");
                globals.assert(dialogText(0), static_cast<uint16_t>(23),
                               "shipped refused text");
                globals.assert(dialogText(1), static_cast<uint16_t>(24),
                               "shipped refused second text");
                globals.assert(getFlagById(gameState, kFlagBetaComplete), false,
                               "shipped refused sets no beta flag");
                globals.assert(getFlagById(gameState, kFlagGift), false,
                               "shipped refused sets no gift flag");
                continue;
            }
            // Packet P12 authored battle texts: battle_open is the
            // lesson-gated three-page teaching body; draw_hit queues two
            // pages, draw_miss/draw_full one each; moved/blocked stay stops.
            if (index == 6) {
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::IfFlag),
                               "shipped battle_open starts with lesson guard");
                globals.assert(slot[1], static_cast<uint8_t>(0),
                               "shipped battle_open guard saved byte");
                globals.assert(slot[2], static_cast<uint8_t>(1u << kFlagLesson),
                               "shipped battle_open guards flag_lesson mask");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped battle_open returns no request");
                globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(3),
                               "shipped battle_open queues its lesson pages");
                globals.assert(dialogText(0), static_cast<uint16_t>(17),
                               "shipped battle_open first lesson text");
                globals.assert(getFlagById(gameState, kFlagLesson), true,
                               "shipped battle_open records the lesson");
                dialogMenu.clear();
                vm.runGlobal(slot, EventFacts());
                globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                               "taught battle_open queues no lesson again");
                continue;
            }
            if (index == 7 || index == 8 || index == 9) {
                // Indices shifted by the appended Bay (27), Huskfield (28),
                // Dewcap (29), Market (30), Crystal (31) and Fossil (32)
                // cleared pages in trainer_win: draw_hit 33/34/35,
                // draw_miss 25, draw_full 36.
                const uint16_t head = index == 7 ? 33 : index == 8 ? 25 : 36;
                const uint8_t pages = index == 7 ? 3 : 1;
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::Say),
                               "shipped draw global starts with say");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped draw global returns no request");
                globals.assert(dialogMenu.dialogCount, pages,
                               "shipped draw global queues its pages");
                globals.assert(dialogText(0), head,
                               "shipped draw global head text");
                if (index == 7) {
                    globals.assert(dialogText(1), static_cast<uint16_t>(34),
                                   "shipped draw_hit walk text");
                    globals.assert(dialogText(2), static_cast<uint16_t>(35),
                                   "shipped draw_hit retained-lure text");
                }
                continue;
            }
            // moved and blocked are stop stubs until P13 authors them.
            globals.assert(slot[0],
                           static_cast<uint8_t>(EventOpcode::Stop),
                           "shipped global stub starts with stop");
            globals.assert(slot[1],
                           static_cast<uint8_t>(EventOpcode::End),
                           "shipped global stub body ends");
            assertRequest(globals, request, EventRequestKind::None, 0, 0, 0,
                          "shipped global stub returns no request");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                           "shipped global stub queues no dialogue");
            globals.assert(getFlagById(gameState, kFlagBetaComplete), false,
                           "shipped global stub sets no beta flag");
            globals.assert(getFlagById(gameState, kFlagGift), false,
                           "shipped global stub sets no caught flag");
        }
        // Synthetic trainer_win-shaped body: `if trainer 24 set
        // flag_beta_complete; if trainer 24 say {0};` (IfTrainer=18,
        // SetFlag=2, Say=1; the say skip is its 1-page length 4).
        {
            const uint8_t body[] = {18, 24, 3, 2, 0,
                                    static_cast<uint8_t>(1u << kFlagBetaComplete),
                                    18, 24, 4, 1, 1, 0, 0, 0};
            std::memcpy(slot, body, sizeof(body));
            EventFacts facts;
            facts.trainer = 24;
            resetState(To1D(11, 5));
            EventRequest request = vm.runGlobal(slot, facts);
            assertClaimed(globals, request,
                          "trainer_win (matching) fully consumed");
            globals.assert(getFlagById(gameState, kFlagBetaComplete), true,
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
            globals.assert(getFlagById(gameState, kFlagBetaComplete), false,
                           "other trainer: guarded set skipped");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                           "other trainer: guarded say skipped");
        }
        // Synthetic chosen-shaped body: `if flag_gift stop;
        // set flag_gift; say {0}; say {1};` (IfFlag=14, Stop=4).
        {
            const uint8_t body[] = {14, 0,
                                    static_cast<uint8_t>(1u << kFlagGift), 1, 4,
                                    2,  0,
                                    static_cast<uint8_t>(1u << kFlagGift),
                                    1,  1, 0, 0, 1, 1, 0, 1, 0};
            std::memset(slot, 0, sizeof(slot));
            std::memcpy(slot, body, sizeof(body));
            resetState(To1D(11, 5));
            const EventRequest request =
                vm.runGlobal(slot, EventFacts());
            assertClaimed(globals, request, "chosen path fully consumed");
            globals.assert(getFlagById(gameState, kFlagGift), true,
                           "chosen sets flag_gift");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(2),
                           "chosen queues two dialogues");
            globals.assert(dialogText(0), static_cast<uint16_t>(0),
                           "chosen text order first");
            globals.assert(dialogText(1), static_cast<uint16_t>(1),
                           "chosen text order second");
            // Second dispatch: if flag_gift stop; -- no repeat dialogue.
            dialogMenu.clear();
            vm.runGlobal(slot, EventFacts());
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                           "chosen repeats stop with no dialogue");
        }
        // Synthetic battle_open-shaped body: `say {0}; say {1}; stop;`
        // text-only, returning no request (P08 owns the battle boundary).
        {
            const uint8_t body[] = {1, 1, 0, 0, 1, 1, 0, 1, 4, 0};
            std::memset(slot, 0, sizeof(slot));
            std::memcpy(slot, body, sizeof(body));
            resetState(To1D(9, 2));
            const EventRequest request = vm.runGlobal(slot, EventFacts());
            assertClaimed(globals, request,
                          "battle_open path fully consumed");
            assertRequest(globals, request, EventRequestKind::None, 0, 0, 0,
                          "battle_open text returns no request");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(2),
                           "battle_open queues its two instructions");
            globals.assert(dialogText(0), static_cast<uint16_t>(0),
                           "battle_open text order first");
            globals.assert(dialogText(1), static_cast<uint16_t>(1),
                           "battle_open text order second");
            globals.assert(gameState.playerLocation, To1D(9, 2),
                           "battle_open leaves caller intact");
        }
        // Synthetic refused-shaped body: `if flag0 clear_lure; say {0};`
        // with flag0 clear the say runs and nothing clears; with flag0
        // set, clear_lure executes in dispatch (stub count) and the say
        // still queues. (IfFlag=14, ClearLure=9.)
        {
            const uint8_t body[] = {14, 0, 1, 1, 9, 1, 1, 0, 0, 0};
            std::memset(slot, 0, sizeof(slot));
            std::memcpy(slot, body, sizeof(body));
            resetState(To1D(11, 5));
            EventRequest request = vm.runGlobal(slot, EventFacts());
            assertClaimed(globals, request,
                          "refused (flag clear) fully consumed");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                           "refused flag-clear queues its text");
            globals.assert(dialogText(0), static_cast<uint16_t>(0),
                           "refused synthetic text 0");

            resetState(To1D(11, 5));
            stubClearLureCalls = 0;
            setFlagById(gameState, 0);
            request = vm.runGlobal(slot, EventFacts());
            assertRequest(globals, request, EventRequestKind::None, 0, 0, 0,
                          "guarded refused clear_lure handled");
            globals.assert(stubClearLureCalls, static_cast<uint8_t>(1),
                           "guarded refused clears the zone once");
            globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                           "guarded refused still queues its text");
        }
    }
    suite.addTest(globals);

    std::memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    runner.addTestSuite(suite);
}
