#pragma once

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
    // Sample actual Open Bay slots. Starter Town has both guarded door
    // and box events. The bridge gate precedes the guide in the same chunk.
    test.assert(sizeof(blob585), static_cast<size_t>(125), "town door and box size");
    test.assert(sizeof(blob618), static_cast<size_t>(112), "bridge gate and guide size");
    test.assert(sizeof(blob611) <= Chunk::SCRIPT_SLOT_BYTES, true, "market, station and overlook fit");
    test.assert(blob611[77], static_cast<uint8_t>(EventRecordTag::Face), "overlook face");
    test.assert(blob585[0], static_cast<uint8_t>(EventRecordTag::Stand),
                "town door stand");
    test.assert(blob618[0], static_cast<uint8_t>(EventRecordTag::Stand),
                "bridge gate stand");
    test.assert(blob618[4 + blob618[3]], static_cast<uint8_t>(EventRecordTag::Face),
                "guide face");
    test.assert(blob611[0], static_cast<uint8_t>(EventRecordTag::Face),
                "Pella face");
    test.assert(blob611[4 + blob611[3]], static_cast<uint8_t>(EventRecordTag::Face),
                "Shellstone station face");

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
        memset(gameState.flags, 0, sizeof(FLAG_BIT_ARRAY));
        setFlagById(gameState, flag_zz_beacon);
        auto state = snapshot(To1D(27, 76));
        memcpy(state.flags, gameState.flags, sizeof(FLAG_BIT_ARRAY));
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
        memcpy(state.flags, gameState.flags, sizeof(FLAG_BIT_ARRAY));
        flashFakeSetWriteLimit(cut);
        save(state);
        flashFakeSetWriteLimit(-1);
        test.assert(storeBoot(state), true, "reboot");
        memcpy(gameState.flags, state.flags, sizeof(FLAG_BIT_ARRAY));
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
    memset(gameState.flags, 0, sizeof(FLAG_BIT_ARRAY));
    fresh();
    suite.addTest(test);
}

void ChunkSuite(TestRunner &runner) {
    TestSuite suite = TestSuite("Chunk Suite");
    ChunkTest(suite);
    BeaconCheckpointTest(suite);
    runner.addTestSuite(suite);
}
