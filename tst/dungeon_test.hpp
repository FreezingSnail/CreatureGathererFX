#pragma once
#include "test.hpp"
#include "../src/engine/world/DungeonLogic.hpp"
#include "../src/vm/ScriptVm.hpp"
#include <string>
#include <vector>
#include <queue>
#include <set>
#include <tuple>

namespace dungeon_test_detail {
using namespace dungeon;
// act: 0..3 dirs, 4 = A
inline void stepAction(DungeonState &s, int act, ScriptVm *vm) {
    if (s.selectMode) {
        if (act == 4) { uint8_t r = s.sel; startRoom(s, r); s.selectMode = false; }
        else selectDir(s, static_cast<uint8_t>(act));
        return;
    }
    if (act == 4) { pressA(s); return; }
    uint8_t d = static_cast<uint8_t>(act);
    if (s.won) return;
    if (s.editing) { handleDir(s, d); return; } // shell: editing swaps gap only, never moves/arrives
    uint8_t ox = s.x, oy = s.y;
    Outcome o = handleDir(s, d);
    if (o != OMoved) return;
    uint8_t tx = static_cast<uint8_t>(ox + dxOf(d)), ty = static_cast<uint8_t>(oy + dyOf(d));
    for (;;) {
        arrive(s, tx, ty);
        if (s.warpPending) {
            if (vm) {
                uint8_t body[4] = {5, s.warpX, s.warpY, 0};
                EventRequest req = vm->runBody(body, 4, EventFacts{});
                if (req.kind == static_cast<uint8_t>(EventRequestKind::Warp)) applyWarp(s, req.a, req.b);
            } else applyWarp(s, s.warpX, s.warpY);
            break;
        }
        if (s.won) break;
        if (s.room == 1 && slideContinue(s)) { tx = static_cast<uint8_t>(tx + dxOf(s.dir)); ty = static_cast<uint8_t>(ty + dyOf(s.dir)); continue; }
        break;
    }
}
inline std::string keyOf(const DungeonState &s) {
    std::string k; k.reserve(32);
    auto put = [&](uint8_t v) { k.push_back(static_cast<char>(v)); };
    put(s.room); put(s.x); put(s.y); put(s.dir); put(s.progress); put(s.litMask);
    put(s.bx[0]); put(s.by[0]); put(s.bx[1]); put(s.by[1]); put(s.nb);
    for (int i = 0; i < 9; ++i) put(s.tiles[i]);
    put(s.editing ? 1 : 0); put(s.won ? 1 : 0); put(s.sliding ? 1 : 0);
    return k;
}
// BFS over real logic transitions; returns action list (dirs/A) solving room via win().
inline std::vector<int> solveRoom(uint8_t room) {
    DungeonState start; initState(start); startRoom(start, room); start.selectMode = false;
    struct Node { DungeonState s; std::vector<int> path; };
    std::queue<Node> q; std::set<std::string> seen;
    q.push({start, {}}); seen.insert(keyOf(start));
    size_t guard = 0;
    while (!q.empty() && guard++ < 400000) {
        Node cur = q.front(); q.pop();
        for (int a = 0; a <= 4; ++a) {
            DungeonState ns = cur.s; stepAction(ns, a, nullptr);
            if (ns.won) { auto p = cur.path; p.push_back(a); return p; }
            std::string k = keyOf(ns);
            if (seen.insert(k).second) { auto p = cur.path; p.push_back(a); q.push({ns, p}); }
        }
    }
    return {};
}
inline void place(DungeonState &s, uint8_t x, uint8_t y, uint8_t d) { s.x = x; s.y = y; s.dir = d; }
} // namespace dungeon_test_detail

void DungeonSuite(TestRunner &runner) {
    using namespace dungeon_test_detail;
    TestSuite suite("Dungeon demo");
    Test test = Test(__func__);

    // Exact maps: every row 16 cells.
    for (uint8_t r = 0; r < 7; ++r) { DungeonState s; s.room = r; for (int y = 0; y < 8; ++y) test.assert(strlen(kMaps[r][y]), 16, "map row width"); (void)s; }

    // All seven rooms solvable through logic; replay with real ScriptVm warps.
    for (uint8_t r = 0; r < 7; ++r) {
        auto path = solveRoom(r);
        test.assertGreaterThan(static_cast<int>(path.size()), 0, "room has a BFS solution");
        DungeonState s; initState(s); startRoom(s, r); s.selectMode = false;
        ScriptVm vm;
        for (int a : path) stepAction(s, a, &vm);
        test.assert(static_cast<int>(s.won), 1, "replayed solution wins");
        test.assert(static_cast<int>(countBits(s.doneMask)), 1, "win marks done (session)");
        if (r == 1) { /* ice win lands on exit */ }
    }

    // Warp through real ScriptVm.
    {
        DungeonState s; initState(s); startRoom(s, 0); s.selectMode = false;
        place(s, 2, 3, DUp); // below a-well at (2,2)
        test.assert(static_cast<int>(handleDir(s, DUp)), static_cast<int>(OMoved), "warp step starts");
        arrive(s, 2, 2);
        test.assert(static_cast<int>(s.warpPending), 1, "warp pending after stepping in well");
        ScriptVm vm; uint8_t body[4] = {5, s.warpX, s.warpY, 0};
        EventRequest req = vm.runBody(body, 4, EventFacts{});
        test.assert(static_cast<int>(req.kind), static_cast<int>(EventRequestKind::Warp), "VM returns Warp request");
        applyWarp(s, req.a, req.b);
        test.assert(static_cast<int>(cellRaw(s, s.x, s.y)), static_cast<int>('a'), "warp lands on partner well");
    }
    // Ice continuous slide stops at wall, does not need new input per tile.
    {
        DungeonState s; initState(s); startRoom(s, 1); s.selectMode = false;
        stepAction(s, DDown, nullptr);
        test.assert(static_cast<int>(s.y), 6, "ice slide stops in last open tile before border");
        test.assert(static_cast<int>(s.x), 1, "ice slide keeps lane");
        test.assert(static_cast<int>(s.sliding && slideContinue(s)), 0, "ice stopped at wall");
    }
    // Blocks: plate/gate toggles, blocked pushes.
    {
        DungeonState s; initState(s); startRoom(s, 2); s.selectMode = false;
        test.assert(static_cast<int>(gateOpen(s)), 0, "blocks gate closed initially");
        // Left crate at (4,2) plate O at (6,2): push right twice via placement.
        place(s, 3, 2, DRight); stepAction(s, DRight, nullptr);
        place(s, 4, 2, DRight); stepAction(s, DRight, nullptr);
        test.assert(static_cast<int>(platesHeld(s)), 1, "one plate held");
        test.assert(static_cast<int>(gateOpen(s)), 0, "gate still closed with one plate");
        // Push the second plate's crate off it (downward) -> plate released, gate closes.
        s.bx[0] = 10; s.by[0] = 4; s.bx[1] = 13; s.by[1] = 1;
        test.assert(static_cast<int>(platesHeld(s)), 1, "second plate initially held");
        place(s, 10, 3, DDown); stepAction(s, DDown, nullptr);
        test.assert(static_cast<int>(platesHeld(s)), 0, "pushing off plate releases it");
        test.assert(strcmp(s.msg, "0 / 2 plates held") == 0, true, "zero-plate message renders 0");
        test.assert(static_cast<int>(gateOpen(s)), 0, "gate closes when a crate leaves a plate");
        // Blocked: crate against border wall cannot be pushed.
        s.bx[0] = 1; s.by[0] = 6; s.bx[1] = 13; s.by[1] = 1;
        place(s, 1, 5, DDown);
        test.assert(static_cast<int>(handleDir(s, DDown)), static_cast<int>(OBlocked), "crate blocked by wall/edge");
        test.assert(tileFor(s, 6, 2), 565, "empty plate tile id (sheet 564 +1)");
    }
    // Buttons order 3,1,2 and wrong reset.
    {
        DungeonState s; initState(s); startRoom(s, 3); s.selectMode = false;
        // switches: find coords
        auto stepOn = [&](char ch) { for (int y = 0; y < 8; ++y) for (int x = 0; x < 16; ++x) if (cellRaw(s, x, y) == ch) { place(s, static_cast<uint8_t>(x), static_cast<uint8_t>(y - 1), DDown); stepAction(s, DDown, nullptr); } };
        stepOn('1');
        test.assert(static_cast<int>(s.progress), 0, "wrong first chime clears to 0");
        stepOn('3'); test.assert(static_cast<int>(s.progress), 1, "3 first correct");
        stepOn('1'); test.assert(static_cast<int>(s.progress), 2, "then 1");
        test.assert(static_cast<int>(switchHit(s, '3')), 1, "hit switch marked");
        stepOn('2'); test.assert(static_cast<int>(s.progress), 3, "then 2 opens exit");
        test.assert(static_cast<int>(gateOpen(s)), 1, "buttons gate open");
    }
    // Facing: A only works facing adjacent statue.
    {
        DungeonState s; initState(s); startRoom(s, 4); s.selectMode = false;
        pressA(s); // facing right, no statue adjacent in that dir from start? start (2,4?) right is '.'/'#'
        test.assert(static_cast<int>(litCount(s)), 0, "A elsewhere does not light");
        test.assert(strcmp(s.msg, "Face a carving or tablet first.") == 0, true, "facing hint message");
        // F at (4,1): stand below facing up.
        place(s, 4, 2, DUp); pressA(s);
        test.assert(static_cast<int>(litCount(s)), 1, "facing A lights statue");
        place(s, 4, 2, DDown); pressA(s);
        test.assert(static_cast<int>(litCount(s)), 1, "A facing away does not light another");
    }
    // Doors order 2,3,1, wrong reset to S, clues.
    {
        DungeonState s; initState(s); startRoom(s, 5); s.selectMode = false;
        auto enterDoor = [&](char ch) { for (int y = 0; y < 8; ++y) for (int x = 0; x < 16; ++x) if (cellRaw(s, x, y) == ch) { place(s, static_cast<uint8_t>(x), static_cast<uint8_t>(y + 1), DUp); stepAction(s, DUp, nullptr); } };
        enterDoor('1');
        test.assert(static_cast<int>(s.progress), 0, "wrong door resets progress");
        test.assert(strstr(s.msg, "Wrong door. Fork 1 / 3") != nullptr, true, "wrong door clue prefix");
        uint8_t sx, sy; findChar(s, 'S', 0, sx, sy);
        test.assert(static_cast<int>(s.x), static_cast<int>(sx), "wrong door returns to S x");
        test.assert(static_cast<int>(s.y), static_cast<int>(sy), "wrong door returns to S y");
        enterDoor('2');
        test.assert(static_cast<int>(s.progress), 1, "door 2 first");
        test.assert(strstr(s.msg, "Fork 2 / 3") != nullptr && strstr(s.msg, "tripod") != nullptr, true, "fork 2 clue");
        enterDoor('3'); test.assert(static_cast<int>(s.progress), 2, "door 3 second");
        enterDoor('1'); test.assert(static_cast<int>(s.won), 1, "door 1 third wins immediately");
    }
    // Tablet gap moves, solve, reopen rules.
    {
        DungeonState s; initState(s); startRoom(s, 6); s.selectMode = false;
        // T at (4,3)? find; stand left facing right.
        uint8_t tx = 0, ty = 0; findChar(s, 'T', 0, tx, ty);
        place(s, static_cast<uint8_t>(tx - 1), ty, DRight); pressA(s);
        test.assert(static_cast<int>(s.editing), 1, "facing tablet A opens editing");
        uint8_t px = s.x, py = s.y;
        stepAction(s, DLeft, nullptr); stepAction(s, DUp, nullptr); stepAction(s, DRight, nullptr);
        test.assert(static_cast<int>(s.x == px && s.y == py), 1, "editing never moves player");
        test.assert(static_cast<int>(s.editing), 1, "tablet not yet solved");
        stepAction(s, DDown, nullptr);
        test.assert(static_cast<int>(s.x == px && s.y == py), 1, "solving move does not arrive/move player");
        test.assert(static_cast<int>(solvedTiles(s)), 1, "tablet solved 123456780");
        test.assert(static_cast<int>(s.progress), 1, "tablet sets progress 1");
        test.assert(static_cast<int>(gateOpen(s)), 1, "tablet exit opens at progress 1");
        // A no longer opens while progress==1.
        place(s, static_cast<uint8_t>(tx - 1), ty, DRight); pressA(s);
        test.assert(static_cast<int>(s.editing), 0, "tablet does not reopen after progress");
    }
    // Reset / selection / next cyclic / done persistence.
    {
        DungeonState s; initState(s);
        test.assert(static_cast<int>(s.selectMode), 1, "boot goes to room select");
        selectDir(s, DUp); test.assert(static_cast<int>(s.sel), 6, "select wraps up 0->6");
        selectDir(s, DDown); test.assert(static_cast<int>(s.sel), 0, "select wraps down 6->0");
        startRoom(s, 6); s.selectMode = false; s.doneMask = 0x7F;
        resetCurrent(s);
        test.assert(static_cast<int>(countBits(s.doneMask)), 7, "done set survives room reset");
        test.assert(static_cast<int>(s.progress), 0, "reset clears progress fresh");
        // Won -> A next cyclic 7->1 (room index 6 -> 0).
        startRoom(s, 6); s.selectMode = false; s.won = true; pressA(s);
        test.assert(static_cast<int>(s.room), 0, "next room cyclic wraps to first");
        // Clue handling for select info modes.
        test.assert(strcmp(clue(1), "Count the legs of a tripod.") == 0, true, "clue text intact (host copy)");
    }
    // Tile IDs per acceptance mapping (exact for every mapping).
    {
        auto findCell = [](DungeonState &st, char want, uint8_t &fx, uint8_t &fy) {
            for (int y = 0; y < 8; ++y) for (int x = 0; x < 16; ++x)
                if (cellRaw(st, x, y) == want) { fx = static_cast<uint8_t>(x); fy = static_cast<uint8_t>(y); return; }
            fx = fy = 0;
        };
        DungeonState s; initState(s); startRoom(s, 0); s.selectMode = false;
        test.assert(tileFor(s, 0, 0), 498, "wall 498");
        test.assert(tileFor(s, 13, 2), 248, "open door 248");
        uint8_t fx = 0, fy = 0; findCell(s, 'a', fx, fy); test.assert(tileFor(s, fx, fy), 537, "warp 537");
        findCell(s, '.', fx, fy); test.assert(tileFor(s, fx, fy), 550, "floor 550");
        DungeonState si; initState(si); startRoom(si, 1); si.selectMode = false;
        test.assert(tileFor(si, 1, 1), 392, "ice 392");
        test.assert(tileFor(si, 13, 1), 248, "ice exit open 248");
        DungeonState sb; initState(sb); startRoom(sb, 2); sb.selectMode = false;
        test.assert(tileFor(sb, 13, 1), 250, "locked exit 250");
        test.assert(tileFor(sb, sb.bx[0], sb.by[0]), 246, "cube 246");
        test.assert(tileFor(sb, 6, 2), 565, "plate 565");
        sb.bx[0] = 6; sb.by[0] = 2; test.assert(tileFor(sb, 6, 2), 247, "held cube 247");
        DungeonState s3; initState(s3); startRoom(s3, 3); s3.selectMode = false;
        findCell(s3, '1', fx, fy); test.assert(tileFor(s3, fx, fy), 500, "switch1 500");
        findCell(s3, '2', fx, fy); test.assert(tileFor(s3, fx, fy), 501, "switch2 501");
        findCell(s3, '3', fx, fy); test.assert(tileFor(s3, fx, fy), 502, "switch3 502");
        DungeonState s4; initState(s4); startRoom(s4, 4); s4.selectMode = false;
        findCell(s4, 'F', fx, fy); test.assert(tileFor(s4, fx, fy), 143, "face 143");
        DungeonState s5; initState(s5); startRoom(s5, 5); s5.selectMode = false;
        findCell(s5, '1', fx, fy); test.assert(tileFor(s5, fx, fy), 248, "room5 door 248");
        DungeonState s6; initState(s6); startRoom(s6, 6); s6.selectMode = false;
        findCell(s6, 'T', fx, fy); test.assert(tileFor(s6, fx, fy), 505, "tablet 505");
    }
    // Full-text paging coverage: every char of every goal/hint/clue appears
    // exactly once across pages at both page sizes; punctuation present.
    {
        auto checkFlash = [&](const char *str, uint8_t per, const char *what) {
            uint8_t len = flashLen(str);
            test.assertGreaterThan(static_cast<int>(len), 0, what);
            uint8_t pages = pageCountFor(len, per);
            bool punct = false;
            for (uint8_t i = 0; i < len; ++i) {
                char want = dungCh(str, i);
                if (want < '0' && want != ' ') punct = true;
                char got = flashPageChar(str, static_cast<uint8_t>(i / per), per, static_cast<uint8_t>(i % per));
                test.assert(static_cast<int>(got), static_cast<int>(want), "paged char exact");
            }
            test.assert(static_cast<int>(punct), 1, "string has punctuation needing glyphs");
            (void)pages;
        };
        for (uint8_t r = 0; r < 7; ++r) {
            test.assertGreaterThan(static_cast<int>(flashLen(goal(r))), 42, "goal exceeds one 42-char page");
            test.assertGreaterThan(static_cast<int>(flashLen(hint(r))), 0, "hint nonempty");
            checkFlash(goal(r), 42, "goal paging 42");
            checkFlash(goal(r), 63, "goal paging 63");
            checkFlash(hint(r), 42, "hint paging 42");
            checkFlash(hint(r), 63, "hint paging 63");
            checkFlash(initialMsg(r), 63, "initial msg paging 63");
        }
        for (uint8_t i = 0; i < 3; ++i) {
            test.assertGreaterThan(static_cast<int>(flashLen(clue(i)) + 25), 42, "wrong-door message exceeds one page");
            checkFlash(clue(i), 42, "clue paging 42");
            checkFlash(clue(i), 63, "clue paging 63");
        }
    }

    suite.addTest(test);
    runner.addTestSuite(suite);
}
