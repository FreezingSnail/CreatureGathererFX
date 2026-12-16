#include "harness/fx_globals.hpp"
#include "field_source_test.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
    FxTest test;
    field_source_fx_test_detail::test_field_source(test);
    test.report(F("test_field_source"));
}
void loop() { exit(0); }
