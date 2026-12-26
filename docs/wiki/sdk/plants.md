# Nature: the land as the mods' grass reads it

**Status: in (2026-12-23).** What the mods' nature reads of the land: the ground at a point, its biome, the waterline,
and the distance it is drawn to. The grass itself, its field and its drawing, is on [grass.md](grass.md); the
ambiences on [critters.md](critters.md#the-ambiences). The plant kinds, their sprite and mesh pass, the chunks and the
critters that were here before were taken out on 2026-12-23 (the cleanup plan, car B): the grass is the one nature
drawn, and new kinds come back through the SDK's stages. The original has none of this (its land is drawn with its
ground textures only, [the API](api.md#b-vegetation-and-grass)); with no mod the game is the same.

## Summary

- **The ground at a point**: the cell's terrain material, the one the game itself reads (the forest miracle's tree
  kinds and the Help key's ground line, `ecs::terrain_material::AtCell`): one of `info.dat`'s 43 terrain materials,
  27 (snow) under deep snow, with the cell's own flags (water, coast line, its ambient type).
- **The land's maps** (`mod_nature_land`): the biome, volcanic, desert, sea-near and fresh-water maps and the waterline,
  read once per land, drawing only, never saved or hashed.
- **The distance** (`graphics::nature_distance`): the player's draw distance from the camera, the grass's fade.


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

## The ground-types overlay

**The ground-types overlay.** A debugging aid, to see what the mods read of the ground at each place: with the mod loader, in debug mode, the debug bar's Mods menu has two switches, off by default, "Ground types"
and "Their names" (`EngineConfig::showModGround`, `showModGroundNames`; `Debug/ModGroundOverlay.cpp`).

- **Ground types** lays each land cell within 6 cells (60 m) of the camera's focus in its ground's family colour, half
  seen through: the ground the plants read, the game's own reading of the cell (`terrain_material::AtCell`), by its family (`mod_ground::FamilyOf`): meadow (grass, wet grass) green, dry grass
  (dry grass, corn, scrub) yellow, heather purple, forest (ferns, undergrowth) dark green, jungle deep green, reeds
  (rushes) teal, earth (the earths and river mud) brown, beach (sand, wet sand) pale yellow, rock (gravel and the
  rocks) grey, snow (snow and the ices) white, water (the waters and their rocks) blue, built (pavement, metal,
  crystal, timber) pale blue, and the rest magenta.
- **Their names** writes, on each cell within 3 cells of the focus, its ground's name and family, its ambient type and
  its water and coast flags (`mod_ground::FlagsOf`, as `near` reads them), and the two materials the land draws it
  with and their shares (`mod_ground::DrawnOf`: the country's materials at `mod_ground::DrawnEntry`, min((255 altitude >> 8) + noise, 255)
  with the land's noise at the cell, as the land picks them; the land's block
  texture weighs the first by its coefficient out of 256 and the second, the game's reading, by the rest).
- **Land words** (2026-12-17), the same menu's choice of Off, Biome, Ground or Both, off by default, shows the land's
  material words cell by cell, within 12 cells (120 m) of the focus, so a land's labels can be walked and checked by
  eye.
  - What it shows: each cell's words are those of the material drawn most there (`mod_ground_overlay::WordsOfCell`),
    from the same resolved words the grass grows by (`MaterialWordsOfLand`, its precedence: a renamed texture's, a
    mod's, the library's default, none).
  - Colours: Biome fills by the biome word, Ground by the ground word, and Both fills by the biome with the ground in
    stripes. Grey is a cell with no word.
  - **Whole view** (its checkbox beside it, off): the view reaches 2.5 times the camera's distance from its focus, up to
    the land's side, in squares of several cells each coloured by its middle cell's words, about 49 squares a side
    whatever the reach (`mod_ground_overlay::WideViewOf`), no stripes or names in them; a whole land seen from above.
  - Legend: a window with each word's colour and the count of cells drawn without words.
  - "Their names" writes each of the cell's two materials' share, words and where they came from (renamed, a mod's,
    default, its type).
  - Tests: `LandWordsView.ACellsWordsAreThoseOfTheMaterialDrawnMost`, `TheWholeViewReachesWithTheCameraInCoarserSquares`,
    `EachViewColoursTheCellByItsWords`.
- Drawing only, in debug mode only: never in a check's run, never saved or hashed; the game is the same with it off
  and without the mod loader, where the menu is not there.

## The distance

The mods' nature is drawn to the player's draw distance (the grass mod's setting, [grass.md](grass.md#distance)),
measured from the camera along the ground: all of it up to the last fifth of it, fewer, smoothly, none past it. Each
thing keeps its stable pick and is drawn only while the share is over it, growing in across 0.08 of the share, so it
comes and goes at one place and never pops. `graphics::nature_distance` (`src/Graphics/NatureDistance.h`: `Share`,
`DrawnScale`; tests `NatureDistance.*`) and its shader twin `serapeum_library/shaders/nature_distance.sh`. From
2026-12-22 to 2026-12-24 it was "the one distance rule": against the land's texture detail line (800 ahead with a band
of ±85), in screen size for each kind's height, all to 50 ahead and 15% at the band's near edge; with a carpet tint past
the tufts that read as a flat wash, it was replaced by the draw distance (the user's direction: far away the grass is
simply not drawn).

## The ground a point is on

Part of the same rebuild (2026-12-23): one place answers what the ground is at any point (x, z), for the grass and
what comes after it, all from the land's own rules and nothing of its own (`mod_nature::ground`,
`src/ModNatureGround.h`; tests `ModNatureGround.*`):
- **Materials:** the block texture's texel rule (`block_texture::InputsOf` and `TexelMaterials` of each corner's
  country, [the block texture](../world/terrain.md)): a texel's materials are each corner country's pair by the
  coefficient out of 256, the corners by their cone weights out of 255. At a point the four texels around it are
  blended by their distances to the texel centres, as the texture is drawn (texel x at (x + 0.5) x 0.625 m). A sample
  keeps the three heaviest, renormalised, and says how much it left out (`leftOut`): each kept weight is within it of
  its share among all. Where four countries meet up to eight materials mix. Each material's class is the mods' ground
  words for its texture (the Serapeum Library's `land/default_words.lua` by its key), as `MaterialWordsOfLand` resolves
  them. The material read alone may be moved by a smooth field of the world coordinates, at most 2 m (`Warp`).
- **Height** above the drawn sea (level 0): the drawn mesh's triangle under the point, by the land's rule
  (`land_heights::AltitudeInCell` with every corner of altitude 3 or less at the sea, as `GetDrawnHeightAt`).
- **Slope:** the smooth normals the mesh is lit with (`land_normal::SmoothCorner`, the same function the mesh's
  corners take theirs from), weighed across the triangle as they are drawn. No jump at cell edges or diagonals.
- **Shore:** the block texture's coast alpha (`coast::CoastAlphaNibble`, out of 15), blended between texel centres.
  It is the texture before the bake's river beds and prints.

Pure over the land's cells, countries and noise map (`GroundSources`): `GroundOfFile` for a land file, `GroundOfLand`
for the loaded island. Nothing reads it yet. It answers at the original's 256 texels a block. A land drawn with fewer
(over 32 blocks a side) draws coarser texels than it reads.
Two debug readouts show it, neither placing anything: the debug bar's Mods menu's **Ground probe** (off by
default; only with the mod loader, in debug mode) shows the sample under the cursor by it, and
`lndtool ground <land.lnd> --out <file.tsv> --box x0,z0,x1,z1 [--step 1] [--warp 0]` writes a land file's samples
on a grid as tab-separated rows (x, z, on land, three materials and weights, left out, clear, height, slope, shore),
each material's key in the header lines, for measuring offline.

## Habitat and placement

The next two pieces of the rebuild (2026-12-23), pure over the ground and not yet wired into drawing (the grass is
unchanged):
- **Habitat** (`mod_nature::habitat`, `src/ModNatureHabitat.h`; tests `ModNatureHabitat.*`): how well a kind grows at a
  point, h from 0 to 1 = the type term x the altitude factor x the slope range x the shore factor x the patches. The
  type term is the sample's materials' weights times the kind's growth on each, a fixed array by material index from the
  kind's growth per ground word. Only the type term is softened
  (`MaterialSoftening`), because the land's own material edge is a 10 m cell staircase with long straight cuts: warp
  layers applied in turn (each at most its amplitude, capped at 2 m), a fringe blur (the mean over a fixed 19-point
  stencil, `k_FringeStencil`) and a fringe noise that moves only the fringe (4t(1 - t)). Its form is still to be chosen;
  the defaults are one warp of 2 m over 8 m and nothing else. **The water's edge is the shore factor's alone** (the coast
  fade, which follows the drawn water's edge): cells whose corners are at altitude 3 or less are drawn flattened to the
  sea, so a cut on the height would follow the cells. The altitude factor is for bands above the shore (rushes from the
  sea to 6 m, grass from 1 m); a band from the sea has no rise, and it reads the flattened cells as the sea. Open by
  default.
- **Placement** (`mod_nature::placement`, `src/ModNaturePlacement.h`; tests `ModNaturePlacement.*`): one global grid of
  candidates a kind, a square cell per candidate for its density, each jittered in its cell with a pick p, a variant and
  a turn, all hashed from the cell's world place and the kind's seed (`KindSeed`, FNV-1a of its name). A candidate is
  kept where p < h; its size factor comes from h (`SizeFactor`, the edge size to the full one). A block only filters the
  grid by position, so a candidate is the same whichever block or box asks, in any order, with nothing different at a
  block's edge. Nothing knows the camera, the distance or the frame rate.

`lndtool plants <land.lnd> --kind <kind.json> --box x0,z0,x1,z1 --out <file.tsv>` places a kind on a land file block
by block and writes x, z, the size factor, p, h, the variant and the turn, for `tools/checks/veg/edge_metric.py points`
(the kind's JSON keys are in `apps/lndtool/plants/PlantsDump.h`).

## Biomes

What `sdk.world.ground` gives as a place's biome word (`mod_biomes`, `src/ModBiomes.h`), read from the land's own data
only, with no table of lands or spots, so any land, one made with an editor too, is read:
- **The measures** (`mod_biomes::MeasuresOf`), from the colour the land draws at the place (the cell's two materials'
  5 m box averages there, mixed by their shares, no light): how green (a hue from 55 to 180 degrees, of a saturation
  from 0.25), how brown or dry (10 to 50 degrees, not light), how light, how much like sand (30 to 60 degrees, light,
  middling saturation), how dark, and whether near white (value at least 0.7, saturation at most 0.2).
- **The biome** (`mod_biomes::BiomeOf`), the first that fits: water (the cell's water flag); snow (near white and cold:
  an arctic ambient, an altitude from 150, or a climate below 3 degrees); volcanic (below); mountain (grey from altitude
  120, grey or brown from a slope of 35 degrees, or brown from altitude 120 on a slope from 15 degrees, so a high
  plateau's flat dry earth is not one); beach (sand by the sea, on the coast or within 20 m of fresh water) or desert
  (sand elsewhere); forest (dark green, or green with a jungle ambient); meadow (green); and generic ground for every
  other, so no place is without one.
- **Volcanic ground** (`mod_biomes::IsVolcanic`): a colour of value at most 0.35, not green, and of saturation below
  0.25 or a hue to 40 or from 300 degrees (dark ash, rock and red earth). It comes after snow and before mountain: 86%
  of the Demon land's places, 9.8% of the Ultimate skirmish land's, at most 1.1% of Land 1 to 5's.
- **A volcanic land**: one whose cells above the sea, every fourth along x and z, read volcanic more than half the time
  (`mod_nature_land::VolcanicLandOf`, `mod_biomes::IsVolcanicLand`, read once a land) has its generic ground volcanic
  too (`Place::volcanicLand`): the dark brown dirt among the Demon land's ash. Only the Demon land is one.
- **The inputs.** The colour: the land's materials (their textures' 5 m box averages, `LandMaterialInfo::small`) and the
  cell's country entry at its altitude and the land's noise there. The altitude: the cell's. The slope: the land's
  heights half a metre either side of the place. The water and coast: the cell's flags. The ambient type: the cell's
  sound. Fresh water: the waterline's distance at the place (`mod_nature_land::WaterlineAt`), read only where it decides
  (a place of sand by no sea: a beach within 20 m). The climates' temperature: the still air at the place's height plus
  every climate's temperature there (`weather::PeekClimateTemperatureAt`, read without changing the weather), with no
  storm's passing weather in it; a land with no climate (a tool reading a land's file) reads none. The material's type
  plays no part, so a land whose materials are untyped (the skirmish lands: every material type 7967) is read as well
  as a typed one.
- Pure and tested with synthetic places (`test_mod_biomes`).

## Fresh water

The land's maps the mods read (its fresh water, its river beds and their index, where the sea is near, whether it is
a desert or a volcanic land; `mod_nature_land::LandMapsOf`) are made once as every load starts its land (the land
system's start of a land, which a land's load, a saved game's and the testbed go through once their streams are
made), behind the loading screen, from the land's cells and its streams alone, by the land maps service
(`ecs::systems::LandMapsInterface`, `Locator::landMaps`, there only with the mods' scripts). The SDK's ground reads
(`sdk.world.read`) peek at the same maps (`LandMapsInterface::Maps`), in place of their own whole-land pass at a mod's
first read. The service makes
them again only at the mods' turn's start, a sync point where the draw that copies them does not run, if the streams'
token or the river rules moved (never expected: only a load makes the streams; told in the log if it happens); a
read between sync points takes the maps as they are. The service reads each cell's own material, never the snow the
weather lays on it (joint1036), so a game played on and one loaded make the same maps. At 64 by 64 blocks the passes take some 40 to 110 ms of the load (coordination/scale_limits.md).
The service keeps its maps as one shared set that never changes once made (`LandMapsInterface::Shared`), made again
whole at each build of them: its readers hold that set, with no copy of the fresh-water or sea maps (joint1044). A reader holding the last set keeps it as it was while the service makes the next.

**Fresh water bodies.** The lands mark
little of their fresh water: a few cells of the still or running fresh-water ambient types (Land 1: a pond of ten
cells at (2157, 2425); no land has the running-water type at all), and every water cell lies at the sea's level. Their
rivers are valleys whose floor is land at the sea's level (altitude 3 or less), flattened to the water's level and
faded into the sea behind by the coast alpha, joined to the sea at their ends: on "3- The Indian God" the outer sea and
its channels are one body of 10322 cells, 7941 of them water (survey: `scratch/SDK_Genius/survey/indian.py`, its
picture `indian_water.png`). So the fresh water is read from the land's cells (`mod_water::FreshWaterOf`, pure; the
land's map `mod_nature_land::FreshWaterMapOf`, made once a land): the low cells (water or at the sea's level) nearer, in
steps through low cells joined by their sides, to a cell of the fresh-water ambient types than to the sea (a low cell
beside one off the land or the map's edge; as near to both, the sea's), and those of a body reaching neither (one fill,
first in first out, once a land, as many steps as cells; a marked cell above the water is no water); the low cells of a river, those with higher land within
5 cells (`mod_water::Rules::width`) on both sides along an axis or a diagonal, joined eight ways into a run at least 40
cells long and that many times as long as wide (the engine's: 5, 40, 10), so a short neck or
a wide strait between bays stays the sea's; and the cells of the river beds. With these, both of the
Indian land's rivers (172 and 129 cells long, about 3 wide) and Land 5's long one are fresh, Land 3's two narrow
straits by its coast stay salt, and Land 1, Land 2 and the Egyptian land have no river. The beaches by a lake and
`serapeum_library.land`'s reads take this map's drawn shore (below).

**The waterline.** The mods read the water by a place's distance from the waterline (`mod_nature_land::WaterlineAt`:
the beaches by a lake, `mod_biomes::k_ShoreDistance`, and the SDK's ground reads' `fresh_water`): the nearer of the
drawn shore's and a river bed's (below). The drawn shore is the waterline where the land is seen to leave the water:
`mod_nature_land::ShoreIndexOf`, once a land with the land's maps: a corner
is the water's where the land's mesh draws it no higher than `k_SeaLevelFoot` (0 at altitude 3 or less, as the mesh
flattens it: `DrawnCornerHeight`), a fresh-water corner where its cell is fresh too; on each edge of a square from a
fresh-water corner to a dry one the shore crosses where the edge's height is `k_SeaLevelFoot`, and the square's
crossings are joined as marching squares joins them (four: each dry corner cut off when the corners' mean is the
water's, else each water corner). The pieces are kept by the squares they cross, with one mark a block of 16 by 16
cells, so a place's distance (`DistanceToShore`) reads only the squares within the reach and skips a block with none:
a few lookups a plant, none in a dry block, the index made in one pass over the squares. A round lake's shore is the
same on every side and within the grid's own bound of the circle (`test_mod_nature_land`: 1.68 m for a 40 m lake on 10 m
cells, worked out from the cell and the radius).

**A river bed's own edge.** A stream's cells are fresh water by its bed (`mod_water::MarkRiverBeds`), but a bed covers only part of a
cell, so a waterline at the cells' edge would lie up to a cell back from the water. The river beds are read apart: a
place by a bed takes its distance to the bed's own triangles (`mod_nature_land::RiverBedIndexOf`, `DistanceToRiverBed`: the triangles by the 10 m cells they touch, read in
the place's cell and its eight neighbours).

**The water's edge, not the bed's.** The bed's triangles are river2's footprint, the dark strip the land draws, wider than the water; the water
is the channel, river's footprint (the stream segments with `StreamFootprint::channel`). The waterline is the
channel's edge (`land_prints::RiverChannelTriangles` into `RiverBedIndexOf`).

**The prints' pictures, not their quads.** A
stream segment's bed (river2) and channel (river) prints are pictures, ARGB 4444, 32 texels across the strip and 64 along
it, each printed through the same quad, 31.8 m along by 10.6 m across. The bed shows only where river2's alpha is
not 0, texels 12 to 23 across (about 4 m), and the water only where river lowers the land's alpha, below 15, over texels
12 to 19 (about 2.6 m). The waterline reads the water's picture, not its quad
(`land_footprints::PictureRuns`: each picture row's runs of kept texels, a quad each, mapped as the print's first
triangle maps its texels; `land_prints` RiverPart::Bed and RiverPart::Water). The fresh-water map still marks the
cells under the whole quads. Tested with a synthetic picture, and on the game's two meshes (it skips without the
data).

**The rivers the script makes.** The land scripts' streams (`CREATE_STREAM`, `CREATE_STREAM_POINT`: Land 1 11 streams of
187 points, Land 3 2 of 18, Land 4 23 of 388, Land 5 19 of 422, the training land 1 of 37; no skirmish land) are drawn
as river beds along their segments (`data\river2.l3d`'s footprint, the width the land draws them with, and its
channel's alpha letting the sea through). The cells under the beds are fresh water
(`land_prints::RiverBedTriangles`, `mod_water::MarkRiverBeds`), so the waterline follows their banks; the fresh-water
maps are made again as the beds change (`land_prints::RiverBedsToken`). On Land 1 stream 1 runs 492 m through a
meadow about (1884, 3053).

## The rules as plain reads

What the mods read of the land is given as plain reads (`mod_nature_land::LandReads`: a
cell's ground as the game reads it, its land data, its altitude, the land's height at a place, its countries and
materials), so the game, from its island, and a tool, from a land's file with no renderer, read the same land. A material's small boxes are `mod_ground::MaterialInfoOf`, as the land builds them, and the colour drawn at a place
`mod_ground::DrawnColourAt`, which `serapeum_library.land`'s reads share.

**The land's height the grass stands on.** The grass's feet and the hand's bending read the land as its mesh is drawn
(`GetDrawnHeightAt`: every corner at the sea's level or below at 0), so they stand on the drawn land up to the drawn
water. The game itself keeps `GetHeightAt`, as the original does: the villagers, the objects, the SDK's reads and the
things a mod makes or attaches stand where the game puts them. The land's maps (fresh water, the sea near) keep it too.

## The pictures' texture arrays

The grass's pictures go into one texture array (`mod_grass::k_ArrayName`), laid out and packed by
`graphics::plant_layers` (`src/Graphics/PlantLayout.h`, pure and tested):
- **The layout** (`LayoutOf`): the grass lays every picture in one array at the widest picture's width; its height is
  its tallest picture rounded up to a multiple of 4, and its pictures are its layers, each on the layer's bottom edge at
  its own shape.
- **The mips** (`CoverageChain`): each level keeps the picture's share of see-through texels, so a tuft does not thin
  or thicken as it goes far.
- **Made as the pictures are imported:** the sizes are read from the files' headers alone (`ModLoader_ImageSize`), the
  array made empty in the texture cache, then each picture decoded, packed and sent before the next, so the most
  texels held at once are one picture's. Not compressed: the user's pictures are 32-bit.

## The test land

A small landscape made in code for the plant rules' tests (`apps/lndtool/testland/PlantTestLand.h`,
`lnd::plant_testland`), never read from the game's data: `lndtool testland -o <file>.lnd` writes it, and
`test/test_plant_testland.cpp` pins it. Nine strips side by side along x, each two blocks (32 cells) wide and three
long, so a cell's neighbours three across and the soft edges stay inside its strip; each its own ambient sound:

| # | Strip | Ground (terrain type) | Altitude | Sound |
|---|---|---|---|---|
| 0 | meadow | light yellow-green grass (18) | 30 | countryside |
| 1 | untyped meadow | the same picture, untyped (7967, as the editor-made skirmish lands) | 30 | countryside |
| 2 | jungle | dark green jungle floor (42) | 30 | jungle |
| 3 | slope | brown earth (5) rising 12 units a cell (about 39 degrees) over 16 cells, to grey speckled rock (15) from 150 | 40 to 232 | countryside |
| 4 | snow | white snow (27); its third block snowy tops (30) | 200 | arctic |
| 5 | sand | sand (7) round a fresh-water lake in its first block (water at 0, still water's sound on the lake and its shore 2 cells out); its last two blocks far from water | 25 | still water, countryside, desert |
| 6 | coast | sand (7): the sea at 0 in its first half block, a beach rising from 2 to 16 with the coast line on its first row | 0, 2 to 16, 20 | sea, coastal, countryside |
| 7 | figure | the pale figure over green grass (18), whole; its third block half blended over the meadow (128 of 256) | 30 | countryside |
| 8 | generic | a grey-brown no rule fits, untyped (7967) | 30 | countryside |

Its pictures are drawn in code too (no game texture): each a base colour with a one-step grain. Three test the
pale-figure rule of the ground colour (a texel of saturation under 0.3 and value over the picture's median plus 0.25
is pale; a figure has 10% pale texels and 4% of its aligned 8 x 8 squares with 48 pale): the figure, a stick figure of
solid bars at least 20 texels wide (14.4% pale, 10.7% squares); the snowy tops, pale streaks one row in ten (8.9%, no
square); and the speckled rock, a lone pale texel in 49 (2.1%, no square). Only the figure is one.
