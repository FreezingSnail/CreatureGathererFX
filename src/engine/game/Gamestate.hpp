#pragma once

#include <stdint.h>

// Fixed byte width keeps the mode field and its dispatch loads at one byte on
// AVR. The numeric values are the mode identity (save return state, tests).
typedef enum State : uint8_t {
    WORLD = 0,
    BATTLE = 1,
    ARENA = 2,
    SAVING = 3,
} GameState_t;

// class GameState {
// private:
//   Creature OwnedMons[32];
//   Creature *currentParty[3];
//   uint8_t trophies; // bitarray for competeion tracking
//   Item items[8];
// };
