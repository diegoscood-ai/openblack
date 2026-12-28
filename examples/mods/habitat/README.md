# habitat

The land's habitat map for the mods that place things (docs/wiki/sdk/habitat.md): one texel each 5 m of the land,
made from the land as it loads and kept up to date as buildings, fields and footpaths come and go. The grass mod
(and its flowers, bushes and cacti) grows by it and requires it: with this mod off, the grass does not load. A mod's
script that requires it (`requires: habitat`) reads it at a point with `sdk.habitat.at(x, z)`. It changes nothing in
the game itself.

## What it holds

- the metres to the nearest building's footprint or field, to a footpath, to fresh water and to the sea;
- the sand's share of the ground, its fertility (from its texture's colour) and its slope.

## Reading it

- A mod's script: `sdk.habitat.at(x, z)`, in the turn, the texel at a point in whole numbers (the mod requires this one).
- A mod's shader: `#include "habitat_at.sh"` (this mod's `shaders/` folder, on the mods' shaders' include path), with its
  samplers `s_habitat`, `s_habitatWater` and `s_habitatPaths` and the readers `HabitatUv`, `HabitatGround`,
  `HabitatWater` and `HabitatPaths`.

## Its data

`data.lua` gives each ground word's fertility (`data.habitat.<word>.fertility`, a whole percent): what a land texture
of that word counts as when the game could not read its colour. A texture pack gives a texture's own in its data stage
with `sdk.define.ground_words(texture, { fertility = n })`, which wins over both.

## A land's painted habitat

BW Land Studio paints a land's habitat as `<land>.habitat`, a 513 x 513 grid of its vertices (10 m apart), one byte a
channel, 0 where unpainted (the engine's own value is kept there):

| Channel | 1 to 255 means | Read as |
|---|---|---|
| WETS | how close to fresh water the ground behaves | metres to fresh water = (255 - v) x 0.25: 255 at the water's edge |
| SALT | how close to the sea | metres to the sea, the same way |
| FERT | the ground's fertility | (v - 1) / 254: 1 barren, 255 richest |
| TEMP | how cold the place is | read and kept; nothing grows by it yet |
| NOVG | a vegetation multiplier | (v - 1) / 254 of every row's cover: 1 none, 255 all |

The painted value takes the computed one's place, blended over the 15 m inside the painted border. To use one, put
the file in a mod at the land's own path, `replace/Data/Landscape/<land>.habitat`, beside nothing else: this mod, a
land pack, or a mod of your own. Of two mods giving the same land's file, the later in the load order wins; the game's
log names the file it read ("Habitat: the painted habitat ... read").

## A texture's fertility

The fertility comes from each land texture's colour. A mod may give a texture's own, in its `data.lua`:

```lua
sdk.define.ground_words("Land1_Grass_3", { fertility = 40 })   -- its name in its land's catalog, or its key
```

## Looking at it

In debug mode (`--debug`), the Mods menu's "Habitat" view (or `--habitat-view outcome|fresh|sea|fertility|slope|
buildings|coast`) paints it over the land around the camera's focus.
