#include "harness/fx_globals.hpp"
#include "fossil_journey_test.hpp"

ScriptVm vm;

// W7-R permanent production-profile Fossil Grotto journey on the real packed
// cart (no TEST/FX_READ_COUNTER/profile fixtures). The binding keeps the
// sketch memory identity stable across suite compiles.
void setup() {
    fxTestSetup();
    FxTest test;
    fossil_journey_detail::test_fossil_journey(test);
}
void loop() { exit(0); }
