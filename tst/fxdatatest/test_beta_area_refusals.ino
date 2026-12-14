#include "harness/fx_globals.hpp"
#include "beta_area_refusals_test.hpp"

// WorldEngine::interact reaches the compact warp VM; the shipping sketch owns
// this global, so this suite must too once it drives a world frame.
ScriptVm vm;

// Independent first-area refusal/replay cases split out of test_beta_area so
// the end-to-end route keeps its device-flash margin (n2rv.2): pre-gift box
// refusal, gift repeat talk, the post-completion reminder and the authored
// ordinary wild-win heal grant/spend. Same cart, same duel profile.
void setup() {
    fxTestSetup();
    FxTest test;
    test_beta_area_refusals(test);
}
void loop() { exit(0); }
