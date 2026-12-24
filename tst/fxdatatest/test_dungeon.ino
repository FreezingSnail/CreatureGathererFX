#include "harness/fx_globals.hpp"
#include "dungeon_test.hpp"

ScriptVm vm;
uint8_t *buffer = nullptr;

void setup() {
    fxTestSetup();
    FxTest test;
    test_dungeon(test);
    test.report(F("test_dungeon"));
}
void loop() { exit(0); }
