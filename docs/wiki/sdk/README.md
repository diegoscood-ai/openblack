# The Lua SDK

## Summary

openblack's mods are going to be able to run code, in the manner of Project Zomboid's and RimWorld's mods: a mod is a
folder with a manifest, its data files and Lua scripts, and in time a mod can change anything in the game. The user
chose this on 2026-12-10 ([decisions](../project/decisions.md), CLAUDE.md Part 5): "un SDK en lua tipo project zomboid
o rimworld para poder modificar todo. Por el momento solo lo que ya tenemos cerrado." Later, online games with mods.

This section is the SDK's design and what of it is built. Built: the loader library and its handshake
([the minimal mod loader](../project/mod-loader.md)), one manifest (`mod.txt`), one folder layout, the settings, data
and control stages in a sandboxed Lua state per mod, modules and a required mod's modules, the Mods tab and its
settings pages, the Serapeum Library (`serapeum_library`) and the example mods (`examples/mods/`). The rest comes in stages, each a
measured series.

**Status: design accepted (2026-12-10); the foundation, the layout of 2026-12-16 and the first stages built.** The
planned features are rows in [the SDK's progress pages](../project/progress/sdk/foundation.md), counted in the SDK's
own part of the dashboard, in no score of the original game's.

## The original

Black & White has no mod system. Players modified it by editing its data packs, `info.dat` and the land scripts by
hand, and by compiling new challenge scripts with the Creature Isle tools ([media files and data
packs](../formats/media-files.md#the-installations-pack)). openblack's data mods already reach all of that, without
touching the game's own folder: a switched-on mod's file replaces the game's file of the same path. Everything in this
section is openblack's own addition, under the rules of CLAUDE.md Part 5.

## openblack

### The principles

1. **No mod, no change.** With no mod switched on (or without `ModLoader.dll`) the game is identical, bit for bit, and
   the trains measure it on every code joint as they do today ([testing](testing.md)).
2. **Only what is closed, in the order the first big mod needs.** The API reaches only systems whose progress rows
   are done or nearly done. Its first target is the user's economy-and-society mod (2026-12-10), so the stages follow
   what that mod needs first: the foundation with mod state in saves and mod components, then meshes and textures,
   vegetation, buildings, towns and villagers, animals, and the creature last ([the API by stage](api.md)).
3. **Mods change the game through the game's own paths.** A mod's write goes through the same functions the land
   scripts and the challenge scripts' natives call, which the trains already measure; it never reaches into a system's
   private state.
4. **Deterministic from the first line.** Mod code runs only at fixed points of the game turn, draws random numbers
   only from the game's streams, has no clock, no file access and no address-dependent behaviour, so that two machines
   running the same mods compute the same game ([sandbox and determinism](sandbox-and-determinism.md)). The numbers
   that cross into the game are integers or the game's own floats; a mod's fractions are fixed-point.
7. **A hook costs nothing unused.** A hook inside the game's code (an event, a modifier point, a decision) is one check
   of `Locator::modScripts` and of a registered hook; with none, the native code runs as it is, and the trains measure
   that each such commit is identical.
5. **The same mods for every player.** The mod set (the switched-on mods, their versions and their files' contents,
   in load order) has one hash; an online game, a saved game and a replay carry it, and every player must match it.
6. **The SDK follows the game.** As today's handshake: the SDK adapts to the game's code, never holds it back, and a
   mod written for an older API level is refused with one log line, never kept working by compatibility code.

### The pages

| Page | What it decides |
|---|---|
| [The Lua runtime and the binding](runtime.md) | Lua 5.4 from vcpkg, built into the mod loader library, the game's side of the seam |
| [The SDK's architecture](architecture.md) | the three layers (the engine core, the Serapeum Library, content), the settings, data and control stages, versions, the modders' tools |
| [Mods: layout, manifest and load order](mods.md) | the folder of a mod, `mod.txt`, namespaced ids, dependencies, modules between mods, load order, the Serapeum Library and roles, settings, the Mods tab |
| [Sandbox and determinism](sandbox-and-determinism.md) | what Lua keeps and loses, when mod code runs, random numbers, the mod set hash, saves, online |
| [Game data: tables, meshes and textures](game-data.md) | how a mod extends `info.dat`, the mesh and texture packs and the resource caches |
| [The API by stage](api.md) | the stages in the economy mod's order, the systems, components and caches each touches, and the rows that show them closed |
| [Testing the SDK](testing.md) | the no-mod identity, unit tests with fakes, the example mods |
| [Your first mod on the Serapeum Library](first-mod.md) ([es](first-mod.es.md)) | two screens, step by step from the template: mod.txt, a settings page with a preset and objects, a plant from a picture, a test, reading the Mods tab's signs and mods_report.txt |
| [Making a mod: a modder's guide](guide.md) | the first page for a modder: a mod's folder, mod.txt, plants through the Serapeum Library, an animal from a .glb, a building's look, settings, load steps, with the example mods |
| [How to make a deer](how-to-make-a-deer.md) | the model how-to page: a new animal with traits and no Lua |
| [The SDK's libraries, layer by layer](libraries.md) | the Serapeum Library and its modules `serapeum_library.settings`, `serapeum_library.kinds`, `serapeum_library.land` (built); the layers planned on it: assets, creatures, buildings, crops, towns, the economy and the villagers' paths |
| [Plants](plants.md) and [critters](critters.md) | the plants' and the critters' passes, the Serapeum Library's nature settings, and the `plants` and `critters` mods |
| [Animals](animals.md) | the Serapeum Library's herds, placed by the land's words once a land, and the `animals` mod |
| [Land textures](land-textures.md) | the retexture role: each land's textures by their content, in a folder a land, replaced land by land |
| [Models](models.md) | a mod's .glb in place of one of the original's meshes: its parts, its physics part, its checks |
| [Shaders](shaders.md) | every mod's shaders in the Serapeum Library's `shaders/`, compiled by the game's build, never embedded in the game |
| [Online roles](online-roles.md) | each mod's role online (`required`, `client`, `offline`) and the mod set check at join |
| [Texture map](texture-map.md) | where each of the game's textures lives, its file and form, and what a mod can change of it today |
| [The economy's gap map](economy-gap-map.md) | each feature of the user's economy mod, what the SDK covers, the piece missing, its size and order |
| [Planned features](../project/progress/sdk/foundation.md) | the SDK's rows, all pending: [foundation](../project/progress/sdk/foundation.md), [meshes and textures](../project/progress/sdk/meshes_and_textures.md), [vegetation](../project/progress/sdk/vegetation.md), [buildings](../project/progress/sdk/buildings.md), [towns and villagers](../project/progress/sdk/towns_and_villagers.md), [world](../project/progress/sdk/world.md), [rendering](../project/progress/sdk/rendering.md), [animals](../project/progress/sdk/animals.md), [creatures](../project/progress/sdk/creatures.md) |

### Decisions recommended

Each is argued on its page. The coordinator accepted D1 to D12 on 2026-12-10, with the changes written into
them here; D13 and D14 are the user's of the same day, D15 to D17 the coordinator's, from the economy mod's
requirements and the user's assets, and D18 to D22 the user's; D23 to D25 follow Factorio, the closest model (all Lua, lockstep, the same mods for every player); D26 and D27 are the user's.

| # | Decision | Why | Page |
|---|---|---|---|
| D1 | Lua 5.4 (vcpkg `lua` 5.4.8, feature `cpp`) with sol2 3.5.0, both already in our vcpkg submodule; no LuaJIT, no Luau | the ports exist with no vcpkg folder change; 5.4 has integers, is the reference implementation and is what both model games' communities know; LuaJIT stays on 5.1 and its JIT adds platform-dependent floating point | [runtime](runtime.md#lua-54-from-vcpkg) |
| D2 | Lua lives inside `ModLoader.dll`, not in the game; the game hands the library one versioned C table of host functions | the exe without the library carries no Lua at all, so "no mod, no change" holds by construction; the seam is already hashed into the SDK version | [runtime](runtime.md#where-lua-lives) |
| D3 | sol2 3.5.0 in the manifest for the usertypes the stages need; the minimal host's few functions use the Lua C API directly, behind the C seam | the minimal host has a handful of functions, where sol2's templates cost compile time for nothing; usertypes (handles, vectors, kinds) are where sol2 pays, and the seam is plain C, so either binding can sit behind it | [runtime](runtime.md#the-binding) |
| D4 | every mod's code is Lua: data is Lua tables through small helpers. The one manifest is plain text, `mod.txt` of `key: value` lines (the user's, 2026-12-13), for code mods and data mods alike, and the player's settings file plain `key = value`, both read without running code | one language for modders, as Factorio's and Project Zomboid's; the manifest readable by people who don't code; checked at load like data, with messages naming the file and the line | [mods](mods.md#the-manifest-modtxt) |
| D5 | load order: dependencies first, then `load_after` / `load_before`, ties by mod id; the **last** mod in the order wins an override (D13: overrides only) | a mod that depends on another must be able to override it, as in RimWorld; it reverses the data mods' first-wins rule of 2026-10-22 ([decisions](../project/decisions.md)) | [mods](mods.md#load-order) |
| D6 | two stages kept apart, as Factorio's: the data stage (`data.lua`) runs once at start in load order and only builds and edits one table of everything, then frozen and hashed; the control stage (`control.lua`) answers events and hooks in play | the definitions settle before any land and can be checked as data; play code never edits definitions | [architecture](architecture.md#the-data-stage) |
| D7 | one Lua state per mod, with a memory cap (a counting `lua_Alloc`) and an instruction budget; `pairs` and `next` sorted; no `__gc`, no weak tables, no addresses in `tostring` or `%p`; Lua's string hash seed and sort pivot fixed in our Lua build; `sin`, `cos`, `exp`, `log` and the `^` operator left out | Lua's own table order, its seed, its sort and the C runtime's transcendental functions depend on addresses, the time or the machine | [sandbox](sandbox-and-determinism.md#what-lua-loses) |
| D8 | a new kind made by a mod is a **variant** of an existing kind: an existing `info.dat` row plus overrides and its own meshes | the original's tables are fixed arrays by enum; a variant is saved as its base kind plus a side record, so a save still loads, as the base kind, without the mod | [game data](game-data.md#new-kinds-are-variants) |
| D9 | a replaced mesh is visual only unless the mod says it changes play; the object sizes keep reading the original mesh's box | the user's mesh pack stops 25 of Land 1's trees being made because its boxes are bigger; a visual mod should not change the game | [game data](game-data.md#replaced-meshes-visual-or-in-play) |
| D10 | the mod set hash: SHA-256 over the SDK version, then each mod's id, version and files in load order; shown on the Mods page and kept in saves | one number for "the same mods", ready for the online lobby | [sandbox](sandbox-and-determinism.md#the-mod-set-hash) |
| D11 | the Lua API mirrors the land script commands and the challenge natives by meaning, not the LHVM's stack | those are closed (scripts 100%) and measured; mirroring their meanings keeps every write on a measured path | [api](api.md#the-shape-of-the-api) |
| D12 | example mods under `examples/mods/`, one per stage, loaded by integration tests | the examples are the SDK's documentation and its tests at once | [testing](testing.md#the-example-mods) |
| D13 | namespaced ids: everything a mod adds is `<modid>:<name>`, the original's things are `base:`; a mod changes an original thing only by naming its base id; two mods overriding one base id is a reported conflict, decided by the load order | the user's (2026-12-10, "en plan minecraft"): two mods never collide on what they add, and a save names a missing mod exactly | [mods](mods.md#ids-d13) |
| D14 | one folder layout for every mod (2026-12-16): `mod.txt`, `settings.lua`, `data.lua` and `control.lua` at the root; `scripts/` (modules), `assets/` (pictures, models, sounds, named `assets/<name>` without the extension), `replace/` (files replacing the game's of the same path), `text/`, `tests/`, `preview.png`, `README.md`; `cache/` and `shaders/` made by the game | the user's (2026-12-10, 2026-12-16): the same place for the same thing in every mod, checked by the loader and reported on the Mods page | [mods](mods.md#a-mods-folder-d14) |
| D15 | the asset import: a mod's models as binary glTF (`.glb`) through cgltf, its textures as PNG through stb_image, both only in `ModLoader.dll`; a `.glb` becomes an in-memory L3D given to the game's own buffer path, a PNG an RGBA8 texture at its own size; replacements map onto the original's submeshes by index (`BW_sNN_pNN`); animals and creatures come either on an original skeleton (joints `BW_sNN_bNNN`) with the original clips, or, later, with a new skeleton and new glTF clips mapped to the game's animation ids, or mixed, a clip with no mapping falling back to the base's | the user's mods are made in `.glb` and `.png`, on the original's skeletons first; cgltf is one C header with no dependencies, and stb is already a dependency | [game data](game-data.md#models-on-an-original-skeleton-or-with-their-own-d15) |
| D16 | modular models: a pack's `.glb` slot nodes and alternatives, and its `modular_catalog.json` materials per object; a thing's chosen variant per slot (`sdk.model.set_slot`) and material per object (`sdk.model.set_material`) in a `components::ModelSlots`, set in the turn, saved, read by drawing only; the box and LODs come from the whole model unless a slot is declared in play | the user's packs are modular (a cart's loads, a roof's culture fabrics); what a thing shows must not change play | [the API, stage (a)](api.md#a-meshes-and-textures) |
| D17 | between mods (2026-12-16): `require("<mod>.<module>")` of a mod named in `requires` runs that mod's `scripts/<module>` in the caller's own Lua state, its own copy, nothing shared; `sdk.text.get("<mod>:<key>")` reads its texts; a module of one's own named after a required mod refuses the mod | the economy mod is split into dependent `econ_*` mods, and the Serapeum Library gives the content mods its libraries; each mod keeps its own state, so it stays the one writer of it, and nothing crosses between states | [the API](api.md#between-mods-d17) |
| D18 | behaviour in three layers: traits in the data stage, fields of a variant's `data.copy` (`data.copy("base:Horse", { fears_humans = true, ... })`, the main way, each served by a built-in, tested C++ behaviour on the game's own states), a decision hook in the control stage at the game's own decision point, and new states made of the game's movement and animation primitives | the user's: a boar or a deer that runs from people, and every new animal and villager task, must be simple to write; the original's own states give the moves | [behaviour](api.md#behaviour-d18) |
| D19 | world queries and replaceable services, in this order: read-only synchronised terrain queries (ground type, altitude, slope, water, climate and season, near a town or a forest); vegetation that bends to the hand and to moving things, drawing only on the local stream; then services a mod with `affects: play` may replace behind their Locator interface, path finding first (an SDK planner a mod chooses and tunes, and a bounded cost hook, never a search in Lua) | the user's: grass and plants by ground type, a living-looking land, better routes; the heavy work stays in tested C++ and the original's service stays the default | [world queries](api.md#world-queries-and-replaceable-services-d19) |
| D20 | rendering assets beyond the original's: a mod's terrain texture sets (larger, or the originals scaled by 2 or 4), normal, specular and height maps for meshes and the terrain through shader variants that exist only when a mod supplies a map, height maps for drawing only unless the mod changes play through the land's data; PNG first | the user's: richer looks when a mod brings them; with no mod the original's shaders and passes run unchanged, pixel for pixel | [game data](game-data.md#rendering-assets-beyond-the-originals-d20) |
| D21 | every change to the original is a mod, the engine's own new capabilities too: they are reached through the one Serapeum Library, `serapeum_library` (its modules and its nature settings, the shaders the mods draw with), and through roles a content mod takes (`sdk.define.retexture()`, `sdk.define.display()`), the heavy work in the game's C++; the game names no content mod, and the code behind them is unreachable until such a mod is on | the user's: without mods openblack reads nothing extra and takes the original's paths only, and a content mod says plainly what it needs | [framework mods](mods.md#framework-mods-d21) |
| D22 | mod settings: `settings.lua` runs first and returns the list of the mod's settings, each a table with its `id`, `type` and keys (`serapeum_library.settings` makes them), shown in the Mods tab, kept per profile in `<profile>/mods_config/<modid>.txt` as `key = value` lines the player may edit; `affects = "look"` (the default) ones are each player's, `affects = "play"` ones change the game, every online player having them alike, from the next land | the user's: the plants' distance and density, as Minecraft's mod options | [settings](mods.md#settings-d22) |
| D23 | events, never polling: the control stage answers the game's events and decision hooks for chosen kinds, with `sdk.on.nth_turn(n)` for the few clock needs; two mods hooking one decision run in load order, the first choice wins, the order shown by `--mod-check` | no per-thing per-turn Lua; nothing replaced silently | [architecture](architecture.md#the-control-stage) |
| D24 | versions: the engine's API one level (`api: 1`), mods semantic versions with ranges in `requires`; a mismatch refuses the mod with a plain message | a breaking change is always seen, never half-run | [architecture](architecture.md#versions) |
| D25 | online later: a per-turn hash of the mods' state on the game's state hash, and a desync report naming the first mod table that differs; designed now, built with network play | lockstep needs to find a desync quickly | [architecture](architecture.md#online-later-desync-tools) |
| D26 | quests and campaigns in the original's own language: a mod brings CHL challenge scripts as text, compiled at load by our CHL compiler (`components/lhvmcompiler`, in the tree and in raffclar's, not upstream's) and run on the LHVM, plus land scripts and new lands; Lua starts and stops a mod's quests; a campaign is data (its lands, their order, its script files, its starting state), so a second one such as the expansion Creature Isle, from the player's own install and never shipped by us, can come later as a mod | the quest language stays compatible with the original's and the expansion's scripts; the one exception to "every mod is Lua" | [architecture](architecture.md#the-one-exception-to-every-mod-is-lua-quests-in-chl-d26) |
| D27 | the player's choices as data: temple (citadel) styles and player colours are `data` entries a mod adds (the temple parts' meshes and slots, colour sets); which one a player uses is a `play` setting, kept in the save and in the mod set's hash | more temples and colours without core changes, and the same choice on every machine | [game data](game-data.md#the-players-choices-as-data-d27) |
| D28 | online roles: each mod is `required` (the default), `client` (this machine's look only, proven not to touch play: refused otherwise) or `offline`; the mod set hash counts the `required` mods only; at join the engine names every difference, and later downloads the host's required mods into a per-server cache | online is open; a mod written now carries its role, and a picture pack never splits a game's mod set | [online roles](online-roles.md) |

### Roadmap to M1

M1, "a working SDK", is done when four example mods run end to end, from the Mods tab to a save and a load, each an
integration test: a building upgrade (a `.glb` replacing a base mesh), the boar (the flee-from-people trait), the cart
(slots and materials) and a small CHL quest on Land 1 ([milestone M1](architecture.md#milestone-m1-a-working-sdk)).
The first three are built (`example_building_upgrade`, `animals`, `example_cart`); the CHL quest (sdk-chl) and the
`habitat` trait (sdk-habitat) are not.

What is built, by area, with its page:

- **The foundation:** the host, the sandbox and the turn step; one manifest, the layout and the stages; modules and a
  required mod's modules; mod state in saves and mod components; the load order and its refusals; a save's mod list
  and the question before a load ([mods](mods.md), [sandbox](sandbox-and-determinism.md)).
- **Settings and the Mods tab:** the settings stage, the settings pages, previews, the status signs, the debug panel and the mods report
  ([mods](mods.md#settings-d22), [the Mods tab](mods.md#the-mods-tab)).
- **Meshes and textures:** the glTF and PNG import, replaced meshes and buildings' looks, variants' own models,
  modular models' slots and materials, the retexture role ([game data](game-data.md), [land textures](land-textures.md)).
- **The world and the towns:** variants made in play, flocks, buildings built by the town, the ground and the land's
  reads, the towns' stores, sending a living, jobs, owners, residents, the attach, the modifier points and the
  decision hook ([the API](api.md)).
- **Nature:** the plants' and the critters' passes, the ambiences, the Serapeum Library's nature settings
  ([plants](plants.md), [critters](critters.md)).
- **Load steps:** a mod's work behind the loading screen ([load steps](api.md#load-steps)).

M2 and later: the economy's resources, path finding, the material maps, the campaign as data, and the rest of the
stages.

### For the user

Open: the two product choices for the user, in Spanish as the user writes (the coordinator puts them in
`coordination/PARA_EL_USUARIO.md`); the rest are the decisions above:

1. **¿Hasta dónde llega "modificar todo" antes del online?** La propuesta: los mods cambian modelos, texturas, valores
   de `info.dat` y crean variantes de árboles, edificios, animales y criaturas, y pueden actuar en cada turno a través
   de los mismos comandos que usan los scripts de las tierras. No podrían, hasta más tarde, cambiar la mente de la
   criatura, los milagros ni la interfaz. ¿Basta así para empezar, o algo de eso tiene que estar desde el principio?
2. **¿Un mod visual puede cambiar la partida?** Con el paquete de mallas grande se dejan de crear 25 árboles de la
   Tierra 1. La propuesta (D9): una malla sustituida solo cambia lo que se ve, salvo que el mod diga que cambia la
   partida. ¿De acuerdo?

## Pending

- The rest of the stages, built one by one ([the SDK's progress pages](../project/progress/sdk/)).
