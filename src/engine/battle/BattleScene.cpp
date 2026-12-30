#include "../../creature/Creature.hpp"
#include "BattleScene.hpp"

#include "BattleLayout.hpp"
#include "../PpGlyph.hpp"
#include "../../lib/Blit.hpp"
#include "../../lib/Text.hpp"
#include "../../fxdata.h"
#include "DuelView.hpp"

#include <Arduboy2.h>
#ifdef TEST
#include "../../../tst/src/FXDataFake.hpp"
#else
#include <ArduboyFX.h>
#endif
#include <avr/pgmspace.h>

namespace battle {
namespace BattleScene {
namespace {

static_assert(duelVital - duelActors == 4UL * 256 * 288, "repack duel portraits");
static_assert(duelLines - duelVital == 2UL * 144 * 144 * 64, "repack duel HP plates");
static_assert(duelPanels - duelLines == 11UL * 65 * 8 * 128, "repack duel results");

void marker(uint8_t page, uint8_t frame) {
    FX::readDataBytes(duelPanels + uint16_t(frame) * 32,
                      Arduboy2Base::sBuffer + 48 + uint16_t(page) * 128, 32);
}

// FOE and YOU each own two complete pages of the centre column. The only
// variable drawing over a plate is the three-slot team indicator.
void actor(const BattleState &s, uint8_t side, const Combatant &body,
           uint8_t slot, uint8_t hp, uint8_t recoil) {
    const uint8_t x = side ? 0 : 80;
    if (body.level) {
        const uint16_t frame = uint16_t(recoil) * 256 + 2 * body.id + (side ^ 1);
        Blit::draw(x, 0, 48, 48, duelActors, frame);
    }
    const uint8_t y = side ? 0 : 24;
    const uint16_t plate = (uint16_t(side) * 144 + body.maxHp) * 144 + hp;
    Blit::draw(48, y, 32, 16, duelVital, plate);
    uint8_t *pip = Arduboy2Base::sBuffer + uint16_t(y) * 16 + 68;
    uint8_t bench = 0;
    for (uint8_t i = 0; i < s.partyCount[side]; ++i, pip += 4) {
        const uint8_t current = i == s.activeSlot[side] ? s.active[side].hp
            : s.bench[side][bench++].hp;
        const uint8_t lit = (i == slot ? hp : current) ? 14 : 0;
        pip[0] |= lit | (i == slot ? 32 : 0);
        pip[1] |= lit | (i == slot ? 32 : 0);
    }
}

void choice(const BattleState &s, uint8_t cursor) {
    const uint8_t pair = s.active[1].duelTypes;
    const uint8_t defender = (pair & 15) * 6 + (((pair >> 4) + 1) & 15);
    const uint8_t moves = s.active[0].attackMask | (duel::livingBench(s, 0) ? 32 : 0);
    const uint16_t row = (uint16_t(defender) * 64 + moves) * 6 + cursor;
    FX::readDataBytes(duelChoices + (uint24_t(row) << 8),
                      Arduboy2Base::sBuffer + 6 * 128, 256);
    marker(5, s.first);
    if (duel::gatherCue(s)) marker(2, 6);
}

// Unlike the HP totals, which are already final in game state, the two
// displayed numbers advance one at a time. Wide multiply keeps Elixir exact.
uint8_t pending(uint8_t amount, uint8_t elapsed) {
    return elapsed >= 16 ? 0 : (uint16_t(amount) * (16 - elapsed) + 15) >> 4;
}

void resultLine(const BattleState &s, uint8_t side, uint8_t tick, ResultKind kind) {
    const uint8_t order = side ^ s.first;
    const uint8_t page = 6 + order;
    uint8_t action = s.reveal[side];
    uint8_t amount = s.damage[side ^ 1];
    if (s.switched[side]) {
        const uint8_t id = order ? s.active[side].id : s.hit[side].id;
        const uint8_t bank = 2 + order * 2 + side + (tick / 16 == order ? 4 : 0);
        nameStrip(uint16_t(bank) * 128 + id, page);
        return;
    }
    // Show the reply's committed type from frame zero. Its damage only
    // appears when it lands. An attack can deal at most 21, so its 64 row
    // is the "NEXT" caption, separate from the canceled zero row.
    if (order && tick < 16 && amount) amount = 64;
    if (action == duel::NO_TYPE) {
        action = 9; // WAIT
        if (!side) {
            if (kind == ResultKind::UseItem) { action = 6; amount = s.healed; }
            if (kind == ResultKind::Gather) action = 7 + s.drawn;
            if (kind == ResultKind::Escape) action = 10;
        }
    }
    const uint16_t strip = ((uint16_t(action) * 65 + amount) * 8) +
        order * 4 + side * 2 + (tick / 16 == order);
    FX::readDataBytes(duelLines + (uint24_t(strip) << 7),
                      Arduboy2Base::sBuffer + uint16_t(page) * 128, 128);
}

} // namespace

void nameStrip(uint16_t frame, uint8_t page) {
    FX::readDataBytes(duelPanels + 256 + (uint24_t(frame) << 7),
                      Arduboy2Base::sBuffer + uint16_t(page) * 128, 128);
}

void draw(const BattleState &s, int8_t cursor, uint8_t tick, ResultKind kind) {
    uint8_t centre = tick < 16 ? 2 : 3;
    if (tick != 255) {
        resultLine(s, 0, tick, kind);
        if (kind != ResultKind::Escape) resultLine(s, 1, tick, kind);
    }
    for (uint8_t side = 0; side < 2; ++side) {
        const Combatant *body = &s.active[side];
        uint8_t hp = body->hp, slot = s.activeSlot[side], recoil = tick == 255 && cursor < 0 ? 3 : 0;
        if (tick != 255) {
            const uint8_t hit = s.damage[side];
            const Combatant &recipient = s.hit[side];
            const bool out = hit && hit == recipient.hp;
            // On a slow switch hold the outgoing member through hit one.
            // A KO gets its full drain and an extra interval to read zero.
            const bool late = s.switched[side] && side != s.first;
            if (tick < (out ? 48 : late ? 16 : 32)) {
                slot = s.hitSlot[side];
                body = &recipient;
                const uint8_t delay = side == s.first ? 16 : 0;
                const uint8_t elapsed = tick < delay ? 0 : tick - delay;
                // Show the final outgoing HP for half a beat before arrival.
                const uint8_t drainElapsed = late && !out ? tick * 2 : elapsed;
                hp = body->hp - hit + pending(hit, drainElapsed);
                if (!side) hp -= pending(s.healed, tick);
                if (tick >= delay && elapsed < 4 && hit)
                    recoil = hit > 6 && elapsed < 2 ? 2 : 1;
            }
            // Keep the settled second hit readable until the new body
            // actually arrives. Only then use its line for the reserve.
            if (out && tick >= (s.active[side].hp ? 48 : 32)) {
                if (s.active[side].hp) {
                    centre = 7;
                    nameStrip(128 + s.active[side].id, 7);
                } else {
                    centre = side ? 4 : 5;
                }
            }
        }
        actor(s, side, *body, slot, hp, recoil);
    }
    if (tick != 255) marker(5, centre);
    else if (cursor >= 0) choice(s, cursor);
}

} // namespace BattleScene
} // namespace battle
