# Collector pass · 26 December 2026

[Try the encounter review](collectors.html) · [Mainland encounter plan](encounters.md) · [Existing captain balance evidence](../../trainer-rematch-balance.md)

This study reads all 97 named trainers from the [current map](../../../maps/world_map.json). All coordinates and trainer keys stay fixed. All seven captain openings change. Shellstone keeps its species with revised levels and attacks. All seven rematches change. The other 90 placements split into 11 local guides, 45 dungeon collectors, eight masters and 26 other island and crossing opponents. There are 104 distinct fights. No new rival encounters. Retain the existing arena separately.

The preview simulates outcomes in memory. It assumes a starter has been chosen. For Shellstone, Dewcap and Grotto, simulate the three guard victories in order. Solve the puzzle before or after the guards, claim the milestone at the final tile and return to the captain. A win makes a regional stamp eligible. After all seven initial victories, the masters and captain rematches open independently. The postgame preset sets those prerequisites directly. The final gathering privilege is an eligibility marker pending a specific reward. This page never issues inventory, consumes a claim or changes a save.

## Difficulty progression

The seventh distinct regional captain victory finishes the main game. All seven rematches and eight masters open together, in any order. Neither circuit requires club redemption or wins in the other circuit. Use the same captain victory check for both when the player interacts with a collector.

| Encounters | Tier | AI |
|---|---|---|
| Early guides with teams up to level 8 | Introductory | Random |
| Later guides, island and crossing opponents, optional dungeon opponents and puzzle hints | Moderate | Reader (25%) |
| Required dungeon guards and treasure guards | Hard | Frequency (50%) |
| Trail, Shellstone and Huskfield captains | Hard | Reader (25%) |
| Dewcap, Market, Crystal and Grotto captains | Hard | Frequency (50%) |
| All captain rematches and masters | Expert | Frequency (50%) |

All 15 Expert opponents bring three level-23–24 creatures, cover all five attack types and use Frequency at 50%. The [earlier simulation](../../trainer-rematch-balance.md) measured different teams. The comparisons below use the Orchard study.

## Regional captain teams

Captains specialize in local gathering. Their [opening teams](captain-openings.json) use only species-native attacks. A captain may show an evolution early without changing when players can evolve it. Shieldshoe (8), SpireSquid (10), BiggestSquid (13) and HuskWeevil (15) all normally evolve at 16. After Trail, each ace is one level above the top of the expected party range. The original regional XP references stay fixed.

Only masters and postgame rematches can surprise players with attacks outside the natural pool. Coach Moss warns players about this in the training room. The last column compares rematch opponent victories before and after Expert tuning.

| Captain | Specialty | First battle | Expert rematch | Captain wins before → after |
|---|---|---|---|--- |
| [Trail](collectors.html#trail) | Meadow gathering | ember 4, bell 6, SquableSnail 8 | ember, Carillon, ScrambleSnail | 57.5% → 65.8% |
| [Shellstone](collectors.html#shellstone) | Coastal fishing | Shieldshoe 8, SpireSquid 10, BiggestSquid 13 | ShatterCrab, ReefReaper, BiggestSquid | 40.6% → 63.8% |
| [Huskfield](collectors.html#huskfield) | Farming and harvest | bell 10, MossMole 12, HuskWeevil 15 | MossMole, HoneyPot, GranaryWeevil | 35.5% → 68.0% |
| [Dewcap](collectors.html#dewcap) | Woodland gathering | DewBud 12, SporeKeeper 14, GroveKeeper 17 | NectarBloom, SporeKing, GroveKeeper | 48.2% → 67.2% |
| [Market](collectors.html#market) | Electricity and industry | StaticMite 14, GustTuft 16, zap 19 | SugarGlass, cuircuit, zap | 38.2% → 63.9% |
| [Crystal](collectors.html#crystal) | Mining and minerals | CinderCocoon 18, GeodeGuard 19, FurnaceBeetle 21 | GeodeGuard, PolePair, FurnaceBeetle | 56.8% → 68.2% |
| [Grotto](collectors.html#grotto) | Ancient discoveries | ShardWisp 21, FossilBloom 22, AncientJaw 23 | Reliquary, OrbitRelic, AncientJaw | 44.4% → 64.8% |

## Main campaign difficulty review

The [progression study](../../game-design-spec/07-progression.md) supplies the original target party levels. Keep those levels independent of the revised opponents. Percentages below are **player wins** at the two ends of each target range.

| Captain | Party levels | Lower level | Upper level |
|---|---|---:|---:|
| Trail | 9–10 | 90.5% | 90.8% |
| Shellstone | 11–12 | 82.9% | 84.4% |
| Huskfield | 13–14 | 77.4% | 99.9% |
| Dewcap | 15–16 | 62.2% | 75.4% |
| Market | 17–18 | 67.0% | 69.6% |
| Crystal | 19–20 | 66.7% | 65.4% |
| Grotto | 21–22 | 59.1% | 59.4% |

Huskfield rewards raising Syrupip into HoneyPot at level 14. The jump is large enough to warrant a playtest with other parties. At the lower end of the range the weakest tested groups won 33% at Shellstone, 29.8% at Dewcap and 33% at Grotto.

Three guards use narrower natural selections. Intake Kit’s Conelet uses Earth, Keeper Elm’s Forktwig uses Earth and Keeper Noa’s TimeFly uses Fire. The crab group went from zero wins to 57% at Intake Kit. Scout Ivy gains MossMole, Warden Paz gains TimeFly and Guard Rae gains CinderCocoon. All retain natural attacks. The [guardian review](world-review.html#guards) shows the before and after results and proposed chest rows for all 12 optional fights.

| Dungeon | Player level | Player wins in route order |
|---|---:|---|
| Sunken Works | 9 | 87.9%, 82.3%, 82.3% |
| Rootheart | 13 | 84.3%, 69.8%, 79.0% |
| Reliquary | 19 | 83.4%, 83.1%, 80.4% |

Append `--campaign` to the Node command below. Each encounter runs at three party levels, including one below the captain target range for captains. Each level uses 200 seeds × two policies × four trios for 1,600 trials. The trios use all three starter families together or one starter with two local recruits. Assume natural moves, every eligible evolution accepted, full health and no items. The last four slash-separated values show player win rates for the starter trio, snail, crab and squid groups. These tests isolate individual battles and do not account for damage carried between fights.

## Master circuit

**Story gate.** Masters remain visible and approachable from the start. On each challenge, check for all seven regional captain victories before opening the battle. Until then, use one shared refusal, “No battle yet. Beat all seven captains, then come back.” End the interaction immediately. Do not start combat, consume the challenge, set defeat or reward flags, or reveal the post-victory quest hint. On the next interaction after story completion, offer the normal duel. No rematch win or club visit is required.

All eight masters use the existing `frequency` persona at its default 50% read rate in [duel.toml](../../../data/duel.toml). On a read, the master tries to counter the player's most-used recent attack type with an attack or a switch. The study shows this proposed profile and previews unlocks. Combat still runs only in the game.

Use the existing eight keys, appointments and defeat records. Each master offers a three-creature team. The first victory qualifies for a badge and a single lure at a club examiner. The examiner reads the victory bit on interaction. Keep paid claims separate so a full bag can retry without repeated awards. Captain rematches qualify for a premium healing supply, without another stamp. No polling or new currency.

Masters are competitive challenges. Each uses three distinct defensive profiles and covers all five attack types with [custom moves](master-teams.json). The league is open in any order. Levels 23–24 keep every opponent relevant to a fully raised party.

| Master | Lead → bench | Lure | Master wins before → after |
|---|---|---|---|
| [Bosun Lee](collectors.html#bosun-lee) | Amethistle (23) → ardu (23) → BuoyBud (24) | Pearl | 19.1% → 68.7% |
| [Scout Nori](collectors.html#scout-nori) | Shieldshoe (23) → howl (24) → MoonVeil (24) | Quartz | 24.1% → 67.6% |
| [Captain Finn](collectors.html#captain-finn) | SporeKeeper (23) → SugarGlass (24) → BiggestSquid (24) | Honeycomb | 26.0% → 63.8% |
| [Warden Bri](collectors.html#warden-bri) | GustTuft (23) → LilyStar (24) → FurnaceBeetle (24) | Moonbloom | 19.8% → 63.5% |
| [Keeper Maeve](collectors.html#keeper-maeve) | ShadeMoth (24) → CinderCocoon (24) → BoughBell (24) | Battery | 21.7% → 61.4% |
| [Scout Paz](collectors.html#scout-paz) | GroveKeeper (24) → NorthPin (24) → ReefReaper (24) | Old Seed | 14.8% → 66.0% |
| [Oracle Fay](collectors.html#oracle-fay) | OrbitRelic (24) → Carillon (24) → AncientJaw (24) | Scale | 11.2% → 68.9% |
| [Crown Sage](collectors.html#crown-sage) | GeodeGuard (24) → item2 (24) → ScrambleSnail (24) | Tooth | 9.8% → 69.1% |

## Expert balance benchmark

The host duel kernel compared the prior study teams and revised teams on seeds 982100–982299, separate from tuning. Each Expert opponent faced eight fixed level-24 parties with natural moves under two player strategies, matchup preference alone and Frequency at 50%. That gives 3,200 battles per opponent per version. Draws stay in the denominator. No battle reached the 200-round cap. These results apply to automated parties without items. Human playtesting is still needed.

To repeat the current lineup measurement from this folder after generating the study, run `c++ -std=c++17 -O2 -DTEST -I../../.. master-duels.cpp -o /tmp/master-duels && node measure-masters.cjs /tmp/master-duels`. An optional second argument to the Node script selects a previous collector HTML snapshot.

Replace BuoyBud on Diver Jem with GlassGill, LilyStar on Diver Sia with Garnip, and Carillon on Diver Cam with skimray. Preserve the slot levels. Keep SugarGlass and Carillon on the Market and Trail captain rematches. A sighting never recruits a companion. Scout Fen shows SaplingSage in Rootheart in place of a duplicate MoonVeil. Campaign opponents retain only natural moves from their original sets and fall back to the species pool when none remain. All 128 species still appear across the reviewed teams.

## Mainland and dungeons

The guide filter includes battle openings and revisit lines for all 11 guides. Angler Kit supplies the permanent rod after victory. The other ten introduce GATHER, presses, growth, lure chains, deliveries, the Seed Bank, excavation and battle choices. Reuse their current defeat state instead of adding lesson flags. Avoid accidental duplicate rod grants. A failed grant must remain recoverable.

| Dungeon | Required route checks in order | Optional treasure guards | Optional hint battles |
|---|---|---|---|
| Sunken Works | Intake Kit, Pumpkeeper Sol, Keeper Mae | Fitter Ada, Mate Lin, Deckhand Ari, Keeper Len | Plumber Cal, Welder Jo |
| Rootheart | Scout Ivy, Warden Ash, Keeper Elm | Picker Moss, Ranger Gil, Forager Nel, Ranger Eda | Guide Rue, Guide Oak |
| Reliquary | Warden Paz, Guard Rae, Keeper Noa | Scribe Ren, Surveyor Bo, Carver Val, Curator Lux | Reader Ori, Seeker Uma |

Each dungeon retains six additional optional opponents. The study displays proposed gate names and victory checks. Before wiring the doors and chests, walk each floor to ensure every guardian is on the accessible side, preserve return routes and check exits from both sides. Optional rewards cannot block the story. Keep Cider Cellar and Echo Vault puzzle-led.

## Integration boundary

The study uses Trail, Shellstone, Huskfield, Dewcap, Market, Crystal and Grotto wins. The Reliquary is a prerequisite for Grotto, not a captain. The shipping [VM](../../../src/vm/ScriptVM.cpp) and the sibling compiler's `crates/core/src/trainers.rs` currently check bits 4–10, which count the Reliquary and omit Trail. The authored rematch guards use that same set. Align all three together before shipping. Test a save with the other six captains and the Orrery but no Trail victory. This is a predicate discrepancy, not evidence that the normal route lets a player bypass Trail.

Run `node build-collectors.cjs` and `node check-collectors.cjs` from this folder. The standalone HTML includes map tiles and portraits. If the local Orchard study exists, the generator also writes its copy. Regenerating the local expansion view uses the same master roster. Its surface pin for Scout Paz points to the Quartz Cut entrance. The individual profile uses the underground tile.
