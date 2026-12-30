# Playtest save picker

Run the Bash script from the game root. Enter a number or checkpoint ID
to launch Ardens with an isolated save. Press Enter or q to cancel.

```sh
./playtest.sh
./playtest.sh dungeon_bell
./playtest.sh pre_final_captain --dry-run
```

Both interfaces use the same 19 generated saves and launch checks.

## Testing collection choices

Only Fresh Start and Starter & First Gather show the first-battle lesson.
All other saves start with that lesson completed.

The original sixteen positions keep their IDs. The seven region saves
include two trained starters and, after Trail, the recruit suggested by
the previous region. Each recruit has its own level. The final captain
save still offers a level 20 starter team for comparison. Postgame East
starts with all 14 lure designs in the bag.

| Number | Checkpoint ID | What to try |
|---|---|---|
| 17 | `field_fishing` | Face north at (17,74) and press A. Choose a Sponge and browse with Up or Down. Cancel with B and try again. KEEP spends one selected Sponge. |
| 18 | `field_fossil` | Face north at (26,82) and press A. Choose a Sponge. Check that cancelling costs nothing and a successful KEEP spends one Sponge. |
| 19 | `collection_release` | In Collection select the fourth creature, a spare SquableSnail. Press Right at the party picker and try A on Cancel. Reopen the prompt with A then Right. Check the slot and HP, press Up, then press A to release. Confirm the party copy and the Compendium mark remain. |

## Optional Finder picker

Double-click `playtest.command` in Finder, or run it from a terminal:

```sh
# Interactive macOS list picker (choose from list); cancel exits 0 without launching
/Users/connorfranc/code/creaturegather/CreatureGathererFX/playtest.command

# Inspect checkpoints and planned launches
/Users/connorfranc/code/creaturegather/CreatureGathererFX/playtest.command list
/Users/connorfranc/code/creaturegather/CreatureGathererFX/playtest.command show pre_final_captain
/Users/connorfranc/code/creaturegather/CreatureGathererFX/playtest.command launch pre_final_captain --dry-run

# Launch one checkpoint in Ardens; the picker validates prerequisites first
/Users/connorfranc/code/creaturegather/CreatureGathererFX/playtest.command launch pre_final_captain
```

The picker lists each checkpoint's id, region/category, label, party, coordinates and goal.
`show <id>` prints the save path, sha256, goal, party, coordinates, flags, defeated rows
and inventory. `--dry-run` runs the complete preflight and prints the planned run
directory, tag, layout arithmetic and Ardens command without creating scratch or launching anything.
Unknown or invalid ids, and any failed preflight check, exit nonzero with a hint and launch nothing.

Useful environment overrides: `ARDENS=/path/to/Ardens` selects the emulator executable (default
`$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens`). If your shell still points to the missing checkout under `~/code/Ardens`, the launcher uses the installed default. Other explicit paths are checked as supplied. `PLAYTEST_OSASCRIPT` or
`OSASCRIPT` overrides the chooser executable (default `/usr/bin/osascript`).

## Generated catalog and saves

The single shared catalog is `build/playtest-saves/catalog.json`; its seeds are the sibling
`build/playtest-saves/<id>.bin` raw 32,768-byte version 15 saves. The picker reads that catalog
with `/usr/bin/python3` and never creates a second catalog. Do not hand-edit it.

Regenerate the saves and catalog after generation:

```sh
make gen
make playtest-saves   # build/tools/playtest-saves --out build/playtest-saves --data-bin dist/fxdata-data.bin
```

The catalog format is `cgfx-playtest-saves` version 1, `save_bytes: 32768`, `fxdata_bytes`,
`fxdata_sha256` and `checkpoint_count: 19`, with each checkpoint carrying its id, label, goal,
region, category, x/y, party summary, save filename/hash, flags, defeated rows and inventory.

## Prerequisites and fail-closed checks

Before launching anything the picker verifies:

- `build/playtest-saves/catalog.json` is valid JSON with the expected schema, fields and counts.
- The selected seed exists, is exactly 32,768 bytes, and matches its catalog SHA-256.
- `build/CreatureGathererFX.ino.hex` and `build/CreatureGathererFX.ino.elf` exist; the ELF contains
  the audio-on symbol `atm_fx_compact_fill`. An audio-off ELF is rejected with a `make build` hint.
- `dist/fxdata-data.bin`, `dist/fxdata-save.bin` and `src/fxdata.h` exist; `FX_DATA_BYTES` and
  `FX_DATA_PAGE` parse from `src/fxdata.h`; the packed data file size equals `FX_DATA_BYTES` and
  equals the catalog's `fxdata_bytes`/SHA-256; the save image is 32,768 bytes. Computed layout is
  `data_offset = FX_DATA_PAGE << 8` and `save_offset = 16 MiB - 32768`
  (`0xff8000`), and the rounded data region must fit before the save region.
- No key source input (`src/`, `fxdata/`, `data/` excluding generated top-level
  `data/music/*.bin`, `maps/`, `images/`, root `CreatureGathererFX.ino`,
  `cgfx-project.json`, `fxlayout.toml`, `fxsprites.toml`) nor `src/fxdata.h`/`dist/fxdata-data.bin`
  is newer than `build/CreatureGathererFX.ino.hex` (stale build hint: rebuild/regenerate). Generated
  `data/music/*.bin` files are rewritten by music conversion and are intentionally exempt; authored
  `data/music/source/*.bin` and other authored files under `data/` still count.
- The Ardens executable exists and is executable.

Failures name the missing or stale input and the corresponding `make playtest-saves`, `make gen`
or `make build` remedy. If the unique tag does not fit the available trailing page padding, the
picker also fails closed before creating scratch or launching.

## Isolation and arguments

Ardens auto-restores `~/Library/Application Support/Ardens/absim_<game_hash>.save` on startup, and
on macOS `cfgpath` uses `FSFindFolder`, so changing `HOME` or copying files does not isolate that
cache. The picker therefore uses unique per-launch scratch copies under the ignored
`build/playtest-runs/<run-id>/` directory:

- **Tagged FX data (`<scratch>/data.bin`):** a copy of `dist/fxdata-data.bin` with a unique ASCII
  tag `cgplay-<run-id>` appended after byte `FX_DATA_BYTES`. The current 2,101,723-byte data image
  rounds to 2,101,760 bytes (8,210 pages), leaving 37 bytes of trailing padding; the tag must fit in
  that padding. Bytes `0..FX_DATA_BYTES-1` stay byte-identical to `dist/fxdata-data.bin`, the
  rounded page count is unchanged, and the computed `data_offset`/`save_offset` stay unchanged.
  The tag changes Ardens' `game_hash` for each launch, so a stale `<game_hash>` auto-save cannot
  override the chosen seed.
- **Seed copy (`<scratch>/seed.bin`):** a fresh copy of the selected 32,768-byte seed. The `.bin`
  extension is required: Ardens treats `.bin` as a raw FX save image (`.save` is bitsery format).
- **Explicit three-file foreground launch:** the picker invokes the Ardens executable directly
  (no `open`, `nohup` or background `&`) with no `.arduboy` zip packaging:

  ```sh
  "$ARDENS" fxport=d1 display=ssd1306 \
    file="<repo>/build/CreatureGathererFX.ino.hex" \
    file="<repo>/build/playtest-runs/<run-id>/data.bin" \
    save="<repo>/build/playtest-runs/<run-id>/seed.bin"
  ```

  This matches the explicit file/save launch shape used by `make run` and device soak runs. The
  picker prints the selected id/label/coordinates/party/goal, run id, tag, scratch directory and
  command before launching.

The picker never writes the seeds, catalog, `dist/`, `build/` artifacts, real saves, the Ardens
checkout or Ardens preferences. On a successful Ardens exit it removes only the exact scratch
directory; on a nonzero/failing exit it keeps that directory and prints its path for debugging.
No mutation is needed in the real save locations because all state passed to Ardens lives in the
scratch copies.

## Verification and limits

- Run `make test-playtest-picker` for isolated fixture coverage (real generator catalog under
  `build/playtest-picker-test/`, fake `ARDENS` and `OSASCRIPT` stubs). It covers `list`/`show` from
  paths and working directories with spaces, invalid ids, dry-run fields/cleanup, exact launch
  arguments, prefix/tag/page-padding assertions, success cleanup, failure retention, repeat-launch
  uniqueness, chooser cancel/selection and the fail-closed preflight paths.
- Run `make test-playtest-saves` and `make test-contracts` for the generator/catalog and Make
  command/contract checks.
- The interactive picker is macOS-only (`osascript choose from list`). Automated tests prove
  arguments, isolation, cleanup and failure behavior against fake emulator/chooser executables;
  they do not prove emulator rendering, audio or hardware behavior, and no real Ardens instance or
  user save is touched by the test suite.
- The picker does not rebuild firmware or regenerate FX data; it reports stale/missing artifacts
  instead. Only the 19 catalog checkpoints are supported. The tag length is fixed by the run id
  (currently 35 bytes, shorter than the 37-byte padding); if a future data image leaves insufficient padding
  the preflight fails rather than truncating the tag or modifying firmware-visible data bytes.
