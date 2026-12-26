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
    resetState(home);
    suite.addTest(test);
    runner.addTestSuite(suite);
}
