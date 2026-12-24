#pragma once
// Opt-in dungeon demo shell: only included under CGFX_DUNGEON_DEMO in the .ino.
#include "DungeonLogic.hpp"
#include "../draw.h"
namespace DungeonDemo {
static dungeon::DungeonState S;
static uint8_t bHold = 0;
static bool booted = false;
static bool stShow = false;
static uint16_t stHash = 0;
static bool stHashInit = false;
static uint8_t stPage = 0;
static uint8_t selPage = 0;
static uint8_t iceStopFrames = 0;
static int16_t iceStopX = -1, iceStopY = -1;
inline bool statusVisible() { return stShow; }
inline uint8_t statusPageNow() { return stPage; }
inline uint8_t selPageNow() { return selPage; }
static inline void detectMsg() {
    if (S.selectMode || S.editing) return;
    uint16_t h = 2166136261u >> 16;
    for (uint8_t i = 0; S.msg[i]; ++i) h = static_cast<uint16_t>((h ^ static_cast<uint8_t>(S.msg[i])) * 16777619u);
    if (!stHashInit || h != stHash) { stHash = h; stHashInit = true; stPage = 0; stShow = true; }
}

static inline void syncEnginePos() {
    iceStopFrames = 0;
    iceStopX = iceStopY = -1;
    WorldEngine::setPos(worldState(), S.x, S.y);
    WorldEngine::syncFromLocation(worldState());
    // Re-set facing (engine Direction order matches dungeon Dir).
    worldState().motion.directionAndFlags = static_cast<uint8_t>(
        (worldState().motion.directionAndFlags & ~0x03u) | S.dir);
}
static inline void runWarpVm() {
    uint8_t body[4] = {5, S.warpX, S.warpY, 0};
    EventFacts facts;
    EventRequest req = vm.runBody(body, 4, facts);
    if (req.kind == static_cast<uint8_t>(EventRequestKind::Warp)) {
        dungeon::applyWarp(S, req.a, req.b);
        syncEnginePos();
    }
}
// 3x5 procedural punctuation for chars below '0' (drawGlyph drops them).
static inline uint16_t punctBits(char c) {
    if (c == '.') return static_cast<uint16_t>(1u << 13);
    if (c == ',') return static_cast<uint16_t>((1u << 10) | (1u << 12));
    if (c == '!') return static_cast<uint16_t>((1u << 1) | (1u << 4) | (1u << 7) | (1u << 13));
    if (c == '"') return static_cast<uint16_t>((1u << 0) | (1u << 2) | (1u << 3) | (1u << 5));
    if (c == '\'') return static_cast<uint16_t>(1u << 1);
    if (c == '/') return static_cast<uint16_t>((1u << 2) | (1u << 4) | (1u << 7) | (1u << 9) | (1u << 12));
    if (c == '-') return static_cast<uint16_t>((1u << 6) | (1u << 7) | (1u << 8));
    if (c == '(') return static_cast<uint16_t>((1u << 1) | (1u << 3) | (1u << 6) | (1u << 9) | (1u << 13));
    if (c == ')') return static_cast<uint16_t>((1u << 1) | (1u << 5) | (1u << 8) | (1u << 11) | (1u << 13));
    if (c == '*') return static_cast<uint16_t>((1u << 4) | (1u << 6) | (1u << 7) | (1u << 8) | (1u << 10));
    return static_cast<uint16_t>(1u << 7);
}
static inline void dungGlyph(int16_t x, int16_t y, char c) {
    if (c == ' ') return;
    if (c >= '0') { drawGlyph(x, y, static_cast<uint8_t>(c), Blit::OVERWRITE); return; }
    uint16_t bits = punctBits(c);
    for (uint8_t row = 0; row < 5; ++row)
        for (uint8_t col = 0; col < 3; ++col)
            if (bits & (1u << (row * 3 + col)))
                Blit::fillRect(static_cast<int16_t>(x + col), static_cast<int16_t>(y + 1 + row), 1, 1, WHITE);
}
static inline void drawTextAt(int16_t x, int16_t y, const char *text) {
    for (uint8_t i = 0; text[i]; ++i) dungGlyph(static_cast<int16_t>(x + i * 6), y, text[i]);
}
static inline void drawTextFlashAt(int16_t x, int16_t y, const char *text) {
    for (uint8_t i = 0;; ++i) { char c = dungCh(text, i); if (!c) break; dungGlyph(static_cast<int16_t>(x + i * 6), y, c); }
}
// Draw one page (per chars, 21 cols) of RAM text at (x,y), line pitch 7.
static inline void drawRamPage(int16_t x, int16_t y, const char *text, uint8_t page, uint8_t per) {
    for (uint8_t idx = 0; idx < per; ++idx) {
        uint16_t at = static_cast<uint16_t>(page) * per + idx;
        char c = at < 56 ? text[at] : 0; if (!c) break;
        uint8_t col = static_cast<uint8_t>(idx % 21), line = static_cast<uint8_t>(idx / 21);
        dungGlyph(static_cast<int16_t>(x + col * 6), static_cast<int16_t>(y + line * 7), c);
    }
}
static inline void drawFlashPage(int16_t x, int16_t y, const char *text, uint8_t page, uint8_t per) {
    for (uint8_t idx = 0; idx < per; ++idx) {
        char c = dungeon::flashPageChar(text, page, per, idx); if (!c) break;
        uint8_t col = static_cast<uint8_t>(idx % 21), line = static_cast<uint8_t>(idx / 21);
        dungGlyph(static_cast<int16_t>(x + col * 6), static_cast<int16_t>(y + line * 7), c);
    }
}
static inline uint8_t dirButtonMask(uint8_t d) {
    switch (d) { case dungeon::DUp: return UP_BUTTON; case dungeon::DRight: return RIGHT_BUTTON;
        case dungeon::DDown: return DOWN_BUTTON; default: return LEFT_BUTTON; }
}
static inline bool freshDir(uint8_t &d) {
    if (arduboy.justPressed(LEFT_BUTTON)) { d = dungeon::DLeft; return true; }
    if (arduboy.justPressed(RIGHT_BUTTON)) { d = dungeon::DRight; return true; }
    if (arduboy.justPressed(UP_BUTTON)) { d = dungeon::DUp; return true; }
    if (arduboy.justPressed(DOWN_BUTTON)) { d = dungeon::DDown; return true; }
    return false;
}
inline void boot() {
    dungeon::initState(S);
    gameState.state = GameState_t::WORLD;
    WorldEngine::init(worldState());
    syncEnginePos();
    bHold = 0; booted = true; stShow = false; stPage = 0; selPage = 0; stHashInit = false;
}
inline void drawRoomSelect() {
    Blit::fillRect(0, 0, 128, 64, BLACK);
    drawTextAt(2, 0, "Room Select");
    for (uint8_t i = 0; i < 7; ++i) {
        char line[24]; uint8_t n = 0;
        line[n++] = (i == S.sel) ? '>' : ' ';
        line[n++] = '0'; line[n++] = static_cast<char>('1' + i); line[n++] = ' ';
        const char *nm = dungeon::name(i);
        for (uint8_t k = 0; dungCh(nm, k) && n < 20; ++k) line[n++] = dungCh(nm, k);
        if (S.doneMask & (1u << i)) { line[n++] = ' '; line[n++] = 'C'; }
        line[n] = 0;
        drawTextAt(2, static_cast<int16_t>(7 + i * 6), line);
    }
    const char *info = S.selInfo == 0 ? dungeon::goal(S.sel) : S.selInfo == 1 ? dungeon::hint(S.sel) : dungeon::clue(0);
    uint8_t pages = dungeon::pageCountFor(dungeon::flashLen(info), 42);
    if (selPage >= pages) selPage = 0;
    Blit::fillRect(0, 49, 128, 15, BLACK);
    drawFlashPage(2, 50, info, selPage, 42);
    { char pg[8]; pg[0] = static_cast<char>('0' + selPage + 1); pg[1] = '/';
      pg[2] = static_cast<char>('0' + pages); pg[3] = ' '; pg[4] = 'B'; pg[5] = 0;
      drawTextAt(104, 0, pg); }
}
inline void drawTablet() {
    Blit::fillRect(0, 0, 128, 64, BLACK);
    for (uint8_t i = 0; i < 9; ++i) {
        int16_t x = static_cast<int16_t>(34 + (i % 3) * 20), y = static_cast<int16_t>(4 + (i / 3) * 18);
        uint8_t t = S.tiles[i];
        Blit::fillRect(x, y, 18, 16, t ? WHITE : BLACK);
        if (t) {
            drawGlyph(static_cast<int16_t>(x + 6), static_cast<int16_t>(y + 5), static_cast<uint8_t>('0' + t), Blit::OVERWRITE);
        }
    }
    Blit::fillRect(0, 60, 128, 4, BLACK);
    drawTextAt(2, 58, "Arrows gap  A close");
}
// Transient full-message overlay: shown only on a new message, paged 63
// chars per page, dismissed/advanced by the next movement/A/B input.
// While hidden the playfield (including its bottom rows) is fully visible.
inline void drawStatus() {
    if (S.selectMode || S.editing || !stShow) return;
    Blit::fillRect(0, 0, 128, 40, BLACK);
    char head[24]; uint8_t n = 0;
    head[n++] = '0'; head[n++] = static_cast<char>('1' + S.room); head[n++] = ' ';
    const char *t = dungeon::title(S.room);
    for (uint8_t k = 0; dungCh(t, k) && n < 22; ++k) head[n++] = dungCh(t, k);
    head[n] = 0; drawTextAt(2, 0, head);
    drawRamPage(2, 8, S.msg, stPage, 63);
    uint8_t pages = dungeon::pageCountFor(static_cast<uint8_t>(strlen(S.msg)), 63);
    char foot[20]; uint8_t m = 0;
    if (pages > 1) { foot[m++] = static_cast<char>('0' + stPage + 1); foot[m++] = '/'; foot[m++] = static_cast<char>('0' + pages); foot[m++] = ' '; }
    const char *tail = S.won ? "A next B reset" : (stPage + 1 < pages ? "A next" : "A move");
    for (uint8_t k = 0; tail[k]; ++k) foot[m++] = tail[k];
    foot[m] = 0; drawTextAt(2, 32, foot);
}
inline bool anyFreshInput() {
    uint8_t d;
    return freshDir(d) || arduboy.justPressed(A_BUTTON) || arduboy.justPressed(B_BUTTON);
}
inline void frame() {
    if (!booted) boot();
    WorldEngine::syncFromLocation(worldState());
    const bool movingNow = WorldEngine::view(worldState()).mask != 0;
    // B hold tracking (deterministic 30-frame threshold to Room Select).
    if (arduboy.currentButtonState & B_BUTTON) {
        if (++bHold >= 30 && !S.selectMode) { dungeon::enterSelect(S); bHold = 0; stShow = false; selPage = 0; }
    } else bHold = 0;
    if (S.selectMode) stShow = false;
    detectMsg();
    if (stShow && !S.selectMode && !S.editing && anyFreshInput()) {
        uint8_t pages = dungeon::pageCountFor(static_cast<uint8_t>(strlen(S.msg)), 63);
        if (stPage + 1 < pages) ++stPage; else stShow = false;
        if (!stShow) { drawMapFast(worldState()); drawPlayer(worldState()); }
        else drawStatus();
        return;
    }

    if (S.selectMode) {
        uint8_t d;
        if (freshDir(d)) { dungeon::selectDir(S, d); selPage = 0; }
        else if (arduboy.justPressed(A_BUTTON)) {
            uint8_t r = S.sel; dungeon::startRoom(S, r); S.selectMode = false; syncEnginePos();
            stHashInit = false; stShow = false;
        } else if (arduboy.justPressed(B_BUTTON)) {
            const char *info = S.selInfo == 0 ? dungeon::goal(S.sel) : S.selInfo == 1 ? dungeon::hint(S.sel) : dungeon::clue(0);
            uint8_t pages = dungeon::pageCountFor(dungeon::flashLen(info), 42);
            if (++selPage >= pages) { selPage = 0; S.selInfo = static_cast<uint8_t>((S.selInfo + 1) % 3); }
        }
        drawRoomSelect();
        return;
    }
    if (S.editing) {
        uint8_t d;
        if (arduboy.justPressed(A_BUTTON)) dungeon::pressA(S);
        else if (freshDir(d)) dungeon::handleDir(S, d);
        drawTablet();
        return;
    }
    if (!movingNow) {
        if (arduboy.justPressed(B_BUTTON)) { dungeon::resetCurrent(S); syncEnginePos(); }
        else if (arduboy.justPressed(A_BUTTON)) {
            bool wasWon = S.won; dungeon::pressA(S);
            if (wasWon && !S.won) syncEnginePos();
            if (S.editing) { drawTablet(); return; }
        } else {
            uint8_t d;
            if (freshDir(d)) {
                dungeon::Outcome o = dungeon::handleDir(S, d);
                // Always feed the direction so bumps still turn facing; the
                // engine's moveable() (dungeonCanStep) gates actual motion.
                WorldEngine::inputFromButtons(worldState(), dirButtonMask(d));
                WorldEngine::setGliding(worldState(), S.sliding);
                if (o == dungeon::OMoved && WorldEngine::view(worldState()).mask) WorldEngine::moveChar(worldState());
            }
        }
    } else {
        if (arduboy.justPressed(B_BUTTON)) { dungeon::resetCurrent(S); syncEnginePos(); }
        else WorldEngine::moveChar(worldState());
    }
    // Arrival resolution after a completed tile step.
    {
        uint16_t loc = WorldEngine::location();
        uint8_t lx = static_cast<uint8_t>(loc), ly = static_cast<uint8_t>(loc >> 8);
        if (!S.selectMode && !S.editing && (lx != S.x || ly != S.y) && WorldEngine::view(worldState()).mask == 0) {
            const bool wasGliding = S.room == 1 && S.sliding;
            dungeon::arrive(S, lx, ly);
            if (S.warpPending) runWarpVm();
            else if (S.x != lx || S.y != ly) syncEnginePos(); // door return to S
            if (S.room == 1) {
                S.sliding = dungeon::slideContinue(S);
                if (wasGliding && !S.sliding && dungeon::cellRaw(S, S.x, S.y) == '~') {
                    iceStopFrames = 6;
                    iceStopX = static_cast<int16_t>(S.x + dungeon::dxOf(S.dir));
                    iceStopY = static_cast<int16_t>(S.y + dungeon::dyOf(S.dir));
                }
                if (S.sliding) {
                    WorldEngine::inputFromButtons(worldState(), dirButtonMask(S.dir));
                    WorldEngine::setGliding(worldState(), true);
                } else {
                    WorldEngine::setGliding(worldState(), false);
                }
            }
            if (S.won) S.sliding = false;
        }
    }
    if (S.editing) { drawTablet(); return; }
    drawMapFast(worldState());
    drawPlayer(worldState());
    if (iceStopFrames) --iceStopFrames;
    drawStatus();
}
} // namespace DungeonDemo

uint16_t dungeonTile(int16_t x, int16_t y) {
    if (x < 0 || x > 15 || y < 0 || y > 7) return 0;
    return dungeon::tileFor(DungeonDemo::S, x, y);
}
void dungeonMark(int16_t mapX, int16_t mapY, int16_t x, int16_t y) {
    dungeon::DungeonState &s = DungeonDemo::S;
    char c = dungeon::cellRaw(s, mapX, mapY);
    bool held = dungeon::boxAt(s, mapX, mapY) >= 0 && c == 'O';
    if ((c == 'F' && dungeon::litAt(s, mapX, mapY)) || held) {
        Blit::fillRect(static_cast<int16_t>(x + 8), y, 8, 8, BLACK);
        Blit::fillRect(static_cast<int16_t>(x + 10), static_cast<int16_t>(y + 2), 4, 4, WHITE);
    } else if (s.room == 3 && dungeon::switchHit(s, c)) {
        Blit::fillRect(x, static_cast<int16_t>(y + 14), 16, 2, WHITE);
    } else if (s.room == 5 && c >= '1' && c <= '3') {
        uint8_t n = static_cast<uint8_t>(c - '0');
        Blit::fillRect(static_cast<int16_t>(x + 2), static_cast<int16_t>(y + 4), 12, 6, BLACK);
        for (uint8_t v = 0; v < n; ++v)
            Blit::fillRect(static_cast<int16_t>(x + 8 - 2 * n + v * 4), static_cast<int16_t>(y + 6), 2, 2, WHITE);
    }
    if (s.room == 1 && c == '~') {
        for (int8_t i = 0; i < 5; ++i) {
            const int16_t ax = static_cast<int16_t>(x + 2 + i);
            const int16_t ay = static_cast<int16_t>(y + 6 - i);
            const int16_t bx = static_cast<int16_t>(x + 9 + i);
            const int16_t by = static_cast<int16_t>(y + 13 - i);
            if (ax >= 0 && ax < 128 && ay >= 0 && ay < 64) Blit::fillRect(ax, ay, 1, 1, WHITE);
            if (bx >= 0 && bx < 128 && by >= 0 && by < 64) Blit::fillRect(bx, by, 1, 1, WHITE);
        }
    }
    if (s.room == 1 && DungeonDemo::iceStopFrames && mapX == DungeonDemo::iceStopX && mapY == DungeonDemo::iceStopY &&
        x >= 0 && x + 15 < 128 && y >= 0 && y + 15 < 64) {
        Blit::fillRect(x + 3, y + 4, 2, 2, WHITE);
        Blit::fillRect(x + 11, y + 6, 2, 2, WHITE);
        Blit::fillRect(x + 6, y + 11, 2, 2, WHITE);
        Blit::fillRect(x + 13, y + 13, 1, 1, WHITE);
    }
}
bool dungeonCanStep(Direction d) {
    return dungeon::canStep(DungeonDemo::S, static_cast<uint8_t>(d));
}
