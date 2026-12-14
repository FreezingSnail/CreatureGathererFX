# 1vk — optional HP drain on compact shipping feedback

**Verdict: FROZEN CURRENT-PROFILE TREATMENT VERIFIED WITHIN THE SHARED CAP; default
shipping source restored unchanged. Candidate is saved as `candidate.patch` (+ `candidate.elf`)
for owner/producer adoption; nothing committed or closed.**

## Corrected premise

Current shipping uses 68-tick `Result` dwell (`DUEL_RESULT_TICKS = 68`), 29-tick `Concealed`,
8-byte compact `ActionResult`, and immediate resident HP via `BattleScene::drawHp`. The
42-tick/10-byte `BattleFeedback` and `BattlePresenter` stages are dormant/legacy. `1ou` already
(locally +12 B) keeps a living low HP at >=1 track pixel.

## Frozen treatment (candidate.patch)

- Render path: `CreatureGathererFX.ino` passes `BattleSession::duelHpDrainTick()` (elapsed
  Result frames 0..67; 255 outside `Result`) and `session.result().flags` into
  `BattleScene::draw(state, cursor, drainTick, resultFlags)`. Direct 2-arg scene callers default
  to `255` (immediate final HP), preserving existing renderer tests.
- `drawHp` takes displayed `hp`; resident `BattleState`/`ActionResult` are untouched (8 B result,
  0 new bytes SRAM; no heap/float/FX reads).
- While `drainTick < 16`, each non-fainted side interpolates displayed HP over 16 integer steps
  (`start - (start-end)*tick/16 >>`), where `start = min(maxHp, end + state.damage[side])`.
  It settles at tick 16, leaving 52 of 68 Result frames at exact final HP. Tick 0 is the
  pre-hit value; resident HP/outcome are final immediately.
- Edge behavior: zero damage -> immediate final; faint sides (`PLAYER_FAINTED`/`OPPONENT_FAINTED`
  bits) skip the drain so KO/promotion keeps immediate promoted/final display; switches drain the
  incoming member's received hit; gather drains only the player's reply; UseItem drains the
  received hit from post-heal pre-hit HP (no refill animation); Escape/no-damage shows immediate
  final; self-hit is not produced by current compact duel resolution. No phase/edge/message/caption/
  damage-figure or 29/68 timing code changed; steady result render stays metadata-free.

## Fresh whole-image measurements

Lane: `BUILD_DIR=build/reports/mmgg/lane`, `ARDUINO_DIRECTORIES_USER=$PWD/build/reports/mmgg/lane/empty-sketchbook`,
`PATH=/Users/connorfranc/Applications/CreatureGathererTools/bin:$PATH`. HEAD `6e7feb0` + existing
dirty `output.md`/`.beads` preserved.

| Image | Flash | Delta | Static | Painted path / stack |
| --- | ---: | ---: | ---: | --- |
| Control `control.elf` sha256 `a52479a9…` | 28,026 B | — | 1,707 B | resources headroom 686 B; test_stack 591 B |
| Candidate `candidate.elf` sha256 `b5531f90…` | 28,254 B | **+228 B** | 1,707 B | resources headroom **681 B** (-5); test_stack 591 B; frame 9,108 us |

Candidate is within planning target <=29,184 B and hard <=29,696 B; static 1,707 <=2,160 B;
painted headroom 681 B >>219 B (including ISR) on the real `BattleFlow` result/render/resource
path. Shared polish cap: +228 B candidate (+12 B local `1ou` = 240 B if counted together) is
within <=256 B target / <=400 B hard cap. `candidate.patch` applies cleanly to HEAD
(`git apply --check`).

## Commands and results (candidate unless noted)

- `make test BUILD_DIR=build/reports/mmgg/lane`: **346 passed / 0 failed** (`candidate-test.log`).
- `make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_duel_ui.ino …`: test_duel_ui
  **73/0** (new `duelDeviceHpDrain` tick 0/8/16 pixel, immediate resident HP, faint, zero-damage,
  metadata-free checks) + test_stack **12/0** (`cand-test_duel_ui.log`).
- `test_duel_ui2` **98/0**; `test_duel_resources` **16/0** painted headroom 681 / frame 9,108
  (real Flow both-switch/KO/terminal/save chain rendered with drain); `test_duel_session` **52/0**;
  `test_battle_duel` **47/0**; `test_battlepresentation` **102/0**, presenter effective 749 B,
  caption effective 798 B; each paired with test_stack **12/0** (`cand-*.log`).
- `make ram BUILD_DIR=build/reports/mmgg/lane`: `AVR_FLASH_BYTES=28254`,
  `AVR_STATIC_RAM_BYTES=1707`, free 1,442/453 (`candidate-ram.log`).
- Control rebuilt after restore: exact same control ELF sha256 `a52479a9…`, 28,026/1,707;
  control `test_duel_resources` 16/0 headroom 686 (`control-test_duel_resources.log`).

## Limits / handoff

- Candidate was built and tested from the working tree; source files were restored to HEAD
  (`CreatureGathererFX.ino`, `BattleScene.cpp/.hpp`, `BattleSession.hpp`, `duel_ui_test.hpp`,
  `duel_resource_test.hpp`), so default shipping is unchanged. `candidate.patch` contains the
  treatment plus test mirror/test additions; adopting it requires re-applying, rerunning the
  focused commands, and the settled final gate per workflow.
- No manual visual check (not required); no FX generated/art changes. Self-hit is not a compact
  duel path; accelerated battle-text pages freeze outside Result and remain covered by existing
  suites. Storage: `build/reports/mmgg/lane` 123 MiB, evidence dir ~0.6 MiB, ~42 GiB free.
- Elapsed: **4m24s** measured from the first lane control log (15:15:16) to this report
  (15:19:40); earlier recon before the first build was unmeasured.
