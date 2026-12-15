#pragma once

#include "test.hpp"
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
    // Packet .8 wire prefixes (fxdata/generated/scripts.hpp): blob0 is the
    // two guarded dormant stand records, blob33 is door stand + rest/guide
    // face records, blob65 is the return-door stand record. Each begins
    // with a stand record tag (event format, not a legacy opcode).
    // A12: every flag guard/set/clear carries a two-byte (saved byte, bit
    // mask) operand pair instead of one bit index, so each blob grows by
    // exactly its flag operand count: blob0 22 + 2 = 24, blob33 66 + 5 = 71,
    // blob65 8 + 0 = 8. LS8 first-town station cues add four bytes to the
    // guide face record body (three started pages plus the pre-starter
    // wording), so blob33 grows from 71 to 75. The saved allocation (flag n
    // = bit n%8 of byte n/8) and therefore the save encoding is unchanged.
    test.assert(sizeof(blob0), static_cast<size_t>(24), "generated blob0 prefix size");
    test.assert(sizeof(blob33), static_cast<size_t>(75), "generated blob33 prefix size");
    test.assert(sizeof(blob65), static_cast<size_t>(8), "generated blob65 prefix size");
    test.assert(blob0[0], static_cast<uint8_t>(EventRecordTag::Stand),
                "generated blob0 first record tag");
    test.assert(blob33[0], static_cast<uint8_t>(EventRecordTag::Stand),
                "generated blob33 first record tag");
    test.assert(blob65[0], static_cast<uint8_t>(EventRecordTag::Stand),
                "generated blob65 first record tag");

    test.assert(Chunk::chunkChanged(Chunk::chunkAt(7, 3), Chunk::chunkAt(7, 3)), false,
                "no transition within a chunk");
    test.assert(Chunk::chunkChanged(Chunk::chunkAt(7, 3), Chunk::chunkAt(8, 3)), true,
                "transition at x 8");
    test.assert(Chunk::chunkChanged(Chunk::chunkAt(7, 3), Chunk::chunkAt(7, 4)), true,
                "transition at y 4");
    suite.addTest(test);
}

void ChunkSuite(TestRunner &runner) {
    TestSuite suite = TestSuite("Chunk Suite");
    ChunkTest(suite);
    runner.addTestSuite(suite);
}
