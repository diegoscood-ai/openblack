# Your first mod on the Serapeum Library

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

A step-by-step walk through a small grass mod built from the template (`examples/mods/template`): its folder, its
manifest, a row of the grass table from a picture, its settings, a test, and what to read when something is refused.
Spanish: [first-mod.es.md](first-mod.es.md). The full pages: [the guide](guide.md), [mods](mods.md), [the API](api.md),
[libraries](libraries.md), [grass](grass.md).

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
  settings.lua       the settings
  data.lua           the data stage: what the mod adds
  control.lua        the control stage: the template's greeting each day
  scripts/greeting/  the template's own module, required as "greeting"
  assets/Meadow_grass_1_2P.png the tufts' picture
  tests/greeting.lua your tests
  text/en.txt, text/es.txt     the words the Mods tab shows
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

### 3. The grass, in data.lua

The grass is one row of the data stage's `grass` table, set one field at a time as any data row:

```lua
local meadow = data.grass.meadow
meadow.pictures = "Meadow_grass_1_2P.png" -- files of the mod's assets/, up to 3
meadow.height_min = 45                     -- centimetres, 5 to 500
meadow.height_max = 85
meadow.density = 200                       -- tufts per 100 square metres, 1 to 6400
```

The game draws its tufts over all the land round the camera, none on water, swayed by the wind and bent by the hand
as the Serapeum Library's nature settings say. Only the first grass row of all the mods is drawn for now; an unknown
field or a value out of its range is said in the log, one line each, and left out ([grass](grass.md)). Plant kinds
made from pictures were taken out on 2026-12-23 and come back through the SDK's stages.

### 4. The settings

`settings.lua` returns the mod's settings, which the Mods tab shows on its Settings page. The template's one is a
switch:

```lua
local ui = require("serapeum_library.settings")
return {
	ui.toggle({ id = "say_hello", default = true, label = "Say hello each day" }),
}
```

A mod reads its values by `sdk.settings.get("say_hello")` ([settings](mods.md#settings-d22)); the library also makes
`section`, `slider`, `choice`, `set` and `list` entries ([libraries](libraries.md)). The labels' words go in
`text/en.txt` and `text/es.txt` as `setting.<id> = ...`.

### 5. A test

A file of `tests/` returns a table of functions; `sdk.test.equal(actual, expected)` fails one with its file and line:

```lua
local greeting = require("greeting")
return {
	a_day_has_its_line = function()
		sdk.test.equal(greeting.line(3), "Hello from the template mod, on day 3")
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
