#pragma once
// Compact duel view helpers (CreatureGathererFX-d73i.2). Pure, stateless reads
// of the resident BattleState used by both the session resolver and the duel
// renderer, so the pick row, centre, badges and feedback all derive from one
// source. No FX reads and no allocation; inline under the duel flag except the
// shared active-type fold, which is defined once in BattleSession.cpp.
#ifdef CGFX_DUEL_BATTLE

#include <stdint.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#endif
#include "BattleState.hpp"
#include "DuelKernel.hpp"

namespace duel {

// Feedback caption kinds, pinned to the mock/duel-bonus.html vocabulary plus the
// reused wild gather/escape/terminal captions. A terminal outcome always owns
// the caption so a win/lose/draw/flee/gather/escape is never hidden behind the
// round spelling; a progress-only gather keeps the in-progress "gather" caption.
enum class Feedback : uint8_t {
    None = 0,
    BonusWin,
    BonusLose,
    WeakWin,
    WeakLose,
    RpsWin,
    RpsLose,
    Trade,
    DefaultWin,
    Swap,
    Wait,
    Gather,    // gather round that neither acquired nor terminated
    Gathered,  // Outcome::Gathered
    Fled,      // Outcome::Fled
    Win,       // Outcome::Win
    Lose,      // Outcome::Lose
    Draw,      // Outcome::Draw (simultaneous KO)
    Escape,    // Outcome::Escaped (wild escape)
};

// Per-cell pick-row view. Cell order mirrors the mock: attack cells in ascending
// folded-type order (one per set mask bit), then SWAP (living bench), then WAIT
// (empty mask).
struct Cells {
    uint8_t count;      // total selectable cells (1..6)
    uint8_t options;    // usable attack cells (0..5)
    uint8_t swap;       // 1 when a living bench offers the SWAP cell
    uint8_t wait;       // 1 when the mask has no usable attack (WAIT cell)
    uint8_t round;      // 1-based round number
    uint8_t types[5];   // folded type per attack cell
    uint8_t markers[5]; // 0 none, 1 bonus (up), 2 weak (down)
    uint8_t slots[5];   // ascending option index per attack cell
};

// Folded active creature types for one side (1 or 2 distinct), unpacked from
// the Tools-precomputed pair (A06): low nibble primary in out[0], high nibble
// secondary (15 = absent or collapsed duplicate). Defined once in
// BattleSession.cpp so the resolver and this view share one body.
uint8_t activeTypes(uint8_t pair, uint8_t *out);

inline uint8_t usableOptionCount(const battle::BattleState &state, uint8_t side)
{
    return maskOptionCount(state.active[side].attackMask);
}

// Folded type of the option'th set mask bit (ascending type order).
inline uint8_t optionType(const battle::BattleState &state, uint8_t side,
                          uint8_t option)
{
    return maskOptionType(state.active[side].attackMask, option);
}

// True when any living member other than the active one exists (SWAP offered).
inline bool livingBench(const battle::BattleState &state, uint8_t side)
{
    const uint8_t count = state.partyCount[side] > PARTY_SIZE
        ? PARTY_SIZE : state.partyCount[side];
    const uint8_t active = state.activeSlot[side];
    for (uint8_t original = 0; original < count; ++original) {
        if (original == active) continue;
        const uint8_t bench = original < active ? original
                                                : static_cast<uint8_t>(original - 1);
        if (state.bench[side][bench].hp != 0) return true;
    }
    return false;
}

// Bonus marker for a cell: up (1) when the move's type beats any defender type,
// down (2) when it loses to one and beats none, else none (0).
inline uint8_t markerFor(uint8_t moveType, const uint8_t *defenderTypes,
                         uint8_t defenderCount)
{
    const uint8_t mod = creatureModifier(moveType, defenderTypes, defenderCount);
    return mod > MOD_SAME ? 1 : mod < MOD_SAME ? 2 : 0;
}

// Build the pick-row view for one side from resident state only.
inline void buildCells(const battle::BattleState &state, uint8_t side, Cells &out)
{
    out.options = usableOptionCount(state, side);
    out.swap = livingBench(state, side) ? 1 : 0;
    out.wait = out.options == 0 ? 1 : 0;
    out.round = state.round;
    out.count = static_cast<uint8_t>(out.options + out.swap + out.wait);
    if (out.count == 0) out.count = 1;

    uint8_t defenderTypes[2];
    const uint8_t defenderCount =
        activeTypes(state.active[side == 0 ? 1 : 0].duelTypes, defenderTypes);
    for (uint8_t option = 0; option < out.options; ++option) {
        const uint8_t type = optionType(state, side, option);
        out.types[option] = type;
        out.markers[option] = markerFor(type, defenderTypes, defenderCount);
        out.slots[option] = option;
    }
    for (uint8_t option = out.options; option < 5; ++option) {
        out.types[option] = NO_TYPE;
        out.markers[option] = 0;
        out.slots[option] = 255;
    }
}

// Persistent centre-strip GATHER cue: a gatherable wild only. Trainers and
// ordinary wilds keep the round/type content; the cue never adds a pick cell,
// so the B action page stays the selector.
inline bool gatherCue(const battle::BattleState &state)
{
    return state.gatherable != 0 && state.trainer == 0;
}

// Capture-progress track width: round(32*progress/need). Packet P12 retires
// the gauge entirely: zero for ordinary gatherables (stale progress bytes
// included), trainers and fresh captures, and the battle scene no longer
// draws a fill for any side. The guided-fill arithmetic is retained here
// only as the host-contracted predicate. `need` is always a real wild
// requirement (8..24, BattleSetup::wildNeed), never zero.
constexpr uint8_t GATHER_TRACK_WIDTH = 32;

inline uint8_t gatherTrackWidth(const battle::BattleState &state)
{
    if (!gatherCue(state) || !state.guided) return 0;
    return static_cast<uint8_t>(
        (static_cast<uint16_t>(GATHER_TRACK_WIDTH) * state.gather.progress +
         state.gather.need / 2) / state.gather.need);
}

// Packet P12 draw-result cache: on a committed GATHER hit the result footer
// names the drawn lure and its new stack count. The two name-part addresses
// are resolved from the FX index tables once at the result-entry transition
// (BattleFlow) and held by value here together with their glyph-count
// widths, so the per-frame footer only rasterizes resident bytes and steady
// battle frames stay metadata-read free. itemId 255 = no hit cached.
struct DrawLureResult {
    uint24_t addr[2];
    uint8_t width[2];
    uint8_t count;
    uint8_t itemId;
};

inline DrawLureResult &drawLureCache()
{
    static DrawLureResult cache{};
    return cache;
}

inline void clearDrawLure()
{
    DrawLureResult &cache = drawLureCache();
    cache.addr[0] = cache.addr[1] = 0;
    cache.width[0] = cache.width[1] = 0;
    cache.count = 0;
    cache.itemId = 255;
}

// Width in pixels of one lure name part (tier part 0, type part 1) for a
// lure id, from the authored glyph counts: retained leading blank cell
// included, matching drawText widths everywhere else. Transition-side only
// (the footer reads the cached widths); tables stay in flash on AVR.
inline uint8_t lurePartWidth(uint8_t id, uint8_t part)
{
#ifdef __AVR__
    static const uint8_t tierChars[] PROGMEM = {5, 4, 4};
    static const uint8_t typeChars[] PROGMEM = {6, 5, 4, 5, 4, 9, 5, 5};
    if (id >= 24) return 0;
    const uint8_t type = static_cast<uint8_t>((id * 86u) >> 8);
    const uint8_t tier = static_cast<uint8_t>(id - type * 3);
    const uint8_t chars = part == 0
        ? pgm_read_byte(tierChars + tier)
        : pgm_read_byte(typeChars + type);
#else
    static const uint8_t tierChars[] = {5, 4, 4};
    static const uint8_t typeChars[] = {6, 5, 4, 5, 4, 9, 5, 5};
    if (id >= 24) return 0;
    const uint8_t type = static_cast<uint8_t>((id * 86u) >> 8);
    const uint8_t tier = static_cast<uint8_t>(id - type * 3);
    const uint8_t chars = part == 0 ? tierChars[tier] : typeChars[type];
#endif
    return static_cast<uint8_t>((chars + 1) * 5);
}

// Caption for an attacking trade/win/lose round: the player's move relation
// against the opponent's move, labelled by the creature-type bonus on the side
// that lands the win (mock/duel-bonus.html drawDuelFeedback + duelResolve).
inline Feedback attackFeedback(uint8_t relation, uint8_t yourMod, uint8_t foeMod)
{
    if (relation == REL_WIN)
        return yourMod > MOD_SAME ? Feedback::BonusWin
             : yourMod < MOD_SAME ? Feedback::WeakWin : Feedback::RpsWin;
    if (relation == REL_LOSE)
        return foeMod > MOD_SAME ? Feedback::BonusLose
             : foeMod < MOD_SAME ? Feedback::WeakLose : Feedback::RpsLose;
    return Feedback::Trade;
}

} // namespace duel
#endif
