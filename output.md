# CreatureGathererFX — session reports (active wave)

## 2026-12-20 · 3hxg · Full trainer roster and roadmap cleanup

CreatureGathererTools ff46489 records the Open Bay compiler and validator work.
6769c74 expands the trainer CSV name lookup through OrbitRelic (63). The CLI
packed every canonical lowercase name in all three slots with the expected
levels and masks and rejected 64. Rust core passed 650 tests with one ignored.
The game already accepts 64 trainer species. Host tests now load all 32 expansion
species as trainer seeds and use the roster limit for preset checks. Existing
trainer lineups are unchanged. Regional team design is tracked in flob.2.

With the rebuilt sibling CLI on PATH, make final-gate and make suite-report
passed run 20261220T215917Z-85715. Host counts were 54,137 general, 346 world
and 1,433 VM. All 53 selected Ardens suites passed. AUDIO=1 uses 29,316 bytes
of flash and 1,845 bytes of static RAM. No physical-device playtest was run.

The five current roadmap epics are flob (battle), dijq (gathering), 4kff
(narrative), tgf1 (postgame) and ccss (playtesting). Thirteen historical
issues were retired. The owner decision jjzz remains open. The worktree
cleanup preserves the first-beta archive updates, reference images, eight
editable music scores and preview script. The scores are authoring assets
awaiting routing under jp8.12.23.


## 2026-12-20 · 414e, nlrh, nk9e, 0u8i — Recover 228 bytes of FX flash

Measured each change with `make ram` and sound enabled, starting from 0667b50. The sibling CreatureGathererTools/target/debug was first on PATH.

| Change | Flash used | Saved | Static RAM |
| --- | ---: | ---: | ---: |
| Baseline | 29,544 | | 1,847 |
| 414e reuse pending slot after journal append | 29,442 | 102 | 1,845 |
| nlrh drop unused turn plan fields | 29,436 | 6 | 1,845 |
| nk9e reuse FxRead for contiguous map rows | 29,344 | 92 | 1,845 |
| 0u8i share journal and checkpoint decoding | 29,316 | 28 | 1,845 |

Focused `make fxtest-headless` passed save, stack, readcounter and battle duel. Painted stack headroom went from 495 to 502 bytes and station chain from 479 to 473. `make final-gate` passed (20261220T205906Z-18118, check 147s, RAM 0s). Host checks passed (54,041 general, 346 world, 1,433 VM). `make suite-report` accounted for 53/53 Ardens suites including interrupted saves, tiles and audio. Zero audio underruns or errors. Physical frame timing and audio quality were not measured. Shared build directory 2.5 GiB, disk free 35 GiB.

## 2026-12-20 · 9tlh and 9d7x — Sound required on FX

Resolved owner gate 426q. FX firmware now defaults to sound and the final gate rejects AUDIO=0. Ardens runs the audio sketch separately from the 52 silent USB gameplay harnesses. The manual CI workflow also runs the audio sketch. Mini stays silent. Extended soak and release measurements remain in 4gvk.

With the sibling CreatureGathererTools/target/debug on PATH, `make ram` measured 29,610 bytes of flash before tuning. The AVR audio compiler settings in 9d7x reduced this to 29,544 bytes with 152 free and static RAM unchanged at 1,847 bytes. `make test-contracts` passed. `make final-gate` passed (20261220T205126Z-78760, check 149s, RAM 0s). `make suite-report` accounted for 53/53 suites. All 106 catalog and 39 audio smoke checks passed with zero underruns and errors, maximum service gap 2. Physical sound quality remains unverified.

## 2026-12-20 · ry2n — Current saves only

Recorded the compatibility policy in AGENTS.md. Removed deck and coast migrations. Story flag positions changed, so only v5 checkpoints with the current size are eligible for recovery. With no eligible checkpoint the game starts fresh. Interrupted writes still recover the previous valid current save.

Used the sibling CreatureGathererTools/target/debug on PATH. World validation, `make gen` and `make doctor` passed. `make test` passed 54,041 general and 346 world checks. `make testvm` passed 1,433 checks. `make final-gate` passed (20261220T203535Z-95802, check 138s, RAM 0s). `make suite-report` confirmed 52 selected Ardens suites passed. `make fxtest-compile-all` compiled 55 non-audio sketches.

`make ram` used 27,950 bytes flash and 1,723 bytes static RAM. `make ram AUDIO=1` used 29,610 and 1,847 bytes respectively, leaving 86 bytes of flash.

## 2026-12-20 · 0ovy and z24c · Open Bay integration

The game uses the expanded world, three required objectives, the fixed
ferries and a postgame bridge with two tunnels. The six islands share two
landing points. Version 4 saves trainer victories and chest contents in an
88-byte snapshot. Keep trainer IDs and chest row order stable. Version 3
saves retain their original prefix and return former deck passengers to
Starter Town. Wild encounters cover 64 species. Trainer teams use IDs 0–31,
the range supported by the opponent compiler.

Run from the game root with the sibling checkout on PATH. The working tree
in CreatureGathererTools supplies the new bounds, objective flags, warp and
habitat checks. Its system installation was left unchanged.

```sh
(cd ../CreatureGathererTools && cargo build --offline -p cgfx-core --bin cgfx-tools)
export PATH="$PWD/../CreatureGathererTools/target/debug:$PATH"
make doctor
make gen
make test testvm
node --test tools/tests/open-bay-contracts_test.mjs
make ram AUDIO=1
make final-gate
make suite-report
make fxtest-compile-all
```

Run `20261220T200244Z-95330` passed in 167 seconds. Host results were
54,042 general, 346 world and 1,434 VM assertions. All 52 selected Ardens
suites passed, including the six regional journeys and SAVE/reload. All 55
non-audio device sketches also compiled. The
smallest reported stack margin was 258 B. Shipping uses 28,022 B flash
and 1,723 B static RAM. Optional audio uses 29,680 B and 1,847 B respectively,
leaving just 16 B of program flash. The 16 Open Bay JS tests passed.
The sibling command `cargo test --offline -p cgfx-core --no-fail-fast -- --test-threads=1`
passed 649 tests. A parallel run had failed in a temporary arena font fixture.

Earlier attempts identified the east bridge walk-around, stale guide and
town counts, an editor sheet offset at GID 506 (gate 20261220T195945Z-79331)
and the old 187-cell expectation (gate 20261220T200129Z-86671). The east
barrier now requires an explicit crossing. Both tile sheets agree and Starter
Town has 194 reachable cells. Shared route helpers, compact failure labels and
a separate AVR call frame for the route runner fixed journey test space and
Huskfield traversal failures. The music profile originally exceeded flash by
116 B. Sharing progress operations and reusing save scratch space brought it
within budget. Ardens results cover emulation only.

## 2026-12-17 · n8h7 · Music handoff

[Eight editable scores and preview instructions](examples/music_authoring/README.md)
are in the game tree. Integration remains open under `CreatureGathererFX-jp8.12.23`,
linked to qv47, kf00 and awxd. All eight source hashes and loop lengths matched
the player, including the revised Dewcap event digest. The reference C1 matched
`data/music/source/combat.bin`. All eight `python3.12 tools/atm-music validate
<score> --json` checks, `node --check tools/preview-combat.mjs` and
`make verify-generated` passed. No game build or scratch outputs. About 2 min,
53 GiB free, 1.3 GiB shared build including 19 MiB preview.

## 2026-12-17 · awxd · Dewcap Grove opening

The first eight bars introduce the closing E–C–A figure on one pipe over a steady bass.
The first drop reply comes in bar four. Matched expanded notes, volume commands and
patterns in bars 9–16 against kf00, and all eight other player entries matched exactly.
Open `build/combat-preview/dewcap-grove-legato.html` for the individual audition.
The shared `player.html` includes the same revision. The A4 figures below are historical.

`python3.12 tools/atm-music validate <score> --json` and
`PYTHON=python3.12 node tools/preview-combat.mjs` passed with no diagnostics.
Source SHA-256 `f9995474bb549fa0e318ccfb33f75bcabdd2bf5d15e74d9c5566be5a0dc7d17c`,
event SHA-256 `f2879e0658a235a930ca42ded24ddabb7b475c61fc415781ece94cae2292ec80`.
0xC1 streaming loop 6,172 B, D2 4,759 B. `tools/compact_trace songs/dewcap_grove/stream.bin 10752 2`
under the preview directory passed three cycles with zero errors or underruns.
Archived viewer suites, transport on the direct preview, ffmpeg decode (573,440 samples),
and `make verify-generated` passed. Web only, no live listening or device run.
About 2 min elapsed. Shared build 1.3 GiB, preview 19 MiB, 53 GiB free. No scratch files.

## 2026-12-17 · kf00 · Seven region auditions

Open `build/combat-preview/player.html` and choose Areas for W2–W8 in route order.
Combat keeps both qv47 entries. The landmarks come from jp8.12.2 and
`docs/planning/2026-12-14-seven-regions/design.md` §4. The Bay whistle returns in
minor at the ammonite. A8 is a study that leaves the capstone decision open.

Rebuilt with `PYTHON=python3.12 node tools/preview-combat.mjs` after
`python3.12 tools/atm-music validate <absolute-song.json> --json` from ATMlib2FX
for each area. Seven clean 0xC1 streaming loops at 100 Hz, 262.72 s total.
No warnings. See `build/combat-preview/songs/<id>/report.json` for the full reports.

| Area | Ticks | C1 bytes | D2 bytes | Source SHA-256 | Event SHA-256 |
| --- | ---: | ---: | ---: | --- | --- |
| A2 | 3168 | 8252 | 6647 | `afe63f4d456ea4b611fa1b77e689d0606a479138c1fa7e4a91a8e3c4a4ccfe07` | `0c879bb2d897c47e1de49cdba82472a2ecf5c6eb98e0b89677fd4e5ba162b013` |
| A3 | 3888 | 6608 | 5193 | `617b5de16ae0dfa1f4f9c5cee3c9fe14984717a5a1388c7606d386b6e429867b` | `4d494fa3cbe8ebc659ec594f8bc22e5e9844092da636f82ae079eac98c39319d` |
| A4 | 3584 | 6484 | 5113 | `3a5e9ba5d4798a7c1a34a2ecec2a9611ee01a061a1aa57277fe40c8839ed9f3b` | `c28e62bd74c9351761068edf9b177e3163c5ff4267c21a74e52de82a5ce39de3` |
| A5 | 3840 | 11354 | 9747 | `af691785f1bb18cf5c21e31b101c1c87d2bd67e4a17ac1d36aa1dd5cf8846e99` | `5af7e85ecd65d403e65364b6d7f8465efd862ef8ea1f18a45a310aafe3ecf4ec` |
| A6 | 3600 | 5026 | 4003 | `53c827312fd449762a1aa0ff124fff4a55d860f4ada4422faa93e4690cf06c76` | `3313092e908effc24f408ef3907d560f2e5596b170f7799de60c436813f94410` |
| A7 | 4352 | 8330 | 6561 | `5f3851dacf2dbec514463f7b7c7f1f341467227c2e360d76b102e701affa1fb4` | `2376c355b87c86fa048d3fbc209e2b2897b5389496107d92eede95d959c33c9b` |
| A8 | 3840 | 9392 | 7623 | `e95227393207ca19ba5389bb5d6d7fe21c5662bdd1ade3699a6564964ffccd5f` | `d9c46aa811e2abd2f29de1ab48e109b6cbd53b05b182486c4d41f70ce86fd5de` |

`build/combat-preview/tools/compact_trace <stream.bin> <3 × ticks> 2` ran 78,816
area ticks with zero underruns and errors. Largest record 25 B, window 32/64 B.
Reran after adding the last chime pickup in A8, reducing loop silence from 500 to
20 ms. The archived viewer suites passed, including transport on all nine payloads.
Checked jsdom folder and track switching, hashes, ffmpeg decoding and sample counts.
Using ffmpeg with the viewer's approximate piezo filters, the lead averaged 8.7–10.9 dB
above the backing during lead notes across the seven mixes. No live browser or device
listening test. `make verify-generated` passed. No cart changes, AVR build or batch gate.
About 10 min elapsed. Preview and reports retained in `build/combat-preview` (17 MiB),
shared build 1.3 GiB, 53 GiB free. All audio analysis stayed in memory.

## 2026-12-17 · qv47 · Combat music audition

The Combat folder contains Feint & Pounce followed by Clash of Gatherers.
The original ATMlib2FX viewer and library player from c3d5e7c are staged under
`build/combat-preview/ATMlib2FX-c3d5e7c`. The current library removed the web assets.
Rebuild with `PYTHON=python3.12 node tools/preview-combat.mjs` (or point
`ATMLIB_VIEWER_ROOT` at that revision). Both tracks use a 16 kHz mono mix of D2 writes,
embedded in the page. No shipping changes. The earlier emulator trial was removed.

The 24-bar E minor loop lasts 34.56 s. ATMlib2FX validate/build passed without diagnostics
with `--backend fx --ring 64 --streaming-loops`. C1 14,188 B, D2 11,783 B.
Source SHA-256 `a28851234069685cf56b124e95f9760f66f8da063611eaa00820170fd52b7c95`,
event digest `c091a78bd3ead18fe76ad76cdc68c4c7d5670e87b55e3428bc24090023e074a7`.
The upstream compact trace ran 10,368 ticks with zero errors or underruns. Differences
across passes were delay fields and muted channel state. All five archived
`node tests/music_authoring/viewer/test_*.mjs` suites ran individually and passed.
Also verified transport on both payloads, decoded 552,960 and 348,160 samples with ffmpeg,
checked page navigation in jsdom and passed `make verify-generated`. Chrome and Firefox
aborted at launch. No live browser or physical listening claim. Approx. 20 min elapsed
including discussion and recovery, no batch gate. Preview 4.1 MiB, build 1.3 GiB,
53 GiB free after preview/apply cleanup of the trial build and removal of its scratch files.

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

## 2026-12-17 · Seven-regions roadmap orchestration (A3–A8, ed7.2, A5/A7 dependencies)

Base `8bd5ca3`, local main. Producer resumed `CreatureGathererFX-ed7.2` (in_progress): working tree
and Tools tree were clean; no uncommitted ed7.2 WIP or conflicting generated set; no duplicate live
worker found. Producer owns orchestration/closure; implementation via project DeepSeek roles.

Baseline/current state:
- `data/areas/` has only `shellstone-bay.toml`; A1+Shellstone (W2) and FF-4 sources 0/1 are landed.
- Tools validators reject species 32–63 (`areas.rs`, `rewards.rs`, `field_sources.rs`, `growth.rs`);
  shipping runtime caps remain 32 (ed7.3 owns runtime integration). ed7.1 proved 32/63 boundaries/art.
- Fresh `make ram` at `8bd5ca3` with `BUILD_DIR=build/qu9.18-lane` and
  `ARDUINO_DIRECTORIES_USER=$PWD/build/empty-sketchbook`: AUDIO=1 29,060 B flash / 1,817 B static
  (636 free); AUDIO=0 27,380 B / 1,693 B (2,316 free). The env override is required locally because
  `~/Documents/Arduino/libraries/Arduboy2` 6.0.0 shadows the platform library. Disk 54 GiB free.

Roadmap bead graph filed (full IDs):
- Region initial playable (<=31 rosters): A3 jp8.12.5/.6/.7 (W3-A/G/R); A4 jp8.12.8/.9/.10;
  A5 jp8.12.11/.12/.13; A6 jp8.12.14/.15/.16; A7 jp8.12.17/.18/.19; A8 jp8.12.20/.21/.22.
- Missing map prerequisites wired: FF-5 jp8.12.1.6 -> W7-G jp8.12.18; SS-3 jp8.12.3.6 and AR-3
  jp8.12.3.9 -> W5-G jp8.12.12. A5/A7 routes marked P2; A8 gated by human gate `jjzz` for owner
  theme/capstone/final-ending decision.
- ed7.2 children: ED7.2-CAP `ed7.2.1` (Tools cap lift, cg-tooling); WX-V `ed7.2.2` (acquisition
  coverage proof); WX2..WX8 `ed7.2.3`..`ed7.2.9` (per-area expansion rosters). Acquisition matrix:
  A2 40–44; A3 32,33,34,39; A4 35,36,37,38,60,61; A5 53–57; A6 48–52; A7 45,46,47,58,59,62;
  A8 59,62,63 — every species pinned to its area station-box offer with renewable lures; FF-8
  remains separate (`jp8.12.1.9` depends on ed7.2, so no reverse dependency).

Single lane: `BUILD_DIR=build/qu9.18-lane`. First dispatch: `cg-tooling` for ED7.2-CAP. Next
dispatches in order: W3-A (cg-world, after lane release), W3-G, W4-A/G, W5-A/G, W6-A/G, W7-A/G,
then SS-3/AR-3/FF-5 and W3–W7 R proofs; reviewer after each revision.
- ED7.2-CAP `CreatureGathererFX-ed7.2.1` (cg-tooling): APPROVED. Tools cap 0..=63 shared across areas/rewards/field_sources/growth with 21/22/64 negatives; cargo cgfx-core 631/0/1 ignored; CLI 0.3.0+gbd2ab8bf sha256 49e11a2a…; make gen/verify/test-beta-area 63/0/host 346/VM 932/pack-parity/manifest/generated-libs PASS; fxtest-compile-all 47 suites; ram AUDIO=0 27,380/1,693, AUDIO=1 29,060/1,817 (baseline match). Review `build/reports/roadmap/ed7.2.1/review` supplied inline APPROVED. Committed locally; closed.
- W3-A `CreatureGathererFX-jp8.12.5` (cg-world): APPROVED after repair re-review. A3 Huskfield 24x12 authored (82 walk/6 wild/76 safe; nine chunks), A2 boundary additive row10 x44..47; gated A2→A3, ungated return, no A4 exit. Host 53,912+346, VM 932, Tools 631, beta-area 65/65, encounter/generated-libs, pack-parity, profile checks; device repaired legacy suites journey 55/0, prod 33/0, reads 50/0, stack 5/0, beta_area 40/0, encounter 24/0, lure_station 140/0; compile-all 47; RAM delta 0 both profiles. Review APPROVED; repair diff test-only APPROVED. Committed locally; closed. Handoff: W3-G finalizes roster/station/plot/boss and updates generated fixture values.
- W3-G `CreatureGathererFX-jp8.12.6` (cg-world): APPROVED. Final A3 tables/rates, site2 four groups triples, plot2 item10, boss row26 species4 Lv12 flag_huskfield_complete, trainer_win 40/128 B (24/25 preserved); A1/A2 rows unchanged. All host/VM/profile/pack checks; device beta_area 40/0, two_area_prod 36/0, journey 55/0, encounter 24/0, lure_station 140/0, reads 50/0, stack 10/0 headroom 541; RAM delta 0. Committed locally; closed.
- W4-A `CreatureGathererFX-jp8.12.8` (cg-world): APPROVED. A4 Dewcap 24x12 (61 walk/8 wild/53 safe), pond blocked water, A3 additive boundary 3 cells (85/6/79), gated A3↔A4/ungated return, sealed A5; fixture site3/plot3 item2/row27; checks Tools631, beta-area67/67, host/VM/profiles/pack, device beta_area40, two_area_prod37, journey55, encounter24, lure_station140, scripts180, reads50, stack10 h541, compile-all; RAM delta0. Committed locally; closed.
- W4-G `CreatureGathererFX-jp8.12.9` (cg-world): APPROVED. Final A4 tables/rates (0/6/9:75,12/13:50), site3 four triples, plot3 item2, boss row27 species29 Lv14 flag_dewcap_complete, trainer_win 53/128 B; A1–A3 rows unchanged. Host/VM/profile/pack PASS; device beta_area40, two_area_prod39, journey55, encounter24, lure_station140, scripts180, reads50, stack10; RAM delta0. Committed locally; closed.
- W5-A `CreatureGathererFX-jp8.12.11` (cg-world): APPROVED after repair re-review. A5 Market City 24x12 87 walk/3 wild/84 safe; A4 additive 69/8/61; gated A4↔A5/ungated return, sealed A6; reserved shop (35,22)/(35,23) & arena (42,22)/(42,23) dry targets documented; trainer_win trainer28 branch sets flag_market_complete (66/128 B, 24–27 preserved), device GLOBAL_TRAINER_WIN proof; checks Tools631, beta-area69/69, host53909+346, VM981, device beta_area40, two_area_prod46, journey55, encounter24, lure_station140, scripts183, reads50, two_area_stack5, stack10 h540; RAM AUDIO0 27,392/1,694 AUDIO1 29,072/1,818 (+12/+1 vs W4); compile-all 47. Committed locally; closed.
- W5-G `CreatureGathererFX-jp8.12.12` (cg-world): APPROVED. Final A5 roster [9,10,11,13,24] Lv10–12 tables/rates (9:75, rest50), site4 mask15 four triples, plot4 item7, boss row28 zap Lv16 flag_market_complete; trainer_win 66/128 preserved; reserved shop/arena targets/no shop-arena scripts preserved. Host/VM/profile/pack PASS; device beta_area40, two_area_prod46, journey55, encounter24, lure_station140, scripts183, reads50, two_area_stack5, stack10; RAM delta0. Committed locally; closed.
- SS-3 `CreatureGathererFX-jp8.12.3.6` (cg-world): APPROVED. A5 shop0 8 pinned rows, face script (35,22) `shop 0` 58/128B 0 pages, approach script-free, arena unscripted; packed shops.txt/shop_data.hpp; host tests; new prod-profile test_market_shop 12/0 (21,994B/7,702 free; 290B test-RAM) proves packed rows/open/scroll/buy/refusal/exit/save-reload; existing test_shop 52/0 & test_stack_shop 1/0 headroom 886 pass; host/VM/profile/gen PASS; RAM delta0. Committed locally; closed.
- AR-1b `CreatureGathererFX-jp8.12.3.10` (cg-tooling): APPROVED. Arena flags fixed after reserved base bits 0–11 (start at 12); later area flags 9–11 don't move them; bit-array sizing/validation aligned; no-arena outputs byte-identical except tool stamp; cargo 636/0/1ignored; CLI g65d5e80c sha ab5848fb…; FX verify/manifest/generated-libs62/pack-parity/beta-area69/profile/VM981/host346 PASS; compile-all48; RAM unchanged 27,392/1,694 & 29,072/1,818. Committed locally (Tools + FX stamp); closed.
- AR-3 `CreatureGathererFX-jp8.12.3.9` (cg-world): APPROVED. A5 arena rows id0/1/2 trainers26/27/28 rewards20/30/60 flags flag_arena_market_0..2 at bits12/13/14 (holes9..11), face script (42,22) 45/128B 0 pages sequential-first-unbeaten/rematch; approach script-free; arenaBouts count3 exact; check-world-script-profile sparse-flag fix + tests; new prod-profile test_market_arena 19/0 (22,556B/7,140 free; 286B test-RAM) proves packed rows/entry/refusals/sequential/rewards+clamp/rematch/save/defeat; existing test_arena97, test_stack_arena1 headroom900, market_shop12; host/VM/profiles/gen/test-contracts PASS; compile-all49; RAM delta0. Committed locally; closed.
- W6-A `CreatureGathererFX-jp8.12.14` (cg-world): APPROVED. A6 Crystal Cavern 24x12 (90 safe cells, nine chunks), dry-only wild patch, blocked water pool, A5 additive connector cells/no walkable pair, gated A5→A6/ungated return, sealed A7; fixture site5/plot5/row29; trainer_win trainer29 branch 78/128 B preserving24–28; flag_crystal_complete=9 holes filled, arena bits12–14 unchanged; 13 device suites pass incl market_shop/arena/arena; host beta-area 71/71, VM991, profiles/gen; margins near limit disclosed; RAM delta0. Committed locally; closed.
- W6-G `CreatureGathererFX-jp8.12.15` (cg-world): APPROVED. Final A6 roster [9,10,14,15] Lv12–14 tables/rates 9:75, 10/14/15:50, site5 four triples, plot5 item11, boss row29 skull Lv18 flag_crystal_complete; trainer_win preserved 24–29 79/128B; A1–A5 rows unchanged; host beta-area71/VM991/host346/profiles/gen PASS; 13 device suites pass; margins two_area_prod 324 free, scripts 306 free; RAM delta0. Committed locally; closed.
- W7-A `CreatureGathererFX-jp8.12.17` (cg-world): APPROVED. A7 Fossil Grotto 24x12 (176 walk/3 wild/173 safe, 32 blocked water, nine chunks), four-tile ammonite, dry-only wild patch, sealed A8; additive A6 boundary 2 cells (95/3/92) no walkable pair; reserved FF-5 targets (62,37)/(62,38) and (56,39)/(56,40) documented; trainer_win trainer30 branch 92/128 B preserving24–29; flag_fossil_complete=10 bit11 hole, arena12–14 fixed; fixture site6/plot6/row30; 13 device suites pass, margins two_area_prod 458 free/scripts334 free; RAM delta0. Committed locally; closed.
- W7-G `CreatureGathererFX-jp8.12.18` (cg-world): APPROVED. Final A7 roster [9,14,15,3] Lv14–16 tables/rates (9:75,3:75,14/15:50), site6 four triples, plot6 item5, boss row30 shattercrab Lv20 flag_fossil_complete; trainer_win 92/128 B 24–30 preserved; reserved FF-5 targets untouched/no A8; A1–A6 rows unchanged; host beta-area73/VM1002/profiles/gen/pack PASS; 13 device suites pass; margins 458/334; RAM delta0. Committed locally; closed.
- FF-5 `CreatureGathererFX-jp8.12.1.6` (cg-world): APPROVED. A7 field sources 2 fish/3 fossil lv14–16 appended after sources0/1; exact rows/defs; face scripts field2 at (62,37) chunk295 34/128B and field3 at (56,39) chunks294/295/327 96/34/7B zero pages, dry approaches script-free, lake/ammonite preserved; fieldSources count4/header/fixture; cart +256B, data +56B; host beta-area73/Tools/VM1002/host346/profiles/gen PASS; device field_source147, beta_area40, two_area_prod45, scripts189, market_shop12, market_arena19, stack10; compile-all PASS; RAM delta0 stack field/fish286, test_stack540. Committed locally; closed.
- FF-6 `CreatureGathererFX-jp8.12.1.7` (cg-tooling): APPROVED. world-script-profile-check validates compiled Field operands against actual packed count4 with negatives; Tools area validation checks field face/stand handler known source/compiled record/safe dry reachable under flags with positive/walled/wild negatives; test-beta-area adds all-four field faces permanent packed reachability test; world validate ok 0 diagnostics; gen deterministic, first-beta bytes equal pre-FF-5 9fc05ab, cart831,744 sha c0031a33, data798,745 +56B, packer margin15,945,472B, no staging; host beta-area74/VM1002/Tools cargo/profiles PASS; device field_source147, beta_area40, two_area_prod45, scripts189; RAM delta0. Committed locally (Tools + FX); closed.
- FF-7 `CreatureGathererFX-jp8.12.1.8` (cg-world): APPROVED. Host FieldSourceSuite adds explicit reload persistence (fossil+fish/consumed+kept lures/location/no page), box exchange regression after field, gather lure-zone preservation. New prod-profile test_field_prod 13/0 over real packed sources0..3/authored faces (25,10)/(34,18)/(62,38)/(56,40), fish tiers/missing/exact consume+refund, fossil store, level clamps, full/journal SAVE/retry, reload; RNG validated via row membership/levels. No runtime/content changes. Host346/VM1002/profiles/beta-area74/contracts PASS; fxtest-spike field147+stack10/arena1/shop1; device field_source147, field_prod13, two_area_prod45, market_shop12, market_arena19, stack10; compile-all50; RAM delta0; margins field_prod 8344 free, field_source1850, near-limit 458/334. Committed locally; closed.

### 2026-12-18 settled batch final gate
- `make final-gate ARDENS="$ARDENS"` with env `PATH` Tools, `ARDUINO_DIRECTORIES_USER=$PWD/build/empty-sketchbook`, `BUILD_DIR=build/qu9.18-lane`, `FINAL_GATE_LOG_DIR=build/reports/roadmap/final-gate`: **PASS**, run `20261218T131700Z-80626`; 47/47 default silent device suites + host/VM/profile/generated checks; check 109 s, ram 0 s; shipping AUDIO=0 27,392 B flash / 1,694 B static (866 full-RAM free); paired AUDIO=1 evidence 29,072 B / 1,818 B (624 flash free); cart `dist/fxdata.bin` sha256 `c0031a33…7927d` 831,744 B. Disk 52 GiB free; lane 153 MiB; reports 4.5 MiB; no `cgfx-pack.*` staging.
- Commits this wave (local main, no push): Tools `65d5e80`, `6dd40de`, `e22b39f`; FX `d500db4`, `ba15e88`, `e0e9927`, `4de6a3f`, `15ecbb1`, `3fd3781`, `d0718bf`, `a779a6c`, `6dd…`? (see git log); `1e8d378` head after FF-7. Reviewed/approved completed IDs: `ed7.2.1`, `jp8.12.5/.6`, `jp8.12.8/.9`, `jp8.12.11/.12`, `jp8.12.14/.15`, `jp8.12.17/.18`, `jp8.12.3.6`, `jp8.12.3.9`, `jp8.12.3.10`, `jp8.12.1.6/.7/.8`.
- Remaining open: W3-R/W4-R/W5-R/W6-R/W7-R permanent journey proofs (`jp8.12.7/.10/.13/.16/.19`); A8 W-A/G/R (`jp8.12.20/.21/.22`) blocked by human gate `CreatureGathererFX-jjzz`; ed7.2 expansion roster children WX2–WX8 (`ed7.2.3`–`.9`) and WX-V (`ed7.2.2`) — expansion roster activation needs ed7.3 runtime species support (shipping caps still 32; only demo define 64) and A8 owner decision for species 63; ed7.3 runtime integration blocked by ed7.2; FF-8 `jp8.12.1.9` blocked by ed7.2; all remaining user/human gates and untracked other-session files (`examples/`, `tools/preview-combat.mjs`) untouched.

## 2026-12-19 · Open Bay native validation + W2–W7 journey/roster acceptance wave

Base `412ac78` → local main `0705132` (no push). Tools HEAD `e22b39f` unchanged (dirty sibling preserved; no commits/staging per Tools policy).

Completed + committed (scoped FX files, bead ID in message; fresh `cg-reviewer` APPROVED each):
- `jp8.12.24.3` `14e34ed` — Rust native Open Bay content validation; Tools new `crates/core/src/world/content.rs`, `tests/open_bay_content.rs`, modified `world/{mod,snapshot,validate}.rs` (dirty Tools work preserved); FX root `open-bay-contracts.json`. Cargo core 646/0/1 ignored; world validate ok; negative fixtures retained under `build/reports/open-bay-native/24.3/`.
- `jp8.12.24.4` `a06266e` — 20 `tst/` files refreshed/added: Open Bay packed roster/poses/station/field coverage + warp VM gate/trainer negatives; host 346/0, VM 1104/0, generated-libs 71/0 (+7 invariants), 47/47 Ardens default; shipping untouched.
- `jp8.12.24.5` `855a4a4` — Node removed from `gen`/`test-open-bay`/alias; native gen + world validate; docs/spec + make contracts + generated_libs scope/picker/boot checks; Node-absent PATH success 11.9s/139MB and failure path 0.36s/30MB bounded; optional `lure-world-preview`.
- `jp8.12.24` closed parent (children .1–.5 done; final gate PASS run `20261219T151553Z-28108`).
- `ed7.2.3` closed (Shellstone [40–44] verified; APPROVED).
- W3-R `jp8.12.7` `0d67e71` (Huskfield prod journey 38/0; stack 540B; 1100B free flash) + `ed7.2.4` closed.
- W4-R `jp8.12.10` `c5d1fca` (Dewcap prod journey 30/0 + map fix `(73,29)/(73,30)` solid→safe floor connecting station/ferry pocket; 2072B free flash) + `ed7.2.5` closed.
- W5-R `jp8.12.13` `4bf7f39` (Market prod journey 29/0 incl shop/arena interiors, Gale, Moss gate, station4 recruit 54) + `ed7.2.6` closed.
- W6-R `jp8.12.16` `7f7bb8e` (Crystal prod journey 20/0) + `ed7.2.7` `be54b40` (test-only repair proving all site-5 groups choose/store 48–52; field_prod 26/0; stack 540B) closed.
- W7-R `jp8.12.19` `0705132` (Fossil prod journey 24/0; field_prod 36/0 proving site-6 choose/store 45/46/47/58/59/62/63; stack 540B; 1072B free flash).

Settled gates on FX: `20261219T160645Z-2373` (48 suites, check 125s), `20261219T173317Z-88437` (50 suites, 144s), **`20261219T210026Z-2727` PASS on HEAD `0705132`** (52 suites, check 133s, ram 0s); shipping AUDIO=0 27,362 B flash / 1,694 B static / 866 B free; AUDIO=1 fresh 29,034 / 1,818 / 742 free; cart `2b128ebd…` 842,240 B (map `545e1f2d…`, raw_map `f5872673…`). Disk 39 GiB free; `build` 1.6G; lane `build/qu9.18-lane` 160M; reports `open-bay-native` 36M/`roadmap` 5.9M; Tools target 5.8G.

RESOLVED/CLOSED: `ed7.2.8` owner resolved `CreatureGathererFX-sznj` approving retention of the current 1vz6/a2e286e 64-species Fossil Grotto field rows/scripts (exact FF-5 row restoration requirement superseded). Content revision `0231248` (gameplay/tests `0705132`; only `output.md` differs; A7 `data/areas/fossil-grotto.toml` diff vs `a2e286e` empty) verified with `world validate: ok` 64/64 renewable including 1,2,5,8,30; fresh `cg-reviewer` APPROVED amended contract; `test_fossil_journey` 24/0 + `test_field_prod` 36/0 (site-6 choose/store 45/46/47/58/59/62/63), host 53,970/0 + world 346/0, VM 1,104/0, profiles and RAM unchanged, final gate `20261219T210026Z-2727` PASS. Evidence: `build/reports/roadmap/ed7.2.8-verify-20261219/current-evidence.txt` and logs; historical conflict logs retained under `build/reports/roadmap/ed7.2.8-repair/`; no source changes required.

Uncommitted preserved: FX pre-existing `.beads/interactions.jsonl`, `.beads/hooks/*`, docs/archive/**, docs/assets/overworld-fresh/starter-area/**, examples/music_authoring/**, tools/preview-combat.mjs, `.beads.gate.lock`; Tools 14 tracked dirty paths (pre-existing 13 + world/mod.rs) + new content.rs/open_bay_content.rs, no Tools commit; CLI rebuilt `0.3.0+ge22b39fe` sha256 `0f160957114bfc329cfba230376772adaee51ccb4220fdaaaa9beddd0346a5a6` (retained copy `build/reports/open-bay-native/24.3/cgfx-tools`). Not done by direction: A8/jjzz/ed7.2.9/aggregate ed7.2/ed7.2.2, soundtrack, FF-8, other roadmap.
