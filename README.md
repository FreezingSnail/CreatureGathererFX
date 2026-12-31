# CreatureGathererFX

Creature collecting demake game for the Arduboy.

The game uses native `Arduboy2Base` 1bpp rendering at 52 fps. Each loop updates and renders once,
then presents the frame with `FX::display(CLEAR_BUFFER)`.

See the [authoring guide](docs/authoring.md) for editable game data, map and art sources,
regeneration commands and archive conventions.

Workflow conventions distilled from past waves live in `docs/dev-flow.md`; agent instructions live
in `AGENTS.md`.

Read the devlog [How do you save 128 creatures with 2.5 KB of RAM?](docs/save-devlog.md)
or see the [save system reference](docs/save-system.md) for the flash layout and code.

## Open Bay

Run `make gen` and then `make run` to play in Ardens. The default project
is `cgfx-project.json`. Its map includes six routes, seven gathering stations,
seven Gatherer’s Clubs, four story dungeons, two tunnels and six offshore islands.

From the starting tile, walk right three tiles, face down and press **A**
for a lure. Let the guide lead you east. Walk north into the East House,
face the box and press **A** to choose a starter. Leave by the south mat
and head west past the windmill. Walk through the door under the trophy
to enter Trail Club. Step on the middle stair for the club trial.
Beat the members and solve the room to pass the north gate. Talk to a
defeated member for a hint or read the sign by the exit. You can leave
to heal and come back. Once you win, face the stair again for a shortcut
to the captain.
Beating the Trail captain opens the west crossing to Shellstone Bay, the two
Starter Town buildings, the mill and the west pier.
Walk through doors and step on mats to leave rooms. Stand on a route arrow and press A to cross.

Step on marked stairs and hatches. Stand on a ferry and press A to sail. Each ferry
has a fixed destination. Face a collector or chest and press A to interact.
If your bag is full, make room and try the chest again. Use SAVE to keep
your rewards and victories.

| Objective | Who requires it |
| --- | --- |
| Ring the signal bell in Sunken Works below the lighthouse | Shellstone captain |
| Wake the Heartseed inside the hollow stump | Dewcap captain |
| Align the Orrery inside the skull arch | Fossil Grotto captain |

See [the illustrated review build](docs/reviews/2026-12-30-open-bay-implementation.html)
for current screenshots, route changes and playtest ideas. Its ending section
contains spoilers. The [captain dialogue study](docs/captain-dialogue.html)
shows the earlier version of these three storylines.

| Crossing | Unlock |
| --- | --- |
| Starter Town west pier → Shellstone Bay | Trail captain |
| Starter Town south pier ↔ Market City | Market captain to sail from Starter Town |
| Shellstone Bay ↔ Crystal Cavern | Crystal captain to sail from the Bay |
| River Forks ↔ Fossil Grotto | Grotto captain for the outbound trip |
| Orchard Hills ↔ Crown Reef | Finish the journey |
| Cliff Walk ↔ Windward Shoals | Finish the journey |

After the final captain, head west onto Saltwind Bridge. Talk to Fay, then
bring her report to Gran Dot in Starter Town. The bridge connects Starter
Town and Fossil Grotto. Its two hatches lead through Tideway and Quartz Cut to Gull
Island. Footbridges connect Gull Island to Crown Reef and Starfall Crater,
and Windward Shoals to Briar Isle and Wreck Cove. See the
[island guide](docs/postgame-islands.md) for optional challenges and chest locations.

For an observed run, use the [campaign playtest sheet](docs/campaign-playtest.md). For the 19
generated section checkpoints, run `./playtest.sh` in Terminal. See the [playtest save picker](docs/playtest-saves.md).

Run `make run-save-editor` to inspect, compare and edit playtest copies on macOS. See the [save editor guide](docs/save-editor.md).

### Collecting all 128 creatures

Press **B** in the overworld for **Party**, **Bag**, **Compendium** and
**Save**. From this menu, **Left** opens the map and **Right** toggles sound.
Party shows the three active slots, levels and remaining HP.
Press **A** for a larger portrait and type information. To change the party,
find the small house with a sign on its right in any mainland town. Face the
center door and press **A** to open Collection. Use **Up** and **Down** to
move one row or **Left** and **Right** to jump ten. Select a creature with **A**,
then choose the party slot it should take. **B** cancels.

To open the Questbook, choose **Compendium** and press **Right** on
the section screen. The book opens on the first unfinished job you have
started, falling back to a completed card. Use **Up** and **Down** to browse
unlocked cards, **Left** and **Right** to jump ten entries and **B** to return.
The 40 quest cards show rewards and next steps based on your progress. Island Voices points to a missing local in any order.

The museum begins on card 41. In Shellstone Bay, ask the sailor east
of Tide Fossil about a missing compass. Face the anchor and press A.
Finds reveal illustrated cards and take no space in your bag.
Cards 41–48 track eight hidden finds. Cards 49–56 display milestones
from Sunken Works, Rootheart and six captain wins. Take the left stair
in Huskfield Club and face the cases on the south wall of Badge Hall
for clues. Check in with Curator Mara there and visit the Coastal Museum
in Market City for all 16 cases and the Roll of Honour.

The Compendium tracks 128 creatures and 14 lures. Pick a section and use
Up and Down to scroll one entry or Left and Right to jump ten. Unknown
entries show only their number. An eye marks a seen creature and reveals
its name and region. Collecting it adds a check and unlocks its portrait,
field note, habitat map, battle information and growth path. Each species
counts once, even after evolution or release. Collect all 128 to see the
guide’s thank-you on the section screen. A lure unlocks when it enters
your inventory and stays known after you spend it.

Press **A** to inspect an unlocked entry. Use **A** or Right to advance,
and **B** or Left to go back. Related entries use catalog numbers to keep
undiscovered names hidden. To save, press **B** in the overworld, select **SAVE** with **A** and
press **A** again to confirm or **B** to cancel. Wait for **SAVED** before
closing. Resting sets your return point after defeat.

Bell, Sponge, Dandelion and Acorn each use a single stack in the bag.
Beat Angler Kit on the Shellstone shore to earn the Fishing Rod. Solve
the star switches in the Seed Bank at Moss Hollow for the Fossil Brush.
The two winches in Wreck Cove's Salvage Hold unlock the Ancient Hook,
which lets you fish in the Sheltered Inlet once you have the Rod.

Face a fishing spot or dig and press **A**. Select a compatible lure from
your bag. Try Sponge at the jetty or Tide Fossil, Acorn at Exposed Roots
and Tooth at the Ammonite Bed. The same spot can offer a different set of
creatures with another lure. Use Up and Down to browse up to four choices.
Only a successful KEEP spends the lure. The tools stay with you.

To free space, select a spare in Collection with **A**, then press **Right**
on the party-slot screen. Check its name, level, HP and storage number.
**Cancel** is selected first. Press **Up**, then **A** to release that individual.
**B** cancels. Party members and all four quest companions are protected.
The Compendium remembers ownership. SAVE records the change. See the
[collection effort study](docs/collection-effort.md) for a route to all 128.

Each mainland captain has three creatures. Read the sign near each gathering
box for a local recruit that can help in the next region. Train a new recruit
in the party before asking it to lead. Beat all seven captains to unlock
the eight Master challenges and seven captain rematches.

The [roster](docs/battle-roster-balance.html) lists a recruitment source for every
creature. Search by name, region, lure or move.

In battle, use the directions to select a move and **A** to commit. **B**
opens actions. When available in a wild battle, **GATHER** lets you try for a lure. The foe
can hit you that turn, and you can earn one lure per battle. After the first
attack, the cursor remembers your last available move. Once an ordinary
clash result has been visible for a moment, tap **A** to finish viewing it.
Press **A** again to attack. The first clash and faints play out in full.

Choose a lure at a gathering box to reveal visitors. The choice screen
shows stock including the selected lure, recruit level and whether you have
ever owned each visitor.
Press A to skip the animation or B to cancel without spending the lure.
Each visit offers three choices. A confirms KEEP. If the footer shows DRAW,
press Right to preview the reward and A to exchange that visitor for the next lure.
Press **B** to return to the choices and **B** again to leave. Choose Compendium → Lures for field notes, maps,
visitors and sources. See the [lure book](docs/lure-book.html)
and [38 station routes](docs/lure-routes.md).

Each wild victory can train all surviving party members, including those
you never sent out. A win grants XP only. Rest or stock up on healing items
before a long trip. Bring new recruits along to catch up. Each gain, level-up
or evolution gets a report. When nobody progresses, one message suggests
tougher foes, the next captain or a new recruit if every survivor is at
the level cap.
See the [wild XP rules](docs/game-design-spec/07-progression.md) for the
level gaps and regional limits.

The level cap is 24 (13,824 XP). After level 8, each creature gains half
its previous additional HP, rounded up.

Both capsule creatures appear in the wild in Market City. Try a Bell
at the city box for DriftPod or a Sponge for TwinFlip. DriftPod evolves at level 14.
Ardu is a Dandelion choice in Fossil Grotto. Existing species IDs are unchanged.
The game loads only version 15 saves (`SAVE_VERSION` 15 in
`src/save/SaveFile.hpp`): trainer defeat bits are dense rows 0–107 for the
108 initial battles plus rows 108–114 for the seven captain rematches, chest
bits start at 128, and row 255 is the absent-trainer sentinel. If neither
checkpoint matches the current format, a new game starts in Starter Town.
Saving can overwrite older checkpoints.

## Generate and validate

Run `make gen` to generate game data, native sprite/font sources, and package the FX image with
`cgfx-tools`; it requires no Python bridge or Node. `make gen-sprites` explicitly regenerates those
sprite/font sources through `cgfx-tools`. The opt-in `arena-demo` and `lure-demo` targets use
`gen-if-needed` to reuse generated outputs only when authored inputs, packed artifacts, generator
tooling, and generated-header mirrors still match; explicit `make gen` remains forceful.

Use the matching CreatureGathererTools CLI from `review/ig2i` (3707bad)
for the compact local hints, coastal atlas, journal and creature labels. Edit [lure notes](data/text/lure-flavor.md), then run
`make gen`. This build supports 240 story flags in a 176-byte snapshot.
To use a matching sibling checkout locally, run these commands from the game root.

```sh
(cd ../CreatureGathererTools && cargo build --locked -p cgfx-core --bin cgfx-tools)
export PATH="$PWD/../CreatureGathererTools/target/debug:$PATH"
make test-open-bay
```

This target runs generation and the native Rust world validator, which checks the
authored Open Bay contracts, encounters, rewards, roster acquisition, catalog
properties, source-image/editor/atlas parity and station frames without Node.
`make test-beta-area` is a compatibility alias. Equivalent runtime, packed-cart,
ScriptVM and UI checks live in the native C++ suites (`make test`, `make testvm`,
`make test-generated-libs`) and the Ardens device suites; Node/npm remain optional
for authoring/gallery exports (`make lure-world-preview`), `make sim-test`, and
`make spec`/`make test-spec`. Use the Ardens journey suites to check actual play,
saves and recovery. The [first-beta snapshots](docs/archive/first-beta/README.md)
are historical.

Run `make check` for generation, host tests, and FX tests when [Ardens](https://github.com/tiberiusbrown/Ardens)
is available. `fxtest` delegates only to the `fxtest-headless` serial harness: each selected
concrete `tst/fxdatatest/*.ino` suite must emit an exact `P` or `F` serial marker with a matched,
non-empty executed check count. The default selection runs 61 silent sketches. `make fxtest-demo`
runs three demo sketches and `make audio-smoke` runs the required audio sketch.
The final gate selects 62 of the 65 sketches, including audio smoke. Set
`ARDENS=/path/to/Ardens` to run the device stage. `make check` can skip that stage
when Ardens is unavailable. An Ardens binary without `captureserial` is blocked (the
installed 0.24.4 bundle is incompatible). CI builds the pinned headless Ardens source with
`captureserial`; use that runner for device-suite execution rather than a graphical/manual Ardens
path. When `ARDENS` is not passed, the Makefile default resolves
`$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens` first, then `Ardens` on `PATH`;
that build-directory runner is the supported local headless binary on this host, while
`/Applications/Ardens.app` (0.24.4) has no `captureserial`.

Make resolves `cgfx-tools` through `tools/resolve-cgfx-tools.sh`: an explicit
`CGFX_TOOLS=/path/to/cgfx-tools` (validated fail-closed), otherwise a compatible
tool on `PATH`, otherwise the sibling `../CreatureGathererTools/target/debug`
(then `target/release`) build. Run `make doctor` to verify the selected executable.
Run `make gen` before `make test`, `make testvm` or `make test-contracts` on a clean checkout:
those suites read ignored generated fixtures (`scripts.hpp`, `arena_demo_ids.hpp`,
`scripts.bin`, `text.bin`) that generation produces.

Run `make ram` to build the FX sketch and print stable flash/static-RAM totals, free static RAM, and
the 15 largest `.data`/`.bss` symbols. `RAM_STATIC_BYTES` comes from the linker section total and
is the static RAM budget figure; the symbol list attributes named records and can sum lower because
it omits unnamed linker bookkeeping. Override `RAM_ELF`, `AVR_SIZE`, or `AVR_NM` when inspecting a
specific ELF or using tools outside the Arduino AVR-GCC package.

`make build` and `make mini` enforce the physical application flash limit of 29,696 B and a 2,160 B
static RAM. `make check` runs the host-side parser tests and the FX build gate. Override
`AVR_FLASH_BUDGET` or `AVR_STATIC_RAM_BUDGET` to test a different ceiling. Each device-test ELF is
also checked against `FXTEST_RAM_BUDGET` (default 2,160 B `.data` + `.bss`) before Ardens runs;
that static allowance is separate from the painted `test_stack` headroom gate.

Shipping FX and Mini builds disable the USB/CDC application stack to recover flash and static RAM.
The device-test sketches keep the stock USB entry point because their exact serial `P`/`F` result
depends on it. Automatic uploader reset is unavailable while the game is running. To recover for
upload, connect USB, hold DOWN while resetting the Arduboy, then start the upload while the
bootloader is active; shipping startup also checks DOWN and transfers to the bootloader. If that
path does not enter the bootloader, double-tap reset and start the upload promptly.

## Music (AUDIO=1)

Sound is required for Arduboy FX. The default `make build`, `make run` and
`make ram` include the soundtrack. Use `AUDIO=0` only for size comparisons.
`make final-gate` rejects silent firmware and runs the audio smoke test in Ardens.
The soundtrack requires FX storage. `make gen` converts the 19 tracked C1
streams to 90,763 bytes of packed D2 music. See the [music catalog](data/music/README.md)
for export instructions and the [audition player](examples/music_authoring/README.md)
to listen to individual scores.

| Location or event | What plays |
| --- | --- |
| Starter Town, its rooms and the bridge deck | Original overworld theme |
| Shellstone Bay, lighthouse and Sunken Works | Paired Tracks |
| Huskfield Village and its rooms | Granary Waltz |
| Dewcap Grove, Heartseed and offshore islands | Under the Spotted Cap |
| Market City, shops and arena lobby | Two for a Sprout |
| Crystal Cavern | Split Light |
| Fossil Grotto, Orrery, Saltwind Bridge and its two tunnels | The Shell Remembers |
| Battle | Feint & Pounce |
| Normal win or defeat | Victory or defeat for 104 frames, then the current region |

The [region selector](src/audio/WorldMusic.hpp) follows the player's saved
position. Moving within a region keeps the music running. Direct battle
exits return to local music. Defeat can send the player home during the cue.
Clash of Gatherers remains available for comparison. Orbit of Stone is
reserved for the proposed Reliquary Steps.

Playback pauses (and mutes) while a save is written and resumes afterwards, so save timing is
unchanged. Music data reads use the separate audio read category and never consume the per-frame
metadata/render read budget. Compact streaming needs one foreground service call per frame after
`FX::display`; that call also counts down the bounded result cue.

The shipping build with music uses **29,160 of 29,696 bytes of flash** and
**1,904 of 2,560 bytes of static RAM** (Arduino CLI 1.2.0, AVR-GCC 7.3.0,
LTO, measured 2026-12-26). That leaves 536 bytes of flash and 656 bytes of
static SRAM. Use `make ram` to check
the current budget. The image uses `FX_DATA_PAGE` at `0xdf66`. Pair the firmware with the matching
`dist/fxdata.bin`. Save pages are unchanged. `make music-catalog-check` validates current generated streams, and `make audio-smoke`
is the required `AUDIO=1` device check (live service, save/resume, underruns); physical audio
quality is not verified by automation. The [Ardens profile](tst/ardens/README.md)
records a ten-minute shipping build run through battles, saves and reloads.

## Lure world scenery (opt-in)

`make lure-demo ARDENS=/path/to/Ardens` uses the clear, sparse environment scenery
in the existing lure clearing.32px environment artwork is baked into16px render
cells; sparse white ground, connected foliage and the original16px player preserve
the current movement scale. The box, clue signs, collision and encounter/lure data stay
at their existing locations. Normal shipping world art is unchanged.
See [native previews and art notes](docs/world-environment-32-spike.html#lure-world).

## World script profile

Shipping world interactions use the compact `If`, `TpIf`, `Msg`, and `End`
profile. Default builds select `CGFX_COMPACT_WARP_VM`: a single forward pass over
each 128-byte slot with big-endian operands and live player-position checks. The
compact `Msg` opcode queues the existing script-text dialog for the authored
guide NPC; the popup is drawn after the world overlay and A dismisses it. The
build validator checks flag capacity, conditions, branch encoding, forward jumps
onto command boundaries, map coordinates, text framing, and text indices before
firmware compilation. Zero-filled slots leave gameplay state unchanged. Tactical
battle AI, battle menus, and battle rendering use the same paths.

Replace `CGFX_COMPACT_WARP_VM` with `CGFX_FULL_WORLD_VM` in the shipping C++ flags to select the full world
interpreter and popup behavior. `ScriptVm::initVM/run` remain available to callers;
the full interpreter retains its runtime bounds checks. The full profile also
executes the generated `GiveItem` opcode (9) with three `kind,id,count` operands
into the one shared Player bag: kind 0 lures and kind 1 consumables add through
`item::inventoryAdd` (saturating at 99), kind 2 unlocks a Player key bit through
`item::keyItemUnlock` without an inventory row. The generated-content guard
rejects full-only commands in a default build, including commands inside skipped
branches, while allowing compact `Msg` text. Choose the full profile when
authoring full-only content.

## Player artwork and walking

The world player uses masked16×16 chibi sprites facing up,right,down,left.
Each direction has an idle pose and two walking poses, selected from the existing
16-pixel movement step. White outlines separate the player from scenery;
transparent pixels preserve the map beneath. No additional animation state is
stored in RAM. The authored source is `images/Playerchibi_16x16.png`; `make gen`
packs it as the append-only `worldPlayerSprites` FX field.

## Authoring trainer teams

Trainers are map-native: author them in the Tools Map editor
(`GameMap.trainers` plus the reusable `team_library`) in
`maps/world_map.json`. Each trainer/stage owns its face tile, guard
flags, greeting/dialogue pages, team slots (species names from
`data/json/creatures.json`, levels, natural or custom move masks),
persona and optional AI rate, and win/revisit behaviour. There is no
CSV opponents file; presets, the arena demo, duels and market bouts
bind to teams by battle/trainer key. Run `make gen` to rebuild the
packed catalog. See [docs/authoring.md](docs/authoring.md#trainers-flags-and-saves)
and [docs/trainer-rematch-balance.md](docs/trainer-rematch-balance.md).

## Trainer battle demo (opt-in)

Battles use the reviewed native48×48 front/back sprites and compact two-row menu by default.
Playback feedback uses white text on black. Both FOE and YOU show current and
maximum HP in 3×5 digits alongside a health bar.

After `make gen`, build the developer demo with the `CGFX_TRAINER_DEMO` flag. It starts a three-on-three
trainer battle with the named `opening` player and trainer preset, using the normal battle controls.
Add `-DCGFX_TRAINER_DEMO_SWITCH_DRILL` to choose the alternate `switch_drill` matchup. A reset
restarts the selected matchup; ordinary builds omit this bootstrap.
Add `-DCGFX_TRAINER_DEMO_UTILITY` with `CGFX_TRAINER_DEMO` to try Bell (Sharpen),
Rock (Ironbody), and Hedge (Rejuvenate/Pollen). Selected move PP appears at the top
of the move menu; `*` means unlimited. Battles still have one active creature per side.
To preview the gathering expansion roster, run `make battle-test BATTLE_TEST_EXPANSION=1`
with `ARDENS=/path/to/Ardens`. This isolated build uses creatures 32–63 for its player and trainer
parties. The regular game also supports all 128 species.

```sh
make build BUILD_DIR=build/trainer-demo \
  AVR_SHIPPING_CPP_FLAGS='-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X -DCGFX_SHIPPING_NO_USB -DCGFX_TRAINER_DEMO'
mkdir -p build/trainer-demo/isolated
cp -f dist/fxdata.bin build/trainer-demo/isolated/fxdata.bin
cp -f dist/fxdata-save.bin build/trainer-demo/isolated/fxdata-save.bin
/path/to/Ardens fxport=d1 display=ssd1306 \
  file=build/trainer-demo/CreatureGathererFX.ino.elf \
  file=build/trainer-demo/isolated/fxdata.bin \
  save=build/trainer-demo/isolated/fxdata-save.bin
```

The demo bypasses save loading and does not auto-save. The copied cart and save files keep this run
separate from any personal Ardens save. Press A to select and accelerate feedback, B to back out of
optional submenus, and the directions to navigate. Trainer battles refuse Gather and Escape.

## Market Tower

Face the Market City arena counter and press **A**. Both modes face trios at
level 24. Every fifth floor brings a champion. The first clear of each of
floors 1, 2 and 3 pays 20, 30 and 60 coins respectively, shared across modes.
Beat the fifth-floor champion in either mode to make the rooftop newspaper
in the Market Collections Office. Save after leaving to keep the headline.

- **A** lets you rent three creatures from six offers, even with an empty
  party. Tap a direction to cycle and **A** to pick. The letters S, W, E, F
  and P stand for Spirit, Water, Earth, Fire and Plant. After a win, press
  **A** to take an opponent you don't already have and choose a rental to
  give back. **B** cancels the trade.
- **Right** brings your current party with its own levels and moves. You need
  at least one conscious creature. Only rentals can trade.
- **Right** after a win starts the next floor. Everyone heals between fights.
  **B** leaves from the lobby, draft or results. Defeat, a draw or clearing
  floor 255 ends the run. You get your original party and HP back. Items you
  use come from your bag. Save in the world to keep prizes and sightings.

The normal build includes the Tower. Its 16 teams live in the map's team
library under `tower-00-gus` through `tower-15-kit`. Rebuild the sibling
`cgfx-tools` with Tower support before running `make gen` on an older setup.

## Arena demo (opt-in)

The arena demo launches the current opt-in **RPS duel** engine from the existing arena bootstrap:
`arena-demo` builds with the full shipping flags plus `-DCGFX_ARENA_DEMO` and
`-DCGFX_DUEL_BATTLE`. Team selection, isolated FX data/save launch, and all override knobs
(`ARENA_DEMO_BUILD_DIR`, `ARENA_DEMO_CART_DIR`, `ARENA_DEMO_CPP_FLAGS`, `ARENA_DEMO_FLASH_BUDGET`)
are unchanged. `make arena-test` is an alias for the same launch.

Build and launch the arena demo with:

```sh
make arena-demo ARDENS=/path/to/Ardens
# or the alias:
make arena-test ARDENS=/path/to/Ardens
```

To compile the arena+duel firmware without launching Ardens:

```sh
make ram BUILD_DIR=build \
  AVR_SHIPPING_CPP_FLAGS='-mrelax -DCGFX_SHIPPING_NO_USB -fno-inline-small-functions -DCGFX_BATTLE_NO_FACTS -DCGFX_BATTLE_COMPACT_RESULT -DCGFX_COMPACT_WARP_VM -DCGFX_ARENA_DEMO -DCGFX_DUEL_BATTLE' \
  AVR_FLASH_BUDGET=29184
```

To build the distributable Arduboy package (no Ardens required):

```sh
make arena-package
```

It builds the same arena firmware and writes `dist/CreatureGathererFX-ArenaDemo.arduboy`: a `zip`
holding `info.json` (schemaVersion 3), `CreatureGathererFX.ino.hex`, and `fxdata.bin`. The archive
is reproducible — fixed member order, normalised mtimes, and `zip -X`.

The combat itself is the duel: hidden simultaneous picks, the 5-type relation, 14/4/6 damage with
the x1.5/x0.5 creature-type matchup, switch/KO/draw, WAIT, and the fixture persona. The arena menus
are the current (pre-compact) screens; only the battle engine changed.

The target runs `make gen-if-needed`, builds into `build/arena-demo` using the opt-in
`CGFX_ARENA_DEMO` define and a 29,184-byte arena flash ceiling, then launches Ardens with isolated FX data and save
files. Override the output path, isolated cart path, or flags with `ARENA_DEMO_BUILD_DIR`,
`ARENA_DEMO_CART_DIR`, `ARENA_DEMO_CPP_FLAGS`, and `ARENA_DEMO_FLASH_BUDGET`. It requires Ardens
plus the normal `cgfx-tools`, Arduino CLI, and AVR size tools used by `make gen` and `make ram`.

The target launches Ardens with the split data and save images from the isolated cart directory.
To launch that already-built demo again without rebuilding, run:

```sh
mkdir -p build/arena-demo/isolated
cp -f dist/fxdata-data.bin build/arena-demo/isolated/fxdata-data.bin
cp -f dist/fxdata-save.bin build/arena-demo/isolated/fxdata-save.bin
/path/to/Ardens fxport=d1 display=ssd1306 \
  file=build/arena-demo/CreatureGathererFX.ino.elf \
  file=build/arena-demo/isolated/fxdata-data.bin \
  save=build/arena-demo/isolated/fxdata-save.bin
```

`dist/fxdata.bin` is the flashable FX cart image; Ardens takes its FX data and save regions as
separate inputs as shown above. The demo draws a random match every time: boot rolls one of the
three level-24 premade teams (Blitz, Bulwark, Utility) and one of the five premade opponents
(Starter, Speed, Fortress, Tricks, Champion) from the shared game RNG — seeded once in setup from
the hardware entropy source — and starts the duel immediately, with no team picker. After terminal
battle feedback, `arena::finishBattle` re-rolls both sides and starts the next match, so the demo
plays a continuous random 3v3. Every match starts with fresh HP, status, modifiers, and move uses.
The demo bypasses player save loading and writing and does not add arena records, rewards, or
progression.

Measured arena firmware: 23,382 B flash against the 29,184 B arena ceiling and 1,765 B static RAM
against the 2,160 B limit.

## Dungeon demo (opt-in)

`make dungeon-demo ARDENS=/path/to/Ardens` builds the seven-room dungeon puzzle
demo (Warps, Ice, Blocks, Buttons, Facing, Doors, Tiles) into `build/dungeon-demo`
with `-DCGFX_DUNGEON_DEMO` and launches Ardens with an isolated save; it never
reads or writes the campaign save. `make dungeon-build` builds without launching,
and `make dungeon-smoke ARDENS=/path/to/Ardens` runs the `test_dungeon` device
suite headlessly.

Controls: D-pad moves and sets facing; A interacts (face a statue/tablet first,
advance after a cleared room); B resets the current room, holding B for about 30
frames opens Room Select. New messages appear as a transient paged overlay
(the next D-pad/A/B input advances or dismisses it; the playfield is otherwise
fully visible). In Room Select, D-pad picks a room (wrap-around), A enters it
fresh, and B pages through the full goal/hint/clue text, then cycles to the
next. Cleared rooms stay marked for the session only (RAM, never saved).

### Ice playtest

Select **Ice / Glacier run**, press A, and dismiss the opening message.
Tap right once to walk onto stone. Tap right again to cross the striped ice.
Tap left to glide back and stop on stone. The collector keeps a fixed pose
and direction while sliding, covering one tile in eight frames. A brief
spark marks the wall on impact. B resets the room.

Ice is limited to the optional demo. The campaign uses its movement budget for
automatic pressure plates.

## Lighthouse pressure plates (campaign)

After choosing a starter, talk to Scout Nellie by the pond and deliver her
warning to Pella at the Bay fish market. The Shellstone Club examiner can
stamp your route at any time after delivery. Keeper Bram stands just
southwest of the Sunken Works stairs. Ring the Signal Bell and return to him
for one Tooth lure. An earlier bell clear counts. If the stack is full,
spend a Tooth and ask again. Bram also gives you a Beacon even if your
Tooth stack is full. Face the lamp south of the fish market and press A
to invite BuoyBud. Make room or save and retry if it cannot join. The
Beacon is a one-use quest offering recorded separately from bag lures.

In Orchard Hills, meet Gil at the windmill (30,54). Step on the plates
in the order shown on each sign to restore both cider presses. A wrong
step resets the current sequence. The western room leads to the eastern
room, and you can finish them in either order. Open the chest in the east,
show Gil the Amber Apple after helping Bram and take the Caramel offering
to the fir beside the basket west of the mill. Face the fir and press A
to recruit SugarGlass.

After the seven captains, visit Starfall Crater. Follow the Moon Garden
rings to find a cutting. Soli gives you Dawn once you have also solved
the herbalist sprouts and recovered the Heartseed. Offer Dawn at the
garden shrine to invite LilyStar.

Ask Ada about Echo Vault and recover the Echo Pearl. Solve Hidden
Constellation in the Reliquary and return to Pax for Chime. Offer it at
the bell pedestal beside the west stair to invite Carillon. Last Refrain
is a separate bonus in Echo Vault. Clear it and Cider Reserve to earn
the Cellar Key badge from Crystal Club.

Three roadside rooms award medicine. The Meadow Field Clinic opens after
the Trail captain. Touch the five marked pads in order to open the medicine room. Diamonds,
repeated pads and out-of-order touches spoil Swift Steps for this attempt.
A clean run earns the badge at the Trail Club examiner. At the River
Forks Mill Shed, use A to work the west winch three times and the east
winch twice for Millwright. In the High Woods Herbalist's Hut, wake the
top, bottom and west sprouts in order for Green Thumb. Leave and return
to retry a challenge. Medicine chests pay once.

Talk to the examiners in Trail, Huskfield and Dewcap clubs to claim the
respective badges. The Market City examiner awards Field Medic for
solving all three rooms in any order. You can collect medicine later.
Crystal and Fossil clubs give gathering tips.

The left stair in Huskfield Club leads to Badge Hall. Ask the five desks
about the Seed Bank switches, Salvage winches, Moon Garden rings, rare
lure chests and hidden habitats. After reporting to Gran Dot, revisit
Fay on Saltwind Bridge with the route stamps and island badge.

Six landmarks reward a return trip. Each has a single gather or chest.
If the lure stack is full, spend one and try again.

| Landmark | Requires | Lure |
|---|---|---|
| Cider press | Amber Apple | Sap |
| Tidal pool | Signal Bell | Pearl |
| Inner grove | Heartseed | Honeycomb |
| Prism seam | Echo Pearl | Quartz |
| Meteor Hollow | Moon Garden cutting | Moonbloom |
| Reef Sanctuary | Orrery | Scale |

In Dewcap, find Mycologist Lin south of the Hollow Stump at (76,31).
Bring news of the Heartseed bloom for a Quartz lure. Lin also credits
a bloom you witnessed before meeting her.

Run `./playtest.sh dungeon_bell` to start at the stairs after delivery.
In the bell cellar, read the sign west of the entrance. Follow the normal
route around the north wall, then head south into the alcove two rows below
the bell path. Step on the numbered plates in the hinted order. A click
confirms a correct step. A wrong note clears progress and plate 3 starts
a new attempt. The unlocked shortcut stays open. Press A on the square
at (29,218) to travel from the entrance side to (15,218).

The three plates use map IDs 500–502. Their exact property combination is
walkable, plantable and spare (0x25). Give each one an `on stand` script
using flags, guards, dialogue or a warp. The game runs it on manual arrival,
ignores A on that square and leaves scripted walks alone. A closed Seed
Bank gate uses a warp to send the player back to the preceding tile.
Ordinary stand scripts still require A.

Both cellar entrances initialize the two prefix bits to 11. The sequence
3, 1 changes them to 01, then 10. Plate 2 accepts 10 and sets the permanent
unlock. A failed or completed sequence leaves 00. These bits use the existing
story save area, so saving mid-room preserves progress until the next entry.

## Overworld wild-battle demo (opt-in)

Build with `CGFX_WILD_DEMO` instead of `CGFX_TRAINER_DEMO`. It applies the named `opening`
player preset, bypasses loading and writing a user save, and starts at the normal overworld entry
location. Move once with the directions to start a wild battle through the regular world-step,
encounter selection, `BattleSession`, and playback controller paths. The production map carries
encounter tiles across the authored first-beta area, so an ordinary boot already rolls wild
encounters; the demo's one-time first-step trigger stays as its opt-in shortcut. Reset to restart
the demo.

```sh
make build BUILD_DIR=build/wild-demo \
  AVR_SHIPPING_CPP_FLAGS='-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X -DCGFX_SHIPPING_NO_USB -DCGFX_WILD_DEMO'
mkdir -p build/wild-demo/isolated
cp -f dist/fxdata.bin build/wild-demo/isolated/fxdata.bin
cp -f dist/fxdata-save.bin build/wild-demo/isolated/fxdata-save.bin
/path/to/Ardens fxport=d1 display=ssd1306 \
  file=build/wild-demo/CreatureGathererFX.ino.elf \
  file=build/wild-demo/isolated/fxdata.bin \
  save=build/wild-demo/isolated/fxdata-save.bin
```

Use the normal controls to attack, switch and wait through faint feedback.
Press **B** to see available actions, including Escape. Battle HP returns to the player party when the battle
exits. The isolated save file prevents this run from using or updating a personal Ardens save.

## Tooling

CreatureGathererFX uses the native Rust `cgfx-tools` binary from
[CreatureGathererTools](../CreatureGathererTools). Its reusable core is
`CreatureGathererTools/crates/core` (package `cgfx-core`); the `cgfx-tools` binary runs the same
core without the desktop UI. The native pipeline replaces the retired standalone data converters
and Python FX-data bridge. A Python installation is not required for generation or packing.

### Tool installation

Install `cgfx-tools`, then expose its bin directory through `PATH`:

```sh
(cd ../CreatureGathererTools && ./install.sh)
export PATH="$HOME/Applications/CreatureGathererTools/bin:$PATH"
make doctor
```

`make` invokes `cgfx-tools` directly. A missing or incompatible executable is an error, not a
fallback to an old converter. CI builds `cgfx-tools` from the CreatureGathererTools source and
adds it to `PATH` before generation.

### Native generation and pack pipeline

`make gen` performs the complete project pipeline:

1. `cgfx-tools --project cgfx-project.json` reads the canonical JSON/asset inputs and writes
   generated creature, move, map/script, team, fixture, and related headers/binaries under
   `fxdata/generated/` (plus device-test fixtures under `tst/fxdatatest/generated/`).
2. Native CSV modes build the remaining generated inputs:
   `--arena-csv data/arena.csv --arena-output fxdata/generated` and
   `--type-table-csv data/typetable.csv --type-table-output fxdata/generated`. The step then copies
   the generated headers the firmware compiles into place: `opcodes.hpp` → `src/vm/`, and
   `flags.hpp` / `flag_bit_array.{hpp,cpp}` → `src/flags/`. These were hand copies before, which is
   how a stale opcode table (missing `SMsg = 2`) and stale flag ids once shipped unnoticed.
3. `cgfx-tools --project cgfx-project.json --emit-fixtures` and the version-stamp helper refresh
   generated device fixtures and `tool_version.bin`.
4. `make gen-sprites` runs `cgfx-tools --sprite-config fxsprites.toml` to regenerate
   native-compatible sprite/font C sources.
5. The pack step stages the project, then runs
   `cgfx-tools --project ... --pack --layout ...`. It writes `src/fxdata.h` and the FX image
   artifacts in `dist/`.

The generation inputs remain repository-relative. Do not hand-edit generated files; change the
JSON/CSV/PNG/TOML source and run the appropriate target. `make gen` includes `gen-sprites`; use
`make gen-sprites` when only sprite/font source regeneration is needed.

### `fxlayout.toml`

`fxlayout.toml` is an ordered flash layout, not a general-purpose build script. Paths resolve
relative to the layout file. The current layout has 20 `[[entry]]` tables: 13 file-level expansion
entries followed by the image and raw artifacts, plus a `[save]` table and two `[[save.entry]]`
tables. Save offsets must be sector-aligned and remain within the reserved region.

Most C-style data files use file-level expansion:

```toml
[[entry]]
source = { expand = { path = "fxdata/data/menu.txt" } }
```

`expand` restores the pre-migration include behavior: it reads every supported declaration from the
source file and makes each declaration an FX field. Its declaration/source order is the within-file
ordering ABI; fields are emitted in exact source order, so do not reorder declarations merely for
formatting. Later declarations can resolve offsets of earlier fields, and the final order is
mirrored in `src/fxdata.h`. Names and namespaces come from the C source (for example,
`namespace MenuFXData { ... }`), rather than from the TOML entry. Expansion accepts mixed
`uint8_t`, `uint24_t`, and `uint32_t` declarations: `uint8_t` byte initializers are packed directly,
while typed `uint24_t`/`uint32_t` initializers resolve symbolic offsets in declaration order.

An `expand` entry must have only its `source`: `name`, `namespace`, and `align` are forbidden because
the source declarations own those properties and their placement. Use `exclude` when one declaration
requires deliberate hand placement, then add a normal named entry for it; for example,
`source = { expand = { path = "fxdata/data/menu.txt", exclude = ["attackText"] } }` excludes the
real `MenuFXData::attackText` declaration from that file's expansion. The loader rejects unknown
keys or source kinds, sources with zero declarations, unterminated declarations or namespaces,
exclusions that do not name a source declaration, and duplicate qualified field names.

Unqualified symbolic initializers retain the legacy compatibility rule: they resolve to the **first**
declaration with that name, even when it is namespaced. Thus `MenuStrings`'s `attackText` refers to
`MenuFXData::attackText`. This is a permanent ABI rule, guarded by
`tst/generated/generated_libs_test.cpp`; do not replace it with last-declaration or scope-dependent
resolution.

Supported native sources, including the concrete entries that remain in the 20-entry layout:

- `raw = "path"` copies a binary file byte-for-byte.
- `carray = { path = "..." }` extracts compatible C-array bytes; adding `symbol = "..."` selects
  one named `uint8_t` array from a legacy-compatible source such as `fxdata/Sprites.txt`.
- `symbol = { path = "...", symbol = "..." }` packs one typed `uint8_t`, `uint24_t`, or `uint32_t`
  C declaration and resolves its symbolic initializers against earlier layout fields. It remains for
  explicit, hand-placed declarations; its optional TOML `namespace` becomes a qualified header name.
- `image = { path = "...", width = ..., height = ..., shades = ..., spacing = ... }` uses the
  native sprite encoder for a PNG sheet and emits image dimensions, frame data, and field metadata.
  The current layout uses it for `images/ArduFontTrimmed_5x6.png` as `fontTrimmed`.
- `builder = "key"` is available to `cgfx-core` for bytes supplied by a project builder; the current
  layout does not use it.

Sprite and font conversion is native too. `fxsprites.toml` lists ordered PNG sprite sets and writes
legacy-compatible `fxdata/Sprites.txt` C arrays. Its `[strings]` section reads
`data/text/strings.txt`, renders strings from the configured font atlas, and writes
`fxdata/generated/Sprites.txt`; the corresponding `expand` entries preserve their pre-migration
include behavior while removing the Python conversion step.

### Packed artifacts and provenance

The packer emits:

- `src/fxdata.h`: generated field offsets, namespaces, image metadata, data-page constants, and
  save-region constants consumed by the sketch.
- `dist/fxdata-data.bin`: unpadded data payload.
- `dist/fxdata-save.bin`: reserved save payload, erased/padded to the configured save sectors when
  `[save]` is present.
- `dist/fxdata.bin`: device/development image containing page-padded data followed by the
  page/sector-padded save region.
- `fxdata/generated/manifest.json`: deterministic provenance record for the layout target,
  `cgfx-tools` version, discovered input/output paths, and SHA-256 checksums.

For this project, `[save]` reserves eight sectors (`32768` bytes). Sector 0 is reserved (the
layout names it `save_main`; no firmware code reads or writes it), `save_log` at `4096`, and
the two store sectors at `8192` and `12288`. Four named reserved sectors occupy offsets
`16384` through `28672`. The combined device image carries this region after the data image.
Keep save offsets stable: changing them changes the generated header and the on-device
format.

`make pack` regenerates the packed artifacts. `make verify-generated` is non-mutating: it checks the
manifest against current inputs and generated outputs (and checks the image when present), rejecting
changed, missing, unexpected, or unrecorded artifacts with a `make gen` remedy. `make test-manifest`
runs permanent provenance fixtures. After `make gen`, `make test-pack-parity` compares the expanded
and hand-expanded layout fixtures using the current inputs.

### Generated-library tests

`make test-generated-libs` asserts that the generated libraries, the published header, and the
packed image agree. Two parts:

- `tst/generated/generated_libs_test.cpp` walks the non-image `fxlayout.toml` entries and checks that each
  source bytes sit in `dist/fxdata-data.bin` at exactly the address `src/fxdata.h` publishes:
  `carray` initializers literally, typed `symbol` tables big-endian (the order
  `FX::readIndexedUInt24` reassembles), `raw` entries byte-for-byte. It decodes the sources with its
  own parser rather than reusing the packer's encoders, so a codegen or packer regression shows up
  as a mismatch instead of two implementations agreeing on the same mistake. It also mirrors the
  packer's legacy rule that an unqualified reference resolves to the **first** declaration of that
  name even when that declaration is namespaced — which is why the `MenuStrings` table's
  `attackText` means `MenuFXData::attackText`.
- `tools/tests/generated-libs_test.sh` gates generated headers against their committed `src/`
  copies and checks the script text block's little-endian count/offset/length framing inside the
  packed image.

On the device side, `tst/fxdatatest/test_tables.ino` pins the FX read path itself: `uint24_t`
address tables read back as the addresses `fxdata.h` publishes (covering entries above `0x010000`),
indexed byte reads agreeing with `readDataBytes`, the text block decoding little-endian through
`ReadFXu16`, and the ArduboyFX `readIndexedUInt32` three-byte-stride defect
(`seekDataArray(address, index, 0, sizeof(uint24_t))`), so a library upgrade that changes it fails
loudly.

When writing new FX device assertions, never pass a `__uint24` through `uint32_t`: AVR-GCC leaves
the fourth byte undefined and the garbage looks exactly like a byte-order bug. Compare at 24 bits,
or `memcpy` the three bytes out of the object.

### Command reference

```sh
make gen                 # data + native sprites/fonts + fixtures + packed FX image
make gen-sprites         # native sprite/font C sources only
make verify-generated    # verify generated artifacts and provenance; no regeneration
make test-manifest       # manifest/provenance contract fixtures
make test-generated-libs # generated libs vs published header vs packed image
make test-pack-parity   # native packing layout equivalence
make test                # host C++ tests (requires make gen fixtures)
make testvm              # ScriptVM host tests (requires make gen fixtures)
make test-contracts      # runner, Make and suite-accounting contracts
make sim-test            # self-contained duel kernel parity check
make music-catalog-check # current music conversion/catalog safety validation
make audio-smoke         # required AUDIO=1 audio device check
make fxtest-compile-all  # compile all device suites without Ardens
make fxtest-demo         # run the 3 demo device sketches
make check               # gen, host tests, VM tests, manifest, generated libs, optional fxtest
```

The default device selection runs 61 silent sketches. The full set of 65 includes
three demo sketches (`make fxtest-demo`) and one required audio smoke sketch
(`make audio-smoke`). The final gate runs the 61 defaults plus audio smoke. The
`make test-music` target is retired while music is in active development.

`make gen` and `make pack` invoke `cgfx-tools` from `PATH`. To use a specific installation,
place its bin directory first in `PATH`:

```sh
PATH=/absolute/path/to/bin:$PATH make gen
```

### Strict headless FX tests

`make fxtest` is an alias for `make fxtest-headless`. It requires an Ardens executable with
`captureserial` and a generated FX image. The installed 0.24.4 bundle lacks this capability.

The harness compiles the 61 default silent `tst/fxdatatest/*.ino` suites, runs each through
`ARDENS captureserial=... fxport=d1 display=ssd1306`, and accepts only an exact normalized serial
`P` or `F` marker with a matched, non-empty executed assertion count. Empty output, a failing
marker, a non-zero Ardens exit, or any other output is failure. The three demo sketches and the
required audio smoke sketch are selected separately (`make fxtest-demo`, `make audio-smoke`), 65
sketches available in total.

The CI workflow builds the pinned Ardens source with SDL/player/flashcart disabled, verifies the
resulting headless binary, runs `make gen` with `cgfx-tools` built from the CreatureGathererTools
source and installed on `PATH`, then
gates the job on `make fxtest-headless`. Use that headless serial runner for device-suite execution;
do not substitute a graphical/manual Ardens path.
