# nif — optional reactions for the current 48px battle scene

**Verdict: FROZEN CURRENT-PROFILE TREATMENT VERIFIED WITHIN ALLOWANCE; default shipping
source restored unchanged. Candidate saved as `candidate.patch` (+ `candidate.elf`, `control.elf`)
for producer/owner adoption; no commit/close.**

## Current render path (freeze 2026-12-14)

Shipping `CreatureGathererFX.ino` `render()` calls
`BattleScene::draw(battleSession().state(), menu.duelCursor())`; scene draws two 48x48
`battleSprites48` masked sprites at opponent `(0,0)` / player `(80,0)`, immediate HP/bars,
badges, pips, and the 68-tick `Result` footer `drawDuelFeedback`. No reaction/lean/faint/
projectile/ground motion existed. `BattlePresenter`/32px geometry remain compiled out.

## Frozen treatment (candidate.patch)

- `BattleSession::duelResultTick()` returns elapsed `Result` frames `0..67` (`68 - next`), else
  `255` (resident only, no SRAM change).
- `BattleScene::draw(state, cursor, resultTick = 255, resultFlags = 0)`; production passes
  `duelResultTick()` and `session.result().flags`. Direct 2-arg callers keep static sprites.
- **Target-only recoil:** for `resultTick < 4` (4 frames = ~77 ms), each side whose
  `state.damage[side] != 0` **and** whose faint flag (`PLAYER_FAINTED`/`OPPONENT_FAINTED`) is
  clear insets 2px (ticks 0–1) then 1px (ticks 2–3) toward screen center (foe right, player
  left); settles to resting pixels from tick 4 for the remaining 64 Result frames. The clear
  rect is widened to the 50px union so no stale column remains.
- Preserved: outcomes, 29-tick Concealed / 68-tick Result, immediate resident HP, footer
  caption/damage/reveal, menu/action pages, fresh-edge/text freeze, metadata-read counts, zero
  new SRAM/heap/float/FX reads. Zero-damage (escape/wait-miss), KO/faint auto-promotion, and
  switch/promotion ownership do not shift the wrong actor; trade damages both targets; gather
  reply shifts only the player. Self-hit is not produced by current compact duel resolution
  (no code path); direct render would treat the damaged side as target.

## Fresh whole-image measurements

Lane: `BUILD_DIR=build/reports/mmgg/lane`,
`ARDUINO_DIRECTORIES_USER=$PWD/build/reports/mmgg/lane/empty-sketchbook`,
`PATH=/Users/connorfranc/Applications/CreatureGathererTools/bin:$PATH`.
HEAD `676ea26`; control rebuilt after restore matches `control.elf` sha256 `a52479a9…`.

| Image | Flash | Delta | Static | Painted path / stack |
| --- | ---: | ---: | ---: | --- |
| Control `control.elf` sha256 `a52479a9…` | 28,026 B | — | 1,707 B | `test_duel_resources` headroom 686 / frame 9,132 us; `test_stack` 591 |
| Candidate `candidate.elf` sha256 `f7336411…` | 28,128 B | **+102 B** | 1,707 B | `test_duel_resources` headroom **685** (-1) / frame 9,104 us; `test_stack` 591; `test_battlepresentation` effective 749/798 |

Within planning target <=29,184 B and hard <=29,696 B; static 1,707 <=2,160 B; painted headroom
685 B >>219 B on the real `BattleFlow` result/render/resource path with reaction args active.
Shared polish cap: nif **+102 B** (+`1ou` +12 = **+114 B**) is within <=256 target / <=400 hard.
If the saved `1vk` candidate (+228 B) is also adopted, cumulative is +342 B: within hard <=400
but above the <=256 target — producer/owner must choose or trim. `candidate.patch` applies
cleanly to HEAD (`git apply --check`).

## Evidence (candidate source unless noted)

- `make test …`: **346 passed / 0 failed** (`candidate-test.log`).
- `make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_duel_ui.ino …`: test_duel_ui **76/0**
  (new `duelDeviceTargetReaction`: zero-damage escape, player-only WAIT, KO faint suppression,
  switch-in reaction, settle at tick 4, dwell intact) + test_stack **12/0**
  (`cand-test_duel_ui.log`).
- `test_duel_ui2` **98/0**, `test_duel_resources` **16/0**, `test_duel_session` **52/0**
  (29/68 timing, entry/edge/text-page coverage), `test_battle_duel` **47/0**,
  `test_battlepresentation` **102/0**; each paired test_stack **12/0** (`cand-*.log`).
- `make ram …`: `AVR_FLASH_BYTES=28128`, `AVR_STATIC_RAM_BYTES=1707`
  (`candidate-ram.log`); restored control `28026/1707` (`control-rebuild-ram.log`).
- New device test lives in existing `tst/fxdatatest/duel_ui_test.hpp` (run by standard
  `make fxtest-spike` / `make fxtest-headless` / `make check`); no new target needed.

## Limits / handoff

- Candidate built/tested from working tree; shipping/test sources restored to HEAD (git status
  shows only pre-existing dirty `.beads`/`output.md`/untracked docs). Adopting `candidate.patch`
  requires re-apply, focused reruns, and the settled final gate per workflow.
- No manual visual check (not required); no asset/generated/FX changes. Accelerated battle-text
  pages freeze outside Result and stay covered by `test_duel_session`; compact self-hit is
  absent by contract.
- Storage: evidence dir 796 KiB, shared lane 123 MiB, ~42 GiB free; no build trees created.
- Elapsed: **3m32s** measured from first control log (15:21:51) to final verification
  (15:25:23); earlier recon/pre-edit time unmeasured.
