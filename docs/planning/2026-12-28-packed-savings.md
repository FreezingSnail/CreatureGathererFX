# Open Bay packed budget checkpoint

These are sound-on whole-program builds with real cart addresses on the
December 28 development map. They include Trail Club music routing and early
healing. The starter, encounter, save and walking systems remain enabled.
The last build includes Habitat, the path repair and the new walk cadence.

| Build | Program bytes | Free of 29,696 | FX data bytes |
| --- | ---: | ---: | ---: |
| Dialogue and music directory, early healing | 29,272 | 424 | 2,660,869 |
| Growth lookup, before input guards | 29,214 | 482 | 2,766,469 |
| Wild XP lookup, before input guards | 29,158 | 538 | 2,817,669 |
| With growth guards and duel assets, old renderer | 29,178 | 518 | 2,822,397 |
| Pre-rendered duel footer | 29,068 | 628 | 2,822,397 |
| Footer and badges | 29,058 | 638 | 2,822,397 |
| Integrated, aligned for playtest tags | 29,098 | 598 | 2,822,520 |

Aligning the final 120-byte badge block to a page leaves 136 trailing bytes
for playtest tags, up from three. The picker needs 34. Static SRAM was
1,928 bytes. The final line leaves 448 program bytes to spend
above a 150-byte reserve. The earliest 29,674-byte control had 22 bytes free.
The observed net saving of 576 bytes includes any changes in linker layout.
The isolated generated headers refer to the committed map, which has fewer
authored zones than the working playtest map. Regenerate before flashing.

## Growth and wild experience

The validator compares every packed species, level and initial move mask to
the ordered authored rows. Four device lookups took 84 µs. Out-of-range
species and invalid masks now bypass the table. Levels clamp at 24. A
three-survivor win rose from 3,084 µs and 11 reads to 3,116 µs and 14 reads
when the award table replaced the formula. With the bounds checks and final
duel build, it took 3,120 µs. These reads happen on the win transition.

## Duel drawing

The Ardens fixture compares complete frame hashes against the former drawing
code and checks for zero metadata reads. The resource suite measures the
whole duel frame independently.

| Drawing | Worst raster µs | Worst frame µs | Stack headroom in resource test |
| --- | ---: | ---: | ---: |
| Original | 6300 | 7920 | 380 B |
| Footer | 6352 | 7836 | 384 B |
| Footer and badges | 7036 | 7988 | 380 B |

The badges trade 684 µs of worst-case raster time for 10 program bytes. Both
changes keep the measured duel frame under half the 19,230 µs deadline. The
separate stack stress suite measured 354 bytes minimum headroom and 465 bytes
on the growth chain. These are emulator and test-sketch results.

Local measurement logs are under `build/studies/fsgc8`, `fsgc9` and `fsgc10`.
Reproduce with the matching native compiler, `make gen`, `make ram`,
`make test-generated-libs` and the growth, duel, read-counter and stack suites.
