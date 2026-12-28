# FX music directory

The layout lists the 19 tracks in enum order. The packer encodes each
previously packed field as a three-byte little-endian address and a
two-byte little-endian unpadded byte count. The foreground audio service
reads one row when starting a track. The timer and decoder ring are unchanged.

With sound on, the development build went from 29,380 to 29,272 program
bytes. Static SRAM stayed at 1,928 bytes. The directory added 95 FX bytes,
bringing data to 2,660,021 bytes. The slowest track change observed on the
same forward and reverse Ardens route rose from 348 to 368 µs. Timing probes
were removed after measurement. The sketch reported zero underruns and
354 bytes minimum stack headroom in the separate stack suite.

Recheck with `make music-catalog-check`, `make test-generated-libs` and
`make audio-smoke` with ARDENS set. The host reconstructs the directory
from the music catalog. The device compares every address and length against
the original table and exercises battle, result, save and area transitions.
The two timing captures are in `build/studies/fsgc7/{before,after}.log`.
