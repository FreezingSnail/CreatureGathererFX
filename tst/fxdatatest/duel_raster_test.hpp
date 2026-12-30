#pragma once
#include "harness/fx_globals.hpp"
#include "fxtest.hpp"
#include "src/engine/battle/BattleScene.hpp"
#include "src/engine/battle/DuelView.hpp"
#include "src/lib/Blit.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/fxdata.h"

namespace duel_raster {

// Rebuild the two 48px actors from the original masked sheets, independently
// of the packed portrait, recoil and badge frames used by the game.
void referenceActor(uint8_t side, uint8_t id, uint8_t recoil, uint8_t pair) {
    const int16_t x = side ? recoil : 80 - recoil;
    Blit::draw(x, 0, 48, 48, battleSprites48 + 4, 2 * id + !side, Blit::PLUSMASK);
    for (uint8_t i = 0; i < 2; ++i, pair >>= 4) {
        const uint8_t type = pair & 15;
        if (type == 15) break;
        const uint8_t left = side ? 12 * i : 116 - 12 * i;
        Blit::fillRectInBounds(left, 36, 12, 12, WHITE);
        Blit::fillRectInBounds(left + 1, 37, 10, 10, BLACK);
        Blit::draw(left + 2, 38, 8, 8, duelIcons + 4, type, Blit::PLUSMASK);
    }
}

uint32_t hash() {
    uint32_t h = 2166136261UL;
    for (uint8_t b : Arduboy2Base::sBuffer) h = (h ^ b) * 16777619UL;
    return h;
}

void line(uint8_t page, uint8_t action, uint8_t amount, uint8_t variation) {
    const uint24_t addr = duelLines + uint24_t(action) * 66560UL +
        uint24_t(amount) * 1024 + uint16_t(variation) * 128;
    FX::readDataBytes(addr, Arduboy2Base::sBuffer + 128u * page, 128);
}

void plate(uint8_t side, uint8_t hp, uint8_t maxHp) {
    const uint24_t addr = duelVital + uint24_t(side) * 1327104UL +
        uint24_t(maxHp) * 9216 + uint16_t(hp) * 64;
    uint8_t *dest = Arduboy2Base::sBuffer + (side ? 48 : 432);
    FX::readDataBytes(addr, dest, 32);
    FX::readDataBytes(addr + 32, dest + 128, 32);
    dest[20] |= hp ? 46 : 32;
    dest[21] |= hp ? 46 : 32;
}

uint32_t playerVitalsHash() {
    uint32_t h = 2166136261UL;
    for (uint8_t page = 3; page <= 4; ++page)
        for (uint8_t x = 48; x < 80; ++x)
            h = (h ^ Arduboy2Base::sBuffer[uint16_t(page) * 128 + x]) * 16777619UL;
    return h;
}

} // namespace duel_raster

inline void checkDuelRasterFrames(FxTest &test) {
    using namespace duel_raster;
    battle::BattleState s = {};
    // Species 2 carries Water/Plant, species 4 Earth. Include a three-digit
    // maximum on one plate and ensure the opponent gets the front portrait.
    s.active[0] = {2, 0x41, 24, 94, 122, 18, 4};
    s.active[1] = {4, 0xf2, 9, 41, 65, 12, 7};
    s.hit[0] = s.active[0];
    s.hit[1] = s.active[1];
    s.partyCount[0] = s.partyCount[1] = 1;
    s.hit[0].hp = 100;
    s.hit[1].hp = 50;
    s.damage[0] = 6;
    s.damage[1] = 9;
    uint32_t worst = 0;
    bool parity = true;
    for (uint8_t first = 0; first < 2; ++first) {
        s.first = first;
        for (uint8_t move = 0; move < 5; ++move) {
            s.reveal[0] = s.reveal[1] = move;
            for (uint8_t sample = 0; sample < 8; ++sample) {
                const uint8_t tick = sample < 4 ? sample * 2 : 16 + (sample - 4) * 2;
                memset(Arduboy2Base::sBuffer, 0, 1024);
                FxReadCounter::resetFrame();
                const uint32_t start = micros();
                battle::BattleScene::draw(s, -1, tick, battle::ResultKind::Attack);
                const uint32_t elapsed = micros() - start;
                if (elapsed > worst) worst = elapsed;
                parity &= FxReadCounter::count() == 0;
                const uint32_t actual = hash();

                // Build the expected frame independently. One impact starts
                // at 0, the other at 16. Round down the amount already lost.
                const bool reply = tick >= 16;
                const uint8_t phase = tick & 15;
                const bool heroHit = reply == !first;
                const uint8_t heroElapsed = heroHit ? phase : reply ? 16 : 0;
                const uint8_t foeElapsed = heroHit ? (reply ? 16 : 0) : phase;
                memset(Arduboy2Base::sBuffer, 0, 1024);
                referenceActor(0, 2, heroHit && phase < 4, 0x41);
                referenceActor(1, 4, !heroHit && phase < 4 ? (phase ? 1 : 2) : 0, 0xf2);
                Blit::fillRectInBounds(48, 0, 32, 48, BLACK);
                plate(0, 100 - 6 * heroElapsed / 16, 122);
                plate(1, 50 - 9 * foeElapsed / 16, 65);
                FX::readDataBytes(duelPanels + (reply ? 96 : 64),
                                  Arduboy2Base::sBuffer + 688, 32);
                line(6, move, first ? 6 : 9, first * 2 + !reply);
                line(7, move, !reply ? 64 : first ? 9 : 6, first ? 4 + reply : 6 + reply);
                parity &= hash() == actual;
            }
        }
    }
    // A late, nonlethal switch keeps showing the outgoing member until tick
    // 16, but completes its three-point HP drain by tick 8.
    s.first = 1;
    s.switched[0] = 2;
    s.hitSlot[0] = 0;
    s.hit[0].hp = 67;
    s.hit[0].maxHp = 70;
    s.active[0].hp = 65;
    s.active[0].maxHp = 65;
    s.damage[0] = 3;
    const uint8_t switchTicks[] = {7, 8, 15, 16};
    for (uint8_t tick : switchTicks) {
        memset(Arduboy2Base::sBuffer, 0, 1024);
        battle::BattleScene::draw(s, -1, tick, battle::ResultKind::Attack);
        const uint32_t actual = playerVitalsHash();
        memset(Arduboy2Base::sBuffer, 0, 1024);
        const uint8_t hp = tick == 7 ? 65 : tick < 16 ? 64 : 65;
        plate(0, hp, tick < 16 ? 70 : 65);
        parity &= playerVitalsHash() == actual;
    }
    test.expectEq(parity, true, F("ordered raster, badges, HP and recoil"));
    Serial.print(F("Worst duel raster us "));
    Serial.println(worst);
    test.expectEq(worst <= 19230UL, true, F("duel raster meets frame budget"));
}
