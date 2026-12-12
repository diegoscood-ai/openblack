# The SDK's architecture

## Summary

Every mod is Lua, and the SDK is as small as it can be while it does the job. It has three layers: a small **core** in
C++ inside the game, off without mods; the **framework mods**, Lua mods we maintain on the core's API; and **content
and supermods**, Lua mods anyone writes on the frameworks. A mod runs in two stages kept apart, as Factorio's do: the
**data stage** builds and edits one table of everything and is then frozen; the **control stage** answers the game's
events in play. The original game itself stays C++ and 1:1: the `base:` entries a mod sees are a view of its data,
not a port of the game into Lua.

## The original

No mods; see [the SDK](README.md#the-original).

## openblack

### The three layers

| Layer | What it is | What it may touch | Class | Where it saves |
|---|---|---|---|---|
| **Core** (C++, in the exe and `ModLoader.dll`) | the sandbox and the Lua API, the asset import (glTF, PNG), the engine capabilities (material maps, terrain textures, decoration layers, replaceable services, the trait behaviours) and the world queries | the game, through its own systems and caches; every capability off and unreachable until a framework mod switches it on | both: a capability is `local` (drawing, sound) or `play` (it changes the game) | nothing of its own; it saves what the mods hold |
| **Framework mods** (Lua, ours) | `render_plus`, `terrain_plus`, `grass`, `pathfinding_plus`, `behaviour_traits`, the economy's resources; they switch the core's capabilities on and give content mods simple helpers | the core's API; the heavy work stays in the core's C++ | each says `changes_play`; `grass` is local, `pathfinding_plus` play | their records and components, in the save's side file |
| **Content and supermods** (Lua, anyone's) | animals, buildings, looks, settings, quests and lands; a supermod such as the economy one is many content mods built on frameworks through `requires` | the `data` table in the data stage; events, decisions and their own state in the control stage | `local` or `play`, as the manifest says | their records and components, in the save's side file; their settings in the profile |

### A mod's files

```text
Mods/econ_core/
  mod.lua        the manifest: a table, no code
  data.lua       the data stage: tables only
  control.lua    the control stage: events and hooks
  scripts/       the modules they require
  meshes/ textures/ animations/ sounds/   assets, named econ_core:<path>
  text/          strings per language
  override/      replacements of the original's files (assets only)
  preview.png
```

### The one exception to "every mod is Lua": quests in CHL (D26)

Every mod's code is Lua, but a mod's **quests** may be written in **CHL**, the original's own challenge language, the
language of the original's quests and of its expansion's. A mod ships CHL source as text; openblack compiles it at load
with its own compiler (`components/lhvmcompiler`, which rebuilds the original's `challenge.chl` instruction for
instruction) and runs it on the game's LHVM, a closed and deterministic path. Lua may start and stop a mod's quests,
and reads the same natives. Quests, land scripts and new lands are content (the third layer).

### The data stage

- `data.lua` runs once at start, every mod's in load order, before any land. It only builds and edits tables: no game
  state, no hooks, no random numbers.
- **One table of everything**: the original's kinds are entries under `base:` (`data.animal["base:horse"]`), read
  from the game's own tables at start. A mod edits them in place (`data.animal["base:horse"].speed = 9000`) or adds
  its own (`data.animal["econ_core:boar"] = data.copy("base:pig", { fears_humans = true })`); a later mod sees an
  earlier mod's edits, so the load order decides, the last edit winning. This replaces separate override rules for
  data; file overrides stay for assets only.
- Small helpers make it read as data: `animal "deer" { base = "base:horse", fears_humans = true, herd = true }`,
  `setting "grass_distance" { type = "slider", min = 50, max = 400, step = 10, default = 200, kind = "local" }`.
- At its end the result is **frozen and hashed** into the mod set's hash (D10). The checks, `--mod-check` included,
  work on that frozen data, not on running code: an unknown key, a wrong type or a bad id is a message naming the
  mod, the file and the line.

### The control stage

- `control.lua` runs after every mod's data stage. It registers handlers: `sdk.on.<event>(fn)` for the game's events
  (a thing made or gone, a villager ate, food moved, a day began...), decision hooks for chosen kinds, and
  `sdk.on.nth_turn(n, fn)` for the few things that need a clock. There is no hook over every thing every turn: bulk
  queries return lists, and heavy behaviour stays in the core's C++ (the traits).
- **Hook composition**: when two mods hook the same decision, they run in load order; each returns a choice or
  passes, and the first choice wins. `--mod-check` shows the order. Nothing is replaced silently.
- Everything runs in the synchronised turn, on the game's random streams ([sandbox](sandbox-and-determinism.md)).

### Versions

- The core's API has one version, `api = 1` in `mod.lua`; a mod of another major API is refused with a plain message.
- Framework mods use semantic versions, and `requires` takes ranges (`{ "render_plus >= 1.2" }`); a breaking change
  bumps the major version, and a mismatched mod is refused, saying which version it needs and which it found.

### Online, later: desync tools

Designed now, built with network play: a per-turn hash of the mods' state, folded into the game's existing state hash,
and a desync report that names the first mod table that differs between two machines.

### Tools for modders (debug mode only)

- `--mod-check <folder>`: checks a mod's layout, ids, manifest, data, settings, assets and dependencies, and the
  order of the hooks, with plain messages that name the mod, the file and the line and say how to fix it.
- **Hot reload** of a mod's local assets and settings while playing.
- **A template**, `examples/mods/template`, and short guides in the style of [how to make a deer](how-to-make-a-deer.md),
  examples first.
- Every error message names the mod, the file and the line, and says what to do.

### Milestone M1: a working SDK

M1 is a base SDK ready for mods of every kind and for new quests. It is done when four example mods run end to end,
from the Mods tab to a save and a load, each an integration test:

1. **A building upgrade**: a `.glb` override of a base building (stage (a)'s import).
2. **The boar**: a variant of the pig with the flee-from-people trait (D18's traits, `behaviour_traits`).
3. **The cart**: `sdk.model.set_slot` and `set_material` on a modular `.glb` (D16).
4. **A small CHL quest on Land 1** (D26): it shows a text, and completes when a villager reaches a point.

The cars to it are in [the README's roadmap](README.md#roadmap-to-m1). Everything else (the economy's resources, path
finding, `render_plus`, the campaign as data) is M2 or later.

## Pending

- Most of it; the rows are on [the SDK's progress pages](../project/progress/sdk/foundation.md).
