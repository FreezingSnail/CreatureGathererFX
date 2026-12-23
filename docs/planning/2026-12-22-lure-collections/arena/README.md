# Pacing arena

Open index.html directly in a browser. Everything needed to play is embedded.
The browser has no connection to the firmware, saves or authored data.
Use Start fight to apply roster and team changes. Curve buttons reset the
loaded match with the same lead and seed. Use Rematch to repeat it. The
results table holds completed trials in memory and exports ratings as JSON.

For a first comparison, leave the default matchup at level 16 with device
timing. Play each curve without skipping, rate its length, then set both
levels to 31 and repeat in reverse curve order. Test lone encounters as well.
A simulation can measure rounds but cannot tell us whether they feel fun.

Run `node build.mjs` from this directory to rebuild the page and pacing.csv.
Only JavaScript is required. The builder embeds the existing team simulator
helpers, the five-type mock damage table, the gallery art and two rosters.
The Game option uses the authored 64 default kits. Round 2 uses the proposed
128 species. Creature choices and attack sets can differ between rosters.

The CSV samples 1,000 party pairs per cell with a deterministic stream
starting at 42, using the same teams and seeds at each level and HP curve.
There are two rosters, three foe sizes, six levels and three HP settings.
All 12,000 current-HP 3v3 runs are checked against the existing engine.
Mean and P90 use rounds. Changed counts a different final outcome against
current HP for that exact sample. It does not indicate which version is
better. Duration estimates use 29 + 68 frames per round at 52 fps.

The study uses full-health final forms at equal levels regardless of when a
form can be obtained. It isolates party size and growth. It does not model
world encounter weights, scripted teams, gathering, healing or time spent in
menus. The player in the estimates uses the team simulator's counter policy.
A human in the arena can choose any available attack or living reserve.

## Damage after winning a clash

The chip selector restarts with the loaded teams and seed. Current uses base
4, Light uses 2, Guard removes chip only if the winning attack also hits a
weakness, and Clean removes all chip. Ties and switch damage are unchanged.
The warning uses all available moves, never the opponent's hidden choice.

Running node build.mjs also writes endurance.csv. At each level and chip
setting, 363 one-sided draft matchups run with 32 seeds each. Median HP and
lowPct (at most 25% HP) cover wins by the favored side only. tradeLowPct
uses winners from 3,000 sampled duels where both have a strong move.
Mean rounds and lead sweeps use 3,000 separate 3v3 fights. All use current
growth, equal levels and Counter on both sides. The same samples repeat
across rules. Type coverage alone does not guarantee winning a clash.

## Level 24 decision study

Open **research.html** for the interactive report, or **index.html** for the
manual arena. Use the Lv 24 Draft and Trial buttons to compare the same party,
opponents and seed. These presets set both levels to 24, half growth after 8
and base 2 chip. The arena still allows higher levels for comparisons.
The game roster is a separate input. The presets switch to the 128-book draft.

To rebuild from the planning workspace, use Node 20+ and the existing roster
loader's Python 3 CSV support. Run these from this directory in order.

```sh
node research.mjs
node build.mjs
node check-research.cjs
```

The analysis prefers ../round2/roster.csv and the parent gallery. In a clean
checkout it uses draft.csv and the artwork embedded in index.html. The UI check uses the sibling Tools checkout's
jsdom dependency. Generated pages work offline without any of these sources.

### Method

- Use the same resolver as the arena, checking 300 baseline matches against
  the team engine before the study. Reject timeouts. Every random sample is
  seeded. All groups use final forms and standalones with full HP. A score is
  wins plus half draws per 100 trials. No estimate models the campaign.
- settings.csv holds paired level, growth and chip comparisons. A level is
  an endpoint, not a simulated XP journey. edge3 compares the same teams
  at equal levels and with the opponent three levels lower. survival.csv
  covers the two level 24 rosters with 16 seeds per ordered matchup.
- viability.csv screens all 78 candidates with 48 duels per other final form
  and 1,800 teams per strategy. Each candidate occupies all three slots
  equally often. An opponent can have the same creature. Party members are
  distinct. sweep is the candidate's own sweep rate in its 600 lead starts.
- parties.csv uses all 76,076 unordered trios for a preliminary ranking by
  mean duel score and best coverage. For the top 12 by each measure, try
  all six orders on 300 opponents, then retest the best orders on 3,000
  other teams. stress.csv repeats a separate shortlist search per roster
  and policy. answers.csv selects disjoint counters from 1,500 candidate
  draws and tests on 3,000 new seeds. Repeated seeds do not represent
  independent players. Forecast is deterministic against Forecast.
- proposals.csv records single move edits or seed shifts up to two. The
  exploratory screen targeted a worst score near 49 or 51 under both
  strategies, retaining distinct defense and move combinations. A second
  search on six exploratory outliers included mixed play and targeted 50.
  Gap columns measure the largest absolute deviation from the stated goal
  in training. They are selection aids. Use validation.csv for held-out
  results. Mixed cycles equally through the four policy pairings. All
  proposals are tested together. Neither move learning nor evolution
  legality is enforced by this candidate search.
- decisions.csv compares paired policies. Forecast maximizes mean damage
  dealt minus damage taken against all potential replies, assuming equal
  probabilities. Early also tries a switch out of a negative expected trade
  when a reserve has over 9 HP and improves the trade by more than 6.
  No policy sees the opponent's next action. Movement of a point or two
  can be noise, particularly across 78 simultaneous comparisons.
