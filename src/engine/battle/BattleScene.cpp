#include "../../creature/Creature.hpp"
#include "BattleScene.hpp"

#include "BattleLayout.hpp"
#include "../PpGlyph.hpp"
#include "../../lib/Blit.hpp"
#include "../../lib/Text.hpp"
#include "../../fxdata.h"
#include "DuelView.hpp"

#include <Arduboy2.h>
#include <avr/pgmspace.h>

namespace battle {
namespace BattleScene {
namespace {

uint8_t hpWidth(uint8_t hp, uint8_t maximum) {
    if (maximum == 0) return 0;
    if (hp > maximum) hp = maximum;
    uint8_t width = static_cast<uint8_t>(static_cast<uint16_t>(hp) * 28u / maximum);
    // A living creature with a positive maximum always shows at least one track
    // pixel, so a low HP that still rounds down stays visible. Zero HP is empty.
    if (width == 0 && hp != 0) width = 1;
    return width;
}

void drawHp(const Combatant &creature, uint8_t y, uint8_t hp) {
    Blit::fillRectInBounds(48, y, 32, 20, BLACK);
    // The duel HUD shows numerals on both sides; the foe panel drops the FOE
    // label and hugs its numerals to the top so they stay disjoint from the
    // y=10 bar.
    if (y != 0) {
        PpGlyph::draw(50, y, 9389);
        PpGlyph::draw(54, y, 31599);
        PpGlyph::draw(58, y, 31597);
    }
    const uint8_t numberY = y == 0 ? 1 : y + 7;
    const uint8_t end = PpGlyph::number(50, numberY, hp);
    PpGlyph::draw(end, numberY, 0b001001010100100);
    PpGlyph::number(end + 4, numberY, creature.maxHp);

    const uint8_t barY = y == 0 ? 10 : 35;
    Blit::fillRectInBounds(49, barY, 30, 3, WHITE);
    Blit::fillRectInBounds(50, barY + 1, 28, 1, BLACK);
    Blit::fillRectInBounds(50, barY + 1, hpWidth(hp, creature.maxHp), 1, WHITE);
}

// Duel team pips: one cell per original member, alive = 2x3, active underline
// 2x1 at y+4. Positions match mock/duel-bonus.html (x = 72 + slot*3; foe y=2,
// you y=27). Uses only resident state, so it is metadata-read free.
void drawPips(const BattleState &state, uint8_t side, uint8_t y) {
    const uint8_t count = state.partyCount[side] > PARTY_SIZE
        ? PARTY_SIZE : state.partyCount[side];
    const uint8_t active = state.activeSlot[side];
    uint8_t bench = 0;
    for (uint8_t original = 0; original < count; ++original) {
        const uint8_t hp = original == active
            ? state.active[side].hp : state.bench[side][bench].hp;
        if (original != active) ++bench;
        const uint8_t x = static_cast<uint8_t>(72 + original * 3);
        if (hp != 0) Blit::fillRectInBounds(x, y, 2, 3, WHITE);
        if (original == active) Blit::fillRectInBounds(x, y + 4, 2, 1, WHITE);
    }
}

// Icon sheet frames (tools/export-duel-icons.mjs): white-ink 0..6, black-ink
// 7..13. A white-ink PLUSMASK stencil paints white; a black-ink frame clears to
// black, so the selected (white) cell shows the mock's inverted black glyph.
constexpr uint8_t DUEL_ICON_DARK = 7;
constexpr uint8_t DUEL_MARK_UP_WHITE = 5;
constexpr uint8_t DUEL_MARK_DOWN_WHITE = 6;
constexpr uint8_t DUEL_MARK_UP_DARK = 12;
constexpr uint8_t DUEL_MARK_DOWN_DARK = 13;

#ifdef __AVR__
__attribute__((noinline))
#endif
void drawDuelIcon(uint8_t x, uint8_t y, uint8_t frame) {
    Blit::draw(x, y, 8, 8, duelIcons + 4, frame, Blit::PLUSMASK);
}

// Type badges pinned to each creature art: white 12x12 frame, black 10x10 inner,
// 8x8 type icon. The player creature sits at the right (Side::Player == 0), so
// player chips read bottom-right and foe chips bottom-left (mock).
void drawBadges(const BattleState &state) {
    for (uint8_t side = 0; side < 2; ++side) {
        // An empty active slot (level 0) has no real types; skip its badge so a
        // drained side never renders a fold-of-NONE (type 255) chip.
        if (state.active[side].level == 0) continue;
        const bool isPlayer = side == static_cast<uint8_t>(Side::Player);
        uint8_t types[2];
        const uint8_t count = duel::activeTypes(state.active[side].duelTypes, types);
        for (uint8_t i = 0; i < count && i < 2; ++i) {
            const uint8_t x = isPlayer ? static_cast<uint8_t>(113 - i * 12)
                                       : static_cast<uint8_t>(1 + i * 12);
            Blit::fillRectInBounds(x - 1, 36, 12, 12, WHITE);
            Blit::fillRectInBounds(x, 37, 10, 10, BLACK);
            drawDuelIcon(static_cast<uint8_t>(x + 1), 38, types[i]);
        }
    }
}

void drawTypeIcon(uint8_t x, uint8_t y, uint8_t type, bool selected) {
    const uint8_t frame = selected
        ? static_cast<uint8_t>(DUEL_ICON_DARK + type) : type;
    drawDuelIcon(x, y, frame);
}

// A text string raster retains one leading blank glyph slot (5 bytes for the
// 5x6 font), and each frame is (chars+1)*5 bytes wide. Draw only the authored
// glyphs so labels fit their cells: skip the leading blank (frame 0) or the
// leading blank of the inverted frame (frame 1), always compiled at frame 0
// with the trimmed visible width as the stride.
void drawDuelLabel(uint8_t x, uint8_t y, uint24_t address, uint8_t visibleWidth,
                   bool dark) {
    const uint24_t base = address + (dark ? visibleWidth + 10 : 5);
    Blit::draw(x, y, visibleWidth, 8, base, 0, Blit::OVERWRITE);
}

void drawMarker(uint8_t x, uint8_t y, uint8_t marker, bool selected) {
    const uint8_t frame = marker == 1
        ? (selected ? DUEL_MARK_UP_DARK : DUEL_MARK_UP_WHITE)
        : (selected ? DUEL_MARK_DOWN_DARK : DUEL_MARK_DOWN_WHITE);
    drawDuelIcon(x, y, frame);
}

// Compact pick row + centre strip (mock drawDuelMoveRow / choice centre).
void drawDuelChoice(const BattleState &state, int8_t cursor) {
    duel::Cells cells;
    duel::buildCells(state, 0, cells);
    static const uint8_t kCellWidths[7] PROGMEM = {
        0, 120, 60, 40, 30, 24, 20
    };
    const uint8_t count = cells.count;
    const uint8_t cell = pgm_read_byte(kCellWidths + count);
    uint8_t x = 4;
    for (uint8_t index = 0; index < count; ++index) {
        const bool selected = cursor >= 0 && static_cast<uint8_t>(cursor) == index;
        if (selected) Blit::fillRectInBounds(x, 48, static_cast<uint8_t>(cell - 2), 14, WHITE);
        if (index < cells.options) {
            drawTypeIcon(static_cast<uint8_t>(x + (cell - 2 - 8) / 2), 50,
                         cells.types[index], selected);
            if (cells.markers[index] != 0)
                drawMarker(static_cast<uint8_t>(x + cell - 10), 50,
                           cells.markers[index], selected);
        } else if (cells.swap && index == cells.options) {
            const uint8_t labelX = static_cast<uint8_t>(x + (cell - 2 - 20) / 2);
            drawDuelLabel(labelX, 53, duelSwap, 20, selected);
        } else {
            const uint8_t labelX = static_cast<uint8_t>(x + (cell - 2 - 20) / 2);
            drawDuelLabel(labelX, 53, duelWait, 20, selected);
        }
        x = static_cast<uint8_t>(x + cell);
    }

    // Centre: R# then the selected cell's type icon (or SWAP label). The visible
    // glyphs keep the strip within x48..79 (R 5px, digits, then content). A
    // gatherable wild replaces that content with the persistent GATHER cue (30px
    // label, 35px frame) at the same origin and no track row below it (P12).
    if (duel::gatherCue(state)) {
        // Packet P12: the centre GATHER label is the retained discoverable
        // cue on every gatherable wild. The interim guided lesson's gauge
        // fill and B-glyph prompt are retired with it: no production entry
        // creates a guided battle since P11, and the flash reserve cannot
        // carry presentation for a path ordinary play never reaches. The
        // guided mechanics (progress banking, predicates) are unchanged.
        drawDuelLabel(48, 41, gather, 30, false);
        return;
    }
    drawDuelLabel(48, 41, duelRound, 5, false);
    const uint8_t numberEnd = PpGlyph::number(53, 41, cells.round);
    const uint8_t contentX = numberEnd > 60 ? 60 : numberEnd;
    const bool onSwap = cells.swap && cursor >= 0 &&
                        static_cast<uint8_t>(cursor) == cells.options;
    if (onSwap) {
        drawDuelLabel(contentX, 41, duelSwap, 20, false);
    } else if (cursor >= 0 && static_cast<uint8_t>(cursor) < cells.options) {
        drawDuelIcon(contentX, 40, cells.types[cursor]);
    }
}

// Duel footer caption lookup: each non-None entry is address low/mid then the
// bitmap width; all authored caption strings sit in the 0x01xxxx FX page.
// Byte-packed PROGMEM shares one decode path instead of eighteen constant
// loads.
constexpr uint8_t kDuelCaptionCount = 17;
static_assert((duelBonusWin >> 16) == 1 && (duelBonusLose >> 16) == 1 &&
              (duelWeakWin >> 16) == 1 && (duelWeakLose >> 16) == 1 &&
              (duelRpsWin >> 16) == 1 && (duelRpsLose >> 16) == 1 &&
              (duelTrade >> 16) == 1 && (duelDefaultWin >> 16) == 1 &&
              (duelSwap >> 16) == 1 && (duelWait >> 16) == 1 &&
              (gather >> 16) == 1 && (battleGathered >> 16) == 1 &&
              (battleFled >> 16) == 1 && (battleWin >> 16) == 1 &&
              (battleDefeat >> 16) == 1 && (duelDraw >> 16) == 1 &&
              (battleEscaped >> 16) == 1,
              "duel captions must stay in the 0x01xxxx FX page");
const uint8_t kDuelCaptions[kDuelCaptionCount * 3] PROGMEM = {
    // address lo, mid, width (feedback 1..17)
    static_cast<uint8_t>(duelBonusWin), static_cast<uint8_t>(duelBonusWin >> 8), 50,
    static_cast<uint8_t>(duelBonusLose), static_cast<uint8_t>(duelBonusLose >> 8), 55,
    static_cast<uint8_t>(duelWeakWin), static_cast<uint8_t>(duelWeakWin >> 8), 45,
    static_cast<uint8_t>(duelWeakLose), static_cast<uint8_t>(duelWeakLose >> 8), 50,
    static_cast<uint8_t>(duelRpsWin), static_cast<uint8_t>(duelRpsWin >> 8), 40,
    static_cast<uint8_t>(duelRpsLose), static_cast<uint8_t>(duelRpsLose >> 8), 45,
    static_cast<uint8_t>(duelTrade), static_cast<uint8_t>(duelTrade >> 8), 30,
    static_cast<uint8_t>(duelDefaultWin), static_cast<uint8_t>(duelDefaultWin >> 8), 60,
    static_cast<uint8_t>(duelSwap), static_cast<uint8_t>(duelSwap >> 8), 25,
    static_cast<uint8_t>(duelWait), static_cast<uint8_t>(duelWait >> 8), 25,
    static_cast<uint8_t>(gather), static_cast<uint8_t>(gather >> 8), 35,
    static_cast<uint8_t>(battleGathered), static_cast<uint8_t>(battleGathered >> 8), 45,
    static_cast<uint8_t>(battleFled), static_cast<uint8_t>(battleFled >> 8), 25,
    static_cast<uint8_t>(battleWin), static_cast<uint8_t>(battleWin >> 8), 20,
    static_cast<uint8_t>(battleDefeat), static_cast<uint8_t>(battleDefeat >> 8), 35,
    static_cast<uint8_t>(duelDraw), static_cast<uint8_t>(duelDraw >> 8), 25,
    static_cast<uint8_t>(battleEscaped), static_cast<uint8_t>(battleEscaped >> 8), 40,
};

void duelCaption(uint8_t feedback, uint24_t &address, uint8_t &width) {
    address = 0;
    width = 0;
    if (feedback == 0 || feedback > kDuelCaptionCount) return;
    const uint8_t *row =
        kDuelCaptions + static_cast<uint16_t>(feedback - 1) * 3u;
    address = static_cast<uint24_t>(0x010000u) |
              static_cast<uint24_t>(pgm_read_byte(row)) |
              (static_cast<uint24_t>(pgm_read_byte(row + 1)) << 8);
    width = pgm_read_byte(row + 2);
}

// One signed damage figure: a dash then the number.
void drawDamage(uint8_t x, uint8_t y, uint8_t amount) {
    Blit::fillRectInBounds(x, y + 2, 3, 1, WHITE);
    PpGlyph::number(static_cast<uint8_t>(x + 4), y, amount);
}

// Result footer: both revealed move icons with 'vs', the caption and both
// damage figures. The mock prints the player's outgoing damage first, so
// damage[opponent] (dealt to the foe) precedes damage[player].
void drawDuelFeedback(const BattleState &state) {
    Blit::fillRectInBounds(0, 48, 128, 16, BLACK);
    if (state.reveal[0] != duel::NO_TYPE)
        drawDuelIcon(6, 50, state.reveal[0]);
    if (state.reveal[1] != duel::NO_TYPE)
        drawDuelIcon(30, 50, state.reveal[1]);
    if (state.reveal[0] != duel::NO_TYPE || state.reveal[1] != duel::NO_TYPE)
        drawDuelLabel(18, 51, duelVs, 10, false);

    uint24_t caption = 0;
    uint8_t width = 0;
    duelCaption(state.feedback, caption, width);
    // Packet P12: a non-terminal draw hit names the actual lure and its new
    // stack count in the caption row (tier part, type part, count), cached
    // by value at the result-entry transition -- the footer itself reads no
    // metadata. A terminal hit keeps its outcome caption here; the draw_hit
    // text pages that follow the dwell still report the retained lure.
    const duel::DrawLureResult &lure = duel::drawLureCache();
    const bool namedHit =
        state.feedback == static_cast<uint8_t>(duel::Feedback::Gathered) &&
        lure.itemId != 255;
    if (namedHit) {
        const uint8_t w0 = lure.width[0];
        const uint8_t w1 = lure.width[1];
        drawText(42, 48, lure.addr[0], w0, 0);
        if (lure.addr[1] != 0)
            drawText(static_cast<uint8_t>(42 + w0), 48, lure.addr[1], w1, 0);
        const uint8_t countX = static_cast<uint8_t>(42 + w0 + w1);
        if (countX < 118) PpGlyph::number(countX, 48, lure.count);
    } else if (caption != 0) {
        drawText(42, 48, caption, width, 0);
    }

    // A gather round deals no move damage to the foe, so its figure would
    // only print a misleading "-0"; the foe's reply figure stays.
    const bool gathering =
        state.feedback == static_cast<uint8_t>(duel::Feedback::Gather) ||
        lure.itemId != 255;
    if (!gathering) drawDamage(42, 56, state.damage[1]);
    drawDamage(66, 56, state.damage[0]);
}

void drawCreature(const Combatant &creature, uint8_t side, uint8_t inset) {
    const bool isPlayer = side == static_cast<uint8_t>(Side::Player);
    const uint8_t base = isPlayer ? battle_layout::playerX : 0;
    // A target reaction shifts the sprite inward by at most 2px; clear the
    // 50px union of the resting and inset positions so no stale column stays.
    const uint8_t clearX = isPlayer
        ? static_cast<uint8_t>(battle_layout::playerX - 2) : 0;
    Blit::fillRectInBounds(clearX, 0, battle_layout::spriteSize + 2,
                   battle_layout::spriteSize, BLACK);
    // level 0 is the empty-active sentinel (empty or exhausted party). Draw no
    // sprite, so a drained slot never renders species 0 as an occupied creature.
    // Species 0 at a real level is a normal creature and still draws.
    if (creature.level == 0) return;
    if (creature.id >= Creature::SPECIES_COUNT) return;

    const uint16_t frame = static_cast<uint16_t>(creature.id) * 2u +
        (isPlayer ? 1u : 0u);
    const uint8_t x = static_cast<uint8_t>(
        isPlayer ? base - inset : base + inset);
    Blit::draw(x, 0, battle_layout::spriteSize, battle_layout::spriteSize,
               battleSprites48 + 4, frame, Blit::PLUSMASK);
}

} // namespace

void draw(const BattleState &state, int8_t duelCursor, uint8_t resultTick,
          uint8_t resultFlags) {
    // Index only the two active slots. This renderer does not construct a
    // BattleView or scan the party and move tables.
    const uint8_t reactTick = resultTick < 4 ? resultTick : 4;
    uint8_t hp[2] = {
        state.active[static_cast<uint8_t>(Side::Player)].hp,
        state.active[static_cast<uint8_t>(Side::Opponent)].hp};
    for (uint8_t side = 0; side < 2; ++side) {
        // Optional target-only recoil: for the first four Result frames each
        // side that took damage this round (and did not faint) shifts 2px then
        // 1px inward, away from the screen edge. Fainted sides auto-promote
        // and stay put; zero-damage/switch/escape rounds never shift.
        const bool faint = (resultFlags >> (3 + side)) & 1;
        uint8_t inset = 0;
        if (state.damage[side] != 0 && !faint)
            inset = reactTick < 2 ? 2 : (reactTick < 4 ? 1 : 0);
        drawCreature(state.active[side], side, inset);
        // Optional compact HP drain: displayed numbers and bars interpolate
        // from clamped pre-hit HP at tick 0 to exact final HP by tick 16, then
        // settle for the remaining 52 Result frames. Resident HP is final
        // immediately; faint sides and zero-damage rounds draw final at once.
        if (resultTick < 16 && !faint) {
            const uint8_t end = hp[side];
            uint16_t start = static_cast<uint16_t>(end) + state.damage[side];
            if (start > state.active[side].maxHp)
                start = state.active[side].maxHp;
            if (start > end) {
                const uint16_t delta = start - end;
                hp[side] = static_cast<uint8_t>(
                    start - (delta * resultTick) / 16);
            }
        }
    }
    // The canonical duel HUD shows numeric HP and a bar on both sides.
    drawHp(state.active[static_cast<uint8_t>(Side::Opponent)], 0, hp[1]);
    drawHp(state.active[static_cast<uint8_t>(Side::Player)], 20, hp[0]);
    drawBadges(state);
    // The native HUD keeps three-digit HP numerals (up to x77) and the pips both
    // visible: the pips move below the foe numerals (y13) and above the player
    // numerals, right of the YOU label (y21). Documented layout accommodation;
    // see tst/fxdatatest/duel_session_integration_test.hpp.
    drawPips(state, static_cast<uint8_t>(Side::Opponent), 13);
    drawPips(state, static_cast<uint8_t>(Side::Player), 21);
    if (state.feedback != 0) drawDuelFeedback(state);
    else if (duelCursor >= 0) drawDuelChoice(state, duelCursor);
}

} // namespace BattleScene
} // namespace battle
