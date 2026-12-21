# CreatureGathererFX session reports

Earlier work is in the [regional music report](docs/reports-archive/2026-12-20-music.md).

## 2026-12-20 · pqpd · Flash reserve

Three Luna investigations ran alongside the baseline and inspection.
About three minutes of orchestrator work covered measurement and the
renderer change. Fixed battle and menu layouts now draw with byte
coordinates. The signed, clipped rectangle API still handles variable
positions. Both paths share one page writer. The host reference covers
8,320 additional combinations of starting row, height, width and color.

`make ram` measured 29,520 bytes at ace5459 and 29,342 after the change.
That recovers 178 bytes, leaving 354 of 29,696 free. Static RAM stayed at
1,846 bytes. `make fxtest-headless AUDIO=1 FXTEST_INOS=tst/fxdatatest/test_stack.ino`
passed 10 checks. The painted stack margins match the baseline at 361
bytes overall and 317 on the station path.

## 2026-12-20 · ccss.1 · Campaign route

About three minutes of route design and focused checks, plus one minute
for the [observer sheet](docs/campaign-playtest.md). After the existing
save, reload and defeat recovery the journey walks the western chain
from Cliff Walk and the eastern chain from Orchard Hills. Each crossing
checks its destination. The route controls encounter rolls and supplies
captain wins. Observed playtime and difficulty remain open.

`make fxtest-headless FXTEST_INOS=tst/fxdatatest/test_fossil_journey.ino`
outgrew the 12-second serial window. The same sketch passed 28 checks
with `make fxtest-run FXTEST_INOS=tst/fxdatatest/test_fossil_journey.ino FXTEST_MS=24000`.
Only this suite now gets 24 seconds by default. It has 662 bytes of
flash left. The shared `make fxtest-compile-all` took 75 seconds and
compiled all 55 sketches.

### Shared validation

`make final-gate` passed in 155 seconds, run 20261221T022704Z-17296.
`make suite-report` confirmed 53/53 selected device suites.
Host, world and VM passed 62,538, 346 and 1,542 checks respectively.
The standard audio pass had 347 successes. The first 100 services
reported 107 ticks, a maximum service gap of 2 and zero underruns or errors.

Arduino CLI 1.2.0, AVR-GCC 7.3.0, sound on. SHA-256 for this build:

- `build/CreatureGathererFX.ino.hex` is `bbb455ac843072a7d7e5a8da54304fe73e846a1ff99f416de71f9d29f758e82e`.
- `dist/fxdata.bin` is `b26eeb532d811934caf1f5740582d7aa24bfa568e3d6c4ad841d89eab3b5305a`.

Use `make run` for the current build. A local legacy HEX in `dist/`
differs from the gate output and was left untouched.

`make audio-smoke AUDIO_SOAK=1` passed 381 checks in 54 seconds of wall
time. All seven loops reported zero underruns. Sustained interactive
profiling and physical listening are still open.
