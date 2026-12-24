# Lure routes

[Full route map](lure-map.svg) · [Interactive atlas](lure-atlas.html) · [Design notes](game-design-spec/04-lures.md)

All 38 station visits are listed below. Preview for free. Confirm KEEP to recruit one visitor or DRAW to release the named visitor for the next lure. Either choice costs one lure. DRAW works only at the listed station with the listed lure.

Station | Lure | KEEP one | DRAW (release → reward)
--- | --- | --- | ---
Trail | Bell | Bell, SquibbleSnail, Squid | —
Trail | Sponge | Squid, SkitterCrab, Bell | —
Trail | Dandelion | SquibbleSnail, Cloud, Bell | Cloud → Sap
Trail | Acorn | SkitterCrab, Rock, Bell | —
Shellstone | Bell | EchoPearl, SpireSquid, SiltSkorp | EchoPearl → Pearl
Shellstone | Sponge | Squid, Conelet, Skimskate | —
Shellstone | Dandelion | GlassGill, Bigsquid, Horseshoe | —
Shellstone | Acorn | RentClaw, BorerBit, Shieldshoe | —
Shellstone | Tooth | ReefReaper, Horseshoe, Shieldshoe | ReefReaper → Scale
Huskfield | Bell | Syrupip, HuskWeevil, Suculent | —
Huskfield | Sponge | Hedge, NibWeevil, Wiggleworm | —
Huskfield | Dandelion | GranaryWeevil, Waggleworm, NibWeevil | —
Huskfield | Acorn | HuskWeevil, MossMole, Cactus | —
Huskfield | Sap | Syrupip, NibWeevil, MossMole | Syrupip → Honeycomb
Huskfield | Mushroom | GranaryWeevil, HuskWeevil, Suculent | GranaryWeevil → Honeycomb
Huskfield | Moonbloom | Staglet, SugarGlass, Thimble | —
Dewcap | Bell | Inkcap, Sporeling, SporeKeeper | —
Dewcap | Sponge | DewBud, NectarBloom, Puffpin | —
Dewcap | Dandelion | DustBun, Billow, Howl | —
Dewcap | Acorn | SaplingSage, GroveKeeper, DewBud | SaplingSage → Mushroom
Dewcap | Honeycomb | NectarBloom, DewBud, Puffpin | NectarBloom → Moonbloom
Dewcap | Quartz | GroveKeeper, NectarBloom, SporeKeeper | GroveKeeper → Old Seed
Dewcap | Old Seed | Dragon, FernPrint, LilyStar | —
Market | Bell | Item1, ChimeSeed, StaticMite | —
Market | Sponge | Item2, Cuircuit, Zap | Cuircuit → Battery
Market | Dandelion | Tuftling, GustTuft, Whiff | —
Market | Acorn | StaticMite, BoughBell, Ember | —
Crystal | Bell | Chiplet, CoalGrub, Flickerfly | —
Crystal | Sponge | CinderCocoon, Zip, GeodeGuard | —
Crystal | Dandelion | FurnaceBeetle, Flitfly, Filing | —
Crystal | Acorn | Flintling, GeodeGuard, CoalGrub | —
Crystal | Pearl | GeodeGuard, CinderCocoon, Flintling | GeodeGuard → Quartz
Grotto | Bell | ShardWisp, Reliquary, OrbitRelic | —
Grotto | Sponge | ReefReaper, Platefin, AncientJaw | —
Grotto | Dandelion | Ardu, SunSpeck, Reliquary | —
Grotto | Acorn | FossilBloom, ShardWisp, AncientJaw | —
Grotto | Battery | OrbitRelic, ShardWisp, Reliquary | OrbitRelic → Tooth
Grotto | Scale | TearDrop, Pyrite, TriloBit | —

Generated with `node tools/balance/build-lure-atlas.mjs`.
