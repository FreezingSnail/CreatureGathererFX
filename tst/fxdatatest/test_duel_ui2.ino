#include "harness/fx_globals.hpp"
#include "duel_session_integration_test.hpp"
#include "duel_ui_test.hpp"

// Packet P08 split: the second half of the duel HUD device proof (action
// pages, the retired-guided cue-free matrix, feedback captions and the
// capture-progress track) lives in its own sketch so both sketches keep
// flash margin; test_duel_ui.ino carries the first half.
void setup() {
    fxTestSetup();
    FxTest test;
    test_duel_ui_part2(test);
    test.report(F("test_duel_ui2"));
}
void loop() { exit(0); }
