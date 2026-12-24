# 8. Creatures and collection

The game has 128 species and 128 storage slots. A creature keeps its slot when it evolves. The [roster](../battle-roster-balance.html) lists the species. The [game data](../../data/json/creatures.json) gives their types, HP seeds, attacks and evolution targets. Each species has 48×48 front and back sprites.

The Compendium goal counts every species owned at least once. There are 78 starting forms and 50 evolutions. Keeping every form simultaneously takes all 128 slots. For a three-stage family, keep one copy unevolved, stop another at the middle stage and raise the third to the final form.

## Fishing and fossils

Each interaction rolls one find and shows its name and portrait. A keeps it. B declines and ends this attempt. Fishing selects the highest available unreserved Sponge. Only a successful KEEP spends it. Fossils require no lure. A declined find adds no ownership mark.

## Releasing creatures

Choose an individual in COLLECTION and scroll down past party slot three. Check the name and level. Press A to release or B to cancel. A party member must be swapped out first. A release frees one slot and keeps the historical ownership mark. Save to persist the change. If a write is refused, the creature stays in storage.

See the [collection study](../collection-effort.md) for the required field species, chain costs and repeated visits.
