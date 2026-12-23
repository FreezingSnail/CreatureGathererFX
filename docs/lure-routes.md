# Proposed lure routes

[Full route map](lure-map.svg) · [Interactive atlas](lure-atlas.html) · [Design notes](game-design-spec/04-lures.md)

Each visit costs one lure on confirmation. Keep one visitor or release the listed visitor for a guaranteed lure. A release works only on its listed visit. The last column shows changes from the packed station tables.

Station | Lure | Keep one | Draw | Changes
--- | --- | --- | --- | ---
Trail | Spirit | Bell, SquibbleSnail, Squid | — | —
Trail | Water | Squid, SkitterCrab, Bell | — | —
Trail | Wind | SquibbleSnail, Cloud, Bell | Cloud → Amber | —
Trail | Earth | SkitterCrab, Rock, Bell | — | —
Shellstone | Spirit | EchoPearl, SpireSquid, SiltSkorp | EchoPearl → Pearl | —
Shellstone | Water | Squid, Conelet, Skimskate | — | —
Shellstone | Wind | GlassGill, Bigsquid, Horseshoe | — | —
Shellstone | Earth | RentClaw, BorerBit, Shieldshoe | — | —
Huskfield | Spirit | Syrupip, HuskWeevil, Suculent | — | —
Huskfield | Water | Hedge, NibWeevil, Wiggleworm | — | —
Huskfield | Wind | GranaryWeevil, Waggleworm, NibWeevil | — | Staglet → NibWeevil
Huskfield | Earth | HuskWeevil, MossMole, Cactus | — | SugarGlass → HuskWeevil
Dewcap | Spirit | Inkcap, Sporeling, SporeKeeper | — | —
Dewcap | Water | DewBud, NectarBloom, Puffpin | — | —
Dewcap | Wind | DustBun, Billow, Howl | — | —
Dewcap | Earth | SaplingSage, GroveKeeper, DewBud | SaplingSage → Spore | Dragon → DewBud
Market | Spirit | Item1, ChimeSeed, StaticMite | — | Thimble → StaticMite
Market | Water | Item2, Cuircuit, Zap | Cuircuit → Static | —
Market | Wind | Tuftling, GustTuft, Whiff | — | —
Market | Earth | StaticMite, BoughBell, Ember | — | —
Crystal | Spirit | Chiplet, CoalGrub, Flickerfly | — | —
Crystal | Water | CinderCocoon, Zip, GeodeGuard | — | TearDrop → GeodeGuard
Crystal | Wind | FurnaceBeetle, Flitfly, Filing | — | —
Crystal | Earth | Flintling, GeodeGuard, CoalGrub | — | Pyrite → CoalGrub
Grotto | Spirit | ShardWisp, Reliquary, OrbitRelic | — | —
Grotto | Water | ReefReaper, Platefin, AncientJaw | — | —
Grotto | Wind | Ardu, SunSpeck, Reliquary | — | FernPrint → Reliquary
Grotto | Earth | FossilBloom, ShardWisp, AncientJaw | — | TriloBit → ShardWisp, LilyStar → AncientJaw
Crystal | Pearl | GeodeGuard, CinderCocoon, Flintling | GeodeGuard → Prism | New visit
Dewcap | Prism | GroveKeeper, NectarBloom, SporeKeeper | GroveKeeper → Elder | New visit
Huskfield | Amber | Syrupip, NibWeevil, MossMole | Syrupip → Honeycomb | New visit
Huskfield | Spore | GranaryWeevil, HuskWeevil, Suculent | GranaryWeevil → Honeycomb | New visit
Dewcap | Honeycomb | NectarBloom, DewBud, Puffpin | NectarBloom → Moonlight | New visit
Grotto | Static | OrbitRelic, ShardWisp, Reliquary | OrbitRelic → Ancient | New visit
Shellstone | Ancient | ReefReaper, Horseshoe, Shieldshoe | ReefReaper → Abyss | New visit
Dewcap | Elder | Dragon, FernPrint, LilyStar | — | New visit
Huskfield | Moonlight | Staglet, SugarGlass, Thimble | — | New visit
Grotto | Abyss | TearDrop, Pyrite, TriloBit | — | New visit

Generated with `node tools/balance/build-lure-atlas.mjs`.
