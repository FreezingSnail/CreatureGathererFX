# CreatureGathererFX session reports

Earlier work is in the [cleanup report](docs/reports-archive/2026-12-20-cleanup.md).

## 2026-12-20 · flob.2 · Regional teams

Three Luna assignments overlapped the team audit, device checks and preview
research. Approximately five minutes for team preparation and focused checks,
then 166 seconds for the shared gate. Map scripts reach 97 independent teams.
The 164 occupied slots now use 64 species, up from 30. Expansion species
occupy 99 slots. Party sizes, levels, trainer numbers and completion flags
stay fixed. All seven captains keep their signature lead. Six now have more
than one authored move. Captain names in the CSV are editor labels.

| Opponent rows | Occupied slots | Expansion slots | Old total HP | New total HP |
| --- | ---: | ---: | ---: | ---: |
| Captains 24–30 | 7 | 0 | 770 | 770 |
| Routes 31–40 | 17 | 8 | 1,228 | 1,266 |
| Bay and Heartseed 41–69 | 40 | 28 | 2,655 | 2,776 |
| Orrery 70–84 | 23 | 19 | 2,788 | 2,645 |
| Postgame 85–118 | 74 | 42 | 11,044 | 10,773 |
| Bay 119–120 | 3 | 2 | 155 | 165 |

Combined starting HP drops from 18,640 to 18,395 (1.3%). The first two
dungeon regions gain HP while the Orrery and postgame lose some. This
estimates attrition only. Matchups and player choices affect actual duration.
Check the captain move variety and late difficulty in a playthrough.

The Ardens session suite opened real battles against Fitter Ada's level 5
Conelet and Oracle Fay's level 24 OrbitRelic, submitted an attack and checked
damage at Result. All 60 checks passed. The map contract suite passed 16/16.
Repeated make gen, compiled all 55 selected fixture builds, then ran make
final-gate and make suite-report. Run 20261220T232749Z-81672 passed all
53 selected suites including 39 audio checks with zero underruns or errors.
Shipping flash stayed at 29,316 bytes and static RAM at 1,845 bytes.

## 2026-12-20 · flob.1 · Duel comparison

About six minutes of host capture and comparison during the shared gate,
then about 20 seconds for the isolated AVR build and resource checks.
[Open the standalone replay](docs/planning/2026-12-20-duels/index.html).
The left side captures the current host BattleScene with packed cart pixels.
The right uses this [isolated patch](docs/planning/2026-12-20-duels/impact.patch).
Both use the opening player preset, deterministic RNG and attack slot zero.
The initial one-second wait is for preview playback. The 29 concealed updates
and 68 result updates stay identical. Only result ticks 2–5 differ in the
captured rounds. The harder hit disappears for two frames and moves one
pixel inward for two frames. The next choice screens match byte for byte.

Crystal Captain, Fitter Ada and Oracle Fay took 21, 9 and 21 damage.
The player took 2, 6 and 2 respectively in both runs. The blink alone costs
26 bytes of flash (29,342 total). Static RAM stays at 1,845 bytes. Ardens
duel stack headroom remains 499 bytes and worst measured frame time changes
from 8,416 to 8,424 microseconds. The isolated build passed test_stack
10/10 and test_duel_resources 28/28 with sound enabled.

The Crystal Captain at (140, 50) is part of map tile 279. The introduction
uses that tile and game glyphs for 36 frames over the foe panel during
the preview wait. It is a host composition only. The patch does not include
a captain card, a new NPC layer or audio changes. Neither study ships.
Keep the current effect until the blink can be judged at normal speed on
hardware and checked against an audible cue with combat music. The preview
is silent. The separate boss visibility concern in 35he still merits an
overworld check at all seven captains.
