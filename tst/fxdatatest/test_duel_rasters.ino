#include "duel_raster_test.hpp"

void setup() {
    fxTestSetup();
    FxTest test;
    checkDuelRasterFrames(test);
    test.report(F("test_duel_rasters"));
}
void loop() { exit(0); }
