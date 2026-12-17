# Implementation plan for the scripted first area

## Step checklist

- [ ] [01 · Boot an isolated one-area control and capture the first run](#packet-01) — `CreatureGathererFX-mmgg.1`
- [ ] [02 · Parse one authored event and show actionable syntax errors](#packet-02) — `CreatureGathererFX-mmgg.2`
- [ ] [03 · Emit validated face and stand records with deterministic bytecode](#packet-03) — `CreatureGathererFX-mmgg.3`
- [ ] [04 · Integrate project validation, CLI generation and device fixtures](#packet-04) — `CreatureGathererFX-mmgg.4`
- [ ] [05 · Reject invalid event carts before firmware compilation](#packet-05) — `CreatureGathererFX-mmgg.5`
- [ ] [06 · Run the compact event interpreter against real compiler output](#packet-06) — `CreatureGathererFX-mmgg.6`
- [ ] [07 · Edit, validate and reopen events in the desktop map editor](#packet-07) — `CreatureGathererFX-mmgg.7`
- [ ] [08 · Switch the one-area candidate to the new guide and door VM](#packet-08) — `CreatureGathererFX-mmgg.8`
- [ ] [09 · Make the opening and rest point teach the first battle](#packet-09) — `CreatureGathererFX-mmgg.9`
- [ ] [10 · Script the garden, harvest and lure picker](#packet-10) — `CreatureGathererFX-mmgg.10`
- [ ] [11 · Return trustworthy battle results to scripts and recover from defeat](#packet-11) — `CreatureGathererFX-mmgg.11`
- [ ] [12 · Award ordinary victory loot and XP from scripts](#packet-12) — `CreatureGathererFX-mmgg.12`
- [ ] [13 · Start a guaranteed lesson battle after the first deposit](#packet-13) — `CreatureGathererFX-mmgg.13`
- [ ] [14 · Guide the B page, GATHER selection and progress inside the duel](#packet-14) — `CreatureGathererFX-mmgg.14`
- [ ] [15 · Use the exact new creature and retain the lesson across SAVE](#packet-15) — `CreatureGathererFX-mmgg.15`
- [ ] [16 · Script the boss challenge, immediate ending and replay-safe victory](#packet-16) — `CreatureGathererFX-mmgg.16`
- [ ] [17 · Rebuild the complete area through the editor and one production VM](#packet-17) — `CreatureGathererFX-mmgg.17`
- [ ] [18 · Package and launch the ordinary one-area demo candidate](#packet-18) — `CreatureGathererFX-mmgg.18`
- [ ] [19 · Tune the first missed cue from observed fresh-player runs](#packet-19) — `CreatureGathererFX-mmgg.19`

## How to start

The checklist is an index of the approved implementation sequence. Read [the design](../design/detailed-design.md) for the exact event and byte contracts. **The FX Beads database is authoritative for status, blocking edges and claims.** The checklist is a planning snapshot. Do not run a parallel task ledger or claim an epic. This plan creates no automatic dispatch.

Use the existing GPT Luna-tier session for **one** ready packet. The producer selects the worker and assigns the lane. From the parent workspace run the following in the original game checkout, including for Tools work.

```sh
cd CreatureGathererFX
bd ready --parent CreatureGathererFX-mmgg --label luna --exclude-label human --exclude-type epic --limit 0
bd show CreatureGathererFX-mmgg.1
bd show CreatureGathererFX-mmgg.2
```

The first two packets can run concurrently. Start 01 for a launchable control and 02 for the authoring language. If one agent is available, start with 01. An assigned worker checks current blockers and runs `bd update <full-id> --claim` only for that packet. Follow the [agent role boundaries](../../../agent-roles.md). Domain names below indicate responsibility. They do not select a model, grant privileges, or automatically launch agents.

### Copyable Luna assignment

```text
Implement only <full Beads ID> in the approved CreatureGathererFX-mmgg epic.
Read that issue in the original FX checkout and packet <NN> in this plan.
Read the linked design sections and the applicable repo AGENTS.md files.
Your source root is <absolute candidate path>. Your baseline is <revision or patch>.
Your permitted files are the packet's ownership list. Other work is in progress.
Your assigned generation and AVR lane is <absolute lane path or none>.
Write evidence under <original FX>/build/reports/mmgg/<NN>/.
Prove the first failure, make one working increment and run the packet checks.
Keep source, generated sets and test evidence paired. Do not publish or install.
Report exact paths, commands, outputs, costs, demo and missing evidence.
Return ready for independent review. Leave closure to the producer.
```

### Integration order

```mermaid
flowchart LR
  A01[01 Control] --> A08[08 Guide and doors]
  A02[02 Parser] --> A03[03 Encoder]
  A03 --> A04[04 Candidate CLI]
  A04 --> A05[05 FX guard]
  A04 --> A06[06 VM]
  A04 --> A07[07 Editor]
  A05 --> A08
  A06 --> A08
  A08 --> A09[09 Opening]
  A09 --> A10[10 Garden and picker]
  A10 --> A11[11 Result handoff]
  A11 --> A12[12 Rewards]
  A12 --> A13[13 First catch]
  A13 --> A14[14 Combat guidance]
  A14 --> A15[15 Teammate and SAVE]
  A15 --> A16[16 Boss and ending]
  A16 --> A17[17 Authoring round trip]
  A07 --> A17
  A17 --> A18[18 Package]
  A18 --> A19[19 Playtest and tune]
```

05, 06 and 07 use distinct source files once the CLI fixture is ready. The FX guard and VM consume immutable generated inputs. Editor work uses a private copy. Do not overlap generator runs. Packet 07 joins at 17 so desktop polish cannot delay the first catch. Packets 08–16 are one game integration sequence. Change one playable behavior at a time and demonstrate it before moving on. Packets 02–07 demonstrate authoring and runtime components against a complete fixture. Keep the prior playable cart intact until the atomic switch at 08.

| Checkpoint | Evidence to retain |
| --- | --- |
| 01 | Matched stock executable and cart, isolated save template, first failed action, baseline report |
| 04 | Complete fixture project, validated compiler binary and hash, golden slots, text and generated bindings |
| 08 | First script-only dialogue edit in game, all four approaches and both door directions, no stale VM bypass |
| 13 | **Early independent review** of the integrated first catch, including the economy, failures, save state, queue and transition lifetime |
| 16 | Boss win and recovery, immediate ending, verified manual restart and repeat interaction |
| 17–19 | Single production compiler/VM, reproducible local cart, matched final gate, unassisted player evidence and final review |

## Execution contract

### Control and candidate paths

1. In the original FX checkout record `git status --short --branch` and `git rev-parse HEAD` for both repos. Check `df -h . /private/tmp` and `du -sh build`. Preserve the dirty Shellstone map, TSX, generated mirrors, tests, art studies, editor launcher and Tools world work. Never reset, clean or stash them for this project.
2. For 01 export **only** the committed game control. The commands below select a new directory and will stop if that exact session directory already exists. For a rerun choose a fresh name or reuse the producer's identified candidate. Keep the original checkout for Beads, this plan and evidence. Do not copy a dirty tree into itself.
3. After 01, keep a compact archive of the baseline cart, ELF, save, measurements and source identity. Reuse the exported game source for the candidate. Record an exact patch against the original archive for each accepted revision, including new files. The producer may use an isolated local Git worktree instead when preserving a reviewable diff. No commits or pushes are part of this planning handoff.
4. For Tools use a separate clean source root chosen by the producer. A local worktree from the existing v0.3.0 tag is a suitable released baseline. Local Tools HEAD is 67b2036 plus uncommitted changes. The release tag differs from that commit only in release workflow edits. If using the current editor changes, bring only the explicitly needed edits into the candidate and record them. Where --manifest is missing, use the existing **Open project** picker with the explicit JSON file. Keep local world authoring and installation changes intact.
5. The final implementation is reviewed against those exact inputs. The working checkout may contain additional crossing sources. Reconcile their guarded scripts separately and verify them without overwriting work in progress or adding a second area to the demo.

```sh
# Run in the original FX root. These paths are local to this machine.
set -eu
export FX_ROOT="$PWD"
export REPORTS="$FX_ROOT/build/reports/mmgg"
export SESSION="$REPORTS/control-source"
export GAME="$SESSION/CreatureGathererFX"
export BUILD_DIR="$REPORTS/lane"
mkdir -p "$REPORTS/01" "$BUILD_DIR/empty-sketchbook"
mkdir "$SESSION"
mkdir "$GAME"
git archive fdd59c7 --output="$SESSION/control.tar"
tar -xf "$SESSION/control.tar" -C "$GAME"
rm "$SESSION/control.tar"
pin="$FX_ROOT/build/rhs7-lane/tools/release-v0.3.0-bin"
. "$FX_ROOT/tools/toolchain.lock"
printf '%s  %s\n' "$SHA256_CGFX_TOOLS_MACOS_ARM64" "$pin/cgfx-tools" | shasum -a 256 -c -
export PATH="$pin:$PATH"
export ARDENS="$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens"
test -x "$ARDENS"
strings "$ARDENS" | grep -Fx captureserial
export ARDUINO_DIRECTORIES_USER="$BUILD_DIR/empty-sketchbook"
cd "$GAME"
cgfx-tools --version
```

The cached generator is for the stock control. If absent use the [release checklist](../../../release-checklist.md) to locate a matching checksum-verified build. This host has two Arduboy2 libraries labelled 6.0.0. An empty sketchbook selects the board library with delayByte. Confirm the compile include path. If doctor cannot discover a required library, inspect its diagnostic and the actual selected path before changing any configuration.

For 04 and later export `FIXTURE` as the absolute path to the candidate fixture's cgfx-project.json. Put the selected Tools release-mode build directory first on PATH in the candidate shell. Verify the actual binary SHA and its version. Build scripts can report the same revision on different dirty trees. Record the Tools source patch too. Run Cargo from the Tools root and keep its target directory separate from the AVR build. Do not use install.sh or the global CLI as an implicit replacement. The new format does not require an old decoder.

### Integration and evidence rules

- The producer supplies exact working paths, lane owner, accepted predecessor evidence and current file state. One agent writes a given file at a time. A gameplay packet involving authored data gets a bounded world-authoring pass before firmware integration. The producer coordinates the join. Reviewers receive an exact diff and evidence, with no edits.
- At 04 the producer collects the candidate fixture from Tools. In the isolated FX source stage matching fixture inputs, including the manifest, world map, area data, tiles and referenced assets. Run `make gen` with the candidate CLI to provide generated mirrors for 05 and 06. If pack validation exposes a dependent change, keep this work on the candidate and identify the exact mismatch. Do not disable guards. Packet 08 joins these changes before switching the ordinary game. The stock cart remains the runnable reference.
- Preserve the [layout](../../../../fxlayout.toml) declaration order, native TSX semantics and 24-bit addresses. Generate only via `make gen` in FX. Direct candidate CLI calls are for isolated Tools fixtures. Retain generated mirrors as a complete set. Update stale assertions that pin the old format while preserving semantic coverage. Failing acceptance gets a focused repair of the same packet.
- Start each packet with the unmet behavior or a failing permanent fixture. Use native co-located tests, then the increment, relevant regressions and a live demonstration. A component demo proves that component only. A missing external observation is explicitly incomplete. A worker reports to the producer without closing its bead.
- Run all checks in the named candidate roots. Reuse the same BUILD_DIR, and regenerate when changing compiler or authored inputs. Reserve the full gate for a settled batch. A device header or shared fixture change requires compile-all. Changes to Make, CI or runner contracts require test-contracts. Device tests use the foreground serial-capable Ardens binary. Interactive launches use `make run ARDENS="$ARDENS"` with disposable saves. Never use make dev as timing evidence.
- Record input hashes, commands and exit codes, test counts, resource figures, elapsed time, playable result, changed files and limitations under the packet report path. Keep the original FX output.md untouched by concurrent agents. The producer consolidates accepted evidence according to the repository workflow. Compare firmware to the previous accepted build. Enforce 29,696 B flash, 2,160 B static RAM, stack reserve and transition-only metadata reads from design §7.3.
- Keep the last working candidate and a scoped diff. If an increment fails, fix or withdraw just its candidate patch without rewriting shared work. Preserve diagnostic evidence. Stop new builds if the repository storage limits are reached. Use the [existing cleanup procedure](../../../../AGENTS.md) within the assigned lane only.
- For package 18 provide hashes of immutable artifacts including the blank save template. Each run uses its own mutable copy. Verify restart using the same participant save. Do not regenerate between SAVE and reload. The package must be usable without the editor, candidate source or an installed compiler. A local handoff does not authorize release publication, remote synchronization or contacting testers.

## Packet index by requirement

| Requirement in design §2 | Primary packets |
| --- | --- |
| R1 ordinary build and pacing | 01, 09, 18, 19 |
| R2 battle-first economy and gardening | 09, 10, 12 |
| R3 assured encounter and instructions | 10, 11, 13, 14 |
| R4 stored capture, retry, persistence | 11, 13, 15 |
| R5 party use, boss, ending and reload | 15, 16, 18, 19 |
| R6 script ownership and tools | 02–08, 09–17 |
| R7 matched development builds | 01, 04, 08, 17, 18 |

## Luna implementation packets

<a id="packet-01"></a>

### 01 · Boot an isolated one-area control and capture the first run

`CreatureGathererFX-mmgg.1` · cg-producer · FX · [Design](../design/detailed-design.md) §§1–2, 7.2–7.3

**Prerequisites** None. Ready at handoff.

**Objective** — Produce a replayable stock build before changing either repo. Separate the clean first-area control from the local Shellstone edits.

**Owned scope** — Only a fresh session-owned control directory, a shared build directory, and evidence under build/reports/mmgg/01/ in the main FX workspace. Read Makefile, tools/toolchain.lock, cgfx-project.json and research/04. No tracked source edits. Use the control for comparison only. After preserving the control artifacts, reuse its clean source snapshot as the separate candidate tree, keeping one shared compiler cache. The plan specifies the control path and local environment.

**First failing case and regression coverage** — First reproduce the wrong-library or guide interaction issue if present. Prove the stock build runs with the bundled board library. Check the guide from west, north and south and note whether an unrelated A triggers text. Record observed results separately from test shortcuts.

**Implementation and integration** — Export local FX fdd59c7 into a fresh directory ending in CreatureGathererFX so the sketch name matches. Record the revision, existing status, selected CLI hash, board-library include path and cart SHA. Use the released CLI here only. Check for missing tracked assets before copying anything. Keep the original map, Tools WIP and personal saves untouched. Save a resettable blank save, matched ELF/data and normal launch command outside compiler caches.

**Verification**

- FX control — `make gen && make doctor && make verify-generated && make ram`
- FX — `make fxtest-headless ARDENS="$ARDENS" FXTEST_INOS="tst/fxdatatest/test_scripts.ino tst/fxdatatest/test_world_player.ino tst/fxdatatest/test_stack.ino"`

**Demo** — Launch the ordinary cart from a fresh save. Record the player view and earliest failed action or a successful path. Supply the control artifacts and precise reproduction even if a visual check is unavailable. Never claim a human playtest from serial output.

<a id="packet-02"></a>

### 02 · Parse one authored event and show actionable syntax errors

`CreatureGathererFX-mmgg.2` · cg-tooling · Tools · [Design](../design/detailed-design.md) §§4.1, 5.2

**Prerequisites** None. Ready at handoff.

**Objective** — Give the existing editor parser a real handler syntax and typed commands, with useful errors before project compilation.

**Owned scope** — crates/core/src/script/{mod.rs,lexer.rs}, crates/core/src/processor/ast.rs, src-tauri/src/lib.rs (parse projection only), adjacent unit tests. Preserve local --manifest and world-authoring changes.

**First failing case and regression coverage** — First assert that a valid face handler parses, that an unsupported glyph or 19-character line reports its location, and that nested guards, else and narrowing overflow fail. Cover all accepted operation forms and all eight global names. Existing unsaved text is never rewritten.

**Implementation and integration** — Start with a face greeting and a guarded stop. Parse triggers, single guards, operations, markers, text breaks and numeric ranges from the contract. Use a dedicated event representation inside the existing parser where useful. Keep raw marker references unresolved in snippet mode. Update all affected exhaustive matches. Surface the typed event through the current parse command. Defer whole-map semantics to the compiler packet.

**Verification**

- Tools — `cargo test --locked -p cgfx-core`
- Tools — `cargo test --locked -p cgfx-app`

**Demo** — Enter a valid greeting and an invalid two-line variant in the existing script pane or its Tauri command test. Show the correct command projection and exact error position.

<a id="packet-03"></a>

### 03 · Emit validated face and stand records with deterministic bytecode

`CreatureGathererFX-mmgg.3` · cg-tooling · Tools · [Design](../design/detailed-design.md) §§4.1–4.2, 5.1–5.2, 6

**Prerequisites** `CreatureGathererFX-mmgg.2`

**Objective** — Compile authored handlers into a deterministic map artifact that is usable through the existing core map build.

**Owned scope** — crates/core/src/{builder.rs,script/mod.rs,processor/ast.rs,writer/c.rs}, new adjacent event encoder if necessary, crates/core/tests/{map4chunks.rs,go_parity.rs} where format expectations change, and new event map fixtures. Keep candidate project-mode calls coherent. Carry start and ID bindings through the shared project context. Migrate affected Rust tests with the code they exercise. Keep unrelated formats intact. Keep the deterministic format fixture self-contained so 04 can supply real project bindings later.

**First failing case and regression coverage** — Start with both golden vectors in §5.2. Prove the guide appears once each in 2, 33 and 34, never diagonally in 1. Exercise map edges, 128 versus 129 bytes after duplication, guard offsets, single-slot priority, deterministic rebuilds, 64 versus 65 flags, line padding, text offsets and a malformed marker. Check a 263168-byte image with high slots.

**Implementation and integration** — Compile all handlers before expanding copies. Allocate flags lexically. Encode guards and text, lower marker and start operands, fan out each face target to distinct adjacent player chunks, sort stand before face, reject duplicates and overflow, emit all eight global slots. Share the opcode definition and generated header. Make builder::build_map consume the new path. Use a complete fixture rather than changing the live game map here. Keep existing non-script fixture assertions.

**Verification**

- Tools — `cargo test --locked -p cgfx-core`

**Demo** — Show a fixture map with a working guide and door through the native builder. Changing only dialogue updates the indexed text. Show the overflowing source and affected chunk in a failing candidate.

<a id="packet-04"></a>

### 04 · Integrate project validation, CLI generation and device fixtures

`CreatureGathererFX-mmgg.4` · cg-tooling · Tools · [Design](../design/detailed-design.md) §§4.5, 5, 6

**Prerequisites** `CreatureGathererFX-mmgg.3`

**Objective** — Deliver a pinned-by-hash local candidate cgfx-tools that produces coherent headers, body bytes, text, and device fixtures for one complete project.

**Owned scope** — crates/core/src/{lib.rs,fixtures.rs,builder.rs,store.rs,config.rs}, project-validation functions in script/ as needed, crates/core/tests/{fixtures.rs,manifest.rs} and event project fixtures. Only integration changes to the shared encoder. Prepare a disposable one-area manifest and project fixture using the new sources for packets 05–07. The producer uses this fixture and make gen for the shared FX candidate stage before 05 and 06. Do not write to the FX checkout. Use the candidate fixture for early verification of packets 05–06 before 08 activates the whole game.

**First failing case and regression coverage** — Start with an invalid trainer or use of ok before a grant. Show a failed project leaves sentinel outputs unchanged. Exercise path-sensitive guards, seventh message, illegal reward duplication, invalid commands behind false guards, world mappings, duplicate or missing globals, valid references, and two deterministic full project runs.

**Implementation and integration** — Pass project facts into the same builder for CLI, fixture emission and desktop compilation. Check operation context, active result availability, terminal paths, reachable queue depth, coordinates, valid plot, species, level, trainer, cue and effect references. Validate all event inputs before publishing outputs. Emit symbolic constants for guide, spawn, slots, flags and handler fixtures. Ensure --emit-fixtures uses the identical validated model. Produce a local release-mode binary and record source identity plus SHA, even with an unchanged version token.

**Verification**

- Tools — `cargo test --locked -p cgfx-core`
- Tools — `cargo build --locked --release -p cgfx-core --bin cgfx-tools && target/release/cgfx-tools --version && shasum -a 256 target/release/cgfx-tools`. Run `target/release/cgfx-tools --project "$FIXTURE"` and `target/release/cgfx-tools --project "$FIXTURE" --emit-fixtures` on the isolated fixture.

**Demo** — Generate the complete candidate fixture through the native project CLI, then emit fixtures. Hand off its input manifest, byte files, generated headers, CLI path and hash to the FX integrator. Do not replace the installed app.

<a id="packet-05"></a>

### 05 · Reject invalid event carts before firmware compilation

`CreatureGathererFX-mmgg.5` · cg-gameplay · FX · [Design](../design/detailed-design.md) §§5.1–5.2, 6

**Prerequisites** `CreatureGathererFX-mmgg.4`

**Objective** — Make the existing host guard understand and independently verify the candidate command stream.

**Owned scope** — tools/check-world-script-profile.cpp and tools/tests/world-script-profile_test.cpp. Work on the isolated FX candidate. Coordinate generated-header input with the integrator. Makefile wiring belongs to the cutover packet. Share only the read-only candidate input data with packet 06. Host-only checks may run separately.

**First failing case and regression coverage** — Fail first on a guard addressing an operand. Add mutated bytes for invalid handler kinds, mid-record length, missing terminator, unsupported opcode behind a false guard, invalid text ID or flag, global truncation and high-offset arithmetic. Accept a genuine CLI-built fixture.

**Implementation and integration** — Read emitted constants. Check all local and global slots, canonical records, payload widths, End boundaries, guard targets, references, text and contextual restrictions. Enforce opcode and flag counts, zero padding and complete framing. Use the candidate Tools fixture in a separate tree. Give a precise failure location and an exit status suitable for Make. Keep the default control runnable separately.

**Verification**

- FX — `make test-world-script-profile && make world-script-profile-check`

**Demo** — Run the host validator on a generated event image and on one corrupted copy. Show rejection before any AVR build, naming slot and byte offset.

<a id="packet-06"></a>

### 06 · Run the compact event interpreter against real compiler output

`CreatureGathererFX-mmgg.6` · cg-gameplay · FX · [Design](../design/detailed-design.md) §§4.2–4.4, 5.1–5.2

**Prerequisites** `CreatureGathererFX-mmgg.4`

**Objective** — Implement bounded interpretation of matching local or global bodies and immediate dialogue, flags, stop and warp. Produce values for world actions.

**Owned scope** — src/vm/ScriptVM.{hpp,cpp}, src/engine/world/Chunk.hpp, tst/script_tests/{action_test.cpp,action_test.hpp,warp_test.hpp,main.cpp}, tst/src/DialogMenu.cpp if needed. Generated headers are read-only. Keep the fixture in a separate VM host target or candidate staging tree while 08 switches world consumers. Do not land disconnected production code on the control branch.

**First failing case and regression coverage** — Write executable examples first for both guard paths, stop, text zero, no-match, stand priority, false guards around state mutations, flag set/clear, text order and high global offsets. Feed bytes from the candidate compiler in addition to hand-sized golden cases. Preserve real mechanics tests while retiring old syntax.

**Implementation and integration** — Use the actual fixture from Tools. Replace the legacy runner in the candidate and adapt its direct consumers at the cutover. Keep current versus faced tile distinct. Select the first exact record, evaluate one guarded operation at a time, emit one terminal request, and return without entering battle. No borrowed pointers escape. Test the fixture in the host VM target. Implement effect operations with their gameplay packets before the content uses them. Fail host acceptance if a referenced effect lacks a consumer.

**Verification**

- FX — `make testvm`

**Demo** — Execute the emitted guide and door fixture through the existing host VM. Show correct text from each valid approach, no unrelated dialogue and one returned warp with intact caller state.

<a id="packet-07"></a>

### 07 · Edit, validate and reopen events in the desktop map editor

`CreatureGathererFX-mmgg.7` · cg-tooling · Tools · [Design](../design/detailed-design.md) §§4.1, 4.5, 6

**Prerequisites** `CreatureGathererFX-mmgg.4`

**Objective** — Make events practical to author in the existing editor, including unsaved markers, global event selection and compilation feedback.

**Owned scope** — src-tauri/src/lib.rs, ui/src/{App.tsx,editor.tsx,scriptPane.tsx,editor.test.tsx,App.test.tsx}, associated IPC types and co-located tests. Reuse the existing Store and builder. Use a private candidate copy, not the working directory or the read-only packet 04 fixture.

**First failing case and regression coverage** — Start with an unresolved marker that becomes valid before save, malformed command highlighting, global selection, rejected compile and stable metadata after reopen. Verify a valid fixture compiles identically in the desktop app and CLI. Keep the current manifest launch changes.

**Implementation and integration** — Pass current unsaved object and marker context into advisory parsing. Distinguish markers, NPC handlers and global names, including multiple global objects on an anchor. Ensure save and reopen preserve unrelated map, block, WFC, stamp and script fields. Surface project diagnostics using the same validator as CLI. Avoid writing the shipping map or launching the installer.

**Verification**

- Tools — `cargo test --locked -p cgfx-app`
- Tools — `npm --prefix ui test && npm --prefix ui run build`
- Tools — `ui/node_modules/.bin/tauri dev -- -- --manifest "$FIXTURE"`

**Demo** — Open the isolated fixture in Tauri. Select a global and the guide, edit text, fix a marker, save, reopen and compile. Record the actual round trip separately from frontend tests.

<a id="packet-08"></a>

### 08 · Switch the one-area candidate to the new guide and door VM

`CreatureGathererFX-mmgg.8` · cg-gameplay · FX · [Design](../design/detailed-design.md) §§1, 4.2–4.5, 5.3

**Prerequisites** `CreatureGathererFX-mmgg.1`, `CreatureGathererFX-mmgg.5`, `CreatureGathererFX-mmgg.6`

**Objective** — Produce the first ordinary playable cart under the new language. Speak to the guide from any side and preserve both door directions.

**Owned scope** — maps/world_map.json (local handlers and eight initial global entries), src/engine/world/World.cpp, src/globals.hpp, Makefile, tools/tests/{make-contract-test.sh,beta-area_test.mjs}, tst/{world_interact_test.hpp,src/WorldInteractionFake.hpp}, tst/fxdatatest/{scripts_test.hpp,dialogs_test.hpp}, related generated-data assertions and generated sets via make gen. Replace any incompatible generated flag references using symbols. No legacy product build is required once this joined candidate works. Never roll back unrelated existing edits. Treat the current single beta contract as the source for NPC position and marker references. Prepare the full map via cg-world before gameplay integrates it.

**First failing case and regression coverage** — Start with west and north failing against the control. Prove all four sides, wrong-facing A, repeated hold, correct dialog dismissal, both doors, zero slot, no unexpected warp or double reads. Validate the actual packed image and matching mirrors. Check Make contract changes and all device sketches compile.

**Implementation and integration** — Integrate the candidate compiler, guard and VM in the isolated control. Convert the guide, marker doors and dormant fixture. Use explicit stop bodies for not-yet-migrated global events and keep the corresponding existing native paths active until each replacement lands. Remove legacy VM selectors and bypasses from the candidate. Keep A dispatch, restoration of motion, first-match rules and high slot addressing exact. Avoid dual execution. Remove outdated opcode expectations while retaining behavior tests.

**Verification**

- FX candidate — `make gen && make doctor && make verify-generated`
- FX — `make test-world-script-profile && make world-script-profile-check`
- FX — `make testvm`
- FX — `make test`
- FX — `make test-beta-area && make test-generated-libs && make test-pack-parity && make verify-generated`
- FX — `make test-contracts`
- FX — `make fxtest-compile-all`
- FX — `make ram`
- FX — `make fxtest-headless ARDENS="$ARDENS" FXTEST_INOS="tst/fxdatatest/test_scripts.ino tst/fxdatatest/test_world_player.ino tst/fxdatatest/test_readcounter.ino tst/fxdatatest/test_beta_area.ino tst/fxdatatest/test_stack.ino"`

**Demo** — Launch an ordinary fresh game. Talk from west and north, dismiss, walk through both doors. Change only the guide source, regenerate and show the new response, then return to the candidate copy.

<a id="packet-09"></a>

### 09 · Make the opening and rest point teach the first battle

`CreatureGathererFX-mmgg.9` · cg-gameplay · FX · [Design](../design/detailed-design.md) §§2, 4.2, 5.3

**Prerequisites** `CreatureGathererFX-mmgg.8`

**Objective** — Show the guide, rest, plot and box on the initial screen. Use a script to explain the first duel and activate rest.

**Owned scope** — data/beta-area.toml, maps/world_map.json, CreatureGathererFX.ino, src/engine/{draw.h,world/World.cpp,world/World.hpp}, src/vm/ScriptVM.cpp for heal, tools/tests/{beta-area_test.mjs,starter-area_test.mjs}, tst/{beta_area_flow_test.hpp,world_interact_test.hpp}, tst/fxdatatest/{test_world_player.ino,beta_area_test.hpp}. The producer assigns map and area authoring to cg-world first, then hands the resulting manifest to gameplay for the firmware, generation and integration checks.

**First failing case and regression coverage** — Fail first on a missing first-frame landmark or a restored game replaying the greeting. Check all valid rest approaches, only occupied members heal, boxed HP is unchanged, held A does not restart dialogue, and the player can walk the route. Inspect native 128×64 frames.

**Implementation and integration** — Use generated spawn and guide bindings. Trial (12,4) and confirm framing. Pick existing recognizable rest art with matching TSX semantics using Map and Blocks. Keep movement and encounter coverage. Fire start once after ordinary fresh seeding. Do not fire it on load, defeat or battle return. Replace the rest coordinate branch with the face script and native occupied-party heal. Align return coordinates and all affected routes.

**Verification**

- FX candidate — `make gen && make doctor && make verify-generated`
- FX — `make testvm`
- FX — `make test`
- FX — `make test-beta-area && make test-generated-libs && make test-pack-parity && make verify-generated`
- FX — `make fxtest-compile-all`
- FX — `make ram`
- FX — `make fxtest-headless ARDENS="$ARDENS" FXTEST_INOS="tst/fxdatatest/test_world_player.ino tst/fxdatatest/test_scripts.ino tst/fxdatatest/test_beta_area.ino tst/fxdatatest/test_stack.ino"`

**Demo** — Boot fresh, read the cue, point out the visible box and plot, win an ordinary battle, then use the marked rest point and reload without seeing the opening again.

<a id="packet-10"></a>

### 10 · Script the garden, harvest and lure picker

`CreatureGathererFX-mmgg.10` · cg-gameplay · FX · [Design](../design/detailed-design.md) §§4.2–4.4, 5.3, 6

**Prerequisites** `CreatureGathererFX-mmgg.9`

**Objective** — Move plot and box interactions into authored handlers, retaining native growth and inventory accounting.

**Owned scope** — maps/world_map.json (plot, box, deposit), src/vm/ScriptVM.cpp, src/engine/world/{World.cpp,LureZone.cpp,LureZone.hpp}, src/plants/PlantGamestate.hpp, tst/{lure_zone_test.hpp,beta_area_flow_test.hpp}, tst/fxdatatest/{plant_stage_test.hpp,beta_area_test.hpp}, tools/tests/pocket-props_test.mjs if warranted.

**First failing case and regression coverage** — Start with a full bag at maturity. Cover empty, stages 1 and 2, successful harvest and reset, empty picker, cancel, held A and a second spend. Verify type/tier translation, 32/64 charges and no extra metadata reads on ordinary movement.

**Implementation and integration** — Implement stage guards, plant, harvest, transient ok, and terminal picker. Keep visible plot art matched to generated plot binding. Remove native interaction sequencing. Open with A. Failed spend or B never dispatches. A real spend decrements once, closes once and dispatches deposit. For this intermediate build use a normal active zone after the handler returns. Adapt picker feedback and stale tests to the new close-on-success contract.

**Verification**

- FX candidate — `make gen && make doctor && make verify-generated`
- FX — `make testvm`
- FX — `make test`
- FX — `make test-beta-area && make test-generated-libs && make test-pack-parity && make verify-generated`
- FX — `make fxtest-compile-all`
- FX — `make ram`
- FX — `make fxtest-headless ARDENS="$ARDENS" FXTEST_INOS="tst/fxdatatest/test_plant_stage.ino tst/fxdatatest/test_world_bag.ino tst/fxdatatest/test_beta_area.ino tst/fxdatatest/test_readcounter.ino tst/fxdatatest/test_stack.ino"`

**Demo** — Plant and harvest through ordinary controls, confirm the bag grows once, cancel a deposit, then spend exactly one lure and reach a normal gatherable encounter.

<a id="packet-11"></a>

### 11 · Return trustworthy battle results to scripts and recover from defeat

`CreatureGathererFX-mmgg.11` · cg-gameplay · FX · [Design](../design/detailed-design.md) §§3, 4.2–4.4, 6

**Prerequisites** `CreatureGathererFX-mmgg.10`

**Objective** — Make the main world react once to the real battle outcome, including refused storage, and migrate defeat recovery.

**Owned scope** — src/engine/battle/BattleFlow.{cpp,hpp}, src/engine/ModeState.{cpp,hpp}, src/engine/world/World.{cpp,hpp}, maps/world_map.json (defeat and refused), tst/{duel_session_integration_test.hpp,beta_area_flow_test.hpp}, tst/fxdatatest/{duel_session_integration_test.hpp,beta_area_test.hpp,stack_test.hpp}. Until packet 13, successful storage still gives the existing feedback. In this packet set the authored refusal message, and avoid firing an unfinished global handler in addition to a native effect.

**First failing case and regression coverage** — First show failure with a full store or a refused journal write. Exercise every outcome including Draw, gatherable KO and terminal dwell. Check interruptions never see a partial record, motion restoration does not overwrite battle bytes, callback paths remain isolated and no return edge becomes A or movement.

**Implementation and integration** — Capture kind, identity, level and cue by value before exitBattle. Return the actual storeAdd Boolean. Suppress premature success and route refused separately. Preserve callback-owned callers. Dispatch once in the reconstructed world before input. Delete native defeat start and heal sequencing when the script takes over. Preserve native ordinary rewards and boss handling until their packets replace each one. Measure call depth and defer copied facts one frame only if required.

**Verification**

- FX candidate — `make gen && make doctor && make verify-generated`
- FX — `make testvm`
- FX — `make test`
- FX — `make test-beta-area && make test-generated-libs && make test-pack-parity && make verify-generated`
- FX — `make fxtest-compile-all`
- FX — `make ram`
- FX — `make fxtest-headless ARDENS="$ARDENS" FXTEST_INOS="tst/fxdatatest/test_duel_session.ino tst/fxdatatest/test_beta_area.ino tst/fxdatatest/test_collection.ino tst/fxdatatest/test_save.ino tst/fxdatatest/test_stack.ino"`

**Demo** — Win, lose and retry. Show scripted recovery at the start, truthful storage refusal and one confirmed capture result. Provide the terminal outcome matrix and new painted headroom.

<a id="packet-12"></a>

### 12 · Award ordinary victory loot and XP from scripts

`CreatureGathererFX-mmgg.12` · cg-gameplay · FX · [Design](../design/detailed-design.md) §§4.2–4.3, 5.3

**Prerequisites** `CreatureGathererFX-mmgg.11`

**Objective** — Turn the first wild victory into a readable lure reward and route to the box, with no duplicated native rewards.

**Owned scope** — maps/world_map.json (wild_win), src/engine/battle/BattleFlow.cpp, src/vm/ScriptVM.cpp, existing inventory and growth helpers if signatures require it, tst/{beta_area_flow_test.hpp,script_tests/action_test.cpp}, tst/fxdatatest/{win_exp_test.hpp,beta_area_test.hpp,readcounter_test.hpp}.

**First failing case and regression coverage** — First check an ordinary win credited twice or counted when the bag is full. Cover no material, first increase, repeat victory, packed heal drops, living versus KO slots, refused XP records and evolution. Prove no grants after trainer, capture, guided KO, lose, draw or escape.

**Implementation and integration** — Change material, heals and xp helpers to consume copied foe facts instead of a stale BattleState. Remove unconditional native grant calls. Execute the three operations in authored order once. Keep ok stable across heals and xp. Use flag_told only after an actual first material increase. Preserve generated material type mapping, saturating heal counts, XP/evolution and declined writes.

**Verification**

- FX candidate — `make gen && make doctor && make verify-generated`
- FX — `make testvm`
- FX — `make test`
- FX — `make test-beta-area && make test-generated-libs && make test-pack-parity && make verify-generated`
- FX — `make fxtest-compile-all`
- FX — `make ram`
- FX — `make fxtest-headless ARDENS="$ARDENS" FXTEST_INOS="tst/fxdatatest/test_win_exp.ino tst/fxdatatest/test_beta_area.ino tst/fxdatatest/test_duel_session.ino tst/fxdatatest/test_readcounter.ino tst/fxdatatest/test_stack.ino"`

**Demo** — Win with an empty bag, read the box prompt and deposit the earned tier-2 lure. A second victory grants loot once without replaying the first explanation.

<a id="packet-13"></a>

### 13 · Start a guaranteed lesson battle after the first deposit

`CreatureGathererFX-mmgg.13` · cg-gameplay · FX · [Design](../design/detailed-design.md) §§3, 4.3–4.4, 5.3–5.4

**Prerequisites** `CreatureGathererFX-mmgg.12`

**Objective** — Connect a real spend to guided combat, retries and the first persistent success. Deliver the first full collecting path.

**Owned scope** — maps/world_map.json (deposit, missed, stored, refused, defeat), src/vm/ScriptVM.cpp, src/engine/{world/World.cpp,world/LureZone.cpp,battle/BattleFlow.cpp,ModeState.hpp}, tst/{beta_area_flow_test.hpp,lure_zone_test.hpp}, tst/fxdatatest/{beta_area_test.hpp,stack_test.hpp,readcounter_test.hpp}.

**First failing case and regression coverage** — Start with deposit then held A. Test every cancellation, one spend, pending menu/save suppression, real damage, missed, refused, Draw, defeat and a second lesson attempt. Prove the cue flag resets after combat, normal encounters still require the regular roll, later deposits are ordinary and checkpoint state round-trips.

**Implementation and integration** — Latch the wild request as four bytes outside the borrowed slot. Wait for the final fresh dismissal in WORLD. Clear the request before starting a real gatherable wild with authored species 9 level 3 and the active tier rate. No random step, second spend, forced input or free heal. Carry cue mode to the result event. Use actual storage success for flag_caught. Clear the zone on guided failure and retain remaining charge on success. Keep normal deposits after completion.

**Verification**

- FX candidate — `make gen && make doctor && make verify-generated`
- FX — `make testvm`
- FX — `make test`
- FX — `make test-beta-area && make test-generated-libs && make test-pack-parity && make verify-generated`
- FX — `make fxtest-compile-all`
- FX — `make ram`
- FX — `make fxtest-headless ARDENS="$ARDENS" FXTEST_INOS="tst/fxdatatest/test_beta_area.ino tst/fxdatatest/test_scripts.ino tst/fxdatatest/test_duel_session.ino tst/fxdatatest/test_save_flags.ino tst/fxdatatest/test_readcounter.ino tst/fxdatatest/test_stack.ino"`

**Demo** — From fresh boot, win a lure, deposit, dismiss the instructions, fail, earn another lure, retry and store a creature. Replay a later normal deposit. Submit this integrated path for independent review before widening presentation.

<a id="packet-14"></a>

### 14 · Guide the B page, GATHER selection and progress inside the duel

`CreatureGathererFX-mmgg.14` · cg-gameplay · FX · [Design](../design/detailed-design.md) §§4.4, 5.3, 7.1

**Prerequisites** `CreatureGathererFX-mmgg.13`

**Objective** — Teach the actual choices on the small battle display while leaving every legal action available.

**Owned scope** — src/engine/battle/{BattleMenu.cpp,BattleMenu.hpp,BattleScene.cpp,BattleScene.hpp,BattleFlow.cpp}, CreatureGathererFX.ino (battle render call only), tst/{duel_menu_test.hpp,duel_view_contract_test.hpp}, tst/fxdatatest/{duel_ui_test.hpp,readcounter_test.hpp}. If guided cue selection requires space in the battle overlay, measure both static size and painted stack. Do not share the world script slot with a battle.

**First failing case and regression coverage** — Start with wrong-page cue leakage. Cover cycling, back, ITEMS, escape, attack, progress after a faint, completion and held buttons. Inspect 128×64 frames for clipping and overlap and check read counters. Demonstrate three successful tier-2 gathers and five tier-1 gathers on a viable lead.

**Implementation and integration** — Consume the resident cue mode selected by the script. Show B at Choice and A on selected GATHER, then return to the choice cue until completion. Preserve HP, progress, sprites and action labels. Hide hints on feedback, other rows, unrelated fights and later captures. Use existing glyphs and resident state. No interpreter or metadata fetch on battle frames.

**Verification**

- FX — `make test`
- FX — `make fxtest-compile-all`
- FX — `make ram`
- FX — `make fxtest-headless ARDENS="$ARDENS" FXTEST_INOS="tst/fxdatatest/test_duel_ui.ino tst/fxdatatest/test_duel_session.ino tst/fxdatatest/test_readcounter.ino tst/fxdatatest/test_stack.ino"`

**Demo** — Show the transition from B to A to progress and back on a real guided fight. Show the same controls on an ordinary gathering encounter without tutorial prompts.

<a id="packet-15"></a>

### 15 · Use the exact new creature and retain the lesson across SAVE

`CreatureGathererFX-mmgg.15` · cg-gameplay · FX · [Design](../design/detailed-design.md) §§4.2, 5.3–5.4, 7.1

**Prerequisites** `CreatureGathererFX-mmgg.14`

**Objective** — Make the post-catch prompt lead to COLLECTION, a real party replacement and a manual checkpoint that remembers the correct instance.

**Owned scope** — maps/world_map.json (stored and guide responses), src/engine/menu/CollectionMenu.cpp for demonstrated visibility or selection gaps, src/save/SaveController.cpp for actual snapshot defects only, tst/{collection_menu_test.hpp,beta_area_flow_test.hpp}, tst/fxdatatest/{collection_test.hpp,save_flags_test.hpp,beta_area_test.hpp,test_save_cuts.ino}.

**First failing case and regression coverage** — First fail on a duplicate-species swap or earlier checkpoint replay. Save before and after success. Verify unsaved completion is lost on earlier reload, saved completion persists, a refused add never sets it, swaps retain exact HP and a torn save recovers one whole checkpoint.

**Implementation and integration** — Use an authored stored response and returning guide text to teach B, COLLECTION and swapping. Keep exact party and outgoing HP. Prove use with the new stable slot even when two records share a species. Follow the existing manual checkpoint and reboot path. Do not encode tutorial completion in slot count or add a migration layer.

**Verification**

- FX candidate — `make gen && make doctor && make verify-generated`
- FX — `make testvm`
- FX — `make test`
- FX — `make test-beta-area && make test-generated-libs && make test-pack-parity && make verify-generated`
- FX — `make fxtest-compile-all`
- FX — `make ram`
- FX — `make fxtest-headless ARDENS="$ARDENS" FXTEST_INOS="tst/fxdatatest/test_collection.ino tst/fxdatatest/test_world_bag.ino tst/fxdatatest/test_save.ino tst/fxdatatest/test_save_cuts.ino tst/fxdatatest/test_save_flags.ino tst/fxdatatest/test_journal_boot.ino tst/fxdatatest/test_beta_area.ino tst/fxdatatest/test_stack.ino"`

**Demo** — Select the new record, replace a party member, take an action with it, SAVE and reboot. Show the party, HP, instance identity and ordinary subsequent deposit.

<a id="packet-16"></a>

### 16 · Script the boss challenge, immediate ending and replay-safe victory

`CreatureGathererFX-mmgg.16` · cg-gameplay · FX · [Design](../design/detailed-design.md) §§2, 4.2–4.4, 5.3, 7.1

**Prerequisites** `CreatureGathererFX-mmgg.15`

**Objective** — Complete the main-game area through a full-strength trainer, scripted loss recovery, one-time victory and an immediate SAVE prompt.

**Owned scope** — maps/world_map.json (boss and trainer_win), data/beta-area.toml for matched trainer data only, src/engine/{world/World.cpp,battle/BattleFlow.cpp}, src/vm/ScriptVM.cpp, tools/tests/beta-area_test.mjs, tst/{world_interact_test.hpp,beta_area_flow_test.hpp}, tst/fxdatatest/{beta_area_test.hpp,scripts_test.hpp}.

**First failing case and regression coverage** — First prove the real terminal win currently needs another interaction. Exercise loss, draw, retry, fresh-edge input, an unrelated trainer, one success, no ordinary loot, immediate ending, repeat press, reload, and high-address script fetch. Keep a deterministic weakened fixture clearly separate from a full-HP demonstration.

**Implementation and integration** — Resolve the current authored trainer row 24 to species 31 at level 8. Execute train only after restoring world motion. Move flag_beta_complete and the ending to the trainer_win handler. Remove direct boss tile, literal trainer branch and duplicated completion code. Re-interaction may repeat a reminder only. Keep the boss accessible without a hidden capture or evolution gate.

**Verification**

- FX candidate — `make gen && make doctor && make verify-generated`
- FX — `make testvm`
- FX — `make test`
- FX — `make test-beta-area && make test-generated-libs && make test-pack-parity && make verify-generated`
- FX — `make fxtest-compile-all`
- FX — `make ram`
- FX — `make fxtest-headless ARDENS="$ARDENS" FXTEST_INOS="tst/fxdatatest/test_scripts.ino tst/fxdatatest/test_beta_area.ino tst/fxdatatest/test_duel_session.ino tst/fxdatatest/test_save_flags.ino tst/fxdatatest/test_readcounter.ino tst/fxdatatest/test_stack.ino"`

**Demo** — Challenge at normal HP, defeat or recover, win and read the ending without another A interaction. Save and restart. Revisit the boss without a repeat battle or reward.

<a id="packet-17"></a>

### 17 · Rebuild the complete area through the editor and one production VM

`CreatureGathererFX-mmgg.17` · cg-producer · FX+Tools · [Design](../design/detailed-design.md) §§4.5, 5, 7.2, 8

**Prerequisites** `CreatureGathererFX-mmgg.7`, `CreatureGathererFX-mmgg.16`

**Objective** — Deliver the actual authored area from a matching desktop and CLI build. Remove any remaining transitional command or profile paths.

**Owned scope** — Tools crates/core/src/{builder.rs,lib.rs,fixtures.rs,writer/c.rs}, src-tauri/src/lib.rs only for residual export mismatch. FX Makefile, tools/check-world-script-profile.cpp, tools/tests/{world-script-profile_test.cpp,make-contract-test.sh,beta-area_test.mjs}, src/vm and generated mirrors. Scope is the final integration delta, no reimplementation. Limit editor and CLI edits to integration defects found while opening and re-emitting the final map. Update local docs on the selected profile and report the next release-pin boundary. Do not publish. The producer owns this integration. For a specific mismatch, delegate the isolated Tools repair to cg-tooling or the FX runtime repair to cg-gameplay before accepting the joined result.

**First failing case and regression coverage** — Start with a real guide or reward source-only edit and a bad input. Confirm deterministic matching generations, visible rejection, new content on device, no C++ change for the tweak, and high slot addresses. Restore the intended demo source in the candidate. Check coverage for every event and one side-effect owner per operation.

**Implementation and integration** — Open a disposable copy of the selected area and perform an actual edit and reopen. Compare generated slots, text, flags and headers with the CLI. Resolve only demonstrated integration gaps. Remove remaining old VM paths, temporary stop bodies and Make bypasses. Replace retired format-only tests with equivalent new contract coverage. Provide converted crossing scripts in a separate candidate patch if local Shellstone work is present. Never rewrite that working tree.

**Verification**

- Tools — `cargo test --locked -p cgfx-core`
- Tools — `cargo test --locked -p cgfx-app`
- Tools — `npm --prefix ui test && npm --prefix ui run build`
- Tools — `ui/node_modules/.bin/tauri dev -- -- --manifest "$FIXTURE"`
- FX candidate — `make gen && make doctor && make verify-generated`
- FX — `make test-world-script-profile && make world-script-profile-check`
- FX — `make testvm`
- FX — `make test`
- FX — `make test-beta-area && make test-generated-libs && make test-pack-parity && make verify-generated`
- FX — `make test-contracts`
- FX — `make fxtest-compile-all`
- FX — `make ram`
- FX — `make fxtest-headless ARDENS="$ARDENS" FXTEST_INOS="tst/fxdatatest/test_scripts.ino tst/fxdatatest/test_beta_area.ino tst/fxdatatest/test_readcounter.ino tst/fxdatatest/test_stack.ino"`

**Demo** — Show a script-only guide or opponent change in the actual editor, compile, demonstrate it on the normal cart and restore the approved content. Hand off the matched revisions and candidate CLI checksum.

<a id="packet-18"></a>

### 18 · Package and launch the ordinary one-area demo candidate

`CreatureGathererFX-mmgg.18` · cg-producer · FX · [Design](../design/detailed-design.md) §§7–8

**Prerequisites** `CreatureGathererFX-mmgg.17`

**Objective** — Assemble a reproducible local candidate for first-time players with controls, a clean save, a normal launch and paired release-quality evidence.

**Owned scope** — Session-owned build/reports/mmgg/18/ and the candidate packaging or short launch documentation only. Read docs/release-checklist.md and the Make run target. No remote publication, installer replacement, production pin change or personal-save writes. Preserve an explicit mapping from the candidate cart hash to each set of playtest notes. Any repackage must start with a new clean save.

**First failing case and regression coverage** — First show that a mismatched or edited artifact fails the recorded hash check. Run one settled gate on the matched inputs, verify suite accounting and actual stack limits. Launch from the package in an empty directory and verify a new game plus a second launch with the same manual save. Keep the prior control available.

**Implementation and integration** — Rebuild from the exact FX and Tools inputs. Record revisions plus dirty patch identities, generated mirrors, compiler SHA, flags, board library, selected assets and complete SHA-256 list. Include matched ELF/HEX and split FX data and clean save for Ardens, the single flashable cart and minimal controls. Make the participant save writable and unique. Preserve it over restart. Keep device setup and clue-free player instructions separate.

**Verification**

- FX candidate — `make gen && make doctor && make verify-generated`
- FX — `make test-beta-area && make test-generated-libs && make test-pack-parity && make verify-generated`
- FX — `make final-gate ARDENS="$ARDENS" && make suite-report`. Use `make run ARDENS="$ARDENS"` in the candidate for interactive proof.

**Demo** — Launch without developer shortcuts from the local package, complete the ordinary journey and reload. Record any unobserved steps as incomplete. Provide a local handoff and release-pin follow-up only if publication is requested.

<a id="packet-19"></a>

### 19 · Tune the first missed cue from observed fresh-player runs

`CreatureGathererFX-mmgg.19` · cg-producer · FX · [Design](../design/detailed-design.md) §§2, 7.1–7.3

**Prerequisites** `CreatureGathererFX-mmgg.18`

**Objective** — Deliver the playtested candidate and identify whether the player can learn and finish without coaching.

**Owned scope** — Candidate copies and observation report under build/reports/mmgg/19/, plus maps/world_map.json for a single evidence-backed prompt revision if needed. A separate scoped follow-up owns any combat, timing or economy change. Treat player observations as external evidence. No human observations means this remains open with usable package and evidence request. Do not repurpose the human-only implementation label.

**First failing case and regression coverage** — Check the ordinary build hash and controls-only instructions first. Aim for three participants and two unassisted completions with catch by minute five and a 15–20 minute intended run. Report actual timings, including faster runs. Mark missing human evidence pending. For any change repeat content checks, affected device proof, candidate packaging and final gate on the revised hash.

**Implementation and integration** — Prepare clean, independent participant saves. Use actual first-time players supplied by the owner, without contacting anyone externally. Record first win, deposit, stored catch, swap, new creature action, full-health boss, SAVE and reload, prompts and stalls. If a cue fails, change only that cue first and retest the matched candidate. When targets already hold, retain the proven cart and include the player-facing quick start. Never substitute agent guesses or scripted timings.

**Verification**

- FX — Run `shasum -a 256 -c SHA256SUMS` from the package. If content changes run `make test-beta-area && make testvm && make test && make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_beta_area.ino ARDENS="$ARDENS"`, then repackage and run `make final-gate ARDENS="$ARDENS" && make suite-report`.

**Demo** — Deliver a local demo with a clear run record and independent review. State which targets were met and the first unresolved player problem. Do not declare pacing accepted from deterministic tests.
