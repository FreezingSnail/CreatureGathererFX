#include "harness/fx_globals.hpp"
#include "market_shop_test.hpp"

ScriptVm vm;

// SS-3 permanent production-profile proof for the authored A5 Market shop 0
// rows and face script on the real packed cart (no TEST/FX_READ_COUNTER).
void setup() {
    fxTestSetup();
    FxTest test;
    market_shop_detail::test_market_shop(test);
    test.report(F("test_market_shop"));
}
void loop() { exit(0); }
