#include "harness/fx_globals.hpp"
#include "trainerrow0_test.hpp"

void setup() {
    fxTestSetup();
    FxTest test;
    trainerrow0_fx_test_detail::test_trainerrow0(test);
    test.report(F("test_trainerrow0"));
}
void loop() { exit(0); }
