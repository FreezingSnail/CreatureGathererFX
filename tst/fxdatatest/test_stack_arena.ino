#include "harness/fx_globals.hpp"
#include "stack_test.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
#if CGFX_AUDIO
    audio::begin();
    audio::service();
#endif
    FxTest test;
    test_stack_arena(test);
    test.report(F("test_stack_arena"));
}
void loop() { exit(0); }
