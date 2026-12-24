#include "harness/fx_globals.hpp"
#include "captain_rematches_test.hpp"

ScriptVm vm;

// biug.10: all six remaining captain rematches (plus grotto dedupe path)
// on the real packed cart (production profile). Shellstone rematch is
// covered by test_shellstone_rematch.
void setup() {
    fxTestSetup();
    FxTest test;
    captain_rematches_detail::test_captain_rematches(test);
}
void loop() { exit(0); }
