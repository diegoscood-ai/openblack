# grass

Grass tufts over the land round the camera (docs/wiki/sdk/grass.md): rows of the data stage's `grass` table, drawn by
the Serapeum Library's grass shaders, culled to the view. Each tuft is a cross of two planes, lit as the land under it
is, the ground's colour at its root, swayed by the game's wind and bent by the hand; none on water, buildings, fields,
sand or cliffs; fewer and none towards the player's draw distance. Drawing only: the game plays the same with it on or
off.

## Its rows (data.lua)

```lua
local meadow = data.grass.meadow       -- no likes: the catch-all, wherever no other row grows
meadow.pictures = "a.png,b.png,c.png"  -- files of assets/, up to 3
meadow.height_min = 108                -- centimetres
meadow.height_max = 204
meadow.density = 800                   -- tufts per 100 square metres

local reeds = data.grass.reeds         -- likes: where they keep it
reeds.pictures = "tall.png"
reeds.height_min = 130
reeds.height_max = 240
reeds.density = 800
reeds.fresh_max = 4                    -- metres to fresh water
reeds.sea_min = 20                     -- metres from the sea
reeds.sand_max = 20                    -- sand's share, percent
reeds.slope_max = 20                   -- degrees
```

Likes: `fresh`, `sea` (metres), `sand`, `fertility` (percent) and `slope` (degrees), each with `_min` or `_max`; a
missing one means any. One row without likes (the catch-all), up to three with them, in their order.

```lua
local daisies = data.grass.daisies     -- an over row: sparse, over the others, which stay
daisies.pictures = "white_1.png,white_2.png,white_3.png"
daisies.over = 1
daisies.height_min = 110
daisies.height_max = 170
daisies.density = 20                   -- a few, against the meadow's 800
daisies.fertility_min = 60             -- percent
-- cactus.on_sand = 1                  -- an over row that grows on sand too
```

Up to seven over rows; where several like the same ground they split it, in patches of each. The example's rows: the
meadow; at fresh water cattails (0-3 m), plumed reeds (2-8 m) and tall wet meadow grass (6-20 m); and over them
poppies, daisies, violets and dandelions on fertile ground, dry bushes on rocky slopes and poor ground, and cacti in
the desert. Every number is a look; the pictures are the user's own.
