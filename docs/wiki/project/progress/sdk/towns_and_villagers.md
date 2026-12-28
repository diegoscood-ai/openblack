# SDK: towns and villagers

Stage (c2) of the Lua SDK, added for the economy-and-society mod: events, modifier points, villager tasks, new
resources, read-outs and town-to-town links. The SDK's own features, not behaviours of the original, and are counted in the SDK's own part of the dashboard, in no score of the original game's; the design is [the API's stage (c2)](../../../sdk/api.md#c2-towns-and-villagers).

**Progress: 2/14 done, 0 chosen, 0 partial, 0 inferred — 14%**

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod reads the game's events (meals, fetching, felled trees, slaughter and births, buildings finished or lost, resources moved) at the turn step, in publication order | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers); `src/ECS/Events` |
| A mod sets integer factors at the native modifier points, read by the native code only when one is registered | done | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers); `sdk.on.modify(point, hook)` at the points `hunger` and `meal`, each hook given the last's value in load order, a value a whole number or nil; the game asks only for a point a hook is registered at (`ModLoader_WantsEvent`: `hunger` 1, `thirst` 0); test `ModScriptsTest.ModsModifierHooksGiveTheValueEachGivenTheLastsInLoadOrder`, passing in refs/story/evidence/sdk_rows_1222/test_mod_loader_20261222_004332.log ([ PASSED ] 199 tests), a lock turn of 2026-12-22 00:43 on 8afbb3eb4f |
| A mod offers villagers tasks at the native decision point, as lists of native actions | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod declares food and wood sub-kinds that sum to the native amount | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod declares goods of its own, kept in mod stores on towns, buildings and houses | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod adds lines to the tooltips and the villager and building details | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod has a panel of its own, drawn locally from its state | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A player's choice on a mod's panel reaches every machine as a mod command through the turn's input | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod reads the towns and moves goods between two stores in one step, never more than one holds and the other takes | done | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers); amended 2026-12-22 to the code: a move takes at most what the first pit holds and gives what the second takes, the rest put back (clamping, the safer rule for mods, not a refusal); `sdk.world.stores`, `change_stores`, `move_stores` in the turn; test `ModScriptsTest.AModReadsChangesAndMovesTheTownsStoresInTheTurn` (150 taken of 100 takes 100; 45 moved to a pit that takes 30 moves 30), passing in refs/story/evidence/sdk_rows_1222/test_mod_loader_20261222_004332.log ([ PASSED ] 199 tests), a lock turn of 2026-12-22 00:43 on 8afbb3eb4f |
| A villager variant is written as a table of traits: `job`, `workplace`, `home`, `needs`, `works` | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code) |
| A mod's new villager task, from the Lua hook or a new state, runs at the villager's own decision point | pending | [behaviour](../../../sdk/api.md#behaviour-d18) |
| The villager's meal is a decision a mod may hook: food from the store to the home, eaten at home | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod adds disciple kinds bound to a mod building | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A trader disciple placed at a trading post links its home town to the post's town | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
