# critters

Small moving life over the lands, drawing only: the game plays the same with it on or off. Each kind lives where the
land's ground words say (serapeum_library.land's defaults, or a terrain mod's), and moves by the base game's own
steps: the butterflies' approved routine between flowers, the swarms in the fireflies' loops, the crabs sideways.

## Its kinds (scripts/spec.lua)

| Kind | Lives on | In 100 cells | Moves |
|---|---|---|---|
| butterflies | Meadow and Forest grass, on the 3D flowers (or each other's places, with the plants off) | 3 | hover between flowers |
| bees | Meadow grass, at the flowers | 6 | hover, small loops |
| flies | Meadow, Forest, Savanna | 4 | hover, the fireflies' loops |
| moths | every biome but Snow, at the game's lights, by night | 3 | hover |
| ants | Meadow, Desert, Savanna, never on prints | 8 | walk |
| grasshoppers | Meadow and Savanna grass | 10 | walk, jumping away |
| crabs | the Beach's sand and rock, by the sea | 6 | walk sideways |
| fireflies' insects | inside the game's own fireflies | the game's | the game's |

## Its pictures and sounds

Put them in `assets/`:
- **Critters:** `<Biome><Ground>_<Kind>_<name>.gif`, the words optional and in place of the kind's, for example
  `SavannaGrass_butterfly_dry.gif`.
- **Ambiences:** `<place>_<name>.mp3`, the place being crickets, frogs, meadow or ambience.

## Its settings

Each group (swarms, butterflies, on the ground, crabs, the fireflies' insects) can be shown or hidden, with its
population, its size and its share of the draw distance.
