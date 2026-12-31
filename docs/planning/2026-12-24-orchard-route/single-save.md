# One save, all 128 species

[World review](world-review.html#quests) · [Run the model](single-save.cjs) · [Accepted families](accepted-families.json) · [Field pools and quests](world-plan.json)

**The proposed resource graph supports all 128 ownership records on one save, for each starter.** Keeping one living instance of every form simultaneously also fits, with no spare slot. Both conclusions depend on being able to revisit the proposed sites, obtain their tools, win the necessary battles and access every listed catch. This is a resource proof for the proposed tables. It does not simulate physical map traversal, actual saves or combat difficulty.

| Milestone on the same save | Occupied slots including party | Successful wild GATHERs | DRAW exchanges | In-place evolutions | Quest claims |
|---|---:|---:|---:|---:|---:|
| 128 species ever owned | 103 | 98 | 63 | 25 | 4 |
| 128 distinct species held | 128 | 123 | 69 | 33 | 4 |

Counts describe one valid sequence, not minimum effort. One starter comes from the guide. Each ordinary KEEP starts with one renewable common lure. Each DRAW exchanges the previous lure for one new lure. No coins, shop stock, automatic drops, chest lures, badges or master rewards are needed. The longest chain fits in one unit of inventory at a time. Missed GATHER attempts, random catch repeats, training wins, travel and saves are excluded. A fish pool must give every listed species a nonzero chance, and a player must be able to retry unwanted results without filling storage.

## Sequence

1. Pick any starter and obtain the other two families at Starter Town. The first area's GATHER sources cover all four common lures. Keep the three starters in the party as the campaign advances, retaining the original slot for the field report. Their level 8 and 16 evolutions need six in-place updates.
2. Win the seven captain battles and return to settled areas. This intentionally permits collecting after the campaign. Beat Angler Kit for the rod, open the Seed Bank chest for the Brush and take the Salvage Hold Hook before using the Sheltered Inlet. None of these tools is a consumable. A late rod means returning to Starter Pond. Do not lock it after leaving town.
3. For each missing directly obtainable creature, gather a fresh input and follow the listed boxes, fishing spots or digs. Raise only those lines needed for evolution-only forms. Rotate one trainee in with two strong final forms. Bench earlier forms immediately when keeping them for display. The model assumes a level threshold is attainable through repeat wild wins after the campaign. A high-level catch still resolves at most one link per XP write in the [current growth routine](../../../src/engine/battle/BattleFlow.cpp).
4. Obtain Caramel after the presses, Beacon after the Signal Bell, Dawn after the sprouts, Heartseed and Moon Garden chest, and Chime after Ada, Echo Pearl and Hidden Constellation. Offer each at its matching landmark. These four recruits complete the history. All 25 evolution-only discoveries fit in the original slots of raised creatures.
5. To keep every species simultaneously, gather fresh copies of missing bases and train duplicate lines to recover intermediate forms. This consumes the last 25 slots. The existing [party menu](../../../src/engine/menu/CollectionMenu.cpp) references the same store, so three active companions do not add three more spaces.

## Integration checks

- **Fishing choices.** The [box chooser](../../../src/engine/world/LureZone.hpp) displays three choices. Both Starter Pond and Shellstone Jetty have four Sponge results. Blindly taking three strands Barkeft and SaltSkip. A single immediate roll over the whole pool or a paged selection keeps both reachable. Test each fourth entry explicitly. No species should depend on an undocumented reroll.
- **Full collection.** The [128-slot store](../../../src/save/StoreRecord.hpp) leaves no margin for duplicates at living completion. Give the player a clear storage-full response and preserve inputs. Existing release handles creatures outside the party. Show which forms are duplicates and warn before releasing a last copy. A released one-time companion can never be claimed again under the accepted rules. To guarantee recoverable living completion, protect the last copy of each claimed quest companion from release. If release stays unrestricted, guarantee history completion only.
- **Save pressure.** The [pending index](../../../src/save/Compaction.cpp) can track 16 distinct slots between checkpoints. A failed write is different from full storage. Prompt to save and retry, preserve ordinary lures and quest offerings, and keep the claimed bit clear until recruitment commits. Test interrupted saves around the recruit and flag writes. The ordinary [box commit](../../../src/engine/world/LureZone.cpp) already rolls back a spent lure when storage refuses. The special path still needs to be implemented.
- **Recognition.** [Ownership history](../../../src/save/SaveFile.cpp) survives evolution. Never spend or restore a quest offering based on a sighting or current possession. For the field report, allow evolved starter forms and define recovery when the original was released. The submitted route keeps the original throughout.

## Reproduce

Run `node build-world-review.cjs` to refresh the expected tables, then `node single-save.cjs` in this directory. Use `node single-save.cjs --trace` for the first starter's full input, DRAW, KEEP and evolution sequence. The script exercises refusal and retry behavior in a study model. It does not call the shipping save writer. Recheck the field UI, transaction and map assumptions on the device.
