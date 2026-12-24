#include "harness/fx_globals.hpp"
#include "trainerlowering_test.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
    FxTest test;
    trainerlowering_fx_test_detail::test_trainerlowering(test);
    test.report(F("test_trainerlowering"));
}
void loop() { exit(0); }
