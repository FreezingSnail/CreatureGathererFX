# Safe routes and the first crossing to Shellstone Bay

December 16, 2026 · FX `d4aa022` · CreatureGathererTools `e32bb4a`

The immediate outcome is a walk from the starter town to the boss without a random encounter, with a visible choice to enter wild terrain. The next outcome is a second playable area that can be visited, saved in and left again. Beads holds live status. These are implementation plans and proposed map choices.

## Dispatch order

| Wave | Bead | Deliverable | Required input |
|---|---|---|---|
| 1 | CreatureGathererFX-jp8.13 | SR · Give the starter area safe paths and recognizable wild patches | Ready |
| 1 | CreatureGathererFX-jp8.12.4.1 | W0-1 · Validate connected areas through the native project loader | Ready |
| 2 | CreatureGathererFX-jp8.12.4.2 | W0-2 · Extend the Six Habitats sheets with movement and encounter roles | SR, W0-1 |
| 2 | CreatureGathererFX-jp8.12.4.3 | W0-3 · Generate multiple encounter zones, station rows and area rewards | W0-1 |
| 3 | CreatureGathererFX-jp8.12.4.4 | W0-4 · Measure two-area crossing and shared prop costs on AVR | W0-3 |
| 3 | CreatureGathererFX-jp8.12.4.5 | W2-A · Author Shellstone Bay terrain, landmarks and two-way boarding | W0-2, W0-3, CreatureGathererFX-zmrj |
| 4 | CreatureGathererFX-jp8.12.4.6 | W2-G · Compile the Bay roster, station, plot and boss progression | W0-3, W2-A |
| 5 | CreatureGathererFX-jp8.12.4.7 | W2-P · Make the Bay plot and lure station independent of town | W0-4, W2-G |
| 6 | CreatureGathererFX-jp8.12.4.8 | W2-R · Integrate and verify a playable town–Shellstone round trip | W2-P |

The Bay epic is **CreatureGathererFX-jp8.12.4**. SR is a separate gameplay task. Start with SR and W0-1. The waves describe a convenient order, while the dependency column shows what must be finished first.

**Decision CreatureGathererFX-zmrj.** The [world proposal](../2026-12-14-seven-regions/design.md) left actual area authoring subject to owner adoption. The open decision covers the post-boss crossing and free return below, local rest, second station, water-lure plot and level-10 BiggestSquid trainer. Later topology and the final region are independent. The existing fishing decision already allows species 0–31 first. Work on tools, shared tiles, isolated fixtures and the starter route can proceed.

## Safe route proposal

The [starter builder](../../../tools/build-starter-area.mjs) currently assigns encounter to every walkable combination. [StepEvent](../../../src/engine/world/StepEvent.cpp) already advances the station and plant clocks before checking whether an occupied destination has the encounter bit. Keep the normal 10% eligible-step roll and the original six zone rows. Safe steps should use zero encounter rolls even in chunks containing wild ground.

| Terrain | World coordinate or role | Expected movement |
|---|---|---|
| Maintained path | Start (12,4), services, doorway, upper sand lane and boss approach (20,9) | Safe |
| Grove | x18–20, y4–6 inclusive | Nine walkable encounter cells, visibly denser than the surroundings |
| Tracks | (16,9) and (17,9) | Two wild sand tiles that can be bypassed on row 8 |
| Guide | (16,4) | Occupied by the guide even though the ground beneath is walkable |
| Walls, plot, box and trainer | Existing solid objects | Preserve collision and face handling |

A planning check read [GameMap](../../../maps/world_map.json), excluded the guide and those 11 proposed wild positions, and followed four-way walking from (12,4). It reached **81 of 81** remaining walkable positions, including a neighbor of the box, guide, plot, rest, boss and planned boarding point. This is static connectivity. The task must also check warp inputs, actual movement and packed words. A bypass from (12,9) goes east to (14,9), north to (14,8), east to (20,8), then south to (20,9).

Use the approved [Six Habitats atlas](../../assets/habitat-tiles/world.tsx). A terrain GID has one TSX mask everywhere. The proposed patch currently contains quiet ground as well as a cap. Reassign combinations by explicit role, leaving the many other instances of GIDs 611 and 625 safe. Reserve clear motifs for wild ground, avoiding scattered copies on safe cells. Keep the guide, station and plot overlays readable. Add tests to [starter-area](../../../tools/tests/starter-area_test.mjs) and [world-authoring](../../../tools/tests/world-authoring_test.mjs) in place of the obsolete walkable-equals-encounter assertions. Keep the 93-cell baseline until the named boarding change. Do not update playtest evidence or reactivate participant sessions.

## Bay and shared infrastructure

- **Discovery.** The [existing loader](../../../../CreatureGathererTools/crates/core/src/field_sources.rs) discovers sorted `data/areas/*.toml` next to [beta-area.toml](../../../data/beta-area.toml). [Core](../../../../CreatureGathererTools/crates/core/src/lib.rs) already combines fields, shops and arena rows, while stations still load from beta alone. Extend this workflow. Keep the existing project manifest and Store. Preserve WFC, blocks, unrelated map data and projects without later areas.
- **Packing.** Reconcile [reward validation](../../../../CreatureGathererTools/crates/core/src/rewards.rs), snapshot and [FX profile](../../../src/engine/world/Encounter.hpp) assumptions about 8 source zones and 5 tables. Preserve the fixed 32,768-byte encounter row block and A1 rows. Prove the additional nine chunks and five tables with a fixture before publishing content. Check actor coordinates, reachable face approaches, actual compiled 128-byte chunk slots, 12 globals, text limits, flags and script guards. No new VM opcode is planned.
- **Map.** Proposed A2 bounds x24–47 and y8–19 cover chunks 67–69, 99–101 and 131–133. Replace the solid tile at (20,10) with a distinct walkable boarding mark. Only a fresh A while standing there after `flag_beta_complete` crosses to (24,10). A fresh A at (24,11) returns freely to (20,9). Arrivals are safe and have no trigger. Inspect adjacent wall art and prove the boundary cannot be crossed on foot. The board is accessible but inert before victory. This is the single extra walkable cell in town.
- **Bay landmarks.** Rest (28,11), station 1 (27,10), plot 1 (28,12), boss (44,16) facing approach (43,16). Keep dry routes around the wildlife and a solid water edge. Reserve two accessible targets for the [existing fishing and fossil plan](../2026-12-14-fishing-fossil/design.md). No link to an unbuilt region. Keep the first trainer and ending intact.
- **Wildlife.** Use current species IDs 0, 3, 6, 9 and 14 for wild tables, levels 4–6. Reuse current per-species draw rates. Favor squid and SkitterCrab near the shore. Keep field-only rewards independent. A sample water offer is 6, 3, 14 subject to native label and station validation. Keep immediate starters in town only. Use a single level-10 BiggestSquid, species 8, for trainer row 25 after verifying the append position. Preserve all flag assignments and check for collisions with arena rewards.
- **Runtime.** [World](../../../src/engine/world/World.cpp), [VM](../../../src/vm/ScriptVM.cpp) and [renderer](../../../src/engine/draw.h) have first-plot assumptions. [LureStation](../../../src/engine/world/LureStation.cpp) has a shared box display and fixture-only test rows. A second site needs actual packed-data proof. Keep a single active reservation, distinguish the active box, count only completed manual steps and preserve interrupted-save recovery. Preserve [v3 offsets](../../../src/save/SaveFile.hpp), including story bits 0–47, station bytes 8–9 and coins at 63.
- **Scope boundaries.** Serialize common map and data edits with ongoing `ed7.2`. Keep new species out of this first crossing. W2-A unlocks `jp8.12.1.5` for coordinated FF-4 authoring. Prefer integrating field actions after the core round trip. W0-2 is a shared tile prerequisite of `jp8.12.1.6`, `jp8.12.3.6` and `jp8.12.3.9`. Those tasks also need their own Fossil Grotto and Market City maps, outside this plan. Completing the library alone does not deliver those areas.

## Shared verification

Use the current [project](../../../cgfx-project.json), supported editor and CLI, one serial generation and AVR build directory, and isolated candidates for shared outputs. Record source revisions, CLI identity, build flags, timings and artifact hashes. Follow both repositories' tracking rules for sibling work. Keep pre-existing work intact. Before and after builds check available disk space. Use only `make gen` for generated game data. Test the builder separately in a candidate since it writes the map, sheets and project.

Run named device sketches with the verified headless Ardens executable. For example, `make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_world_player.ino ARDENS="$ARDENS"` includes the stack suite. Use `make fxtest-headless FXTEST_INOS="tst/fxdatatest/test_encounter.ino tst/fxdatatest/test_lure_station.ino" ARDENS="$ARDENS"` for additional suites. Run focused tests per change and a single final gate on the integrated build.

The GS-3 report measured 29,494 bytes flash, 1,742 static and 202 bytes flash free. The earlier world design's 29,184-byte target is already exceeded. Only 52 bytes separate that measurement from the 150-byte minimum reserve. Measure a fresh whole-image baseline before committing to runtime changes. Preserve game behavior and prove stack headroom on the device path.

## SR · Give the starter area safe paths and recognizable wild patches

**CreatureGathererFX-jp8.13** — First-area gameplay and tile authoring. Let players walk to every service or the trainer safely and enter marked ground to use GATHER. Source observation FB-5 stays in the read-only 35he log.

Separate encounters from walkability in tools/build-starter-area.mjs, TSX, manifest, catalog and previews. Proposed wild cells are x18–20 y4–6 plus (16,9) and (17,9). Use a continuous tall-grass or cap motif and distinct tracked sand. Move scattered wild art off safe cells. Split GIDs where necessary. Preserve pinned landmarks, guide, boss, door, void and fixtures. Update stale tests and guide text. Reuse the existing StepEvent gate and preserve station and plant ticks.

**Acceptance** — Before boarding, prove 93 walkable cells, 11 wild and 81 connected safe player positions excluding the guide. Check safe access to every landmark, both doors, boss and patches. Force a hit on wild ground with a fit party and zero encounter RNG on safe steps. Cover blocked, scripted and manual moves, empty party and chunk edges. Check native views. Run node tools/build-starter-area.mjs twice in isolation, make gen, make verify-generated, make test-beta-area, make test-world-script-profile, make test-encounter-profile, make encounter-packed-profile-check, make test and make testvm. Device test_world_player, test_encounter, test_lure_station and test_stack. Preserve rates, rewards, saves and collision.

## W0-1 · Validate connected areas through the native project loader

**CreatureGathererFX-jp8.12.4.1** — CreatureGathererTools core. Compile a two-area fixture and report reachable paths. Keep single-area projects usable.

Reuse field_sources::discover_area_paths beside beta_area across build, snapshot, validation and editor. Extend field, shop and arena discovery to support area bounds, safe and wild tiles, plot/site identities, rosters and guarded links. Bind stable IDs independently of file order. Check walks and explicit warps by flag state. Validate face targets from the player’s chunk. Keep 48 story bits, existing IDs, 128-byte slots and 12 globals.

**Acceptance** — Run cargo test --locked -p cgfx-core in Tools. Demonstrate a two-way gated fixture. Reject overlapping areas, duplicate IDs, unsafe or scripted arrivals, unreachable actions, locked returns, pre-boss bypass, dangling links, missing zones, invalid plot/item, group or roster and slot/page overflow. Show one-area parity and matching editor and build diagnostics. Record paired revisions.

## W0-2 · Extend the Six Habitats sheets with movement and encounter roles

**CreatureGathererFX-jp8.12.4.2** — FX world and art. Supply the shared habitat library for the Bay and later landmarks while preserving the safe first-area build.

Use the approved 80-cell atlas, cgfx-project.json, both sheets, TSX, world-assets metadata and native preview. Preserve existing frames and collision corrections. Proposed mapping 769–848 for atlas cells 0–79. Verify current occupied ranges. Keep editor index zero blank and space for the last GID. Distinguish dry routes, wild patches, blocked water and solid shore. Starter regeneration must retain the library.

**Acceptance** — Validate 16×16 binary crops against atlas, end frames, TSX props, GID ≤1023, firmware frame N−1 versus editor N and no identical safe/wild art. Show a 128×64 dry jetty and reachable tidal patch in a fixture. Repeat generation in isolation. Run make gen, make verify-generated, make test-manifest, make test-beta-area, make test-pack-parity and paired Tools cargo test --locked -p cgfx-core. Existing map and collision semantics stay intact.

## W0-3 · Generate multiple encounter zones, station rows and area rewards

**CreatureGathererFX-jp8.12.4.3** — Tools core with FX profile consumers. Lift the eight-zone and five-table assumptions while preserving the fixed per-chunk runtime read. Use fixtures first.

Extend generation, snapshots, host and packed validation from one source. Load station and label rows across areas. Prove 6+9 chunks and two sets of five tables, legal sentinels, flags and append-only opponents. Validate shared draw rates by species, distinguish wild from field-only pools and derive plot rewards. Keep 2,048 × 16-byte rows, single chunk read and original A1 rows.

**Acceptance** — Run cargo test --locked -p cgfx-core, make gen, make verify-generated, make test-encounter-profile, make encounter-packed-profile-check, make test-world-script-profile, make world-script-profile-check, make test-pack-parity, make test-manifest and make test-beta-area. Reject duplicate zones, overflow, bad spans, plot collisions, invalid groups, missing labels, conflicting rates and bad flags. Show deterministic fixture output and single-area parity. Report cart footprint and CLI revision.

## W0-4 · Measure two-area crossing and shared prop costs on AVR

**CreatureGathererFX-jp8.12.4.4** — Isolated experiment before firmware changes. GS-3 had 202 bytes free, about 52 bytes above the 150-byte reserve. Rebuild for the actual baseline.

Exercise a fresh-A crossing, save and return, second trainer victory, plot and station in a fixture. Measure plot selection, reward lookup, station frame cost and combined image. Prefer scripts and generated data. Verify production FX tables alongside TEST and FX_READ_COUNTER substitutions. Preserve active reservation, saves, wallet, timing and first-area scripts. Retain a reproducible experiment.

**Acceptance** — Run make doctor, make ram, make test, make testvm and device test_beta_area, test_plant_stage, test_lure_station, test_stack on paired control and candidate. Measure flash, static, painted stack, frame cost and transition reads. Require ≥150 B free, static ≤2160 B and painted headroom ≥219 B. Record historical 29184 B target overrun. If short, file a measured trim prerequisite and keep adoption blocked. Demonstrate far-shore reload and distinct plot and station behavior.

## W2-A · Author Shellstone Bay terrain, landmarks and two-way boarding

**CreatureGathererFX-jp8.12.4.5** — FX world authoring. Produce a native editor candidate for the first connected area after the scoped owner decision on the route and Bay services. Keep later regions sealed.

Use data/areas/shellstone-bay.toml and maps/world_map.json through Store. Author the 24×12 Bay with safe paths, marked tidal ground, blocked water, rest, plot, station, boss and future field targets. Use a safe board at (20,10) and on-stand fresh-A departure gated by flag_beta_complete. Arrive at (24,10), return via (24,11) to (20,9) without a lock. No chained warp or bypass. Reserve FF-4 targets without duplicating field scripts. Stage a candidate until packing.

**Acceptance** — Show before/after native views and editor round trip. Prove all approaches, 94 A1 walkable cells including the board with 11 wild, inert before victory, guarded departure and ungated return. Reject ordinary walking across the area boundary. Check nine Bay chunks, safe non-trigger arrivals, no fixture changes, face reach from actual chunks, slot/page limits and repeated starter regeneration. Run cargo test --locked -p cgfx-core in Tools, make gen, make test-beta-area and make world-script-profile-check using the candidate and valid fixture data.

## W2-G · Compile the Bay roster, station, plot and boss progression

**CreatureGathererFX-jp8.12.4.6** — FX data authoring. Complete the Bay candidate with shipping roster data, progression and station offers. Leave fishing and fossil transactions to FF-4.

Author nine chunks, level 4–6 encounters, five ten-slot tables and stable species 0,3,6,9,14. Include a water-weighted base, matching draw facts, distinct local triples and renewable water lures. Use plot 1/item 4, site 1 and trainer 25 with species 8 level 10. Append the Shellstone victory flag without renumbering. Use the existing trainer_win global with trainer guards, short clear text and repeat-safe boss face. Retain trainer 24 and A1 outcome.

**Acceptance** — Run make gen, make verify-generated, make test-manifest, make test-pack-parity, make test-beta-area, make test-encounter-profile, make encounter-packed-profile-check, make test-world-script-profile, make world-script-profile-check and make testvm. Inspect both packed zone sets, station descriptor, plot reward, GATHER rates, glyphs, slots and trainer 24/25 separation. Show a repeat-safe victory and only documented A1 differences. No premature A3 warp or species 32–63.

## W2-P · Make the Bay plot and lure station independent of town

**CreatureGathererFX-jp8.12.4.7** — Implement the measured two-site path in firmware and native preview. Preserve one active visit across areas. Currently the VM receives plot 0 and all boxes use one display frame.

Use the proven mapping for stage checks, plot draw and harvest refusal/award. Maintain plot 0→item 1 and plot 1→item 4. Draw visit progress only on its own box. Show busy elsewhere and the correct offers after travel or reload. Keep plant clock and step counter, preserve held bait against fishing. No new save bytes or per-frame FX metadata reads. Align Tools idle preview. Respect in-progress LureStation.cpp changes.

**Acceptance** — Run make test, make testvm, make test-beta-area, make ram and device test_plant_stage, test_lure_station, test_lure_station_view, test_field_source, test_save, test_save_cuts and test_stack. Test both directions, plot growth, full stack, cancellation, busy, refusal/retry, single spend, held lure, exact site after manual save/reboot and unchanged HP, progress and coins. Verify actual packed rows alongside synthetic fixtures. Recheck reserves.

## W2-R · Integrate and verify a playable town–Shellstone round trip

**CreatureGathererFX-jp8.12.4.8** — Adopt the candidate in the shipping project, add permanent journey coverage and provide a reproducible build. Prove a playable Bay before field-source follow-up.

Integrate map, story, packed content, real station and plot logic and progression after review. Exercise clean boot, starter, first boss and post-win crossing. Check safe bypass and tidal battle, defeat recovery, second boss, explicit save on both shores and return. Keep next exit sealed. Include permanent Ardens coverage in the existing Makefile list. Preserve historical saves and participant builds.

**Acceptance** — Run make gen, make verify-generated, make test-manifest, make test-pack-parity, make test-beta-area, make encounter-packed-profile-check, make world-script-profile-check, make testvm, make test, make ram and the focused device journey plus test_stack. Run make final-gate ARDENS="$ARDENS" && make suite-report once for the settled batch. Record candidate hashes, resource and slot margins, round trip, defeat, manual save/reboot and victory-once proof. No participant playtest required.
