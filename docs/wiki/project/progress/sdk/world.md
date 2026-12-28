# SDK: the world

The Lua SDK's world queries and replaceable services (D19): read-only terrain queries, then services a mod may
replace, path finding first. The SDK's own features, not behaviours of the original, and are counted in the SDK's own part of the dashboard, in no score of the original game's; the design
is [world queries and replaceable services](../../../sdk/api.md#world-queries-and-replaceable-services-d19).

**Progress: 1/10 done, 0 chosen, 0 partial, 0 inferred — 10%**

## Terrain queries

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod reads the altitude and the slope at a point | pending | [D19](../../../sdk/api.md#world-queries-and-replaceable-services-d19) |
| A mod reads whether a point is water or coast | done | [D19](../../../sdk/api.md#world-queries-and-replaceable-services-d19); `sdk.world.ground(x, z)` in the turn: the ground's name and its cell's `water`, `coast` and `ambient`, nil off the map ([api](../../../sdk/api.md)); test `ModScriptsTest.AModReadsTheGroundAtAPointInTheTurn` (grass, not water, coast, coastal; nil off the map; refused outside the turn), passed in a recorded run: refs/story/evidence/sdk_rows_1222/test_core_20261222_004321.log ([ PASSED ] 3407 tests) and refs/story/evidence/sdk_rows_1222/test_mod_loader_20261222_004332.log (199 tests), a lock turn of 2026-12-22 00:43 on 8afbb3eb4f |
| A mod reads the climate and the season at a point | pending | [D19](../../../sdk/api.md#world-queries-and-replaceable-services-d19) |
| A mod reads whether a point is near a town or a forest | pending | [D19](../../../sdk/api.md#world-queries-and-replaceable-services-d19) |
| The queries answer the same on every machine, in the synchronised turn | pending | [D19](../../../sdk/api.md#world-queries-and-replaceable-services-d19) |

## Replaceable services

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod with `changes_play: yes` supplies its own implementation of a chosen service behind its Locator interface, the original's the default | pending | [D19](../../../sdk/api.md#world-queries-and-replaceable-services-d19) |
| A mod chooses and tunes a path planner the SDK provides | pending | `PathfindingSystemInterface` |
| A mod gives cost modifiers per cell (roads, mud, slopes) through a hook bounded by the instruction budget | pending | [D19](../../../sdk/api.md#world-queries-and-replaceable-services-d19) |
| A replaced service is marked in the mod set's hash and in the save | pending | [the mod set hash](../../../sdk/sandbox-and-determinism.md#the-mod-set-hash) |
| With no mod replacing it, the original's service runs unchanged | pending | [no mod, no change](../../../sdk/testing.md#no-mod-no-change) |
