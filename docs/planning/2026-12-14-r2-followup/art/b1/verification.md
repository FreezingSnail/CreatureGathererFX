# ygud.2 / B1 boss trainer candidate verification

Host-only candidate; production `images/npc_16x16.png` unchanged (16x16 one frame, SHA-256 `c89893b53595c12166b9fbb911c3463fd357b869e18e285b1cc9a6481156fb43`).

## Artifact

- `npc_16x16.png` — 32x16 two-frame horizontal RGBA candidate, guide frame 0 + boss frame 1; binary palette and mask; SHA-256 `7a258ce09410606e3c3b6902e63d00a315ed04a18af0ee85acdf8fc6dde1ea4b`.
- `boss_16x16.png` — extracted 16x16 boss frame; SHA-256 `734f4aab4eeff743e35aa6bc81d2b561eb4a06cf29c54a8561417a22a780e0d9`.
- Source grid: `boss-trainer.source.txt` (16x16 `.` transparent, `#` black, `o` white), assembled by `render-candidate.mjs`. Proposed adoption path for B3: `tools/author-boss-trainer.mjs` (or move the grid beside `docs/assets/world-npcs/` as `boss-trainer.png` source); keep the candidate check as `tools/check-boss-trainer.mjs` and fold equivalent assertions into `tools/tests/world-authoring_test.mjs` (run by `make test-beta-area`).
- Repeatable check: `check-boss-candidate.mjs`.

## Frames (decoded RGBA via tools/creature-sprite-export.mjs)

| Frame | Size | Opaque | Transparent | White opaque | Black opaque |
|---|---|---:|---:|---:|---:|
| 0 existing guide | 16x16 | 151 | 105 | 73 | 78 |
| 1 masked boss | 16x16 | 164 | 92 | 44 | 120 |

- Frame 0 decoded RGBA equals production `images/npc_16x16.png` byte-for-byte (1024/1024 bytes).
- Frame 1 differs from frame 0; both have opaque and transparent pixels.
- Candidate sheet: partial alpha = 0, intermediate grays = 0; all pixels have r=g=b in {0,255}, alpha in {0,255}.
- Boss design: left-facing horned/cowled dark cloak with enclosed white mask and black visor, extended white gauntlet left, white chest diamond and boots, transparent outer margin; the solid black cloak and enclosed white mask prevent GID 631's spiral lines from competing across the silhouette.

## Native review views (actual shipping tiles + draw.h ordering)

Composed at west approach (20,9), viewport start (17,7), 128x64, hero `Direction::RIGHT` idle frame 3 at screen (48,32), boss frame 1 over GID 631 at screen (64,32), actual GID 627/626/628/629/600 dark edge/cave/canopy and void cells. Blit::PLUSMASK semantics: transparent alpha<128 skipped; opaque black and white both written (starting buffer black with `CLEAR_BUFFER`). 4x/8x are nearest-neighbor unfiltered.

- `route-boss.png` (128x64) / `route-boss-x4.png` (512x256) / `route-boss-x8.png` (1024x512)
- `route-boss-terrain-only.png` (128x64) / `route-boss-terrain-only-x4.png` (512x256) for spiral comparison
- `lineup.png` (64x16: guide, hero RIGHT idle, boss) / `lineup-x8.png` (512x128)
- `npc_16x16-x8.png` (256x128 unfiltered candidate sheet)

## Commands and results

- `node build/reports/vxr9/ygud/02/render-candidate.mjs` → PASS: wrote candidate sheet, frames, views.
- `node build/reports/vxr9/ygud/02/check-boss-candidate.mjs` → PASS: ygud.2 B1 boss trainer candidate asset check (dimensions, guide byte match, binary masks, distinct frame, source reproducibility, view parity).
- `node --test tools/tests/world-authoring_test.mjs` → PASS: 5 tests, 5 pass, 0 fail (unaffected production input check).

## Wall time

5m19s from first candidate write (18:07:05 EST) to final check (18:12:24 EST), per filesystem/clock; earlier reconnaissance before 18:07 is not included (unmeasured).
