# Captain rematch balance research

Measured with the existing JS battle simulator against the resolved packed
catalog rows (no production-data substitution): 300 paired seeds,
offset 424200, rested strongest-3 postgame snapshots, reader+swap
primary policy (persona from the packed row; no-swap/uniform sensitivity
rows per rematch in the source data). Uncertainty is Wilson 95% on the
paired seeds. Strongest-3 XP-selected parties + reader policy are
optimistic versus casual play.

Trio notation is `species@level[moves]` using roster species IDs from the
packed rows. "Original" is the postgame party versus the captain's first
battle; "rematch" is the same party/seeds/policy versus the rematch team.

| Captain | Original team (persona) | Rematch row | Rematch team (persona) | Win% original → rematch (Wilson 95%) | Rematch mean remaining HP% / survivors / switches |
| --- | --- | --- | --- | --- | --- |
| Trail | 10@4[3] 9@6[0] 31@8[0,2] (reader) | 103 | 124@24[1,2,3] 116@24[0,1,2] 31@24[0,2,3] (reader) | 100 → 83.3 (78.7–87.1) | 25.5 / 1.23 / 0.28 |
| Shellstone | 43@8[0,2] 41@10[2] 8@10[1,3] (random) | 102 | 5@18[2,3] 8@18[1,3,4] 41@17[1,2] (random) | 91.7 → 54.7 (49–60.2) | 14.8 / 0.77 / 0.25 |
| Huskfield | 14@10[2] 12@12[2] 4@12[2,3] (random) | 100 | 34@24[2,3,4] 61@24[0,1,2,4] 85@24[1,2,3] (random) | 59.3 → 55 (49.3–60.5) | 14.1 / 0.68 / 0.23 |
| Dewcap | 13@12[1,3] 6@14[1] 29@14[0,1] (random) | 98 | 45@23[0,1] 29@24[0,1,4] 60@24[1,2,4] (random) | 97.3 → 77.7 (72.6–82) | 27.7 / 1.27 / 0.22 |
| Market | 54@12[2,4] 53@14[4] 24@16[0,1,3] (random) | 101 | 67@22[2,3,4] 65@22[0,4] 24@22[0,1,3] (random) | 96.7 → 68.3 (62.9–73.3) | 26.7 / 1.14 / 0.19 |
| Crystal | 50@16[4] 48@18[3] 30@18[0,2,3] (random) | 97 | 50@24[2,3,4] 49@24[1,2,3] 30@24[0,2,3,4] (random) | 80 → 39.3 (34–45) | 9.8 / 0.56 / 0.24 |
| Grotto | 58@16[0,2] 62@18[4] 5@20[2,3] (random) | 99 | 100@17[0,2,4] 62@18[0,4] 5@18[1,2,3] (random) | 84 → 23.7 (19.2–28.8) | 6.3 / 0.29 / 0.16 |

Every rematch is harder than the original under the same seeds and policy.
Sensitivity rows (no-swap and uniform-random opponents) and three captured
winning counter-parties per captain are recorded per captain in the source
data below; the strongest-3/reader setup is optimistic versus casual play,
and the huskfield point-estimate margin is small (its Wilson intervals
overlap the original's).

## Captured winning counters (locally obtainable parties, examples)

### Trail (rematch row 103)

- Original: 10@4[3] 9@6[0] 31@8[0,2] (reader); rematch: 124@24[1,2,3] 116@24[0,1,2] 31@24[0,2,3] (reader).
- Win vs rematch, remaining HP 40.8%, 2 survivors: 9@22, 8@22, 5@21
- Win vs rematch, remaining HP 48.1%, 2 survivors: 9@22, 14@21, 2@21
- Win vs rematch, remaining HP 46.0%, 2 survivors: 8@22, 5@22, 2@21
### Shellstone (rematch row 102)

- Original: 43@8[0,2] 41@10[2] 8@10[1,3] (random); rematch: 5@18[2,3] 8@18[1,3,4] 41@17[1,2] (random).
- Win vs rematch, remaining HP 37.8%, 2 survivors: 8@22, 5@22, 2@21
- Win vs rematch, remaining HP 31.4%, 1 survivors: 2@21, 13@21, 8@21
- Win vs rematch, remaining HP 21.3%, 1 survivors: 13@22, 8@22, 2@21
### Huskfield (rematch row 100)

- Original: 14@10[2] 12@12[2] 4@12[2,3] (random); rematch: 34@24[2,3,4] 61@24[0,1,2,4] 85@24[1,2,3] (random).
- Win vs rematch, remaining HP 19.5%, 1 survivors: 5@22, 9@22, 8@21
- Win vs rematch, remaining HP 60.7%, 2 survivors: 8@22, 5@22, 2@21
- Win vs rematch, remaining HP 28.4%, 1 survivors: 2@21, 13@21, 8@21
### Dewcap (rematch row 98)

- Original: 13@12[1,3] 6@14[1] 29@14[0,1] (random); rematch: 45@23[0,1] 29@24[0,1,4] 60@24[1,2,4] (random).
- Win vs rematch, remaining HP 8.4%, 1 survivors: 9@22, 14@21, 2@21
- Win vs rematch, remaining HP 17.1%, 1 survivors: 8@22, 5@22, 2@21
- Win vs rematch, remaining HP 16.5%, 1 survivors: 2@21, 13@21, 8@21
### Market (rematch row 101)

- Original: 54@12[2,4] 53@14[4] 24@16[0,1,3] (random); rematch: 67@22[2,3,4] 65@22[0,4] 24@22[0,1,3] (random).
- Win vs rematch, remaining HP 59.8%, 2 survivors: 9@22, 8@22, 5@21
- Win vs rematch, remaining HP 11.4%, 1 survivors: 5@22, 9@22, 8@21
- Win vs rematch, remaining HP 27.5%, 2 survivors: 9@22, 14@21, 2@21
### Crystal (rematch row 97)

- Original: 50@16[4] 48@18[3] 30@18[0,2,3] (random); rematch: 50@24[2,3,4] 49@24[1,2,3] 30@24[0,2,3,4] (random).
- Win vs rematch, remaining HP 0.6%, 1 survivors: 9@22, 14@21, 2@21
- Win vs rematch, remaining HP 23.5%, 1 survivors: 8@22, 5@22, 2@21
- Win vs rematch, remaining HP 23.5%, 1 survivors: 2@22, 9@22, 8@21
### Grotto (rematch row 99)

- Original: 58@16[0,2] 62@18[4] 5@20[2,3] (random); rematch: 100@17[0,2,4] 62@18[0,4] 5@18[1,2,3] (random).
- Win vs rematch, remaining HP 59.8%, 2 survivors: 8@22, 5@22, 2@21
- Win vs rematch, remaining HP 2.4%, 1 survivors: 9@22, 5@22, 8@21
- Win vs rematch, remaining HP 26.2%, 1 survivors: 13@22, 8@22, 2@21

## Availability and source

Raw per-captain results (all sensitivity rows, availability notes and
counters) are in `build/studies/trainer-biug/10/results.json` (study
evidence, not shipped). Representative teams/rows above were verified
against the current packed catalog rows 97..103 and the captain initial
rows during the biug.11 gate (see `build/studies/trainer-biug/11/REPORT.md`).
