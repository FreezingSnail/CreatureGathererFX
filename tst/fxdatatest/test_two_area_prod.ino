#include "harness/fx_globals.hpp"
#include "two_area_prod_test.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
    FxTest test;
    two_area_prod_detail::test_two_area_prod(test);
}
void loop() { exit(0); }
