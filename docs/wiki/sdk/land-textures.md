# Land textures: a mod's own land textures, land by land

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

The land's textures (the materials of each `.lnd`) are known by their content: the SHA-1 of a material's texels as
the file stores them. `lndtool textures` exports each land's materials into a folder of its own with readable names
and a catalog; the mod that takes the retexture role (`sdk.define.retexture()` in its `data.lua`; such a mod
requires `serapeum_library`) ships edited or larger copies in its `assets/textures/` folder, and they replace
the land's own as it loads, only with the mod on: each at its own size near the camera ([detail](#detail)), and its
name's words say what its ground is for the mods' reads ([words](#words)). Status: the tool, the export at the first
start, the replacement at its own size, the tiling, the words and the meshes' textures are built.

## The original

The original draws each land's materials as they are in its `.lnd`: 256 by 256 texels, 16 bits each (5 bits a colour
and one of alpha), with no names; many lands carry the same textures. It has no way to replace one.

## openblack

### The export tool

`lndtool textures <lnd>... --out <dir>` writes, for each land in its file names' order, a folder
`<dir>/<Land>/`: `<Land>` is the land's readable name (`land_textures::ReadableLandName`): the game's 21 lands by the
SDK's table (`k_ModSdkLands`: Land1, Tutorial, NorseGod, EgyptianGod, TwoPlayers...), any other land (a mod's, a 64 by
64 one) its file's stem in CamelCase (`my big land_2` is `MyBigLand2`, with one log line), a second land of one name
`-2`. In it, each texture once as `<Land>_<Kind>_<n>.png` (RGBA8, the 5-bit channels widened as
`(v << 3) | (v >> 2)`), where `<Kind>` is the material's type's word (Water, Earth, Sand, Rock, Grass, Snow, Ground for
any other) or Figure for a drawing in its texture (`mod_ground::FigureBoxesOf`), and `<n>` counts the land's textures
of that kind in their materials' order; two materials of one texture share its file. And `catalog.tsv`: a line a
material, its file's name, its key (sha1), its material index and its kind. A texture several lands share is in each
of their folders (`land_textures::Catalogs`, `CatalogText`, pure and tested; `apps/lndtool/textures`).

The exported textures are the game's data: they go to the user's own folder only, never into the repository.

### Replacements, land by land

The retexture mod's `assets/textures/lands/<Land>/` holds that land's replacements, by the catalog's names (with the
folder's `catalog.tsv`; a file renamed with words before its name, `<Words>_<Land>_<Kind>_<n>.png`, is still its
texture's: renamed alone it is neither exported again nor a replacement, `land_textures::CatalogNameOf`) or as
`<sha1>.png`; `assets/textures/lands/_all/` holds replacements for every land that has
the texture. As a land loads it looks in
its own folder first, then in `_all`, else it keeps its own texture: a replacement in one land's folder never changes
another land (`land_textures::ReplacementsOf`, pure and tested).

### The retexture rules

The retexture role follows one set of pure rules in the game (`src/AssetsCore.h`, `assets_core`, tested over a fake
file system); no mod's Lua takes part:

- **The catalog** of a folder: a version line (`# serapeum_library catalog 2`), then a line a texture: its file's name, the
  original's sha1, its index in its source, its kind, and the exported file's size and modification time.
- **The export** writes a source's textures whose files are not there, never over one that is, and the catalog, when the
  folder has none or an older one; deleting a file, or the folder, brings the original back at the next start.
- **A file is used only once it differs:** the size and time the catalog has are the untouched export (the original,
  no decode, no upload); else its sha1 is taken: the original's again (saved unchanged) keeps the original and the
  catalog takes the new size and time, any other replaces it.
- **The size cap:** a land replacement is drawn at its own side, a power of two from 64 to 4096, square, halved down
  to the "Largest texture size" setting (512, 1024, 2048 or 4096; 2048 by default; `land_detail::SideOf`); a picture of
  another shape is left out, its file and why in the log and on the mod's panel in the Mods tab ("Left out: ..."). The
  meshes' ones are halved to the cap (`assets_core::ScaledToCap`) and then compressed (below). No VRAM budget is
  applied.

### In the game: the retexture role (2026-12-14)

The game reads the textures of the running mod that took the retexture role (`ModScriptsInterface::ModOfRole`; of two,
the first in the load order) and that mod's settings `lands`, `meshes`, `max_texture_size`, `tiling` and
`land_tiling.<land>.tiling`; no mod's id is written in the game. With such a mod on (it needs `serapeum_library`), as each
land is made (`ModLandTextures`, a service there only with the mod running): the land's textures whose files are
missing in `assets/textures/lands/<Land>/` are written there with the catalog (one log line a land), then each material
whose file differs from the export (by the catalog's size and time, then by the picture's key) or that
`assets/textures/lands/_all/` names is replaced: the block textures paint with it at the land's 256 by 256 (scaled
linearly and narrowed to the land's 16 bits, so a replaced ground keeps its colours at the near / far switch), and the
ground's detail draws it at its own size ([detail](#detail)). With nothing changed and no tiling, or the mod's lands
switch off, the land is drawn as always. The PNGs are decoded by the mod loader library (`ModLoader_DecodePng`).

The exported pictures widen each 5-bit channel v to round(v x 255 / 31), the 8-bit value nearest the shader's 5-bit
unorm v / 31; the detail's own copies of the land's materials do the same.

**The first start's export (2026-12-17, the user's):** with the role's mod on and its lands switch on, every game land
not yet exported (no `catalog.tsv` in its folder) is exported behind the loading bar at the program's start, a land a
step of the bar ("Land textures: Exporting the lands' textures, 3 of 21"), the lands exported before left alone; a land
made later exports itself as before (a mod's land, a land whose folder was deleted). Each land's file is read where
the game's scripts load it from: the three multiplayer lands from `Data/Landscape/Multi_Player/`, the others from
`Data/Landscape/` (`land_textures::LandFileOf`, by the SDK's land table, `k_ModSdkLands`).

The meshes' replacements are made once the tips screen shows at the start (2026-12-15, the user's: the first start's
compression of 50 HD pictures took about two minutes with nothing moving): the pack's own textures load as always, then
after the pre-intro the files are checked, read and compressed by up to four workers, each result kept at its own
place (the same replacements in the same order however the work is shared), the tips screen's loading bar moving on
and the window answering meanwhile, a log line every ten files and one when done; each replacement then takes the
place of the pack's texture of its id (the hand's pick keeps the original's mask). Without the mod the start is as
before.

### A player's edited files are always hashed (2026-12-15)

A catalog row keeps a file's size and time only when the row is the catalog's own for the same picture, or when this
start's export has just written the file (`assets_core::StatToKeep`). A file that was there before the catalog knew
it (no catalog, one of an older version, a lost row) gets no stat, so `CheckFile` hashes it: an edited one is a
replacement, an unchanged one takes its stat then. Before, such a file took its stat as it was, so the player's edited
pictures were recorded as the export and never used again (the libraries' rename changed the catalog's first line, and
every row was read anew). File names are one file when they differ only in case (`assets_core::SameFileName`): on Windows'
disk a player's `texture_14.png` is the export's `Texture_14.png`, which the export never writes over (it checks the
disk too before writing), so two of the user's HD pictures are no longer replaced by the originals.

### Tiling (2026-12-15; drawn by the detail, 2026-12-17)

The retexture mod's Tiling section (its settings, `serapeum_library.textures.page()`) repeats the ground's
textures over each block: "Every land" (x1 to x4) and each of the game's lands' own (`land_tiling.<land>.tiling`, its
readable name in lower case; "same" for every land's), on the lands strip below. As a land is made, `ModLandTextures::TilingOf` gives each of its materials
that number (`land_textures::TilingOf`: every material, water included, but a figure, which keeps its place). The
block textures paint every material once, as the game does; the detail repeats the picture t times over the block,
its mips taken for the repeated size, so the bump, the shadows and the figures stay where the block texture has them
([detail](#detail)). x1, and every land without the mod, is the game's own drawing.

**The lands strip (the user's, 2026-12-17).** The retexture page's lands are an object panel (`ui.objects` with
`strip = "land_textures"`, [settings](mods.md#settings-d22)). Each land is a row of its readable name and its
exported textures' 64-pixel thumbnails, in its catalog's order. Five show, with "+N" for the rest. A yellow mark on
a thumbnail's corner means the player changed that file from the export (`ModLandTexturesInterface::CatalogOf`:
its stat, then its pixels, against the catalog). The pointer over a thumbnail shows its words. A click picks the land
and the texture: the texture shows large on the right with four lines under it (its file, its words, where they come
from, edited or as exported; `ModScriptsInterface::WordsOfTexture`), and the land's Tiling under them. The search box
finds a land by its name.

### Detail

The land is drawn from its block textures (16 texels a cell, 4 bits a channel, the countries blended with the
footprints, static shadows and river beds baked in): a picture larger than 256 could never show through them. With a
retexture mod's pictures or tiling for the land, the land is drawn by the Serapeum Library's program in the base's
place (`TerrainDetail`: the base's `vs_terrain` and the library's `fs_terrain_detail`, made on demand; the base's
`fs_terrain` is untouched): each fragment's block texture colour is carried over to the mod's pictures of the
materials the block texture mixed at that texel,

    colour = clamp(block + (sum(w high) - sum(w low)) k, 0, 1),   k = sum of block's channels / max(sum of sum(w low)'s channels, 3/32)

each material with its share w, `high` the mod's picture (or the land's own, where the mod did not change it) at its
own size and repeated by the tiling, `low` the land's own 256 by 256 as the block texture painted with it. The shares
are worked out per fragment as the bake works them per texel (`land_detail::TexelShares`, its pure twin, tested
against `block_texture::CountryTexel`): each corner country, by its cone weight at the texel's place in its cell,
gives the two materials of its level min((h >> 8) + noise, 255), the first by the coefficient out of 256 and the
second by the rest. A texel the block texture painted with the material as it is keeps its colour; one it lit or
shaded (block = s low) takes s high; one painted over (a footprint, a shadow, a figure) keeps its own colour with the
picture's detail on it. The floor keeps a black texel black, never a number that is not one (`land_detail::DetailColour`,
tested on black, on fully lit ones, on a footprint and on a picture with less of a channel than the land's own,
clamped at 0). (2026-12-19, the user's report: until then the block was multiplied by high / low channel by channel,
which turned a grey footprint over a ground with little of one channel, sand with little blue, blue or violet, that
channel's ratio up to 32: the footprints by the temple and the town's buildings on the Japanese God's playground.) The textures it reads, made only for such a land (`LandDetailTextures`, their
bytes in one log line a land): the mod's pictures with their mips (`Texture2D::CreateMippedArray`; one white texel
when it changed none), the land's materials as the block texture paints with them with their mips, a table of the
countries' levels, the cone weights and each material's repeats and picture, the cells' altitudes and countries (a
block's 17 by 17 made again as its altitudes change), and the land's noise. The mip levels come from the place's
derivatives, taken before any branch. Cost: a few texture reads a fragment; no texture grows with the land, so a 64 by
64 land costs what a 32 by 32 one does a pixel.

### Words

A land texture's words say what its ground is for the mods' reads (`sdk.world.read` at a point takes the biome and
the ground of the material drawn most there, `mod_world::ReadingOf`), from four places, the first that has them:

1. a texture its player renamed `<Biome><Ground>_<Land>_<Kind>_<n>.png` in the retexture role's mod (the one names
   rule of `serapeum_library.names`: one biome word, then one ground word, either left out, one word of both lists
   both: `DesertSand`, `Mud`, `Snow`), declared by its name (`serapeum_library.textures.ground_words()`);
2. a mod's words for the texture's key (the sha1 of its texels, the same texture on every land), the last mod's in the
   load order for the same key;
3. the Serapeum Library's own words for the game's textures (`land/default_words.lua`, declared by its `data.lua`), so
   every mod reads them with no retexture mod at all;
4. none: the material's type alone, as the reads always took it.

All of them go through `sdk.define.ground_words(<Land>_<Kind>_<n> or a key, { biome, ground })`, in the data stage.
Each land's materials' names and keys are worked out as the land is made, only with the mods' scripts running
(`LandIslandInterface::GetMaterialNames`, `GetMaterialKeys`). The words are the SDK's lists (`k_ModSdkBiomeWords`,
`k_ModSdkGroundWords`, `sdk.world.words()`): Meadow, Forest, Jungle, Savanna, Desert, Beach, Mountain, Snow, Volcanic;
Grass, Sand, Rock, Mud, Snow, Ice, Soil, Water. A read gives the words themselves (`biome_word`, `ground_word`:
Savanna is not Desert, Jungle not Forest) and, beside them, the engine's biome and ground each stands for (`biome`,
`ground`, for what reads the engine's sets). Only the mods' reads take them: the game's own material types and rules
stay as they are.

### The meshes' textures compressed (2026-12-15)

A meshes' replacement (`assets/textures/meshes/Texture_<id>.png`, with its `catalog.tsv`, [the texture
map](texture-map.md)) is drawn block-compressed
when the mod loader library has its encoder (`ModLoader_EncodeBc`, bimg's encoder, linked into the library only, so the
game's own executable does not grow): BC1 when every texel is opaque, BC3 when one is not (a cut-out keeps the
original's alpha first), each level of the same mip chain the uncompressed path draws (`mod_texture_mips::Chain`)
compressed on its own. The result is kept in the mod's `cache/bc/<key>_<width>x<height>.bc` (the key the SHA-1 of
the final 8-bit RGBA texels, `mesh_textures::PackCompressed`: a header with its mark, version, size, format and level
count, then the levels), so a picture is compressed once until it changes; a file of another version or size, or cut
short, is made again. The start's log line counts the compressed ones and their memory. The texture is made with all its levels at once (a level under 4 by 4 texels taking a
whole block): bgfx's Vulkan renderer copies a compressed level updated on its own by whole blocks of the level's size,
so the 2 and 1 texel levels copied nothing and lost the device (j974's crash). The folder `cache/` is a known entry of
a mod's root. BC1 is an eighth of RGBA8,
BC3 a quarter (the 50 HD pictures: 54 MB, from 194 MB). Without the encoder (an older library) they are drawn in RGBA8 as before.

## The terrain mod (examples/mods/terrain, 2026-12-17)

The retexture role's mod made new, thin:
- `data.lua` is `serapeum_library.textures.retexture()`: the role, and the renamed textures' words.
- `settings.lua` is `textures.page{ labels = "short", meshes = false }`: ground textures on or off, the largest
  texture, and the tiling for every land and each land's own.
- The shipped textures' default words are the library's (`serapeum_library/scripts/land/default_words.lua`), so it
  ships none. A renamed texture's words go over them.
- Its own tests check those defaults (76 keys, the SDK's words).

## Pending

- Nothing recorded.
