# SDK: towns and villagers

Stage (c2) of the Lua SDK, added for the economy-and-society mod: events, modifier points, villager tasks, new
resources, read-outs and town-to-town links. The SDK's own features, not behaviours of the original, and are counted in the SDK's own part of the dashboard, in no score of the original game's; the design is [the API's stage (c2)](../../../sdk/api.md#c2-towns-and-villagers).

**Progress: 0/14 done, 0 chosen, 0 partial, 0 inferred — 0%**

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod reads the game's events (meals, fetching, felled trees, slaughter and births, buildings finished or lost, resources moved) at the turn step, in publication order | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers); `src/ECS/Events` |
| A mod sets integer factors at the native modifier points, read by the native code only when one is registered | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod offers villagers tasks at the native decision point, as lists of native actions | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod declares food and wood sub-kinds that sum to the native amount | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod declares goods of its own, kept in mod stores on towns, buildings and houses | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod adds lines to the tooltips and the villager and building details | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod has a panel of its own, drawn locally from its state | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A player's choice on a mod's panel reaches every machine as a mod command through the turn's input | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod reads the towns and moves goods between two stores in one step that refuses more than is there | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A villager variant is written as a table of traits: `job`, `workplace`, `home`, `needs`, `works` | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code) |
| A mod's new villager task, from the Lua hook or a new state, runs at the villager's own decision point | pending | [behaviour](../../../sdk/api.md#behaviour-d18) |
| The villager's meal is a decision a mod may hook: food from the store to the home, eaten at home | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A mod adds disciple kinds bound to a mod building | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
| A trader disciple placed at a trading post links its home town to the post's town | pending | [stage (c2)](../../../sdk/api.md#c2-towns-and-villagers) |
