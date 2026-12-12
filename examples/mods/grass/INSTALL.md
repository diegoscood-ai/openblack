# Installing `grass`

`grass` is the plants' framework mod. It has no files of the user's, only its own scripts.

## What to copy where

1. Copy this folder, `examples/mods/grass`, whole into the game's mods folder as `bin/Mods/grass` (`mod.lua`,
   `data.lua` and this file; `README.md` may come too).
2. `bin/Mods/version.txt` must hold `2`, the mod loader's version. Without it no mod is read, and the game's log says so.

## Which switches are on

- Switch `grass` on, either:
  - in `bin/Mods/enabled.txt`, one folder name a line: `grass`; or
  - in the game, on the Escape menu's fourth tab, Mods: tick `grass`.
- A switch counts from the next start of the game.
- `grass` alone draws nothing. Switch `plantas_naturales` on too (its INSTALL.md).

## What you should see

- The Mods tab lists `Grass 1.0.0 (openblack)`, not greyed. Its Settings button opens four sliders:
  - the drawing distance (60 m);
  - the density (100 %);
  - the hand's bend radius (3 m);
  - the hand's bend strength (100 %).
- A change applies at once, and is kept in your profile's `mods_config/grass.txt`.
- The game's log has the line `ModLoader: ... mods with scripts` with at least 1.
- If a mod that requires `grass` is on while `grass` is off, that mod's row is greyed with
  "refused, it requires grass, which is not switched on".
