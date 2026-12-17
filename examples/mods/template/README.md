# Template

A mod to start from. Copy this folder into the game's `Mods` folder, rename it to your mod's id and change what it
says. Every part of a mod: [the folder](../../../docs/wiki/sdk/mods.md#make-a-mod-the-folder).

## The folder

```
mod.txt        the manifest
settings.lua   the mod's settings, returned as a list (serapeum_library.settings)
data.lua       the data stage: hands the mod's data to the Serapeum Library, defines its kinds and variants
control.lua    the control stage: wires its modules to the game's events
scripts/       its modules: scripts/<name>.lua, or scripts/<name>/init.lua and its pieces
assets/        its own files: pictures (.png, .gif), models (.glb), sounds (.mp3)
replace/       files that replace the game's own of the same path while the mod is on
text/          its words, text/en.txt and one file a language more (text/es.txt)
tests/         its tests, each file returning its tests by name
preview.png    a 256 x 256 picture beside its row in the Mods tab
README.md      what it is, for its players
```

Every file but `mod.txt` is optional. Nothing else goes at the top of the folder.

## mod.txt

Plain `key: value` lines; a line starting with `#` is a comment, and a value can go on over indented lines.

- `id`: the folder's name, lower case English words with `_` (`my_trees`). It is how other mods, saves and the
  settings file name your mod, so keep it once published.
- `name`, `description`, `version` (`1.0.0`), `author`: what the Mods tab shows. `text/` can translate the first two.
- `api: 1`: the SDK's level it was written for.
- `requires`: the mods it needs, by id: `serapeum_library` for its libraries. Switching your mod on switches them on too.
- `affects`: `look` for this machine's look only, `play` for a mod that changes the game (it then counts from a new
  game, and saves record it).
- `online`: `client` for a look only on this machine. A data mod whose `replace/` holds anything but pictures and sounds
  (the meshes' `Data/AllMeshes.g3d`, `info.dat`, a land, a script) changes play: it says `affects: play` and no
  `online` line (so `required`); `online: client` there refuses the mod. An HD mesh pack is one: its meshes are also the
  physics' bodies and the placement's sizes.

A mistake in the file greys the mod's row in the Mods tab with the line number and why.

## Its code

- `settings.lua` returns the mod's settings, each a table made by serapeum_library.settings: `ui.toggle{ id = "say_hello", default =
  true, label = "Say hello each day" }`. A setting with `affects = "play"` changes play.
- A module returns a table and keeps no globals: `scripts/greeting/init.lua` here, with its words in
  `scripts/greeting/words.lua`; `require("greeting")` and `require("greeting.words")` find them. the Serapeum Library's libraries
  come the same way: `require("serapeum_library.settings")`.
- `control.lua` wires the greeting to the game's days (`sdk.on.day`): a line in the log each new day while the setting
  is on.
- `tests/greeting.lua` checks the greeting's line.

## text/

`key = words` lines, one file a language: `text/en.txt` is the one every other falls back to, `text/es.txt` is used
when the game's language is Spanish. `name` and `description` replace the manifest's; `setting.<id>` is a setting's
label.

## En español

Un mod para empezar: copia esta carpeta en la carpeta `Mods` del juego, cámbiale el nombre por el id de tu mod y
cambia lo que dice. `mod.txt` es el manifiesto; `settings.lua` devuelve los ajustes; `data.lua` y `control.lua` solo
conectan los módulos de `scripts/`; tus archivos van en `assets/`; `text/es.txt` traduce el nombre, la descripción y
las etiquetas; `tests/` guarda sus pruebas.
