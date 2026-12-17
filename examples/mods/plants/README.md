# plants

The plants after the grass, by the land's ground words (serapeum_library.land's defaults, or a terrain mod's), drawn
by the plants' pass, instanced and kept per cell. Drawing only.

## Its kinds (scripts/kinds.lua)

| Kind | Grows on | A cell | Group |
|---|---|---|---|
| flower (flat) | Meadow, Forest grass | 3 | Flat flowers, off by default |
| bush | Meadow, Forest, Savanna grass and soil | 2 | Bushes |
| dry_bush | Desert, Savanna, any ground but snow, ice and water | 3 | Desert |
| cactus | Desert sand, soil and rock, in clumps | 2 | Desert |
| dune_plant | Beach and Desert sand, on the coastal ground | 4 | Desert |
| rushes, water_plant | by fresh water (the desert's too) | 16, 2 | Water's edge |
| shells, starfish, stones, footprint, algae, coral | the beach, the shallows | 1 each | Beach |
| flower, clover, fern, tropical_plant, tropical_flower (.glb) | meadow, forest, jungle | 1 to 3 | 3D plants |

## Its files

Put them in `assets/`:
- **Pictures:** `<Biome><Ground>_<kind>_<more>_<N>P.png`, N being the planes (0 lying on the ground).
- **Models:** `<Biome><Ground>_<kind>_<more>.glb`.

The words are optional and say where that file grows in place of its kind's own.

## Its settings

- **Plants:** off, sparse, normal or lush.
- **Each group:** shown or not.
- **Each file:** shown, and its amount (few, normal or many).

The distance and the frame rate are the Serapeum Library's own.
