#pragma once

#include "test.hpp"
#include "../src/engine/menu/DialogMenu.hpp"
#include "../src/globals.hpp"

void DialogTest(TestSuite &suite) {
    Test test = Test(__func__);
    DialogMenu dialog;
    dialog.clear();
    test.assert(dialog.peek(), false, "empty after clear");
    test.assert(dialog.pushScriptPage(11), true, "first push accepted");
    test.assert(dialog.pushScriptPage(22), true, "second push accepted");
    test.assert(dialog.pushScriptPage(33), true, "third push accepted");
    test.assert(dialog.pageIndex[0], static_cast<uint16_t>(11), "head is oldest");
    dialog.popMenu();
    test.assert(dialog.pageIndex[0], static_cast<uint16_t>(22), "pop reveals next page");
    dialog.popMenu();
    test.assert(dialog.pageIndex[0], static_cast<uint16_t>(33), "second pop reveals third page");
    dialog.popMenu();
    test.assert(dialog.peek(), false, "empty after final pop");

    for (uint8_t i = 0; i < 6; ++i) {
        test.assert(dialog.pushScriptPage(i + 1), true, "push within capacity");
    }
    test.assert(dialog.pushScriptPage(99), false, "seventh push rejected");
    test.assert(dialog.pageIndex[0], static_cast<uint16_t>(1), "rejected push preserves head");

    dialog.clear();
    test.assert(dialog.peek(), false, "clear resets queue");
    test.assert(dialog.dialogCount, static_cast<uint8_t>(0), "clear empties count");
    test.assert(dialog.pushScriptPage(200), true, "push after clear accepted");
    test.assert(dialog.pageIndex[0], static_cast<uint16_t>(200), "push after clear overwrites head");

    // Paged script says: one pop reveals exactly the next baked panel.
    dialog.clear();
    test.assert(dialog.pushScriptPage(10), true, "page 1 push accepted");
    test.assert(dialog.pushScriptPage(11), true, "page 2 push accepted");
    test.assert(dialog.pushScriptPage(12), true, "page 3 push accepted");
    test.assert(dialog.pageIndex[0], static_cast<uint16_t>(10), "head is page 1");
    dialog.popMenu();
    test.assert(dialog.pageIndex[0], static_cast<uint16_t>(11), "pop reveals page 2 only");
    dialog.popMenu();
    test.assert(dialog.pageIndex[0], static_cast<uint16_t>(12), "second pop reveals page 3");
    dialog.popMenu();
    test.assert(dialog.peek(), false, "final pop empties the paged queue");

    // Capacity: a paged push beyond six entries is refused whole.
    dialog.clear();
    for (uint8_t i = 0; i < 5; ++i) {
        test.assert(dialog.pushScriptPage(i + 1), true, "filler push within capacity");
    }
    test.assert(dialog.pushScriptPage(7), true, "sixth entry is a script page");
    test.assert(dialog.pushScriptPage(8), false, "seventh script page rejected");
    test.assert(dialog.dialogCount, static_cast<uint8_t>(6), "refused page changes nothing");

    // Legacy 8-bit boundary survive a single push/pop.
    dialog.clear();
    test.assert(dialog.pushScriptPage(255), true, "page 255 push accepted");
    test.assert(dialog.pageIndex[0], static_cast<uint16_t>(255), "page 255 retained");
    dialog.popMenu();
    test.assert(dialog.peek(), false, "page 255 pop empties queue");

    dialog.clear();
    suite.addTest(test);
}

void DialogSuite(TestRunner &runner) {
    TestSuite suite = TestSuite("Dialog Suite");
    DialogTest(suite);
    runner.addTestSuite(suite);
}
