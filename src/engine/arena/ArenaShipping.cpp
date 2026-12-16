#include "ArenaShipping.hpp"

#if !defined(CGFX_ARENA_DEMO) && \
    (defined(CGFX_ARENA_SHIPPING) || defined(TEST) || defined(FX_READ_COUNTER))

#include "ArenaTypes.hpp"
#include "../ModeState.hpp"
#include "../PpGlyph.hpp"
#include "../menu/MenuV2.hpp"
#include "../world/World.hpp"
#include "../../GameState.hpp"
#include "../../common.hpp"
#include "../../fxdata.h"
#include "../../globals.hpp"
#include "../../lib/Blit.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../lib/Text.hpp"
#include "../../player/Player.hpp"
#include <string.h>

namespace arena {
namespace shipping {
namespace {

enum Phase : uint8_t { Inactive = 0, Refuse, PreBattle, InBattle, Result };
uint8_t state = Inactive;
uint8_t boutRow[4];

#if defined(TEST) || defined(FX_READ_COUNTER)
const uint8_t kFixtureRows[2][4] = {
    {0, 20, 0, 0x20},
    {1, 30, 0, 0x40},
};
void readBout(uint8_t id) {
    FxReadCounter::record();
    memcpy(boutRow, kFixtureRows[id], 4);
}
#else
void readBout(uint8_t id) {
    FxRead::bytes(ArenaBouts::rows + static_cast<uint24_t>(id) * 4u, boutRow, 4);
}
#endif

} // namespace

void reset() { state = Inactive; }

void request(uint8_t boutId) {
    if (!player.canFight()) {
        state = Refuse;
        return;
    }
    enterArena();
    boutRow[0] = boutId;
    state = PreBattle;
    gameState.state = GameState_t::ARENA;
}

bool worldOverlayOpen() { return state == Refuse; }

void worldOverlayInput(uint8_t edges) {
    if (edges & ((1u << 2) | (1u << 3))) state = Inactive;
}

void worldOverlayDraw() {
    if (!worldOverlayOpen()) return;
    Blit::fillScreen();
    drawText(0, 28, battleCannotAct, 55, 0);
}

void update(uint8_t edgeButtons) {
    if ((state == PreBattle && (edgeButtons & MENU_EDGE_B)) ||
        (state == Result && (edgeButtons & (MENU_EDGE_A | MENU_EDGE_B)))) {
        exitBattle();
        gameState.state = GameState_t::WORLD;
        return;
    }
    if (state != PreBattle || !(edgeButtons & MENU_EDGE_A)) return;
    readBout(boutRow[0]);
    FxReadCounter::transitionExact(1);
    enterBattle();
    battleSession().beginTrainer(boutRow[0]);
    state = InBattle;
    gameState.state = GameState_t::BATTLE;
}

void draw() {
    Blit::fillScreen();
    const bool pre = state == PreBattle;
    drawText(0, pre ? 0 : 20, pre ? arenaChooseOpponent : battleWin,
             pre ? 80 : 20, 0);
    if (!pre) PpGlyph::number(8, 33, boutRow[1]);
}

bool battleActive() { return state == InBattle; }

void finishBattle(battle::Outcome outcome) {
    if (outcome == battle::Outcome::Win) {
        if (!gameState.getFlag(boutRow[2], boutRow[3])) {
            gameState.setFlag(boutRow[2], boutRow[3]);
            player.walletGrant(boutRow[1]);
        } else {
            boutRow[1] = 0; // repeat win pays 0
        }
        enterArena();
        state = Result;
        gameState.state = GameState_t::ARENA;
        return;
    }
    exitBattle();
    gameState.state = GameState_t::WORLD;
    const BattleResultFacts facts = {GLOBAL_DEFEAT, 0, 0};
    WorldEngine::queueBattleResult(facts);
}

} // namespace shipping
} // namespace arena

#endif
