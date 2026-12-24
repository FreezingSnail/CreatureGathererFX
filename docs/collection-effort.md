# Collection effort for all 128 species

The target is **128 species ever owned**. Evolution preserves the earlier ownership mark. Holding all 128 at once would require every slot to contain a different species.

## How many creatures need releasing?

All 128 species are reachable on paper. There are 78 starting forms and 50 evolution targets. The starter covers one of 46 starting forms available at common stations. Nine more require secret lures and 23 require fishing or fossils.

At the [fishing or fossil preview](../src/engine/world/FieldSource.cpp), press A to keep the roll or B to decline. **Declining spends no Sponge and takes no storage slot.** To minimize field spending, accept each species in the table below once and decline the rest. Get the other starting forms from stations.

Strategy | Acquisitions, median / p90 | Releases, median / p90 | No releases needed
--- | ---: | ---: | ---:
Keep only required field species | 78 / 78 | 0 / 0 | 100.00%
Stations first, accept every roll | 147 / 179 | 19 / 51 | 17.25%
Fields first, accept every roll and skip redundant station choices | 140 / 172 | 12 / 44 | 27.85%

In **Collection**, select a spare outside the party with A. Press Down past party slot 3, check the selected name, then press A to release or B to cancel. Release removes that individual and preserves its Compendium history. Keep a copy of any form you still need to evolve. If SAVE NEEDED appears, save and try again.

At 128 occupied slots, [release](../src/engine/menu/CollectionMenu.cpp) one spare before the next acquisition. The model counts one release for each acquisition above 128, assuming access to a non-party duplicate and no premature releases. Each evolution reuses its slot. No extra roll is charged for making space.

## Random field costs

Source | Required species | Rolls, median / p90
--- | --- | ---:
Shellstone fishing | Barkeft, SaltSkip, Knotkin, BuoyBud | 18 / 35
Shellstone fossils | Rollip, Twiglet, LensLimpet, Stopper, Garnip | 21 / 37
Grotto fishing | OpalEye, Amethistle, JadeBud, StarCut | 19 / 35
Grotto fossils | Coilbug, Skull, GlowDiode, DialTone, KeyCurl, SootDot, MatchTwig, Snuffer, KiteTail, NorthPin | 27 / 45

All three strategies take 39 / 62 fishing rolls and 50 / 74 fossil rolls (median / p90). Selective play declines 69 / 101 finds across both activities and spends only 8 Pure Sponges on fishing. Accepting every fish spends 39 / 62. Only Pure rows contain the eight required fish. Keep a spendable Pure Sponge on hand for each preview. Fossils are free.

## Repeat visits and travel

Each trio needs three complete runs. Each run starts with a common lure and takes three DRAW exchanges followed by one KEEP. Together these cost 36 visits and 432 manual station steps.

- Bell — Shellstone → Crystal → Dewcap → Dewcap
- Dandelion — Trail → Huskfield → Dewcap → Huskfield
- Sponge — Market → Grotto → Shellstone → Grotto

The Acorn branch also leads to Moonbloom. Following the three listed routes in order from Grotto and returning there takes 88 adjacent region crossings if each run finishes before the next starts. Stocking three copies and doing each stop three times cuts this to 32. This counts distance along the seven-region progression line for secrets alone. It excludes local paths, shortcuts and gathering detours.

Collecting station species first requires 54 KEEP visits after the starter and 27 DRAWs, or 972 station steps. Selective play uses 62 common lures including fishing, about 83 expected GATHER turns against the 75% Pure sources at Trail, excluding time to find the right foe. Taking every field roll first requires 74 / 76 station visits and 87 / 109 common lures including fishing.

## Evolution and assumptions

A separate training estimate starts after the captains with a fully evolved level-20 SquibbleSnail line. Train the remaining 37 evolving lines from their base forms, even when a later form was also caught. Two surviving trainees beside the lead require 221 Grotto wins for 48 evolutions. One trainee takes 429. This uses cubic thresholds, scaled XP, clamped average foe levels 14–16, one evolution check per win, level 3 station choices and upper field levels. Higher first thresholds train first, with no KOs. Campaign XP and overlapping GATHER wins can reduce extra battles.

The storage sweep uses all 65,535 nonzero game RNG states and consecutive field rolls in table order, stopping each site once every required root appears. All three strategies see the same preview rolls. These are scenario frequencies, not player success predictions. The sweep assumes frequent saves, no checkpoint rerolls, no other recruits and no interleaved RNG calls. It ignores incidental play, optional routes and free chest lures. Percentiles are computed separately.

Regenerate with `node tools/balance/collection-effort.mjs > docs/collection-effort.md` after packing the cart.
