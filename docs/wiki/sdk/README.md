# The Lua SDK

## Summary

openblack's mods are going to be able to run code, in the manner of Project Zomboid's and RimWorld's mods: a mod is a
folder with a manifest, its data files and Lua scripts, and in time a mod can change anything in the game. The user
chose this on 2026-12-10 ([decisions](../project/decisions.md), CLAUDE.md Part 5): "un SDK en lua tipo project zomboid
o rimworld para poder modificar todo. Por el momento solo lo que ya tenemos cerrado." Later, online games with mods.

This section is the **design**. No SDK code is written yet beyond the minimal mod loader that already ships
([The minimal mod loader](../project/mod-loader.md)): the loader library, its handshake, the mods' manifests, the Mods
page and the data mods. The code comes in stages once the design is accepted, each a measured series.

**Status: design accepted (2026-12-10), the minimal host being written.** The planned features are rows in [the SDK's progress pages](../project/progress/sdk/foundation.md), counted
in the SDK's own part of the dashboard, in no score of the original game's.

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
| [The SDK's architecture](architecture.md) | the three layers (core, framework mods, content), the data and control stages, versions, the modders' tools |
| [Mods: layout, manifest and load order](mods.md) | the folder of a mod, `mod.lua`, namespaced ids, dependencies, load order, framework mods, settings, the Mods tab |
| [Sandbox and determinism](sandbox-and-determinism.md) | what Lua keeps and loses, when mod code runs, random numbers, the mod set hash, saves, online |
| [Game data: tables, meshes and textures](game-data.md) | how a mod extends `info.dat`, the mesh and texture packs and the resource caches |
| [The API by stage](api.md) | the stages in the economy mod's order, the systems, components and caches each touches, and the rows that show them closed |
| [Testing the SDK](testing.md) | the no-mod identity, unit tests with fakes, the example mods |
| [Making a mod: a modder's guide](guide.md) | the first page for a modder: a mod's folder, mod.lua, plants through grass, an animal from a .glb, a building's look, settings, roles, with the example mods |
| [How to make a deer](how-to-make-a-deer.md) | the model how-to page: a new animal with traits and no Lua |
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
| D4 | every mod is Lua: the manifest is `mod.lua`, which returns a table, read with no globals and a small budget; data is Lua tables through small helpers; only the player's settings file is plain `key = value` (read without running code). A `mod.txt` of format 1 stays a flat data mod | one language for modders, as Factorio's and Project Zomboid's; checked at load like data, with messages naming the file and the line | [mods](mods.md#the-manifest-modlua) |
| D5 | load order: dependencies first, then `load_after` / `load_before`, ties by mod id; the **last** mod in the order wins an override (D13: overrides only) | a mod that depends on another must be able to override it, as in RimWorld; it reverses the data mods' first-wins rule of 2026-10-22 ([decisions](../project/decisions.md)) | [mods](mods.md#load-order) |
| D6 | two stages kept apart, as Factorio's: the data stage (`data.lua`) runs once at start in load order and only builds and edits one table of everything, then frozen and hashed; the control stage (`control.lua`) answers events and hooks in play | the definitions settle before any land and can be checked as data; play code never edits definitions | [architecture](architecture.md#the-data-stage) |
| D7 | one Lua state per mod, with a memory cap (a counting `lua_Alloc`) and an instruction budget; `pairs` and `next` sorted; no `__gc`, no weak tables, no addresses in `tostring` or `%p`; Lua's string hash seed and sort pivot fixed in our Lua build; `sin`, `cos`, `exp`, `log` and the `^` operator left out | Lua's own table order, its seed, its sort and the C runtime's transcendental functions depend on addresses, the time or the machine | [sandbox](sandbox-and-determinism.md#what-lua-loses) |
| D8 | a new kind made by a mod is a **variant** of an existing kind: an existing `info.dat` row plus overrides and its own meshes | the original's tables are fixed arrays by enum; a variant is saved as its base kind plus a side record, so a save still loads, as the base kind, without the mod | [game data](game-data.md#new-kinds-are-variants) |
| D9 | a replaced mesh is visual only unless the mod says it changes play; the object sizes keep reading the original mesh's box | the user's mesh pack stops 25 of Land 1's trees being made because its boxes are bigger; a visual mod should not change the game | [game data](game-data.md#replaced-meshes-visual-or-in-play) |
| D10 | the mod set hash: SHA-256 over the SDK version, then each mod's id, version and files in load order; shown on the Mods page and kept in saves | one number for "the same mods", ready for the online lobby | [sandbox](sandbox-and-determinism.md#the-mod-set-hash) |
| D11 | the Lua API mirrors the land script commands and the challenge natives by meaning, not the LHVM's stack | those are closed (scripts 100%) and measured; mirroring their meanings keeps every write on a measured path | [api](api.md#the-shape-of-the-api) |
| D12 | example mods under `examples/mods/`, one per stage, loaded by integration tests | the examples are the SDK's documentation and its tests at once | [testing](testing.md#the-example-mods) |
| D13 | namespaced ids: everything a mod adds is `<modid>:<name>`, the original's things are `base:`; a mod changes an original thing only by naming its base id; two mods overriding one base id is a reported conflict, decided by the load order | the user's (2026-12-10, "en plan minecraft"): two mods never collide on what they add, and a save names a missing mod exactly | [mods](mods.md#ids-d13) |
| D14 | one folder layout for every mod: `mod.lua`, `data.lua`, `control.lua`, `preview.png`, `scripts/`, `meshes/`, `animations/`, `textures/`, `sounds/`, `text/`, `override/` (assets only); format 1 flat data mods still read, with a log line | the user's (2026-12-10): the same place for the same thing in every mod, checked by the loader and reported on the Mods page | [mods](mods.md#a-mods-folder-d14) |
| D15 | the asset import: a mod's models as binary glTF (`.glb`) through cgltf, its textures as PNG through stb_image, both only in `ModLoader.dll`; a `.glb` becomes an in-memory L3D given to the game's own buffer path, a PNG an RGBA8 texture at its own size; replacements map onto the original's submeshes by index (`BW_sNN_pNN`); animals and creatures come either on an original skeleton (joints `BW_sNN_bNNN`) with the original clips, or, later, with a new skeleton and new glTF clips mapped to the game's animation ids, or mixed, a clip with no mapping falling back to the base's | the user's mods are made in `.glb` and `.png`, on the original's skeletons first; cgltf is one C header with no dependencies, and stb is already a dependency | [game data](game-data.md#models-on-an-original-skeleton-or-with-their-own-d15) |
| D16 | modular models: a pack's `.glb` slot nodes and alternatives, and its `modular_catalog.json` materials per object; a thing's chosen variant per slot (`sdk.model.set_slot`) and material per object (`sdk.model.set_material`) in a `components::ModelSlots`, set in the turn, saved, read by drawing only; the box and LODs come from the whole model unless a slot is declared in play | the user's packs are modular (a cart's loads, a roof's culture fabrics); what a thing shows must not change play | [the API, stage (a)](api.md#a-meshes-and-textures) |
| D17 | between mods: a mod may export one Lua table (`sdk.export`) for the mods that require it, which reach it through `sdk.mods.get(id)` as a read only proxy: its functions run in the exporting mod's own state, on the caller's instruction budget, and only plain data crosses, copied (numbers, strings, booleans, tables of those); a mod not required or not loaded gives nil and one log line | the economy mod is split into dependent `econ_*` mods, and framework mods (`grass`) give the content mods an API; each mod keeps its own state, so it stays the one writer of it, and a copy of plain data in sorted key order is the same on every machine | [the API](api.md#between-mods-d17) |
| D18 | behaviour in three layers: traits in the data stage through `behaviour_traits`'s helpers (`animal "deer" { fears_humans = true, ... }`, the main way, each served by a built-in, tested C++ behaviour on the game's own states), a decision hook in the control stage at the game's own decision point, and new states made of the game's movement and animation primitives | the user's: a boar or a deer that runs from people, and every new animal and villager task, must be simple to write; the original's own states give the moves | [behaviour](api.md#behaviour-d18) |
| D19 | world queries and replaceable services, in this order: read-only synchronised terrain queries (ground type, altitude, slope, water, climate and season, near a town or a forest); vegetation that bends to the hand and to moving things, drawing only on the local stream; then services a mod with `changes_play: yes` may replace behind their Locator interface, path finding first (an SDK planner a mod chooses and tunes, and a bounded cost hook, never a search in Lua) | the user's: grass and plants by ground type, a living-looking land, better routes; the heavy work stays in tested C++ and the original's service stays the default | [world queries](api.md#world-queries-and-replaceable-services-d19) |
| D20 | rendering assets beyond the original's: a mod's terrain texture sets (larger, or the originals scaled by 2 or 4), normal, specular and height maps for meshes and the terrain through shader variants that exist only when a mod supplies a map, height maps for drawing only unless the mod changes play through the land's data; PNG first | the user's: richer looks when a mod brings them; with no mod the original's shaders and passes run unchanged, pixel for pixel | [game data](game-data.md#rendering-assets-beyond-the-originals-d20) |
| D21 | framework mods: every change to the original is a mod, the engine's own new capabilities too; they ship as Lua framework mods maintained with the SDK on the core's API, the heavy work in the core's C++ (`render_plus`, `terrain_plus`, `grass`, `pathfinding_plus`, `behaviour_traits`, `display_options`), which content mods require; the code behind them is in the exe but unreachable until its framework mod is on, with one log line naming it | the user's: without mods openblack reads nothing extra and takes the original's paths only, and a content mod says plainly which capabilities it needs | [framework mods](mods.md#framework-mods-d21) |
| D22 | mod settings: declared in the data stage (`setting "id" { type = ..., default = ..., kind = "local" or "play" }`), shown in the Mods tab, kept per profile in `<profile>/mods_config/<modid>.txt` as `key = value` lines the player may edit; `local` ones are each player's and in no hash, `play` ones are fixed as a game starts, kept in the save and in the mod set's hash | the user's: the grass mod's distance and density, as Minecraft's mod options | [settings](mods.md#settings-d22) |
| D23 | events, never polling: the control stage answers the game's events and decision hooks for chosen kinds, with `sdk.on.nth_turn(n)` for the few clock needs; two mods hooking one decision run in load order, the first choice wins, the order shown by `--mod-check` | no per-thing per-turn Lua; nothing replaced silently | [architecture](architecture.md#the-control-stage) |
| D24 | versions: the core API one number (`api = 1`), framework mods semantic versions with ranges in `requires`; a mismatch refuses the mod with a plain message | a breaking change is always seen, never half-run | [architecture](architecture.md#versions) |
| D25 | online later: a per-turn hash of the mods' state on the game's state hash, and a desync report naming the first mod table that differs; designed now, built with network play | lockstep needs to find a desync quickly | [architecture](architecture.md#online-later-desync-tools) |
| D26 | quests and campaigns in the original's own language: a mod brings CHL challenge scripts as text, compiled at load by our CHL compiler (`components/lhvmcompiler`, in the tree and in raffclar's, not upstream's) and run on the LHVM, plus land scripts and new lands; Lua starts and stops a mod's quests; a campaign is data (its lands, their order, its script files, its starting state), so a second one such as the expansion Creature Isle, from the player's own install and never shipped by us, can come later as a mod | the quest language stays compatible with the original's and the expansion's scripts; the one exception to "every mod is Lua" | [architecture](architecture.md#the-one-exception-to-every-mod-is-lua-quests-in-chl-d26) |
| D27 | the player's choices as data: temple (citadel) styles and player colours are `data` entries a mod adds (the temple parts' meshes and slots, colour sets); which one a player uses is a `play` setting, kept in the save and in the mod set's hash | more temples and colours without core changes, and the same choice on every machine | [game data](game-data.md#the-players-choices-as-data-d27) |
| D28 | online roles: each mod is `required` (the default), `client` (this machine's look only, proven not to touch play: refused otherwise) or `offline`; the mod set hash counts the `required` mods only; at join the core names every difference, and later downloads the host's required mods into a per-server cache | online is open; a mod written now carries its role, and a picture pack never splits a game's mod set | [online roles](online-roles.md) |

### Roadmap to M1

M1, "a working SDK", is done when four example mods run end to end, from the Mods tab to a save and a load, each an
integration test: a building upgrade (a `.glb` override), the boar (the flee-from-people trait), the cart (slots and
materials) and a small CHL quest on Land 1 ([milestone M1](architecture.md#milestone-m1-a-working-sdk)). The cars, one
feature each with its example mod as its test, in the order that reaches M1 soonest:

| Car | Feature | Its test | Status |
|---|---|---|---|
| sdk-host-1 (+ fix) | the host, the sandbox, the turn step | the sandbox's tests, the first example | in joint893 |
| sdk-host-2 | mod state in saves, mod components, `mod.lua`, the data and control stages, the Mods tab | the state, stage and tab tests | waiting for its train |
| sdk-host-3 | settings and the Mods tab's settings pages, the warning on a load, the mods' part of the state hash | the settings' and the menu's tests | pushed |
| sdk-import | the glTF and PNG import: a mod's `.glb` becomes an in-memory L3D in the mesh cache, its images textures | the building upgrade's model imported | pushed |
| sdk-draw | a replaced base mesh drawn as the mod's, the logic keeping the original's box (D9) | the building upgrade drawn, scene `examples.mod_building_upgrade` | pushed |
| sdk-data | the `data` table's `base:` entries for buildings, animals and vegetation, written into the tables as `info.dat` is read; `data.copy` and the variants kept | the boar's variant, without its trait (`example_boar`) | pushed |
| sdk-variants | an animal variant made in play (`sdk.world.make`, `components::ModVariant`), its row read by the animal mind, saved in the side file; its own meshes later | the boar placed and saved | pushed |
| sdk-variant-look | a variant's own mesh and name (text values in the data entries), the mesh skinned onto its base's skeleton so that the base's clips move it; glTF's z turned to the game's | the boar drawn as a boar (`example_boar`, with the user's rigged pig model) | pushed |
| sdk-events | the core events: a thing made, a thing gone, `nth_turn`, a day begun (`sdk.on.made`, `sdk.on.gone`, `sdk.on.day`) | `example_events` | pushed |
| animales_nuevos | the user's boar, deer and bull in Land 1: herds made on the land's first turn and bulls among the cows (`sdk.world.make_flock`, `join_flock`, `kind_of`, `flock_of`, `place_of`, `land`) | `animales_nuevos` | pushed |
| sdk-ground | the ground at a point, `sdk.world.ground(x, z)`: the game's terrain material of the cell and its water, coast and ambient type ([plants](plants.md)) | the ground's tests | pushed |
| sdk-plants (a) | plant kinds (`sdk.define.plant`), their sprites' import and the pure placement by a hash of the cell ([plants](plants.md)) | the placement's tests | pushed |
| sdk-plants (b) | the sprites' instanced pass and its shader pair, the cells' plants kept between frames, mod-only | the plants drawn | pushed |
| sdk-plants (c) | a mesh kind's instanced draw, through the models' own program | the 3D plants | pushed |
| sdk-mods-get | calls between mods (D17): `sdk.export`, `sdk.mods.get` and their proxies | the calls' tests | pushed |
| sdk-load-order | D5: the dependencies' load order, the refusals (a requirement missing, out of range or refused, a cycle) logged and greyed with why on the Mods tab | the load order's tests | pushed |
| sdk-save-mods | a save's mod list (every mod running, id and version) and, before a load, the question when it differs (missing, added, changed): load anyway or cancel | the lists' and the question's tests | pushed |
| sdk-display-options | the `display_options` example mod: the frame counter and the vertical sync as `local` choices in the Mods tab, read by the engine (the smallest hook: `DisplayOptions`) | the choices' and the example's tests | pushed |
| sdk-plants-bend | the plants near the hand bend away from it and along its movement, then spring back; `grass`'s radius and strength settings | the bends' tests | pushed |
| sdk-town-stores | the towns' stores read, changed and moved between towns (`sdk.world.stores`, `change_stores`, `move_stores`), the first piece of [the economy's gap map](economy-gap-map.md) | the stores' tests | pushed |
| sdk-send | a living sent by the game's own walk (`sdk.world.send`, `release`), its arrival and its loss as the sending mod's events (`sdk.on.arrived`, `sdk.on.lost`), piece 2 of [the gap map](economy-gap-map.md) | the send's tests | pushed |
| sdk-building-look | a share of an original mesh's buildings drawn with a mod's look (`sdk.define.building_look`), each by a hash of its place, drawing only | the looks' tests | pushed |
| sdk-plant-mods | the `grass` framework mod (its settings and its API) and the user's `plantas_naturales`, data only | the example's test | pushed |
| sdk-traits | traits v1: `fears_humans`, `flee_distance`, `herd`, `herd_size`, on the original's flight from a frightening thing and its flocks; and the made and gone events' why | the boar | pushed |
| sdk-habitat | the `habitat` trait: a flock's domain placed and kept on its ground, read from the land's cells | a forest deer | |
| sdk-slots | modular models: slots and materials (`sdk.model.set_slot`, `sdk.model.set_material`), the pack's `modular_catalog.json` | the cart (`example_cart`) | pushed |
| sdk-chl | the CHL compile-at-load and run path for a mod's quests | the Land 1 quest | |

M2 and later: the economy's resources, path finding, `render_plus`, the campaign as data, and the rest of the stages.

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

- Everything: the design is to be accepted, then built stage by stage ([the SDK's progress pages](../project/progress/sdk/)).
