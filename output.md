# CreatureGathererFX session reports

Earlier work is in [Open Bay and trainer roster](docs/reports-archive/2026-12-20-open-bay.md).

## 2026-12-20 · 59kb.1 · Cleanup baseline

Three Luna surveys plus reference and hash checks, about two minutes. See the
[inventory](docs/planning/2026-12-20-cleanup/inventory.md). With sibling Tools
6769c74, make gen and make verify-generated passed. cmp matched the previous
cart. The isolated fresh overworld exporter reproduced 319 of 319 files.

## 2026-12-20 · 59kb.2 · Source map

Luna drafted the source guide. Orchestrator checked its links, tracked inputs
and FX/Tools paths. The documentation batch took about three minutes including
make final-gate 20261220T221241Z-40151 (156s) and make suite-report. All 53
selected suites passed with sound enabled for release, 29,316 bytes flash
and 1,845 bytes static RAM.

## 2026-12-20 · 59kb.3–4 · Data, maps and study assets

Luna agents and the orchestrator worked in parallel for about three minutes
before the clean build. The map archive excludes machine-specific sessions.
The two pre-existing incomplete Tiled experiments are documented in
[archive/world](archive/world/README.md). The live map and tile properties
did not change. Make test-open-bay and make verify-generated passed.

All 25 notes and seven review images matched their previous blobs. Checked
local links on the changed gallery pages and source guides. The fresh-world
exporter recreated all 319 outputs under build/studies, including complete
Tiled sets. The playground outputs matched. The environment exporter produced
the same output before and after the change except for the removed concept
alias. Some of its historical snapshots differ from a fresh export in both
versions, so they remain tracked. In total 138 duplicate gallery files
accounted for 4,174,559 bytes.

## 2026-12-20 · 59kb.5 · Reproducibility

From a fresh git checkout-index of the staged project, ran make gen,
make verify-generated, make test-open-bay, make final-gate and make suite-report.
Run 20261220T221803Z-77368 passed in 169 seconds. Host counts were 54,137
general, 346 world and 1,433 VM. All 53 selected suites passed, including
39 audio checks with no underruns or errors. Shipping flash remained 29,316
bytes and static RAM 1,845 bytes. Repeated make gen and make verify-generated.
The isolated index showed no tracked or unexpected untracked files changed.
Cartridge SHA-256 matched 2e8f755 throughout at
`04fbdd72818148961512f6e36dcd531a8ca86f038c1e9b8fdaece46079cdb3d7`.

The sibling editor's native Config and Store opened both projects with the
same 256×256 map, 465 tile properties, 254 scripts, two NPCs, one block and
64 creatures. All 222 Tools UI tests passed. Desktop verification remains
open. macOS Launch Services returned -10827 and direct launch aborted in
RegisterApplication during AppKit startup before the UI could be inspected.
