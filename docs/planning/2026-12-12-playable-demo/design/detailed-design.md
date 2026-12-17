# Scripted first area for CreatureGathererFX

**Approved for implementation planning · 2026-12-12**

Target the ordinary Arduboy FX game. Use this document for design contracts and Beads for live execution status. No gameplay or compiler changes have been made by this design.

## 1. Overview

A new player wins a wild duel, earns a lure, deposits it and learns GATHER in a real battle. They add their catch to the party, use it, defeat the local trainer and save. On reboot the catch and victory remain, and the lesson stays complete.

An author owns that journey through scripts in the existing map editor. The firmware runs short event handlers on transitions and provides small operations such as healing, opening a picker or starting a trainer battle. It never resumes an interpreter suspended across a battle. Use a single validated shipping VM. Retire superseded paths once their behavior has a working replacement.

**First playable checkpoint.** Talk to the existing guide from any side without triggering a nearby door. Change the response in the editor, regenerate and verify the change on the same map. Next prove one connected path from an ordinary win through script-selected rewards, a guided battle and a stored creature. Review that path before expanding presentation or content.

## 2. Detailed requirements

### Confirmed by the owner

| ID | Player or author outcome | Acceptance |
| --- | --- | --- |
| R1 | One area in the main game | Ordinary new game, normal encounter and growth rates, no special demo build. First capture within five minutes and an intended 15–20 minute total run. |
| R2 | Battle first | Start with the existing three level-3 starters and empty bag. Learn ordinary duels, win a lure and learn where to use it. Gardening remains a renewable alternative. |
| R3 | Guided gathering | A successful deposit before lesson completion guarantees a suitable foe. Teach B, selecting GATHER with A and repeating as progress rises. Failure leaves the lesson available. |
| R4 | Real completion | Only a successfully stored catch completes the lesson. Manual SAVE persists it with the collection. Loading an earlier checkpoint restores the earlier state. Later encounters use normal rules. |
| R5 | Payoff | Swap the catch into the party and use it in a duel. Defeat a full-health boss, see the ending, save and reload. First evolution is optional. |
| R6 | Script ownership | The author controls interactions, guide, tutorial, retry, rewards, garden, deposit, rest, encounter choice, boss, recovery, ending and save prompts. Changing event decisions requires no C++ source edits. |
| R7 | Development builds | Syntax, opcodes, flag IDs, data and save formats may change together. Supply matching firmware, cart and blank save. Support for old development builds is out of scope. |

### Initial choices to verify during implementation

- Move fresh start and defeat return from (11,5) to (12,4). The existing camera then includes the box, plot, rest and guide. Use a recognizable rest landmark. Preserve walkability, zone coverage and guide collision.
- Treat the first successful deposit as the start of a guided encounter, including a deposit earned through gardening. Play the instructions, then start the duel without waiting for a random roll. Keep normal HP, item costs, choices, fainting, progress and escape. Start testing with species 9 at level 3. Confirm suitability on hardware-sized UI with both available tiers and the actual party before accepting that tuning.
- A failed guided attempt consumes its deposited lure and ends that active zone. Point to rest and another ordinary win. A successful attempt leaves any remaining normal zone charge usable. No free heal, forced success or automatic save.
- The intended route includes a swap and a battle with the catch. Prove both during playtesting. Keep the boss accessible without adding a hidden progress lock. A victory immediately shows the ending and how to save. Re-interaction cannot repeat the reward or start another fight.
- Keep the local Shellstone edits separate. Use an isolated one-area control from FX `fdd59c7` with matching generated artifacts. Preserve the working map, local tools changes and existing evidence. When integrating against the edited tree, express its two crossing rules through the same handler contract and retain their tests. No expansion is part of the demo.

## 3. Architecture overview

### Authoring and runtime

```mermaid
flowchart LR
  E[Map and script pane] --> M[GameMap JSON]
  M --> C[Rust project compiler]
  A[Area and reward data] --> C
  C --> H[Generated symbols and event fixtures]
  C --> P[Slot and text binaries]
  P --> V[Host profile validator]
  P --> F[FX packer]
  H --> B[AVR build]
  V --> B
  F --> D[FX cart]
  B --> R[Main game]
  D --> R
  R --> W[World event dispatcher]
  W --> I[Bounded interpreter]
  I --> O[Native operations]
  O --> R
```

Keep [cgfx-project.json](../../../../cgfx-project.json), native [GameMap](../../../../../CreatureGathererTools/crates/core/src/model.rs), [area data](../../../../data/beta-area.toml), TSX properties and [FX layout](../../../../fxlayout.toml) authoritative. No second map, editor, scripting service or external runtime. Game content and firmware stay in FX. Rust, Tauri and the editor stay in Tools.

### Data flow across a battle

```mermaid
sequenceDiagram
    participant P as Picker
    participant W as World
    participant V as VM
    participant B as Battle
    participant S as Collection
    P->>W: Successful spend and active lure
    W->>V: Deposit event
    V-->>W: Messages and requested wild action
    W->>W: Restore motion and consume input
    W->>W: Wait for fresh dialog dismissal
    W->>B: Consume action and construct battle
    B->>B: Use resident cue selection and normal rules
    opt Gathered
        B->>S: Attempt record write while foe is resident
        S-->>B: Stored or refused
    end
    B->>B: Copy minimal result facts
    B->>W: Reconstruct world exactly once
    W->>V: Dispatch one outcome handler
    V-->>W: Effects and feedback
```

The [mode union](../../../../src/engine/ModeState.hpp) replaces world storage during combat. Inside the world, the 128-byte script slot also overlaps movement state. Copy the movement value before a slot read. Restore it before any reposition or mode change. Keep only small, owned values across boundaries. Do not retain VM pointers, references to combatants or a second script buffer.

### Component relationships

```mermaid
flowchart TD
    W[WorldEngine] -->|event and facts| VM[ScriptVm]
    VM -->|immediate effects| Inv[Inventory, plants and party]
    VM -->|text ID| Q[World dialog queue]
    VM -->|terminal request| W
    W -->|open| L[Lure picker]
    L -->|deposit result| W
    W -->|start after VM returns| BF[BattleFlow]
    BF --> BS[BattleSession and battle UI]
    BF -->|commit catch| ST[Creature store]
    BF -->|outcome after world restore| W
    W --> CM[Collection menu]
    CM -->|manual SAVE| SC[SaveController]
    SC --> ST
```

## 4. Components and interfaces

### 4.1 Authoring contract

Use `npcs[].script` and `scripts[].script` on the existing map. Each executable source has one header followed by a linear list of commands. An NPC or object with an exact `@name` remains a location marker. A handler can reference a marker as a coordinate operand. Markers never fire. Use the existing script pane to edit each handler. Global script objects live at an editor anchor on the map. Their header determines dispatch, independent of anchor position. Give global objects a visible event name in the existing selection UI, including overlapping anchors.

Proposed grammar below. Commands use semicolons as DSL delimiters. Keywords are lowercase. Unsigned integer literals are decimal. A flag is a symbolic `flag_...` identifier. Text is printable, supported ASCII between braces. An optional `|` requests a line break. Reject overflow and unrenderable glyphs. No callbacks expressed as executable text.

```text
source     = "@name" | "on" event ";" statement+
event      = "face" | "stand" | "start" | "deposit" | "wild_win"
           | "stored" | "refused" | "missed" | "defeat" | "trainer_win"
statement  = ["if" predicate] operation ";"
predicate  = flag | "!" flag | "ok" | "!ok" | "trainer" id
           | "stage" plot stage | "guided"
operation  = "say" text | "set" flag | "clear" flag | "stop"
           | "warp" point | "heal" | "picker" | "train" trainer
           | "wild" species level cue | "clear_lure"
           | "plant" plot | "harvest" plot | "material" | "heals" | "xp"
point      = x y | "@name" | "start"
cue        = "none" | "gather"
```

Each `if` guards exactly the next single operation. Evaluate it against the current state at that instruction. No else, fallthrough between handlers, jumps into operands, backward jumps, loops or nested branches. Use a guarded `stop` to return early. A false guard skips the complete operation. Check parsed and compiled behavior for both paths. The end of the handler is an implicit return.

### 4.2 Dispatch table

| Trigger | Fact source and time | Execution rule |
| --- | --- | --- |
| face | Fresh A at an idle world tile, exact faced coordinate | Valid neighboring source cells only. Compile the handler into every possible player chunk, deduplicating chunk IDs. |
| stand | Fresh A while standing on the exact source | For existing doors and gates. One source-chunk copy. A matching stand takes priority over face, including a closed gate. Reject conflicting same-key handlers. |
| start | Ordinary new game after seeding party and initializing WORLD | Once per new campaign. Loading a checkpoint skips this event. |
| deposit | Picker reports a real successful inventory spend | End picker input before dispatch. A failed spend or cancel stays in the existing picker flow. Successful spend closes the picker once. |
| wild_win | Win against an ordinary wild, outside a lure battle | Provide defeated species and level. Grant material, heals and XP exactly once through script operations. |
| stored / refused | Gathered and actual storeAdd result true / false | Mutually exclusive. Neither grants KO loot. Refusal cannot complete the lesson. |
| missed | Gatherable battle ends with enemy KO, Fled or Escaped | No loot or completion. Plain wild escape or flee needs no handler. |
| defeat | Lose or Draw in any battle | Takes priority over missed. Run once before accepting new world input. Preserve occupied-party heal and safe return. |
| trainer_win | Trainer win | Provide trainer ID. Reject unknown IDs at authoring time. No ordinary rewards. |

Use the [existing arena and test callbacks](../../../../src/engine/battle/BattleFlow.cpp) as distinct consumers. A callback that owns a transition must not also run the ordinary world result handler. Preserve callback-specific state and verify existing harnesses. Keep the real storage operation before battle teardown. If visible success can precede its result, defer definitive catch confirmation to the world response or use a neutral battle caption.

### 4.3 Operations and effect results

| Operation | Contract |
| --- | --- |
| say | Queue one validated text ID for the world. Existing queue capacity is six. Reject any possible seventh entry. |
| set / clear | Mutate the generated flag immediately. No implicit saving. |
| stop | End this event without another action. |
| warp | Terminal request to reposition after restoring motion. Resolve start from the area contract. Update position, property window and encounter cache exactly once. |
| heal | Restore occupied members only. Preserve boxed HP. |
| picker | Terminal request to open the shared lure picker. No item spend until A confirms. |
| train | Terminal request to start an authored trainer by index using the existing trainer loader. |
| wild | Terminal request valid only on deposit. Pass species, level and cue choice. Read the deposited lure rate before entering battle. No extra item spend. |
| clear_lure | Clear active zone state. Never remove a second item. |
| plant | Start an empty plot at stage 1. Leave other stages unchanged. Growth ticks remain native. |
| harvest | Try the generated harvest reward for a mature plot. Return success only on actual addition. Reset to planted on success. Retain maturity on full bag. |
| material | Try the generated species-specific lure grant using the defeated species fact. Return whether quantity actually increased. Respect saturation. |
| heals | Grant the existing authored heal drops with their individual caps. |
| xp | Apply normal level-based gain to living eligible slots through the existing store and evolution path. No XP if a write for that member fails. |

Only harvest and material write the transient boolean `ok`. A handler starts without a result. Reject `ok` and `!ok` on a path where no result has been produced. A conditional that skipped the producing operation does not define it. Preserve it through say and flag operations. Disallow ambiguous repeated grants of the same kind along one path. Use the existing inventory helpers and generated reward tables. Event eligibility and order belong to the scripts.

### 4.4 Runtime handoff

- [World.cpp](../../../../src/engine/world/World.cpp) dispatches only at defined edges. Remove the first-area special cases for rest, boss, plot and box as their scripts take over. Keep collision, movement and presentation separate. Generate the guide sprite location, solid cell, plot index and spawn constants from authored data where the firmware needs them. No duplicate coordinate literals in gameplay branches.
- Dispatch reads one slot, saves and restores movement, and yields at most one four-byte request `{kind, a, b, c}`. Use bytes for each field. Reposition, picker and trainer requests act after dispatch. Wild with queued instructions waits for dismissal in WORLD. Only that case needs a resident pending action. Clear it before entering battle. While pending, block steps, root menu, another interaction and saving. The final dismissal consumes its own edge. The next battle choice requires fresh input.
- [BattleFlow](../../../../src/engine/battle/BattleFlow.cpp) copies result kind, defeated species or trainer ID, level and cue mode by value before destruction. Use a four-byte local result, with code identifying the global slot. Rebuild WORLD once, restore state, then dispatch or defer the copied result to the next world update if stack measurements require it. Never restore world motion into a live battle. Preserve non-world callback ownership.
- [BattleMenu](../../../../src/engine/battle/BattleMenu.cpp) and [BattleScene](../../../../src/engine/battle/BattleScene.cpp) receive a cue byte for the current battle only. `gather` selects a presentation sequence. Show B on the choice page beside the existing action cue, mark the GATHER row with A when selected, and repeat the B cue while the track is incomplete. Preserve the progress bar, HP, cursor, back navigation, escape, items and attack choices. Hide cues in feedback, on other rows and when inactive. The script selects this sequence and authors its explanatory text. The renderer owns positions and button glyphs. No per-round script read.
- [StepEvent](../../../../src/engine/world/StepEvent.cpp) continues normal random selection on ordinary steps. The first guided battle starts directly from the deposit transition. An unsuccessful guided battle clears the zone through its outcome script. After completion, all deposits use the existing zone tables and charge rules.

### 4.5 Tooling ownership

In Tools, extend [script/mod.rs](../../../../../CreatureGathererTools/crates/core/src/script/mod.rs), [processor/ast.rs](../../../../../CreatureGathererTools/crates/core/src/processor/ast.rs) and [builder.rs](../../../../../CreatureGathererTools/crates/core/src/builder.rs) together. Use one definition for opcode numbers and generated header emission. Inventory other Rust matches and consumers, including the secondary writer, fixture emitter and Tauri command rendering. Migrate or retire superseded project paths. Keep unaffected table, art and solver behavior intact.

The [Tauri parser](../../../../../CreatureGathererTools/src-tauri/src/lib.rs) must accept the current unsaved marker list and selected object context from the map editor. Attribute diagnostics to source object ID, line, column and affected chunk or global slot. Keep [inline feedback](../../../../../CreatureGathererTools/ui/src/scriptPane.tsx) advisory. Project compilation validates the complete map, checks global uniqueness, expansion and references, then writes artifacts only after validation succeeds. Test save/reopen of NPC, script and marker sources without losing unrelated fields.

FX owns [generation and gates](../../../../Makefile), the [profile validator](../../../../tools/check-world-script-profile.cpp), generated mirrors and all runtime changes. Use the same profile in CLI generation, editor project compilation, firmware and tests. Remove the full-profile validation bypass from the final path. No silent fallback to an old compiler.

## 5. Data models

### 5.1 Slot format

Reuse the existing scripts.bin field and indexed text.bin. The following is the **proposed replacement wire format**. Numbers are decimal unless prefixed 0x. Generate shared constants. Keep all slots 128 bytes. Widen slot number to 24 or 32 bits before multiplying by 128.

| Slot | Source | Layout |
| --- | --- | --- |
| 0–2047 | Player chunk, computed as 32 × floor(y/4) + floor(x/8) | Sequence of local records followed by byte 0. Each record has a tag (1 stand, 2 face), target x, target y, body length, then that many body bytes. Stand records come first. Use deterministic y, x order within a tag. |
| 2048–2055 | start, deposit, wild_win, stored, refused, missed, defeat, trainer_win in that order | One body beginning at byte zero per slot. Require one source for each event in the demo project. No record header. |
| All | Generated | A body ends with opcode 0. Length includes the terminator. Remaining slot bytes are zero. Empty local slot is all zeros. |

Total 2,056 × 128 = 263,168 bytes on FX, an increase of 1,024 external bytes before alignment. The existing 128-byte scratch space suffices. Keep the 2,048-chunk **map** constant independent from the script slot count. Local records store the original interaction coordinate even when duplicated into a neighbor. Enumerate the four in-bounds orthogonal neighbors of a face target, then deduplicate their chunk numbers. No dependency on dynamic occupancy or legacy collision grids. Stand uses only the owning chunk. Compare against the actual faced or standing coordinate on A. Stop after the first match.

Keep the current little-endian text count, offsets and length fields. Each say stores a big-endian 16-bit text index. With an explicit break, pad the first line to 18 glyphs. Without a break accept a single line of at most 18 glyphs. Each line must fit its native width, with at most 36 total bytes. Reject unrepresentable offsets before narrowing. Use the existing world dialog queue.

### 5.2 Command encoding

Every operand is one unsigned byte except the say index. Conditional guards prefix exactly one ordinary instruction. Skip is the encoded byte length of that instruction, including its opcode. Compare false skips exactly that many bytes. The validator rejects a guard before another guard or End.

| Code | Form | Payload in order |
| --- | --- | --- |
| 0 | End | None |
| 1 | say | text index high, low |
| 2 / 3 | set / clear | flag index |
| 4 | stop | None |
| 5 | warp | x, y after resolving marker or start |
| 6 / 7 | heal / picker | None |
| 8 | train | trainer row |
| 9 | wild | species, level, cue (0 none, 1 gather) |
| 10 | clear_lure | None |
| 11 / 12 | plant / harvest | plot index |
| 13 / 14 / 15 | material / heals / xp | None |
| 16 / 17 | if flag / if !flag | flag index, skip |
| 18 / 19 | if ok / if !ok | skip |
| 20 | if trainer | trainer row, skip |
| 21 | if stage | plot index, stage, skip |
| 22 | if guided | skip |

Generate flag indices deterministically from all handlers before duplicating records. Sort symbolic names lexically, emit the matching bindings and size the array by the ceiling of count/8. Current [save snapshot](../../../../src/save/SaveFile.hpp) reserves eight bytes, so accept up to 64 flags. Validate against the declared count. Never hardcode former bit numbers. Keep save format v3 if unchanged. Give each new incompatible campaign a clean save. No old-save translation.

Example fixture with text index 0, guide at (16,4) and only `say {Hello};` in its handler. In every applicable otherwise-empty slot the first nine bytes are `02 10 04 04 01 00 00 00 00` in hex. That includes the body terminator and local-list terminator. A global handler `if flag_done stop; heal;` with flag index zero encodes `10 00 01 04 06 00`. Test both flag values. The compiler, validator, host runner and packed device fixture should agree.

### 5.3 Event content for the first area

Each row below is one authored source. Lines in the following code block correspond to separate map objects. Text is proposed copy, subject to in-game review. The numeric trainer row 24 is the current [opponent data](../../../../src/fxdata.h) for species 31, level 8. Resolve or confirm that match against the area contract at compile time. Do not move the literal into firmware.

| Object | Trigger and location |
| --- | --- |
| Guide | Face (16,4), existing visible solid NPC |
| Rest | Face (10,4) |
| Box | Face (9,2), existing deposit art |
| Plot | Face (14,2), plot 0, existing stage sprites |
| Boss | Face (21,9) |
| Door and return | Stand (12,7) and (12,9), existing marker destinations |

```text
on face; if flag_caught say {Try your catch|Go southeast}; if flag_caught stop; say {Win a wild duel|Use lure at box};
on face; heal; say {Party rested};
on face; picker;
on face; if stage 0 0 plant 0; if stage 0 1 say {Growing}; if stage 0 1 stop; if stage 0 2 say {Growing}; if stage 0 2 stop; harvest 0; if ok say {Lure picked}; if !ok say {Bag full};
on face; if flag_beta_complete say {You won|B then SAVE}; if flag_beta_complete stop; train 24;
on stand; warp @beta_gate;
on stand; warp @beta_door;
```

Keep the project's location markers. Convert the dormant slot-zero fixture to equivalent guarded stand records at its two actual source cells. Keep unreachable fixtures distinct from playable events. On the local crossing branch also convert the conditional stand at (20,10) and return at (24,10). Preserve their destination names, the completion condition and walking isolation.

Global handlers in slot order follow. The ordinary-win handler reports the actual material outcome only once for onboarding. Later ordinary wins still execute rewards. `flag_told` limits repeated instruction. `flag_caught` alone controls the tutorial.

```text
on start; say {A picks an attack|Win a lure};
on deposit; if flag_caught stop; say {B opens actions|A picks GATHER}; say {Repeat to fill|the gauge}; wild 9 3 gather;
on wild_win; material; heals; xp; if flag_told stop; if flag_caught stop; if !ok say {Check your bag}; if !ok stop; say {Lure won|Use A at the box}; set flag_told;
on stored; if flag_caught stop; set flag_caught; say {Caught  Press B|Open COLLECTION}; say {Swap in your catch|and try a duel};
on refused; if guided clear_lure; say {Catch not stored|Check space  SAVE};
on missed; if guided clear_lure; if guided say {Rest  Win a lure|Try the box again};
on defeat; if guided clear_lure; heal; say {Party recovered|Try again}; warp start;
on trainer_win; if trainer 24 set flag_beta_complete; if trainer 24 say {You won the area|B then SAVE};
```

These examples are the proposed content contract. The installed compiler does not yet parse them. Reserve the name `guided` for the selected cue mode in the completed encounter, independent of the current value of a progression flag. Declining to spend an item, an expired zone, a missed attempt and a refused write are distinct states.

### 5.4 Save and progression semantics

```mermaid
stateDiagram-v2
    [*] --> Learning
    Learning --> Learning: Ordinary fight or gardening
    Learning --> Guided: Successful deposit
    Guided --> Learning: Loss, draw, escape, KO of foe, flee or refusal
    Guided --> Normal: Store addition succeeds
    Normal --> Normal: Later deposits and captures
```

The diagram expresses the first-catch lesson. Boss completion is independent. Persist the actual collection, party assignments and HP, inventory, plants, location and generated flags through [SaveController](../../../../src/save/SaveController.cpp). Keep active lure, action requests, dialogs and battle prompts transient. Never allow a manual checkpoint in the middle of a script, request or result transition. The ordinary world root menu owns saving. Completing a script does not publish a save. Reload before and after manual SAVE must reflect precisely the last published state. The full collection must never trigger success text or lesson completion on a refused add.

## 6. Error handling

Validation happens on the host. The AVR executes trusted, bounded bytes. Distinguish an invalid project from a valid player action that cannot currently succeed.

| Condition | Required behavior |
| --- | --- |
| Missing or duplicate global, duplicate local key, bad marker, coordinate, area binding, flag capacity, illegal command context, unrenderable text, overlong line or slot | Fail generation with the source object, event, offending value and affected slot. Retain the last known good artifacts. Show the same diagnostic through the editor. |
| Truncated body, invalid tag, malformed guard, invalid text index, bad length or missing terminator in a generated candidate | Independent FX guard rejects the candidate before firmware build. Exercise packed-data agreement too. No hidden full-VM bypass. |
| A press unrelated to the target, A held across dismissal or B held across return | No unrelated action or repeated input. No movement while the picker, dialog, result handoff or save owns the frame. |
| Empty box picker, cancel, missing item or capacity refusal | Spend nothing on refusal and never start a guided battle. Keep the plot mature if harvest cannot add. Tell the player what they can do next. |
| Gatherable foe knocked out, flees or player escapes | No ordinary reward. Guided failure clears the active charge, points to retry and leaves completion false. A fresh deposit can start another lesson. |
| Party exhausted or draw | Invoke defeat once, heal occupied slots and return safely. No success, boss flag or extra interaction on the return edge. |
| Capture refused by full store, pending index or journal | No completion or false success. Keep existing instances intact. Explain storage failure. Allow the normal SAVE action to compact when appropriate. Do not promise a slot is available. |
| Interrupted manual save | Last complete checkpoint is recoverable. No duplicate grants or event replay on load. Loading a save made before the lesson succeeds allows another guided attempt. |

**Command legality.** Face and stand are local only. Restrict material, heals and xp to wild_win, wild to deposit, trainer predicate to trainer_win, guided predicate to missed, refused or defeat, picker and plot commands to face, train to face or stand, and warp to face, stand or defeat. Only wild may wait behind queued text before battle. Warp may carry a queued recovery message into the restored location. Reject picker or train after a message and unconditional commands after a terminal effect. Context checks must traverse guarded commands. Validate the demo's required recovery, reward and retry behavior with content fixtures rather than encoding story rules in the generic interpreter.

## 7. Testing strategy

### 7.1 Evidence per player outcome

| Outcome | Permanent coverage | Demonstration |
| --- | --- | --- |
| Author an event | Rust parser and byte fixtures, whole-map fanout and slot overflow, advisory and compile diagnostics, Tauri projection and UI save/reopen | Edit a marker-based target or response in the actual project. Rebuild a candidate through the same CLI used by FX. |
| A addresses exactly one action | Host world interaction cases and [Ardens scripts](../../../../tst/fxdatatest/scripts_test.hpp) for four approaches, wrong direction, shared slot, standing door, held A and boundary cells | Reach guide from west and north. Verify the door and return still work. |
| Obtain a lure | Real ordinary win with generated foe material, healing drops and XP once. Verify no double grant across result dwell, trainer outcome, escape or replay. Empty picker and harvest refusal retain state. | Fresh player wins, identifies the box and can also mature and harvest a plot at shipping cadence. |
| Guided gathering | Record actual A/B edges, cursor, progress, costs, selection, faint promotion, defeat, retry, failed storage, success and normal next deposit. Prove the last dialog edge cannot choose an attack. | Earn a tier-2 lure and complete three successful gathers. Separately verify a harvested tier-1 lure in five successful gathers against the proposed foe. Test injured leads and viable reserves. |
| A persistent teammate | Test duplicate species by stable instance slot, actual addition, exact current HP through swap, next battle use, save, clean boot and interrupted write. | Use the captured instance to take a combat action. Verify that instance and tutorial state after reload. |
| Area payoff | Trainer loss, draw, retry, victory, one-time flag, immediate ending, re-interaction, save and reload. Preserve local crossing conditions if present. | Win an ordinary full-health fight, see the ending without a second A interaction, manually save and restart. |

The deterministic suites prove mechanics. An independent playtest on the same normal cart measures discovery and time. Proposed sampling is three first-time players given controls only. Record first win, deposit, successful capture, swap, action with the new creature, boss victory, save and reload timestamps, plus the first hint the player missed. Aim for at least two unassisted runs meeting the pacing target. Report actual timings even if faster. Never treat a simulated time, forced encounter, weakened boss, development profile or screenshot as proof of ordinary completion.

### 7.2 Native checks and integration

Use the [development workflow](../../../../docs/dev-flow.md). Choose checks by touched paths. Bind one writer to the packed image and AVR build directory. Tools agents can run isolated Rust and UI checks while FX agents work on independent code. Preserve the local compiler source edits and avoid replacing installed apps.

| Scope | Commands from the named repo |
| --- | --- |
| Tools core and desktop | `cargo test --locked -p cgfx-core`, `cargo test --locked -p cgfx-app`, `npm --prefix ui test`, `npm --prefix ui run build` as applicable. Include the actual Tauri round trip for editor work. |
| FX generation | Put the matching candidate CLI first on PATH in a clean candidate tree. Verify identity, then `make gen`, `make doctor`, `make verify-generated`, `make test-world-script-profile`, `make test-generated-libs`, `make test-pack-parity` and `make test-beta-area` as applicable. Do not hand-edit generated files. |
| Runtime | `make testvm`, `make test`, then `make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_scripts.ino ARDENS="$ARDENS"`. Run affected beta, read-counter, world, duel, collection and save sketches with `make fxtest-headless FXTEST_INOS="..." ARDENS="$ARDENS"`, substituting actual paths. |
| Shared fixtures or gate changes | `make fxtest-compile-all` for shared fixtures or device headers. `make test-contracts` for Make, gate, runner or CI changes. |
| Candidate acceptance | `make run ARDENS="$ARDENS"` on the ordinary cart. Run `make final-gate ARDENS="$ARDENS"` once per settled integration and `make suite-report` for that run. Check contents against the exact cart hash and keep the matching firmware and clean save. |

Use a release-pin checkpoint only when updating the pin. The [current lock](../../../../tools/toolchain.lock) predates the proposed language. A candidate compiler, pin and published release are different states. Coordinate release preparation across Tools and FX and keep publication under explicit owner authority.

### 7.3 Resource evidence and stop conditions

The [paired measurements](../research/04-measurements-and-handoff.md) used the current working cart. Repeat the baseline on the isolated one-area build before claiming deltas. Compare identical authored inputs, board, libraries, optimization flags and audio setting. Set an absolute serial-capable Ardens path. On this host the sketchbook copy of Arduboy2 lacks delayByte. The research report documents how to select the bundled copy per command without changing the installation.

| Budget | Acceptance |
| --- | --- |
| Program flash | At most 29,696 B. Record full ELF before and after each change affecting firmware. |
| Static RAM | At most 2,160 B under the project gate. No second 128-byte slot or suspended script stack. |
| Stack | Paint the deepest event-to-reward, defeat, dialog, menu, save and battle handoff paths. Retain the project reserve of about 150 B effective headroom and all existing stack gates. |
| Frame and bus | Native 128×64, 1bpp, 52 fps. Exercise worst transition timing against the roughly 19.2 ms frame interval. No added per-frame or ordinary-step metadata reads. Count transition lookups separately from raster transfers. |
| Slot and text | Enforce 128 bytes after duplication, branch and queue bounds, text frame sizes and packed address correctness including high 24-bit slots. |

A budget breach calls for a measured smaller implementation of the same event behavior. First remove duplicated interpreter paths, redundant checks already proved on the host, unused opcodes or temporary state. Keep the smallest passing design. Report the exact deficit before changing gameplay scope.

## 8. Appendices

### A. Technology choices

Use the existing Rust compiler, Tauri editor, one generated C++ command table, the shared FX script and text fields, and native AVR operations. No new editor, asset generator or embedded general-purpose language. The script sequences remain readable in the existing map document. All game-specific gating stays in authored content. Normal input, store transactions and timing remain reusable engine responsibilities.

### B. Research findings and confidence

- [Compiler and VM](../research/01-compiler-and-vm.md). Current compact commands cannot express the required operations. The full interpreter still needs event dispatch and shares the existing branch hazard. One guarded instruction keeps control flow explicit.
- [Event boundaries](../research/02-event-boundaries.md). Compile-time fanout solves the guide boundary while preserving one slot read. Movement and battle share storage. Return the request before replacing either object.
- [Progress and playability](../research/03-progress-and-playability.md). Completion depends on the collection write. Two-line messages and the B action page constrain the lesson. The farm route and battle route have different action counts.
- [Measured costs](../research/04-measurements-and-handoff.md). Compact occupied 25,818 B, full 26,550 B, both with 1,863 B static RAM. The new VM has no measured cost yet. The existing 301 B painted menu result cannot substitute for new path measurements.
- Static sizing of the proposed sources gives local slots 1, 2, 33, 34, 65 and 66 lengths of 63, 19, 36, 19, 9 and 18 bytes respectively. This excludes dormant and crossing content. The eight global bodies use 4, 15, 25, 13, 7, 9, 11 and 12 bytes. These are encoding calculations pending compiler verification.

### C. Alternative approaches

| Alternative | Evaluation |
| --- | --- |
| Enable the existing full interpreter | Measured +732 B and the current build bypasses profile validation. Still lacks battle results and interactive effects. |
| Resume scripts across modes | Requires a continuation, lifetime and replay protocol. The demo can express each decision as a new event. |
| Read a second slot whenever A crosses a boundary | Simpler compiler but more runtime reads and ambiguous double dispatch. Fanout uses available external space and checks overflow on the host. |
| Hardcode a tutorial behind one native command | Prevents an author from changing the event order, opponent, rewards and retry behavior. |
| Separate demo build | Diverges from the owner-selected main-game scope and cannot prove shipping pacing. |

### D. Handoff to implementation planning

Build in playable increments. A coordinated format cutover must update project sources, emitted fixtures, runtime and validation together. Keep the current game runnable from its control artifacts until the candidate works. Agents can develop against fixtures with explicit ownership, then one integrator assembles and measures each playable candidate. The [implementation plan](../implementation/plan.md) specifies packet dependencies, permitted files, test commands, demonstrations and review evidence.
