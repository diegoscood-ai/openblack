-- The data stage: the grass, rows of the grass table (docs/wiki/sdk/grass.md). Their pictures are files of assets/,
-- the tufts' height is in centimetres and their density in tufts per 100 square metres. A row with no likes grows
-- wherever no other row does (the catch-all); a row with likes grows where they keep it (docs/wiki/sdk/grass.md#placement):
-- metres to fresh water and to the sea, the sand's share and the fertility in percent and the slope in degrees, each
-- with _min or _max. An over row (over = 1) grows sparse over the others, which stay. Every number below is a look for
-- the user to judge in play (2026-12-27); the pictures are the user's own
local meadow = data.grass.meadow
meadow.pictures = "MeadowGrass_grass_sample_2P.png,SavannaGrass_dry_grass_sample_1P.png,tall_grass_sample_1P.png"
meadow.height_min = 108
meadow.height_max = 204
meadow.density = 800
-- the bank of fresh water, from its edge back: cattails, then plumed reeds, then tall wet meadow grass (their ends
-- overlap, eased, so the bank grades from one to the next); 20 m or more from the sea, off sand, on gentle slopes
local cattails = data.grass.cattails
cattails.pictures = "Wetland_cattail_1.png,Wetland_cattail_2.png,Wetland_cattail_3.png"
cattails.height_min = 120
cattails.height_max = 200
cattails.density = 800
cattails.fresh_max = 3
cattails.sea_min = 20
cattails.sand_max = 20
cattails.slope_max = 20
local plumed_reeds = data.grass.plumed_reeds
plumed_reeds.pictures = "Wetland_plumed_reed_1.png,Wetland_plumed_reed_2.png,Wetland_plumed_reed_3.png"
plumed_reeds.height_min = 140
plumed_reeds.height_max = 230
plumed_reeds.density = 800
plumed_reeds.fresh_min = 2
plumed_reeds.fresh_max = 8
plumed_reeds.sea_min = 20
plumed_reeds.slope_max = 25
local wet_meadow = data.grass.wet_meadow
wet_meadow.pictures = "Meadow_tall_grass_1.png,Meadow_tall_grass_2.png,Meadow_tall_grass_3.png"
wet_meadow.height_min = 130
wet_meadow.height_max = 240
wet_meadow.density = 800
wet_meadow.fresh_min = 6
wet_meadow.fresh_max = 20
wet_meadow.sea_min = 20
-- flowers over the meadow on fertile ground, their heads above most of it, each colour where it fits: poppies on the
-- dry side, violets on the moist side, daisies and dandelions (the most) in any fertile meadow
local poppies = data.grass.poppies
poppies.pictures = "Meadow_flower_red_1.png,Meadow_flower_red_2.png,Meadow_flower_red_3.png"
poppies.over = 1
poppies.height_min = 110
poppies.height_max = 170
poppies.density = 10
poppies.fertility_min = 60
poppies.fresh_min = 20
local daisies = data.grass.daisies
daisies.pictures = "Meadow_flower_white_1.png,Meadow_flower_white_2.png,Meadow_flower_white_3.png"
daisies.over = 1
daisies.height_min = 110
daisies.height_max = 170
daisies.density = 20
daisies.fertility_min = 60
local violets = data.grass.violets
violets.pictures = "Meadow_flower_purple_1.png,Meadow_flower_purple_2.png,Meadow_flower_purple_3.png"
violets.over = 1
violets.height_min = 110
violets.height_max = 170
violets.density = 10
violets.fertility_min = 50
violets.fresh_max = 30
local dandelions = data.grass.dandelions
dandelions.pictures = "Meadow_flower_yellow_1.png,Meadow_flower_yellow_2.png,Meadow_flower_yellow_3.png"
dandelions.over = 1
dandelions.height_min = 110
dandelions.height_max = 170
dandelions.density = 30
dandelions.fertility_min = 50
-- dry bushes, very few: on rocky slopes, and a few more on dry poor ground
local rocky_bush = data.grass.rocky_bush
rocky_bush.pictures = "Desert_dry_bush_1.png,Desert_dry_bush_2.png,Desert_dry_bush_3.png"
rocky_bush.over = 1
rocky_bush.height_min = 40
rocky_bush.height_max = 90
rocky_bush.density = 4
rocky_bush.slope_min = 30
local dry_bush = data.grass.dry_bush
dry_bush.pictures = "Desert_dry_bush_1.png,Desert_dry_bush_2.png,Desert_dry_bush_3.png"
dry_bush.over = 1
dry_bush.height_min = 40
dry_bush.height_max = 90
dry_bush.density = 15
dry_bush.fertility_max = 40
-- cacti in the desert: poor ground far from fresh water, sand too
local cactus = data.grass.cactus
cactus.pictures = "Desert_cactus_1.png,Desert_cactus_2.png,Desert_cactus_3.png"
cactus.over = 1
cactus.on_sand = 1
cactus.height_min = 80
cactus.height_max = 200
cactus.density = 8
cactus.fertility_max = 20
cactus.fresh_min = 40
