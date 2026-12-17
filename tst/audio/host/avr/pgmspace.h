#pragma once

// Music-specific C host shim for src/audio/atm. The shared tst/host/avr header
// is C++ only; the compact player regression compiles the real C engine.

#include <stdint.h>

#ifndef PROGMEM
#define PROGMEM
#endif

static inline uint8_t pgm_read_byte(const void *address)
{
    return *(const uint8_t *)address;
}

static inline uint16_t pgm_read_word(const void *address)
{
    return *(const uint16_t *)address;
}
