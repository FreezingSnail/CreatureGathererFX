# Collection effort for all 128 species

The goal is **128 species ever owned**. Stations and fields offer 99 species directly. Four companions join through quests. The other 25 require evolution. One copy of each of the 79 starting forms covers all 49 evolution targets. Keep a copy until it evolves. Evolution preserves its earlier Compendium entry and reuses the same storage slot.

This route uses **79 records and 0 releases**. The starter covers one of 44 starting forms at common stations. Another 7 need secret lures and 24 require fishing or excavation. At 128 occupied slots, [release a spare](../src/engine/menu/CollectionMenu.cpp) before recruiting again.

## The wandering buoy

Deliver Nellie’s report to Pella. Talk to Keeper Bram at Shellstone and ring the Signal Bell in Sunken Works. Return to Bram for the Beacon, then press A at the lamp south of the fish market to recruit BuoyBud. If storage is full, make room and try again. BuoyBud can join your party but cannot be released.

## Cider Cellar

After meeting Keeper Bram and ringing the Signal Bell, visit Gil at Shellstone’s cider mill. Start both presses, collect the Amber Apple and bring it back to Gil. Offer his Caramel at the fir west of the mill to recruit SugarGlass. Like BuoyBud, SugarGlass cannot be released.

## Moon Garden and the Reliquary

Wake the High Woods sprouts, recover the Heartseed and defeat all seven captains. Bring Soli the Moon Garden cutting for Dawn. Offer it at the garden shrine for LilyStar. An early cutting still counts.

Talk to Climber Ada, collect the Echo Pearl and find the hidden stars. Pax at the Grotto ruins gives Chime. Offer it beside the Reliquary west stair to recruit Carillon. BoughBell no longer evolves.

## Field choices

Beat Angler Kit for the Fishing Rod and recover the Fossil Brush from the Seed Bank. The Sheltered Inlet also needs the Ancient Hook from Salvage Hold. Choose compatible bait, then select from the [fixed list](../src/engine/world/FieldSource.cpp). A successful KEEP spends one lure. Only pools needed for this route appear below.

Location | Bait | Required species | KEEP visits
---|---|---|---
Shellstone Jetty | Sponge | SaltSkip | 1
Shellstone Jetty | Pearl | OpalEye | 1
Tide Fossil | Sponge | Rollip, LensLimpet, Stopper | 3
Underground Lake | Scale | Amethistle, StarCut | 2
Ammonite Bed | Tooth | SootDot, MatchTwig, Snuffer | 3
Starter Pond | Sponge | Barkeft | 1
Exposed Roots | Acorn | Twiglet, Skull, KiteTail | 3
Reed Pool | Sponge | Knotkin | 1
Reed Pool | Sap | JadeBud | 1
Buried Workshop | Battery | Coilbug, GlowDiode, DialTone | 3
Market Canal | Battery | Platefin | 1
Ancient Strata | Quartz | Garnip, NorthPin, KeyCurl | 3
Sheltered Inlet | Tooth | AncientJaw | 1

The 24 field visits require 26 box DRAWs to supply the bait. Repeat each exchange chain once per KEEP. The counts assume no free rewards or prior stock.

Bait | Quantity | Starting lure | DRAW visitors in order
---|---|---|---
Sponge | 6 | Sponge | Use directly
Pearl | 1 | Bell | EchoPearl at Shellstone
Scale | 2 | Sponge | Cuircuit at Market → OrbitRelic at Grotto → ReefReaper at Shellstone
Tooth | 4 | Sponge | Cuircuit at Market → OrbitRelic at Grotto
Acorn | 3 | Acorn | Use directly
Sap | 1 | Dandelion | Cloud at Trail
Battery | 4 | Sponge | Cuircuit at Market
Quartz | 3 | Bell | EchoPearl at Shellstone → GeodeGuard at Crystal

## Repeat visits and travel

Scale needs three runs. Old Seed and Moonbloom need two each because SporeKeeper and Syrupip evolve into their remaining visitors. Each run starts with a common lure and takes three DRAW exchanges followed by one KEEP. Together these cost 28 visits. All reveals are immediate.

- Bell — Shellstone → Crystal → Dewcap → Dewcap
- Dandelion — Trail → Huskfield → Dewcap → Huskfield
- Sponge — Market → Grotto → Shellstone → Grotto

The Acorn branch also leads to Moonbloom. Starting and ending in Grotto, following the three routes above takes 74 adjacent region crossings. Stocking the lures for each route and repeating each stop before moving on cuts this to 32. This comparison covers only secret routes and excludes shortcuts and local travel.

After the free starter, the route takes 50 box KEEP visits, 21 secret DRAWs and 26 DRAWs for field bait. That gives 97 box visits plus 24 field visits. The 74 common lures needed for these visits take about 99 expected GATHER turns against the 75% sources at Trail, excluding time to find the right foe, optional catches and free chest lures.

## Evolution and assumptions

A separate training estimate starts after the captains with a fully evolved level-20 SquibbleSnail line. Train the remaining 37 evolving lines from their base forms, even when a later form was also caught. Two surviving trainees beside the lead require 217 Grotto wins for 47 evolutions. One trainee takes 419. This uses cubic thresholds, scaled XP, clamped average foe levels 14–16, one evolution check per win, level 3 station choices and upper field levels. Higher first thresholds train first, with no KOs. Campaign XP and overlapping GATHER wins can reduce extra battles.

Regenerate with `node tools/balance/collection-effort.mjs > docs/collection-effort.md` after packing the cart.
