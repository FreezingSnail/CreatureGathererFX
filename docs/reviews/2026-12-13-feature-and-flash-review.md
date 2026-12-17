# CreatureGathererFX architecture and program space

13 December 2026 · Shipping FX at `0bc78ec` · normal game, audio off · review for the revised lure loop

**Keep the game loop and the world/battle memory overlay. Make the Tools compiler do more of the work.** The best route to more game per byte is to replace the old capture system, compile static presentation and encounter decisions into FX data, and let the AVR execute a small set of operations. Keep story sequencing in authored scripts. Each additional NPC, hint or lure group should usually cost cart data alone.

## What fits today

| Resource | Observed | Remaining | What it means |
|---|---:|---:|---|
| Application flash | 27,232 / 29,696 B | **2,464 B** | 27,180 bytes of text and program data plus 52 bytes of initialized data. About 8.3% left. |
| Static SRAM | 1,871 / 2,160 B project limit | **289 B** | Physical SRAM is 2,560 B. The 689 B above static allocations also serves the stack. |
| Battle inside shared mode memory | 105 / 193 B | **88 B** | Battle-only space already allocated. The existing 191 B battle cap allows 86 B of growth without changing it. |
| Device test firmware | stack 29,674 B, beta area 29,624 B | **22 B and 72 B** | These can overflow first. They link instrumentation and serial support separately from the game. |
| Painted stack test | transition 426 B, save 337 B, menu 294 B | menu 75 B above the 219 B test floor | Measurements from the instrumented suite. Repaint on the new deepest menu and script paths. |

The framebuffer alone is 1,024 B. The separate 786,432 B FX image includes the save region. Removing cart sprites or packing empty script slots tighter does nothing directly for application flash. It may cost decoding code. Spend cart bytes when they let us delete firmware.

## Architecture assessment

| Boundary | Keep | Improve |
|---|---|---|
| [Frame loop](../../CreatureGathererFX.ino) and [modes](../../src/engine/ModeState.hpp) | One update, one render, one display transfer. World and battle reuse the same allocation. | Move mode-specific globals into their actual lifetime. Keep the world slot inaccessible during combat. |
| Tools → generated FX → [VM](../../src/vm/ScriptVM.cpp) | A single compiler and authored event model for map and battle. The fixed 128-byte slot makes lookup cheap. | The firmware currently checks the same authored operands as the compiler and packed profile. Let the compiler resolve lengths, jumps, presentation and lookup tables. |
| [World](../../src/engine/world/World.cpp) ↔ [battle](../../src/engine/battle/BattleFlow.cpp) | Small copied facts cross the mode boundary. Turns already distinguish player commitment, enemy response and result playback. | Current capture rules span the world, step, encounter, menu, session, renderer, reward and VM paths. Delete the old path as a unit. Put each new mutation in one place. |
| [Menus](../../src/engine/menu) | Cache visible rows on entry and scroll. Reuse the current glyph and sprite drawing paths. | Several large row caches live simultaneously although only one can be seen. Share storage before trying to unify every menu in code. |
| [Storage](../../src/save) | Stable instance IDs, explicit SAVE, checkpoint publication and tests for interrupted saves. | Once the content loop works, measure a direct 64-byte snapshot. The old checksum and compatibility work was already removed. |

The linked `main` and `run()` symbols are 5,818 and 5,474 B. They contain inlined work from many subsystems. Their sizes do not justify a new state machine. The same applies to `duelResolveRound` (1,686 B), `ScriptVm::runBody` (1,552 B) and `resetCursor` (656 B, including enemy decision work). Use these to find code to inspect. Measure the whole linked image to decide what to keep.

## Highest-value changes

### 1. Remove duplicate code and data before adding features

- **Level curve.** [LevelCurve.hpp](../../src/creature/LevelCurve.hpp) defines a header-local table. The shipping ELF contains three identical 64-byte copies at byte offsets `0x00ff`, `0x0166` and `0x01d2`. I compared all 32 entries of each against the cubes 0³ through 31³. **128 bytes are duplicate data.** Give the AVR one externally linked PROGMEM definition. Keep the existing lookup initially. Then try the cubic formula alone as a separate experiment. Include level boundaries and XP saturation. Verify one linked table and compare total flash.
- **Type matching.** [BattleSession.cpp](../../src/engine/battle/BattleSession.cpp) emits an 82-byte `duelActiveTypes` and [DuelView.hpp](../../src/engine/battle/DuelView.hpp) emits an 88-byte `activeTypes`. Both fold types and remove a duplicate after folding. Have simulation and presentation use one implementation. Test the wind/water and elder/spirit collapse and the single-type sentinel. A second experiment can generate already-folded dual types in Tools. Keep original type information for lure mapping and other authored uses.
- **Creature fields.** In the reviewed game sources `status` and `statMods` are cleared but have no gameplay readers. [Creature](../../src/creature/Creature.hpp) measures 9 B and its five live fields occupy 5 B. Removing those fields and their resets could return 12 B across the three-member party, plus smaller temporaries. Check host and arena fixtures. Reintroduce any future status as a battle effect when the game needs it.
- **Small follow-ups.** [GameState_t](../../src/engine/game/Gamestate.hpp) has four values yet the AVR dispatch loads two bytes. Try an explicit byte enum. Try calling the production RNG directly while retaining injected rolls for tests. The current adapter checks a zero bound twice. Verify the exact RNG sequence, including failed attempts that must consume no draw. Keep each experiment only if it wins overall.

### 2. Make the gameplay correction pay for part of itself

For [P03–P05 and P09–P11](../planning/2026-12-13-vxr9/implementation-plan.md), make the following ownership rules explicit.

- The **battle session** owns a GATHER attempt. Load the opponent's item and chance once at entry. A committed eligible action rolls once and changes the bag at most once. The renderer can replay the result without side effects.
- The **box** owns the exchange. A preview spends nothing. Confirming a stored choice consumes exactly one lure. A failed write preserves the item. The storage API owns the record and stable slot.
- The **scripts** own the guide gift, reminders, lesson, recovery and ending. No event-specific native branch for a named NPC or a tutorial opponent.
- Delete deposit-to-battle dispatch, pending lesson state, zone charge and decay, encounter bias, capture track and timer, capture result storage, automatic material on victory, and their dead event operands. Retain the base encounter distribution, XP, healing, boss and voluntary escape.

Historical linked builds show the old deposit lesson and its battle prompts increased the complete image from 26,940 B at mmgg.12 to 27,178 B at .13 and 27,306 B at .14. That **366 B increase** is a useful comparison point. Some capture code predates those builds and some presentation is still needed. It is not a forecast of recoverable space.

**Concrete cart trade.** [Encounter.cpp](../../src/engine/world/Encounter.cpp) scans up to eight zone descriptors, checks table spans and species, caches lure nibbles and can fetch an alternate table. Once the box owns offers, compare a direct 16-byte FX row per chunk. Ten species, minimum, maximum, signed level offset and presence fit with two spare bytes. Address it with a widened chunk ID shifted left four. At 2,048 chunks this uses 32 KiB of external data. The current eight 10-byte descriptors and five 12-byte tables occupy 140 B. Generating duplicate rows is attractive if one transition read replaces the search, validation and selection code. Keep the step roll, occupied-party average and level clamp. Benchmark the smaller alternative of a byte per chunk indexing a shared table too.

### 3. Use the compiler as the verifier and text renderer

**Script execution.** [The packed profile](../../tools/check-world-script-profile.cpp) already decodes instruction widths and validates guard skips. The AVR calculates widths again and carries guard state into the next iteration. For P06–P08 use the encoded skip on false and advance through fixed operands directly on true. Place opcode, length, flag range, allowed context, text index, page capacity and encounter-table checks in Tools and the independent host profile. Exercise malformed fixtures there. Remove duplicate shipping checks where those proofs exist. For the current eight-flag byte, also compare compiled flag masks with runtime bit shifting. Preserve a path to additional flag bytes when content grows.

Keep checks that implement observable game rules. An empty party, a fainted member, an unavailable item, a full stack, a refused storage write, an interrupted SAVE and a held button are all reachable through play. Tests should prove these behaviors on the game path. Invalid generated opcodes and impossible species IDs belong in build tests.

**Static dialogue.** The current 85-byte [DialogMenu](../../src/engine/menu/DialogMenu.hpp) holds six 8-byte popup descriptors, a count and 36 bytes of text. Only the script-text producer is used in the game sources. The VM checks a text index by reading the count, then the menu reads the count again plus offset, length and payload. Compare two compiler outputs using the same page IDs and authored multi-line command.

| Variant | Current 18-page example | Runtime |
|---|---:|---|
| Existing variable text | 573 B between text and scripts | Lookup and glyph rendering with a 36 B staging buffer. |
| Fixed 36-byte, space-padded pages | 648 B, +75 B | One indexed read, fixed two rows. Six 16-bit IDs plus count and text need 49 B, saving 36 B of resident data. |
| **Pre-rendered 128×24 panels** | 6,912 B, +6,339 B | Compile the exact opaque popup, including its background. At y=40 it occupies three full framebuffer pages. Stream 384 bytes to the last three rows of 128 bytes or reuse one existing blit. Six IDs plus count need 13 B, saving up to 72 B before extra cursor state. |

Try the pre-rendered variant first for static dialogue. Keep names, quantities and changing combat facts in the existing dynamic renderer. Verify pixel identity with the corrected polarity, first and final page, held A, and battle overlay ordering. Measure frame time and FX transfers. For menus still using glyphs, preserve the handling of spaces in [Text.cpp](../../src/lib/Text.cpp). The current glyph bounds check doubles as blank-space handling.

### 4. Put more features in the existing RAM

The shipping debug types show a 78 B battle session and 27 B battle UI, totalling **105 B**. The mode union is sized by the 193 B world. Exploit this gap before shrinking battle state.

- Put the existing 41 B battle item picker into the battle arm. That gives a 146 B battle arm, still 45 B below its cap, and can release 41 B of standalone SRAM. A compact battle text queue can fit beside it if needed. The world script buffer overlaps live battle fields and must stay out of use.
- Alternatively share a cache across the 41 B world bag, 41 B battle picker and 40 B lure row arrays. The raw storage difference is **81 B** before any extra state. These are overlapping options. Do not add 41 to 81. Preserve root selection and persistent flags outside the reused rows.
- Keep the collection's party and list row caches mutually exclusive. Cache the currently selected incoming identity before rebuilding rows. Avoid a second large party-name buffer.
- The [save snapshot](../../src/save/SaveFile.hpp) is 96 B, with 33 reserved trailing bytes. A 64-byte development format could release 32 B and remove the second snapshot transfer in [Compaction.cpp](../../src/save/Compaction.cpp). The scratch array is also used for eight store records per write. Use it as a separate measurement, never alias it with live snapshot input. Keep atomic publication, interrupted-save coverage and stable party identity. No migration is required for this development build.

## How to use this review

1. First measure the single level table and shared type helper separately. Keep the current feature work moving. Split the near-full device fixtures by scenario before adding new scenarios. Preserve the actual deepest call chains in stack measurements.
2. Integrate capture removal with the revised draw and box mechanics. Compare the direct encounter rows and the compact script/text representations while the formats are already changing.
3. Reuse menu RAM where the next feature needs it. Leave deeper save changes until a measured resource need warrants them. Avoid a repository merge, a new framework, or a generic event bus as size work.
4. Compare each change with the previous linked normal build, same data and flags unless the format itself changes. Record flash, static SRAM, painted stack, frame and FX-read results. A smaller test sketch alone earns no game bytes. A content-only change should ideally leave the shipping HEX identical.

### Evidence and limits

Read-only review of the FX game, its sibling compiler and existing build artifacts. No new firmware variants were built. Code and data sizes describe the observed binary. Savings from a changed build remain estimates until relinked. The 2026-11 audits describe earlier builds.

- Reviewed ELF SHA-256 `5631914048553326621bcd782497c6023a334c65f55a36f6c1d7102ee13663cd`. The shipping HEX matches the playtest launch HEX (`37955582…`). The regenerated FX cart is `0ca5d963…`. Use the paired artifacts for reproduction.
- Local reports under `build/reports/vxr9/00/` include `report.md`, `logs/fx-ram.log`, `logs/fxtest-headless.log` and `logs/fxtest-spike-beta.log`. The three recorded suites passed 76, 37 and 13 checks respectively for beta area, read counter and stack. These are existing results.
- To inspect the same build with the board toolchain on PATH, check the hash before using the shared lane. Compare subsequent variants with the [project workflow](../dev-flow.md).

```sh
elf=build/reports/mmgg/lane/CreatureGathererFX.ino.elf
shasum -a 256 "$elf"
avr-size -A "$elf"
avr-nm -C -S --size-sort -t d "$elf" | grep -E 'LEVEL_EXP|[aA]ctiveTypes|bagMenu|itemPicker|dialogMenu|modeState'
avr-objdump --dwarf=info "$elf" | grep -A1 -E 'DW_AT_name.*: (BattleSession|BattleUi|BattleMode|WorldTransient|ModeState)$'
```
