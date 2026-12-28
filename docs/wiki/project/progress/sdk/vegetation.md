# SDK: vegetation and grass

Stage (b) of the Lua SDK: a mod changes the trees', flowers' and fields' values, adds variants of them, places them,
and adds grass as a visual decoration layer. The SDK's own features, not behaviours of the original, and are counted in the SDK's own part of the dashboard, in no score of the original game's; the design is
[the API's stage (b)](../../../sdk/api.md#b-vegetation-and-grass).

**Progress: 1/12 done, 0 chosen, 0 partial, 0 inferred — 8%**

## Trees, flowers and fields

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod changes the exposed values of the trees' table | done | [changing a table value](../../../sdk/game-data.md#changing-a-table-value-the-data-table); `GTreeInfo`; the data stage's `data.<table>['base:<row>'].<field> = value` (test `ModScriptsTest.AModsDataStageEditsTheOriginalsRowsAndMakesVariantsWithDataCopy`, passing in refs/story/evidence/sdk_rows_1222/test_mod_loader_20261222_004332.log ([ PASSED ] 199 tests)) written into the game's rows, the later mod winning (test `ModData.EditsAreWrittenIntoTheRowsTheLaterModWinning`, the animal, tree and abode rows, passing in refs/story/evidence/sdk_rows_1222/test_core_20261222_004321.log ([ PASSED ] 3407 tests)), a lock turn of 2026-12-22 00:43 on 8afbb3eb4f |
| A mod adds a tree variant on an existing kind, with its own meshes | pending | [new kinds are variants](../../../sdk/game-data.md#new-kinds-are-variants); `TreeArchetype` |
| A mod adds flower and field variants | pending | `FlowersArchetype`, `FieldArchetype`; `GFlowersInfo`, `GFieldInfo` |
| A mod places trees, forests and flowers on a land's load or in a turn, through the land commands' code | pending | [the shape of the API](../../../sdk/api.md#the-shape-of-the-api); `CREATE_NEW_TREE`, `CREATE_FOREST`, `CREATE_FLOWERS` |
| A variant tree grows, sways, burns and is felled as its base kind does | pending | `TreeSystemInterface`, `ForestSystemInterface`, `VegetationInterface` |

## Grass

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod declares a decoration layer: its meshes, density by ground type and distance | pending | taken out 2026-12-23 (the plants' pass); grass: [grass](../../../sdk/grass.md) |
| The layer is drawn with GPU instancing in one pass of the SDK's | pending | [stage (b)](../../../sdk/api.md#b-vegetation-and-grass) |
| The layer is visual only: no game logic reads it, it draws on the local random stream and is never saved | pending | [stage (b)](../../../sdk/api.md#b-vegetation-and-grass) |
| With no layer declared, the pass is not made and draws nothing | pending | [no mod, no change](../../../sdk/testing.md#no-mod-no-change); taken out 2026-12-23 (the plants' pass); grass: [grass](../../../sdk/grass.md) |

## Reacting to the hand and to things

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A decoration layer's grass and plants bend from the hand as it passes, by its place and speed | pending | [D19](../../../sdk/api.md#world-queries-and-replaceable-services-d19); taken out 2026-12-23 (the plants' pass); grass: [grass](../../../sdk/grass.md) |
| They bend from the moving things near them | pending | [D19](../../../sdk/api.md#world-queries-and-replaceable-services-d19) |
| Each instance has its own bend and sway, never saved and in no hash | pending | [D19](../../../sdk/api.md#world-queries-and-replaceable-services-d19); taken out 2026-12-23 (the plants' pass); grass: [grass](../../../sdk/grass.md) |
