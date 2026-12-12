# Installing `plantas_naturales`

The user's natural plants, drawn over the land by its ground. It needs `grass` (install that first, its INSTALL.md).
All 80 kinds' files were checked on 2026-12-11: every name this mod's `data.lua` uses is in `user_files/mod_hierbas/2_Plants_Mod/`.

## What to copy where

1. Copy this folder, `examples/mods/plantas_naturales`, into the game's mods folder as `bin/Mods/plantas_naturales`.
2. Make `bin/Mods/plantas_naturales/textures/` and copy into it, with the same names:
   - every `.png` of `user_files/mod_hierbas/2_Plants_Mod/Plants/Plantas_sprites/` (27 files: `grass_1.png`...
     `yellow_flower_3.png`);
   - every `.png` of `user_files/mod_hierbas/2_Plants_Mod/Beach/` (12 files: `beach_alge_1.png`... `beach_stones.png`;
     not `crab.gif`).
3. Make `bin/Mods/plantas_naturales/meshes/` and copy into it every `.glb` of
   `user_files/mod_hierbas/2_Plants_Mod/Plants/3d/` (21 files), with the same names but one:
   `Tropical_Flower1.1.glb` becomes `Tropical_Flower1_1.glb`, because a name has no dot.
4. Do not copy `Buterfly/` or `crab.gif`: animated sprites are not read yet.

## Which switches are on

- Switch on both `grass` and `plantas_naturales`, either:
  - in `bin/Mods/enabled.txt`, one folder name a line; or
  - in the Escape menu's Mods tab.
- A switch counts from the next start.
- The load order puts `grass` first, whatever the folders' names.

## What you should see, and where in Land 1

- The Mods tab lists both mods, neither greyed, and the game's log says `80 plant kinds`.
- Each kind whose file is missing or wrongly named is left out, with one log line naming it: look for
  `the plant is left out` in the game's log.
- In Land 1, bring the camera down near the ground, within 60 m (the drawing distance in `grass`'s settings).
  You should see:
  - on the grass about the first village and the temple: grass, tall grass, clover and flowers (sprites, and the 3D
    flowers);
  - by the river and the lake shores: rushes and water plants;
  - on the beaches: algae, shells, starfish, stones and footprints on the wet sand by the sea; coral in the shallow water;
  - in the forests: ferns.
- Move the hand low over grass: the plants near it lean away from it and along its movement, then stand up again.
- The plants never change the game. They are drawn only, never saved, and the same each time you come back.
- With the debug bar (`--debug`), the View menu's "Mods' Plants" switch hides and shows them.
- The README's table lists each kind's grounds; edit `data.lua`'s line of a kind to change where it grows.
