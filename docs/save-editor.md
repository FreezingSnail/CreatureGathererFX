# Open Bay Save Editor

Run `make run-save-editor` in CreatureGathererFX or open `build/SaveEditor.app` in Finder. Keep the app in this checkout. It reads the project assets on startup.

## Review a campaign

1. In the game press B, choose SAVE and confirm with A. Wait for the world to return. For a stable archive, quit Ardens normally and let the review launcher finish.
2. In Library, pick a timestamped review file or drag a raw FX `.bin` or Ardens `.save` onto the window. Review campaign opens the specific cache named in `../Open-Bay-Review/cache-name`. Refresh rescans the files. Avoid caches from unrelated games.
3. Start in Overview. To review progression, open the newer save, return to Library, enable Compare with current and select the older file. Changes run from older to newer. Use original as baseline switches back to pending edits.
4. For a new test choose Fresh start or Postgame. These load generated checkpoints. A blank flash image has no committed game state and cannot be edited.

## Test a change

Enable edits. In Party & collection choose a record, then assign it to a party slot. Assigning an active member swaps slots. The Species dropdown selects a replacement. Apply it with the button beneath. Level and XP edits preserve the current moves until you choose Restore authored moves. A kit with no moves exercises WAIT.

Undo, redo and discard operate in memory. Review the change list before confirming an export. Each export creates a separate file and text report in `../Open-Bay-Review/Edits/`. The exported file becomes the new baseline. The source remains the backup. Export .save requires an Ardens input so its game ID, EEPROM and other sectors can be retained. Use raw .bin for an independent FX image.

Launch isolated copy exports a raw save, copies the current build and tags unused FX padding for a separate emulator cache. The launch folder retains the starting point. Progress after launch belongs to that separate Ardens cache. The editor never installs exports over the campaign cache.

The World view checks packed walkability and doors. A walkable tile can still lead to a dead end. Questbook steps, tool grants, trainer wins, treasure and story flags can be edited independently. Flipping a bit bypasses game scripts, including rewards and prerequisites. Use a checkpoint for a coherent postgame setup. Review the diagnostics and verify advanced edits in play.

## Build and check

Requires C++17, SDL3, and an Ardens checkout with its Dear ImGui, RapidJSON and Bitsery dependencies. Override `SDL3_PREFIX` (default `/opt/homebrew`) or `ARDENS_SRC` (default `~/code/arduboy/Ardens`) in Make. Set the environment variable `ARDENS` to change the emulator executable.

After content changes, run the normal `make gen`, `make build` and `make playtest-saves` sequence. Run `make save-editor` to rebuild against changed headers and restart the app. The generator and editor share the host flash backend, boot, compaction and packed creature readers. Catalogs are read at startup. New save fields may require new controls. No migration of incompatible checkpoints is attempted. Use matching game data, since saves do not identify the source revision.

```sh
make test-save-editor
make test-playtest-saves
make test-playtest-picker
build/SaveEditor.app/Contents/MacOS/SaveEditor --inspect build/playtest-saves/region_starter.bin
```

The first target regenerates the checkpoint fixtures, exercises save round trips, verifies copy protection and renders the tabs using SDL's dummy video driver. The launch test prepares the input files without opening an emulator.
