#include "harness/fx_globals.hpp"
#include "shellstone_rematch_test.hpp"

ScriptVm vm;

// biug.9 rematch suite on the real packed cart (production profile).
void setup() {
    fxTestSetup();
    FxTest test;
    shellstone_rematch_detail::test_shellstone_rematch(test);
}
void loop() { exit(0); }
