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

// Defined by the generated flags.hpp included in action_test.cpp.
extern uint16_t flag_wind_p2;
extern uint16_t flag_quest_start_00;
extern uint16_t flag_wind_p5;
extern uint16_t flag_wind_stamp;
extern uint16_t flag_signal_bell;
extern uint16_t flag_zzzzzzzzzzz_museum_fang;
extern uint16_t flag_windwatch_bram;
extern uint16_t flag_windwatch_paid;
extern uint16_t flag_zz_beacon, flag_zz_buoy;
extern uint8_t companionRequests;
extern bool companionAllowed;

namespace event_fixture_detail {

constexpr uint8_t kFlagBetaComplete = 0;
constexpr uint8_t kFlagGift = 1;
constexpr uint8_t kFlagLesson = 2;
constexpr uint8_t kFlagStarted = 3;
constexpr uint8_t kFlagShellstoneComplete = 4;
constexpr uint8_t kFlagHuskfieldComplete = 5;
constexpr uint8_t kFlagDewcapComplete = 6;
constexpr uint8_t kFlagMarketComplete = 7;
constexpr uint8_t kFlagCrystalComplete = 8;
constexpr uint8_t kFlagFossilComplete = 9;
constexpr uint16_t kGuide = To1D(81, 77);
constexpr uint16_t kDoorOut = To1D(75, 73);
constexpr uint16_t kDoorIn = To1D(19, 99);

inline void resetState(uint16_t location) {
    gameState = GameState();
    std::memset(saveState.flags, 0, sizeof(saveState.flags));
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

#include "club_trials_test.hpp"

inline void EventFixtureTest(TestRunner &runner) {
    using namespace event_fixture_detail;
    TestSuite suite("Event fixture VM (real compiler output)");

    Test shared("Shared stair faces keep stand priority");
    {
        constexpr uint8_t warp = static_cast<uint8_t>(EventOpcode::Warp);
        constexpr uint8_t end = static_cast<uint8_t>(EventOpcode::End);
        const uint8_t slot[128] = {
            1, 41, 1, 4, warp, 11, 1, end,
            1, 42, 1, 4, warp, 12, 2, end,
            3, 41, 1, 1, 16,
            3, 42, 1, 1, 13,
            2, 43, 1, 4, warp, 13, 3, end,
            0
        };
        ScriptVm vm = {};
        const auto use = [&](uint16_t here, uint16_t faced) {
            return vm.runLocal(slot, here, faced, EventFacts());
        };
        assertRequest(shared, use(To1D(42,1), To1D(41,1)), EventRequestKind::Warp,
                      12, 2, 0, "stand wins over an earlier stair's face");
        assertRequest(shared, use(To1D(41,2), To1D(41,1)), EventRequestKind::Warp,
                      11, 1, 0, "first face resolves to the first stand");
        assertRequest(shared, use(To1D(42,2), To1D(42,1)), EventRequestKind::Warp,
                      12, 2, 0, "second face resolves past the first stand");
        assertRequest(shared, use(To1D(43,2), To1D(43,1)), EventRequestKind::Warp,
                      13, 3, 0, "ordinary face after both references");
    }
    suite.addTest(shared);

    // All four guide approaches now share a single script chunk.
    Test guide("guide fixture: four approaches, both guard paths");
    {
        const uint16_t approaches[] = {To1D(80, 77), To1D(82, 77), To1D(81, 76),
                                       To1D(81, 78)};
        const uint16_t guideChunk = Chunk::chunkOfLocation(kGuide);
        ScriptVm vm = {};
        uint8_t slot[128];
        if (loadSlot(guide, guideChunk, slot)) {
            uint8_t before[128];
            std::memcpy(before, slot, sizeof(slot));
            for (uint16_t current : approaches) {
                resetState(current);
                const uint8_t beforeLures = item::inventoryCount(
                    player.inventory, item::ItemKind::Lure, 2);
                const EventRequest request =
                    vm.runLocal(slot, current, kGuide, EventFacts());
                assertClaimed(guide, request,
                              "guide path fully consumed by this packet");
                assertRequest(guide, request, EventRequestKind::Move, 1,
                              2, 0, "guide leads east after the gift");
                guide.assert(item::inventoryCount(player.inventory,
                                                  item::ItemKind::Lure, 2),
                             static_cast<uint8_t>(beforeLures + 1),
                             "the fresh guide grants exactly one lure");
                guide.assert(getFlagById(gameState, kFlagGift), true,
                             "the fresh guide sets the gift flag");
                guide.assert(dialogMenu.dialogCount, uint8_t(3), "loss, gift, directions");
                guide.assert(textString(dialogText(0)).find("The wreck took") == 0, true, "lost field notes");
                guide.assert(textString(dialogText(1)).find("Follow me east.") != std::string::npos, true, "escort direction");
                guide.assert(textString(dialogText(2)).find("Face the box: A.") != std::string::npos, true, "box controls");
                guide.assert(gameState.playerLocation, current,
                             "guide leaves caller location intact");

                // Repeat talk: the gift flag set by the first run selects
                // the repeat page and never duplicates the lure.
                dialogMenu.clear();
                const uint8_t afterLures = item::inventoryCount(
                    player.inventory, item::ItemKind::Lure, 2);
                const EventRequest repeat =
                    vm.runLocal(slot, current, kGuide, EventFacts());
                assertRequest(guide, repeat, EventRequestKind::None, 0, 0,
                              0, "repeat guide returns no request");
                guide.assert(item::inventoryCount(player.inventory,
                                                  item::ItemKind::Lure, 2),
                             afterLures, "repeat gift is prevented");
                guide.assert(dialogMenu.dialogCount,
                             static_cast<uint8_t>(1),
                             "repeat talk queues one page");
                guide.assert(textString(dialogText(0)).find("East house, north.") == 0, true,
                             "repeat points to the starter");
                dialogMenu.clear();
            }
            resetState(approaches[0]);
            setFlagById(gameState, kFlagStarted);
            vm.runLocal(slot, approaches[0], kGuide, EventFacts());
            guide.assert(dialogMenu.dialogCount, uint8_t(2), "collection goal after choosing");
            guide.assert(textString(dialogText(1)).find("Record 128 kinds!") != std::string::npos, true, "survey goal");
            dialogMenu.clear();
            setFlagById(gameState, kFlagFossilComplete);
            vm.runLocal(slot, approaches[0], kGuide, EventFacts());
            guide.assert(dialogMenu.dialogCount, uint8_t(2), "guide reflects on the island lights");
            guide.assert(textString(dialogText(1)).find("Show Gran Dot") == 0, true, "report still pending");
            dialogMenu.clear();
            extern uint16_t flag_zzzzzz_story_dot;
            setFlagById(gameState, flag_zzzzzz_story_dot);
            vm.runLocal(slot, approaches[0], kGuide, EventFacts());
            guide.assert(dialogMenu.dialogCount, uint8_t(2), "guide acknowledges archive");
            guide.assert(textString(dialogText(0)).find("I lost a book.") == 0, true, "shipwreck remembered");
            guide.assert(textString(dialogText(1)).find("a whole coast.") == 0, true, "report delivered");
            dialogMenu.clear();
            // Gift refusal: a full stack leaves the bag and flag unchanged,
            // queues the authored refusal page, and never marks the gift.
            resetState(approaches[0]);
            item::inventoryAdd(player.inventory, item::ItemKind::Lure, 2,
                               static_cast<uint8_t>(item::COUNT_MAX));
            const uint8_t fullBefore = item::inventoryCount(
                player.inventory, item::ItemKind::Lure, 2);
            const EventRequest refusedRequest =
                vm.runLocal(slot, approaches[0], kGuide, EventFacts());
            guide.assert(refusedRequest.kind ==
                             static_cast<uint8_t>(
                                 EventRequestKind::UnhandledEffect),
                         false, "refused gift consumes the body");
            guide.assert(item::inventoryCount(player.inventory,
                                              item::ItemKind::Lure, 2),
                         fullBefore, "refused gift adds nothing");
            guide.assert(getFlagById(gameState, kFlagGift), false,
                         "refused gift sets no gift flag");
            guide.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                         "refused gift queues one page");
            guide.assert(textString(dialogText(0)).find("Bag is full.") == 0, true,
                         "refused gift text");
            guide.assert(std::memcmp(before, slot, sizeof(slot)), 0,
                         "guide execution does not mutate the slot");
        }
        // Wrong-facing A and standing on the guide tile facing away: the
        // faced tile does not match, so no unrelated dialogue may queue.
        if (loadSlot(guide, guideChunk, slot)) {
            resetState(To1D(80, 77));
            EventRequest request =
                vm.runLocal(slot, To1D(80, 77), To1D(79, 77), EventFacts());
            assertRequest(guide, request, EventRequestKind::None, 0, 0, 0,
                          "wrong-facing A: no request");
            guide.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "wrong-facing A: no dialogue");
            resetState(kGuide);
            request = vm.runLocal(slot, kGuide, To1D(80, 77), EventFacts());
            assertRequest(guide, request, EventRequestKind::None, 0, 0, 0,
                          "standing on guide facing away: no request");
            guide.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "faced tile, not current tile, selects face records");
        }
    }
    suite.addTest(guide);

    Test doors("Starter buildings admit visitors before and after Trail");
    {
        ScriptVm vm = {};
        uint8_t slot[128];
        struct Building { uint8_t x, y, insideX; };
        for (const Building &door : {Building{75, 73, 19}, Building{83, 72, 35},
                                     Building{53, 74, 51}}) {
            const uint16_t outside = To1D(door.x, door.y);
            const uint16_t mat = To1D(door.insideX, 99);
            for (bool cleared : {false, true}) {
                for (bool stand : {false, true}) {
                    const uint16_t here = stand ? outside : To1D(door.x, door.y + 1);
                    resetState(here);
                    if (cleared) setFlagById(gameState, kFlagBetaComplete);
                    if (!loadSlot(doors, Chunk::chunkOfLocation(outside), slot)) break;
                    uint8_t before[128];
                    std::memcpy(before, slot, sizeof(slot));
                    // Gran Dot is another face record in the rest house door's chunk.
                    const uint16_t face = stand && door.insideX == 19 ? To1D(77,73) : outside;
                    const auto enter = vm.runLocal(slot, here, face, EventFacts());
                    assertClaimed(doors, enter, "door claims interaction");
                    assertRequest(doors, enter, EventRequestKind::Warp, door.insideX, 98, 0,
                                  "enter from the street");
                    doors.assert(dialogMenu.dialogCount, uint8_t(0), "door takes priority");
                    doors.assert(std::memcmp(before, slot, sizeof(slot)), 0, "slot stays intact");
                    if (!loadSlot(doors, Chunk::chunkOfLocation(mat), slot)) break;
                    const auto exit = vm.runLocal(slot, stand ? mat : To1D(door.insideX, 98),
                                                  mat, EventFacts());
                    assertRequest(doors, exit, EventRequestKind::Warp, door.x, door.y + 1, 0,
                                  "exit to the street");
                }
            }
        }
        for (uint8_t starter : {0, 3, 6}) {
            saveState.lastHealer = STARTER_HOME;
            for (const uint16_t healer : {To1D(17,97), To1D(18,9)}) {
                resetState(healer + 256);
                player = Player();
                player.party[0].id = starter;
                player.party[0].level = 3;
                player.party[0].hp = 12;
                setFlagById(gameState, kFlagGift);
                setFlagById(gameState, kFlagStarted);
                saveState.progress = {};
                for (bool afterWren : {false, true}) {
                    if (afterWren) {
                        const uint16_t wren = To1D(61, 73);
                        if (!loadSlot(doors, Chunk::chunkOfLocation(wren), slot)) break;
                        dialogMenu.clear();
                        const auto battle = vm.runLocal(slot, wren + 256, wren, EventFacts());
                        doors.assert(battle.kind, uint8_t(EventRequestKind::Train), "Wren encounter");
                        if (battle.kind != uint8_t(EventRequestKind::Train)) break;
                        progressBit(battle.a, true);
                    }
                    for (uint8_t hp : {0, 4}) {
                        player.creatureHPs[0] = hp;
                        if (!loadSlot(doors, Chunk::chunkOfLocation(healer), slot)) break;
                        dialogMenu.clear();
                        vm.runLocal(slot, healer + 256, healer, EventFacts());
                        doors.assert(player.creatureHPs[0], uint8_t(12), "restore starter at healer");
                        doors.assert(saveState.lastHealer, healer + 256,
                                     "rest records the safe approach tile");
                    }
                }
                saveState.progress = {};
            }
        }
        if (loadSlot(doors, Chunk::chunkOfLocation(kDoorIn), slot)) {
            for (bool stand : {false, true}) {
                const uint16_t here = stand ? kDoorIn : To1D(19, 98);
                resetState(here);
                const EventRequest request = vm.runLocal(
                    slot, here, stand ? To1D(19, 98) : kDoorIn, EventFacts());
                assertClaimed(doors, request, "exit mat claims the interaction");
                assertRequest(doors, request, EventRequestKind::Warp, 75, 74, 0,
                              "exit mat returns outside");
                doors.assert(gameState.playerLocation, here,
                             "return warp leaves caller intact");
            }
            resetState(kDoorOut);
            const EventRequest request = vm.runLocal(slot, kDoorOut, To1D(75, 74),
                                                     EventFacts());
            assertRequest(doors, request, EventRequestKind::None, 0, 0, 0,
                          "unrelated slot has no warp");
            doors.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "unrelated slot has no dialogue");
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

    Test visits("Neighborhood visits");
    struct Visit {
        uint8_t door, street, x, y, prop;
        uint16_t milestone;
    };
    const Visit homes[] = {
        {63, 73, 11, 177, 9, flag_signal_bell},
        {27, 73, 27, 177, 30, flag_signal_bell},
        {35, 26, 11, 193, 9, kFlagHuskfieldComplete},
        {81, 25, 27, 193, 30, kFlagDewcapComplete},
        {191, 109, 43, 193, 41, kFlagMarketComplete},
        {183, 147, 59, 193, 62, kFlagCrystalComplete},
        {121, 72, 83, 193, 81, kFlagFossilComplete},
    };
    for (const auto &home : homes) {
        ScriptVm vm = {};
        uint8_t slot[128];
        const auto x = home.x, y = home.y;
        const auto outside = To1D(home.door, home.street);
        const auto entrance = To1D(home.door, home.street-1);
        resetState(outside);
        if (!loadSlot(visits, Chunk::chunkOfLocation(entrance), slot)) break;
        auto enter = [&]() { return vm.runLocal(slot, outside, entrance, EventFacts()); };
        if (home.door == 63) {
            assertRequest(visits, enter(), EventRequestKind::None, 0, 0, 0, "Trail lock");
            setFlagById(gameState, kFlagBetaComplete);
            dialogMenu.clear();
        }
        assertRequest(visits, enter(), EventRequestKind::Warp, x, y, 0, "visit");
        if (!loadSlot(visits, Chunk::chunkOfLocation(To1D(x,y)), slot)) break;
        assertRequest(visits, vm.runLocal(slot, To1D(x,y), To1D(x,y+1), EventFacts()),
                      EventRequestKind::None, 0, 0, 0, "host leaves movement to player");
        visits.assert(dialogMenu.dialogCount > 0, true, "host gives a hint");
        dialogMenu.clear();
        assertRequest(visits, vm.runLocal(slot, To1D(x+2,y+1), To1D(x+2,y+2), EventFacts()),
                      EventRequestKind::Warp, home.door, home.street, 0, "return outside");
        if (!loadSlot(visits, Chunk::chunkOfLocation(To1D(x,y-3)), slot)) break;
        vm.runLocal(slot, To1D(home.prop,y-3), To1D(home.prop,y-2), EventFacts());
        visits.assert(dialogMenu.dialogCount > 0, true, "inspect a keepsake");
        auto story = [&]() {
            dialogMenu.clear();
            vm.runLocal(slot, To1D(x+2,y-3), To1D(x+2,y-4), EventFacts());
            return textString(dialogText(0));
        };
        const auto firstStory = story();
        setFlagById(gameState, home.milestone);
        visits.assert(!firstStory.empty() && firstStory != story(), true, "local news after milestone");
        auto talk = [&]() {
            dialogMenu.clear();
            vm.runLocal(slot, To1D(x-1,y-3), To1D(x-1,y-4), EventFacts());
        };
        auto &bag = player.inventory;
        for (auto &count : bag.lures) count = item::COUNT_MAX;
        talk();
        visits.assert(dialogMenu.dialogCount && textString(dialogText(dialogMenu.dialogCount-1)).find("Stack full") == 0,
                      true, "full stack can retry");
        item::inventoryClear(bag);
        talk();
        int total = 0;
        for (uint8_t id = 0; id < item::LURE_COUNT; ++id) {
            total += bag.lures[id];
            if (bag.lures[id]) visits.assert(id < 12 && item::lureTierOf(id) == 0, true, "basic lure");
        }
        visits.assert(total, 1, "one gift");
        auto before = bag;
        talk();
        visits.assert(std::memcmp(&before, &bag, sizeof(bag)), 0, "repeat visit");
    }
    // Keep one save across towns so accidentally shared gift flags fail here.
    resetState(kGuide);
    for (int pass = 0; pass < 2; ++pass) {
        for (const auto &home : homes) {
            ScriptVm vm = {};
            uint8_t slot[128];
            const auto gift = To1D(home.x-1,home.y-4);
            if (!loadSlot(visits, Chunk::chunkOfLocation(gift), slot)) break;
            dialogMenu.clear();
            vm.runLocal(slot, To1D(home.x-1,home.y-3), gift, EventFacts());
        }
        int total = 0;
        for (auto n : player.inventory.lures) total += n;
        visits.assert(total, 7, "one independent gift per town");
    }
    suite.addTest(visits);

    Test views("Seven town lookouts");
    for (const auto &home : homes) {
        const int x = home.x + 8, y = home.y;
        ScriptVm vm = {};
        uint8_t slot[128];
        resetState(To1D(x,y));
        if (!loadSlot(views, Chunk::chunkOfLocation(To1D(x,y+1)), slot)) break;
        assertRequest(views, vm.runLocal(slot, To1D(x,y), To1D(x,y+1), EventFacts()),
                      EventRequestKind::None, 0, 0, 0, "lookout dialogue leaves player in place");
        views.assert(dialogMenu.dialogCount > 0, true, "guide speaks");
        if (!loadSlot(views, Chunk::chunkOfLocation(To1D(x,y-4)), slot)) break;
        auto inspect = [&](int col) {
            dialogMenu.clear();
            vm.runLocal(slot, To1D(col,y-3), To1D(col,y-4), EventFacts());
            return dialogMenu.dialogCount ? textString(dialogText(0)) : std::string();
        };
        views.assert(inspect(x-2).find("Pip:") == 0, true, "signed sketch or Pip");
        const auto focus = inspect(x), local = inspect(x+2);
        views.assert(!focus.empty() && !local.empty(), true, "landmark and local story");
        setFlagById(gameState, home.milestone);
        if (home.door == 121) {
            views.assert(inspect(x) == focus, true, "winning alone does not find the fang");
            setFlagById(gameState, flag_zzzzzzzzzzz_museum_fang);
        }
        if (home.door == 63 || home.door == 191 || home.door == 121)
            views.assert(inspect(x) != focus, true, "landmark changes after discovery");
        if (home.door == 63 || home.door == 81)
            views.assert(inspect(x+2) != local, true, "local story changes");
        if (home.door == 63) {
            setFlagById(gameState, kFlagFossilComplete);
            views.assert(inspect(x-2).find("Home!") != std::string::npos, true, "Pip returns");
        }
    }
    suite.addTest(views);

    Test fieldStories("Lookout field stories");
    static constexpr struct {
        uint8_t x, y, lure, route, visitor, reward;
        const char *evidence, *name, *draw;
    } leads[] = {
        {35,178, 0, 4,86,13,"shell","EchoPearl","Pearl"},
        {19,194,12,28,64,14,"ant","Syrupip","Honeycomb"},
        {35,194,14,30,36,20,"bee","NectarBloom","Moonbloom"},
        {67,194,13,29,52,17,"rock","GeodeGuard","Quartz"},
    };
    const auto interact = [&](const auto &lead, bool clue) {
        const int y = lead.y - (clue ? 5 : 0);
        const auto here = To1D(lead.x, y + (clue ? 1 : -1));
        ScriptVm vm = {};
        uint8_t slot[128];
        if (!loadSlot(fieldStories, Chunk::chunkOfLocation(here), slot)) return std::string();
        dialogMenu.clear();
        assertRequest(fieldStories, vm.runLocal(slot, here, To1D(lead.x,y), EventFacts()),
                      EventRequestKind::None, 0, 0, 0, "explore on foot");
        std::string text;
        for (uint8_t i = 0; i < dialogMenu.dialogCount; ++i)
            text += textString(dialogText(i));
        return text;
    };
    resetState(kGuide);
    item::inventoryClear(player.inventory);
    for (const auto &lead : leads) {
        auto &count = player.inventory.lures[lead.lure];
        const auto prompt = interact(lead, false);
        fieldStories.assert(!prompt.empty() && prompt == interact(lead, false), true, "repeat lead");
        fieldStories.assert(interact(lead, true).find(lead.evidence) != std::string::npos, true, "find evidence");
        fieldStories.assert(count, uint8_t(0), "no early reward");
        count = item::COUNT_MAX;
        fieldStories.assert(interact(lead, false).find("Stack full") == 0, true, "can retry");
        count = 0;
        const auto priorCompanions = companionRequests;
        const auto result = interact(lead, false);
        fieldStories.assert(count, uint8_t(1), "correct lure");
        if (lead.x == 35 && lead.y == 178) {
            fieldStories.assert(result.find("One Bell lure") != std::string::npos, true, "guide names bag reward");
            fieldStories.assert(companionRequests, priorCompanions, "Bell is a lure, not a creature grant");
        }
        interact(lead, true);
        const auto hint = interact(lead, false);
        fieldStories.assert(count, uint8_t(1), "cannot farm");
        fieldStories.assert(result.size() > hint.size() && result.find(hint) != std::string::npos &&
                            hint.find(lead.name) != std::string::npos &&
                            hint.find(lead.draw, hint.find("DRAW")) != std::string::npos,
                            true, "route remains readable");
        std::ifstream routes("fxdata/generated/lureRoutes.bin", std::ios::binary);
        uint8_t row[5];
        routes.seekg(lead.route * 5);
        routes.read(reinterpret_cast<char *>(row), sizeof(row));
        fieldStories.assert(routes.good() && row[3] < 3 && row[row[3]] == lead.visitor &&
                            row[4] == lead.reward, true, "packed DRAW matches advice");
    }
    resetState(kGuide);
    item::inventoryClear(player.inventory);
    for (const auto &lead : leads) {
        interact(lead, true);
        interact(lead, false);
        fieldStories.assert(player.inventory.lures[lead.lure], uint8_t(1), "evidence first");
    }
    suite.addTest(fieldStories);

    // Every flag_beta_complete door/ferry gate and regional ferry requires its
    // captain flag, refuses with the authored text before that flag, and keeps
    // the caller location for World to apply the returned warp.
    Test gates("door, mill, house and ferry gates");
    {
        ScriptVm vm = {};
        uint8_t slot[128];
        struct Gate {
            uint8_t x, y, wx, wy, flag;
            const char *prefix;
        };
        const Gate betaGates[] = {
            {76, 82, 21, 74, kFlagBetaComplete, "Win on the Trail"},
        };
        for (const Gate &g : betaGates) {
            if (!loadSlot(gates, Chunk::chunkOfLocation(To1D(g.x, g.y)), slot))
                break;
            const uint16_t here = To1D(g.x, g.y);
            resetState(here);
            EventRequest request = vm.runLocal(slot, here, here, EventFacts());
            assertClaimed(gates, request, "beta gate claims the locked interaction");
            assertRequest(gates, request, EventRequestKind::None, 0, 0, 0,
                          "locked beta gate has no warp");
            gates.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                         "locked beta gate queues its requirement");
            gates.assert(textString(dialogText(0)).find(g.prefix) == 0, true,
                         "locked beta gate names the Trail");
            gates.assert(gameState.playerLocation, here,
                         "locked gate leaves caller location");
            dialogMenu.clear();
            setFlagById(gameState, g.flag);
            request = vm.runLocal(slot, here, here, EventFacts());
            assertClaimed(gates, request, "unlocked beta gate claims dispatch");
            assertRequest(gates, request, EventRequestKind::Warp, g.wx, g.wy,
                          0, "unlocked beta gate warp target");
            gates.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "unlocked beta gate queues no text");
            gates.assert(gameState.playerLocation, here,
                         "unlocked gate leaves warp application to World");
        }
        const Gate ferries[] = {
            {83, 80, 124, 37, kFlagMarketComplete, "Clear Market City"},
            {18, 76, 227, 157, kFlagCrystalComplete, "Clear the Cavern"},
            {52, 35, 113, 80, kFlagFossilComplete, "River to Fossil."},
            {37, 53, 99, 50, kFlagFossilComplete, "Crown Reef"},
            {139, 62, 74, 64, kFlagFossilComplete, "Windward Shoals"},
            {14, 138, 90, 74, kFlagFossilComplete, "Finish journey"},
            {116, 74, 114, 74, kFlagFossilComplete, "Bridge closed"},
        };
        for (const Gate &g : ferries) {
            if (!loadSlot(gates, Chunk::chunkOfLocation(To1D(g.x, g.y)), slot))
                break;
            const uint16_t here = To1D(g.x, g.y);
            resetState(here);
            EventRequest request = vm.runLocal(slot, here, here, EventFacts());
            assertClaimed(gates, request, "ferry gate claims locked interaction");
            assertRequest(gates, request, EventRequestKind::None, 0, 0, 0,
                          "locked ferry has no warp");
            gates.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                         "locked ferry queues its requirement");
            gates.assert(textString(dialogText(0)).find(g.prefix) == 0, true,
                         "locked ferry names its destination flag");
            dialogMenu.clear();
            setFlagById(gameState, g.flag);
            request = vm.runLocal(slot, here, here, EventFacts());
            assertClaimed(gates, request, "unlocked ferry claims dispatch");
            assertRequest(gates, request, EventRequestKind::Warp, g.wx, g.wy,
                          0, "unlocked ferry warp target");
            gates.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "unlocked ferry queues no text");
        }
        const Gate returns[] = {
            {19, 99, 75, 74, 0, ""},
            {35, 99, 83, 73, 0, ""},
            {51, 99, 53, 75, 0, ""},
            {124, 38, 83, 79, 0, ""},
            {227, 158, 18, 75, 0, ""},
            {112, 80, 52, 34, 0, ""},
            {99, 51, 37, 52, 0, ""},
            {74, 65, 139, 61, 0, ""},
            {114, 74, 116, 74, 0, ""},
            {89, 74, 13, 138, 0, ""},
            {9, 138, 86, 76, 0, ""},
            // Both tunnel routes land one step clear of their return pads.
            {94, 73, 100, 196, 0, ""}, {100, 197, 94, 74, 0, ""},
            {91, 56, 135, 194, 0, ""}, {135, 195, 91, 57, 0, ""},
            {106, 57, 149, 184, 0, ""}, {149, 185, 106, 58, 0, ""},
            {112, 73, 169, 195, 0, ""}, {169, 196, 112, 74, 0, ""},
        };
        for (const Gate &g : returns) {
            if (!loadSlot(gates, Chunk::chunkOfLocation(To1D(g.x, g.y)), slot))
                break;
            resetState(To1D(g.x, g.y));
            EventRequest request = vm.runLocal(slot, To1D(g.x, g.y),
                                               To1D(g.x, g.y), EventFacts());
            assertClaimed(gates, request, "return mat claims dispatch");
            assertRequest(gates, request, EventRequestKind::Warp, g.wx, g.wy, 0,
                          "return mat warp target");
            gates.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                         "return mat queues no text");
        }
    }
    suite.addTest(gates);

    Test counter("Bay fish counter directions");
    {
        ScriptVm vm = {};
        uint8_t slot[128];
        const auto sign = To1D(81, 97);
        resetState(To1D(81, 98));
        if (loadSlot(counter, Chunk::chunkOfLocation(sign), slot)) {
            assertRequest(counter, vm.runLocal(slot, To1D(81,98), sign, EventFacts()),
                          EventRequestKind::None, 0, 0, 0, "fish market offers directions");
            std::string text;
            for (uint8_t i = 0; i < dialogMenu.dialogCount; ++i) text += textString(dialogText(i));
            for (const char *hint : {"Market City", "arena wins", "Angler Kit", "west of Bram", "Sponge", "Pearl"})
                counter.assert(text.find(hint) != std::string::npos, true, hint);
        }
        const auto door = To1D(131,97);
        if (loadSlot(counter, Chunk::chunkOfLocation(door), slot))
            assertRequest(counter, vm.runLocal(slot, To1D(131,98), door, EventFacts()),
                          EventRequestKind::Shop, 0, 0, 0, "Market City opens shop zero");
    }
    suite.addTest(counter);

    Test spillway("Crystal lift and both orders of the spillway plates");
    {
        ScriptVm vm = {};
        uint8_t slot[128];
        auto stand = [&](uint8_t x, uint8_t y, const char *message, uint8_t wx = 0, uint8_t wy = 0) {
            const auto here = To1D(x, y);
            gameState.playerLocation = here;
            dialogMenu.clear();
            if (!loadSlot(spillway, Chunk::chunkOfLocation(here), slot)) return;
            const auto req = vm.runLocal(slot, here, here, EventFacts());
            assertRequest(spillway, req, wx ? EventRequestKind::Warp : EventRequestKind::None,
                          wx, wy, 0, "spillway destination");
            spillway.assert(dialogMenu.dialogCount, uint8_t(message ? 1 : 0), "chain feedback");
            if (message)
                spillway.assert(textString(dialogText(0)).find(message) == 0, true, message);
        };
        for (bool eastFirst : {false, true}) {
            resetState(To1D(152, 51));
            stand(152, 51, "Bolted inside");
            stand(148, 47, "No ladder here", 148, 46);
            stand(212, 156, "West chain tight", 212, 155);
            if (eastFirst) {
                stand(220, 154, "East chain loose");
                stand(212, 156, "West chain tight", 212, 155);
            }
            stand(203, 148, "West chain loose");
            stand(212, 156, nullptr);
            if (!eastFirst) {
                stand(212, 157, "East chain tight");
                stand(220, 154, "East chain loose");
            }
            stand(212, 157, nullptr, 228, 148);
            stand(243, 157, nullptr, 152, 52);
            stand(152, 51, nullptr, 243, 156);
            stand(148, 47, nullptr);
            stand(229, 154, nullptr, 211, 173);
            stand(211, 174, nullptr, 229, 153);
        }
    }
    suite.addTest(spillway);

    Test clubs("all seven club doors and exit mats");
    {
        ScriptVm vm = {};
        uint8_t slot[128];
        struct Club {
            uint8_t doorX, doorY, lobbyX;
        };
        const Club rooms[] = {
            {44, 73, 20}, {36, 80, 36}, {32, 25, 52}, {69, 29, 68},
            {220, 108, 84}, {235, 150, 100}, {117, 72, 116},
        };
        for (const Club &room : rooms) {
            const auto door = To1D(room.doorX, room.doorY);
            const auto outside = To1D(room.doorX, room.doorY + 1);
            const auto mat = To1D(room.lobbyX - 1, 11);
            const auto inside = To1D(room.lobbyX - 1, 10);
            for (bool stand : {false, true}) {
                resetState(stand ? door : outside);
                if (!loadSlot(clubs, Chunk::chunkOfLocation(gameState.playerLocation), slot)) break;
                auto request = vm.runLocal(slot, gameState.playerLocation,
                                           stand ? outside : door, EventFacts());
                assertRequest(clubs, request, EventRequestKind::Warp, room.lobbyX, 10, 0,
                              "enter opposite the trial stairs before victory");
                // Shellstone, Market and Fossil reserve script space for
                // the stair and examiner. Walk-out records are required.
                if (!stand && (room.lobbyX == 36 || room.lobbyX == 84 || room.lobbyX == 116)) continue;
                if (!loadSlot(clubs, Chunk::chunkOfLocation(mat), slot)) break;
                resetState(stand ? mat : inside);
                request = vm.runLocal(slot, gameState.playerLocation,
                                      stand ? inside : mat, EventFacts());
                assertRequest(clubs, request, EventRequestKind::Warp, room.doorX, room.doorY + 1, 0,
                              "exit beside the same door before victory");
                clubs.assert(dialogMenu.dialogCount, uint8_t(0), "exit queues no dialogue");
            }
        }
    }
    suite.addTest(clubs);
    clubTrialsTest(suite);

    Test wind("The long way west: report, delivery and Bay club stamp");
    {
        ScriptVm vm = {};
        const auto nellie = To1D(63, 78);
        const auto pella = To1D(29, 75);
        const auto clerk = To1D(38, 9);
        auto talk = [&](uint16_t target, const char *prefix, uint8_t pages, const char *detail = "") {
            dialogMenu.clear();
            const auto here = target == pella ? To1D(29, 74) :
                              target == nellie ? To1D(63, 79) : To1D(38, 10);
            gameState.playerLocation = here;
            uint8_t slot[128];
            if (!loadSlot(wind, Chunk::chunkOfLocation(here), slot)) return;
            const auto request = vm.runLocal(slot, here, target, EventFacts());
            assertRequest(wind, request, EventRequestKind::None, 0, 0, 0, prefix);
            wind.assert(dialogMenu.dialogCount, pages, prefix);
            const auto first = textString(dialogText(0));
            wind.assert(first.find(prefix) == 0 && first.find(detail) != std::string::npos,
                        true, prefix);
        };
        auto progress = [&](bool report, bool delivered, bool stamped) {
            wind.assert(getFlagById(gameState, flag_wind_p2), report, "Nellie gave report");
            wind.assert(getFlagById(gameState, flag_wind_p5), delivered, "Pella received report");
            wind.assert(getFlagById(gameState, flag_wind_stamp), stamped, "club awarded stamp");
        };

        resetState(To1D(63, 79));
        talk(nellie, "Scout Nellie here.", 2);
        talk(pella, "Get a partner at", 1);
        progress(false, false, false);
        setFlagById(gameState, kFlagStarted);
        talk(pella, "Ask Nellie by the", 1);
        talk(clerk, "Find Scout Nellie", 1);
        // Leave the counter, use the healer and return before accepting.
        gameState.playerLocation = To1D(34, 10);
        uint8_t baySlot[128];
        if (loadSlot(wind, Chunk::chunkOfLocation(gameState.playerLocation), baySlot)) {
            dialogMenu.clear();
            const auto rest = vm.runLocal(baySlot, gameState.playerLocation, To1D(34, 9), EventFacts());
            assertRequest(wind, rest, EventRequestKind::None, 0, 0, 0, "Bay healer");
            wind.assert(textString(dialogText(0)).find("Stamp at") != std::string::npos,
                        true, "examiner sign");
        }
        talk(clerk, "Find Scout Nellie", 1);
        progress(false, false, false);
        talk(nellie, "I am Scout Nellie.", 3);
        talk(nellie, "Find Pella at the", 2);
        talk(clerk, "Find Pella at the", 1);
        progress(true, false, false);
        talk(pella, "A west wind?", 4);
        talk(pella, "Stamp at club SE.", 3);
        progress(true, true, false);
        talk(clerk, "Bay route stamp!", 2, "See Keeper Bram");
        progress(true, true, true);
        talk(clerk, "Bay route stamp", 1, "already earned.");
        talk(pella, "Stamp at club SE.", 3);
        talk(nellie, "Pella got word?", 2);
        progress(true, true, true);

        // A first visit to the club must recognize an existing delivery.
        resetState(To1D(38, 10));
        setFlagById(gameState, kFlagStarted);
        setFlagById(gameState, flag_wind_p2);
        setFlagById(gameState, flag_wind_p5);
        talk(clerk, "Bay route stamp!", 2, "See Keeper Bram");
        progress(true, true, true);
        talk(clerk, "Bay route stamp", 1, "already earned.");
        progress(true, true, true);
    }
    suite.addTest(wind);

    Test islands("Six island voices: distinct visits and one club award");
    {
        extern uint16_t flag_witness_p20, flag_witness_p21, flag_witness_p22;
        extern uint16_t flag_witness_p23, flag_witness_p24, flag_witness_p25;
        extern uint16_t flag_witness_stamp;
        ScriptVm vm = {};
        struct Voice {
            uint16_t from, target, flag;
            const char *name, *hint;
        };
        const Voice locals[] = {
            {To1D(99, 58), To1D(99, 57), flag_witness_p20, "Birdwatcher Ivo", "Find Ivo"},
            {To1D(67, 65), To1D(67, 64), flag_witness_p21, "Diver Una", "Find Una"},
            {To1D(71, 45), To1D(71, 44), flag_witness_p22, "Eli", "Find Eli"},
            {To1D(102, 47), To1D(102, 46), flag_witness_p23, "Pia", "Find Pia"},
            {To1D(48, 48), To1D(48, 47), flag_witness_p24, "Rigger Moss", "Find Moss"},
            {To1D(120, 61), To1D(120, 60), flag_witness_p25, "Star reader Soli", "Find Soli"},
        };
        const auto desk = To1D(44, 76);
        const auto examiner = To1D(44, 77);
        auto talk = [&](uint16_t from, uint16_t target, const char *prefix) {
            dialogMenu.clear();
            gameState.playerLocation = from;
            uint8_t slot[128];
            if (!loadSlot(islands, Chunk::chunkOfLocation(from), slot)) return;
            const bool claimed = getFlagById(gameState, flag_witness_stamp);
            if (target == locals[2].target)
                prefix = getFlagById(gameState, flag_witness_p23) ? "Hedge keeper Eli" : "Eli here.";
            if (target == locals[3].target)
                prefix = getFlagById(gameState, flag_witness_p22) ? "Pia here." : "Carver Pia";
            const auto request = vm.runLocal(slot, from, target, EventFacts());
            assertRequest(islands, request, EventRequestKind::None, 0, 0, 0, "talk on face");
            islands.assert(dialogMenu.dialogCount, uint8_t(target == examiner && claimed ? 1 : 2), prefix);
            islands.assert(textString(dialogText(0)).find(prefix) != std::string::npos, true, prefix);
        };
        auto check = [&](uint8_t visited, bool awarded) {
            for (uint8_t i = 0; i < 6; ++i) {
                islands.assert(getFlagById(gameState, locals[i].flag),
                               bool(visited & (1 << i)), "credit each island once");
            }
            islands.assert(getFlagById(gameState, flag_witness_stamp), awarded, "club award on request");
        };

        // Leave each island out in turn. In the final run complete all visits
        // before ever speaking to the examiner.
        for (uint8_t run = 0; run <= 6; ++run) {
            resetState(desk);
            const uint8_t last = run % 6;
            uint8_t visited = 0;
            for (uint8_t step = 1; step < 6; ++step) {
                const uint8_t i = (last + step) % 6;
                const auto &local = locals[i];
                talk(local.from, local.target, local.name);
                visited |= 1 << i;
                check(visited, false);
                talk(local.from, local.target, local.name);
                check(visited, false);
            }
            if (run < 6) {
                talk(desk, examiner, locals[last].hint);
                check(visited, false);
            }
            talk(locals[last].from, locals[last].target, locals[last].name);
            check(0x3F, false);
            talk(desk, examiner, "Six tales for the");
            islands.assert(textString(dialogText(1)).find("Correspondent!") == 0, true, "award named");
            check(0x3F, true);
            talk(desk, examiner, "already earned.");
            check(0x3F, true);
        }
    }
    suite.addTest(islands);


    Test harbor("Harbor watch: deliver the report, ring the bell, claim one Tooth");
    {
        ScriptVm vm = {};
        const auto shore = To1D(19, 74);
        const auto bram = To1D(19, 73);
        constexpr uint8_t tooth = 18;
        constexpr auto lure = item::ItemKind::Lure;
        auto talk = [&](const char *prefix, uint8_t pages, bool met, bool paid, uint8_t count) {
            dialogMenu.clear();
            gameState.playerLocation = shore;
            uint8_t slot[128];
            if (!loadSlot(harbor, Chunk::chunkOfLocation(shore), slot)) return;
            const auto request = vm.runLocal(slot, shore, bram, EventFacts());
            assertRequest(harbor, request, EventRequestKind::None, 0, 0, 0, prefix);
            harbor.assert(dialogMenu.dialogCount, pages, prefix);
            harbor.assert(textString(dialogText(0)).find(prefix) == 0, true, prefix);
            harbor.assert(getFlagById(gameState, flag_windwatch_bram), met, "Bram introduced the Works");
            harbor.assert(getFlagById(gameState, flag_windwatch_paid), paid, "Tooth claimed");
            harbor.assert(getFlagById(gameState, flag_zz_beacon),
                          met && getFlagById(gameState, flag_signal_bell), "Beacon independent of Tooth");
            harbor.assert(item::inventoryCount(player.inventory, lure, tooth), count, "Tooth count");
        };

        auto offer = [&](const char *prefix, uint8_t requests, bool claimed) {
            dialogMenu.clear();
            const auto here = To1D(27, 76);
            gameState.playerLocation = here;
            uint8_t slot[128];
            if (!loadSlot(harbor, Chunk::chunkOfLocation(here), slot)) return;
            vm.runLocal(slot, here, To1D(27, 77), EventFacts());
            harbor.assert(dialogMenu.dialogCount, uint8_t(1), prefix);
            harbor.assert(textString(dialogText(0)).find(prefix) == 0, true, prefix);
            harbor.assert(companionRequests, requests, "store requests");
            harbor.assert(getFlagById(gameState, flag_zz_buoy), claimed, "single claim");
        };
        resetState(shore);
        companionRequests = 0;
        companionAllowed = false;
        offer("A drifting light!", 0, false);
        setFlagById(gameState, flag_wind_p2);
        talk("Keeper Bram here.", 2, false, false, 0);
        setFlagById(gameState, flag_wind_p5);
        talk("West wind. No star", 3, true, false, 0);
        talk("West wind. No star", 3, true, false, 0);
        const auto bell = To1D(23, 216);
        uint8_t slot[128];
        if (loadSlot(harbor, Chunk::chunkOfLocation(bell), slot)) {
            dialogMenu.clear();
            gameState.playerLocation = bell;
            vm.runLocal(slot, bell, bell, EventFacts());
            harbor.assert(getFlagById(gameState, flag_signal_bell), true, "rang the Signal Bell");
            item::inventoryAdd(player.inventory, lure, tooth, item::COUNT_MAX);
            talk("Crews safe! Take", 3, true, false, item::COUNT_MAX);
            offer("Make room", 1, false);
            companionAllowed = true;
            offer("Beacon offered!", 2, true);
            offer("BuoyBud followed", 2, true);
            item::inventoryTake(player.inventory, lure, tooth, 1);
            talk("Three crews home!", 3, true, true, item::COUNT_MAX);
            item::inventoryTake(player.inventory, lure, tooth, 1);
            talk("All crews safe.", 2, true, true, item::COUNT_MAX - 1);
            offer("BuoyBud followed", 2, true);
        }

        // A bell rung before meeting Bram counts after delivery, even without the stamp.
        resetState(shore);
        setFlagById(gameState, flag_signal_bell);
        talk("Keeper Bram here.", 2, false, false, 0);
        setFlagById(gameState, flag_wind_p5);
        talk("Three crews home!", 3, true, true, 1);
        talk("All crews safe.", 2, true, true, 1);
    }
    suite.addTest(harbor);
    Test desks("Club desks: missing clues, prior clears, explicit requests, one badge per trial");
    {
        extern uint16_t flag_zzz_visit_clinic, flag_zzz_visit_wheel, flag_zzz_visit_herbs;
        extern uint16_t flag_zzz_visit_clinic_best, flag_zzz_visit_wheel_best, flag_zzz_visit_herbs_best;
        extern uint16_t flag_zzz_won_clinic, flag_zzz_won_wheel, flag_zzz_won_herbs, flag_zzz_won_medic;
        extern uint16_t flag_zzz_tools_hook;
        const uint16_t evidence[] = {flag_zzz_visit_clinic, flag_zzz_visit_wheel, flag_zzz_visit_herbs};
        const uint16_t best[] = {flag_zzz_visit_clinic_best, flag_zzz_visit_wheel_best, flag_zzz_visit_herbs_best};
        const uint16_t awards[] = {flag_zzz_won_clinic, flag_zzz_won_wheel, flag_zzz_won_herbs};
        const uint8_t branches[] = {22, 54, 70};
        const char *names[] = {"Swift Steps", "Millwright", "Green Thumb"};
        const char *localHints[] = {"Meadow clinic.", "River Forks mill.", "High Woods hut."};
        const char *missing[] = {"Try Meadow clinic.", "River Forks mill.", "Hut in High Woods."};
        ScriptVm vm = {};
        auto inspect = [&](uint8_t x, const char *expected, bool faced = true) {
            const auto here = To1D(x, 10);
            gameState.playerLocation = here;
            dialogMenu.clear();
            uint8_t slot[128];
            if (!loadSlot(desks, Chunk::chunkOfLocation(here), slot)) return;
            auto r = vm.runLocal(slot, here, faced ? To1D(x,9) : here, EventFacts());
            assertRequest(desks, r, EventRequestKind::None, 0, 0, 0, "examiner dialogue");
            if (!faced) {
                desks.assert(dialogMenu.dialogCount, uint8_t(0), "walking past is silent");
            } else {
                desks.assert(dialogMenu.dialogCount > 0, true, expected);
                if (dialogMenu.dialogCount)
                    desks.assert(textString(dialogText(0)).find(expected) != std::string::npos,
                                 true, expected);
            }
        };
        for (uint8_t mask = 0; mask < 8; ++mask) {
            resetState(To1D(86,10));
            for (uint8_t i = 0; i < 3; ++i)
                if (mask & (1 << i)) setFlagById(gameState, evidence[i]);
            inspect(86, "", false);
            desks.assert(getFlagById(gameState, flag_zzz_won_medic), false, "no automatic award");
            if (mask < 7) {
                inspect(86, missing[!(mask & 1) ? 0 : !(mask & 2) ? 1 : 2]);
                desks.assert(getFlagById(gameState, flag_zzz_won_medic), false, "missing a room");
                for (uint8_t i = 0; i < 3; ++i) setFlagById(gameState, evidence[i]);
            }
            for (uint8_t i = 0; i < 3; ++i) {
                inspect(branches[i], localHints[i]);
                desks.assert(getFlagById(gameState, awards[i]), false, "clear alone is not a perfect run");
            }
            inspect(86, "Badge awarded!");
            desks.assert(getFlagById(gameState, flag_zzz_won_medic), true, "three clears in any order");
            inspect(86, "already earned.");
            for (uint8_t i = 0; i < 3; ++i) setFlagById(gameState, best[i]);
            for (uint8_t i = 0; i < 3; ++i) {
                inspect(branches[i], "", false);
                desks.assert(getFlagById(gameState, awards[i]), false, "other desks do not award");
                inspect(branches[i], names[i]);
                desks.assert(getFlagById(gameState, awards[i]), true, "prior perfect trial credited");
                inspect(branches[i], "already earned.");
            }
        }
        resetState(To1D(102,10));
        inspect(118, "Wreck Cove");
        setFlagById(gameState, flag_zzz_tools_hook);
        inspect(118, "Orchard inlet.");
    }
    suite.addTest(desks);

    Test gear("Field tools: Kit, Seed Bank, Salvage Hold and all 11 gate checks");
    {
        extern uint16_t flag_zzz_tools_brush, flag_zzz_tools_hook, flag_zzz_tools_rod;
        ScriptVm vm = {};
        uint8_t slot[128];
        auto local = [&](uint16_t from, uint16_t at, const char *text = nullptr,
                         uint16_t warp = 0) {
            const char *label = text ? text : "tool puzzle movement";
            gameState.playerLocation = from;
            dialogMenu.clear();
            if (!loadSlot(gear, Chunk::chunkOfLocation(from), slot)) return;
            const auto r = vm.runLocal(slot, from, at, EventFacts());
            assertRequest(gear, r, warp ? EventRequestKind::Warp : EventRequestKind::None,
                          warp & 255, warp >> 8, 0, label);
            if (text) {
                const uint8_t page = at == To1D(57,133) && !getFlagById(gameState, flag_zzz_tools_brush) ? 2 : 0;
                gear.assert(dialogMenu.dialogCount > page && textString(dialogText(page)).find(text) == 0, true, label);
            }
            else gear.assert(dialogMenu.dialogCount, uint8_t(0), label);
        };
        const uint8_t sites[][2] = {{17,73},{26,81},{125,78},{118,76},{68,70},
            {23,58},{53,17},{154,36},{148,32},{218,165},{19,48}};
        auto field = [&](uint8_t id, const char *refusal = nullptr) {
            const auto target = To1D(sites[id][0], sites[id][1]);
            const auto here = uint16_t(target + 256);
            if (refusal) { local(here, target, refusal); return; }
            gameState.playerLocation = here;
            dialogMenu.clear();
            if (!loadSlot(gear, Chunk::chunkOfLocation(here), slot)) return;
            assertRequest(gear, vm.runLocal(slot, here, target, EventFacts()),
                          EventRequestKind::Field, id, 0, 0, "tool grants field access");
            gear.assert(dialogMenu.dialogCount, uint8_t(0), "field starts without dialogue");
        };
        auto chest = [&](uint16_t here, uint16_t target, uint8_t itemId, uint16_t flag,
                         const char *full, const char *success) {
            const auto kind = item::ItemKind::Lure;
            item::inventoryAdd(player.inventory, kind, itemId, item::COUNT_MAX);
            local(here, target, full);
            gear.assert(getFlagById(gameState, flag), false, "full bag leaves the chest available");
            item::inventoryTake(player.inventory, kind, itemId, 1);
            local(here, target, itemId == 19 ? "Root Runner!" : success);
            if (itemId == 19) gear.assert(dialogMenu.dialogCount == 5 &&
                textString(dialogText(2)).find(success) == 0, true, "Brush follows the trial receipt");
            gear.assert(getFlagById(gameState, flag), true, "tool collected");
            gear.assert(item::inventoryCount(player.inventory, kind, itemId),
                        item::COUNT_MAX, "lure collected");
            item::inventoryTake(player.inventory, kind, itemId, 1);
            local(here, target, itemId == 19 ? "Root Runner!" : "Chest empty.");
            gear.assert(item::inventoryCount(player.inventory, kind, itemId),
                        uint8_t(item::COUNT_MAX - 1), "no duplicate lure");
        };
        resetState(To1D(29,82));
        for (uint8_t i = 0; i < 11; ++i)
            field(i, i < 4 ? (i % 2 ? "Find the Brush" : "Win a Rod") :
                             (i % 2 ? "Brush chest in" : "Angler Kit has a"));
        if (loadSlot(gear, Chunk::GLOBAL_SCRIPT_SLOT_BASE + 3, slot)) {
            EventFacts facts;
            facts.trainer = 88;
            vm.runGlobal(slot, facts);
            gear.assert(getFlagById(gameState, flag_zzz_tools_rod), false, "Bay captain cannot give Rod");
            dialogMenu.clear();
            facts.trainer = 0;
            vm.runGlobal(slot, facts);
            gear.assert(getFlagById(gameState, flag_zzz_tools_rod), true, "Kit awards Rod on victory");
            gear.assert(textString(dialogText(0)).find("You won the Rod!") == 0, true, "Kit explains fishing");
        }
        for (uint8_t i = 0; i < 10; i += 2) field(i);
        field(10, "Hook chest in");
        auto gate = [&](uint8_t x, uint8_t y, uint16_t bounce = 0) {
            local(To1D(x,y), To1D(x,y), nullptr, bounce);
        };
        local(To1D(151,35), To1D(151,34), nullptr, To1D(50,136));
        gate(52,134,To1D(51,134));
        local(To1D(50,135),To1D(50,134),"Circle open.");
        gate(52,134);
        gate(54,135,To1D(54,134));
        local(To1D(53,134),To1D(53,133),"Triangle open.");
        gate(54,135);
        gate(56,134,To1D(56,135));
        local(To1D(56,136),To1D(56,137),"Circle open.");
        gate(56,134);
        chest(To1D(56,133), To1D(57,133), 19, flag_zzz_tools_brush, "Stack full.", "Fossil Brush!");
        gate(50,137,To1D(151,35));
        gate(151,34,To1D(50,136));
        gate(52,134,To1D(51,134));
        for (uint8_t i = 1; i < 10; i += 2) field(i);
        gate(54,41,To1D(65,136));
        local(To1D(70,136), To1D(70,135), "West crate first.");
        local(To1D(72,134), To1D(72,133), "Pull west then");
        local(To1D(66,136), To1D(66,135), "Gangway down.");
        gate(65,137,To1D(54,42));
        local(To1D(54,42), To1D(54,41), nullptr, To1D(65,136));
        local(To1D(70,136), To1D(70,135), "West crate first.");
        local(To1D(66,136), To1D(66,135), "Gangway down.");
        local(To1D(70,136), To1D(70,135), "East up. Get loot!");
        chest(To1D(72,134), To1D(72,133), 21, flag_zzz_tools_hook, "Scale stack full.", "Hook and Scale!");
        gate(65,137,To1D(54,42));
        field(10);
    }
    suite.addTest(gear);


    Test shoot("A new shoot: report the Heartseed bloom for one Quartz");
    {
        extern uint16_t flag_heartseed;
        extern uint16_t flag_woods_seed;
        ScriptVm vm = {};
        const auto path = To1D(76, 32);
        const auto lin = To1D(76, 31);
        constexpr uint8_t quartz = 17;
        constexpr auto lure = item::ItemKind::Lure;
        auto talk = [&](const char *prefix, uint8_t pages, bool paid, uint8_t count) {
            dialogMenu.clear();
            gameState.playerLocation = path;
            uint8_t slot[128];
            if (!loadSlot(shoot, Chunk::chunkOfLocation(path), slot)) return;
            const auto request = vm.runLocal(slot, path, lin, EventFacts());
            assertRequest(shoot, request, EventRequestKind::None, 0, 0, 0, prefix);
            shoot.assert(dialogMenu.dialogCount, pages, prefix);
            shoot.assert(textString(dialogText(0)).find(prefix) == 0, true, prefix);
            shoot.assert(getFlagById(gameState, flag_woods_seed), paid, "Quartz claimed");
            shoot.assert(item::inventoryCount(player.inventory, lure, quartz), count, "Quartz count");
        };

        resetState(path);
        talk("I am Lin.", 3, false, 0);
        const auto bloom = To1D(71, 215);
        uint8_t slot[128];
        if (loadSlot(shoot, Chunk::chunkOfLocation(bloom), slot)) {
            dialogMenu.clear();
            gameState.playerLocation = bloom;
            vm.runLocal(slot, bloom, bloom, EventFacts());
            shoot.assert(getFlagById(gameState, flag_heartseed), true, "Heartseed bloomed");
            item::inventoryAdd(player.inventory, lure, quartz, item::COUNT_MAX);
            talk("Quartz stack full.", 1, false, item::COUNT_MAX);
            item::inventoryTake(player.inventory, lure, quartz, 1);
            talk("My leaf unfurled!", 2, true, item::COUNT_MAX);
            item::inventoryTake(player.inventory, lure, quartz, 1);
            talk("I kept this leaf.", 2, true, item::COUNT_MAX - 1);
        }

        resetState(path);
        setFlagById(gameState, flag_heartseed);
        talk("My leaf unfurled!", 2, true, 1);
        talk("I kept this leaf.", 2, true, 1);
    }
    suite.addTest(shoot);


    Test objectives("dungeon objectives unlock the three captains");
    {
        ScriptVm vm = {};
        uint8_t slot[128];
        struct Objective {
            uint8_t x, y, exitX, exitY, bossX, bossY, trainer, flag;
            const char *problem, *hint, *result, *aftermath;
        };
        const Objective goals[] = {
            {23, 216, 68, 98, 191, 34, 88, 20, // shellstone dense row
             "Three boats lost", "Ring the bell", "Three horns reply", "made it home"},
            {71, 215, 79, 25, 191, 66, 15, 21, // dewcap dense row
             "no leaves grew", "inside the stump", "Take a fresh leaf.", "have leaves again"},
            {111, 165, 127, 71, 219, 50, 31, 10, // grotto dense row
             "star chart", "Align the Orrery", "Six islands glow", "Fay is west."},
        };
        for (const auto &g : goals) {
            const auto boss = To1D(g.bossX, g.bossY);
            const auto stance = To1D(g.bossX, g.bossY + 1);
            const auto goal = To1D(g.x, g.y);
            resetState(stance);
            if (!loadSlot(objectives, Chunk::chunkOfLocation(stance), slot)) break;
            auto request = vm.runLocal(slot, stance, boss, EventFacts());
            assertRequest(objectives, request, EventRequestKind::None, 0, 0, 0,
                          "captain refuses before dungeon completion");
            objectives.assert(dialogMenu.dialogCount, uint8_t(2), "captain explains the problem and task");
            objectives.assert(textString(dialogText(0)).find(g.problem) != std::string::npos,
                              true, "first page explains the stakes");
            objectives.assert(textString(dialogText(1)).find(g.hint) != std::string::npos,
                              true, "second page gives a concrete clue");
            dialogMenu.clear();
            if (!loadSlot(objectives, Chunk::chunkOfLocation(goal), slot)) break;
            request = vm.runLocal(slot, goal, goal, EventFacts());
            assertRequest(objectives, request, EventRequestKind::Warp, g.exitX, g.exitY, 0,
                          "objective returns to the entrance");
            objectives.assert(getFlagById(gameState, g.flag), true, "objective recorded");
            objectives.assert(dialogMenu.dialogCount, uint8_t(g.x == 71 ? 2 : 3), "objective payoff and next step");
            objectives.assert(textString(dialogText(0)).find(g.result) != std::string::npos,
                              true, "objective resolves the local problem");
            dialogMenu.clear();
            if (!loadSlot(objectives, Chunk::chunkOfLocation(stance), slot)) break;
            request = vm.runLocal(slot, stance, boss, EventFacts());
            assertRequest(objectives, request, EventRequestKind::Train, g.trainer, 0, 0,
                          "captain accepts after dungeon completion");
            objectives.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1), "captain challenge after dungeon");
            if (!loadSlot(objectives, Chunk::GLOBAL_SCRIPT_SLOT_BASE + 3, slot)) break;
            EventFacts win;
            win.trainer = g.trainer;
            vm.runGlobal(slot, win);
            dialogMenu.clear();
            if (!loadSlot(objectives, Chunk::chunkOfLocation(stance), slot)) break;
            request = vm.runLocal(slot, stance, boss, EventFacts());
            assertRequest(objectives, request, EventRequestKind::None, 0, 0, 0,
                          "returning to a cleared captain cannot start another fight");
            objectives.assert(dialogMenu.dialogCount, uint8_t(1), "one repeat page");
            objectives.assert(textString(dialogText(0)).find(g.aftermath) != std::string::npos,
                              true, "captain reports what changed");
        }
    }
    suite.addTest(objectives);

    // Exercise the real starter box and Trail captain before and after unlock.
    Test terminals("real terminal records: picker and train requests");
    {
        ScriptVm vm = {};
        uint8_t slot[128];
        if (loadSlot(terminals, Chunk::chunkOfLocation(To1D(35, 97)), slot)) {
            resetState(To1D(35, 98));
            EventRequest request =
                vm.runLocal(slot, To1D(35, 98), To1D(35, 97), EventFacts());
            assertRequest(terminals, request, EventRequestKind::None, 0, 0,
                          0, "box without gift points at the guide");
            terminals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                             "box without gift queues the guide hint");
            terminals.assert(textString(dialogText(0)).find("See the guide") == 0, true,
                             "box without gift text");
            resetState(To1D(35, 98));
            setFlagById(gameState, kFlagGift);
            request = vm.runLocal(slot, To1D(35, 98), To1D(35, 97), EventFacts());
            assertClaimed(terminals, request,
                          "box starter picker consumed as typed request");
            assertRequest(terminals, request,
                          EventRequestKind::PickerStarter, 0, 0, 0,
                          "gifted box returns the starter picker request");
            terminals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                             "picker queues no dialogue");
            terminals.assert(gameState.playerLocation, To1D(35, 98),
                             "picker leaves caller intact");
            resetState(To1D(35, 98));
            setFlagById(gameState, kFlagGift);
            setFlagById(gameState, kFlagStarted);
            request = vm.runLocal(slot, To1D(35, 98), To1D(35, 97), EventFacts());
            assertRequest(terminals, request, EventRequestKind::None, 0, 0, 0, "starter box is spent");
            terminals.assert(dialogMenu.dialogCount, uint8_t(2), "spent box points to the west route");
        }
        if (loadSlot(terminals, Chunk::chunkOfLocation(To1D(68, 76)), slot)) {
            resetState(To1D(68, 76));
            setFlagById(gameState, kFlagStarted);
            const auto request = vm.runLocal(slot, To1D(68, 76), To1D(68, 75), EventFacts());
            assertRequest(terminals, request,
                          EventRequestKind::Station, 0,
                          0, 0, "started box returns the station 0 request");
        }
        constexpr auto trailCaptain = To1D(191, 18);
        constexpr auto approach = To1D(191, 19);
        if (loadSlot(terminals, Chunk::chunkOfLocation(approach), slot)) {
            resetState(approach);
            setFlagById(gameState, kFlagGift);
            setFlagById(gameState, kFlagStarted);
            EventRequest request =
                vm.runLocal(slot, approach, trailCaptain, EventFacts());
            assertClaimed(terminals, request,
                          "boss train consumed as typed request");
            assertRequest(terminals, request, EventRequestKind::Train, 92,
                          0, 0, "boss face returns train 92 when incomplete");
            terminals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                             "incomplete boss queues its challenge");

            resetState(approach);
            setFlagById(gameState, kFlagGift);
            setFlagById(gameState, kFlagStarted);
            setFlagById(gameState, kFlagBetaComplete);
            request = vm.runLocal(slot, approach, trailCaptain,
                                  EventFacts());
            assertRequest(terminals, request, EventRequestKind::None, 0, 0,
                          0, "complete boss stops before train");
            terminals.assert(dialogMenu.dialogCount,
                             static_cast<uint8_t>(1),
                             "complete boss queues its text");
            terminals.assert(textString(dialogText(0)).find("Bridge west") == 0, true,
                             "complete boss text");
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
        // Run all twelve global event slots from the shipping image.
        for (uint8_t index = 0; index < 12; ++index) {
            if (!loadSlot(globals, Chunk::GLOBAL_SCRIPT_SLOT_BASE + index,
                          slot))
                break;
            resetState(To1D(78, 76));
            if (index == 2) {
                resetState(To1D(20, 10)); // warp leaves the VM intact
                const uint16_t checkpoints[] = {STARTER_HOME, To1D(17,98), To1D(18,10)};
                for (const auto checkpoint : checkpoints) {
                    saveState.lastHealer = checkpoint;
                    for (int loss = 0; loss < 2; ++loss) {
                        dialogMenu.clear();
                        assertRequest(globals, vm.runGlobal(slot, EventFacts()),
                                      EventRequestKind::Warp, checkpoint & 255, checkpoint >> 8,
                                      0, "repeat defeat uses the latest rest");
                        globals.assert(saveState.lastHealer, checkpoint, "recovery heal preserves checkpoint");
                    }
                }
                dialogMenu.clear();
            }
            EventFacts unrelated;
            unrelated.trainer = 255;
            const EventRequest request = vm.runGlobal(slot, unrelated);
            if (index == 0) {
                globals.assert(slot[0], static_cast<uint8_t>(EventOpcode::SetFlag), "start discovers first quest");
                globals.assert(getFlagById(gameState, flag_quest_start_00), true, "first quest discovered");
                globals.assert(slot[3], static_cast<uint8_t>(EventOpcode::Say),
                               "start gives the guide hint");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped start returns no request");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "shipped start queues its cue");
                globals.assert(textString(dialogText(0)).find("Shipwreck at dawn.") == 0, true,
                               "shipped start cue text");
                continue;
            }
            if (index == 1) {
                globals.assert(slot[0], static_cast<uint8_t>(EventOpcode::Xp),
                               "shipped wild_win grants XP");
                globals.assert(slot[1], static_cast<uint8_t>(0),
                               "shipped wild_win ends without item grants");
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
                // Defeat heals and queues recovery before returning a warp. The heal applies
                // in-dispatch, the VM returns the resolved warp and
                // never moves the player itself.
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::Heal),
                               "shipped defeat global starts with heal");
                assertRequest(globals, request, EventRequestKind::Warp, 18, 10,
                              0, "shipped defeat returns warp to the last healer");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(1),
                               "shipped defeat queues its recovery message");
                globals.assert(textString(dialogText(0)).find("Party recovered") == 0, true,
                               "shipped defeat recovery text");
                globals.assert(gameState.playerLocation, To1D(20, 10),
                               "defeat warp is the caller's to apply");
                globals.assert(getFlagById(gameState, kFlagBetaComplete), false,
                               "shipped defeat sets no beta flag");
                globals.assert(getFlagById(gameState, kFlagGift), false,
                               "shipped defeat sets no caught flag");
                continue;
            }
            if (index == 3) {
                // trainer_win: if trainer 92 set flag_beta_complete;
                // if trainer 92 say {16}; The loop ran it with default
                // facts (trainer row 0): both guards skip, nothing
                // queues. Rerun with the boss row fact: flag sets and
                // the ending say queues.
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::IfTrainer),
                               "shipped trainer_win starts with trainer guard");
                globals.assert(slot[1], static_cast<uint8_t>(92),
                               "shipped trainer_win guards the boss row");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped trainer_win ungated returns none");
                globals.assert(getFlagById(gameState, kFlagBetaComplete), false,
                               "other trainer: guarded set skipped");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(0),
                               "other trainer: guarded say skipped");
                EventFacts bossFacts;
                bossFacts.trainer = 92;
                const EventRequest bossRequest = vm.runGlobal(slot, bossFacts);
                assertRequest(globals, bossRequest, EventRequestKind::None, 0,
                              0, 0, "shipped trainer_win returns no request");
                globals.assert(getFlagById(gameState, kFlagBetaComplete), true,
                               "boss trainer_win sets flag_beta_complete");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(3),
                               "boss trainer_win queues the ending");
                globals.assert(
                    textString(dialogText(0)).compare(0, 13, "Trail cleared"),
                    0, "boss trainer_win ending text");
                dialogMenu.clear();
                EventFacts bayFacts;
                bayFacts.trainer = 88;
                EventRequest bayRequest = vm.runGlobal(slot, bayFacts);
                assertRequest(globals, bayRequest, EventRequestKind::None, 0,
                              0, 0, "Bay trainer_win returns none");
                globals.assert(getFlagById(gameState, kFlagShellstoneComplete),
                               true, "Bay trainer_win sets shellstone flag");
                globals.assert(getFlagById(gameState, kFlagHuskfieldComplete),
                               false, "Bay trainer_win keeps huskfield clear");
                globals.assert(textString(dialogText(0)).compare(0, 17,
                                                                 "North to orchards") == 0,
                               true, "Bay trainer_win directions text");
                dialogMenu.clear();
                EventFacts huskFacts;
                huskFacts.trainer = 38;
                EventRequest huskRequest = vm.runGlobal(slot, huskFacts);
                assertRequest(globals, huskRequest, EventRequestKind::None, 0,
                              0, 0, "Huskfield trainer_win returns none");
                globals.assert(getFlagById(gameState, kFlagHuskfieldComplete),
                               true, "Huskfield trainer_win sets huskfield flag");
                globals.assert(getFlagById(gameState, kFlagDewcapComplete),
                               false, "Huskfield trainer_win keeps dewcap clear");
                globals.assert(
                    textString(dialogText(0)).find("East to the river") != std::string::npos,
                    true, "Huskfield trainer_win directions text");
                dialogMenu.clear();
                EventFacts dewFacts;
                dewFacts.trainer = 15;
                EventRequest dewRequest = vm.runGlobal(slot, dewFacts);
                assertRequest(globals, dewRequest, EventRequestKind::None, 0,
                              0, 0, "Dewcap trainer_win returns none");
                globals.assert(getFlagById(gameState, kFlagDewcapComplete), true,
                               "Dewcap trainer_win sets dewcap flag");
                globals.assert(getFlagById(gameState, kFlagMarketComplete),
                               false, "Dewcap trainer_win keeps market clear");
                globals.assert(
                    textString(dialogText(0)).compare(0, 18, "East to High Woods") == 0,
                    true, "Dewcap trainer_win directions text");
                // Market fixture: trainer 49 sets flag_market_complete and
                // queues the Market directions page without touching
                // the earlier captain outcomes.
                dialogMenu.clear();
                EventFacts marketFacts;
                marketFacts.trainer = 49;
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
                               "market trainer_win queues Market directions");
                globals.assert(
                    textString(dialogText(0)).compare(0, 18, "East to the hollow"),
                    0, "market trainer_win text resolves");
                // Crystal: trainer 10 sets flag_crystal_complete and
                // queues the Cavern directions page without touching
                // the earlier captain outcomes.
                dialogMenu.clear();
                EventFacts crystalFacts;
                crystalFacts.trainer = 10;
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
                               "crystal trainer_win queues Cavern directions");
                globals.assert(
                    textString(dialogText(0)).compare(0, 16, "South to the sea"),
                    0, "crystal trainer_win text resolves");
                // Fossil: trainer 31 sets flag_fossil_complete and queues the
                // Grotto ending page without touching earlier flags.
                dialogMenu.clear();
                EventFacts fossilFacts;
                fossilFacts.trainer = 31;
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
                               static_cast<uint8_t>(3),
                               "fossil trainer_win queues Grotto ending");
                globals.assert(textString(dialogText(1)).find("Ships find home.") == 0,
                               true, "island lights guide ships home");
                globals.assert(
                    textString(dialogText(0)).compare(0, 16, "Journey complete"),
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
                               "shipped chosen checks Trail victory first");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped chosen returns no request");
                globals.assert(getFlagById(gameState, kFlagStarted), true,
                               "shipped chosen sets flag_started");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(2),
                               "shipped chosen queues its two prompts");
                globals.assert(textString(dialogText(0)).find("First friend!") == 0, true,
                               "shipped chosen first prompt text");
                globals.assert(textString(dialogText(1)).find("West by the pond.") == 0, true,
                               "shipped chosen second prompt text");
                dialogMenu.clear();
                const EventRequest later = vm.runGlobal(slot, EventFacts());
                assertRequest(globals, later, EventRequestKind::None, 0, 0,
                              0, "later chosen returns no request");
                globals.assert(dialogMenu.dialogCount,
                               static_cast<uint8_t>(3),
                               "later chosen explains Collection");
                globals.assert(textString(dialogText(0)).find("New friend stored!") == 0, true,
                               "later chosen text");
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
                globals.assert(textString(dialogText(0)).find("Could not store") == 0, true,
                               "shipped refused text");
                globals.assert(textString(dialogText(1)).find("Free a slot or") == 0, true,
                               "shipped refused second text");
                globals.assert(getFlagById(gameState, kFlagBetaComplete), false,
                               "shipped refused sets no beta flag");
                globals.assert(getFlagById(gameState, kFlagGift), false,
                               "shipped refused sets no gift flag");
                continue;
            }
            // Packet P12 authored battle texts: battle_open is the
            // lesson-gated gathering and initiative tutorial. A hit uses one direct
            // panel, miss and full retain their authored replies.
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
                globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(4),
                               "shipped battle_open queues its lesson pages");
                globals.assert(textString(dialogText(3)).find("Higher SPD first") == 0, true,
                               "shipped battle_open explains initiative");
                globals.assert(textString(dialogText(0)).find("B opens actions") == 0, true,
                               "shipped battle_open first lesson text");
                globals.assert(getFlagById(gameState, kFlagLesson), true,
                               "shipped battle_open records the lesson");
                dialogMenu.clear();
                vm.runGlobal(slot, EventFacts());
                globals.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                               "taught battle_open queues no lesson again");
                continue;
            }
            if (index == 8 || index == 9) {
                const char *head = index == 8 ? "Missed the draw" : "Lure stack is full";
                const uint8_t pages = 1;
                globals.assert(slot[0],
                               static_cast<uint8_t>(EventOpcode::Say),
                               "shipped draw global starts with say");
                assertRequest(globals, request, EventRequestKind::None, 0, 0,
                              0, "shipped draw global returns no request");
                globals.assert(dialogMenu.dialogCount, pages,
                               "shipped draw global queues its pages");
                globals.assert(textString(dialogText(0)).find(head) == 0, true,
                               "shipped draw global head text");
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

    std::memset(saveState.flags, 0, sizeof(saveState.flags));
    runner.addTestSuite(suite);
}
