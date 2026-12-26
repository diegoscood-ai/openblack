# Testing the SDK

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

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
| `test/test_mod_manifest.cpp` | `mod.txt` read (`ReadModTxt`): its keys, its defaults and the refusals with why; ids; the folder's layout and each folder's kinds of file (`LayoutProblems`, `FolderFileProblems`); the `replace/` folder; the online roles and the `client` refusals; libraries |
| `test/test_mod_scripts.cpp` | the stages (`settings.lua`'s list, `data.lua`, `control.lua`), the modules and a required mod's modules, the texts, the definitions and the hooks |
| `test/test_mod_example_mods.cpp` | every example mod of `examples/mods/` loads with nothing refused; each example does what it shows; `examples/mods/template` gives its Spanish texts and says its day line |
| `test/test_mod_text.cpp` | the text files' `key = value` lines, their warnings, the language codes and the fallback to English, key by key |
| `test/test_mod_load_order.cpp` | dependencies first, `load_after` / `load_before`, ties by id, cycles and missing mods refused, the last-wins file order |
| `test/test_mod_set_hash.cpp` | the hash of synthetic mods: order, versions and any byte of a file move it; the empty set's value |
| `test/test_mod_script_rules.cpp` | the scripts' pure rules: the `^` operator and a `%p` format found, module names and their files, asset paths (`assets/<name>`, no extension), the `base:` namespace |
| `test/test_mod_data.cpp` | the `data` table's edits and variants on synthetic tables: rows by name, each table's fields, bad values said, the last mod winning, variants' meshes, names, traits and sizes |
| `test/test_mod_settings_file.cpp` | the player's settings files: their lines, each type's values, only the changed values written |

The sandbox's own rules (the names it takes out, sorted `pairs`, `setmetatable`, `tostring`, the budget and the memory
cap) are pinned in `test/test_mod_scripts.cpp`; the game's side of the scripts (`ModScripts`, with a fake library) in
`test/test_mod_scripts_service.cpp`.

- The sandbox and host tests need Lua, so they build only where the library builds; they make their own Lua state and
  never touch the game's `Locator`.
- The game's side (`ModScripts`) is tested with a fake library table, the locator only injecting it.
- Random draws from Lua are tested against a fake `GameRandomInterface` that records each call and its stream.

### The example mods

Under `examples/mods/`, each a complete mod with its `mod.txt`, following the user's own assets (only the mods'
definitions are in the tree; the models, pictures and sounds of their `assets/` are the modders'):

| Mod | Stage | Shows |
|---|---|---|
| `serapeum_library` | (b), D21, D17 | the one library: its modules `serapeum_library.settings`, `serapeum_library.names` and `serapeum_library.land`, nature's own settings (`wind`, `hand_bend`), the mods' shaders |
| `grass` | (b) | one row of the data stage's `grass` table, its tufts drawn round the camera ([grass](grass.md)) |
| `template` | | a mod to start from: every part of the folder, a module that is a folder, a test, texts in English and Spanish |
| `example_building_upgrade` | (a) | the first Celtic house drawn with the mod's own model, a replaced base mesh (`affects: play`: a mesh can change what is made) |
| `example_building_variant` | (c) | the long hut, a building variant made whole and built by the town |
| `example_cart` | (a), D16 | the modular cart: `sdk.model.set_slot` and `sdk.model.set_material` |
| `example_events` | foundation | the made, gone and day events, its census in a module |

The roles and `serapeum_library.names`' names are tested with small mods the tests write themselves
(`test_mod_example_mods.cpp`); the plant and critter kinds were taken out on 2026-12-23 and come back through the SDK's
stages; the content mods (animals, the retexture and the display mods) are being made anew on `serapeum_library`, one by one, and none is in the tree yet (the user's, 2026-12-17).

- An integration test loads each example through the real library into a headless game on a synthetic land, runs a
  few turns twice and checks that the two runs' state hashes agree (determinism) and that the mod did what it says.
- The examples are not shipped in a check's `Mods` folder and never ride a train's reference runs.
- A mod's own tests (`tests/*.lua`, each file returning its tests by name) run in the mod's own state through
  `ModLoader_RunTests`, with `sdk.test.equal`; the template's run in `test_mod_example_mods.cpp`, with a failing and a
  broken file beside it.

## Pending

- Most of it; the rows are on [the SDK's progress pages](../project/progress/sdk/foundation.md).
