#include "harness/fx_globals.hpp"
#include "dewcap_journey_test.hpp"

ScriptVm vm;

// W4-R permanent production-profile Dewcap Grove journey on the real packed
// cart (no TEST/FX_READ_COUNTER/profile fixtures). The binding keeps the
// sketch memory identity stable across suite compiles.
void setup() {
    fxTestSetup();
    FxTest test;
    dewcap_journey_detail::test_dewcap_journey(test);
}
void loop() { exit(0); }
