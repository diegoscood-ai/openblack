# The SDK's libraries, layer by layer

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

**Status: the Serapeum Library, `serapeum_library`, is built, with its modules `settings`, `land`, `names`, `kinds`, `textures`, `movement`, `herds` and
`models` (each `serapeum_library.<module>`); the layers after it are planned, not built.** The user's plan of 2026-12-13: big library mods with options under small content
mods, as most moddable games are layered, so a content mod is a few tables and pictures; and of 2026-12-16: one main
library mod, modular inside, named the Serapeum Library (2026-12-17).

## Summary

- Each library is a mod with `library: yes` in its manifest ([libraries](mods.md#libraries)): switched on with the mods that need it,
  kept on while one does. A library holds the API and the options; the heavy work stays in the game's C++, reached
  only while a mod is on ([framework mods](mods.md#framework-mods-d21)).
- A library's API is its modules: a mod that requires it runs them in its own Lua state with `require("<id>.<module>")`
  ([modules between mods](mods.md#modules-between-mods)), and reads its words with `sdk.text.get("<id>:<key>")`.
- The one library built is the Serapeum Library, `serapeum_library`: its modules are the layers from the land up, **world**
  (`serapeum_library.land`), **names** (`serapeum_library.names`) and **settings** (`serapeum_library.settings`); its
  **decoration** layer (the plant and critter kinds) was taken out on 2026-12-23 and comes back through the SDK's
  stages, the grass staying ([grass](grass.md)). Planned on top: **creatures** (later),
  and the layers that change play: **buildings** (`buildings_core`), **crops** (`crops_core`), **towns**
  (`town_core`), then the economy (`econ_*`), with **paths** (`villager_paths`) beside them.
- The Serapeum Library changes no play (`affects: look`, `online: client`); the play layers will be `required`, hashed and
  saved ([online roles](online-roles.md)).

## The original

No mods; see [the SDK](README.md#the-original). Where a planned library follows one of the original's own rules
(the scaffolds, the gestures, the footpaths), the rule is to be read in bw1-decomp first and cited here.

## openblack

### serapeum_library

The Serapeum Library (`examples/mods/serapeum_library`, the user's, 2026-12-16): one library mod, modular inside, holding

- `scripts/`: the modules below (`settings`, `land`, `names`, `textures`, `models`, `herds`);
- `settings.lua`: nature's own settings, each player's, now only `wind` and `hand_bend` (how strongly the wind sways
  the grass and the hand bends it, each 0 to 200 %, 100 by default), which the engine reads by their names from the
  Serapeum Library for the mods' grass ([grass](grass.md));
- `text/en.txt` and `text/es.txt`: its words, its libraries' too;
- `shaders/`: the sources of the shaders the mods draw with ([shaders](shaders.md)).

Its `data.lua` declares the game's own land textures' words (`land/default_words.lua`, by their keys), so every mod's
reads have them; it has no `control.lua`, and on its own it changes nothing the game does.

#### Its modules (the user's, 2026-12-17)

Designed from what the mods need, each one job, named by it, with no cycles; a module with nothing in it yet stays out
until a mod needs it:

| Module | Its job | Requires | Built |
|---|---|---|---|
| `settings` | a mod's settings page, the list its `settings.lua` returns (presets with STEP 2) | none | yes |
| `land` | what the land is at a point, in metres | none | yes |
| `names` | the one naming rule and its word lists | none | yes |
| `textures` | the retexture role's mod: its land textures' words and page | names, settings | yes |
| `herds` | living animals a play mod adds: its variants from its .glb models (`define_data`), its kinds' words checked at the start (`wrong_words`), herds by biome and ground once a land, its scan's grid step growing with the land's side (`step_of`), the sea turtles' life ([animals](animals.md)) | land | yes |
| `models` | a mod's .glb in place of one of the original's meshes: its parts, its collision, the engine's checks | none | yes |
| `loading` | work behind the loading bar, a mod's frame budget | none | later |
| `buildings` | buildings a mod adds or upgrades: scaffolds, levels, production | models, settings | later |

#### serapeum_library.land

The questions a mod asks of the land, in metres, over the engine's reads (`sdk.world`, in thousandths):

- `size()`, the land's side in metres, read from the land itself (`sdk.world.size`), 0 for none;
- `reading(x, z[, fresh_metres])`, what the land is at a point, in the turn: the engine's `sdk.world.read`
  (`mod_world::ReadingOf` over `mod_biomes::BiomeOf`, `mod_ground::DrawnOf`, `MaterialColourAt`, `FigureBoxesOf`,
  `mod_nature_land::WaterlineAt` and `mod_nature_land::SlopeDegrees`; [nature's land reads](plants.md)), a table of
  the `biome`, `ground`,
  `water`, `coast`, `ambient`, `slope` (thousandths of a degree), `altitude`, `fresh_water` (thousandths of a metre to
  the waterline, the drawn shore of the fresh water or a river bed; only with `fresh_metres`, 1 to
  100, searched within that many metres and nil for none there: a reading without it leaves the search, and its cost,
  out), `colour` (`green`, `brown`, `light`, `sand`, `dark`, 0 to 1000, and `near_white`) and
  `figure` (how much is a figure painted in its material, 0 to 1000), and the land's words there themselves,
  `biome_word` and `ground_word` (sdk.world.words: `savanna` is not `desert`; "none" without); nil off the land;
- one-thing helpers over it: `biome_at(x, z)`, `slope_at(x, z)`, `near_fresh_water(x, z, metres)`,
  `on_figure(x, z)`, `water_at(x, z)`, and `sand_by_the_sea(x, z, shore)` (the sea's or the coast's ambient and wet
  sand, or plain sand with water within `shore` metres).

Whole numbers only, read from the land's data alone (its cells, materials, heights), so every machine reads the same
and a mod in play may use them.

#### serapeum_library.names

What a file's name says, by the one rule every module reads names by: `<Biome><Ground>_<name>`, a biome word then a
ground word, written joined and capitalised (`DesertSand`) or one word in any case, either left out, one word of both
lists both (`Snow`). `names.words(part, list)` and `names.biome_ground(part, biomes, grounds)` read the words; the
land textures' files and the herds' models are read by it. The lists are the SDK's (`sdk.world.words()`).

#### serapeum_library.textures

The land textures of the mod that takes the retexture role ([land textures](land-textures.md)):
`textures.retexture()` in its `data.lua` takes the role and declares its renamed textures' words (`ground_words()`:
each `<Biome><Ground>_<Land>_<Kind>_<n>.png` of its `assets/textures/lands/`, by `sdk.define.ground_words`), and
`return textures.page()` in its `settings.lua` is the role's page (the lands' and meshes' switches, the largest
texture size, the tiling for every land and each land's own).

#### serapeum_library.models

A mod's `.glb` in place of one of the original's meshes ([models](models.md)), in its `data.lua`:
`models.replace({ mesh = "BuildingCelticHouse", model = "assets/models/house", collision = "own" })`. `mesh` is the
original's mesh by its name or its number; `model` is a `.glb` of the mod's `assets/`, without its extension;
`collision` is `"original"` (the default) or `"own"` (its `BW_phys` part, a play mod). A wrong key or form fails at
the call, by its words. The engine checks the model against the original and says what is wrong. New buildings are
not replacements: they will come through the buildings module.

#### serapeum_library.settings

The settings a mod's `settings.lua` returns ([the guide](guide.md#make-a-settings-page)): `ui.section`, `ui.slider`,
`ui.toggle`, `ui.choice`, `ui.set` and `ui.list`, each taking a setting's keys with its `id` and giving one entry of the
list, with only the keys its type takes (a misspelt key is an error naming the setting); every one takes `label`,
`affects` and `hidden`. The page itself, its sections, widgets and paging, is the engine's.

The `kinds` and `movement` modules (the plant and critter kinds from a mod's files, and how a critter moved) were
taken out on 2026-12-23 and come back through the SDK's stages. Planned later, **decoration only** (never saved,
hashed or seen by the logic): fish in the water, and worn paths, the ground's look along the busiest routes, from
`villager_paths`' traffic map (below).

### Assets (planned)

Replacing and adding the game's assets by id, for the look, beyond what a mod does today
([game data](game-data.md)):

- a load order among the mods that touch the same id, the later winning, with a **conflict mark** on the Mods tab's
  rows of both;
- built on it: an **HD texture mod** (larger textures, the user's pack in `mods_assets`), and a **model-rounding
  mod**: each model subdivided, its bone weights blended across the new vertices, its seams welded, and every pose of
  its clips tested for cracks; level 1 is smoothed normals alone.

The game's textures replaced from pictures are the retexture role's ([land textures](land-textures.md)), built.

### Creatures (later)

New creatures on an existing creature's skeleton and clips (no custom animations: the user's rule, 2026-12-13), with
their own skin textures, and skinned `.glb` models fitted to the base skeleton (joints `BW_sNN_bNNN`, the animals'
way, [game data](game-data.md#models-on-an-original-skeleton-or-with-their-own-d15)).

### The layers that change play

These are `required` online, saved and hashed:

- **buildings_core**: new building kinds and variants, their footprints, costs and jobs; the **scaffold spiral
  gesture**: with a scaffold in the hand, a round spiral picks the next building type of the same scaffold value.
  Two points to confirm in bw1-decomp first: that the original switches the miracle spirals off while an object is
  held, and how a scaffold's value is read. The gesture comes through an SDK gesture API that registers a shape with
  the context it applies in (here: a scaffold held).
- **crops_core**: crops by culture. Each tribe has its own crop kinds; a field's crop is the one its town's tribe
  picks; and `serapeum_library.land`'s biome limits where each grows. The fields' growth, harvest and food stay the game's;
  the library chooses the kind and its numbers.
- **town_core**: the towns' stores, households and jobs, built on the general pieces already in
  (sdk-town-stores, sdk-send, [the economy's gap map](economy-gap-map.md)).
- **econ_\***: the user's economy mod, split into dependent mods on the three above.

### villager_paths

An ant-trail pathfinding mod for the villagers, deterministic:

- **trail marks**: each villager's walk leaves a mark on the cells it crosses; a per-cell counter that passes a
  threshold turns the cells into a path;
- **routes**: cached between places and shared by every villager going the same way;
- **cost grid**: slopes and water cost more, paths less;
- **search budget**: a number of searches a turn (never time), so every machine plans the same;
- **two-level search**: between blocks first, then cells within them;
- **seeded** from the land's own footpaths, so a land starts with its roads;
- its **traffic map** will drive the planned worn-path look (decoration only, above).

It replaces the original's planner only while it is on (the D21 rule); the original's planner is what runs
otherwise.

### The order

The Serapeum Library first (built), then the assets' HD and rounding mods, then the play layers in the economy's order
([gap map](economy-gap-map.md#the-order)), with `crops_core` needing `serapeum_library.land`'s biome reads, and `villager_paths`
beside `town_core`. Creatures after the assets.

## Pending

- Everything but the Serapeum Library. Each library gets its own page and rows when its first car starts.
