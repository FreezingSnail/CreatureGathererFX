#pragma once

#include <stdint.h>

#include "TileProps.hpp"

// The rendered map cache stores six property bits and one GID-present bit for
// each cell. It never stores sprite IDs or graphics. The extra bit is needed
// because an empty GID and a non-walkable wall both have zero properties.
class TilePropertyWindow {
  public:
    static constexpr uint8_t WINDOW_WIDTH = 9;
    static constexpr uint8_t WINDOW_HEIGHT = 5;
    static constexpr uint8_t PROPERTY_BITS = 6;
    static constexpr uint8_t CELL_BITS = PROPERTY_BITS + 1;
    // Each row uses eight bytes. Columns 0..7 occupy the low seven bits;
    // the seven bits of column 8 ride in the high bits of bytes 0..6.
    static constexpr uint8_t ROW_BYTES = 8;
    static_assert(WINDOW_WIDTH == ROW_BYTES + 1 && CELL_BITS == 7,
                  "row packing uses one spare bit per byte");
    static constexpr uint8_t DATA_BYTES = WINDOW_HEIGHT * ROW_BYTES;
    static constexpr uint8_t ORIGIN_X_OFFSET = DATA_BYTES;
    static constexpr uint8_t ORIGIN_Y_OFFSET = DATA_BYTES + 1;
    static constexpr uint8_t VALID_ROWS_OFFSET = DATA_BYTES + 2;
    static constexpr uint8_t STORAGE_BYTES = DATA_BYTES + 3;
    static constexpr uint8_t OCCUPIED_BIT = 1u << PROPERTY_BITS;
    static constexpr uint8_t ORIGIN_VALID_BIT = 1u << 7;

    explicit TilePropertyWindow(uint8_t *storage) : storage_(storage) {}
    explicit TilePropertyWindow(const uint8_t *storage)
        : storage_(const_cast<uint8_t *>(storage)) {}

    static void invalidate(uint8_t *storage) {
        storage[VALID_ROWS_OFFSET] = 0;
    }

    // Origin coordinates cover the drawable window at every map edge:
    // X ranges from -3 through 252 and Y from -2 through 253.
    void begin(int16_t originX, int16_t originY) {
        storage_[ORIGIN_X_OFFSET] = static_cast<uint8_t>(originX + 3);
        storage_[ORIGIN_Y_OFFSET] = static_cast<uint8_t>(originY + 2);
        storage_[VALID_ROWS_OFFSET] = ORIGIN_VALID_BIT;
    }

    void writeRow(uint8_t row, const uint16_t words[WINDOW_WIDTH]) {
        if (row >= WINDOW_HEIGHT ||
            (storage_[VALID_ROWS_OFFSET] & ORIGIN_VALID_BIT) == 0)
            return;
        uint8_t *out = storage_ + row * ROW_BYTES;
        uint8_t last = pack(words[8]);
        for (uint8_t col = 0; col < ROW_BYTES; ++col) {
            out[col] = pack(words[col]) | static_cast<uint8_t>(last << 7);
            last >>= 1;
        }
        storage_[VALID_ROWS_OFFSET] |= static_cast<uint8_t>(1u << row);
    }

    bool lookup(int16_t worldX, int16_t worldY, uint8_t &properties,
                bool &occupied) const {
        const uint8_t value = cell(worldX, worldY);
        if (value == MISSING) return false;
        properties = value & TileProps::TILE_PROP_BITS;
        occupied = (value & OCCUPIED_BIT) != 0;
        return true;
    }

    // The seven-bit packed cell leaves bit 7 free for an uncached location.
    // Missing cells therefore fail all terrain and occupancy masks.
    static constexpr uint8_t MISSING = 0x80;
    uint8_t cell(uint8_t worldX, uint8_t worldY) const {
        const uint8_t valid = storage_[VALID_ROWS_OFFSET];
        if ((valid & ORIGIN_VALID_BIT) == 0) return MISSING;
        const uint8_t col = static_cast<uint8_t>(worldX + 3) -
                            storage_[ORIGIN_X_OFFSET];
        const uint8_t row = static_cast<uint8_t>(worldY + 2) -
                            storage_[ORIGIN_Y_OFFSET];
        if (col >= WINDOW_WIDTH || row >= WINDOW_HEIGHT ||
            (valid & static_cast<uint8_t>(1u << row)) == 0) {
            return MISSING;
        }

        const uint8_t *cells = storage_ + row * ROW_BYTES;
        if (col < ROW_BYTES) return cells[col] & 0x7f;
        uint8_t last = 0;
        for (uint8_t i = CELL_BITS; i; --i)
            last = static_cast<uint8_t>((last << 1) | (cells[i - 1] >> 7));
        return last;
    }

  private:
    uint8_t *storage_;

    static uint8_t pack(uint16_t word) {
        return TileProps::tileProps(word) | (TileProps::tileId(word) ? OCCUPIED_BIT : 0);
    }
};

static_assert(TilePropertyWindow::DATA_BYTES == 40,
              "tile properties and GID presence need 40 packed bytes");
static_assert(TilePropertyWindow::STORAGE_BYTES == 43,
              "tile property window includes two origin bytes and a row mask");
