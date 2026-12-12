# Making a mod: a modder's guide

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
    mod.lua              the manifest (below)
    data.lua             the data stage: definitions, at start-up
    control.lua          the control stage: what the mod does in play
    preview.png          256 x 256, shown in the Mods tab
    meshes/  textures/   the mod's own models (.glb) and pictures (.png)
    scripts/             modules data.lua and control.lua `require`
    README.md  INSTALL.md
```

A switch counts from the next start of the game. The game's log says what each mod did and why one was refused; a
refused mod is greyed in the Mods tab with the reason ([mods](mods.md)).

### 2. The manifest, mod.lua

```lua
return {
  id = "my_mod",               -- the folder's name
  name = "My mod",
  version = "1.0.0",
  author = "Me",
  api = 1,                     -- the SDK's API level
  requires = { "grass" },      -- loaded first; a missing one refuses this mod
  changes_play = false,        -- only the look: drawing, sound, interface
  online = "client",           -- "required" (the default), "client" (look only) or "offline"
}
```

`online = "client"` is only for a mod that cannot change play: a code mod with `changes_play = false`, or a data mod
overriding only pictures and sounds ([online roles](online-roles.md)).

### 3. Plants, through grass

Copy `examples/mods/plantas_naturales`: require `grass`, and define each kind in `data.lua`:

```lua
sdk.define.plant("grass_1", {
  texture = "textures/grass_1",          -- or mesh = "meshes/Fern"
  ground = { "grass", "wet_grass" },     -- the grounds it grows on (plants.md lists them)
  near = { "coast" },                    -- optional conditions
  density = 14,                          -- plants a 10 m cell
  size = { 300, 700 },                   -- height in thousandths of a metre
  lay = "upright",                       -- or "ground" for footprints, shells, stones
})
```

The player sets the distance, density and the hand's bend in grass's settings ([plants](plants.md)).

### 4. An animal from a .glb

Copy `examples/mods/animales_nuevos`. Model the animal on one of the original's skeletons (joints named `BW_s00_bNNN`)
and export a `.glb`; then in `data.lua` make a variant of the base animal with your mesh, and in `control.lua` make
herds of it on the land's first turn:

```lua
data.animal["my_mod:boar"] = data.copy("base:Pig", { mesh = "meshes/boar", name = "Boar", fears_humans = true })
-- control.lua
sdk.on.turn(function()
  if not sdk.state.record.placed and sdk.world.land() == 1 then
    sdk.state.record.placed = true
    sdk.world.make_flock("my_mod:boar", 1860000, 2560000, 5)   -- x, z in thousandths
  end
end)
```

The original's clips move it; each vertex follows its two strongest joints ([game data](game-data.md)).

### 5. A building's look

Copy `examples/mods/example_building_upgrade` (the first Celtic house with a new model). In `data.lua`:

```lua
sdk.define.replace_mesh("BuildingCeltic1", "meshes/BuildingCeltic1")            -- every one
sdk.define.building_look("BuildingCeltic1", "meshes/BuildingCeltic1_moss", 30)  -- or 30 % of them
```

Only the look changes: the game keeps the original's size and states ([a building's looks](game-data.md#a-buildings-looks)).

### 6. Settings

Declare them in `data.lua`; the player changes them on the mod's Settings page in the Mods tab:

```lua
setting "plants_density" { type = "slider", min = 0, max = 100, step = 10, default = 100, label = "Density (%)" }
setting "frame_counter" { type = "choice", values = { "as the game", "shown", "hidden" }, default = "as the game" }
```

`local` settings (the default) are each player's; `play` settings are fixed as a game starts and saved with it. Read
one with `sdk.settings.get("plants_density")` ([settings](mods.md#settings-d22); `examples/mods/display_options`).

### 7. Doing things in play

`control.lua` answers the game's events and turns: `sdk.on.turn`, `sdk.on.made`, `sdk.on.gone`, `sdk.on.day`; it
reads and acts through `sdk.world` (things, flocks, the ground, the towns' stores, a villager's job, sending a living
somewhere and hearing of its arrival) and keeps its own data in `sdk.state`, saved with the game. A mod calls a
framework mod it requires through `sdk.mods.get` ([the API](api.md)).

## Pending

- A template folder to copy, and a check of a mod from the command line (`--mod-check`).
