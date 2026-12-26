# grass

Grass tufts over all the land round the camera (docs/wiki/sdk/grass.md): one row of the data stage's `grass` table,
drawn by the Serapeum Library's grass shaders, culled to the view. Each tuft is a cross of two planes, lit as the land
under it is, the ground's colour at its root, swayed by the game's wind and bent by the hand; none on water; fewer and
none towards the player's draw distance. Drawing only: the game plays the same with it on or off.

## Its row (data.lua)

```lua
local meadow = data.grass.meadow
meadow.pictures = "a.png,b.png,c.png" -- files of assets/, up to 3
meadow.height_min = 90                -- centimetres
meadow.height_max = 170
meadow.density = 1000                 -- tufts per 100 square metres
```

Only the first grass row is drawn for now. Placement (meadows, edges, ground types, footprints) comes later.
