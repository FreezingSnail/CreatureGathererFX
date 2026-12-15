#include "harness/fx_globals.hpp"
#include "lure_station_test.hpp"

ScriptVm vm;

void setup() {
    fxTestSetup();
    FxTest test;
    lure_station_fx_test_detail::test_lure_station(test);
}
void loop() { exit(0); }
