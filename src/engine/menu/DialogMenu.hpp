#pragma once
#include "../../lib/MenuData.hpp"
#include "../world/Event.hpp"
#include "../../lib/DataTypes.hpp"

class DialogMenu {
  public:
    PopUpDialog popDialogStack[6];
    // Per-entry continuation flag for paged script says (packet P07): entry
    // i shows the continuation marker while a further page of the same say
    // span follows it in the queue. Generic entries always carry false.
    bool pageMore[6] = {};
    uint8_t dialogCount = 0;
    uint8_t scriptText[36] = {};

    bool peek();
    PopUpDialog &head();
    void drawPopMenu();
    bool push(PopUpDialog info);
    void clear();
    bool pushScriptPage(uint16_t index, bool morePages);
    void pushMenu(PopUpDialog menuInfo);
    void pushEvent(Event event);
    void popMenu();
    void prepareHead();
};
