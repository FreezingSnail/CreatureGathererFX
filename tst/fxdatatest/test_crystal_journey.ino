#include "harness/fx_globals.hpp"
#include "crystal_journey_test.hpp"

ScriptVm vm;

// W6-R permanent production-profile Crystal Cavern journey on the real packed
// cart (no TEST/FX_READ_COUNTER/profile fixtures). The binding keeps the
// sketch memory identity stable across suite compiles.
void setup() {
    fxTestSetup();
    FxTest test;
    crystal_journey_detail::test_crystal_journey(test);
}
void loop() { exit(0); }
