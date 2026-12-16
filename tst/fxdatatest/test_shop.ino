#include "harness/fx_globals.hpp"
#include "shop_test.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
    FxTest test;
    shop_fx_test_detail::test_shop(test);
    test.report(F("test_shop"));
}
void loop() { exit(0); }
