# Captain pacing and regional recruits

## Scope and inputs

This study combines the seven shipped three-creature captain teams with the current packed station routes. It reads the cart's `lureRoutes`, `lureSites`, station masks, wild encounter tables, lure draw pairs, and offer level. The JavaScript recruitment pool now follows the same route triples used by the station runtime. Species IDs are zero based.

The common station route is `site * 4 + floor(lure item ID / 3)`. The packed route stores three visitors, a draw cursor, and an optional reward lure ID. Special routes 28–37 use lure IDs 12–21 at their authored sites. The report treats special routes as possible only after an earlier reachable route can draw the required special lure. A KEEP and a DRAW are alternatives, so each pool is the set of possible visitors across choices, not a guaranteed full set of recruits.

Common item IDs cover Crude, Fine and Pure quality for each object. For example, 0–2 are all Bells. The following lineups use the original captain as the final member.

| Captain | Team (species, level, attack types) |
| --- | --- |
| Trail | ember #10 L4 Fire; bell #9 L6 Spirit; ardu #31 L8 Spirit/Earth |
| Shellstone | Shieldshoe #43 L8 Spirit/Earth; SpireSquid #41 L10 Earth; BiggestSquid #8 L10 Water/Fire |
| Huskfield | rock #14 L10 Earth; hedge #12 L12 Earth; ScatterCrab #4 L12 Earth/Fire |
| Dewcap | cloud #13 L12 Water/Fire; squid #6 L14 Water; dragon #29 L14 Spirit/Water |
| Market | GustTuft #54 L12 Earth/Plant; Tuftling #53 L14 Plant; zap #24 L16 Spirit/Water/Fire |
| Crystal | FurnaceBeetle #50 L16 Plant; CoalGrub #48 L18 Fire; skull #30 L18 Spirit/Earth/Fire |
| Grotto | ShardWisp #58 L16 Spirit/Earth; FossilBloom #62 L18 Plant; ShatterCrab #5 L20 Earth/Fire |

## Recruit hints

These six clues point to recruits from the previous area's station offers that are intended to be useful against the next region's captain trio. Each route gives three possible visitors, followed by a KEEP choice. Source odds are the chance of acquiring a compatible lure over five or ten ordinary base-table fights, assuming the player wins and spends a turn on GATHER every fight. They exclude the win rate, route travel, a 12-step station wait, inventory space, and the choice among three visitors.

| After captain | Suggested recruit | Packed station route | Compatible lure source per base fight | Chance over 5 / 10 fights |
| --- | --- | --- | ---: | ---: |
| Trail | Cloud #13 | 2 (lure IDs 6–8: Dandelion): [0, 13, 9] | 25.0% | 76.3% / 94.4% |
| Shellstone | BorerBit #89 | 7 (lure IDs 9–11: Acorn): [84, 89, 43] | 12.5% | 48.7% / 73.7% |
| Huskfield | Syrupip #64 | 8 (lure IDs 0–2: Bell): [64, 33, 25] | 7.5% | 32.3% / 54.1% |
| Dewcap | Billow #19 | 14 (lure IDs 6–8: Dandelion): [68, 19, 20] | 42.5% | 93.7% / 99.6% |
| Market | Cuircuit #11 | 17 (lure IDs 3–5: Sponge): [22, 11, 24] | 15.0% | 55.6% / 80.3% |
| Crystal | Flickerfly #27 | 20 (lure IDs 0–2: Bell): [92, 48, 27] | 37.5% | 90.5% / 99.1% |

The first hint has a second route benefit: route 2's draw visitor is Cloud at cursor 1, and DRAW grants special lure ID 12 (Sap). Sap unlocks Huskfield special route 28, [64, 32, 39], which includes Syrupip. Taking that chain requires drawing Cloud instead of keeping it, then carrying Sap to Huskfield. A direct local route 8 can also offer Syrupip.

The route-pool projection follows forward campaign order and does not count backtracking. A player who returns after later draws can unlock earlier-site routes such as Huskfield route 31 after obtaining lure 15 at Dewcap, or Shellstone route 34 after obtaining lure 18 at Grotto. Those optional return trips add visitors to the collection pool but are not assumed by the captain pacing runs.

Hints should be phrased as optional station advice. Route odds do not mean the recruit is obtained with that probability: after the lure is acquired the station offers three species, and the player must visit the station, wait twelve manual steps, return, have storage space, and choose the recruit. GATHER costs a battle turn.

## Packed route roster

The table lists all 38 runtime routes. Common routes require a local wild draw whose lure ID falls in the three-ID group; special routes require the listed item ID from an earlier route. `DRAW` names the exact visitor cursor that yields the optional reward. `—` means the route has no DRAW reward.

| Route | Site / required lure IDs | Visitors | DRAW |
| ---: | --- | --- | --- |
| 0 | Trail / 0–2 (Bell) | 9, 0, 6 | — |
| 1 | Trail / 3–5 (Sponge) | 6, 3, 9 | — |
| 2 | Trail / 6–8 (Dandelion) | 0, 13, 9 | cursor 1 → lure 12 (Sap) |
| 3 | Trail / 9–11 (Acorn) | 3, 14, 9 | — |
| 4 | Shellstone / 0–2 (Bell) | 86, 41, 44 | cursor 0 → lure 13 (Pearl) |
| 5 | Shellstone / 3–5 (Sponge) | 6, 40, 17 | — |
| 6 | Shellstone / 6–8 (Dandelion) | 81, 7, 42 | — |
| 7 | Shellstone / 9–11 (Acorn) | 84, 89, 43 | — |
| 8 | Huskfield / 0–2 (Bell) | 64, 33, 25 | — |
| 9 | Huskfield / 3–5 (Sponge) | 12, 32, 15 | — |
| 10 | Huskfield / 6–8 (Dandelion) | 34, 16, 32 | — |
| 11 | Huskfield / 9–11 (Acorn) | 33, 39, 26 | — |
| 12 | Dewcap / 0–2 (Bell) | 77, 37, 38 | — |
| 13 | Dewcap / 3–5 (Sponge) | 35, 36, 75 | — |
| 14 | Dewcap / 6–8 (Dandelion) | 68, 19, 20 | — |
| 15 | Dewcap / 9–11 (Acorn) | 60, 61, 35 | cursor 0 → lure 15 (Mushroom) |
| 16 | Market / 0–2 (Bell) | 21, 56, 55 | — |
| 17 | Market / 3–5 (Sponge) | 22, 11, 24 | cursor 1 → lure 16 (Battery) |
| 18 | Market / 6–8 (Dandelion) | 53, 54, 125 | — |
| 19 | Market / 9–11 (Acorn) | 55, 57, 10 | — |
| 20 | Crystal / 0–2 (Bell) | 92, 48, 27 | — |
| 21 | Crystal / 3–5 (Sponge) | 49, 23, 52 | — |
| 22 | Crystal / 6–8 (Dandelion) | 50, 28, 108 | — |
| 23 | Crystal / 9–11 (Acorn) | 51, 52, 48 | — |
| 24 | Grotto / 0–2 (Bell) | 58, 59, 63 | — |
| 25 | Grotto / 3–5 (Sponge) | 45, 46, 47 | — |
| 26 | Grotto / 6–8 (Dandelion) | 31, 105, 59 | — |
| 27 | Grotto / 9–11 (Acorn) | 62, 58, 47 | — |
| 28 | Huskfield / lure 12 (Sap) | 64, 32, 39 | cursor 0 → lure 14 (Honeycomb) |
| 29 | Crystal / lure 13 (Pearl) | 52, 49, 51 | cursor 0 → lure 17 (Quartz) |
| 30 | Dewcap / lure 14 (Honeycomb) | 36, 35, 75 | cursor 0 → lure 20 (Moonbloom) |
| 31 | Huskfield / lure 15 (Mushroom) | 34, 33, 25 | cursor 0 → lure 14 (Honeycomb) |
| 32 | Grotto / lure 16 (Battery) | 63, 58, 59 | cursor 0 → lure 18 (Tooth) |
| 33 | Dewcap / lure 17 (Quartz) | 61, 36, 38 | cursor 0 → lure 19 (Old Seed) |
| 34 | Shellstone / lure 18 (Tooth) | 45, 42, 43 | cursor 0 → lure 21 (Scale) |
| 35 | Dewcap / lure 19 (Old Seed) | 29, 107, 104 | — |
| 36 | Huskfield / lure 20 (Moonbloom) | 66, 67, 117 | — |
| 37 | Grotto / lure 21 (Scale) | 95, 112, 103 | — |

## Seeded campaign sensitivity

Each result is 5,000 complete campaign runs with shared run IDs 280000–284999 across scenarios. All runs use the shipped trios. Wild recruitment uses the packed common route triple for the encountered foe's draw item. Successful GATHER draws add a uniformly selected visitor not already owned; when all three choices are already owned, a duplicate is allowed. XP, growth, evolution, injuries, party state, tactical switching, authored draw chances and both authored wild-win heal drops are modeled. The two heal consumables are granted after each wild win, matching `BattleFlow::awardWildHeals`; one item is allowed per battle in the healing cases.

| Captain | Rest every wild fight + heals | Rest every third wild fight + heals | Rest every third, no heals | Rotate up to six, every third + heals |
| --- | ---: | ---: | ---: | ---: |
| Trail | 100.0% | 94.1% | 91.5% | 92.8% |
| Shellstone | 96.8% | 91.5% | 86.4% | 95.9% |
| Huskfield | 93.4% | 78.3% | 65.6% | 91.0% |
| Dewcap | 92.5% | 79.3% | 76.2% | 84.3% |
| Market | 91.5% | 75.3% | 68.3% | 80.1% |
| Crystal | 76.4% | 65.8% | 63.9% | 72.9% |
| Grotto | 84.9% | 67.4% | 64.0% | 76.6% |

The every-third-fight case leaves the active team at 56–74% of total HP on average after a winning wild fight. Between 22% and 43% of those wins end with at least one active creature newly KO'd. It consumes 3.6–7.3 healing items per leg on average, including the captain battle. Removing heal items reduces first-attempt wins by 2.6 to 12.6 percentage points, with the largest loss at Huskfield. Resting after every wild fight raises wins by 5.9–15.1 points over the every-third case, especially at Huskfield and Dewcap.

The six-member rotation case chooses the three lowest-XP available party members for each wild fight and lets the party grow to six through additional successful GATHER draws. It raises several captain rates relative to the three-member case, but trailing XP slows the lower-level members: the strongest/weakest averages at Crystal are L16.83/L16.66 versus L19.05/L17.54, and at Grotto L18.60/L18.39 versus L21.51/L20.09. This is a severe all-party training policy; it does not model a player rotating only occasionally or deliberately leading a recruit.

## Limits

The battle simulator now uses the actual packed common route visitors, but it grants a successful recruit immediately after GATHER. It does not charge the player for the station trip, twelve manual steps, collection storage, selecting a lure, or choosing one of the station's three offers. Special-route reachability is modeled in the recruit-pool report, but the seeded battle simulation does not yet simulate special lure inventory or station visits. Direct fishing and fossil sources remain alternatives in the pool data and are not included in these seeded runs.

The simulator gives the authored heal drops after each wild win and permits one item action per battle. It does not place heals at specific reachable map sources or model player inventory overflow. Rest cadence is an assumption, not a route guarantee. Rest-every-fight is an upper-recovery case; every-third is a stress case. Results are first-attempt captain wins, not no-defeat campaign completion odds. This report is a pacing sensitivity study, not an estimate of human choice.

## Reproduction

Run `node --test tools/tests/regional-offers_test.mjs tools/tests/campaign-data_test.mjs tools/tests/captain-study_test.mjs tools/tests/regional-study_test.mjs` from the FX root for packed route and campaign tests. Reproduce the captain win columns with this exact command:

```sh
node --input-type=module <<'NODE'
import {proposed} from './tools/balance/captain-study.mjs';
import {simulate} from './tools/balance/campaign.mjs';
const runs=5000, offset=280000, data=proposed();
const cases=[
  ['rest-each',{gather:true,interval:1,items:true,oneItem:true,offset}],
  ['rest-every-3',{gather:true,interval:3,items:true,oneItem:true,offset}],
  ['no-heals',{gather:true,interval:3,items:false,offset}],
  ['rotate-six',{gather:true,interval:3,items:true,oneItem:true,rotate:true,offset}],
];
for(const [name,scenario] of cases){
  const rows=simulate(data,runs,scenario);
  console.log(name,rows.map(r=>(100*r.captain/runs).toFixed(2)+'%'));
}
NODE
```
