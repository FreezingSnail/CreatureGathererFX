#include "src/common.hpp"
#include "rng_order_test.hpp"

decltype(arduboy) arduboy;

void setup() {
    Serial.begin(9600);
    arduboy.begin();
    FX::begin(FX_DATA_PAGE, FX_SAVE_PAGE);
    FxTest test;
    test_rng_order(test);
    test.report(F("test_rng_order"));
}
void loop() { exit(0); }
