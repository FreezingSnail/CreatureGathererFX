# 3. Core loop, world and encounters

Each of the seven regional captains waits inside a Gatherer’s Club. Face the door beneath the trophy and press A to enter. The mat leads back outside. Captains still check their regional objectives before battle.

## Core gameplay loop

```
 empty start ──► guide gives a lure ──► set lure at box ──► choose starter
      │                                                    │
      │ step onto an encounter tile                        ▼
      ▼                                            walk / duel / grow
 wild duel begins
      ├─ WIN (ordinary wild) ─► XP to living party members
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
| Interactions | Face tile + A: lure-box choice (box tile), regional lure clues, rest heal (authored rest tile), NPC dialogue — all script/data driven |

## World scripts and warps <span class="tag live">LIVE</span>

The shipping profile is the bounded event VM: one 128-byte slot per chunk (2048) plus 12 global slots (2060 total), big-endian operands, guarded operations executed one at a time with a single terminal request per dispatch (paged say, flags, warp, heal, picker, give, move, train in the world; a text-only subset in battle). The world-script profile validator checks slot framing, guard targets, page counts, contexts and references before firmware compilation; zero-filled slots do nothing. Three warps are authored for the first area (door/teleport pair plus a flag-gated door), and defeat recovery warps to the authored start.

Seven signs near the regional lure boxes teach GATHER, lure sources and field collection. Read one by facing it and pressing A. Signs do not consume a turn or award an item. The guide supplies the first lure for choosing a starter.

## Encounters

A completed manual step checks the destination tile. If the tile carries `PROP_ENCOUNTER`, a **10% roll** starts an encounter. Selection is deterministic per zone:

- Zone definitions are packed per chunk: base table, table count, a 4-way group nibble map, and a signed level offset.
- The destination chunk's zone def selects its table (types 0–3 exposed); chunks without a def use the base table.
- A slot is rolled from 10 entries; the wild level is `clamp(floor(party average level) + zone offset, table floor, table ceil)`.
- The roster has 128 species. A wild encounter can yield a lure through GATHER.

### First-beta tables <span class="tag cont">CONTRACT</span>

`data/beta-area.toml` pins exactly five 10-slot tables (base + spirit/water/wind/earth lure groups), levels 2–5, allowed species `[0, 3, 6, 9, 10, 12, 13, 14]`; `fxdata/data/encounters.txt` packs them in contract order behind six authored zone defs (group nibbles 1–4, inert 0/255 sentinels). Placeholder species (21/22) and expansion ids are excluded.

| Table | Group | Slots (species ids) |
|---|---|---|
| base | — | 0, 3, 6, 9, 10, 12, 13, 14, 0, 6 |
| spirit | type 0 | 9 × 6 heavy, 0 × 2, 6, 13, 3, 14 |
| water | type 1 | 6 × 6 heavy, 3, 9, 14, 0 |
| wind | type 2 | 0 × 4, 13 × 4, 9, 6 |
| earth | type 3 | 3 × 4, 14 × 4, 9, 6 |
