# The API by stage

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

The SDK's first target is the user's economy-and-society mod, split into dependent `econ_*` mods, so the stages follow
what it needs first (the requirements' ranking, 2026-12-10): the foundation with mod state in saves and per-entity mod
components; (a) meshes and textures, with the import of glTF models and PNG textures and the modular slots;
(b) vegetation; (c) buildings; the new stage (c2) towns and villagers, with events, modifier points, tasks, new
resources, read-outs and town-to-town links; (d) animals; the small seams; the late systems; and (e) the creature last.
Every stage is over systems whose progress rows are closed, and each leaves a playable example mod. Scores are from
[the progress index](../project/progress/INDEX.md) on 2026-12-10.

## The original

No mod API. The two script interfaces the original has are the models for this one: the land scripts' commands
(`CREATE_NEW_TREE`, `CREATE_ABODE`, `CREATE_ANIMAL`... [land script commands](../project/progress/scripts/land_script_commands.md),
100%) and the challenge program's natives, called by the LHVM ([script commands](../scripts/script-commands.md);
[objects natives](../project/progress/scripts/challenge_natives_objects_and_world.md), 100%).

## openblack

### The shape of the API

- **The stages.** `settings.lua` returns the mod's settings ([settings](mods.md#settings-d22)); `data.lua` makes the
  definitions; `control.lua` registers the hooks. A definition made outside the data stage, or a hook registered
  outside the control stage, is an error naming the stage it belongs to ([architecture](architecture.md#the-data-stage)).
- **`sdk.define.*`** (the data stage): `ambience`, `replace_mesh`, `building_look`, `component`, and the roles
  `retexture()` and `display()` ([game data](game-data.md)); with `data` and `data.copy`, the tables' entries and
  variants, the grass's rows among them (`data.grass.<row>`, [grass](grass.md)). The plant and critter kinds were taken
  out on 2026-12-23 and come back through the SDK's stages. Every file a definition names is `assets/<name>`, without
  its extension ([a mod's folder](mods.md#a-mods-folder-d14)).
- **`sdk.assets.files{ folder, kinds }`** (the settings and the data stages): the files of the mod's `assets/` folder
  (or of a folder in it), its sub-folders' too, in their paths' byte order so every machine reads them alike, only
  those of the kinds given (extensions, case ignored) when it gives any; each `{ path, file, stem, kind, folder }`,
  `path` as the definitions name it (`assets/ferns/fern_1`). Only the names are read. The Serapeum Library finds the
  land textures' files and the herds' models this way.
- **`sdk.text.get(key)`** and **`sdk.settings.get(name)`**: the mod's texts ([translations](mods.md#translations-text))
  and its settings' values.
- **`sdk.on.*`** (control stage) registers handlers: the game's events (`land`, `made`, `gone`, `day`, `arrived`,
  `lost`, `built`, `ate`), `sdk.on.nth_turn(n, fn)` (`sdk.on.turn(fn)`, every turn), the decision hook `decide` and
  the modifier points `modify` ([phases](sandbox-and-determinism.md#when-mod-code-runs)). A drawing hook is planned,
  not built; a drawing hook, run each frame, needs a frame's budget of its own when it is built
  ([cost limits](sandbox-and-determinism.md#cost-limits-2026-12-18): today no mod code runs in a frame, and the grass's
  drawing is the engine's).
  `sdk.on.land(fn)` (2026-12-18): a land's things begin, `fn(why)`, why `"land"` (the first land, or a land changed
  to) or `"load"` (a saved game loaded, of the same land too). It comes once a land, before any other event of the
  land (its things' made events, a meal, a day, a loss), and only to a game whose mods answer it, so a mod drops there
  what it kept of the land before (handles, plans): `serapeum_library.herds` forgets its herds' animals and plans,
  `example_events`' census its counts. A saved game's load that fails once the land was cleared tells it too: the
  things of the land before are gone. A mod switched on runs from the next start, so it hears the first land of it.
  The first events in (sdk-events): `sdk.on.made(kind, fn)` and `sdk.on.gone(kind, fn)`, a thing of a kind (`animal`,
  `villager`, `abode`, `tree`, `creature`) made or gone, `fn(thing, kind, why)`, why `"land"` (with its land, as the
  land was made or cleared), `"load"` (by a saved game's load) or `"play"`, as Factorio tells init from built; and `sdk.on.day(fn)`, a day begun as the
  day/night clock runs on past midnight, `fn(day)`, the days counted from 0 on each land. The game keeps the events
  (the listeners of the things' components, connected only for the kinds a mod answers) and gives them at the mods'
  step of the turn, before the turn hooks, in the order they happened; the events the mods' own changes make wait for
  the next step. The things a land is made with, and those a saved game's load makes, are made events too; a land's
  change drops the events of every thing going with it. A handler that fails is stopped for the rest of the game, as
  a turn hook is (`ModLoader_WantsEvent`, `ModLoader_RunEvent`; `examples/mods/example_events`).
- **`sdk.world.*`** reads and acts in the land: finding things by kind and place, reading their public state, and the
  commands. A command has the meaning of the land script command or the native of the same name, in Lua's spelling,
  through the same code (`src/LHScriptX/FeatureScriptCommands.cpp`, the archetypes); `sdk.world.size()` gives the
  land's side in thousandths of a metre, read from the land itself (0 for none), at any time; `sdk.world.lands()` the
  game's lands, each `{ file, name }` (its readable name, `k_ModSdkLands`), and `sdk.world.words()` the words a name
  gives a place, `{ biomes, grounds }` (`k_ModSdkBiomeWords`, `k_ModSdkGroundWords`), at any time;
  `sdk.define.ground_words(texture, { biome, ground, fertility })` in the data stage says what a land texture's ground
  is for the mods' reads ([land textures](land-textures.md#words)); `fertility`, a whole percent from 0 to 100, gives the
  texture's fertility over the one its colour gives (the grass's habitat, [grass](grass.md#placement)). The first in: `sdk.world.make(variant, x, z)`
  (sdk-variants), in the turn only, makes a thing of a mod's variant at x, z (in thousandths of the game's unit) and
  gives its handle, or nil and why not; only animal variants are made yet
  ([game data](game-data.md#new-kinds-are-variants)). It also makes one of the game's own animals by its base name,
  `base:<name>` (its info.dat name, spaces as _, as `sdk.world.kind_of` gives it: `base:Cow`), alone as a land script
  makes one, with the base's own look and size; `make_flock` takes the base names too ("the game has no animal ..."
  for another). Both change play, so they are refused to a look-only mod, and a mod's random choices go through
  `sdk.random.game`.
  With them (animals): `sdk.world.make_flock(variant, x, z, count)`, a flock of 1 to 16 things of an animal
  variant, the first alone with a flock of its own and the others in it on a 3 m grid about the place (their handles);
  `sdk.world.join_flock(thing, other)`, an animal joins the flock another is in, with that flock's town, leaving its
  own; `sdk.world.kind_of(thing)`, an animal's kind as the data stage names it (`base:Cow`, `mymod:boar`);
  `sdk.world.flock_of(thing)` and `sdk.world.place_of(thing)`; `sdk.world.towns()`, the land's towns' handles in the
  game's own order; and `sdk.world.land()`, the land's number. All but the
  last only in the turn, on the synchronised step. And (sdk-ground) `sdk.world.ground(x, z)`, the ground at a point:
  its terrain material's name as the game itself reads it (`grass`, `wet_sand`, `snow`...; [the ground types](plants.md#the-ground-types-the-game-has))
  and a table of its cell's `water`, `coast` and `ambient` (`sea`, `jungle`...), nil off the map. And
  `sdk.habitat.at(x, z)`, the habitat map at a point in whole numbers, in the turn, only for a mod that requires the
  habitat ([habitat](habitat.md#for-scripts)). And
  (sdk-town-stores, the economy's bridge, [the gap map](economy-gap-map.md)): `sdk.world.stores(town)`, the food and
  the wood its storage pit holds (`{ food = ..., wood = ... }`, nil for a town gone or without a pit);
  `sdk.world.change_stores(town, "food" | "wood", amount)`, put in (above 0) or taken out (below 0), as much as the pit
  takes or holds, through the game's own store (its piles, its town's desire and its mirror), what changed, signed; and
  `sdk.world.move_stores(from, to, "food" | "wood", amount)`, at most the amount taken from one pit and given to the
  other in one step, what the second does not take put back in the first, what moved. All three only in the turn.
  And (sdk-send, the trader's walk): `sdk.world.send(thing, x, z)` sends a villager or an animal to x, z by the
  game's own walk, the land scripts' MOVE_GAME_THING (the villager's or the animal's script move: a walk that ends in
  the script's waiting state, or that state at once when it is there already; never a path of the SDK's), and gives
  true, or nil and why not (gone, not a villager or an animal, held, flying, drowning or off the land). When the walk
  ends in that state, the turn the game marks it, the sending mod's `sdk.on.arrived(fn)` hears `fn(thing, turn)`; if the
  thing goes while sent (it dies, or is taken out), its `sdk.on.lost(fn)` hears `fn(thing, turn, "gone")`; and if the
  game breaks the walk before it ends (a reaction, the hand picking it up), `fn(thing, turn, "interrupted")` at the
  mods' next step, so that no mod waits for ever; it may send the thing again. Only the sending mod hears them. A thing
  that arrived waits until `sdk.world.release(thing)` gives it back to its own life (a villager decides what to do, an
  animal wanders, as RELEASE_FROM_SCRIPT does). Being sent is saved in the mods' side file (each thing by its number,
  its mod and whether it had arrived), so a loaded game hears the same arrivals as one played straight through.
  And (sdk-villager-job, general): `sdk.world.job_of(villager)`, its job by name (`none`, `farmer`, `forester`,
  `fisherman`, `builder`, `breeder`, `protection`, `missionary`, `craftsman`, `trader`, or the game's passing
  `changing_house`, `worship`, `from_vortex`), nil for a thing that is no villager; and `sdk.world.set_job(villager,
  job)`, the villager made that disciple at once as the land scripts' SET_DISCIPLE makes one (`none` an ordinary
  villager again), true or nil and why not. Both in the turn. The decision hook of D18 at the villager's next task is
  its own car. And (sdk-owners, general): `sdk.world.set_owner(thing, owner)` gives a thing an owner, another thing
  (`nil` takes it off): a house's animals, a villager's tools; `sdk.world.owner_of(thing)` and
  `sdk.world.owned_by(owner)` (in the order the things were made; read from an index of each owner's things, kept as
  owners are given and taken, so it reads its answer alone, 2026-12-19) read it back, and `sdk.world.flock_members(flock)` gives
  a flock's members from its head. The owners are kept in the mods' side file by both things' numbers, so they hold
  through a save and a load, where a handle kept in a mod's component would not; the game's logic never reads them.
  And (sdk-residents, general): `sdk.world.residents_of(building)` gives the villagers whose home it is (the game's own
  home of each villager), `sdk.world.workers_of(building)` those working at it (their job's work on it, the thing
  their work targets, or building it, their building site's), both by their handles in increasing order (nil for a
  thing gone or no building), and `sdk.world.home_of(villager)` a villager's home (nil for none). Reads only, in the
  turn; they change nothing.
- **`sdk.world.make_object(name, x, z[, angle])`, `sdk.world.attach(thing, living, across, ahead)` and
  `sdk.world.detach(thing)`** (sdk-attach, general): `make_object` makes a mobile object or mobile static of the game's
  tables by its name (`base:<name>`, its `info.dat` name, spaces as `_`; the mobile objects' table first, where the
  carts are) on the land, as a land script makes one. `attach` ties a mobile object or static to a villager, an animal
  or a creature at an offset in the living's own frame (thousandths: across, ahead): at each mods' step it is put
  there, on the land, turned with the living (`mod_attach::PlaceOf`, `map_cells::MoveMapObject`, in the order of the
  things' handles), until `detach` leaves it where it stands or the living goes (it is then released where it stands).
  Kept in the mods' side file by both things' numbers with the offset (`attached <thing> <mod> <living> <across>
  <ahead>`), and in the state hash's mods part where there are any; with none, nothing is written or hashed. A mod
  with them changes play (the attached thing's place is the game's).
- **`sdk.on.modify(point, fn)`** (sdk-modify, D18's modifier points, general): at the game's own step of the point,
  `fn(thing, value)` gives the value the game uses, a whole number, or `nil` to leave it; hooks of several mods run in
  load order, each given the value the last gave (`ModLoader_Modify`). The points:
  - `"hunger"`: a villager's hunger rate, in thousandths of the game's own (1000), read at the game's own hunger step
    (`VillagerFood.cpp`, the turns' batch of `gameTurnReducesFoodInBellyBy`), kept from 0 to 10000
    (`mod_needs::HungerShare`);
  - `"meal"`: the food a villager eats at a meal (`GetAmountOfFoodToEat`), kept from 0 to ten times the game's own
    (`mod_needs::Meal`).
  The hooks run synchronously inside the game's step, as the decision hook does: deterministic Lua in the game's turn,
  the same on every machine, so a mod with them changes play. Without a mod answering a point, its step costs one
  check (`Locator::modScripts`, then the point's flag read at the mods' step).
- **`sdk.ui.info(lines)` and `sdk.ui.thing_info(thing, lines)`** (sdk-mod-info, general): a mod's lines of
  information, a list of up to 12 texts of up to 96 bytes each, with no line break (`nil` takes them off), given in
  the turn. A thing's are shown beside the pointer while the hand points at it (the interface's object under the
  hand, `HandSystemInterface::GetCursorObject`), each mod's in the order they gave them, separated by a line; the
  mod's own panel shows on its page of the Mods tab, below its settings, as it is when the page opens. Drawing only:
  never saved (a mod gives them again from its records after a load), hashed or read by the game's logic, the same
  on every machine or not; cleared with the land. Without mods, in a check run, or for a thing with none, nothing
  is drawn.
- **`sdk.on.ate(fn)`** (sdk-ate, general): `fn(villager, food, where)` for each meal a villager ate at the game's own
  eating step (`villager::EatFoodHeld`, where it eats what it carries, its home's food, or the worship site's pot's),
  with the food as the town counts it (the whole amount eaten, the town's `UseFood`) and where: `"home"`, `"held"`
  (what it brought from the storage pit) or `"worship"`. The meals are kept as they are eaten, in the game's own turn
  order, and given at the mods' step of the next turn, in that order (`ModScriptsInterface::VillagerAte`); a meal of
  nothing is none. Without a mod answering it, the eating step costs one check (`Locator::modScripts`, then the
  flag read at the mods' step).
- **`sdk.on.decide("villager", fn)`** (sdk-decide, D18's decision hook, general): at the game's own decision of what a
  villager does next (its DecideWhatToDo, after a town's emergency, before a disciple's work and the villager's own
  needs), `fn(villager)` may choose: `nil` lets the game decide as it does; `{ job = "farmer" }` gives the villager that
  job, and it starts its work; `{ go = { x, z } }` (thousandths) walks it there by the game's own walk, after which it
  decides again. The hooks of several mods run in load order and the first choice wins (D23); what is no choice is
  said and passed over; a hook that fails is stopped for the rest of the game. Without a mod hooking it, nothing is
  asked: one check of the mods' service. The arrival hooks in the villagers' and the animals' walk cost one check of
  `Locator::modScripts` without mods.
- **`sdk.state.*`** keeps a mod's own data: its global record and its components on things (below), saved with the
  game.
- **`require("<mod>.<module>")`** runs a module of a mod it requires in its own state ([between
  mods](#between-mods-d17), D17).
- **Things are handles**: an opaque id the host checks on every call; a handle to a deleted thing answers `nil` /
  false, never a crash. No Lua code holds an `entt::entity` or a pointer.
- **Numbers that cross into the game** in the turn and land phases are integers, or the game's own floats handed back
  unchanged; a fraction a mod computes is fixed-point (an integer in thousandths, `sdk.fixed`), and its rounding is
  stated. Lua floats are for display only ([sandbox](sandbox-and-determinism.md#mathematics)).
- **Hooks inside the game's code** (an event, a modifier point, a decision) cost nothing when no mod registers them:
  each is one check of `Locator::modScripts` and of a registered hook, and without one the native line runs as it is
  (no multiplication by one, no reordered sums). Each lands as its own commit, measured identical by the trains.
- **No LHVM inside Lua**: Lua does not run challenge code; it mirrors the natives' meanings. A mod that wants new
  challenge code ships a compiled `challenge.chl` under `replace/` (openblack's own CHL compiler,
  `components/lhvmcompiler`, builds it).

### Load steps

A mod's load work runs behind the game's own loading screen, in one path (the user's, 2026-12-16): the tips screen keeps
the original's 15-second sweep of its bar, and a line at its bottom left says what runs ("<mod's name>: <label>, 17 /
50"). Without mods there is no step, no extra frame and no line.

- **The phases:** `start`, once, when the tips screen shows at the program's start; `land`, at every land load (a new
  game, Load Island, a saved game's load), once the land and its scripts' things are made, before its first frame;
  `camera`, at every land load too, at the land's first frame before its first turn and draw, once the camera is placed
  (the start camera at the temple, a saved game's camera; a story's first camera comes from its first turn, after it).
- **From a mod's scripts:** `sdk.ui.load_step(label, fn[, { phase = "land" }])`, in the control stage only. The phase
  is `"start"`, `"land"` (the default) or `"camera"`; another name is an error.
  - `fn(progress)` is called again and again, with a frame of the loading screen between calls, until it returns true.
  - It may set `progress.done` and `progress.total` for the line's count; the same table comes back on the next call.
  - A `start` step runs once per program start. A `land` or `camera` step runs at every land load, from its first
    call again, so a step keeps its own place in `sdk.state` or a local and starts over when it returns true.
  - An error in it logs one line and drops that step; the load goes on.
  - A module of a required mod (`require("serapeum_library.<module>")`) runs in the requiring mod's own state, so a step it
    registers is the requiring mod's.
  - How to write one: [the guide](guide.md#8-work-behind-the-loading-screen).
- **From the engine's mod code:** `Locator::modLoadSteps::value().Add({mod, name, label, phase, run, once})`
  (`ECS/Systems/ModLoadStepsInterface.h`), `run` given a `ModLoadProgress` whose `frame()` draws the screen again between
  the pieces of a long call. The retexture role's meshes' textures are a start step this way (the plants near the camera,
  a camera step, went with the plant kinds on 2026-12-23).
- **Cost:** a call that runs over 200 ms without a frame logs one warning; no cap is enforced. The steps run in the order
  added (the mods' load order), on the game's thread, so their result never depends on how long they take.

### The order of the stages

| Stage | What it gives | The economy mod's part it carries | Example mod |
|---|---|---|---|
| Foundation | the host, the sandbox, the turn step; **mod state in saves** and **per-entity mod components** (below) | the economic day, per-town counters, saved and reloaded | `econ_clock` |
| (a) meshes and textures | new and replaced meshes and textures; the glTF and PNG import (D15); modular slots and materials (D16) | the finished assets, as looks | `econ_looks` |
| (a2) behaviour | traits in data files; decision hooks; new states (D18) | the herds' and the villagers' new tasks | the boar |
| (b) vegetation and grass | tree, flower and field variants and their values; the felled-tree event; grass layers | culture crops, olive trees, saplings | `econ_fields` |
| (c) buildings | abode and civic variants with a mesh per state; behaviour on a variant, annexes, in-place changes | market, tavern, kiln, mill, well, annexes | `econ_buildings` |
| (c2) towns and villagers | events, modifier points, villager tasks, new resources, read-outs, town-to-town links | houses' levels, meals, happiness, heating, crafts, trade | `econ_society`, `econ_trade` |
| (d) animals | animal variants and their values; herds with owners | livestock, herds, slaughter | `econ_herds` |
| Small seams | a miracle's output as an event, a gesture event, a few modifier points | the Food miracle's split, the cultures' techs | `econ_cultures` |
| Late | new mobile kinds, terrain changes, villager looks | carts, boats, paddies, clothes | `economy` |
| (e) the creature | species variants: rig, skins, values | not needed by the economy mod | |

### Foundation: mod state and mod components

| | |
|---|---|
| **What a mod does** | keeps a global record of its own; declares components (fields of integers, fixed-point numbers, booleans, small arrays, handles, its resource ids) and the kinds they may sit on; reads and writes them on things in the turn and land phases |
| **Saved** | every mod record and component goes into the save's side file `<save>.mods` under its namespaced id (`<modid>:<name>`), each thing named by its place in the save's own object order; read back before the land-loaded hook; every load first empties the records of the game before, also a load of a save with no side file (made without mods) or one left out; ignored when loaded without the mod; written in sorted key order, typed, never a raw Lua table |
| **Systems and code** | `ModScriptsInterface` (`Locator::modScripts`) owns the declared components, one `entt` storage each, destroyed with their thing; the save system (`SaveGameSystemInterface`) asks it for its side file only when it exists |
| **From Lua today** | `sdk.define.component(name, { field, ... })` in the data stage, a component of whole-number fields (an error for a name that isn't lower case letters, digits and `_`, or one declared twice); `sdk.state.get(thing, component, field)`, the field's number, nil when the thing has no such component or is gone; `sdk.state.set(thing, component, field, value)`, a whole number or a boolean, true when kept, false when the thing is gone; `sdk.state.remove(thing, component)`, true when done, false when the thing is gone; the three only in the turn. `sdk.api` is the SDK's API level the scripts run at (`k_ModSdkApiLevel`) |
| **Hash** | with mods on, the mod state goes into the per-turn state hash |
| **No mod** | no storage, no side file, no hash part |

### (a) Meshes and textures

| | |
|---|---|
| **What a mod does** | adds meshes, textures and animations under its own ids; replaces an original mesh by its base id, or a pack texture; says whether a replacement is visual or changes play; brings its models as `.glb` and its textures as `.png` (D15); picks a modular model's variant per slot on a thing (D16) |
| **Systems and code** | the mesh pack's reading (`src/Simulation/WorldStart.cpp`), the mesh cache and `L3DLoader` (`src/Resources/Loaders.cpp`), `Texture2DLoader`, `AnimationManager` and `L3DAnimLoader`, `HdModelManager`, the object sizes (`MeshBoxProviderInterface`), the draw list (`ObjectDrawListSystemInterface`), the high-detail meshes (`HighDetailSystemInterface`) |
| **Components** | `components::Mesh`, `components::DrawMesh`, `components::DetailMesh`; `components::ModelSlots` (D16) |
| **Closed by** | [asset formats](../project/progress/engine/asset_formats.md) 97%, [file system and packs](../project/progress/engine/file_system_and_packs.md) 92% (its open row is online only), [models and lighting](../project/progress/rendering/models_and_lighting.md) 99%, [level of detail](../project/progress/rendering/level_of_detail.md) 94%, [render pipeline](../project/progress/rendering/render_pipeline.md) 100% |

- **The import (D15).** cgltf reads a `.glb` and stb_image a `.png`, both only in `ModLoader.dll`. A `.glb` becomes an
  in-memory L3D, given to the game's existing buffer path, so the draw, picking, shadows, boxes and LODs run the
  game's own code; a PNG becomes an RGBA8 texture at its own size. Skinned meshes bind to the original skeletons by
  bone name (a mismatch refuses the mesh, naming the bone), so they play the original clips.
- **Replacements by submesh.** The user's replacement models name their nodes `BW_sNN_pNN` (submesh NN, primitive
  NN of the original mesh), so they map 1:1 onto the original's submeshes, and the building states, levels of detail
  and points stay the original's.
- **Slots and materials (D16).** A modular pack holds its `.glb`, a `modular_catalog.json` (format `bw-modular-catalog`
  v1) and its `textures/`. Slots are the model's nodes: a slot's children are its alternatives, one or none shown, and
  an on/off part is a slot with one child. The catalog gives each object's available materials. A thing's choices are
  two: the variant per slot, `sdk.model.set_slot(thing, "Place_1", "Barrel_A_P1")`, and the material per object,
  `sdk.model.set_material(thing, "Roof_Fabric", "FabricCeltic")`. `components::ModelSlots` holds both, set in the
  synchronised turn, saved with the mod's state, and read by the drawing only. The box and the LODs come from the
  whole model unless the mod declares a slot in play. A missing image the catalog lists in its warnings is reported,
  one log line each.
  - **What is in (sdk-slots).** The import gives each submesh its node's path and each primitive its material's name,
    and reads the catalog beside the `.glb` (`modular_catalog.json`, `bw-modular-catalog` v1, with a small JSON reader
    of the library's own): each object's available materials, and each material's image from the pack's `textures/`
    (each file read once; one that is not there, and the catalog's own warnings, one log line each). A slot is any
    node with children: choosing one shows it alone, choosing none (`set_slot(thing, slot)` or `nil`) none of them,
    and a node no choice names shows all, as the file has it. A material is chosen per object, by its node's name,
    from the catalog's list for it (any of the model's when the catalog has none). Both are in the turn and answer
    true, or nil and why not. The game keeps a copy of each imported mod model (`mod_model::ModelCopy`), makes the
    model a set of choices makes once (`mod_model::Compose`, by a name of the choices), and draws the thing with it
    (`components::DrawMesh`); the choices are in `components::ModelSlots`, saved in the side file (`slot` and
    `material` lines, by the thing's number) and put back after a load. The thing's model is its variant's or its
    mesh's replacement. The game logic keeps the base's box and footprint. The example is `examples/mods/example_cart`
    (the Egyptian cart drawn with the user's modular cart).

### Behaviour (D18)

Mods change how animals and villagers behave, in three layers, the first the main one:

1. **Data: traits.** A variant's own values for its base kind's behaviour, written as a table of traits in the data
   stage (`fears_humans: true`, `herd: true`, `active: day`...), each served by a built-in behaviour of the SDK's,
   written in C++, deterministic and tested, on the game's own states and rows
   ([the traits](game-data.md#traits-behaviour-without-code), [how to make a deer](how-to-make-a-deer.md)).
2. **Decisions: a Lua hook** that picks a thing's next state or task from the game's own states and actions (flee
   from the nearest villager within N, graze, go home, herd), or keeps the game's own choice. It is called where the
   game's own decision runs, only for things of a mod kind or ones a mod registers, and costs nothing otherwise.
3. **New states**, made of the game's movement and animation primitives (walk or run to a point, face, play a clip,
   wait), stepped each turn.

All three are deterministic: they run in the synchronised turn, draw on the game's random stream, and read the world
only through the SDK's queries (the nearest thing of a kind, a distance, a thing's town, the time of day), never raw
memory; their state is saved with the mod's.

- **What the original already does**, so that a mod reuses it: animals run from predators within 25 m when their
  row says so, from a creature, from a nasty miracle, and (predators) from a thing thrown from the hand, through the
  original's state for running from a frightening thing; they go to food piles when hungry; they live in flocks in a
  domain; no animal runs from people or from the hand ([animal reactions](../beings/animal-life.md)). So a boar or a
  deer that runs from villagers reuses that flight state, with a villager as the frightening thing.
- **Villagers**: a new task (the economy mod's household deliveries, a craftsman's work) is layer 2 or 3 at the
  villager's own decision point (stage (c2)); its traits are the villager list of the trait page.
- **Creatures**: later, after the creature work from raffclar's tree.

### World queries and replaceable services (D19)

In this order:

1. **Terrain queries** (read only, synchronised): at a point, the land's material or ground type as the game itself
   reads it per cell, the altitude, the slope, water or coast, the climate and the season, and whether it is near a
   town or a forest. They place grass and plants by ground type and serve the `habitat` trait (D18). Through the land
   (`LandSystemInterface`, the land island's cells and materials), the weather's climates (`WeatherSystemInterface`)
   and the map cells; closed by [countries and ground types](../project/progress/terrain/countries.md) 100%,
   [land height](../project/progress/terrain/land_height.md) 100%, [rivers and lakes](../project/progress/terrain/rivers.md)
   100% and [climates and seasons](../project/progress/weather/climates.md) 100%.
2. **Vegetation that reacts to the hand and to things** (drawing only, on the local stream): queries for the hand's
   place and speed and the moving things nearby, and a bend or sway per instance in the grass and vegetation draw pass.
   Never saved, never in a hash.
3. **Replaceable services** (planned): a mod with `affects: play` may supply its own implementation of a chosen game
   service, behind that service's interface in the Locator, the original's the default. The first is **path
   finding** (`Locator::pathfindingSystem`, `PathfindingSystemInterface`; the route planner, `src/RoutePlanner`): an
   improved planner, or cost modifiers per cell (roads, mud, slopes). The heavy work stays in C++ inside the SDK: a mod
   chooses and tunes a planner the SDK provides, plus a cost hook bounded by the instruction budget, and never runs a
   search in Lua for each step. It is deterministic, and a mod that replaces a service is marked in the mod set's hash
   and in the save; closed by [footpaths and roads](../project/progress/terrain/footpaths.md) 100% and the routes of
   [routes and footpaths](../beings/routes.md).

### (b) Vegetation and grass

| | |
|---|---|
| **What a mod does** | changes the trees' table values; adds tree, flower and field variants; places them on land load or in a turn; reads the felled-tree event; adds **grass**, a visual decoration layer |
| **Systems and code** | `TreeSystemInterface`, `ForestSystemInterface`, `VegetationInterface` (the sway), `FieldSystemInterface`; the archetypes `TreeArchetype`, `BigForestArchetype`, `DeadTreeArchetype`, `FlowersArchetype`, `FieldArchetype`; the land commands `CREATE_NEW_TREE`, `CREATE_FOREST`, `CREATE_FLOWERS`, `CREATE_FIELD` |
| **Components** | `Tree`, `Forest`, `ForestMember`, `TreeRoots`, `Flowers`, `Field` |
| **Tables** | `GTreeInfo` (`tree`), `GFlowersInfo` (`flowers`), `GFieldInfo` (`field`) |
| **Closed by** | [trees](../project/progress/nature/trees.md) 97%, [forests](../project/progress/nature/forests.md) 93%, [plants and flowers](../project/progress/nature/plants_and_flowers.md) 100%, [fields and fish farms](../project/progress/building/fields_and_fish_farms.md) 100%, [countries and ground types](../project/progress/terrain/countries.md) 100%, [landscape rendering](../project/progress/terrain/landscape_rendering.md) 100% |

**Grass is not in the original**: the land is drawn with its ground textures only. So grass is a **decoration layer**
a mod declares (meshes, density by ground type, such as the grass material 18, and distance), drawn by one SDK-owned
pass with GPU instancing; visual only, on the local random stream, never saved, and not made when no layer is
declared.

### (c) Buildings

| | |
|---|---|
| **What a mod does** | changes the abodes' and civic buildings' values; adds variants with a mesh for each building state (scaffold to finished, damaged, ruined); gives a variant a production step and a role; attaches annexes built through a native building site; changes an abode's kind or variant in place; places buildings |
| **Systems and code** | `AbodeArchetype`, `TownArchetype`, `CitadelArchetype`; `BuildingDamageSystemInterface`, `VillagerBuildingSitesInterface`, `TownSystemInterface`; the parts by state (`src/3D/ModelSurface.h`); `CREATE_ABODE`, `CREATE_PLANNED_ABODE` |
| **Components** | `Abode`, `BuildingSite`, `Town` |
| **Tables** | `GAbodeInfo` (`abode`), `GFurnitureInfo`, `GTotemStatueInfo` |
| **Closed by** | [abodes](../project/progress/building/abodes.md) 100%, [civic buildings](../project/progress/building/civic_buildings.md) 100%, [construction](../project/progress/building/construction.md) 99%, [damage and repair](../project/progress/building/damage_and_repair.md) 100%, [workshop and scaffolds](../project/progress/building/workshop_and_scaffolds.md) 100%, [town growth and housing](../project/progress/town/growth_and_housing.md) 100% |

A building variant gives a mesh for every state its base has, and a house variant a door point, since the villagers'
work reads them.

### (c2) Towns and villagers

| | |
|---|---|
| **What a mod does** | reads the game's **events** (a villager ate, fetched or dropped; a tree felled; an animal slaughtered or born; a building finished, damaged or lost; a resource moved), handed to Lua at the turn step in publication order; sets **modifier points**, integer factors in thousandths where native code reads a number (healing, rest, birth chance, carrying, builder wood, work speed); offers villagers **tasks** at the native decision point, as short lists of native actions; declares **new resources** (food and wood sub-kinds that sum to the native amount, and mod-only goods in mod stores); adds **read-outs** to tooltips and details and a panel per mod, local only, a player's choice going through the turn's input as a mod command; reads the towns and moves goods between their stores in one atomic step |
| **Systems and code** | `VillagerStateSystemInterface`, `VillagerRulesInterface`, `VillagerStoresInterface`, `VillagerFieldsInterface`, `VillagerWorldQueriesInterface`, `TownSystemInterface`, `TownStateSystemInterface`, `ResourceStoreSystemInterface`; events as plain structs in `src/ECS/Events` through `Locator::events` |
| **Components** | `Villager`, `Town`, `Abode`, the mod's own components (foundation) |
| **Closed by** | [villager jobs](../project/progress/villager/jobs.md) 100%, [daily routine](../project/progress/villager/daily_routine.md) 100%, [life cycle](../project/progress/villager/life_cycle.md) 100%, [stores and piles](../project/progress/resources/stores_and_piles.md) 100%, [food](../project/progress/resources/food.md) 100%, [wood](../project/progress/resources/wood.md) 100%, [town growth and housing](../project/progress/town/growth_and_housing.md) 100%, [town desires](../project/progress/town/town_desires.md) 100% |

Lua is asked at events and decisions, never each turn for each villager; a modifier is a number the host keeps, read
by the native code only when one is registered.

From the user's answers (2026-12-10):

- **Meals**: the villager's meal is a hookable decision (D18's second layer): food goes from the town's store to the
  home, then is eaten at home. The game keeps one food number, and the mod keeps its breakdown of it.
- **Disciples are the player's only lever**: a mod may add disciple kinds, each bound to a mod building, and a trader
  disciple, placed at a trading post, links its home town to the trading post's town.
- Small steps, and the economy mod split into its dependent parts.

### (d) Animals

| | |
|---|---|
| **What a mod does** | changes the animals' values; adds animal variants (a new look, size and speeds on an existing kind's behaviour), with skins on the original skeletons; keeps herds with owners in mod components; places animals and flocks |
| **Systems and code** | `AnimalSystemInterface`, the animal AI (`src/ECS/AnimalAI.cpp`, `AnimalPredators.cpp`, `AnimalLairs.cpp`), the clips (`src/ECS/AnimalAnimations.cpp`), `AnimalArchetype`; `CREATE_ANIMAL`, `CREATE_NEW_ANIMAL`, `CREATE_FLOCK` |
| **Components** | `Animal`, `AnimalBrain`, `Flock` |
| **Tables** | `GAnimalInfo` (`animal`), `GAnimalStateTableInfo` (read only: a variant keeps its base's states) |
| **Closed by** | [animal behaviour](../project/progress/animal/animal_behaviour.md) 100%, [wild animals](../project/progress/animal/wild_animals.md) 100%, [birds](../project/progress/animal/birds.md) 100%, [fish](../project/progress/animal/fish.md) 100%, [livestock](../project/progress/animal/livestock.md) 96% |

An animal variant needs every clip its base plays, by the base's clip names.

### Small seams and the late systems

- **Small seams**: a miracle's pour as a movement event with its cause and level, a "gesture recognised while holding"
  event, and the modifier points a culture's techs need. No miracle or gesture API.
- **Late**: new mobile kinds with no base in the original (carts, boats), terrain changes (terraces), and villager
  looks (clothes on the villagers' skeletons). Each is a new system with its own turn and save record, so it waits
  until the rest runs.

### Quests and campaigns (D26)

- **A mod's quests** are CHL challenge scripts the mod ships as text under `scripts/` (or `quests/`), compiled at load
  by `components/lhvmcompiler` (the compiler that rebuilds the original's `challenge.chl` instruction for instruction;
  in our tree and raffclar's, not upstream's) and run on the game's LHVM, with the original's natives. Lua starts and
  stops them (`sdk.quests.start("<modid>:<name>")`) and reads the same natives.
- **What is missing for it**: compiling at load rather than ahead of time; a mod's program run beside the original's
  (linked into one program, or a second machine of the LHVM, which the original has not), with its globals and scripts
  namespaced; and its saved state in the side file.
- **Land scripts and new lands**: a mod's `LandN.txt`-style scripts and its lands, run by the game's own land script
  reader.
- **A campaign is data**: its lands, their order, its script files and its starting state, so a second campaign can
  come as a mod without core changes. **Creature Isle**, the expansion, would come from the player's own install,
  never shipped by us; beyond the data it needs its own natives and systems (its new land, its creature's sidekick
  and the games it brings), unknown until it is decompiled.

### (e) The creature

Last, by the user's order, and not needed by the economy mod: species variants (rig, skins, size on an existing
species) and the species' values, through `CreatureArchetype`, `CreatureSkinSystemInterface`,
`CreatureAnimationSystemInterface` and the caches `CreatureRigManager`, `CreatureSkinArtManager`; closed by
[appearance](../project/progress/creature/appearance.md) 99%, [animation](../project/progress/creature/animation.md) 99%,
[growth and size](../project/progress/creature/growth_and_size.md) 100% and
[species and choosing](../project/progress/creature/species_choice.md) 98%. The creature's mind waits for the creature
work from raffclar's tree.

### Between mods (D17)

Each mod runs in a Lua state of its own, and nothing is shared between states. A mod reaches another mod's code by
requiring its modules, run in its own state: this is how the Serapeum Library gives the content mods its libraries
(`serapeum_library.settings`, `serapeum_library.names`, `serapeum_library.land`; [the libraries](libraries.md)), and how a
supermod such as the economy one can split into `econ_core`, `econ_buildings`, `econ_crafts`, `econ_livestock`,
`econ_trade`, `econ_cultures`, `econ_divine` and `econ_looks`, each switched on and tested on its own, each the one
writer of its own state.

- **`require("<mod>.<module>")`**, where `<mod>` is named in the mod's `requires`: the required mod's
  `scripts/<module>.lua` (or `scripts/<module>/init.lua`), its parts joined by `/`, run in the requiring mod's own
  state, a copy of its own. `require("serapeum_library.land")` is the Serapeum Library's `scripts/land/init.lua`, which
  requires `serapeum_library.land.default_words` the same way. A module runs once in each state that requires it, its
  result kept ([modules between mods](mods.md#modules-between-mods)).
- **What runs where.** The module's code runs as the requiring mod's: in its stage, on its instruction budget and its
  memory cap, with its `sdk` (its id, its settings, its definitions and its hooks). So `serapeum_library.settings`'s calls in a
  mod's `settings.lua` make that mod's settings, under that mod's id.
- **A required mod's texts** are read by `sdk.text.get("<id>:<key>")` ([translations](mods.md#translations-text)).
- **The order.** The load order puts every mod after the mods it requires ([load order](mods.md#load-order)); a mod
  not named in `requires` is never reached, and a module of one's own named after a required mod refuses the mod.
- **What is shared** is the engine's, not a mod's: the kinds the mods define, the settings' values and the previews,
  read through the engine's own interfaces.

Why this design: a copy of the module in each state keeps each state its own (no reference into another mod's state
that its collector or its writes could change), needs no object shared across states and no copying of values between
them, and is deterministic for online play.

## Pending

- Everything; the rows are on [the SDK's progress pages](../project/progress/sdk/foundation.md).
