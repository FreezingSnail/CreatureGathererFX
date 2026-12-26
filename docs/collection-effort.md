# Collection effort for all 128 species

The goal is **128 species ever owned**. Stations and fields offer 99 species directly. Two companions join through quests. The other 27 require evolution. One copy of each of the 78 starting forms covers all 50 evolution targets. Keep a copy until it evolves. Evolution preserves its earlier Compendium entry and reuses the same storage slot.

This route uses **78 records and 0 releases**. The starter covers one of 44 starting forms at common stations. Another 8 need secret lures and 24 require fishing or excavation. At 128 occupied slots, [release a spare](../src/engine/menu/CollectionMenu.cpp) before recruiting again.

## The wandering buoy

Deliver Nellie’s report to Pella. Talk to Keeper Bram at Shellstone and ring the Signal Bell in Sunken Works. Return to Bram for the Beacon, then press A at the lamp south of the fish market to recruit BuoyBud. If storage is full, make room and try again. BuoyBud can join your party but cannot be released.

## Cider Cellar

After meeting Keeper Bram and ringing the Signal Bell, visit Gil at Shellstone’s cider mill. Start both presses, collect the Amber Apple and bring it back to Gil. Offer his Caramel at the fir west of the mill to recruit SugarGlass. Like BuoyBud, SugarGlass cannot be released.

## Field choices

Choose a compatible lure and scroll through the [fixed list](../src/engine/world/FieldSource.cpp). Choose each required species once. Cancelling, retrying or finding storage full costs nothing. A successful KEEP spends one lure. A single Sponge unlocks the full fishing list at either location.

Source | Required species | Lures spent
--- | --- | ---
Shellstone fishing | Barkeft, SaltSkip, Knotkin | 3 Sponge
Shellstone fossils | Rollip, Twiglet, LensLimpet, Stopper, Garnip | 5 Sponge
Grotto fishing | AncientJaw, Platefin, OpalEye, Amethistle, JadeBud, StarCut | 6 Sponge
Grotto fossils | Coilbug, Skull, GlowDiode, DialTone, KeyCurl, SootDot, MatchTwig, Snuffer, KiteTail, NorthPin | 10 Tooth

The 24 field visits cost **14 Sponges and 10 Teeth**. For each Tooth, start with a Sponge and use DRAW on Cuircuit at Market, then OrbitRelic at Grotto. The first exchange gives a Battery and the second gives a Tooth. That adds 20 box visits and brings field spending to 24 Sponges including those exchanged.

## Compared with random previews

The previous sweep of 65,535 nonzero game RNG states used the previous set of 23 required field species and the Pure fishing rows. Keeping only those targets took a median of 39 fishing rolls and 50 fossil rolls, with 69 declined finds across both activities. Median counts were computed independently. Fishing spent eight Pure Sponges and fossils were free. The fixed lists eliminate the need to reroll, while charging a lure for each fossil.

## Repeat visits and travel

Old Seed and Scale each need three runs. Moonbloom needs two because Syrupip evolves into HoneyPot. Each run starts with a common lure and takes three DRAW exchanges followed by one KEEP. Together these cost 32 visits. All reveals are immediate.

- Bell — Shellstone → Crystal → Dewcap → Dewcap
- Dandelion — Trail → Huskfield → Dewcap → Huskfield
- Sponge — Market → Grotto → Shellstone → Grotto

The Acorn branch also leads to Moonbloom. Starting and ending in Grotto, following the three routes above takes 82 adjacent region crossings. Stocking the lures for each route and repeating each stop before moving on cuts this to 32. This comparison covers only secret routes and excludes shortcuts and local travel.

After the free starter, the route takes 51 box KEEP visits, 24 secret DRAWs and 20 DRAWs for Teeth. That gives 95 box visits plus 24 field visits. The 75 common lures needed for these visits take about 100 expected GATHER turns against the 75% sources at Trail, excluding time to find the right foe, optional catches and free chest lures.

## Evolution and assumptions

A separate training estimate starts after the captains with a fully evolved level-20 SquibbleSnail line. Train the remaining 37 evolving lines from their base forms, even when a later form was also caught. Two surviving trainees beside the lead require 221 Grotto wins for 48 evolutions. One trainee takes 429. This uses cubic thresholds, scaled XP, clamped average foe levels 14–16, one evolution check per win, level 3 station choices and upper field levels. Higher first thresholds train first, with no KOs. Campaign XP and overlapping GATHER wins can reduce extra battles.

Regenerate with `node tools/balance/collection-effort.mjs > docs/collection-effort.md` after packing the cart.
