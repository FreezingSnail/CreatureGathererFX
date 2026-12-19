#include "harness/fx_globals.hpp"
#include "market_journey_test.hpp"

ScriptVm vm;

// W5-R permanent production-profile Market City journey on the real packed
// cart (no TEST/FX_READ_COUNTER/profile fixtures). The binding keeps the
// sketch memory identity stable across suite compiles.
void setup() {
    fxTestSetup();
    FxTest test;
    market_journey_detail::test_market_journey(test);
}
void loop() { exit(0); }
