# Game data: tables, meshes and textures

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

A mod extends the game's data in the definitions phase, before any land: it changes values of `info.dat`'s tables,
adds **variants** of the game's kinds (a tree, an abode, an animal, a creature species) built on an existing row, and
adds or replaces meshes, textures and animations in the resource caches, under ids of its own. The game reads the
result exactly as it reads its own data. With no mod there is no patch, no variant and no extra resource.

## The original

`info.dat` is one fixed binary block of tables, each a fixed array indexed by an enum: 17 creature species, the
abodes, the trees, the animals, the features... ([info.dat](../formats/info-dat.md)). The meshes are numbered by
their place in `Data\AllMeshes.g3d`, and the tables name them by that number. Nothing in the original adds a row or a
mesh at run time.

## openblack

openblack keeps that shape: `InfoConstants` (`src/InfoConstants.h`, reached as the const `Locator::infoConstants`)
holds the tables as `std::array`s sized by the enums (`AnimalInfo::_COUNT`, `AbodeInfo::_COUNT`,
`TreeInfo::_COUNT`...), and the mesh pack's meshes go into the mesh cache by their number (`MeshId`, in
`src/Simulation/WorldStart.cpp`), with `src/3D/AllMeshes.h` naming them.

### Changing a table value: the data table

- In the data stage every mod sees one table, `data`, with `data.abode`, `data.animal` and `data.tree`, whose `base:`
  ids name the original's rows by their names in `info.dat`, spaces as `_` and without case: `data.tree["base:Oak_Tree"]`,
  `data.animal["base:Pig"]`, `data.abode["base:Celtic_Hut"]` (an abode by its object's name, not its abode name
  `ABODE_A`). It is a **view** of the original's data, not a port of the game into Lua: the game stays C++ and 1:1.
- A mod edits an entry in place, `data.tree["base:Oak_Tree"].max_size = 1400`; a value is a whole number or a boolean,
  a fraction in thousandths. A later mod reads what an earlier one set (a field no mod set reads nil: the view holds
  the edits, not the original's values), and the last edit wins. Only the data stage changes the table.
- The fields a mod may change, by table (sdk-data; the list grows with the stages, [the API](api.md)):

  | Table | Fields |
  |---|---|
  | `animal` | `hunger`, `max_flock_size`, `near_sight`, `far_sight`, `domain_radius`, `flock_distance` (thousandths) |
  | `abode` | `max_villagers`, `start_food`, `start_wood`, `start_life` (thousandths) |
  | `tree` | `max_size`, `min_size` (thousandths), `grows_after_turns` |

  A row or field that is not there, or a value a field can't take (a negative count), is one log line naming the mod
  and the entry, and is left out (`src/ModData.cpp`).
- The game reads `info.dat`, applies the edits to that copy in the mods' load order, and only then emplaces it as the
  const `Locator::infoConstants` (`src/Simulation/WorldStart.cpp`). Nothing after that point changes a table. With no
  mod the copy is not touched.
- Replacing `Data\info.dat` whole stays possible under `replace/`; the edits then apply over the replaced file.

### New kinds are variants

The tables cannot grow: their sizes are the original's, and the saves store a kind by its enum. A mod's new kind is a
**variant**:

```lua
data.tree["blossom:blossom_oak"] = data.copy("base:Oak_Tree", {
  max_size = 1400,                -- the fields it changes, from the same exposed list
  mesh = "assets/blossom_oak",    -- the mod's own model, assets/blossom_oak.glb"
})
```

- A variant is its base row with the overrides, plus its own meshes, textures and animations. The game makes it as
  the base kind, with one extra component on the entity, `components::ModVariant` (the variant's index), which the
  archetypes and the draw read to take the variant's row and meshes instead of the base's. Without the component
  nothing changes, so a game without mods is untouched.
- **Saved games**: the entity is saved as its base kind, as the original's format can hold it, and its variant goes
  into the save's side file ([saves](sandbox-and-determinism.md#the-mod-set-hash)). Loaded without the mod, it is the
  base kind again.
- The land scripts and the challenge natives that make a kind by its enum make the base kind; a mod's own command
  makes a variant.
- **A variant keeps what it does not change.** An animal variant keeps its base's skeleton and animation set (the
  boar keeps the pig's, the deer the horse's) while it changes its mesh, its name, its numbers and its behaviour; a
  building variant keeps its base's states and points; a villager variant its base's job and clips. What it changes,
  it names.
- **What is in (sdk-data, sdk-variants, sdk-variant-look):**
  - The data stage's variants are kept with their base row and fields (`ModScriptsInterface::Variants`), the later
    mod's variant of the same id taking its place; a variant's id is `<modid>:<name>` of its own mod.
  - An animal variant's row is its base row as the edits left it, with the variant's fields written in
    (`ModScriptsInterface::VariantAnimal`).
  - `sdk.world.make(variant, x, z)` in the turn makes an animal variant's thing as a land script makes an animal of
    its base kind (alone, its age drawn), then puts `components::ModVariant` on it. A tree's variant is not made
    yet: the command says so.
  - **A building variant (sdk-building-variant-look).** `data.copy` of a building's row (`data.abode`, such as
    `base:Celtic_Hut`) with `mesh` and `name` is a building variant; its model is imported as the data stage is
    applied, with no skeleton, its submeshes the base's states by their index (`BW_sNN_pNN`, as a replaced mesh's).
    `sdk.world.make(variant, x, z)` makes it whole, of the town nearest its place, as a land script's `CREATE ABODE`
    with no town makes one (`AbodeArchetype::Create`, unturned, at its base's scale, with no food or wood), and puts
    `components::ModVariant` on it. It is drawn with the variant's model only while it is drawn whole with its own
    mesh (`drawn_mesh::VariantLook`; `ModScriptsInterface::VariantBuildingMesh`): partly built or broken it shows the
    game's mesh for that state. Everything else is its base's: its row (villagers, food, wood, life), its size and
    footprint for the game logic. A saved game keeps it in the side file as any variant's thing, and loaded it is
    drawn so again. The example is `examples/mods/example_building_variant`, a long hut made once beside Land 1's
    first village.
  - **Built by the town (sdk-building-build).** `sdk.world.build(variant, x, z[, angle])` (angle in thousandths of a
    radian) lays a plan of the variant's base kind in the town nearest the place, as the town's own plans are
    (`plans::AddPlanned`, counted in its stats), and the game's own placement check makes it being built
    (`plans::CreatePlanned`, `town_placement::IsOkToCreateAtPos`) with its site for the town's builders
    (`building_sites::AddBuildingSite`); a plan the placement refuses goes again (`plans::RemovePlanned`) and the
    call says so. The building being built is marked as the variant at once; it shows the game's plan and scaffold
    meshes while built and the variant's model once whole. Its builders, wood and time are its base's. The example's
    second long hut is built so.
  - **Its state (sdk-building-of).** `sdk.world.building_of(thing)` gives a building's state, in the turn: `built`
    (true or false), `percent` (thousandths built), `town` (its town's key, nil for none), `food` and `wood`; nil for
    a thing gone or no building (`ModSdkHost::buildingOf`). `sdk.on.built(fn)` runs `fn(building, variant)` at the
    mods' step of the turn after a building of a mod's variant is built whole by the town (the mods' step looks at
    each variant's building, in the order of their handles: one seen being built that is now built is one event; one
    made whole, by `sdk.world.make` or loaded whole, is none; one loaded being built is seen again from the load on;
    `ModScripts::CheckBuilt`). The example says each long hut built, its town, how far and its wood.
  - The animal mind reads the variant's row each turn (its turn's context, `ecs::animal_ai::detail::InfoOf` of the
    thing, `src/ECS/AnimalVariantRow.cpp`). What it reads as it is made (its brain's first needs, its scale, its
    flock) is its base's, and so is everything outside the mind that reads the animal table (the hand, the creature,
    the spells, the saves). A variant's newborn is its base kind.
  - A saved game keeps the things of variants in the side file, `variant <number> <id>`; loaded with the mod, they are
    variants again, and without it (or with no variant of that id) their base kind, with one log line. The state
    hash's mods part holds which things are variants.
  - **Its look (sdk-variant-look).** A data field takes a whole number, a boolean, or a text of up to 128 bytes. An
    animal variant's text fields are `mesh`, a model of its own mod's (`assets/<name>`, so `<modid>:assets/<name>` in
    the mesh cache), and `name`, its name (`mod_data::TextFieldsOf`). As the data stage is applied, each current
    variant's mesh is imported and skinned onto its base's skeleton, the bones of the base's standard mesh
    (`mod_model::ToL3D` with bones): each vertex goes to the bone its strongest joint stands for, a joint named
    `..._bNNN` standing for bone NNN (`mod_model::BoneOfJoint`, the modders' tools' `BW_sNN_bNNN`), in that bone's rest
    frame, and each primitive's vertices in runs of one bone, so that the base's own clips move it. A thing of the
    variant, made in play or loaded, draws that mesh in place of its own (`components::DrawMesh`, as a partly built
    building's model). One that does not import is said in the log and keeps its base's look.
  - What stays the base's: its size, footprint and points for the game logic (its `Mesh`), its ground blob's feet
    points, and a vertex's weights beyond its strongest joint (one vertex, one bone, as the original's meshes have
    it; the seams' blends are not made). The name shows in the animal readout of the debug menu; the game shows no
    animal's name in play.
  - **The hand feels the drawn model (sdk-hand-feels-variant).** The hand's own test of the mesh where its pick finds
    an object (`ecs::hand_mesh_model::Feel`) read the object's `Mesh`, so a variant was felt as its base (a boar as the
    pig's shape: a press on the boar's tusks or its back above the pig's went through). It now feels the mesh the
    thing is drawn with when a mod owns that mesh (`FeltMesh`, `ModScriptsInterface::OwnsMesh`: a variant's model or a
    mod's model), posed as it is drawn; any other drawn mesh (a broken building's damage mesh) leaves its own, as the
    original. The sizes the logic reads (picking radius, footprint) stay the base's, as above.
  - A variant keeps its place among the variants (the index `components::ModVariant` holds) when the data stage is
    applied again: one of the same id takes its place, one no longer made stays in it unmade, and a new one comes
    after them all (`mod_data::KeepPlaces`).
  - The animals mod is being made anew on `serapeum_library` (the user's, 2026-12-17).
- A variant is written with `data.copy(base, fields)`, in the data stage; the `animals` mod keeps its variants'
  fields in a module (`scripts/variants.lua`) and copies each in its `data.lua`.

### Traits: behaviour without code

The main way to give a variant its behaviour is **traits**, fields of its `data.copy` in the data stage: plain Lua
tables, no code ([how to make a deer](how-to-make-a-deer.md)).

```lua
data.animal["my_mod:deer"] = data.copy("base:Horse", {
  mesh = "assets/deer",
  name = "Deer",
  fears_humans = true,
  flee_distance = 30,
  herd = true,
  herd_size = 8,
})
```

The list below has the traits planned too; the ones built are under "What is in".

- The traits are a **fixed, documented list**. Each is served by a built-in behaviour written in C++ inside the SDK,
  deterministic and tested, built on the game's own states and rows; a trait that matches a field of the base's
  `info.dat` row sets that field, and one that does not runs the SDK's behaviour only for things of a mod kind.
- An unknown key or a wrong type is a message naming the mod, the file and the line; a bad value refuses the
  variant.
- The control stage's hooks stay for what the traits cannot say ([behaviour](api.md#behaviour-d18)).
- **What is in (sdk-traits):** an animal variant's `fears_humans`, `flee_distance`, `herd` and `herd_size`, given
  with `data.copy` (`mod_data::TraitsOf`; a bad value is one log line and the trait is left out).
  - `fears_humans` sets the variant's row to react to frightening things, and at the mods' step of each turn every
    thing of the variant free to react, with a villager within its `flee_distance` (25 m when not given), takes up
    the original's flight from a frightening thing with the nearest villager as the thing
    (`ecs::animal_traits::ProcessTraits`, `animal_ai::FleeFromThing`). The villagers are filed once a turn in 10 m
    squares from where they stand (`animal_traits::PlacesGrid`), so each fearful thing reads only the squares within its
    flee distance, the same villager kept as a walk of the whole list (the nearest, the first of equals). It does so through a reaction of the villager's
    offered to that one animal only (`Reaction::only`), so no other animal or villager takes it up, and the saved
    world file holds none; the original's table for that reaction decides how far it runs and when it stops, and the
    reaction's score reads the variant's row.
  - `herd_size` is the row's most in a flock; `herd = false` keeps it in a flock of its own.
  - **Each thing's own size (sdk-variant-size; user, 2026-12-13).** `size_from` and `size_to`, thousandths of the
    base's size, each 500 to 2000 (outside it the trait is refused, with one log line; one given alone is both), give
    each thing of the variant its own size between them, drawn by a hash of the thing's number and the land's
    (`mod_data::SizeOf`, splitmix64's finaliser; no draw from the game's random streams), kept on the thing
    (`components::ModVariant::size`). Its scale as it is made is multiplied by it, and so is each of its growth steps
    and the scale a script's age gives it (`animal_ai` keeps the size over the base's scale). **The game logic's
    sizes follow** (the sizes it reads come from the thing's scale: its reach, the hand's pick, its collisions), so
    a mod with a size range changes play: it says `affects: play` (or leaves `affects` out), and every player of an
    online game has the same mods, so the same sizes. A saved game keeps each thing's size in the side file (`variant <number> <id> <size>`,
    the size written only when it is not 1000) and its scale in the world file; the state hash's mods part holds the
    size of a thing that has one. A variant with no size range is made, grows and is saved exactly as before.
  - Not yet: `habitat`, which wants the land's ground types read from its cells, and the other traits of the list.

**Animals** (the first list):

| Trait | Values | Served by | Default |
|---|---|---|---|
| `fears_humans` | true, false | the original's state for running from a frightening thing, with the nearest villager as the thing (no animal of the original runs from people) | false |
| `flee_distance` | metres, whole | how near a villager starts the flight | 25 |
| `fears_predators` | true, false | the row's flag for fleeing a predator within 25 m, as the sheep's | the base's |
| `habitat` | `any`, `forest`, `grassland`, `shore`, `mountain` | where the flock's domain is placed and kept (ground types, the row's altitudes) | the base's |
| `herd` | true, false | a flock, as the original's | the base's |
| `herd_size` | whole | the row's most in a flock | the base's |
| `size_from`, `size_to` | thousandths of the base's size, 500 to 2000 | each thing's own size, by a hash of its number and the land's; the logic's sizes follow | 1000 (the base's) |
| `active` | `day`, `night`, `always` | its sleep need against the time of day | `always` |
| `diet` | `grass`, `meat`, `any` | the row's food types | the base's |
| `predator_of` | kind ids, comma separated | which kinds a hunter takes as prey | the base's |
| `tame` | true, false | whether a town keeps it as livestock and the hand may pick it up | the base's |
| `speed`, `run_speed` | metres a second, in thousandths | the row's speeds | the base's |
| `sight` | metres, whole | the row's near and far sight | the base's |

**Villagers**:

| Trait | Values | Served by | Default |
|---|---|---|---|
| `job` | a job of the original (farmer, fisherman, forester, builder, breeder, shepherd, trader...) | the job's own states | the base's |
| `workplace` | a building kind or variant id | where the job's work is done | the job's |
| `home` | an abode kind or variant id | which house it lives in | the town's |
| `needs` | `food`, `sleep`, `rest`, `worship`, comma separated | which of the villager's needs it keeps | all |
| `works` | `day`, `night` | when it works | `day` |

**Buildings**:

| Trait | Values | Served by | Default |
|---|---|---|---|
| `produces` | `<resource>: <amount> per day` | a production step on the building's own turn, into its store | none |
| `consumes` | `<resource>: <amount> per day` | taken from its store before it produces | none |
| `workers` | whole, and a `job` | the villagers it employs | none |
| `stores` | `<resource>: <most>` | the store it keeps | none |
| `wood` | whole | the wood to build it, as the base's scaffolds | the base's |

Each trait is a planned row ([animals](../project/progress/sdk/animals.md), [towns and villagers](../project/progress/sdk/towns_and_villagers.md),
[buildings](../project/progress/sdk/buildings.md)).

### Models: on an original skeleton, or with their own (D15)

A mod's animal or creature model comes in one of two ways, and may mix them:

1. **On an original skeleton, with the original clips** (first): the `.glb`'s joints are named `BW_sNN_bNNN`
   (skeleton NN, bone NNN of the original), bound to the original bones by that name, so the original ANM clips play
   unchanged. The boar is drawn on the pig's skeleton (base mesh `AnimalPig1`), the deer and the sea turtle on theirs.
2. **With a new skeleton and new clips** (after the first, in the stages): the glTF skin is imported into the game's
   skeleton form, and the glTF animations into the game's animation form, sampled as the ANM clips are and in the same
   bone order. A table of the mod's maps each clip's name to the game's animation ids (walk, run, idle, eat, die...),
   so the game's logic plays them as it plays the originals.
3. **Mixed**: an original skeleton with some new clips, mapped the same way.

A thing that needs a clip with no mapping plays its base kind's clip, with one log line.

### Skinning a mod's model (sdk-skin-blend, sdk-skin-bind)

- Each vertex follows its two strongest joints: its first joint's bone places it, and when its second joint's share of
  the two's weight is at least 0.02 it is drawn that share of the way (at most a half) towards where the second
  joint's bone places it, through the original's own seam blends (`L3DBlend`, a partner vertex in no triangle).
- A model bound in another pose than the original's rest (its skin's inverse bind matrices say where each joint was
  bound) has each joint's vertices put in that joint's bind frame, so the original's clips move them from where the
  model has them. A joint bound at its bone's rest frame (within 0.001), and every model whose skin gives no matrices,
  is made as before.
- A joint bound unturned (its bind frame's axes the file's own, as the modders' rig tools write the original's
  skeleton: `BW_CANONICAL_TRANSLATION_V2` keeps only the joints' places) keeps its bone's rest axes, about the place
  it was bound (sdk-skin-rest-axes). The original's animals' bones are turned and some mirrored (the pig's root has
  its x along -z and its z along -x), so putting the vertices in the joints' unturned frames turned every part about
  its joint already in the rest pose: the user's boar, deer and bull (2026-12-12) were drawn with their skeletons
  broken. Their joints' places are the original's bones' rest places (the boar's 13, to 0.0001), so they are now
  made exactly as on the rest frames.
- A joint bound scaled (an armature in other units, its inverse bind matrix's rows 1 / scale long) has its bind
  origin taken back to the mesh's units, each axis's part by its row's length: the origins came out divided by the
  scale (a rig made in hundredths had its joints a hundred times too far).
### Replaced meshes: visual or in play

The object sizes the game logic reads come from the meshes' bounding boxes (`MeshBoxProviderInterface`), and so a
mesh pack with bigger meshes changes play: with the user's 49 MB mesh pack, 25 of Land 1's trees are refused at
creation ([trees](../world/trees.md), [reconstruction](../project/reconstruction.md)).

- A mod says in `mod.txt` whether it changes play: `affects: look` (a visual mod) or `affects: play` (the default).
  A mesh replaced through `sdk.define.replace_mesh` or `sdk.define.building_look` is drawing only, whatever the mod
  says; the in-play replacement below is not built.
- **Visual:** the drawn mesh is the mod's; the bounding box the logic reads stays the original mesh's, kept apart when
  the pack is read. The game then plays as without the mod, and the mod set hash still covers the mod (a player may
  see it, so online games still compare it).
- **In play** (planned): the mod's box used too, so placement, collisions and refusals would follow the new mesh, as
  with the mesh pack replacing `Data\AllMeshes.g3d` today.
- The user's replacement models map onto the original mesh's submeshes by index (their nodes are named
  `BW_sNN_pNN`, submesh NN, primitive NN), so the building states, levels of detail and points are kept from the
  original mesh.
- A replacement is made either by replacing `Data\AllMeshes.g3d` whole (a file under `replace/`) or mesh by mesh:
  `sdk.define.replace_mesh("TreeOak", "assets/oak")`, by the base id, the `MeshId` name of `src/3D/AllMeshes.h`
  (`base:TreeOak`). Two mods replacing the same mesh is a conflict, reported and decided by the load order
  ([ids](mods.md#ids-d13)).
- A mod replacing `Data\AllMeshes.g3d` whole changes play, however it looks: the meshes are also the physics' bodies and
  the sizes placement tests, so it says `affects: play` and no `online` line (`required`); the loader refuses it with
  `online: client` ([online roles](online-roles.md#the-roles)).

### A building's looks

`sdk.define.replace_mesh(base, mesh)` draws every building of an original mesh with the mod's
(`examples/mods/example_building_upgrade`, the user's `BuildingCeltic1.glb`). `sdk.define.building_look(base, mesh,
share)`, in the data stage, draws only a share of them (1 to 99 percent) with the mod's mesh, so that a town's own
buildings, the ones it plans and builds itself, come in several looks:

```lua
sdk.define.building_look("BuildingCeltic1", "assets/BuildingCeltic1_moss", 30)
```

- Each building takes a look by a hash of its place (`mod_looks::Chosen`): the same building always looks the same,
  through a save and a load, with nothing saved and no random stream drawn from. Several looks of one mesh share the
  buildings in the mods' order; what their shares leave keeps the base's own look (or its replacement, if a mod
  replaced it).
- It is drawing only: the building's mesh for the game's logic (its size, points, states, the scaffold's stages) stays
  the original's. The look applies when the building is drawn with that mesh, so a scaffold keeps its own stages and
  the finished building takes the look.
- Its mesh is imported as a replacement's is; a missing one leaves the base's look, with one log line.

### The import, as it is (sdk-import)

- The mod loader library reads a mod's `assets/<name>.glb` with cgltf (`src/ModLoader/ModelImport.cpp`): each node with a mesh,
  in the nodes' order, is a submesh, its positions and normals placed by the node's whole transform; each triangle
  primitive keeps its vertices (smooth normals made from the faces when the file has none, a zero texture coordinate
  when it has none) and its 16-bit indices, refusing a primitive of more than 65 535 vertices; each base colour texture
  is decoded with stb_image.
- Smooth normals (`src/ModLoader/MeshNormals.cpp`): a vertex's normal sums the faces, weighted by their area, of every
  vertex at its place, so vertices a file splits along a texture seam are lit as one. Faces turned more than 60 degrees
  from the vertex's own are left out, so a leaf's sharp edge stays crisp while its fold is lit smoothly. The plants'
  models carry no normals of their own, and before this each split vertex took only its own faces, so the leaves looked
  faceted.
- The game makes it its own mesh (`src/3D/ModModel.h`, `l3d::L3DFile::Make`): each submesh of every level of detail,
  each primitive textured with its image's texture, put in the texture cache under `<modid>:assets/<name>/image<N>`, or
  smooth in its colour; a blended material for a blended primitive, a cut-out one for a masked one, cut at its glTF
  alphaCutoff (0.5 when the file gives none), the L3D material's own cut-out byte. The mesh goes into
  the mesh cache under its id, `<modid>:assets/<name>`, once the mesh pack is read.
- The glTF positions are taken in the L3D's units, with z the other way (sdk-variant-look): glTF's axes are
  right-handed, the game's left-handed, and each triangle's corners are turned round so that it still faces out. The
  user's rigged pig shows it: its joints sit where the original AnimalPig1's bones do with z the other way (the head at
  +z in the file, at -z in the L3D), so its export turned z as glTF has it. A skinned node's vertices are taken where
  its skin binds them, without the node's own transform (glTF's rule).
  A node whose transform mirrors (a negative scale) has turned its triangles round itself, so they keep the file's
  order (glTF's rule; sdk-mesh-winding): without it such a node's triangles faced in and were culled from outside.
  A double-sided material's triangles are each also made turned round on copies of their corners with the normals
  the other way (sdk-mesh-two-sided), so the back is drawn, cut out as the front is, and lit as the side it is (glTF's
  rule), with no other program or state; a primitive whose copies would pass 65535 vertices stays one-sided, with a
  warning.
- **Drawn in place (sdk-draw)**: a base mesh a mod replaced, once its model is imported, is drawn as the mod's model
  in the main pass (`ModScriptsInterface::DrawnMesh`, asked by the renderer's draw of each mesh's instances); the
  game logic keeps the base mesh, its box, footprint and points (D9). Not yet: the shadows, the reflections and the
  building states, which still draw the base; and a replacement in play, whose box would count. The testbed scene
  `examples.mod_building_upgrade` shows it, with the example mod switched on and a model in its place.

### Rendering assets beyond the original's (D20)

What openblack draws when a mod brings it, even where it needs a new path in the engine. **The rule: that engine work
is the SDK's only, off and absent without a mod**; with no mod, the original's shaders and passes run unchanged, so
every shot stays pixel for pixel the same, and the trains measure it.

- **Terrain textures.** The mod that takes the retexture role replaces the land's textures, land by land or for every
  land, at any size up to its "Largest texture size" setting ([land textures](land-textures.md)).
- **Material maps**, for meshes and for the terrain: normal maps, specular maps and height (parallax) maps. They are
  optional inputs of the bgfx shaders, through a shader variant that exists only when a mod supplies a map; a mesh or
  a land with none draws through the original's shader.
- **Height maps** are for drawing only by default (parallax, or displacement in the draw). A mod that changes the
  land's real altitude changes play (`affects: play`) and goes through the land's data path, never through the
  drawing.
- **Formats**: PNG first (stb_image, D15); DDS or BC compression later, if the sizes need it.

The rows are on [the SDK's rendering page](../project/progress/sdk/rendering.md).

### The player's choices as data (D27)

Temple (citadel) styles and player colours are `data` entries a mod adds: a temple style's meshes and the slots of its
parts, a colour set's colours. Which one a player uses is a `play` setting ([settings](mods.md#settings-d22)), kept in
the saved game and in the mod set's hash, so every machine shows the same.

### The resource caches and ids

- Every asset goes through the resource caches (`Locator::resources`, `src/Resources/ResourcesInterface.h`): meshes
  (`MeshManager`, `L3DLoader`), textures (`TextureManager`, `Texture2DLoader`), animations (`AnimationManager`), sounds
  (`SoundManager`), the creature's rigs and skins (`CreatureRigManager`, `CreatureSkinArtManager`), the HD models
  (`HdModelManager`).
- A mod's own asset gets the id `entt::hashed_string("<modid>:<path without extension>")` (D13), as
  `greener_grass:assets/tuft` for `assets/tuft.glb`, loaded once from the mod's folder; a mod names it by its path
  (`assets/tuft`), never by the hash. Ids with a `:` never meet the original's, which have none.
- A replaced original asset keeps its original id (a `MeshId`, a pack texture's id), so every user of it gets the
  mod's without knowing.
- With no mod, the caches hold exactly what they hold today, loaded in the same order: no extra file is read.
- Textures keep the chosen difference of 2026-10-20: a pack's textures keep 32-bit colour and their own sizes
  ([textures](../rendering/textures.md#the-mesh-packs-textures-on-the-card)).

## Pending

- Everything; the rows are on [the SDK's progress pages](../project/progress/sdk/foundation.md).

## Drawn depth

**(sdk-drawn-depth; user, 2026-12-15: the sea turtles dive into the sand at the waterline.)** A mod may draw one of its
own variants lower than it stands, `sdk.world.set_drawn_depth(thing, depth)` (thousandths of a metre, 0 to 100 m; 0 back
up), in the turn: a `components::ModDrawnDepth` on the thing, which lowers its row's drawn matrix only
(`RenderingSystem::WriteEntityRow`, after `ecs::DrawnBodyModel`). `ecs::DrawnModel` and the placement the game's logic
reads are not changed, and the thing's ground blobs are not drawn while it is lower. It is never saved: the mod sets
it again from its own record. `sdk.world.remove(thing)` takes one of the mod's own variants off the land, as a land
script deletes a thing (`ecs::ToBeDeleted`). Either refuses a thing that is not the mod's own variant. The `animals`
mod's sea turtles rise, walk the wet sand, go back to the water, sink and rise elsewhere on the same coast with them.

## Animated pictures

- A mod's animated GIF (the critters' insects, `assets/<name>.gif`) is read by the mod loader
  library with stb_image (`ModLoader_ImportAnimation`, `src/ModLoader/Preview.cpp` and `Animation.cpp`): every frame as
  the GIF composes it, packed in one atlas at most 8 frames across and then row by row, with each frame's delay in
  thousandths of a second (a delay of 0 is 100 ms, as browsers draw it). A GIF with no see-through pixel in its first
  frame has the first frame's top-left colour made see-through in every frame, which is how the user's critter GIFs give
  their background.
- It is refused with more than 256 frames, or when its atlas would have a side over 4096 pixels. The user's GIFs are
  128 x 128: 64 frames make a 1024 x 1024 atlas.
- Nothing in the game reads a GIF without a mod; the game draws a frame at a time from the atlas, by the game's clock.
