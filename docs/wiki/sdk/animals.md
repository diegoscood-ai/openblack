# Animals: herds placed by the land's words (the `animals` mod)

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

**Status: the herds module and the mod are in (2026-12-17), on `sdk.world.make`/`make_flock` of the game's own animals
and the animals' preview. The biome table and the story lands' rule are the user's (confirmed 2026-12-17); the
predators stay off by default (no answer yet).** A green mod: its animals are the game's own things, saved with it and walked, fed and seen by the
game's logic, so it changes play and every player of an online game needs it in the same version.

## Summary

- **`serapeum_library.herds`** places a mod's herds over a land's first turns, once a land: the land is read on a
  grid of points (40 m apart on today's lands, wider on bigger ones; 256 a turn) from a corner the game's own random stream picks, and each kind takes, in its
  table's order, the first points whose words suit it, far enough from the other herds, the towns and (for the game's
  own animals) the things the land was made with. A herd is made in the turn its spot is found. The land's own flocks of a kind count
  towards its herds, so a land with its own sheep gets only the ones missing; a kind whose animal the game has not (the
  goat: v1.42's info.dat has none) is said once and left out.
- **`animals`** gives it the game's ground animals by biome and the user's four variants (boar, deer, bull, sea
  turtle), with an amount preset, a predators' switch and an object panel row a kind.

## The original

In the original a land's animals come from its script. Nothing here changes them: the mod adds herds, and
keeps the game's own animals it adds about 150 m from everything the land was made with.

## openblack

- **The scan:** `herds.turn(turn)`, from the mod's turn hook. A land of today's size (5120 m a side) is `128²` points
  40 m apart, 16 384, so 64 turns (about 6.4 s); on a bigger land the step grows with its side (`herds.step_of`: 160 m
  on a land of 64 by 64 blocks), so every land is scanned in about 64 turns at the same cost a turn. Once a land's scan
  has begun, the things made or loaded on it are no longer collected. Each point is one `sdk.world.read`; it suits a kind when its biome and ground words are the kind's, its slope
  is under the kind's most (20° by default), it is not water and not on a figure. The sea turtles read sand by the sea
  instead (`land.sand_by_the_sea`).
- **The words are checked as the herds are planned:** `herds.plan` stops the mod at the start, saying
  "`<mod>:<kind>: <word> is not a biome`" (or a ground) for every word of its kinds that is not one of
  `sdk.world.words()`'s (`herds.wrong_words`), since a misspelt word would never match the land; the plants and critters
  have the same check in the loader.
- **What a herd keeps from:** 300 m from every other herd (the predators 600 m, the turtles 500 m), 60 m from every
  town, and for the game's own animals the 50 m squares of every animal, villager, abode and creature the land was made
  with, within 150 m (kept in the record as squares, so a save needs no list of things).
- **Once a land:** the record holds, under `herds_` (a save keeps only keys of letters, digits and _), the walk's corner and place, each kind's herds made, the spots and
  the squares; `herds_done_<land>` ends it. A saved game loaded during a scan goes on from where it was; a land done is
  never placed again.
- **The game's random stream only:** the corner, the herds' sizes and the turtles' places are `sdk.random.game` draws,
  in a fixed order (points in walk order, kinds in table order), so two machines make the same herds in the same turns.
- **The bulls** join the land's own cow flocks at its first turn, one a flock, in the order their cows were made.
- **The sea turtles' life** (`herds.lives.rise_and_sink`): it rises out of the sand at the waterline, walks the wet sand
  20 to 40 s, is sent back to its place and sinks, then rises again within 200 m along the same coast. It rises and sinks
  by `step` (20) a turn of its `depth` (400), kept as `depth_step` apart from the life's own turn function. The depth is drawn
  only (`sdk.world.set_drawn_depth`); its phase, place and depth are a component on it (`herds_life`), so a save keeps
  it.
- **Settings** (`herds.page`): `amount` (off, few, normal, many: 0, 50, 100, 160% of the herds), `predators` (off by
  default), and an object panel of the kinds (`animals.<id>.on`, `animals.<id>.amount`), grouped as the game's animals,
  the predators and the new ones; a variant's row shows its model playing its base's stand clip (`preview =
  "animal"`). All change play and count from the next land.
- A variant is defined only with its model (`assets/<id>.glb`); without it one line says it is left out. The library
  makes them, `herds.define_data(spec)` in the mod's `data.lua`: each `spec.variants` entry the copy of its base with
  its model, its name, sizes, fear of humans, flee distance and herd, in the order of the ids.

## Pending

- The user's answer on the predators (off by default until then).
- A preview for the game's own animals (their rows show none: the preview draws a mod's variants).
