#pragma once
#include "harness/fx_globals.hpp"
#include "fxtest.hpp"
#include "src/engine/battle/BattleScene.hpp"
#include "src/engine/battle/DuelView.hpp"
#include "src/engine/PpGlyph.hpp"
#include "src/lib/Blit.hpp"
#include "src/lib/Text.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/item/ItemNames.hpp"

namespace original {
using namespace battle;
void drawDuelIcon(uint8_t x, uint8_t y, uint8_t frame) {
    Blit::draw(x, y, 8, 8, duelIcons + 4, frame, Blit::PLUSMASK);
}

// Type badges pinned to each creature art: white 12x12 frame, black 10x10 inner,
// 8x8 type icon. The player creature sits at the right (Side::Player == 0), so
// player chips read bottom-right and foe chips bottom-left (mock).
void drawBadges(const battle::BattleState &state) {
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

void drawDuelLabel(uint8_t x, uint8_t y, uint24_t address, uint8_t visibleWidth,
                   bool dark) {
    const uint24_t base = address + (dark ? visibleWidth + 10 : 5);
    Blit::draw(x, y, visibleWidth, 8, base, 0, Blit::OVERWRITE);
}

void duelCaption(uint8_t feedback, uint24_t &address, uint8_t &width) {
    struct Row { uint24_t address; uint8_t width; };
    static const Row rows[] PROGMEM = {
        {0, 0},
        {duelBonusWin, 50},
        {duelBonusLose, 55},
        {duelWeakWin, 45},
        {duelWeakLose, 50},
        {duelRpsWin, 40},
        {duelRpsLose, 45},
        {duelTrade, 30},
        {duelDefaultWin, 60},
        {duelSwap, 25},
        {duelWait, 25},
        {gather, 35},
        {battleGathered, 45},
        {battleFled, 25},
        {battleWin, 20},
        {battleDefeat, 35},
        {duelDraw, 25},
        {battleEscaped, 40},
    };
    Row row;
    memcpy_P(&row, rows + feedback, sizeof(row));
    address = row.address;
    width = row.width;
}

// One signed damage figure: a dash then the number.
void drawDamage(uint8_t x, uint8_t y, uint8_t amount) {
    Blit::fillRectInBounds(x, y + 2, 3, 1, WHITE);
    PpGlyph::number(static_cast<uint8_t>(x + 4), y, amount);
}

// Result footer: both revealed move icons with 'vs', the caption and both
// damage figures. The mock prints the player's outgoing damage first, so
// damage[opponent] (dealt to the foe) precedes damage[player].
void drawDuelFeedback(const battle::BattleState &state) {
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
    const duel::DrawLureResult &lure = duel::drawLureCache();
    const bool namedHit =
        state.feedback == static_cast<uint8_t>(duel::Feedback::Gathered) &&
        lure.itemId != 255;
    if (!namedHit && caption != 0) {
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

}

static uint32_t rasterHash() {
    uint32_t hash = 2166136261UL;
    for (uint8_t byte : Arduboy2Base::sBuffer) hash = (hash ^ byte) * 16777619UL;
    return hash;
}

inline void checkDuelRasterFrames(FxTest &test) {
    battle::BattleState state = {};
    const uint8_t gathered = static_cast<uint8_t>(duel::Feedback::Gathered);
    uint32_t worst = 0;
    bool parity = true;
    for (uint8_t sample = 1; sample <= 19; ++sample) {
        duel::clearDrawLure();
        if (sample >= 18) {
            auto &lure = duel::drawLureCache();
            lure.itemId = 0;
            lure.count = 42;
        }
        // The named hit owns the caption only while the duel continues.
        // On a lethal reply the result must still show the terminal loss.
        const uint8_t feedback = sample == 18 ? gathered :
            sample == 19 ? static_cast<uint8_t>(duel::Feedback::Lose) : sample;
        const bool tie = feedback == static_cast<uint8_t>(duel::Feedback::Draw);
        const bool swap = feedback == static_cast<uint8_t>(duel::Feedback::Swap);
        const uint8_t flags = tie ? 24 : (sample == 5 || sample == 19) ? 8 : 0;
        for (uint8_t i = 0; i < 2; ++i) {
            auto &active = state.active[i];
            active.id = (sample + i) % 5;
            active.level = (sample == 7 && i == 0) ? 0 : 1;
            active.hp = (flags & (8u << i)) ? 0 : 12;
            active.maxHp = 20;
            active.duelTypes = (sample & 1 ? 0xf0 : ((sample + i + 1) % 5) << 4)
                | ((sample + i) % 5);
            state.damage[i] = (swap || (sample >= 18 && i == 1)) ? 0 : sample + i;
            state.reveal[i] = !swap && (sample & (1 << i)) ? (sample + i) % 5 : duel::NO_TYPE;
        }
        memset(Arduboy2Base::sBuffer, 0xaa, sizeof Arduboy2Base::sBuffer);
        state.feedback = feedback;
        FxReadCounter::resetFrame();
        const uint32_t start = micros();
        battle::BattleScene::draw(state, -1, sample, flags);
        const uint32_t elapsed = micros() - start;
        if (elapsed > worst) worst = elapsed;
        parity &= FxReadCounter::count() == 0;
        const uint32_t actual = rasterHash();
        memset(Arduboy2Base::sBuffer, 0xaa, sizeof Arduboy2Base::sBuffer);
        state.feedback = 0;
        battle::BattleScene::draw(state, -1, sample, flags);
        original::drawBadges(state);
        state.feedback = feedback;
        original::drawDuelFeedback(state);
        parity &= actual == rasterHash();
    }
    duel::clearDrawLure();
    const uint8_t fallen[2] = {7, 8};
    // Native frame snapshots: outgoing -> empty -> living replacement.
    // Use the settled scene itself as the independent sprite reference.
    for (uint8_t flags = 8; flags <= 24; flags += 8) {
        for (uint8_t side = 0; side < 2; ++side) {
            if (!(flags & (8 << side))) continue;
            const uint8_t x = side == 0 ? 80 : 0;
            auto artHash = [x]() {
                uint32_t hash = 2166136261UL;
                for (uint8_t page = 0; page < 4; ++page)
                    for (uint8_t col = 0; col < 48; ++col)
                        hash = (hash ^ Arduboy2Base::sBuffer[128u * page + x + col]) * 16777619UL;
                return hash;
            };
            for (uint8_t terminal = 0; terminal < 2; ++terminal) {
                state.feedback = static_cast<uint8_t>(duel::Feedback::Gathered);
                state.active[0].level = state.active[1].level = 1;
                state.active[0].hp = state.active[1].hp = terminal ? 0 : 9;
                state.damage[0] = state.damage[1] = 0;
                for (uint8_t tick = 0; tick <= 16; tick += 8) {
                    battle::BattleScene::draw(state, -1, tick, flags, fallen);
                    const uint32_t actual = artHash();
                    const auto original = state.active[side];
                    if (tick == 0) state.active[side].id = fallen[side];
                    if (tick == 8 || (terminal && tick == 16)) state.active[side].level = 0;
                    battle::BattleScene::draw(state, -1, tick, 0);
                    parity &= actual == artHash();
                    state.active[side] = original;
                }
            }
        }
    }
    test.expectEq(parity, true, F("128x64 raster parity and zero metadata reads"));
    Serial.print(F("Worst duel raster us "));
    Serial.println(worst);
    test.expectEq(worst <= 19230UL, true, F("duel raster meets frame budget"));
}
