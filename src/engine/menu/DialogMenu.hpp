#pragma once
#include <stdint.h>

// Each direct page ID selects one baked 128x24 panel, including the
// continuation marker. The host profile bounds authored pages to 1536.
class DialogMenu {
  public:
    uint16_t pageIndex[6] = {};
    uint8_t dialogCount = 0;

    bool peek();
    void drawPopMenu();
    bool pushScriptPage(uint16_t index);
    void clear();
    void popMenu();
};
