#include "../../src/engine/menu/DialogMenu.hpp"

// Host-main weak fallback for the VM text-count seam (packet P08 adds
// ScriptVM.cpp to the host binary; the VM suite links action_test.cpp's
// strong definition and keeps control of its fixture count).
#if defined(__GNUC__)
__attribute__((weak)) uint16_t readScriptTextCountForTest() { return 18; }
#endif

void DialogMenu::drawPopMenu() {}

void DialogMenu::prepareHead() {}
