#pragma once
#include "warp_test.hpp"
#include "../../src/engine/world/ClubDoors.hpp"
#include <array>
#include <algorithm>
#include <map>
#include <tuple>

// Traverse the shipping terrain through the real local interpreter. Facing can
// be changed independently, so A is tried in all four directions. A member
// Train edge assumes a win and records the same defeated bit as World.cpp.
// This checks routing, including defeat/re-entry positions, not combat balance.
inline void ClubRoutesTest(TestRunner &runner) {
    using namespace event_fixture_detail;
    TestSuite suite("Packed captain trials");
    Test test("Every reachable puzzle state can reach the captain and the exit");
    std::ifstream map("fxdata/generated/raw_map.bin", std::ios::binary);
    std::ifstream scripts("fxdata/generated/scripts.bin", std::ios::binary);
    std::vector<uint16_t> tiles(65536);
    std::vector<uint8_t> slots(Chunk::CHUNK_COUNT * Chunk::SCRIPT_SLOT_BYTES);
    map.read(reinterpret_cast<char *>(tiles.data()), tiles.size() * 2);
    scripts.read(reinterpret_cast<char *>(slots.data()), slots.size());
    test.assert(bool(map && scripts), true, "packed game data present");
    ScriptVm vm;
    using Flags = std::array<uint8_t, sizeof(saveState.flags)>;
    Test crossings("Each regional path opens only with its captain flag");
    const uint16_t paths[] = {To1D(40,74), To1D(28,36), To1D(63,30), To1D(111,28),
                              To1D(150,39), To1D(136,80), To1D(115,74)};
    const uint8_t wins[] = {kFlagBetaComplete, kFlagShellstoneComplete, kFlagHuskfieldComplete,
                            kFlagDewcapComplete, kFlagMarketComplete, kFlagCrystalComplete,
                            kFlagFossilComplete};
    for (int i = 0; i < 7; ++i) {
        const auto word = tiles[paths[i]];
        Flags flags{};
        flags.fill(0xff);
        flags[wins[i] / 8] &= ~(1u << (wins[i] % 8));
        crossings.assert(worldDoorTile(word, flags.data()), TileProps::packTile(363, 0),
                         "barrier with all other flags set");
        flags.fill(0);
        flags[wins[i] / 8] |= 1u << (wins[i] % 8);
        const uint16_t ground = i == 0 ? 56 : i == 6 ? 476 : 28;
        crossings.assert(worldDoorTile(word, flags.data()),
                         TileProps::packTile(ground, TileProps::PROP_WALKABLE),
                         "walkable path after captain victory");
    }
    suite.addTest(crossings);
    using State = std::tuple<uint16_t, Flags, uint16_t>;
    const uint8_t bosses[] = {92,88,38,15,49,10,31};
    const uint8_t count[] = {1,1,2,1,2,2,2};
    int first = 97;
    for (int i = 0; i < 7 && map && scripts; first += count[i++]) {
        const auto label = "Club " + std::to_string(i + 1);
        const int height = i < 4 ? 8 : 12;
        const int x = i < 4 ? 184 : 208, y = 18 + 16 * (i % 4);
        const uint16_t lobby = To1D(20 + 16*i, 10);
        const uint16_t entry = To1D(x + height - 1, y + height - 2);
        auto dispatch = [&](uint16_t p, uint16_t q) {
            gameState.playerLocation = p;
            dialogMenu.clear();
            const auto slot = slots.data() + Chunk::scriptSlotOffset(Chunk::chunkOfLocation(p));
            return vm.runLocal(slot, p, q, EventFacts());
        };
        resetState(lobby);
        for (uint8_t bit : {1,3,10,20,21}) setFlagById(gameState, bit);
        const auto stair = dispatch(lobby, lobby - 256);
        test.assert(stair.kind, EventRequestKind::Warp, label+" stair");
        test.assert(To1D(stair.a,stair.b), entry, label+" trial landing");
        std::map<State,int> ids;
        std::vector<State> states;
        std::vector<std::vector<int>> parents;
        std::vector<int> exits, captains;
        auto visit = [&](uint16_t p, uint16_t wins) {
            Flags flags;
            std::memcpy(flags.data(), gameState.flags, flags.size());
            State state{p,flags,wins};
            auto result = ids.emplace(state, states.size());
            if (result.second) {
                states.push_back(state);
                parents.emplace_back();
            }
            return result.first->second;
        };
        visit(entry,0);
        bool bypass = false, outside = false, stranded = false;
        for (int j = 0; j < states.size(); ++j) {
            const auto [p, flags, wins] = states[j];
            const auto terrain = [&](uint16_t q) { return worldDoorTile(tiles[q], flags.data()); };
            const auto plate = [&](uint16_t q) {
                return TileProps::tileProps(terrain(q)) == TileProps::PRESSURE_PLATE;
            };
            if (!(TileProps::tileProps(terrain(p)) & TileProps::PROP_WALKABLE)) stranded = true;
            saveState.progress = {};
            for (int n = 0; n < count[i]; ++n)
                if (wins & (1 << n)) progressBit(first+n, true);
            // Reload at the stair with the same progress. Don't add a reverse
            // edge here: escape and completion must work without a reset.
            std::memcpy(gameState.flags,flags.data(),flags.size());
            visit(entry,wins);
            for (int delta : {-256,1,256,-1}) for (bool use : {false,true}) {
                const uint16_t q = p + delta;
                if (use ? plate(p) : !(TileProps::tileProps(terrain(q)) & TileProps::PROP_WALKABLE)) continue;
                std::memcpy(gameState.flags,flags.data(),flags.size());
                uint16_t dest = use ? p : q, nextWins = wins;
                if (use || plate(dest)) {
                    const auto req = dispatch(dest,q);
                    if (req.kind == uint8_t(EventRequestKind::Warp)) {
                        dest = To1D(req.a, req.b);
                        if (dest == lobby) {
                            exits.push_back(j);
                            continue;
                        }
                    } else if (req.kind == uint8_t(EventRequestKind::Train)) {
                        if (req.a == bosses[i]) {
                            if (wins != (1 << count[i])-1) bypass = true;
                            captains.push_back(j);
                            continue;
                        }
                        if (req.a < first || req.a >= first+count[i]) {
                            outside = true;
                            continue;
                        }
                        nextWins |= 1 << (req.a-first);
                    }
                }
                if ((dest & 255) < x || (dest & 255) >= x+2*height ||
                    (dest >> 8) < y || (dest >> 8) >= y+height) {
                    outside = true;
                    continue;
                }
                const int next = visit(dest,nextWins);
                if (j != next) parents[next].push_back(j);
            }
        }
        auto connected = [&](std::vector<int> &goals) {
            std::vector<bool> seen(states.size());
            for (int k = 0; k < goals.size(); ++k) {
                const int n = goals[k];
                if (seen[n]) continue;
                seen[n] = true;
                for (int prev : parents[n]) if (!seen[prev]) goals.push_back(prev);
            }
            return std::find(seen.begin(), seen.end(), false) == seen.end();
        };
        test.assert(outside || stranded, false, label+" stays on legal terrain");
        test.assert(bypass, false, label+" requires every member");
        test.assert(connected(exits), true, label+" can leave");
        test.assert(connected(captains), true, label+" can finish");
        std::cout << label << " checked " << states.size() << " packed states\n";
    }
    saveState.progress = {};
    resetState(0);
    suite.addTest(test);
    runner.addTestSuite(suite);
}
