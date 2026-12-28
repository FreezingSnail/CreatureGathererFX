#include "GameState.hpp"
#include "save/SaveFile.hpp"

// One live backing store: the story flags ARE the snapshot's flag bytes, so
// script/guild/quest writes are what the next save publishes and a load is
// visible without a copy. New games clear them in SaveController.
uint8_t *GameState::flags = saveState.flags;

void GameState::setFlag(uint8_t byteIndex, uint8_t mask) {
    uint8_t &byte = flags[byteIndex];
    byte |= mask;
}

void GameState::clearFlag(uint8_t byteIndex, uint8_t mask) {
    uint8_t &byte = flags[byteIndex];
    byte &= static_cast<uint8_t>(~mask);
}

bool GameState::getFlag(uint8_t byteIndex, uint8_t mask) {
    uint8_t &byte = flags[byteIndex];
    return (byte & mask) != 0;
}
