# grass

The plants' framework mod. It switches on nothing by itself: the engine draws the plants that the mods requiring it
define, and this mod gives the player four `local` settings in its page of the Mods tab: the drawing distance
(`plants_distance`, metres), the density (`plants_density`, percent), and how the hand bends the plants near it, away
from it and along its movement before they spring back: within what distance (`plants_bend_radius`, metres, 0 for none)
and how strongly (`plants_bend_strength`, percent).

## How a plant mod registers its kinds

A mod that has `requires = { "grass" }` in its `mod.lua` defines each plant kind in its `data.lua`:

```lua
sdk.define.plant("grass_1", {
  texture = "textures/grass_1",        -- its sprite, the mod's textures/grass_1.png, or
  mesh = "meshes/Forest_Fern1",         -- its model, the mod's meshes/Forest_Fern1.glb
  ground = { "grass", "wet_grass" },    -- the grounds it grows on
  near = { "coast" },                   -- optional: only cells of these conditions
  density = 40,                         -- plants a cell (10 m across) at full density
  size = { 300, 700 },                  -- its height from and to, thousandths of a metre
})
```

The grounds are the game's terrain materials (`deep_water`, `shallow_water`, `river_mud`, `wet_earth`, `earth`,
`hard_earth`, `sand`, `wet_sand`, `gravel`, `wet_gravel`, `small_rocks`, `small_rocks_in_shallow_water`,
`small_loose_rocks_on_solid_rock`, `large_rocks`, `solid_rock`, `wet_solid_rock`, `unstable_solid_rock`, `grass`,
`wet_grass`, `dry_grass`, `rushes`, `ferns`, `corn`, `scrub`, `heather`, `forest_undergrowth`, `snow`, `pack_ice`,
`solid_ice`, `snowy_mountain_tops`, `pavement`, `wet_pavement`, `jungle_floor` and the rest of docs/wiki/sdk/plants.md).
The conditions are `water`, `coast`, or a cell's ambient type (`sea`, `fresh_water`, `coastal`, `jungle`, `arctic`,
`desert`, `countryside`, `swamp`, `running_water`); a kind with some grows only where one of them holds.

Each mod's scripts run in a Lua state of their own, so a plant mod calls the engine's `sdk.define.plant` itself (the
kind's files are its own); this mod's part is the settings every plant mod shares, and the list of the kinds.

## Its API, for the mods built on the plants

A mod that requires `grass` reaches its exported functions through `sdk.mods.get("grass")`; they run in this mod's
state and take and give plain data (docs/wiki/sdk/api.md#between-mods-d17):

```lua
local grass = sdk.mods.get("grass")
-- a plant mod, after each sdk.define.plant, makes the kind known; it gives the kind's id, "<mod>:<name>"
grass.register({ mod = sdk.id, name = "grass_1", ground = { "grass", "wet_grass" }, near = {} })
-- any mod: the kinds on a ground, and every kind
local on_sand = grass.by_ground("wet_sand")   -- { "plantas_naturales:beach_alge_1", ... }
for _, kind in ipairs(grass.kinds()) do print(kind.id, kind.mod, kind.name) end
```
