# SDK: buildings

Stage (c) of the Lua SDK: a mod changes the buildings' values, adds abode variants with a mesh for each building
state, and places them. The SDK's own features, not behaviours of the original, and are counted in the SDK's own part of the dashboard, in no score of the original game's; the design is
[the API's stage (c)](../../../sdk/api.md#c-buildings).

**Progress: 0/6 done, 0 chosen, 0 partial, 0 inferred — 0%**

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod changes the exposed values of the abodes' table | pending | [changing a table value](../../../sdk/game-data.md#changing-a-table-value-the-data-table); `GAbodeInfo` |
| A mod adds an abode variant on an existing building, with its own meshes | pending | [new kinds are variants](../../../sdk/game-data.md#new-kinds-are-variants); `AbodeArchetype` |
| A building variant has a mesh for each state, from scaffold to finished, damaged and ruined, and is refused without one | pending | [stage (c)](../../../sdk/api.md#c-buildings); `src/3D/ModelSurface.h` |
| Villagers build, use, repair and lose a variant building as its base kind | pending | `VillagerBuildingSitesInterface`, `BuildingDamageSystemInterface`, `TownSystemInterface` |
| A mod places buildings on a land's load or in a turn, through the land commands' code | pending | `CREATE_ABODE`, `CREATE_PLANNED_ABODE` |
| A building variant's traits `produces`, `consumes`, `workers`, `stores` and `wood` run on the building's own turn | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code) |
