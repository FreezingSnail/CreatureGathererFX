# Offline duel balance

From the FX root, run with Node 20+ and Python 3 for CSV input.

```sh
node tools/balance/run.mjs --trials 64 --grid
node tools/balance/run.mjs --input authored --out build/studies/authored --level 8 --policy tier
node tools/balance/run.mjs --input ~/Downloads/candidate.csv --out build/studies/candidate --seed 123 --scope all
node --test tools/tests/balance-sweep_test.mjs
make sim-test
```

Open `build/studies/balance/index.html` locally. The default input is
`docs/planning/2026-12-22-lure-collections/balance.csv` when present. Otherwise
it uses authored defaults from creatures.json with evolution edges from that
file and growth.toml. The report names its input. To pin a study pass
`--input path/to/balance.csv` explicitly. The tool never writes to the game.

Select a creature by name, change moves or HP seed and apply. Compare with
the original using the Current chart first to isolate roster changes. Edits
persist across runs in the open page. Save candidate CSV before refreshing
to keep the edited roster. Reimporting it starts a new baseline. CSV columns
are book (unique positive number), name, final (true/false), seed (0–16),
defense and moves (slash-separated type names). The upper seed bound keeps
level 31 HP within one byte. Check evolution and learn rules separately
before adopting edits. Comparison JSON includes both rosters and pair counts.

The CLI writes a self-contained report and results.json under `--out`. The
optional `--grid` adds grid.csv for levels 8/16/24/31 across all policies
and charts. Reuse the same input, seed, trials and scope for paired studies.
Defaults are level 16 (1–31), 32 trials per pair (1–512), seed 42 (unsigned
32-bit), policy reader and scope final (including standalones). Scope all
compares every stage at the selected level. Changing the pool changes the
opponents and therefore the denominator.

The engine precomputes simultaneous attack damage with the parity-tested
battle mock. Both alternatives reverse two edges of the current chart.
A reverses Water over Spirit and Earth over Fire. B reverses Water over
Fire and Earth over Spirit. Each type then beats two and loses to two.
Each pair uses its own seeded stream. Both sides play the same strategy.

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

Run from the FX root. The default is the round 2 planning CSV if present,
otherwise the authored roster. Both modes select final forms and standalones.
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
- `--level` defaults to 16 (1–31), `--seed` to 42 (unsigned 32-bit).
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
engine uses the mock's simultaneous damage table, carries HP through swaps,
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
