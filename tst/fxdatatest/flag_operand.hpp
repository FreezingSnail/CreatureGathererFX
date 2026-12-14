#pragma once
#include <stdint.h>

#include "src/GameState.hpp"

// Test-only convenience for arranging or reading saved flags by their
// generated logical bit id (flags/flag_bit_array.hpp, flags.hpp). The
// shipping AVR path never derives operands: the event compiler emits the
// ready-made (saved byte, bit mask) pair for every guard, set and clear, and
// the host profile re-decodes it. Tests use this helper so a fixture can name
// a generated flag id instead of restating the saved layout.
inline uint8_t flagByte(uint16_t id) {
    return static_cast<uint8_t>(id / 8);
}

inline uint8_t flagMask(uint16_t id) {
    return static_cast<uint8_t>(1u << (id % 8));
}

inline void setFlagById(GameState &state, uint16_t id) {
    state.setFlag(flagByte(id), flagMask(id));
}

inline void clearFlagById(GameState &state, uint16_t id) {
    state.clearFlag(flagByte(id), flagMask(id));
}

inline bool getFlagById(GameState &state, uint16_t id) {
    return state.getFlag(flagByte(id), flagMask(id));
}
