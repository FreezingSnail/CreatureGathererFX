#include "DialogMenu.hpp"

bool DialogMenu::peek() {
    return dialogCount != 0;
}

PopUpDialog &DialogMenu::head() {
    return popDialogStack[0];
}

bool DialogMenu::push(PopUpDialog info) {
    if (dialogCount >= 6) {
        return false;
    }
    pageMore[dialogCount] = false;
    popDialogStack[dialogCount++] = info;
    if (dialogCount == 1) prepareHead();
    return true;
}

bool DialogMenu::pushScriptPage(uint16_t index, bool morePages) {
    PopUpDialog info{0, 43, 128, 24, index, SCRIPT_TEXT};
    if (!push(info)) {
        return false;
    }
    pageMore[dialogCount - 1] = morePages;
    return true;
}

void DialogMenu::clear() {
    for (uint8_t i = 0; i < 6; ++i) {
        popDialogStack[i] = PopUpDialog{0, 0, 0, 0, 0, TEXT};
        pageMore[i] = false;
    }
    dialogCount = 0;
}

void DialogMenu::pushMenu(PopUpDialog info) {
    push(info);
}

void DialogMenu::pushEvent(Event event) {
    PopUpDialog info{0, 34, 120, 30, event.textAddress, TEXT};
    push(info);
}

void DialogMenu::popMenu() {
    if (dialogCount == 0) {
        return;
    }
    for (uint8_t i = 0; i + 1 < dialogCount; ++i) {
        popDialogStack[i] = popDialogStack[i + 1];
        pageMore[i] = pageMore[i + 1];
    }
    --dialogCount;
    popDialogStack[dialogCount] = PopUpDialog{0, 0, 0, 0, 0, TEXT};
    pageMore[dialogCount] = false;
    if (peek()) prepareHead();
}
