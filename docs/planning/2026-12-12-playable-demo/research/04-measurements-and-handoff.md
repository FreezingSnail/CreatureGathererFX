# VM comparison and delivery boundaries

## Controlled measurements, 2026-12-12

FX `fdd59c7e99c14a140dd03ac81f139c27ac7c8488` with the current local Makefile, Shellstone map, fixtures and tests. No tracked firmware edits. Both builds used the same existing packed cart, SHA-256 `3ebec3a351bf7f768e5cc01b326eea521471c71757d6a0ab665654457f800f8a`. The pinned macOS generator `0.3.0+gfe328be2` passed doctor and generated verification. No regeneration or installation. Audio off, Arduboy FX, Arduino CLI 1.2.0, arduboy-homemade AVR 1.4.0.

| Evidence | Compact | Full |
| --- | ---: | ---: |
| Whole shipping program flash, limit 29,696 B | 25,818 B | 26,550 B |
| Remaining flash | 3,878 B | 3,146 B |
| Static RAM, project limit 2,160 B | 1,863 B | 1,863 B |
| Remaining under project static limit | 297 B | 297 B |
| Static free against physical 2,560 B | 697 B | 697 B |
| Host VM assertions passed | 286 | 251 |
| Ardens test_scripts assertions passed | 99 | 23 |
| Ardens test_beta_area assertions passed | 70 | 70 |
| Ardens test_stack assertions passed | 7 | 7 |
| Painted mode / stack / menu headroom | 442 / 374 / 301 B | 442 / 374 / 301 B |

Zero failures in the listed successful runs. Profile-specific tests compile different assertions. Both pass counts and coverage matter. The full profile costs 732 B more program flash today. The stack suite paints specific paths on instrumented builds. It does not measure future handlers, nor does the unchanged static RAM establish their stack cost. No release gate, fresh Tools build, physical device trial or human playtest was run.

## Reproduce locally

**Library conflict.** The initial compact build failed at [CreatureGathererFX.ino](../../../../CreatureGathererFX.ino) line 77. The sketchbook and board package each supply an Arduboy2 labelled 6.0.0. The sketchbook copy lacks Arduboy2Core::delayByte. [Doctor](../../../../tools/doctor.sh) checked library presence and passed. The earlier successful build's compile commands used the board copy. Setting ARDUINO_DIRECTORIES_USER for these commands alone selected that bundled copy. Keep the normal sketchbook and global configuration intact. Confirm the include path in arduino-build/fx/compile_commands.json.

After selecting the [locked generator](../../../../tools/toolchain.lock) on PATH and verifying the existing cart, use one serial build directory. The lane below should be fresh for a repeat run. Preserve each profile's evidence before reusing it.

```sh
lane=build/reports/demo-vm-repeat
mkdir -p "$lane/empty-sketchbook"
export ARDENS="$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens"
export ARDUINO_DIRECTORIES_USER="$PWD/$lane/empty-sketchbook"
test -x "$ARDENS" && strings "$ARDENS" | grep -Fx captureserial
base="-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X -DCGFX_SHIPPING_NO_USB -fno-inline-small-functions -DCGFX_BATTLE_NO_FACTS -DCGFX_BATTLE_COMPACT_RESULT"
for vm in CGFX_COMPACT_WARP_VM CGFX_FULL_WORLD_VM
do
  flags="$base -D$vm -DCGFX_DUEL_BATTLE"
  make -j1 ram BUILD_DIR="$lane" AVR_SHIPPING_CPP_FLAGS="$flags" || break
  cp "$lane/CreatureGathererFX.ino.elf" "$lane/$vm.elf"
  make -j1 testvm BUILD_DIR="$lane" AVR_SHIPPING_CPP_FLAGS="$flags" || break
  make -j1 fxtest-headless BUILD_DIR="$lane" ARDENS="$ARDENS" AVR_SHIPPING_CPP_FLAGS="$flags" \
    FXTEST_INOS="tst/fxdatatest/test_scripts.ino tst/fxdatatest/test_stack.ino tst/fxdatatest/test_beta_area.ino" || break
done
```

Local evidence under `build/reports/demo-vm-research/` includes per-profile flags, shipping logs, ELFs, host and device logs, and default-library-failure.log. The failed initial attempt is preserved. Disposable compiler and test caches from this experiment were removed. The retained evidence occupies 496 KiB. The total FX build directory was 251 MiB with 47 GiB disk free.

## Implications for Luna assignments

| Boundary | A demonstrable increment | Prerequisite or risk |
| --- | --- | --- |
| Guide dispatch | Talk from all four approaches. Unrelated presses stay silent. The door still works. | Resolve the faced versus standing event rule. Keep generated slot data aligned with runtime behavior. |
| Persistent event outcomes | A script reacts once to a confirmed effect and survives manual reload. | Consistent generated flag bindings, correct branching and callable effects with observable results. |
| Battle handoff | A script starts a real encounter. A new handler reacts when the world returns. | No borrowed state crosses the union transition. Preserve existing callback callers and normal defeat recovery. |
| Guided gathering | A normal win supplies the lure. Deposit leads to a suitable opponent, scripted cues, valid capture and retry. | Success depends on storeAdd. Prove the whole path before broader UI work. |
| Remaining interactions and ending | Verify each migrated event through normal controls, including garden, rest, boss and save guidance. | Protect adjacent scripts, reward eligibility, one-time effects and same-build reload. |

This is a feasibility map. The detailed design still needs the exact event and operand contracts. Split each boundary into reviewable increments with a named owner, narrow files, fixtures, commands, rollback point and visible player result. Keep the Rust and FX sides of a bytecode change paired. A breaking change can land as one coordinated increment. Update the compiler, authored content, profile checks, firmware and fixtures together, then demonstrate the matched build from a fresh save. Retire redundant command paths where useful.

Use a candidate compiler in an isolated environment for cross-repo work, then reconcile the [release pin](../../../../docs/release-checklist.md) before a reproducible handoff. Keep one writer to generated mirrors and one AVR build lane. The [development workflow](../../../../docs/dev-flow.md) separates focused checks from the final gate. Extend stack and read-counter cases to cover the new transitions. Protect local Shellstone and Tools work. No implementation assignments have been opened yet.
