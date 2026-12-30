#pragma once
#include <stdint.h>

// Each direct page ID selects one baked 128x24 panel, including the
// continuation marker. The host profile bounds authored pages to 1536.
class DialogMenu {
  public:
    uint16_t pageIndex[6] = {};
    uint8_t dialogCount = 0;
    // Folded moves gained in the same committed grant as the special report.
    // This tail is outside the 13-byte trainer reply packet.
    uint8_t newMoves[3] = {};

    // One input dismisses the same group of ordinary XP rows that we draw.
    uint8_t visibleCount() const;

    bool peek();
    void drawPopMenu();
    bool pushScriptPage(uint16_t index);
    void clear();
    void popMenu();
};
