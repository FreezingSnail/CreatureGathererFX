# Orchard route • Gathering, dungeons and Questbook

Design review · 24 December 2026 · Creature Gatherer FX

**Keep a world with plenty to find. Limit how many unfinished chains the player has to remember.** Gathering is the main activity. Exploration opens new sources, puzzles change access, and battles can guard a route. A reward should give the player a reason to go gathering again.

This is a study snapshot. The HTML prototypes simulate progress independently of the cartridge. No flag IDs, quest-exclusive species, save migration or new gameplay are approved by this document. A larger save is acceptable. We still need to measure program flash, SRAM and the cost of supporting old saves.

| Review | Contents |
|---|---|
| [Traversal](route-audit.md) · [One save](single-save.md) · [Quest recovery](quest-audit.md) | Physical route checks, all three starter choices, quest ordering and retries |
| [Isolated build measurements](sizing.md) | Shipping-profile trial and actual packed-data checks |
| [Five-part world review](world-review.html) · [Data](world-plan.json) | Guardian teams, encounter slots, the Market shop, quest evidence and firmware budget |
| [Collector study](collectors.html) · [Design notes](collectors.md) | All 97 placements, master teams, dungeon roles and simulated victories |
| [Wild encounters and master collectors](encounters.md) | Accepted mainland tables, pacing targets and quest companion sightings |
| [Review evolution families](families.html) | Accepted exclusivity, station changes and editable browser preferences |
| [Evolution study](evolution.html) · [VM design](evolution.md) | Compare all 50 transitions, preview the popup and review DRAW dependencies |
| [Explore the gathering atlas](economy.html) | Compare current and proposed sources, all 128 species, DRAW trails, tools and fishing scenarios |
| [Play the Questbook](questbook.html) | Offline 128×64 prototype with all 38 quests |
| [Quest register](quests.md) | Rewards, all 46 objectives and hints, proposed event sequence for each quest |
| [Explore flag dependencies](quest-flags.html) · [JSON](quest-flags.json) | Select a flag to see its consumers. Filter by saved state, shared state or counter |
| [Firmware and save design](firmware.md) | Measurements, assumptions, proposed 256 flags, risks and acceptance criteria |
| [Collectible catalog](collectibles.csv) | 208 study entries with source, status and use. Includes the earlier acquisition routes |
| [Script patterns](../../world-script-patterns.md) | Local triggers, guarded rewards and world reactions |

## Decisions from 25 December

These decisions supersede earlier station-based companion previews and renewable quest lure proposals. The study map and shipping game still use older rules.

**Special gathering points.** The quest giver issues one nonrenewable lure and hints at its destination. At the matching landmark, press A to offer it. The fixed creature joins the collection automatically, with no wait, random roll, battle or KEEP/DRAW choice. Ordinary stations and other landmarks reject the lure. It cannot be sold or discarded. Full storage or a failed recruitment leaves the lure available. Once claimed, neither the quest giver nor the landmark can repeat the award. The four proposed landmarks appear below.

**Ordinary lures.** Retire Crude, Fine and Pure. Keep Bell, Sponge, Dandelion and Acorn plus ten special families. The current catalog preserves tiered inventory for comparison. Station routes already group tiers, but fishing uses Sponge quality. Preserve fish availability when redesigning fishing, potentially by location. Feather, Sea Glass, Ember and Lantern are optional ideas. The four quest offerings need no ordinary inventory slots if represented by flags.

**Gatherer’s Club.** Put a branch in every town. The player asks an examiner to check local achievements, see missing requirements and collect earned awards. Stamps recognize regional progress and badges recognize optional accomplishments. Credit earlier successes. The Questbook reads awarded flags. Avoid periodic checks while walking or loading chunks. Market City headquarters and cumulative rewards remain optional.

## Accepted evolution distribution · 26 December 2026

[Family decisions](evolution.md#accepted-family-distribution) · [Frozen roster](accepted-families.json) · [Browser review](families.html)

Use this distribution for the encounter pass. It supersedes the earlier atlas for evolution access, station visitors and field pool membership. All six starter evolutions require training. HoneyPot and SporeKing also appear via Moonbloom and Old Seed respectively. The 25 evolution-only forms, 24 alternate routes, 21 revised station trios and both fishing roster changes are accepted for planning. Browser edits remain separate suggestions. No shipping tables have changed.

The fishing distribution below supersedes the two original fishing pools. The accepted family and station assignments still apply.

## Shared gathering stations · accepted 26 December 2026

**Immediate gathering with scarce resources.** The player earns access by finding locations, tools and lures. Press A, choose a compatible lure, see a brief site-specific reveal and choose a result in the same visit. This replaces the proposed six-step activity cue and twelve-step return. No pending deployments, walking countdown or background checks. One-use quest offerings retain their guaranteed automatic recruitment.

| Site | Setup | Visual cue | Results |
|---|---|---|---|
| Seven boxes | Compatible lure | Tracks | Regional visitors with existing DRAW exchanges |
| Six fishing spots | Permanent rod and compatible bait | Moving float | Local bait pool |
| Five dig sites | Permanent Fossil Brush and compatible lure | Exposed fragments | Three local discoveries |

Use the same interaction and recruitment code for all three. Site data determines the art, allowed inputs and encounters. Spend one lure only on a successful KEEP or DRAW. Cancelling, a full collection or a failed award preserves the input. The rod and brush are permanent.

**Open choices.** Fishing pools contain one to four candidates. Decide how many appear at once and avoid encouraging repeated cancellations to reroll.

**Firmware study.** Try a brief VM-triggered reveal with existing FX graphics and dialogue. Verify sequencing with the picker before choosing animation or still frames. [LureStation.cpp](../../../src/engine/world/LureStation.cpp) still assumes seven timed boxes, one held lure and three offers. Handle outstanding lures from older saves and measure the compiled size before counting any savings. Existing playable builds and atlas timing labels predate this decision.

## Fishing

A local NPC gives the player a permanent fishing rod. Choose compatible bait at the water and reveal the catch immediately. Exclude the four one-use quest offerings. Keep the lure tiers retired.

**Accepted fishing locations and bait · 26 December 2026.** Six spots share 20 species. Bold names mark the nine fishing-exclusive species. Each row is one catch pool. Encounter weights remain open.

| Location | Bait | Catches |
|---|---|---|
| Starter Pond | Sponge | squid, SkitterCrab, rock, **Barkeft** |
| Shellstone Jetty | Sponge | Conelet, skimskate, Horseshoe, **SaltSkip** |
| Shellstone Jetty | Pearl | GlassGill, SpireSquid, **OpalEye** |
| Reed Pool | Sponge | BorerBit, skimskate, **Knotkin** |
| Reed Pool | Sap | Conelet, **JadeBud** |
| Market Canal | Sponge | rock, GlassGill, Conelet |
| Market Canal | Battery | zap, **Platefin** |
| Sheltered Inlet | Pearl | skimray, SpireSquid |
| Sheltered Inlet | Tooth | **AncientJaw** |
| Underground Lake | Sponge | squid, skimskate, skimray |
| Underground Lake | Scale | **Amethistle**, **StarCut** |

The Ancient Fishing Hook from Salvage Hold gates the Sheltered Inlet. Keep ordinary fishing accessible with the rod and compatible bait. AncientJaw is the only Tooth result there. Preserve one-use quest lures for their dedicated gathering points.

The [field encounter code](../../../src/engine/world/FieldSource.cpp) already hands accepted catches to [the box recruitment routine](../../../src/engine/world/LureZone.cpp). It currently picks the highest Sponge tier automatically. The rod gate, manual bait picker and revised pools remain planning work.

## Excavation · accepted 26 December 2026

The Seed Bank puzzle awards the permanent Fossil Brush. Each dig requires the brush and a compatible lure from the existing inventory. Offer the lure and immediately choose one discovery. Only a successful KEEP consumes the lure. Cancelling or failing to recruit costs nothing. The brush remains available for future digs. No new digging supplies, quest offerings or restoration trip are needed. These five trios replace the earlier two fossil pools and preserve all 15 excavation-dependent species. The earlier family snapshot remains the reference for evolution and box assignments.

| Site | Required lure | Discoveries |
|---|---|---|
| Shellstone Bay · Tide Fossil | Sponge | Rollip, LensLimpet, Stopper |
| Orchard Hills · Exposed Roots | Acorn | Twiglet, skull, KiteTail |
| Market City · Buried Workshop | Battery | Coilbug, GlowDiode, DialTone |
| Crystal Cavern · Ancient Strata | Quartz | Garnip, NorthPin, KeyCurl |
| Fossil Grotto · Ammonite Bed | Tooth | SootDot, MatchTwig, Snuffer |

## What the player does

At a gathering box, offer a lure and reveal visitors immediately. **KEEP** records a visitor. **DRAW** releases an eligible visitor for the next lure. NPCs should hint at the visitor, place and choice. Show a visible change after a milestone, such as a restored lighthouse, a reopened fishing spot or a family reunited.

The study has seven stations, four open sources (pond meadow, shell beds, wheat field and old fence) and eight unlocks. Its route examples are Dandelion → Sap → Honeycomb → Moonbloom, Acorn → Mushroom → Honeycomb, Bell → Pearl → Quartz → Old Seed and Sponge → Battery → Tooth → Scale. Only the matching visitor advances a route. Fishing and fossil finds offer other ways to gather.

| Clear | Tool or treasure | New opportunity |
|---|---|---|
| Cider Cellar | Amber Apple | Harvest Sap at the cider press |
| Sunken Works | Lighthouse Lens | Search the tidal pool for Pearl |
| Rootheart | Heartseed | Forage Honeycomb in the inner grove |
| Echo Vault | Crystal Resonator | Mine Quartz at the prism seam |
| Moon Garden | Star Fragment | Track Moonbloom at Meteor Hollow |
| Salvage Hold | Ancient Fishing Hook | Fish at the sheltered inlet |
| Seed Bank | Fossil Brush | Excavate at the lower dig |
| Reliquary | Original Gathering Bell | Ring the bell at Reef Sanctuary |

The optional Guild finale tests all eight unlocks and a KEEP from each rare route (Old Seed, Moonbloom and Scale). A species record alone may not prove which route supplied it. Other experiments include renewable sources after 12 steps and a three-creature field team that doubles matching harvests. The prototype pools common lure tiers and treats Sponge as Pure for fishing. Keep these assumptions separate from shipping balance.

The catalog covers 128 creatures, 22 lure variants, eight supplies, 16 exhibits, 16 stamps or badges, four dungeon treasures, four bonus supplies, three habitats, three additional tools and four quest lures. Some tools double as exhibits. Use 16×16 field icons and 48×48 Compendium portraits. The study has 208 distinct small images and 200 distinct portraits because lure tiers share art. Hidden objects can document local history or open sources. Consolidating exhibits into tools, removing ranks, badges or lure tiers, and combining organizations into one Guild were discussed but remain undecided.

## Dungeons and the wider map

Use movement for pressure plates, ordered switches, warp rings, crate pushes and choosing the right door. Use A where deliberate interaction matters. Teach each rule in a small safe room before combining it with collector victories, a larger layout or an optional bonus room. Prioritize plates and switches that can reuse script flags. Test each mechanic separately in engine. Drop sliding tile puzzles. Defer ice unless its cost is justified, the surface is unmistakable and a committed slide suppresses the walking animation.

Sunken Works teaches pump order, Rootheart uses A on sprouts, and Reliquary uses paired rings. Cider Cellar adds presses and Echo Vault adds ordered arches. Harder rooms can combine rules. Keep exits and resets accessible after mistakes. Make optional entrances obvious as buildings or wall openings integrated with the terrain. The study overlay should be hideable to inspect tiles.

| Standalone room | Region | Interaction | Chest |
|---|---|---|---|
| Field clinic | Meadow | Ordered plates | Two Tonics |
| Mill shed | River Forks | Crate and plate | Strong tonic |
| Herbalist’s hut | High Woods | Wake sprouts | Full tonic |
| Seed bank | Moss Hollow | Gate swaps | Old Seed |
| Salvage hold | Wreck Cove | Two crates | Scale |
| Moon garden | Starfall Crater | Warp rings | Moonbloom |

Residents can give progression hints, teach gathering, point toward exclusive companions or simply talk about their lives. Reuse a milestone for several reactions. The larger HTML exploration includes 30 interiors, 40 reactive residents, 30 flavor residents, 20 world changes, eight shortcuts, eight promoted masters and deferred rival arcs. These are candidates. Detailed story writing remains deferred.

## Quest structure

Retain 11 route chapters, 11 challenges, eight favors, four errands and four companion quests. Chapters follow the map. Most side activities have one displayed objective, even when a delivery takes multiple conversations. Honor earlier clears. Use prerequisite quests for special opportunities and let independent requests stay independent. Avoid stacking two favors and a challenge onto every companion. The simplified Questbook takes precedence over the older graph for this review.

| Companion | Proposed unlock before setting the lure | Lure and proposed point | Existing route to address |
|---|---|---|---|
| SugarGlass | Restore the cider presses | Caramel · ancient orchard hollow | Moonbloom |
| BuoyBud | Restore the lighthouse | Beacon · lighthouse overlook | Shellstone fishing with Pure Sponge |
| LilyStar | Herbalist sprouts → Heartseed → Moon Garden cutting | Dawn · Moon Garden shrine | Old Seed |
| Carillon | Ada → Echo Vault → Reliquary | Chime · Reliquary bell pedestal | BoughBell evolution at level 16 |

Only LilyStar and Carillon have extended optional chains. Finish by offering its one-use lure at a dedicated gathering point. Preserve all 128 species as obtainable. Verify every encounter, fishing, fossil and evolution source before promising exclusivity. Prevent loss before use and duplicate claims afterward.

**Unresolved room mismatch.** The Questbook names Last Refrain in the Reliquary. Last Refrain is actually Echo Vault bonus b4. The flag review proposes Hidden Constellation in Reliquary b2 instead. Keep the two distinct pending a design decision. The BuoyBud proposal also assumes ringing the Signal Bell restores the light.

## Local study and earlier designs

The dated files here preserve the quest review without requiring the build directory. The broader interactive study lives under `build/orchard-route/study/`. Open `index.html#walk` to walk, `index.html#full` for the atlas and `index.html?gather=1#walk` for the Guild. See `visual-guide.html`, `quest-graph.html`, `quests.html`, `collectibles.html` and `expansion.html` for the other views. The generator `node quest-review.cjs` reads that local study and regenerates its reports. It does not update this dated snapshot.

Related designs include the [Compendium](../2026-12-21-compendium/README.md), [lure book](../2026-12-23-lure-book/README.md) and [shipping lure rules](../../game-design-spec/04-lures.md).

## Gathering atlas • 25 December

[Browse the economy](economy.html) or [compare fishing scenarios](economy.html#fishing). The default proposal retains the union of each location’s original fish tables for coverage analysis. It does not assign new probabilities. The four exclusive companions use one-time offerings. Wild GATHER produces a lure. KEEP, field finds, starter choice, evolution and quest recruitment are separate ways to acquire creatures.

| Proposed fishing model | Species available by fishing | Species with any listed route |
|---|---:|---:|
| All original pools except BuoyBud | 23 | 128 |
| Crude only | 10 | 120 |
| Fine only | 11 | 120 |
| Pure only | 17 | 128 |

Crude or Fine alone strand Barkeft, SaltSkip, Knotkin, Rootwake, OpalEye, Amethistle, JadeBud and StarCut. Pure alone keeps overall coverage while removing six fishing options. Prefer retaining both regional rosters when designing tier-free pools. The accepted family distribution resolves both station vacancies. Consolidated Bell and Dandelion shop prices remain open.

The table tests possible acquisition paths across starter choices, wild guide entries and all accessible regions. It does not prove that one save can reach every entry. All 14 ordinary lure families have repeatable wild or DRAW paths under these assumptions. The atlas uses the dated companion decisions even when the walkable demo differs.

Run `node build-economy.cjs` here with the local study present to refresh the two HTML copies from current generated tables, study sprites and the dated quest ledger. Run `node check-economy.cjs` to exercise both rulesets and all four fishing scenarios. The resulting HTML embeds its images and data.

## Glisk review • 26 December

Run `./review.command` from this directory in Ghostty to edit the [review form](review.html). The browser view is a preview. Tab focuses sections and fields. Enter edits, brackets cycle choices, Tab commits, and Escape cancels. Use a or x on a section to approve or reject it, c to comment and f to inspect feedback. Save with s and quit with q. Reopen with the same command to resume.

Glisk writes `orchard.review.json` beside the form. No edits are applied to game data automatically. The baseline combines the atlas with authored base encounter tables. Run `node build-review.cjs` to regenerate after source changes and reopen Glisk to check for conflicts. Validate species, ten-slot counts, totals, DRAW dependencies and full acquisition coverage before adopting any changes.

## Rebuilding the five-part review

Run `node build-collectors.cjs`, then `node build-world-review.cjs`, then `node check-collectors.cjs` and `node check-world-review.cjs` from this directory. The review uses the accepted route tables, the local generated game files, and the simplified Questbook and flag ledger in this folder. It also updates the local study mirror if present. The earlier long-chain graph is retained for comparison.

The [Market study](world-review.html#shop) compares current prices against a hypothetical lower-price shop. Ordinary wild victories grant XP only in the plan. No consumables, lures, coins or automatic healing. GATHER remains a deliberate action. The current cartridge awards a Tonic and Salve. The shop prices remain a separate proposal. No economy changes have shipped. Guardian win rates in `guardian-results.json` are measured snapshots. Re-run the [campaign benchmark](collectors.md#expert-balance-benchmark) if teams change. Keep pickup retries, physical chest access, and consecutive-battle damage in the engine playtest.
