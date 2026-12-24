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
