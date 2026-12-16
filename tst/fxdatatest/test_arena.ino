#include "harness/fx_globals.hpp"
#include "arena_test.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
    FxTest test;
    arena_fx_test_detail::test_arena(test);
    test.report(F("test_arena"));
}
void loop() { exit(0); }
