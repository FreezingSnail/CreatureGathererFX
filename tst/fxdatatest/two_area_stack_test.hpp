#pragma once
// W2-P permanent painted-stack probe on the production-profile firmware:
// Shellstone clue sign via the world script VM,
// Bay box coordinate/shared-prop draw (per-site box frame) and the production
// LureStation descriptor restore path (rowForSite + single-read cacheSite).
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "flag_operand.hpp"
#include "src/GameState.hpp"
#include "src/engine/draw.h"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/World.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/player/Player.hpp"

extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_started;
extern "C" uint8_t __bss_end;

namespace two_area_stack_detail {

constexpr uint8_t PAINT_BYTE = 0xC5;
constexpr uint8_t PAINT_MARGIN = 64;
constexpr uint16_t MIN_HEADROOM = 219;

inline uint16_t paintStack() {
    const uint16_t base = reinterpret_cast<uint16_t>(&__bss_end);
    const uint16_t top = static_cast<uint16_t>(SP) - PAINT_MARGIN;
    for (volatile uint8_t *p = reinterpret_cast<volatile uint8_t *>(base);
         reinterpret_cast<uint16_t>(p) < top; ++p) *p = PAINT_BYTE;
    return top;
}

inline uint16_t lowWater(uint16_t base, uint16_t top) {
    if (top <= base) return base;
    for (volatile uint8_t *p = reinterpret_cast<volatile uint8_t *>(base);
         reinterpret_cast<uint16_t>(p) < top; ++p)
        if (*p != PAINT_BYTE) return reinterpret_cast<uint16_t>(p);
    return top;
}

void clearState() {
    player = Player();
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    dialogMenu.clear();
    LureZone::clear();
    LureZone::closePicker();
    LureStation::reset();
    LureStation::close();
    gameState.state = GameState_t::WORLD;
}

void placeAt(uint8_t x, uint8_t y, Direction dir) {
    gameState.playerLocation = static_cast<uint16_t>(x) |
                               (static_cast<uint16_t>(y) << 8);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    worldState().motion.directionAndFlags = static_cast<uint8_t>(dir);
}

__attribute__((noinline)) void runSignFrame() {
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = 0;
    WorldEngine::runMap(worldState());
    arduboy.currentButtonState = arduboy.previousButtonState = 0;
}

__attribute__((noinline)) void runDrawFrame() {
    drawMapFast(worldState());
}

__attribute__((noinline)) void runRestore() {
    LureStation::restore(static_cast<uint8_t>((1U << 5) | 5U), 12);
}

void test_two_area_stack(FxTest &test) {
    // Read the Shellstone clue through the world VM.
    clearState();
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    setFlagById(gameState, flag_beta_complete);
    placeAt(32, 76, Direction::UP);
    const uint16_t base = reinterpret_cast<uint16_t>(&__bss_end);
    const uint16_t hTop = paintStack();
    runSignFrame();
    const uint16_t hLow = lowWater(base, hTop);
    const uint16_t hHead = hLow - base;
    const bool signOpen = dialogMenu.peek();

    // Production station restore path (rowForSite + single-read cacheSite).
    clearState();
    const uint16_t sTop = paintStack();
    runRestore();
    const uint16_t sLow = lowWater(base, sTop);
    const uint16_t sHead = sLow - base;
    const bool sOk = LureStation::activeSite() == 1 &&
                     LureStation::activeSteps() == 12 &&
                     LureStation::boxFrameForSite(1) == 7 &&
                     LureStation::boxFrameForSite(0) == 4;

    // Bay box coordinate/shared-prop draw with progress on its own box only.
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 4, 1);
    placeAt(30, 76, Direction::UP);
    const uint16_t dTop = paintStack();
    runDrawFrame();
    const uint16_t dLow = lowWater(base, dTop);
    const uint16_t dHead = dLow - base;

    Serial.print(F("h=")); Serial.print(hHead);
    Serial.print(F(" s=")); Serial.print(sHead);
    Serial.print(F(" d=")); Serial.println(dHead);
    test.expectEq(signOpen, true, F("sign dialog"));
    test.expectEq(hHead >= MIN_HEADROOM, true, F("sign headroom"));
    test.expectEq(sOk, true, F("restore state"));
    test.expectEq(sHead >= MIN_HEADROOM, true, F("restore headroom"));
    test.expectEq(dHead >= MIN_HEADROOM, true, F("draw headroom"));
    test.report(F("test_two_area_stack"));
}

} // namespace two_area_stack_detail
