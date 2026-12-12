# Installing `animales_nuevos`

The user's boar, deer and bull in Land 1. The three models were checked on 2026-12-11: they are in `user_files/mod_economia/assets/`.

## What to copy where

1. Copy this folder, `examples/mods/animales_nuevos`, into the game's mods folder as `bin/Mods/animales_nuevos`
   (`mod.lua`, `data.lua`, `control.lua` and `scripts/kinds.lua`).
2. Make `bin/Mods/animales_nuevos/meshes/` and copy into it, renamed:

   | From `user_files/mod_economia/assets/2_Natural_Economy_Mod/1_Animals/` | To `meshes/` |
   |---|---|
   | `Boar/BW_Mesh_028_AnimalPig1_RIG.glb` | `boar.glb` |
   | `Deer/BW_Mesh_019_AnimalHorse1_RIG.glb` | `deer.glb` |
   | `Bull/BW_Mesh_016_AnimalBull1_RIG.glb` | `bull.glb` |

3. `bin/Mods/version.txt` holds `2`.

## Which switches are on

- Switch `animales_nuevos` on, either:
  - in `bin/Mods/enabled.txt`; or
  - in the Escape menu's Mods tab.
- A switch counts from the next start.
- It changes the game (`changes_play`): start a new game of Land 1. A saved game made without it loads with a question
  naming it as added.

## What you should see, and where in Land 1

On the land's first turn the mod makes its herds, once (its record keeps that it did, so a loaded game makes no more).
The game's log has, for each herd, a line such as `5 animales_nuevos:boar at 1860, 2560`, then `1 bulls among the cows`:
Land 1 has one herd of cows (its ten cows, made by its script near 1687, 2490), and the mod gives a herd one bull.
Where to look (x and z in the game's units; with `--debug` the camera's place is shown in the corner):

- **Boars**, herds of 5, drawn with the boar's model on the pig's skeleton and clips: near 1860, 2560; 1700, 2440; and
  2470, 2660.
- **Deer**, herds of 4, on the horse's skeleton and clips: near 1980, 3040; 2540, 2750; and 1620, 2530.
- **The bull**: one in Land 1's cow herd, near 1687, 2490, beside a cow, with the cow's clips. The mod would give a
  bull to each of up to two cow herds; Land 1 has only the one.

They live as their base animals do (they graze, wander and follow their herd). In the Mods tab the mod's row is not
greyed. The log says, for each model, `animales_nuevos:boar: animales_nuevos:meshes/boar imported`; a missing or
wrong one says `not imported: ...; it looks as its base`, and that animal is drawn as its base animal.
