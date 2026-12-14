#include "GameState.hpp"
#include "flags/flag_bit_array.hpp"

GameState::GameState() {
    // Player player = Player();
    GameState_t state = GameState_t::BATTLE;
    // Animator animator = Animator();
    flags = FLAG_BIT_ARRAY;
}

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
