# Vendored ATMlib2FX compact music runtime (CreatureGathererFX local fork)

Pinned upstream: `arduboy/ATMlib2FX` commit
`c3d5e7c15fa570d829af860231dbf2b5c8b1bcee`.

Only the files below are copied. `atm_fx_stream.*`, `ATMlib.cpp` and
`ATMlib.h` are deliberately absent: the selected engine is the compact
directly-consumed FX backend, and including the legacy ABI would add unused
code and SRAM. The BSD-3-Clause `LICENSE` is retained verbatim.

| file | upstream sha256 | local state |
| --- | --- | --- |
| `atm_synth.c` | `bf8b06372529f6014b3720e8ba7c316abe22ab9d00cf0574ea0552097628d1aa` | `CGFX_AUDIO` guard + compact-build specialization (see Local modifications) |
| `atm_synth.h` | `cabfaae4a8ed008f51974115c29ac5606209037cea67158eb1c5292346b3bae6` | `CGFX_AUDIO` guard and compact-build FX disable |
| `osc.c` | `ff9609e49125225d5ebddb7a39a7014bfae0dbfd10d6627b8f165092f40ebc34` | `CGFX_AUDIO` guard only |
| `osc.h` | `aabb338655bd64ef94d1478cb540a25cb5faa25478f3921031ca58715e2a09a9` | unchanged |
| `cmd_parse.c` | `e8271ec37bdb5fca07521028463a3761e67752f809d78a186e3ec55f05e9e0b4` | compact-build guards (see Local modifications) |
| `atm_cmd_constants.h` | `79321d8aee14d3f78082dc8e3f4d7c4074cf10aa47087f15f9fd265c44845f6f` | unchanged |
| `atm_fx_compact.c` | `807e4165e3b4833c1bd9ddf69f2f7db15074da624a47df7e4ef9c5052130c9ba` | specialized local fork |
| `atm_fx_compact.h` | `c540f00688eba7c59fc9874043087b9f5fc645bf9233c6b36bb77426b0da227f` | specialized local fork |
| `LICENSE` (BSD-3-Clause) | `1dd0bcd2d05368d3182cff7b3f1c5e81768ee0db6c15ae3eead3539a65c48a64` | unchanged |

## Local modifications

`atm_synth.c` and `osc.c` carry an outer `#if CGFX_AUDIO` guard so the AUDIO=0
build compiles them to empty objects. `cmd_parse.c` and `atm_fx_compact.c` are
included directly by `atm_synth.c` (`ATM_FX_COMPACT_IMPL`), so they compile
empty standalone.

The compact music player is a specialized fork for the validated D2
register-write streams in `data/music/` converted offline from the preserved
C1 authored scores in `data/music/source/` (see `data/music/README.md`).
`atm_fx_compact.h`/`.c` accept only magic `0xD2` streaming loops with a
4-byte header (16-bit relative loop offset, upper byte zero), 16-bit relative
end/loop positions, single-byte gaps below 128, even records 2..64 bytes of
(offset,value) pairs, and register offsets 0..15 or 0xFF tempo writes. The
upstream preflight walk, finite and pinned-loop paths, note table, channel
shadows/command dispatch, unused effect/command code and unused loop
bookkeeping fields are removed; the foreground producer widens
`stream_base` before truncation/fetch and wraps directly at the final END byte.
The timer enforces the malformed-stream/write guards (0xD2 marker, loop
bounds, even record lengths checked before waiting for availability, adjacent
noise pairs, bounded destination offsets and nonzero tempo) and fails safely
before arming a mismatched cart; noise high/low bytes publish together inside a
tiny interrupt-restoring region so the mixer cannot see a torn pair. The
64-byte ring, fetch callback, atomic replacement, pause/resume/stop, SFX overlay
scaffolding and `ATM_FX_COMPACT_DIAG` counters are preserved. `atm_synth.c` guards the note
table/channel shadows and score helpers out when the compact SFX overlay is
off; `cmd_parse.c`'s compact-stream helper is guarded the same way.
`atm_synth.h` sets `ATM_HAS_FX_NONE=1` when `ATM_HAS_FX_COMPACT` is enabled so
the unused slide/LFO/glissando/arpeggio/noise-retrigger blocks compile out;
`osc.c` oscillator hardware/ISR and all mixer/callback timing are unchanged.

Music conversion and playback are work in progress: no music regression tests
pin song content, trace hashes, golden playback runs or backward compatibility
with pre-fork `0xC1` cartridges. The retained lightweight host check is
`make music-catalog-check` (`tst/audio/music_catalog_test.cpp`), which
validates current D2 authoring constraints, catalog/physical-file/device-table
order and sizes, refill demand across loop wraps and published symbols without
a hardcoded song/size list. The final gate requires runtime smoke coverage via
`make audio-smoke` with `AUDIO=1` (live playback, save/resume and underruns);
physical audio quality remains unverified.

## Build flags

`AUDIO=1` defines `CGFX_AUDIO=1`, `ATM_HAS_FX_COMPACT=1`,
`ATM_FX_COMPACT_LOOP=1`, `ATM_FX_COMPACT_LOOP_STREAMING=1` and
`ATM_FX_COMPACT_RING=64` for both C and C++ translation units. The ring and
loop flags must match `data/music/README.md` (`--ring 64 --streaming-loops`).
