-- The data stage: the grass, one row of the grass table (docs/wiki/sdk/grass.md). Its pictures are files of assets/,
-- the tufts' height is in centimetres and their density in tufts per 100 square metres. Drawn over all the land round
-- the camera, none on water, until placement exists
local meadow = data.grass.meadow
meadow.pictures = "MeadowGrass_grass_sample_2P.png,SavannaGrass_dry_grass_sample_1P.png,tall_grass_sample_1P.png"
meadow.height_min = 90
meadow.height_max = 170
meadow.density = 1000
