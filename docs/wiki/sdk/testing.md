# Testing the SDK

## Summary

The SDK is tested three ways: the trains measure that the game with no mod switched on is identical, as they measure
every code joint; the SDK's own rules (manifests, load order, the sandbox, the hash, the host functions) are unit
tests with fakes; and example mods, one per stage, are loaded by integration tests and double as the SDK's
documentation.

## The original

No mods, nothing to compare; see [the SDK](README.md#the-original).

## openblack

### No mod, no change

- Every SDK commit is a behaviour commit for the trains (CLAUDE.md Part 3; [testing a change](../project/testing.md)): the build, its
  test groups and `fidelity`, plus `cycle` and scenes when it reaches the lands or the draw. The checks run with an
  empty `Mods` folder, as today, so the per-turn state hash, the random trace and the land shots must stay identical.
- An SDK commit's expected movers are "identical": the new turn step and the draw pass are no-ops without
  `Locator::modScripts`, the caches load the same files in the same order, and no Lua state exists.
- The load log is compared before and after for the commits that touch the resource loaders: the same files, in the
  same order, the same count ([the old rule](../project/mod-loader.md#mod-assets-through-the-resource-loaders)).
- No check runs with a mod switched on (CLAUDE.md Part 2). A mods-on determinism test is the integration tests' job
  (below), never a train reference.

### Unit tests with fakes

In `test/`, in the mod loader's test executable, with the names of its area:

| Test file | What it pins |
|---|---|
| `test/test_mod_manifest.cpp`, `test/test_mod_scripts.cpp` | `mod.lua` read with no globals, ids, the API level, `requires` with versions, format 1 still read |
| `test/test_mod_load_order.cpp` | dependencies first, `load_after` / `load_before`, ties by id, cycles and missing mods refused, the last-wins file order |
| `test/test_mod_set_hash.cpp` | the hash of synthetic mods: order, versions and any byte of a file move it; the empty set's value |
| `test/test_mod_lua_sandbox.cpp` | every name the sandbox takes out is absent; sorted `pairs`; `setmetatable` refusing `__gc` and `__mode`; `tostring` without addresses; the instruction budget and the memory cap |
| `test/test_mod_host.cpp` | the host table against a fake game: each `sdk.*` call reaches the fake's function with the right arguments, a stale handle answers `nil`, an error stops only its hook |
| `test/test_mod_info_patch.cpp` | table patches on a synthetic `InfoConstants`: field names, types, ranges, the last mod winning, the const table emplaced only after the patches |

- The sandbox and host tests need Lua, so they build only where the library builds; they make their own Lua state and
  never touch the game's `Locator`.
- The game's side (`ModScripts`) is tested with a fake library table, the locator only injecting it.
- Random draws from Lua are tested against a fake `GameRandomInterface` that records each call and its stream.

### The example mods

Under `examples/mods/`, each a complete mod with its `mod.txt`, following the user's own assets (only the mods'
definitions are in the tree; the models are the modders'):

| Mod | Stage | Shows |
|---|---|---|
| `example_building_upgrade` | (a) | the first Celtic house drawn with the mod's own model, an override of a base id, visual only (in the tree: its definition and its test) |
| `example_cart` | (a), D16 | the modular cart: `sdk.model.set_slot` and `sdk.model.set_material` |
| `example_boar` | (a2), (d) | the boar, a variant of the pig on the pig's skeleton and clips, that runs from people and lives in herds (traits only) |
| `example_olive_tree` | (b) | the olive tree as a tree variant |
| `grass` | (b), D21, D17 | the plants' framework mod: its `local` settings and its exported API (`register`, `by_ground`, `kinds`), data only |
| `display_options` | D21, D22 | the frame counter and the vertical sync as `local` choices, read by the engine, data only |
| `plantas_naturales` | (b) | the user's 80 plant kinds by ground, registered with `grass` (its files copied in at deploy, listed in its README) |

- An integration test loads each example through the real library into a headless game on a synthetic land, runs a
  few turns twice and checks that the two runs' state hashes agree (determinism) and that the mod did what it says.
- The examples are not shipped in a check's `Mods` folder and never ride a train's reference runs.

## Pending

- Most of it; the rows are on [the SDK's progress pages](../project/progress/sdk/foundation.md).
