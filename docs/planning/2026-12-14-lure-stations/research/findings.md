# Where the station fits

Reviewed FX `1f8ea21` and sibling CreatureGathererTools `f8a7196` on December 14, 2026. These are source observations. No candidate was built.

```mermaid
flowchart LR
  A[Map face script] --> B[Tools compiler]
  B --> C[128 byte chunk slot]
  C --> D[World interact and ScriptVm]
  D --> E[Picker request]
  E --> F[Box commit]
  F --> G[Chosen or refused]
  H[Completed manual step] --> I[Plant tick]
  I --> J[Encounter roll]
```

- [Map](../../../../maps/world_map.json) and [area contract](../../../../data/beta-area.toml) place the box at (9,2), guide at (16,4) and plant at (14,2). The script checks the gift and starter flags. [World](../../../../src/engine/world/World.cpp) supplies a single plant fact for plot 0. [VM](../../../../src/vm/ScriptVM.cpp) returns a terminal request for each picker. Dialogue is queued. There is no suspended script to resume mid-animation.
- [StepEvent](../../../../src/engine/world/StepEvent.cpp) ticks plants before a potential battle. [Plant timing](../../../../src/plants/PlantGamestate.hpp) is a shared 128 steps in shipping. [PlantStage](../../../../src/plants/PlantStage.cpp) advances every planted slot at once. Using a spare plot would tie visits to the wrong clock. The moved hook reports scripted walks, not ordinary travel.
- [LureZone](../../../../src/engine/world/LureZone.cpp) already validates identities, consumes at commit, refunds a failed store and installs the first party member. Its older active zone may clear on a chunk change. Station progress must outlive that zone and the map/battle union. [Renderer](../../../../src/engine/draw.h) already substitutes pocket props at GIDs 545 and 551.
- [Save layout](../../../../src/save/SaveFile.hpp) has eight flag bytes. [Capture and restore](../../../../src/save/SaveController.cpp) copy only the generated flag array, currently [one byte](../../../../src/flags/flag_bit_array.hpp). The [test validator](../../../../src/save/SaveFile.cpp) requires offsets 3–9 to be zero today. Allocating station bytes needs explicit serialization, validation and compiler limits. The [shop proposal](../../2026-12-14-growth-shops-arena/design.md) uses byte 63. The [region proposal](../../2026-12-14-seven-regions/design.md) uses additional flags and plant slots. The [field proposal](../../2026-12-14-fishing-fossil/design.md) introduces another possible lure spender.
- The sibling [Tools script parser](../../../../../CreatureGathererTools/crates/core/src/script/mod.rs), [opcode definitions](../../../../../CreatureGathererTools/crates/core/src/processor/ast.rs), [builder](../../../../../CreatureGathererTools/crates/core/src/builder.rs), [world validation](../../../../../CreatureGathererTools/crates/core/src/world/validate.rs) and [traversal](../../../../../CreatureGathererTools/crates/core/src/world/traversal.rs) must agree with the generated [opcodes](../../../../src/vm/opcodes.hpp). Existing operations occupy 0–23. Field, Shop and Arena proposals anticipate 24–26. Check actual assignments before extending the profile.
- [Build flow](../../../../docs/dev-flow.md) and [role boundaries](../../../../docs/agent-roles.md) apply. Existing resource figures describe other builds. Obtain a new baseline and include stack measurements before committing to a representation.
