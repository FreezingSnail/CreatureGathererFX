# CreatureGathererFX session reports

Earlier work is in the [flash and campaign report](docs/reports-archive/2026-12-20-reserve.md).

## 2026-12-21 · 0r6h · Compendium history

Version 6 keeps one history byte per species. The compendium counts all
species ever owned and derives the additional C mark from the live store.
The guide offers a separate goal of keeping one of each kind.

The larger snapshot exposed stack pressure in device fixtures. The journey,
collection and station tests reuse the checkpoint buffer. The field-source
test reuses one record across checks. Its field and fishing paths measured
242 and 235 bytes free against the 219-byte minimum.

Gate 20261221T144848Z-57267 passed the 52 ordinary suites. The audio
test used 2,161 bytes of static SRAM, one byte above the limit. Changing
the result music selection had no effect and was discarded.

Moving the test shop table into program memory saved 24 bytes of static
SRAM. Audio smoke passed all 347 assertions at 2,137 bytes of static SRAM.
Gate 20261221T145404Z-85742 passed all 53 device suites in 153 seconds.
Host, world and VM passed 62,704, 346 and 1,547 assertions. The shipping
build uses 29,696 bytes of flash and 1,910 bytes of static SRAM.

## 2026-12-20 · 4gvk · Sound-enabled gameplay profile

The [profile and reproduction notes](tst/ardens/README.md) cover the
unmodified shipping image at 6639f03. About five minutes of local
orchestration and probe development, no worker edits. Two runs of roughly
one minute wall time each produced identical results on all 24 laps.

`bash tst/ardens/soak.sh` ran for 649.001 simulated seconds. There were
43 battles, 24 saves, four reloads, zero underruns and zero decoder
errors. Longest active gap was three ticks. The test rejected an altered
HEX before launch. Initial fixed-duration movement overshot turns, so the
driver now releases direction buttons on tile changes. A piped RAM report
hit SIGPIPE when head exited. The complete `make ram-report` succeeded
with 29,342 flash and 1,846 static RAM. No game code or FX assets changed.

`make test-contracts` passed. Human play and physical hardware remain
open under ccss.1 and ccss.2.

`make final-gate` passed in 156 seconds, run 20261221T023920Z-68381.
`make suite-report` confirmed 53/53 selected device suites. Host, world
and VM checks passed 62,538, 346 and 1,542 respectively.

## 2026-12-20 · ccss.3 · Section playtest save generator

Added `tools/playtest-saves.cpp`, `tools/tests/playtest-saves_test.sh`,
`make playtest-saves` and `make test-playtest-saves` (run by `check` after
`gen`). Generated 16 labeled 32KiB current-v5 seeds and one shared
`build/playtest-saves/catalog.json` through the real host save sequence
(`FlashBackendFake`, `Compaction`, `SaveFile`, `Journal`), with party
HP/exp/attack masks from real packed cart data and spawn walkability from the
packed raw map. `make playtest-saves` reported 16/16 verified;
`make test-playtest-saves` passed determinism/catalog/error paths and
`make test-contracts` passed. A soak-style Ardens probe booted the baseline
shipping HEX/data with all 16 seeds in-memory: 16/16 PASS (state, location,
live flags, defeated/opened bytes, party species/level/HP), 4.566 s measured
wrapper time, no Ardens or user-save writes. Fresh reviewer: APPROVED.
Batch `make final-gate`/suite-report and local commit deferred until ccss.4.

## 2026-12-20 · ccss.4 · Isolated section-save picker

Added root `playtest.command` (no-arg native osascript chooser; CLI
`list`/`show`/`launch <id> [--dry-run]`), `tools/tests/playtest-picker_test.sh`,
`make test-playtest-picker` (run by `check`), and `docs/playtest-saves.md`
linked from README. The picker validates the shared
`build/playtest-saves/catalog.json`, seed size/SHA, audio-on shipping hex/ELF,
FX data/save/header layout and source freshness, then launches Ardens foreground
on fresh scratch copies: data copy with a unique tag only in trailing page
padding (878,777 bytes, 71 padding; offsets 0xf21700/0xff8000 unchanged) and
raw `.bin` seed copy, so each launch has a unique `game_hash` and no stale
`absim_<hash>.save` auto-restore. It never writes seeds, dist, real saves or
Ardens user data; scratch cleans on success and is kept on failure.

`make test-playtest-picker` passed fixture coverage (cancel, paths with spaces,
invalid ids, dry-run, exact 5 args, repeat uniqueness, cleanup/failure
retention, fail-closed stale/missing/audio-off/padding, generated-music
staleness exemption). `make test-playtest-saves` and `make test-contracts`
passed. Canonical picker capture run from a non-repo cwd with fake ARDENS
wrapper produced 18 launches (all 16 + two pre_final_captain repeats) and one
dry-run from `/`: 18/18 Ardens emulator boots matched catalog live
state/location/flags/defeated/opened/party; distinct hashes for repeat launches
vs untagged, expected auto-saves absent, cross-hash savedata rejected, protected
inputs and Ardens Application Support unchanged. Fresh reviewer: APPROVED.

Batch `make final-gate` + `make suite-report` and local commits recorded next.

Batch verification after ccss.3+ccss.4 edits: `make test-contracts` passed all four
contract suites. `make final-gate ARDENS=...` passed in 154 s check + 1 s RAM,
run 20261221T040547Z-48873 (53/53 selected device suites PASS incl. audio smoke
347/0; host 62,538/0, world 346/0, VM 1,542/0; FX data manifest/generated
checks PASS). `make suite-report` confirmed 53/53, run status PASS, shipping
29,342/29,696 flash and 1,846/2,560 static RAM, packed image hash unchanged.
Post-gate canonical picker dry-run from `/` passed with default ARDENS path;
list returned 16 rows; no scratch left; generated seeds/catalog remain under
`build/playtest-saves/`.

## 2026-12-22 · 1hu6 · 128-species runtime and compiler support

Runtime species count now follows generated 48px front/back sprite pairs;
generated frame metadata is 16-bit so 256 frames can represent 128 species.
The 152-byte snapshot and v6 byte layout remain unchanged: ids 0..63 retain
their byte-for-byte 0/S/O entries, while expanded builds store id+64 seen in
bit5 and ever-owned in bit7 of the corresponding legacy byte. Compendium
navigation and totals use the active generated count and render three-digit
counts. Tools accepts contiguous 0..127 rosters, derives encounter validation
from the selected roster length, and emits frame count constants wide enough
for 256.

Evidence: `make gen` and `make verify-generated` passed; `cargo test --locked
-p cgfx-core` passed (386 unit tests and all integration suites, one parity
suite intentionally ignored). Shipping `make test` passed; the 128 fixture lane
`make test CPPFLAGS='-I. -DCGFX_DUEL_BATTLE -DCGFX_SPECIES_COUNT=128'` passed
62,915 host assertions (the 64-species run passed 62,710) including IDs
0/63/64/127, invalid 128/255, recruitment, save/reload, full compendium
navigation and three-digit counters. The production packed image is 912,896 B
(SHA256 d25a89e921cae95f0a3b42c854870c7a9f200744432647f7ab8810e3d978e36a).
Focused
`make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_save.ino` passed save
526/0 and stack 10/0; worst frame 2,268 µs, named stack headroom 378 B (mode
transition), 409 B (station), 467 B (growth/menu). Shipping `make ram` reports
29,696/29,696 B flash (0 B effective reserve), 1,910/2,160 B static RAM (250 B
project-budget free). This meets the hardware limit but misses the project’s
~150 B flash reserve by 150 B; 128-species AVR image measurement is still
blocked on resolving that budget shortfall. No production species or placeholder
assets were added.

## CreatureGathererFX-yt82 · offline balance testing
Local implementation and study ~8 min including experiments. Three sweep tests,
six duel parity checks and jsdom score comparison passed. Chrome exited 134.
Gate 20261223T043422Z-48998 failed in generation (installed cgfx-tools rejected
existing item1 in opponents.csv). Using sibling target/debug first on PATH and
the Ardens binary under code/arduboy passed 20261223T043434Z-49828 in 160 s.
Reports in build/studies/balance, no game data edits.

## CreatureGathererFX-xzcz · party simulator
Luna implemented the engine, root integrated tournament and offline UI.
About 10 min elapsed including repeated study runs and gate (168 s).
20 focused and parity tests passed. All six reports reproduced byte-identical
JSON and passed jsdom controls. Gate 20261223T151524Z-19525 passed with sibling
target/debug cgfx-tools and Ardens under code/arduboy. Reports under
build/studies/teams*/. Removed duplicate JSON snapshots. 60 GiB free.

## CreatureGathererFX-hmjb · voluntary switch damage
Luna implemented the switch rule and focused tests. Root aligned the bonus mock
and simulator, optimized the shipping damage and KO path and ran validation.
About 7 min including 158 s gate. Initial 29,744 B and corrected 29,708 B builds
exceeded flash. Half-unit damage plus shared resolution and guaranteed living
outgoing slot reduced the final build to 29,532 B, 1,910 B static RAM.
64 JS tests, 150 switch matchups and gate 20261223T153321Z-79040 passed
with sibling target/debug tools and code/arduboy Ardens. Evidence in
build/studies/switch*.log. 60 GiB free. Test package build/CreatureGathererFX-Switch6.arduboy.

## 2026-12-23 · 3lds and 1hu6 · level 24 and the 128-species roster

Luna implemented the duel and progression changes, save handling and
regressions. Root integrated the trial roster, habitats, real sprites, Tools
contracts, JS reports and firmware size optimizations. The 128-species build
supersedes the earlier 64-species capacity checkpoint. The packed acquisition
check finds 102 direct recruits plus 26 additional species via evolution.
Parties still have three slots. Win/trade/switch base damage stays 14/6/6,
chip drops to 2. HP growth after level 8 is halved, rounded up.

Initial shipping builds exceeded flash. Moving name widths to the cart and
using indexed reads reached 29,540 B but caused extra reads during offer
rendering. Restored read-free name widths with two glyph counts per flash
byte, used indexed single-byte reads and a bounded XP threshold scan.
First gate 20261223T175600Z-66421 found old 64-species and level-31 packed
expectations. Gate 20261223T175717Z-80861 caught the extra menu reads and
stale HP, kit, combat, trainer and offer fixtures. Focused reruns caught a
missing LevelCurve include and a gathering fixture invalidating a committed
enemy move. The swap checks both legacy and encoded HP against current max.

100 JS tests passed. The sibling cgfx-core test run hit a temporary font PNG
decode failure in arena_demo under parallel execution. Serial rerun passed
652 tests with one ignored. Used the sibling target/debug cgfx-tools and the
headless Ardens under code/arduboy. Evidence in build/studies/l24-*.log.

The corrected UI suites passed 60 and 78 checks. Full final-gate
20261223T180406Z-18505 passed (157 s check, 1 s RAM), including generation,
62,954 host, 346 world and 1,547 VM assertions, 16 playtest checkpoints and
Ardens. Shipping flash 29,542/29,696 B (154 B free, +10 B vs Switch6),
static RAM unchanged at 1,910 B. Stack headroom 378 B. Cart 993,536 B.
Verified build/CreatureGathererFX-Level24.arduboy against the shipping HEX,
960,649 B data and 32,768 B blank save. 59 GiB disk free.

## 2026-12-23 · 9130 · Wild XP and campaign pacing

Luna implemented the per-survivor award, captain reference and growth
changes in about 7 min. Updated the spec, campaign atlas and test fixtures.
Old fixed-XP assertions failed initially. The first four make ram builds
used 29,866 / 29,762 / 29,768 / 29,784 B. Resolving evolution before
loading stats fit at 29,680 B. Gate 20261223T191512Z-7735 passed in 159 s
but left only 16 B. Link flag trials did not help. Compiling audio builds
with -fno-tree-loop-im reached 29,600 B. Combining award writes and
scanning the captain bits reached 29,566 B. Sharing species loading across
wild, stored and trainer creatures reached 29,492 B. Measurements in
build/studies/scaled-{link,opt}.txt and xp-{compact,shared}.log.

make test-spec passed. 82 node tests passed including 4,608 C++ vs JS
award comparisons. See build/studies/scaled-js.log. Rebuilt the report
with node tools/balance/progression.mjs --html build/studies/progression.html
--xp-study >build/studies/xp-study.md. node build/studies/check-atlas.cjs
passed map, scenario, party and reward controls for 97 locations.

make final-gate ARDENS="$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens"
passed 20261223T192146Z-53078 (220 s checks, 1 s RAM). Used sibling
CreatureGathererTools/target/debug first on PATH. 62,952 host, 346 world,
1,547 VM, 16 save checkpoints and 53 Ardens suites passed. Growth 42/0,
win XP 37/0 and audio 347/0 with zero underruns. Shipping 29,492 B flash
(204 free, 50 B smaller than Level24), 1,910 B static RAM (650 free).
Verified build/CreatureGathererFX-ScaledXP.arduboy against shipping HEX,
960,649 B cart data and 32,768 B blank save. About 19 min elapsed from
claim including worker and both gates. Build 2.1 GiB, disk free 56 GiB.

## 2026-12-23 · o3km · Campaign battle research

Astra Low added campaign combat. Luna built the data join and audited
recovery. Parent verified packed trainer kits, added gathering, campaign
runs and paired controls. About 8 min elapsed including concurrent workers
(about 2 min). Research only. No changes to firmware or game data.
node tools/balance/campaign.mjs 5000 >build/studies/campaign.md
ran 14 cases. Snapshot and recommendations in
docs/reports-archive/2026-12-23-campaign-battles.md. The progression
--html output compared byte-identical after route extraction.
node --test tools/tests/{team-engine,campaign-data,collection-progression,team-tournament,balance-sweep,battle-teams,battle-duel-spike,battle-team-permutations,battle-design-spike-matrix}_test.mjs
passed 70/70 including compiled damage parity and packed roster checks.
No AVR gate for this offline tooling study.

## 2026-12-23 · zsoh · Three-member captains

Recorded three creatures for every mainland captain in design section 7.
Astra Low screened all seven teams. Luna screened Trail separately and
audited trainer support. Initial Trail tests mixed up defense and attack
types. The corrected study changes only moves. Dewcap initially gave
68.4% player wins with injuries. Replacing its partners and validating
on new seeds reached 79.6%. All seven carry cases met their targets.
Rested Trail, Dewcap, Market and Grotto exceeded theirs. No game edits.

node tools/balance/trail-study.mjs and node tools/balance/captain-study.mjs
produced the tables archived in docs/reports-archive/2026-12-23-captain-trios.md.
5,000 paired runs per case after selection. Workers passed 23 JS tests
covering captain-study, campaign-data and team-engine. make spec and
make test-spec passed, plus 3 game-design-spec tests. About 7 minutes
elapsed including concurrent study work. No AVR gate for offline research.

## 2026-12-23 · ghre · Player parties and regional recruitment

Recorded the regional recruitment goal in section 7. Luna traced baseline
party composition and local lure sources. Astra screened recruits on
500 runs per candidate and verified picks on 3,000 separate paired runs.
The original policy stopped gathering at three, leaving 99.1% of final
parties with only the starter and Trail recruits. All six transitions
had a useful station recruit. BorerBit pushed Huskfield to 99.5% wins
when leading. Station travel and lure acquisition time remain unmodeled.

node tools/balance/player-parties.mjs 5000 50000
node tools/balance/regional-study.mjs >build/studies/regional.md
The latter was identical after correcting lure odds to be per wild foe.
Reports archived under docs/reports-archive/2026-12-23-{player-parties,regional-recruits}.md.
make spec and make test-spec passed with 3 spec tests. Astra ran 37/37 JS tests
across player-parties, regional-study, captain-study, campaign-data,
team-engine and collection-progression. Research only. No AVR gate.
Luna corrected two initial fixture mismatches for lure group 0 and
field-source overlap. node --test tools/tests/regional-offers_test.mjs
passed 3/3. node tools/balance/regional-offers.mjs produced the station
report. Total elapsed about 8 min including parallel worker time.

## 2026-12-23 · tsxp · Regional balance review

Astra Low measured Huskfield alternatives and repeated rotation across
3,000 paired campaigns per policy. Luna tested Bell on 5,000 paired
campaigns per treatment and reviewed optional hint placement. The early
Bell smoke check shared the roster with foes. The corrected run isolates
player-only changes using a study copy and counts offers before draw success.
No firmware edits or AVR gate. Research results and recommendations are
in docs/reports-archive/2026-12-23-regional-balance.md.

node tools/balance/bell-study.mjs 5000 160000
node tools/balance/huskfield-study.mjs >build/studies/huskfield.md
node tools/balance/rotation-study.mjs >build/studies/rotation.md
node --test tools/tests/{bell-study,rotation-study,huskfield-study,regional-study,regional-offers,captain-study,player-parties,campaign-data,team-engine,collection-progression,team-tournament,balance-sweep,game-design-spec}_test.mjs
57 passed, 0 failed. Evidence in build/studies/regional-review-tests.log.
About 10 min elapsed including parallel worker runs and review.

## CreatureGathererFX-rvtb · collectible lure design and atlas

Proposed 14 lures across 38 visits. All 128 reachable, nine exclusive secrets.
Offline docs/lure-atlas.html and docs/lure-routes.md use the same plan.
node tools/balance/build-lure-atlas.mjs
node tools/balance/build-lure-atlas.mjs --check
make spec && make test-spec
node --test tools/tests/{lure-plan,game-design-spec,regional-offers,collection-progression,open-bay-roster}_test.mjs
24 passed, 0 failed (build/studies/lure-tests.log). Initial spec sync failure
during concurrent edits cleared after regeneration. Chrome headless exited
without a screenshot. jsdom smoke passed navigation, filters, search and 38
rows after correcting stale details. Visual layout unverified.
About 7.5 min elapsed including parallel worker runs (~6 min window),
focused checks under 5s. Design and JS only, no firmware gate.

## CreatureGathererFX-d2a5 · route poster
node tools/balance/build-lure-atlas.mjs
node tools/balance/build-lure-atlas.mjs --check
node --test tools/tests/lure-plan_test.mjs
6 passed. Fixed initial missing newline in generator and white sprite contrast
after rendering with scratch Sharp. XML checks found 126 portraits (14 chain
cards plus 28 common trios) and 11 releases. About 100s elapsed including
parallel worker setup (~45s), checks under 2s. No firmware changes.

## CreatureGathererFX-lwdy · planting study
node tools/balance/plant-access.mjs
node tools/balance/plant-effort.mjs
node --test tools/tests/{plant-access,lure-plan,regional-offers,campaign-data,collection-progression,open-bay-roster}_test.mjs
34 passed, 0 failed. Both collections retain 128 species. Conelet trial restores 22 repeatable catches.
Control make ram BUILD_DIR=/private/tmp/plant-resource-study-1223/build
Variant cd /private/tmp/plant-avr/CreatureGathererFX && make ram BUILD_DIR=build
29,492→29,092 flash and 1,910→1,899 static RAM. No FX repack or gameplay smoke.
Initial wrong sketch directory and stale draw lookup / missing LureStation declaration corrected.
Accidental recursive scratch copy interrupted and removed after exceeding 5 GiB scratch budget.
Evidence in build/studies/planting (540 KiB, ELFs, logs and checked patch against 1919c86).
Shared build 2 GiB, 56 GiB disk free. About 8 min elapsed, parallel workers ~7.5 min
including AVR builds, JS checks ~1s. No changes to shipping sources or game assets.

## 2026-12-23 CreatureGathererFX-1be4 — retire planting
Base bb03c80. Seven regional signs, GATHER Fine Water from Conelet, v7 fresh saves.
Tools 7b85f6f was built just before commit (version string still g637f1d58).
Used PATH="$PWD/../CreatureGathererTools/target/debug:$PATH", make doctor READY,
make gen, make test-spec, node tools/balance/build-lure-atlas.mjs --check,
node tools/balance/plant-access.mjs (128, 22 repeatable fish, 28 live routes).
node --test tools/tests/{plant-access,lure-plan,game-design-spec,open-bay-contracts,open-bay-roster,world-catalog,regional-offers,collection-progression,regional-study,bell-study,captain-study,rotation-study,huskfield-study,campaign-data,player-parties,team-engine,team-tournament,balance-sweep,pocket-props,battle48-screen}_test.mjs
111/111 in 0.9s. make playtest-saves 16/16, ./playtest.command launch starter_gather --dry-run passed.
Fixed stale fixture symbols, dialogue offsets, journey inventory and render assertions.
make final-gate ARDENS="$ARDENS" runs 231517Z and 231626Z failed on obsolete plot landmark
checks then box/cut stack pressure. Reused saveState and isolated large frames.
make fxtest-headless FXTEST_INOS="tst/fxdatatest/test_box_commit.ino tst/fxdatatest/test_save_cuts.ino"
and final gate 20261223T232151Z-84681 (165s) confirm 337/337 box, 8526/8526 cuts.
make suite-report 52/52 Ardens plus audio smoke 347/347. Flash 29492→28940,
static RAM 1910→1897. Retained build/studies/planting/shipping.{elf,patch},
suite.log, shipping-access.txt and baseline.elf. No physical hardware run.
make fxtest-compile-all passed 54 silent suites in 80s. make clean-build-artifacts
preview then CLEAN_APPLY=1. Build 2 GiB, evidence 1.4 MiB, 55 GiB free.
Elapsed ~21 min including parallel workers (~16 min through save diagnostics),
3 gate attempts (~6 min total), orchestration and checks overlapped.

## 2026-12-23 CreatureGathererFX-sq0f — Compendium lure mock
Base 766b870. Standalone docs/lure-book.html, Pearl review screens and
tools/balance/build-lure-book.mjs. No firmware or game content changes.
node tools/balance/build-lure-book.mjs --check passed against the packed cart.
Chrome launch closed and Firefox headless produced no screenshot. Used
NODE_PATH="$PWD/build/studies/atlas-render/node_modules:$PWD/../CreatureGathererTools/ui/node_modules"
with node build/studies/book/render.cjs and node build/studies/book/input.cjs
to test 14 entries, 38 routes, three sample saves, key and button events,
discovery locks and alternate sources. Inspected four native 128×64 screens
and enlarged Pearl sheet. Browser layout unverified. Shared build 2 GiB,
scratch 52 KiB and 55 GiB free. Astra reviewed design constraints in parallel.
make final-gate ARDENS="$ARDENS" with local tools passed 20261223T233945Z-50574,
168s, make suite-report 52/52, flash 28940 and RAM 1897 unchanged. Mock and
review ~9 min including local harness, gate overlapped the last checks.

## CreatureGathererFX-eav3 — Lure portraits
Mock only. Added 14 monochrome 48×48 charm portraits and refreshed the Pearl
screens. node tools/balance/build-lure-book.mjs --check passed. With NODE_PATH
as above, node build/studies/book/{render,input,portraits}.cjs (run separately)
passed the JS DOM checks including 74 source selections. Reviewed native and
enlarged screens plus the contact sheet. No browser or on-device mock test.
make final-gate ARDENS="$ARDENS" 20261223T235522Z-3675 passed in 150s,
make suite-report 52/52. About 5 minutes total, no worker dispatch.
Shared build 2 GiB, scratch 88 KiB, 55 GiB free.
