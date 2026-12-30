# Offline duel balance

From the FX root, run with Node 20+ and Python 3 for CSV input.

```sh
node tools/balance/run.mjs --trials 64 --grid
node tools/balance/run.mjs --input authored --out build/studies/authored --level 8 --policy tier
node tools/balance/run.mjs --input ~/Downloads/candidate.csv --out build/studies/candidate --seed 123 --scope all
node --test tools/tests/balance-sweep_test.mjs
make sim-test
```

Open `build/studies/balance/index.html` locally. The default input is the
authored roster in creatures.json with evolution edges from that file and
growth.toml. HP growth above level 8 is halved, rounded up. The report names its input. To pin a study pass
`--input path/to/balance.csv` explicitly. The tool never writes to the game.

Select a creature by name, change moves or HP seed and apply. Compare with
the original using the Current chart first to isolate roster changes. Edits
persist across runs in the open page. Save candidate CSV before refreshing
to keep the edited roster. Reimporting it starts a new baseline. CSV columns
are book (unique positive number), name, final (true/false), seed (0–16),
defense and moves (slash-separated type names). The upper seed bound keeps
level 24 HP within one byte. Check evolution and learn rules separately
before adopting edits. Comparison JSON includes both rosters and pair counts.

The CLI writes a self-contained report and results.json under `--out`. The
optional `--grid` adds grid.csv for levels 8/12/16/24 across all policies
and charts. Reuse the same input, seed, trials and scope for paired studies.
Defaults are level 16 (1–24), 32 trials per pair (1–512), seed 42 (unsigned
32-bit), policy reader and scope final (including standalones). Scope all
compares every stage at the selected level. Changing the pool changes the
opponents and therefore the denominator.

The engine precomputes attack damage with the parity-tested
battle mock. Both alternatives reverse two edges of the current chart.
A reverses Water over Spirit and Earth over Fire. B reverses Water over
Fire and Earth over Spirit. Each type then beats two and loses to two.
Each pair uses its own seeded stream. Both sides play the same strategy.

The default timing is `ordered`. Both sides commit before resolution. Speed is
16 minus the species HP seed. Side A leads equal speeds on odd rounds and
side B on even rounds. A KO cancels the reply but preserves the revealed
pick. A switch uses the outgoing member's speed. A slow switch takes the hit
before the selected partner enters, even if the outgoing member faints.

For matched comparisons, pass `timing: 'stock'` (simultaneous, incoming takes
the hit) or `timing: 'fastWin'` (also cancel the reply on a faster move win)
in the options to `matchup`, `sweep`, `duel`, `campaignDuel` or the scenario
to `simulate`. The same field on a chart selects timing for a tournament.
The browser comparison in `mock/duel-bonus.html` restarts the selected seed.

- uniform samples every move equally.
- tier samples moves with the best defensive matchup multiplier.
- reader takes a 50% chance to counter the opponent's previous attack if
  available, otherwise uses tier. Neither side sees the current pick.

Score counts draws as half wins. Spread is the population standard deviation
of species scores in percentage points. Review extreme scores, individual
pairings, draw rate and rounds alongside spread. Run multiple seeds before
acting on small differences. This isolates species and chart effects in
full-health duels. It excludes switches, items, level progression and trainer
presets. For team behavior see `tools/battle-duel-spike.mjs`.

## Three-creature parties

Run from the FX root. The default is the authored roster.
Both modes select final forms and standalones.
Use an explicit input for comparisons. No game data is written.

```sh
node tools/balance/teams.mjs
node tools/balance/teams.mjs --cap 2 --out build/studies/teams-cap2
node tools/balance/teams.mjs --input authored --seed 101 --out build/studies/teams-authored
node --test tools/tests/team-engine_test.mjs tools/tests/team-tournament_test.mjs
```

Open `build/studies/teams/index.html`. The offline page includes a custom
matchup tester. Slot one leads and the remaining slots determine replacement
order. Select A or B in the ranking table to load any retested party. Reverse
parties without reversing policies to check whether a result depends on the
lineup. The page keeps the study table fixed when experimenting.

- `--input` accepts the same CSV as the solo runner, or `authored`. Every
  trio has three distinct book numbers. Opposing parties can overlap.
- `--level` defaults to 16 (1–24), `--seed` to 42 (unsigned 32-bit).
- `--screen` defaults to 36 (6–600) and `--holdout` to 240 (6–2400).
  Both are multiples of six. Candidates rotate through all six orders
  against a shared panel of randomly ordered parties. The validation panel
  uses different opponents. Small pools cycle opponents within each panel.
- `--keep` defaults to 500 (1–5000). The best screening scores and an equal
  random sample are independently scored against the validation panel.
  Screening ties use seeded random order. Leaders on validation are
  compared against one another in all 36 order pairings, up to 100 leaders.
- `--pairs` defaults to 3000 (1–100000). Each policy comparison uses that
  many random party pairs with both assignments of parties to policies.
  Counter vs uniform and counter vs best matchup disable voluntary switches.
  Switch vs stay uses counter on both sides. Repeatability reruns the same
  ordered matchup with fresh randomness, counting only two decisive outcomes.
  It measures consistency for that policy and order, not the percentage of
  outcomes attributable to skill.
- `--cap` defaults to 5 (1–5). Lower values randomly trim each creature's
  moves once using the seed and book number. This is a sensitivity test.
  Compare the same seed and vary it across runs before drawing conclusions.
  Trimming does not check evolution requirements.
- `--out` contains the page, `screen.csv` (every trio) and `teams.json`
  (settings, roster, chart, finalists, strategy and species summaries).

Scores count draws as half wins and exclude 200-round timeouts. The party
engine uses the mock's damage table, carries HP through swaps,
and resolves a KO on entry by returning to the outgoing member when alive.
The first living original slot replaces other KOs. The policy simulator
does not reproduce trainer scripts, consumables, progression or player
knowledge. Rank differences of a few points can easily be sampling noise.

Counter uses a 50% chance to counter the last revealed opposing attack if
possible and otherwise uses best matchup. The optional switch policy looks
for a revealed move that beats every active attack. It requires a reserve
with a counter that is not weak to that move, choosing the largest summed
matchup damage across the reserve's attacks. It cannot switch twice on the
same observation. This is one conservative heuristic, not optimal play.

## Campaign atlas

Run `make gen` after source changes to refresh the packed cart. From the game
repository root, generate the standalone map and the text report.

```sh
mkdir -p build/studies
node tools/balance/progression.mjs --html build/studies/progression.html
node tools/balance/progression.mjs > build/studies/progression.md
```

Open `build/studies/progression.html` locally. Select a chart point or trainer
to locate them. The map uses the authored tiles, script positions and test
journey. Non-captain gaps use regional arrival estimates. The study assumes
every fight is won and does not model combat outcomes. Regenerate after edits
to the map, trainers, encounter tables or journey fixtures.

The HTML opens with persistent collections. Profiles specify recruits and
training wins per region. The map tracks the highest-level member, while
the training table reports the lowest level in the strongest party and
the fraction of runs where the entire party exceeds the captain. The roster
view follows individual members through one seeded run. The original
direct-route comparisons remain available in the simulation dropdown
and the Markdown report. Run the model checks after generation with
`node --test tools/tests/collection-progression_test.mjs`.

### Wild XP experiments

Run `node tools/balance/progression.mjs --xp-study > build/studies/xp-study.md`
after cart generation. The report compares wild rewards with the current
captains and no trainer rewards. Each profile uses 2,000 runs starting at
seed index 100,000, separate from the 500 interactive atlas runs. The
target requires every captain party member to be one or two levels ahead.
The atlas chart and map show only the leading member.

The scaled firmware rule pays each surviving member separately. For foe
level F and member level L, start at 2 × F × (F + 8). Compute the gap as
L minus the lower of F and the current mainland maximum (5, 6, 8, 10, 12,
14, 16 in captain order). At gaps 4 and 5 divide by 2 and 4 respectively,
rounding down. At 6 or more pay zero. After Fossil, use F alone for the
gap. Limit each award to (L + 1)³ − L³ and cumulative XP to 24³.
A nonzero reward can advance at most one level. No game data is written.

## Campaign battle study

Use the current generated FX cart and headers. From the FX root run

```sh
mkdir -p build/studies
node tools/balance/campaign.mjs 5000 > build/studies/campaign.md
node --test tools/tests/{campaign-data,team-engine,collection-progression}_test.mjs
```

The study replays seven checkpoints with individual HP, survivor XP, learned
moves and evolutions. It uses the same route as the atlas (123 qualifying
steps, independent 10% encounter rolls). Each leg also has 5–10 extra
mainland battle **attempts** unless marked route only. Sample the ten slots
in the base encounter table with their original repetitions. Clamp the
occupied party's mean level, rounded down, to the local band. Dungeon
denotes the route's dungeon tables, not a measured difficulty rank.

- **Rest each fight** gives a starter and two distinct regional recruits
  before training. It isolates combat with free recovery. Route only,
  random attacks and solo starter vary one setup at a time, except random
  attacks also disables switching. Rotate six trains the lowest-XP three
  out of 3/4/4/5/5/6/6 available creatures, recruiting at the local offer
  minimum. Captains face the three highest-XP creatures, strongest first.
- **Gather** begins with one starter. Until the party fills, try once on
  the opening turn if a lure is available. Use the packed draw chance and
  grant on success even if the player loses. Afterward assume access to the
  current region's station, prefer an unseen member of the lure's triple
  and equip immediately. No travel cost, repeated draws or escape.
- **Carryover** starts each leg rested and keeps injuries until the
  specified rest interval or defeat. Rest every 3 restores after each
  third wild attempt including just before the captain if due. A failed
  battle includes draws, heals the party and pays no XP. Do not count
  return travel or retries. Sample the next leg regardless of captain
  outcome. Rates describe first attempts conditional on reaching each
  checkpoint, not the probability of completing a run without a loss.
- **Items** start empty. Each wild victory adds one Heal 16 and Heal 32
  up to 99 each. At 20 HP or less spend a turn on the largest fully useful
  available heal, before the enemy hit. This aggressive policy can spend
  multiple items in one fight. The one-item case limits use to one per
  battle. No shops. Fresh replays remove injuries and items at the captain.
- **Actions** use the existing reader policy (occasionally counter the
  previous attack, otherwise favor type advantage) and switch only with a
  revealed losing matchup and a safe counter. Opponents use the game's
  tier choice, packed kits, personas and read rates. Seeds restart at each
  encounter. The JS study exercises game rules with modeled player actions.
  It does not replay the whole device RNG stream or measure real players.
  Optional trainers, deliberate matchups, detours and biased lure tables
  are outside the route. The alternative lineups change no game data.

Percentages pool equal numbers of captain attempts per leg. Wild rates
pool encounters. “All +1/+2” requires all three members in that band.
The paired level experiment changes only HP, keeping the learned moves,
evolution stage, team order and initial random seed fixed.

## Three-creature captains

All seven mainland captains field a full team. The study compares the
shipped trios with a saved baseline of the earlier single opponents. Each
team uses two local partners followed by the original ace. A captain
can use a subset of the species' attacks. Every species keeps its usual
defensive types.

```sh
node tools/balance/trail-study.mjs
node tools/balance/captain-study.mjs > build/studies/captain-teams.md
node --test tools/tests/{captain-study,campaign-data,team-engine}_test.mjs
```

The first command writes `build/studies/trail-teams.md` and compares each
starter separately. The second evaluates both lineups on the same routes
and seeds. Read the [captain study](../../docs/reports-archive/2026-12-23-captain-trios.md)
for exact moves, levels and player win rates. Both policies recruit through
GATHER and attempt 5–10 extra wild battles per region. A rested party
recovers before every fight. The other policy rests after every third
wild attempt and uses at most one earned heal per battle. Both use the
checkpoint and travel assumptions above.

## Player parties and regional recruits

Use the same generated cart as the captain study. Run from the FX root.

```sh
mkdir -p build/studies
node tools/balance/player-parties.mjs 5000 50000
node tools/balance/regional-offers.mjs > build/studies/regional-offers.md
node tools/balance/regional-study.mjs > build/studies/regional.md
node --test tools/tests/{player-parties,regional-offers,regional-study,campaign-data,captain-study,team-engine}_test.mjs
```

The [party audit](../../docs/reports-archive/2026-12-23-player-parties.md)
tracks who actually reached each proposed trio in the first study.
The [regional study](../../docs/reports-archive/2026-12-23-regional-recruits.md)
tests one transfer at a time, then follows a party that changes at every
transition. Use the unchanged team to estimate the player's benefit and
the reordered team to separate the effect of changing the lead. The
level-matched replay isolates a matchup without giving the recruit a
free heal. Only the route comparisons charge the training time.

Candidates must be available from the previous region's station using
a lure obtainable in that same region. The study assumes the player
secures that lure, visits the station and equips the recruit. It excludes
time spent finding the lure or traveling back to the station. Extra wild
attempts, rest timing and automated choices follow the captain study.

## Testing regional balance suggestions

These offline studies use the [captain trios](../../docs/reports-archive/2026-12-23-captain-trios.md)
and the generated cart. Run from the FX root.

```sh
mkdir -p build/studies
node tools/balance/rotation-study.mjs > build/studies/rotation.md
node tools/balance/huskfield-study.mjs > build/studies/huskfield.md
node tools/balance/bell-study.mjs 5000 160000
node --test tools/tests/{rotation,huskfield,bell}-study_test.mjs
```

- **Rotation** compares keeping the original party with three ways of
  choosing a new recruit. The hint cases assume players act on the clue.
  The simulation cannot tell us whether they will understand it.
- **Huskfield** replays proposed lineups against identical pre-fight
  snapshots. Use `--screen` for the exploratory candidates. Check both
  wild training positions because switching the lead changes how much
  damage the other two party members take on the way to the captain.
- **Bell** writes `build/studies/bell.md`. Compare paired changes in wins
  against party frequency. The simulation fills the team from early
  offers, so appearing often in the final party can reflect availability.

See the [regional balance review](../../docs/reports-archive/2026-12-23-regional-balance.md)
for findings and the limits of these tests.

### Lure atlas

Run `node tools/balance/build-lure-atlas.mjs` from the FX root to rebuild
[the offline atlas](../../docs/lure-atlas.html) and [visit table](../../docs/lure-routes.md).
Use `--check` to detect stale output. Edit `lure-plan.mjs` for the proposed
station changes. The builder reads packed data and existing front portraits.
Run `node --test tools/tests/lure-plan_test.mjs` to check reachability and exclusivity.

### Planting removal study

Run from the FX root against the generated campaign data.

```sh
node tools/balance/plant-access.mjs
node tools/balance/plant-effort.mjs
node --test tools/tests/{plant-access,lure-plan}_test.mjs
```

The access study compares current and proposed station visits, excluding
finite rewards from repeatable supply. The historic plot rewards are fixed at revision `bb03c80`. The live
cart now uses Fine Water from Conelet. The effort study estimates wild encounters per replacement
lure family. See the [planting comparison](../../docs/reports-archive/2026-12-23-planting.md)
for fishing, save compatibility and build assumptions.
