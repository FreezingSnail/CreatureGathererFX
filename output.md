# CreatureGathererFX — session reports (active wave)

## 2026-12-17 · qu9.14–27 · FX flash and test review

All 11 songs fit. FX flash with music fell from 33,714 B at `5190ef7`
to 30,084 B at `df98a6c`, then to 29,514 B after D2 and 29,060 B with
the nine-file patch. The reductions were 3,630 B, 570 B and 454 B, for
4,654 B total. D2 alone fell 30 B short of its target. The last two steps
saved 1,024 B and leave 636 B free, or 486 B after a 150 B reserve.
Silent firmware uses 27,380 B with 2,316 B free. Static RAM is 1,817 B
with audio and 1,693 B without. Both profiles need matching FX data at
`0xf35c`. Conversion saves 8,137 B on the cart. No physical listening test.

DeepSeek implementation and independent acceptance are recorded under
`build/reports/qu9-adopt/resume/` in `review.md` and `approvals.md`.
The earlier measurements live under `build/reports/music-adoption/`,
`qu9.17/`, `qu9.18-review/` and `qu9.20/`. The riskier extra 28 B
variant remains excluded. Music is in development. The host validates
current streams, with no golden scores or old-format regression gate.

- qu9.14–17 landed in `df98a6c`. Rechecked the earlier measurements and
  test evidence. qu9.18–19 fixed six stale device fixtures after the 48/54
  run `20261217T152552Z-71065`. The restored 54/54 gate passed in 145 s
  at `20261217T161900Z-38793`. The subsequent suite cleanup is deliberate.
- qu9.20–22 and .25–27 used cgfx-tools 0.3.0+gfa97b6fc. From clean inputs,
  `make sim-test` passed 6/6 before generation. Then `make -j1 gen`,
  `make -j1 verify-generated test-manifest test-generated-libs test-pack-parity`,
  `make test`, `make testvm`, `make test-contracts` and `make ram AUDIO=0`
  passed locally. Repeat generation matched the cart, header and 11 streams.
  Host assertions fell from 234,420 to 53,912. World 346 and VM 932 passed.
  Fixed the injected RNG build flag, missing raw packing fixture, fake build
  stage, shell selection and false passes. No hosted Actions run.
- qu9.23–27 used `BUILD_DIR=build/qu9.18-lane` and serial Make with
  `ARDENS=$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens`.
  Both `make ram AUDIO=0` and `make ram AUDIO=1` matched the measured
  program sections byte for byte. `make fxtest-compile-all AUDIO=0` compiled
  47 sketches. `make fxtest-demo` passed all three and `make audio-smoke`
  passed 39/39. `make fxtest-spike AUDIO=1 FXTEST_SPIKE_INO=tst/fxdatatest/test_readcounter_audio.ino`
  passed 98 checks across six suites, 107 ticks, zero errors or underruns
  and 343 B minimum painted headroom. The duel resource test exercised full
  frames through world restore, worst 8,416 µs against 19,230 µs.
- Gate `20261217T222038Z-51723` stopped after 14 s on old character counts
  and row arrays. Updated the screen check for authored pixel widths and
  stepped rows. `node --test tools/tests/battle48-screen_test.mjs` passed 7/7.
- `make -j1 final-gate AUDIO=0 ARDENS="$ARDENS" FINAL_GATE_LOG_DIR=build/reports/qu9.18-review/gate`
  and `make suite-report SUITE_REPORT_LOG=build/reports/qu9.18-review/gate/latest`
  passed at `20261217T222439Z-68196` in 127 s. Ardens passed 44/44 suites
  and 14,203 checks. Minimum painted headroom was 287 B against 219 B.
  The final silent ELF matched the selected program bytes.

Approximate worker wall times in minutes were 26 + 10 for qu9.18, 9 for
.19, 9 in parallel for .20, 2 for .22 plus a minute of repairs, 10 for
.23, 3 for the .24 test repair, 19 for .25 plus 3 for repairs, 3 for .26
and 9 for .27. The coordinator reviewed the earlier .14–17 batch alongside
this work. The .20 and .21 research reports were complete by 16:22 UTC.
The .24 adoption and initial builds began at 19:55 UTC. Resumed integration
and review took about 16 minutes from 22:12 UTC including the final gate.
The shared lane used 150 MB with 53 GiB disk free. The isolated checkout
moved to temporary storage after verification. No pack stages remained.

## 2026-12-16 avp6 — save devlog

Added `docs/save-devlog.md` and aligned the save reference and design spec
with the 64-byte snapshot, empty start and final flash wait. Documentation
only, about 4 minutes including verification. `make test` passed 233,929 host
and 346 world assertions with zero failures. `make spec`, `make test-spec`,
local link checks and checkpoint byte counts passed. No device run.

The completed first-beta implementation and v0.3.0 release wave is archived at
`docs/reports-archive/2026-11-16-first-beta.md`. It contains the per-bead evidence, the review/
repair cycle, the release pin and the final gate.

## 2026-11-16 first-beta closeout

- Implementation commits: `c1c5019` (agent roles/reviewer contract), `f9af724` (first-beta slice +
  cgfx-tools v0.3.0 pin).
- Final gate PASS on the pinned release: `build/reports/rhs7/final-gate-jp8-11-16-v030/` —
  27,520 B flash / 1,782 B static / 622 B stack; all device suites pass.
- Epic `CreatureGathererFX-jp8.11` closed; only pre-existing art studies/scratch generators remain
  untracked.

## lckq — process hardening

Added `docs/release-checklist.md`; `make release-check` (doctor/gen/verify-generated/manifest/
generated-libs/parity/spec); `make fxtest-compile-all`; `tools/suite-report.sh` + `make suite-report`;
release/shared-test/reporting rules in `docs/dev-flow.md`, `docs/agent-roles.md` and `AGENTS.md`;
rotated the prior 832-line report to `docs/reports-archive/2026-11-16-first-beta.md`; set
`core.hooksPath=.beads/hooks` (pre-commit executable). `make fxtest-compile-all` compiled all suites;
`make release-check` PASS with the pinned `0.3.0+gfe328be2` binary; `make suite-report` reports
35/35 device suites, 0 failures, stack 622 B, shipping 27,520/1,782/778. No shipping change.

## 5wxa — menu/collection stack proof

Extended `tst/fxdatatest/stack_test.hpp` to paint the bag page, collection root/list/party page,
swap apply and the duel Heal page through the shipping menu seams. Menu-chain low-water headroom
**271 B** (>=219, below the 300 B target); save chain 359 B, mode 439 B. Test-stack suite flash
27,086 (2,610 free), static 1,998/2,160 (162 free); shipping unchanged 27,520/1,782/622. The suite
now fails if the menu chain or save chain drops below 219 B. `make test` and the focused
`fxtest-spike test_stack` pass; full compile-all is green.

## wc89 — align the world player sprite with its map tile

The idle sprite was drawn at screen `(56,24)` while the player's map cell (viewport tile 3,2) was
drawn at `(48,32)`, so the 16x16 sprite straddled four tiles by 8 px on each axis. `draw.h` now
defines the shared `PLAYER_VIEW_TILE_X/Y` anchor and uses it for both the map viewport and
`PLAYER_DRAW_X/Y`; the sprite occupies its own cell at `(48,32)`. The focused player pixel proof
now expects pages 4-5 / columns 48-63 and rejects pixels outside that cell.

Focused `test_world_player` 60/0; final gate PASS in
`build/reports/rhs7/final-gate-wc89/`; shipping unchanged at 27,520 B flash / 1,782 B static /
622 B stack. The camera remains tile-anchored at viewport cell 3,2 rather than half-tile centered;
if the owner wants the sprite centered, that is a separate camera/window change.

## nsv1 — 8-step plant growth in `make dev`

`make dev` now passes `AVR_SHIPPING_CPP_FLAGS="$(DEV_CPP_FLAGS)"`, where
`DEV_CPP_FLAGS = shipping flags + -DCGFX_DEV`; `PlantGameState::GROWTH_STEPS` is 8 under
`CGFX_DEV` and 128 otherwise. Shipping, `run`, build, mini, demos and device-test profiles are
unchanged. The host/device growth-boundary tests now derive their tick counts from
`GROWTH_STEPS`, so the default 128 and the dev 8 both validate the same code.

Default `make test`: 244,009 passed / 0 failed; `CGFX_DEV` host run: 244,007 passed / 0 failed;
dev AVR build succeeded with `-DCGFX_DEV`. Final gate PASS in
`build/reports/rhs7/final-gate-nsv1/`; 35/35 device suites; shipping unchanged at
27,520 B flash / 1,782 B static / 622 B stack.

## 75sj — visible guide NPC with compact scripted dialog

Added `Msg` to the compact world VM, enabled the existing dialog queue/popup for compact builds,
and moved popup drawing after the world overlay. Authored guide NPC at `(16,4)` with
`msg {Plant a lure. The pocket answers.}`, a fixed collision guard, and an appended 16x16
`npcSprites` field; the player approaches from `(16,5)` and A dismisses the two-line text.

The script-profile validator now validates nonempty text framing and every `Msg` index; the
full VM remains opt-in. `make test-beta-area` 38/38, focused `test_scripts` 99/0,
`test_world_player` 65/0, `test_dialog` 9/0, `testvm` 286/0. Final gate PASS in
`build/reports/rhs7/final-gate-75sj/`; 35/35 device suites, stack 361 B. Shipping is
28,538 B flash / 1,867 B static / 693 B free static; `test_beta_area` is now near the device
flash limit at 29,410/29,696 (286 B free), noted for the next test-budget trim. Pack parity was
intentionally rebaselined `24948525... -> b3ad0b4f...` for the appended NPC field and script/text.

## ykrp — guide dialog white-on-black text

Script dialogs now draw the `battleMenu` popup with `Blit::NEGATIVE` and render the outline
glyphs through the same mode. The white popup interior becomes black, its black border becomes
white, and the font's black strokes become white; the separate `TEXT` dialog path keeps its
original white box and overwrite rendering. `test_dialog` 9/0 (the reference compositor was
updated to the same modes), final gate PASS in `build/reports/rhs7/final-gate-ykrp/`, 35/35 device
suites, shipping 28,566 B flash / 1,867 B static / 693 B static free. `test_beta_area` remains at
29,410/29,696 (286 B free).

## 2026-11-16 program-flash audit

Added `docs/progmem-audit-2026-11-16.md`, a 1to1-LTO attribution build (+2 B vs shipping) and
`avr-objdump -d -l` source attribution. Feature split: battle/duel 8,932 B (31.3%), save/journal
5,612 B (19.6%), world 5,140 B (18.0%), menus+UI 3,572 B (12.5%), core 1,442 B, platform 1,360 B,
creatures/items/plants 1,580 B, PROGMEM tables+init 454 B, FX I/O 282 B. Shipping remains
28,566/1,867/356-stack. Historical `flash-inventory.md` and `battle-flash-audit.md` now point to
the new audit.

## 2026-11-17 bare-bones save trim

Save subsystem stripped to the two-page + journal + v3-format core with no runtime
validation, no checksums, no status screen and no failure state; snapshot validators moved
into host tests under `#ifdef TEST`. The journal is the collection's external storage
(then 64 slots; later expanded to 128 by aw77; too large for RAM) and is
**erased at every boot** — the checkpoint is the sole authority,
so unsaved captures/evolutions/party changes are lost on power-off by design. Shipping flash
28,566 → **25,942 B (−2,624 B)**, static 1,867 → 1,863 B, `test_stack` headroom 356 → 374 B.
`make test` 227,465/0; `testvm` 286/0; final gate PASS 35/35 device suites (`test_save` 346/0,
`test_save_cuts` 4786/0, `test_save_flags` 27/0, `test_journal_boot` 288/0,
`test_world_bag` 113/0; stack 7/0). Kept: dual store pages/generation/commit marker,
journal (write-through, pad-gated decode, boot-erase), `maxHP` (v3 HP semantics), v3 wire
format. Torn journal writes fold into the next checkpoint; save can no longer fail; version
byte ignored. Details in `docs/save-barebones-2026-11-17.md`; the two 11-16 audits are marked
historical. Locally generated `version_data.hpp` stamp reverted to the pinned
`0.3.0+gfe328be2`.

## 2026-11-17 save-system tech writeup

Added `docs/save-system.md`, an end-to-end explanation of the current save stack:
external flash layout, 96-byte snapshot, 8-byte store records, 16-byte journal,
pending directory, boot page selection + journal erase, the six-step save
sequence, torn-write behavior, the trust model, costs, and the trim lessons.
Linked from `README.md`, `docs/save-barebones-2026-11-17.md` and the historical
`docs/save-flash-audit-2026-11-16.md`.

## 2026-11-16 save/journal deep audit

Added `docs/save-flash-audit-2026-11-16.md`. Save-specific total **5,536 B** (5,476 B code +
60 B status tables); the main audit's 5,612 B bucket includes 136 B of generic
`push`/`getFlag`/`setFlag` helpers. Largest parts: `Compaction.cpp` 2,434 B (44.0%;
`storeBoot` 604, `validate` 516, `replay` 298), `.ino` commit state machine 1,308 B
(`saveStepAdvance` 820), `SaveController.cpp` 838 B (`captureLiveSaveState` 284, `load` 176,
status screen 128+60), `Journal.cpp` 488 B (`journalAppend` 204), flash backend 170 B,
record/snapshot helpers 238 B. Cheapest safe trims identified: status screen ~188 B and
new-game seeding ~76 B; >1 KB savings requires changing the journal/dual-sector/validation
contract. No source changes; docs only.

## 2026-11-17 aw77 — expand collection to 128 slots

Owner request: the box must hold 128 creature instances. `STORE_CAPACITY` is now
128; the checkpoint copy loop streams 16 chunks of 8 records and the header
publishes capacity 128. The v3 record/snapshot wire format is unchanged, and a
page occupies 1136 B of its 4 KB sector. Remaining `64` capacity literals were
replaced with the constant in `Compaction.cpp`, `SaveFile.cpp`, the collection
menu/battle comments, and the host/device boundary, capacity, full-store, and
cut-matrix tests. Cut-matrix thresholds moved from the old 4720 commit boundary
to 5232 (+512 for the extra 512 record bytes); docs now state 128 slots.

Verification (wall time ~35 min):

- `make test`: 231,837 passed / 0 failed.
- `make testvm`: 286 passed / 0 failed.
- Focused device suites with `ARDENS=$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens`:
  `test_save` 486/0, `test_save_cuts` 8434/0, `test_save_flags` 27/0,
  `test_journal_boot` 288/0, `test_collection` 430/0, `test_beta_area` 70/0,
  `test_duel_session` 15/0.
- `make fxtest-compile-all`: 36 suites compiled, no errors.
- `make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_save.ino`: `test_save`
  and `test_stack` pass; stack headroom 374 B.
- `make final-gate ARDENS=...`: PASS; `build/final-gate/check.log` and
  `build/final-gate/ram.log`; shipping 25,940 B flash / 1,863 B static, 697 B
  static free.

Deviation: the final gate's generation step rewrote the locally generated
`tst/fxdatatest/generated/version_data.hpp` tool stamp to `g55501d10`. It was
reverted to the pinned `gfe328be2` per the existing session policy; as a result
`make verify-generated` reports only that stamp's expected/observed hash
mismatch against the local tool. No packed image or other generated source
changed.

Storage: 71 GiB free; `build/` 242 MiB; final-gate logs 48 KiB. The working tree
already contained the uncommitted bare-bones save wave before this bead, so no
commit was made; the capacity change is layered on that tested tree.

Docs sweep: updated the generated design spec sources and HTML, README, save
docs, M1 notes, review/inventory/audit annotations, archived-report banners and
the session report for 128 slots; `make spec` and `make test-spec` pass.

## q29g — box HP journaled, party assignment in RAM (review approved)

`storeAssign` now sets the live 3-entry party arrays directly (no journal record);
`LogOp::PartyAssign`, its replay branch, the `append` payload args and the
post-mirror refusal branch are gone. The outgoing HP `storeWrite` mirror and its
`SaveNeeded` refusal remain; seedParty seeds fresh RAM; v3 layout, 128 slots,
16-entry pending index, manual save and A/B publication untouched. Incremental diff
(owner WIP preserved): `build/q29g/incremental.diff`; report `build/q29g/report.md`.

Shipping 25,940 → **25,818 B** flash (−122 B), static 1,863 unchanged, 697 free.
`make test` 231,841+258/0; `testvm` 286/0; device `test_collection` 430, `test_world_bag`
113, `test_journal_boot` 288, `test_save` 486, `test_save_cuts` 8435, `test_stack` 7
(headroom 374 B, swap chain 301 B), `test_win_exp` 49, `test_duel_session` 15 — all 0
failed; compile-all 36/36. `test_savePlayerStore` reuses its 96-byte checkpoint buffer
(the suite's frame was within 96 B of stack exhaustion after the image shrink).

Acceptance review approved. The host collection test now fills 255 journal records, swaps
with the last record, checks refusal at 256, and checks both unsaved and manually saved
reboots. `make final-gate` with the pinned generator passed 36/36 Ardens suites and
231,842 host / 258 world / 286 VM assertions, all with zero failures. Shipping flash
25,818 B, static 1,863 B, menu/swap painted headroom 301 B. Combined gate took 122 s for
check; paired evidence is in `build/reports/1e47/integration-gate/20261118T005541Z-27429/`.
No commit from this session.

## gbda — trim unreachable FOE glyphs from BattleScene drawHp (net win, ready-for-review)

Source `src/engine/battle/BattleScene.cpp`: `drawHp` keeps only the reachable
YOU glyph words `{9389,31599,31597}` at x=50+i*4,y=20 and drops the removed
FOE entries, offset/`y==0` ternary, `showFoeNumbers`, and always-true
`showValues` branch. Only callers are foe (y=0, no labels) and player (y=20,
YOU label); pixels unchanged by construction. `cgfx-tools` 0.3.0+g78457294 sha256
d00348d7aa558c5689b5f72ffb7d8af5c7ee346f0de147423c97639d4ff1c60f.

Fresh whole-image A/B (BUILD_DIR=build/reports/mmgg/lane, same flags/profile,
fresh FX compile each): control HEAD b41efcd ELF sha a3bf9c81… flash 28,038 /
static 1,708 B (`control.elf`); candidate sha 55d4b670… flash **28,026**
(−12 B) / static 1,708 B (`candidate.elf`). Free RAM 852 unchanged.

Tests: `make test` 346/346 PASS. Device `test_duel_ui` 48/48, painted
`test_battlepresentation` 102/102 (painted chain 815/746, caption 866/797),
`test_stack` 12/12 (stack headroom 590, low 2669, menu chain 517) — identical
outputs control and candidate; `make fxtest-spike` ran candidate and control
both (logs in `build/reports/vxr9/gbda/`). Patch `candidate.patch`, logs and
ELFs under `build/reports/vxr9/gbda/`. Not closed/committed. Storage: ~42 GiB
free, lane 123 MiB, evidence 712 KiB. Elapsed wall time ~4 min (14:48–14:52).
