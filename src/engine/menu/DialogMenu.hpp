#pragma once
#include <stdint.h>

// Static dialog queue (packet A13). Every live entry is an authored script
// page: cgfx-tools bakes the exact 128x24 popup + two glyph rows into one
// 384-byte FX raster, and the AVR streams that raster by page index. The queue
// therefore holds only the authored u16 indices and one continuation bit per
// entry; names, quantities and battle facts stay in their dynamic overlays.
class DialogMenu {
  public:
    uint16_t pageIndex[6] = {};
    // Bit i is set while entry i has a further page of the same say span.
    uint8_t moreMask = 0;
    uint8_t dialogCount = 0;

    bool peek();
    void drawPopMenu();
    bool pushScriptPage(uint16_t index, bool morePages);
    void clear();
    void popMenu();

  private:
    // Resolved at the last transition: false leaves the frame untouched (an
    // index outside the authored page table draws nothing).
    bool headValid = false;
    void prepareHead();
};
