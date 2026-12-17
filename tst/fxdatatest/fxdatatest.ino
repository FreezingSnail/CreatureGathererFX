#include "harness/fx_globals.hpp"
#include "opponents_test.hpp"
#include "version_test.hpp"

void setup() {
    fxTestSetup();
    FxTest test;
    test_opponents(test);
    test_version(test);
    test.report(F("fxdatatest"));
}

void loop() {
    exit(0);
}
