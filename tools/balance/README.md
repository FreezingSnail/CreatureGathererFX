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
