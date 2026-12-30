#pragma once

#include <initializer_list>
#include "../../src/save/SaveFile.hpp"

// The generated globals are defined in action_test.cpp. These six bits are
// addressed by the door tiles in the shipping map.
extern uint16_t flag_zzzzzzzzzzzzz_club_door_0_garden, flag_zzzzzzzzzzzzz_club_door_1_market;
extern uint16_t flag_zzzzzzzzzzzzz_club_door_2_sun, flag_zzzzzzzzzzzzz_club_door_3_moon;
extern uint16_t flag_zzzzzzzzzzzzz_club_door_4_west, flag_zzzzzzzzzzzzz_club_door_5_east;
extern SaveFile saveState;

inline void clubTrialsTest(TestSuite &suite) {
    using namespace event_fixture_detail;
    Test doors("Club door tile bindings");
    const uint16_t flags[] = {
        flag_zzzzzzzzzzzzz_club_door_0_garden, flag_zzzzzzzzzzzzz_club_door_1_market,
        flag_zzzzzzzzzzzzz_club_door_2_sun, flag_zzzzzzzzzzzzz_club_door_3_moon,
        flag_zzzzzzzzzzzzz_club_door_4_west, flag_zzzzzzzzzzzzz_club_door_5_east
    };
    for (unsigned i = 0; i < 6; ++i)
        doors.assert(flags[i], 145 + i, "generated flag for door " + std::to_string(i));
    suite.addTest(doors);

    Test stairs("Trail stair arrival and return");
    {
        uint8_t slot[128];
        ScriptVm vm = {};
        const uint16_t stair = To1D(20, 9);
        resetState(stair);
        if (loadSlot(stairs, Chunk::chunkOfLocation(stair), slot)) {
            const auto arrive = [&]() { return vm.runLocal(slot, stair, stair, EventFacts()); };
            assertRequest(stairs, arrive(), EventRequestKind::Warp, 20, 10, 0, "denied landing");
            stairs.assert(dialogMenu.dialogCount, uint8_t(1), "attendant directions");
            dialogMenu.clear();
            setFlagById(gameState, kFlagGift);
            assertRequest(stairs, arrive(), EventRequestKind::Warp, 20, 10, 0, "gift still needs partner");
            dialogMenu.clear();
            setFlagById(gameState, kFlagStarted);
            assertRequest(stairs, arrive(), EventRequestKind::Warp, 191, 24, 0, "trial landing");
            stairs.assert(dialogMenu.dialogCount, 2, "walk-in player gets the same lesson as A");
            stairs.assert(textString(dialogText(1)).find("medal") != std::string::npos, true, "medal explained");
            dialogMenu.clear();
            setFlagById(gameState, kFlagBetaComplete);
            assertRequest(stairs, arrive(), EventRequestKind::Warp, 191, 19, 0, "captain shortcut");
            stairs.assert(dialogMenu.dialogCount, uint8_t(0), "movement needs no confirmation");
        }
    }
    suite.addTest(stairs);

    Test arrivals("Walk-in trial gates and captain shortcuts");
    {
        extern uint16_t flag_signal_bell, flag_heartseed, flag_reliquary_complete;
        const uint16_t keys[] = {flag_signal_bell, 0, flag_heartseed, 0, 0, flag_reliquary_complete};
        const uint16_t wins[] = {kFlagShellstoneComplete,kFlagHuskfieldComplete,kFlagDewcapComplete,
                                 kFlagMarketComplete,kFlagCrystalComplete,kFlagFossilComplete};
        ScriptVm vm = {};
        for (uint8_t i=0; i<6; ++i) {
            const uint8_t x = 36 + i * 16;
            const uint8_t tx = i < 3 ? 191 : 219;
            const uint8_t ty = i < 3 ? 40 + i * 16 : 28 + (i-3)*16;
            const uint16_t stair = To1D(x,9);
            resetState(stair);
            uint8_t slot[128];
            if (!loadSlot(arrivals, Chunk::chunkOfLocation(stair), slot)) continue;
            const auto step = [&]() { return vm.runLocal(slot, stair, stair, EventFacts()); };
            if (keys[i]) {
                assertRequest(arrivals, step(), EventRequestKind::Warp, x,10,0,"locked landing");
                arrivals.assert(dialogMenu.dialogCount,uint8_t(2),"two-page objective");
                dialogMenu.clear();
                setFlagById(gameState, keys[i]);
            }
            assertRequest(arrivals, step(), EventRequestKind::Warp, tx,ty,0,"walk in");
            arrivals.assert(dialogMenu.dialogCount,uint8_t(2),"walk-in trial directions");
            const std::string directions = textString(dialogText(0)) + textString(dialogText(1));
            dialogMenu.clear();
            assertRequest(arrivals,vm.runLocal(slot,To1D(x,10),stair,EventFacts()),
                          EventRequestKind::Warp,tx,ty,0,"A trial entry");
            arrivals.assert(dialogMenu.dialogCount,uint8_t(2),"A trial directions");
            arrivals.assert(directions == textString(dialogText(0)) + textString(dialogText(1)),
                            true,"step and A give identical directions");
            dialogMenu.clear();
            setFlagById(gameState,wins[i]);
            const auto revisit=vm.runLocal(slot,To1D(x,10),stair,EventFacts());
            assertRequest(arrivals,revisit,EventRequestKind::Warp,tx,i<3?ty-5:ty-9,0,"A shortcut");
            arrivals.assert(dialogMenu.dialogCount, 0, "no redundant lesson on shortcut");
        }
    }
    suite.addTest(arrivals);

    // Run the packed local scripts at their interaction points. Only the
    // travel between points and the outcome of each battle are supplied here.
    constexpr int west = -1, east = 1, south = 256;
    struct Point { uint8_t x, y; int from = 0; }; // zero = stand, otherwise face
    struct Member { uint8_t row; const char *name; Point tile; };
    auto trial = [&suite](const char *name, Point gate, std::initializer_list<Member> members,
                    std::initializer_list<Point> puzzle, const char *receipt, bool ordered = false) {
        Test test(std::string(name) + " club members and gate");
        ScriptVm vm = {};
        auto reset = [&]() {
            resetState(To1D(gate.x, gate.y));
            saveState.progress = {};
        };
        auto run = [&](Point target) {
            dialogMenu.clear();
            const uint16_t faced = To1D(target.x, target.y);
            const uint16_t here = faced + target.from;
            gameState.playerLocation = here;
            uint8_t slot[128] = {};
            if (!loadSlot(test, Chunk::chunkOfLocation(here), slot)) return EventRequest{};
            return vm.runLocal(slot, here, faced, EventFacts());
        };
        auto blocked = [&]() {
            assertRequest(test, run(gate), EventRequestKind::Warp, gate.x, gate.y + 1, 0,
                          "gate returns the player to the south");
            test.assert(dialogMenu.dialogCount, 1, "locked gate gives a hint");
            return textString(dialogText(0));
        };
        auto interact = [&](Point action) {
            assertRequest(test, run(action), EventRequestKind::None, 0, 0, 0,
                          "puzzle interaction completes in place");
            test.assert(dialogMenu.dialogCount, 1, "puzzle feedback");
        };
        auto checkReceipt = [&](const char *order) {
            test.assert(textString(dialogText(0)) == receipt, true, order);
        };
        // Ordered rooms have three or four inputs. A repeated middle
        // control must reset the sequence, even if the rest is correct.
        if (ordered) {
            for (size_t repeated = 1; repeated + 1 < puzzle.size(); ++repeated) {
                reset();
                for (const Member &member : members) progressBit(member.row, true);
                size_t step = 0;
                for (Point action : puzzle) {
                    interact(action);
                    if (step++ == repeated) {
                        interact(action);
                        test.assert(textString(dialogText(0)).find("Wrong order") == 0,
                                    true, "repeated control resets progress");
                    }
                }
                blocked();
            }
        }
        for (const Member &missing : members) {
            reset();
            for (Point action : puzzle) interact(action);
            checkReceipt("puzzle feedback before member wins");
            for (const Member &other : members)
                if (missing.row != other.row) progressBit(other.row, true);
            const auto refusal = blocked();
            test.assert(refusal.find(missing.name) != std::string::npos, true,
                        std::string("solving alone cannot skip ") + missing.name);
        }

        reset();
        for (const Member &member : members) {
            const auto title = std::string("- ") + member.name + " -";
            assertRequest(test, run(member.tile), EventRequestKind::Train, member.row, 0, 0,
                          "member requests the assigned trainer row");
            test.assert(dialogMenu.dialogCount, 1, "member introduces the battle");
            const auto intro = textString(dialogText(0));
            test.assert(intro.find(title) == 0, true, title + " introduction");
            test.assert(progressBit(member.row), false, "requesting battle is not a victory");
            progressBit(member.row, true);
            assertRequest(test, run(member.tile), EventRequestKind::None, 0, 0, 0,
                          "defeated member no longer challenges");
            const bool twoPages = member.row == 97 || member.row == 106 || member.row == 107;
            test.assert(dialogMenu.dialogCount, twoPages ? 2 : 1, "defeated member has a clue");
            const auto clue = textString(dialogText(0));
            test.assert(clue.find(title) == 0 && clue != intro && clue.size() > 18,
                        true, title + " gives a new clue");
        }
        for (Point action : puzzle) {
            const auto hint = blocked();
            test.assert(!hint.empty() && hint.find("Beat ") != 0, true,
                        "even with every victory, unfinished puzzle blocks entry");
            interact(action);
        }
        checkReceipt("puzzle feedback after member wins");
        assertRequest(test, run(gate), EventRequestKind::None, 0, 0, 0,
                      "completed puzzle and member wins allow passage");
        test.assert(dialogMenu.dialogCount, 0, "cleared gate has no refusal");
        suite.addTest(test);
    };
    trial("Trail", {191,20}, {{97,"Pip",{195,21,west}}}, {{187,21}}, "Medal pressed!    Check north gate.");
    trial("Shellstone", {191,36}, {{98,"Neri",{195,35,west}}},
          {{186,37},{196,37},{192,38}}, "Three horns!      Check north gate.", true);
    trial("Huskfield", {191,52}, {{99,"May",{189,50,south}},{100,"Reed",{193,50,south}}},
          {{186,55},{186,50,south},{197,55},{197,50,south}}, "Press loaded!");
    trial("Dewcap", {191,68}, {{101,"Fern",{187,72,west}}},
          {{193,70,west},{186,69,west},{197,67,east}}, "Three blooms!     Check north gate.", true);
    trial("Market", {219,20}, {{102,"Luz",{212,23,west}},{103,"Volt",{227,23,west}}},
          {{211,20},{229,20}}, "East sign lit!");
    trial("Crystal", {219,36}, {{104,"Iris",{213,39,west}},{105,"Joss",{226,39,west}}},
          {{215,37},{224,37}}, "East gem! Go southReset the sun.");
    trial("Grotto", {219,52}, {{106,"Marl",{212,51,west}},{107,"Opal",{227,51,west}}},
          {{227,55},{212,55},{219,55},{227,55}}, "Home with a pup!  Check north gate.", true);
    saveState.progress = {};
}
