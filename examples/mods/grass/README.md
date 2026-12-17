# grass

Grass over the lands, by their ground words (serapeum_library.land's defaults, or a terrain mod's), drawn by the
plants' pass: instanced, kept per cell, thinned by distance and by the frame rate. Drawing only: the game plays the
same with it on or off.

## Its kinds (scripts/kinds.lua)

| Kind | Grows on | A cell, at Normal | Height |
|---|---|---|---|
| grass | Meadow, Forest, Jungle grass | 60 | 0.6–1.4 m |
| tall_grass | Meadow, Jungle grass, smaller patches | 15 | 0.9–1.7 m |
| dry_grass | Savanna grass and soil | 40 | 0.4–1.0 m |
| wet_grass | any grass within 8 m of fresh water, never the desert's | 30 | 0.5–1.1 m |

None grows in the desert. Each grows in round patches of its own, and thins out on slopes past 24° (tall grass past
18°) to none at 31° (24°).

## Its pictures

Put them in `assets/`, named `<Biome><Ground>_<kind>_<more>_<N>P.png`:
- `<Biome><Ground>`: optional words, each capitalised, saying where that picture grows in place of its kind's own
  (`SavannaGrass_dry_grass_tufts_1P.png`).
- `<kind>`: one of the kinds above.
- `<more>`: anything of yours (letters, digits and _).
- `<N>P`: its planes, 1 to 3.

A kind's pictures share its numbers, so more pictures mix rather than add. A name that breaks the rule is left out,
with one log line saying why.

## Its settings

- **Grass:** off, sparse, normal or lush.
- **Each picture:** shown or not, and its amount: few, normal or many.

The draw distance and the frame rate the plants keep are the Serapeum Library's own, shared by every nature mod.
