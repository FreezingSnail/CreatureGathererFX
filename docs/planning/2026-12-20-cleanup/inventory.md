# Cleanup inventory (2026-12-20)

## Baseline and scope

`git ls-tree -rl HEAD` reports 2,611 tracked files totaling 121,668,873 bytes (about 116 MiB). This is the tracked baseline; ignored build products are excluded. `cgfx-project.json` is the desktop editor entry point: it selects `maps/world_map.json`, `images/tiles.png`, `images/tiles-editor.png`, `images/npc_16x16.png`, `data/json/creatures.json`, and `data/{battle-presets,arena-demo,duel,beta-area}.toml`; generated and test-fixture output roots are `fxdata/generated` and `tst/fxdatatest/generated`.

## Active inputs: keep in place

| Family | Evidence and consumer | Disposition |
| --- | --- | --- |
| Game/runtime data | `cgfx-project.json` selects the JSON creature file and TOML contracts. Make recipes and runtime readers consume `data/`, `fxdata/data/`, and generated headers. `tst/src/parseCSV.hpp` still names `data/Creaturesheet.csv`; no tracked translation unit includes that header. | Keep selected inputs and retire the obsolete spreadsheet and parser group below. |
| World | Editor manifest selects `maps/world_map.json`; `maps/tiles.tsx` supplies tile properties and `images/tiles.png` is the map sheet. Runtime also has explicit world/area contracts under `data/`. | Keep live JSON, TSX, selected sheet and authored world/area data. Do not infer map semantics from similarly named PNGs or interchange exports. |
| Art | Manifest selects `images/tiles.png`, `images/tiles-editor.png`, and `images/npc_16x16.png`. `fxsprites.toml`, `open-bay-contracts.json`, and `tools/tests` also refer to `images/tiles_16x16.png`; `tools/export-lure-world-spike.mjs` reads it. | Keep all three editor inputs and `tiles_16x16.png` pending review of the tests/spike and sprite packer. Similar names are not proof of duplicates. Preserve source art files beside sheets when provenance is unclear. |
| Audio and packing | Make defines `data/music/source`, package inputs under `fxdata/data`, and generated manifests under `fxdata/generated`; firmware expects packed descriptors and assets. | Keep source inputs and descriptor order. Regenerate outputs only with matching Tools/compiler revision and compare hashes. |
| Tests/fixtures | `tst/`, `tools/tests/fixtures/`, and `tst/fxdatatest/` contain host and device tests, generated fixture headers, and intentionally malformed manifest cases. | Keep fixtures even when production search finds no reference; test harnesses and negative-case tests are their consumers. |

## Decisions after tracing consumers

- `data/EncounterTables.csv`, `data/movesheet.csv`, `data/CreatureGatherer Stat Sheet.xlsx` and `fxdata/data/opponents.txt` match the respective files under `archive/battle-legacy/` byte for byte. Retire the live copies. The game packs `fxdata/generated/opponents.txt`. Keep `fxdata/data/teams.txt`, which supplies labels to `tools/emit-rust-teams.sh`.
- The 32-row `data/Creaturesheet.csv` differs from the archived sheet only in the Item1 spelling at ID 21. The canonical JSON already has that spelling. Retire this sheet and its uncompiled parser together.
- Root `ardurpg.toml` points to the old JSON map. The only active documentation pointing at the TMX world is `docs/world-tile-assets.html`. Move the historical exports and associated test projects together outside live maps, repair relative paths and replace the gallery guidance. Preserve the original exports because the editor cannot reproduce their historical content from the current world.
- Keep the generated fixtures and headers currently tracked, including the version stamp. Keep ignored products under build, dist and fxdata/generated out of version control. Preserve the immutable music source binaries and the eight editable score examples.
- See [study inventory](studies.md) for gallery, mock and reference decisions. Retain negative-case test fixtures even when a production search finds no references.

The baseline compiler was cgfx-tools 0.3.0+g6769c741. Both `make gen` and `make verify-generated` passed. The regenerated cart matched the prior sound-enabled image byte for byte (SHA-256 `04fbdd72818148961512f6e36dcd531a8ca86f038c1e9b8fdaece46079cdb3d7`).
