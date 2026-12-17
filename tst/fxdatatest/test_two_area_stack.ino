#include "harness/fx_globals.hpp"
#include "two_area_stack_test.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
    FxTest test;
    two_area_stack_detail::test_two_area_stack(test);
}
void loop() { exit(0); }
