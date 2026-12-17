# Plants: the Serapeum Library's nature and the plant mods

**Status: design (user, 2026-12-10); the ground at a point (sdk-ground), the plant kinds, their sprites and the
placement (sdk-plants, its first car) and the sprites' pass (its second) are in; and the meshes' (its third) are in.** A decoration layer of plants, sprites and small meshes around the
camera. The original has none (its land is drawn with its ground textures only, [the API](api.md#b-vegetation-and-grass)).
It is built in the D21 pattern: an engine capability reached through the Serapeum Library we maintain, **`serapeum_library`** (its
module `serapeum_library.kinds` and its nature settings), and content mods on it, being made anew one by one (the
user's, 2026-12-17: none is in the tree yet). History only: the examples below name the content mods of before
(`natural_plants`, `plants_3d` and `beach_decor`, then `plants`), all taken out; the engine's behaviour they show is
the same.

## Summary

- **The ground at a point**: the cell's terrain material, the one the game itself reads (the forest miracle's tree
  kinds and the Help key's ground line, `ecs::terrain_material::AtCell`): one of `info.dat`'s 43 terrain materials,
  27 (snow) under deep snow. With it, the cell's own flags: water, coast line, and its ambient type. This also unblocks
  the `habitat` trait (sdk-habitat).
- **A drawing-only pass**: many billboard sprites and small meshes, instanced, in the cells around the camera, placed
  by a hash of the cell's coordinates and the kind (local: no draw from the game's random stream), never saved, never
  hashed, and not run when no mod declares a plant kind. The game is the same without mods.
- **Settings**: the Serapeum Library's nature settings, each player's own ([the table below](#the-serapeum-librarys-nature-settings)).
- **Later steps, not in the first cars**: animated sprites (the user's GIFs: stb_image reads a GIF's frames, but the
  pass shows one picture per kind for now); the sway with the hand and the wind came later (below).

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

**sdk-ground-overlay (user, 2026-12-13).** A debugging aid of the plant mods, to see why a place grows the plants it
does: with the mod loader, in debug mode, the debug bar's Mods menu has two switches, off by default, "Ground types"
and "Their names" (`EngineConfig::showModGround`, `showModGroundNames`; `Debug/ModGroundOverlay.cpp`).

- **Ground types** lays each land cell within 6 cells (60 m) of the camera's focus in its ground's family colour, half
  seen through: the ground the plants read, the game's own reading of the cell (`terrain_material::AtCell`, the one
  `mod_plants::PlantsOf` is given), by its family (`mod_ground::FamilyOf`): meadow (grass, wet grass) green, dry grass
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
  - Test: `LandWordsView.TheViewsWordForACellIsTheOneTheGrassGrowsMostBy`, over random cells.
- Drawing only, in debug mode only: never in a check's run, never saved or hashed; the game is the same with it off
  and without the mod loader, where the menu is not there.

## A plant kind

In the data stage, the plant mod defines it itself (the kind's files are its own, so the definition is made in its
own state):

```lua
sdk.define.plant("grass_1", {
  texture = "assets/grass_1",           -- a sprite of the mod's (PNG), or
  mesh = "assets/fern",                 -- a small model of the mod's (.glb), drawn instead
  ground = { "grass", "wet_grass" },    -- the grounds it grows on
  near = { "coast" },                   -- optional: only cells with these flags or ambient types
  density = 40,                         -- plants a cell at the full density setting (a cell is 10 m across; a fraction allowed)
  size = { 600, 1200 },                 -- its height in thousandths of a metre, from and to
})
```

The definition is checked like any data entry: an unknown key or a bad number is an error in the data stage, and the
game leaves out a kind with an unknown ground or a missing texture or mesh, with one log line. Its keys are
`texture` or `mesh` (one of them, each `assets/<name>` without the extension), `ground`, `near`, `density`, `size`,
`lay`, `tint`, `shape`, `max_slope`, `on_ground_colour`, `saturation`, `group`, `near_fresh_water`, `land`, `biomes`
and `biome_mode` (below). The engine reads the plant kinds from `sdk.define.plant` (`ModLoader_EachPlant`), and a
kind's id is `<mod>:<name>`. A plant mod rarely writes these by hand: `serapeum_library.kinds` makes them from its files' names
([plants by their file names](#plants-by-their-file-names)).

## The pipeline, a frame

What the engine does each drawn frame with the mods' plants, in order (each step's detail is in [the pass](#the-pass)):

1. **The time and the wind.** The real time since the last drawn frame (at most a quarter of a second) and the game's
   wind at the camera, read without changing the weather and eased over 2 s (sdk-plants-wind).
2. **The kept cells.** (sdk-plants-buffers; user, 2026-12-14: "I raise the density, they appear, then keep
   disappearing until it's always the same".) A cell's sprites' rows are kept on the CPU and its static buffer made
   from them only while it is within reach, at most 16 a frame (since the shared buffers' ranges, which take no bgfx
   buffer of their own, a kept cell keeps its range beyond the reach too until it is dropped, at most 64 written a
   frame, and a cell changed in place is written again in its own range); bgfx gives a few thousand static vertex buffers for the
   whole game, the land's and the models' among them, and a cell whose buffer it could not give drew nothing, never
   asked again: with the cells kept beyond the reach holding theirs and a density change making every cell again, the
   plants drawn fell back to what the buffers left. Now a cell beyond the reach lets its buffer go, one bgfx cannot
   give is asked for again on a later frame, and meanwhile its rows are sent each frame; the frame stats' "plants'
   buffers" line gives bgfx's count and the cells sent without one. joint947 found bgfx's 4096 static buffers all
   taken from the first frame, so the cells now share a few large dynamic buffers instead (sdk-plants-arena,
   `mod_plants_pass::RowArena`: chunks of 65536 row sets, 4 MB each, a cell's rows a range of one, the first that fits,
   given back as it goes), the plants holding no static buffer at all. The cells made are kept (`PlantCache`) as the
   camera moves on, so a tile is made once (the user's tiled rule): beyond 1.5 times the drawing distance
   (`k_KeptReach`, `InKept`) a cell gives its range of the shared buffers back and keeps only its plants, its rows made
   again from them as it comes back; only past 2048 cells kept (`k_MostKeptCells`) are those beyond that reach let go,
   the farthest first. Those beyond the
   distance are neither drawn nor counted in the budget (`InReach`), and the frame stats' cells kept include them. At
   most 16 new ones are made a frame, in 2 ms of it: a cell's making whose time runs out goes on over the next frames,
   its plants placed in the same order, kept only once whole (`UpdateInParts`). They are made nearest first, each its plants placed by hash, on the land's height, its slope and ground rules, sorted by
   kind and pick; all of them are made again for a new land, other kinds or
   another density. A cell's plants depend on the land and the kinds only, never on the objects over it.
   **A busy land** (thousands of villagers building, felling and printing): no villager or animal costs the plants
   anything a frame (only the hand bends them). The footprints' changes cost by what changed: the land keeps the blocks
   it marks for the plants (`LandIsland::TakeMarkedBlocks`), so a poll looks at those alone; the land's prints and
   its streams' cuts are kept between reads (`land_prints::PrintSources`, the streams cut again only as they change);
   a change's box gives its shares again to its own kept cells only, found by their columns (`ChangeCellsIn`); and
   the boxes are queued and given in 2 ms a frame (`DrainInTime`), so a burst spreads over frames.
3. **The hand's bend.** The plants near the hand bend and spring back on the CPU (`PlantCache::Bend`); a cell with a
   plant still bent is marked so.
4. **The footprints, a plant's own.** Each plant's distance to the nearest footprint (buildings, fields, the land's
   prints; the banks' for a sprite kind by fresh water) as a share of the margin, reckoned as its cell is made from
   the triangles within the margin of that cell only (`TrianglesNear`, `FootprintDistanceShare`), and kept in its own
   instance row with its share before and when it changed (`PlacedPlant::print`; the sprites' fourth row's yzw, the
   meshes' first three columns' w). Each block's triangles are read once, again only when the land marks the block
   changed, and then only the kept cells within the margin of its triangles, before or after, get their plants'
   shares again (`PlantCache::ChangeCellsIn`), faded from what they showed over a second (`PrintChanged`,
   `PrintShareNow`); another margin gives every kept cell's plants theirs again (sdk-plants-footprint-margin). Nothing
   about the camera: a moving camera's footprints cost only its new cells'. The shares match the field about the camera
   they replaced within its 255th (a test keeps that field's code as the reference). The ground critters keep off the
   same footprints (critters.md).
5. **The cells' buffers.** A new cell's sprites' rows go into a static GPU buffer of its own, once; its plants are
   summed for the budget and bounded by a sphere (sdk-plants-static-rows, sdk-plants-cull).
   The mesh kinds' rows are gathered from the cells seen into a buffer kept for each kind and view, written again
   only when what it takes changed (the cells seen, their making and how many of each range they draw), so a still
   camera copies none.
   Ready before the first frame: at every land load, a camera load step (docs/wiki/sdk/api.md#load-steps) makes
   the plants ready for the placed camera behind the loading screen (`RendererInterface::PrepareModPlants`): the
   kinds' pictures and meshes, the land's maps and every cell within reach, 50 ms a call, nothing drawn; the first
   frame shows them whole.
   Patches, round (user, 2026-12-16: patches showed as squares; the noise leads the density): a kind's share of a
   place is blended from its cell's and its neighbours' shares at their middles (`BlendedShare`), read at the place
   moved by a slow noise (`PatchPlace`), and faded to nothing towards a ground it does not grow on (`BorderShare`);
   then a three-octave noise of the world's place (`PatchNoise`, patches about 16 m wide, wider for denser kinds,
   `PatchMetres`) leads how much grows there (`PatchDensity`: gaps and hearts, the same plants over the land in all),
   and each plant is sized by what it is kept by (`PatchSize`: a patch's edge's plants smaller).
6. **The budget.** What would be drawn is reckoned from the cells' sums and the distance to each, and the share that
   keeps it within the budget found (`BudgetShare`).
7. **The view.** A cell whose sphere the camera's view does not reach is left out; of the others, only the plants the
   distance's share at the sphere's nearest point keeps, a prefix of each kind's sorted rows, are sent.
8. **The draws.** A sprite kind is one instanced draw for each seen cell that has it, of its static rows, plus one of
   the bent cells' rows sent this frame; the vertex shader thins each plant by its own distance, the budget and the
   footprints, sways it in the wind and draws a thinned one as nothing. A mesh kind is one instanced draw of its rows,
   copied this frame from the seen cells' kept mesh rows (the prefix of each range); its vertex shader thins, sways,
   bends and keeps them off the footprints the same way (`vs_plant_mesh.sc`).

Per frame, the CPU walks only the cells (their sums and spheres), the bent cells' plants and the meshes' plants; the
sprites already kept are not walked or sent again. `--frame-stats` and the debug bar's Mods menu tell the cells, the
plants drawn, the draws and the bytes sent (sdk-plants-stats).

### the Serapeum Library's nature settings

All each player's own (`affects` look, in no hash), declared by the Serapeum Library's `settings.lua`, kept in
`<profile>/mods_config/serapeum_library.txt` and changed in its page of the Mods tab. The engine reads them from the Serapeum Library only
(`ModScriptsInterface::k_LibraryMod`, `serapeum_library`) for every plant and critter mod: another mod's settings of the same
names are its own:

| Setting | Unit | Range | Default | What it does |
|---|---|---|---|---|
| `distance` | metres | 20 to 200 | 60 | how far from the camera the plants and the critters are drawn |
| `amount` | percent | 0 to 100 | 100 | the share of each kind's plants a cell grows |
| `wind` | percent | 0 to 200 | 100 | how strongly the game's wind sways them (0: none) |
| `hand_bend` | percent | 0 to 200 | 100 | how strongly the hand bends them, within 3 m of it (0: none) |
| `keep_fps` | frames a second | 0 to 240 | 60 | the frame rate kept: fewer plants are drawn, evenly, while the frames are slower, and never more than 100 thousand a frame (each plane of a crossed sprite one); 0 keeps none, with no budget |

The rest are the engine's own numbers (STEP 3, the user's of 2026-12-17: the 11 settings became these 5, with no
compatibility for the old names): the hand's reach, 3 m (`k_PlantsBendRadius`); the footprint margin, 4 m
(`k_PlantsFootprintMargin`); and what a river is, 5 cells wide at most, 40 long at least and 10 times as long as wide
(`mod_water::Rules`).

A content mod's group settings (`<group>_density`, `_size`, `_max_slope`, `_tint`, `_saturation`, `_shape`) are its
own ([settings by group](#the-pass)).

## Biomes

**Status: in (sdk-plants-biomes; user, 2026-12-13: smart enough for every land, one made with an editor too).** A plant
kind may grow by the biome at each plant's foot, read from the land's own data only, with no table of lands or spots:

- **The measures** (`mod_biomes::MeasuresOf`), from the colour the land draws at the foot (the cell's two materials'
  5 m box averages there, mixed by their shares, no light): how green (a hue from 55 to 180 degrees, of a saturation
  from 0.25), how brown or dry (10 to 50 degrees, not light), how light, how much like sand (30 to 60 degrees, light,
  middling saturation), how dark, and whether near white (value at least 0.7, saturation at most 0.2).
- **The biome** (`mod_biomes::BiomeOf`), the first that fits: water (the cell's water flag); snow (near white and
  cold: an arctic ambient, an altitude from 150, or a climate below 3 degrees); volcanic (below); mountain (grey from altitude 120, grey
  or brown from a slope of 35 degrees, or brown from altitude 120 on a slope from 15 degrees, so a high plateau's flat
  dry earth is not one: sdk-plants-mountain-slope, the Indian skirmish land 56% mountain before, 13366 of its cells flat
  above 120, 23% after); beach (sand by the sea, on the coast or within 20 m of fresh water) or desert (sand
  elsewhere); forest (dark green, or green with a jungle ambient); meadow (green); and generic ground for every other,
  so no place is without one.
- **Volcanic ground (sdk-plants-volcanic; user, 2026-12-14: the Demon land is volcanic, bare or a few dry bushes).**
  `mod_biomes::IsVolcanic`: a colour of value at most 0.35, not green, and of saturation below 0.25 or a hue to 40 or
  from 300 degrees (dark ash, rock and red earth). It comes after snow and before mountain. Of the lands' places it is
  86% of the Demon land's, 9.8% of the Ultimate skirmish land's, and at most 1.1% of Land 1 to 5's (each land's cells
  read in their drawn colour; the Demon land was 78% generic before). It is bare: a kind of any biome (no `biomes`)
  grows on none of it, only one that names `"volcanic"`. In the former `natural_plants` those are `volcanic_bush_1..3`, dry
  bushes of 0.5 to 1.2 m, two a cell each (one of 0.3 to 0.7 m until joint971's shot: too small and few to see from
  a camera's height), and the kinds' biome sets name it too.
- **A volcanic land (sdk-plants-volcanic-land; user, 2026-12-15: the Demon land's ground all volcanic, no plants or a
  few dry bushes).** A land whose cells above the sea, every fourth along x and z, read volcanic more than half the time
  (`mod_plants::VolcanicLandOf`, `mod_biomes::IsVolcanicLand`, read once a land by the plants' pass and by
  `sdk.world.ground`) has its generic ground volcanic too (`Place::volcanicLand`): the dark brown dirt among the Demon
  land's ash (hue about 46 degrees, value about 0.35), where `grass_generic_*` grew. Only the Demon land is one (86%);
  every other land is read as before (the Ultimate skirmish land 9.8%).
- **A kind's rule:** `biomes = { "meadow", "forest" }` keeps a plant only where its foot's biome is one of them;
  with `biome_mode = "multiply"` (the default) its grounds still decide the cells it grows in, with `"replace"` the
  biomes alone do (its grounds may be left out). The material's type plays no part in the biome, so a land whose
  materials are untyped (the skirmish lands, made with an editor: every material type 7967) is read as well as a
  typed one. Those lands carry 7967 in the original too: its cell's ground (`LH3DIsland::GetTerrainMaterial`, bw1-decomp)
  is the raw first word of the material record its country gives, copied as the land loads, with no fallback from a
  texture name or the country; our loader reads the same word, so a kind filtered by its grounds grows on none of them,
  in the original's terms as in ours.
- **The inputs' sources.** The colour: the land's materials (their textures' 5 m box averages, `LandMaterialInfo::small`)
  and the cell's country entry at its altitude and the land's noise there (two materials and a coefficient; Land 4's
  noise is 17 to 34, so at the bare altitude a scrub cell read as sand). The altitude: the cell's. The slope:
  the land's heights half a metre either side of the foot. The water and coast: the cell's flags. The ambient type:
  the cell's sound. Fresh water: the cells' ambient types about it (`mod_ground::FreshWaterAround`). The climate's
  temperature (sdk-plants-climate): the climates' temperature at the plant's foot as the cell is made
  (`weather::PeekClimateTemperatureAt`, read without changing the weather): the still air at the foot's height (above
  50 m it drops, by 11 above 200 m) plus every climate's temperature there, as the game's own temperature adds them,
  with no storm's passing weather in it, so a storm going by does not turn a cell's plants to snow's. On Land 1 the
  lowlands read 20 degrees and the cold climate by the mountain -15, so its near-white ground there is snow at any
  altitude. A land with no climate (a tool reading a land's file) reads none, and only the arctic sound and the altitude
  make snow. A cell keeps the plants it was made with until it is made again (it went out of reach, or a setting
  changed), so a climate warming in play changes the cells made after. Nothing in a land stores fertility, so
  the colour's greenness and darkness stand for it. A cell holds, by the user's editor's model (format notes only:
  `user_tools/BWLandEditor-main`, `LandEditor/src/it/ld/bw/lnd/model/LH3DLandCell.java`; nothing taken from it), its
  colour and luminosity, its altitude, its country and its water, coast, full-water and split bits, and its sound;
  its generator's humidity and temperature (`RandomLandscapeGenerator.java`) are its own noise, not kept in the land.
- **In the former `natural_plants`:** the grass and tall grass grow by `meadow` and `forest` alone (`replace`), and
  `grass_generic_1..3` sparse and low on generic ground; on the desert biome (sand far from water), as a savanna
  (sdk-plants-desert; user, 2026-12-14: both), `desert_bush_1..3` (dry bushes, crossed, 1 a cell) and
  `desert_grass_1..3` (dry grass in the sand's colour, 4 a cell), each group its own settings; the `*_green` kinds are gone, the biomes covering them.
- Pure and tested with synthetic places (`test_mod_biomes`), each of the user's cases one.

## Growing by the land's words

A kind with words (2026-12-17) grows by its land's material words alone. These are the biome and ground words of
`sdk.define.ground_words`: the Serapeum Library's defaults, a mod's own, or a renamed texture's.
- **Which cells:** each cell's two painted materials (the bake's choice per corner) count by their shares
  (`mod_plants::WordShareOf`, `GrowsOnWords`). A word set of none takes any word, and a material with no word grows
  none. The kind's grounds and biomes by colour are left aside.
- **The kind's own patches:** a size and a share of the ground they cover (`Kind::patchMetres`, `patchMean`;
  `PatchDensity`'s gap moves with the mean, 0.32 at the library's 0.5 as before).
- **A soft slope:** all plants up to `slopeFull`, then fewer evenly to none at `maxSlope`, each kept by a hash of its
  place (`KeptOnSlope`).
- **Where the words come from:** the plants pass takes the land's resolved words again only when their revision
  changes (`MaterialWordsRevision`), and a change makes the cells again.
- **The keys:** `sdk.define.plant(name, { ..., words = { biomes = { "meadow", ... }, grounds = { "grass", ... } },
  patch = { metres = 14, mean = 0.5 }, slope = { full = 24, none = 31 } })`. The words are the SDK's own lists
  (`sdk.world.words()`). A plant with words needs no `ground`. Patches are 1 to 200 m with a mean of 0.05 to 0.95,
  and the slope's `full` is at most its `none`. A wrong word, key or number is refused, saying which.
- **How they reach the game:** apart from the plant's other keys, through `ModLoader_EachPlantWords` (a
  `ModSdkPlantWords`: word bits, thousandths), read by `src/ModLoader/PlantWords.cpp` and set on the kind by
  `mod_plants::ApplyWords`.

## The grass mod (examples/mods/grass)

The first plants mod made new on the Serapeum Library (2026-12-17): grass alone, by the land's words.
- **Its kinds** (`scripts/kinds.lua`), at Normal:
  - grass: 60 a cell, 0.6–1.4 m, on Meadow, Forest and Jungle grass;
  - tall grass: 15, 0.9–1.7 m, Meadow and Jungle, smaller patches;
  - dry grass: 40, 0.4–1.0 m, on Savanna grass and soil, saturation 80%;
  - wet grass: 30, 0.5–1.1 m, on any grass within 8 m of fresh water, never the desert's.

  They thin from 24° to none at 31° (tall grass 18° to 24°). None grows in the desert.
- **Its pictures** are `assets/<Biome><Ground>_<kind>_<more>_<N>P.png`. The words are optional and say where that
  picture grows in place of its kind's own. A kind's pictures share its numbers, so more pictures mix rather than add.
  The library's `serapeum_library.kinds.grass` reads them; a name that breaks the rule is left out with one log line.
- **Its settings:**
  - **Grass**, the group's `grass_amount`: off, sparse, normal or lush, as 0, 50, 100 or 160% of its plants
    (`mod_plants::AmountPercent`).
  - Each picture's **Shown**, and its **Amount**: a list field `amount` of few, normal or many, 50, 100 or 160%
    read by the word chosen, whatever order the values are listed in (`ChosenAmountPercent`).

  The distance and the frame rate are the library's own.
- **Drawing:** the plants pass, unchanged. It is instanced, each cell's plants made once (behind the loading screen,
  then as cells come near) and made again only where a print or a building changes them, and thinned by distance and
  by the frame-rate share. It costs O(cells in reach).

## The plants mod (examples/mods/plants)

The plants after the grass, made new on the Serapeum Library (2026-12-17). The library's
`serapeum_library.kinds.listed` makes a kind of each file by its kinds table (`scripts/kinds.lua`), reading all of `assets/` or only
the folders its spec names (`folders`); two files naming one kind give it once, the later refused with one line. The page
has one Plants preset (`all_amount`), each group shown or not, and each file's own amount.
- **Flat flowers:** 3 a cell on meadow and forest grass. The group is off by default; the 3D flowers take their
  place.
- **Bushes:** 2 a cell on meadow, forest and savanna grass and soil.
- **Desert** (the user, 2026-12-16: only dry bushes, the dunes' plants and cacti):
  - dry bushes: 3 a cell, desert and savanna;
  - cacti: 2 a cell on desert sand, soil and rock, in clumps (patches of 10 m, a share of 0.35);
  - dune plants: 4 a cell on beach and desert sand, on the coastal ground.
- **Water's edge** (the desert's too):
  - rushes (reeds): 16 a cell within 3 m of fresh water, on any bank's ground, of any biome;
  - water plants: 2 a cell lying on the game's own wet grounds within 1 m of it.

  They are mixed by patches of their own.
- **Beach**, every thing lying on the ground:
  - shells, starfish, stones and footprint (the kinds' words those of the user's own files) on the beach's sand
    and rock by the sea;
  - algae on the wet sand and in the shallows;
  - coral in the shallows alone.

  30% of the group is kept in the shallows (the group's hidden `beach_shallows`, which `listed`'s `shallows` field
  sets).
- **3D plants** (models, `.glb`):
  - flowers: 1 a cell on meadow and forest grass. They are the butterflies' perches: the critters' pass takes the feet
    of every mesh kind named for a flower that the plants drew, its own read of the placed 3D flowers.
  - clover: 2 a cell on meadow grass;
  - ferns: 3 a cell on forest and jungle grass and soil;
  - the jungle's tropical plants and flowers.

  A picture's kind and a model's are apart: a flat flower and a 3D flower are two kinds.

## Fresh water

**(sdk-plants-fresh-water-bodies; user, 2026-12-14: rushes by lakes and rivers, never in salt water.)** The lands mark
little of their fresh water: a few cells of the still or running fresh-water ambient types (Land 1: a pond of ten
cells at (2157, 2425); no land has the running-water type at all), and every water cell lies at the sea's level. Their
rivers are valleys whose floor is land at the sea's level (altitude 3 or less), flattened to the water's level and
faded into the sea behind by the coast alpha, joined to the sea at their ends: on "3- The Indian God" the outer sea and
its channels are one body of 10322 cells, 7941 of them water (survey: `scratch/SDK_Genius/survey/indian.py`, its
picture `indian_water.png`). So the fresh water is read from the land's cells (`mod_water::FreshWaterOf`, pure; the
land's map `mod_plants::FreshWaterMapOf`, made once a land): the low cells (water or at the sea's level) of a body
touching no cell off the land nor the map's edge; the low cells of a river, those with higher land within
5 cells (`mod_water::Rules::width`) on both sides along an axis or a diagonal, joined eight ways into a run at least 40
cells long and that many times as long as wide (the engine's: 5, 40, 10), so a short neck or
a wide strait between bays stays the sea's; and the cells of the fresh-water ambient types. With these, both of the
Indian land's rivers (172 and 129 cells long, about 3 wide) and Land 5's long one are fresh, Land 3's two narrow
straits by its coast stay salt, and Land 1, Land 2 and the Egyptian land have no river. The plants' fresh-water
distance (`near_fresh_water`, `mod_ground::FreshWaterNear`) and `serapeum_library.land`'s reads take this map; the former `natural_plants`'
shore reeds grow on any ground along it (biome replace), in a band (below).

**The reeds' band (sdk-plants-waterline; user, 2026-12-14: the rushes read as thin specks over 20 m, not a line of
reeds).** A kind of `near_fresh_water` keeps its plants by their own distance from the waterline, the edge of the
nearest fresh-water cell (`mod_plants::WaterlineDistance`: 0 in a fresh-water cell, else to a fresh neighbour's edge
or corner): all of them within half its reach, then fewer evenly to none at the reach (`mod_plants::WaterlineShare`,
`k_WaterlineFull`); a cell grows the kind where its nearest edge along its row or column is within the reach (its
centre's distance less a cell). The former `natural_plants`' `rushes_1..3_shore` are now its `reeds` group: 1 to 1.8 m, two
planes crossed, 16 a cell each, within 8 m (all of them within 4 m), so a cell at the water's edge carries about 30.

**A river bed's own edge (sdk-plants-bed-waterline; 2026-12-14: stream 1's rushes still over the whole bank
slope).** A stream's cells are fresh water by its bed (`mod_water::MarkRiverBeds`), but a bed covers only part of a
cell, so a waterline at the cells' edge put reeds up to a cell back from the water, all the way up a steep bank. The
river beds' cells are now read apart (`Ground::riverBed`, `mod_plants::RiverBedMapOf`, `LandReads::riverBed`): the
waterline of the cells' own fresh water leaves them out, and a plant by a bed takes its distance to the bed's own
triangles (`mod_plants::RiverBedIndexOf`, `DistanceToRiverBed`: the triangles by the 10 m cells they touch, read in
the plant's cell and its eight neighbours). The band is then 4 m of reeds from the bed's edge, fewer to 8 m.

**The water's edge, not the bed's (sdk-plants-channel-waterline; 2026-12-14: the reeds stood in a band partway down
the bank).** The bed's triangles are river2's footprint, the dark strip the land draws, wider than the water; the water
is the channel, river's footprint (the stream segments with `StreamFootprint::channel`). The waterline is now the
channel's edge (`land_prints::RiverChannelTriangles` into `RiverBedIndexOf`), and the kinds by fresh water keep off
the banks' footprints instead of the plants' (`land_prints::PrintsAndBanksOver`, its banks: every footprint but the river beds, with
the channels in their place; a sprite kind by fresh water's own share is reckoned of them, `PlacedPlant::print`),
so the reeds stand on the bed's strip beside the water and never in it, while every other kind keeps off the
whole bed as before.

**The prints' pictures, not their quads (sdk-plants-print-pictures; 2026-12-14: the channel car moved nothing).** A
stream segment's bed (river2) and channel (river) prints are pictures, ARGB 4444, 32 texels across the strip and 64 along
it, each printed through the same quad, 31.8 m along by 10.6 m across. The bed shows only where river2's alpha is
not 0, texels 12 to 23 across (about 4 m), and the water only where river lowers the land's alpha, below 15, over texels
12 to 19 (about 2.6 m). The quads kept the plants off about 4 m of bank either side of the water, and the channel's
quad was the bed's. Now the plants keep off the bed's picture and the reeds measure from and keep off the water's
(`land_footprints::PictureRuns`: each picture row's runs of kept texels, a quad each, mapped as the print's first
triangle maps its texels; `land_prints` RiverPart::Bed and RiverPart::Water). The fresh-water map still marks the
cells under the whole quads. Tested with a synthetic picture, and on the game's two meshes (it skips without the
data).

**The rivers the script makes (sdk-plants-river-beds; user, 2026-12-14: a stream through a meadow, grass on its
bed, no rushes by it).** The land scripts' streams (`CREATE_STREAM`, `CREATE_STREAM_POINT`: Land 1 11 streams of
187 points, Land 3 2 of 18, Land 4 23 of 388, Land 5 19 of 422, the training land 1 of 37; no skirmish land) are drawn
as river beds along their segments (`data\river2.l3d`'s footprint, the width the land draws them with, and its
channel's alpha letting the sea through). The beds now keep the plants off as a field does (`land_prints::FootprintsOver`
gives them; across the footprints' margin the plants come back), and the cells under them are fresh water
(`land_prints::RiverBedTriangles`, `mod_water::MarkRiverBeds`), so the shore rushes line their banks; the fresh-water
maps are made again as the beds change (`land_prints::RiverBedsToken`). On Land 1 stream 1 runs 492 m through a
meadow about (1884, 3053).

## In the shallows

**(sdk-plants-shallows; user, 2026-12-14.)** A kind's group may keep a share of its plants where the land meets the
water and is flattened to its level (`<group>_shallows`, percent; `Kind::inShallows`): the sea's surface rule leaves
out every other plant there (`mod_plants::KeptInShallows`: never on a water cell itself, by the plant's turn against
the share). The sea is drawn before the land, as a background, and the land over it fades into it by its block
texture's coast alpha (`fs_terrain.sc`'s landAlpha: 0 below an altitude of 1, whole from 4, the original's table
between); a plant in the shallows is drawn with that same alpha at its foot, SRCALPHA / INVSRCALPHA
(`k_ShallowsSpriteState`, `vs_plant.sc`), so it fades into the sea as the land there does, the land itself under it.
The sprites only (no mesh kind takes the shallows). The former `beach_decor`'s algae, shells, starfish and stones keep 30% there
by default. The fade is the land's alpha rule applied where the plant is, over what is behind it, the land and the
sea: the land's own blend has only the sea behind it, so across the coast's fade a little of the land's colour shows
under the plant, where the land alone would show the sea.

## The rules as plain reads

**(sdk-plants-land-reads.)** What a cell's plants read of the land is given as plain reads (`mod_plants::LandReads`: a
cell's ground as the game reads it, its land data, its altitude, the land's height at a place, its countries and
materials), so the game, from its island, and a tool, from a land's file with no renderer (`apps/plant_coverage`),
grow the same plants: `mod_plants::AroundOf` reads a cell's ground and its neighbours', and `KeptPlantFoot` tells why it leaves a
plant out on a figure, on the sea's surface, on ground too steep or in a biome not its kind's, in that order, as the
plants' pass did inline. A material's small boxes are `mod_ground::MaterialInfoOf`, as the land builds them, and the colour drawn at a place
`mod_ground::DrawnColourAt`, which `serapeum_library.land`'s reads share.

## A mod's settings for all its kinds

**(sdk-plants-all-settings; user, 2026-12-14: the beach's things' size and population.)** A mod's sliders `all_density`
and `all_size` (`mod_plants::k_AllDensitySetting`, `k_AllSizeSetting`; percent) scale every one of its plant kinds,
after each kind's group's settings and before its own (`ModScripts::ApplyPlantSettings`); a mod without them is as it
was. The scaled density keeps its fraction (`Kind::density` is a float): a kind of one plant a cell at 50% grows one on
about half the cells, by each cell's hash, where the whole-number rounding left it at one. At the default 100% every
kind is as before. The former `beach_decor` had them (population 0 to 400%, size 50 to 400%), seven groups of a population and a
size (algae, coral, shells, starfish, stones, footprints, dune bushes; the coral and the starfish their own groups
now) and an "Each kind" page (shown, population, size), with Spanish labels.

**The page from `serapeum_library.kinds` (history: the first plants path, removed 2026-12-17; today's is `listed_page`, below).** A plant mod's `settings.lua` returned `plant_page(spec)`: a "General"
heading with `all_density` and `all_size` (0 to 400% and 50 to 400%), then a section for each of the spec's page
sections that has kinds (or is always shown), with its `<section>_enabled` switch, `_density`, `_size` and
`_distance` (a share of the nature distance) and its `<section>_kinds` list of each kind's own `enabled`, `density`
and `size` with the plant preview; then the spec's own settings after them (the `plants` mod's hidden
`beach_shallows`). The kinds are found from the mod's files in the settings stage as in the data stage, so the page
and the definitions read the same files alike. A group's settings (`<group>_density`, `_size`, `_max_slope`, `_tint`,
`_saturation`, `_shape`) are read by the engine where a mod declares them; a fold of the group values into the kinds'
own was tried and dropped (joint970), since the kinds' ranges cap a product of the two (a group's 300% over a kind's
110%) and a kind has no saturation, shape or tint of its own.

## Each kind's own settings

**The preview's framing (sdk-plants-preview-frame; joint951: a tall grass a small sprite at the box's edge, a tiny alga a
speck on a sand square).** The preview frames the kind picked to its own size (`mod_plants::PreviewFrameOf`): its
patch four times its tallest (from 0.8 to 4 m), its tallest filling about 60% of the 45 degree view, from 20 degrees
above for an upright or mesh kind; a flat kind's patch fills it instead, looked down on from 55 degrees, its plants
lying on it; at least eight plants on the patch, still turning slowly with the previews' turn.

**Status: in (sdk-plants-kind-settings; user, 2026-12-13).** A plant mod may give each of its kinds its own settings, as
a list setting of its kinds (`ui.list({ id = "kinds", items = { ... }, ... })`, its items the kinds' names,
[settings](mods.md#settings-d22)): the
engine reads, for each kind, the fields `enabled` (a toggle: off, the kind grows nowhere), `density` and `size`
(percent of what its group's settings left), `max_slope` (degrees: the steeper of it and the kind's own is kept out)
and `biomes` (a set of the biomes' names: the kind's biomes narrowed to those checked; every one checked leaves it as
it was, none none). Each field is optional; the defaults leave the kind as it was. Its own settings go over its
group's, which go over its definition (`mod_plants::WithKindSettings`, after `Adjusted`). The former `natural_plants` declared
four (`enabled`, `density`, `size`, `biomes`; `max_slope` until 2026-12-14) for its 48 kinds, with `preview = "plant"` for the Mods tab's preview of the kind picked.

**The preview (sdk-plants-preview).** The engine's `"plant"` preview (`graphics::ModPlantPreview`, registered with the
mods' previews) draws the kind picked, with its own settings as the page has them now, into the previews' own view
and target: a 4 by 4 m patch of ground in its biome's colour (the first of its biomes, a meadow for a kind of any;
`mod_plants::PreviewBiomeOf`, `BiomeColour`), and its plants on it, as many as its density gives the patch (at least
3, at most 60), each placed, sized and turned by a hash of its number (`PreviewPlantsOf`), swaying in a gentle wind of
4 m/s, through a program of its own (`vs_plant_preview.sc`, `fs_plant_preview.sc`), made only when a preview is drawn.
A kind switched off shows its ground alone. A mesh kind's plants (sdk-plants-3d-preview; user, 2026-12-15: the former `plants_3d`'s
page had no preview) are its model on the same places, drawn as the land's plant meshes are, through the models'
program in its plants' variant (`vs_plant_mesh.sc`, `RendererInterface::DrawModPlantMeshPreview`,
`mod_plants_pass::PreviewMeshRows`): none thinned or kept off a footprint, swayed by the plants' wind as it is now, lit
by the frame's light; the former `plants_3d` named the preview. A kind of crossed planes (`"cross"`, `"cross3"`) shows each of them, a row a
plane turned apart as the land's (sdk-plants-cactus; user, 2026-12-15: the former `natural_plants`' barrel cacti, `cactus_1..4`,
three planes at 60 degrees, 0.6 to 1.5 m in the desert). Its buffers and its white
texture are its own, let go with the previews before the renderer shuts bgfx down.

- **A kind's lands (`land`).** `land = "desert"` grows a kind only on a desert land (`DesertLandOf`: the cacti);
  `land = "not_desert"` only on the others (user, 2026-12-16: the desert lands showed grass everywhere): the plants
  mod's meadow, forest and generic words, so a desert land grows only its dry shrubs, the dunes' plants, the cacti,
  and by fresh water the reeds, the water plants and the desert's grass.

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
  (`ModLoader_ImportImage`, `<modid>:assets/<name>` in the texture cache) or mesh, and keeps the kinds
  (`ModScriptsInterface::Plants`).

- **What is in (sdk-plants, second car).** The sprites' pass (`graphics::mod_plants_pass`, `Renderer::DrawModPlants`),
  drawn in the main view right after the land and the creatures' prints, before the models: each kind's sprites as
  one instanced draw of camera-facing upright quads (`vs_plant.sc`, `fs_plant.sc`; an instance's foot and height,
  width, shade, and an offset of its top along the ground kept at 0, the hook for the hand's and the wind's bending),
  cut out at half alpha and written in depth, so they need no sorting, hazed at their foot as an object is at its
  origin. The cells within the drawing distance are kept between frames (`PlantCache`): a cell's plants are made once
  as it comes within reach, at most 16 cells a frame, nearest first, each plant on the land's height at its place,
  and dropped as it goes out; a land's load, other kinds or another density make them all again. The distance and
  the density are the nature settings `distance` (metres) and `amount` (percent) of the Serapeum Library (60
  and 100 when it is not running). With no plant kind nothing is made: no
  program (the plants' is made on demand, `ShaderManager::LoadOnDemand`), no buffer, no walk. The View menu's
  "Mods' Plants" switch hides them.
- **What is in (sdk-plants, third car).** A mesh kind's plants are drawn as one instanced draw of its model a kind,
  through the models' own program, lit and hazed as an object on the land is: each plant's row turned about its
  upright and scaled so the model is the plant's height (`mod_plants_pass::MeshRowOf`), at its foot, in the land's
  light with no colour of its own. A model that is not in the mesh cache is not drawn.
  Its leaves are cut out at their material's own cut-out (glTF's alphaCutoff: 0.42 in the user's files, 0.5 where a
  file gives none; sdk-mesh-alpha-cutoff) and written in depth (a masked material, the objects' cut-out mode) and, their
  material being double-sided, drawn from both sides, the back lit with the normal the other way
  ([the import](game-data.md)). The user's models need it: their leaves face down in the files (every leaf of the
  ferns and the tropical plants), so drawn one-sided from above they were culled and lit from below.
- **What is in (sdk-plants-bend).** The plants near the player's hand bend: each plant within the radius of the hand's
  point over the ground leans its top away from it and along the hand's movement, the more the nearer it is and the
  lower the hand (none from 4 m up; fully pushed along from 10 m a second), at most 0.6 of its height
  (`mod_plants_pass::HandBend`); it follows a push in a few hundredths of a second and springs back upright in about a
  second. The sprites take it as their top's offset (the shader's bend hook), the meshes as a shear of
  their upright (`MeshRowOf`). The radius is the engine's (3 m) and the strength the Serapeum Library's nature setting `hand_bend`
  (percent, 100). Drawing only, on the frame steps: never saved, hashed or drawn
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
  - The land's light on the sprites: since sdk-plants-ground-tint (below).
- **Lying flat (sdk-plants-flat).** A sprite kind with `lay = "ground"` (`"upright"` the default) lies on the land
  about its foot instead of standing: turned by its turn, on the land's slope under it (`mod_plants_pass::LyingOf`, the
  heights a metre apart either side), 3 cm above it; its size is its length along the ground. A mesh kind always
  stands. The user's beach footprints, shells, starfish and stones lie flat.
- **Soft edges (sdk-plants-soft-edges).** A cell's plants of a kind no longer stop in a square step where the ground
  changes: the cell's eight neighbours' grounds are read with its own (`mod_plants::Around`), and a plant within half a
  cell (`k_BorderFade`) of a neighbour that does not grow the kind is kept with a share that falls evenly from 1 there
  to 0 on that neighbour's edge (its corner, for one across a corner; `mod_plants::BorderShare`), by a hash of the
  plant (no random stream), so a cell still grows the same plants every time. A cell whose neighbours all grow the
  kind grows exactly its plants of before; a neighbour off the map counts as the cell's own ground.
- **The ground's colour and light (sdk-plants-ground-tint; user, 2026-12-12, Minecraft's way).**
  - Every sprite is drawn in the land's light at its foot, as a model is (the bilinear land light, `land_light.sh`,
    read in `vs_plant.sc`), so the plants darken with the land at night and under the clouds' shadows. The meshes
    already were (the models' program, `MeshRowOf`).
  - A sprite kind with `tint = "ground"` (`"none"`, its own colour, the default; a mesh kind is refused) has its
    leaves drawn as their luminance times the land's own colour at the foot, the land's block texture as the land pass
    reads it, read in the vertex shader once a corner: `mix(sprite, luminance x gain x ground, share)`. Its flowers
    keep their colours. Without a block texture (an island painted by its vertices) the sprite keeps its colour.
  - The luminance and the share are taken once, at the import (`mod_plants::TintOf`), into a second picture kept beside
    the sprite (`<modid>:assets/<name>#tint`: red the luminance, green the share, the sprite's alpha): the share
    from the mod's mask `assets/<name>_tint.png` when it has one of the sprite's size (white tinted, black kept), else
    from each texel's colour (`mod_plants::TintShare`: the hues from yellow-green, past the yellow petals, to green,
    of some saturation, each bound a short ramp; the reds, yellows, purples, blues, whites and greys keep theirs). The
    gain brings the drawn leaves' mean luminance to 1 (at most 4), so the grass is on the whole the ground's colour,
    its strokes' light and dark kept.
  - In the former `natural_plants`, the grass and tall grass are `"ground"`, every other kind `"none"`.
  - The land's specular too (sdk-plants-land-specular): the land and the models add the cells' colour (the light's
    specular, `land_light.sh`) over their lit colour, and then the haze colour, saturated; the sprites now do the same
    at their foot. Without it a tinted blade was the block texture's colour in the light, the land beside it that plus
    the cell's colour, so the grass read darker and of another hue than its ground (the user's report, 2026-12-12).  - Why on the GPU and not once a cell: the block texture is painted straight into the memory bgfx uploads, with no
    copy kept on the CPU, and the light changes with the time of day and the stamps; a few texture reads a corner cost
    less than keeping either.
- **Planes of their own turn (sdk-plants-planes; user, 2026-12-12).** An upright sprite is now a single plane turned
  by its plant's turn and leant by a lean of its own (each of x and z within 0.15 a unit up, about 8 degrees; a hash of
  the plant apart from the other draws, so the places, sizes, turns and shades stay as they were), whatever the camera:
  the grass no longer turns to follow it (`mod_plants_pass::PlaneOf`, the third row's turn and lean; `vs_plant.sc`'s
  `u_plantShape`). It is drawn from both sides (no culling) and cut out as before. `shape = "billboard"` keeps the old
  camera-facing quad (it costs nothing: the same quad, the same draw); a mesh or a flat sprite takes no shape. Each
  plant's size is drawn between its kind's `size = { from, to }` by the hash, flat sprites too, as before.
- **The steepest ground (sdk-plants-slope).** A kind may say `max_slope = <degrees>` (a whole number, 0 to 90; 90,
  any, the default): a plant whose foot is on steeper land is left out, the slope read from the land's heights half a
  metre either side of the foot along x and along z, the steepest way's rise over the metre
  (`mod_plants::SlopeDegrees`, `GrowsOnSlope`), as the plant is made with its cell.
- **Dry bushes on dark ground (sdk-plants-dark-ground).** A sprite kind may say `on_ground_colour = "dark"` (`"any"` the
  default): it grows only where the land's own colour at its foot, its block texture's as the land pass reads it, is
  dark ground, grey to black (value and saturation below 0.35) or brown (a hue from 15 to 45 degrees, saturation at
  least 0.2, value at most 0.65) (`mod_plants::DarkGround`, the same rule as `vs_plant.sc`'s, which draws such a plant
  to nothing elsewhere and where the land has no block texture). And a sprite kind may say `saturation = <percent>`
  (0 grey to 200; 100 its own colours, the default), its colour mixed about its luminance in `fs_plant.sc`. In
  the former `natural_plants`, `dead_bush_1..3_dark` (its own dead-bush sprites) grow so on the earths, dry grass, scrub,
  heather, undergrowth and grass, one a cell, at 60%.
- **Settings by group (sdk-plants-settings).** A kind may name a `group` (lower-case letters, digits and `_`); the
  engine then reads its mod's settings `<group>_density` and `<group>_size` (percent of each kind's own density and
  heights), `<group>_max_slope` (degrees), `<group>_tint` (a toggle: the ground's colour on its leaves),
  `<group>_saturation` (percent of each kind's own) and `<group>_shape` (a choice, `"plane"` or `"billboard"`), each only
  where the mod declares it, and applies them to the kinds as defined (`mod_plants::Adjusted`) as the settings are
  read and each time one changes in the Mods tab; the cells are made again when a density, height or slope changes. A
  sprite of a group gets its tint picture at the import, so its group's tint can be switched on. The global
  `distance` and `amount` stay the Serapeum Library's. The `plants` mod's groups are the sections of its page
  (`flat`, `flat_flowers`, `models`, `beach`).
- **Plant mods alone (sdk-plants-without-data).** The plant kinds are read whatever the data stage gives the game's
  tables. They were read only after at least one table entry was applied, so the nature mods alone, which have none, drew no plant (no "plant kinds" line in the log) until a mod with table entries, such as
  `animals`, was switched on too (the train's mods-on step, joints 910 and 911).
- **Off the land's drawings (sdk-plants-off-prints; user, 2026-12-13).** On Land 1, by the Aztec village, a white
  drawing on the ground grew white plants: the grass grew there by its ground, and its tint took the drawing's white.
  The land has two kinds of drawing, and the plants keep off both, read as the cell's plants are made:
  - **Footprints printed on the land** (the ground sprites): the footprints the prints step bakes into the block's
    texture from the objects over it (features, buildings' paving, fields, worship sites, by the bake's own rule) and
    the things that show only as prints (the land's list of prints), not the river beds. Since
    sdk-plants-footprint-margin, kept off by each plant's own footprints' share as they are drawn (above), by each
    footprint's own shape.
  - **A drawing painted in a material's texture**: Land 1's grass material 10 (of country 4) carries a white figure in
    its own texture; the same texture is Land 5's material 5 (no cell draws it), the African skirmish land's material
    19 (239 cells) and four god lands' (Egyptian, Greek, Tibetan, Aztec; survey of the frozen lands). Since
    sdk-plants-figures it is found by its texture alone, never by its type or a list of lands, so a land made with an
    editor is read the same: a box of the material's small picture (8 by 8 texels, `LandMaterialInfo::small`) is a
    figure's when its mean is pale (saturation below 0.3) and lighter than the boxes' median by 0.2, and the material
    is a figure when at least 7% of its boxes are (`mod_ground::FigureBoxesOf`; the figure 9.5% on every copy, the
    snowy tops' streaks at most 4.9%, the rocks less). No plant stands on a figure box, by the share the cell draws
    that material with (each plant by its own turn, so half a figure's plants go where the cell is half the figure);
    the figure material's green grows its plants. Before, the cut was by colour (near white where the material's mean
    is not), which could take any light ground.
  - And a tinted sprite takes no colour from a near-white foot (`mod_plants::NearWhite`, value at least 0.8 and
    saturation at most 0.2; `vs_plant.sc`'s `NearWhite` the same rule): it keeps its own, for a plant at a drawing's
    edge the boxes miss.
  - Which of the two the user's drawing is, is not yet seen in a run: the train's shot at it tells.
- **Their cost, thinned and budgeted (sdk-plants-budget; user, 2026-12-13).** The user saw frames drop with the mods
  on, worst in the skirmish lands ("1- The Norse God", "4- The Japanese God", with `AllMeshesHD`, `animals`,
  and the plant mods of then). The logs time no frame, so the causes are read from the code and the lands:
  - The plants' work a frame grows with the plants within reach: every kept cell's plants are walked and written as
    instance rows (about 113 cells within the default 60 m, up to about 180 plants a grass cell: some 20,000 rows),
    then one instanced draw a sprite kind and one a mesh kind (83 kinds: up to 48 sprite draws and 35 model draws,
    each model's every part). The groups' density settings go to 300%, the distance to 200 m (about 1,250 cells).
  - It is not the playground lands' size: only the cells within the drawing distance are made and kept, at most 16
    new cells a frame, whatever the land (32 until sdk-plants-fewer-new-cells: a real 20 m/s pan on the Norse land drew
    the plants in 0.56 ms a frame on average, 0.47 ms still, with spikes near 1.7 ms as cells were made; growing on a
    worker thread was not worth it at that cost, and 16 halves the spikes).
  - On "4- The Japanese God" no plant grew at all before sdk-plants-green-ground (every material's type is 7967, a
    ground the game has not), so its drops there were not the plants'; both skirmish runs had the `AllMeshesHD` mesh
    pack (49 MB of meshes against the original's 13 MB) and the computer gods' minds. Green ground now grows grass
    there and on Land 1's meadows, so the plants' share grows too.
  - So the plants thin out with the distance: all of them within half the drawing distance, then fewer evenly, to 35%
    of a sprite kind's and 15% of a mesh kind's at the drawing distance (`mod_plants_pass::DistanceShare`; the last
    fifth's shrinking in the shader hides those going), each plant kept or not by a pick of its own
    (`mod_plants::Plant::pick`, a hash apart from its other draws, so it is the same plants every frame); and no more
    than a budget are drawn a frame (100 thousand while `keep_fps` keeps a frame rate, each plane of
    a crossed sprite one): past it, every plant within reach is thinned evenly by its pick (`BudgetShare`).
  - Their time is its own profiler stage, "Mods' Plants" (`Profiler::Stage::ModPlantsDraw`, inside the main pass's
    island), in `--frame-stats`' log lines and the benchmarks, so a run tells the plants' cost from the models'.
  - Drawing only: the plants made for a cell are as before; only which of them are drawn changes.
- **What they cost (sdk-plants-stats).** For the cost tables, `--frame-stats` adds a line every report, "Frame stats
  #N buffers": the transient vertex and index buffers used a frame (KB; the plants' instance rows are in the vertex
  ones), and the plants drawn a frame, in how many instanced draws, the KB of their rows sent to the GPU, and the most
  kinds left undrawn for want of room in the frame's instance buffer (bgfx's transient room; such a kind was dropped
  silently before). The debug bar's Mods menu reads out the same of the last frame, with the cells kept. Below it,
  only when the mods' plants were drawn, "Frame stats #N plants" (sdk-plants-stats-cells): the cells kept (an average
  over the report's frames) and the cells made in them, so a run shows its camera moved (a still camera makes none
  after the first frames), the most cells one frame made and the cells the stage's slowest frame made, and the "Mods'
  Plants" stage's average, 95th percentile and slowest frame: one run tells whether the slow frames are those that
  make cells. A second line, "Frame stats #N plants' slowest frame", splits that frame by the pass's parts: its
  setup (the kinds, the figures, the wind), the cells made (and, within them, the footprints in cells: their triangles
  near each cell and each plant's share), the hand's trail, the footprints changed (blocks read again and their
  cells' shares), the cells' rows sent and the draws (`ModPlantsStats::partsMs`, timed with the real clock for the readout only), and a third, "plants'
  average", gives each part's average over the report's frames.
- **Debug switches (sdk-plants-debug-switches).** The View menu's "Mods' Plants: no culling" draws every kept cell
  whatever the view sees, and "Mods' Plants: no footprints' field" (the switch's name kept) draws the plants on and about the footprints too,
  both off by default; the Mods menu's readout gives the drawn plant nearest the camera, its foot and height, and the
  land's height at its place (GetHeightAt), to tell a plant drawn under the land or above it.
- **Why cells are made (sdk-plants-churn-readout).** With `--frame-stats`, "Frame stats #N plants' cells made
  again" tells why: every cell dropped for the cache's token (and in how many frames the land's count, the kinds' place
  or what they give a cell changed) or for its density, the cells dropped out of reach, and the camera's largest step
  between two frames (`PlantCache::TokenChanges`, `DensityChanges`, `Dropped`), so cells made under a still camera
  show their cause.
  A third line, "Frame stats #N plants' eyes", gives the pass's calls against the report's frames and its last four
  calls: the view that called it, the camera's place it read (`GetOrigin`), the place its view matrix is drawn from,
  the drawn camera's place (`GetDrawnOrigin`) and whether a drawn view of its own was set (`ModPlantsStats::eyes`).
- **A shape changed in play (sdk-plants-shape-live; user, 2026-12-13: every `<group>_shape` but "billboard" seemed not
  to work).** A cell's rows are made with it, a sprite's third row among them (a billboard's all zero, the shader
  turning it to the camera; a plane's its own turn, `PlaneOf`; a cross's planes, `CrossPlaneOf`), but what remakes the
  cells when a group's setting changes counted only the densities, heights and slopes. So a kind switched from
  billboard to a plane or a cross in the Mods tab kept its cells' zero rows and was drawn with no width until the cells
  were made again (a restart, another land): it vanished. The cells' token now takes in each kind's shape (billboard,
  flat, planes; `mod_plants::CellsToken`), so a changed shape remakes the cells at once. `PlaneCorners` gives the
  corners vs_plant.sc draws a plane at, pinned for each shape.
- **Made with the land (sdk-plants-load-hitch).** The first frame after a land's load spent about half a second in the
  pass's setup (joint938: Land 1 460 ms, the Norse land 570 ms). What that frame made for the first time is now made
  with the land, behind its loading screen (`Renderer::PrepareModPlants` from `PreloadForLand`): the two programs
  ("Plant", "PlantMesh"), the cache and its quad, and the land's figures, one log line giving each's time; a setup
  still slower than 50 ms logs its own steps. Nothing drawn changes, and nothing is made without a mod's plant kind.
  joint939: the first frame's worst fell from 477 to 4.75 ms on Land 1 (594 to 4.42 ms on the Norse land). The
  programs' 2.3 s it logged were the land's own upload: making a program hands a frame to the render thread
  (`ShaderProgram`'s `bgfx::frame()`), and made before the load's two upload frames that frame carried the whole
  land's textures; the plants are now made after them, so the line times the programs alone.
- **The budget's reach (sdk-plants-budget-range; user, 2026-12-13: raising the density did nothing past a point).** Past
  the budget every plant is thinned evenly, so a higher density then adds no plant: that was the limit the user
  met, not a frame-rate cap. The budget is of the cells the view sees (sdk-plants-budget-seen; joint947: with the
  user's drawing distance of 200 m the cells behind the camera took most of it, so 300% grass drew what 100% did, some
  29 thousand plants either way): what they would draw is summed after the cull (`mod_plants_pass::WantedOf`), and the
  frame stats' "plants' budget" line gives its least share and the most wanted. The budget now goes to 400 thousand,
  and 0 sets no limit; its label says that past it the
  density adds none, and the debug bar's Mods menu reads out whether the last frame was budget-limited; the Mods tab's
  density rows say it too while it limits them (`mods_page::ShowsBudgetLimit`: " (budget-limited: raise "the most drawn
  a frame")"). The default
  is 100 thousand (30 before), the plants' rows now kept on the GPU; the cost tables of the train that measures it may
  set it again.
- **Kept on the GPU (sdk-plants-static-rows).** Each kept cell's sprites' instance rows are made once, as the cell is
  made, into a static buffer of its own, and destroyed with the cell (as it goes out of reach, and when a land's load,
  other kinds or another density make every cell again); nothing of them is sent again while the cell is kept. A cell's
  plants are kept sorted by kind, then by pick (`mod_plants_pass::SortForPrefix`), so the plants of a kind drawn at the
  budget's share are its first ones (`DrawnPrefix`, the same plants as each by its own pick), drawn as one instanced draw
  of that range of the cell's buffer; a row set now carries the plant's pick (`k_SpriteRowVectors`, 4 rows, 64 bytes),
  and the thinning with the distance is the vertex shader's, by the same rule (`DistanceShare`; a plant thinned out is
  drawn as nothing). The budget reckons what would be drawn by cell, from each cell's plants summed once as it is made
  (`CellWeight`: its sprites' planes, its meshes and their mean place), not from a walk of every plant: within the
  budget the plants drawn are the same as before. A cell with a plant the hand bends is sent each frame instead (its
  bends move), and the meshes' rows were too until sdk-plants-mesh-gpu (the wind and the bend sheared them), each
  walked from its cell's mesh ranges only. The draws are a kind's cells (and one for the bent cells' rows) instead of one a kind.
- **The hand's bend on the GPU (sdk-plants-bend-gpu).** The plants near the hand bend by its trail: its last 8
  samples (its point over the ground, how high above it, its speed), the newest the hand now, the others kept 0.15 s
  apart, each weighed by exp(-4 x its age) (`mod_plants_pass::HandTrail`, `NextHandTrail`, `TrailWeight`). A plant's
  top is bent by the longest of the samples' bends (`TrailBend`: each `HandBend`, times its weight), so a push takes it
  at once and it springs back at 4 a second. The sprites bend in their vertex shader
  (`vs_plant.sc`'s `TrailBend`, the same rule, the trail as uniforms), so no cell is walked and no row is sent again
  for the hand; the meshes take the same bend on the CPU as their shear. The cache's per-plant bends
  (`PlantCache::Bend`) and the rows of the bent cells sent each frame are gone.
- **The meshes on the GPU (sdk-plants-mesh-gpu).** A cell keeps its mesh plants' rows as it is made
  (`mod_plants_pass::MeshCellRowOf`: the row `MeshRowOf` gives the plant unbent, its pick in the foot's w), and a frame
  copies only the prefix of each seen range into the kind's one instanced draw: no walk of the meshes' plants. The
  models' program in its plants' variant (`vs_plant_mesh.sc`, `vs_object.sc` with `USE_PLANT_MESH`) does what the CPU
  did to each, from the same uniforms as the sprites': a plant whose pick is not below its share (the distance's, the
  budget's and the footprints') is scaled to nothing, its scale is the footprints' share across their margin, and its
  upright is sheared by the wind's sway and the hand's trail (`plant_sway.sh`, the sprites' `WindSway` and `TrailBend`
  moved there whole), each from its foot and its whole height; the rest of the shader reads the plant's columns as
  `MeshRowOf` would have made them, its light included. The draws stay one a kind (a draw a cell would be hundreds of
  model submits). The program is made only when a mod has plants (`ShaderManager::LoadOnDemand`).
  With `--frame-stats`, the plants drawn count only the mesh rows the shader keeps, reckoned on the CPU as it reckons
  them (`KeptMeshRows`, for the readouts only); without, every row sent.
- **On the game's frame steps (sdk-plants-frame-time; joint931: two runs of the same mods-on shot differed by some
  187 thousand pixels of grass).** The wind's easing and its gusts, the hand's bend and its spring, and the footprints'
  fade move on the game's own frame step (`DrawClock::frameGameMs`, as the vegetation's; at most a quarter of a second,
  none while paused: `mod_plants_pass::StepSeconds`), never the real clock, so the same frames draw the same plants and
  mods-on shots compare byte for byte, as the SDK's rule of no clock asks. While the game is paused, the plants hold.
- **Fewer bindings (sdk-plants-fewer-binds; from the joint924 cost table: the CPU's "Mods' Plants" stage 0.3 to 0.9 ms,
  most of it a sprite kind's textures and uniforms set again for each of its cells' draws).** A kind's textures, uniforms,
  quad and state are bound once; each of its cells' ranges is then drawn changing only its rows (the draw keeping its
  bindings, bgfx's discard of the instance data alone), and the kind's last draw lets them all go. The same draws in
  the same order, the same picture.
- **Only what the camera sees (sdk-plants-cull).** Each kept cell has a sphere about everything its plants may draw
  (their feet, their heights, and their tops bent by the hand, swayed by the wind and leant as far as each goes, with
  their width: `mod_plants_pass::PlantReach`, `CellWeight`'s bounds); a cell whose sphere the camera's view does not
  reach (`graphics::view_frustum::SeesSphere`, its four sides) draws nothing, sprites, meshes and bent rows alike. And
  of a cell's plants only those the distance's share at its sphere's nearest point keeps are sent (`CellShare`, never
  less than any of its plants' own), the shader thinning each further by its own distance: the plants drawn are the
  same, fewer are sent to be drawn as nothing.
- **Around buildings and fields (sdk-plants-footprint-margin; user, 2026-12-13: none on a footprint, and outside it
  "que vayan creciendo hacia el terreno fuera de la huella").** No plant stands on a footprint (a building's paving, a
  field, a feature's, the land's prints, by the prints step's own rule), and across a margin about it the plants come
  back fewer and smaller, rising smoothly to all at the margin's outer side (`mod_plants::FootprintRamp`, a
  smoothstep; the margin the engine's `k_PlantsFootprintMargin`, 4 m). The distance is to each
  footprint's own triangles, turned with its object (`ecs::land_prints::PrintsAndBanksOver`, its prints; vegetation's is not
  one, `land_footprints::KeepsPlantsOff`: a tree's, the patch under its crown, sdk-plants-no-tree-prints, nor a
  forest's, one quad of some 200 m about all its trees, which took the plants from every forest and the ground about
  it, the Norse and Japanese skirmish lands' bare meadows; sdk-plants-no-forest-prints, found by the Mods readout, and
  sdk-plants-no-bigforest-prints: the forest's model is the big forest (`components::BigForest`, BigForestArchetype),
  `components::Forest` the forest system's own record, so the first fix did not reach it; `land_prints::IsVegetation`,
  `mod_plants::DistanceToTriangle`), not to a box, so a turned building leaves no wider bare patch.
  - Each plant keeps its own share (`PlacedPlant::print`), reckoned as its cell is made from the triangles within the
    margin of that cell (`TrianglesNear`, `FootprintDistanceShare`); a block's triangles are read once and again only
    when the land marks it changed (`LandIslandInterface::BlockRevision`, counted where the land marks a block's
    texture out of date: an object put on or taken off its cells, a new print), and then only the kept cells it reaches
    get their plants' shares again (`PlantCache::ChangeCellsIn`).
  - The sprites read it from their rows in their vertex shader (`vs_plant.sc`, i_data3's yzw), a plant kept while its
    pick is below its distance's and the budget's share times the footprints', its height scaled by it; the meshes read
    the same from their rows (`vs_plant_mesh.sc`), and on the CPU `KeptMeshRows`.
  - In play, a footprint that comes (a building placed, a field laid) or goes (a building destroyed) fades the plants
    out or back in over a second: each plant keeps its share before the change and when it came, and the shader mixes
  the two (`PrintShareNow`).
  - The plants under a footprint are still made with their cell (only drawn as nothing), so a footprint that goes
    brings them back without making the cell again; the cell's plants no longer depend on the objects over it.
- **The game's wind (sdk-plants-wind; user, 2026-12-13: "Sigue el viento del juego").** The plants sway in the game's
  own wind where the camera is, read each drawn frame without changing the weather (`weather::PeekWindAt`,
  [weather](../world/weather.md)): the world climate's and the local climates' wind and the storms', 6 m/s on Land 1,
  more in a storm or under the wind miracle, none on a land with no climate. It is eased over about 2 s on the real
  clock (`mod_plants_pass::NextWind`), so a step between the atmosphere's 40 m cells is not seen. An upright plant's top
  leans downwind by 0.03 of its height for each m/s, at most 0.35; gusts 12 m apart along the wind, moving downwind at
  its speed (at least 2 m/s), give the last 40% of it, the lulls taking it back (`WindSway`; the sprites in
  `vs_plant.sc`, the same rule; the meshes as a shear on top of the hand's bend). Flat sprites do not sway.
  the Serapeum Library's nature setting `wind` (percent, 100; 0 none) scales it. The lean and the gusts are openblack's
  (the original has no plants); the wind is the game's. Drawing only: never saved, hashed or drawn from a random stream.
  The Mods menu's readout gives the wind.
- **Crossed planes (sdk-plants-cross; user, 2026-12-13).** An upright sprite may say `shape = "cross"`, two planes at
  right angles, or `"cross3"`, three at 60 degrees: the same picture on each plane, the planes standing about the
  plant's foot at those fixed angles to each other, all turned together by the plant's turn and leant by its lean
  (`mod_plants_pass::CrossPlaneOf`, each plane its own instance row; `Kind::planes`), so a bush looks round from every
  side and still never turns with the camera. A group's `<group>_shape` choice may offer `"cross"` and `"cross3"` too.
  Each plane is one more quad of the same instanced draw. In the former `natural_plants` the dry bushes (`dead_bush_*`, the
  `bushes` group) are two crossed planes, the group's shape setting at `"cross"` by default.
- **Near fresh water (sdk-plants-fresh-water; user, 2026-12-13).** A kind may say `near_fresh_water = <metres>` (a
  whole number, 1 to 50): it grows only within that many metres of the waterline (the reeds' band, above;
  until 2026-12-14 on cells whose centre was within that many metres of a fresh-water cell's centre:
  `Ground::freshWater`, `mod_ground::FreshWaterAround`, read within the kinds' farthest reach as the cell is
  made, for its eight neighbours too, so the soft edges hold; `mod_plants::ShareOf`). A fresh-water cell is one whose
  ambient type is still fresh water or running water (`mod_ground::IsFreshWater`): the land's own mark of its lakes
  and rivers, the one the game plays a lake's or a stream's sound by. The game has no other: its water is one level
  everywhere, the sea's and the lakes' alike, and a cell's water and coast flags are the same by the sea and by a lake.
  The marked cells are mostly the lakes' shore ring (Land 1: 84, 66 of them on a coast line, at altitudes 1 to 3, about
  its lakes between cells 157 and 287 along x and 204 and 314 along z; Land 2 539, Land 3 323, Land 4 82, Land 5 2,405;
  no cell of Land 1 is running water). In the former `natural_plants` the reeds by the shore grow within 8 m of fresh water,
  never by the sea (they grew by any water or coast line, the sea's mostly), and `water_plant_1..3_fresh` on the
  fresh-water cells themselves (`near_fresh_water = 1`).
- **Green zones without grass (sdk-plants-green-ground; user, 2026-12-13).** The user saw green land with no grass.
  The ground overlay's reading, and a survey of the lands' files (each cell's country materials at its altitude, each
  material's type and mean colour), gave three causes, all in the reading, none in the slope or dark-ground rules
  (those cut only the kinds that ask for them):
  - **Green "earth".** Land 1 draws most of its meadows with two materials the game types `earth` (5) whose textures
    are green (mean hues 66 and 61 degrees, saturations 0.72 and 0.66, as its two grass textures' 69 degrees), beside a
    brown one (38 degrees). 6,064 of its 21,804 land cells read `earth`, and 4,622 of them are drawn green; the grass
    grew only on `grass`, `wet_grass` and `forest_undergrowth`. The same textures are Land 2's and the Norse skirmish
    land's `hard_earth` (61 degrees) and `corn` (66 degrees). A ground's name cannot tell the green earth from the brown,
    so the rule reads the colour: a kind may say `on_ground_colour = "green"` (sprites and meshes alike) and then grows
    only on the materials of its grounds whose texture is green (`mod_plants::GreenGround` of the material's mean
    colour, `LandMaterialInfo::colour`: a hue from 60 to 180 degrees, saturation at least 0.5). The former `natural_plants`
    added `grass_1..3_green` and `tall_grass_1..3_green` (the same sprites, tinted, at the grass's density and heights)
    on the earths, dry grass, scrub, corn and heather, of green ground.
  - **The cell's other material.** The land draws each cell with two materials blended (the first weighing its
    coefficient out of 256, the second the rest); the game's ground is the second alone. Land 3 has 1,569 cells read
    `solid_rock` but drawn mostly with grass, Land 2 789 and Land 5 973 read `wet_sand` with grass drawn first, the
    Norse skirmish land 587. A kind now grows on the share of the cell drawn with its grounds (`mod_plants::ShareOf`,
    `Ground::drawn`, `drawnShare`): its plants a cell are its density times that share. A cell drawn with one material,
    or with two of the kind's grounds, grows exactly its plants of before; one drawn with a ground the kind does not
    grow on grows fewer (a grass cell drawn 40% with rock, 60% of its grass).
  - **Grounds the game has not.** Every material of the Japanese skirmish land (`4Japanesegodland.lnd`) has the type
    7967, past the game's 43 grounds, so no kind grew there at all. For a kind of green ground such a material counts
    as one of its grounds where its texture is green (its grass material, 69 degrees, does).
  - Under deep snow the cell is snow alone, as the game reads it. Nothing of the game reads any of this: drawing only.
  - **The heath, and every land's share (user, 2026-12-13, the skirmish lands).** The Japanese skirmish land never
    draws its grass material: its green is its heath (the texture Land 1 types `heather`: green with red and brown,
    hue 58 degrees, saturation 0.75; 3,799 of its cells) and a mossy rock (64 degrees but saturation 0.32, a rock, left
    bare). The green rule's hue starts at 55 degrees, so the heath is green ground and grows the green earth's grass,
    on Land 1 too; the rocks, mossy or not, stay out (saturations below 0.46). The share of each land's cells drawn with
    a material the grass grows on, from the lands' files (before these rules, `grass`, `wet_grass` and
    `forest_undergrowth` as the game reads them, then now): Land 1 15% then 40%, Land 2 14% 28%, Land 3 4% 13%, Land 4
    10% 12%, Land 5 17% 29%; the skirmish lands Good and Evil 8% 27%, Norse 10% 24%, Celtic 40% 42%, Indian 18% 14%,
    Japanese 0% 14%, Egyptian 1% 2%, Greek 36% 39%, Tibetan 27% 25%, Aztec 13% 15%, African 0% 26%, Demon 0% 0%
    (the lower shares are cells drawn partly with rock or sand, now grown in part). No land has a green texture left
    without grass now (Egyptian and Demon have almost none to grow on). With the names on, the overlay marks each drawn material
    that is green ground, and gives a ground the game has not by its number.
- Not yet: animated sprites.

## Coverage

How much of a land the mods' plants cover, measured with no game and no drawing: `plant_coverage <lnd>... --mods
<folder> [--tsv]` (apps/plant_coverage). The kinds are the switched-on mods' of the mods folder, read through the mod
loader library as the game reads them, at their own settings; the lands are read from their files. Every cell whose
middle is above the sea is grown at the full density by the plants' own rules, the renderer's
(`mod_plants::AroundOf`, `PlantsOf`, `KeptPlantFoot` over `LandReads` of the file, the heights by the land's own
lookup), and counted plantable when one of its plants is kept. A bare cell is counted by its cause: `ground <name>`
when no kind grows on its ground and sound, else the rule that dropped most of its plants (`figure`, `sea`, `slope`,
`biome`). Each land also lists its untyped materials (7967) with the cells drawn with them, and the materials the
figure rule flags. Footprints (buildings, fields) are not counted: the tool reads no town. The output is sorted, the
same for the same lands (`plant_coverage::Measure`, `TextOf`, tested on the test land).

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

## Plants by their file names

**Status: history. This first plants path (`kinds.plants`, `kinds.plant_page`, the library's `kinds/plants.lua`) was
removed on 2026-12-17; a plant mod is made by its table of kinds (`kinds.listed`, [the plants mod](#the-plants-mod-examplesmodsplants)),
which reads the same naming rule.** What it did (user, 2026-12-15: drop a file with the right name and it grows, with
no code):

- **The rule** (the one of `serapeum_library.names`, for every file it reads): a picture `<Words>_<name>_<N>P.png`, a
  sprite; a model `<Words>_<name>.glb`, a 3D plant. `<Words>` is one word in any case or joined capitalised words, the
  first a biome: Grasslands or Meadow (the meadow and the forest), Jungle or Forest, Generic, Desert, Savanna (the
  desert's sand), Mountain, Snow or Tundra, Volcanic, Shore or FreshWater (a band along fresh water), Any (every biome
  but the water and volcanic ash); or a beach's place: Beach or Sand, Shallows, Dunes. A word one letter off one of 5
  letters or more is read as it (Dessert); two meant at once, or none, is refused. `<name>` is lower case letters,
  digits and `_` (read in lower case). `<N>P` is a picture's planes: `0P` lying flat on the ground (`lay = "ground"`),
  `1P` one upright plane of its own turn (`shape = "plane"`, not a billboard facing the camera), `2P` two crossed
  (`"cross"`), `3P` three (`"cross3"`); the same in every mod. A model is drawn as it is, with its own textures.
- **the Serapeum Library's part** (`serapeum_library.kinds`, Lua run in the plant mod's own state; `scripts/names.lua` and
  `plants.lua`): the mod's `assets/` files of the kinds `png` and `glb` (`sdk.assets.files`, by their names only, in
  their paths' byte order), each named by the rule a kind; one named otherwise left out with a printed line saying
  why, a `_tint.png` mask and any other file skipped. The words and what they mean are the mod's own spec, not the
  the Serapeum Library's. A group's `<group>_enabled` switch leaves every kind of the group out when off, and a kind's own settings
  are read from any list of its mod that names it (a page of sections lists each section's kinds apart;
  `ModScripts::ApplyPlantSettings`).
- **`plants`** (history: the content mod of 2026-12-16, since taken out to be made anew; 2.0.0; it replaced `natural_plants`, `plants_3d` and `beach_decor`, whose switches, settings and saves
  are not carried over): its `data.lua` is `require("serapeum_library.kinds").plants(require("spec"))` and its `settings.lua`
  `return require("serapeum_library.kinds").plant_page(require("spec"))`; each `assets/` file a kind `plants:<word>_<name>`, by
  the small tables of its `scripts/spec.lua` and `scripts/files.lua`: each word's
  biomes (by the biome at the foot alone, `biome_mode = "replace"`) or a beach's place's grounds and sea conditions, a
  sprite's shares of plants and height there, its saturation and the shore's band; each kind of plant by a word in its
  name (grass, flower, bush, cactus, rush, alga, shell, coral... for a picture; fern, clover, tropical_plant... for a
  model). Its page: General (`all_density`, `all_size`), then a section each for the flat plants, the 3D plants and the
  beach (`flat_*`, `models_*`, `beach_*`: shown, population, size, and its kinds' list with the plant preview), the
  beach's things a share in the shallows (`beach_shallows`, 30%, hidden). The user's pictures and models are copied
  into its `assets/` under the rule; its README tells a player how to name one, in English and Spanish. The old mods' kinds that have no place in the rule are gone (the dry bushes by ground type and on dark
  ground, the rushes on rush ground, the water plants in shallow water, the models' copies by ground type), and the
  saved values of the old mods are not read; a profile's values of settings a mod no longer has are left out with one
  log line a file.

## The user's plants mod

The assets are the user's (`user_files/mod_hierbas/2_Plants_Mod/`), not in the tree; they are copied into the
plants mod's `assets/` folder at deploy under the naming rule above.

**Where the beach shows (sdk-plants-beach-biome).** No beach decor was ever drawn at first: its kinds asked for the
coast line (`near = { "coast" }`, the cells' coast-line bit), and on every land the coast line's cells lie at altitude
0 to 2 (Land 1: all 1470 at 2), which the game flattens to the sea's level (`land_heights::AltitudeInCell`), so the
sea's surface rule left every plant out; `wet_sand` is not on Land 1 at all (its coast is `sand`). The algae, shells,
starfish, stones and footprints grow by the beach biome alone (`replace`) on cells of the sea's or the coastal ambient
type: sand-coloured ground by the sea, whatever its material is named, so the skirmish lands' beaches count too (their
sand reads as sand: the Japanese land's two sand materials 99 and 100% of their boxes). On Land 1, about 290 cells
grow them whole (all four corners above the sea's flattening), the most about (2665, 2285), (1845, 3185) and
(2405, 3355), each 20 m inland of the coast line. The coral stays on the coast line's shallows, out of sight. The algae
lie flat on the sand like the shells and stones (`lay = "ground"`, on its slope, each its own turn; user, 2026-12-14:
"as if the current had washed them up and stranded them there").

Open: the game has no "meadow" ground (taken as `grass` and `wet_grass`) and no "tundra" one (taken as snow and ice,
and the arctic cells' earth and rocks).

## Cars

1. **sdk-ground** (small, about 300 lines with its tests): `sdk.world.ground(x, z)`, the cell's terrain material name,
   its flags and ambient type, through a host function on `terrain_material::AtCell` and the cell's properties.
2. **sdk-plants** (the bulk, about 1500 lines with the shader pair and the tests): `sdk.define.plant`, the sprites'
   import into the texture cache, the meshes' through the model import, the pure placement, the instanced pass and
   its shaders, mod-only.
3. **The plant mods** (data only, `examples/mods/`): the Serapeum Library's nature (its settings and `serapeum_library.kinds`) and the
   user's `plants` mod, its kinds found from its files' names; the user's files are copied into it at deploy, never
   into the tree (with the example's tests).

Later: animated sprites; sdk-habitat on `sdk.world.ground`.
