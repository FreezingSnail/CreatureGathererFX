# Sound and save profile for Open Bay at 6639f03

This opt-in test runs the shipping HEX in Ardens. It drives the controller
pins, uses the real encounter rolls and combat engine and reads CPU and SPI
activity from the emulator. It keeps a private copy of FX in memory.
It never writes to the input cart, player saves or the Ardens checkout.

## Reproduce

From the game root, use the Arduino and FX tools described in the
[project README](../../README.md). Set `ARDENS_SOURCE` to an Ardens checkout
with a CMake Unix Makefiles build in `build/` including the debugger library
and `integration_tests`. The local launcher expects paths without spaces.

```sh
make full
ARDENS_SOURCE="$HOME/code/arduboy/Ardens" bash tst/ardens/soak.sh
```

The launcher checks SHA-256 for all three inputs before compiling. The
probe addresses depend on this exact AVR link. When porting to a new image,
inspect `avr-objdump -Cd build/CreatureGathererFX.ino.elf`, the SRAM symbols
in `avr-nm -SC` and the music ranges in `src/fxdata.h`. Recheck both CPU
dispatch loops and the flash model when changing Ardens versions. Update
hashes only after reviewing those sites. The ordinary audio smoke test
continues to cover development builds independently.

## Observed run on 2026-12-20

The player takes the guide's gift, chooses the first starter, saves at the
box and walks west. The driver presses A in every duel. Defeat sends the
player back to Starter Town. Every sixth trip it resets the CPU after defeat
and checks that the saved box location loads instead of the respawn point.
Four trips ended in the wild before reaching the captain. No party levels,
encounter rolls or results were injected.

| Measurement | Result |
| --- | ---: |
| Emulated time including four reloads | 649.001 s |
| Tiles traveled | 960 |
| Wild / Trail captain battles | 23 / 20 |
| Manual saves / successful reloads | 24 / 4 |
| Music starts including result cues | 166 |
| Foreground refills in world / battle | 19,572 / 13,762 |
| Timer callbacks / due record checks | 46,187 / 9,939 |
| Longest active service gap | 3 ticks, 28.326 ms maximum interval |
| Save pauses / resumes | 24 / 24 |
| Longest intentional save mute | 609.275 ms |
| Underruns / decoder errors | 0 / 0 |
| SPI read commands / bytes clocked | 1,724,066 / 41,643,628 |
| Bytes clocked in music ranges | 89,486 |
| Page program commands / bytes written | 572 / 27,392 |
| Sector erases including boot | 54 |
| Lowest observed SP / first address after static data | 2,539 / 2,102 |
| Shipping flash / static RAM | 29,342 / 1,846 B |

The timer probe checks the available ring bytes against each due record,
including records sharing a tick. The error probes count writes on both
decoder failure paths. Foreground counts measure calls to the fill routine,
including calls with no fetch. Gap maxima in ticks and time are independent.
Save mute is measured separately from active service intervals. SPI counts
include controller read-ahead. The observed stack pointer stayed 437 bytes
above the end of static data on this route. The separate sound-enabled
station stack test remains the tighter measurement at 317 bytes.

This covers the starting route under repeated load. Human balance,
speaker quality and physical flash timing remain separate checks.

## Build identity

Arduino CLI 1.2.0, AVR-GCC 7.3.0, shipping LTO with sound enabled,
Apple clang 21.0.0 on arm64. Ardens base revision
`8a1e5f45d81d07b817f4379cb2c096cf55ad5fa9` had local build and frontend
changes. The compiled debugger library SHA-256 was
`0683bf46d34ebc6c5f1dbb73d8973ac447d452297b98b72300d8e85cda36dcd1`.
The [launcher](soak.sh) records the exact HEX, FX data and blank save
hashes. The combined cart SHA-256 was
`b26eeb532d811934caf1f5740582d7aa24bfa568e3d6c4ad841d89eab3b5305a`.
