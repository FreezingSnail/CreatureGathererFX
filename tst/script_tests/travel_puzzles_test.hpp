#pragma once

#include "warp_test.hpp"
#include "../../src/engine/world/TileProps.hpp"
#include "../../src/engine/world/ClubDoors.hpp"
#include <queue>

// Test the packed terrain and VM together. A valid script attached to a
// non-plate, or a path around the puzzle, must fail even when the text fits.
inline void TravelPuzzlesTest(TestRunner &runner) {
    using namespace event_fixture_detail;
    extern uint16_t flag_zzz_tools_west, flag_zzz_tools_east;
    extern uint16_t flag_reliquary_complete, flag_heartseed;
    TestSuite suite("Watercourses, dials and ferry approaches");
    std::vector<uint16_t> tiles(65536);
    std::ifstream file("fxdata/generated/raw_map.bin", std::ios::binary);
    file.read(reinterpret_cast<char *>(tiles.data()), tiles.size()*2);
    Test terrain("Both shortcuts are choices and the centre has no bypass");
    terrain.assert(bool(file), true, "raw_map.bin present");
    const auto walkable = [&](uint16_t p) {
        return TileProps::hasTileProp(tiles[p], TileProps::PROP_WALKABLE);
    };
    const auto plate = [&](uint16_t p) {
        return TileProps::tileProps(tiles[p]) == TileProps::PRESSURE_PLATE;
    };
    Test meadow("The clinic door is reachable without crossing the grass");
    uint16_t at = To1D(68,76);
    for (const char move : std::string("DLLLLDDLLLLLLLLLLLUULULLLLUUUULUU")) {
        at += move == 'D' ? 256 : move == 'U' ? -256 : -1;
        meadow.assert(walkable(at) && !TileProps::hasTileProp(tiles[at],TileProps::PROP_ENCOUNTER),
                      true, "no encounter roll on the lower path");
        meadow.assert(plate(at), at == To1D(47,70), "only the clinic door can trigger a script");
    }
    meadow.assert(at, To1D(47,70), "reach the clinic");
    suite.addTest(meadow);
    // Reach the protected tile by walking only, stopping on the puzzle
    // gates. No other warp may be assumed to take the player through.
    const auto bypass = [&](uint16_t from, uint16_t to, uint16_t gate, uint16_t other) {
        std::vector<bool> seen(65536);
        std::queue<uint16_t> work;
        work.push(from);
        while (!work.empty()) {
            const uint16_t p = work.front();
            work.pop();
            if (seen[p] || !walkable(p) || p == gate || p == other) continue;
            if (p == to) return true;
            seen[p] = true;
            if (p % 256) work.push(p-1);
            if (p % 256 < 255) work.push(p+1);
            if (p >= 256) work.push(p-256);
            if (p < 65280) work.push(p+256);
        }
        return false;
    };
    terrain.assert(bypass(To1D(61,218), To1D(71,215), To1D(69,217), To1D(73,217)),
                   false, "dry roots block the Heartseed");
    terrain.assert(bypass(To1D(100,171), To1D(111,165), To1D(111,167), To1D(111,167)),
                   false, "the Orrery needs its centre gate");
    for (uint8_t x : {69,73}) {
        terrain.assert(bypass(To1D(61,218), To1D(x,218), To1D(69,217), To1D(73,217)),
                       true, "both sluices reachable before watering");
    }
    suite.addTest(terrain);

    ScriptVm vm = {};
    auto step = [&](Test &test, uint8_t x, uint8_t y, const char *text, int tx=0, int ty=0) {
        const uint16_t p = To1D(x,y);
        uint8_t slot[128];
        if (!loadSlot(test, Chunk::chunkOfLocation(p), slot)) return;
        test.assert(plate(p), true, "actual pressure tile");
        dialogMenu.clear();
        const auto result = vm.runLocal(slot,p,p,EventFacts());
        assertRequest(test,result,tx ? EventRequestKind::Warp : EventRequestKind::None,
                      tx,ty,0,"step and destination");
        if (tx) test.assert(walkable(To1D(tx,ty)),true,"safe landing");
        std::string speech;
        for (int i=0;i<dialogMenu.dialogCount;++i) speech += textString(dialogText(i));
        test.assert(text ? speech.find(text) != std::string::npos : speech.empty(),true,
                    text ? text : "no extra prompt");
    };
    Test root("Either sluice, a dry retreat and a fresh leaf");
    for (bool east : {false,true}) {
        resetState(To1D(71,220));
        step(root,east ? 73 : 69,217,east ? "East root drinks" : "West root drinks",east ? 72 : 70,216);
        root.assert(getFlagById(gameState,flag_heartseed),false,"water alone is not a bloom");
        step(root,71,217,"Back to the fork",71,220);
        step(root,east ? 69 : 73,217,"leaf uncurls",east ? 70 : 72,216);
        step(root,71,215,"fresh leaf",79,25);
        root.assert(getFlagById(gameState,flag_heartseed),true,"bloom recorded");
    }
    suite.addTest(root);

    Test sky("Either dial order, repeated dial, reset and return");
    for (bool east : {false,true}) {
        resetState(To1D(140,124));
        // The winches and dials use the same two room-local bits.
        setFlagById(gameState,flag_zzz_tools_west);
        setFlagById(gameState,flag_zzz_tools_east);
        uint8_t slot[128];
        if (!loadSlot(sky,Chunk::chunkOfLocation(To1D(140,124)),slot)) break;
        assertRequest(sky,vm.runLocal(slot,To1D(140,124),0xffff,EventFacts()),
                      EventRequestKind::Warp,100,171,0,"Orrery arrival");
        sky.assert(getFlagById(gameState,flag_zzz_tools_west) ||
                   getFlagById(gameState,flag_zzz_tools_east),false,"winch state reset");
        step(sky,111,167,"West is dark",111,168);
        for (int i=0;i<2;++i) step(sky,east ? 113 : 109,167,east ? "west dial" : "east dial");
        step(sky,111,167,east ? "West is dark" : "East is dark",111,168);
        sky.assert(getFlagById(gameState,flag_reliquary_complete),false,"three lights are insufficient");
        step(sky,east ? 109 : 113,167,"Go up the centre");
        step(sky,111,167,"* * *     * * *");
        sky.assert(dialogMenu.dialogCount,1,"six lights stay for a full press");
        step(sky,111,165,"Six islands glow",127,71);
        sky.assert(getFlagById(gameState,flag_reliquary_complete),true,"chart completed");
        sky.assert(getFlagById(gameState,flag_zzz_tools_west) ||
                   getFlagById(gameState,flag_zzz_tools_east),false,"dial state cleared");
        step(sky,111,167,nullptr);
    }
    suite.addTest(sky);

    Test changes("A visible homecoming for each solved room");
    extern uint16_t flag_zzzzzzz_favor_lamp, flag_zzzzzzzz_trial_cargo;
    const auto art = [&](uint8_t x, uint8_t y) {
        return worldDoorTile(tiles[To1D(x,y)], gameState.flags);
    };
    const auto stars = [&]() {
        int result = 0;
        for (uint8_t y : {77,78}) for (uint8_t x = 124; x <= 127; ++x) {
            const uint16_t word = art(x,y);
            changes.assert(TileProps::hasTileProp(word,TileProps::PROP_WALKABLE),
                           false,"the reflection stays in the water");
            result += TileProps::tileId(word) == 475;
        }
        return result;
    };
    resetState(To1D(125,75));
    changes.assert(stars(),1,"one reflection before alignment");
    changes.assert(art(67,61),uint16_t(607),"Windward lamp unlit");
    changes.assert(art(76,24),uint16_t(31),"shrub by the stump");
    setFlagById(gameState,flag_reliquary_complete);
    changes.assert(stars(),6,"six lights before winning Fossil");
    changes.assert(art(67,61),uint16_t(607),"Orrery leaves the lamp alone");
    setFlagById(gameState,flag_zzzzzzz_favor_lamp);
    changes.assert(art(67,61),uint16_t(475),"Moss lights Una's lamp");
    setFlagById(gameState,flag_heartseed);
    changes.assert(art(76,24),uint16_t(427),"flower by the stump");
    changes.assert(art(75,31),uint16_t(427),"Lin sees the flowers too");
    changes.assert(art(77,31),uint16_t(427),"matching flowers");
    const auto hold = [&](uint16_t from, uint16_t target) {
        uint8_t slot[128];
        if (!loadSlot(changes,Chunk::chunkOfLocation(from),slot)) return;
        dialogMenu.clear();
        gameState.playerLocation = from;
        vm.runLocal(slot,from,target,EventFacts());
    };
    setFlagById(gameState,flag_zzz_tools_west);
    hold(To1D(54,41),0xffff);
    changes.assert(art(68,135),uint16_t(363),"gangway starts raised even after the dials");
    changes.assert(walkable(To1D(65,136)),true,"exit side clear");
    for (int x=65;x<=71;++x)
        changes.assert(walkable(To1D(x,133)),true,"long path open for an early east winch");
    hold(To1D(66,136),To1D(66,135));
    changes.assert(art(68,135),TileProps::packTile(357,TileProps::PROP_WALKABLE),
                   "west winch lowers the short gangway");
    for (int x=67;x<=69;++x)
        changes.assert(TileProps::hasTileProp(art(x,135),TileProps::PROP_WALKABLE),
                       true,"short path leads to east winch");
    hold(To1D(69,135),To1D(70,135));
    changes.assert(getFlagById(gameState,flag_zzzzzzzz_trial_cargo),true,"clean winches retained");
    hold(To1D(54,41),0xffff);
    changes.assert(art(68,135),uint16_t(363),"gangway resets with the room");
    suite.addTest(changes);

    Test ferries("One-way warning before each ferry, quiet after the local win");
    struct Pier { uint8_t x,y,flag; const char *to; };
    for (const Pier &p : {Pier{124,36,kFlagMarketComplete,"Starter Town"},
                          Pier{227,156,kFlagCrystalComplete,"Shellstone Bay"},
                          Pier{114,80,kFlagFossilComplete,"River Forks"},
                          Pier{113,81,kFlagFossilComplete,"River Forks"}}) {
        resetState(To1D(p.x,p.y));
        step(ferries,p.x,p.y,p.to);
        ferries.assert(dialogMenu.dialogCount,3,"destination, return gate and boarding action");
        ferries.assert(textString(dialogText(2)).find("A to sail") != std::string::npos,true,"explicit action");
        setFlagById(gameState,p.flag);
        step(ferries,p.x,p.y,nullptr);
    }
    suite.addTest(ferries);
    Test voices("Island voices starts at either port without an examiner visit");
    extern uint16_t flag_quest_start_39, flag_witness_stamp;
    extern uint16_t flag_witness_p20, flag_witness_p21, flag_witness_p22;
    extern uint16_t flag_witness_p23, flag_witness_p24, flag_witness_p25;
    struct Speaker { uint8_t x, y; uint16_t credit; const char *clue; };
    // Cliff Walk trio followed by the Orchard Hills trio, in card order.
    const Speaker speakers[] = {
        {67,64,flag_witness_p21,"Find Una"}, {71,44,flag_witness_p22,"Find Eli"},
        {48,47,flag_witness_p24,"Find Moss"}, {102,46,flag_witness_p23,"Find Pia"},
        {99,57,flag_witness_p20,"Find Ivo"}, {120,60,flag_witness_p25,"Find Soli"},
    };
    const auto talk = [&](uint16_t from, uint16_t target) {
        dialogMenu.clear();
        gameState.playerLocation = from;
        uint8_t slot[128];
        if (!loadSlot(voices, Chunk::chunkOfLocation(from), slot)) return std::string{};
        assertRequest(voices, vm.runLocal(slot,from,target,EventFacts()),
                      EventRequestKind::None,0,0,0,"face island speaker or examiner");
        std::string speech;
        for (int i=0;i<dialogMenu.dialogCount;++i) speech += textString(dialogText(i));
        return speech;
    };
    const auto visit = [&](const Speaker &s) {
        voices.assert(talk(To1D(s.x,s.y+1),To1D(s.x,s.y)).empty(),false,"speaker replies");
        voices.assert(getFlagById(gameState,flag_quest_start_39),true,"discover card 40");
        voices.assert(getFlagById(gameState,s.credit),true,"speaker credited");
        voices.assert(getFlagById(gameState,flag_witness_stamp),false,"award waits for examiner");
    };
    const auto examiner = [&]() { return talk(To1D(44,76),To1D(44,77)); };
    for (const Speaker &first : speakers) {
        resetState(To1D(first.x,first.y+1));
        voices.assert(getFlagById(gameState,flag_quest_start_39),false,"card starts hidden");
        visit(first);
    }
    for (uint8_t start : {0,3}) {
        // Omit each voice in turn, then take a full trip before visiting the desk.
        for (uint8_t missing=0;missing<=6;++missing) {
            resetState(To1D(44,76));
            for (uint8_t i=0;i<6;++i) {
                const uint8_t index = (start+i)%6;
                if (index != missing) visit(speakers[index]);
            }
            if (missing < 6) {
                voices.assert(examiner().find(speakers[missing].clue) != std::string::npos,
                              true,"examiner names the missing speaker");
                voices.assert(getFlagById(gameState,flag_witness_stamp),false,"five cannot claim");
                continue;
            }
            voices.assert(examiner().find("Correspondent!") != std::string::npos,true,"award named");
            voices.assert(getFlagById(gameState,flag_witness_stamp),true,"examiner awards stamp");
            voices.assert(examiner().find("already earned.") != std::string::npos,true,"repeat receipt");
            voices.assert(dialogMenu.dialogCount,1,"one repeat page");
            voices.assert(getFlagById(gameState,flag_witness_stamp),true,"stamp retained");
        }
    }
    suite.addTest(voices);
    runner.addTestSuite(suite);
}
