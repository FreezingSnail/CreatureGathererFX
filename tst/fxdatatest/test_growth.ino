#include "harness/fx_globals.hpp"
#include "growth_test.hpp"

void setup() {
    fxTestSetup();
    FxTest test;
    growth_fx_test_detail::test_growth(test);
    test.report(F("test_growth"));
}
void loop() { exit(0); }
