# Evolution review · 26 December

[Try the notification study](evolution.html) · [Gathering atlas](economy.html) · [Previous collection effort model](../../collection-effort.md)

## Recommendation for playtesting

Keep automatic level-based evolution, existing thresholds and wild appearances. The reward is a new form, a Compendium record and often a different set of battle choices. Avoid materials, branching paths, party perks or gates that require training for unrelated gathering activities.

| Current target group | Count | Proposed handling |
|---|---:|---|
| Requires raising, excluding Carillon | 25 | Keep as evolution discoveries |
| Station visitor needed for DRAW | 6 | Preserve the specific exchange below |
| Other direct alternatives | 18 | Retain a direct option and review redundant local sources |
| Carillon | 1 | Retire the BoughBell edge only when the Chime encounter works |

The proposal leaves 49 evolution targets, of which 25 require training. Ownership history preserves earlier forms. The [collection model](../../../tools/balance/collection-effort.mjs) estimates 221 post-campaign wins for training every remaining line with two surviving trainees. That exercise includes forms that can be caught directly. Treat it as a workload comparison, not a completion requirement.

| Station | Input | Visitor | DRAW output |
|---|---|---|---|
| Huskfield | Mushroom | GranaryWeevil | Honeycomb |
| Crystal | Pearl | GeodeGuard | Quartz |
| Dewcap | Honeycomb | NectarBloom | Moonbloom |
| Dewcap | Quartz | GroveKeeper | Old Seed |
| Grotto | Battery | OrbitRelic | Tooth |
| Shellstone | Tooth | ReefReaper | Scale |

Start the distribution pass with Fossil Grotto. Try keeping ReefReaper through SiltSkorp and Shellstone Tooth, while removing the duplicate Grotto Sponge option. Test Platefin and AncientJaw as local fishing discoveries. Check the additional Acorn source for AncientJaw. Select new visitors before removing slots. Shellstone also needs review for SpireSquid and bigsquid appearing through both stations and fishing. The current forms and alternatives are shown in the preview.

## Low-cost recognition

The existing [wild win handler](../../../maps/world_map.json#L66111) executes `heals; xp;`. The agreed study change is `on wild_win; xp;`. Remove only the automatic item grant from this event. Keep the singular `heal` instruction for rests and defeat recovery. The [XP instruction](../../../src/vm/ScriptVM.cpp#L135) calls [awardWildXp](../../../src/engine/battle/BattleFlow.cpp#L203) once. The VM does not expose a resulting species or evolution count to a conditional Say. An unconditional Say would fire after every victory.

Proposed native bridge inside that existing XP path, after the successful record write and party update, still inside the party loop:

```cpp
if (evolved) {
    dialogMenu.pushScriptPage(evolutionPageBase + target, false);
}
```

This is design pseudocode. The packer must provide a stable page base and reserve the range against authored dialogue. Bake one 128×24 raster per target with both names and miniatures. A dense bank of 50 costs 19,200 FX bytes plus lookup. A direct 128-slot bank costs 49,152 FX bytes but needs no lookup. A compact alternative is to return the existing evolution row index from targetFor alongside the species. Measure AVR size before choosing. No ongoing scans or new save flags.

The existing [queue](../../../src/engine/menu/DialogQueue.cpp) accepts six pages. One popup per evolved survivor reserves at most three. Keep wild-win authored text within the remainder and include generated pages in the 1,024-page compiler budget. Do not use a generic success flag for the event. If feedback is refused, never replay the XP award. Test no evolution, a level without evolution, one or three simultaneous changes, a KO, a refused store write, and A dismissal without a world step. Trainer and defeat handlers stay unchanged.

The proposed panel occupies only the bottom 24 pixels. The separate Growth and portrait screens in the study come from the packed Compendium. Its fourth page already displays the family links and thresholds for owned species. The comparison of stats is a study aid. Showing fixed HP gains on the popup could mislead when a high-level recruit evolves past the threshold. The comparison assumes normal level progression, default attack sets and authored learn rows. Use the Battle page for further inspection.

Run `python3 build-evolution.py` with Pillow, generated FX assets, the local study miniatures and the atlas present. Run `node check-evolution.cjs` for the offline checks. The mock does not measure firmware size or run the VM.

## Accepted family distribution

[Review 38 families in the browser](families.html). Accepted on 26 December 2026 for Orchard planning. The [frozen roster](accepted-families.json) records the reviewed defaults independently of browser edits. This distribution starts with the Orchard proposal after moving the four quest companions. Earlier counts above describe the baseline. Two new evolution-only forms are offset by two new rare-lure visitors. The 25 exclusive targets now include all six starter evolutions. All three starting forms remain recruitable. Training remains automatic, with no extra gathering powers or materials.

| Form | Accepted access | Purpose |
|---|---|---|
| bigsquid | Raise squid to 8 | Same rule as the other two starter families |
| BiggestSquid | Raise bigsquid to 16 | Preserve the final starter milestone |
| HoneyPot | Raise Syrupip to 14 or use Moonbloom | Replace SugarGlass in Huskfield |
| SporeKing | Raise SporeKeeper to 16 or use Old Seed | Replace LilyStar in Dewcap |

The accepted plan changes 21 station trios and two fishing rosters. It avoids offering two members of the same family together, preserves all eleven DRAW visitors in their slots and keeps the Grotto fishing roster separate from local stations. Regional alternatives for other families remain open for review. This decision does not assign fish weights, alter wild opponents or change the game.

Using the collection-effort training function with only mandatory edges, all direct alternatives available, a completed first starter and two surviving trainees, the estimate changes from 90 to 83 post-campaign wins. These are illustrative battle counts. They exclude the extra work of obtaining rare lures and the model does not prove one-save feasibility.

Run `node build-families.cjs` and `node check-families.cjs` after updating the atlas. The page stores preferences locally where supported and exports JSON. Changing a preference updates counts and DRAW warnings only. The route audit applies to the accepted distribution, not unreviewed edits.
