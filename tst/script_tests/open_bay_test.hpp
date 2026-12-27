#pragma once
#include "warp_test.hpp"
#include "../../src/engine/world/TileProps.hpp"
#include <queue>

// Movement never fires a stand record. Pressing A on the same tile is an
// optional edge, so an ungated walk around a closed pier must fail this test.
inline void OpenBayTest(TestRunner &runner) {
    using namespace event_fixture_detail;
    TestSuite suite("Packed Open Bay");
    Test test("route locks, island access and return paths");
    std::ifstream map("fxdata/generated/raw_map.bin", std::ios::binary);
    std::ifstream scripts("fxdata/generated/scripts.bin", std::ios::binary);
    std::vector<uint16_t> tiles(65536);
    std::vector<uint8_t> slots(Chunk::CHUNK_COUNT * Chunk::SCRIPT_SLOT_BYTES);
    map.read(reinterpret_cast<char *>(tiles.data()), tiles.size() * 2);
    scripts.read(reinterpret_cast<char *>(slots.data()), slots.size());
    test.assert(bool(map && scripts), true, "packed map and local scripts present");
    ScriptVm vm = {};
    const uint16_t home = To1D(78, 76);
    const uint16_t goals[] = {To1D(23,216), To1D(71,215), To1D(111,165)};
    const uint16_t beyond[] = {To1D(19,26), To1D(128,29), To1D(100,74)};
    const uint8_t chapters[] = {1,3,6};
    for (uint8_t cleared = 0; cleared <= 7; ++cleared) {
        resetState(home);
        if (cleared) setFlagById(gameState, kFlagBetaComplete);
        for (uint8_t j = 1; j < cleared; ++j)
            setFlagById(gameState, kFlagShellstoneComplete + j - 1);
        std::vector<std::vector<uint16_t>> incoming(tiles.size());
        std::vector<bool> seen(tiles.size()), back(tiles.size());
        std::queue<uint16_t> todo;
        todo.push(home);
        seen[home] = true;
        while (!todo.empty()) {
            const auto p = todo.front();
            todo.pop();
            const auto edge = [&](uint16_t q) {
                if (!TileProps::hasTileProp(tiles[q], TileProps::PROP_WALKABLE)) return;
                incoming[q].push_back(p);
                if (!seen[q]) { seen[q] = true; todo.push(q); }
            };
            if (p % 256) edge(p - 1);
            if (p % 256 < 255) edge(p + 1);
            if (p >= 256) edge(p - 256);
            if (p < 65536 - 256) edge(p + 256);
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(p));
            dialogMenu.clear();
            const auto r = vm.runLocal(slot, p, 0xffff, EventFacts());
            if (r.kind == static_cast<uint8_t>(EventRequestKind::Warp)) edge(To1D(r.a, r.b));
        }
        for (int j = 0; j < 3; ++j) {
            test.assert(bool(seen[goals[j]]), cleared >= chapters[j], "objective access");
            test.assert(bool(seen[beyond[j]]), cleared > chapters[j], "chapter gate");
        }
        for (const auto p : {To1D(90,74), To1D(114,74), To1D(91,57), To1D(100,196),
                             To1D(149,184), To1D(50,47), To1D(123,45), To1D(81,49)})
            test.assert(bool(seen[p]), cleared == 7, "both ends, tunnels and islands require ending");
        todo.push(home);
        for (uint8_t region = 0; region < 7; ++region)
            test.assert(bool(seen[To1D(20 + 16 * region, 10)]), cleared >= region,
                        "club access follows region progression");
        back[home] = true;
        while (!todo.empty()) {
            const auto p = todo.front();
            todo.pop();
            for (auto q : incoming[p]) if (!back[q]) { back[q] = true; todo.push(q); }
        }
        test.assert(seen == back, true, "every reachable tile has a return to Starter Town");
    }
    Test cider("Cider Cellar: wrong steps, both presses, Amber Apple and return");
    {
        extern uint16_t flag_zzz_cider_gil, flag_zzz_cider_first, flag_zzz_cider_second;
        extern uint16_t flag_zzz_cider_apple, flag_zzz_cider_a, flag_zzz_cider_b;
        extern uint16_t flag_zzz_cider_caramel, flag_zzz_cider_sugar;
        extern uint8_t companionSpecies;
        const auto has = [](uint16_t id) { return getFlagById(gameState, id); };
        const uint16_t gate = To1D(30, 54), outside = To1D(30, 55), gil = To1D(29, 55);
        const uint16_t entry = To1D(17, 136), exit = To1D(17, 137), stair = To1D(23, 133);
        const uint16_t landing = To1D(33, 136), back = To1D(33, 137), chest = To1D(40, 133);
        const uint16_t one = To1D(19, 136), two = To1D(21, 134), three = To1D(18, 133);
        const uint16_t eastOne = To1D(34, 136), eastTwo = To1D(35, 134), eastThree = To1D(39, 135);
        const auto plate = [&](uint16_t p) {
            return TileProps::tileProps(tiles[p]) == TileProps::PRESSURE_PLATE;
        };
        // Every stop must have a walkable approach without pressing another plate.
        const auto reachable = [&](uint16_t start, uint16_t goal) {
            std::queue<uint16_t> q;
            std::vector<bool> visited(tiles.size());
            q.push(start);
            visited[start] = true;
            while (!q.empty()) {
                const uint16_t p = q.front();
                q.pop();
                if (p == goal) return true;
                const auto visit = [&](uint16_t to) {
                    if (!visited[to] && TileProps::hasTileProp(tiles[to], TileProps::PROP_WALKABLE)
                        && (to == goal || !plate(to))) {
                        visited[to] = true;
                        q.push(to);
                    }
                };
                if (p % 256) visit(p - 1);
                if (p % 256 < 255) visit(p + 1);
                if (p >= 256) visit(p - 256);
                if (p < 65536 - 256) visit(p + 256);
            }
            return false;
        };
        const auto dispatch = [&](uint16_t here, uint16_t target, uint16_t warp,
                                  const char *prefix = nullptr, uint8_t pages = 1) {
            const auto label = prefix ? prefix : "cellar travel";
            cider.assert(reachable(gameState.playerLocation, here), true, label);
            gameState.playerLocation = here;
            dialogMenu.clear();
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(here));
            const auto r = vm.runLocal(slot, here, target, EventFacts());
            assertRequest(cider, r, warp ? EventRequestKind::Warp : EventRequestKind::None,
                          warp & 255, warp >> 8, 0, label);
            cider.assert(dialogMenu.dialogCount, prefix ? pages : 0, label);
            if (prefix) cider.assert(textString(dialogText(0)).find(prefix) == 0, true, label);
            if (warp) {
                cider.assert(TileProps::hasTileProp(tiles[warp], TileProps::PROP_WALKABLE),
                             true, "cellar warp landing is walkable");
                gameState.playerLocation = warp;
            }
        };
        const auto stage = [&](uint8_t expected) {
            cider.assert(has(flag_zzz_cider_a) + 2 * has(flag_zzz_cider_b), expected, "press stage");
        };
        const auto step = [&](uint16_t p, const char *text, uint8_t expected) {
            cider.assert(plate(p), true, "movement triggers this tile");
            dispatch(p, p, 0, text);
            stage(expected);
        };
        const auto speak = [&](const char *text, uint8_t pages = 1) {
            dispatch(To1D(29, 56), gil, 0, text, pages);
        };
        const auto take = [&](const char *text) { dispatch(To1D(40, 134), chest, 0, text); };
        const auto offer = [&](const char *text, uint8_t calls, bool claimed) {
            dispatch(To1D(22, 52), To1D(22, 53), 0, text);
            cider.assert(companionRequests, calls, "SugarGlass recruitment attempts");
            if (calls) cider.assert(companionSpecies, 67, "Caramel attracts SugarGlass");
            cider.assert(has(flag_zzz_cider_sugar), claimed, "claim only on storage success");
        };
        cider.assert(reachable(entry, landing), false, "no walk around first press");
        for (bool early : {false, true}) {
            resetState(outside);
            companionAllowed = false;
            companionSpecies = 0;
            companionRequests = 0;
            if (!early) {
                speak("See Keeper Bram.");
                setFlagById(gameState, flag_windwatch_bram);
                speak("Ring the bell in");
                cider.assert(has(flag_zzz_cider_gil), false, "Gil waits for the bell");
                setFlagById(gameState, flag_signal_bell);
                speak("I am Gil.", 2);
                speak("Two presses.");
            }
            cider.assert(has(flag_zzz_cider_caramel), false, "Gil needs the Amber Apple");
            dispatch(outside, gate, entry);
            dispatch(To1D(18, 136), To1D(18, 137), 0, "Cider Cellar", 2);
            stage(3);
            dispatch(stair, stair, landing);
            take("Wake press one.");
            if (early) {
                step(eastThree, "Click!", 2);
                step(eastOne, "Clack!", 1);
                step(eastTwo, "Press two runs!", 0);
                take("Wake press one.");
                cider.assert(has(flag_zzz_cider_apple), false, "east press alone is insufficient");
            }
            dispatch(back, back, To1D(22, 133));
            if (!early) {
                step(one, "Click!", 2);
                step(three, "Press reset.", 0);
                cider.assert(has(flag_zzz_cider_first), false, "skipping two blocks first press");
                dispatch(exit, exit, outside);
                dispatch(gate, gate, entry);
                stage(3);
            }
            step(one, "Click!", 2);
            step(two, "Clack!", 1);
            step(three, "First press runs!", 0);
            cider.assert(has(flag_zzz_cider_first), true, "west press fixed");
            dispatch(stair, stair, landing);
            stage(3);
            dispatch(To1D(35, 136), To1D(35, 137), 0, "Barrel store", 2);
            if (!early) take("Wake press two.");
            cider.assert(has(flag_zzz_cider_apple), false, "locked chest gives nothing");
            if (!early) {
                step(eastThree, "Click!", 2);
                step(eastTwo, "Press reset.", 0);
                cider.assert(has(flag_zzz_cider_second), false, "east press requires three, one, two");
                dispatch(back, back, To1D(22, 133));
                stage(3);
                dispatch(stair, stair, landing);
                step(eastThree, "Click!", 2);
                step(eastOne, "Clack!", 1);
                step(eastTwo, "Press two runs!", 0);
            }
            cider.assert(has(flag_zzz_cider_second), true, "east press fixed");
            step(eastThree, nullptr, early ? 3 : 0);
            take("Amber Apple!");
            take("Chest empty.");
            cider.assert(has(flag_zzz_cider_apple), true, "Amber Apple recorded once");
            dispatch(back, back, To1D(22, 133));
            step(one, nullptr, 3);
            dispatch(exit, exit, outside);
            cider.assert(has(flag_zzz_cider_gil), !early, "clearing cellar does not fake meeting Gil");
            offer("A sweet scent.", 0, false);
            if (early) {
                speak("See Keeper Bram.");
                setFlagById(gameState, flag_windwatch_bram);
                speak("Ring the bell in");
                cider.assert(has(flag_zzz_cider_caramel), false, "early Apple still requires bell");
                setFlagById(gameState, flag_signal_bell);
            }
            speak("An Amber Apple!", 2);
            cider.assert(has(flag_zzz_cider_gil), true, "Gil recognizes either route");
            cider.assert(has(flag_zzz_cider_caramel), true, "Gil offers Caramel");
            offer("Make room or SAVE.", 1, false);
            cider.assert(has(flag_zzz_cider_caramel), true, "failed handoff remains available");
            companionAllowed = true;
            offer("Caramel offered!", 2, true);
            speak("SugarGlass!");
            offer("SugarGlass joined.", 2, true);
        }
    }
    suite.addTest(cider);
    Test moon("Moon Garden and Dawn");
    {
        extern uint16_t flag_zzzz_moon_best, flag_zzzz_moon_cutting, flag_zzzz_moon_dawn;
        extern uint16_t flag_zzzz_moon_lily, flag_zzz_visit_herbs, flag_heartseed;
        extern uint8_t companionSpecies;
        const auto has = [](uint16_t id) { return getFlagById(gameState, id); };
        const auto use = [&](int x, int y, int tx = 0, int ty = 0) {
            const auto target = To1D(x,y);
            const auto here = tx ? target : To1D(x,y+1);
            gameState.playerLocation = here;
            dialogMenu.clear();
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(here));
            const auto r = vm.runLocal(slot, here, target, EventFacts());
            assertRequest(moon, r, tx ? EventRequestKind::Warp : EventRequestKind::None,
                          tx, ty, 0, "garden action");
        };
        resetState(To1D(123,57));
        companionRequests = 0;
        companionAllowed = false;
        for (bool clean : {false,true}) {
            use(123,56,130,143);
            if (!clean) use(129,141,130,143);
            use(131,141,135,143);
            use(134,141,140,143);
            use(141,141,145,143);
            use(144,141,150,143);
            if (!clean) {
                item::inventoryAdd(player.inventory, item::ItemKind::Lure, 20, 255);
                use(156,142);
                moon.assert(has(flag_zzzz_moon_cutting), false, "full stack permits retry");
                item::inventoryClear(player.inventory);
            }
            use(156,142);
            moon.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 20), 1, "one Moonbloom");
            moon.assert(has(flag_zzzz_moon_cutting), true, "keep early cutting");
            use(152,142);
            moon.assert(companionRequests, 0, "shrine requires Dawn");
            use(149,144,145,143);
            use(145,144,140,143);
            use(140,144,135,143);
            use(135,144,130,143);
            moon.assert(has(flag_zzzz_moon_best), clean, "eight clean crossings");
            use(130,145,123,57);
        }
        for (uint16_t id : {flag_zzz_visit_herbs, flag_heartseed, uint16_t(kFlagFossilComplete)}) {
            use(120,60);
            moon.assert(has(flag_zzzz_moon_dawn), false, "other errands still required");
            setFlagById(gameState,id);
        }
        use(120,60);
        moon.assert(has(flag_zzzz_moon_dawn), true, "early cutting credited");
        use(152,142);
        moon.assert(has(flag_zzzz_moon_lily), false, "failed storage permits retry");
        companionAllowed = true;
        use(152,142);
        use(152,142);
        moon.assert(has(flag_zzzz_moon_lily), true, "LilyStar joined");
        moon.assert(companionSpecies, 104, "Dawn attracts LilyStar");
        moon.assert(companionRequests, 2, "successful storage closes shrine");
    }
    suite.addTest(moon);

    Test echo("Echo Vault, Cider Reserve, Hidden Constellation and Chime");
    {
        extern uint16_t flag_zzzzz_voice_ada, flag_zzzzz_voice_arches, flag_zzzzz_voice_pearl;
        extern uint16_t flag_zzzzz_voice_stars, flag_zzzzz_voice_refrain, flag_zzzzz_voice_reserve;
        extern uint16_t flag_zzzzz_voice_chime, flag_zzzzz_voice_song, flag_zzzzz_voice_key;
        extern uint16_t flag_zzz_cider_apple;
        extern uint8_t companionSpecies;
        const auto has = [](uint16_t id) { return getFlagById(gameState, id); };
        const auto plate = [&](uint16_t p) {
            return TileProps::tileProps(tiles[p]) == TileProps::PRESSURE_PLATE;
        };
        // Every stop must have a walkable approach without pressing another plate.
        const auto reachable = [&](uint16_t start, uint16_t goal) {
            std::queue<uint16_t> q;
            std::vector<bool> visited(tiles.size());
            q.push(start);
            visited[start] = true;
            while (!q.empty()) {
                const uint16_t p = q.front();
                q.pop();
                if (p == goal) return true;
                const auto visit = [&](uint16_t to) {
                    if (!visited[to] && TileProps::hasTileProp(tiles[to], TileProps::PROP_WALKABLE)
                        && (to == goal || !plate(to))) {
                        visited[to] = true;
                        q.push(to);
                    }
                };
                if (p % 256) visit(p - 1);
                if (p % 256 < 255) visit(p + 1);
                if (p >= 256) visit(p - 256);
                if (p < 65536 - 256) visit(p + 256);
            }
            return false;
        };
        const auto dispatch = [&](uint16_t here, uint16_t target, uint16_t warp,
                                  const char *prefix = nullptr, uint8_t pages = 1) {
            const auto label = prefix ? prefix : "vault travel";
            echo.assert(reachable(gameState.playerLocation, here), true, label);
            gameState.playerLocation = here;
            dialogMenu.clear();
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(here));
            const auto r = vm.runLocal(slot, here, target, EventFacts());
            assertRequest(echo, r, warp ? EventRequestKind::Warp : EventRequestKind::None,
                          warp & 255, warp >> 8, 0, label);
            echo.assert(dialogMenu.dialogCount, prefix ? pages : 0, label);
            if (prefix && dialogMenu.dialogCount) echo.assert(textString(dialogText(0)).find(prefix) == 0, true, label);
            if (warp) {
                echo.assert(TileProps::hasTileProp(tiles[warp], TileProps::PROP_WALKABLE),
                             true, "vault warp landing is walkable");
                gameState.playerLocation = warp;
            }
        };
        const auto step = [&](int x, int y, int tx, int ty, const char *text = nullptr, uint8_t count = 1) {
            const auto p = To1D(x,y);
            dispatch(p, p, tx ? To1D(tx,ty) : 0, text, count);
        };
        const auto pax = [&](const char *text, uint8_t pages = 1) {
            gameState.playerLocation = To1D(126,71);
            dispatch(To1D(124,70), To1D(124,69), 0, text, pages);
        };
        const auto badge = [&](const char *text) {
            gameState.playerLocation = To1D(99,10);
            dispatch(To1D(102,10), To1D(102,9), 0, text);
        };
        const auto bell = [&](const char *text, uint8_t requests, bool claimed) {
            gameState.playerLocation = To1D(151,165);
            dispatch(To1D(149,166), To1D(149,165), 0, text);
            echo.assert(companionRequests, requests, "Chime store attempts");
            if (requests) echo.assert(companionSpecies, 116, "Chime attracts Carillon");
            echo.assert(has(flag_zzzzz_voice_song), claimed, "only successful additions count");
        };
        for (bool early : {false,true}) {
            resetState(To1D(151,58));
            companionAllowed = false;
            companionRequests = 0;
            companionSpecies = 0;
            bell("A silent bell.", 0, false);
            pax("Ask Climber Ada");
            if (!early) {
                gameState.playerLocation = To1D(151,58);
                dispatch(To1D(149,58), To1D(149,57), 0, "Climber Ada here.", 2);
                pax("Find Echo Pearl");
            }
            gameState.playerLocation = To1D(151,58);
            dispatch(To1D(151,58), To1D(151,57), To1D(132,136));
            step(136,133,145,136);
            step(146,135,152,133);
            step(152,134,148,136);
            dispatch(To1D(148,135), To1D(148,134), 0, "Try three echoes.");
            step(149,133,24,144);
            step(27,141,0,0,"Check the chest.");
            step(24,145,149,134);
            step(148,137,145,136);
            step(145,137,136,134);
            step(135,133,132,136,"One echo.");
            step(132,133,132,136,"Start again.");
            step(129,133,132,136,"Start again.");
            echo.assert(has(flag_zzzzz_voice_arches), false, "wrong arch order resets");
            step(135,133,132,136,"One echo.");
            step(129,133,132,136,"Two echoes.");
            step(132,133,132,136,"The stair opens!");
            step(136,133,145,136);
            step(146,133,152,136);
            step(151,136,145,136);
            step(146,135,152,133);
            step(152,134,148,136);
            dispatch(To1D(148,135), To1D(148,134), 0, "Echo Pearl!", 2);
            dispatch(To1D(148,135), To1D(148,134), 0, "Pearl recovered.");
            echo.assert(has(flag_zzzzz_voice_pearl), true, "the Echo Pearl survives a revisit");
            if (!early) {
                step(149,133,24,144);
                step(27,141,24,144,"One echo.");
                step(21,141,24,144,"Start again.");
                echo.assert(has(flag_zzzzz_voice_refrain), false, "wrong refrain resets");
                step(27,141,24,144,"One echo.");
                step(24,141,24,144,"Two echoes.");
                step(21,141,24,144,"Three echoes.");
                step(24,141,24,144,"Four echoes.");
                step(27,141,149,134,"Last Refrain!");
                echo.assert(has(flag_zzzzz_voice_refrain), true, "refrain earned");
                echo.assert(has(flag_zzzzz_voice_stars), false, "refrain is separate from constellation");
            }
            step(148,137,145,136);
            step(145,137,136,134);
            step(132,137,151,58);
            if (!early) {
                pax("Find hidden stars.",2);
                echo.assert(has(flag_zzzzz_voice_chime), false, "Last Refrain never yields Chime");
            }
            gameState.playerLocation = To1D(105,167);
            step(104,167,151,165);
            dispatch(To1D(152,159), To1D(152,158), To1D(53,141));
            echo.assert(reachable(To1D(53,141),To1D(54,144)),false,"no walking around the rings");
            step(55,141,58,141);
            step(57,141,57,143);
            step(58,143,60,144);
            step(60,143,54,144);
            dispatch(To1D(54,144), To1D(54,143), 0, "Star chart found!", 2);
            step(54,145,152,159);
            step(151,166,105,167);
            if (early) {
                pax("Ask Climber Ada");
                gameState.playerLocation = To1D(151,58);
                dispatch(To1D(149,58), To1D(149,57), 0, "The Echo Pearl!",2);
                echo.assert(has(flag_zzzzz_voice_refrain), false,"Carillon does not require bonus");
            }
            pax("Take this Chime!",2);
            pax("Offer Chime by");
            bell("Make room or SAVE.",1,false);
            echo.assert(has(flag_zzzzz_voice_chime), true, "retry keeps token");
            companionAllowed = true;
            bell("Chime offered!",2,true);
            bell("Carillon joined!",2,true);
            pax("The eighth note!");
            badge("Cider Reserve is");
            gameState.playerLocation = To1D(39,136);
            step(40,136,44,144);
            step(44,141,0,0,"Check the chest.");
            step(44,145,39,136);
            setFlagById(gameState,flag_zzz_cider_apple);
            step(40,136,44,144);
            step(44,141,44,144,"One echo.");
            step(46,143,44,144,"Start again.");
            step(44,141,44,144,"One echo.");
            step(42,143,44,144,"Two echoes.");
            step(46,143,44,144,"Cider Reserve!");
            step(44,145,39,136);
            echo.assert(has(flag_zzzzz_voice_key),false,"no automatic badge");
            if (early) badge("Last Refrain is");
            else {
                badge("Cellar Key");
                echo.assert(has(flag_zzzzz_voice_key),true,"both bonuses earn Cellar Key at Crystal");
            }
        }
    }
    suite.addTest(echo);


    Test roadside("Roadside medicine rooms, mistakes and clean retries");
    {
        extern uint16_t flag_zzz_visit_clinic, flag_zzz_visit_wheel, flag_zzz_visit_herbs;
        extern uint16_t flag_zzz_visit_clinic_best, flag_zzz_visit_wheel_best, flag_zzz_visit_herbs_best;
        extern uint16_t flag_zzz_visit_dirty;
        const auto has = [](uint16_t id) { return getFlagById(gameState, id); };
        const auto act = [&](uint16_t here, uint16_t target, uint16_t dest, const char *line = nullptr) {
            const auto label = line ? line : "room travel";
            roadside.assert(TileProps::hasTileProp(tiles[here], TileProps::PROP_WALKABLE), true, label);
            gameState.playerLocation = here;
            dialogMenu.clear();
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(here));
            const auto r = vm.runLocal(slot, here, target, EventFacts());
            assertRequest(roadside, r, dest ? EventRequestKind::Warp : EventRequestKind::None,
                          dest & 255, dest >> 8, 0, label);
            roadside.assert(dialogMenu.dialogCount, line ? 1 : 0, label);
            if (line) roadside.assert(textString(dialogText(0)).find(line) == 0, true, label);
        };
        const auto step = [&](uint16_t p) {
            roadside.assert(TileProps::tileProps(tiles[p]) == TileProps::PRESSURE_PLATE, true, "automatic");
            act(p, p, 0);
        };
        resetState(home);
        act(To1D(47,71), To1D(47,70), 0, "Beat the Trail");
        setFlagById(gameState, kFlagBetaComplete);
        const uint16_t doors[] = {To1D(47,70), To1D(59,24), To1D(109,26)};
        const uint16_t done[] = {flag_zzz_visit_clinic, flag_zzz_visit_wheel, flag_zzz_visit_herbs};
        const uint16_t best[] = {flag_zzz_visit_clinic_best, flag_zzz_visit_wheel_best, flag_zzz_visit_herbs_best};
        for (uint8_t room = 0; room < 3; ++room) {
            const uint8_t x = 80 + 16 * room;
            for (uint8_t round = 0; round < 3; ++round) {
                const bool clean = round == 1;
                const auto result = clean ? "Clean run!" : "Medicine ready!";
                const auto vault = To1D(x+13,135);
                act(doors[room] + (clean ? 0 : 256), doors[room], To1D(x+2,136));
                roadside.assert(has(flag_zzz_visit_dirty), false, "fresh attempt");
                if (room == 0) {
                    if (!clean) {
                        step(To1D(82,135));
                        for (auto p : {To1D(84,135), To1D(85,134), To1D(87,134), To1D(89,134)}) step(p);
                        act(To1D(89,133), To1D(89,133), 0, "One before two!");
                        for (auto p : {To1D(89,134), To1D(87,134), To1D(85,134), To1D(84,135)}) step(p);
                    }
                    for (auto p : {To1D(83,136), To1D(84,135), To1D(85,134), To1D(87,134), To1D(89,134)}) step(p);
                    act(To1D(89,133), To1D(89,133), vault, result);
                } else if (room == 1) {
                    if (!clean) act(To1D(105,135), To1D(105,134), 0, "Push east first.");
                    for (auto line : {"East 1.", "East 2.", "East 3."})
                        act(To1D(98,136), To1D(98,135), 0, line);
                    if (!clean) act(To1D(98,136), To1D(98,135), 0, "East limit!");
                    act(To1D(105,135), To1D(105,134), 0, "North 1.");
                    act(To1D(105,135), To1D(105,134), vault, result);
                } else {
                    if (!clean) {
                        act(To1D(116,136), To1D(116,137), 0, "Top first!");
                        act(To1D(113,136), To1D(113,135), 0, "Start at the top.");
                    }
                    act(To1D(116,134), To1D(116,133), 0, "Top awake.");
                    act(To1D(116,136), To1D(116,137), 0, "Bottom awake.");
                    act(To1D(113,136), To1D(113,135), vault, result);
                }
                roadside.assert(has(done[room]), true, "medicine access");
                roadside.assert(has(best[room]), round != 0, "clean result persists across later mistakes");
                act(To1D(x+13,136), To1D(x+13,136), To1D(x+2,136));
                if (!room) step(To1D(81,136));
                act(To1D(x+1,137), To1D(x+1,137), doors[room]+256);
            }
        }
    }
    suite.addTest(roadside);


    resetState(home);
    suite.addTest(test);
    runner.addTestSuite(suite);
}
