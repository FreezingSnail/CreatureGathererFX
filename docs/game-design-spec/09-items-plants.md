# 9. Items, economy and plants

## Items

| Item class | Ids / capacity | Behavior |
|---|---|---|
| Lures | 24 ids (`type×3 + tier`) | Drawn by GATHER in wild battles (species draw pair); spent one at a time at the lure box |
| Consumables | 8 ids | tonic/salve/elixir (heal 16/32/64), remedy/herb/nectar (cure), essence/crystal (charge) — battle item UI planned |
| Materials | derived per species | No battle drops: ordinary wins grant heals/XP only; lures come from GATHER draws (saturating bag at 99) |
| Key items | 8 bits, byte-packed | Unlocked by full-VM `GiveItem`; separate namespace from world flags |

- The bag is one Player-owned inventory (24 lure counts + 8 consumable counts, saturating at 99) and is the same instance used by the lure box, battles and the world.
- First-beta heal rewards: item 0/1, count 1 each, awarded on ordinary wild wins in the area.
- The bag UI contract is a non-wrapping 4-row list; the world root menu exposes BAG / COLLECTION / SAVE, with SAVE publishing an explicit checkpoint (`docs/save-system.md`); the battle item page remains planned under `jp8.5.19`.

## Plants

- Model: 32 plant indices, each with a 2-bit stage (0–3) packed into 8 bytes; two plant pairs of (3-bit type + active flag) per byte.
- Growth: a 128-step world ticker increments every stage (mod 4) for each committed step; the ticker and stage bytes persist in the save snapshot.
- Staged loop (shipped): face a plantable tile, A plants (stage 1); maturity holds at stage 3 until harvested — harvest grants one lure and resets to stage 1; a full bag holds maturity rather than overflowing.
