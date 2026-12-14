# PROPOSED · Remaining seven connected areas (M0–M6 world)

**Status: PROPOSED design artifact for CreatureGathererFX-jp8.12.2.** Docs/design only.
No maps, contracts, code, beads, or shipping sources were edited. Planning choices below are
proposals for producer/owner adoption; no owner-gated claim is made.

Date: 2026-12-14 · Role: cg-world · Scope: post-beta remaining world after the accepted first-area
(`first-beta`, x8..23, y0..11). The seven proposed areas are **A2 Shellstone Bay**, **A3 Huskfield
Village**, **A4 Dewcap Grove**, **A5 Market City**, **A6 Crystal Cavern**, **A7 Fossil Grotto**, and
**A8 Reliquary Steps** (PROPOSED seventh-area capstone using only approved habitat vocabulary).

## 1. Observed current constraints (inputs to this proposal)

These are inspected facts, not implementation results. No test or build was run for this design.

- **First-beta contract** (`data/beta-area.toml`, `maps/world_map.json`): bounds x8..23, y0..11;
  start (12,4), guide (16,4), rest (10,4), box (9,2), plant plot index 0 (14,2), boss face (21,9)
  → trainer row 24 (species 31, level 8), `flag_beta_complete`. Allowed species
  `[0,3,6,9,10,12,13,14]`; five 10-slot tables (base, spirit/water/wind/earth); levels 2–5.
  Authored chunks: 1, 2, 33, 34, 65, 66. A device fixture occupies chunk 1023.
- **Script profile**: 2048 chunk slots × 128 B plus exactly 12 global slots = 2060 slots. The 12
  global hooks in shipping order are `start, battle_open, wild_win, chosen, refused, draw_miss,
  defeat, trainer_win, draw_hit, draw_full, moved, blocked`. `trainer_win` is one 128 B slot
  (currently guarded `if trainer 24 ...`). `warp` is legal only in `on face`, `on stand`, `on
  defeat`.
- **Save v3**: `SAVE_VERSION = 3`, fixed 64-byte snapshot, wire offsets fixed. `flags[8]` = 64 bits;
  bits 0..4 used (`flag_beta_complete`, `flag_door`, `flag_gift`, `flag_lesson`, `flag_started`),
  59 bits free. `plantStages[8]` holds 32 two-bit stage indices; only index 0 is authored today.
  `plantPairs[2]` is two bytes of four-bit pair records. No new save fields are required.
- **Plants**: `PlantGameState::tick()` advances one shared ticker and calls `incrementAll()` at
  128 steps; plants share the clock. The runtime currently hardcodes plot index 0 and harvest item
  `item::lureId(0,1)=1`. Stage guards and `plant N`/`harvest N` protocol exist, but
  `facts.stagePlot` is fixed to 0 and the reward is a single constant.
- **Encounters**: `fxdata/data/encounters.txt` authors `zoneDefs` (currently 8 entries, 2 inert
  sentinels) expanded by cgfx-tools into one fixed 16-byte row per chunk
  (`fxdata/generated/encounterRows.bin` = 32,768 B already allocated; `tables` grow by 12 B per
  10-slot table; `tableBase`/`tableCount` are bytes). Every chunk with encounter tiles needs a
  zone or the active lure clears on chunk change. Encounter selection and validation currently cap
  species IDs at 31; species 32–63 require `CreatureGathererFX-ed7.2` (which this bead blocks).
- **Trainers**: `data/opponents.csv` has 25 rows (indices 0..24); row 24 is the beta boss. `train N`
  indexes opponent rows; rows 25..31 are free for seven new bosses.
- **Tiles/GID**: 10-bit GIDs 1..1023; shipping `maps/tiles.tsx` has 768 frames (GIDs 1..768),
  authored map uses 52 distinct GIDs, max GID 631. Approved Six Habitats atlas is **one shared
  80-tile sheet** (8×4 scene studies use 8×4 tiles each), not 80 per habitat.
- **Budgets**: packet-supplied measured whole image **28,038 B flash / 1,708 B static SRAM**;
  planning flash cap ≤29,184 B (512 B reserve), hard ≤29,696 B; static ≤2,160 B; painted stack
  ≥219 B including ~69 B ISR (~150 B effective reserve). `dist/fxdata.bin` currently **829,952 B**
  (data payload 796,995 B + 32,768 B save region, padded); confirm packer's exact cart ceiling in
  the generator leaf. Fixed map/script arrays (`map.bin` 131,072 B, `raw_map.bin` 131,072 B,
  `scripts.bin` 263,680 B source file) do not grow with area count; packed growth is art, text,
  opponent rows, and data tables.
- **Six Habitats approval** (`docs/overworld-habitats.html`, `docs/overworld-explorations.md`,
  `docs/assets/habitat-tiles/`): art direction approved 2026-12-14; studies are visual references
  with local tile IDs and no movement/encounters/scripts. Shipping sheet/map unchanged.

## 2. World layout and warp graph (PROPOSED)

All new bounds are chunk-aligned (8×4-tile chunks), disjoint from first-beta chunks and chunk 1023,
and inside the 256×256 map. Each area is a bounded rectangle with one walkable, non-encounter
entry/return pocket.

| Area | Bounds (inclusive) | Chunk IDs (cols × rows) | Entry from | Return to |
|---|---|---|---|---|
| A2 Shellstone Bay | x24..47, y8..19 | cols 3–5, rows 2–4: 67–69, 99–101, 131–133 | A1 trigger (20,10) → arrival (24,10); gated `flag_beta_complete` | A2 trigger (24,11) → A1 arrival (20,9); ungated |
| A3 Huskfield Village | x48..71, y8..19 | cols 6–8, rows 2–4: 70–72, 102–104, 134–136 | A2 trigger (47,10) → arrival (49,10); gated `flag_shellstone_complete` | A3 trigger (48,11) → A2 arrival (46,10); ungated |
| A4 Dewcap Grove | x48..71, y20..31 | cols 6–8, rows 5–7: 166–168, 198–200, 230–232 | A3 trigger (60,19) → arrival (60,21); gated `flag_huskfield_complete` | A4 trigger (61,20) → A3 arrival (60,18); ungated |
| A5 Market City | x24..47, y20..31 | cols 3–5, rows 5–7: 163–165, 195–197, 227–229 | A4 trigger (48,26) → arrival (46,26); gated `flag_dewcap_complete` | A5 trigger (47,27) → A4 arrival (49,26); ungated |
| A6 Crystal Cavern | x24..47, y32..43 | cols 3–5, rows 8–10: 259–261, 291–293, 323–325 | A5 trigger (36,31) → arrival (36,33); gated `flag_market_complete` | A6 trigger (37,32) → A5 arrival (36,30); ungated |
| A7 Fossil Grotto | x48..71, y32..43 | cols 6–8, rows 8–10: 262–264, 294–296, 326–328 | A6 trigger (47,38) → arrival (49,38); gated `flag_crystal_complete` | A7 trigger (48,39) → A6 arrival (46,38); ungated |
| A8 Reliquary Steps | x48..71, y44..55 | cols 6–8, rows 11–13: 358–360, 390–392, 422–424 | A7 trigger (60,43) → arrival (60,45); gated `flag_fossil_complete` | A8 trigger (61,44) → A7 arrival (60,42); ungated |

**Warp rules (validate on host against packed collision, not WFC/art):**

1. Every warp is a directed trigger-tile → arrival-tile edge in the table above. Arrival tiles have
   no `on stand`/`on face` script and are walkable, non-encounter, and distinct from every trigger
   tile, so arrival cannot bounce.
2. Entry warps are guarded by the prior area's boss flag; return warps are ungated. Once an area is
   entered, every warp in it is usable (no trap, no unreachable warp, no one-way edge). Host
   validation starts at (12,4), walks the packed collision graph, simulates flag progression, and
   requires every trigger and arrival to be reachable with the expected flags and to round-trip.
3. The A1 change is additive and post-boss: tile (20,10) becomes a walkable **non-encounter**
   boarding trigger (inert without `flag_beta_complete`); (20,9) already exists and stays
   non-trigger. No first-area walkability, collision, encounter zone/table, script, flag or boss
   behavior changes before `flag_beta_complete`; first-area tests add only this named post-boss
   exception and its return, mirroring the bead-note proposal. The retired November Shellstone
   candidate/patch is not applied or claimed.
4. Save on the far side reloads at the saved location (existing v3 `playerLocation`) and the
   ungated return warp still works. Global `on defeat` stays `heal; say; warp start` to first-beta
   start for all areas (first-area behavior unchanged; optional nearest-rest defeat is NOT proposed).

## 3. Shared per-area content contract outline

Propose one file per area, `data/areas/<slug>.toml`, using the existing `beta-area.toml` authored
subset (tables, bare keys, strings, ints, bools, int/string arrays) and a new multi-contract reader.
`data/beta-area.toml` keeps its current keys/semantics. Common outline:

```toml
contract = "area"                  # revision, scope = "post-beta"
revision = "2026-10-12"
slug = "shellstone-bay"            # stable id; never inferred from names
encounters_source = "../fxdata/data/encounters.txt"

[area]                             # inclusive tile bounds; entry/exit coordinates
min_x/max_x/min_y/max_y/start_x/start_y
entry_triggers = [...]; exit_triggers = [...]; arrival_tiles = [...]
rest_x/rest_y; box_x/box_y; npc markers
[plant_source] plot_index = 1..7; lure_type = 0..3; lure_tier = 1..3; item_id = derived
[[draw.chance]] species, percent       # one row per allowed species (≤31 now; 32..63 after ed7.2)
[encounters] allowed_species, level_min, level_max, table_count = 5, slots_per_table = 10
[[encounters.table]] name, lure_type, species[10]   # base + spirit/water/wind/earth
[encounters.zones] chunk_ids = [...]; table_base; type_mask = 15; nibbles = [1,2,3,4]
[boss] species, level, trainer_row (25..31), victory_flag = "flag_<area>_complete"
```

- **Roster rule**: each area lists a shipping-safe roster (species 0..31 only) implementable now,
  plus a target expansion roster (species 32..63) that may be added only after `ed7.2` raises the
  encounter selector/checker cap, adds expansion battle/party art and draw-chance validation. Each
  allowed species needs one `draw.chance` row; no out-of-area/placeholder species (21/22) allowed.
- **Encounter zones**: give every reachable chunk in each area a zone def (same area table base,
  nibbles 1..4) so an active lure is not cleared on safe chunks; mark only designated encounter
  patches with the `encounter` tile property, keeping landings, return paths, rest/box pockets and
  boss approaches non-encounter. Each area adds 5 tables (35 total, 420 B) and ~9 zone entries;
  generator must lift the source 8-zone sentinel assumption and keep per-chunk rows within the
  fixed 32,768 B table. Tables build indices must stay ≤255.
- **Flags**: append `flag_shellstone_complete` (bit 5), `flag_huskfield_complete` (6),
  `flag_dewcap_complete` (7), `flag_market_complete` (8), `flag_crystal_complete` (9),
  `flag_fossil_complete` (10), `flag_reliquary_complete` (11) after existing 0..4, never renumber.
  12/64 bits used; 52 spare. No new save field; `SAVE_VERSION` and offsets unchanged.
- **Text**: one `say {line1|line2}` page = 2 rows × 18 chars; at most 6 pages on any reachable path
  including adjacent commands; each chunk slot ≤128 B (zero-filled slots free). New area text lives
  in chunk-local scripts; global hooks stay 12 slots. `trainer_win` gains only compact guarded flag
  sets/ending inside its existing 128 B slot (author + measure; no new global slot / ABI reorder).
- **Checkpoint/return**: each area has one rest tile (`on face; heal; say {Party rested}`) and a
  spare box prop (`picker regular` guarded by `flag_started`) near its entry pocket; saves remain
  explicit SAVE at quiet world boundaries, not autosave. Each boss face script is repeat-safe:
  after its victory flag it says a cleared line and stops; before the flag it runs `train <row>`.
  Ending behavior per area: victory sets area flag, prints at most one short confirmation (capstone
  prints the final ending line under `if trainer 31`/frame guard), leaves the player in control;
  no forced warp, return chain always open.

## 4. Per-area designs

Tile budgets below count **distinct GIDs used in the area** and **new appended sheet frames**
(shared 80-tile atlas mapped to new GIDs 769..848; GID 0 void; 10-bit max 1023; existing GIDs
1..768 unchanged). Sum of new frames: 14+12+13+14+11+12+0 = 76 of 80 (4 atlas tiles spare),
ending at GID ≤848 with 175 GIDs unused. All new frames are authored by cg-art into
`images/tiles.png`/`tiles-editor.png` from the approved atlas; TSX adds explicit `walkable`,
`water`, `encounter`, `spare`, `plantable` properties; no PNG-only inference.

### A2 · Shellstone Bay (habitat: Shellstone)

- **Bounds/chunks**: x24..47, y8..19 (288 tiles); chunks 67–69, 99–101, 131–133.
- **Entries/exits**: entry from A1 (20,10)→(24,10) gated `flag_beta_complete`; return (24,11)→(20,9)
  ungated; exit east (47,10)→A3 (49,10) gated `flag_shellstone_complete`; return from A3
  (48,11)→(46,10) ungated.
- **Pocket/landmarks**: dry landing (24,10); rest (28,11), box prop (27,10), plant plot index 1
  (28,12) → item 4 (water tier-1); jetty/pier landmark; shallow pool as one marked encounter patch
  with dry walkable route around it; water non-walkable. Boss tile (44,16), faced from (43,16).
- **Roster**: shipping [0, 3, 6, 9, 14]; target expansion [40 Conelet, 41 SpireSquid, 42 Horseshoe,
  43 Shieldshoe, 44 SiltSkorp] (blocked on ed7.2). Draw chances: current-beta pattern 75% for
  first-tier and 50% for others, exact authored values pinned in contract.
- **Boss/progression**: trainer row 25, species 8 (BiggestSquid), level 10, single creature;
  victory sets `flag_shellstone_complete`; repeat face says cleared line.
- **Ending/return**: area-clear confirmation only; ungated return to A1 and exit to A3 after flag;
  defeat returns to first-beta start.
- **Style match**: paired tracks cross sand by the jetty; two spiral fossils exposed by tide echo
  Conelet/Horseshoe; quiet sand path, solid shadows, walkable dry jetty, non-walkable water.
- **Lure source**: plant index 1, water tier-1 (item 4); optional box pocket uses existing picker.
- **Tile budget estimate**: 28 distinct GIDs, 14 new frames (GIDs 769..782); landings/rest/box/boss
  approach non-encounter; pool patch encounter.
- **Contract outline**: `data/areas/shellstone-bay.toml`: bounds/triggers/arrival tiles above;
  `[plant_source] plot_index=1, lure_type=1, lure_tier=1, item_id=4`; allowed species [0,3,6,9,14]
  (then +[40..44]); levels 4..6, level_offset 0; five tables (base + four lure groups) weighted to
  water/earth; zones = nine chunks above, table_base = next free index, type_mask 15, nibbles
  [1,2,3,4]; boss row 25 / species 8 / level 10 / flag_shellstone_complete.

### A3 · Huskfield Village (habitat: Huskfield)

- **Bounds/chunks**: x48..71, y8..19 (288 tiles); chunks 70–72, 102–104, 134–136.
- **Entries/exits**: entry from A2 (47,10)→(49,10) gated `flag_shellstone_complete`; return
  (48,11)→(46,10) ungated; exit south (60,19)→A4 (60,21) gated `flag_huskfield_complete`; return
  from A4 (61,20)→(60,18) ungated.
- **Pocket/landmarks**: entry (49,10); rest (53,11), box prop (52,10), plant plot index 2 (53,12) →
  item 10 (earth tier-1); house/granary door landmark; one-tile road to door; decorative seedpods
  echo weevil backs (flowers/crops decorative only — gathering is the scripted plantable plot).
  Boss tile (64,10), faced from (63,10).
- **Roster**: shipping [3, 9, 12, 14]; target expansion [32 NibWeevil, 33 HuskWeevil, 34
  GranaryWeevil, 39 MossMole] (ed7.2-gated).
- **Boss/progression**: trainer row 26, species 4 (ScatterCrab), level 12; sets
  `flag_huskfield_complete`.
- **Ending/return**: cleared line; ungated west return and post-flag south exit; defeat → A1 start.
- **Style match**: ribbed seedpods echo weevils' backs; dark roof frames a pale gable and a single
  tile of road leads to the door; quiet timber/stone path, solid roof shadow.
- **Tile budget**: 24 distinct GIDs, 12 new frames (GIDs 783..794).
- **Contract outline**: `data/areas/huskfield-village.toml`: bounds/triggers as above;
  `[plant_source] plot_index=2, lure_type=3, lure_tier=1, item_id=10`; allowed [3,9,12,14] (+
  [32,33,34,39]); levels 6..8; five earth/plant-weighted tables; zones nine chunks; boss row 26,
  species 4, level 12, flag_huskfield_complete.

### A4 · Dewcap Grove (habitat: Dewcap)

- **Bounds/chunks**: x48..71, y20..31 (288 tiles); chunks 166–168, 198–200, 230–232.
- **Entries/exits**: entry from A3 (60,19)→(60,21) gated `flag_huskfield_complete`; return
  (61,20)→(60,18) ungated; exit west (48,26)→A5 (46,26) gated `flag_dewcap_complete`; return from
  A5 (47,27)→(49,26) ungated.
- **Pocket/landmarks**: entry (60,21); rest (56,23), box prop (57,21), plant plot index 3 (56,24) →
  item 2 (spirit tier-2); giant spotted cap pond landmark with smaller caps beside a gap in the
  canopy; pond water non-walkable; mossy ground encounter patch away from the entry path. Boss tile
  (52,26), faced from (53,26).
- **Roster**: shipping [0, 6, 9, 12, 13]; target expansion [35 DewBud, 36 NectarBloom, 37 Sporeling,
  38 SporeKeeper, 60 SaplingSage, 61 GroveKeeper] (ed7.2-gated).
- **Boss/progression**: trainer row 27, species 29 (dragon), level 14; sets `flag_dewcap_complete`.
- **Ending/return**: cleared line; ungated return to A3 and post-flag west exit to A5; defeat → A1
  start.
- **Style match**: giant spotted cap marks the pond, smaller caps repeat beside a gap in the canopy;
  quiet paths, solid canopy shadow, white ripples only on water.
- **Tile budget**: 26 distinct GIDs, 13 new frames (GIDs 795..807).
- **Contract outline**: `data/areas/dewcap-grove.toml`: `[plant_source] plot_index=3,
  lure_type=0, lure_tier=2, item_id=2`; allowed [0,6,9,12,13] (+[35,36,37,38,60,61]); levels
  8..10; five spirit/water/plant-weighted tables; zones nine chunks; boss row 27, species 29,
  level 14, flag_dewcap_complete.

### A5 · Market City (habitat: Market)

- **Bounds/chunks**: x24..47, y20..31 (288 tiles); chunks 163–165, 195–197, 227–229.
- **Entries/exits**: entry from A4 (48,26)→(46,26) gated `flag_dewcap_complete`; return
  (47,27)→(49,26) ungated; exit south (36,31)→A6 (36,33) gated `flag_market_complete`; return from
  A6 (37,32)→(36,30) ungated.
- **Pocket/landmarks**: entry (46,26); rest (40,26), box prop (40,24), plant plot index 4 (39,24) →
  item 7 (wind tier-1); striped-awning shop front with sprout and glass tower landmark; crossing
  lines up with the shop door between flats; shop front is dialogue-only landmark (no shop economy
  proposed); plaza paving encounter patch on main route only. Boss tile (30,26), faced from (29,26).
- **Roster**: shipping [9, 10, 11, 13, 24]; target expansion [53 Tuftling, 54 GustTuft, 55
  StaticMite, 56 ChimeSeed, 57 BoughBell] (ed7.2-gated).
- **Boss/progression**: trainer row 28, species 24 (zap), level 16; sets `flag_market_complete`.
- **Ending/return**: cleared line; ungated return to A4 and post-flag south exit to A6; defeat → A1
  start.
- **Style match**: sprout above striped awning; crossing lines up with shop door between flats and
  glass tower; quiet paving, solid awning shadow, clean 1bpp silhouettes.
- **Tile budget**: 28 distinct GIDs, 14 new frames (GIDs 808..821).
- **Contract outline**: `data/areas/market-city.toml`: `[plant_source] plot_index=4, lure_type=2,
  lure_tier=1, item_id=7`; allowed [9,10,11,13,24] (+[53,54,55,56,57]); levels 10..12; five
  wind/spirit-weighted tables; zones nine chunks; boss row 28, species 24, level 16,
  flag_market_complete.

### A6 · Crystal Cavern (habitat: Crystal)

- **Bounds/chunks**: x24..47, y32..43 (288 tiles); chunks 259–261, 291–293, 323–325.
- **Entries/exits**: entry from A5 (36,31)→(36,33) gated `flag_market_complete`; return
  (37,32)→(36,30) ungated; exit east (47,38)→A7 (49,38) gated `flag_crystal_complete`; return
  from A7 (48,39)→(46,38) ungated.
- **Pocket/landmarks**: entry (36,33); rest (40,34), box prop (40,33), plant plot index 5 (41,34) →
  item 11 (earth tier-2); timber-entrance lantern landmark, white crystal facets and split geode
  flanking a dark path; floor black, rock edges and water white, player keeps normal colors;
  encounter patch is dry cave floor only (not water). Boss tile (30,38), faced from (29,38).
- **Roster**: shipping [9, 10, 14, 15]; target expansion [48 CoalGrub, 49 CinderCocoon, 50
  FurnaceBeetle, 51 Flintling, 52 GeodeGuard] (ed7.2-gated).
- **Boss/progression**: trainer row 29, species 30 (skull), level 18; sets `flag_crystal_complete`.
- **Ending/return**: cleared line; ungated return to A5 and post-flag east exit to A7; defeat → A1
  start.
- **Style match**: lantern picks out the timber entrance; white facets and split geode flank the
  dark path; black floor with white rock edges/water, solid dark shadows.
- **Tile budget**: 24 distinct GIDs, 11 new frames (GIDs 822..832).
- **Contract outline**: `data/areas/crystal-cavern.toml`: `[plant_source] plot_index=5,
  lure_type=3, lure_tier=2, item_id=11`; allowed [9,10,14,15] (+[48,49,50,51,52]); levels 12..14;
  five earth/spirit/fire-weighted tables; zones nine chunks; boss row 29, species 30, level 18,
  flag_crystal_complete.

### A7 · Fossil Grotto (habitat: Fossil)

- **Bounds/chunks**: x48..71, y32..43 (288 tiles); chunks 262–264, 294–296, 326–328.
- **Entries/exits**: entry from A6 (47,38)→(49,38) gated `flag_crystal_complete`; return
  (48,39)→(46,38) ungated; exit south (60,43)→A8 (60,45) gated `flag_fossil_complete`; return
  from A8 (61,44)→(60,42) ungated.
- **Pocket/landmarks**: entry (49,38); rest (53,39), box prop (53,38), plant plot index 6 (54,39) →
  item 5 (water tier-2); four-tile ammonite landmark returning the shore shell as a large fossil;
  white water separates the lake from black cave floor; lake water non-walkable; dry fossil floor
  patch encounter. Boss tile (64,38), faced from (63,38).
- **Roster**: shipping [9, 14, 15, 3]; target expansion [45 ReefReaper, 46 Platefin, 47 AncientJaw,
  58 ShardWisp, 59 Reliquary, 62 FossilBloom] (ed7.2-gated).
- **Boss/progression**: trainer row 30, species 5 (ShatterCrab), level 20; sets
  `flag_fossil_complete`.
- **Ending/return**: cleared line; ungated return to A6 and post-flag south exit to A8; defeat → A1
  start.
- **Style match**: shell from the shore returns as a four-tile ammonite; white water separates lake
  from black cave floor; quiet dry route around lake, solid shadows.
- **Tile budget**: 26 distinct GIDs, 12 new frames (GIDs 833..844).
- **Contract outline**: `data/areas/fossil-grotto.toml`: `[plant_source] plot_index=6,
  lure_type=1, lure_tier=2, item_id=5`; allowed [9,14,15,3] (+[45,46,47,58,59,62]); levels 14..16;
  five water/earth/spirit-weighted tables; zones nine chunks; boss row 30, species 5, level 20,
  flag_fossil_complete.

### A8 · Reliquary Steps (PROPOSED capstone; no new habitat family)

- **Bounds/chunks**: x48..71, y44..55 (288 tiles); chunks 358–360, 390–392, 422–424.
- **Entries/exits**: entry from A7 (60,43)→(60,45) gated `flag_fossil_complete`; return
  (61,44)→(60,42) ungated; no further area exit (ending/return in area).
- **Pocket/landmarks**: entry (60,45); rest (56,47), box prop (56,46), plant plot index 7 (57,47) →
  item 3 (spirit tier-3); reliquary terrace using only approved Market/Crystal/Fossil vocabulary
  (shop-stone paving, geode facets, ammonite basin) with an orbit/relic motif; dry paving encounter
  patches only; no new water hazard. Boss tile (60,50), faced from (59,50).
- **Roster**: shipping [9, 10, 14]; target expansion [59 Reliquary, 62 FossilBloom, 63 OrbitRelic]
  (ed7.2-gated). (Counts toward ed7.2 obtainability; 59/62 shared with A7 is allowed.)
- **Boss/progression**: trainer row 31, species 31 (ardu), level 24; sets
  `flag_reliquary_complete`. (Optional post-ed7.2 retheme to species 63 is a separate proposal,
  not assumed.)
- **Ending/return**: on first victory `trainer_win` sets the flag and shows the final ending line
  once within the existing global slot (or the boss face repeat shows the cleared line if the
  ending is too large for the 128 B slot — measure; see leaf W0-4); player keeps control, can SAVE
  and backtrack through A7..A1; defeat → first-beta start. No forced return warp.
- **Style match**: shared approved vocabulary only; 0 new frames; preserves 1bpp, quiet paths and
  solid shadows. Explicitly a PROPOSED extra area because six habitat families yield six areas and
  the M6 eight-area arc needs one more beyond beta.
- **Tile budget**: 20 distinct GIDs, 0 new frames (reuses GIDs from A3–A7 plus beta stone).
- **Contract outline**: `data/areas/reliquary-steps.toml`: `[plant_source] plot_index=7,
  lure_type=0, lure_tier=3, item_id=3`; allowed [9,10,14] (+[59,62,63]); levels 16..18; five
  spirit-weighted tables; zones nine chunks; boss row 31, species 31, level 24,
  flag_reliquary_complete; ending text owned by cg-story.

## 5. Invariants preserving first-area accepted behavior

1. `data/beta-area.toml` remains the first-beta contract with same bounds, start, NPC/rest/box/
   plant coordinates, plant index 0 item 1, allowed species, five tables/levels, boss row 24
   species 31 level 8, and `flag_beta_complete`.
2. Existing flags keep IDs 0..4 and meanings; new flags append after; no flag renumber/reset.
3. Existing 12 global script hooks keep order and indices 0..11 (slot 2048..2059); no new global
   slot, no ABI/FX declaration reorder; no new `fxlayout.toml` entry order change. First-area
   global behavior identical; `trainer_win` existing row-24 branch behavior identical.
4. Existing tile GIDs 1..768, TSX properties and `images/tiles.png` frames unchanged; new GIDs
   append only (≤1023). Existing map chunks 1,2,33,34,65,66 collision/tiles unchanged except A1
   boarding tile (20,10) becomes walkable non-encounter post-boss trigger (inert before flag).
5. First-beta encounter tables/zone defs/rows and chunk zones unchanged; levels 2..5 and allowed
   species unchanged. First-area spawn/rest/box/plant/boss/ending/defeat warp unchanged.
6. Save v3 fixed: `SAVE_VERSION=3`, 64-byte snapshot, wire offsets unchanged, no new save fields;
   only existing flag bits 6..11 and existing plant stage indices 1..7 are newly used; first-area
   save payload behavior unchanged.
7. All first-area accepted tests remain green; new area content is host-validated before pack,
   no AVR code spent defending malformed authored data.

## 6. Dependency-linked implementation leaves (PROPOSED, bead-ready splits)

Symbolic IDs are proposals only; the producer should file/link them and owners should route per
`docs/agent-roles.md`. Map/contract/generator authoring leaves are cg-world/cg-tooling; tile art
is cg-art; runtime AVR/high-risk work is Sol-led with fresh control/candidate whole-image numbers
and independent review per the bead's WORKFLOW; cg-story owns final ending copy.

### Common foundation leaves (land before or alongside area leaves)

| Leaf | Deliverable / owned paths | Depends on | Acceptance / standard check |
|---|---|---|---|
| W0-1 | **Multi-area contract + validator** in Tools (`../CreatureGathererTools/crates/core`: per-area TOML schema/read, bounds/trigger/arrival validation, warp-graph connectivity from first-beta start, roster/draw-chance checks ≤ current cap, GID≤1023/frame count, flag append order/uniqueness, tableBase≤255/zone/chunk coverage, per-chunk script ≤128 B, pages ≤6, plant plot/item range; validate existing beta unchanged). Declare area records list in `cgfx-project.json` (additive, preserve `beta_area`). cg-tooling. Tests wired in existing `cargo test --locked -p cgfx-core` and a new Tools Make target invoked by FX `make test-contracts`/`make test-beta-area` as pinned by tooling. | This design accepted; generator owner serialization | Existing beta contracts/bytes unchanged; negative tests reject unreachable warp, out-of-bounds arrival, duplicate flag, bad GID, >6 pages; no AVR touched |
| W0-2 | **Habitat tile sheet append + TSX** (`images/tiles.png`, `images/tiles-editor.png`, `maps/tiles.tsx`): map approved 80-tile atlas to frames 768..847 (GIDs 769..848), override/collision props for new GIDs, preserve 0..767. cg-art + cg-world. Check: host TSX/GID validator and visual reference at native 128×64; existing selected sheet remains canonical. | Six Habitats approval; W0-1 imagery checks | Existing GIDs/properties byte-identical; new GIDs ≤848; explicit walkable/water/encounter/spare/plantable only where designed |
| W0-3 | **Area data generator expansion** in cg-tooling: multiple area contracts → `fxdata/data/encounters.txt`/generated rows; append opponent rows 25..31 in `data/opponents.csv`; per-area plant plot→item reward table; generate flags bits 5..11; keep `fxdata/generated/*` output for beta identical except declared append-only additions. Also expand source zoneDefs past 8 sentinels and update fixed-row tests while keeping `encounterRows.bin` 32,768 B. Check: `cargo test --locked -p cgfx-core`, `make gen`, `make verify-generated`, `make test-encounter-profile`, `encounter-packed-profile-check`, `make test-pack-parity`, `make test-beta-area`, `make test-manifest`. | W0-1 | First-area packed encounter/beta artifacts and all row 0..24 semantics unchanged; row bounds/trainer tests generalized preserving trainer 24; host-only validation |
| W0-4 | **Small runtime extension (measured AVR slice, Sol-led)**: (a) guarded boss-flag sets/ending in existing 128 B `trainer_win` global slot; (b) per-plot harvest reward/item and plot-selection fact so `plant N`/`harvest N`/`if stage N ...` work beyond index 0 (currently `facts.stagePlot=0` and `FIRST_BETA_HARVEST_ITEM` are constants); no new save bytes, no new global slot, no ABI reorder. Own `src/engine/world/World.cpp`, `src/plants/PlantGamestate.hpp`, VM fact plumbing if proven necessary. Check: fresh same-source default-flags control ELF + thin candidate; `make test`, `make testvm`, `make test-beta-area`, `make world-script-profile-check`, focused device `test_beta_area` + `test_stack`, `make ram`; target ≤29,184 B flash, static ≤2,160 B, painted stack ≥219 B. Stop/trim if over. | W0-3 (data/flag/flags generation); independent Sol review | First plot index 0/item 1 behavior byte-identical; train 24 path unchanged; measured whole-image delta and stack recorded; no per-frame FX metadata reads |
| W0-5 | **Story copy + area ending/cleared text** (`docs/` story notes/text pages): short cleared lines for A2–A8, final ending within page/global-slot limits; no runtime code. cg-story. | This design; W0-1 page limits | Text fits 2×18 chars per page, ≤6 pages/path, global slot budget verified in compile check |

### Per-area leaves (each = authoring / generator / runtime-or-integration; serialize shared files)

Each area below needs three bounded leaves; shared-file leaves (`maps/world_map.json`,
`fxdata/data/encounters.txt`, `data/opponents.csv`) serialize in one lane, while distinct
`data/areas/<slug>.toml` files may be prepared independently.

| Area | Authoring leaf (cg-world) | Generator leaf (cg-tooling + cg-world) | Runtime / integration leaf (Sol-led for runtime changes; else cg-world/gameplay proof) |
|---|---|---|---|
| A2 Shellstone | **W2-A** Author `data/areas/shellstone-bay.toml`, map region x24..47,y8..19/chunks 67..69,99..101,131..133, tiles from W0-2, landing/rest/box/plant/boss scripts, A1 boarding tile (20,10) post-boss additive change + A1/A2 warps. Deps: W0-1, W0-2. Check: host bounds/collision/warp reachability validator; beta tests with named boarding exception; no first-area pre-boss change. | **W2-G** Pack A2 contract: five tables/levels 4..6, 9 zone defs, draw chances, plant index1/item4, boss row 25 species 8 lv10, flag bit5. Deps: W0-3, W2-A. Check: `make gen`, `make verify-generated`, encounter/world-script-profile checks, packed collision reachability A1↔A2. | **W2-R** Integrate/verify far-side save+reload, fresh-input return crossing, lure retention across warp, encounter table at pool, rest/box/plant, defeat→A1 start; run focused device suite (`test_beta_area` expanded or new permanent suite wired via Makefile fxtest list) and `test_stack`. Deps: W0-4, W2-G, W2-A. |
| A3 Huskfield | **W3-A** Author `huskfield-village.toml` + map region x48..71,y8..19/chunks 70..72,102..104,134..136, rest/box/plant/boss scripts, warps to A2/A4. Deps: W0-2, W0-1, W2-A coordinates. Check: host validator, GID budget ≤24/12, script slot/page checks. | **W3-G** Pack five earth/plant tables levels 6..8, 9 zones, draw chances, plant idx2/item10, boss row 26 species 4 lv12, flag bit6. Deps: W0-3, W3-A. Check: gen/profile/packed reachability A2↔A3. | **W3-R** Integrate/verify entry gate flag_shellstone_complete, return ungated, plant reward idx2, boss flag, clear line; host + focused device suite/stack if runtime touched. Deps: W3-G, W0-4 (and W2-R integration lane). |
| A4 Dewcap | **W4-A** Author `dewcap-grove.toml` + map region x48..71,y20..31/chunks 166..168,198..200,230..232, scripts/warps A3↔A4↔A5. Deps: W0-1, W0-2. | **W4-G** Pack spirit/water/plant tables levels 8..10, 9 zones, draw chances, plant idx3/item2, boss row 27 species 29 lv14, flag bit7. Deps: W0-3, W4-A. | **W4-R** Gate swap A3→A4, return, plant idx3, boss/cleared line, save/return reload; checks as above per touched runtime. Deps: W4-G, W0-4. |
| A5 Market | **W5-A** Author `market-city.toml` + map region x24..47,y20..31/chunks 163..165,195..197,227..229, rest/box/plant/boss scripts, warps A4↔A5↔A6; shop landmark dialogue-only (no economy). Deps: W0-1, W0-2. | **W5-G** Pack wind/spirit tables levels 10..12, 9 zones, draw chances, plant idx4/item7, boss row 28 species 24 lv16, flag bit8. Deps: W0-3, W5-A. | **W5-R** Gate swap A4→A5, return, plant idx4, boss/cleared line, box/rest, reload/defeat; checks as touched. Deps: W5-G, W0-4. |
| A6 Crystal | **W6-A** Author `crystal-cavern.toml` + map region x24..47,y32..43/chunks 259..261,291..293,323..325, scripts/warps A5↔A6↔A7; black floor/white edges compliance. Deps: W0-1, W0-2. | **W6-G** Pack earth/spirit/fire tables levels 12..14, 9 zones, draw chances, plant idx5/item11, boss row 29 species 30 lv18, flag bit9. Deps: W0-3, W6-A. | **W6-R** Gate swap A5→A6, return, plant idx5, boss/cleared line, reload/defeat; checks as touched. Deps: W6-G, W0-4. |
| A7 Fossil | **W7-A** Author `fossil-grotto.toml` + map region x48..71,y32..43/chunks 262..264,294..296,326..328, scripts/warps A6↔A7↔A8, four-tile ammonite/lake rules. Deps: W0-1, W0-2. | **W7-G** Pack water/earth/spirit tables levels 14..16, 9 zones, draw chances, plant idx6/item5, boss row 30 species 5 lv20, flag bit10. Deps: W0-3, W7-A. | **W7-R** Gate swap A6→A7, return, plant idx6, boss/cleared line, reload/defeat; checks as touched. Deps: W7-G, W0-4. |
| A8 Reliquary | **W8-A** Author `reliquary-steps.toml` + map region x48..71,y44..55/chunks 358..360,390..392,422..424, capstone scripts/warps A7↔A8, 0 new tile frames reusing approved vocabulary, ending copy from W0-5. Deps: W0-1, W0-2, W0-5, W7-A lane. | **W8-G** Pack spirit tables levels 16..18, 9 zones, draw chances, plant idx7/item3, boss row 31 species 31 lv24, flag bit11; verify trainer_win global byte budget with row-24 branch + ending. Deps: W0-3, W8-A. | **W8-R** Integrate/verify final entry gate flag_fossil_complete, final boss win sets flag_reliquary_complete and shows ending once, no forced warp, SAVE/reload, return chain A8→A1, defeat→A1 start; full area-chain host reachability + focused device/stack checks, then settled final gate before batch commit. Deps: W8-G, W0-4, W2-R..W7-R integrated. |
| Expansion roster follow-on (ed7.2, already blocked by jp8.12.2) | **WX-A** Add target expansion rosters (32..63) and draw chances per area TOML, subject to ed7.2 ID cap/art validation. Not part of initial shipping-safe leaves. | **WX-G** Regenerate tables/zone rows/draw chance pack after ed7.2; validate IDs 32..63 and battle/encounter support. | **WX-R** Focused encounter/device proof for expansion species and battle sprites; fresh resource measurements. Deps: ed7.2, W0-1/W0-3, area leaves. |

### First-slice recommendation

Adopt leaves in this order to prove the data-directed model before multiplying areas: **W0-1 →
W0-2/W0-3/W0-5 → W2-A/W2-G → W2-R** (prove the additive post-boss A1↔A2 crossing, far-side save
reload, lure retention, and one new plant/table on host + device), then **W0-4** measured runtime
slice (plot reward/selection + guarded `trainer_win` flags) before **A3..A8** authoring/generator
leaves, then their runtime/integration proofs and final W8-R chain. A3..A7 authoring/generator
can batch after W0/W2 contracts stabilize, but map/encounters/opponents edits serialize in the one
build/authoring lane.

## 7. Risks and pitfalls to pin in implementation beads

- **Cart/image size**: `dist/fxdata.bin` 829,952 B measured; new growth is ~76 frames ×32 B
  (2,432 B art) + text + 7 opponent rows + zone table entries; fixed map/script/encounter row
  arrays are already allocated. Confirm packer ceiling in W0-3; do not assume cart headroom from
  file size alone. Keep `dist/fxdata.bin` and manifest checks in every generator leaf.
- **Flash/static/stack**: measured 28,038 B flash / 1,708 B static; planning cap ≤29,184 B leaves
  only 1,146 B for all runtime changes; static cap leaves 452 B. Keep logic data-driven (scripts,
  flags, generated tables); no per-area C++ branches, no new global slots, no additional save
  fields, no per-frame FX metadata reads, no float/double. W0-4 is a measured AVR slice with fresh
  same-source control and candidate whole-image numbers; stop and file a bounded trim if over cap.
- **Script slot map 2060**: 2048 chunk slots ×128 B + 12 globals; zero-filled slots free; multiple
  scripts in one chunk share the 128 B slot. `trainer_win` global is a shared 128 B budget — adding
  7 guarded boss branches plus ending must be compiled and counted (skip per-area `say` text there
  if needed; area capture point demonstrates cleared line at boss face). Verify via
  `world-script-profile-check` and VM host tests; do not add a 13th global unless a reviewed
  contract changes the profile (avoid: ABI/flash risk).
- **Glyph/text pages**: 2×18 chars/page, ≤6 pages per reachable path including adjacent commands;
  compile-time rejection with locations in Tools; no overlong/blank lines.
- **Encounter zone expansion**: source `zoneDefs` fixed 8 entries incl. sentinels; 7 new areas add
  ~63 zones. Generator must expand zones→per-chunk rows within 32,768 B and validate every chunk
  with encounter tiles has a zone; keep tableBase byte-safe; all five tables/area preserve lure
  mapping nibbles 1..4 (inert lure selects base offset 0). First-area zone defs/tables unchanged.
- **Species expansion**: encounter selector/checker caps IDs at 31 today; every area's initial
  roster is shipping-safe ≤31; 32..63 target rosters wait for ed7.2 (blocker edge already on this
  bead). Never author placeholder species 21/22 or unvalidated IDs. Draw chance rows are mandatory
  for every allowed species (P03 contract).
- **Trainer rows**: `data/opponents.csv` has 25 rows; append rows 25..31 for A2..A8 without
  changing rows 0..24. Update tests that pin total rows/trainer bounds while preserving `train 24`
  fixture semantics and beta boss identity.
- **Plant hooks**: `PlantGameState::tick()` increments all 32 stage slots together with one
  shared 128-step ticker; harvesting resets only that index (3→0→1), so plots share the clock but
  not individual timers. Runtime currently hardcodes plot 0 and item 1; extending to indices 1..7
  plus per-area reward requires the measured W0-4 slice and host validation; verify `plant N`,
  `harvest N`, `if stage N M` compile/VM behavior and that `plantPairs[2]` is or is not needed for
  the chosen growth pacing. Decorative crops/flowers never implement gathering; only the authored
  plantable prop + scripted harvest does.
- **Warps/WFC/collision**: WFC consumes blocks/recipes and does not prove route safety; decorative
  tiles/PNG never imply walkability. Validate packed collision connectivity from arrivals, every
  trigger/arrival reachable, gates require the prior boss flag, return ungated, arrival tiles never
  trigger warps, fresh-A/standing-trigger behavior proven on device, save/reload far side, and no
  walk bypass around gated boundaries (Beta tests pin the named boarding exception).
- **Blocks/landmarks**: `blocks.json` has only one rock-wall block; do not assume houses/trees
  prefabs exist. Reuse rock wall where it fits or author bounded reusable blocks as explicit
  authoring work; WFC hunks do not substitute for authored route/collision proof.
- **Art ownership/IDs**: approved studies use local IDs, separate from shipping sheet; do not
  replace the selected sheet or bake placements into new tile IDs silently. cg-art owns frame
  remapping into the selected sheet and both sheet copies; keep existing GIDs unchanged; 10-bit
  ceiling 1023 with only 175 GIDs spare after this proposal.
- **History**: November Shellstone crossing patch/contracts were retired; do not apply old patch,
  reuse retired flags/scripts, or claim existing crossing works. All new work starts from current
  paired Tools build and current post-piaw map.
- **Resource/verification discipline**: one owned AVR/generation lane; fresh same-source control
  ELF before candidate; report exact commands/results and storage handoff; worker closes nothing
  here (design bead reports ready-for-review; producer owns acceptance/review/closure).

## 8. Open creative decisions (max 3, PROPOSED)

1. **Seventh area identity (A8)**: six approved habitat families cover only six areas; M6's
   eight-area arc needs a seventh beyond `first-beta`. Proposal is *Reliquary Steps* using only
   approved Market/Crystal/Fossil vocabulary (0 new frames) with species 63 OrbitRelic flavor and
   a final ending. Alternative: focus the six habitats plus another approved-family area (requires
   new art approval) or close the world at seven areas total. Owner direction needed on A8 theme,
   name, final boss presentation, and whether A8 ends with an ending screen/message then manual
   SAVE/backtrack vs a return warp to A1.
2. **Progression topology**: proposal is a linear boss-flag chain A1→A2→…→A8 with ungated return
   edges and additive post-boss A1 boarding tile. Alternative: allow branching after A3/A4 (e.g.,
   Market ferry shortcut to Shellstone, or two-area open pairing) so players can choose area order
   while keeping (or relaxing) prior-boss gates. This changes warp scripts/flags only, not save
   schema, but must be pinned before authoring warps.
3. **Expansion roster timing and per-area lure box**: proposal ships each area with a shipping-safe
   ≤31 roster and keeps expansion species 32–63 behind ed7.2, plus a box prop/rest pocket in every
   area and escalating plant lure tiers. Alternative: keep only rest (no extra box) in later areas
   to force return to the beta box, or hold area leaves until ed7.2 so first releases include
   expansion rosters. Owner/producer choice affects A2..A8 contract values and dependencies.
