# Open Bay dialogue bank

The compiler assigns a 16-bit panel ID for each distinct rendered page and
continuation state. A page used both at the end and in the middle of a message
has two forms. The game queues the IDs directly. No per-page FX lookup or
runtime marker drawing is required. The raw text bank retains 38-byte records
and a checked 16-bit offset table. Its 1,536-page limit permits 58,368 bytes
of records. Wider banks must widen the offsets first.

The first implementation used a second queue and a mapping read. On the
development map it left only 154 bytes of flash with the Trail Club music fix.
The direct version used 29,380 program bytes and 1,928 static SRAM bytes,
leaving 316 program bytes free before the music directory change. This
measurement includes local development content. The largest local script
slot was full at 128 bytes. Recheck occupancy when editing scripts.

The packed Ardens comparison measured 568 µs for a panel and 1,892 µs for the
raw font reference. Both continuation states matched. Minimum headroom was
354 bytes in the stack test sketch. The desktop validator and map compiler
load the same artwork so pixel-equivalent pages count alike. The standalone
compiler rejects page 1,537 before writing project outputs.

See the local logs in `build/studies/fsgc6` for the control, host and device
tests. Use `make gen` with the matching Tools checkout before building.
