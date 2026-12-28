# Open Bay walking profile

Downward scrolling spent most of the frame drawing terrain and overlays.
The worst frame had 394 µs to spare against the 19,230 µs budget. No
sample missed that deadline. Keep the existing renderer for now.

| Route from (76,76) | Median µs | p95 µs | Worst µs | Misses |
| --- | ---: | ---: | ---: | ---: |
| Stationary | 9504 | 9540 | 9616 | 0/64 |
| Held right to (80,76) | 9696 | 9748 | 9780 | 0/64 |
| Held down to (76,80) | 15756 | 18808 | 18836 | 0/64 |

Both moving traces crossed a chunk boundary and visited every scroll phase
four times. Downward motion drew five rows on 60 frames and four on the
other four. Rightward motion always drew four. The highest downward frame
times came at offsets 1 and 9, immediately after byte alignment.

The downward render block reached 17,348 µs, compared with 8,276 µs moving
right. Downward display transfer peaked at 1,412 µs, update at 100 µs and
foreground audio at 96 µs. The render measurement includes Blit, player,
terrain transfers and overlays. It cannot isolate Blit alone. Each component
ran as a separate pass. Interrupts can occur during any block.

## Reproduction

Use an isolated working copy of the December 28 playtest map with the
matching generated cart. This trace used the local development content at
FX commit 9343ba7, including pre-existing map edits. Verify the hashes
before comparing captures. The probe uses Ardens, the actual world loop,
test-only held input, sound on, and serial writes outside timed intervals.
These are emulator measurements for the sampled routes. They do not cover
physical hardware or every camera edge.

```sh
d=docs/planning/2026-12-28-walk-profile
git apply "$d/probe.patch"
make fxtest-headless AUDIO=1 FXTEST_MS=45000 \
  FXTEST_INOS=tst/fxdatatest/test_world_player.ino \
  AVR_FXTEST_CPP_FLAGS='-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X -DFX_READ_COUNTER -DCGFX_DUEL_BATTLE -DCGFX_WORLD_WALK_PROFILE' \
  >walk.log 2>&1
python3 "$d/summarize.py" walk.log
git apply -R "$d/probe.patch"
```

The recorded samples can be analyzed directly with
`python3 "$d/summarize.py" "$d/serial.txt"`.

| File | SHA-256 |
| --- | --- |
| Profile ELF | `5bcca7088aaffe28d1dd94d7923cc3b2be3a5c33dc2ac24f7ba0f73de7e2ec25` |
| dist/fxdata.bin | `253474066196279fbe5916e442c47a0ff24697b13647cad45b92d25ec85a9baa` |
