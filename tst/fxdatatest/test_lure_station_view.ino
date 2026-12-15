#include "harness/fx_globals.hpp"
#include "lure_station_view_test.hpp"

void setup() {
    fxTestSetup();
    FxTest test;
    lure_station_view_test_detail::run(test);
    test.report(F("test_lure_station_view"));
}
void loop() { exit(0); }
