#pragma once
#include <stdint.h>

namespace ArenaDemoFixture {
const uint8_t player_blitz[] = { 2, 24, 18, 4, 24, 4, 7, 24, 2 };
const uint8_t player_bulwark[] = { 14, 24, 5, 5, 24, 12, 22, 24, 3 };
const uint8_t player_utility[] = { 9, 24, 1, 12, 24, 16, 13, 24, 10 };
constexpr uint8_t trainer_starter = 107;
const uint8_t opponent_starter[] = { 3, 6, 0 };
constexpr uint8_t trainer_speed = 106;
const uint8_t opponent_speed[] = { 18, 16, 28 };
constexpr uint8_t trainer_fortress = 105;
const uint8_t opponent_fortress[] = { 14, 5, 8 };
constexpr uint8_t trainer_tricks = 108;
const uint8_t opponent_tricks[] = { 9, 12, 13 };
constexpr uint8_t trainer_champion = 104;
const uint8_t opponent_champion[] = { 31, 29, 30 };
} // namespace ArenaDemoFixture
