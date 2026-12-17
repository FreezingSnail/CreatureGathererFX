# CreatureGathererFX scripted demo handoff

**Ready for implementation · 2026-12-12**

Epic `CreatureGathererFX-mmgg` in the local FX Beads database owns 19 open, unassigned tasks and 20 blocking edges. At handoff, two tasks are ready and the remaining 17 depend on earlier work. No implementation agents have been started.

## Start here

Use [the implementation plan](implementation/plan.md) for the setup commands and the assignment template. Each numbered packet matches a real Beads child. The producer should give each Luna agent the absolute candidate path, the linked design sections, baseline, allowed files, lane and evidence directory. Direct the agent back to the original FX checkout for Beads even when working on Tools.

| Ready assignment | Owner and immediate deliverable |
| --- | --- |
| [CreatureGathererFX-mmgg.1](implementation/plan.md#packet-01) | Producer controls the AVR lane. Launch a clean stock one-area cart, retain a matching save and firmware, and record guide behavior before edits. |
| [CreatureGathererFX-mmgg.2](implementation/plan.md#packet-02) | Tools worker starts the typed event parser and live syntax diagnostics in a separate candidate. No FX lane needed. |

```sh
# From the original CreatureGathererFX checkout
bd ready --parent CreatureGathererFX-mmgg --label luna --exclude-label human --exclude-type epic --limit 0
bd show CreatureGathererFX-mmgg.1
bd show CreatureGathererFX-mmgg.2
```

Use a dedicated Luna session with one chosen ID. The live task carries the objective, ownership boundary, implementation guidance, failure cases, commands and demonstration. The plan and design remain in the original checkout until shared through version control. Do not assume an export of the older game revision includes these documents or the local tracker.

## What the team is building

A player wins a lure in a normal battle, deposits it, learns GATHER in an encounter selected by script, and tries again if it fails. Successful storage ends the lesson. The player swaps in the creature, uses it, wins the boss battle, sees the ending immediately and saves. Restart restores the same party, progress and tutorial state. Evolution is optional.

The existing desktop editor and Rust compiler produce handler slots and text for a single validated AVR interpreter. Scripts own all first-area decisions. Native operations supply movement, inventory, combat, rendering, storage and checkpoint publication. World handlers return requests before the world buffer is replaced. Battle outcomes are copied into a new event after combat. There is no requirement to support old development scripts or saves.

## When to evaluate progress

| Packets | What can be demonstrated |
| --- | --- |
| 01–07 | Stock control, editor and CLI fixture, guard diagnostics, and a host interpreter executing real emitted bytes. |
| [08](implementation/plan.md#packet-08)–10 | Scripted guide from all four sides, doors, clear opening, rest, gardening and deposit on the main game cart. |
| 11–[13](implementation/plan.md#packet-13) | Real earned-lure route, guided opponent, meaningful retry and first stored catch. Review this integrated path before widening presentation. |
| 14–[16](implementation/plan.md#packet-16) | Native-size combat cues, use of the captured instance, manual save, loss recovery, boss and immediate ending. |
| 17–[19](implementation/plan.md#packet-19) | Actual desktop edit and rebuild, matched local package, full gate and unassisted player observations. |

## Evidence and remaining decisions

- The existing compact and full profiles used 25,818 and 26,550 B program flash respectively. Both used 1,863 B static RAM. Focused host and Ardens checks passed on the previously inspected local cart. These measurements predate the proposed VM. Repeat measurements on the clean control and each accepted firmware change.
- The proposed start at (12,4), species 9 at level 3, new copy and scripted retry behavior need player confirmation through use. Measure first catch by five minutes and total session around 15–20 minutes in the ordinary game. The plan suggests three first-time players. Keep measured results separate from simulated tests.
- Keep local Shellstone and Tools work intact. The producer controls generated mirrors and the single build lane. No installed tool replacement, publication or tracker sync is part of this handoff.
- Planning checks matched all 19 child records and their blocking edges against the document. The graph is acyclic. Local links, packet anchors, named device suite paths and setup shell syntax were checked. The proposed language, firmware, new-build resource usage and player experience remain unimplemented and unverified.

## Project artifacts

| Artifact | Purpose |
| --- | --- |
| [Starting brief](rough-idea.md) | Original scope and expected agent handoff |
| [Requirements](idea-honing.md) | Owner decisions, including scripted events and development compatibility |
| [Compiler and VM research](research/01-compiler-and-vm.md) | Existing pipeline, supported commands and branch risks |
| [Event boundaries](research/02-event-boundaries.md) | World and battle ownership, dispatch and transition safety |
| [Progress and playability](research/03-progress-and-playability.md) | Storage truth, persistence, timing and onboarding |
| [Measurements](research/04-measurements-and-handoff.md) | Paired build evidence, local library workaround and limitations |
| [Detailed design](design/detailed-design.md) | Required behavior, wire format, script examples, architecture and tests |
| [Implementation and assignment packets](implementation/plan.md) | Ordered checklist, real task IDs, dependencies, verification and playable outcomes |
| [Handoff](summary.md) | Current entry point and evidence limits |

The [earlier recovery proposal](../../playable-demo-plan.md) supplies historical context. Later owner decisions in the requirements and design govern implementation.
