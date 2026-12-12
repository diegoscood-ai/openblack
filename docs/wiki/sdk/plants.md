# Plants: the `grass` framework mod and its content mods

**Status: design (user, 2026-12-10); the ground at a point (sdk-ground), the plant kinds, their sprites and the
placement (sdk-plants, its first car) and the sprites' pass (its second) are in; and the meshes' (its third) are in.** A decoration layer of plants, sprites and small meshes around the
camera. The original has none (its land is drawn with its ground textures only, [the API](api.md#b-vegetation-and-grass)).
It is built in the D21 pattern: an engine capability behind a framework mod we maintain, **`grass`**, and content mods
on it, the first the user's **`plantas_naturales`**.

## Summary

- **The ground at a point**: the cell's terrain material, the one the game itself reads (the forest miracle's tree
  kinds and the Help key's ground line, `ecs::terrain_material::AtCell`): one of `info.dat`'s 43 terrain materials,
  27 (snow) under deep snow. With it, the cell's own flags: water, coast line, and its ambient type. This also unblocks
  the `habitat` trait (sdk-habitat).
- **A drawing-only pass**: many billboard sprites and small meshes, instanced, in the cells around the camera, placed
  by a hash of the cell's coordinates and the kind (local: no draw from the game's random stream), never saved, never
  hashed, and not run when no mod declares a plant kind. The game is the same without mods.
- **Settings**: the `grass` mod's `local` settings for the draw distance and the density.
- **Later steps, not in the first cars**: animated sprites (the user's GIFs: stb_image reads a GIF's frames, but the
  pass shows one picture per kind for now), and the sway with the wind and the hand.

## The ground types the game has

The terrain materials, by their `info.dat` names (`MATERIAL_TYPE_...`), and the names a plant kind uses (lower case,
without the prefix):

| # | Ground | # | Ground | # | Ground |
|---|---|---|---|---|---|
| 1 | `deep_water` | 15 | `solid_rock` | 29 | `solid_ice` |
| 2 | `shallow_water` | 16 | `wet_solid_rock` | 30 | `snowy_mountain_tops` |
| 3 | `river_mud` | 17 | `unstable_solid_rock` | 31 | `pavement` |
| 4 | `wet_earth` | 18 | `grass` | 32 | `wet_pavement` |
| 5 | `earth` | 19 | `wet_grass` | 33 | `crystal` |
| 6 | `hard_earth` | 20 | `dry_grass` | 34 | `metal` |
| 7 | `sand` | 21 | `rushes` | 35 | `hollow_metal` |
| 8 | `wet_sand` | 22 | `ferns` | 36 | `flesh` |
| 9 | `gravel` | 23 | `corn` | 37 | `groaning_flesh` |
| 10 | `wet_gravel` | 24 | `scrub` | 38 | `timber` |
| 11 | `small_rocks` | 25 | `heather` | 39 | `scales` |
| 12 | `small_rocks_in_shallow_water` | 26 | `forest_undergrowth` | 40 | `cloud` |
| 13 | `small_loose_rocks_on_solid_rock` | 27 | `snow` | 41 | `hair` |
| 14 | `large_rocks` | 28 | `pack_ice` | 42 | `jungle_floor` |

(0 is `none`, the game's own reading of a cell with none.) A cell's flags add three conditions a kind may ask for:
`water` (the cell has water), `coast` (its coast line flag), and its ambient type (`sea`, `fresh_water`, `coastal`,
`jungle`, `arctic`, `desert`, `countryside`, `swamp`, `running_water`).

## A plant kind

In the data stage, the plant mod defines it itself (the kind's files are its own, so the definition is made in its
own state), then makes it known to `grass` for the mods built on the plants:

```lua
sdk.define.plant("grass_1", {
  texture = "textures/grass_1",        -- a sprite of the mod's (PNG), or
  mesh = "meshes/Forest_Fern1",         -- a small model of the mod's (.glb), drawn instead
  ground = { "grass", "wet_grass" },    -- the grounds it grows on
  near = { "coast" },                   -- optional: only cells with these flags or ambient types
  density = 40,                         -- plants a cell at the full density setting (a cell is 10 m across)
  size = { 600, 1200 },                 -- its height in thousandths of a metre, from and to
})
local grass = sdk.mods.get("grass")
grass.register({ mod = sdk.id, name = "grass_1", ground = { "grass", "wet_grass" }, near = { "coast" } })
```

The definition is checked like any data entry: an unknown key or a bad number is an error in the data stage, and the
game leaves out a kind with an unknown ground or a missing texture or mesh, with one log line.

`grass` exports its API through `sdk.export` ([between mods](api.md#between-mods-d17)): `register(kind)` (gives the
kind's id, `<mod>:<name>`), `by_ground(ground)` (the ids of the kinds on that ground, in the order registered) and
`kinds()` (every kind registered, with its mod, name, grounds and conditions). The engine reads the plant kinds from
`sdk.define.plant`, not from this list: the list is for the mods built on the plants (a mod that, say, puts butterflies
over the flowers).

## The pass

- Each frame, the cells within the draw distance of the camera are walked; each kind whose ground and conditions the
  cell meets gets up to its density times the density setting plants there, each placed, sized, turned and given a
  slight colour change by a hash of the cell, the kind and its number, so a cell always grows the same plants. Their
  height is the land's at their place.
- Sprites are camera-facing quads with a cut-out alpha, drawn instanced in one call per texture; meshes are drawn
  instanced with the game's mesh pass. Both after the land and before the transparent things, fogged as the land is.
- The placement is pure and tested (`mod_plants::PlantsOf`); the plants are a draw list, not entities, and no game
  logic sees them. A cell's plants of a kind are its density times the density setting, the fraction left one more
  plant as the hash falls; each plant's place in the cell, height between its kind's two, turn and shade come from a
  hash (splitmix64) of the cell, the kind's id and the plant's number, so a kind grows the same plants whatever its
  place among the kinds.
- **What is in (sdk-plants, first car).** `sdk.define.plant(name, {...})` in the data stage, checked in the library
  (one of `texture` or `mesh`, `ground`, `near`, `density` 1 to 200, `size` `{from, to}` up to 20 m, no other key; a
  name once) and given through `ModLoader_EachPlant`; the game reads the grounds and conditions by their names
  (`mod_plants::MakeKind`; one the game has not is a log line and the kind is left out), imports each sprite
  (`ModLoader_ImportImage`, `<modid>:textures/<name>` in the texture cache) or mesh, and keeps the kinds
  (`ModScriptsInterface::Plants`).

- **What is in (sdk-plants, second car).** The sprites' pass (`graphics::mod_plants_pass`, `Renderer::DrawModPlants`),
  drawn in the main view right after the land and the creatures' prints, before the models: each kind's sprites as
  one instanced draw of camera-facing upright quads (`vs_plant.sc`, `fs_plant.sc`; an instance's foot and height,
  width, shade, and an offset of its top along the ground kept at 0, the hook for the hand's and the wind's bending),
  cut out at half alpha and written in depth, so they need no sorting, hazed at their foot as an object is at its
  origin. The cells within the drawing distance are kept between frames (`PlantCache`): a cell's plants are made once
  as it comes within reach, at most 32 cells a frame, nearest first, each plant on the land's height at its place,
  and dropped as it goes out; a land's load, other kinds or another density make them all again. The distance and
  the density are the `local` settings `plants_distance` (metres) and `plants_density` (percent) of the mod that
  declares them (the `grass` framework mod; 60 and 100 when none does). With no plant kind nothing is made: no
  program (the plants' is made on demand, `ShaderManager::LoadOnDemand`), no buffer, no walk. The View menu's
  "Mods' Plants" switch hides them.
- **What is in (sdk-plants, third car).** A mesh kind's plants are drawn as one instanced draw of its model a kind,
  through the models' own program, lit and hazed as an object on the land is: each plant's row turned about its
  upright and scaled so the model is the plant's height (`mod_plants_pass::MeshRowOf`), at its foot, in the land's
  light with no colour of its own. A model that is not in the mesh cache is not drawn.
- **What is in (sdk-plants-bend).** The plants near the player's hand bend: each plant within the radius of the hand's
  point over the ground leans its top away from it and along the hand's movement, the more the nearer it is and the
  lower the hand (none from 4 m up; fully pushed along from 10 m a second), at most 0.6 of its height
  (`mod_plants_pass::HandBend`); it follows a push in a few hundredths of a second and springs back upright in about a
  second (`SpringBend`). The sprites take it as their top's offset (the shader's bend hook), the meshes as a shear of
  their upright (`MeshRowOf`). The radius and the strength are the `grass` mod's `local` settings `plants_bend_radius`
  (metres, 3) and `plants_bend_strength` (percent, 100). Drawing only, on the real clock: never saved, hashed or drawn
  from a random stream, and only the cells near the hand and those still bent are walked (`PlantCache::Bend`). Not in
  the temple.
- **On the sea (sdk-plants-water).** Where the land meets the sea the game flattens it to the water's level, 0
  (`land_heights::AltitudeInCell`), so a plant there would stand on the water's surface. None does: a plant whose foot
  is no higher than 0.05 is left out (`mod_plants::AboveTheSea`). Water plants grow on the shallow grounds above the sea
  (river mud, the lakes' shallows above sea level); coral on a sea shallow is never seen.
- **Their look (sdk-plants-look).**
  - A mod's pictures (plants' sprites and models' images) get each transparent texel coloured from its neighbours, and
    the full chain of mip levels, each keeping the share of its texels drawn by the cut-out
    (`graphics::mod_texture_mips`): no dark fringe, and no plant thinning to specks at a distance.
  - Seen from above, a sprite's upright leans back from the camera by up to three quarters of the camera's
    elevation, so its face shows; the plants shrink to nothing over the last fifth of the drawing distance.
  - Every kind's instance rows are made in one walk of the kept cells a frame (they were walked twice a kind).
  - Not yet: the land's light on the sprites (they take their texture's colour and the haze).
- **Lying flat (sdk-plants-flat).** A sprite kind with `lay = "ground"` (`"upright"` the default) lies on the land
  about its foot instead of standing: turned by its turn, on the land's slope under it (`mod_plants_pass::LyingOf`, the
  heights a metre apart either side), 3 cm above it; its size is its length along the ground. A mesh kind always
  stands. The user's beach footprints, shells, starfish and stones lie flat.
- Not yet: animated sprites, the wind's sway.
## The user's content mod, `plantas_naturales`

The assets are the user's (`user_files/mod_hierbas/2_Plants_Mod/`), not in the tree; the example
(`examples/mods/plantas_naturales/`) lists which files to copy into it, and its README's table maps each kind to its
file, grounds, conditions, density and height, for the user to edit.

| Assets | Grounds and conditions |
|---|---|
| `grass_1..3`, `tall_grass_1..3`, `Treboles.glb` | `grass`, `wet_grass`, `forest_undergrowth` |
| `red_`, `white_`, `yellow_flower_1..3`, `Flower_white`, `Flower_yellow`, `flower_mamapola` (.glb) | `grass`, `wet_grass` |
| `purple_flower_1..3`, `Flower_purple.glb` | `heather`, `grass` |
| `dead_bush_1..3` | `dry_grass`, `scrub`, `hard_earth`; `sand` with the `desert` ambient type |
| `rushes_1..3` | `rushes`, `river_mud`, `wet_earth`; any ground with `water` or `coast` |
| `water_plant_1..3` | `shallow_water`, `small_rocks_in_shallow_water`, `river_mud` |
| `Forest_Fern1..2.glb` | `ferns`, `forest_undergrowth` |
| `Tropical_Flower*`, `Tropical_Plant1..5.glb` | `jungle_floor`; any ground with the `jungle` ambient type |
| `Tundra_Plant1..5.glb` | `snow`, `pack_ice`; `hard_earth`, `gravel`, `small_rocks` with the `arctic` ambient type |
| `beach_alge_1..3` | `wet_sand` with `coast` |
| `beach_shels_1..2`, `beach_star_1..2`, `beach_stones`, `beach_footprint_1..3` | `sand`, `wet_sand` with `coast` |
| `beach_coral` | `shallow_water` with `coast` |
| `crab.gif`, `butterfly_1..3.gif` | later: animated sprites (the crab on `sand` with `coast`, the butterflies over flowers) |

Open: the game has no "meadow" ground (taken as `grass` and `wet_grass`) and no "tundra" one (taken as snow and ice,
and the arctic cells' earth and rocks).

## Cars

1. **sdk-ground** (small, about 300 lines with its tests): `sdk.world.ground(x, z)`, the cell's terrain material name,
   its flags and ambient type, through a host function on `terrain_material::AtCell` and the cell's properties.
2. **sdk-plants** (the bulk, about 1500 lines with the shader pair and the tests): `sdk.define.plant`, the sprites'
   import into the texture cache, the meshes' through the model import, the pure placement, the instanced pass and
   its shaders, mod-only.
3. **grass and plantas_naturales** (data only, `examples/mods/`): the framework mod (`local` settings
   `plants_distance` and `plants_density`, and its exported `register`, `by_ground` and `kinds`) and the user's content
   mod, 80 kinds as above, mapped in its README's table; the user's files are copied into it at deploy, never into the
   tree (sdk-plant-mods, with the example's test).

Later: animated sprites; the sway with the wind and the hand; sdk-habitat on `sdk.world.ground`.
