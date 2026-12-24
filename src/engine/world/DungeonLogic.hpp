#pragma once
#include <stdint.h>
#include <string.h>
#include "Ice.hpp"
#ifdef ARDUINO
#include <avr/pgmspace.h>
#define DUNG_PGM PROGMEM
#define DUNG_STR(s) reinterpret_cast<const char *>(PSTR(s))
static inline char dungCh(const char *s, uint8_t i) { return static_cast<char>(pgm_read_byte(s + i)); }
#else
#define DUNG_PGM
#define DUNG_STR(s) (s)
static inline char dungCh(const char *s, uint8_t i) { return s[i]; }
#endif

namespace dungeon {
// Direction order matches engine Direction: UP,RIGHT,DOWN,LEFT.
enum Dir : uint8_t { DUp = 0, DRight = 1, DDown = 2, DLeft = 3 };
enum Outcome : uint8_t { ONone = 0, OTurned, OMoved, OLocked, OBlocked };

static const char kMaps[7][8][17] DUNG_PGM = {
    {"################", "#....#....#....#", "#.a..#..c.#..E.#", "#....#....#....#",
     "#.S..#.a..#.c..#", "#....#..b.#....#", "#.b..#....#....#", "################"},
    {"################", "#~~~~#~~~~~~~E~#", "#~~#~~~~~#~~~~~#", "#~~~~~~#~~~~~~##",
     "#~#~~~~~~~#~~~~#", "#S.~~#~~~~~~~#~#", "#~~~~~~~#~~~~~~#", "################"},
    {"################", "#......#.....E.#", "#...B.O#..B....#", "#.S............#",
     "#......#..O....#", "#..##..#....##.#", "#......#.......#", "################"},
    {"################", "#.....#......E.#", "#..1..#...3....#", "#.....#.....##.#",
     "#.S......#.....#", "#...##...#..2..#", "#........#.....#", "################"},
    {"################", "#...F.....#..E.#", "#..###....#....#", "#.......F......#",
     "#.S.....##.....#", "#....#......F..#", "#....#.........#", "################"},
    {"################", "#..1....2....3.#", "#..............#", "#.###..###..##.#",
     "#..............#", "#.......S......#", "#..............#", "################"},
    {"################", "#.....#......E.#", "#.....#...##...#", "#..ST..........#",
     "#.....#........#", "#.....#..###...#", "#.....#........#", "################"}};

inline const char *name(uint8_t r) {
    switch (r) { case 0: return DUNG_STR("Warps"); case 1: return DUNG_STR("Ice");
        case 2: return DUNG_STR("Blocks"); case 3: return DUNG_STR("Buttons");
        case 4: return DUNG_STR("Facing"); case 5: return DUNG_STR("Doors"); default: return DUNG_STR("Tiles"); }
}
inline const char *title(uint8_t r) {
    switch (r) { case 0: return DUNG_STR("Echo wells"); case 1: return DUNG_STR("Glacier run");
        case 2: return DUNG_STR("Counterweight"); case 3: return DUNG_STR("Three chimes");
        case 4: return DUNG_STR("Watchers"); case 5: return DUNG_STR("Forked passage"); default: return DUNG_STR("Broken seal"); }
}
inline const char *goal(uint8_t r) {
    switch (r) {
    case 0: return DUNG_STR("Step into ringed wells to cross the walls. Reach the arched exit.");
    case 1: return DUNG_STR("Slide over ice until a rock stops you. Land on the exit.");
    case 2: return DUNG_STR("Push both stone cubes onto the hollow plates to open the exit.");
    case 3: return DUNG_STR("Step on the numbered switches in order. The inscription reads \"High, low, middle.\"");
    case 4: return DUNG_STR("Wake the three carved faces. Bump into a carving to face it, then press A.");
    case 5: return DUNG_STR("Enter the door with the right number of dots. A wrong turn sends you to the first fork.");
    default: return DUNG_STR("Face the rune tablet and press A. Arrange its tiles from 1 to 8 with the gap last."); }
}
inline const char *hint(uint8_t r) {
    switch (r) {
    case 0: return DUNG_STR("Enter the lower well. Go up three spaces and right into the next well.");
    case 1: return DUNG_STR("Slide down, then right. Use the short rock columns to change lanes.");
    case 2: return DUNG_STR("Push the left cube right twice, then push the right cube down twice.");
    case 3: return DUNG_STR("The numbers are pitches. Play 3, then 1, then 2.");
    case 4: return DUNG_STR("Stand beside each face and press toward it before using A. Watch which way your collector faces.");
    case 5: return DUNG_STR("Choose the middle door, then the right door, then the left door.");
    default: return DUNG_STR("Move the gap left, up, right, down from the initial arrangement."); }
}
inline const char *clue(uint8_t i) {
    switch (i) { case 0: return DUNG_STR("Two eyes watch the road."); case 1: return DUNG_STR("Count the legs of a tripod."); default: return DUNG_STR("One moon lights the way."); }
}
inline const char *initialMsg(uint8_t r) {
    switch (r) {
    case 0: return DUNG_STR("Each well has a matching partner.");
    case 1: return DUNG_STR("The ice carries you in a straight line.");
    case 2: return DUNG_STR("Cubes can only be pushed.");
    case 3: return DUNG_STR("A wrong note clears the sequence.");
    case 4: return DUNG_STR("0 / 3 awake");
    case 5: return DUNG_STR("Fork 1 / 3 - Two eyes watch the road.");
    default: return DUNG_STR("The tablet is just to your right."); }
}

struct DungeonState {
    uint8_t room = 0, x = 0, y = 0, dir = DRight, progress = 0, litMask = 0;
    uint8_t bx[2] = {0, 0}, by[2] = {0, 0}, nb = 0;
    uint8_t tiles[9] = {1, 2, 3, 4, 8, 5, 7, 6, 0};
    bool editing = false, won = false, selectMode = true, sliding = false;
    uint8_t sel = 0, selInfo = 0, doneMask = 0, warpPending = 0, warpX = 0, warpY = 0;
    uint16_t turns = 0;
    char msg[56] = ""; // longest composed message is 52 chars (wrong-door fork)
};
inline uint8_t countBits(uint8_t v) { uint8_t n = 0; while (v) { n += v & 1; v >>= 1; } return n; }
inline void setMsg(DungeonState &s, const char *src) {
    uint8_t i = 0; if (!src) { s.msg[0] = 0; return; }
    char c; while ((c = dungCh(src, i)) && i < sizeof(s.msg) - 1) { s.msg[i] = c; ++i; } s.msg[i] = 0;
}
inline void appStr(DungeonState &s, const char *src) {
    uint8_t n = static_cast<uint8_t>(strlen(s.msg)), i = 0; char c;
    while ((c = dungCh(src, i)) && n < sizeof(s.msg) - 1) s.msg[n++] = c, ++i; s.msg[n] = 0;
}
inline void appCh(DungeonState &s, char c) { uint8_t n = static_cast<uint8_t>(strlen(s.msg)); if (n < sizeof(s.msg) - 1) { s.msg[n] = c; s.msg[n + 1] = 0; } }
inline void appNum(DungeonState &s, uint8_t v) { if (v >= 10) appCh(s, static_cast<char>('0' + v / 10)); appCh(s, static_cast<char>('0' + v % 10)); }
inline void setMsgNum(DungeonState &s, uint8_t a, const char *mid, uint8_t b, const char *suf) {
    s.msg[0] = 0; appNum(s, a); appStr(s, mid); if (b) appNum(s, b); appStr(s, suf);
}
inline uint8_t flashLen(const char *s) { uint8_t n = 0; while (dungCh(s, n)) ++n; return n; }
inline uint8_t pageCountFor(uint8_t len, uint8_t per) { return per ? static_cast<uint8_t>((len + per - 1) / per) : 1; }
inline char flashPageChar(const char *s, uint8_t page, uint8_t per, uint8_t idx) {
    uint16_t at = static_cast<uint16_t>(page) * per + idx; return at < 255 ? dungCh(s, static_cast<uint8_t>(at)) : 0;
}
inline char cellRaw(const DungeonState &s, int x, int y) {
    if (x < 0 || x > 15 || y < 0 || y > 7) return '#';
    const char *row = kMaps[s.room][y];
#ifdef ARDUINO
    return dungCh(row, static_cast<uint8_t>(x));
#else
    return row[x];
#endif
}
inline int8_t dxOf(uint8_t d) { return d == DRight ? 1 : d == DLeft ? -1 : 0; }
inline int8_t dyOf(uint8_t d) { return d == DDown ? 1 : d == DUp ? -1 : 0; }
inline int boxAt(const DungeonState &s, int x, int y) {
    for (uint8_t i = 0; i < s.nb; ++i) if (s.bx[i] == x && s.by[i] == y) return i; return -1;
}
inline uint8_t platesHeld(const DungeonState &s) { uint8_t n = 0; for (uint8_t i = 0; i < s.nb; ++i) if (cellRaw(s, s.bx[i], s.by[i]) == 'O') ++n; return n; }
inline uint8_t litCount(const DungeonState &s) { return countBits(s.litMask); }
inline bool gateOpen(const DungeonState &s) {
    switch (s.room) {
    case 0: case 1: return true;
    case 2: return s.nb == 2 && platesHeld(s) == 2;
    case 3: return s.progress == 3;
    case 4: return litCount(s) == 3;
    case 5: return false;
    default: return s.progress == 1; }
}
inline int faceIndex(const DungeonState &s, int x, int y) {
    int idx = 0;
    for (int j = 0; j < 8; ++j) for (int i = 0; i < 16; ++i) if (cellRaw(s, i, j) == 'F') { if (i == x && j == y) return idx; ++idx; }
    return -1;
}
inline bool litAt(const DungeonState &s, int x, int y) { int i = faceIndex(s, x, y); return i >= 0 && (s.litMask & (1u << i)); }
inline bool switchHit(const DungeonState &s, char c) {
    static const char seq[] = "312"; return s.room == 3 && c >= '1' && c <= '3' && s.progress > 0 &&
        strchr(seq, c) != nullptr && static_cast<uint8_t>(strchr(seq, c) - seq) < s.progress;
}
inline void findChar(const DungeonState &s, char want, uint8_t nth, uint8_t &ox, uint8_t &oy) {
    ox = oy = 0; uint8_t seen = 0;
    for (int j = 0; j < 8; ++j) for (int i = 0; i < 16; ++i) if (cellRaw(s, i, j) == want) { if (seen == nth) { ox = i; oy = j; return; } ++seen; }
}
inline void win(DungeonState &s) {
    s.won = true; s.sliding = false; s.doneMask = static_cast<uint8_t>(s.doneMask | (1u << s.room));
    s.msg[0] = 0; appStr(s, DUNG_STR("Room cleared!  ")); appNum(s, countBits(s.doneMask)); appStr(s, DUNG_STR(" / 7 complete."));
}
inline void startRoom(DungeonState &s, uint8_t r) {
    s.room = r; uint8_t sx = 0, sy = 0; findChar(s, 'S', 0, sx, sy);
    s.x = sx; s.y = sy; s.dir = DRight; s.progress = 0; s.litMask = 0; s.won = false; s.editing = false;
    s.sliding = false; s.warpPending = 0; s.turns = 0; s.nb = 0;
    for (int j = 0; j < 8 && s.nb < 2; ++j) for (int i = 0; i < 16 && s.nb < 2; ++i)
        if (cellRaw(s, i, j) == 'B') { s.bx[s.nb] = i; s.by[s.nb] = j; ++s.nb; }
    static const uint8_t init[9] = {1, 2, 3, 4, 8, 5, 7, 6, 0}; memcpy(s.tiles, init, 9);
    setMsg(s, initialMsg(r));
}
inline void initState(DungeonState &s) { memset(&s, 0, sizeof(s)); s.selectMode = true; s.sel = 0; startRoom(s, 0); s.selectMode = true; }
inline void enterSelect(DungeonState &s) { s.selectMode = true; s.sel = s.room; s.selInfo = 0; s.sliding = false; s.editing = false; }
inline bool canStep(const DungeonState &s, uint8_t d) {
    if (s.selectMode || s.won || s.editing) return false;
    int nx = s.x + dxOf(d), ny = s.y + dyOf(d); char c = cellRaw(s, nx, ny);
    if (c == '#' || c == 'F' || c == 'T') return false;
    if (c == 'E') return gateOpen(s);
    int b = boxAt(s, nx, ny);
    if (b >= 0) {
        int bx = nx + dxOf(d), by = ny + dyOf(d); char bc = cellRaw(s, bx, by);
        return bc != '#' && bc != 'E' && boxAt(s, bx, by) < 0;
    }
    return true;
}
inline Outcome handleDir(DungeonState &s, uint8_t d) {
    if (s.selectMode) return ONone;
    if (s.won) return ONone;
    ++s.turns;
    if (s.editing) {
        int gap = 0; while (gap < 9 && s.tiles[gap]) ++gap;
        int gx = gap % 3, gy = gap / 3, tx = gx + dxOf(d), ty = gy + dyOf(d);
        if (tx < 0 || tx > 2 || ty < 0 || ty > 2) return OTurned;
        int to = ty * 3 + tx; uint8_t t = s.tiles[gap]; s.tiles[gap] = s.tiles[to]; s.tiles[to] = t;
        static const uint8_t solved[9] = {1, 2, 3, 4, 5, 6, 7, 8, 0};
        if (!memcmp(s.tiles, solved, 9)) { s.editing = false; s.progress = 1; setMsg(s, DUNG_STR("Seal restored! Reach the exit.")); }
        return OMoved;
    }
    s.dir = d;
    int nx = s.x + dxOf(d), ny = s.y + dyOf(d); char c = cellRaw(s, nx, ny);
    if (c == '#' || c == 'F' || c == 'T') return OTurned;
    if (c == 'E' && !gateOpen(s)) { setMsg(s, DUNG_STR("The exit is still locked.")); return OLocked; }
    int b = boxAt(s, nx, ny);
    if (b >= 0) {
        int bx = nx + dxOf(d), by = ny + dyOf(d); char bc = cellRaw(s, bx, by);
        if (bc == '#' || bc == 'E' || boxAt(s, bx, by) >= 0 || bx < 0 || bx > 15 || by < 0 || by > 7) {
            setMsg(s, DUNG_STR("Blocked. Reset if a cube gets stuck.")); return OBlocked;
        }
    }
    s.sliding = s.room == 1 && Ice::continues(
        cellRaw(s, s.x, s.y) == '~', canStep(s, d));
    return OMoved;
}
inline bool slideContinue(const DungeonState &s) {
    if (s.won) return false;
    const bool onIce = cellRaw(s, s.x, s.y) == '~';
    return Ice::continues(onIce, canStep(s, s.dir));
}
inline void pressA(DungeonState &s) {
    if (s.selectMode) return;
    ++s.turns;
    if (s.won) { startRoom(s, static_cast<uint8_t>((s.room + 1) % 7)); return; }
    if (s.editing) { s.editing = false; setMsg(s, DUNG_STR("Tablet closed. Press A to resume.")); return; }
    int nx = s.x + dxOf(s.dir), ny = s.y + dyOf(s.dir); char c = cellRaw(s, nx, ny);
    if (c == 'F' && s.room == 4) {
        int i = faceIndex(s, nx, ny); if (i >= 0) s.litMask = static_cast<uint8_t>(s.litMask | (1u << i));
        if (gateOpen(s)) setMsg(s, DUNG_STR("All awake! Reach the exit."));
        else setMsgNum(s, litCount(s), DUNG_STR(" / 3 awake"), 0, DUNG_STR(""));
    } else if (c == 'T' && s.progress == 0) { s.editing = true; setMsg(s, DUNG_STR("Arrows move the gap. A closes the tablet.")); }
    else if (s.room == 4 || s.room == 6) setMsg(s, DUNG_STR("Face a carving or tablet first."));
}
// Caller must have already accepted OMoved; moves player to (nx,ny) and resolves cell effects.
inline void arrive(DungeonState &s, uint8_t nx, uint8_t ny) {
    s.x = nx; s.y = ny; char c = cellRaw(s, nx, ny);
    int b = boxAt(s, nx, ny);
    if (b >= 0 && s.room == 2) {
        s.bx[b] = static_cast<uint8_t>(nx + dxOf(s.dir)); s.by[b] = static_cast<uint8_t>(ny + dyOf(s.dir));
        if (gateOpen(s)) setMsg(s, DUNG_STR("Both plates held! Reach the exit."));
        else setMsgNum(s, platesHeld(s), DUNG_STR(" / 2 plates held"), 0, DUNG_STR(""));
        c = cellRaw(s, nx, ny);
    }
    if (c == 'E' && gateOpen(s)) { win(s); return; }
    if (c == 'a' || c == 'b' || c == 'c') {
        // Partner: the other cell with same char.
        for (int j = 0; j < 8; ++j) for (int i = 0; i < 16; ++i)
            if (cellRaw(s, i, j) == c && (i != nx || j != ny)) { s.warpX = i; s.warpY = j; }
        s.warpPending = 1; setMsg(s, DUNG_STR("Warped to the matching well.")); return;
    }
    if (s.room == 3 && c >= '1' && c <= '3' && s.progress < 3) {
        static const char seq[] = "312";
        if (c == seq[s.progress]) { ++s.progress; if (s.progress == 3) setMsg(s, DUNG_STR("The exit opens!")); else setMsgNum(s, s.progress, DUNG_STR(" / 3 correct"), 0, DUNG_STR("")); }
        else { s.progress = 0; setMsg(s, DUNG_STR("The chimes fall silent. Start again.")); }
    }
    if (s.room == 5 && c >= '1' && c <= '3') {
        static const char seq[] = "231";
        bool right = c == seq[s.progress];
        s.progress = right ? static_cast<uint8_t>(s.progress + 1) : 0;
        if (s.progress == 3) { win(s); return; }
        uint8_t sx = 0, sy = 0; findChar(s, 'S', 0, sx, sy); s.x = sx; s.y = sy;
        s.msg[0] = 0; if (!right) appStr(s, DUNG_STR("Wrong door. "));
        appStr(s, DUNG_STR("Fork ")); appNum(s, static_cast<uint8_t>(s.progress + 1)); appStr(s, DUNG_STR(" / 3 - ")); appStr(s, clue(s.progress));
    }
}
inline void applyWarp(DungeonState &s, uint8_t x, uint8_t y) { s.x = x; s.y = y; s.warpPending = 0; }
inline void resetCurrent(DungeonState &s) { uint8_t d = s.doneMask; startRoom(s, s.room); s.doneMask = d; }
inline void selectDir(DungeonState &s, uint8_t d) {
    if (d == DUp || d == DLeft) s.sel = static_cast<uint8_t>((s.sel + 6) % 7);
    else s.sel = static_cast<uint8_t>((s.sel + 1) % 7);
}
inline uint16_t tileFor(const DungeonState &s, int x, int y) {
    char c = cellRaw(s, x, y); int b = boxAt(s, x, y);
    if (b >= 0) return cellRaw(s, x, y) == 'O' ? 247 : 246;
    switch (c) {
    case '#': return 498; case '~': return 392; case 'E': return gateOpen(s) ? 248 : 250;
    case 'O': return 565; case 'F': return 143; case 'T': return 505;
    case 'a': case 'b': case 'c': return 537;
    case '1': case '2': case '3': return s.room == 5 ? 248 : static_cast<uint16_t>(500 + (c - '1'));
    default: return 550; }
}
inline bool solvedTiles(const DungeonState &s) { static const uint8_t t[9] = {1,2,3,4,5,6,7,8,0}; return !memcmp(s.tiles, t, 9); }
} // namespace dungeon
