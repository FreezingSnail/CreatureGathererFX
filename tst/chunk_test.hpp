#pragma once

#include <fstream>
#include <initializer_list>
#include "collection_menu_test.hpp"
#include "../src/creature/QuestCompanion.hpp"
#include "test.hpp"
#include "save_test.hpp"
#include "fxdatatest/flag_operand.hpp"
#include "../src/engine/world/Chunk.hpp"
#include "../src/vm/ScriptVM.hpp"
#include "../fxdata/generated/scripts.hpp"

void ChunkTest(TestSuite &suite) {
    Test test = Test(__func__);
    test.assert(Chunk::MAP_WIDTH_TILES, static_cast<uint16_t>(256), "map width");
    test.assert(Chunk::MAP_HEIGHT_TILES, static_cast<uint16_t>(256), "map height");
    test.assert(Chunk::MAP_CHUNK_TILES, static_cast<uint8_t>(32), "map chunk tile count");
    test.assert(Chunk::MAP_CHUNK_BYTES, static_cast<uint8_t>(64), "map chunk byte count");
    test.assert(Chunk::SCRIPT_SLOT_BYTES, static_cast<uint8_t>(128), "script slot byte count");
    test.assert(Chunk::CHUNKS_PER_ROW, static_cast<uint8_t>(32), "chunks per row");
    test.assert(Chunk::CHUNKS_PER_COLUMN, static_cast<uint8_t>(64), "chunks per column");
    test.assert(Chunk::CHUNK_COUNT, static_cast<uint16_t>(2048), "chunk count");

    test.assert(Chunk::chunkAt(0, 0), static_cast<uint16_t>(0), "origin chunk");
    test.assert(Chunk::chunkAt(24, 0), static_cast<uint16_t>(3), "fourth chunk across");
    test.assert(Chunk::chunkAt(0, 4), static_cast<uint16_t>(32), "second chunk row");
    test.assert(Chunk::chunkAt(24, 4), static_cast<uint16_t>(35), "second row fourth chunk");
    test.assert(Chunk::chunkAt(0, 8), static_cast<uint16_t>(64), "third chunk row");
    test.assert(Chunk::chunkAt(24, 8), static_cast<uint16_t>(67), "third row fourth chunk");
    test.assert(Chunk::chunkAt(0, 12), static_cast<uint16_t>(96), "fourth chunk row");
    test.assert(Chunk::chunkAt(24, 12), static_cast<uint16_t>(99), "fourth row fourth chunk");
    test.assert(Chunk::chunkAt(7, 3), static_cast<uint16_t>(0), "last tile in first chunk");
    test.assert(Chunk::chunkAt(8, 3), static_cast<uint16_t>(1), "x boundary");
    test.assert(Chunk::chunkAt(7, 4), static_cast<uint16_t>(32), "y boundary");
    test.assert(Chunk::chunkAt(8, 4), static_cast<uint16_t>(33), "diagonal boundary");
    test.assert(Chunk::chunkAt(248, 252), static_cast<uint16_t>(2047), "last chunk start");
    test.assert(Chunk::chunkAt(255, 255), static_cast<uint16_t>(2047), "last map tile");
    test.assert(Chunk::chunkOfLocation(To1D(255, 255)),
                static_cast<uint16_t>(2047), "last flat location");
    test.assert(Chunk::validChunkId(2047), true, "final chunk valid");
    test.assert(Chunk::validChunkId(2048), false, "next chunk invalid");

    const uint24_t base = 0x12000;
    test.assert(Chunk::mapChunkAddr(base, 3), static_cast<uint24_t>(base + 192),
                "map chunk 3 uses 64 bytes");
    test.assert(Chunk::mapChunkAddr(base, 2047), static_cast<uint24_t>(base + 131008),
                "last map chunk address");
    test.assert(Chunk::scriptSlotAddr(base, 3), static_cast<uint24_t>(base + 384),
                "script slot 3 uses 128 bytes");
    test.assert(Chunk::scriptSlotAddr(base, 2047), static_cast<uint24_t>(base + 262016),
                "last script slot address does not wrap");
    test.assert(Chunk::scriptSlotAddr(base, 0), base, "blob0 slot");
    test.assert(Chunk::scriptSlotAddr(base, 33), static_cast<uint24_t>(base + 4224),
                "blob33 slot");
    test.assert(Chunk::scriptSlotAddr(base, 65), static_cast<uint24_t>(base + 8320),
                "blob65 slot");
    // The bridge gate precedes the guide in the same chunk.
    test.assert(sizeof(blob585) <= Chunk::SCRIPT_SLOT_BYTES, true, "town door and hints fit");
    test.assert(sizeof(blob618), static_cast<size_t>(126), "bridge gate and guide size");
    test.assert(sizeof(blob611) <= Chunk::SCRIPT_SLOT_BYTES, true, "market and overlook fit");
    test.assert(blob585[0], static_cast<uint8_t>(EventRecordTag::Stand),
                "town door stand");
    test.assert(blob618[0], static_cast<uint8_t>(EventRecordTag::Stand),
                "bridge gate stand");
    test.assert(blob618[4 + blob618[3]], static_cast<uint8_t>(EventRecordTag::Face),
                "guide face");
    test.assert(blob611[0], static_cast<uint8_t>(EventRecordTag::Face),
                "Pella face");
    test.assert(blob611[4 + blob611[3]], static_cast<uint8_t>(EventRecordTag::Face),
                "overlook face");

    test.assert(Chunk::chunkChanged(Chunk::chunkAt(7, 3), Chunk::chunkAt(7, 3)), false,
                "no transition within a chunk");
    test.assert(Chunk::chunkChanged(Chunk::chunkAt(7, 3), Chunk::chunkAt(8, 3)), true,
                "transition at x 8");
    test.assert(Chunk::chunkChanged(Chunk::chunkAt(7, 3), Chunk::chunkAt(7, 4)), true,
                "transition at y 4");
    suite.addTest(test);
}

// Run the packed face script with the real storage backend. A checkpoint
// must publish both the new creature and its claim, or neither.
void BeaconCheckpointTest(TestSuite &suite) {
    using namespace save_test_detail;
    extern uint16_t flag_zz_beacon, flag_zz_buoy;
    Test test(__func__);
    auto start = [&]() {
        fresh();
        gameState = GameState();
        memset(gameState.flags, 0, sizeof(saveState.flags));
        setFlagById(gameState, flag_zz_beacon);
        auto state = snapshot(To1D(27, 76));
        memcpy(state.flags, gameState.flags, sizeof(saveState.flags));
        test.assert(save(state), SaveStep::Done, "issued checkpoint");
        return state;
    };
    auto offer = [&]() {
        dialogMenu.clear();
        gameState.playerLocation = To1D(27, 76);
        ScriptVm().runLocal(blob611, gameState.playerLocation, To1D(27, 77), EventFacts());
        return getFlagById(gameState, flag_zz_buoy);
    };
    const int32_t cuts[] = {0, SAVE_ERASE_CUT, SAVE_SNAPSHOT_END_CUT,
        SAVE_MID_RECORD_CUT, SAVE_RECORDS_END_CUT, SAVE_HEADER_END_CUT,
        SAVE_COMMIT_CUT - 1, SAVE_COMMIT_CUT, SAVE_SEQUENCE_END_CUT};
    for (auto cut : cuts) {
        auto state = start();
        test.assert(offer(), true, "first claim");
        memcpy(state.flags, gameState.flags, sizeof(saveState.flags));
        flashFakeSetWriteLimit(cut);
        save(state);
        flashFakeSetWriteLimit(-1);
        test.assert(storeBoot(state), true, "reboot");
        memcpy(gameState.flags, state.flags, sizeof(saveState.flags));
        StoreRecord record;
        const bool committed = cut >= SAVE_COMMIT_CUT;
        test.assert(getFlagById(gameState, flag_zz_buoy), committed, "claim follows commit");
        test.assert(storeRead(0, record) && record.id == (committed ? 91 : 255), true, "record follows commit");
        test.assert(offer(), true, "retry or recognize existing claim");
        test.assert(storeRead(0, record) && record.id == 91 && levelFromExp(record.exp) == 5, true, "BuoyBud joins");
        test.assert(storeRead(1, record) && record.id == 255, true, "no duplicate");
    }
    auto state = start();
    uint8_t slot;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        test.assert(storeAdd(creature(), slot), true, "populate collection");
        if (i == 15) test.assert(offer(), false, "full pending index preserves Beacon");
        if (i % 16 == 15) test.assert(save(state), SaveStep::Done, "publish batch");
    }
    test.assert(offer(), false, "full collection preserves Beacon");
    test.assert(storeRemove(127), true, "make room");
    test.assert(offer(), true, "retry after making room");
    dialogMenu.clear();
    memset(gameState.flags, 0, sizeof(saveState.flags));
    fresh();
    suite.addTest(test);
}

// One persistent run per starter. Replay the shipping VM handlers directly:
// movement, combat and the acquisition paths for ordinary species are separate
// proofs. Only the four special offers can add their respective companions.
void OneSaveQuestTest(TestSuite &suite) {
    Test test("All starters: 40 quests, museum and 128 species on one save");
    constexpr uint8_t quests = 40;
    constexpr uint8_t exhibits = questPagesCount - quests;
    static_assert(exhibits == 16, "expected museum catalog");
    extern uint16_t flag_zzzzzzzz_trial_water;
    constexpr uint8_t chosen = 4, trainerWin = 3;
    uint8_t directory[questPagesCount * 8] = {};
    std::ifstream bank("fxdata/generated/questPages.bin", std::ios::binary);
    std::ifstream scripts("fxdata/generated/scripts.bin", std::ios::binary);
    bank.read(reinterpret_cast<char *>(directory), sizeof(directory));
    test.assert(bool(bank && scripts), true, "generated quest directory and VM image");
    if (!bank || !scripts) { suite.addTest(test); return; }
    const auto oldBase = fxDataFake::dataBase;
    uint8_t backup[sizeof(directory)];
    memcpy(backup, fxDataFake::dataBytes, sizeof(backup));
    ScriptVm vm;
    uint8_t bytes[128] = {};
    auto slot = [&](uint16_t index) {
        dialogMenu.clear();
        scripts.seekg(Chunk::scriptSlotOffset(index));
        scripts.read(reinterpret_cast<char *>(bytes), sizeof(bytes));
        test.assert(bool(scripts), true, "packed event slot");
        return bytes;
    };
    // Identify an interaction by its target. The VM prefers stand over face
    // for the paired entrances. Individual approach paths are tested in testvm.
    struct Point { uint8_t x, y; };
    auto visit = [&](std::initializer_list<Point> route) {
        for (auto p : route) {
            const auto tile = To1D(p.x, p.y);
            gameState.playerLocation = tile;
            vm.runLocal(slot(Chunk::chunkOfLocation(tile)), tile, tile, EventFacts());
        }
    };
    auto checkpoint = [&]() {
        uint8_t flags[sizeof(saveState.flags)];
        memcpy(flags,gameState.flags,sizeof(flags));
        SaveController::begin(GameState_t::WORLD);
        for (int i=0; i<256 && gameState.state==GameState_t::SAVING; ++i) SaveController::advance();
        test.assert(gameState.state,GameState_t::WORLD,"save completed");
        memset(gameState.flags,0,sizeof(flags));
        memset(&worldProgress(),0,sizeof(WorldProgress));
        player = Player();
        test.assert(SaveController::load(),true,"reload committed save");
        test.assert(memcmp(gameState.flags,flags,sizeof(flags)),0,"all story bytes round-trip");
    };
    // Exercise every discovery against its actual packed handler before the full campaign.
    const Point discoveries[] = {
        {0,0}, {63,78}, {29,75}, {29,55}, {40,133}, {19,73}, {27,77}, {76,31},
        {17,73}, {147,35}, {22,9}, {54,9}, {70,9}, {86,9}, {120,60}, {149,57},
        {124,69}, {102,9}, {52,29}, {76,31}, {98,26}, {147,35}, {116,9}, {97,73},
        {85,75}, {21,25}, {156,142}, {27,29}, {48,71}, {67,64}, {102,46}, {214,121},
        {99,57}, {124,69}, {82,141}, {85,141}, {90,141}, {93,141}, {98,141}, {44,77},
        {226,110}, {228,110}, {230,110}, {232,110}, {239,110}, {241,110}, {243,110}, {245,110},
        {226,114}, {228,114}, {230,114}, {232,114}, {239,114}, {241,114}, {243,114}, {245,114}
    };
    static_assert(sizeof(discoveries) / sizeof(Point) == questPagesCount, "every quest has a start");
    save_test_detail::fresh();
    gameState.state = GameState_t::WORLD;
    memset(gameState.flags, 0, sizeof(saveState.flags));
    for (uint8_t i = 0; i < questPagesCount; ++i) {
        const uint8_t bit = questStartBit + i;
        const uint8_t mask = 1u << (bit & 7);
        gameState.flags[bit >> 3] &= ~mask;
        for (uint8_t attempt = 0; attempt < 2; ++attempt) {
            if (i == 0) vm.runGlobal(slot(Chunk::GLOBAL_SCRIPT_SLOT_BASE), EventFacts());
            else {
                const auto target = To1D(discoveries[i].x, discoveries[i].y);
                // Fossil's stair shares a body between face and stand. Each must discover it independently.
                const bool stand = i == 22 && attempt == 1;
                if (stand) gameState.flags[bit >> 3] &= ~mask;
                const auto from = stand ? target : To1D(discoveries[i].x, discoveries[i].y + 1);
                gameState.playerLocation = from;
                vm.runLocal(slot(Chunk::chunkOfLocation(from)), from, target, EventFacts());
            }
            test.assert(bool(gameState.flags[bit >> 3] & mask), true, "discovery " + std::to_string(i));
        }
    }
    checkpoint();
    const uint8_t starters[] = {0,3,6};
    const uint8_t companions[] = {91,67,116,104};
    for (uint8_t choice=0; choice<3; ++choice) {
        save_test_detail::fresh();
        player = Player();
        gameState.state = GameState_t::WORLD;
        memset(gameState.flags,0,sizeof(saveState.flags));
        memset(&worldProgress(),0,sizeof(WorldProgress));
        SaveController::seedEmptyParty();
        LureZone::boxReset();
        visit({{81,77}});
        const auto partnerBox = vm.runLocal(slot(Chunk::chunkOfLocation(To1D(35,98))),
                                             To1D(35,98), To1D(35,97), EventFacts());
        test.assert(partnerBox.kind, uint8_t(EventRequestKind::PickerStarter), "one-use indoor box");
        fxDataFake::dataBase = Rewards::offerSpecies;
        memcpy(fxDataFake::dataBytes,starters,sizeof(starters));
        fxDataFake::dataBytes[Rewards::offerLevel - Rewards::offerSpecies] = 3;
        uint8_t assigned = 255;
        test.assert(LureZone::boxCommit({2,0,choice,starters[choice]},assigned),
                    LureZone::BoxResult::Stored,"guide gift funds starter");
        vm.runGlobal(slot(Chunk::GLOBAL_SCRIPT_SLOT_BASE+chosen),EventFacts());
        auto win = [&](uint8_t row) {
            EventFacts facts;
            facts.trainer = row;
            vm.runGlobal(slot(Chunk::GLOBAL_SCRIPT_SLOT_BASE+trainerWin),facts);
        };
        // Trail, Field Clinic, Harbor watch, Beacon, and the two cider rooms.
        visit({{85,75},{63,78},{48,71}});
        win(92);
        visit({{47,70},{83,136},{84,135},{85,134},{87,134},{89,134},{89,133},{22,9},
               {29,75},{38,9},{19,73},{23,216},{19,73},{27,77}});
        win(0); win(88);
        visit({{29,55},{30,54},{19,136},{21,134},{18,133},{23,133},{39,135},{34,136},
               {35,134},{40,133},{40,136},{44,141},{42,143},{46,143},{29,55},{22,53}});
        checkpoint();
        // River Forks, Rootheart, Market and the Seed Bank.
        visit({{21,25},{27,29},{52,29},{59,24},{98,135},{98,135},{98,135},{105,134},
               {105,134},{54,9}});
        win(38);
        visit({{66,29},{74,30},{71,215},{76,31},{109,26},{116,133},{116,137},{113,135},
               {70,9},{98,26}});
        win(15);
        visit({{193,109},{214,121},{197,113},{86,9},{151,34},{50,134},{52,134},{53,133},
               {54,135},{56,137},{56,134},{57,133}});
        win(49);
        visit({{183,148},{238,150}});
        win(10);
        // Echo Vault, its bonus, Hidden Constellation, then Chime and the Orrery.
        visit({{149,57},{151,57},{135,133},{129,133},{132,133},{136,133},{146,135},
               {152,134},{148,134},{149,133},{27,141},{24,141},{21,141},{24,141},{27,141},
               {102,9},{124,69},{149,57},{152,158},{55,141},{57,141},{58,143},{60,143},
               {54,143},{124,69},{149,165},{111,165}});
        win(31);
        // Postgame island circuit, salvage, Moon Garden, Dawn and remaining favors.
        visit({{97,73},{77,73},{99,57},{67,64},{71,44},{102,46},{54,41},{66,135},
               {70,135},{72,133},{48,47},{123,56},{131,141},{134,141},{141,141},
               {144,141},{156,142},{149,144},{145,144},{140,144},{135,144},{120,60},
               {123,56},{131,141},{134,141},{141,141},{144,141},{152,142},{44,77},
               {48,71},{52,29},{27,29},{183,148}});
        // Cistern, hidden grove and the five Huskfield desks.
        visit({{110,210},{10,142},{10,142},{13,141},{14,143},{14,143},{16,141},
               {141,212},{22,152},{21,151},{22,148},{23,149},{25,149},{24,151},
               {26,153},{27,152},{28,151},{27,150},{28,149},
               {82,141},{85,141},{90,141},{93,141},{98,141}});
        checkpoint();
        test.assert(getFlagById(gameState, flag_zzzzzzzz_trial_water),
                    true, "cistern flag remains earned");
        visit({{27,77},{22,53},{149,165},{152,142}});
        StoreRecord row;
        for (uint8_t i=0;i<4;++i)
            test.assert(storeRead(i+1,row) && row.id==companions[i] && levelFromExp(row.exp)==5,
                        true,"one companion in each slot");
        test.assert(storeRead(5,row) && row.id==255,true,"reload blocks duplicate offers");
        // Exercise the store and journal independently of encounter balance.
        for (uint8_t id=0; id<128; ++id) {
            if (id==starters[choice] || isQuestCompanion(id)) continue;
            row=save_test_detail::creature();
            row.id=id;
            test.assert(storeAdd(row,assigned),true,"each remaining species fits");
            if (assigned%16==15) checkpoint();
        }
        test.assert(player.party[0].id,starters[choice],"starter remains in party");
        test.assert(storeAdd(row,assigned),false,"collection is full");
        // Find all eight artifacts with full storage. The other eight
        // exhibits use story flags already earned on the campaign route.
        visit({{32,51},{89,149},{119,80},{13,137},{119,51},{154,57},{51,21},{30,82}});
        checkpoint();
        visit({{30,82},{93,145}});
        bool seen[128]={};
        for (uint8_t i=0;i<128;++i) {
            test.assert(storeRead(i,row) && row.id<128 && !seen[row.id],true,"distinct occupied slot");
            if(row.id<128) seen[row.id]=true;
            test.assert(speciesStatus(i),uint8_t('O'),"compendium owned after reload");
        }
        fxDataFake::dataBase = questPages;
        memcpy(fxDataFake::dataBytes,directory,sizeof(directory));
        collection_menu_test_detail::closeWorldMenu();
        auto press=[](uint8_t key){collectionMenuWorldInput(key,true,LureZone::inventory());};
        press(INVENTORY_MENU_B); press(INVENTORY_MENU_DOWN); press(INVENTORY_MENU_DOWN);
        press(INVENTORY_MENU_A); press(INVENTORY_MENU_RIGHT);
        for (uint8_t i=0;i<questPagesCount;++i) {
            const auto *entry=directory+8*i;
            uint8_t count=0;
            while(count<7 && entry[count+1]!=255) ++count;
            if (i>=quests) test.assert(count,uint8_t(1),"one milestone per exhibit");
            collectionMenuWorldDraw(LureZone::inventory());
            test.assert(fxDataFake::lastDataAddress,questPages+sizeof(directory)+(entry[0]+count)*1024UL,
                        i<quests ? "completed quest "+std::to_string(i+1) : "exhibit "+std::to_string(i+1-quests));
            press(INVENTORY_MENU_DOWN);
        }
        collection_menu_test_detail::closeWorldMenu();
    }
    fxDataFake::dataBase=oldBase;
    memcpy(fxDataFake::dataBytes,backup,sizeof(backup));
    memset(gameState.flags,0,sizeof(saveState.flags));
    dialogMenu.clear();
    player = Player();
    LureZone::boxReset();
    save_test_detail::fresh();
    suite.addTest(test);
}

void ChunkSuite(TestRunner &runner) {
    TestSuite suite = TestSuite("Chunk Suite");
    ChunkTest(suite);
    BeaconCheckpointTest(suite);
    OneSaveQuestTest(suite);
    runner.addTestSuite(suite);
}
