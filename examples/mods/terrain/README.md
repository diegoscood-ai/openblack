# terrain

The lands' ground textures as pictures. It takes the retexture role (serapeum_library.textures); drawing only.

1. **Export:** at the first start with it on, every land's ground textures are written into
   `assets/textures/lands/<Land>/` as `<Land>_<Kind>_<n>.png`, with a `catalog.tsv`. Nothing already there is
   overwritten.
2. **Edit or upscale** any of them, keeping its name: it is drawn in place of the land's own, at its own size, up to
   the largest size set.
3. **Rename** one with words, `<Biome><Ground>_<Land>_<Kind>_<n>.png`, for example
   `DesertSand_EgyptianGod_Sand_2.png`, to say what its ground is for the plants, the critters and the prints. The
   words are the SDK's own: Meadow, Forest, Jungle, Savanna, Desert, Beach, Mountain, Snow, Volcanic, then Grass,
   Sand, Rock, Mud, Snow, Ice, Soil, Water. It changes the look only, never the game's own ground.

Every shipped texture already has its words, as the Serapeum Library's defaults, so a land's grounds are right with
nothing renamed. A renamed texture's words go over them.

## Its settings

- Ground textures on or off.
- Largest texture.
- Tiling for every land, and each land's own in the lands' strip, with their textures' thumbnails.
