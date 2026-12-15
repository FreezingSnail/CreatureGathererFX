#include "../../src/engine/menu/DialogMenu.hpp"

// Host-main weak fallback for the VM text-count seam (packet P08 adds
// ScriptVM.cpp to the host binary; the VM suite links action_test.cpp's
// strong definition and keeps control of its fixture count).
#if defined(__GNUC__)
// LS8: the packed cart now carries 30 script texts (the first-town station
// guide/refusal/draw_hit cues add five pages); the fake count mirrors the
// cart so shipped-global say validation in the host VM suites sees the same
// bound.
__attribute__((weak)) uint16_t readScriptTextCountForTest() { return 30; }
#endif

void DialogMenu::drawPopMenu() {}

void DialogMenu::prepareHead() {}
