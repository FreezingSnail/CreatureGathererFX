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


## NPC roles

Give each resident a primary role. These are writing categories in the map scripts.

| Role | What the player gets | Example |
| --- | --- | --- |
| Required | A reliable next step in the campaign, with a reminder on return | The guide at (81,77) gives the starter lure and points west |
| Hint | An optional, specific action to try | The net house host at (27,178) recommends a Sponge on the west jetty |
| Item | A gift and a different conversation on later visits | The line winder at (10,173) and net mender at (26,173) |
| Lore | Local stories that can change with events | The two families at (13,173) and (29,173) react to the Signal Bell |

### NPC artwork

Keep a one-pixel white rim around each silhouette and leave the rest
transparent. The masked [guide and boss sheet](../images/npc_16x16.png)
also supplies the guide tile. [Town residents](../images/town-npcs_16x16.png)
use eight frames in GID order 54, 132, 149, 162, 225, 250, 269 and 342.

After editing either sheet, run `node tools/town-npc-tiles.mjs` and
then `make gen`. The map renderer draws a whole opaque tile, so the tool
composites those frames onto black for the base, editor and packed sheets.
Use `node tools/town-npc-tiles.mjs --check` to check the rim and sheet parity
without writing files.

### Town visits

Each doorway leads to a hint, an optional gift, local news and an object to
inspect. Open Bay requires a Trail win. The other visits are available when
the player reaches that town. Coordinates use the world map grid.

| Town | Visit | Door | Arrival | News changes after |
|---|---|---|---|---|
| Open Bay | Line Winder’s House | (63,72) | (11,177) | Signal Bell |
| Shellstone Bay | Net Mender’s House | (27,72) | (27,177) | Signal Bell |
| Huskfield Village | Press House | (35,25) | (11,193) | Huskfield win |
| Dewcap Grove | Spore Nursery | (81,24) | (27,193) | Dewcap win |
| Market City | Collections Office | (191,108) | (43,193) | Market win |
| Crystal Cavern | Lens Workshop | (183,146) | (59,193) | Crystal win |
| Fossil Grotto | Cast House | (121,71) | (83,193) | Fossil win |

Face the door and press A. The arrival faces the host. Talk for a hint
or walk north to the back room. The exit is southeast. The left
resident in the back room offers a gift and the right one shares local news.
The packed Neighborhood visits tests in `make testvm` cover all seven
return trips and two rounds of gifts on a shared save.

Use `give_lure random` for optional gifts. The compiler reserves operand 255
for a draw from basic lure IDs 0, 3, 6 and 9. Keep required rewards fixed.
Check the resident's saved flag before drawing. On `!ok`, explain that the
stack is full and stop before setting the flag. A later visit rolls again.
Rebuild the sibling cgfx-tools CLI and editor to read this script syntax.

### Lookouts

From any of the seven arrivals above, walk eight tiles east. Face south
and press A for a hint. Walk three tiles north to the landing.
Talking leaves the player in place.
On the landing, face north for the landmark, two tiles west for Pip and
two tiles east for a local story. Retrace the path west to the house.

| Town | Landing | Landmark | Return visit |
|---|---|---|---|
| Open Bay | (19,174) | Light and rail | The Signal Bell changes the tracks and the father's story. Pip writes home after the Fossil win. |
| Shellstone | (35,174) | Shell on the beach | Follow the snail boast to Market. |
| Huskfield | (19,190) | Scarecrow hat | Bring the news about the ant back to the farmer. |
| Dewcap | (35,190) | Bee asleep by the roots | Read the field log after the Dewcap win. |
| Market | (51,190) | News from the rooftop | Check the paper after the Market win. |
| Crystal | (67,190) | Matching crystals | Inspect the parcel at (14,173) back in Open Bay after the Crystal win. |
| Fossil | (91,190) | Fossil surrounded by ribs | Find the Ancient Fang and check the gap again. |

Pip's first six appearances are signed notes. Meet Pip at the dig.
The packed tests in `make testvm` check that each conversation leaves
movement under player control. The generated library tests check the corridor and landing
against the packed tile properties.

### Field stories

Four lookout guides offer an optional investigation. Inspect the landmark
from the landing, walk three steps south and face the guide again. Finding
the evidence before meeting the guide also works. Each reward is independent
of the random gift in the house. A full stack leaves the guide ready to retry.

| House | Evidence | Box and lure | Visitor | DRAW reward and next region |
|---|---|---|---|---|
| Net Mender’s House | Ringing shell | Shellstone (32,62), Bell | EchoPearl | Pearl for Crystal |
| Lens Workshop | Rattling stone | Crystal (179,148), Pearl | GeodeGuard | Quartz for Dewcap |
| Press House | Ant carrying sap | Huskfield (48,29), Sap | Syrupip | Honeycomb for Dewcap |
| Spore Nursery | Sleeping bee | Dewcap (95,29), Honeycomb | NectarBloom | Moonbloom for Huskfield |

Each story uses one evidence flag and one reward flag. The guide repeats
the box tip after handing over the lure. DRAW trades the selected visitor
for the listed reward. KEEP and DRAW are both optional. The story does
not gate the route or add a questbook entry. Run `make testvm` to check the
dialogue, one-time grants and packed DRAW rows against the four stories.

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
(rows 0..107 initial battles), captain rematches are appended (rows 108..114),
and team-library entries follow as packed-only rows that own no save bit.
Presets, the arena demo, duels and market bouts bind by battle/trainer key.
Selector/playtest saves and checkpoints are rebuilt against this catalog on
generation, so a new save is required after the cutover (see Save below).

### World map study

Run `make gen` followed by `node tools/world-atlas.mjs` from the game
root. Open `build/orchard-route/study/index.html` locally. World layout
shows individual maps. Full map shows the 256 × 256 storage grid, including
the detached floors. The PNG uses 16 pixels per tile. The exporter verifies
tile IDs against the packed map and uses its collision and encounter bits.
Travel links preview script destinations with locks open. Use the game to
test progression, encounters and inventory.

The Crystal checkpoint starts on upper Cliff Walk. Cross the west bridge,
enter B1 and release both chains on B2. In B3 the east lift opens the
lower trail and unlocks the cliff shortcut. The west stair leads to B4,
where the fossil seam takes a Brush and Quartz. Both routes are exercised
by the Crystal and Fossil journey suites.

### Route crossings and stairs

Use terrain on both approaches to a route. The seven boundary tiles use
GIDs 652–658 in captain order from Trail to Grotto. They are solid in
the packed map. `worldDoorTile` shows the shutter until the matching
captain flag is set, then draws walkable ground or bridge decking before
the collision cache is filled. The atlas previews these crossings open.
The existing stand handlers still provide a locked hint and an optional
A crossing. Keep the two approaches and link coordinates together.

Use 351 for steps up, 404 for steps down and 114 for a doorway. Leave
the travel destination in the local script. These tiles alone do not
move the player.

### Captain trials

Each lobby has a centre stair at (20 + 16 × club index, 9). The face
handler shows the objective or the trial hint and later opens the captain
shortcut. The examiner, exit and side services remain in the lobby.

| Club | Trial origin | Size | Members | Puzzle |
|---|---|---|---|---|
| Trail | 184,18 | 16 × 8 | Pip | West medal |
| Shellstone | 184,34 | 16 × 8 | Neri | Buoys 1, 3, 2 |
| Huskfield | 184,50 | 16 × 8 | May, Reed | Take sacks 1 and 2 to the west and east presses |
| Dewcap | 184,66 | 16 × 8 | Fern | Middle, west, east buds with alternating vine gates |
| Market | 208,18 | 24 × 12 | Luz, Volt | Swap shutters to light both signs |
| Crystal | 208,34 | 24 × 12 | Iris, Joss | Warp to both gems, then return both switches to off |
| Fossil Grotto | 208,50 | 24 × 12 | Marl, Opal | Prints 3, 1, 2, 3 |

Room scripts live in `maps/world_map.json`. Entering a pressure tile dispatches
its stand event. A north gate reads the defeated rows with `if defeated <row>`
and uses one scratch flag, cleared before each member check. Recheck those
row numbers if the sorted trainer keys change. Member battles use the
ordinary win path. No global script runs to poll their state.

GIDs 640–651 are reserved as switch pairs. The editor shows their base
tiles. The game resolves each pair before drawing and caching collision.
The even tile opens when the switch is set and the odd tile opens when
clear. The six controls use flag bits 145–150 in order, for Dewcap,
Market, sun, moon, west gem and east gem. Only the even ID is used for
each gem shortcut. Keep these assignments in sync with
`src/engine/world/ClubDoors.hpp` and the generated flag tests.

Run `make testvm` for the packed route search, wrong inputs, victories
and gates. The Ardens sketch `test_club_trials.ino` walks Trail and checks
a Crystal door and warp using production movement and graphics.

### Flags and saves

The captain clear bits are 0 and 4–9. The Orrery uses bit 10. Signal Bell
and Heartseed use 20 and 21. Check `src/flags/flags.hpp` after generation.
The campaign now uses 166 of 192 flag positions. Version 14 reserves
bytes 2–25 in the 168-byte snapshot for these flags. Trainer wins occupy
rows 0–107, including the 11 club members at 97–107. Captain rematches
use 108–114. Chest bits start at 128. Start fresh or regenerate playtest
checkpoints with `make playtest-saves`.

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
