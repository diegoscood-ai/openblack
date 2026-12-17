# SDK: creatures

Stage (e) of the Lua SDK, the last: a mod adds a creature species variant (its rig, skins and size on an existing
species) and changes the species' values. The creature's mind is not in this stage. The SDK's own features, not
behaviours of the original, and are counted in the SDK's own part of the dashboard, in no score of the original game's; the design is [the API's stage (e)](../../../sdk/api.md#e-the-creature).

**Progress: 0/7 done, 0 chosen, 0 partial, 0 inferred — 0%**

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod changes the exposed values of the species' tables | pending | [changing a table value](../../../sdk/game-data.md#changing-a-table-value-the-data-table); `GCreatureInfo`, `DifferentCreatureInfo` |
| A mod adds a species variant with its own rig and skins | pending | `CreatureRigManager`, `CreatureSkinArtManager`, `CreatureArchetype` |
| A species variant can be chosen in the species choice, next to its base | pending | [species and choosing](../creature/species_choice.md) |
| A variant creature grows, moves and is animated as its base species | pending | `CreatureAnimationSystemInterface`, `CreatureLocomotionSystemInterface` |
| A save with a variant creature loads without the mod as its base species | pending | [new kinds are variants](../../../sdk/game-data.md#new-kinds-are-variants) |
| A species variant's model with a new skeleton and new glTF clips, mapped to the game's animation ids, plays as an original does | pending | [models](../../../sdk/game-data.md#models-on-an-original-skeleton-or-with-their-own-d15); later |
| A Lua hook or a new state changes a creature's behaviour | pending | [behaviour](../../../sdk/api.md#behaviour-d18); after the creature work from raffclar's tree |
