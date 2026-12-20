# Study inventory at 2e8f755

Git tracks 1,457 files and 108,322,343 bytes under `docs/assets/`. The three largest collections are `world-environment-32-spike` (297 files, 28,821,543 bytes), `world-environment-spike` (75 files, 16,768,284 bytes) and `overworld-fresh` (378 files, 16,002,067 bytes). The figures count checkout bytes, including repeated blobs.

## Reproduction and decisions

Running `node tools/generate-overworld-fresh.mjs` from an empty scratch directory with only the original `docs/assets/overworld-fresh/sources` and `images` linked reproduced all 319 outputs byte for byte. Nine variants share an identical world, 15 camera maps and a Tiled tileset that reads the adjacent atlas. Retain one complete Tiled download set. Keep each variant's browser images and native atlas visible in the gallery. Generate the other self-contained Tiled sets under `build/studies/`. Preserve starter-area, opening-area, transitions and input sheets separately.

Keep the environment studies' unique concept sheets, corrections and historical versions. The v5 fixture correction has a recorded checksum. The combined16 atlas and gallery use relative paths. Check duplicate concept sheets against prompt paths, exporters and viewers before retiring any alias. Keep the habitat atlas that Open Bay validation reads.

Preserve `mock/` at its existing path. The duel parity driver, matrix solver, generators and Node tests load it. Move the early design notes and unlinked sprite reviews into the documentation archive. Leave local Obsidian settings alone. Preserve the checksum inventory and contents of `archive/battle-legacy/`.
