#pragma once
#include <stdint.h>
#include "engine/game/Gamestate.hpp"

class GameState {
  public:
    // Player player;
    GameState_t state;
    // WorldEngine world;
    // Animator animator;
    // tile index on 1d flattened map
    uint16_t playerLocation;
    // The VM, collection menu and Tower share one generated progress array.
    static uint8_t *flags;
    uint8_t gameControlFlags;
    GameState() = default;
    // Saved flags are addressed by the compiler-emitted (byte, mask) pair:
    // the event compiler resolves a logical flag id to its saved byte and bit
    // mask, so the shipped bodies never derive an index at runtime. The saved
    // layout is unchanged (flag n = bit n%8 of byte n/8).
    void setFlag(uint8_t byteIndex, uint8_t mask);
    bool getFlag(uint8_t byteIndex, uint8_t mask);
    void clearFlag(uint8_t byteIndex, uint8_t mask);
};
