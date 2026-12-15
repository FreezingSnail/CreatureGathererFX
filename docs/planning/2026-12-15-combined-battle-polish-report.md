# kg30 + asxt combined battle polish — ready for review

HEAD control: `bdefc5876a1f850272b4c120e08bd3484d3461d6`.
Candidate source: working tree (not committed; beads not closed).

## Applied / reconciled

- `docs/planning/2026-12-14-battle-reactions/candidate.patch`: `git apply --check` clean on HEAD.
- `docs/planning/2026-12-14-hp-drain/candidate.patch`: `git apply --check` clean on HEAD.
- Manual combined merge (both patches touch the same six files):
  - One Result clock `BattleSession::duelResultTick()` (0..67 in Result, else 255).
  - One `BattleScene::draw(state, cursor, resultTick=255, resultFlags=0)` driving both recoil and displayed-HP interpolation.
  - One production call in `CreatureGathererFX.ino` using `duelResultTick()` and `result().flags`; LS6/LS7/B3 station/reveal paths untouched.
  - Combined fixture registration in `duelDeviceTargetReaction` + `duelDeviceHpDrain` (standard `test_duel_ui.ino` / `make fxtest-spike` / `make fxtest-headless` / `make check`). `duel_resource_test.hpp` and `readcounter_test.hpp` render mirrors updated to the production call.
- Changed paths: `CreatureGathererFX.ino`, `src/engine/battle/BattleScene.cpp/.hpp`,
  `src/engine/battle/BattleSession.hpp`, `tst/fxdatatest/duel_ui_test.hpp`,
  `tst/fxdatatest/duel_resource_test.hpp`, `tst/fxdatatest/readcounter_test.hpp`.
- Full diff: `build/reports/vxr9/ygud/05/combined.patch`.

## Fresh whole-image measurements (AUDIO=0 shipping profile, FQBN arduboy-homemade:avr:arduboy-fx, arduino-cli 1.2.0, cgfx-tools c8b842213370e0ccf8c0acea3fb509e92a765feca12d3d7a9e354c185bb748f3, lane BUILD_DIR=build/reports/mmgg/lane)

| Image | Flash | Delta vs control | Static | ELF sha256 |
| --- | ---: | ---: | ---: | --- |
| Control bdefc58 | 29,158 | — | 1,733 | `5255d70d5ac5da36ce48def90fa40a8416e17c7d044177cd829dbb61efc0135b` |
| Recoil-only (bdefc58 + kg30 patch) | 29,260 | +102 | 1,733 | `36ef6f20f8abba9b8854b8aab38a9978d07eda0f652ae655fee569126613d40e` |
| Combined | 29,404 | **+246** | 1,733 | `2037800312d01ab738e94d6edabf7f42d119622506a377bc5e84f526de5df5d5` |

- Combined vs recoil-only: **+144 B**; vs control: **+246 B** (within ≤256 B target and ≤400 B hard cap; static unchanged; local-variable remainder 827 B (RAM_FREE_BYTES; flash free is 292 B, AVR_FLASH_FREE_BYTES line)). 1ou is already in HEAD/control; not double-counted.
- Painted stack/timing:
  - `test_stack`: control 478 B headroom; candidate 478 B (mode 548, station 412, menu 412); 20/0.
  - `test_duel_resources` (real BattleFlow result/render path with new args): control headroom 686 B / frame 9,132 us; candidate **683 B / 9,160 us** (-3 B, >=219 B required); 16/0.
  - `test_battlepresentation`: presenter effective 749 B, caption effective 798 B; 102/0.

## Verification commands

- `make test`: 346 passed / 0 failed. `make testvm`: 981 passed / 0 failed.
- `make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_duel_ui.ino`: `test_duel_ui` 60/0 (flash 27,332, static free 598), `test_stack` 20/0.
- `make fxtest-headless FXTEST_INOS="tst/fxdatatest/test_duel_ui2.ino tst/fxdatatest/test_duel_resources.ino tst/fxdatatest/test_duel_session.ino tst/fxdatatest/test_battle_duel.ino tst/fxdatatest/test_battlepresentation.ino"`: ui2 98/0, resources 16/0, session 52/0, battle_duel 47/0, battlepresentation 102/0.
- `make fxtest-headless FXTEST_INOS="tst/fxdatatest/test_scripts.ino tst/fxdatatest/test_readcounter.ino"`: scripts 176/0, readcounter 47/0.
- `make fxtest-compile-all`: 42 suites compiled, rc 0.
- Control/recoil snapshots built from `git archive HEAD` + copied ignored `fxdata/generated` into shared lane.

## Frame checks added (device)

- Recoil ticks 0/2/4: concrete pixels on both sides (foe row 8 x4/x5, player row 17 x82/x88) distinguish 2px/1px/settled; consecutive no-clear renders prove widened union clear; hash pairs distinct then settle. Zero-damage escape bars final at tick0 and sprite hashes equal; WAIT player-only; KO promotion suppresses sprite+HP change; no-bench KO empty bar; switch incoming player only; GATHER player-only (`Gathered`).
- Drain ticks 0/8/16/67: both-side trade bars x77 full -> x76 -> x75 -> x75 at tick67, resident HP 94 throughout, `FxReadCounter::count()==0` at ticks 0/8/16, exact 68-update exit, tick 255 sentinel, fresh Choice. Synthetic zero-damage/faint/low-HP (1/100 keeps 1 px); real heal-then-hit (tonic 20->30, hit 21 -> 9; bars full -> x67 -> x57); switch incoming HP region changes while foe panel identical; GATHER reply player bars x77/x74/x71 with foe bar full. Result footer pixel asserted visible during drain.
- Pause/fresh-input/29-68 timing/battle-state preservation: existing host `make test` (346) and `test_duel_session` 52/0 rerun; no new FX metadata reads (`test_readcounter` 47/0 + drain count0).

## Limits / notes

- No manual visual capture claimed; evidence is framebuffer pixel/state and painted-stack/device-suite assertions.
- Synthetic `BattleState` is used only for faint/zero/low-HP edge draws; all other fixtures drive real session/Flow with deterministic RNG and existing retyped-type fixtures. No map/data/device substitution for shipping measurements.
- Producer runs settled `make final-gate` after commit; not run here per instruction. Beads left open, nothing committed.
- Evidence: `build/reports/vxr9/ygud/05/` (~876 KiB). Lane cleaned to 127 MiB; remove temporary snapshots; ~39 GiB free.
- Wall time: **26m52s** (1612 s measured from first control command to final check).
