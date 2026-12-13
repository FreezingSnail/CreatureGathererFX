#include "../../src/engine/menu/DialogMenu.hpp"

// Host-main weak fallback for the VM text-count seam (packet P08 adds
// ScriptVM.cpp to the host binary; the VM suite links action_test.cpp's
// strong definition and keeps control of its fixture count).
#if defined(__GNUC__)
// P12: the packed cart now carries 25 script texts (the battle teaching
// pages are indices 14-16 and 20-24); the fake count mirrors the cart so
// shipped-global say validation in the host VM suites sees the same bound.
__attribute__((weak)) uint16_t readScriptTextCountForTest() { return 25; }
#endif

void DialogMenu::drawPopMenu() {}

void DialogMenu::prepareHead() {}
