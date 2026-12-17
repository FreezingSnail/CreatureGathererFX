#include "harness/fx_globals.hpp"
#include "readcounter_audio_test.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
    FxTest test;
    readcounter_audio_detail::run(test);
    test.report(F("test_readcounter_audio"));
}
void loop() { exit(0); }
