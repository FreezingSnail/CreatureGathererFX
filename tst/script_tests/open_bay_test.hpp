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
    const uint16_t beyond[] = {To1D(19,26), To1D(202,113), To1D(100,74)};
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
        // The north side of the beacon connects to Pella's approach.
        // The shoreline west and south of the former bush stays solid.
        for (const auto cell : {To1D(38,74), To1D(26,76), To1D(29,76), To1D(36,81)})
            test.assert(bool(seen[cell] && back[cell]), cleared >= 1,
                        "Shellstone crossing, waterfront and club round trip");
        for (const auto cell : {To1D(25,76), To1D(26,77), To1D(27,77)})
            test.assert(TileProps::hasTileProp(tiles[cell], TileProps::PROP_WALKABLE), false,
                        "shoreline and beacon remain solid");
        if (cleared >= 1)
            test.assert(bool(back[To1D(21,74)]), true, "west ferry landing has a route home");
        if (cleared >= 5)
            test.assert(bool(back[To1D(124,37)]), true, "Market ferry landing has a route home");
        test.assert(seen == back, true, "every reachable tile has a return to Starter Town");
    }
    Test ferries("Starter Town west pier and Market ferry unlocks");
    {
        struct FerryStage { bool trail, shellstone, market; };
        const FerryStage stages[] = {
            {false, false, false},
            {true, false, false},
            {true, true, false},
            {true, true, true},
        };
        const auto ride = [&](uint16_t x, uint16_t y, bool unlocked,
                              uint8_t destinationX, uint8_t destinationY,
                              const char *lockedText, const char *name) {
            const uint16_t pier = To1D(x, y);
            gameState.playerLocation = pier;
            dialogMenu.clear();
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(pier));
            const EventRequest request = vm.runLocal(slot, pier, pier, EventFacts());
            assertRequest(ferries, request, unlocked ? EventRequestKind::Warp : EventRequestKind::None,
                          unlocked ? destinationX : 0, unlocked ? destinationY : 0, 0, name);
            if (!unlocked)
                ferries.assert(dialogMenu.dialogCount && textString(dialogText(0)).find(lockedText) == 0,
                               true, name);
        };
        for (const auto stage : stages) {
            resetState(home);
            if (stage.trail) setFlagById(gameState, kFlagBetaComplete);
            if (stage.shellstone) setFlagById(gameState, kFlagShellstoneComplete);
            if (stage.market) {
                setFlagById(gameState, kFlagHuskfieldComplete);
                setFlagById(gameState, kFlagDewcapComplete);
                setFlagById(gameState, kFlagMarketComplete);
            }

            ride(76, 82, stage.trail, 21, 74, "Win on the Trail", "west pier gate and destination");
            ride(83, 80, stage.market, 124, 37, "Clear Market City", "Market ferry gate and destination");
        }
    }
    suite.addTest(ferries);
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
        const auto take = [&](const char *text, uint8_t pages = 1) { dispatch(To1D(40, 134), chest, 0, text, pages); };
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
                speak("I am Gil.", 3);
                speak("Two presses.");
            }
            cider.assert(has(flag_zzz_cider_caramel), false, "Gil needs the Amber Apple");
            dispatch(outside, gate, entry);
            dispatch(To1D(18, 136), To1D(18, 137), 0, "Step on shapes.", 2);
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
            dispatch(To1D(35, 136), To1D(35, 137), 0, "Step on shapes.", 2);
            if (!early) take("Start press two.");
            cider.assert(has(flag_zzz_cider_apple), false, "locked chest gives nothing");
            if (!early) {
                step(eastThree, "Click!", 2);
                step(eastTwo, "Press reset.", 0);
                cider.assert(has(flag_zzz_cider_second), false, "east press requires diamond, circle, triangle");
                dispatch(back, back, To1D(22, 133));
                stage(3);
                dispatch(stair, stair, landing);
                step(eastThree, "Click!", 2);
                step(eastOne, "Clack!", 1);
                step(eastTwo, "Press two runs!", 0);
            }
            cider.assert(has(flag_zzz_cider_second), true, "east press fixed");
            step(eastThree, nullptr, early ? 3 : 0);
            take("Amber Apple!", 2);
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
            speak("An Amber Apple!", 3);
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
    Test harvest("Six milestone harvests");
    {
        extern uint16_t flag_zzz_cider_apple, flag_signal_bell, flag_heartseed;
        extern uint16_t flag_zzzzz_voice_pearl, flag_zzzz_moon_cutting, flag_reliquary_complete;
        const auto use = [&](uint8_t x, uint8_t y, bool face, uint8_t tx = 0, uint8_t ty = 0) {
            const auto here = To1D(x,y+face);
            gameState.playerLocation = here;
            dialogMenu.clear();
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(here));
            const auto result = vm.runLocal(slot, here, To1D(x,y), EventFacts());
            assertRequest(harvest, result, tx ? EventRequestKind::Warp : EventRequestKind::None,
                          tx, ty, 0, "harvest access");
        };
        const auto room = [&](uint8_t x, uint8_t y, uint16_t flag, uint8_t landing) {
            resetState(To1D(x,y+1));
            use(x,y,true);
            use(x,y,false);
            setFlagById(gameState, flag);
            for (bool face : {false,true}) {
                use(x,y,face,landing,150);
                use(landing,151,false,x,y+1);
            }
        };
        room(25,81,flag_signal_bell,43);
        room(74,25,flag_heartseed,51);
        room(129,71,flag_reliquary_complete,91);
        const auto pick = [&](uint8_t x, uint8_t y, uint16_t flag, uint8_t itemId) {
            resetState(To1D(x,y+1));
            auto &stack = player.inventory.lures[itemId];
            stack = 0;
            use(x,y,true);
            harvest.assert(stack, 0, "milestone still required");
            setFlagById(gameState, flag);
            stack = item::COUNT_MAX;
            use(x,y,true);
            stack = 0;
            use(x,y,true);
            harvest.assert(stack, 1, "retry after making room");
            use(x,y,true);
            harvest.assert(stack, 1, "only one harvest");
        };
        pick(29,49,flag_zzz_cider_apple,12);
        pick(153,58,flag_zzzzz_voice_pearl,17);
        pick(123,52,flag_zzzz_moon_cutting,20);
    }
    suite.addTest(harvest);
    Test trials("Badge Hall: clean runs, hidden habitats, rare finds and explicit claims");
    {
        extern uint16_t flag_zzzzzzzz_trial_vine, flag_zzzzzzzz_trial_cargo;
        extern uint16_t flag_zzzzzzzz_trial_water, flag_zzzzzzzz_trial_roots;
        extern uint16_t flag_zzzzzzzz_trial_vine_badge, flag_zzzzzzzz_trial_cargo_badge;
        extern uint16_t flag_zzzzzzzz_trial_haven_badge, flag_zzzzzzzz_trial_rare_badge;
        extern uint16_t flag_zzzzzzzz_trial_moon_badge, flag_zzzz_moon_best;
        extern uint16_t flag_zzzz_moon_cutting, flag_zzzzz_voice_stars;
        extern uint16_t flag_zzz_tools_hook, flag_zzz_tools_brush;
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
            const auto label = prefix ? prefix : "trial travel";
            trials.assert(reachable(gameState.playerLocation, here), true, label);
            gameState.playerLocation = here;
            dialogMenu.clear();
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(here));
            const auto r = vm.runLocal(slot, here, target, EventFacts());
            assertRequest(trials, r, warp ? EventRequestKind::Warp : EventRequestKind::None,
                          warp & 255, warp >> 8, 0, label);
            trials.assert(dialogMenu.dialogCount, prefix ? pages : 0, label);
            if (prefix && dialogMenu.dialogCount) trials.assert(textString(dialogText(0)).find(prefix) == 0, true, label);
            if (warp) {
                trials.assert(TileProps::hasTileProp(tiles[warp], TileProps::PROP_WALKABLE),
                             true, "trial warp landing is walkable");
                gameState.playerLocation = warp;
            }
        };
        const auto step = [&](int x, int y, int tx, int ty, const char *text = nullptr, uint8_t count = 1) {
            const auto p = To1D(x,y);
            dispatch(p, p, tx ? To1D(tx,ty) : 0, text, count);
        };
        const auto desk = [&](int x, const char *text, uint8_t pages = 1) {
            gameState.playerLocation = To1D(90,144);
            dispatch(To1D(x,142),To1D(x,141),0,text,pages);
        };
        const auto claim = [&](int x, uint16_t flag, const char *name) {
            trials.assert(has(flag), false, "prior evidence alone does not award");
            desk(x, name, x == 93 ? 2 : 1);
            trials.assert(has(flag), true, "badge awarded by examiner");
            desk(x, name);
            trials.assert(textString(dialogText(0)).find("already earned.") != std::string::npos,
                          true, "no repeat award");
        };
        for (uint8_t mask = 0; mask < 8; ++mask) {
            resetState(To1D(90,144));
            if (mask & 1) setFlagById(gameState,flag_zzz_tools_brush);
            if (mask & 2) setFlagById(gameState,flag_zzz_tools_hook);
            if (mask & 4) setFlagById(gameState,flag_zzzz_moon_cutting);
            if (mask == 7) claim(93,flag_zzzzzzzz_trial_rare_badge,"Rare Finds");
            else {
                desk(93,"Chests found",2);
                trials.assert(textString(dialogText(0)).find(!(mask&1) ? "Old Seed" : !(mask&2) ? "Scale" : "Moonbloom") != std::string::npos, true, "missing chest");
                trials.assert(has(flag_zzzzzzzz_trial_rare_badge),false,"one missing lure source");
            }
        }
        resetState(To1D(51,10));
        dispatch(To1D(49,10),To1D(49,9),To1D(90,144));
        desk(82,"Seed Bank chest.");
        desk(85,"Wreck Cove hold.",2);
        desk(90,"Moon Garden.",2);
        desk(98,"Sunken Works.");
        step(90,145,49,10);
        for (bool clean : {false,true}) {
            gameState.playerLocation=To1D(151,35);
            step(151,34,50,136);
            if (!clean) {
                dispatch(To1D(50,135),To1D(50,134),0,"Circle open.");
                dispatch(To1D(50,135),To1D(50,134),0,"Triangle open.");
            }
            dispatch(To1D(50,135),To1D(50,134),0,"Circle open.");
            step(52,134,0,0);
            dispatch(To1D(53,134),To1D(53,133),0,"Triangle open.");
            step(54,135,0,0);
            dispatch(To1D(56,136),To1D(56,137),0,"Circle open.");
            step(56,134,0,0);
            dispatch(To1D(56,133),To1D(57,133),0,clean?"Root Runner!":"Return here in",clean?2:5);
            if (!clean) trials.assert(textString(dialogText(2)).find("Fossil Brush!") == 0, true, "first brush");
            trials.assert(has(flag_zzzzzzzz_trial_vine),clean,"three toggles even on repeat visit");
            gameState.playerLocation=To1D(54,42);
            step(54,41,65,136);
            if (!clean) dispatch(To1D(70,136),To1D(70,135),0,"West crate first.",2);
            dispatch(To1D(66,136),To1D(66,135),0,clean?"West crate up!":"Gangway down.",2);
            dispatch(To1D(70,136),To1D(70,135),0,clean?"Both crates up!":"East up. Get loot!",clean?2:1);
            trials.assert(has(flag_zzzzzzzz_trial_cargo),clean,"no false start on winches");
            if (!clean) {
                desk(82,"Seed Bank chest.");
                desk(85,"Wreck Cove hold.",2);
            }
        }
        claim(82,flag_zzzzzzzz_trial_vine_badge,"Root Runner");
        claim(85,flag_zzzzzzzz_trial_cargo_badge,"Dockmaster");
        setFlagById(gameState,flag_zzzz_moon_best);
        claim(90,flag_zzzzzzzz_trial_moon_badge,"Moon Walker");
        gameState.playerLocation=To1D(111,213);
        step(110,210,9,144);
        dispatch(To1D(16,142),To1D(16,141),0,"Fill all pumps.");
        dispatch(To1D(14,144),To1D(14,143),0,"Fill top first.");
        dispatch(To1D(10,143),To1D(10,142),0,"Left pump rises.");
        dispatch(To1D(13,142),To1D(13,141),0,"Fill left first.");
        dispatch(To1D(10,143),To1D(10,142),0,"Left pump full.");
        dispatch(To1D(13,142),To1D(13,141),0,"Top pump full.");
        dispatch(To1D(14,144),To1D(14,143),0,"Right pump rises.");
        dispatch(To1D(16,142),To1D(16,141),0,"Fill all pumps.");
        dispatch(To1D(14,144),To1D(14,143),0,"Right pump full.");
        dispatch(To1D(16,142),To1D(16,141),0,"Cistern drained!");
        trials.assert(has(flag_zzzzzzzz_trial_water),true,"cistern clear");
        step(9,145,110,211);
        desk(98,"Rootheart.");
        gameState.playerLocation=To1D(143,213);
        step(141,212,21,152);
        dispatch(To1D(21,152),To1D(20,152),0,"Hidden grove",2);
        step(21,151,21,152);
        dispatch(To1D(21,152),To1D(22,152),0,"Circle open.");
        step(21,151,0,0);
        step(23,149,22,149);
        dispatch(To1D(22,149),To1D(22,148),0,"Triangle open.");
        step(23,149,0,0);
        step(24,151,24,150);
        dispatch(To1D(24,149),To1D(25,149),0,"Circle open.");
        step(24,151,0,0);
        step(27,152,26,152);
        dispatch(To1D(26,152),To1D(26,153),0,"Triangle open.");
        step(27,152,0,0);
        step(27,150,27,151);
        dispatch(To1D(27,151),To1D(28,151),0,"Circle open.");
        step(27,150,0,0);
        dispatch(To1D(27,149),To1D(28,149),0,"Grove restored!");
        trials.assert(has(flag_zzzzzzzz_trial_roots),true,"grove clear");
        desk(98,"Reliquary west",2);
        setFlagById(gameState,flag_zzzzz_voice_stars);
        claim(98,flag_zzzzzzzz_trial_haven_badge,"Habitat Keeper");
    }
    suite.addTest(trials);

    Test favors("Local favors require evidence and pay exactly once, including full bag retries");
    {
        extern uint16_t flag_zzzzzzz_favor_packet, flag_zzzzzzz_favor_order, flag_zzzzzzz_favor_letter;
        extern uint16_t flag_zzzzzzz_favor_rue, flag_zzzzzzz_favor_pax, flag_zzzzzzz_favor_sap;
        extern uint16_t flag_zzzzzzz_favor_stores, flag_zzzzzzz_favor_moon, flag_zzzzzzz_favor_spores;
        extern uint16_t flag_zzzzzzz_favor_herbs, flag_zzzzzzz_favor_lamp, flag_zzzzzzz_favor_pattern;
        extern uint16_t flag_zzzzzzz_favor_net, flag_zzzzzzz_favor_gull, flag_zzzzzzz_favor_dusk;
        extern uint16_t flag_zzz_cider_gil, flag_zzz_visit_herbs, flag_zzz_tools_brush, flag_zzz_tools_hook;
        extern uint16_t flag_zzzz_moon_cutting, flag_zzzzzz_story_val, flag_zzzzzz_story_odo;
        extern uint16_t flag_zzzzz_voice_pearl, flag_zzzzz_voice_reserve, flag_zzzzz_voice_refrain;
        extern uint16_t flag_witness_p20, flag_witness_p21, flag_witness_p22, flag_witness_p23, flag_witness_p25;
        const auto talk = [&](int x, int y) {
            const uint16_t here = To1D(x,y+1);
            gameState.playerLocation = here;
            dialogMenu.clear();
            favors.assert(TileProps::hasTileProp(tiles[here], TileProps::PROP_WALKABLE), true, "open approach");
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(here));
            const auto r = vm.runLocal(slot, here, here-256, EventFacts());
            assertRequest(favors, r, EventRequestKind::None, 0, 0, 0, "local favor");
            std::string speech;
            for (uint8_t i = 0; i < dialogMenu.dialogCount; ++i) speech += textString(dialogText(i));
            return speech;
        };
        resetState(home);
        talk(85,75); talk(21,25); talk(27,29); talk(48,71); talk(124,69);
        for (auto f : {flag_zzzzzzz_favor_packet, flag_zzzzzzz_favor_order, flag_zzzzzzz_favor_letter,
                       flag_zzzzzzz_favor_rue, flag_zzzzzzz_favor_pax})
            favors.assert(getFlagById(gameState, f), true, "initiator is reachable");
        const auto check = [&](int x, int y, uint8_t id, const char *line, uint16_t paid,
                               std::initializer_list<uint16_t> needs) {
            const auto kind = item::ItemKind::Lure;
            const auto count = [&]() { return item::inventoryCount(player.inventory,kind,id); };
            for (auto missing : needs) {
                resetState(home);
                for (auto flag : needs) if (flag != missing) setFlagById(gameState, flag);
                talk(x,y);
                favors.assert(getFlagById(gameState,paid), false, line);
                favors.assert(count(), 0, "missing evidence");
            }
            resetState(home);
            for (auto flag : needs) setFlagById(gameState,flag);
            setFlagById(gameState,flag_zzzzz_voice_pearl);
            item::inventoryAdd(player.inventory,kind,id,item::COUNT_MAX);
            favors.assert(talk(x,y).find("Stack full.") != std::string::npos, true, line);
            favors.assert(getFlagById(gameState,paid), false, "full bag keeps favor open");
            item::inventoryTake(player.inventory,kind,id,1);
            favors.assert(talk(x,y).find(line) != std::string::npos, true, line);
            favors.assert(getFlagById(gameState,paid), true, "favor paid");
            favors.assert(count(),item::COUNT_MAX,line);
            item::inventoryTake(player.inventory,kind,id,1);
            talk(x,y);
            favors.assert(count(),uint8_t(item::COUNT_MAX-1),"repeat visit");
        };
        resetState(home);
        favors.assert(talk(85,75).find("Tobin here.") == 0, true, "parcel sender");
        talk(85,75);
        talk(21,25);
        favors.assert(getFlagById(gameState,flag_zzzzzzz_favor_sap), false, "unsealed parcel");
        setFlagById(gameState,flag_windwatch_bram);
        setFlagById(gameState,flag_signal_bell);
        talk(29,55);
        favors.assert(getFlagById(gameState,flag_zzz_cider_gil), true, "Gil seals parcel");
        favors.assert(talk(21,25).find("Sap lure! Thanks") == 0, true, "delivery reward");
        favors.assert(textString(dialogText(1)).find("Gus needs cider.") == 0, true, "next delivery");
        favors.assert(getFlagById(gameState,flag_zzzzzzz_favor_sap), true, "Gia receives parcel");
        favors.assert(talk(85,75).find("Gia has my parcel.") != std::string::npos,
                      true, "Tobin remembers delivery");
        check(21,25,12,"Sap lure!",flag_zzzzzzz_favor_sap,{flag_zzzzzzz_favor_packet,flag_zzz_cider_gil});
        check(193,109,14,"Honeycomb lure!",flag_zzzzzzz_favor_stores,{flag_zzzzzzz_favor_order,flag_zzzzz_voice_reserve});
        check(27,29,20,"Moonbloom lure!",flag_zzzzzzz_favor_moon,{flag_witness_p25,flag_zzzz_moon_cutting});
        check(66,29,14,"Honeycomb lure!",flag_zzzzzzz_favor_spores,{flag_zzzzzzz_favor_letter,flag_zzzzzz_story_odo});
        check(48,71,15,"Mushroom lure!",flag_zzzzzzz_favor_herbs,{flag_zzz_visit_herbs});
        check(48,47,16,"Battery lure!",flag_zzzzzzz_favor_lamp,{flag_witness_p21,flag_zzz_tools_hook});
        check(183,148,17,"Quartz lure!",flag_zzzzzzz_favor_pattern,{flag_witness_p23,flag_witness_p22,flag_zzz_tools_brush});
        check(214,121,13,"Pearl lure!",flag_zzzzzzz_favor_net,{flag_wind_p5,flag_zzzzzz_story_val});
        check(52,29,18,"Tooth lure!",flag_zzzzzzz_favor_gull,{flag_witness_p20,flag_wind_p5});
        check(149,57,21,"Scale lure!",flag_zzzzzzz_favor_dusk,{flag_zzzzzzz_favor_pax,flag_zzzzz_voice_refrain});
    }
    suite.addTest(favors);

    Test story("Route handoffs, club stamps and the final expedition report");
    {
        extern uint16_t flag_zzzzzz_story_odo, flag_zzzzzz_story_miri, flag_zzzzzz_story_river;
        extern uint16_t flag_zzzzzz_story_val, flag_zzzzzz_story_tess, flag_zzzzzz_story_market;
        extern uint16_t flag_zzzzzz_story_bo, flag_zzzzzz_story_seed, flag_zzz_tools_brush;
        extern uint16_t flag_zzzzzz_story_fay, flag_zzzzzz_story_dot;
        const auto has = [](uint16_t id) { return getFlagById(gameState, id); };
        const auto talk = [&](int x, int y, const char *prefix) {
            const uint16_t here = To1D(x,y+1);
            story.assert(TileProps::hasTileProp(tiles[here], TileProps::PROP_WALKABLE), true, prefix);
            story.assert(TileProps::hasTileProp(tiles[here-256], TileProps::PROP_WALKABLE), false, prefix);
            gameState.playerLocation = here;
            dialogMenu.clear();
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(here));
            const auto r = vm.runLocal(slot, here, here-256, EventFacts());
            assertRequest(story, r, EventRequestKind::None, 0, 0, 0, prefix);
            story.assert(dialogMenu.dialogCount && textString(dialogText(0)).find(prefix) == 0, true, prefix);
        };
        resetState(home);
        talk(66,29,"I am Miri.");
        talk(74,30,"Ask Miri");
        story.assert(has(flag_zzzzzz_story_miri) || has(flag_zzzzzz_story_river), false, "ford locked");
        talk(52,29,"Ferryman Odo");
        story.assert(has(flag_zzzzzz_story_odo), true, "heard ford report");
        talk(66,29,"Safe to cross!");
        story.assert(has(flag_zzzzzz_story_miri) && !has(flag_zzzzzz_story_river), true, "clerk awards River");
        talk(74,30,"River route");
        story.assert(has(flag_zzzzzz_story_river), true, "river stamp");
        talk(74,30,"River route");
        talk(214,121,"I am Tess.");
        talk(197,113,"Find Tess");
        story.assert(has(flag_zzzzzz_story_tess) || has(flag_zzzzzz_story_market), false, "cloth locked");
        talk(98,26,"I am Val.");
        story.assert(has(flag_zzzzzz_story_val), true, "measured bridge");
        talk(214,121,"Eight spans!");
        story.assert(has(flag_zzzzzz_story_tess) && !has(flag_zzzzzz_story_market), true, "clerk awards Market");
        talk(197,113,"Market route");
        story.assert(has(flag_zzzzzz_story_market), true, "market stamp");
        talk(197,113,"Market route");
        talk(183,148,"Lapidary Bo");
        talk(238,150,"Show Bo");
        story.assert(has(flag_zzzzzz_story_bo) || has(flag_zzzzzz_story_seed), false, "Old Seed required");
        setFlagById(gameState, flag_zzz_tools_brush);
        talk(183,148,"Seed in crystal!");
        story.assert(has(flag_zzzzzz_story_bo) && !has(flag_zzzzzz_story_seed), true, "earlier chest counts");
        talk(147,35,"Bo at Crystal B1");
        talk(238,150,"Seed Bank");
        story.assert(has(flag_zzzzzz_story_seed), true, "seed stamp");
        talk(238,150,"Seed Bank");
        talk(97,73,"I am Fay.");
        story.assert(has(flag_zzzzzz_story_fay), false, "Fay waits for the ending");
        setFlagById(gameState, kFlagBetaComplete);
        for (uint8_t i = kFlagShellstoneComplete; i <= kFlagFossilComplete; ++i)
            setFlagById(gameState, i);
        setFlagById(gameState, kFlagStarted);
        talk(77,73,"Gran Dot");
        story.assert(has(flag_zzzzzz_story_dot), false, "must bring report");
        talk(97,73,"Saltwind Bridge!");
        story.assert(has(flag_zzzzzz_story_fay), true, "Fay hands over report");
        talk(77,73,"Welcome home!");
        story.assert(dialogMenu.dialogCount, 5, "homecoming and three invitations");
        story.assert(textString(dialogText(2)).find("Meet six people") == 0, true, "island stories");
        story.assert(textString(dialogText(3)).find("Fill the museum") == 0, true, "naturalist");
        story.assert(textString(dialogText(4)).find("Or duel Lee") == 0, true, "duelist");
        story.assert(has(flag_zzzzzz_story_dot), true, "expedition complete");
        talk(77,73,"Report filed!");
        extern uint16_t flag_witness_stamp;
        talk(97,73,"Eight masters.");
        story.assert(dialogMenu.dialogCount, 2, "a Bay stamp is still missing");
        setFlagById(gameState, flag_wind_stamp);
        talk(97,73,"Eight masters.");
        story.assert(dialogMenu.dialogCount, 3, "all four club stamps recognized");
        setFlagById(gameState, flag_witness_stamp);
        talk(97,73,"Eight masters.");
        story.assert(dialogMenu.dialogCount, 4, "Fay recognizes the six islands");
        story.assert(textString(dialogText(3)).find("Six islands") == 0, true, "island tribute");
    }
    suite.addTest(story);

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
        moon.assert(dialogMenu.dialogCount, 2, "Dawn, then the leaf from Dewcap");
        moon.assert(textString(dialogText(1)).find("A leaf in Dewcap.") == 0, true, "Soli recalls Lin");
        moon.assert(textString(dialogText(0)).find("Dawn at the shrine") == 0, true, "Dawn offered");
        use(152,142);
        moon.assert(has(flag_zzzz_moon_lily), false, "failed storage permits retry");
        companionAllowed = true;
        use(152,142);
        use(152,142);
        moon.assert(has(flag_zzzz_moon_lily), true, "LilyStar joined");
        moon.assert(companionSpecies, 104, "Dawn attracts LilyStar");
        moon.assert(companionRequests, 2, "successful storage closes shrine");
        clearFlagById(gameState,flag_zzzz_moon_best);
        use(120,60);
        moon.assert(textString(dialogText(1)).find("Tell Lin one leaf") == 0, true, "Soli acknowledges the garden");
        use(76,31);
        moon.assert(textString(dialogText(0)).find("A whole garden?") == 0, true, "Lin remembers the leaf");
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
        const auto badge = [&](const char *text, uint8_t pages = 1) {
            gameState.playerLocation = To1D(99,10);
            dispatch(To1D(102,10), To1D(102,9), 0, text, pages);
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
            dispatch(To1D(23,144), To1D(23,145), 0, "Last Refrain", 3);
            echo.assert(textString(dialogText(1)).find("Reverse the arches") != std::string::npos, true, "hint first");
            dispatch(To1D(25,144), To1D(25,145), 0, "Last Refrain", 3);
            echo.assert(textString(dialogText(1)).find("diamond, circle,") == 0, true, "optional full solution");
            step(27,141,0,0,"Take Echo Pearl.");
            step(24,145,149,134);
            step(148,137,145,136);
            step(145,137,136,134);
            step(135,133,132,136,"One echo.");
            step(132,133,132,136,"Start again.");
            step(129,133,132,136,"Start again.");
            echo.assert(has(flag_zzzzz_voice_arches), false, "wrong arch order resets");
            step(135,133,132,136,"One echo.");
            step(129,133,132,136,"Two echoes.");
            step(132,133,132,136,"Chest unlocked!",2);
            step(136,133,145,136);
            step(146,133,152,136);
            step(151,136,145,136);
            step(146,135,152,133);
            step(152,134,148,136);
            dispatch(To1D(148,135), To1D(148,134), 0, "Echo Pearl!", 2);
            dispatch(To1D(148,135), To1D(148,134), 0, "Echo Pearl found.");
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
                step(27,141,149,134,"Tell Ada on Cliff");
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
            step(53,142,152,159); // The entry mat allows an immediate retreat.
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
                dispatch(To1D(149,58), To1D(149,57), 0, "Last Refrain lies",2);
                echo.assert(has(flag_zzzzz_voice_refrain), false,"Carillon does not require bonus");
            }
            pax("Take this Chime!",2);
            pax("Face the pedestal",2);
            bell("Make room or SAVE.",1,false);
            echo.assert(has(flag_zzzzz_voice_chime), true, "retry keeps token");
            companionAllowed = true;
            bell("Chime offered!",2,true);
            bell("Carillon joined!",2,true);
            pax("The eighth note!",2);
            badge("Amber Apple first.",2);
            gameState.playerLocation = To1D(39,136);
            step(40,136,44,144);
            step(44,141,0,0,"Get Amber Apple.");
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
            if (early) badge("Take Echo Pearl.",2);
            else {
                badge("Cellar Key");
                echo.assert(has(flag_zzzzz_voice_key),true,"both bonuses earn Cellar Key at Crystal");
            }
        }
    }
    suite.addTest(echo);


    Test directions("Collection and recovery signs");
    {
        const auto read = [&](uint16_t here, uint16_t target, uint8_t pages, const char *first, const char *last) {
            directions.assert(TileProps::hasTileProp(tiles[here], TileProps::PROP_WALKABLE), true, first);
            gameState.playerLocation = here;
            dialogMenu.clear();
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(here));
            const auto r = vm.runLocal(slot, here, target, EventFacts());
            assertRequest(directions, r, EventRequestKind::None, 0, 0, 0, first);
            directions.assert(dialogMenu.dialogCount, pages, first);
            directions.assert(textString(dialogText(0)).find(first) == 0, true, first);
            directions.assert(textString(dialogText(pages-1)).find(last) != std::string::npos, true, last);
        };
        resetState(home);
        read(To1D(76,78), To1D(75,78), 2, "Shellstone Bay", "sail after Trail.");
        read(To1D(82,80), To1D(82,81), 2, "Market City", "the Market win.");
        read(To1D(113,75), To1D(114,75), 2, "Saltwind Bridge", "Quartz Cut.");
        read(To1D(100,50), To1D(100,49), 2, "Crown Reef", "of Lark.");
        read(To1D(229,152), To1D(229,151), 2, "B3 Crystal Hall", "East for the lift.");
        read(To1D(70,76), To1D(70,75), 4, "KEEP a friend.", "Safe path below.");
        directions.assert(textString(dialogText(2)).find("then party slot 2.") == 0, true, "party swap");
        directions.assert(textString(dialogText(3)).find("Grass for GATHER.") == 0, true, "optional encounters");
        read(To1D(72,74), To1D(73,74), 3, "Collection west.", "you wake if beaten");
        directions.assert(textString(dialogText(1)).find("SAVE in B menu.") == 0, true, "save location");
        setFlagById(gameState, kFlagBetaComplete);
        read(To1D(70,76), To1D(70,75), 1, "Dandelion at box.", "Cloud vs Bay foes.");
    }
    suite.addTest(directions);

    Test roadside("Roadside medicine rooms, mistakes and clean retries");
    {
        extern uint16_t flag_zzz_visit_clinic, flag_zzz_visit_wheel, flag_zzz_visit_herbs;
        extern uint16_t flag_zzz_visit_clinic_best, flag_zzz_visit_wheel_best, flag_zzz_visit_herbs_best;
        extern uint16_t flag_zzz_visit_dirty;
        const auto has = [](uint16_t id) { return getFlagById(gameState, id); };
        const auto act = [&](uint16_t here, uint16_t target, uint16_t dest, const char *line = nullptr, uint8_t pages = 1) {
            const auto label = line ? line : "room travel";
            roadside.assert(TileProps::hasTileProp(tiles[here], TileProps::PROP_WALKABLE), true, label);
            gameState.playerLocation = here;
            dialogMenu.clear();
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(here));
            const auto r = vm.runLocal(slot, here, target, EventFacts());
            assertRequest(roadside, r, dest ? EventRequestKind::Warp : EventRequestKind::None,
                          dest & 255, dest >> 8, 0, label);
            roadside.assert(dialogMenu.dialogCount, uint8_t(line ? pages : 0), label);
            if (line) roadside.assert(textString(dialogText(0)).find(line) == 0, true, label);
        };
        const auto step = [&](uint16_t p, const char *line = nullptr) {
            roadside.assert(TileProps::tileProps(tiles[p]) == TileProps::PRESSURE_PLATE, true, "automatic");
            const bool first = p == To1D(83,136) && !line;
            act(p, p, 0, first ? "Step on five pads." : line, first ? 2 : 1);
        };
        resetState(home);
        act(To1D(47,71), To1D(47,70), 0, "Beat the Trail");
        const uint16_t clinic[] = {To1D(83,136), To1D(84,135), To1D(85,134), To1D(87,134), To1D(89,134)};
        for (uint8_t i = 0; i < 5; ++i) {
            if (i) {
                step(clinic[i], "Clean run lost.");
                roadside.assert(has(flag_zzz_visit_dirty), true, "skipping a pad costs the badge");
                roadside.assert(textString(dialogText(0)).find("Start at circle.") != std::string::npos, true, "restart clue");
                resetState(home);
            }
            for (uint8_t j = 0; j <= i; ++j) step(clinic[j]);
            roadside.assert(has(flag_zzz_visit_dirty), false, "correct sequence");
            step(clinic[i], "Clean run lost.");
            roadside.assert(has(flag_zzz_visit_dirty), true, "repeating a pad costs the badge");
            roadside.assert(textString(dialogText(0)).find("Still get meds.") != std::string::npos, true, "medicine still available");
            resetState(home);
        }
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
                        step(To1D(82,135), "Clean run lost.");
                        for (auto p : {To1D(84,135), To1D(85,134), To1D(87,134), To1D(89,134)}) step(p, "Clean run lost.");
                        act(To1D(89,133), To1D(89,133), 0, "Clean run lost.");
                        if (round == 0) roadside.assert(has(done[room]), false, "wrong order gives no medicine");
                        for (auto p : {To1D(89,134), To1D(87,134), To1D(85,134), To1D(84,135)}) step(p, "Clean run lost.");
                    }
                    step(To1D(83,136));
                    if (!clean) act(To1D(89,133), To1D(89,133), 0, "Clean run lost.");
                    if (round == 0) roadside.assert(has(best[room]), false, "first circle alone gives no badge");
                    for (auto p : {To1D(84,135), To1D(85,134), To1D(87,134), To1D(89,134)}) step(p);
                    act(To1D(89,133), To1D(89,133), vault, result, clean ? 3 : 2);
                } else if (room == 1) {
                    if (!clean) act(To1D(105,135), To1D(105,134), 0, "West first! Retry");
                    for (auto line : {"West 1.", "West 2.", "West 3. Turn the"})
                        act(To1D(98,136), To1D(98,135), 0, line);
                    if (!clean) act(To1D(98,136), To1D(98,135), 0, "Extra turn! Retry");
                    act(To1D(105,135), To1D(105,134), 0, "East 1.");
                    act(To1D(105,135), To1D(105,134), vault, clean ? "East 2. Clean run!" : "Medicine ready!", 2);
                } else {
                    if (!clean) {
                        act(To1D(116,136), To1D(116,137), 0, "Clean run lost.");
                        act(To1D(113,136), To1D(113,135), 0, "Clean run lost.");
                    }
                    act(To1D(116,134), To1D(116,133), 0, "Top awake.");
                    act(To1D(116,136), To1D(116,137), 0, "Bottom awake.");
                    act(To1D(113,136), To1D(113,135), vault, clean ? "Clean run! See" : "Meds ready! Retry");
                }
                roadside.assert(has(done[room]), true, "medicine access");
                roadside.assert(has(best[room]), round != 0, "clean result persists across later mistakes");
                act(To1D(x+13,136), To1D(x+13,136), To1D(x+2,136));
                if (!room) step(To1D(81,136), "Clean run lost.");
                act(To1D(x+1,137), To1D(x+1,137), doors[room]+256);
            }
        }
    }
    suite.addTest(roadside);

    Test museum("Museum discoveries and local clues");
    {
        const auto inspect = [&](uint16_t here, uint16_t target, const char *prefix) {
            museum.assert(TileProps::hasTileProp(tiles[here], TileProps::PROP_WALKABLE), true, prefix);
            gameState.playerLocation = here;
            dialogMenu.clear();
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(here));
            const auto r = vm.runLocal(slot, here, target, EventFacts());
            assertRequest(museum, r, EventRequestKind::None, 0, 0, 0, prefix);
            museum.assert(dialogMenu.dialogCount && textString(dialogText(0)).find(prefix) == 0,
                          true, prefix);
        };
        resetState(home);
        item::inventoryAdd(player.inventory, item::ItemKind::Lure, 2, 255);
        const auto bag = player.inventory;
        inspect(To1D(34,81), To1D(33,81), "I lost");
        inspect(To1D(29,82), To1D(30,82), "Found Old Compass!");
        inspect(To1D(30,81), To1D(30,82), "A rusty anchor");
        inspect(To1D(34,81), To1D(33,81), "The needle");
        inspect(To1D(26,49), To1D(26,48), "That barrel");
        inspect(To1D(32,50), To1D(32,51), "Found a");
        inspect(To1D(32,50), To1D(32,51), "Empty grain");
        inspect(To1D(26,49), To1D(26,48), "Hard as stone");
        inspect(To1D(49,22), To1D(49,21), "Lift the stone");
        inspect(To1D(51,22), To1D(51,21), "Found a");
        inspect(To1D(51,22), To1D(51,21), "A damp stone");
        inspect(To1D(49,22), To1D(49,21), "Old reed spirit");
        inspect(To1D(126,52), To1D(126,51), "One star fell");
        inspect(To1D(119,52), To1D(119,51), "Found a");
        inspect(To1D(119,52), To1D(119,51), "A clouded lens");
        inspect(To1D(126,52), To1D(126,51), "A piece of sky");

        extern uint16_t flag_crystal_complete, flag_fossil_complete, flag_zzz_tools_brush, flag_reliquary_complete;
        inspect(To1D(154,62), To1D(155,62), "Beat Crystal.");
        inspect(To1D(154,58), To1D(154,57), "Beat the Crystal");
        setFlagById(gameState, flag_crystal_complete);
        inspect(To1D(154,58), To1D(154,57), "Found a");
        inspect(To1D(154,58), To1D(154,57), "A cold crystal");
        inspect(To1D(154,62), To1D(155,62), "That feather");
        inspect(To1D(113,10), To1D(113,9), "Beat Fossil. Brush");
        inspect(To1D(119,79), To1D(119,80), "Beat the Fossil");
        inspect(To1D(10,138), To1D(10,137), "Beat Fossil first.");
        inspect(To1D(13,138), To1D(13,137), "Win seven clubs");
        setFlagById(gameState, flag_fossil_complete);
        inspect(To1D(119,79), To1D(119,80), "Need a Brush");
        setFlagById(gameState, flag_zzz_tools_brush);
        inspect(To1D(119,79), To1D(119,80), "Found an");
        inspect(To1D(119,79), To1D(119,80), "Clean bedrock");
        inspect(To1D(113,10), To1D(113,9), "A tooth");
        inspect(To1D(13,138), To1D(13,137), "Found a");
        inspect(To1D(13,138), To1D(13,137), "A dusty shelf");
        inspect(To1D(10,138), To1D(10,137), "Right on time");
        inspect(To1D(92,150), To1D(92,149), "Align the Orrery.");
        inspect(To1D(89,150), To1D(89,149), "Reliquary");
        setFlagById(gameState, flag_reliquary_complete);
        inspect(To1D(89,150), To1D(89,149), "The original");
        inspect(To1D(89,150), To1D(89,149), "A quiet shrine");
        inspect(To1D(92,150), To1D(92,149), "Hear that");
        museum.assert(memcmp(&player.inventory, &bag, sizeof(bag)), 0, "finds leave bag intact");

        resetState(home);
        inspect(To1D(241,115), To1D(241,114), "Empty case");
        museum.assert(textString(dialogText(1)).find("Align the Orrery.") == 0, true, "crown clue");
        setFlagById(gameState, flag_reliquary_complete);
        inspect(To1D(241,115), To1D(241,114), "Reliquary Crown");
        inspect(To1D(245,115), To1D(245,114), "Empty case");
        setFlagById(gameState, flag_fossil_complete);
        inspect(To1D(245,115), To1D(245,114), "Fossil Seal");

        // Badge Hall's south cases read existing progress on demand.
        extern uint16_t flag_zzzzzzzzzzz_museum_compass, flag_zzzzzzzzzzz_museum_seed;
        extern uint16_t flag_zzzzzzzzzzz_museum_idol, flag_zzzzzzzzzzz_museum_fragment;
        extern uint16_t flag_zzzzzzzzzzz_museum_feather, flag_zzzzzzzzzzz_museum_fang;
        extern uint16_t flag_zzzzzzzzzzz_museum_watch, flag_zzzzzzzzzzz_museum_bell;
        extern uint16_t flag_heartseed, flag_woods_seed, flag_shellstone_complete;
        extern uint16_t flag_huskfield_complete, flag_dewcap_complete, flag_crystal_complete;
        extern uint16_t flag_fossil_complete, flag_reliquary_complete;
        const uint16_t exhibits[] = {
            flag_zzzzzzzzzzz_museum_compass, flag_zzzzzzzzzzz_museum_seed,
            flag_zzzzzzzzzzz_museum_idol, flag_zzzzzzzzzzz_museum_fragment,
            flag_zzzzzzzzzzz_museum_feather, flag_zzzzzzzzzzz_museum_fang,
            flag_zzzzzzzzzzz_museum_watch, flag_zzzzzzzzzzz_museum_bell,
            flag_signal_bell, flag_heartseed, flag_shellstone_complete, flag_huskfield_complete,
            flag_dewcap_complete, flag_crystal_complete, flag_fossil_complete, flag_reliquary_complete};
        const char *hints[] = {"Try the anchor at", "Orchard Hills.", "River Forks. Stone", "Starfall. Lens at",
                               "Beat Crystal.", "Beat Fossil. Brush", "Beat Fossil.", "Align the Orrery.",
                               "Ring the bell", "Wake the Heartseed", "Beat the captain", "Beat the captain",
                               "Beat the captain", "Beat the captain", "Beat the captain", "Reliquary"};
        const char *exhibitNames[] = {
            "Old Compass", "Petrified Seed", "Forgotten Idol", "Star Fragment",
            "Crystal Feather", "Ancient Fang", "Pocketwatch", "Gathering Bell",
            "Lighthouse Lens", "Heartseed", "Bay Crest", "Harvest Emblem",
            "Spore Medallion", "Crystal Emblem", "Fossil Seal", "Reliquary Crown"};
        const uint8_t cases[] = {82, 85, 97, 100};
        const char *filled[] = {"Coast and grove", "Expedition case", "Roots and tides", "Peak and hollow"};
        for (int missing = 0; missing <= 16; ++missing) {
            resetState(home);
            for (int i = 0; i < 16; ++i)
                if (i != missing) setFlagById(gameState, exhibits[i]);
            for (int c = 0; c < 4; ++c) {
                const auto x = cases[c];
                inspect(To1D(x,144), To1D(x,145), c == missing / 4 ? hints[missing] : filled[c]);
            }
            inspect(To1D(93,144), To1D(93,145), "Curator Mara");
            museum.assert(dialogMenu.dialogCount, uint8_t(missing == 16 ? 3 : 2),
                          "inscription requires all sixteen exhibits");
            museum.assert(textString(dialogText(1)).find(
                              missing == 16 ? "All 16 on display!" : "Four cases here.") == 0,
                          true, "the dedication replaces the introduction");
            inspect(To1D(242,118), To1D(242,117), "Roll of Honour");
            museum.assert(dialogMenu.dialogCount, uint8_t(missing == 16 ? 3 : 2),
                          "one missing exhibit or the dedication");
            museum.assert(textString(dialogText(1)).find(
                              missing == 16 ? "Master Gatherer" : exhibitNames[missing]) == 0,
                          true, "name the remaining exhibit");
            if (missing < 16)
                museum.assert(getFlagById(gameState, exhibits[missing]), false, "viewing never grants an exhibit");
        }
        resetState(home);
        inspect(To1D(242,118), To1D(242,117), "Roll of Honour");
        museum.assert(dialogMenu.dialogCount, 2, "one lead even when all sixteen are missing");
        museum.assert(textString(dialogText(1)).find("Old Compass") == 0, true, "first missing case");
        setFlagById(gameState, flag_zzzzzzzzzzz_museum_compass);
        inspect(To1D(242,118), To1D(242,117), "Roll of Honour");
        museum.assert(textString(dialogText(1)).find("Crystal Feather") == 0, true, "skip a filled case");
        extern uint16_t flag_tower_champion;
        for (bool market : {false, true}) {
            resetState(home);
            if (market) setFlagById(gameState, kFlagMarketComplete);
            inspect(To1D(51,190), To1D(51,189), "Market News");
            museum.assert(textString(dialogText(0)).find(market ? "We were wrong." : "Captain will win!") != std::string::npos,
                          true, "local news before the first Tower champion");
            setFlagById(gameState, flag_tower_champion);
            inspect(To1D(51,190), To1D(51,189), "Market News");
            museum.assert(dialogMenu.dialogCount, 2, "champion headline replaces both captain stories");
            museum.assert(textString(dialogText(1)).find("Tower champ!") != std::string::npos, true, "Tower headline");
        }
        resetState(home);
        setFlagById(gameState, flag_signal_bell);
        setFlagById(gameState, flag_windwatch_paid);
        inspect(To1D(19,74), To1D(19,73), "All crews safe.");
        museum.assert(textString(dialogText(1)).find("tidal pool") != std::string::npos, true, "pool clue");
        setFlagById(gameState, flag_heartseed);
        setFlagById(gameState, flag_woods_seed);
        inspect(To1D(76,32), To1D(76,31), "I kept this leaf.");
        museum.assert(textString(dialogText(1)).find("Inner Grove") != std::string::npos, true, "grove clue");
        setFlagById(gameState, flag_reliquary_complete);
        inspect(To1D(52,30), To1D(52,29), "Reef Sanctuary");

        // Registry and examiner occupy separate chunks. Neither consumes
        // a lure, and both accept achievements earned before this visit.
        extern uint16_t flag_zzz_cider_apple, flag_zzzzz_voice_pearl, flag_zzzz_moon_cutting;
        extern uint16_t flag_zzz_tools_hook;
        extern uint16_t flag_zzzzzzzzzzzz_guild_pass, flag_zzzzzzzzzzzz_guild_seal;
        extern uint16_t flag_zzzzzzzzzzzz_guild_seed, flag_zzzzzzzzzzzz_guild_moon;
        extern uint16_t flag_zzzzzzzzzzzz_guild_scale;
        const uint16_t registry[] = {flag_fossil_complete, flag_zzz_cider_apple, flag_signal_bell,
            flag_heartseed, flag_zzzzz_voice_pearl, flag_zzzz_moon_cutting, flag_zzz_tools_hook};
        const uint16_t clerk[] = {flag_zzz_tools_brush, flag_reliquary_complete,
            flag_zzzzzzzzzzzz_guild_seed, flag_zzzzzzzzzzzz_guild_moon, flag_zzzzzzzzzzzz_guild_scale};
        const char *missing[] = {"Guild registry", "Reliquary", "Use Old Seed", "Use Moonbloom", "Scale at Grotto."};
        auto sign = [&](const char *hint){ inspect(To1D(94,46), To1D(94,45), hint); };
        auto lark = [&](const char *hint){ inspect(To1D(95,50), To1D(94,50), hint); };
        for (auto absent : registry) {
            resetState(home);
            for (auto id : registry) if (id != absent) setFlagById(gameState, id);
            sign("Guild registry");
            lark("I am Lark");
            museum.assert(getFlagById(gameState, flag_zzzzzzzzzzzz_guild_pass), false, "missing unlock");
        }
        for (uint8_t absent=0; absent<=5; ++absent) {
            resetState(home);
            for (auto id : registry) setFlagById(gameState,id);
            for (uint8_t i=0; i<5; ++i) if (i!=absent) setFlagById(gameState,clerk[i]);
            lark("I am Lark");
            sign("Six sites clear!");
            if (absent<5) {
                lark(absent < 2 ? missing[absent] : "KEEP at boxes.");
                if (absent >= 2) museum.assert(textString(dialogText(3)).find(missing[absent]) != std::string::npos, true, "missing visitor");
                museum.assert(getFlagById(gameState, flag_zzzzzzzzzzzz_guild_seal), false, "no early seal");
                setFlagById(gameState,clerk[absent]);
            }
            lark("KEEP at boxes.");
            museum.assert(textString(dialogText(3)).find("Three rare KEEPs!") == 0, true, "all visitors");
            sign("Six sites clear!");
            lark("Guildmaster");
            museum.assert(getFlagById(gameState, flag_zzzzzzzzzzzz_guild_seal), true, "seal awarded once");
        }
    }
    suite.addTest(museum);


    resetState(home);
    suite.addTest(test);
    runner.addTestSuite(suite);
}
