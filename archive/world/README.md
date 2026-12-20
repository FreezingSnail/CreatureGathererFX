# Historical map projects

These files preserve earlier layouts and interchange examples. Open
[the live FX manifest](../../cgfx-project.json) to work on Open Bay.
The [authoring guide](../../docs/authoring.md) explains the current sheets.

- `ardurpg.toml` belongs with `maps/world_map.ardurpg`. Both predate the current editor.
- `maps/world_map.tmx` and `maps/world_map..tmj` are historical exports. Their
  tile paths point to the current TSX for inspection. The original tile artwork
  may have changed. The TMX export target stays within this archive.
- The interior and test maps use the early sheets under `tiled/test/`.
  Local Tiled session files are disposable. The two early experiments
  `house_test.tmj` and `maptest.tmj` refer to missing `tilesheet_16x16.tsx`
  and `warpTiles.tsx` files that were already absent at 2e8f755.
  Their original references are retained for provenance.
- `tools_dev_map.json` and `tools_world_test_map.json` are former editor samples.

Keep the live map and tile definitions under the root `maps/` directory.
