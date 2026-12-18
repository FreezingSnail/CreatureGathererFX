#include "harness/fx_globals.hpp"
#include "field_prod_test.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
    FxTest test;
    field_prod_detail::test_field_prod(test);
    test.report(F("test_field_prod"));
}
void loop() { exit(0); }
