# plantas_naturales

The user's natural plants, drawn over the land by its ground through the `grass` framework mod. Each sprite and model
is a plant kind; its grounds come from its name (docs/wiki/sdk/plants.md). Adjust a kind's line in `data.lua`: its
grounds, its conditions (`near`), its plants a cell (a cell is 10 m across) and its height.

## The files

The assets are the user's and are not in the tree. Copy them into this mod's folder:

- `user_files/mod_hierbas/2_Plants_Mod/Plants/Plantas_sprites/*.png` into `textures/` (the same names);
- `user_files/mod_hierbas/2_Plants_Mod/Beach/*.png` into `textures/` (the same names);
- `user_files/mod_hierbas/2_Plants_Mod/Plants/3d/*.glb` into `meshes/` (the same names, but `Tropical_Flower1.1.glb`
  as `Tropical_Flower1_1.glb`: a name has no dot).

The beach's footprints, shells, starfish and stones lie flat on the sand (`lay = "ground"`), on its slope.

No plant grows on the sea's surface: where the land meets the sea it is at the water's level, so `water_plant_*` grow
on river mud and shallows above it, and `beach_coral`, on the sea's shallows, does not show.

Not yet: `Beach/crab.gif` and `Buterfly/butterfly_1..3.gif`, animated sprites (the crab on the beaches, the butterflies
over the flowers); the plants' bending with the hand and the wind. A kind whose file is missing is left out, with one
log line.

## The mapping

| Kind | File | Grounds | Near | Plants a cell | Height (m) |
|---|---|---|---|---|---|
| `grass_1` | `textures/grass_1.png` | grass, wet_grass, forest_undergrowth | - | 14 | 0.3 to 0.7 |
| `tall_grass_1` | `textures/tall_grass_1.png` | grass, wet_grass, forest_undergrowth | - | 4 | 0.7 to 1.4 |
| `red_flower_1` | `textures/red_flower_1.png` | grass, wet_grass | - | 1 | 0.3 to 0.6 |
| `white_flower_1` | `textures/white_flower_1.png` | grass, wet_grass | - | 1 | 0.3 to 0.6 |
| `yellow_flower_1` | `textures/yellow_flower_1.png` | grass, wet_grass | - | 1 | 0.3 to 0.6 |
| `purple_flower_1` | `textures/purple_flower_1.png` | heather, grass | - | 1 | 0.3 to 0.6 |
| `dead_bush_1` | `textures/dead_bush_1.png` | dry_grass, scrub, hard_earth | - | 1 | 0.5 to 1 |
| `dead_bush_1_desert` | `textures/dead_bush_1.png` | sand | desert | 1 | 0.5 to 1 |
| `rushes_1` | `textures/rushes_1.png` | rushes, river_mud, wet_earth | - | 3 | 0.8 to 1.5 |
| `rushes_1_shore` | `textures/rushes_1.png` | grass, wet_grass, wet_sand, earth | water, coast | 2 | 0.8 to 1.5 |
| `water_plant_1` | `textures/water_plant_1.png` | shallow_water, small_rocks_in_shallow_water, river_mud | - | 2 | 0.3 to 0.6 |
| `grass_2` | `textures/grass_2.png` | grass, wet_grass, forest_undergrowth | - | 14 | 0.3 to 0.7 |
| `tall_grass_2` | `textures/tall_grass_2.png` | grass, wet_grass, forest_undergrowth | - | 4 | 0.7 to 1.4 |
| `red_flower_2` | `textures/red_flower_2.png` | grass, wet_grass | - | 1 | 0.3 to 0.6 |
| `white_flower_2` | `textures/white_flower_2.png` | grass, wet_grass | - | 1 | 0.3 to 0.6 |
| `yellow_flower_2` | `textures/yellow_flower_2.png` | grass, wet_grass | - | 1 | 0.3 to 0.6 |
| `purple_flower_2` | `textures/purple_flower_2.png` | heather, grass | - | 1 | 0.3 to 0.6 |
| `dead_bush_2` | `textures/dead_bush_2.png` | dry_grass, scrub, hard_earth | - | 1 | 0.5 to 1 |
| `dead_bush_2_desert` | `textures/dead_bush_2.png` | sand | desert | 1 | 0.5 to 1 |
| `rushes_2` | `textures/rushes_2.png` | rushes, river_mud, wet_earth | - | 3 | 0.8 to 1.5 |
| `rushes_2_shore` | `textures/rushes_2.png` | grass, wet_grass, wet_sand, earth | water, coast | 2 | 0.8 to 1.5 |
| `water_plant_2` | `textures/water_plant_2.png` | shallow_water, small_rocks_in_shallow_water, river_mud | - | 2 | 0.3 to 0.6 |
| `grass_3` | `textures/grass_3.png` | grass, wet_grass, forest_undergrowth | - | 14 | 0.3 to 0.7 |
| `tall_grass_3` | `textures/tall_grass_3.png` | grass, wet_grass, forest_undergrowth | - | 4 | 0.7 to 1.4 |
| `red_flower_3` | `textures/red_flower_3.png` | grass, wet_grass | - | 1 | 0.3 to 0.6 |
| `white_flower_3` | `textures/white_flower_3.png` | grass, wet_grass | - | 1 | 0.3 to 0.6 |
| `yellow_flower_3` | `textures/yellow_flower_3.png` | grass, wet_grass | - | 1 | 0.3 to 0.6 |
| `purple_flower_3` | `textures/purple_flower_3.png` | heather, grass | - | 1 | 0.3 to 0.6 |
| `dead_bush_3` | `textures/dead_bush_3.png` | dry_grass, scrub, hard_earth | - | 1 | 0.5 to 1 |
| `dead_bush_3_desert` | `textures/dead_bush_3.png` | sand | desert | 1 | 0.5 to 1 |
| `rushes_3` | `textures/rushes_3.png` | rushes, river_mud, wet_earth | - | 3 | 0.8 to 1.5 |
| `rushes_3_shore` | `textures/rushes_3.png` | grass, wet_grass, wet_sand, earth | water, coast | 2 | 0.8 to 1.5 |
| `water_plant_3` | `textures/water_plant_3.png` | shallow_water, small_rocks_in_shallow_water, river_mud | - | 2 | 0.3 to 0.6 |
| `beach_alge_1` | `textures/beach_alge_1.png` | wet_sand | coast | 1 | 0.1 to 0.3 |
| `beach_alge_2` | `textures/beach_alge_2.png` | wet_sand | coast | 1 | 0.1 to 0.3 |
| `beach_alge_3` | `textures/beach_alge_3.png` | wet_sand | coast | 1 | 0.1 to 0.3 |
| `beach_shels_1` | `textures/beach_shels_1.png` | sand, wet_sand | coast | 1 | 0.1 to 0.2 |
| `beach_star_1` | `textures/beach_star_1.png` | sand, wet_sand | coast | 1 | 0.1 to 0.2 |
| `beach_shels_2` | `textures/beach_shels_2.png` | sand, wet_sand | coast | 1 | 0.1 to 0.2 |
| `beach_star_2` | `textures/beach_star_2.png` | sand, wet_sand | coast | 1 | 0.1 to 0.2 |
| `beach_footprint_1` | `textures/beach_footprint_1.png` | sand, wet_sand | coast | 1 | 0.1 to 0.2 |
| `beach_footprint_2` | `textures/beach_footprint_2.png` | sand, wet_sand | coast | 1 | 0.1 to 0.2 |
| `beach_footprint_3` | `textures/beach_footprint_3.png` | sand, wet_sand | coast | 1 | 0.1 to 0.2 |
| `beach_stones` | `textures/beach_stones.png` | sand, wet_sand | coast | 1 | 0.15 to 0.3 |
| `beach_coral` | `textures/beach_coral.png` | shallow_water | coast | 1 | 0.2 to 0.5 |
| `flower_purple_3d` | `meshes/Flower_purple.glb` | heather, grass | - | 1 | 0.3 to 0.6 |
| `flower_white_3d` | `meshes/Flower_white.glb` | grass, wet_grass | - | 1 | 0.3 to 0.6 |
| `flower_yellow_3d` | `meshes/Flower_yellow.glb` | grass, wet_grass | - | 1 | 0.3 to 0.6 |
| `flower_mamapola_3d` | `meshes/flower_mamapola.glb` | grass, wet_grass | - | 1 | 0.3 to 0.6 |
| `forest_fern_1_3d` | `meshes/Forest_Fern1.glb` | ferns, forest_undergrowth | - | 3 | 0.5 to 1 |
| `forest_fern_2_3d` | `meshes/Forest_Fern2.glb` | ferns, forest_undergrowth | - | 3 | 0.5 to 1 |
| `treboles_3d` | `meshes/Treboles.glb` | grass, wet_grass | - | 2 | 0.1 to 0.25 |
| `tropical_flower_1_3d` | `meshes/Tropical_Flower1.glb` | jungle_floor | - | 1 | 0.5 to 1 |
| `tropical_flower_1_3d_jungle` | `meshes/Tropical_Flower1.glb` | grass, wet_grass, forest_undergrowth | jungle | 1 | 0.5 to 1 |
| `tropical_flower_1_1_3d` | `meshes/Tropical_Flower1_1.glb` | jungle_floor | - | 1 | 0.5 to 1 |
| `tropical_flower_1_1_3d_jungle` | `meshes/Tropical_Flower1_1.glb` | grass, wet_grass, forest_undergrowth | jungle | 1 | 0.5 to 1 |
| `tropical_flower_2_3d` | `meshes/Tropical_Flower2.glb` | jungle_floor | - | 1 | 0.5 to 1 |
| `tropical_flower_2_3d_jungle` | `meshes/Tropical_Flower2.glb` | grass, wet_grass, forest_undergrowth | jungle | 1 | 0.5 to 1 |
| `tropical_flower_3_3d` | `meshes/Tropical_Flower3.glb` | jungle_floor | - | 1 | 0.5 to 1 |
| `tropical_flower_3_3d_jungle` | `meshes/Tropical_Flower3.glb` | grass, wet_grass, forest_undergrowth | jungle | 1 | 0.5 to 1 |
| `tropical_plant_1_3d` | `meshes/Tropical_Plant1.glb` | jungle_floor | - | 1 | 0.7 to 1.5 |
| `tropical_plant_1_3d_jungle` | `meshes/Tropical_Plant1.glb` | grass, wet_grass, forest_undergrowth | jungle | 1 | 0.7 to 1.5 |
| `tropical_plant_2_3d` | `meshes/Tropical_Plant2.glb` | jungle_floor | - | 1 | 0.7 to 1.5 |
| `tropical_plant_2_3d_jungle` | `meshes/Tropical_Plant2.glb` | grass, wet_grass, forest_undergrowth | jungle | 1 | 0.7 to 1.5 |
| `tropical_plant_3_3d` | `meshes/Tropical_Plant3.glb` | jungle_floor | - | 1 | 0.7 to 1.5 |
| `tropical_plant_3_3d_jungle` | `meshes/Tropical_Plant3.glb` | grass, wet_grass, forest_undergrowth | jungle | 1 | 0.7 to 1.5 |
| `tropical_plant_4_3d` | `meshes/Tropical_Plant4.glb` | jungle_floor | - | 1 | 0.7 to 1.5 |
| `tropical_plant_4_3d_jungle` | `meshes/Tropical_Plant4.glb` | grass, wet_grass, forest_undergrowth | jungle | 1 | 0.7 to 1.5 |
| `tropical_plant_5_3d` | `meshes/Tropical_Plant5.glb` | jungle_floor | - | 1 | 0.7 to 1.5 |
| `tropical_plant_5_3d_jungle` | `meshes/Tropical_Plant5.glb` | grass, wet_grass, forest_undergrowth | jungle | 1 | 0.7 to 1.5 |
| `tundra_plant_1_3d` | `meshes/Tundra_Plant1.glb` | snow, pack_ice | - | 1 | 0.2 to 0.5 |
| `tundra_plant_1_3d_arctic` | `meshes/Tundra_Plant1.glb` | hard_earth, gravel, small_rocks | arctic | 1 | 0.2 to 0.5 |
| `tundra_plant_2_3d` | `meshes/Tundra_Plant2.glb` | snow, pack_ice | - | 1 | 0.2 to 0.5 |
| `tundra_plant_2_3d_arctic` | `meshes/Tundra_Plant2.glb` | hard_earth, gravel, small_rocks | arctic | 1 | 0.2 to 0.5 |
| `tundra_plant_3_3d` | `meshes/Tundra_Plant3.glb` | snow, pack_ice | - | 1 | 0.2 to 0.5 |
| `tundra_plant_3_3d_arctic` | `meshes/Tundra_Plant3.glb` | hard_earth, gravel, small_rocks | arctic | 1 | 0.2 to 0.5 |
| `tundra_plant_4_3d` | `meshes/Tundra_Plant4.glb` | snow, pack_ice | - | 1 | 0.2 to 0.5 |
| `tundra_plant_4_3d_arctic` | `meshes/Tundra_Plant4.glb` | hard_earth, gravel, small_rocks | arctic | 1 | 0.2 to 0.5 |
| `tundra_plant_5_3d` | `meshes/Tundra_Plant5.glb` | snow, pack_ice | - | 1 | 0.2 to 0.5 |
| `tundra_plant_5_3d_arctic` | `meshes/Tundra_Plant5.glb` | hard_earth, gravel, small_rocks | arctic | 1 | 0.2 to 0.5 |
