# Mods: layout, manifest and load order

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

Every mod has the same folder, named by its mod id. Its one manifest is `mod.txt`, plain `key: value` lines that
anyone can read and write (user, 2026-12-13); everything else a modder writes is Lua: `settings.lua` returns the mod's
settings, `data.lua` builds the mod's data, `control.lua` answers the game's events, and the modules they require are
in `scripts/` ([architecture](architecture.md)). The mod's own files are in `assets/`, and the files that replace the
game's own in `replace/`. Everything a mod adds is named `<modid>:<name>`; the original's things are
`base:`. The switched-on mods load in one order, dependencies first, and a later mod sees an earlier mod's edits. The
Mods page is a tab of its own in the game's Escape menu, with each mod's preview, name, version, author and switch,
and its settings.

## The original

No mods; see [the SDK](README.md#the-original).

## openblack

### A mod's folder (D14)

```text
Mods/
  version.txt              the mods folder's version (k_ModLoaderVersion, 2)
  enabled.txt              the switched-on mods, one folder a line
  greener_grass/           the folder is the mod's id
    mod.txt                the manifest: key: value lines (below)
    settings.lua           the settings stage: returns the list of the mod's settings
    data.lua               the data stage: definitions only
    control.lua            the control stage: events and hooks
    scripts/               the modules the stages require (.lua files, in sub-folders too)
    assets/                the mod's own files: pictures (.png, animated .gif), models (.glb, and a modular
                           model's .json catalog), sounds (.mp3), a retexture's catalogs (.tsv)
    replace/               files that replace the game's files of the same path while the mod is on
    text/                  the mod's texts, one plain text file a language (text/en.txt, text/es.txt; below)
    tests/                 the mod's tests, .lua files each returning a table of tests (testing.md)
    preview.png            a square picture, 256 x 256; another size is shown scaled, with a line
    README.md              the mod's notes for its players
    cache/                 made by the game: what it keeps compressed for a retexture mod
    shaders/               the Serapeum Library's: the sources and builds of the shaders the mods draw with
```

- Every file but `mod.txt` may be left out. A mod with no `settings.lua`, `data.lua` or `control.lua` is a data mod
  (its `replace/` files only); one with any of them is a code mod, and its `mod.txt` names its `api`.
- **Each thing has one place, checked** (the loader's lines on the Mods page and in the log; the thing ignored, the mod
  still loads):
  - at the top of the folder, only the names above (`mod_loader::LayoutProblems`): a `.lua` file other than the three
    stages says `helpers.lua: code goes in scripts/ (only settings.lua, data.lua and control.lua at the root), ignored`,
    so a `mod.lua` at the root is reported and never read; any other name is `unknown <name>, ignored`;
  - `scripts/` and `tests/` hold `.lua` files, and `assets/` `.png`, `.gif`, `.glb`, `.json`, `.mp3` and `.tsv` files,
    in sub-folders too, the case of the extension ignored (`mod_loader::FolderFileProblems`);
  - `text/` holds `<language>.txt` files whose lines read ([translations](#translations-text)).
- **A mod names its own files** by their path in its folder without the extension: `assets/` then names of letters,
  digits, `_` and `-` joined by `/` (`assets/fern`, `assets/boar`; `mod_loader::IsAssetFile`). A definition naming a
  file outside `assets/`, or with an extension, is refused with an error naming it.

### Make a mod: the folder

The template, `examples/mods/template`, is a complete mod to copy: rename its folder to your mod's id, set `id:` in
its `mod.txt` to the same, and change what it says. Its tree, with what each file is for:

```text
Mods/template/
  mod.txt                 the manifest: id, name, description, version, author, api, requires, affects, online, license
  settings.lua            the settings stage: one toggle, made with serapeum_library.settings
  data.lua                the data stage: none in the template (a content mod hands its data to the Serapeum Library here)
  control.lua             the control stage: a line in the log each new day while the setting is on
  scripts/
    greeting/init.lua     a module that is a folder: `require("greeting")`
    greeting/words.lua    its piece: `require("greeting.words")`
  tests/
    greeting.lua          a test file, returning its tests by name
  text/
    en.txt                name, description and setting.say_hello in English
    es.txt                the same in Spanish (a game whose Country.txt says es)
  README.md               what the mod does, for its players
```

A mod with models, pictures, sounds or replacements adds their folders beside these:

```text
  preview.png             256 x 256, on the mod's row of the Mods tab (without it, a default picture)
  assets/fern.glb         a model, named assets/fern in the mod's definitions
  assets/fern.png         a picture, named the same way
  assets/moth.gif         an animated picture (a critter's)
  assets/crickets.mp3     a sound (an ambience's)
  replace/Data/...        a file of the game's replaced, at the game's own path (pictures, sounds and .habitat for a client mod; AllMeshes.g3d or any other file is play)
```

A file under `replace/` may also be new: a land of a mod's own is its script under
`replace/Scripts/Playgrounds/`, its `.lnd` (and `.habitat`) under `replace/Data/Landscape/`, and the skirmish box lists
it beside the game's lands (a mod's of the same name in place of the game's).

The template is loaded by the example mods' tests (`test/test_mod_example_mods.cpp`): its folder must report nothing
and its day line must come.

### The manifest: mod.txt

`mod.txt` is the only manifest: every mod has one, a data mod's too.

```text
# Greener Grass: thicker grass on the green land
id: greener_grass
name: Greener Grass
description: Grass on the green land, thicker near water.
  A long description goes on over the indented lines after it.
version: 1.2.0
author: Someone
api: 1
requires: serapeum_library >= 2.0
load_after: other_trees
affects: look
online: client
website: https://example.org/greener_grass
license: CC-BY-4.0
```

- One `key: value` a line (keys of lower case letters and `_`); spaces around both are dropped. A value goes on over
  the indented lines after it, joined with one space. Blank lines and lines starting with `#` are left out. Only the
  first `:` splits, so a value may hold one (`name: Example: the boar`).
- `id` and `name` are needed; `api` is needed for a code mod (one with `settings.lua`, `data.lua` or `control.lua`):
  without it, or with another level than the game's, the mod is refused (`its scripts are written for the SDK's API
  level 0, the game's is 1`). The rest may be left out.
- A key given twice, or a value of the wrong form, refuses the mod with the reason, its line and what it must be:
  `mod.txt line 3: api must be a whole number from 1, not "one"` (`mod_loader::ReadModTxt`); a missing `id` or `name`
  says what the line is. A key the loader does not know is a warning on the Mods page and in the log
  (`mod.txt line 9: unknown key changes_play, ignored`).
- **A mod whose manifest does not read is still listed** (the user's, 2026-12-13): by its folder's name, greyed as a
  refused mod with `its manifest does not read: ` and the reason after its name, switched on or not, so its author
  sees it on the Mods page. A manifest naming another id than its folder's is the same
  (`its id someone_else is not its folder's name, other`). Such a mod never loads, and the mods that require it are
  refused with it. A folder with no manifest at all is no mod and is not listed.

| Key | Meaning |
|---|---|
| `id` | the mod's id (below); it must be the folder's name |
| `name`, `description`, `version`, `author` | shown on the Mods page; `version` is `major.minor.patch`; `text/` may translate the first two |
| `website`, `license` | the mod's page and licence, shown on the Mods page |
| `api` | the SDK's API level the mod's scripts are written for, a whole number from 1; a code mod of another level is refused |
| `library` | `yes` for a library, a mod other mods build on ([libraries](#libraries)); `no` (or `true`/`false`) |
| `requires` | ids, separated by commas, each with an optional range (`serapeum_library >= 1.0, render_plus`); a missing or out of range one refuses this mod; their modules and texts are reached by id ([modules](#modules-between-mods)) |
| `load_after`, `load_before` | ids, separated by commas, to load around when they are switched on; no error when they are not |
| `affects` | `look` for this machine's look only, `play` for a mod that changes the game; no line is `play` ([visual or in play](game-data.md#replaced-meshes-visual-or-in-play)). A `look` mod's play calls refuse ([the sandbox](sandbox-and-determinism.md#random-numbers)) |
| `online` | `required` (the default), `client` (this machine's look only: refused if it has scripts and `affects: play`, or if it replaces anything but pictures, sounds and painted habitats) or `offline` ([online roles](online-roles.md), D28) |

### Translations (text/)

A mod's texts are in its `text/` folder, one file a language, named by the language's code: `text/en.txt`,
`text/es.txt`... (the user's, 2026-12-13). The Lua tables of the first design (`text/en.lua`) were never read; plain
text replaces them.

```text
# text/es.txt
name = Hierba más verde
description = La hierba de la tierra verde,
  más espesa junto al agua.
setting.distance = Distancia de las plantas
help.two_lines = Una línea\nY otra
```

- One `key = value` a line (keys of lower case letters, digits, `_` and `.`), spaces around both dropped; a value goes
  on over the indented lines after it, joined with one space; `\n` is a new line; `#` lines are notes. Files are UTF-8.
- **The language** is the game's own, as the game chooses it: its `Country.txt` (`helptext::Language`), whose code
  names the file (`helptext::LanguageCode`): uk and us `en`, fr `fr`, de `de`, se `sv`, es `es`, jp `ja`, nl `nl`,
  br `pt`, it `it`, sc `zh_cn`, tc `zh_tw`, pl `pl`, kr `ko`, th `th`.
- **The fallback**, key by key: the language's file, then `text/en.txt`, then the manifest's own text (or, for a
  setting, its `label`, else its name) (`mod_loader::MergeTexts`, `ModLoader_ModTexts`).
- **The keys the game reads**: `name` and `description` (the mod's, over the manifest's), and `setting.<name>` (a
  setting's label on its page). A mod's own keys are free.
- **From Lua**: `sdk.text.get(key)` gives the mod's own text of that key with the same fallback, the language's file,
  then `text/en.txt`, then the key itself (`print(sdk.text.get("greeting"))`); `sdk.text.get("<id>:<key>")` reads the
  text of a mod it requires the same way (`serapeum_library:settings.amount`), so a library's words come from the library's own `text/`.
  Each mod's files are read once, as the first text is asked for; the game gives the language through the host (`ModSdkHost::language`, English without it). **For
  showing only**: two players of different languages read different texts, so nothing a mod does in play may depend
  on them ([sandbox](sandbox-and-determinism.md)). It is enforced (2026-12-18): a mod that affects play reads its texts
  only in its settings stage (the Mods tab's words); in its data and control stages and its turns `sdk.text.get` gives
  nil, with one log line. A mod that affects only the look (`affects: look`) reads them in every stage. One thing the
  rule cannot see: a value worked out from a text in the settings stage still differs by language, so a play
  setting's default (or anything a play setting holds) must never be made from a text; the texts are for labels.
- A line of another form, an indented line with no key before it, a key given twice (the first kept), or the first line
  that is not UTF-8 (a file saved in another encoding, its lines still read as they are) is a warning on the Mods page and in the log, named by its file and line; a file in `text/` that is not `<language>.txt` is
  reported and ignored (`mod_loader::ParseModText`, pure and tested).

### Renamed mods: no compatibility

Mods keep no backward compatibility (the user's, 2026-12-15: it adds needless code; resetting mods is fine and broken
saves are normal). A mod renamed or merged is a new mod to its players: an old id in `enabled.txt`, in another mod's
`requires`, in `mods_config/` or in a saved game is not mapped to anything (the save's mod list shows it as missing, and
its records and things are left out as any missing mod's). A `renamed_from` line, which an older loader read, is now an
unknown key (a warning). The coordinator rewrites the deployed folder's `enabled.txt` to the new ids at deploy.

### Libraries

A mod with `library: yes` is one other mods build on (the user's, 2026-12-13: big library mods with options, so the
content mods are small). On the Mods tab its row says `(library, needed by N mods)`, N the mods listed that require it.
Switching a mod on switches on the libraries it requires, and theirs, with one line under the rows naming them
(`Also switched on, needed by Plants: Serapeum Library`); a library stays on while a mod switched on requires it, its box going
back with why (`Serapeum Library is a library that Plants needs: switch that off first`). The same holds at load: a mod
switched on in `enabled.txt` alone brings the installed libraries it requires, and theirs (`WithRequiredLibraries`,
2026-12-15), so a mod whose libraries were never switched on by the tab still loads.

### Modules between mods

A mod's code is in its own modules, and it reaches a library's by `require` (`mod_loader` `Require`):

- `require("a.b")` runs the mod's `scripts/a/b.lua`, or `scripts/a/b/init.lua` when there is no such file (a module
  that is a folder); a module's name is parts of lower case letters, digits and `_` joined by dots. Each module runs
  once in the mod's state and its result is kept; a module is first required while the mod loads (in any of its three
  stages), and once loaded, at any time.
- `require("<mod>.<module>")`, where `<mod>` is a mod named in `requires`, runs that mod's `scripts/<module>` source
  in the caller's own Lua state: a copy of its own, so nothing is shared between mods' states and every call stays on
  the caller's budget and deterministic. `require("serapeum_library.settings")` is the Serapeum Library's `scripts/settings/init.lua`. A mod not
  required is not reached this way: the name is read as one of the mod's own modules.
- A mod's own module may not take the name of a mod it requires (a `scripts/serapeum_library.lua` or `scripts/serapeum_library/` in a mod that
  requires `serapeum_library`): the mod is refused, `its module scripts/serapeum_library has the name of a mod it requires`.
- There is no other way between mods: what must be shared (the kinds, the settings' values, the previews) is the
  engine's, read by its own interfaces.

### Our mods, by layer

The example mods are layered as most moddable games' are (the user's, 2026-12-13): one library with options under
small content mods, every id in English and every player-facing text also in Spanish (`text/es.txt`). The one library
is the Serapeum Library, `serapeum_library` (the user's, 2026-12-16); a content mod requires it and is mostly data on top of it.

| Mod | Kind | Requires |
|---|---|---|
| `serapeum_library` | library: its modules `serapeum_library.settings` (the settings), `serapeum_library.names` (the one naming rule), `serapeum_library.land` (the land's questions); nature's own settings (`wind`, `hand_bend`); the mods' shaders ([shaders](shaders.md)) | |
| `template`, `example_*` | the template and the examples of one feature each ([testing](testing.md#the-example-mods)) | `template`: `serapeum_library` |

Of the content, the content mods (plants, critters, animals, the retexture and the display mods) are being made anew on `serapeum_library`, one by one, and none is in the tree yet (the user's, 2026-12-17).

None of the ids the mods had before carries over ([renamed mods](#renamed-mods-no-compatibility)).

### Ids (D13)

- **A mod's id** is fixed for the mod's whole life: lower case letters, digits and `_` (`[a-z0-9_]+`), unique among
  the mods, and the name of its folder. It is apart from its display name and its version.
- **Everything a mod adds is namespaced** `<modid>:<name>`: meshes, textures, animations, sounds, kinds, variants,
  modules, settings and saved records. Two mods can never name the same new thing.
- **The original's own things are `base:`**: `base:TreeOak` is the original's oak mesh, `data.animal["base:horse"]` its
  horse.
- A mod changes an original thing by editing its `base:` entry in the data stage, or, for a file of the game's, by a
  file under `replace/`. Two mods changing the same entry is reported on the Mods page and in the log, and the later one in
  the load order wins.
- Saved games keep the namespaced ids, so a missing mod is named exactly on load; the mod set's hash includes them.

### Loading a save made with other mods

A save is **never refused** for its mods (the user's answers, 2026-12-10). A save made while mods run records them in
its side file (`<world file>.mods`): every mod running, its scripts or only its data, by id and version
(`ModLoaderStatus::ActiveMods`). A save made without mods writes no side file, so its files are the original's alone and
the round trips do not move.

Before a load (the save game room's, the quick load, the way back from the Gods' Playground), the saved list is
compared with the mods running now (`mod_state::ModListDifferences`), by id: `missing: <id> <version>` (the save had
it, the game has not), `added: <id> <version>` and `changed: <id> <saved> -> <now>`. When they differ, the menu asks
"This game was saved with other mods: ... Load it anyway?" with a Cancel and an OK: OK loads it at the next frame's
start, Cancel leaves the game as it was. With no mods on either side nothing is asked and nothing more is read (no side
file). A load that is not asked about (the game's start from its last save) shows the same list as a notice after.
What a missing mod added comes back as the original's base kinds, and its records and components are left out; a side
file left from another save (another world file's hash) counts as none. The risk is the player's, and accepted.

### Load order

1. The switched-on mods whose manifests read; the others listed with their reason on the Mods page.
2. Each `requires` entry is a mod id, then any bounds on its version (`"grass"`, `"grass >= 1.0"`,
   `"render_plus >= 1.2 < 2"`; the comparisons `>=`, `>`, `<=`, `<`, `=`; versions compared part by part at their dots,
   each part the whole number its digits start with, a missing part 0). A mod is refused, with one log line, when an
   entry is not of that form, when it names a mod that is not switched on, or one whose version is out of its bounds.
   A mod whose scripts are of another API level is refused the same way.
3. The order: every mod after the mods it requires and its `load_after` ids, before its `load_before` ids (those two
   only among the mods that load, no error otherwise); among mods the rules leave free, by id in byte order
   (`mod_loader::PlanLoadOrder`). A cycle of `requires`, `load_after` and `load_before` refuses every mod in it, with
   one line each naming the cycle's mods.
4. A mod that requires a refused mod is refused too (`it requires <id>, which is refused`), and so on down. That holds
   for a mod refused later as well, in its data or its control stage: the mods requiring it are refused before their
   own stage runs.
5. The refused mods' scripts do not run and their `replace/` folders are not looked in; the Mods tab shows each greyed,
   with why after its name (`ModLoaderModInfo::refused`), and the debug menu's Mods list too.
6. **The later mod wins**: in the data stage it edits the table after the earlier ones; for a file of the game's, the
   game looks in the mods' `replace/` folders last mod first (`mod_roots::LookupOrder`,
   [decisions](../project/decisions.md)).
7. The stages run mod by mod in that order: each mod's `settings.lua` then its `data.lua`, then, after every mod's
   data stage, each mod's `control.lua` ([architecture](architecture.md#the-data-stage)).

A mods folder that cannot be listed whole (another program holding it for a moment) loads the mods it gave and the
log says so in one line ("the mods folder could not be read whole"); a mod's `sdk.assets.files` of a folder that is
there but cannot be listed gives the files it read and logs a warning of the mod's (2026-12-19: one tool run read no
mods and said nothing).

### Framework mods (D21)

Everything that changes the original is a mod, the engine's own new capabilities too. Without a mod switched on,
openblack reads no normal, specular or height map, no larger terrain texture, nothing extra, and takes the original's
paths only.

- The Serapeum Library's capabilities are reached through **the Serapeum Library** and **roles**; the heavy work stays in the game's C++,
  and the game names no content mod:
  - the Serapeum Library, `serapeum_library`, is the one library mod the game knows by id: its nature settings are read by the plants' and
    the critters' passes for every plant and critter mod, and its `shaders/` hold the shaders the mods draw with;
  - **a role** is taken by a content mod in its data stage, `sdk.define.retexture()` or `sdk.define.display()`; the
    game reads the settings of the running mod that took the role (of two, the first in the load order;
    `ModScriptsInterface::ModOfRole`, `RoleSetting`). `retexture` gives the game's textures from the mod's
    `assets/textures/` ([land textures](land-textures.md)); `display` chooses the frame counter and the vertical sync.
- A content mod names `serapeum_library` in `requires` when it uses its modules or its passes.
- The code behind them is in the exe, but unreachable until such a mod is on.
- Planned capabilities beyond these (normal and height maps, path planners, behaviour traits) are on
  [the API page](api.md) and [the libraries' page](libraries.md), not built.

### Settings (D22)

A mod's `settings.lua` runs first, before its data stage, and **returns the list of its settings**; the Mods tab shows
them so the player can change them in game. the Serapeum Library's `serapeum_library.settings` makes the entries (it checks each one's keys, so a
misspelt key fails by the setting's id):

```lua
local ui = require("serapeum_library.settings")

return {
	ui.section({ id = "general", label = "General" }),
	ui.slider({ id = "grass_distance", min = 50, max = 400, step = 10, default = 200, label = "Grass distance (m)" }),
	ui.choice({ id = "grass_density", values = { "low", "normal", "high" }, default = "normal" }),
	ui.toggle({ id = "wild_herds", default = true, affects = "play" }),
}
```

- Each entry is a table with its `id` (a name of lower case letters, digits and `_`, given once) and its `type`
  (`toggle`, `slider`, `choice`, `set`, `list` or `heading`), with the keys its type takes; `serapeum_library.settings`'s `section`,
  `toggle`, `slider`, `choice`, `preset`, `set` and `list` make them, and a plain table of the same keys does as well. A
  `settings.lua` that returns anything but a table, an entry that is not a table or has no `id`, a key its type does
  not take, or a value out of its type's form refuses the mod, with one log line naming the setting
  (`setting grass_distance: a slider needs whole numbers min below max and a step from 1`).
- The keys: `label` (the Mods tab shows `setting.<id>` of the mod's `text/` in the game's language over it, else that
  of the first mod it requires that has one, so a library's settings on its page show in the library's words,
  `mods_page::WithRequiredTexts`; the label without either, else the id; each mod's texts read once a language and again
  only when its text files' times or sizes change, `mods_page::TextsCache`), `default` (a toggle's `true` or `false`, a
  slider's whole number, a choice's value, a set's list of values), `min`, `max` and `step` (a slider's whole numbers;
  `step` 1 by default), `values` (a choice's or a set's names), `hidden` and `affects`; fractions are fixed-point.
- `hidden = true` makes an option file-only: it works from the file but the tab does not show it.
- **A set** (`type = "set"`, `values` of 1 to 63 names, `default` a list of them) chooses any of its values at once:
  in Lua `sdk.settings.get` gives the chosen names in their order; in the file it is their list, `{ "meadow", "forest" }`
  (its bits as a whole number read too); in the game and the C API its value is its bits (bit i its i-th value,
  `k_ModSdkSet`). The tab shows the set's label on its row and a box for each value on rows
  under it, each value's name beside its box, from two to four a row as the longest name leaves room for (one for a
  name wider than half the room; `gui::mods_page::SetColumnsFor`, `PlaceSet`).
- **A preset** (`ui.preset`, a choice with `presets`, the user's, 2026-12-17) sets other settings
  of the mod when the player picks one of its values: `presets = { low = { density = 50, wind = false }, lush = {
  density = 150 } }`, each value given as the setting's own form (a toggle's `true` or `false`, a slider's whole
  number of its range and step, a choice's value, a set's list of values). A value with no entry sets nothing; a
  preset sets no heading, no other preset and not itself; a name or value not of the mod's settings refuses the mod
  with a line naming the preset and the setting (`setting preset: preset low sets density, a slider: a whole number
  of its range and step`). Picking it changes each as the player's own change (the settings file keeps them), and
  the page shows their new values at once (`ModScriptsInterface::PresetValues`, `ModLoader_EachPresetValue`). A mod
  puts its preset first on its page; the preset itself is optional.
- **The animals' preview** (`preview = "animal"`, the user's, 2026-12-17): a list's item names one of the mod's animal
  variants (`<mod>:<item>`), drawn with its own model on its base's skeleton, playing its base's stand clip (the
  species' own, the clip a new animal is made in: `ecs::AnimalStandClip`), looped at the page's time, framed to its
  box and turned by the mouse (`graphics::ModAnimalPreview`, `animal_preview::LoopedMilliseconds` and `FrameOf`, pure
  and tested). It makes no thing and reads no game state; no clip of its own (mod animals reuse the base clips).
- **An object panel** (`ui.objects`, a list with `panel = "objects"`, the user's, 2026-12-17) shows a list as rows
  of its items instead of its picker. A search box sits at the top: typing shows only the items whose labels hold it,
  ignoring case. Under it are rows of a 64-pixel thumbnail and the item's label. The items with no group come first,
  then each group's header (`groups = { daisy = "flowers" }`, its label from `setting.<list>.group.<group>` in
  `text/`, else its name made readable). Each header has a fold box and, with `switch = "<toggle field>"`, a box that
  switches that field for all the group's items (shown ticked while they are all on, `~` after the name while only
  some are). A scroll bar and the mouse wheel scroll the rows. The item picked shows its fields (at most 3) beside the
  rows, and its preview on the right: the list's 3D `preview`, else its picture (`pictures = { daisy =
  "assets/plants/daisy.gif" }`, a .png or a .gif of the mod's `assets/`) with a GIF played by its frames' delays.
  The thumbnail is the picture's first frame. The search, the folds and the scroll are kept while the page is open
  (`gui::object_panel`, pure and tested; `ModScriptsInterface::ListObjects`, `ReadPicture`;
  `ModLoader_EachListObject`). A picture outside `assets/`, a group that is not a name, or a switch that is not one
  of the list's toggle fields refuses the mod with a line naming it.
- **A heading** (`type = "heading"`, `ui.section`, the user's, 2026-12-14) starts a section of the page:
  `ui.section({ id = "general", label = "General" })`, which takes only `id`, `type` and `label`. It has its label and
  no value: `sdk.settings.get` refuses it, the settings file never keeps it, and the C API gives it as
  `k_ModSdkHeading`. A mod with headings has its page in sections, each list a section too headed by its label; a
  heading goes on to the next page with the setting under it rather than end a page, and a section that goes on past a
  page's end has its heading again at the next page's top (`gui::mods_page::PagesOf`, `LayOut`).
- **A list** (`type = "list"`, `ui.list`) has a setting for each of its items and fields:

  ```lua
  ui.list({ id = "kinds", items = { "fern", "reed" }, label = "Plant kinds", fields = {
    enabled = { type = "toggle", default = true },
    density = { type = "slider", min = 0, max = 200, step = 10, default = 100 },
    biomes = { type = "set", values = { "meadow", "forest" }, default = { "meadow" } },
  } })
  ```

  - `items` is a list of names. A mod that finds its items from its files (`sdk.assets.files`) reads them in its
    settings stage as in its data stage, so both read the same files alike (the herds' animals do so).
  - `fields` holds settings of the other types by name (each taking `type`, `default`, `min`, `max`, `step`, `values`
    and `label`), in their names' byte order; `affects` and `hidden` are the list's, for every field.
  - Each is a setting of its own, `<list>.<item>.<field>` (`kinds.fern.density`): so in the file
    (`kinds.fern.density = 120`), in `sdk.settings.get("kinds.fern.density")`, and in the game,
    `ModScriptsInterface::ListValue(mod, "kinds", "fern", "density")`. No other setting's name has a dot.
  - The tab shows the list's label with a selector of the item shown, in the options pages' style (the user's,
    2026-12-14): the left and right arrows step to the item before or after, round from the last to the first, and
    the item's name with its place between them, "Hierba 1  3 / 48", a click on it the next
    (`gui::mods_page::StepItem`, `PickerLabel`). Under it that item's fields (`gui::mods_page::PlanSettings`); every
    item's fields are made, the others hidden. An item's name is its text `setting.<list>.<item>`, else its id;
    the plants mod names every kind in English and Spanish.
  - `preview = "<name>"` gives the list's page **a preview** of the item shown: a 200 x 200 box on the right (the
    controls move left beside it, every column, a slider's value too, ending before the box: `gui::mods_page::ColumnsOf`), drawn each frame the page is open by the preview of that name the game has
    (`ecs::systems::ModPreviewsInterface`, `Locator::modPreviews`, there only with the mods' scripts; a name it has
    not is no box). The page asks it with the mod, the item and the item's fields' values by field name, the seconds
    it has been open and the yaw the mouse gave it, dragged sideways (`gui::PreviewBox`). It draws in a view of its
    own, `graphics::k_ModPreviewPass`, after every other and the screenshot copy's, into a 256 x 256 target of its own made as it is first drawn,
    with its own camera (4 m out, 30 degrees up, looking at half a metre over the middle, turned by the yaw;
    `PreviewView`) and clear; the box shows the target as the frame before left it, as the temple's map. The game's
    views and the checks' shots are not touched: with no settings page open nothing is drawn. A preview is a
    `ModPreviewProviderInterface` registered by name (`Register("animal", ...)`), which reads no game state and
    writes none; the animals' is the one left (the plants' went with the plant kinds on 2026-12-23).
- **Texts** ([translations](#translations-text)): `setting.<name>` a setting's label, `setting.<name>.<value>` a choice's or
  a set's value; for a list, `setting.<list>` its label, `setting.<list>.<item>` an item's, `setting.<list>.<field>` a
  field's (the same for every item) and `setting.<list>.<field>.<value>` its values.
- **What a setting affects** (`affects`):
  - `look` (the default): drawing or sound only, each player's own.
  - `play`: it changes the game, so every player of an online game must have it alike, and it applies from the next
    land.
- **Storage**: a text file per mod in the player's profile, `<profile>/mods_config/<modid>.txt`, of
  `key = value` lines (Lua table syntax, read without running any code), which the player may edit by hand outside
  the game. It is read at start and as the Mods tab opens, and written when a value changes in game, with only the
  values the player changed from their defaults (`mod_settings::ChangedValues`), so a later change of a default reaches
  a player who never touched it. A bad value falls back to the default, with one log line.
- Lua reads them with `sdk.settings.get("grass_distance")`, in any stage after the settings stage.
- **The settings the engine reads**, by their names: the Serapeum Library's nature settings (`distance`,
  `amount`, `wind`, `hand_bend` and `keep_fps`, `serapeum_library`'s `settings.lua`; [plants](plants.md)) for
  every plant and critter mod; the retexture role's mod's ([land textures](land-textures.md)); and the display role's
  mod's two choices (`ModScriptsInterface::DisplayOptions`): `frame_counter` (as the game, shown,
  hidden: "shown" shows the counter in the normal mode too, "hidden" hides it in debug mode too, never in a run of the
  checks; `debug::frame_counter::IsVisible`) and `vsync` (as the command line, on, off: applied to the renderer at
  once; going back to the first value puts back the command line's). The first value of each keeps the game's own, so
  the mod switched on with its defaults changes nothing. A vertical sync chosen in a mod is the one exception to the
  graphics choices coming from the command line only (the user's chosen difference of 2026-12-01), and only with the
  mod switched on (the user's answer 8, 2026-12-10). A display mod's `data.lua` takes the role with
  `sdk.define.display()`.

### The Mods tab

- **Its own words** (the title, Settings, the rows' reasons, the libraries' lines, the roles) are in the game's
  language as the mods' texts are (`gui::mods_page::WordsOf`: Spanish for `es`, English for any other); the
  original's words (Back...) stay the game's. The title is "Mods" in both modes (`TitleOf`); a switch waiting for the
  next start shows only as its row's ⚠️.

- The **fourth tab of the game's Escape menu**, which the original draws without a label, is the Mods page, shown as
  the menu opens (the user's choice of 2026-12-10); it is there only when the mod loader library is and its mods folder
  is read. The options' box keeps the original's five tabs.
- **One flat list (the user's, 2026-12-17),** a row a mod in the mods folder's order, never nested: its picture
  (48 by 48, half as big again as a settings row's, scaled from the mod's own picture; six rows a page), its switch,
  its name with `(!)` for a conflict (`mods_page::ListRowOf`), and its **status sign** at the row's right end
  (`mods_page::RowStatusOf`, pure and tested): ⛔ a red stop, the row red, while a mod it requires is off or cannot
  run ("Missing: Grass"), while the load order refuses it (why, in the page's own words: the loader gives each
  refusal as one value, its kind and the ids, range, version or file it names (`ModRefusal`, `src/ModSdk/ModRefusal.h`,
  across the library's C API), the log writes its English sentence (`ModRefusalText`) and the page says it in the game's
  language, "Needs habitat, which is not switched on" / "Necesita habitat, que no está activado"
  (`mods_page::RefusalReasonOf`); a kind added does not build until both tables have it), or when it said an error
  since the start (its first);
  ⚠️ a yellow warning, the row yellow, while its switch differs from what runs ("Restart to apply (switched on)"),
  or while a `play` setting changed waits for the next land ("Applies from the next land");
  ✅ a green tick when it runs and said no error. A line of a mod is an error or a warning by its leading word only
  (2026-12-18, `mod_log::SeverityOf`): `error:` or `warning:` at its start, or right after its mod's or file's name
  and `: `; a word inside its message grades nothing, so a hook stopped alone (`warning: its <event> handler ... is
  stopped`) is a ⚠️ whatever its error's words. A switched-off mod has no sign and is dimmed. The pointer over a
  sign shows why; a click on a ⛔ or ⚠️ opens the debug panel at that mod's lines. The signs are drawn from shapes,
  no picture or font glyph. A red or yellow row is its name in that colour and a soft band of it behind the row, under
  the picked row's light band (`mods_page::RowColoursOf`, pure and tested).
- A click on a name picks the mod (its row highlighted, a light band behind its name) for the **panel** on the right (`mods_page::DetailOf`, placed by
  `mods_page::PlanPanel`; the user's order of 2026-12-15), top to bottom: its name as a title (30 points), its version
  and author small under it, its picture centred (104 by 104), "Needs:" and "Needed by:" each with a row of icons (the
  mods' pictures, 34 by 34, four to a row, crossed in red for a mod that is off or cannot run, its name in a tooltip;
  a click picks that mod), its online role as a line of its own only when its mod.txt has an `online` line ("Online:
  every player needs it", "Online: this computer only (presentation)", "Online: not in online games"; see
  [online roles](online-roles.md#the-roles)), its conflicts, why it cannot run and its cost (in normal mode a word, Light under 0.2 ms a
  turn, Medium under 1 ms, Heavy above, `mods_page::CostWordOf`; in debug mode the word, then the mods' report's time a turn and memory, every word in the
  game's language, "Ligero: 0.000 ms por turno, Lua 100.6 KiB; 1.5 MB", `mods_page::CostTextOf`), then its description at the lines' size (20), wrapped to the panel's width, with a scroll bar beside it
  when it is longer than the room left (the wheel over it scrolls it), and its Settings button. The list's first row
  is picked as the tab opens.
- **The Debug button (the user's, 2026-12-17),** at the bottom right of the list: always in debug mode (`--debug`), in
  normal mode only while some mod has a ⛔ or ⚠️ (`mods_page::ShowsDebugButton`, pure and tested). It shows the **debug panel** in the panel's place, a second click
  the panel again: "Errors and warnings", then each mod with any, by name, its sign's reason and its errors and
  warnings under it (`ERROR` or `WARNING` before each, the technical words kept in every language), then the
  loader's own (`mods_page::DebugEntriesOf`, pure and tested), wrapped to the panel with a scroll bar and the wheel;
  "No errors or warnings" when there are none. Its **Export** button writes the profile's `mods_report.txt` now
  ([the mods report](#the-mods-report)) and says where under the list.
- **The switches are kept safely (2026-12-14):** a switch rewrites `enabled.txt` whole, into `enabled.txt.tmp` then
  renamed over it, so a stop half way never leaves it cut short; and an `enabled.txt` that is there but cannot be read
  (held by another program) is never written over: the switch goes back, with one log line
  (`mod_loader::SwitchedEnabled`, pure and tested).
- **Scrolling (the user's, 2026-12-14).** The page shows six rows; with more, a scroll bar right of them, drawn and
  pressed as the original's lists' (a press above or below its thumb a page of rows, the thumb dragged), and the
  mouse wheel scrolls a row a notch, on this page only (the original's lists take no wheel) (`ShownRows`,
  `ClampScroll`, pure and tested). The earlier tree of mods under the mods they require, with its fold boxes and
  `mods_tab.txt`, is gone (the user's, 2026-12-17: no nesting).
- **A mod it requires switched off** gives at once every mod that needs it, directly or through another, its stop
  sign (`gui::mods_page::BlockedBy`). Their own switches are kept, so they come back with it; as every switch, it
  counts from the next start, when the load order refuses them for it.
- **A mod with no `preview.png`** shows the Serapeum Library's default picture, an open book (two pages with lines of
  writing and a brown spine) on a dark blue-grey square with a light frame, made in code (`gui::mods_page::DefaultPreview`); no file of the game's or a mod's.
- A mod with settings has a **Settings** button on its row, opening its settings page (its title the mod's name and
  version, no online role): a toggle's box, a slider of its
  whole numbers with its value, a choice's button that shows it and takes the next on each click, and a `play`
  setting marked "from the next game"; Back returns to the Mods page.
- **Pages** (the user's, 2026-12-14): a mod's settings go in pages from y 120 down to y 520, above the Back, Previous
  and Next buttons (8 rows of plain settings), the settings alone in their order and each list on a page of its own;
  a list's fields that do not fit go on to the next page, under its picker again (`gui::mods_page::PagesOf`,
  `LayOut`, pure and tested, with the plants mod's own pages); Previous at the
  bottom a third across and Next at the bottom right ("Next 2/4"), the arrows of the options' pages. A list's
  preview shows on its own page.
- Without the mod loader library the menu is exactly the original's: the fourth and fifth tabs have no label and do
  nothing.
- A switched-on mod the load order refuses has a stop sign, why in its tooltip ([load order](#load-order)).
- **Conflict marks**: a thing two switched-on mods both change is said on each one's row, after its name, in the
  game's language: "overrides Data/AllMeshes.g3d, also changed by Rounded models; Rounded models wins by load order",
  with "(+N more)" for its other conflicts. The things are the game's files their `replace/` folders replace, compared without case, and the original's rows' fields their data stages edit
  (`animal base:Pig hunger`); a variant's and a plant kind's ids are namespaced, so never shared. The later mod in
  the load order wins (`mod_conflicts::Find`, pure and tested; `mods_report::Conflicts`). The report and the debug Mods
  window list every conflict.
- **The mod set's hash** (below) is shown in the debug Mods window and written first in `mods_report.txt`.

### The mod set's hash

The running mods as one number (`mod_set::Hash`, pure and tested), taken at start-up and logged: 64-bit FNV-1a over
the game's SDK version and API level, then the mods every player of an online game must share (online role `required`,
and every mod such a mod requires, and those they require, `mod_set::RequiredIdOf` taking each `requires` entry's id;
any other `client` mod is this machine's look and an `offline` one is never in an online game), in their ids' byte order, each its id, version and every file of
its folder in their paths' byte order, each path and its contents' FNV-1a (`mod_set::ContentHash`). The same mods
give the same hash on every machine, whatever order their folders are read in; a changed version, file or mod
changes it, and so does another SDK version or API level. With no mod to share it is one fixed value, whatever the
SDK. It is the number the online mod-sync check will compare between the players before a game starts (the
hook; no network code: [online roles](online-roles.md)).

### The mods debug window

In debug mode (`--debug`) only, the debug menu's Mods entry opens the **Mods** window (`debug::gui::ModsWindow`, the
user's, 2026-12-13), so a mod's trouble can be seen and sent:

- Each mod: its state (on, off, on from the next start, refused with why), its lines' error count, and opened: its
  settings' values, what it registered (variants, its grass row), its scripts' cost (time a turn, average and most over
  the last 60 turns, and Lua memory, `ModLoader_EachModStats`), and every line the loader and its scripts wrote for it,
  errors red and warnings yellow: its manifest's and folder's problems, its refusal, its prints, its scripts' errors
  with their file, line and traceback, the variants left out. Then the loader's own lines.
- **Cost (the user's, 2026-12-14):** a table heads the window, each mod with scripts, the costliest first: its
  scripts' average and most in milliseconds a turn (they run on the game's turns, not on drawn frames) and its Lua
  memory. A mod over 1 ms a turn on average is marked slow in the errors' colour; the report ends with the
  same table and a `slow:` line each (`mod_log::CostRows`, `CostText`, pure and tested).
- **Memory (the user's, 2026-12-14):** in debug mode with the mod loader, the game's and the mods' memory, sampled once
  a second, each figure with its peak since the land loaded: the process's working set and private bytes (Windows;
  n/a elsewhere), bgfx's textures and render targets and the GPU's total where the backend says (n/a where it does
  not), bgfx's static and dynamic vertex and index buffers against their limits, and each running mod's share where it
  is known (the plants' shared buffers, the Serapeum Library's), else a dash. It shows in the window and in the debug bar's
  Mods menu, and one log line gives it 600 frames after a land loaded and at exit (`mod_memory::Rows`, `Tracker`,
  pure and tested). Without the mod loader, or in normal mode, nothing is read, drawn or logged.
- The lines are kept by mod, the last 500 of each, the older ones counted (`mod_log::Buffer`, pure and tested); a line
  of the game's naming a thing `<mod>:<name>` is that mod's (`mod_log::ModOf`), its severity read from its words
  (`mod_log::SeverityOf`).
- An "Errors only" filter, a "Copy to clipboard" button and a "Write mods_report.txt" button: the same plain text
  (`mod_log::ReportText`), which is also written once at start-up to the run's `mods_report.txt` beside its log file
  (`mod_log::ReportPathBeside`) whenever the mods folder is read.
- The time is the host's own count around each call into a mod's Lua (`std::chrono::steady_clock` in the library),
  never given to the mods: their sandbox has no clock (determinism, [sandbox](sandbox-and-determinism.md)).
- In normal mode the player sees only the Mods tab's signs, their reasons, its debug panel and the profile's report;
  without the mod loader there is no window and no file.

### The mods report

At every start with the mod loader and its mods folder read, the game writes the player's profile's
`mods_report.txt` (the user's, 2026-12-17), local only, never sent anywhere (`mods_report::WriteProfileReport`,
`mod_log::ProfileReportText`, pure and tested):

- "all mods OK" alone when every mod is off or runs and none said an error or a warning;
- else the date and the versions (`game: openblack   sdk: <version>   loader: ModLoader.dll <version>`), the mods'
  count and how many are on, a line a mod (its sign, `OFF`, `OK`, `RESTART` or `ERROR`, its id, version, switch and
  why: `mod_log::StatusOf`), its errors and warnings, and the loader's last 40 log lines.

A dated copy of each, `mods_reports/mods_report_<YYYYMMDD_HHMMSS>.txt`, is kept beside it, the last 5
(`mod_log::CopiesToDelete`). The Mods tab's debug panel's Export writes it again at once. The run's own report beside
its log file (the debug window's, above) is a separate file.

## Pending

- Most of it; the rows are on [the SDK's foundation page](../project/progress/sdk/foundation.md#mods-and-load-order).
