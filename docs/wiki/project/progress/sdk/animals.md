# SDK: animals

Stage (d) of the Lua SDK: a mod changes the animals' values, adds animal variants on an existing kind's behaviour,
and places animals and flocks. The SDK's own features, not behaviours of the original, and are counted in the SDK's own part of the dashboard, in no score of the original game's; the design is
[the API's stage (d)](../../../sdk/api.md#d-animals).

**Progress: 1/21 done, 0 chosen, 0 partial, 0 inferred — 5%**

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod changes the exposed values of the animals' table | done | [changing a table value](../../../sdk/game-data.md#changing-a-table-value-the-data-table); `GAnimalInfo`; the data stage's `data.<table>['base:<row>'].<field> = value` (test `ModScriptsTest.AModsDataStageEditsTheOriginalsRowsAndMakesVariantsWithDataCopy`, passing in refs/story/evidence/sdk_rows_1222/test_mod_loader_20261222_004332.log ([ PASSED ] 199 tests)) written into the game's rows, the later mod winning (test `ModData.EditsAreWrittenIntoTheRowsTheLaterModWinning`, the animal, tree and abode rows, passing in refs/story/evidence/sdk_rows_1222/test_core_20261222_004321.log ([ PASSED ] 3407 tests)), a lock turn of 2026-12-22 00:43 on 8afbb3eb4f |
| A mod adds an animal variant on an existing kind, with its own mesh, size and speeds | pending | [new kinds are variants](../../../sdk/game-data.md#new-kinds-are-variants); `AnimalArchetype` |
| An animal variant has every clip its base plays, by the base's clip names, and is refused without one | pending | [stage (d)](../../../sdk/api.md#d-animals); `src/ECS/AnimalAnimations.cpp` |
| A variant animal lives, hunts, grazes and flocks as its base kind | pending | `AnimalSystemInterface`, `src/ECS/AnimalAI.cpp` |
| A mod places animals and flocks on a land's load or in a turn, through the land commands' code | pending | `CREATE_ANIMAL`, `CREATE_NEW_ANIMAL`, `CREATE_FLOCK` |

## Traits and behaviour

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| An animal variant is written as a table of traits in the data stage, with no code; an unknown key or a wrong type names the file and the line | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code) |
| A variant keeps its base's skeleton and animation set while it changes its mesh, name, numbers and behaviour | pending | [variants](../../../sdk/game-data.md#new-kinds-are-variants); the boar on the pig's, the deer on the horse's |
| `fears_humans` and `flee_distance`: the animal runs from a villager, through the original's flight from a frightening thing | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code); the boar, the first example |
| `fears_predators`: it runs from predators as the original's row flag says | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code) |
| `habitat`: its flock's domain is placed and kept on its ground | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code) |
| `herd` and `herd_size`: it lives in flocks of that size | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code); the boar, the first example |
| `active`: it sleeps by day or by night | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code) |
| `diet`: it eats grass, meat or both | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code) |
| `predator_of`: a hunter takes those kinds as prey | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code) |
| `tame`: a town keeps it as livestock and the hand may pick it up | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code) |
| `speed`, `run_speed` and `sight` set the row's numbers | pending | [traits](../../../sdk/game-data.md#traits-behaviour-without-code) |
| A Lua hook picks an animal's next state at the game's own decision point, for mod kinds only | pending | [behaviour](../../../sdk/api.md#behaviour-d18) |
| A mod's new state, made of the game's moves and clips, is stepped each turn and saved | pending | [behaviour](../../../sdk/api.md#behaviour-d18) |

## Models

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| An animal's model on an original skeleton (joints `BW_sNN_bNNN`) plays the original clips | pending | [models](../../../sdk/game-data.md#models-on-an-original-skeleton-or-with-their-own-d15) |
| An animal's model with a new skeleton and new glTF clips, mapped to the game's animation ids, plays as an original does | pending | [models](../../../sdk/game-data.md#models-on-an-original-skeleton-or-with-their-own-d15); after the first way |
| A clip with no mapping falls back to the base kind's, with one log line | pending | [models](../../../sdk/game-data.md#models-on-an-original-skeleton-or-with-their-own-d15) |
