#pragma once

#include "../../src/lib/uint24.h"
#include <stddef.h>
#include <stdint.h>

// Let the generated AVR header publish its real symbols in host tests.
using __uint24 = uint32_t;

namespace fxDataFake {
inline uint32_t readCount = 0;
inline uint24_t dataBase = 0;
inline uint24_t lastDataAddress = 0;
inline size_t lastDataLength = 0;
// Host mirror of the cart window under test. The derived encounter rows
// span every authored chunk, so the window covers the full 2048-chunk row
// block; other suites still use the first bytes.
inline uint8_t dataBytes[2048 * 16 + 16] = {};
}

namespace FX {
// Return the requested table byte address so callers' table selection and
// on-cart three-byte stride can be asserted independently of pixel data.
inline uint24_t readIndexedUInt24(uint24_t address, uint8_t index)
{
    ++fxDataFake::readCount;
    return address + static_cast<uint24_t>(index) * 3;
}

inline void readDataBytes(uint24_t address, uint8_t *buffer, size_t length)
{
    ++fxDataFake::readCount;
    fxDataFake::lastDataAddress = address;
    fxDataFake::lastDataLength = length;
    const uint32_t offset = address >= fxDataFake::dataBase
        ? address - fxDataFake::dataBase
        : UINT32_MAX;
    // A multi-byte read below the active window must not wrap UINT32_MAX
    // into the first encounter row and interpret its species as evolutions.
    const size_t available = offset < sizeof(fxDataFake::dataBytes)
        ? sizeof(fxDataFake::dataBytes) - offset : 0;
    for (size_t i = 0; i < length; ++i) {
        buffer[i] = i < available
            ? fxDataFake::dataBytes[offset + i]
            : 0;
    }
}
} // namespace FX
