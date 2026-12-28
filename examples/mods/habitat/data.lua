-- The habitat's data stage (docs/wiki/sdk/habitat.md#its-data): each ground word's fertility, a whole percent, for a
-- land texture whose colour the game could not read (the map reads a texture's fertility from its texels' colour
-- first; a mod may give a texture's own with sdk.define.ground_words). "rock" is the grassy hills' ground in the game's
-- lands, so it counts as average; a material with no word is average too (60)
data.habitat.grass.fertility = 100
data.habitat.sand.fertility = 10
data.habitat.rock.fertility = 60
data.habitat.mud.fertility = 50
data.habitat.snow.fertility = 0
data.habitat.ice.fertility = 0
data.habitat.soil.fertility = 70
data.habitat.water.fertility = 30
