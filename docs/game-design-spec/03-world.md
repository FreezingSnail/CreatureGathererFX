# 3. Core loop, world and encounters

## Core gameplay loop

```
 empty start ──► guide gives a lure ──► set lure at box ──► choose starter
      │                                                    │
      │ step onto an encounter tile                        ▼
      ▼                                            walk / duel / grow
 wild duel begins
      ├─ WIN (ordinary wild) ─► heals + exp to living party members
      ├─ GATHER (wild only) ──► one draw roll per attempt: hit grants one lure
      ├─ ESCAPE (wild only) ──► return to world on the same tile
      └─ LOSE / DRAW ─────────► defeat recovery: party healed, returned to start
```

Growth runs on the same terminal edge as rewards: ordinary wild wins grant experience to every living party member, which can raise levels, grow max HP, and trigger authored evolution. The collection is the end game: chosen instances keep their species, level, attack kit and damaged HP state across resets.

## World and exploration

| Aspect | Design |
|---|---|
| Map | 256×256 tiles, authored as `maps/world_map.json`, packed into the FX image (tile 16×16 px) |
| View | Fixed player-centered camera; 8×4-tile (128×64 px) viewport; player drawn at screen (56, 24) |
| Chunks | 8×4-tile chunks (2048 total); tile property window caches a 9×5 area; script slot = 128 B per chunk |
| Player | Masked 16×16 chibi, 4 directions × (idle + 2 walk frames), packed as append-only FX field |
| Movement | One tile per 16 frames; priority LEFT > RIGHT > UP > DOWN; no diagonals; walk animation from the 16-px step |
| Collision | Destination tile must be in bounds, non-empty (GID ≠ 0) and carry `PROP_WALKABLE`; properties authored in `maps/tiles.tsx` (walkable / water / encounter / spare / plantable) |
| Interactions | Face tile + A: lure-box choice (box tile), plant/harvest (`PROP_PLANTABLE`), rest heal (authored rest tile), NPC dialogue — all script/data driven |

## World scripts and warps <span class="tag live">LIVE</span>

The shipping profile is the bounded event VM: one 128-byte slot per chunk (2048) plus 12 global slots (2060 total), big-endian operands, guarded operations executed one at a time with a single terminal request per dispatch (paged say, flags, warp, heal, plant/harvest, picker, give, move, train in the world; a text-only subset in battle). The world-script profile validator checks slot framing, guard targets, page counts, contexts and references before firmware compilation; zero-filled slots do nothing. Three warps are authored for the first area (door/teleport pair plus a flag-gated door), and defeat recovery warps to the authored start.

> **Current content status.** The authored first area is packed, not a test layout: every one of the 93 walkable cells in x8..23, y0..11 carries the encounter property, six zone defs (chunks 1, 2, 33, 34, 65, 66) cover those cells with the five authored tables, the lure box sits at (9,2), the plant plot at (14,2), the rest tile at (10,4), and the warp pair plus flag-gated door close the area. A fresh boot starts empty: the guide gives a lure, the box offers the starter, and the player then walks, draws lures in wild battles, chooses creatures at the box, rests, and can reach the fixed boss with no demo flags.

## Encounters

Wild battles trigger from world steps: after plants tick, the step commit checks the destination tile. If the tile carries `PROP_ENCOUNTER`, a **10% roll** starts an encounter. Selection is deterministic per zone:

- Zone definitions are packed per chunk: base table, table count, a 4-way group nibble map, and a signed level offset.
- The destination chunk's zone def selects its table (types 0–3 exposed); chunks without a def use the base table.
- A slot is rolled from 10 entries; the wild level is `clamp(floor(party average level) + zone offset, table floor, table ceil)`.
- The encounter catalog is **32 species** in shipping (ids 0–31); ids 32–63 are the opt-in expansion roster used by test builds only.

### First-beta tables <span class="tag cont">CONTRACT</span>

`data/beta-area.toml` pins exactly five 10-slot tables (base + spirit/water/wind/earth lure groups), levels 2–5, allowed species `[0, 3, 6, 9, 10, 12, 13, 14]`; `fxdata/data/encounters.txt` packs them in contract order behind six authored zone defs (group nibbles 1–4, inert 0/255 sentinels). Placeholder species (21/22) and expansion ids are excluded.

| Table | Group | Slots (species ids) |
|---|---|---|
| base | — | 0, 3, 6, 9, 10, 12, 13, 14, 0, 6 |
| spirit | type 0 | 9 × 6 heavy, 0 × 2, 6, 13, 3, 14 |
| water | type 1 | 6 × 6 heavy, 3, 9, 14, 0 |
| wind | type 2 | 0 × 4, 13 × 4, 9, 6 |
| earth | type 3 | 3 × 4, 14 × 4, 9, 6 |
