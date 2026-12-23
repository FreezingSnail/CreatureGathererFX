# Regional balance review

These suggestions apply to the [proposed three-creature teams](2026-12-23-captain-trios.md).
The shipped captains still have one creature each. No encounters, moves,
station offers or dialogue were changed. See the [study instructions](../../tools/balance/README.md#testing-regional-balance-suggestions)
to reproduce the comparisons.

## Priorities for playtesting

1. **Help players choose a recruit.** In the six fights after Trail, players
   who kept their team won 75.9% of captain attempts. Uniformly choosing a
   local recruit and replacing the weakest member reduced that to 70.2%.
   Choosing from the intended lure's three offers reached 77.0%. Selecting
   the intended creature reached 90.2%. Try an optional clue at the point
   of choosing a recruit. Start at Crystal, where choosing Flickerfly for
   Grotto gave the biggest gain over a random local replacement. For a
   player who enjoys solving the matchup, offer the creature name on a
   second interaction. The simulation assumes the player follows the
   clue. Measure whether people actually find, recruit and use the creature.
2. **Change one Trail offer before changing Bell's stats.** Try SquibbleSnail,
   Cloud and Squid in the group currently containing SquibbleSnail, Cloud
   and Bell. The other offers retain Bell. Its party presence fell from
   72.1% to 51.4%. Check Dewcap and Crystal specifically. Average wins
   fell just 0.7 percentage points but those two fights fell 6.4 and 4.9
   points. The offer test counts potential choices before the draw succeeds.
3. **Keep BorerBit useful.** The current proposed Huskfield attacks are
   especially poor against its defenses. Other local recruits also win
   frequently. Changing BorerBit globally would miss that pattern. Compare
   the original trio against the Water experiment below with players who
   train their recruit in front and players who keep it safe in reserve.
   The latter group's veterans often arrive injured. Check access to
   healing before making the new team permanent. The Water attack on Rock
   is a trainer-specific exception to its usual moves.
4. **Keep three reference parties in future studies.** Track a loyal party,
   an unguided regional replacement and a deliberate counter pick. Watch
   the gap at each captain. All three scenarios use scripted player choices
   with resting and extra fights. They omit lure farming and travel time.
   The figures estimate first attempts at each checkpoint, not completion
   odds or measured human behavior.

## Do local recruitment hints help?

First-attempt player win rates across 3,000 campaigns per policy, paired on IDs 140000–142999. Differences are percentage points. Trail is the shared starting fight. The six later captains measure the effect of repeated recruitment.

| Captain | Loyal | Random local | Random hinted lure | Full hint | Local vs loyal | Hint vs local | Hint vs lure |
|---|---:|---:|---:|---:|---:|---:|---:|
| Trail Captain | 92.8% | 92.8% | 92.8% | 92.8% | 0.0 | 0.0 | 0.0 |
| Shellstone Captain | 90.7% | 86.5% | 90.4% | 94.0% | -4.2 | +7.5 | +3.6 |
| Huskfield Captain | 77.0% | 83.6% | 86.0% | 99.1% | +6.5 | +15.6 | +13.1 |
| Dewcap Captain | 80.3% | 79.8% | 82.8% | 86.9% | -0.6 | +7.1 | +4.1 |
| Market Captain | 74.6% | 67.2% | 77.8% | 91.8% | -7.5 | +24.6 | +13.9 |
| Crystal Captain | 65.7% | 52.0% | 64.4% | 80.5% | -13.7 | +28.5 | +16.1 |
| Grotto Captain | 67.0% | 51.9% | 60.4% | 89.0% | -15.1 | +37.0 | +28.6 |
| All seven | 78.3% | 73.4% | 79.2% | 90.6% | -4.9 | +17.2 | +11.3 |
| After Trail | 75.9% | 70.2% | 77.0% | 90.2% | -5.7 | +20.1 | +13.2 |

Random local rotation trails the loyal team at five of the six later captains. Huskfield is the exception. A lure hint alone nearly matches the loyal team overall, but still falls short at Grotto. Naming the recruit makes the largest difference there. A general instruction to rotate would expose players to a late difficulty spike.

### Policies

Loyal keeps the first three recruits including the starter, with normal evolution and campaign ordering. The other policies replace the lowest-XP member once per full-party checkpoint. Ties drop the last slot. The level-3 recruit leads the next leg and captain battle when able. Incomplete parties keep gathering. XP, changed lineups and remaining items propagate to later legs.

Random local samples uniformly from distinct species reachable by spending a successful local wild draw at the previous station. Random hinted lure samples uniformly from the three choices for the recommended lure. Full hint selects the named species. Random choices use a separate seeded stream and may include repeats.

| Station | Accessible species | Hinted lure choices | Full hint |
|---|---:|---|---|
| Trail | 6 | SquibbleSnail, bell, cloud | cloud |
| Shellstone | 9 | Shieldshoe, RentClaw, BorerBit | BorerBit |
| Huskfield | 9 | suculent, HuskWeevil, Syrupip | Syrupip |
| Dewcap | 12 | billow, howl, DustBun | billow |
| Market | 9 | cuircuit, item2, zap | cuircuit |
| Crystal | 6 | flickerfly, CoalGrub, Chiplet | flickerfly |

### Limits

The study uses the original proposed captain trios, including Earth-focused Huskfield. All arms gather to three, use reader attacks and tactical switches, rest every third wild fight and allow one available heal per battle. Checkpoints restore HP and continue after failed attempts. Draws count as failures. Overall rates average captain attempts equally. They do not estimate the chance of clearing every captain without a defeat.

The comparison assumes access to the chosen lure without extra fights or travel. Uniform sampling does not model actual lure drop frequencies or player preferences. The result measures team choice under forced rotation. It cannot predict whether players will notice a hint or enjoy collecting. Reproduce with `node tools/balance/rotation-study.mjs`.

## Bell availability and strength study

5000 paired carry-policy campaign runs per condition using independent run IDs 160000–164999; every condition reuses those IDs for paired comparisons. All seven proposed captain trios are installed. Carry gathers, rests every third wild battle, allows one earned heal per battle, and keeps bag state across the journey. Bell is zero-based species ID 9.

### Baseline presence and win association

| Captain | Bell in selected party | Bell leads | Win with Bell | Win without Bell | Modal original party | Modal share |
|---|---:|---:|---:|---:|---|---:|
| Trail Captain | 72.1% | 52.6% | 92.5% | 100.0% | bell / SquibbleSnail / squid | 7.2% |
| Shellstone Captain | 72.1% | 55.6% | 91.8% | 91.2% | bell / squid / SkitterCrab | 7.6% |
| Huskfield Captain | 72.1% | 57.5% | 72.2% | 93.2% | bell / squid / SkitterCrab | 9.8% |
| Dewcap Captain | 72.1% | 53.2% | 88.9% | 55.2% | bell / squid / SkitterCrab | 9.4% |
| Market Captain | 72.1% | 45.8% | 74.8% | 73.7% | bell / cloud / SquibbleSnail | 6.0% |
| Crystal Captain | 72.1% | 34.5% | 62.1% | 75.4% | bell / cloud / SquibbleSnail | 5.7% |
| Grotto Captain | 72.1% | 35.8% | 60.6% | 86.2% | bell / cloud / SquibbleSnail | 6.9% |

Across all selected captain parties, Bell was present in 72.1% and led in 47.9%. Win association was 77.5% with Bell present versus 82.1% without; this pools captain difficulties and is descriptive only.

Bell appeared in 15,272 of 15,342 usable recruit offer sets (99.5%). The simulator requested 15,357 draw tables while a party slot was available. This measures possible offer exposure before battle resolution, not successful captures. The most frequent Trail lure offer group was [0,13,9], seen 6187 times; the bounded station-adjustment simulation replaces Bell in that one group with squid (#6). Other draw groups and all wild encounter tables remain intact.

#### Most frequently offered recruits

| Species | Offer slots | Share of offered slots |
|---|---:|---:|
| bell (#9) | 15272 | 33.2% |
| SquibbleSnail (#0) | 9235 | 20.1% |
| cloud (#13) | 6187 | 13.4% |
| squid (#6) | 6121 | 13.3% |
| SkitterCrab (#3) | 6037 | 13.1% |
| rock (#14) | 3012 | 6.5% |
| Conelet (#40) | 48 | 0.1% |
| skimskate (#17) | 48 | 0.1% |
| RentClaw (#84) | 14 | 0.0% |
| BorerBit (#89) | 14 | 0.0% |

### Paired check: Remove Bell from player draw offers

| Captain | Baseline win | Treatment win | Difference | Paired outcomes changed |
|---|---:|---:|---:|---:|
| Trail Captain | 94.6% | 100.0% | +5.4 pp | 5.5% |
| Shellstone Captain | 91.6% | 87.8% | -3.9 pp | 10.7% |
| Huskfield Captain | 78.0% | 93.6% | +15.5 pp | 17.5% |
| Dewcap Captain | 79.5% | 54.8% | -24.7 pp | 33.5% |
| Market Captain | 74.5% | 70.7% | -3.8 pp | 22.3% |
| Crystal Captain | 65.8% | 69.7% | +3.9 pp | 16.0% |
| Grotto Captain | 67.8% | 84.4% | +16.6 pp | 23.6% |

Across all seven captain fights, baseline wins were 78.8% and treatment wins were 80.1% (1.3 net pp); 18.4% of paired results changed.

### Paired check: Restrict Bell to move 0

| Captain | Baseline win | Treatment win | Difference | Paired outcomes changed |
|---|---:|---:|---:|---:|
| Trail Captain | 94.6% | 99.0% | +4.4 pp | 4.7% |
| Shellstone Captain | 91.6% | 78.8% | -12.8 pp | 16.5% |
| Huskfield Captain | 78.0% | 85.2% | +7.2 pp | 10.0% |
| Dewcap Captain | 79.5% | 46.6% | -32.9 pp | 37.7% |
| Market Captain | 74.5% | 43.9% | -30.6 pp | 32.6% |
| Crystal Captain | 65.8% | 57.8% | -8.0 pp | 11.7% |
| Grotto Captain | 67.8% | 64.6% | -3.1 pp | 13.7% |

Across all seven captain fights, baseline wins were 78.8% and treatment wins were 68.0% (-10.8 net pp); 18.1% of paired results changed.

### Paired check: Set Bell HP seed to 8

| Captain | Baseline win | Treatment win | Difference | Paired outcomes changed |
|---|---:|---:|---:|---:|
| Trail Captain | 94.6% | 95.0% | +0.4 pp | 0.7% |
| Shellstone Captain | 91.6% | 90.9% | -0.7 pp | 1.4% |
| Huskfield Captain | 78.0% | 78.0% | -0.0 pp | 1.0% |
| Dewcap Captain | 79.5% | 76.3% | -3.1 pp | 5.3% |
| Market Captain | 74.5% | 69.5% | -5.0 pp | 8.9% |
| Crystal Captain | 65.8% | 62.6% | -3.2 pp | 4.1% |
| Grotto Captain | 67.8% | 67.7% | -0.1 pp | 3.3% |

Across all seven captain fights, baseline wins were 78.8% and treatment wins were 77.1% (-1.7 net pp); 3.5% of paired results changed.

### Paired check: Replace Bell in one Trail lure group with squid

| Captain | Baseline win | Treatment win | Difference | Paired outcomes changed |
|---|---:|---:|---:|---:|
| Trail Captain | 94.6% | 95.6% | +1.0 pp | 2.8% |
| Shellstone Captain | 91.6% | 91.8% | +0.2 pp | 2.2% |
| Huskfield Captain | 78.0% | 83.3% | +5.2 pp | 7.0% |
| Dewcap Captain | 79.5% | 73.0% | -6.4 pp | 11.8% |
| Market Captain | 74.5% | 73.0% | -1.5 pp | 9.1% |
| Crystal Captain | 65.8% | 60.9% | -4.9 pp | 7.2% |
| Grotto Captain | 67.8% | 69.1% | +1.4 pp | 10.2% |

Across all seven captain fights, baseline wins were 78.8% and treatment wins were 78.1% (-0.7 net pp); 7.2% of paired results changed.

After the group swap, Bell appeared in 59.2% of usable offer sets; Bell was present in 51.4% of selected captain parties overall versus 72.1% at baseline.

### Interpretation

Presence and lead-win rates are associations: parties with Bell can differ in XP, other recruited species, current levels, and fight difficulty. The paired remove-offer experiment keeps the seed streams, captain lineups, and wild encounter distributions fixed, but recruits differ after a Bell offer is removed; it estimates the effect of Bell being available as a recruit rather than Bell’s intrinsic strength alone. The move and HP rescue checks remap only player Bell draws to a synthetic roster copy (ID 128), so wild Bell encounters and the authored Trail captain Bell are unchanged. The Trail station check changes one high-frequency draw group only. All interventions are JS-only, not proposed firmware edits.

## Huskfield and BorerBit

The native kits leave BorerBit almost certain to win. The most useful experiment for a player training it in front is Water L8. It preserves the ordinary carry target while cutting the advantage to about ten points. It requires an off-kit Water attack for rock, reversing the two partners, lowering rock two levels and narrowing the ace to Fire. This is a conditional option. It makes rested parties very strong and penalizes reserve training. No game data changed.

| Lineup | Opponent order and attacks |
|---|---|
| Proposed | rock L10 Earth · hedge L12 Earth · ScatterCrab L12 Earth/Fire |
| Native replacement | rock L10 Earth · SkitterCrab L12 Earth · ScatterCrab L12 Earth |
| One slot | rock L10 Earth · hedge L4 Water/Plant · ScatterCrab L12 Earth/Fire |
| Water L10 | hedge L12 Plant · rock L10 Water · ScatterCrab L12 Fire |
| Water L8 | hedge L12 Plant · rock L8 Water · ScatterCrab L12 Fire |

### Why Earth stalls

BorerBit attacks only with Earth. Its Water/Earth defense resists Earth and Fire. In an Earth trade it takes 3 HP and deals 6 to rock or ScatterCrab and 9 to hedge. If ScatterCrab picks Fire, Earth wins 14 to 1. The 14 HP seed also gives BorerBit 83 HP at level 10. The rest of its party can finish the fight.

Plant hits Water for a bonus, but loses the attack contest to Earth. A Plant hedge takes 21 and deals 3. Water on rock actually beats Earth, exploiting the Earth half of BorerBit for 21 damage and taking 2. Existing defenses never change. The ace remains ScatterCrab L12.

### Screen and verification

The screen used runs 110000–110999. Nine native move subsets and 216 single regional partner replacements at the original levels and positions never dropped BorerBit below 98.8%. The one-slot Water screen also missed the ordinary 75–85% target. Follow-up checks varied partner order and levels. The Water L8 screen gave 77.7% ordinary and 88.2% BorerBit. The five lineups above were locked before testing IDs 120000–122999. Use the --screen flag to reproduce the exploratory grids.

Rows are first-attempt player win percentages. Differences are percentage points. Keep uses the ordinary gathered party. Lead replaces the lowest-XP member with a level-3 Shellstone recruit trained in front. Reserve trains it third. Both put it first at the captain. Reorder and reserve control give the incumbent those jobs. Carry rests every third wild fight and allows one available heal per battle. Rested heals each fight without items. Tier changes the player policy throughout the carry route. All other rows use reader. All use tactical switches, the same routes and battle seeds, scaled XP for survivors, and the proposed earlier captain teams. Only full parties at leg entry are included. Lure acquisition costs are excluded. Draws are failures.

Eligible carry and rested parties per arm 3000 and 3000 respectively.

| Lineup | Keep | Reorder | Lead | vs keep | vs reorder | Reserve control | Reserve | vs keep | vs reserve control |
|---|---|---|---|---|---|---|---|---|---|
| Proposed | 77.6 | 76.4 | 99.2 | +21.6 | +22.8 | 79.8 | 98.4 | +20.8 | +18.6 |
| Native replacement | 85.2 | 86.3 | 98.6 | +13.4 | +12.3 | 87.8 | 85.3 | +0.0 | -2.5 |
| One slot | 66.5 | 60.9 | 89.1 | +22.6 | +28.2 | 64.6 | 79.6 | +13.1 | +15.0 |
| Water L10 | 77.4 | 74.1 | 88.0 | +10.6 | +13.9 | 68.1 | 60.9 | -16.5 | -7.1 |
| Water L8 | 78.8 | 76.0 | 89.3 | +10.5 | +13.3 | 70.4 | 63.1 | -15.7 | -7.4 |

| Lineup | Rested keep | Rested lead | Tier keep | Tier lead |
|---|---|---|---|---|
| Proposed | 85.5 | 100.0 | 36.0 | 98.5 |
| Native replacement | 95.9 | 100.0 | 84.1 | 98.6 |
| One slot | 75.7 | 87.1 | 68.7 | 89.1 |
| Water L10 | 95.7 | 89.4 | 73.7 | 83.2 |
| Water L8 | 96.1 | 90.4 | 75.0 | 83.2 |

### Reserve diagnosis for Water L8

| Training | BorerBit level | HP | KO % | Allies level | Allies total HP | Ally KO % | Refill allies | Refill BorerBit | Refill all |
|---|---|---|---|---|---|---|---|---|---|
| Lead | 10.5 | 71.2 | 0.0 | 13.0 | 158.8 | 0.0 | 89.3 | 89.4 | 89.4 |
| Reserve | 10.5 | 84.3 | 0.0 | 12.4 | 110.2 | 28.5 | 86.9 | 63.1 | 86.9 |

Ally KO counts parties with at least one veteran down. Refills replay the same captain snapshot with only the indicated HP restored, preserving levels, kits, inventory and battle seed.

### Alternate station recruits trained in front

| Shellstone recruit | Proposed | Water L8 |
|---|---|---|
| squid #6 | 83.7 | 75.9 |
| skimskate #17 | 71.2 | 65.3 |
| Conelet #40 | 97.2 | 93.9 |
| SpireSquid #41 | 88.2 | 91.0 |
| Shieldshoe #43 | 64.0 | 80.2 |
| SiltSkorp #44 | 96.8 | 93.0 |
| RentClaw #84 | 96.8 | 93.0 |
| EchoPearl #86 | 63.9 | 79.7 |
| BorerBit #89 | 99.2 | 89.3 |

BorerBit reaches the same mean level in front or in reserve. The players who train it in reserve have much more damage on their other members. Restoring those allies alone recovers most of the deficit. The alternate recruit results show that Water coverage still leaves other strong counters. These are modeled outcomes, with sampling uncertainty up to about ±1.8 points per 3,000-run rate.


## Optional station clues

Try these at the source area's box while the player can still act on
the clue. The first page points to a wild foe and the second gives a
specific recommendation. Keep the existing captain route messages.
The text below uses two lines per page, each within the 18-glyph limit.
These are copy suggestions. Compiled script space, placement relative
to the station picker and the cost of returning still need playtesting.

| Source box | Next captain | First page | Optional second page |
|---|---|---|---|
| Town (78,73) | Shellstone | SquibbleSnail<br>has a Wind lure. | Try Cloud against<br>Shellstone. |
| Shellstone (30,75) | Huskfield | SkitterCrab<br>has an Earth lure. | Take BorerBit to<br>Huskfield. |
| Huskfield (20,26) | Dewcap | Look for Bell<br>for a Spirit lure. | Syrupip can help<br>at Dewcap. |
| Dewcap (73,25) | Market | DewBud carries<br>a Wind lure. | Take Billow to<br>Market. |
| Market (128,28) | Crystal | StaticMite has<br>a Water lure. | Try Cuircuit at<br>Crystal. |
| Crystal (151,42) | Grotto | CoalGrub has<br>a Spirit lure. | Take Flickerfly<br>to the Grotto. |

The [lure table](2026-12-23-regional-offers.md) lists other sources.
A successful draw still requires a station visit, 12 steps, collection
space and equipping the new creature. The following estimates assume
one GATHER attempt per relevant foe with space in the bag. They use
the ordinary regional encounter weights and ignore travel, escape,
survival and repeat attempts.

| Recruit | Lure | Relevant foes in local base table (table weight; draw chance) | Chance to meet a relevant foe in 5 / 10 base-table fights | Chance of a successful lure in 5 / 10 fights |
| --- | --- | --- | ---: | ---: |
| Cloud | Wind | SquibbleSnail (2; 75%), hedge (1; 50%), cloud (1; 50%) | 92.2% / 99.4% | 76.3% / 94.4% |
| BorerBit | Earth | SkitterCrab (1; 75%), Shieldshoe (1; 50%) | 67.2% / 89.3% | 48.7% / 73.6% |
| Syrupip | Spirit | bell (1; 75%) | 41.0% / 65.1% | 32.3% / 54.1% |
| billow | Wind | DewBud (1; 75%), Sporeling (1; 75%), hedge (1; 50%), SaplingSage (1; 75%), NectarBloom (1; 50%), SporeKeeper (1; 50%), cloud (1; 50%) | 99.8% / ~100% | 93.7% / 99.6% |
| cuircuit | Water | cuircuit (1; 50%), StaticMite (1; 50%), zap (1; 50%) | 83.2% / 97.2% | 55.6% / 80.3% |
| flickerfly | Spirit | CoalGrub (2; 75%), CinderCocoon (1; 50%), ember (1; 50%), FurnaceBeetle (1; 50%), bell (1; 75%) | 99.0% / 99.99% | 90.5% / 99.1% |

Five or ten fights require deliberate exploration on most legs.
The direct fixture walk averages only 1.1 wild fights in Huskfield
and 0.3 in Crystal. Check whether players can find Bell in Huskfield
before making Syrupip part of the expected difficulty. A preexisting
Spirit lure can also help. Leave a viable path for players who miss it.
