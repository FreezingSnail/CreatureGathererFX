# Orchard builds and integration limits

[World review](world-review.html#budget) · [Trial runner](size-trial.sh) · [Compiler trial](trial-compiler.sh) · [Packed record checks](trial-check-packed.cjs)

## Production integration, 2026-12-26

The game and sibling compiler now include the last trial row. The two VM opcodes share one captain predicate. The sound-enabled production build uses 29,058 program bytes and 1,908 static bytes, leaving 638 and 252 bytes against the project limits. The map has 256 dialogue pages. Run `node docs/planning/2026-12-24-orchard-route/trial-check-packed.cjs` from the game root after generation.

All seven captains now wait inside trophy-marked clubs. Their rooms belong to their home regions. Dewcap’s entrance is at (69,29), clear of the mushroom and storage. Each regional box now reveals visitors immediately and spends a lure only on a successful KEEP or DRAW. Version 10 uses the two former station bytes for additional story flag storage. Start fresh or use regenerated checkpoints.

Club examiners, quest tracking, quest-exclusive recruitment and unified fishing and digging remain in the study.

## Original sizing trial

The shipping audio profile built in a disposable copy with the sibling map-native compiler, the normal packer and `make ram AUDIO=1`. The final trial also rebuilt a private copy of the compiler offline. All existing assets and save size were kept. The 29,696-byte program budget and 2,160-byte static SRAM budget apply. The chip has 2,560 bytes of physical SRAM.

| Cumulative change | Program B | Static B | FX data B | Package with save B |
|---|---:|---:|---:|---:|
| Regenerated baseline | 29,386 | 1,911 | 2,103,419 | 2,136,320 |
| XP-only wild victory | 29,386 | 1,911 | 2,103,419 | 2,136,320 |
| 104 teams and AI profiles | 29,386 | 1,911 | 2,103,419 | 2,136,320 |
| Seven trial shop rows | 29,386 | 1,911 | 2,103,415 | 2,136,320 |
| All wild tables and mainland allowlists | 29,386 | 1,911 | 2,103,415 | 2,136,320 |
| Eight guarded master challenges and shared refusal | 29,384 | 1,911 | 2,103,839 | 2,136,832 |
| Correct runtime masks | 29,384 | 1,911 | 2,103,839 | 2,136,832 |
| Matched compiler and 15 authored stage guards | 29,384 | 1,911 | 2,103,839 | 2,136,832 |

The 312 program bytes and 249 static bytes remaining are measured for this slice. Treat the two-byte flash difference as build variation. Stack peaks are unmeasured. The conditional scripts fit existing fixed-size blocks. The extra text record and rendered panel cost 424 data bytes. Seven shop rows recover four bytes. Alignment brings the net package increase to 512 bytes. The trial keeps the current top-tier IDs for the four basic lures as a pricing proxy. It neither retires legacy inventory stacks nor migrates saves.

**Dialogue correction.** The baseline had 256 authored pages. The bank accepts 1,024, and the queue holds six 16-bit page indices. A page includes a two-byte offset, two-byte length, 36 bytes of padded text and a 384-byte rendered panel. The shared refusal “Beat all seven / captains first!” increases the count to 257. Its numerical ID depends on insertion order.

**Story predicate.** The pre-integration compiler rejected a guard naming Trail in place of the Orrery. In the scratch compiler, separate the pinned 4–10 allocation from the actual captain list. Keep Trail at bit 0 and the other six at 4–9. Both compact VM predicates then use masks 0xF1 and 0x03. Bit 10 still records the Orrery. Keep the generated flag allocation unchanged. Update all eight master conditions and seven rematches together. Shipping this change would require updating tool and device regression fixtures, including old saves and the rematch already-defeated case.

The packed check compares all party members, levels, moves, AI modes and read rates with the study. It reads 496 direct chunk rows from the packed image, confirms the shop, XP-only event, all 15 guarded battle entries and one shared refusal, and checks the two source mask expressions across 65,536 combinations against the seven authored win flags. These are structural checks and a predicate truth table. They do not execute a full battle or save on the device.

## Reproduce

From this folder, run `./size-trial.sh`. It prints a unique scratch directory and stores each build log there. For the matching compiler trial, run `bash /absolute/path/to/this/folder/trial-compiler.sh` from the generated scratch CreatureGathererFX folder after stage 6. This requires the sibling compiler checkout, its cached Rust dependencies and Arduino AVR tooling. Keep every trial isolated. The intermediate gate stages are for measurement only.

## Excluded costs

No estimates for the remaining features should be charged against the measured result as if they had compiled. The Questbook, save growth, chest guards, dungeon puzzle logic, immediate stations, exclusive grants, broader dialogue and challenge counters remain separate. The Questbook estimate alone spans 200–460 program bytes. At 312 bytes free, its high estimate exceeds the remaining space by 148 bytes. Measure the menu first with existing FX pages, then measure shared gathering and save layout changes independently.
