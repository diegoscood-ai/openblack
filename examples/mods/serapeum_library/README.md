# Serapeum Library

What the content mods build on. A mod writes `requires: serapeum_library` in its `mod.txt` and reaches the libraries by `require`:

```lua
local ui = require("serapeum_library.settings") -- its settings page, in settings.lua
local names = require("serapeum_library.names")  -- what a file's name says: the one naming rule and its words
local kinds = require("serapeum_library.kinds")  -- plants and critters found from its files, declared
local land = require("serapeum_library.land")    -- the land's questions, in metres
```

A library runs in the requiring mod's own Lua state, a copy of its own: nothing is shared between mods, and every
call stays deterministic. What must be shared (the kinds, the settings' values, the previews) is the engine's.

## The libraries

- `serapeum_library.settings`: the settings a `settings.lua` returns: `section`, `slider`, `toggle`, `choice`, `set`, `list`. A setting
  with `affects = "play"` changes play: every player of an online game has it alike, and it applies from the next land.
- `serapeum_library.kinds`: a plant or critter mod's kinds from the files of its `assets/` folder, by their names, and its
  settings page:
  - in `data.lua`: `kinds.listed(spec)`, `kinds.grass(spec)` or `kinds.critters(spec)`;
  - in `settings.lua`: `return kinds.listed_page(spec)`, `kinds.grass_page(spec)` or `kinds.critter_page(spec)`.

  The spec is the mod's own data: the words its names use and the numbers of each kind (`scripts/kinds/listed.lua`
  and `critters.lua` describe it).
- `serapeum_library.names`: the one naming rule, `<Biome><Ground>_<name>` (a biome word, then a ground word, either left
  out), its word lists (the SDK's, `sdk.world.words()`), and the plants', critters' and land textures' files by it.
- `serapeum_library.land`: the land's size (read from the land), what the land is at a point, and sand by the sea.

Each module one job, named by it; none of them requires another but `kinds`, which requires `names` and `settings`.

## Its settings

Nature's, each player's own, for every plant and critter mod: the drawing distance, the density, how the hand bends
the plants, the most drawn a frame, the frame rate they keep, the wind, the rivers' fresh water and how far plants grow
back around a building.

## Its shaders

`shaders/` holds the sources of the shaders the mods draw with (the plants, their models and previews, the critters).
The build compiles them into `shaders/<profile>/` beside a `version.txt`, which the game checks before it draws with
them.
