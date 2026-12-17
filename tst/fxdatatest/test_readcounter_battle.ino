#include "harness/fx_globals.hpp"
#include "readcounter_battle_test.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
    FxTest test;
    readcounter_battle_detail::run(test);
    test.report(F("test_readcounter_battle"));
}
void loop() { exit(0); }
