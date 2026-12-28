# Serapeum Library

What the content mods build on. A mod writes `requires: serapeum_library` in its `mod.txt` and reaches the libraries by `require`:

```lua
local ui = require("serapeum_library.settings") -- its settings page, in settings.lua
local names = require("serapeum_library.names")  -- what a file's name says: the one naming rule and its words
local land = require("serapeum_library.land")    -- the land's questions, in metres
```

A library runs in the requiring mod's own Lua state, a copy of its own: nothing is shared between mods, and every
call stays deterministic. What must be shared (the settings' values, the previews) is the engine's.

## The libraries

- `serapeum_library.settings`: the settings a `settings.lua` returns: `section`, `slider`, `toggle`, `choice`, `set`, `list`. A setting
  with `affects = "play"` changes play: every player of an online game has it alike, and it applies from the next land.
- `serapeum_library.names`: the one naming rule, `<Biome><Ground>_<name>` (a biome word, then a ground word, either left
  out), its word lists (the SDK's, `sdk.world.words()`), and the land textures' files by it.
- `serapeum_library.land`: the land's size (read from the land), what the land is at a point, and sand by the sea.

Each module one job, named by it; `textures` requires `names`, `land` and `settings`.

## Its settings

Nature's, each player's own, for the mods' grass (docs/wiki/sdk/grass.md): how strongly the wind sways it and the hand
bends it.

## Its shaders

`shaders/` holds the sources of the shaders the mods draw with (the grass, and the retextured land).
The build compiles them into `shaders/<profile>/` beside a `version.txt`, which the game checks before it draws with
them.

A mod shader that reads the land's light reads it as the land draws it, never by a sampling of its own: a thing standing
on the land (the grass's tufts, and plants and critters to come) through `land_light_at.sh`'s `LandLightAt`, and a
thing drawn as part of the land through the land pass's own interpolated light.
