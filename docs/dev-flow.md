# Dev flow conventions (lessons from the xrm / eqi / mm2 / zz5 waves and the 2026-08-24 RAM audit)

Workflow rules distilled from past waves. They are about the repo, not any particular tool or
agent. `AGENTS.md` carries the short list.

## Inner loop vs full gate

- Harness: `make test`; ScriptVM: `make testvm`; Make/runner contracts: `make test-contracts`;
  self-contained duel kernel parity: `make sim-test`. The first three read ignored generated
  fixtures and require `make gen` on a clean checkout (CI runs them in the generated workspace).
- Authored content: `make test-open-bay` (alias `make test-beta-area`) runs `make gen` then
  `cgfx-tools world --project cgfx-project.json --authoring data/world-authoring.json validate`.
  It is native Rust validation and invokes no Node/npm. Prerequisites are `make`, the host C/C++
  compiler used by generation checks, and a compatible `cgfx-tools` on `PATH` (build it from the
  sibling CreatureGathererTools checkout with `cargo build --locked -p cgfx-core --bin cgfx-tools`).
  Equivalent runtime, packed-cart, ScriptVM and UI assertions live in `make test`, `make testvm`,
  `make test-generated-libs` and the Ardens device suites. Node/npm are optional only for explicit
  gallery/preview/authoring utilities such as `make lure-world-preview`, `make spec`/`test-spec`
  and `make sim-test`; none run in `make gen`, `make test-open-bay` or `make check`.
- `make dev` builds with `-DCGFX_DEV` and advances plant growth every 8 overworld steps instead of
  the authored 128. `make run`, `build`, mini, demo and gate builds keep 128; do not use the dev
  profile as acceptance evidence.
- One device suite while iterating:
  `make fxtest-headless FXTEST_INOS=tst/fxdatatest/test_save.ino` (`FXTEST_INOS` is a `?=` override;
  the default selection is the 44 default silent sketches; demos and audio smoke run separately).
- First device spike for work that can affect call depth or stack use:
  `make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_save.ino`; this runs the selected suite
  with `test_stack`. Set `ARDENS=/path/to/Ardens`; the target errors instead of silently skipping.
- Full device gate: `make fxtest-headless` compiles the 44 default silent device suites and
  requires each to print an exact `P` or `F` marker with a matched, non-empty executed check count.
  Direct device targets are required: unset or unusable `ARDENS`, an empty selection, a nonexistent
  suite, or an unexecuted check fails. Only `make check` takes the optional device skip
  (`FXTEST_OPTIONAL=1`); an Ardens without `captureserial` is BLOCKED, never a pass. `make
  fxtest-demo` runs the 3 demo sketches and `make audio-smoke` runs the opt-in audio smoke sketch;
  the full set is 48 sketches (44 default + 3 demos + 1 audio). `make fxtest-compile-all` compiles
  every suite without Ardens.
- Device compilation (`fxtest-build`) uses one persistent stage per flag profile
  (`build/fxtest/profiles/<profile>/suite`) with a stable `suite.ino` whose content is swapped per
  suite. Only the sketch TU recompiles and relinks per later suite (~1.4-2.3 s); the first suite
  per profile is a full ~10 s compile on a cold stage. Repeat runs reuse the stage's objects, so
  an unchanged `src/` is not recompiled. Run `make fxtest-build FXTEST_CLEAN=1` for a from-scratch
  audit build that wipes the profile stages. Per-suite hex/ELF still land in
  `build/fxtest/<name>/output/`, unchanged.
- Batch/release final gate: `make final-gate ARDENS=/path/to/Ardens` runs `make check` and then
  `ram-report`, which reports the shipping ELF that check already built (no second shipping
  build). Per-bead work uses focused host/VM and touched device checks; the full gate runs once at
  the batch/release boundary after edits settle. Confirm generation left no unexpected tracked
  changes.
- `final-gate` prints result counts and resource figures while saving each run under
  `build/final-gate/<run-id>/` (under `BUILD_DIR`, overridable with `FINAL_GATE_LOG_DIR`):
  `run.env` (run id, profile/flags, packed-image hash, elapsed, status), `suites.txt`, paired
  `check.log`/`ram.log`, and `.status` files. Failures print the last 80 log lines and stop the
  gate. The device stage always selects every suite (including `fxdatatest.ino`), even when a
  focused `FXTEST_INOS` override was supplied.
- `make check` bundles gen + host + VM + native Open Bay validation + manifest + generated-libs +
  verify-generated + fxtest (device stage skipped without `ARDENS`) and invokes no Node. It does
  not include pack-parity or doctor tests.

## Release engineering and shared test fixtures

- Keep release engineering separate from a playable-slice bead and timebox it. Generation uses
  whatever working `cgfx-tools` is first on `PATH` (presence, version and capabilities are what
  `make doctor` checks). Before tagging, validate a clean selected source revision with doctor,
  clean generation, verify-generated, manifest, generated-libs, packing layout equivalence, and
  spec sync. If generation is blocked by a runner or clean-generation mismatch, finish the slice
  on its local gate and keep a separate release bead; do not let release work consume the slice
  budget.
- After editing a shared `tst/fxdatatest/*.hpp` header or a packed fixture, run
  `make fxtest-compile-all` before closing. It compiles every `test_*.ino` suite without Ardens.
  Focused spikes do not prove the other suites still compile; a shared-header trim once broke
  `test_duel_resources` and `test_win_exp` outside the touched suite.
- Use `make suite-report` (or pass a gate run directory/`check.log`) for the authoritative suite
  count, per-suite accounting, named save/menu/mode stack figures, and flash/static margins. It
  accounts for the 44 default silent sketches (48 including the 3 demos and 1 audio smoke), marks
  missing/interrupted/mismatched/unexecuted runs INCOMPLETE, and withholds RAM that is not paired
  to the same run. Do not carry worker summary counts into reports without checking the gate log.

## AUDIO builds

- `AUDIO=0` is the default and the shipping image: no engine translation units, no theme table, no
  runtime state. `AUDIO=1` adds the compact ATMlib2FX runtime and the packed theme streams; it is
  FX-only (`make mini AUDIO=1` fails intentionally). `AUDIO=1` is not part of `make check` or
  `final-gate`, so a bead touching audio must run both profiles explicitly.
- `make gen` / `make music-convert` convert the tracked `0xC1` sources in `data/music/source/`
  to the generated `0xD2` streams in `data/music/`; `music-catalog-check`, `AUDIO=1 make build`
  and `AUDIO=1 make fxtest-build` depend on that conversion. The host catalog validator
  (`tst/audio/music_catalog_test.cpp .`) enforces the D2 register-stream contract needed for
  current authored-data safety (ranges, loop/END boundaries, refill demand, catalog and generated
  `music_*` agreement) and rejects stale C1/malformed streams before compiling audio firmware.
  Music is under active development: there are no score regression hashes or playback traces and
  no backward-compatibility requirement; `make test-music` is retired. `AUDIO=0` keeps its build
  path with no music validation or engine code.
- Focused verification:
  - `AUDIO=1 make ram` and `AUDIO=0 make ram` (link + flash/static delta). Fresh measured results:
    `AUDIO=1` 29,060 B flash / 1,817 B static (636 B flash free); `AUDIO=0` 27,380 B flash /
    1,693 B static; delta 1,680 B flash / 124 B static. `FX_DATA_PAGE` moved from `0xf33c` to
    `0xf35c`, so both profiles require a `dist/fxdata.bin` generated with the same firmware; save
    pages are unchanged.
  - `make music-catalog-check` runs the host current-content validation after conversion.
  - `make audio-smoke` is the opt-in `AUDIO=1` audio device check (live service, save/resume,
    underruns). Physical audio quality remains unverified.
  - `make fxtest-demo` runs the 3 demo device sketches; demos and `make audio-smoke` are separate
    from the 44-sketch default silent device selection (48 sketches in total).
- Theme data: `make music-catalog-check` validates current conversion output and generated symbol
  agreement; never hand-edit a theme `.bin`. Music is under active development, with no fixed
  score hashes, playback traces, or old-cartridge compatibility requirement; `make test-music` is
  retired. Change a tracked source and follow `data/music/README.md`.
- Routing lives at the state edges (`ModeState::enterBattle`/`exitBattle`,
  `BattleFlow::finishBattle`); keep transitions off the per-frame path so FX reads only happen on
  changes. The theme table is PROGMEM-resident and read once per change.

## Generated artifacts

- `make gen` is the only generation entry; it requires `cgfx-tools` on `PATH` (`make doctor`
  verifies the selected executable; `make setup` prints non-mutating guidance). Arena and lure demos
  call `make gen-if-needed`, which reuses outputs only after the authored manifest, packed images,
  installed tool, generation recipe and generated-header mirrors match the last successful `gen`.
  Explicit `make gen`, `make check` and `make final-gate` still regenerate forcefully.
- Never hand-edit `fxdata/generated/`, `tst/fxdatatest/generated/`, `src/vm/opcodes.hpp`,
  `src/flags/*`, `src/fxdata.h`, or `fxdata/Sprites.txt` — change the JSON/CSV/PNG/TOML source and
  regenerate.
- Regen must produce an empty diff on tracked generated sets. `make verify-generated` checks the
  provenance manifest non-mutating; `make test-manifest` runs fixture-backed shell coverage.
- Stage generated sets together after a regen (`git add -A`). Hand copies once shipped a stale
  opcode table (missing `SMsg = 2`) and stale flag ids.
- Tests read generated symbolic constants, never literal record indices.
- `fxlayout.toml` is an ordered flash layout, not a build script: within-file declaration order is
  ABI; an `expand` entry owns name/namespace/align; unqualified symbolic initializers permanently
  resolve to the first matching declaration.

## Budget-first for flash/RAM work

- Current flash requirement is the physical application limit, 29,696 B. The
  former 24,000 B project ceiling was retired by the owner on 2026-10-03.
  Static RAM remains limited to 2,160 B; preserve the measured stack reserve.

- Measured 2026-08-24 on the production LTO ELF: globals 2018/2560 B (78%), 542 B left for
  stack+locals; the save path alone needs 804 B (≥262 B overflow, 331 B+ with the USB ISR).
  Flash 18314/29696 (61%). SRAM is the binding constraint; the FX image uses 609 KB of 16 MB.
- Audit targets: ~203 B safe shrink → globals 1815; drop saveState → 1688 (recommended stop);
  USB/opponent streaming are reserves, taken only when a feature needs the bytes.
- `make ram` builds the shipping FX image and reports flash bytes, static RAM, free SRAM, and the
  largest static symbols. Run it alone during a budget spike, or use `make final-gate` to pair it
  with the integrated checks after the implementation settles.
- Spike before any change that can flip flash/RAM; report whole-image deltas (LTO makes per-symbol
  arithmetic meaningless).
- 2026-10-02 `-mrelax` current-head spike (Arduino CLI 1.2.0, Arduboy homemade AVR core 1.4.0,
  AVR-GCC 7.3.0-atmel3.6.1-arduino7): isolated FX baseline was 17736 B flash / 1857 B static RAM;
  adding `-mrelax` to C++, C, and ELF linker extra flags measured 17412 B / 1856 B (-324 B flash,
  -1 B static RAM). Shipping FX, Mini, and device-test builds share these properties. Focused
  device-suite verification is recorded in `output.md`.
- One measured item per bead; record each number in the bead notes. Bundled shrinkings make savings
  unattributable and the audit's per-item numbers unverifiable.
- Plan waves against measured headroom minus a reserve; never land below ~150 B free.

## Evidence ledger

- `output.md` is the per-bead ledger: exact commands, tails, numbers, documented deviations, and
  wall time (worker / gate / orchestrator) so the next retro is data.
- Long builds should emit phase lines (suite start/finish) so progress is observable without
  polling.
- Worker reports carry exact numbers and tails; a build that cannot fit or a failing gate is
  reported BLOCKED with the deficit and options, never as a faked pass.

## Build storage cleanup

- After each completed spike or budget experiment, preview `make clean-build-artifacts`; apply the
  reviewed cleanup with `make clean-build-artifacts CLEAN_APPLY=1`.
- The helper only removes Arduino compiler caches and `.o`/`.d` files from the generated sketch
  copy. It retains reports, source copies, CSV/measurement evidence, save images, and ELFs/HEXes.
  Unknown paths and scratch clones remain for manual review; there is no unattended cleanup.
- Keep one selected control ELF and the final candidate ELF with their measurement reports. Remove
  duplicate generated build copies after their result is recorded.
- Verify the helper's path and evidence guards with `make test-clean-build-artifacts` when changing
  its scope.

## Experiment source snapshots

- Never recursively copy the dirty repository into a child directory for a spike or variant. One
  full repository copy can duplicate all prior builds and experiments, then multiply again per
  variant. Keep one control source snapshot for the wave; represent each experiment with its exact
  tracked-source patch, allowlisted untracked source and required generator inputs, measurement
  report, and chosen ELF.
- Prefer `git archive` for the committed base, then apply only the reviewed dirty tracked-source
  patch and copy explicitly required untracked source/generator prerequisites. A filesystem-based
  snapshot must exclude `build/`, `.battle-carve-spike/`, all scratch/spike work directories,
  `.git/`, `.beads/`, `.codex/`, and compiler or generator caches.
- Keep the chosen control ELF and final candidate ELF with their reports. Do not create a full source
  clone per experiment. When an existing recursive copy is found, measure and report it; preserve
  unknown source or evidence until the owner decides its disposition.

## Review checklist (generated data, save, render)

- Generated diff: `make gen` empty diff; manifest valid; `src/fxdata.h` matches the packed image;
  no literal indices in tests.
- Save diffs: sector-aligned offsets; `SAVE_VERSION` unchanged unless the bead says otherwise;
  journal window sizes remain multiples of `JOURNAL_RECORD_BYTES` (8 B); torn-write and compaction
  paths exercised.
- FX reads: transitions only; the device suite asserts zero reads on the touched path once jp8.1.7
  lands.
- Render: 1bpp only (`BLACK`/`WHITE`); `FRAME(x)` is the logical frame, with no FX reads between
  render and `FX::display(CLEAR_BUFFER)`.

## Candidate integration profile (mmgg.17, 2026-12-12)

Selected candidate toolchain for the one-area demo candidate: `cgfx-tools
0.3.0+g7366a632`, SHA256 `e4bd7f81f5b676cd10a5ed127e59c814fe740e7c3a398458f88ac88f09eb08be`
(built from Tools `7366a632` + the mmgg.4 diff; committed core since in
`0013b3e`, editor in `6d495cf`). FX candidate base is committed `fdd59c7` plus
the mmgg.5-.16 candidate delta (see `build/reports/mmgg/17/` in the main
checkout). Builds use the `cgfx-tools` on `PATH`; there is no pinned release.
After Tools changes settle, rebuild `cgfx-tools` from the committed Tools tree
(after the pre-existing core `world` WIP hunks are decided), rerun fixture
determinism and candidate `make gen` hash checks.
