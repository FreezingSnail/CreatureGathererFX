# CreatureGathererFX session reports

[Earlier session reports](docs/reports-archive/2026-12-23-before-lure-integration.md)

## 2026-12-23 · CreatureGathererFX-o7rc · Collectible lures

Based on b0f74a5 with sibling CreatureGathererTools 093dcff and 67b4c60.
Astra and Luna covered the compiler, routes, UI, save behavior and test review.
I integrated the book, compiled the notes, reduced flash use and ran the shared
build. Four GATHER objects retain their quality stacks for fishing. Eleven
DRAW exchanges supply ten more objects. The same packed pages feed the
offline guide and game. Use a fresh save to start with complete history.

From CreatureGathererTools, ran `cargo build --offline -p cgfx-core --bin cgfx-tools`
and `cargo test --offline -p cgfx-core --quiet -- --test-threads=1` (395 unit
tests and enabled integration suites passed). In the game root with the sibling
target/debug on PATH, `make doctor` reported READY, `make test-spec` and both
`node tools/balance/build-lure-{book,atlas}.mjs --check` commands passed.
The 22 Node suites passed 117 tests, including all 38 visits and 74 sources.
The local jsdom smoke checked keys, clicks, discovery locks and multiple sources.
No physical hardware run.

Earlier builds exposed missing save symbols, stale pack fixtures and flash
overruns up to 128 bytes. Fixed the test links and fixtures, moved static
menu frames and labels to FX and rechecked them in Ardens. The first device
run found stale name, read count, roster and save assumptions. Gate
20261224T002805Z-26011 failed after 150s on the old field roster helper.
Removed it and pinned all displayed Crystal and Grotto triples independently.

`make final-gate ARDENS="$ARDENS"` passed, run 20261224T003116Z-48683
(166s check + 1s RAM). `make suite-report` gave 54/54 in Ardens including
171 chain, 10 book and 36 production field checks. Flash 28940 → 29402 of
29696 bytes. Static RAM 1897 → 1888 with 672 bytes remaining.
`make playtest-saves` verified 16/16. `./playtest.command launch starter_gather --dry-run`
passed. The local smoke scripts and control/final ELFs are under
`build/studies/lure-ship`. Gate logs remain in `build/final-gate`.

`make fxtest-compile-all` compiled 56 silent sketches in 73s. Previewed
`make clean-build-artifacts` and applied with CLEAN_APPLY=1 (116 files,
about 3 MB). No pack stages remained. Shared build 2 GiB, 55 GiB free.
About 32 minutes overall including concurrent worker time in the first
25 minutes, both gate runs and the final compile check.

## 2026-12-23 · CreatureGathererFX-p0p2 · Captains, collection and pacing

Based on 4739b6f. Compiler 4b582ea adds the field previews and release
screen. Rebuilt the sibling cgfx-tools with `cargo build --offline -p
cgfx-core --bin cgfx-tools` on PATH and ran `cargo test --offline -p
cgfx-core --quiet -- --test-threads=1` (395 unit tests and enabled
integration suites passed). Astra and Luna covered collection effort,
captain teams, campaign simulations and fixture updates. Main integration
covered confirmations, guide and sign dialogue, compiler and build lane.

`make test-open-bay` validated the packed world. `make test` passed
30151 + 346 assertions and `make testvm` passed 1483. The host binary also
passed 30 consecutive runs. `node --test` passed 128 checks in the 23
campaign, roster, collection, battle screen, spec and routing suites.
See docs/collection-effort.md and docs/reports-archive/2026-12-23-trio-pacing.md
for exact study commands. No observed player or physical hardware test.

First generation found an obsolete trainer persona key. Updated Trail to
match the roster. The field test exceeded flash by 366 bytes, so it now uses
journey line diagnostics. The first gate found a one-round defeat assumption
when the captain could switch. Isolated the attack and allowed a queued
switch to resolve. The next found stale VM dialogue indices. Updated those
and checked the guide's postgame response. The third reached device tests
and found legacy single captains and Market reminder length. A single
Market page restored the three affected route tests (24, 32, 45 passes).

The other four focused suites passed 39, 64, 40 and 104 checks, including
the Trail trio and the two late teams. `make final-gate ARDENS="$ARDENS"`
passed on 20261224T020937Z-60376 (177s). `make suite-report` gave 54/54.
Shipping flash 29402 → 29518 of 29696 bytes, 178 free. Static RAM 1888 →
1892, 668 free. `make doctor` reported READY. `make playtest-saves` verified
16/16 checkpoints and `./playtest.command launch starter_gather --dry-run`
passed. `make test-spec` and the lure atlas and book --check commands passed.

`make fxtest-compile-all` passed for 56 sketches in 81s. About 23 minutes
overall, with parallel worker tasks over the first 18 minutes. Retained
reports, patch, screen samples and control/final ELFs in build/studies/trios.
Shared build 2 GiB, 55 GiB free. No pack stages remained. Previewed
`make clean-build-artifacts` and applied with CLEAN_APPLY=1, 116 files
and 3 MB of compiler intermediates.

## 2026-12-23 · CreatureGathererFX-aoft · Playtest selector

Refreshed the seven regional parties and their lure inventory, unlocked all
14 designs in Postgame East and appended fishing, fossil and release saves.
Astra and Luna prepared the picker tests and new fixtures in the first
three minutes. Verification initially caught the wrong high-species
ownership mask and a party-only record check. Fixed both and verified
the storage-only duplicate through the raw snapshot and boot checks.

`make playtest-saves test-playtest-saves test-playtest-picker` verified
19/19, deterministic generation and isolated launch tests. `make test-contracts`
passed. Preflight rejected the previous HEX during regeneration. After
rebuild all 19 IDs passed `./playtest.command launch <id> --dry-run`,
as did numeric selections 17–19 in `./playtest.sh --dry-run`. No interactive
emulator session or physical hardware validation.

`make final-gate ARDENS="$ARDENS"` passed in 171 seconds, run
20261224T023406Z-59204, 54/54 via `make suite-report`. About seven minutes
overall. Shared build 2.1 GiB, 55 GiB free. Retained logs and patch in
build/studies/selector. Previewed and cleaned 116 compiler cache files
(3 MB) with `make clean-build-artifacts` then CLEAN_APPLY=1.

### CreatureGathererFX-sjyu — selector lesson state
Later saves now remember the combat lesson. All 19 raw seeds checked independently, with the first two retaining the lesson. Fishing and fossil costs deferred to 8ygq. Ran make playtest-saves test-playtest-saves test-playtest-picker and make final-gate with Ardens (20261224T024809Z-19220, 185s, 54/54, 29518 flash, 668 SRAM free), make suite-report and previewed then applied cleanup of 116 compiler artifacts. About 4m elapsed including worker review and integration. 55 GiB free. Evidence in build/studies/lesson.

### CreatureGathererFX-5mxw — battle entry and response
Astra shortened conceal to two ticks and adapted journey probes. Luna worked on the map, coverage and flash review. I wrote the final individual challenges and expanded replies, added deferred trainer entry and the 16-frame alternating wipe, and updated both path validators. Use CreatureGathererTools 653edc3 or later. The Tools tracker required a shared migration decision so the FX ticket covers both changes. About 15m elapsed including overlapping worker work, builds and 177s final gate. Kept BattleScene::draw out of line to fit the flash reserve.

Passed offline cgfx-core tests (single thread), make gen test testvm test-world-script-profile, 130 JS tests, extracted wipe ASan check, make fxtest-compile-all (56), make final-gate with Ardens 20261224T030212Z-86821 and make suite-report (54/54). Rebuilt selector saves and passed all 22 preflights. Shipping flash 29518 → 29542, 154 free. Static SRAM 1892 → 1894, 666 free. Evidence and ELFs in build/studies/battle-entry. Previewed and applied cleanup for 116 disposable files, build 2.1 GiB with 54 GiB disk free. Physical feel remains to playtest.

### CreatureGathererFX-2xhm — illustrated world bag
World BAG now has three rows, browseable black-and-white zoom cards and non-spending inspection. Art and notes are generated by CreatureGathererTools 3db92d7 from the numbered PNGs, data/text/consumable-flavor.md, data/text/lure-flavor.md and existing item tables. Rebuild with the sibling project's target/debug ahead of the installed CLI on PATH. The compact battle, treasure and shop labels stay in place.

Astra adapted host and device probes, Luna worked on cart generation and read-only review, and I integrated the firmware, supplier icons, packing and visual checks. About 12m elapsed including parallel worker work and the serialized build lane. Initial prototypes left 44/70 B free. Caching packed item indices and iterating the healing mask once restored 154 B free (29542 flash, 1894 static SRAM, 666 free, unchanged). FX artwork adds 47104 bytes.

Passed offline cgfx-core tests (662), make gen test, item and world bag Ardens probes, make fxtest-compile-all (56), 140 Node checks and make final-gate with Ardens 20261224T040036Z-84181 (174s, suite-report 54/54). Rebuilt 19 selector seeds with 22 successful launch preflights. Previewed then removed 116 disposable compiler files. Build 2.1 GiB, 54 GiB disk free. Evidence, packed artwork preview with example counts, patches and ELFs under build/studies/bag-art. Physical playtest pending.

### CreatureGathererFX-w8k0 — party, field notes and town storage

The root now opens Party, Bag, Compendium and Save with a checkpoint prompt. Seven signed houses open storage at a blocked door, with the live three-slot party view reused for swaps. The Compendium has independent creature and lure cursors, permanent discovery, numbered references and four packed detail pages per entry. Notes come from data/text. See docs/campaign-playtest.md for door coordinates. Tools commits 6732113 and 5c2b015 generate the new cart and enforce the pinned door property. Rebuild the sibling CLI before generating.

Workers handled native artwork packing, notes, map placement, host tests, validation and review. I integrated firmware and device tests. Review caught the Save confirmation and journey inputs. The old opt-in clearing test now checks its archived terrain and masked fixtures independently of the mainland map. Firmware shows FOUND in the journal and quantities in Bag. Party portraits return to the list for member selection. Houses use an existing sign. No hardware run.

Passed 665 offline core Rust tests, 310 Node tests, 29,879 host and 346 world checks. Final gate 20261224T043037Z-24718 passed 54 Ardens suites (149s check, 1s RAM), including six regional save journeys. All 56 standard device builds passed. Regenerated 19 checkpoints and verified 22 selector dry runs. Program flash 29,542 → 29,532 bytes, 164 free. Static SRAM 1,894 → 1,905 bytes, 655 free and menu stack headroom 433. FX data 1,374,001 → 2,095,927 bytes. build/studies/menu-rest retains control and final ELFs, logs, patches and packed preview with example overlays. Build 2.1 GiB and scratch about 1 MiB before cleanup, 54 GiB free. Previewed and removed 116 disposable build artifacts.

### CreatureGathererFX-biug.1 — trainer limits and lowering spike

Measured complete limits at FX 82e8628 with local Tools CLI 0.3.0+g5c2b0154 (installed CLI mismatched, not used). Control `make ram`: 29,532/29,696 program flash (164 free), 1,905 B static SRAM, FX data 2,095,927 B (sha256 c419658c…fae); stack menu/growth headroom 433, base 362, arena 742. Traced 121 opponent rows (97 world rows 24–120; live non-world rows 0,1,19–23 by triple joins; 2–18 dead), save defeat bits (97+7 rematches=104/128, 128 chest base, 255 sentinel), fixed XP flag masks (bits 4–10 pin BattleFlow), text bank 238/256 pages (18 remain), trainer_win global 93/128, max local 97/128, queue depth 6. `test_market_arena` passed 19/19 proving arena wins leave captain flags clear.

Worst captain (Shellstone) prototype: current VM encodes 133 B > 128 slot and global 135 > 128; selected Lowering B (`IfAllCaptains` + `IfDefeated`) fits slot/global/pilot-text but adds +68 B flash -> 29,600 B, 96 free below ~150 reserve. Hand-encoded opcode truth tables only; candidate stack not device-exercised; all-seven rematches need cleared-text revisit reuse. Blocking flash reclaim filed as CreatureGathererFX-biug.12 (blocks biug.4, reclaim ≥54 B). Review: APPROVED (non-blocking note: biug.4 must re-derive exact encoder byte/page costs). No tracked FX/Tools changes; study 2.6 MiB under `build/studies/trainer-biug/1/`. Build 2.1 GiB, 54 GiB free.

### CreatureGathererFX-biug.12 — reclaim shipping flash before trainer guards

Reclaimed 124 B shipping program flash at FX 82e8628 with reclaim-only `-fno-gcse` in `AVR_SHIPPING_CPP_FLAGS` (link `-fno-gcse` retained for matched device links; Mini inherits shipping C++ compile flags, keeps baseline link flags). Control (saved first): 29,532/29,696 B program (164 free), 1,905 B static SRAM, FX data sha256 c419658c…fae. Candidate whole-image `make ram`: 29,408/29,696 B (288 free), SRAM unchanged, ELF sha256 4ff6e859…ae88. With measured biug.4 guards (+68 B) estimated free ~220 B >= 150 B reserve. `make test` 1483 passed, `make testvm` passed, `make test-contracts` PASS, Mini 27,916 B; `test_stack` 10/10 (433/362, arena 742, shop 762); prod-profile device suites recompiled with captured `-fno-gcse` argv: test_two_area_stack 5/5, test_market_arena 19/19, test_field_prod 37/37. Proof limit: prod-profile suites use shipping TU set + candidate flags, not exact shipping sketch. Review: APPROVED after repairing stale contract log, compile-flag proof and Makefile comment. Changes: Makefile, tools/tests/make-contract-test.sh; evidence `build/studies/trainer-biug/12/`. Cleanup applied (116 candidates, ~3 MB); build 2.1 GiB, 51 GiB free. Wall time ~4 min + repair ~2 min.

### CreatureGathererFX-biug.2 — native trainer schema and shared resolver (Tools)

Added `GameMap.trainers[]` and keyed `team_library` plus shared typed normalizer/resolver/validator in CreatureGathererTools `crates/core/src/trainers.rs` (nested stage/guard/battle/win/team model, deterministic sorted-key dense row allocation <128, row↔key map, fixed shipping flag table beta0..started3/captains4..10/arena12..14/objectives20/21 matching `flags.hpp` + BattleFlow XP masks, first-match selection, `all_captains_cleared`, diagnostics for dangling/collision/contradictory/unreachable/self-locked/missing fallback/excess rows/slots/levels/custom/persona, crop/resize remap, production dangling-flag wiring at builder/world/IPC, TS mirror/types/undo/crop). Tools edits uncommitted per policy; no production content/CSV/FX sources touched. Review required repairs then APPROVED: flag table corrected from off-by-one `flag_door` position to concrete shipping bits with BattleFlow mask tests; normalization preserves duplicate flags for validation; builder/world/IPC known-flag context wired (builder creature roster handoff .3/.4). Logs: core+wfc 411 lib tests + integration pass, UI 235 tests pass + build, `cgfx-app` 41 pass/1 pre-existing stale wording failure recorded for .11. Evidence `build/studies/trainer-biug/2/` with diff.patch.

### CreatureGathererFX-biug.5 — Map trainer overlay and directory (Tools UI)

Added Trainers palette mode/panel in Tools UI: searchable directory + inspector reading live draft map (text/role/species/party-size/level filters; captain star/gold vs normal marker; stages/guards, 3-slot previews with Natural/custom and persona/rate, two-line dialogue pages, outcomes, diagnostics, size summary). Existing canvas pan/zoom pins use `tileToPixel` transform; pin/list/inspector selection synchronized; jump-to-tile centers via existing SET_OFFSET; unsaved UPDATE_MAP/SET_MAP/UNDO refresh live. Read-only display (editing .6/.7). Review repaired default-pan/select pin-click routing (non-drag click selects, drag pans) with integration tests then APPROVED. Region filter explicitly unavailable (no region/area field in schema, not invented); desktop smoke with real imported locations deferred to .8 cutover. Evidence: UI tests 28 files/261 pass, build exit 0; logs/report `build/studies/trainer-biug/5/`. Tools edits uncommitted.

### CreatureGathererFX-biug.3 — keyed opponent/team registry (Tools core)

Added `crates/core/src/opponents.rs` shared keyed registry: world `(trainer_key, stage_key)` dense rows + keyed `team_library` (no coords/row); Natural resolves species defaults + learn rows ≤ level in contract order with cap-4 lowest-bit drop and per-row provenance matching game fold; Custom replaces whole mask (nonempty 5-type subset) with natural/retype/badge provenance; persona/rate bound by battle key (never inferred; team reuse independent); deterministic catalog JSON export with provenance. Keyed bindings added to battle_presets (`trainer_key`), arena_demo (`opponent_key`), duel (`battle_key`, retypes/override rejection), arena_bouts (`trainer_key`); pre-cutover legacy triple adapters remain documented for .8 removal (no fallback mixing). Review APPROVED; tracked .3 files: opponents.rs (new), battle_presets.rs, arena_demo.rs, duel.rs, arena_bouts.rs, lib.rs, trainers.rs visibility, tests/arena_demo.rs. Tools uncommitted. Logs: core+wfc all 44 suites pass incl 10 new opponents tests; workspace only pre-existing cgfx-app station wording failure. Evidence `build/studies/trainer-biug/3/`. Gap tracked: runtime setup/switching attack proof belongs with integration/FX battle suite.

### CreatureGathererFX-biug.6 — trainer placement, teams, moves and personas (Tools UI)

Added trainer editing in Tools UI: `trainerEdit.ts` pure ops + `TrainerPanel` controls for create, rename, move, duplicate, delete with reference checks/dangling acknowledgement, explicit replacement tile for baked anchors (no auto-supplied ghost), occupied/OOB/void destination rejection, same-position no-op rejection, atomic undo of tiles+trainers+team_library+NPCs/scripts; slot add/remove 1-3 (captains exactly 3), level bounds, Natural/Custom whole-mask toggles, persona/rate; duplicate gets independent key, strips copied win/progression writes and prompts rebind (blocks shared-progression writes); publication blockers gate Compile while draft Save allowed; failed-save draft preserved. Thin `trainer_slot_preview` IPC in src-tauri delegates to .3 `opponents::resolve_slot` + project growth (fixture test natural@5 water+earth, custom fire whole-mask+early badge, unknown creature error). Review required baked-tile replacement and void-destination fixes then APPROVED. Evidence: 29 files/296 UI tests pass + build exit 0; `cgfx-app` compiles, 42 pass/1 known pre-existing station wording failure. Logs/report `build/studies/trainer-biug/6/`. Limits: no live Tauri desktop smoke; stage editing .7; content cutover .8. Tools uncommitted.

### CreatureGathererFX-biug.4 — conditional trainer interactions and victory effects

Lowering B landed across Tools compiler and FX firmware: new EventOpcode/EventPredicate guards IfAllCaptains (shipping captain bits 4..10 = byte0 0xF0 + byte1 0x07) and IfDefeated(row) (progressBit, row<128 bound); Tools lowers ordered stages into synthetic face records (defeated revisit/stop, guarded before+Train, cleared/locked/fallback/rematch) and merges trainer_win branches with unrelated effects; fixed flag allocator pins shipping bits (captains4..10, arena12..14 any subset/order with collision checks, objectives20/21, new flags 22..47); area validation checks boss victory-flag producers; overflow errors carry trainer/stage/(x,y) locations. FX World pendingTrainer sentinel fixed 0→0xFE/0xFF so row-0 greeting faces start battle; trainer-only maps routed to event lowering; ScriptVM guards implemented; generated opcodes.hpp via make gen only (fxdata sha unchanged c419658c…fae). Tests: Tools cargo core/wfc pass + trainers-only builder test; FX host 346, VM 1520, profile validations; device suites test_trainerlowering 9/9, new test_trainerrow0 16/16 (row0 battle start + real SaveController save/RAM wipe/load reload + revisit no Train), test_market_arena 19/19; fxtest-compile-all 58 suites green. Fresh sound-on shipping: control2 29,480 B/1,905 SRAM → candidate2 29,486 B (+6), 1,904 SRAM, 210 B free (>=150 reserve); painted stack mode 478, save 354, station 392 incl new IfDefeated→progressBit segment, growth/menu 425, arena 742, shop 762. Review required 6 repairs then APPROVED (non-blocking note: row0 test record length constant 5 vs 7 bytes; test passes). FX files changed: World.cpp, ScriptVM.cpp, opcodes.hpp, check-world-script-profile.cpp/test, stack_test.hpp, script_tests, new trainerlowering/trainerrow0 device suites. Tools uncommitted. Evidence `build/studies/trainer-biug/4/`; build 2.2 GiB, 50 GiB free.

### CreatureGathererFX-biug.7 — Map stage, dialogue and progression editing (Tools UI)

Added trainer stage editing in Tools UI: reorder/add/remove/rename stages, guard set/unset, say/before/revisit/win say, win flag effects, role/priority; simulated saved-state flags (seven captains, bell, shellstone, presets, per-stage defeated); actual two-line pages from backend `trainer_stage_preview` (core paging/selection/lowering), per-field diagnostics using backend production-context validator with local fallback, size indicators (face record <=128 B, win bytes, rows/128, selected trainer pages/256), lowering errors banner, stale-async response dropping, round-trip preserving unrelated scripts/NPCs/tiles/team_library, incomplete drafts allowed while compile gate blocks invalid publication; generated scripts stay read-only. Thin `trainer_stage_preview` IPC projects existing .4/.2 core APIs (no TS truth-table mirror). Review required backend pagesSay precedence/selectedStage-null and backend diagnostics wiring then APPROVED. Evidence: 30 files/323 UI tests pass, build exit0; cargo-app 43 pass/1 known pre-existing station wording failure (pre-.8 run). Logs/report `build/studies/trainer-biug/7/`. Limits: no live Tauri GUI smoke; lowering errors display-only but backend compile rejects; tools uncommitted.

### CreatureGathererFX-biug.8 — world content cutover and CSV removal

Converted FX content once with breaking cutover: `maps/world_map.json` now holds 97 trainers (captains trail/shellstone/huskfield/dewcap/market/crystal/grotto rows dense sorted-key; 90 normal) and keyed 7-entry `team_library`; removed 97 authored `train` face scripts and trainer_win global; deleted `data/opponents.csv`; rebound duel/arena-demo/battle-presets/area TOMLs (Market bouts, trainer_row pins) to explicit keys; bumped SAVE_VERSION 7→8; regenerated generated sources/fixtures/saves. Tools core cutover: removed CSV loader/`--opponents-csv`/`registry_from_legacy_seeds`/triple-species branches/numeric arena adapter; one registry from GameMap trainers+team_library feeds pack/world/presets/demo/duel/arena/snapshot/Tauri; desktop beta mapping accepts trainer anchors; deleted Tools testdata/opponents.csv; JS/research joins moved to resolved catalog. Baseline evidence: 97 world + 7 library compare checks=1202, diffs=0 (teams, coords, kits/levels, persona/rate, guarded/plain dialogue, ordinary/captain revisit, win effects, packed rows 0-103, persona/rate arrays 0-103); pre-cutover non-world snapshot from HEAD CSV/TOMLs; conversion script reproducible. Final verification: Tools core+wfc 716/0, cgfx-app 43 pass/1 known pre-existing station-wording failure (workspace flake passed standalone); FX make gen clean, verify-generated/manifest/open-bay/generated-libs PASS; make test 29878/0 (+world 346/0), testvm 1520/0, node 310/310; playtest-saves 19/19, saves/picker tests PASS, selector dry-run 19/19; fxtest-compile-all 58; final device batches green incl market_arena 19/19, seven journeys, arenademo 15, battle_presets 106, save 526, save_flags 66, scripts 36, trainerlowering 9, trainerrow0 16, test_stack 10 (headroom 354), audio 347; shipping ram 29,486/29,696 (210 free), 1,904 SRAM. Review required baseline/compare repairs (non-world snapshot, ordinary revisit, persona array regex/assertions) then APPROVED. Tools uncommitted; docs cleanup (docs/authoring.md, README, beta-area comment) deferred .11. Evidence `build/studies/trainer-biug/8/`.

### CreatureGathererFX-biug.9 — Shellstone rematch round trip

Authored shellstone/rematch first stage via Tools Map UI model ops script (`author-rematch.ts` bundling trainerStages/trainerEdit ops; not hand JSON): guard all seven captain flags; harder custom trio ShatterCrab 18 [earth,fire], BiggestSquid 18 [water,fire,plant], SpireSquid 17 [earth,water]; own before/win/revisit text; win sets no progression flags; original stages/dialogue/unlock unchanged (map +51 lines). Tools trainers.rs row rule: initial sorted-key battles first, rematch stages appended after; shellstone/first stays 88, shellstone/rematch row 97; library packed rows 98–104; chest base128 untouched; SAVE_VERSION stays 8; playtest saves rebuilt 19/19 + selector dry-runs pass. Desktop path proven via env-gated cgfx-app test on preserved private fx-copy: Store load→save→reopen trainers equal→compile_map_impl ok with marker/env/post-hashes logged (no GUI automation; non-GUI limit stated). Ardens device regression split into `test_shellstone_journey` 70/0 (27,928 B, 1,768 free) and new `test_shellstone_rematch` 93/0 (28,314 B, 1,382 free), preserving all 99 assertions: locked Bell hint, original loss/retry/win flag once, cleared revisit, unrelated-win negative, all-seven rematch row 97 precedence, rematch loss/retry, rematch win no duplicate progression, revisit, save/reload before/after wins; test_save 526/0, test_stack pass. Sizes: zero firmware delta (29,486/29,696, 210 free, 1,904 SRAM); FX data +1,280 B (2,129,920). Pilot 300 paired seeds across all seven original trios + rematch: postgame vs originals 80–100%, vs rematch 54.7% [49–60] (15% HP, 0.77 survivors; no-swap 50%, uniform 12.3%), locally obtainable winning counters/availability recorded, no tuning (.10). Review required desktop marker/log/artifact, pilot extension, device headroom split, tools diff then APPROVED. Logs/evidence `build/studies/trainer-biug/9/`. Tools uncommitted.

### CreatureGathererFX-biug.10 — seven captain rematches and regional balance

Authored six new captain rematches (crystal/dewcap/grotto/huskfield/market/trail; Shellstone .9 unchanged) via Tools Map UI ops; each first stage guarded all seven captain flags, distinct harder trio/custom masks, explicit persona, own before/revisit, no win flag sets/no duplicate progression, originals byte-identical. New resource-driven compaction: Tools/FX opcode 31 `IfAllCaptainsNotDefeated(row)` (RAM-only, face-only, row<128) + revisit-dedupe lowering for grotto chunk overflow 148>128; permanent Tools dedupe test, profile checker/test (opcode 32 negative, opcode 31 cases), VM golden + new device suite `test_captain_rematches` 107/0. Row map: initial 0–96 unchanged; rematches crystal97 dewcap98 grotto99 huskfield100 market101 shellstone102 trail103; library packed 104–110 (111 rows); chest128 untouched; Shellstone rematch bit 97→102 => SAVE_VERSION 9, saves rebuilt 19/19 + dry-runs 19/19. Limits: text 252/256 pages, trainer_win 100/128 B, max face chunk grotto590 126/128 B, FX data-bin 2,101,723 B. Whole image sound-on: control 29,486/1,904 → candidate 29,536 (+50)/1,904, 160 B free ≥150 reserve; test_stack 354. Balance (300 paired seeds offset 424200, resolved stages, postgame strongest-3 reader+swap, sensitivity/counters/availability): original→rematch win% trail100→83.3, shellstone91.7→54.7, huskfield59.3→55.0 (thin margin; HP 29.0→14.1, survivors1.19→0.68), dewcap97.3→77.7, market96.7→68.3, crystal80→39.3, grotto84→23.7; all distinct harder teams with locally obtainable counters. Checks: Tools core/wfc 718 pass, cgfx-app 44/1 pre-existing wording; FX gen/verify/manifest/open-bay/generated-libs/test/testvm1540/node/saves/picker/dry-run pass; device final batches incl captain_rematches107, shellstone_rematch93, journey70, market_arena19, save526, lowerings9,row0 16, demo15, presets106, duel64, audio347; fxtest-compile-all 60; make test-world-script-profile pass after repair. Review required profile test repair then APPROVED. Tools uncommitted; evidence `build/studies/trainer-biug/10/`.

### CreatureGathererFX-biug.11 — final gates, saves and authoring handoff

Ran both repo suites/gates with rebuilt matching local CLI `cgfx-tools 0.3.0+g5c2b0154` sha256 798a35c4…: Tools `cargo test --offline --workspace` 763/0 (fixed stale station-wording assertion), `npm --prefix ui test` 323 pass, `npm --prefix ui run build` exit0; native editor launched from Tools root with FX manifest (compiled/started, 45s timeout exit124; no GUI interaction; documented limit). FX: make doctor/gen/verify-generated/test-manifest/test-generated-libs/test-open-bay/ram/test/testvm/playtest saves 19/19/picker tests/selector named-ID dry-runs 19/19/node 310/310/fxtest-compile-all 60 all pass; fixed post-.10 `test_fossil_journey` expectation (grotto row99) then `make final-gate` PASS run `20261224T182504Z-56771` (58/58 suites, audio 347). Fresh final-state checkout (git archive HEAD + exact .11 overlay, matching CLI) reran full FX gates incl `make final-gate` PASS run `20261224T193801Z-60050` (161s, 58/58 of 61 available, stack354, dist sha e69417c1… identical); Tools-uncommitted checkout limitation stated. Measurements: flash 29,536/29,696 (160 free), static SRAM 1,904/2,560 (656 free), FX data packed 2,101,723 B (dist 2,134,528), text 252/256 pages (4 spare), 97 initial + rematches97–103 + library104–110, seven captain routes, no live CSV. Docs updated: authoring/trainer authoring, fixed flag budget bits, SAVE_VERSION 9 layout/save-system/playtest-saves/game-design-spec+regenerated HTML, README current metrics/suite counts, beta-area comment, finale-options 252/256, new docs/trainer-rematch-balance.md. Review required fresh-checkout full gate, live save/text/count doc fixes, spec regen, then APPROVED. Studies 604K; build 2.2 GiB; 46 GiB free; no pack stages; old fresh dirs removed. Tools uncommitted per policy; FX docs/commit scoped.

### CreatureGathererFX-oq0u — seven-room dungeon demo (opt-in)

Completed the paused `CGFX_DUNGEON_DEMO` hooks from `../dungeon-playground.html`: Warps, Ice, Blocks, Buttons, Facing, Doors and Tiles with exact maps/mechanics, real WorldEngine movement/camera/animation, continuous ice, ScriptVm Warp-opcode pairing, FX tiles/player/font assets (all mapped to sheet cell +1), Room Select/reset/clues with full paged text and punctuation, transient message overlay, and HTML x2 mark overlays. Host `DungeonSuite` 2572/0 and world 346/0 plus full `make test`; `make testvm` 1540/0; `make fxtest-compile-all` PASS; `make test-contracts` PASS; `make verify-generated` clean. Independent cg-reviewer review required eight repairs (PROGMEM derefs, switch tile IDs, permanent status band/truncation, cleared marker, mark geometry/held marker, zero-plate count, editing-harness divergence plus device shell button-driven proof) then APPROVED. Ardens smoke `test_dungeon PASSED=103 FAILED=0`; test_stack 10/0 headroom 354, arena 742, shop 762; test_dungeon sketch 26428 flash/2123 static vs 2160 guard (437 free vs 2560). Shipping `make ram` unchanged: 29536/29696 flash, 1904/2560 static, 160 free (160 B reserve). Demo `make dungeon-build` (profile `AVR_SHIPPING_CPP_FLAGS -DCGFX_DUNGEON_DEMO`, `BUILD_DIR=build/dungeon-demo`): 15234/29696 flash, 1792/2560 static, 768 free. Final gate PASS run 20261224T213707Z-29052 (59/59 selected device suites, 171s check, 0s ram; matching sibling cgfx-tools 0.3.0+g5c2b0154, packed image sha256 e69417c1…cf916). Isolated `make dungeon-demo` dry-run verified `build/dungeon-demo/isolated` save copy and Ardens `file=` lines; GUI not launched; `make dungeon-smoke` ran headless. Known nonblocking limits: repeated identical message hash suppresses overlay re-show; device shell covers room0 fully plus representative paths per room while all seven solve through shared logic on device; Room Select page footer last glyph clipped; no painted stack through dungeon frame path. Logs/evidence `build/studies/dungeon-demo/`; build 2.3 GiB, 47 GiB free; pre-existing untracked `.cargo/` and `docs/planning/...` preserved; active time unmeasured.

### CreatureGathererFX-dkx1 — plain dungeon-demo with stale installed cgfx-tools

Root cause: default shell PATH resolves CSV-era installed `~/Applications/CreatureGathererTools/bin/cgfx-tools 0.3.0+g65d5e80c` (sha256 `ab5848fb…`, expects removed `data/opponents.csv`), while sibling `../CreatureGathererTools/target/debug/cgfx-tools` is the matching map-native binary `0.3.0+g5c2b0154` (sha256 `798a35c4…`). Cache fingerprinting and bare Make `cgfx-tools` calls used the stale PATH tool, so stale stamp triggered `make gen` with the wrong binary.

Changed: new `tools/resolve-cgfx-tools.sh` (explicit `CGFX_TOOLS` fail-closed, compatible PATH, then sibling debug/release; required capabilities and rejection of legacy `--opponents-*`; canonical path); `Makefile` routes `gen-data`/`gen-fixtures`/`gen-sprites`/`pack`/`test-open-bay` through resolved tool and exports `CGFX_TOOLS`; `tools/ensure-generated.sh` fingerprints the same resolver and hashes it; `tools/doctor.sh` reports resolved tool; new `tools/tests/resolve-cgfx-tools_test.sh` in `make test-manifest` plus fixture updates and README note. No firmware/campaign/generated changes; no global install or sibling source edits.

Evidence under `build/studies/dkx1/`: `make test-manifest` PASS 24.3s, `make test-contracts` PASS 6.9s (producer rerun 9s), `make test-doctor` PASS 7.7s; default-PATH `make gen` PASS 14.1s with dist hashes unchanged (`dist/fxdata.bin e69417c1…cf916`, data `19b83962…`, save `2d864c0b…`), `verify-generated` PASS, stamp `ff7d6f2b…`; warm `gen-if-needed` skips; stale-cache plain `make dungeon-demo` PASS 20.4s with disclosed argv stub (GUI not exercised) showing isolated save copy `build/dungeon-demo/isolated/fxdata-save.bin` and args `fxport=d1 display=ssd1306`; headless `make dungeon-smoke` PASS (`test_dungeon 103/0`, `test_stack` headroom 354); `make ram` 29536/29696 flash, 1904/2560 static; `make dungeon-build` 15234/1792. Independent cg-reviewer APPROVED. Producer `make final-gate ARDENS=…` PASS run 20261224T223826Z-45341 (201s check, 0s RAM, 59 selected suites, 32450 host/346 world/1540 VM, stack 354, hashes above). Known limits: GUI Ardens launch not exercised (stub only); stale non-invocation proven by selection/fingerprint; pre-existing `test-pack-parity` old-fixture count failure unrelated. Build 2.3 GiB, sibling target 5.1 GiB, 47 GiB free, no pack stages; pre-existing untracked `.cargo/config.toml`, `docs/planning/**` preserved; active time unmeasured.

## CreatureGathererFX-okw2 · Ice fit check

Campaign glide costs 140 B flash and no extra static RAM versus c617f6f (29,676 B program, 1,904 B static, 20 B program headroom). Demo including ice marks and wall sparks uses 15,830 B program and 1,797 B static. Host, VM, dungeon smoke (110 assertions) and final-gate 20261224T224929Z-9292 passed (214 s check, 1 s RAM). No campaign placement. Assess clarity in Glacier run before further puzzle work.

## CreatureGathererFX-02n6 · Lighthouse plates

Luna authored the initial map. Integrated an optional 3-1-2 switch puzzle, with automatic step dispatch, normal room entry reset and permanent shortcut. Ice plus plates exceeded flash by 46 B. Final campaign uses 29,674 B flash (22 free), 1,905 B static RAM. No new VM opcodes. The sibling Tools snapshot now consumes the builder flag table (uncommitted there). Initial checks caught stale page IDs and uncleared prefix bits on the bell exit. Updated the four shifted page expectations and cleared the bits on the stairs and lift. Astra Low approved. Final gate 20261224T231346Z-40437 passed (193 s check, 1 s RAM, 59 suites). Packed scripts 103/103, Tools world CLI and validation 22/22, 19/19 playtest saves and dungeon_bell preflight passed.

## CreatureGathererFX-5tvx · Campaign flash optimization

The full audio-enabled FX build went from 29,674 to 29,398 of 29,696 bytes. Free flash rose from 22 to 298 bytes. Static RAM stayed at 1,905 bytes. Reusing packed terrain reads saved 182 bytes. Row packing and shared coordinate handling saved another 72. Disabling early inlining, tree reassociation and tree bit CCP for the shipping FX C++ build saved 22 more. Link-only experiments and removal of already discarded paths offered no gain. Recheck the compiler choices as the campaign grows.

Added round-trip coverage for all 128 values at each of 45 window positions and cache misses. Full `make -j1 final-gate` passed in `build/final-gate/20261224T232613Z-3842` with 59 selected device suites, the audio read counter and the shipping RAM report.

## CreatureGathererFX-ikjd · 1,024 scripted dialogue pages

The VM now reads both bytes of each existing big-endian Say reference. The six-entry dialog queue stores uint16_t IDs. The host profile and sibling CreatureGathererTools compiler cap the bank at 1,024 pages. The compiler edit is local to the sibling working tree in crates/core/src/builder.rs. Rebuild cgfx-tools when adopting this change. Old firmware truncates high IDs, so pair expanded content with the new firmware.

The initial Rust test referenced a nonexistent MapArtifacts field. Updated it to check the emitted text and script bytes. All 59 builder tests then passed offline, including the 1,024-page bank and overflow case. Both trainer dialogue tests passed. Full make -j1 final-gate passed in build/final-gate/20261225T011953Z-64500 with 59 selected suites and audio smoke. FX program grew from 29,398 to 29,416 bytes (280 free) and static RAM from 1,905 to 1,911 bytes. The production bank still contains 256 pages. The isolated four-quest study compiled and passed the script profile and world validation with 261 pages and no dialogue cuts. No quest content was added to the production map.

Follow-up CreatureGathererFX-mv5j tracks reducing FX data. Measure the cost of storing both text.bin and pre-rendered dialogPanels.bin. Evaluate omitting redundant shipping data or compacting panels while retaining reference checks and measuring runtime costs. A full bank would use 40,962 bytes of text plus 393,216 bytes of panels. Only authored pages are packed.

## CreatureGathererFX-goyr · Seven club trials

Ported the study to the campaign map, with eleven member battles, seven puzzles and captain shortcuts. Four rooms are 16×8. Market, Crystal and Fossil are 24×12. Read the lobby stair hint, then use the marked step tiles or A. The gate checks real defeat rows on arrival. Six pairs of shutters use bits 145–150. Save v14 starts fresh because the rematch rows moved. Matching Tools source is b4a926f.

During iteration, moved controls to fit 128-byte script slots, opened the isolated Huskfield aisle and corrected stale campaign assertions. The first Fossil journey harness used 30,076 bytes. Sharing traversal code recovered 876 bytes. Gate 20261227T041729Z-50765 failed after 33 s at world validation. Replaced conflicting habitat IDs and taught validation to establish starter availability from reachable interactions. Review also caught repeated middle inputs. Added wrong-order regressions and checked the reserved shutter IDs.

- Tools ran `cargo test --locked --offline -p cgfx-core` with 711 passing. The focused Node suite passed 48/48.
- `make final-gate` with Ardens passed 60 suites in build/final-gate/20261227T042139Z-68088 (209 s check, 1 s RAM). VM passed 12,992 assertions. Route search checked 25,516 packed states assuming battle wins. The Trail device harness enters both battles, supplies Pip's win, and checks the medal and gate. Crystal checks warp and shutter art and collision. Club probe measured 524 bytes headroom.
- `make fxtest-compile-all` built 62 sketches. `make playtest-saves` verified 19 checkpoints and `make verify-generated` passed. Opened the fresh and seven seeded builds in Ardens and checked all lobby hints. No physical hardware run.
- Audio build uses 29,638/29,696 bytes (+84) and 1,932 bytes static (+3). Uses 166/192 flags. Local playtests live in build/club-port/play. Wall time about 26 min from 04:02 UTC with member, terrain, fixture and review work overlapping the first 20 min, final gate 3m30s and compile-all about 90s.

## 2026-12-27 · CreatureGathererFX-3858 · Firmware space for the Rental Tower

Audio on, same AVR options and d59fddd content throughout. The control used
29,638 bytes of flash and 1,932 bytes of static SRAM. Removing the second pass
over party growth during a save brought flash to 29,482. Relying on the full
opponent row read brought it to 29,466. Dropping battle capture and automatic
save startup brought it to 29,380. Reusing the calculated level reached
29,378. Sharing the snapshot party arrays with the store and checking for
vacancies before loading stats reached 29,234 and 1,924 static. Kept the
unmapped slot check for 8 bytes. Twenty compiler options failed to improve
on the same source with existing flags. Measurements are in
`build/rental-fit/opt/sizes`. Only current checkpoints are supported.

- `make test testvm` passed 35,485 core, 6,117 world and 12,992 VM checks.
- `make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_save.ino ARDENS="$ARDENS"` passed 529 save checks and three stack suites in 9 s. The stack probe reported 340 bytes of headroom.
- `make fxtest-compile-all` compiled all 62 sketches in 78 s.

The paid arena stays in the game. In the local `build/rental-fit` sketch,
`node opt.cjs official tower` used 29,286 bytes and `node opt.cjs official trade swap`
used 29,498. Both used 1,947 bytes of static SRAM. The trade prototype has
198 bytes of flash free. With the Ardens library, `bash opt/check.sh` verified
that cancelling and losing restore all 18 party bytes. `bash opt/swap-test.sh`
used separate level-one opponents to force a win and checked declining a trade,
duplicate refusal, cancellation, swapping slot two and healing for the next fight.
The playable `Rental-Tower-Trades.arduboy` keeps 12 regular teams and four
champions, all at level 24. No physical hardware run.

`make final-gate ARDENS="$ARDENS"` passed all 60 device suites in
`build/final-gate/20261227T053134Z-10372` (219 s check, 0 s RAM), including
10,709 interrupted-save checks and 19 paid-arena checks. Shipping flash is
29,234/29,696 bytes, leaving 462 free. Static SRAM is 1,924/2,560, leaving
636 for stack and locals. Total savings were 404 flash bytes and 8 static.
Wall time was about 15 minutes including measurement, smoke tests and gate.

## 2026-12-27 · CreatureGathererFX-044d · Market Tower

The existing Market counter starts both challenge modes. The player's own
party keeps its levels and learned moves. Rentals use a six-card draft with
three picks and optional swaps after wins. Each run restores the party and
its HP. The bag stays live. First clears of floors 1, 2 and 3 share the
existing 20, 30 and 60 coin prizes. The 12 regular teams and four champions
use level 24 and Frequency AI at 74, the highest accepted rate. Floor 255
is the last champion. No snapshot changes.

Subagents handled the native team library, host tests, Ardens tests and an
independent review. The first generation rejected lowercased species keys.
Using the roster spelling fixed it. Review identified the 255-win boundary.
The host check now plays out all 255 floor transitions. The first integrated
gate (20261227T055103Z-19870) ran 27 s before the playtest picker rejected
six spare bytes at the end of the data page. Omitting five unused final
labels reduced FX data by 640 to 2,540,922 bytes, leaving 134 padding bytes.
`make gen build test-playtest-picker` then passed.

- Parent b91929a used 29,234 program bytes and 1,924 static. The first combined
  implementation measured 29,692 and 1,948. Reusing drawMenuFrame saved 22
  bytes. The final version shares the global flag pointer, uses the current
  screen to distinguish parties, and reads just the prize byte for a first
  clear. Audio-on measured 29,540 and 1,945, up 306 and 21 from the parent.
- `make test testvm` passed 35,594 core, 6,117 world and 12,992 VM checks.
  With the headless Ardens build, `make fxtest-spike` passed test_arena
  (96), test_market_arena (32) and the stack probes. The arena probe had 583
  bytes of headroom. `make fxtest-compile-all` compiled 62 sketches.
- `make playtest-saves` verified all 19 checkpoints. Both local cartridges in
  `build/tower` use the same shipping program and FX data. One has a blank
  save and the other starts at (147,98) with the Market checkpoint party.
  In Ardens the counter opened both modes. Draft cancellation and defeat
  restored all 18 party bytes. No physical hardware run.

`cargo build --locked --offline -p cgfx-core --bin cgfx-tools` and
`cargo test --offline --locked -p cgfx-core --quiet -- --test-threads=1` in
the sibling Tools checkout passed with 712 tests. Both repos use the FX bead
because the Tools tracker requires a coordinated remote schema migration.
No tracker migration or push was attempted.

`make final-gate ARDENS="$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens"`
passed in build/final-gate/20261227T055304Z-34019 (215 s check, 1 s RAM),
including 175 generated-library checks and 60 Ardens suites. The final game
has 156 program bytes free and 615 bytes for stack and locals. Both packaged
carts match the final HEX and FX data. Total wall time was about 21 minutes.

## 2026-12-27 · CreatureGathererFX-2d08 · Market Tower exterior

Replaced the shared shop frontage with a four-row, three-column tower at
(129,23) through (131,26). The city high-rise has a stepped roof, tall
windows, a trophy and a marquee. The street view shows the lower floors. All three
production sheets use the same 11 previously empty tile slots (673–683).
The original doorway at (130,26) keeps GID 208 and both entry scripts.

- `node --test tools/tests/world-catalog_test.mjs` passed 4/4 checks.
  Compared each sheet with HEAD and checked all packed map words against
  the prior build. Exactly 11 frames and 11 cells changed. Every property
  bit and all other graphics stayed the same.
- `make gen build` passed at 29,540 flash and 1,945 static SRAM with audio.
  Repacked the fresh and Market carts in `build/tower`. The Market save now
  starts just outside the tower. Ran the real game through the Ardens library
  from the street to the counter and into the rental draft. The initial castle
  design passed gate 20261227T061303Z-4639 (220 s). After feedback I replaced
  it with a downtown high-rise and repeated the walkthrough.
  Preview and replay evidence are in `build/tower/art`. No physical device run.

Final high-rise artwork passed all 60 suites with `make final-gate` and
headless Ardens in 20261227T061717Z-58814 (220 s check, 1 s RAM).

## CreatureGathererFX-t5lh — Market City streets

- Updated 102 exterior cells with downtown façades, a paved plaza and a
  waterfront boulevard. Compared the world against HEAD. No non-tile fields
  changed and every script retained its original tile. All 65,536 packed
  cells retained the same upper six bits as before the tower art pass.
- `node --test tools/tests/world-catalog_test.mjs` passed 4/4.
  `make gen build` reported 29,540 flash and 1,945 static RAM bytes.
  `make playtest-saves` verified 19/19 checkpoints.
- In `build/tower`, ran `node pack.cjs`, `bash probe.sh`, `node art/city.cjs`
  and `node art/outside.cjs`. Reviewed four Ardens street views in
  `art/City-Ardens.png`. `./boot_probe w1600 u60 w320 a100 w520 a100 w520 a100 w400`
  opened the counter and rental draft (phase 6 then 0). Verified the packaged
  carts with unzip and compared their FX data to dist. No physical device run.
- `make final-gate ARDENS="$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens"`
  passed all 60 suites, run 20261227T062322Z-18525 (233 s check, 0 s RAM).
  Solo work and verification before gate took about 293 s, 526 s through gate.

## CreatureGathererFX-uccr — gated Market City and Grand Museum

- Built the 40 × 24 district at (184,104) and museum at (224,104).
  West, east and harbour entrances warp both ways. Moved the station,
  rest stop, shop, tower, club, fish and fossil sites, Gale, Tess, Gus
  and stamp clerk. Updated area contracts, playtest hint, questbook,
  balance and campaign tests. The director coordinated the map, art,
  packing and tests. Workers prepared museum scripts and journey routes.
- The 128-byte local slot limit ruled out checking all 16 clues at the
  curator. Each case checks its own flag on interaction. Mara points to
  the cases and the brass plaque checks all 16 flags. Case tiles stay
  static. The existing Huskfield displays remain available.
- `make gen build playtest-saves` passed 19/19 checkpoints, 29,540 bytes
  flash, 1,945 static RAM, 2,592,628 FX data bytes (+51,706). No new flags.
  `node --test tools/tests/open-bay-contracts_test.mjs tools/tests/world-catalog_test.mjs`
  passed 24/24. `CHECK_RAW=1 node build/tower/check-city-routes.cjs`
  found no route issues. Every scripted destination in the new district
  and museum has an accessible approach from the west gate.
- `make fxtest` with Market, Crystal and Fossil journeys passed 32/24/28
  assertions respectively. Ran the packed game through the Ardens library
  from the west gate and at the tower into the draft. Validated cartridges
  in build/tower against dist. No physical device run.
- Gate 20261227T064738Z-30462 identified stale Gus, Tess and stamp clerk
  coordinates in the all-starters test. Updated quest and field fixtures.
  Supplementary VM harness in build/tower/art checked each exhibit before
  and after setting its flag, plus the plaque (13,191 passed, 0 failed).
- Gate 20261227T064828Z-35575 passed host tests and identified three
  device fixtures with old field approaches, station coordinates and final
  sheet frame (218 s). Kept the pool CRCs and added independent white-frame
  clipping CRCs. Targeted blit, field and two-area runs passed 41/53/40.
- `make final-gate ARDENS="$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens"`
  passed all 60 suites, 20261227T065247Z-91307 (218 s check, 1 s RAM).
  Implementation and validation took about 17 minutes including retries.

## Market City roofs (CreatureGathererFX-w3s0)

- Replaced the black sky and leftover wave marks with outlined rooflines on
  20 existing frames. Checked the editor, game and expansion study pixels
  against one another and rendered the district at 1:1.
- Rebuilt the FX data and playtest carts. All 60 Ardens suites passed in
  final-gate 20261227T145518Z-66230. No physical hardware run.

## Canal fishing box (CreatureGathererFX-dvyq)

- GID 119 now uses the gather box latch and a fish sign at all six fishing
  sites. Moved Market field 8 to the west bridge at (190,118) and restored
  pavement on the street. Updated the host and device tests to face left.
- Gate 20261227T145935Z-25654 caught the missing southern approach. Added a
  plank at (190,119). The PATH tool expected a different beta schema, so
  verified the map with the project's resolved cgfx-tools and make final-gate.
- Gate 20261227T150109Z-39117 passed 12,992 host assertions and 60 device
  suites. Verified nine packed routes, the study and the Canal cart in
  Ardens through Set Lure and the Sponge animation. No hardware run.

## Fishing piers (CreatureGathererFX-qw5a)

- Placed all six fish (119) over water with one walkable approach from
  the pier tip (998) immediately south. Kept all six field scripts and
  their rod, hook and lure rules. Updated the Market expansion study.
- Generation flagged two newly reachable shoreline chunks, 547 and 554.
  Assigned the adjacent Shellstone and starter tables. FX grew by 20 bytes.
  Flash remains 29,540 bytes and static RAM remains 1,945 bytes.
- Gate 20261227T151308Z-20204 caught the four new town approach cells.
  Updated the host and device counts and added packed fishing checks.
  Final gate 20261227T151450Z-39787 passed all 60 suites, 182 generated
  checks and 12,992 host assertions. Verified all nine packed routes and
  the study controls. Walked onto the west pier and used Sponge in the
  Canal cart in Ardens. No hardware run.

## Crystal Cavern and Cliff Walk (CreatureGathererFX-3xyw)

- Moved the cavern to three detached 24 by 16 floors at (176,144),
  (200,144) and (224,144). The upper switchback leads to the camp.
  Cross B2 by stepping on both numbered plates in either order. The
  western chain guards the landing and the eastern chain guards the
  stair. Unbolt the lower cliff entrance by riding the B3 lift out.
- Reused the Crystal encounter tables and moved the box, healer, Bo,
  field 9, club entrance, stamp and Shellstone boat. Preserved the Echo
  Vault entrance, Dewcap ferry and Grotto gate. Added floor directions
  and selected the existing Crystal track on the detached floors.
- The first map build needed primary bounds around the new camp and
  walkable stair triggers for the traversal proof. Device journeys caught
  old save and return route expectations. Gate 20261227T153259Z-36603
  caught a stale box coordinate in two_area_prod. Corrected the fixtures.
- Final gate 20261227T153713Z-95445 passed all 60 Ardens suites (247 s).
  24 contract/catalog tests, all 19 playtest saves, the packed route
  checks and the HTML study layout and interaction checks passed.
  Verified west bridge to B1 on the Crystal playtest cart in Ardens.
  No hardware run. Local study and cart under build/orchard-route/study
  and build/tower respectively.
- 29,546 firmware bytes (150 free), 1,946 static RAM bytes, 2,599,338
  FX bytes. Changes from a2742b6 are +6 flash, +1 RAM and +6,690 FX.

## 2026-12-27 · CreatureGathererFX-4vaq · Crystal crossing

- Reused the lift flag for a step-triggered cliff lock. The west bridge,
  B1, the B2 winches and the B3 lift lead to lower Cliff Walk. B4 is
  optional. Field 9 moved to the eastern fossil seam, opposite the wild
  beds. Both skull facades are now rock arches.
- The first B3 stair and sign cut off the ferry. Moved the sign north.
  Gate 20261227T155514Z-96944 caught a two-page ladder prompt. Shortened
  it. Gate 20261227T155628Z-6585 caught two journey fixtures walking
  through the relocated sign. Routed Crystal via B4 and Fossil past it.
- `node --test tools/tests/open-bay-contracts_test.mjs tools/tests/world-catalog_test.mjs`
  passed 25/25 including the no-bypass and optional detour assertions.
  The local study's `node crystal-check.cjs` and `node crystal-ui-test.cjs`
  passed. Ardens boot probes verified the blocked shortcut, B4 stairs
  and Quartz picker. No hardware run.
- 29,546 firmware bytes, 150 free. 1,946 static RAM. 2,601,578 FX data
  bytes (+2,240). 169 flags. No separate worker. Gate shared with qvwt.
- `make final-gate ARDENS="$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens"`
  passed 60 device suites plus RAM, run 20261227T160131Z-66075
  (326 + 1 seconds). `make playtest-saves` verified 19/19. Walked
  the bridge into B1 in the packaged Crystal cart. About 18 minutes
  elapsed including overlapping atlas work and gate retries.

## 2026-12-27 · CreatureGathererFX-qvwt · Production world atlas

- `node tools/world-atlas.mjs` rebuilt the Orchard study home, layout,
  full map and mainland from the packed map and project tiles. Preserved
  the old study separately. Preview links ignore progression. 233 travel
  links, 18 gathering sites, 108 collectors and 56 quest entries.
- In build/orchard-route/study, `node atlas-check.cjs` passed navigation
  checks for the three views and all seven club pins under jsdom. The
  original filter missed northern clubs and was corrected. Verified all
  4096 × 4096 pixels monochrome and six independent region crops matched.
  No full browser run. About 20 minutes concurrent with 4vaq, same
  327-second gate, no separate worker. Build artifacts remain local.

## 2026-12-27 · CreatureGathererFX-cysx · Routes and stairs

- Removed the arrow markers from the playable map. Used steps up and
  down for changes of floor, doorways for exits and ground or planks for
  ordinary paths. The first attempt to make route boundaries pressure
  tiles failed AREA_FOOT_CROSSING. Kept the compiler's solid boundaries
  and resolved GIDs 652–658 alongside the club shutters. Victory opens
  both the displayed ground and cached collision. A remains optional.
- Combined both checks after `make gen build` first used 29,644 bytes.
  Final firmware 29,632 bytes (+86, 64 free), static RAM unchanged at
  1,946. No new save flags or FX space.
- `node --test tools/tests/open-bay-contracts_test.mjs tools/tests/world-catalog_test.mjs`
  passed 26/26. `node tools/world-atlas.mjs` exported 219 travel links
  with the 14 redundant A shortcuts omitted. Atlas, Crystal and Market
  study checks passed. The club path test reached 46,736 states.
  Local Ardens probes showed the closed bridge hint before the Trail
  victory and a D-pad round trip afterwards. No hardware run.
- `make final-gate ARDENS="$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens"`
  passed 60 device suites and RAM, 20261227T161755Z-57387 (261 s).
  `make playtest-saves` verified 19/19. Approximately 14 minutes elapsed
  including gate, no separate worker. Carts and previews under build/tower.

## 2026-12-27 · CreatureGathererFX-21mc · Towns and club services

- Kept the existing town footprints. Added the Starter green and meadow
  pond, Shellstone boardwalk, Huskfield harvest yard, Dewcap mushroom
  paths, Market promenade and Fossil spiral stones. Crystal Hall keeps its
  island club. The seven boxes are in the Meadow, Orchard Hills, River
  Forks, High Woods, Moss Hollow, B1 and by the Grotto lake. Town centers
  have no wild terrain, field interactions or outdoor heal statues.
- Enter a club and turn north one square left of the stairs for storage,
  two squares left for healing. Kept existing collection houses. The
  compact stand trigger shares the stair destination with the face event.
  Face the stairs for the trial hint. No new VM opcode or save fields.
- Sibling cgfx-tools commits 03c2e73 and 6020d79 accept rest and station
  landmarks in their own area's detached bounds. Used the sibling debug
  binary. Offline cgfx-core tests passed, including bounds negatives.
  The sibling tracker refused pending migrations. Tracked both here.
- Failed iterations included blocked station approaches, stale coordinate
  and script size checks, the starter checkpoint in gate 170009Z, the
  secondary world validator in 170050Z, and the Huskfield walk, synthetic
  station, rest and box pixel tests in 170155Z. Corrected all four
  sketches and reran them through Ardens before the full gate.
- A shipping probe froze on opening storage. The relaxed AVR link inlined
  several dispatch tables into main. Disassembly showed the collection
  table address was eight bytes early and the save table six bytes early.
  Keeping both functions out of line added 26 bytes. All four addresses
  now match the tables. Firmware 29,658 bytes (38 free), static RAM 1,946
  (214 below budget), FX data 2,601,598 (+20). No hardware run.
- Ardens playtests on the shipping cart reached both services in all
  seven clubs. In Shellstone a reserve took the second slot and retained
  its party mark after save and reset. On a fresh game, walked west from
  the guide and picked a starter before entering grass. Screens in
  build/towns, Fresh and Club carts in build/tower. All 19 playtest saves
  verified. Open Bay and world catalog Node tests passed 37/37. Rebuilt
  the atlas and verified its 21 town shortcuts, Market and Crystal views.
- Final gate with local Ardens passed 60/60 device suites and RAM,
  20261227T170653Z-20590 (206 s). Host 6,117, VM 13,200 and packed
  library checks 182 passed. Rechecked the linked ELF dispatch tables,
  playtested the released Club cart, and compared the HEX and data in
  seven local playtest carts against the gate artifacts.
- Pre-existing B1 collection facade at (180,147) has a clue sign
  blocking its doorway. Tracked separately in CreatureGathererFX-mer3.
  Use the B3 lobby for party access.
- make fxtest-compile-all built 62 non-audio sketches. The separate
  audio smoke passed in the gate. make suite-report confirmed 60 of 63
  selected, zero failures. About 24 minutes elapsed, including the gate
  attempts, shipping probes and compile check. No separate worker.

## 2026-12-27 · CreatureGathererFX-37zb · High Woods bridge

- Moved Val and the sailcloth interaction from the river (101,26) to
  the west bank (98,26). Restored water and kept the crossing open.
  Both quest targets follow Val. Updated the VM and checkpoint routes.
- Isolated the fix from pending plate work with a local git archive.
  Final gate 20261227T172111Z-2723 passed 60/60 device suites and RAM
  with local Ardens (229 s). Open Bay and world catalog 37/37. The
  program HEX matched the previous town build. Ardens showed Val on
  land, started the dialogue, then crossed and returned. No hardware run.
- Regenerated the shared atlas and verified all three views and both
  quest pointers. Cart, bridge.png and gate evidence under build/val.
  About five minutes elapsed, no worker. Archive retained under build.

## 2026-12-27 · CreatureGathererFX-mer3 · Crystal Cuttings collection

- Cleared the approach at (180,148), moved the Bell clue one tile east
  and put the loose crystal on the west wall. Kept the box and B3 club.
  The atlas shows all 13 storage doors and checks the tile below each.
  Confirmed the previous map fails that check at the B1 door.
- Built from a git archive to isolate unrelated pressure plate changes.
  Gate 172920Z failed the new journey check because walking invalidates
  the cached tile properties. Redrawing the map before A, as the game
  does, passed 27/27 in the focused journey. Final gate with Ardens
  20261227T173309Z-49867 passed all 60 suites and RAM (203 seconds).
  The release HEX is unchanged. All 37 Open Bay and catalog tests passed.
- Played the B1 cart in Ardens, swapped a reserve into slot one, saved,
  reset and checked the assignment. Also read the clue and opened the
  lure picker. No hardware run. Cart and screenshots under build/cuttings.
  About eight minutes elapsed including both gates. No separate worker.
- Shared atlas, Crystal map comparison and Crystal UI checks passed.

## 2026-12-27 · CreatureGathererFX-ik5m · Orchard study synchronization

Three Luna workers refreshed quests, gathering and trainer data. The integrated
refresh command is `node tools/orchard-study.mjs` after `make gen`. It updates
the existing local study, using its retained prototypes, archived catalog,
planning templates and sibling Tools jsdom install. Use `--check` to verify
without refreshing. The ignored HTML directory remains the review artifact.
No game inputs or firmware edits were included.

Legacy installers assumed old rosters and replaced the atlas entry point.
Restored the atlas and switched to direct campaign inputs. Fixed missing
trainer and starter markers, stale tower hands, broken collector rendering,
field item indexing and obsolete clue casing in the preview check. The first
seeded Tower test lost every opening with move one. Choosing the last move
exercises wins, losses and trades with the compiled deck. Browser CLI exited
134 so interaction checks used jsdom, with canvas stubs for page startup.
The study simulates combat and progress. It does not import save files.

Two consecutive refreshes passed (about 6.5 seconds each), identical HTML,
JS, JSON and CSV hashes. Checked 21 pages, 138 objectives, 108 collectors,
46,736 club states and 100 Tower floors plus own-party controls. Local logs
in build/study-full.log and build/study-repeat.log. Roughly 14 minutes wall
including parallel workers and integration. No device gate for study-only work.

## 2026-12-27 · CreatureGathererFX-k01c · Upper Grotto Trail

Replaced the dark field with a rocky shelf and framed the stair at (143,71).
Only (142,71) and (144,71) changed walkability. Both approaches connect the
same 177 trail tiles in both directions with unchanged encounter bits. The
first gate (230s) exposed two journey fixtures stepping through (144,71).
Routed all three walks via the actual stair. Gate 20261227T194630Z-63186
passed 60 suites in 202s, compile-all passed 62 builds in about 82s, and 37
world tests passed. Ardens walked down and back. Firmware byte-identical.
Refreshed and checked 21 study pages. About 12 minutes total including gates.
Preview, probe, logs and seeded cart under build/trail.

## 2026-12-27 · CreatureGathererFX-f9wl · World terrain pass

Six edits across Orchard Hills, High Woods, Dewcap, Cliff Walk and Fossil
Grotto. Compared the packed worlds. All 83 changes were tile art only, with
identical flags and firmware. Added a traversal test for warp destinations,
stand triggers, collector and face approaches. This assumes gates can open
and does not prove quest order. Previewed all six walks in Ardens. Local
before/after review and captures in build/map-pass/review.html and ardens.png.

38 map and catalog tests passed. Isolated gate 20261227T201447Z-86601 passed
60 device suites in 241s. Refreshed and checked 21 HTML study pages. About
eight minutes total including review, gate and study refresh.

## Neighborhood visits (igli)

Open Bay (63,72) and Shellstone (27,72) each have a host who leads a
three-step walk, a resident with a one-time random basic lure, and a
story that changes after the Signal Bell. The guide remains required.
The sibling script parser now accepts `give_lure random`.

The first contract run inherited a compiler override that displaced the
mock packer. It passed with normal tool selection. Gate 20261227T204836Z-31385
found the new walkable Open Bay door. Updated both counts to 203 and
reran 20261227T204957Z-50020 successfully with 60 suites and audio.
Shipping uses 29,674 flash bytes and 1,946 static RAM bytes.

## All seven town visits (onsw)

Added the Press House, Spore Nursery, Collections Office interior, Lens
Workshop and Cast House. Each of the seven visits includes an inspectable
object. All 209 visit checks passed, including two rounds on one save.

Gate 20261227T210055Z-30192 exposed a blocked Orrery walk and an unlisted
door. Moved the Cast House north to (121,71), included its door in the
Fossil script audit and routed the return along the street. The focused
journey passed 28/28. Gate 20261227T210640Z-95536 passed 60 suites with
audio, 29,674 bytes of flash and 1,946 bytes of static RAM.

## Seven lookouts (0i45)

Added east walks to the seven houses, Pip's notes and dig appearance,
family and snail stories, and milestone responses. Early generation
caught duplicate encounter rows and too many dialogue pages. Reused
existing rows and tightened dialogue. Replaced a Dewcap encounter tile.
World validation passed with 1,014 entries and 176 flags. VM checks
included 84 lookout and 209 house assertions. Generated data passed
189 checks. Gate 20261227T214802Z-46954 passed all 60 suites including
audio. Flash 29,674 bytes, static RAM 1,946 bytes. About four minutes
of solo implementation and 333 seconds of gate time. Map previews are
under build/studies/0i45. Physical playtesting remains unverified.

## Manual town exploration and NPC outlines (8pl3, u690)

Removed 14 automatic walks. The VM cannot pan independently. All 209
house checks and 84 lookout checks passed. Updated 10 masked NPC frames,
compositing the guide and eight town frames on black for opaque map cells.
Compared packed pixels with source artwork and checked editor parity.
Gate 20261227T220743Z-59844 passed all 60 suites including audio, with
29,674 flash and 1,946 static RAM. Shared gate 367s. Solo work about
five minutes across both tasks. No hardware run.

## 2026-12-27 · CreatureGathererFX-tdjf · Field stories

Added four optional investigations to the existing eastern lookouts.
Shellstone and Crystal teach Bell and Pearl. Huskfield and Dewcap teach
Sap and Honeycomb. Reused the DRAW tutorial in Open Bay. Previous flags
retain their IDs. The packed bank uses 1,022 pages and 184 flags.
Verified all four packed tables against the FX image. Lookout field stories
passed 252 checks. Gate 20261227T224549Z-42974 passed 60 Ardens suites
including audio in 437 seconds including RAM reporting. Flash 29,674,
static RAM 1,947, free RAM 613. No hardware run.

## 2026-12-28 · CreatureGathererFX-fsgc.1 · Open Bay control reproduced

Ready-for-review (not closed; producer closes). Doc:
`docs/planning/2026-12-28-open-bay-control.md`; logs
`build/studies/fsgc1/{play-check,ram,world-script-profile,stack}.log`.
`play.sh --check` OK x4; `make ram` (AUDIO=1) 29,674 flash / 1,947 static
SRAM, 22 B free — zero drift; ELF+HEX SHA-256 identical to
`../Open-Bay-Review` (183760e5…/425aa33f…). `make world-script-profile-check`:
2060 slots (2048+12), 184 flags, 11 field sources; SAVE_VERSION=14; text
bank 1022 pages. Zero live uses: Picker, PickerRegular, IfStation,
ClearLure, Heals, Move (+Plant/Harvest/IfStage). `fxtest-spike test_stack`
PASS: painted headroom mode 335 B, station 388, growth/menu 428, arena 581,
shop 763 (test-sketch profile). Limit: full `dist/fxdata.bin` differs in tail
(2,659,926 B prefix matches review); disk 16 GiB free, build/ 7.2 GiB
(user-authorised over-budget). ~8 min active.

## fsgc.2 VM cart-profile specialization (2026-12-28, ready-for-review)

Changed: `src/vm/ScriptVM.cpp` (gate Picker/PickerRegular/IfStation/ClearLure/Heals
cases under `#if !defined(CGFX_VM_CART_PROFILE)`; disabled opcode falls to default
and ends body), `src/engine/world/World.cpp` (gate Picker/PickerRegular
`LureZone::openPicker()` consumer), `Makefile` (`-DCGFX_VM_CART_PROFILE` in
`AVR_SHIPPING_CPP_FLAGS`; filtered back out of `ARENA_DEMO_CPP_FLAGS`),
`tools/check-world-script-profile.cpp` (cartProfile mode rejects the five opcodes;
standalone checker always on), `tools/tests/world-script-profile_test.cpp`
(cart-profile reject cases + preserved-command accept cases, in `make
test-world-script-profile`). Preserved Move/PickerStarter/Station/Heal/Xp.
Pre-existing dirty hunks untouched (incl. ScriptVM GiveLure-random).

Numbers (sound-on, BUILD_DIR=build): control `make ram` 29,674 flash / 1,947 SRAM
(reproduces c6e6a82 baseline on dirty tree) -> candidate 29,574 / 1,947.
Net -100 B flash, 0 SRAM. Flash free 122 B; still 28 B short of 150 B reserve —
needs sibling savings (.3/.4/.6/.7) to pass combined.
runBody symbol 0x2d2 -> 0x26c in candidate ELF.

Checks:
- `make test-world-script-profile` PASS (incl. 6 new cart rejects)
- `make world-script-profile-check` PASS on current generated cart (2060 slots, zero disabled uses)
- `make testvm` PASS 13,745/0 (full fixtures, un-gated VM)
- `make test` PASS 6,117/0 (incl. WORLD_TEST World.cpp compile)
- `make ram` control/candidate above. No `make test_scripts` target exists; script_tests run via `testvm`.

Limits: shipping-specialized VM proven by whole-image link + build-time profile
rejection; fxtest profiles intentionally do not define CGFX_VM_CART_PROFILE, so
no device suite exercises the gated binary and test_stack was not run (paths only
shrank, no new calls/locals). No map/data/RNG/input substitution. Mini inherits the
define via shipping flags against the same validated scripts.bin; not separately built.
Wall time ~12 min active. Control ELF kept at build/fsgc2-control.elf.

### CreatureGathererFX-fsgc.3 — unified live/snapshot flag store (ready-for-review)
One backing store: `GameState::flags = saveState.flags` (src/GameState.cpp); capture no longer copies flags (only zeroes tail past generated extent), load no longer copies back; `applyWorldStart(false)` clears flags for new games only (version stays 14, on-disk layout unchanged). Guild writer (LureStation markGuildKeep) and Questbook reader (CollectionMenu openQuest, bound STORY_FLAG_BYTES*8) now read/write saveState.flags. Audit: storeBoot failure decodes nothing (flags untouched, proven in test_save_flags new section); pre-save mutations publish directly as with progress (already live in snapshot); SAVING state is exclusive so no mid-save flag writer exists. Tests updated FLAG_BIT_ARRAY -> saveState.flags (host/device/script suites); TESTVM links real SaveFile/Compaction/Journal (stub removed from script_tests/main.cpp). Whole-image sound-on `make ram`: control (current dirty tree) 29,574/1,947 -> candidate 29,548/1,924 (-26 flash, -23 static; FLAG_BIT_ARRAY gc-dropped, absent in candidate ELF). Checks: `make testvm` 13,745/0; `make test` 6,117 host + world suites 0 fail; device (Ardens headless, BUILD_DIR=build): test_save_flags 74/0 (incl. new first/last-bit, guild seed/moon/scale, failed-load, new-game-clear), test_save_cuts 10,709/0, test_save 529/0, test_stack 10/0 + arena 2/0 + shop 1/0 (mode 503, save-chain 358, station 411, menu/growth 451, arena 604, shop 763 headroom). Stack coverage: save/load/capture paths exercised by save_flags+cuts on device. Logs/ELFs build/studies/fsgc3/. Limits: quest reader proven host-side (collection_menu_test) + device flag round-trip, not device quest UI; no physical hardware. Clock timestamps 1798490062..1798490317. Bead left open, uncommitted.
- fsgc.3 review repair: `make fxtest-compile-all` (BUILD_DIR=build) exit 0; 62 distinct sketches compiled, 0 failures, no static-RAM guard failures (min FXTEST_RAM_FREE_BYTES=41 of 2160 limit). Log: build/studies/fsgc3/fxtest-compile-all.log. No repairs needed; no affected-suite rerun required.

### CreatureGathererFX-fsgc.4 — byte-per-cell terrain cache + AVR chest word compare (ready-for-review)
Changed: `src/engine/world/TilePropertyWindow.hpp` (one byte per cell, 45-cell DATA_BYTES/STORAGE 48; writeRow/cell direct indexing, MISSING semantics preserved), `src/engine/ModeState.hpp` (WorldTransient/ModeState 193->198 B asserts), `src/engine/world/FieldSource.cpp` (AVR-only `pgm_read_word` chest coordinate compare; host keeps byte-wise reads), `tst/field_source_test.hpp` (new every-chest-ID test, 142 checks, runs in `make test`), `tst/fxdatatest/mode_state_test.hpp` (198 size expect).
Whole-image sound-on `make ram` (BUILD_DIR=build): control 29,548 flash/1,924 static (148 free) -> terrain only 29,496/1,929 (-52/+5) -> +chest 29,444/1,929 (-52 more; combined -104 flash, +5 static, 252 flash free). Both sub-changes pay; both kept.
Checks: `make test` PASS (TilePropertyWindowTest 5,773 incl. all-128-value round-trip every column/row, every-chest 142/0, total 6,117+142 in host binaries, 0 fail); `make fxtest-spike test_world_player` PASS 106/0, worst frame 7,480 us (budget 19,230), player headroom 476, gwalk 454; stack companions mode headroom 353, station 408, menu/growth 446, arena 599, shop 758; `test_scripts` PASS 104/0 (AVR chest spot-check row 27 coordinate); `test_mode_state` PASS 324/0.
Limits: host chest test exercises the byte path only; AVR word path proven on device at first/last-spot coordinates via test_scripts plus shipping link, not all 35 rows on device. No control device frame timing measured (combined only). No mini build. Disk 16 GiB free; build/ 7.2 GiB pre-existing retained lane. Logs build/studies/fsgc4/{ram-control,ram-terrain,ram-terrain-chest,test-host2,world-player,scripts,mode-state}.log; control+combined ELFs kept. Wall clock 1404 s incl. one contended background ram (~10 min active). Bead left open, uncommitted.

### CreatureGathererFX-fsgc.5 — verified integrated control (ready-for-review, verification only, no code change)
Fresh sound-on `make ram` (BUILD_DIR=build) on current dirty tree (pre-existing flag/give-lure/fxdata hunks accounted, none added): **29,444 flash / 1,929 static** (acceptance ≤29,546/≤2,160 ✓); 252 B flash free = **102 B above 150 reserve**; music catalog 178/0. Hashes: ELF `3dbb341a…9193`, HEX `756e2f78…31bd`, FX `af143ebd…c539` (unchanged since .1, no placeholder ranges). Checks: make test 6,117/0, testvm 13,745/0, world-script-profile-check valid (2060 slots/184 flags), test-open-bay PASS; device: test_save 529/0, test_save_flags 74/0, test_save_cuts 10,709/0, test_journal_boot 288/0, test_fossil_journey 28/0, test_scripts 104/0; audio-smoke 379/0 (underruns=0); painted stack min 353 B (mode), station 408, menu/growth 446, arena 599, shop 758. `../Open-Bay-Review/play.sh --check` OK ×4 before/after. Scripted walks kept (Move preserved in .2 profile). Limits: test_stack sketch profile not shipping ELF; Ardens only, no hardware. Doc: docs/planning/2026-12-28-open-bay-control.md §fsgc.5. Logs/ELF: build/studies/fsgc5/. Bead left open, uncommitted.

## fsgc.6 FX half — ready-for-review (2026-12-28)

Changed: `tools/check-world-script-profile.cpp` (kMaxTextPages 1024->1536, 38-byte-record comment),
`tools/tests/world-script-profile_test.cpp` (pages 0/1023/1024/1535 accepted, 1536 + offset-overflow
rejected, six-page Say), `src/engine/menu/DialogMenu.hpp/.cpp`, `src/engine/menu/DialogQueue.cpp`
(v2 slot resolution at push via one shared FxRead::bytes helper; marker/moreMask retired; draw streams
cached slot raster at `dialogPanels+align256(8+4*pageCount)+slot*384`), `src/vm/ScriptVM.cpp` (comment),
`tst/dialog_test.hpp`, `tst/script_tests/action_test.cpp`, `tst/fxdatatest/dialogs_test.hpp`.
Gen tool: `/Users/connorfranc/code/creaturegather/CreatureGathererTools/target/debug/cgfx-tools`
(0.3.0+g6020d794) first on PATH for `make gen`; packed dialogPanels.bin verified: 1022 pages, 1022 slots,
exactly one both-form page (83 -> slots 83/84). Isolation: pre-gen generated copies in
`build/studies/fsgc6/pregen/`; `build/studies/fsgc6/generated-delta.patch` (16,738 B; only
src/fxdata.h addresses, dialogPanels.bin, manifest.json vs pre-gen). Pre-existing dirty generated
headers preserved, not staged by this bead.

Checks: `make test` 6117 pass; `make testvm` 13747 pass; `make test-world-script-profile` pass;
`make world-script-profile-check` pass (2060 slots); `make verify-generated`, `make test-generated-libs`,
`make test-manifest` pass; `make fxtest-spike test_dialog.ino` PASS 47/47 + test_stack 10/10
(menu-chain headroom 424 B, stack headroom 340 B); `make fxtest-spike test_readcounter.ino` PASS 46/46.
Device dialogs prove both forms of shared page 83 vs independent raw-font reference (terminal bare,
continuing with baked marker), six-page dismissal, empty-queue untouched.
Resources (sound-on `make ram`, same tree): control (HEAD DialogMenu files) 29,444 B flash / 1,929 B static
(reproduces stated baseline); candidate 29,542 B / 1,942 B = **+98 flash / +13 static**, 154 B flash free
(just above the ~150 B reserve). Note: marker retirement alone did not net -96 B whole-image; v2 push
resolution (header cache + mapping read + slot shift) costs more than the marker draw saved. An
indexed16 variant measured 29,514 B but device test proved ArduboyFX readIndexedUInt16 returns garbage
for the >64 KiB dialogPanels address, so it was reverted in favor of 24-bit-safe FxRead::bytes.
Limits: no manual visual check (per rules); device coverage is test_dialog/test_readcounter/test_stack
only, not full fxtest-headless/final-gate (producer batch gate). Wall time ~11 min active (16:31-16:42 EST).

## 2026-12-28 Open Bay takeover and packed savings

Direct subagents prepared changes in isolation. Integrated early healing,
ferry return gates, Trail Club music, baked dialogue, music lookup, growth,
XP, duel assets, Seen Habitat, the Shellstone path and walking cadence.
See docs/planning/2026-12-28-packed-savings.md and the walk profile.
Stale door-size and sign expectations were corrected. Ran cache tests with
the native executable on PATH because overriding CGFX_TOOLS bypassed the
test shim. The first packed run left three padding bytes for a 34-byte
playtest tag. Aligned the final badge block and reran the full check.
Gate 20261228T222745Z-6780 passed with sound, 61 suites and 29,098 program
bytes, 1,928 static bytes. Suite report and compile-all passed. Only scoped
changes staged. Existing local map, guide, editor and trainer work remain.

## Open Bay save format and Trail Club stairs

Save v15 extends the snapshot to 176 bytes, ending at store offset 192.
Fixed two stale native fixture assertions for 30 flag bytes. The editor
verified all 19 generated checkpoints. Tested interrupted saves, journal
recovery, flags, trial access, held directions and the captain shortcut.
Conditional stairs previously hid a reachable boss from the compiler and
caused a downstream Shellstone reachability diagnostic. Following ordered
guard branches restored validation without relaxing the field check.
Gate 20261228T223938Z-80831, suite report and compile-all passed. Sound-on AVR
program 29,100 bytes and static RAM 1,936 bytes.

## Open Bay music, market, duel assets and last rest

Moved the music status into the right panel so Save stays visible. Updated
the root-frame assertion and fixed the audio fixture include, status region,
stream priming reads and save-resume cue handling. Kept the original Escape
row stride after a failed pixel comparison. With the market and toggle live,
the duel changes and resume fix reduced the sound-on build from 29,434 to
29,000 B for about 2.95 MB of added FX data. Frame 8,080 us, minimum stack
headroom 338 B. The audio fixture has only 19 B spare under its static cap.

Added the healer operations to compiler matches, the host allowlist and the
invalid-opcode fixture. The initial fresh-only and grass-free traversal checks
rejected real clinics. Check the rest landing after normal progression and
keep the field checks independent. The first gate exposed five outdated
journey home expectations. Verified clinic exits and split revisit setup. Gate 20261228T230519Z-24725, suite report and compile-all
passed with 29034 program and 1939 static bytes. Local logs are under
build/studies/fsgc40, fsgc46 and fsgc12.

## Open Bay battle feedback

Packed encounter and draw panels, XP reports and post-win lines. Retained
outgoing art during the result dwell. Fixed a mode fixture repeatedly retrying
a full stack and updated three route fixtures to acknowledge trainer replies.
The initial build left only 132 program bytes free. Dense trainer access and
bounded three-KO handling recovered 56 bytes. All 138 addresses matched.
Gate 20261228T231729Z-767, suite report and compile-all passed with 29508 program and
1936 static bytes. Focused logs live under build/studies/fsgc-battle.

## Open Bay travel and gathering

Native packed exterior and lobby previews cover the seven clubs. Verified
181 travel tiles, 13 Collection doors and 513 compact HUD frames. The Market
journey initially exceeded flash, so its five flag checks now share one
function. Changed the five post-defeat routes to walk out, including the
Fossil lobby where facing the exit no longer triggers travel. The scoped
house map required four matching zones. Two incidental gifts use basic lure
zero on the committed VM. The existing development tree retains random gifts.
The scoped build uses generated quest IDs for its own map. Rebuild saves
for the chosen content. Gate 20261228T232953Z-79323, suite report and compile-all passed at
29352 program bytes, 1936 static. Logs under build/studies/fsgc-walk.

## 2026-12-30 · CreatureGathererFX-ig2i · Open Bay review implementation

See [the illustrated changes](docs/reviews/2026-12-30-open-bay-implementation.html).
Direct Astra low workers and separate readers covered the December 29 review.
Both repositories have a local `review/ig2i` branch. The game starts from
4f7c6e1, the prior v15 content, and uses Tools 3707bad on f7e767e. Private
indexes keep the existing editor work off both branches. The working copies
and their previous branches remain available. No remote publication.

The recorded window runs from Dec 29 13:50 to the Dec 30 10:38 UTC handoff checks, including long gaps in the system clock. Individual worker clocks were unavailable. Each row records the
elapsed window from assignment to a logged integration check, including waits.
The one shared gate took 4,669 s by its clock. These intervals overlap.

| Child | What changed | Evidence | Elapsed to check |
|---|---|---|---|
| .1 | 40 jobs, 16 exhibits, first unfinished job, six island leads | cards2, script tests | 49 min |
| .2 | Page jumps, party HP, protected release and default Cancel | host2, test_collection | 49 min |
| .3 | Display names, journal, field advice, type and HP labels | host-names3, packed raster tests | 13 h 58 min |
| .4 | Escort, first partner, parcel, seven town handoffs, Fay and Dot | vm2, starter journey | 53 min |
| .5 | Boat warnings, route clues, region and room music | hints-audio, travel puzzles | 14 h 05 min |
| .6 | Favors, full stacks, tools, Guild and usable treasures | effects-vm | 14 h 15 min |
| .7 | Duels, trainer tells, growth kits, XP advice and result timing | xp-reason-host | 14 h 19 min |
| .8 | Offer history, saving receipt, Tower champion headline | effects-vm, arena tests | 14 h 15 min |
| .9 | Coastal atlas, safe Meadow path, club rooms, Rootheart and Orrery | final-directions, packed paths | 14 h 38 min |
| .10 | Integration, resource work, checkpoint package and evidence | signed-gate, signed-all, signed-picker | 20 h 45 min |

With the matching compiler first on PATH and CGFX_TOOLS unset, ran
`make doctor`, `make gen`, `make verify-generated`, `make test`, `make testvm`,
`make final-gate ARDENS="$ARDENS"`, `make suite-report`,
`make fxtest-compile-all ARDENS="$ARDENS"`, and
`make audio-smoke AUDIO_SOAK=1 ARDENS="$ARDENS"`.
Gate 20261230T043414Z-65972 passed 62/62 in Ardens. The host counts were
36,461 and 6,125 plus 16,833 VM assertions and 219 generated checks. All 64
ordinary sketches compiled. The audio smoke passed 590 checks and the extended
run passed 89 with zero reported underruns across eight tracks. The lowest
reported painted margin was 328 bytes in the field action. The player sample
reported 7,536 µs and the duel sample reported 8,252 µs. These are samples.

The control used 29,526 program and 1,945 static bytes. After a 29,708-byte
probe overran the limit, fixed-width cart labels, generated screens, compact
local hints and shared paths brought the build to **29,524/29,696 program
bytes and 1,920/2,560 static bytes**. That leaves 172 program bytes. The text
bank holds 1,364 of 1,536 pages. All 2,060 script slots, 240 story flags and
11 field sources passed the packed profile. Saves retain version 15.

The clean Tools branch passed `cargo build --offline -p cgfx-core --bin cgfx-tools`
and `cargo test --offline -p cgfx-core --no-fail-fast` with 736 passes and one
existing ignored live parity test. The existing unused U24 import warning remains.
A clean game source archive reproduced the combined image, runtime data, FX
header and fixtures byte for byte. `make test-playtest-saves test-playtest-picker`
passed there. Also ran the following checks from the game root.

```sh
node --test tools/tests/{battle48-screen,lure-book,lure-atlas,lure-plan,open-bay-roster,open-bay-contracts,playtest-guide,collection-effort,collection-progression,compendium-mock,regional-offers,campaign-data}_test.mjs
node tools/test-world-atlas.mjs
node tools/balance/build-lure-book.mjs --check
make playtest-saves
for f in build/playtest-saves/*.bin; do ./playtest.sh "$(basename "$f" .bin)" --dry-run; done
git diff --check
```

All 107 Node tests and 19 picker preflights passed. The packaged debug ELF
retains symbols and lines, with only the redundant debug range index removed.
Its loadable bytes match the shipping ELF and HEX. `./tst/ardens/checkpoint_boot.sh`
observed all 19 correct locations. Eighteen button replays captured 154 frames.
One walked from the west box to the healer and into Trail trial without a fight.
Headless Chrome and Firefox exited in the sandbox. A jsdom replay with fixed
map bounds traversed 377 stops over 98 maps and round-tripped section, general
and CPU pins. The previous annotation keys match. Hardware listening, physical
timing and an unguided human run remain open under ccss.1 and ccss.2.

Recovery notes for this batch follow.

- Early integration exposed stale menu, label, flag, guard and dialogue fixtures.
  Updated the crate and Heartseed checks, corrected the fixture assumptions and reran focused host, VM and Rust tests.
- Gate 041658 inherited an explicit compiler that displaced the manifest mock.
  PATH selection fixed it. Gates 042236 and 042341 found stale sign page and
  forced-grass assertions. Checks now cover the safe path and optional grass.
- Gate 042930 reported the new Saltwind sign missing from the Fossil interaction
  set and the offer screen reading one trio instead of four records. Updated the
  exact checks. The extra Node pass caught an old sign name and fixture travel
  total. Cross-checked the seven walks against packed tiles. The reduced source
  archive needed the existing battle gallery for its roster test.
- Retained evidence in `build/studies/ig2i` and `build/final-gate/20261230T043414Z-65972`.
  Reused the shared AVR and sibling Cargo caches. The cleanup preview selected
  about 3 MB in the active lane. No abandoned packing directory remained and
  the data volume had 14 GiB free. Existing unrelated experiments were preserved.

## 2026-12-30 · steo and dlr4 · Trials in either order

A blank v15 launch reproduced a false gate message by pressing the Trail
medal before talking to Pip. Corrected four puzzle receipts without moving
the gate checks or adding a flag. Seven packed-script fixtures now check both
orders. Program and checkpoint bytes matched the first ig2i package. Of 49
sampled input stops on the two blank runs only the medal frame changed.
The guide now traces 39 stops in seven rooms. It draws ring crossings
separately, shows when to press A, and includes 39 native Ardens screens.

- steo ran from 13:58 through 14:25 UTC, dlr4 from 14:09 through 14:25 UTC.
  Windows include overlapping orchestration. Independent workers reviewed
  scripts, traced the three groups of walks between 14:09 and 14:12, and
  prepared the seven host fixtures between 14:15 and 14:17. Individual CPU
  times were unavailable.
- Ran make gen, verify-generated, testvm, final-gate and suite-report.
  Gate 20261230T140803Z-61661 took 312 seconds. Clean source archive gate
  20261230T142004Z-37109 took 283 seconds. Both passed 62/62 suites, 36,461
  and 6,125 host assertions and 16,851 VM assertions. HEX, program bytes,
  packed data, header and generated fixtures matched across both trees.
  Flash 29,524/29,696 and static RAM 1,920/2,560. Retried the 64 ordinary
  sketches with fxtest-compile-all. Audio soak passed 89/89, zero underruns.
- Replayed the packaged ELF from the seven real entry tiles using throwaway
  saves with local trainers already defeated and puzzles fresh. All 288
  sampled positions matched across 499 moves, 14 ring jumps and 8 intermediate
  switch presses. Confirmed the seven captain greetings on screen. This
  isolates navigation and does not play the member battles.
- The original geometry check could only represent one warp. Extended the
  check for multiple warps, dynamic shutters, pressure order and all screen
  slots. All 109 Node tests, world atlas, lure book and 19 picker preflights
  passed. The DOM replay traversed all 98 maps and 377 steps, checked switch
  and warp rendering and retained every annotation key. No GUI or human
  playthrough claim. See build/studies/ig2i/steo-*.log and the two gate logs.

## 2026-12-30 · f0rp, mjo7 and d96d · Finding a second partner

- f0rp started at 14:22 UTC. Two parallel name edits finished around 14:23.
  The first script run caught a stale assertion for Tobin. The corrected
  16,851 checks passed by 14:27. The club still asks for May and Reed.
  Weaver Gia and Lio Penn handle the two Huskfield jobs. Intake Ned,
  Rigger Bev and Delver Jin now have distinct names. No trainer keys changed.
  All six renamed guide activities retain their previous storage keys.
- mjo7 started at 14:24 UTC. Worker checks ran around 14:28–14:29. The
  orchestrator verified the shipping budget by 14:30. The first position
  cache measured 29,602 bytes, leaving just 94. Keeping one shared
  openBagTab call path brought it to 29,536, up 12 from the previous build.
  Six volatile bytes remember three pairs of cursor and window positions.
  A freshly opened Bag clears them. The 35-byte shared cache and v15 saves
  are unchanged. An Ardens replay returned to Acorn after inspecting it and
  changing tabs. Both Acorn screens matched bit for bit. Closing and
  reopening started at the top, including a fresh visit to Lures.
- d96d was found in the blank launch checks and logged at 14:36 UTC. The
  orchestrator finished the tested guide changes by 14:38. All three first
  partners reached the west box with no spendable lure. The eight illustrated
  steps show a miss, a successful draw during a knockout, retained bait, KEEP,
  an empty slot and Party. The Collection detour now starts at the box for
  this stop and keeps the existing postgame approach. Controller replays
  also checked Escape and the safe return from Collection to Nellie.

The time windows overlap. Worker CPU times are unavailable. The shared
gate 20261230T143332Z-16888 took 313 seconds. The final clean archive gate
20261230T143855Z-78995 took 280 seconds. Both passed all 62 device suites
and 21,192 checks. Host totals were 36,474 and 6,125, plus the script suite
above. Program space is 29,536/29,696 and static RAM 1,926/2,560. The minimum
measured painted headroom was 322 bytes. The HEX, program payload, data,
header, generated fixtures and 19 checkpoints matched across builds.

Ran the same full gate and Node commands as ig2i, plus the focused Bag, stack
and shop stack suites, compile-all and the audio soak. The soak reported
zero underruns on all eight tracks. All 111 Node tests and the DOM replay
passed. Feedback keys match the earlier guide. Forty button sequences
reproduced 1,225 sampled displays and their locations. One wild replay now
met Ember, so the illustrated result explains the actual 3 and 21 HP changes.
The 29 field-note screenshots and the 47 new guide screens are native frames.
The seven trial fixtures isolate puzzle navigation. They do not substitute
for battles or an unguided full campaign. Human validation remains with
ccss.1 and ccss.2.

Evidence is under `build/studies/ig2i` in `mjo7-*`, `bag-*`, `d96d-*`,
`complete-replay.log` and `replays/`. The latter contains button sequences,
sample positions, frame hashes and a host Ardens checker. The retained
shared lane includes earlier studies and reports outside this change.
Budget and cleanup rationale are in f0rp. Temporary archive builds and
packaging copies can be discarded after delivery.

## 2026-12-30 · CreatureGathererFX-vp9e · Speed, field menus and battle feedback

The game and native packer branches are both `review/vp9e` based on `review/ig2i`.
The game commit identifies the matching Tools revision. Shared checkout work on
other features is excluded. Open `docs/reviews/2026-12-30-ordered-battle-playtest.html`
for 50 game screens, eight recorded sequences and the comparison rules.
Use `../Open-Bay-Review-vp9e/play.sh --checkpoint region_starter` to try Pip.

Overlapping wall times below are UTC. One lane handled builds and emulation.

- .1 (16:04–16:23) measured the sound-enabled battle slice at 28,442 program and 1,928 static bytes. Reused FX plates and compiler savings for the remaining screens.
- .2 (16:04–17:01) ordered hits and switches by 16 minus the species HP seed. Ties alternate. A knockout cancels the reply. The optional FAST_TYPE_WIN=1 build also cancels it on a first-acting matchup win.
- .3 (16:09–17:16) split hits into separate reveals and added the first actor, switch target and healing preview. Replaced an AVR-incompatible initializer list in the raster test.
- .4 (16:04–17:01) added MAKE LEAD with HP and save coverage, Collection and empty states, Compendium, quest and save feedback.
- .5 (16:09–17:15) added Bag, gathering, shop, Tower and reward panels including survivor XP and a lesson after a loss.
- .6 (16:04–17:15) aligned both duel models, the mock and balance tools. At level 16, 260,096 simulated one-on-one fights per rule yielded 7.75% one-hit rounds with Speed and 37.50% with --fast. Both had zero draws.
- .8 (17:25–17:57) optimized AVR Blit shifts. The scroll at (83,75) fell from 309,299 to 207,248 cycles. All 1,627 matched screens were identical. Across 30 routes the peak fell from 19.331 to 13.964 ms with zero overruns in 20,714 post-startup frames.
- .7 (16:35–18:07) verified the integrated release and debug package. The first gate (408s) caught three obsolete sign-page expectations. The corrected four-page checks passed (326s), then the optimized build passed (324s). The final isolated run took 290s including guide checks and saves.

### Reproduction and evidence

Use the paired packer and sound-enabled FX target. Logs are under `build/studies/open-turn/`.

- `make -j1 final-gate ARDENS="$ARDENS"` passed on the selected source tree in 279s, run 20261230T175202Z-38017. The 62 selected device suites passed 21,218 assertions. Host, world and VM counts were 36,618, 6,125 and 16,852. Minimum painted stack margin was 321 bytes.
- `make -j1 fxtest-compile-all` compiled 64 non-audio sketches in 92s. `make -j1 audio-smoke AUDIO_SOAK=1 ARDENS="$ARDENS"` passed 89/89 in 57s with zero underruns across eight track wraps.
- `make test-contracts` passed after correcting an outdated audio flag check. `make test-pack-parity` passed both comparisons after accounting for all 128 roster additions. `cargo test --offline -p cgfx-core --lib` passed 466/466 in Tools.
- The isolated Git metadata restored the revision check in the JS suite, which passed 212/212. See `verify-clean-docs.zsh` for the exact Node invocations. DOM tests exercised 98 pages, 377 stops, map coordinates, feedback, 50 cards and 672 clip samples. The operating system blocked a full browser screenshot. The seven trial replays used cleared local opponents and fresh puzzles.
- `make -j1 ram` used 29,258 of 29,696 program bytes and 1,933 of 2,560 static bytes. `FAST_TYPE_WIN=1` used 29,292 and 1,933. The combined cart image was 12,545,792 bytes. Both isolated firmware programs, FX inputs and 19 checkpoints matched the corresponding working outputs.
- The review ELFs omit .debug_aranges and correct relaxed AVR line offsets using linker markers. `map-program.py` checked all 3,174 and 3,177 surviving locations against identical program bytes. Ardens read 3,110 and 3,113 source addresses. Both launch paths booted all 19 checkpoints, retained distinct regular saves and isolated temporary saves. Packaged replay hashes and timings matched.
- Retained the control, release data, screenshots, timing summaries, release logs and branch inputs. Removed disposable pack copies, stale compiler objects and the 116 previewed Arduino cache entries. Coalesced identical old build copies on APFS after byte checks. The inherited build and Tools target fell to about 6.1 and 3.6 GiB, with about 10 GiB free. The parent bead records the inherited storage exception.
- Speaker listening and a first unguided trip through Meadow clinic remain human checks. No physical device run was claimed.

## 2026-12-30 UTC · CreatureGathererFX-6xrj · Habitat maps and World Map

Started at 18:31 UTC and finished at 19:50 UTC. The game and Tools use local `review/6xrj` branches based on `review/vp9e`. The selected game tree before this log was 71d334f47923. Tools tree f28a1e291d41 built the matching cart. Evidence lives in `build/studies/map-pin/`.

- Seen creatures open directly on the habitat map. Open a collected creature or known lure and turn right to page 2. Up and Down cycle sites. The world diamond and the local patch or interaction share a pulse. Each common lure keeps its station across the map, visitors and sources.
- The 128 creatures have 492 destinations. These include 327 species and area pairs on walkable encounter tiles, 114 box offers, 44 bait and tool choices, four quest gifts and three one-time first partners. The 14 lures add 38 station visits. The guide puts all 530 choices on real terrain with world coordinates for notes.
- The World Map is the first Key Item from a fresh start. B then Left still works. The pin head moves above or below a fixed dot. Hold A to peek. Interior pins use a surface entrance or the authored home landing. All 8,416 walkable tiles have distinct dots in their local crops. Spore Galleries uses its empty corner for the label to preserve all 46 walkable rows.
- Precomputed maps, 12-byte links cached over inactive menu rows and the existing exclusive parcel stages keep save v15 and the 30-row bag cache. Both programs grew by 140 bytes and static RAM grew by one byte. The layout has 89 map pages, 352 bytes of pins, a five-byte index per cell and 1,908 journal screens.

### Verification

- `cargo test --offline -p cgfx-core --lib` passed 467 tests. Built with `cargo build --offline -p cgfx-core --bin cgfx-tools`. The selected Tools executable was first on PATH for `make -j1 gen` and `make -j1 doctor` in an isolated game tree. The combined 13,625,344-byte FX image matched the checkout byte for byte.
- `make -j1 test testvm` and `make -j1 fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_lure_book.ino ARDENS="$ARDENS"` passed. The same spike with `test_world_bag.ino` passed. The final checks cover 206 journal and 167 world bag assertions, including seen-only access, held A, looping links and parcel visibility. All 16 combinations of the four hide flags bounded the key list at 30 rows. `make -j1 test-pack-parity` passed the positive and negative comparisons.
- During integration the old bank size and menu size guards caught layout changes. Updating the assertions to match the new directory and shared cache fixed compilation. The first offline export still assumed the old journal length. It now reads both map phases and both linked tabs through the cartridge directory.
- Gate 20261230T193316Z-31066 stopped after 255 s with 61 passing suites. The instrumented audio sketch exceeded flash by 160 bytes. Shortening 24 failure labels reduced it from 29,856 to 29,418 bytes with all assertions intact. `make -j1 audio-smoke ARDENS="$ARDENS"` passed 595 checks. The same command with `AUDIO_SOAK=1` passed 89 checks, including two wraps each on Overworld and Shellstone, with zero underruns.
- `make -j1 final-gate ARDENS="$ARDENS" FINAL_GATE_LOG_DIR="$w" BUILD_DIR="$fx/build"` passed on the corrected isolated tree in 273 s, run 20261230T194325Z-10700. `make suite-report SUITE_REPORT_LOG="$w/latest/check.log"` reported 62 selected suites passing 21,253 device assertions, with 320 bytes minimum measured stack headroom. The three host and VM totals were 36,631, 6,125 and 16,852. `make -j1 fxtest-compile-all` built 64 non-audio sketches in 97 s.
- `make -j1 ram FAST_TYPE_WIN=0` used 29,398 of 29,696 program bytes, and `FAST_TYPE_WIN=1` used 29,432. Both used 1,934 of 2,560 static bytes. Debug line addresses were corrected against linker markers with identical program bytes. Ardens resolved 3,118 and 3,121 addresses in 71 source files. Both launch modes booted all 19 saves from `make -j1 playtest-saves`. Launcher tests checked cache isolation, backups and temporary checkpoint cleanup.
- `node --test` passed 235 checks on the selected tree. See `verify-clean-docs.zsh` for exact arguments. The jsdom checks covered 98 walkthrough maps, 377 stops, 376 activity keys, three feedback destinations, all 38 box routes in both previews and 840 samples across ten replay clips. Browser storage keys are unchanged.
- The Ardens replays kept inputs and positions across 30 routes. Of 1,627 comparison screens, 18 changed on map, bag and journal views. All 20,714 sampled post-startup frames stayed within the 52 fps budget. The peak was 13.959 ms. The 19 checkpoints and fresh start supplied 1,680 pin frames. Additional temporary saves verified 3,864 frames in Spore Galleries. Creature #002 cycled through all three Sunken Works sites and #016 showed both phases in the tall room.
- Used one shared build lane and one disposable source snapshot under the recorded storage exception. The build peaked at 7.0 GiB with 336 MiB of owned evidence and sources. Removed 61 and 62 byte-identical cart copies after the two runs, previewed and applied make clean-build-artifacts, and retired the verified source archive. The shared build and original saves remain in place.
- The separate `Open-Bay-Review-6xrj` folder preserves earlier review saves and notebooks. Physical speaker listening and an unguided trip through Meadow clinic remain human checks.
