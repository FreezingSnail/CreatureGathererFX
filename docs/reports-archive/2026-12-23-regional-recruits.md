# Recruiting for the next captain

Each row starts from an ordinary gathered party entering the next area. The station recruit replaces the lowest-XP member and leads both wild and captain battles. Keep uses the unchanged campaign order. Control gives the same lead role to that incumbent. All effects are paired changes in first-attempt player wins in percentage points, with approximate 95% margins. Species IDs start at zero.

| Transition | Level 3 station pick | Local lure foes and draw rates | Full parties | Keep | Control | Recruit | vs control | vs keep |
|---|---|---|---|---|---|---|---|---|
| Trail → Shellstone | cloud (#13) | Type 2 from SquibbleSnail 75%, hedge 50%, cloud 50% | 2965 | 91.5% | 91.0% | 94.5% | +3.5 ± 1.1 | +3.1 ± 1.1 |
| Shellstone → Huskfield | BorerBit (#89) | Type 3 from SkitterCrab 75%, Shieldshoe 50% | 3000 | 78.5% | 77.5% | 99.5% | +22.0 ± 1.5 | +21.0 ± 1.5 |
| Huskfield → Dewcap | Syrupip (#64) | Type 0 from bell 75% | 3000 | 80.5% | 80.4% | 87.4% | +7.0 ± 1.5 | +6.9 ± 1.5 |
| Dewcap → Market | billow (#19) | Type 2 from DewBud 75%, Sporeling 75%, hedge 50%, SaplingSage 75%, NectarBloom 50%, SporeKeeper 50%, cloud 50% | 3000 | 75.0% | 73.3% | 91.6% | +18.2 ± 1.6 | +16.6 ± 1.6 |
| Market → Crystal | cuircuit (#11) | Type 1 from cuircuit 50%, StaticMite 50%, zap 50% | 3000 | 66.1% | 67.4% | 80.9% | +13.5 ± 1.8 | +14.8 ± 1.7 |
| Crystal → Grotto | flickerfly (#27) | Type 0 from CoalGrub 75%, CinderCocoon 50%, ember 50%, FurnaceBeetle 50%, bell 75% | 3000 | 67.0% | 71.0% | 89.5% | +18.5 ± 1.8 | +22.4 ± 1.8 |

All six selected recruits improved wins against both comparison groups in this model. The smallest improvement was cloud against Shellstone, where the usual party already won over nine times in ten. The largest lead-training gains against unchanged play came from BorerBit and flickerfly. The high win rates suggest little challenge remains in some matchups.

## Training and ownership

The form breakdown and mean level include fainted members. Already present counts an exact species match or a member originally recruited as that species in the starting party. New only excludes those parties and reports the change against the aligned control. Reserve trains in slot three and leads at the captain, compared to the incumbent following the same schedule.

| Destination | Lead form at captain | Mean level | Already present | New only | Reserve form | Reserve level | Reserve control | Reserve win | vs reserve control | vs keep |
|---|---|---|---|---|---|---|---|---|---|---|
| Shellstone Captain | cloud 100.0% | 7.7 | 32.6% | +5.0 ± 1.5 | cloud 100.0% | 9.8 | 92.5% | 99.5% | +7.0 ± 1.0 | +8.0 ± 1.0 |
| Huskfield Captain | BorerBit 100.0% | 10.5 | 0.1% | +22.0 ± 1.5 | BorerBit 100.0% | 10.5 | 81.4% | 98.8% | +17.4 ± 1.4 | +20.3 ± 1.5 |
| Dewcap Captain | Syrupip 97.4%, HoneyPot 2.6% | 7.5 | 0.0% | +7.0 ± 1.5 | Syrupip 68.4%, HoneyPot 31.6% | 12.1 | 81.1% | 85.3% | +4.2 ± 1.6 | +4.8 ± 1.6 |
| Market Captain | billow 99.8%, howl 0.2% | 7.6 | 0.0% | +18.2 ± 1.6 | billow 97.0%, howl 3.0% | 11.0 | 68.2% | 98.0% | +29.8 ± 1.7 | +23.0 ± 1.6 |
| Crystal Captain | cuircuit 100.0% | 6.3 | 0.0% | +13.5 ± 1.8 | cuircuit 100.0% | 10.5 | 64.2% | 98.9% | +34.7 ± 1.7 | +32.9 ± 1.7 |
| Grotto Captain | flickerfly 87.9%, flitfly 12.1% | 10.0 | 0.0% | +18.5 ± 1.8 | flitfly 51.4%, flickerfly 48.6% | 13.4 | 65.7% | 92.1% | +26.4 ± 1.7 | +25.0 ± 1.9 |

The gains persist under both training orders, although their size changes. Reserve training helps cuircuit and billow in particular. Syrupip wins less often after reserve training despite reaching a higher level. Training order changes party attrition, enemy levels, evolution and item spending together.

## Equal training and HP

Replay the control captain fight with a replacement advanced through the normal evolution and learn thresholds to the incumbent’s level. Give both the lower of the incumbent’s current HP and the recruit’s maximum. A KO stays down. Both use the same allies, bag and seed. This isolates the matchup from most training and attrition effects. It does not estimate the time needed to reach that level.

| Destination | Control | Matched recruit | Effect |
|---|---|---|---|
| Shellstone Captain | 91.0% | 93.7% | +2.7 ± 0.6 |
| Huskfield Captain | 77.5% | 82.0% | +4.5 ± 0.9 |
| Dewcap Captain | 80.4% | 82.3% | +1.9 ± 0.9 |
| Market Captain | 72.4% | 83.0% | +10.7 ± 1.2 |
| Crystal Captain | 67.4% | 90.2% | +22.7 ± 1.5 |
| Grotto Captain | 71.0% | 79.4% | +8.4 ± 1.1 |

## Rotate after every region

Carry the entire changed party, XP and bag forward, replacing the current weakest after every checkpoint with a full party. Incomplete parties keep gathering. These cumulative outcomes include all 3,000 runs.

| Transition | Keep | Reorder each leg | Rotate | vs reorder | vs keep |
|---|---|---|---|---|---|
| Trail → Shellstone | 91.4% | 90.9% | 94.4% | +3.5 ± 1.1 | +3.0 ± 1.1 |
| Shellstone → Huskfield | 78.5% | 78.0% | 99.4% | +21.4 ± 1.5 | +20.9 ± 1.5 |
| Huskfield → Dewcap | 80.5% | 80.5% | 87.5% | +7.0 ± 1.6 | +7.0 ± 1.6 |
| Dewcap → Market | 75.0% | 74.3% | 91.1% | +16.8 ± 1.7 | +16.1 ± 1.6 |
| Market → Crystal | 66.1% | 66.6% | 81.2% | +14.6 ± 1.9 | +15.2 ± 1.7 |
| Crystal → Grotto | 67.0% | 69.4% | 89.1% | +19.6 ± 1.8 | +22.0 ± 1.8 |

Most common ordered party at each captain, counting current forms before automatic promotion of a fainted lead. Each row is a separate mode. They need not occur on a single route.

| Captain | Party in slot order | Runs | Share |
|---|---|---|---|
| Trail Captain | bell / cloud / SquibbleSnail | 181 | 6.0% |
| Shellstone Captain | cloud / bell / bigsquid | 431 | 14.4% |
| Huskfield Captain | BorerBit / bell / bigsquid | 382 | 12.7% |
| Dewcap Captain | Syrupip / bell / bigsquid | 433 | 14.4% |
| Market Captain | billow / bell / BiggestSquid | 345 | 11.5% |
| Crystal Captain | cuircuit / bell / cloud | 298 | 9.9% |
| Grotto Captain | flickerfly / bell / cloud | 280 | 9.3% |

The most common parties often retain two familiar members. Replacing the lowest-XP slot can repeatedly cycle out the previous recruit. These are situational counter picks and do not establish that switching the whole party is useful.

## Scope and selection

Run `node tools/balance/regional-study.mjs` from the FX root. The study uses proposed captain trios, gathering to three, rest every third fight, one available item per battle, reader attacks and tactical switches. Rest at each checkpoint, including after a failed first attempt. Ties replace the highest slot. Other members retain their relative wild order and sort by XP behind the nominated captain lead. A fainted lead is skipped. Draws count as failed attempts.

Training uses the same routes, encounter species and initial battle seeds in each arm. Foe levels can change with the party. Only survivors of wild wins earn scaled XP. The simulation carries item costs and handles evolution and learned moves. A candidate is assumed acquired at the prior station, without charging lure collection, station trips or extra training. This measures value once acquired. The study permits duplicates and does not track storage.

All eligible station picks were screened on run IDs 60000–60499. Rank by the level-3 lead effect against the aligned control, then the matched effect, then lower ID. Only the first pick per transition advances to validation on 70000–72999. Intervals use the standard error of within-run win differences, without multiple-comparison correction. The screening table below is exploratory.

| Transition | Candidate | Lead effect | Matched effect |
|---|---|---|---|
| Trail → Shellstone | cloud (#13) | +3.4 | +2.2 |
| Trail → Shellstone | SquibbleSnail (#0) | +3.4 | +2.0 |
| Trail → Shellstone | squid (#6) | +3.4 | +1.0 |
| Trail → Shellstone | bell (#9) | -5.0 | -8.2 |
| Trail → Shellstone | SkitterCrab (#3) | -12.5 | -11.5 |
| Trail → Shellstone | rock (#14) | -12.7 | -11.7 |
| Shellstone → Huskfield | BorerBit (#89) | +24.0 | +3.8 |
| Shellstone → Huskfield | Conelet (#40) | +21.0 | +7.8 |
| Shellstone → Huskfield | SiltSkorp (#44) | +20.8 | +8.2 |
| Shellstone → Huskfield | RentClaw (#84) | +20.8 | +8.2 |
| Shellstone → Huskfield | SpireSquid (#41) | +12.4 | +3.4 |
| Shellstone → Huskfield | squid (#6) | +8.2 | +7.8 |
| Shellstone → Huskfield | skimskate (#17) | -2.0 | +5.0 |
| Shellstone → Huskfield | EchoPearl (#86) | -10.2 | -18.4 |
| Shellstone → Huskfield | Shieldshoe (#43) | -10.4 | -18.4 |
| Huskfield → Dewcap | Syrupip (#64) | +6.0 | +1.8 |
| Huskfield → Dewcap | GranaryWeevil (#34) | +6.0 | -2.0 |
| Huskfield → Dewcap | HuskWeevil (#33) | +4.0 | -2.0 |
| Huskfield → Dewcap | cactus (#26) | +2.8 | -1.0 |
| Huskfield → Dewcap | Staglet (#66) | -2.2 | -6.0 |
| Huskfield → Dewcap | suculent (#25) | -3.2 | -3.0 |
| Huskfield → Dewcap | waggleworm (#16) | -3.4 | -5.2 |
| Huskfield → Dewcap | SugarGlass (#67) | -4.6 | -6.8 |
| Huskfield → Dewcap | MossMole (#39) | -5.0 | -6.2 |
| Dewcap → Market | billow (#19) | +18.4 | +10.0 |
| Dewcap → Market | howl (#20) | +2.2 | +8.4 |
| Dewcap → Market | Puffpin (#75) | -2.6 | -0.2 |
| Dewcap → Market | Sporeling (#37) | -6.2 | +6.0 |
| Dewcap → Market | DustBun (#68) | -8.6 | -1.6 |
| Dewcap → Market | GroveKeeper (#61) | -9.4 | -1.0 |
| Dewcap → Market | SporeKeeper (#38) | -10.6 | +6.0 |
| Dewcap → Market | Inkcap (#77) | -10.8 | +6.2 |
| Dewcap → Market | DewBud (#35) | -10.8 | +0.2 |
| Dewcap → Market | SaplingSage (#60) | -10.8 | +0.2 |
| Dewcap → Market | NectarBloom (#36) | -11.4 | 0.0 |
| Dewcap → Market | dragon (#29) | -12.2 | -7.2 |
| Market → Crystal | cuircuit (#11) | +16.6 | +26.0 |
| Market → Crystal | zap (#24) | +2.6 | +11.6 |
| Market → Crystal | GustTuft (#54) | +0.6 | +18.0 |
| Market → Crystal | Tuftling (#53) | -22.0 | +11.8 |
| Market → Crystal | Thimble (#117) | -22.2 | -20.0 |
| Market → Crystal | ChimeSeed (#56) | -23.6 | +10.0 |
| Market → Crystal | Whiff (#125) | -24.6 | +15.2 |
| Market → Crystal | item2 (#22) | -24.6 | -19.6 |
| Market → Crystal | item1 (#21) | -28.8 | -19.8 |
| Crystal → Grotto | flickerfly (#27) | +21.0 | +8.8 |
| Crystal → Grotto | Chiplet (#92) | -9.2 | +8.6 |
| Crystal → Grotto | GeodeGuard (#52) | -21.4 | -6.8 |
| Crystal → Grotto | Pyrite (#112) | -23.4 | -7.8 |
| Crystal → Grotto | CoalGrub (#48) | -38.8 | +2.4 |
| Crystal → Grotto | Flintling (#51) | -38.8 | -8.0 |
