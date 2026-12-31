# Wild encounters and master collectors · 26 December 2026

[Orchard plan](README.md) · [Accepted recruitment roster](accepted-families.json)

Accepted design for the seven mainland base tables. These are encounter chances after a battle triggers. The two percentage columns use two slots and one slot per species respectively. Wild GATHER yields a lure. It never recruits the opponent.

| Region | Level | 20% each | 10% each |
|---|---|---|---|
| Starter Town | 2–5 | SquibbleSnail, SkitterCrab, Squid | Bell, Ember, Hedge, Cloud |
| Shellstone Bay | 4–6 | Conelet, Horseshoe | SkitterCrab, SiltSkorp, SpireSquid, Shieldshoe, EchoPearl, BorerBit |
| Huskfield Village | 6–8 | NibWeevil, MossMole | HuskWeevil, GranaryWeevil, Hedge, Syrupip, Rock, Bell |
| Dewcap Grove | 8–10 | DewBud | Sporeling, SaplingSage, NectarBloom, SporeKeeper, GroveKeeper, Inkcap, Squid, Bell |
| Market City | 10–12 | StaticMite, Cuircuit | ChimeSeed, Tuftling, GustTuft, Zap, BoughBell, Whiff |
| Crystal Cavern | 12–14 | CoalGrub, Flintling | CinderCocoon, GeodeGuard, FurnaceBeetle, Chiplet, Filing, Flickerfly |
| Fossil Grotto | 14–16 | ShardWisp, FossilBloom | Platefin, ReefReaper, AncientJaw, Reliquary, OrbitRelic, SunSpeck |

Keep the opening meadow free of evolved forms. Later battles can preview evolved and fishing-exclusive species. Retain the existing species-to-lure assignments when collapsing quality tiers. Preserve regional scarcity and check access to required lure sources along the route.

## Master collector exception

SugarGlass, BuoyBud, LilyStar and Carillon stay out of all ordinary wild tables, including connecting routes, dungeons and islands. A master collector may show a companion before its quest. Only the quest offering recruits it. Seeing one, defeating the master or earning a stamp does not grant the lure, complete the quest or set the claim flag. The existing opponent entry and swap code records sightings. No extra world checks are needed.

The [collector review](collectors.md) uses eight existing opponents in place of the placeholder elite circuit. Masters use competitive teams. Captain rematches follow regional gathering specialties. The following masters give optional hints after their battles.

| Master | Location | Companion | Hint toward |
|---|---|---|---|
| Bosun Lee | Saltwind Bridge | BuoyBud | Bram at Shellstone lighthouse |
| Captain Finn | Windward Shoals | SugarGlass | Gil at the cider press |
| Warden Bri | Briar Isle | LilyStar | Lin in Dewcap Grove |
| Oracle Fay | Starfall Crater | Carillon | Climber Ada and the echoes at the cliff |

## Pacing targets

Keep towns, main roads and puzzle rooms free of random battles. Target an average 16–24 steps in short grass, 8–12 in tall grass, 12–18 in dungeon corridors and 6–10 in rare habitats. Verify trigger support and playtest actual spacing before shipping.

The [world review](world-review.html#wild) covers the 496 mapped encounter chunks. It keeps the seven shared mainland and connecting-route bases, twelve dungeon bands and eight island or crossing rows. The study mirrors each base into its four legacy lure offsets. The device cache uses only base rows. Preserve chunk boundaries and existing levels. Replace BuoyBud with GlassGill in Sunken Works, LilyStar with FernPrint in Reliquary, SugarGlass with HoneyPot on Briar Isle and Carillon with BoughBell on Gull Island. Repeated slots give 20% instead of 10%.

[World data](world-plan.json) lists all ten slots, species IDs, chunk IDs and mainland lure guides. Update area allowlists, encounter source, guide generation and the packed cache together before shipment. Existing area triggers and terrain still need map testing. Earlier study scenarios and the cartridge use prior data.
