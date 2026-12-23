# Seven three-member captain teams

The first two members come from the local wild table. All 14 partners are distinct. Species numbers are zero-based IDs. Listed types are attacks. Every creature keeps its native defenses. Each ace retains its original species and level. Only Trail changes the ace kit. Trail keeps the reader persona at 25%. The six other captains retain the default tier preference without reads.

| Captain | Lead | Second | Ace |
|---|---|---|---|
| Trail Captain | ember (#10) L4 Fire | bell (#9) L6 Spirit | ardu (#31) L8 Spirit/Earth |
| Shellstone Captain | Shieldshoe (#43) L8 Spirit/Earth | SpireSquid (#41) L10 Earth | BiggestSquid (#8) L10 Water/Fire |
| Huskfield Captain | rock (#14) L10 Earth | hedge (#12) L12 Earth | ScatterCrab (#4) L12 Earth/Fire |
| Dewcap Captain | cloud (#13) L12 Water/Fire | squid (#6) L14 Water | dragon (#29) L14 Spirit/Water |
| Market Captain | GustTuft (#54) L12 Earth/Plant | Tuftling (#53) L14 Plant | zap (#24) L16 Spirit/Water/Fire |
| Crystal Captain | FurnaceBeetle (#50) L16 Plant | CoalGrub (#48) L18 Fire | skull (#30) L18 Spirit/Earth/Fire |
| Grotto Captain | ShardWisp (#58) L16 Spirit/Earth | FossilBloom (#62) L18 Plant | ShatterCrab (#5) L20 Earth/Fire |

## First-attempt player wins

| Captain | Goal | Original rested | Trio rested | Original carry | Trio carry | Trio mean items per leg |
|---|---|---:|---:|---:|---:|---:|
| Trail Captain | 85–95% | 77.5% | 100.0% | 59.4% | 94.2% | 4.40 |
| Shellstone Captain | 85–95% | 97.9% | 93.6% | 95.7% | 91.4% | 6.19 |
| Huskfield Captain | 75–85% | 100.0% | 84.8% | 91.3% | 77.7% | 5.41 |
| Dewcap Captain | 75–85% | 99.3% | 91.8% | 91.3% | 79.6% | 7.22 |
| Market Captain | 75–85% | 100.0% | 87.5% | 98.7% | 75.2% | 4.70 |
| Crystal Captain | 65–80% | 100.0% | 75.7% | 98.2% | 66.1% | 3.65 |
| Grotto Captain | 65–80% | 100.0% | 84.9% | 94.5% | 67.7% | 6.20 |

Each case uses 5,000 complete campaigns with the same held-out run IDs 50000–54999. Both gather recruits and use the reader player with tactical switches. Rested heals before each fight and spends no items. Carry rests every third wild fight and may spend at most one available heal per battle. Item counts include wild fights and the captain. Bag depletion carries forward. Checkpoints restore HP and allow later tests after a defeat. Draws count as failures. These are simulated attempts, with sampling uncertainty up to about ±1.4 percentage points at 95% confidence.

The earlier validation on IDs 30000–34999 put Dewcap with squid L10 and Sporeling L12 at 87.2% rested and 68.4% carry. Its carry rate was close to the final captain. We reopened only Dewcap. The `--dewcap` pass compared 15 local pairs and level combinations on IDs 40000–40999, prioritizing 75–85% carry and preferring rested below 94%. Cloud L12 and squid L14 scored 91.8% rested and 81.0% carry in selection. This trades an easier rested fight for a more forgiving midgame after several wild encounters. The table uses a fresh validation sample.

## Selection and reproduction

Run `node tools/balance/captain-study.mjs` from the FX root. Screening uses saved pre-fight states. Verification reruns the campaign with all seven proposed lineups installed in memory. The shortlist balances both cases and favors distinct local species. Targets are design goals. The 50000–54999 validation range was reserved until all seven lineups were fixed.

The optional `--screen` repeats the original 300-run ordered-pair screen. `--expanded` also tries single moves beyond Shellstone while reserving Trail partners. `--shortlist` compares selected alternatives on 1,500 runs from ID 5000. `--refine` tests attack subsets for selected Dewcap, Market and Grotto partners on 600 runs from ID 7000. Trail was tuned separately.

## Trail starter comparison

5000 seeded screening runs per starter and scenario (scenario offset 10000). Fresh restores after every fight; carry restores every third fight and allows one earned heal per battle. Player gathers to three. Win rate is the first Trail captain battle.

| Candidate | Fresh: Snail / Crab / Squid | Carry: Snail / Crab / Squid | Worst starter, carry |
|---|---:|---:|---:|
| Ember L4 [3] + Bell L6 [0], Ardu L8 [0,4] | 82.8% / 100.0% / 85.1% | 75.3% / 75.0% / 77.0% | 75.0% |
| Ember L4 [3] + Bell L6 [0], Ardu L8 [0,2] | 100.0% / 99.9% / 100.0% | 94.9% / 92.6% / 94.4% | 92.6% |
| Ember L4 [3] + Bell L6 [0], Ardu L8 [0,2,3,4] | 63.4% / 99.9% / 69.2% | 55.1% / 62.8% / 59.2% | 55.1% |
| Ember L4 [3,4] + Bell L6 [0], Ardu L8 [0,4] | 47.9% / 100.0% / 54.5% | 45.8% / 60.6% / 51.3% | 45.8% |
| Ember L4 [3] + Bell L6 [0,4], Ardu L8 [0,4] | 49.6% / 100.0% / 56.9% | 47.6% / 61.7% / 53.5% | 47.6% |
| Hedge L4 [2] + Bell L6 [0], Ardu L8 [0,4] | 69.5% / 99.4% / 72.3% | 55.2% / 60.1% / 59.2% | 55.2% |
| Hedge L4 [2] + Ember L4 [3], Ardu L8 [0,4] | 69.4% / 99.5% / 72.4% | 55.5% / 60.3% / 59.5% | 55.5% |
| Hedge L4 [2] + Ember L4 [3], Ardu L8 [0,2] | 100.0% / 99.4% / 100.0% | 89.5% / 88.3% / 88.1% | 88.1% |

Recommended: Ember (zero-based species id 10), level 4, moves [3]; Bell (id 9), level 6, moves [0]; Ardu (id 31), level 8, moves [0,2]. Move ids: 0 Spirit, 1 Water, 2 Earth, 3 Fire, 4 Plant. Ace keeps its authored defense. No partner uses Squid, Rock, Cloud or SkitterCrab.
