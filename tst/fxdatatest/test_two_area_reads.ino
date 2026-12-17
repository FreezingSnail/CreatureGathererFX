#include "harness/fx_globals.hpp"
#include "two_area_reads_test.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
    FxTest test;
    two_area_reads_detail::test_two_area_reads(test);
}
void loop() { exit(0); }
