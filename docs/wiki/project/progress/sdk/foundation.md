# SDK foundation

The Lua SDK's base: the Lua runtime in the mod loader library, the mods' manifest and load order, the sandbox and
determinism rules, the mod set hash and the saves' side file, and the SDK's own tests and examples. These rows are the
SDK's own features, an addition of openblack's (CLAUDE.md Part 5), not behaviours of the original, and are counted in the SDK's own part of the dashboard, in no score of the original game's; the design is
[the SDK section](../../../sdk/README.md).

**Progress: 0/65 done, 0 chosen, 0 partial, 0 inferred — 0%**

## The Lua runtime

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| Lua 5.4 and sol2 come from vcpkg, built into the mod loader library only; the game carries no Lua | pending | [runtime](../../../sdk/runtime.md#lua-54-from-vcpkg); vcpkg ports `lua` 5.4.8 (feature `cpp`) and `sol2` 3.5.0 |
| The game and the library exchange one versioned table of C host functions, covered by the SDK version | pending | [where Lua lives](../../../sdk/runtime.md#where-lua-lives); a new header in `src/ModSdk/` |
| The game's scripts service exists only when the loader is active and a switched-on mod has scripts | pending | `ModScriptsInterface`, `Locator::modScripts` ([runtime](../../../sdk/runtime.md#where-lua-lives)) |
| Each mod's messages and errors go to the game's log, one line each, prefixed with the mod's id | pending | [the mod log](../../../sdk/runtime.md#the-mod-log) |

## Mods and load order

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod's manifest `mod.txt` names its id, name, version, author, API level, dependencies and order, read without running code (`mod.lua`, read with no globals, for one version) | pending | [the manifest](../../../sdk/mods.md#the-manifest-modtxt) |
| A format 1 manifest is still read, as a data mod with no scripts | pending | [the manifest](../../../sdk/mods.md#the-manifest-modtxt) |
| A mod written for another API level is refused, with one log line | pending | [the manifest](../../../sdk/mods.md#the-manifest-modtxt) |
| A mod whose required mods are missing, off or too old is not loaded, nor the mods requiring it | pending | [load order](../../../sdk/mods.md#load-order) |
| The switched-on mods load after what they require and their `load_after` mods, before their `load_before` mods, the rest by id | pending | [load order](../../../sdk/mods.md#load-order); `mod_loader::LoadOrder` |
| Mods in a cycle of order rules are refused, with one line each | pending | [load order](../../../sdk/mods.md#load-order) |
| The last mod in the load order wins a file two mods replace | pending | [load order](../../../sdk/mods.md#load-order); until 2026-12-10 the first switched-on folder won |
| Every mod has the same folder layout, named by its id; unknown folders are ignored with a log line and the Mods page shows what is wrong | pending | [a mod's folder](../../../sdk/mods.md#a-mods-folder-d14) |
| A format 1 flat data mod stays readable, with one log line | pending | [a mod's folder](../../../sdk/mods.md#a-mods-folder-d14) |
| A `mod.lua` mod's replacements of the original's files come from its `override/` folder | pending | [a mod's folder](../../../sdk/mods.md#a-mods-folder-d14) |
| Everything a mod adds is named `<modid>:<name>`; the original's things are `base:` | pending | [ids](../../../sdk/mods.md#ids-d13) |
| Two mods overriding the same base id is reported (a log line, a mark on the Mods page) and decided by the load order | pending | [ids](../../../sdk/mods.md#ids-d13) |
| The Mods page shows each mod's preview picture, scaled when it is not 256 by 256 | pending | [a mod's folder](../../../sdk/mods.md#a-mods-folder-d14) |
| Every mod's `data.lua` runs before any mod's `control.lua`, in load order, and `require` reads only the mod's `scripts/` folder | pending | [architecture](../../../sdk/architecture.md#the-data-stage) |
| The Mods page shows the load order, a refused mod's reason and the mod set hash | pending | [the switches and the Mods page](../../../sdk/mods.md#the-mods-tab) |

## Framework mods

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| The framework mods `render_plus`, `terrain_plus`, `grass`, `pathfinding_plus`, `behaviour_traits` and `display_options` ship with the SDK and switch its engine capabilities on | pending | [framework mods](../../../sdk/mods.md#framework-mods-d21) |
| A content mod requires the frameworks it uses; without them it is not loaded | pending | [framework mods](../../../sdk/mods.md#framework-mods-d21) |
| Without any mod switched on, the exe reads nothing extra and takes the original's paths only | pending | [framework mods](../../../sdk/mods.md#framework-mods-d21) |

## Sandbox and determinism

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod's Lua has no files, operating system, clock, debug library or binary chunks | pending | [what Lua loses](../../../sdk/sandbox-and-determinism.md#what-lua-loses) |
| Table traversal is sorted, whatever the machine | pending | `pairs` and `next` replaced ([what Lua loses](../../../sdk/sandbox-and-determinism.md#what-lua-loses)) |
| No finalizers, no weak tables, no collector control, no addresses in `tostring`, `print` or `%p` | pending | [what Lua loses](../../../sdk/sandbox-and-determinism.md#what-lua-loses) |
| Mod code runs only at load, in the definitions phase, on a land's load and at one step of each turn after the game's code | pending | [when mod code runs](../../../sdk/sandbox-and-determinism.md#when-mod-code-runs); a new step of `src/GameTurnOrder.h` |
| A mod's random numbers come from the game's synchronised stream in the turn, and the local stream in drawing | pending | [random numbers](../../../sdk/sandbox-and-determinism.md#random-numbers); `GameRandomInterface` |
| A mod's random draws are named by its id and script line in the random trace | pending | [random numbers](../../../sdk/sandbox-and-determinism.md#random-numbers) |
| A hook that errs, or runs past its instruction budget, is stopped for the game, the other mods carrying on | pending | [when mod code runs](../../../sdk/sandbox-and-determinism.md#when-mod-code-runs) |
| Each mod has its own Lua state with a memory cap: past it, a hook fails as an error and a stage refuses the mod | pending | [limits](../../../sdk/sandbox-and-determinism.md#limits-instructions-and-memory) |
| Lua's string hash seed and its sort's pivot are fixed in our Lua build | pending | [fixed inside Lua](../../../sdk/sandbox-and-determinism.md#fixed-inside-lua); `vcpkg-overlay-ports/lua` |
| The mathematical functions the C runtime may round differently are left out, and a script using `^` is refused with its line | pending | [mathematics](../../../sdk/sandbox-and-determinism.md#mathematics) |

## The mod set and saved games

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod keeps a global record of its own, saved with the game in the side file under its namespaced id and read back before the land-loaded hook | pending | [foundation](../../../sdk/api.md#foundation-mod-state-and-mod-components) |
| A mod declares components of typed fields and the kinds they sit on, and reads and writes them on things | pending | [foundation](../../../sdk/api.md#foundation-mod-state-and-mod-components) |
| A mod's components are saved in the side file, each thing named by its place in the save's object order, and go with their thing when it is destroyed | pending | [foundation](../../../sdk/api.md#foundation-mod-state-and-mod-components) |
| With mods on, the mods' state counts in the per-turn state hash | pending | [foundation](../../../sdk/api.md#foundation-mod-state-and-mod-components) |
| A mod exports a table that the mods requiring it read, and cannot write | pending | [between mods](../../../sdk/api.md#between-mods-d17) |
| The loaded mods have one hash over the SDK version, the API level and each mod's id, version and files in load order | pending | [the mod set hash](../../../sdk/sandbox-and-determinism.md#the-mod-set-hash) |
| A save made with mods writes the mod set and its variants into a side file; a save without mods is unchanged | pending | [the mod set hash](../../../sdk/sandbox-and-determinism.md#the-mod-set-hash) |
| Loading a save made with other mods is never refused: a panel names each mod missing, off or at another version, and the base kinds come back | pending | [new kinds are variants](../../../sdk/game-data.md#new-kinds-are-variants) |

## Tests and examples

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| With no mod switched on, the game is identical in the trains' checks | pending | [no mod, no change](../../../sdk/testing.md#no-mod-no-change) |
| The manifest, load order, hash, sandbox, host and table patch rules have unit tests with fakes | pending | [unit tests](../../../sdk/testing.md#unit-tests-with-fakes) |
| An example mod for each stage loads in an integration test that runs twice to the same state hash | pending | [the example mods](../../../sdk/testing.md#the-example-mods); `examples/mods/` |

## World queries

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod reads the ground type at a point, as the game reads it per cell | pending | [D19](../../../sdk/api.md#world-queries-and-replaceable-services-d19); the rest of the queries on [world](world.md) |

## Online: mods in network games

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| Online: the lobby refuses a player whose mod set hash differs, naming the mods that differ | pending | [the mod set hash](../../../sdk/sandbox-and-determinism.md#the-mod-set-hash); waits for network play |

## The data and control stages

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| The data stage edits one table of everything, the original's kinds under `base:`, and later mods see earlier mods' edits | pending | [architecture](../../../sdk/architecture.md#the-data-stage) |
| The data stage's result is frozen and hashed, and the checks run on it | pending | [architecture](../../../sdk/architecture.md#the-data-stage) |
| The control stage answers the game's events; `sdk.on.nth_turn(n)` for the clock | pending | [architecture](../../../sdk/architecture.md#the-control-stage) |
| Two mods hooking one decision run in load order, the first choice winning | pending | [architecture](../../../sdk/architecture.md#the-control-stage) |
| A mod of another major API, or a framework out of the range it requires, is refused with a plain message | pending | [versions](../../../sdk/architecture.md#versions) |

## Settings and the Mods tab

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| The Mods page is the Escape menu's fourth tab, shown as the menu opens, with each mod's preview, name, version, author and switch | pending | [the Mods tab](../../../sdk/mods.md#the-mods-tab); code on sdk/main |
| A mod declares its settings in the data stage: toggles, sliders and choices with defaults | pending | [settings](../../../sdk/mods.md#settings-d22) |
| The Mods tab shows each mod's settings, and the player changes them in game | pending | [settings](../../../sdk/mods.md#settings-d22) |
| Settings are kept per profile in `mods_config/<modid>.txt`, editable by hand; a bad value falls back to the default with a log line | pending | [settings](../../../sdk/mods.md#settings-d22) |
| A `local` setting applies at once and is in no hash; a `play` setting is fixed as a game starts, saved and hashed | pending | [settings](../../../sdk/mods.md#settings-d22) |
| `sdk.settings.get` reads a setting; `hidden` ones are file-only | pending | [settings](../../../sdk/mods.md#settings-d22) |

## Tools for modders

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| `--mod-check <folder>` checks a mod's layout, ids, manifest, data, settings, assets, dependencies and hook order, naming the file and the line | pending | [tools](../../../sdk/architecture.md#tools-for-modders-debug-mode-only) |
| A mod's local assets and settings reload while playing, in debug mode | pending | [tools](../../../sdk/architecture.md#tools-for-modders-debug-mode-only) |
| A mod template, `examples/mods/template`, with short guides | pending | [tools](../../../sdk/architecture.md#tools-for-modders-debug-mode-only) |

## Online, later: desync tools

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| Online: a per-turn hash of the mods' state on the game's state hash, and a desync report naming the first mod table that differs | pending | [desync tools](../../../sdk/architecture.md#online-later-desync-tools) |

## Quests and the player's choices

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod's CHL quests are compiled at load and run on the LHVM beside the original's | pending | [quests](../../../sdk/api.md#quests-and-campaigns-d26) |
| Lua starts and stops a mod's quests | pending | [quests](../../../sdk/api.md#quests-and-campaigns-d26) |
| A mod brings land scripts and new lands | pending | [quests](../../../sdk/api.md#quests-and-campaigns-d26) |
| A campaign is data: its lands, their order, its scripts and its starting state | pending | [quests](../../../sdk/api.md#quests-and-campaigns-d26) |
| A mod adds temple styles and colour sets; a player's choice of them is a play setting | pending | [the player's choices](../../../sdk/game-data.md#the-players-choices-as-data-d27) |
