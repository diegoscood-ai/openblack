# How to make a deer

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

A deer is a new animal made in a manifest, one small Lua file and one model. It is a **variant** of the horse: it keeps the
horse's skeleton and clips and its place in saved games, and changes its mesh, its name, its numbers and its
behaviour. This page is the model for the SDK's how-to pages: an example first, then what the game does with it.

**Status: built for the traits below marked built** (`fears_humans`, `flee_distance`, `herd`, `herd_size`) and the
model's import; the others are planned ([the animals' rows](../project/progress/sdk/animals.md)). The `animals` example
mod makes its deer this way.

## The original

There is no deer in Black & White. Its animals are the original's kinds (sheep, cow, horse, pig, tortoise, lion,
tiger, leopard, wolf and the birds; v1.42's table has no goat nor zebra row), each a row of `info.dat`'s animal table
([animals](../beings/animals.md)). What they flee from is fixed by the original: predators within 25 m for the kinds
whose row says so, a creature, a nasty miracle, and, for predators, a thing thrown from the hand; **no animal flees from
people or from the hand** ([animal reactions](../beings/animal-life.md)). So "flees from people" is new behaviour; the
deer's flight reuses the original's own state for running from a frightening thing, with a villager as that thing.

## openblack

### 1. The folder

```text
Mods/deer/
  mod.txt
  data.lua
  preview.png                256 x 256
  assets/deer.glb            the deer's model, on the horse's skeleton (joints BW_sNN_bNNN)
```

### 2. mod.txt

```text
id: deer
name: Deer
description: Shy deer in herds, running from people.
version: 1.0.0
author: Someone
api: 1
affects: play
```

A deer that runs from villagers changes the game, so `affects: play` (the default, said here plainly). The traits are
the engine's own: no library is needed.

### 3. data.lua

```lua
data.animal["deer:deer"] = data.copy("base:Horse", {
  mesh = "assets/deer",
  name = "Deer",
  fears_humans = true,
  flee_distance = 30,
  herd = true,
  herd_size = 6,
})
```

- It runs in the data stage and builds one entry, `data.animal["deer:deer"]`, a copy of the horse's row with these
  changes; the original's rows are named by their names in `info.dat`, spaces as `_` (`base:Horse`).
- `mesh` is the mod's model by its path without the extension; without the file the deer looks as the horse. `name`
  is a plain text of up to 128 bytes.
- Each trait is served by a built-in behaviour written in C++ and tested ([the traits](game-data.md#traits-behaviour-without-code));
  a bad value is one log line naming the mod, and the trait is left out.
- The deer is placed in play from `control.lua` (`sdk.world.make` or `sdk.world.make_flock`, in the turn), as the
  `animals` mod does.

### 4. What the game does with it

| Trait | What the deer does | Through |
|---|---|---|
| `fears_humans = true`, `flee_distance = 30` (built) | runs from a villager closer than 30 m | the original's state for running from a frightening thing, with the villager as the thing |
| `herd = true`, `herd_size = 6` (built) | lives in herds of up to six | the flock, as the original's |
| `fears_predators = true` (planned) | runs from lions, tigers, leopards and wolves within 25 m | the animal row's own flag, as the sheep's |
| `habitat = "forest"` (planned) | keeps its domain among the trees | its flock's domain, placed on forest ground |
| `active = "day"` (planned) | sleeps at night | its sleep need and the time of day |
| `diet = "grass"` (planned) | grazes | the row's food types |

### 5. When the traits are not enough

Add a `control.lua` with a decision hook that picks the deer's next state from the game's own ones, or a new state made
of the game's moves and clips ([behaviour](api.md#behaviour-d18)).

### 6. Checking it

The loader reports the folder's and `mod.txt`'s problems on the Mods page and in the log, by file and line; a planned
`--mod-check Mods/deer` would check the frozen data the same way from the command line. The boar, the example of [stage (c)](testing.md#the-example-mods), checks the flight on a synthetic land, twice,
to the same state hash.

## Pending

- The planned traits and `--mod-check`: [the animals' rows](../project/progress/sdk/animals.md).
