# CreatureGathererFX session reports

Earlier work is in the [flash and campaign report](docs/reports-archive/2026-12-20-reserve.md).

## 2026-12-20 · 4gvk · Sound-enabled gameplay profile

The [profile and reproduction notes](tst/ardens/README.md) cover the
unmodified shipping image at 6639f03. About five minutes of local
orchestration and probe development, no worker edits. Two runs of roughly
one minute wall time each produced identical results on all 24 laps.

`bash tst/ardens/soak.sh` ran for 649.001 simulated seconds. There were
43 battles, 24 saves, four reloads, zero underruns and zero decoder
errors. Longest active gap was three ticks. The test rejected an altered
HEX before launch. Initial fixed-duration movement overshot turns, so the
driver now releases direction buttons on tile changes. A piped RAM report
hit SIGPIPE when head exited. The complete `make ram-report` succeeded
with 29,342 flash and 1,846 static RAM. No game code or FX assets changed.

`make test-contracts` passed. Human play and physical hardware remain
open under ccss.1 and ccss.2.

`make final-gate` passed in 156 seconds, run 20261221T023920Z-68381.
`make suite-report` confirmed 53/53 selected device suites. Host, world
and VM checks passed 62,538, 346 and 1,542 respectively.
