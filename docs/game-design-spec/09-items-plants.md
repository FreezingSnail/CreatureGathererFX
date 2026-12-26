# 9. Items, economy and gathering

## Items

| Item class | Ids / capacity | Behavior |
|---|---|---|
| Lures | 14 designs, 22 stacks | GATHER supplies the four common designs. DRAW supplies the other ten. |
| Consumables | 8 ids | tonic/salve/elixir (heal 16/32/64), remedy/herb/nectar (cure), essence/crystal (charge) — battle item UI planned |
| Materials | derived per species | No battle drops: ordinary wins grant XP only; lures come from GATHER draws (saturating bag at 99) |
| Key items | 8 bits, byte-packed | Unlocked by full-VM `GiveItem`; separate namespace from world flags |

- The bag is one Player-owned inventory (24 lure counts + 8 consumable counts, saturating at 99) and is the same instance used by the lure box, battles and the world.
- Market City sells Tonic, Salve and Elixir for 5, 10 and 20 coins respectively. Bell, Sponge, Dandelion and Acorn lures cost 5 coins each.
- BAG shows three illustrated stacks at a time. Up and down scroll without wrapping. Press A to inspect an item, left or right to browse its neighbors, and B to return to the list. Inspection never spends stock. The battle healing picker and shops retain four rows.
- Each zoom page pairs a 48×48 portrait with the item effect or lure tier and up to five lines of flavor text. The game draws the current spendable quantity over the packed artwork.

## Renewable lures

The four common lure families come from GATHER. Signs near stations give regional clues. The seven former planting sites have no timer, harvest or save state. The Plant creature type is unchanged.

Conelet supplies renewable Fine Sponge. The other Water sources in its wild tables still supply Pure Sponge. This preserves 22 repeatable fishing species across Shellstone and Grotto. Shellstone fossils cost one Sponge and Grotto fossils cost one Tooth per successful KEEP.
