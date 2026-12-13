#include "harness/fx_globals.hpp"
#include "save_test.hpp"

void setup() { fxTestSetup(); FxTest test; test_saveBoxCommit(test); test.report(F("test_box_commit")); }
void loop() { exit(0); }
