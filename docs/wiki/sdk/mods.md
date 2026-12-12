# Mods: layout, manifest and load order

## Summary

Every mod has the same folder, named by its mod id, and everything a modder writes in it is Lua: `mod.lua` returns
the manifest's table, `data.lua` builds the mod's data and `control.lua` answers the game's events
([architecture](architecture.md)). Everything a mod adds is named `<modid>:<name>`; the original's things are
`base:`. The switched-on mods load in one order, dependencies first, and a later mod sees an earlier mod's edits. The
Mods page is a tab of its own in the game's Escape menu, with each mod's preview, name, version, author and switch,
and its settings.

## The original

No mods; see [the SDK](README.md#the-original).

## openblack

### A mod's folder (D14)

```text
Mods/
  version.txt              the mods folder's version (k_ModLoaderVersion, still 2)
  enabled.txt              the switched-on mods, one folder a line (as today)
  greener_grass/           the folder is the mod's id
    mod.lua                the manifest: returns a table
    data.lua               the data stage: tables only
    control.lua            the control stage: events and hooks
    preview.png            a square picture, 256 x 256; another size is shown scaled, with a log line
    scripts/               the modules data.lua and control.lua require; require resolves only inside it
    meshes/  animations/  textures/  sounds/
                           new assets, each named <modid>:<path without its extension>
    text/                  names and strings, one Lua table per language (text/en.lua)
    override/              replacements of the original's files, at the game's own paths (assets only)
    README.md  INSTALL.md  the mod's notes for its players: what it does, and what to copy where to install it
```

- A mod with only `override/` is a data mod; one with `data.lua` or `control.lua` is a code mod.
- Any other file or folder is ignored, with one line on the Mods page and in the log.
- **Format 1 mods** (today's flat data mods with a `mod.txt`, whose whole folder mirrors the game's paths) stay
  readable, with one log line each, until the user says otherwise. Their id is their folder's name.

### The manifest: mod.lua

```lua
return {
  id = "greener_grass",
  name = "Greener Grass",
  description = "Grass on the green land.",
  version = "1.2.0",
  author = "Someone",
  api = 1,
  requires = { "grass >= 1.0" },
  load_after = { "other_trees" },
  load_before = {},
  changes_play = false,
}
```

- `mod.lua` runs with **no globals at all**, under a small memory and instruction budget: it can only build a table.
- `id` and `name` are needed; `api` is needed for a code mod; the rest may be left out.
- A field of the wrong type refuses the mod, with a message; a key the loader does not know is a warning on the Mods
  page. (A `mod.txt` of format 2, the first design, is no longer read.)

| Key | Meaning |
|---|---|
| `id` | the mod's id (below); it must be the folder's name |
| `name`, `description`, `version`, `author` | shown on the Mods page; `version` is `major.minor.patch` |
| `api` | the core API's version the mod is written for; a mod of another major is refused |
| `requires` | ids, each with an optional range (`"render_plus >= 1.2"`); a missing or older one refuses this mod |
| `load_after`, `load_before` | ids to load around when they are switched on; no error when they are not |
| `online` | `"required"` (the default), `"client"` (this machine's look only: refused if it changes play or overrides anything but pictures and sounds) or `"offline"`; a flat mod's `mod.txt` takes `online: client` ([online roles](online-roles.md), D28) |
| `changes_play` | `false` for a purely visual mod ([visual or in play](game-data.md#replaced-meshes-visual-or-in-play)); a code mod changes play unless it says not |

### Ids (D13)

- **A mod's id** is fixed for the mod's whole life: lower case letters, digits and `_` (`[a-z0-9_]+`), unique among
  the mods, and the name of its folder. It is apart from its display name and its version.
- **Everything a mod adds is namespaced** `<modid>:<name>`: meshes, textures, animations, sounds, kinds, variants,
  modules, settings and saved records. Two mods can never name the same new thing.
- **The original's own things are `base:`**: `base:TreeOak` is the original's oak mesh, `data.animal["base:horse"]` its
  horse.
- A mod changes an original thing by editing its `base:` entry in the data stage, or, for an asset, by a file under
  `override/`. Two mods changing the same entry is reported on the Mods page and in the log, and the later one in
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
5. The refused mods' scripts do not run and their `override/` folders are not looked in; the Mods tab shows each greyed,
   with why after its name (`ModLoaderModInfo::refused`), and the debug menu's Mods list too.
6. **The later mod wins**: in the data stage it edits the table after the earlier ones; for an asset file, the game
   looks in the mods' `override/` folders last mod first (`mod_roots::LookupOrder`,
   [decisions](../project/decisions.md)).

Until the dependency keys are read by the loader, the order is the ids' byte order.

### Framework mods (D21)

Everything that changes the original is a mod, the engine's own new capabilities too. Without a mod switched on,
openblack reads no normal, specular or height map, no larger terrain texture, nothing extra, and takes the original's
paths only.

- The core's capabilities are switched on by **framework mods**, Lua mods we maintain on the core's API, shipped with
  the SDK; the heavy work stays in the core's C++:

  | Framework mod | Switches on |
  |---|---|
  | `render_plus` | normal, specular and height maps for meshes and the terrain; larger and scaled textures |
  | `terrain_plus` | the land's texture set replaced; terrain queries a content mod draws with |
  | `grass` | the grass and decoration layers, and their bending to the hand and things |
  | `pathfinding_plus` | the SDK's path planners and the cost hook in place of the original's planner |
  | `behaviour_traits` | the built-in behaviours behind the traits of animals, villagers and buildings |
  | `display_options` | a frame counter and the vertical sync in the Escape menu; without it the vertical sync stays on the command line only (the chosen difference of 2026-12-01) |

- A content mod names the frameworks it uses in `requires`, so the economy mod's parts each require the frameworks
  they draw on.
- The code behind a framework is in the exe, but unreachable until its framework mod is on; switching it on writes one
  log line naming the framework.

### Settings (D22)

A mod declares its options in its data stage, and the Mods tab shows them so the player can change them in game.

```lua
setting "grass_distance" { type = "slider", min = 50, max = 400, step = 10, default = 200, kind = "local" }
setting "grass_density" { type = "choice", values = { "low", "normal", "high" }, default = "normal", kind = "local" }
setting "wild_herds" { type = "toggle", default = true, kind = "play" }
```

- Each option has an id (namespaced, `grass:grass_distance`), a label from `text/`, a type (`toggle`, `slider` of whole
  numbers with `min`, `max` and `step`, or `choice`), a default, and its kind; fractions are fixed-point.
- `hidden = true` makes an option file-only: it works from the file but the tab does not show it.
- **Kinds**:
  - `local`: drawing or sound only. Each player keeps their own, and they are in no hash. A change applies at once.
  - `play`: changes the game. It is fixed as a game starts, kept in the save and in the mod set's hash, so every
    online player has the same value (the host's). It changes at the next new game or load, unless the mod marks it
    as changeable during a game.
- **Storage**: a text file per mod in the player's profile, `<profile>/mods_config/<modid>.txt`, of
  `key = value` lines (Lua table syntax, read without running any code), which the player may edit by hand outside
  the game. It is read at start and as the Mods tab opens, and written when a value changes in game. A bad value falls
  back to the default, with one log line.
- Lua reads them with `sdk.settings.get("grass_distance")`, and data files may name them.
- **The settings the engine reads** (the D21 pattern: a capability behind its framework mod): the `grass` mod's
  `plants_distance` and `plants_density` ([plants](plants.md)), and the `display_options` mod's two `local` choices,
  read by their names of that mod only (`ModScriptsInterface::DisplayOptions`): `frame_counter` (as the game, shown,
  hidden: "shown" shows the counter in the normal mode too, "hidden" hides it in debug mode too, never in a run of the
  checks; `debug::frame_counter::IsVisible`) and `vsync` (as the command line, on, off: applied to the renderer at
  once; going back to the first value puts back the command line's). The first value of each keeps the game's own, so
  the mod switched on with its defaults changes nothing. A vertical sync chosen in a mod is the one exception to the
  graphics choices coming from the command line only (the user's chosen difference of 2026-12-01), and only with the
  mod switched on (the user's answer 8, 2026-12-10). The example is `examples/mods/display_options`.

### The Mods tab

- The **fourth tab of the game's Escape menu**, which the original draws without a label, is the Mods page, shown as
  the menu opens (the user's choice of 2026-12-10); it is there only when the mod loader library is and its mods folder
  is read. The options' box keeps the original's five tabs.
- A row a mod: its preview picture, its switch, its name, version and author; a switch counts from the next start.
- A mod with settings has a **Settings** button on its row, opening its settings page: a toggle's box, a slider of its
  whole numbers with its value, a choice's button that shows it and takes the next on each click, and a `play`
  setting marked "from the next game"; Back returns to the Mods page.
- Without the mod loader library the menu is exactly the original's: the fourth and fifth tabs have no label and do
  nothing.
- A switched-on mod the load order refuses is greyed on its row, with why after its name ([load order](#load-order)).
- Later: the conflicts' marks and the mod set's hash.

## Pending

- Most of it; the rows are on [the SDK's foundation page](../project/progress/sdk/foundation.md#mods-and-load-order).
