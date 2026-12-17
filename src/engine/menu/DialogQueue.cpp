#include "DialogMenu.hpp"

bool DialogMenu::peek() {
    return dialogCount != 0;
}

bool DialogMenu::pushScriptPage(uint8_t index, bool morePages) {
    if (dialogCount >= 6) {
        return false;
    }
    pageIndex[dialogCount] = index;
    if (morePages) {
        moreMask = static_cast<uint8_t>(moreMask | (1u << dialogCount));
    } else {
        moreMask = static_cast<uint8_t>(moreMask & ~(1u << dialogCount));
    }
    ++dialogCount;
    return true;
}

void DialogMenu::clear() {
    moreMask = 0;
    dialogCount = 0;
}

void DialogMenu::popMenu() {
    if (dialogCount == 0) {
        return;
    }
    for (uint8_t i = 0; i + 1 < dialogCount; ++i) {
        pageIndex[i] = pageIndex[i + 1];
    }
    moreMask = static_cast<uint8_t>(moreMask >> 1);
    --dialogCount;
}
