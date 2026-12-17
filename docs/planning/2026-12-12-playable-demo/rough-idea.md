# CreatureGathererFX playable demo

Turn the [demo recovery proposal](../../playable-demo-plan.md) into a comprehensive implementation plan that GPT Luna-tier agents can pick up one assignment at a time.

The goal is a first-time player completing a short, connected adventure in the ordinary Arduboy FX game. The player learns how to earn and use a lure, gathers a creature, uses it in the party, defeats the area's boss and sees the result survive a manual save and restart.

## Starting point

The existing one-area game has automated coverage for much of the journey. The recovery proposal identifies gaps in the opening view, guide interaction, first capture, landmark readability and ending feedback. It proposes timing targets and a new starting position. Confirm these during requirements and design. Keep the existing first-area implementation and preserve unrelated work in progress.

## Intended handoff

Each assignment should give one Luna-tier agent enough context to implement a small, playable change. Include prerequisites, code and content ownership, behavior before and after, constraints, focused tests, a demonstration and evidence for review. Identify the first runnable assignment and any work that must be serialized. Keep the FX Beads queue authoritative for execution status.

The game and its content live in CreatureGathererFX. CreatureGathererTools supplies the editor and pinned native compiler. Keep additional tooling work tied to demonstrated gameplay blockers.
