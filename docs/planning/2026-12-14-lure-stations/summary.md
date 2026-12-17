# Lure stations · CreatureGathererFX-85t8

The starter remains immediate. Regular lures attract visitors while the player explores. Four world sprites communicate progress, and a skippable reveal introduces three habitat-specific choices. A successful choice spends one lure. A player can withdraw it earlier or return after saving.

## Planning artifacts

- [Player outcome](rough-idea.md)
- [Owner direction and tuning assumptions](idea-honing.md)
- [Research and current code paths](research/findings.md)
- [Design, scripting example and save proposal](design/detailed-design.md)
- [Eight implementation tasks and dependency diagram](implementation/plan.md)

## Delivery

Begin with **CreatureGathererFX-85t8.1**. Prove a return visit on the device emulator, including persistence, input and resource cost. The compiler and art can then proceed independently. Persistent state, VM interaction and presentation converge with editor authoring in the first-town build.

One active station, six steps to tracks, twelve to visitors, a one-second reveal and the two-byte save encoding are initial proposals. Confirm feasibility in LS1 and pacing during player observation. A second habitat is an authoring fixture. Additional playable regions remain separate. Planning created no firmware or asset changes.
