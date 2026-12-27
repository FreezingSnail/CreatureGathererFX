#pragma once
#include "fxtest.hpp"
#include "src/engine/world/DungeonLogic.hpp"
#include "src/engine/world/DungeonPlay.hpp"
#include "src/vm/ScriptVm.hpp"

// Device proof for the opt-in dungeon demo (compiled only in the `dungeon`
// fxtest profile with -DCGFX_DUNGEON_DEMO): drives the actual
// DungeonDemo::frame() shell via arduboy button-state injection, checks
// rendered glyph/mark pixels against drawGlyph/expected rects, and replays
// the seven host-proven room solutions through shared DungeonLogic on AVR.
namespace dungeon_fx_detail {
using namespace dungeon;
inline void stepAction(DungeonState &s, int act) {
    if (act == 4) { pressA(s); return; }
    uint8_t d = static_cast<uint8_t>(act);
    if (s.won || s.selectMode) return;
    if (s.editing) { handleDir(s, d); return; } // shell: editing swaps gap only
    uint8_t ox = s.x, oy = s.y;
    if (handleDir(s, d) != OMoved) return;
    uint8_t tx = static_cast<uint8_t>(ox + dxOf(d)), ty = static_cast<uint8_t>(oy + dyOf(d));
    for (;;) {
        arrive(s, tx, ty);
        if (s.warpPending) {
            uint8_t body[4] = {5, s.warpX, s.warpY, 0};
            EventRequest req = vm.runBody(body, 4, EventFacts{});
            if (req.kind == static_cast<uint8_t>(EventRequestKind::Warp)) applyWarp(s, req.a, req.b);
            break;
        }
        if (s.won) break;
        if (s.room == 1 && slideContinue(s)) { tx = static_cast<uint8_t>(tx + dxOf(s.dir)); ty = static_cast<uint8_t>(ty + dyOf(s.dir)); continue; }
        break;
    }
}
inline bool bufferNonzero() {
    for (int i = 0; i < 1024; ++i) if (arduboy.sBuffer[i]) return true;
    return false;
}
inline void clearBuffer() { for (int i = 0; i < 1024; ++i) arduboy.sBuffer[i] = 0; }
inline void fillBuffer(uint8_t v) { for (int i = 0; i < 1024; ++i) arduboy.sBuffer[i] = v; }
inline int pix(int x, int y) { return (arduboy.sBuffer[(y >> 3) * 128 + x] >> (y & 7)) & 1; }
inline uint32_t regionHash(int x, int y, int w, int h) {
    uint32_t hs = 2166136261u;
    for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i) hs = (hs ^ static_cast<uint32_t>(pix(i, j))) * 16777619u;
    return hs;
}
inline uint32_t glyphHash(int x, int y, char c) {
    clearBuffer(); drawGlyph(static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<uint8_t>(c), Blit::OVERWRITE);
    return regionHash(x, y, 5, 6);
}
// --- Real shell driving via public button state ---
inline void pressFrame(uint8_t mask) {
    arduboy.currentButtonState = mask; arduboy.previousButtonState = 0;
    DungeonDemo::frame();
    arduboy.currentButtonState = 0; arduboy.previousButtonState = 0;
}
inline void idleFrame() {
    arduboy.currentButtonState = 0; arduboy.previousButtonState = 0;
    DungeonDemo::frame();
}
inline void dismissStatus() {
    for (int i = 0; i < 4 && DungeonDemo::statusVisible(); ++i) pressFrame(A_BUTTON);
}
inline void shellDir(uint8_t mask) {
    dismissStatus();
    DungeonState &s = DungeonDemo::S;
    uint8_t px = s.x, py = s.y, pd = s.dir, pp = s.progress, pl = s.litMask;
    uint8_t t0 = s.tiles[0], t4 = s.tiles[4], t8 = s.tiles[8];
    bool ed = s.editing, wn = s.won;
    pressFrame(mask);
    int stable = 0;
    for (int i = 0; i < 500; ++i) {
        idleFrame();
        bool same = WorldEngine::view(worldState()).mask == 0 && s.x == px && s.y == py && s.dir == pd &&
                    s.progress == pp && s.litMask == pl && s.editing == ed && s.won == wn &&
                    s.tiles[0] == t0 && s.tiles[4] == t4 && s.tiles[8] == t8;
        // A completed step changes pos/tiles first; require 2 stable idle frames after change.
        if (s.x != px || s.y != py || s.tiles[0] != t0 || s.tiles[4] != t4 || s.tiles[8] != t8 || s.won != wn || s.editing != ed || s.progress != pp || s.litMask != pl) {
            px = s.x; py = s.y; pd = s.dir; pp = s.progress; pl = s.litMask; ed = s.editing; wn = s.won;
            t0 = s.tiles[0]; t4 = s.tiles[4]; t8 = s.tiles[8]; stable = 0;
        } else if (same) { if (++stable >= 2) break; }
    }
}
inline void shellAct(int act) {
    if (act == 4) { dismissStatus(); pressFrame(A_BUTTON); return; }
    shellDir(act == 0 ? UP_BUTTON : act == 1 ? RIGHT_BUTTON : act == 2 ? DOWN_BUTTON : LEFT_BUTTON);
}
inline void enterRoomShell(uint8_t r) {
    DungeonDemo::boot();
    for (uint8_t i = 0; i < r; ++i) pressFrame(DOWN_BUTTON);
    pressFrame(A_BUTTON);
    idleFrame();
    dismissStatus();
}
inline void findCell(const DungeonState &st, char want, uint8_t &fx, uint8_t &fy) {
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 16; ++x)
        if (cellRaw(st, x, y) == want) { fx = static_cast<uint8_t>(x); fy = static_cast<uint8_t>(y); return; }
    fx = fy = 0;
}
} // namespace dungeon_fx_detail

inline void test_dungeon(FxTest &test) {
    using namespace dungeon_fx_detail;

    // Boot + Room Select through the real shell; name glyph pixels must match
    // drawGlyph('W') in the name cell, cleared marker 'C' likewise.
    DungeonDemo::boot();
    test.expectEq(static_cast<uint8_t>(gameState.state), static_cast<uint8_t>(GameState_t::WORLD), F("boot enters world"));
    test.expectEq(DungeonDemo::S.selectMode ? 1 : 0, 1, F("boot shows room select"));
    clearBuffer(); idleFrame();
    test.expectEq(bufferNonzero() ? 1 : 0, 1, F("room select draws"));
    { uint32_t h = regionHash(26, 7, 5, 6);
      test.expectEq(h == glyphHash(26, 7, 'W') ? 1 : 0, 1, F("room select name glyph W drawn")); }
    DungeonDemo::S.doneMask = 1; clearBuffer(); idleFrame();
    { uint32_t h = regionHash(62, 7, 5, 6);
      test.expectEq(h == glyphHash(62, 7, 'C') ? 1 : 0, 1, F("cleared marker C drawn")); }
    DungeonDemo::S.doneMask = 0;
    // Select via shell buttons, then A entry.
    pressFrame(DOWN_BUTTON); test.expectEq(DungeonDemo::S.sel, 1, F("shell select down"));
    pressFrame(UP_BUTTON); test.expectEq(DungeonDemo::S.sel, 0, F("shell select up wraps"));

    // Exact tile IDs on device for every mapping.
    {
        DungeonState s; initState(s); uint8_t fx = 0, fy = 0;
        startRoom(s, 0); s.selectMode = false;
        test.expectEq(tileFor(s, 0, 0), 498, F("wall 498"));
        test.expectEq(tileFor(s, 13, 2), 248, F("open door 248"));
        findCell(s, 'a', fx, fy); test.expectEq(tileFor(s, fx, fy), 537, F("warp 537"));
        findCell(s, '.', fx, fy); test.expectEq(tileFor(s, fx, fy), 550, F("floor 550"));
        startRoom(s, 1); s.selectMode = false;
        test.expectEq(tileFor(s, 1, 1), 392, F("ice 392"));
        startRoom(s, 2); s.selectMode = false;
        test.expectEq(tileFor(s, 13, 1), 250, F("lock 250"));
        test.expectEq(tileFor(s, s.bx[0], s.by[0]), 246, F("cube 246"));
        test.expectEq(tileFor(s, 6, 2), 565, F("plate 565"));
        s.bx[0] = 6; s.by[0] = 2; test.expectEq(tileFor(s, 6, 2), 247, F("held 247"));
        // Zero-plate message (push crate off its plate).
        s.bx[0] = 10; s.by[0] = 4; s.bx[1] = 13; s.by[1] = 1; s.x = 10; s.y = 3; s.dir = DDown;
        stepAction(s, DDown);
        test.expectEq(strcmp(s.msg, "0 / 2 plates held") == 0 ? 1 : 0, 1, F("zero plate msg"));
        startRoom(s, 3); s.selectMode = false;
        findCell(s, '1', fx, fy); test.expectEq(tileFor(s, fx, fy), 500, F("switch1 500"));
        findCell(s, '2', fx, fy); test.expectEq(tileFor(s, fx, fy), 501, F("switch2 501"));
        findCell(s, '3', fx, fy); test.expectEq(tileFor(s, fx, fy), 502, F("switch3 502"));
        startRoom(s, 4); s.selectMode = false;
        findCell(s, 'F', fx, fy); test.expectEq(tileFor(s, fx, fy), 143, F("face 143"));
        startRoom(s, 5); s.selectMode = false;
        findCell(s, '1', fx, fy); test.expectEq(tileFor(s, fx, fy), 248, F("room5 door 248"));
        startRoom(s, 6); s.selectMode = false;
        findCell(s, 'T', fx, fy); test.expectEq(tileFor(s, fx, fy), 505, F("tablet 505"));
    }

    // Representative FX tiles + player frames draw non-empty pixels.
    { static const uint16_t ids[12] PROGMEM = {498, 392, 537, 248, 250, 246, 247, 565, 143, 505, 550, 500};
      for (uint8_t i = 0; i < 12; ++i) { clearBuffer(); Blit::draw(0, 0, 16, 16, tiles, FRAME(pgm_read_word(&ids[i]) - 1), Blit::OVERWRITE);
          test.expectEq(bufferNonzero() ? 1 : 0, 1, F("fx tile draws")); }
      for (uint8_t f = 0; f < 12; f += 3) { clearBuffer(); Blit::draw(0, 0, 16, 16, worldPlayerSprites + 4, FRAME(f), Blit::PLUSMASK);
          test.expectEq(bufferNonzero() ? 1 : 0, 1, F("player frame draws")); } }

    // Punctuation glyphs draw distinct non-empty pixels via the shell helper.
    {
        clearBuffer(); DungeonDemo::drawTextAt(0, 0, ".,!\"/-");
        uint32_t empty = regionHash(120, 40, 5, 6);
        for (uint8_t i = 0; i < 6; ++i)
            test.expectEq(regionHash(i * 6, 0, 5, 6) != empty ? 1 : 0, 1, F("punct glyph drawn"));
        test.expectEq(regionHash(0, 0, 5, 6) != regionHash(6, 0, 5, 6) ? 1 : 0, 1, F("dot vs comma distinct"));
    }
    // Full-text paging on device: every flash string spans >1 page at 42 and
    // its last page renders non-empty; goal(3) carries double quotes to page 2.
    for (uint8_t r = 0; r < 7; ++r) {
        const char *g = goal(r);
        test.expectEq(pageCountFor(flashLen(g), 42) >= 2 ? 1 : 0, 1, F("goal paged >42"));
        uint8_t pages = pageCountFor(flashLen(g), 42);
        clearBuffer(); DungeonDemo::drawFlashPage(2, 50, g, static_cast<uint8_t>(pages - 1), 42);
        test.expectEq(bufferNonzero() ? 1 : 0, 1, F("goal last page drawn"));
    }

    // Mark overlays at HTML x2 scale/positions.
    {
        DungeonState &s = DungeonDemo::S; uint8_t fx = 0, fy = 0;
        startRoom(s, 3); s.selectMode = false; s.progress = 1; findCell(s, '3', fx, fy);
        clearBuffer(); dungeonMark(fx, fy, 32, 16);
        test.expectEq(pix(32, 30) && pix(47, 31) && !pix(32, 32) ? 1 : 0, 1, F("switch hit bar 16x2 at y+14"));
        startRoom(s, 4); s.selectMode = false; s.litMask = 1; findCell(s, 'F', fx, fy);
        clearBuffer(); dungeonMark(fx, fy, 32, 16);
        test.expectEq(pix(42, 18) && pix(45, 21) ? 1 : 0, 1, F("awake white core"));
        fillBuffer(0xFF); dungeonMark(fx, fy, 32, 16);
        test.expectEq(!pix(40, 16) && !pix(47, 23) && pix(42, 18) ? 1 : 0, 1, F("awake black 8x8 at x+8"));
        startRoom(s, 2); s.selectMode = false; s.bx[0] = 6; s.by[0] = 2;
        clearBuffer(); dungeonMark(6, 2, 32, 16);
        test.expectEq(pix(42, 18) ? 1 : 0, 1, F("held crate white core"));
        fillBuffer(0xFF); dungeonMark(6, 2, 32, 16);
        test.expectEq(!pix(40, 16) && pix(43, 19) ? 1 : 0, 1, F("held crate black 8x8"));
        startRoom(s, 5); s.selectMode = false; findCell(s, '2', fx, fy);
        clearBuffer(); dungeonMark(fx, fy, 32, 16);
        test.expectEq(pix(36, 22) && pix(40, 22) && !pix(38, 22) ? 1 : 0, 1, F("room5 door dots c=2"));
        fillBuffer(0xFF); dungeonMark(fx, fy, 32, 16);
        test.expectEq(!pix(34, 20) && pix(36, 22) ? 1 : 0, 1, F("room5 door panel 12x6 at x+2,y+4"));
    }

    // Warp through the real ScriptVm (global vm used by World).
    {
        DungeonState s; initState(s); startRoom(s, 0); s.selectMode = false;
        s.x = 2; s.y = 3; s.dir = DUp;
        handleDir(s, DUp); arrive(s, 2, 2);
        test.expectEq(s.warpPending, 1, F("well step queues warp"));
        uint8_t body[4] = {5, s.warpX, s.warpY, 0};
        EventRequest req = vm.runBody(body, 4, EventFacts{});
        test.expectEq(req.kind, static_cast<uint8_t>(EventRequestKind::Warp), F("VM returns Warp"));
        applyWarp(s, req.a, req.b);
        test.expectEq(cellRaw(s, s.x, s.y) == 'a' ? 1 : 0, 1, F("warp lands on partner"));
    }

    // Replay all seven fixed solutions through logic (incl. VM warp + ice).
    auto solutionFor = [](uint8_t r) -> const char * {
        switch (r) {
        case 0: return DUNG_STR("UUUURUUR");
        case 1: return DUNG_STR("DRURURU");
        case 2: return DUNG_STR("URRRDRRRUURRDDUURRR");
        case 3: return DUNG_STR("RRRRRUURRRDLLDLLLUULLRRDDRRURRRRDRDURRUUUL");
        case 4: return DUNG_STR("URRRRUULARRRDARDRRRDAUUUR");
        case 5: return DUNG_STR("URRUUULLURRUUURRRULLUUULLL");
        default: return DUNG_STR("ALURDURRDRRUURRRRRR");
        }
    };
    for (uint8_t r = 0; r < 7; ++r) {
        DungeonState s; initState(s); startRoom(s, r); s.selectMode = false;
        const char *sol = solutionFor(r);
        for (uint8_t i = 0;; ++i) {
            char c = dungCh(sol, i); if (!c) break;
            stepAction(s, c == 'A' ? 4 : c == 'U' ? 0 : c == 'R' ? 1 : c == 'D' ? 2 : 3);
        }
        test.expectEq(s.won ? 1 : 0, 1, F("room solution wins on device"));
        test.expectEq(countBits(s.doneMask), 1, F("done marked"));
    }

    // --- Real shell paths per room (button injection through frame()) ---
    // Room 0 full solution via shell (includes ScriptVm warp in frame arrival).
    enterRoomShell(0);
    { const char *sol = "UUUURUUR";
      for (uint8_t i = 0; sol[i]; ++i) shellAct(sol[i] == 'U' ? 0 : sol[i] == 'R' ? 1 : 2);
      test.expectEq(DungeonDemo::S.won ? 1 : 0, 1, F("shell room0 wins incl warp")); }
    // In-room title glyph drawn in transient overlay; bottom playfield intact
    // once the overlay is dismissed.
    DungeonDemo::boot(); pressFrame(A_BUTTON); idleFrame();
    test.expectEq(DungeonDemo::statusVisible() ? 1 : 0, 1, F("entry message overlay shown"));
    { uint32_t h = regionHash(20, 0, 5, 6);
      test.expectEq(h == glyphHash(20, 0, 'E') ? 1 : 0, 1, F("in-room title glyph E drawn")); }
    dismissStatus();
    test.expectEq(DungeonDemo::statusVisible() ? 1 : 0, 0, F("overlay dismissed by input"));
    clearBuffer(); idleFrame();
    { bool bottom = false; for (int y = 48; y < 64 && !bottom; ++y) for (int x = 0; x < 128; ++x) if (pix(x, y)) { bottom = true; break; }
      test.expectEq(bottom ? 1 : 0, 1, F("bottom playfield visible after dismiss")); }

    // Room 1: one shell DOWN slides continuously to the wall.
    enterRoomShell(1); shellAct(DDown);
    test.expectEq(DungeonDemo::S.y, 6, F("shell ice slide stops at wall"));
    pressFrame(RIGHT_BUTTON);
    test.expectEq(worldState().motion.step, 2, F("glide advances two pixels"));
    pressFrame(UP_BUTTON);
    test.expectEq(WorldEngine::playerFrame(worldState()), 3, F("fixed right pose despite up input"));
    for (uint8_t i = 2; i < 48; ++i) idleFrame();
    test.expectEq(DungeonDemo::S.x, 7, F("six ice cells in 48 ticks"));
    test.expectEq(DungeonDemo::S.sliding, false, F("ice stopped"));
    pressFrame(B_BUTTON);
    dismissStatus();
    shellAct(DRight);
    test.expectEq(DungeonDemo::S.x, 2, F("stone takes one step"));
    shellAct(DRight);
    test.expectEq(DungeonDemo::S.x, 4, F("stone into ice"));
    shellAct(DLeft);
    test.expectEq(DungeonDemo::S.x, 2, F("ice onto stone"));
    // Room 2: push left cube right twice onto its plate via shell.
    enterRoomShell(2);
    shellAct(DUp); shellAct(DRight); shellAct(DRight); shellAct(DRight);
    test.expectEq(platesHeld(DungeonDemo::S), 1, F("shell cube on plate"));
    test.expectEq(tileFor(DungeonDemo::S, 6, 2), 247, F("shell held tile 247"));
    // Room 3: step on switch 3 (first correct) via shell.
    enterRoomShell(3);
    for (int i = 0; i < 5; ++i) shellAct(DRight);
    shellAct(DUp); shellAct(DUp);
    for (int i = 0; i < 3; ++i) shellAct(DRight);
    test.expectEq(DungeonDemo::S.progress, 1, F("shell switch 3 first"));
    // Room 4: bump face then A via shell.
    enterRoomShell(4);
    shellAct(DLeft); shellAct(DUp); shellAct(DUp); shellAct(DUp);
    shellAct(DRight); shellAct(DRight); shellAct(DRight); // bump face at (4,1), facing right
    shellAct(4);
    test.expectEq(litCount(DungeonDemo::S), 1, F("shell facing A lights"));
    // Room 5: correct door 2 via shell returns to start with progress 1.
    enterRoomShell(5);
    for (int i = 0; i < 3; ++i) shellAct(DLeft);
    for (int i = 0; i < 4; ++i) shellAct(DUp);
    for (int i = 0; i < 3; ++i) shellAct(DRight);
    test.expectEq(DungeonDemo::S.progress, 1, F("shell door 2 first"));
    test.expectEq(strstr(DungeonDemo::S.msg, "Fork 2 / 3") != nullptr ? 1 : 0, 1, F("shell fork2 msg"));
    // Room 6: open tablet via shell A, gap moves never move player, solve.
    enterRoomShell(6);
    { uint8_t px = DungeonDemo::S.x, py = DungeonDemo::S.y;
      shellAct(4);
      test.expectEq(DungeonDemo::S.editing ? 1 : 0, 1, F("shell tablet opens"));
      shellAct(DLeft); shellAct(DUp); shellAct(DRight);
      test.expectEq(DungeonDemo::S.x == px && DungeonDemo::S.y == py ? 1 : 0, 1, F("shell editing no player move"));
      shellAct(DDown);
      test.expectEq(DungeonDemo::S.progress, 1, F("shell tablet solved"));
      test.expectEq(DungeonDemo::S.x == px && DungeonDemo::S.y == py ? 1 : 0, 1, F("shell solve no arrive")); }

    // Tap-B reset and hold-B Room Select through the real shell.
    enterRoomShell(0);
    shellAct(DRight); shellAct(DRight);
    dismissStatus();
    { uint8_t sx = 0, sy = 0; findCell(DungeonDemo::S, 'S', sx, sy);
      pressFrame(B_BUTTON);
      test.expectEq(DungeonDemo::S.x == sx && DungeonDemo::S.y == sy ? 1 : 0, 1, F("shell tap B resets")); }
    dismissStatus();
    for (int i = 0; i < 35; ++i) { arduboy.currentButtonState = B_BUTTON; arduboy.previousButtonState = B_BUTTON; DungeonDemo::frame(); }
    test.expectEq(DungeonDemo::bHold > 0 ? 1 : 0, 1, F("hold B counted"));
    arduboy.currentButtonState = 0; arduboy.previousButtonState = 0;
    test.expectEq(DungeonDemo::S.selectMode ? 1 : 0, 1, F("shell hold B opens select"));
}
