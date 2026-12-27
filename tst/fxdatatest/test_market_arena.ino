#include "harness/fx_globals.hpp"
#include "market_arena_test.hpp"

ScriptVm vm;

// Production-profile coverage of the authored Market Tower counter
// and first-clear rewards on the packed cart (no TEST/FX_READ_COUNTER).
void setup() {
    fxTestSetup();
    FxTest test;
    market_arena_detail::test_market_arena(test);
    test.report(F("test_market_arena"));
}
void loop() { exit(0); }
