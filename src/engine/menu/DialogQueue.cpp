#include "DialogMenu.hpp"

bool DialogMenu::peek() {
    return dialogCount != 0;
}

bool DialogMenu::pushScriptPage(uint16_t index) {
    if (dialogCount >= 6) {
        return false;
    }
    pageIndex[dialogCount] = index;
    ++dialogCount;
    return true;
}

void DialogMenu::clear() {
    dialogCount = 0;
}

uint8_t DialogMenu::visibleCount() const {
    // 0x8000 selects a reward and bits 12..11 select the kind.
    // Ordinary awards are queued together ahead of growth celebrations.
    uint8_t rows = 0;
    while (rows < dialogCount && (pageIndex[rows] & 0x9800) == 0x8000)
        ++rows;
    return rows ? rows : 1;
}

void DialogMenu::popMenu() {
    if (!dialogCount) return;
    const uint8_t n = visibleCount();
    dialogCount -= n;
    for (uint8_t i = 0; i < dialogCount; ++i)
        pageIndex[i] = pageIndex[i + n];
}
