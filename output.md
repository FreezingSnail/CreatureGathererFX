# CreatureGathererFX session reports

Earlier work is in the [captain dialogue and finale report](docs/reports-archive/2026-12-20-captains.md).

## 2026-12-20 · jp8.12.23 · Regional scores

Three Luna reviews covered geography, transition hooks and test coverage
during baseline measurement. The Shellstone spike and full routing took
about four minutes. Device checks, the longer loop pass and documentation
continued during the single AVR build lane.

The [music guide](data/music/README.md) describes export and validation.
Eight ATMlib2FX C1 exports from the local scores match their audition
streams. All 19 generated D2 streams match the packed cart bytes, including
the old Clash of Gatherers reference. The six regions and Feint & Pounce
are live. Orbit of Stone is packed but has no route while jjzz is open.

### Routing checks

The region selector matches all 9,120 positions in the seven exterior
contracts including extra bounds. A host scan of the packed map found no
adjacent walkable pair that unexpectedly switches music. The device smoke
feeds 42 positions in both orders, including route ends, the interior strip,
the bridge deck, dungeons, hidden chambers, islands and both tunnels.
These are injected coordinates. Separate VM and journey suites exercise the
actual crossing scripts. The bridge tunnels inherit Fossil Grotto, both
island chains follow the Dewcap contract, and the deck uses the starter
theme. There is no playable Reliquary Steps entrance.

Ardens checks playback addresses, same-track continuity, a lighthouse
save and reload, pause and resume, direct exit, victory and the actual
defeat global returning to town during the 104-frame cue. The first long
test allowed only 3,200 display frames. Six rewinds fell outside that
window because the linear stream contains a lead-in and a loop copy.
At 5,200 frames per track all seven rewinds and subsequent refills fit.

### Resources

| FX build | Flash | Static RAM | Stack headroom | Station chain headroom |
| --- | ---: | ---: | ---: | ---: |
| Silent baseline and candidate | 27,724 | 1,721 | 502 | 473 |
| Sound baseline | 29,312 | 1,845 | 362 | 318 |
| Shellstone spike | 29,412 | 1,846 | unmeasured | unmeasured |
| Sound candidate | 29,520 | 1,846 | 361 | 317 |

All values are bytes. The default remains sound on. The same cart is used
in both profiles. FX data grew from 822,461 to 878,777 bytes. The padded
cart including saves grew from 855,296 to 911,616 bytes. The data page
moved to 0xf217, so the firmware needs its matching cart. Save pages stayed
in place. Physical speaker quality and a full hardware soak remain open.

### Validation

The final extended Ardens pass completed 381 checks with zero underruns
across the seven rewinds. All 55 standard fixture builds compiled. The
pack staging contract passed. Run 20261221T010404Z-92625 passed make
final-gate in 149 seconds and make suite-report confirmed 53/53 selected
device suites. Totals include 54,218 host, 346 world, 1,542 VM, 178 music
catalog, 157 generated library and 347 standard audio checks. No audio
error or underrun was reported. The gate regenerated and verified the FX
image. Cart SHA-256 is
`b26eeb532d811934caf1f5740582d7aa24bfa568e3d6c4ad841d89eab3b5305a`.
