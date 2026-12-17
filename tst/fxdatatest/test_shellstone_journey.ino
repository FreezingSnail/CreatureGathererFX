#include "harness/fx_globals.hpp"
#include "shellstone_journey_test.hpp"

ScriptVm vm;

// W2-R permanent production-profile town <-> Shellstone Bay round trip on the
// real packed cart (no TEST/FX_READ_COUNTER/profile fixtures). The binding
// keeps the sketch memory identity stable across suite compiles.
void setup() {
    fxTestSetup();
    FxTest test;
    shellstone_journey_detail::test_shellstone_journey(test);
}
void loop() { exit(0); }
