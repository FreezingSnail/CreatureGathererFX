#include "harness/fx_globals.hpp"
#include "huskfield_journey_test.hpp"

ScriptVm vm;

// W3-R permanent production-profile Huskfield journey on the
// real packed cart (no TEST/FX_READ_COUNTER/profile fixtures). The binding
// keeps the sketch memory identity stable across suite compiles.
void setup() {
    fxTestSetup();
    FxTest test;
    huskfield_journey_detail::test_huskfield_journey(test);
}
void loop() { exit(0); }
