# Campaign difficulty after scaled XP

**Subsequent design decision.** Every captain will have three creatures. The comparisons below describe the single-creature baseline and the initial experiments. Section 7 of the game design spec supersedes the team-size recommendations.

**Keep the XP curve for the next playtest. Test party formation before Trail and stronger late captain lineups separately.** All seven captains field one creature. The first captain is the main obstacle for a player building a party from scratch. Later battles give a rested trio very little reason to train.

## What the simulations show

- The shortest fixture path offers eight eligible steps before Trail, or 0.8 expected battles. With one draw attempt per fight and no extra training, 9.04% of runs filled all three slots by Trail and 38.64% won there. Adding 5–10 attempts per region raised those figures to 99.04% and 77.60% with rest after each fight. Giving players two recruits before training raised Trail wins to 89.14%. Test whether a new player can find, recruit and equip reserves before changing Trail.
- At matching levels the rested lead alone won 60.17% of captain encounters. The same lead with two reserves won 97.24%. Adding two levels raised those to 63.16% and 97.67%. This isolates HP. Leveling can also unlock moves and evolutions. Only 54.73% of rested trio checkpoints put every member one or two levels ahead, compared with 95% in the earlier assumed-win model. Real simulated knockouts and a fixed attempt budget change that projection.
- Switching changed the result of just 0.67% of rested captain fights. When the policy switched, it preserved 26.25 percentage points of total party HP on average versus a no-switch replay. With rests every three attempts and no items, switching cut wild defeats from 6.16 to 5.19 per run. Training six on the same budget left the weakest of the three strongest at 19.10 instead of 21.11 for a rested fixed trio.
- With gathering, a rest every third fight and aggressive item use, the first and last captain win rates were 64.58% and 93.58%. That policy used about 110 items per run. Limiting use to one per battle cut use to 36, with win rates of 59.90% and 94.40%. Check actual item use and rest access during playtests.
- Adding one local opponent before the final ace reduced wins to 95.26% rested and 77.10% with gathering, injuries and items. Two reduced them to 79.88% and 56.00%. Start by testing one hand-picked partner and a known rest opportunity. Market and Crystal still exceeded 90% even with two random partners in the rested scenario. Screen specific teams there. Keep Trail solo.

## Scope

These are conditional first attempts across 5,000 seeds per case. A failed checkpoint does not end a run. The player policies, extra attempts, station access, and rest intervals are assumptions. The experiment does not measure completion time or player behavior. The carry and rested lineup cases also differ in recruitment and item use. See [the study protocol](../../tools/balance/README.md#campaign-battle-study) for reproduction and limitations.

5000 seeded runs per case. Seven first attempts per run. See tools/balance/README.md for assumptions. All rates include draws as failures. The final Grotto captain is the Fossil checkpoint.

## First-attempt captain wins

| Scenario | Trail | Shellstone | Huskfield | Dewcap | Market | Crystal | Grotto | All | Fresh, no items |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Rest each fight | 89.14% | 94.66% | 100.00% | 97.28% | 99.98% | 100.00% | 100.00% | 97.29% | 97.29% |
| Route only | 82.92% | 99.44% | 100.00% | 95.66% | 95.56% | 100.00% | 100.00% | 96.23% | 96.23% |
| Gather to three | 77.60% | 97.76% | 100.00% | 99.18% | 99.98% | 100.00% | 100.00% | 96.36% | 96.36% |
| Gather + route only | 38.64% | 69.66% | 95.62% | 92.38% | 91.40% | 99.58% | 99.52% | 83.83% | 83.83% |
| Gather + rest every 3 + items | 64.58% | 96.68% | 92.18% | 90.44% | 98.26% | 98.34% | 93.58% | 90.58% | 96.37% |
| Gather + rest every 3 + one item | 59.90% | 95.56% | 90.98% | 90.38% | 98.32% | 98.16% | 94.40% | 89.67% | 96.21% |
| Solo starter | 33.70% | 34.32% | 65.96% | 65.10% | 71.60% | 96.42% | 89.36% | 65.21% | 65.21% |
| Random attacks | 86.24% | 83.92% | 99.96% | 83.92% | 93.48% | 99.72% | 92.46% | 91.39% | 91.39% |
| Rotate six | 89.12% | 94.80% | 100.00% | 94.86% | 99.52% | 99.96% | 99.96% | 96.89% | 96.89% |
| Rest every 3 | 70.54% | 89.30% | 93.80% | 79.74% | 95.94% | 98.44% | 93.94% | 88.81% | 97.15% |
| Rest every 3, no switch | 68.10% | 87.22% | 91.20% | 76.64% | 93.78% | 98.20% | 93.52% | 86.95% | 97.08% |
| Rest every 3 + items | 79.62% | 92.34% | 95.74% | 85.10% | 97.22% | 99.12% | 95.16% | 92.04% | 97.29% |
| Rest each leg | 54.90% | 72.38% | 83.08% | 63.38% | 77.36% | 85.74% | 81.96% | 74.11% | 97.01% |
| Rest each leg + items | 57.64% | 82.10% | 85.92% | 66.26% | 83.94% | 91.14% | 83.16% | 78.59% | 97.08% |

## Training and recovery

Wild attempts include losses. HP is the fraction of total party HP left before growth on wins. KO indicates at least one new faint on a win. Wipes count failed wild battles, including draws. Affected is the fraction of legs with at least one wipe. Items includes captain fights.

| Scenario | Attempts | Mainland wins | Dungeon wins | HP | KO | Wipes/run | Affected | Items/run | Trio by Trail | All +1/+2 | Final strongest / weakest |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Rest each fight | 324138 | 98.65% | 95.17% | 76.47% | 36.08% | 1.09 | 10.57% | 0.00 | 100.00% | 54.73% | 21.60 / 21.11 |
| Route only | 61522 | 95.53% | 88.52% | 72.30% | 45.83% | 0.98 | 11.22% | 0.00 | 100.00% | 0.00% | 13.40 / 9.20 |
| Gather to three | 324138 | 96.22% | 96.35% | 75.51% | 38.18% | 2.44 | 20.69% | 0.00 | 99.04% | 47.41% | 21.62 / 21.10 |
| Gather + route only | 61522 | 78.09% | 78.52% | 68.31% | 50.46% | 2.67 | 28.03% | 0.00 | 9.04% | 0.00% | 11.45 / 7.56 |
| Gather + rest every 3 + items | 324138 | 92.56% | 91.35% | 66.82% | 28.54% | 4.90 | 42.63% | 109.79 | 99.04% | 33.49% | 21.51 / 20.43 |
| Gather + rest every 3 + one item | 324138 | 92.13% | 91.00% | 65.32% | 32.23% | 5.17 | 44.35% | 35.57 | 99.04% | 25.18% | 21.50 / 20.05 |
| Solo starter | 324138 | 53.48% | 47.32% | 69.57% | 0.00% | 30.53 | 93.07% | 0.00 | 0.00% | 0.00% | 21.04 / 21.04 |
| Random attacks | 324138 | 91.95% | 84.51% | 65.01% | 58.51% | 5.67 | 40.33% | 0.00 | 100.00% | 11.09% | 21.51 / 19.67 |
| Rotate six | 324138 | 96.52% | 91.88% | 74.80% | 43.34% | 2.54 | 21.58% | 0.00 | 100.00% | 24.75% | 19.30 / 19.10 |
| Rest every 3 | 324138 | 92.46% | 87.52% | 64.34% | 36.49% | 5.19 | 47.10% | 0.00 | 100.00% | 20.13% | 21.46 / 19.60 |
| Rest every 3, no switch | 324138 | 90.99% | 85.85% | 61.79% | 43.50% | 6.16 | 53.52% | 0.00 | 100.00% | 6.44% | 21.42 / 18.53 |
| Rest every 3 + items | 324138 | 94.99% | 90.50% | 67.88% | 26.76% | 3.52 | 33.61% | 111.38 | 100.00% | 40.59% | 21.50 / 20.53 |
| Rest each leg | 324138 | 83.64% | 82.62% | 55.30% | 34.84% | 10.67 | 86.10% | 0.00 | 100.00% | 3.67% | 21.18 / 16.90 |
| Rest each leg + items | 324138 | 88.03% | 85.87% | 56.12% | 26.21% | 7.89 | 69.29% | 110.43 | 100.00% | 11.04% | 21.27 / 17.97 |

## Level advantage with the same species and moves

Rest each fight scenario. Set every player level to the captain level plus each offset. Refill HP and reuse encounter seeds. Solo uses the same lead as the trio. Evolution and kit changes are held fixed.

| Captain | Solo even | +1 | +2 | +3 | Trio even | +1 | +2 | +3 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Trail | 25.42% | 26.10% | 26.14% | 26.22% | 88.80% | 90.20% | 90.40% | 90.42% |
| Shellstone | 62.90% | 62.90% | 63.12% | 63.12% | 94.60% | 94.60% | 96.00% | 96.00% |
| Huskfield | 64.08% | 64.08% | 68.18% | 68.18% | 100.00% | 100.00% | 100.00% | 100.00% |
| Dewcap | 48.82% | 50.76% | 50.76% | 51.52% | 97.28% | 97.28% | 97.28% | 97.28% |
| Market | 81.34% | 81.34% | 81.36% | 81.36% | 99.98% | 99.98% | 99.98% | 100.00% |
| Crystal | 77.72% | 77.72% | 77.72% | 77.84% | 100.00% | 100.00% | 100.00% | 100.00% |
| Grotto | 60.88% | 74.84% | 74.84% | 74.84% | 100.00% | 100.00% | 100.00% | 100.00% |
| All | 60.17% | 62.53% | 63.16% | 63.30% | 97.24% | 97.44% | 97.67% | 97.67% |

## Captain team size experiment

Rest each fight, actual player levels. Sample distinct local wild species at the captain level before the authored ace, keeping the trainer AI. These are experimental lineups.
Carry uses Gather + rest every 3 + items. Replay each lineup with the same pre-fight HP and bag.

| Captain | Rested | +1 foe | +2 foes | Carry | +1 foe | +2 foes |
| --- | --- | --- | --- | --- | --- | --- |
| Trail | 89.14% | 67.56% | 38.66% | 64.58% | 47.94% | 25.88% |
| Shellstone | 94.66% | 86.12% | 73.80% | 96.68% | 89.28% | 79.94% |
| Huskfield | 100.00% | 92.86% | 78.16% | 92.18% | 79.70% | 62.68% |
| Dewcap | 97.28% | 83.44% | 64.72% | 90.44% | 74.48% | 54.94% |
| Market | 99.98% | 97.98% | 91.70% | 98.26% | 92.46% | 82.98% |
| Crystal | 100.00% | 99.16% | 94.36% | 98.34% | 90.58% | 78.58% |
| Grotto | 100.00% | 95.26% | 79.88% | 93.58% | 77.10% | 56.00% |

## Paired switch replay

Rest each fight scenario. Replay the same encounter without voluntary switches, keeping the same initial random seed. Changed includes any win, loss or draw change. Net wins subtract wins without switching.

| Foe | Attempts | Switched | Changed | Net wins | Win rate change (pp) | Party HP change on switch fights (pp) |
| --- | --- | --- | --- | --- | --- | --- |
| Wild | 324138 | 13.23% | 0.23% | -45 | -0.01 | 16.87 |
| Captain | 35000 | 20.45% | 0.67% | 31 | 0.09 | 26.25 |
