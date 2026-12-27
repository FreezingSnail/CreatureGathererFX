#include "harness/fx_globals.hpp"
#include "club_trials_device.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
    FxTest test;
    club_trials_device::run(test);
    test.report(F("test_club_trials"));
}

void loop() { exit(0); }
