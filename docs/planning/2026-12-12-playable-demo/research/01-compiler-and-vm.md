# From authored script to device

Reviewed 2026-12-12 against the [agreed requirements](../idea-honing.md). Links to Tools assume sibling checkouts. This report describes the current system and identifies options for design.

## Authoring and compilation

```mermaid
flowchart LR
  UI[Map editor and script pane] -->|save_map| Map[GameMap JSON]
  UI -->|parse_script| Parse[Rust DSL parser]
  Map --> Store[Store and project manifest]
  Store --> Build[builder build_map]
  Build --> Parse
  Parse --> AST[Commands and bytecode]
  AST --> Slots[Chunk slots and indexed text]
  Build --> Headers[Flag and opcode headers]
  Headers --> Source[Firmware build]
  Slots --> Pack[FX packing]
  Slots --> Guard[Build profile check]
  Guard --> Source
  Pack --> Cart[FX image]
  Cart --> VM[Runtime script dispatch]
  Source --> VM
```

The [project manifest](../../../../cgfx-project.json) selects [world_map.json](../../../../maps/world_map.json). The [script pane](../../../../../CreatureGathererTools/ui/src/scriptPane.tsx) reports advisory syntax errors. In the [Tauri handlers](../../../../../CreatureGathererTools/src-tauri/src/lib.rs), `parse_script_impl` uses an empty locations map, while `compile_map_impl` loads the saved map and calls the shared builder. A snippet cannot validate references, whole-slot limits, overlap or game-profile support. Test a real saved project through both authoring and generation. Map-based named references require project context for reliable live diagnostics.

The [project builder](../../../../../CreatureGathererTools/crates/core/src/builder.rs) collects @location markers first, then executable NPC sources, then script objects. It concatenates commands by 8×4 chunk into 2,048 fixed 128-byte slots. Each populated slot includes its final 0xFF. Zero-filled slots are inert. Msg has opcode zero, so the first byte alone cannot identify an empty slot. The compiler keeps text separately with little-endian counts, offsets and lengths. Multi-byte command arguments use big-endian order.

On the inspected cart slots 0, 33, 34, 65, 66 and 67 use 31, 10, 4, 10, 16 and 10 bytes respectively including End. Slots 66 and 67 contain local Shellstone work. Spare bytes in one slot cannot rescue overflow in another. Adding a first-area event to a slot with a door must preserve the existing path, dispatch conditions and execution order.

The active path uses [script/mod.rs](../../../../../CreatureGathererTools/crates/core/src/script/mod.rs), [processor/ast.rs](../../../../../CreatureGathererTools/crates/core/src/processor/ast.rs) and the builder's own header emitter. A second [header emitter](../../../../../CreatureGathererTools/crates/core/src/writer/c.rs) and [parser](../../../../../CreatureGathererTools/crates/core/src/processor/script_parser.rs) exist. Audit their actual consumers and parity fixtures before changing the shared enum. Tauri also matches commands when serializing parse results. A parser-only change can break the editor build.

## What can ship today

| Property | Compact default | Full opt-in |
| --- | --- | --- |
| Commands | If, TpIf, Msg, End | Also TMsg, SMsg, Tp, SetFlag, UnsetFlag, ReadFlag, GiveItem |
| Execution | Forward pass over prevalidated data | Operand-boundary scan and up to 30 commands per run |
| Validation | [Host guard](../../../../tools/check-world-script-profile.cpp) checks command boundaries, jumps, valid ranges and text | [Makefile](../../../../Makefile) skips this guard on full opt-in |
| Trigger | A press at rest in the world | Same |
| Missing in both | Battle start, result events, successful deposit/capture feedback and interactive sequencing | Same |

The [interpreter](../../../../src/vm/ScriptVM.cpp) consumes ReadFlag's operand without exposing its value. If reads flags internally. GiveItem grants literal operands with inventory saturation and supplies no success branch. Neither provides reward-by-foe semantics.

**Branch hazard found by code inspection.** The parser accepts a single command per arm. The encoder writes a length to skip the then command and then appends the else command. Both runners can fall through from a true, nonterminal then command into else. Do not assume mutually exclusive arms. A focused compiler-to-VM fixture with distinct messages on true and false paths should precede reliance on else. A restricted initial language can reject this form or use independent guards with stable inputs.

**Flag references within a build.** The controller assigns IDs by first reference. Authoring a guide condition can renumber door and boss flags. Regenerate scripts, headers, packed data and fixtures together. Tests should consume names instead of historical bit positions. Start a fresh campaign when meanings change. See [progress and saves](03-progress-and-playability.md).

## Recommendation for design

Use the shared editor, compiler and [FX layout](../../../../fxlayout.toml) as the starting point. Prefer one validated shipping command set. The two VM profiles are comparison baselines. There is no requirement to maintain both, preserve opcode numbers, or load old scripts. Replace a command encoding when it simplifies event dispatch or fixes branch semantics. Define widths, effect results, guard behavior, branch limits and authoring diagnostics. Switching to full alone leaves the event and validation gaps open.

Run existing map fixtures in Tools, check the Tauri command projections, then regenerate through FX `make gen` with the matching compiler. Inspect generated mirrors together. Pair [host VM tests](../../../../tst/script_tests/action_test.cpp) with [packed device scripts](../../../../tst/fxdatatest/scripts_test.hpp) and [profile guard tests](../../../../tools/tests/world-script-profile_test.cpp). Include a cross-chunk target and a standing door in the same test map.
