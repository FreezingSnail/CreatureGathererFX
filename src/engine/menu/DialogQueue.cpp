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

void DialogMenu::popMenu() {
    if (dialogCount == 0) {
        return;
    }
    --dialogCount;
    for (uint8_t i = 0; i < dialogCount; ++i) {
        pageIndex[i] = pageIndex[i + 1];
    }
}
