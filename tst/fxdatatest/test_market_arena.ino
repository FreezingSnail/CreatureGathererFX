#include "harness/fx_globals.hpp"
#include "market_arena_test.hpp"

ScriptVm vm;

// AR-3 permanent production-profile proof for the authored A5 Market arena
// rows and face script on the real packed cart (no TEST/FX_READ_COUNTER).
void setup() {
    fxTestSetup();
    FxTest test;
    market_arena_detail::test_market_arena(test);
    test.report(F("test_market_arena"));
}
void loop() { exit(0); }
