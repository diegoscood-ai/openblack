# Making a mod: a modder's guide

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

A short, practical first page for anyone making a mod for openblack, walked through with the example mods in
`examples/mods/`. Each step names the example to copy; the details are on the SDK's other pages ([the SDK](README.md)).

## The original

Black & White has no mods; openblack's mods leave the game exactly as it is when none is switched on.

## openblack

### 1. A mod's folder

Mods live in the game's `Mods` folder, one folder each, named by the mod's id (lower case letters, digits and `_`):

```text
Mods/
  version.txt            holds 2: without it no mod is read
  enabled.txt            the mods switched on, one folder name a line (or tick them in the Escape menu's Mods tab)
  my_mod/
    mod.txt              the manifest (below)
    settings.lua         the settings stage: returns the mod's settings
    data.lua             the data stage: definitions, at start-up
    control.lua          the control stage: what the mod does in play
    scripts/             the modules the three stages `require`
    assets/              the mod's own files: models (.glb), pictures (.png, .gif), sounds (.mp3)
    replace/             files that replace the game's own of the same path
    text/                its words: text/en.txt, text/es.txt...
    tests/               its tests
    preview.png          256 x 256, shown in the Mods tab
    README.md
```

Every file but `mod.txt` may be left out; nothing else goes at the top of the folder (the loader names what it
ignores). A definition names a file of the mod by its path without the extension: `assets/boar` is `assets/boar.glb`.

A switch counts from the next start of the game. The game's log says what each mod did and why one was refused; a
refused mod is greyed in the Mods tab with the reason ([mods](mods.md)).

The quickest start is to copy `examples/mods/template` ([the folder](mods.md#make-a-mod-the-folder)).

### 2. The manifest, mod.txt

```text
# lines starting with # are notes
id: my_mod
name: My mod
description: What it does, in a sentence or two;
  a long one goes on over indented lines.
version: 1.0.0
author: Me
api: 1
requires: serapeum_library
affects: look
online: client
```

`id` is the folder's name; `api` the SDK's API level (needed once the mod has code); `requires` the mods loaded first,
whose modules it may `require` (a missing one refuses this mod; switching it on switches on a library it needs);
`affects: look` says only the look changes (drawing, sound, interface), `affects: play` (the default) that the mod
changes the game; `online` is `required` (the default), `client` (look only) or `offline`. Every key: [the
manifest](mods.md#the-manifest-modtxt).

`online: client` is only for a mod that cannot change play: a code mod with `affects: look`, or a mod replacing only
pictures, sounds and painted habitats ([online roles](online-roles.md)).

### 3. Grass

A grass mod has its pictures in `assets/` and one row of the data stage's `grass` table in its `data.lua`
(`examples/mods/grass`):

```lua
local meadow = data.grass.meadow
meadow.pictures = "a.png,b.png,c.png"
meadow.height_min = 45
meadow.height_max = 85
meadow.density = 200
```

The fields and how it is drawn are in [grass](grass.md); the Serapeum Library's two nature settings (wind, hand bend)
scale its sway.

### 4. An animal from a .glb

Model the animal on one of the original's skeletons (joints named `BW_s00_bNNN`)
and export a `.glb`; then in `data.lua` make a variant of the base animal with your mesh, and in `control.lua` make
herds of it on the land's first turn:

```lua
data.animal["my_mod:boar"] = data.copy("base:Pig", { mesh = "assets/boar", name = "Boar", fears_humans = true })
-- control.lua
sdk.on.turn(function()
  if not sdk.state.record.placed and sdk.world.land() == 1 then
    sdk.state.record.placed = true
    sdk.world.make_flock("my_mod:boar", 1860000, 2560000, 5)   -- x, z in thousandths
  end
end)
```

The original's clips move it; each vertex follows its two strongest joints ([game data](game-data.md)). With several
variants and herds by the land's words, the Serapeum Library does both: `herds.define_data(spec)` in `data.lua` makes
each variant from its `.glb`, and `herds.plan(spec)` with `herds.turn` in `control.lua` places the herds, refusing a
misspelt word at the start ([animals](animals.md)).
`animals` also shows a mod's `play` settings read in the turn (`sdk.settings.get`): each herd's size, the
herds a land, the bulls, and which lands of the five the animals are made on, every land by default (user, 2026-12-16); off Land 1 its
herds go beside the land's own flocks of their base (`kind_of` of the animals made with the land, `flock_of`,
`place_of`).

### 5. A building's look

Copy `examples/mods/example_building_upgrade` (the first Celtic house with a new model). In `data.lua`:

```lua
sdk.define.replace_mesh("BuildingCeltic1", "assets/BuildingCeltic1")            -- every one
sdk.define.building_look("BuildingCeltic1", "assets/BuildingCeltic1_moss", 30)  -- or 30 % of them
```

Only the look changes: the game keeps the original's size and states ([a building's looks](game-data.md#a-buildings-looks)).

### 6. Settings

`settings.lua` returns them, a list of tables; the player changes them on the mod's Settings page in the Mods tab:

```lua
return {
	{ id = "plants_density", type = "slider", min = 0, max = 100, step = 10, default = 100, label = "Density (%)" },
	{ id = "frame_counter", type = "choice", values = { "as the game", "shown", "hidden" }, default = "as the game" },
}
```

A setting changes the look (`affects = "look"`, the default), each player's own; one with `affects = "play"` changes
the game, so every player of an online game has it alike, and it applies from the next land. A wrong entry refuses the
mod, with a log line naming the setting. Read one with `sdk.settings.get("plants_density")` in the data or the control
stage ([settings](mods.md#settings-d22); `examples/mods/template`).

### Make a settings page

With the Serapeum Library the page is a few lines. Require it in `mod.txt` (`requires: serapeum_library`), then in `settings.lua`:

```lua
local ui = require("serapeum_library.settings")

return {
	ui.section({ id = "look", label = "Look" }),
	ui.choice({ id = "shape", values = { "plane", "cross" }, default = "plane", label = "Shape" }),
	ui.toggle({ id = "wind", default = true, label = "Wind" }),
}
```

`ui.section` starts a section, and `ui.slider`, `ui.toggle`, `ui.choice`, `ui.set` and `ui.list` take a setting's
keys with its `id`; each copies only the keys its type takes, so a misspelt key fails at once, by the setting's id.
(The plant and critter mods' ready-made pages went with their kinds on 2026-12-23.) Each label is translated by
your mod's `text/<language>.txt`, key `setting.<id>` ([translations](mods.md#translations-text)); the page goes in
sections and pages by itself ([settings](mods.md#settings-d22)).

### 7. Doing things in play

`control.lua` answers the game's events and turns: `sdk.on.turn`, `sdk.on.made`, `sdk.on.gone`, `sdk.on.day`; it
reads and acts through `sdk.world` (things, flocks, the ground, the towns' stores, a villager's job, sending a living
somewhere and hearing of its arrival) and keeps its own data in `sdk.state`, saved with the game. Its own code is in
modules under `scripts/` (`require("greeting")` is `scripts/greeting.lua` or `scripts/greeting/init.lua`), and a mod it
requires gives it modules the same way (`require("serapeum_library.land")`), run in its own state ([the API](api.md#between-mods-d17)).

### Tests

A mod's `tests/` holds `.lua` files, each returning a table of its tests by name
(`examples/mods/template/tests/greeting.lua`; [testing](testing.md)). `ModLoader_RunTests` runs them in the mod's own
state, each file in its name's order and each test in its name's order, with `sdk.test.equal(actual, expected)`, which
fails the test at its own line unless the two are equal; a file that does not load or return a table is one failed
test. The game never runs them; the SDK's own tests run the example mods' (`test/test_mod_example_mods.cpp`).

### 8. Work behind the loading screen

A mod with slow set-up work (building a table over the whole land, reading many files) does it as a load step. It runs
while the game's loading screen shows, with the step's name and count at its bottom left, never in play
([load steps](api.md#load-steps)). Cut the work into pieces: each call does one, says how far it is and returns true
at the end.

```lua
-- control.lua
local rows, next_row = 0, 0
sdk.ui.load_step("the dunes' heights", function(progress)
	if next_row == 0 then rows = 64 end
	-- one row of the work per call; the screen is drawn again between calls
	next_row = next_row + 1
	progress.done, progress.total = next_row, rows
	if next_row < rows then return false end
	next_row = 0   -- a land step runs again at the next land load: start over then
	return true
end, { phase = "land" })
```

- `phase = "land"` runs once the land and its things are made; `"camera"` once the camera is placed, before the first
  turn; `"start"` once, when the program starts.
- Keep each call short. A call over 200 ms without a frame logs a warning: the screen froze that long.
- The steps run in the mods' load order on the game's thread, so what they make never depends on how long they take.

## Grass

A grass mod declares one row of the data stage's `grass` table: its pictures, its heights and its density, and the
game draws its tufts round the camera ([grass](grass.md)). Plant kinds by their files' names were taken out on
2026-12-23; they come back through the SDK's stages.

## Pending

- A check of a mod from the command line (`--mod-check`).
