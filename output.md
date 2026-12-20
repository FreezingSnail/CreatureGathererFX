# CreatureGathererFX session reports

Earlier work is in the [regional trainer and duel report](docs/reports-archive/2026-12-20-duels.md).

## 2026-12-20 · tgf1.1 and tgf1.2 · Offshore expeditions

Three Luna audits ran concurrently. Island inventory and reward planning
took about three minutes. Two follow-ups drafted tests during implementation.
I corrected landing positions to use the script destinations and isolated
the save test from the existing interrupted-checkpoint cases. Implementation
and host checks took about three minutes before the 166-second batch gate.

The [island guide](docs/postgame-islands.md) lists the six optional goals.
Each main chest now gives a different station-compatible lure. The eight
island and two tunnel chests retain their saved row numbers. The new checks
exercise the actual inventory grant, checkpoint reload and repeat claim at
all ten. Generated collision checks reach both island chains, all 34 offshore,
bridge and tunnel opponents, chests and return pads. VM checks cover eight
tunnel warps alongside the existing ferry and bridge locks and returns.

Open Bay contracts passed 17/17. make test, make testvm, make final-gate
and make suite-report passed. Run 20261220T233730Z-22766 reports 54,218
general, 346 world and 1,497 VM assertions, 53/53 selected device suites
and 39 audio checks with no underruns or errors. Flash remains 29,316 bytes
and static RAM 1,845 bytes. No physical hardware playthrough was performed.

## 2026-12-20 · dijq.1 · Station study

About four minutes overlapping the island gate, including a Luna review
of the state machine and rendering. The [comparison and observation
guide](docs/planning/2026-12-20-gathering/README.md) covers the current
flow, explicit step feedback and instant selection. A Node canvas stub
exercised the browser model across all three versions and four scenarios,
including refusal, withdrawal and retry. The device gate passed 140 station
and 24 station view assertions on the existing game. The study is silent
and uses simplified controls. No new player observations were collected.
Keep dijq.1 open and leave the firmware decision for dijq.2.
