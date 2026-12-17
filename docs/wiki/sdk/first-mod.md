# Your first mod on the Serapeum Library

## Summary

A step-by-step walk through a small plant mod built from the template (`examples/mods/template`): its folder, its
manifest, a settings page with a preset and an objects panel, a plant from a picture, a test, and what to read when
something is refused. Spanish: [first-mod.es.md](first-mod.es.md). The full pages: [the guide](guide.md),
[mods](mods.md), [the API](api.md), [libraries](libraries.md), [plants](plants.md).

## The original

The original has no mods. Everything here is openblack's, and it runs only with the mod loader and the mod switched
on.

## openblack

### 1. The folder

Copy `examples/mods/template` into the game's `Mods/` folder and rename it to your mod's id, for example `my_meadow`
(lower case letters, digits and `_`). Keep only what you need:

```
Mods/my_meadow/
  mod.txt            the manifest
  settings.lua       the settings page
  data.lua           the data stage: what the mod adds
  scripts/spec.lua   your own module, required as "my_meadow.spec" (the mod's id, then the file)
  assets/Meadow_grass_1_2P.png the plant's picture
  tests/spec.lua     your tests
  text/en.txt, text/es.txt     the words the page shows
```

### 2. mod.txt

```
id: my_meadow
name: My meadow
version: 1.0.0
api: 1
requires: serapeum_library
affects: look
online: client
```

`api` is the SDK's level; a mod with scripts and another level is refused. `affects: look` says it only changes the
drawing; the SDK then refuses it every call that changes play, so it may be used alone online (`online: client`). A
mod that changes play says `affects: play` (see [mods](mods.md#the-manifest-modtxt)).

### 3. The plant, in data.lua

The picture's name says what it is: `<Words>_<name>_<N>P.png`, its words first (`Meadow`), then its own name, then
its planes (`2P`, two crossed planes). In `scripts/spec.lua`, the table of kinds (`serapeum_library.kinds.listed`):

```lua
return {
	group = "meadow",                                      -- the settings' group its kinds are in
	kinds = {
		-- a file named <Words>_grass_<more>_<N>P.png is this kind: 4 a cell at Normal, 0.6 to 1.2 m, on meadow grass
		{ word = "grass", density = 4, size = { 600, 1200 }, biomes = { "meadow" }, grounds = { "grass" } },
	},
}
```

and `data.lua`:

```lua
require("serapeum_library.kinds").listed(require("my_meadow.spec"))
```

The picture is one kind, `my_meadow:meadow_grass_1`; more pictures of grass share its numbers. A name whose words mean
nothing, or that names no kind of the table, is printed as `left out` with why ([libraries](libraries.md), [plants](plants.md)).

### 4. The settings page

`settings.lua` returns the page. A preset sets other settings at once, and an objects panel shows the mod's kinds as
rows with their thumbnails:

```lua
local ui = require("serapeum_library.settings")
return {
	ui.preset({ id = "preset", values = { "sparse", "normal", "lush" }, default = "normal",
	            presets = { sparse = { all_density = 50 }, lush = { all_density = 150 } } }),
	ui.slider({ id = "all_density", min = 0, max = 200, step = 10, default = 100, label = "Amount (%)" }),
	ui.objects({ id = "kinds", items = { "meadow_grass_1" }, preview = "plant",
	             pictures = { meadow_grass_1 = "assets/Meadow_grass_1_2P.png" },
	             fields = { enabled = { type = "toggle", default = true, label = "Shown" } } }),
}
```

`all_density` is the mod's own amount, and `<list>.<kind>.enabled` a kind's switch, as the engine reads them
([settings](mods.md#settings-d22)). The labels' words go in `text/en.txt` and `text/es.txt` as
`setting.<id> = ...`.

### 5. A test

A file of `tests/` returns a table of functions; `sdk.test.equal(actual, expected)` fails one with its file and line:

```lua
local spec = require("my_meadow.spec")
return {
	grass_is_four_a_cell = function()
		sdk.test.equal(spec.kinds[1].density, 4)
	end,
}
```

The tests run in a fresh state of the mod, in openblack's test run (`ModLoader_RunTests`; [mods](mods.md)).

### 6. When something is refused

Start the game, open the Escape menu's Mods tab: your mod's row has a sign. ✅ runs; ⚠️ waits for a restart (or a play
setting for the next land); ⛔ cannot run, the pointer over it says why ("Missing: serapeum_library", a refused file,
the first error). A click on the sign, or the Debug button, opens the panel of every mod's errors and warnings, with
`Export`. At every start the game also writes `<profile>/mods_report.txt`: "all mods OK", or each mod's status, its
errors and warnings, and the loader's last 40 lines ([the mods report](mods.md#the-mods-report)).

## Pending

None.
