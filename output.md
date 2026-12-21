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
