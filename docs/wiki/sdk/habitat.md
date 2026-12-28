# Habitat: the land's map for the mods that place things

## Summary

The habitat map is one texel each 5 m of the land: how far each place is from buildings, fields, paths, fresh water
and the sea, its sand, its fertility and its slope, and what a land's painted `.habitat` gives it. The grass reads it
for its cover and its rows ([grass](grass.md#placement)); it is the land's, not the grass's, so the other mods that
place things (3D plants, insects, animals, beach decals) are to read it too (`coordination/grass_placement_design_1226.md`,
v2.9: its own mod, its Lua and shader reads). Drawing state only: made from the land, it never changes the game. With
no mods, nothing of it runs and the game is identical.

## The original

The original has no habitat map: it places its trees and its land's things from the land's script and data.

## openblack

**Its own mod.** The map is made only while the habitat mod is on (`examples/mods/habitat`, id `habitat`,
`mod_habitat::HabitatModOn`; it requires the Serapeum Library). It holds the data: its README tells modders how to paint
a land's habitat and where to drop the file, and its texts. The grass requires it (`requires: serapeum_library,
habitat`): with the habitat off the loader refuses the grass with its requires line, and the Mods tab marks it. Any
other mod that places things requires it the same way and reads the same map.

**The habitat map.** One texel each 5 m of the land (`mod_habitat`, `src/ModHabitat.h`), x-major:
- the ground, four bytes, as the shaders read it (`s_habitat`, u along z, v along x):
  - R, the metres to the nearest building's footprint or field (a quarter a step, up to 8 m): the land's block prints'
    footprints alone, with no river beds or channels (`land_prints::BlockPrints::built`), and each field's mesh box at
    its place (a field prints no footprint on the land);
  - G, the sand word's share of the ground;
  - B, the fertility of each material by its texels' colour, read with the land (`mod_ground_colour`, made beside the
    materials' keys): the texture averaged to 64 x 64 and its texels counted as green growth (hue 50 to 170 degrees,
    saturation 0.25 and up, value 0.15 and up), pale and grey (saturation under 0.25, value from 0.55 or under),
    sandy (hue 15 to 55, value 0.55 and up) and brown (the rest), the fertility green + 0.5 x brown. Measured on Lands
    1-5's 94 textures, it tells the dry savanna grass (about 0.45), the desert rocks (0 to 0.2) and the desert and
    savanna earths (0 to 0.1) from the meadows, where the words could not ("rock" is also the grassy hills' word).
    A mod may give a texture's fertility itself (`sdk.define.ground_words(texture, { fertility = <percent> })`), which
    goes over its colour's. A material with no texels read takes its ground word's, as the habitat mod's data gives
    it ([its data](#its-data)), and one with no word or no such row 0.6; the sand is still told by its word. Blurred by a 12 m Gaussian; it is to choose the
    rows' types, never to thin the grass;
  - A, the slope (half degrees) from the land's smooth corner normals, found from the normal's height by a fixed table
    of the half-step edges' cosines (`k_SlopeCosines`), so no arc cosine of the C runtime decides a byte;
- the water, two bytes, for the rows to come: the metres to fresh water (the drawn fresh shore, `LandMaps::shore`, and
  the rivers' water, `LandMaps::bedIndex`) and to the sea (the drawn shore of the water that is not fresh), by an exact
  distance transform that carries each texel's nearest seed, then measured exactly to its features (`DistanceField`).

One map for the game, held by the mods' scripts (`ModScriptsInterface::Habitat`, null with the habitat mod off). It is
made whole for each land behind the loading screen, as a land load step after the land's maps (`AddHabitatLoadStep`),
so the first frame drawn finds it; the water's two distance fields side by side on two worker lanes, the tiles on all
of them, a loading frame between (Land 1 about 120 ms of water and 30 ms of tiles, Land 5, with 57 226 river
triangles, about 195 and 55 ms). It is sent to the GPU, then made again only a rectangle at a time:
each tile (one block, 32 x 32 texels) whose block's revisions moved (`BlockRevision`, `BlockCellsRevision`, polled), with
the border of its neighbours the blur and the mask reach, in strips on the lanes (`mod_habitat::LandHabitat`).
Any rectangle makes the same bytes, and the lanes the same bytes as one thread (`test_mod_habitat`); the fertility's
blur weights are a fixed table too (`k_FertilityKernel`; both tables made by `src/ModHabitatTables.py`), so every
machine makes the same map. The mods' scripts remake the changed tiles at each turn's start, and the renderer sends
what was made since its last frame.

**The paths.** A list of path segments, each two ends, a width and a strength from 0 to 1 (how bare the grass is on
it, `mod_habitat::PathSegment`). Today the land's footpaths alone give them: each link between a footpath's
consecutive nodes, 3 m wide, at full strength (`LandHabitat::ReadPaths`; Land 1: 84 footpaths). Worn ground or a mod's
own paths may add theirs to the same list later. The map keeps, in its own two bytes a texel, the metres from each
texel's centre to the nearest path's edge (a quarter a step, up to 8 m) and that path's strength. The shader keeps
`1 - strength x (1 - smoothstep(0, 2 m, metres))` of the cover (`NotPathOf`), so a 3 m path draws as one strip at
5 m texels. It multiplies with the building mask, so a path running into a building's clearing reads as one clearing.
The paths are read again only when the footpaths' count or newest creation stamp moves, and only the tiles whose paths
changed are made again. Where two paths overlap, the nearer edge's strength is kept, which may understate a strong path
beside a faint one.

**The painted habitat.** A land may carry `<land>.habitat` beside its `.lnd` (BW Land Studio paints it; its format is
the editor's `docs/habitat-format.md`, its channels in our units `coordination/habitat_channels_spec.md`), read once
with the land (`mod_habitat::HabitatFileOf`, `LandHabitat::ReadPaint`; a data mod may give it as any data file, and it counts
as looks only, so an `online: client` mod may give it, while the grass is all that reads it: if any game-state system
ever reads `.habitat`, it stops being look-only).
Each channel is a plane of one byte a vertex (513 x 513, 0 unpainted). Where it paints, its value takes the computed
value's place, melting in over the 15 m inside the painted border by a smooth step of the distance to the nearest
unpainted vertex (`FeatherOf`, `PaintedAt`, unpainted vertices left out of the bilinear weights):
- WETS and SALT: the metres to fresh water and to the sea, (255 - v) x 0.25, over the computed distances (read by
  the rows' `fresh_` and `sea_` likes);
- FERT: the fertility, (v - 1) / 254, over the blurred computed one (read by `fertility_` likes);
- NOVG: a share of the vegetation, (v - 1) / 254, multiplying every row's cover (the masks' third byte);
- TEMP: read, kept for a cold like to come; nothing reads it yet.
A file of another signature, version or size, or a short stream, is not read, with a log line.

**Land 1's streams.** Some of the land's own stream point chains double back on themselves at the river mouths (the
script's points of streams 1 and 2 go out to the bay and come back), so their prints overlap there: the land's data, not
a fault of the map or the view.

**The view** (debug mode, Mods > Ground > "Habitat", or `--habitat-view outcome|fresh|sea|fertility|slope|
buildings|coast`): the land around the focus painted with the outcome (`OutcomeOf`: the cover, and the reeds' share
planned for the next step: within 4 m of fresh water, far from the sea, never on sand) or one value with contour lines,
the fresh shore (white), the sea's (yellow) and the streams (blue) over it; its legend counts the bare squares by their
cause. It makes its own map while it is on.

### Its data

The habitat mod's data stage (`examples/mods/habitat/data.lua`) gives each ground word's fertility, a whole percent,
in the `data.habitat` table, a row a ground word: `data.habitat.grass.fertility = 100` (grass 100, soil 70, mud 50,
water 30, sand 10, snow and ice 0, rock 60, the grassy hills' ground in the game's lands). The map reads it with the
data stage (`mod_habitat::WordFertilityOf`, `ModScriptsInterface::GroundWordFertility`), kept apart from the game's
tables as the grass's rows are; a mod loaded after the habitat may give a word's again, the last in the load order
winning. A row that is not a ground word, another field or a value past 0 to 100 is left out with a line. The map
takes a word's value only for a texture whose colour was not read.

### For scripts

`sdk.habitat.at(x, z)` (thousandths of a metre, in the turn) gives the texel under the point as
the turn's start made it, in whole numbers from its bytes alone (`mod_habitat::WholeTexelAt`, no float): `built`,
`fresh_water`, `sea`, `path` and `sparse` in thousandths of a metre (250 a byte; 63 750 where none is near, 8 000
for `built` and `path`), `sand`, `fertility`, `path_strength` and `vegetation` from 0 to 1000 ((byte x 1000 + 127) /
255), and `slope` in thousandths of a degree (500 a byte); nil off the land or with the habitat off. Only a mod that
requires the habitat (`requires: habitat`) may read it, so the mod set's hash holds the habitat with that mod (a
`required` mod brings in what it requires, [the hash](mods.md#the-mod-sets-hash)) and every player reads the same
map; any other mod's call is refused with one line in its log. The map is the same on every machine: its slope and
blur by fixed tables, its lanes' bytes those of one thread (`test_mod_habitat`).

### For shaders

The habitat mod holds the one include its readers' shaders take, `shaders/habitat_at.sh` (on the mods' shaders'
include path, as the base shaders' headers are): its three samplers, `s_habitat` (5), `s_habitatWater` (6) and
`s_habitatPaths` (7), fixed in the SDK's program list (`ModSdkShaders.h`), so a mod's program declares them as the
grass does; `HabitatUv(world x z, one over the side in metres)`, and `HabitatGround`, `HabitatWater` and
`HabitatPaths`, each a texel's four bytes as 0 to 1 (the comments say how each turns into metres, shares and degrees).
The grass's own rules (its cover, its rows' likes) stay in the grass's shader. A mod that reads it requires the habitat.

## Pending

- On bigger lands the fresh water's distance field grows with the river triangles (Land 5's water takes 195 ms, Lands 2 and 3's, with few river triangles, 43):
  that is the field to split into strips on the lanes.
