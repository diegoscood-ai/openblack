# How to make a deer

## Summary

A deer is a new animal made in three small Lua files and one model. It is a **variant** of the horse: it keeps the
horse's skeleton and clips and its place in saved games, and changes its mesh, its name, its numbers and its
behaviour. This page is the model for the SDK's how-to pages: an example first, then what the game does with it.

**Status: design.** The traits and the import are planned ([the animals' rows](../project/progress/sdk/animals.md)); the folder and
`mod.lua` are read today.

## The original

There is no deer in Black & White. Its animals are the original's kinds (sheep, cow, horse, pig, tortoise, goat,
zebra, lion, tiger, leopard, wolf and the birds), each a row of `info.dat`'s animal table
([animals](../beings/animals.md)). What they flee from is fixed by the original: predators within 25 m for the kinds
whose row says so, a creature, a nasty miracle, and, for predators, a thing thrown from the hand; **no animal flees from
people or from the hand** ([animal reactions](../beings/animal-life.md)). So "flees from people" is new behaviour; the
deer's flight reuses the original's own state for running from a frightening thing, with a villager as that thing.

## openblack

### 1. The folder

```text
Mods/deer/
  mod.lua
  data.lua
  preview.png                256 x 256
  meshes/AnimalHorse1.glb    the deer's model, on the horse's skeleton (joints BW_sNN_bNNN)
  text/en.lua                its name
```

### 2. mod.lua

```lua
return {
  id = "deer",
  name = "Deer",
  description = "Shy deer in the forests, in herds, out by day.",
  version = "1.0.0",
  author = "Someone",
  api = 1,
  requires = { "behaviour_traits >= 1.0" },
  changes_play = true,
}
```

A deer that runs from villagers changes the game, so `changes_play = true`; the traits are the framework mod
`behaviour_traits`'s.

### 3. data.lua

```lua
animal "deer" {
  base = "base:horse",
  mesh = "meshes/AnimalHorse1",
  name = text "deer.name",
  fears_humans = true,
  flee_distance = 30,
  fears_predators = true,
  habitat = "forest",
  herd = true,
  herd_size = 6,
  active = "day",
  diet = "grass",
}
```

- It runs in the data stage and builds one entry, `data.animal["deer:deer"]`, a copy of `data.animal["base:horse"]`
  with these changes.
- Each trait is served by a built-in behaviour written in C++ and tested ([the traits](game-data.md#traits-behaviour-without-code)).
  An unknown key or a wrong type is a message naming `deer`, `data.lua` and the line.

### 4. text/en.lua

```lua
return { ["deer.name"] = "Deer" }
```

### 5. What the game does with it

| Trait | What the deer does | Through |
|---|---|---|
| `fears_humans = true`, `flee_distance = 30` | runs from a villager closer than 30 m | the original's state for running from a frightening thing, with the villager as the thing |
| `fears_predators = true` | runs from lions, tigers, leopards and wolves within 25 m | the animal row's own flag, as the sheep's |
| `habitat = "forest"` | keeps its domain among the trees | its flock's domain, placed on forest ground |
| `herd = true`, `herd_size = 6` | lives in herds of up to six | the flock, as the original's |
| `active = "day"` | sleeps at night | its sleep need and the time of day |
| `diet = "grass"` | grazes | the row's food types |

### 6. When the traits are not enough

Add a `control.lua` with a decision hook that picks the deer's next state from the game's own ones, or a new state made
of the game's moves and clips ([behaviour](api.md#behaviour-d18)).

### 7. Checking it

`--mod-check Mods/deer` reads the folder, `mod.lua` and the frozen data, and says what is wrong with the file and the
line. The boar, the example of [stage (c)](testing.md#the-example-mods), checks the flight on a synthetic land, twice,
to the same state hash.

## Pending

- Everything but the folder and `mod.lua`: [the animals' rows](../project/progress/sdk/animals.md).
