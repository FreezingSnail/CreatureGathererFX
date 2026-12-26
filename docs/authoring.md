# Where to edit Creature Gatherer

Open [cgfx-project.json](../cgfx-project.json) with **Open project** in CreatureGathererTools.
Paths in the manifest resolve relative to its directory. Run the commands below from the FX root.

## Source map

| Change | Edit here | Check |
| --- | --- | --- |
| Terrain, scripts, NPCs and stamps | [World map](../maps/world_map.json) in the Map tab, [blocks](../blocks.json) in Blocks | Keep the editor's GameMap format. Use Tiled for interchange. |
| Collision and encounter properties | [Tile properties](../maps/tiles.tsx) | GID 0 is void. GID N displays frame N−1 on device and frame N in the editor. The largest GID is 1023. |
| Tile artwork | [Base](../images/tiles.png), [editor](../images/tiles-editor.png), [packed](../images/tiles_16x16.png), [NPCs](../images/npc_16x16.png) | Keep the editor's extra blank frame. The [habitat atlas](assets/habitat-tiles/atlas.png) is a validation input. |
| World rules and travel | [Starter area](../data/beta-area.toml), [other areas and rooms](../data/areas/), [encounters](../fxdata/data/encounters.txt) | Check [world authoring](../data/world-authoring.json), [asset catalog](../data/world-assets.json) and [Open Bay contracts](../open-bay-contracts.json). |
| Species, evolution and trainers | [Roster](../data/json/creatures.json), [growth](../data/growth.toml), [world map trainers](../maps/world_map.json) (Map editor **Trainers** tab) | Preserve species IDs. Use lowercase roster names for trainer/team-library slots. |
| Battles and items | [Duel](../data/duel.toml), [presets](../data/battle-presets.toml), [arena](../data/arena.csv), [consumables](../data/consumables.csv) | The arena generation script also reads the [team template](../fxdata/data/teams.txt). |
| Sprites, strings and layout | [Sprite inputs](../fxsprites.toml), [strings](../data/text/strings.txt), [pack layout](../fxlayout.toml) | Keep declaration order and case-sensitive filenames. Check the layout for raw binary inputs such as duelchart.bin. |
| Sound | [Music catalog and conversion](../data/music/README.md), [editable scores](../examples/music_authoring/README.md) | Keep immutable streams under data/music/source. FX requires sound. |

## Regeneration

Use the matching sibling compiler as described in the [build instructions](../README.md#generate-and-validate).

```sh
export PATH="$PWD/../CreatureGathererTools/target/debug:$PATH"
make gen
make verify-generated
make test-open-bay
git status --short
```

Change the inputs and regenerate. Stage tracked mirrors together, including
`src/fxdata.h`, generated flags and opcodes, `fxdata/battleEffects/Sprites.txt`
and `tst/fxdatatest/generated/` when affected. Keep `fxdata/generated/`,
`fxdata/Sprites.txt`, converted music, `build/` and `dist/` out of Git.
Keep intentional test inputs in `tst/` and `tools/tests/fixtures/`, including invalid examples.
Run the sound-enabled release checks in [AGENTS.md](../AGENTS.md) before landing a batch.

## Placement rules

Use lowercase kebab-case for new documentation and study folders. Keep the existing
Arduino names, generated symbols and compiler paths. Use `art/` for editable art,
`images/` for production sheets and `build/studies/` for disposable renders.
Keep gallery assets needed for offline browsing beside their documentation.
Keep historical notes and sprite reviews in `docs/archive/`, self-contained source
snapshots in `archive/` and the active battle reference in `mock/`.

Before retiring a file, check the sibling compiler and editor defaults, Make, CI,
tests, globs, gallery scripts and relative links. Reproduce derived files before
removing copies. Preserve unique sources and provenance.

## Verify a clean checkout

Start from a fresh FX checkout named `CreatureGathererFX` with the matching
Tools binary first on PATH. Use [the project setup instructions](../README.md#generate-and-validate)
and set `ARDENS` to the headless-capable emulator executable. Run the regeneration
commands above, then check the release and a second generation.

```sh
make final-gate
make suite-report
shasum -a 256 dist/fxdata.bin
make gen
make verify-generated
shasum -a 256 dist/fxdata.bin
git status --short
```

The two hashes should agree and Git should show no changes. Compare against
the prior cart with the same compiler revision, since the pack includes a
version stamp. Open the project manifest and inspect the world, tile palette,
block library and a script. Keep Tiled session files local. If work on a
study produces new files in source directories, check whether the gallery
needs them before staging. [Overworld exports](overworld-fresh.md) use a
shared Tiled layout and provide a local command for all nine variants.


## Trainers, flags and saves

Trainers are map-native (no CSV opponents file). In the Tools Map editor's
**Trainers** tab, author `GameMap.trainers` and the reusable
`GameMap.team_library` in `maps/world_map.json`: each trainer anchors to a
face tile and has ordered stages (first match wins). A stage carries a guard
(`when`: flags set/clear, captain-complete, defeated-row, location), face
text, an optional `before` page, a battle body (team key or slots with
species/level/custom move masks) or dialogue-only body, persona/rate, and
win text plus win flags; `revisit` text is shown once that stage's row is
defeated. Validation (editor diagnostics and compile) rejects dangling
flag/creature/team keys, duplicate keys, contradictory or unreachable stages,
missing fallback, self-locked guards, captain teams that are not exactly 3
slots, levels outside 1..=31, empty/duplicate custom masks, and persona/rate
out of bounds. `make gen` resolves every trainer and team-library entry into
one packed catalog: world trainers take dense save rows in sorted-key order
(rows 0..96 initial battles), captain rematches are appended (rows 97..103),
and team-library entries follow as packed-only rows that own no save bit.
Presets, the arena demo, duels and market bouts bind by battle/trainer key.
Selector/playtest saves and checkpoints are rebuilt against this catalog on
generation, so a new save is required after the cutover (see Save below).

### Flag budget (fixed shipping allocation, no lexical renumbering)

Generated flag bits are pinned; new trainer flags allocate lexically from
bit 22 and are never renumbered into the pinned range:

| Bits | Meaning |
| --- | --- |
| 0 | `flag_beta_complete` |
| 1 | `flag_gift` |
| 2 | `flag_lesson` |
| 3 | `flag_started` |
| 4..10 | captain-complete flags (Shellstone, Huskfield, Dewcap, Market, Crystal, Fossil, Reliquary) |
| 11 | hook flag (reserved in the fixed allocation) |
| 12..14 | `flag_arena_market_0/1/2` |
| 20, 21 | `flag_signal_bell`, `flag_heartseed` (objectives) |
| 22..47 | new trainer-authored flags (lexical allocation) |

That is 22 flags currently defined (bits 0..=21 as generated). The captain
bits 4..10 double as the BattleFlow XP masks (bits 4..9 in the XP-mask
table); an independent guard fails generation if any allocation would move
them. Exhaustion past bit 47 fails naming the flag.

### Save layout (SAVE_VERSION 12)

`SAVE_VERSION` is 12 (`src/save/SaveFile.hpp`). Trainer defeat bits live in
the 16 `defeated[...]` bytes: rows 0..96 are the 97 initial battles and
rows 97..103 are the seven captain rematches (crystal 97, dewcap 98,
grotto 99, huskfield 100, market 101, shellstone 102, trail 103). Chest
bits start at 128 (`CHEST_BIT_BASE`); row 255 is the absent-trainer
sentinel and is never a save bit. Selector saves/checkpoints are rebuilt by
generation. Version 12 reserves snapshot bytes 2 through 17 for 128 story flags. Gathering
visits are transient. Start fresh with version 12 or use a regenerated
checkpoint. Interrupted saves still recover within this version. See
[trainer-rematch balance research](trainer-rematch-balance.md) for the
rematch teams and measured win rates.

## Illustrated bag

Edit the eight [consumable notes](../data/text/consumable-flavor.md) and the
fourteen [lure notes](../data/text/lure-flavor.md). Keep numbered headings in
order. The zoom view wraps notes to five lines of 15 characters. Lure notes
also have to fit the book layout below. The compiler reads names and tiers from
`data/text/strings.txt` and effects from `data/consumables.csv`.

Use opaque 48×48 monochrome PNGs in `images/consumables/00.png` through
`07.png`. Run `make gen` after edits. The cart contains both list and detail
art. In the world bag, press A to inspect, left or right to browse, and B to
return without spending an item. Battle healing uses its own picker.

## Compendium

Edit [creature notes](../data/text/compendium-flavor.md) in roster order. Keep
one numbered heading per species. Creature and lure notes must wrap into
five lines of 15 characters beside the portrait. The map comes from the
packed world, with regions calculated from encounter, station, field and
evolution data. Run `node tools/balance/build-compendium-mock.mjs` after
`make gen` to refresh the browser mock.

### Lure book

Edit [lure-flavor.md](../data/text/lure-flavor.md) like the creature notes.
Keep each number and name aligned with LureTypeNames in data/text/strings.txt.
The 48×48 opaque portraits in images/lures are numbered 00 to 13 in book order.
The compiler checks the note lengths during generation.

[Wild sources](../data/lure-sources.toml) list region, species, chance and tier.
[Station rules](../data/lure-routes.toml) specify ordinary replacements, special
destinations and DRAW visitors. The original four station columns still use
Spirit, Water, Wind and Earth internally. In the game these are Bell, Sponge,
Dandelion and Acorn. Specials occupy inventory slots 12–21.

Run `make gen` to rebuild the game and `node tools/balance/build-lure-book.mjs`
to refresh the offline preview. Its pages come from the packed cart. Verify
sources and navigation with `node --test tools/tests/lure-book_test.mjs`.
