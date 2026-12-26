# Texture map: where each of the game's textures lives

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

Every kind of texture the game draws, the file it comes from, the form the loader reads, and how a mod can change it
today: through a data mod (a file of the same path under the mod's `replace/` folder, which
`DefaultFileSystem::FindPathIn` reads before the game's own), through the retexture role (the land
materials and the meshes' textures, [land textures](land-textures.md)), or not yet. It is the map the retexture role's
next sources are built from (after the meshes' textures in `AllMeshes.g3d`, the rest), taking the categories below one
by one. Status: the map is complete for what openblack loads (2026-12-15); the land
materials and the meshes' textures have a retexture source.

## The original

The game's textures live in four kinds of file: the meshes' own textures (inside `AllMeshes.g3d` and inside each loose
`.l3d`), the land's materials (inside each `.lnd`), loose 16-bit pictures (`.raw`, with an alpha `<name>a.raw` beside
them, and the sky's `.555`), and the fonts. The names below are the game folder's.

## openblack

The loose `.raw` files of `Data\Textures` are all loaded at start under the id `raw/<stem>` (`WorldStart.cpp`; the
`Texture2DLoader` picks R8, RGB8 or ARGB4444 from the file's size, its alpha from `<name>a.raw`), so most of the
categories below are one of them. A data mod replaces any file the game reads by its path under `replace/`, but cannot add a file to a
folder the game lists (`DefaultFileSystem::Iterate` lists the game's folder only).

| Category | Files | Form | Scope | Changed by a mod today |
|---|---|---|---|---|
| Meshes' textures | `Data\AllMeshes.g3d` (the only `.g3d`) | G3D texture chunks, each a DDS (DXT1, DXT3, DXT5) | every land | the whole file, as a data mod |
| Loose meshes' skins | `Data\CreatureMesh\*.l3d`, `Data\Misc\*.l3d`, `Data\Spells\Meshes\*.l3d`, `Data\*.l3d` | 256 x 256 16-bit skins inside each L3D (`L3DMesh`) | every land | each file, as a data mod |
| Creatures' bodies, hair, art | bodies `Data\CreatureMesh\*.l3d`; hair `Data\C_Ape_Hair(a).raw`; skin art `OriginalChooseSymbol.raw`, `damage_new256(a).raw`, `damage_old256(a).raw`, `tattoocols.raw` | L3D skins and `.raw` (`CreatureSkinArtLoader`) | every land | data mod |
| Land materials | `Data\Landscape\*.lnd` | LND material chunks, 256 x 256 B5G5R5 a layer, an array | each land | the retexture role (each material, tiling); the `.lnd` as a data mod |
| Land noise, bump, low-resolution pages | inside each `.lnd` | 256 x 256 R8; the pages ARGB4444 | each land | the `.lnd` |
| Small bump | `Data\Textures\smallbump(a).raw` | ARGB4444 | every land | data mod |
| Snow | `Data\WeatherSystem\snowmap.raw` (the ragged edges, a byte map); `raw/SNOW`, `raw/SNOWA` (the cover) | bytes; `.raw` | every land | data mod |
| Sky | `Data\WeatherSystem\sky_<alignment>_<time>.555`, three layers blended; the dome `sky.l3d` | 16-bit BGR5A1 256 x 256 | every land | data mod |
| Sea | `Data\Textures\Sky(a).raw` (the water is named Sky); the rings `smoke.raw`; the environment map `envmap.raw` | `.raw` | every land | data mod |
| Temple | `Data\Citadel\engine\*.zzz` (zipped L3D, low variants), `Citadel\OutsideMeshes`, `Citadel\icons\*.l3d`; `icons(a).raw`, `ChallengeScroll.raw`, `PictureTexture.raw` | L3D skins and `.raw` | every land | data mod |
| Interface, hand, gestures | `Data\Textures\<name>(a).raw` (the interface's), the hand `Data\CreatureMesh\Hand_Boned_*2.l3d`, its glow `S_Hand_Flow.raw`, gestures `S_Gesture0/1.raw`, `mousehelp.raw`, `leash.raw`, `misc0.raw`, `pin.raw` | `.raw`, L3D | every land | data mod |
| Fonts | `Data\j0`, `f1`, `f3` (`.met` and `.fnt`) | the game's font files (`GameFontLoader`) | every land | data mod |
| Particles | each spell file of `Data\Spells\ZSpellFiles` names its texture, a `Data\Textures\*.raw` by its stem; spell meshes `Data\Spells\Meshes\*.l3d` | `.raw`, L3D | every land | data mod |
| Fire and smoke | `S_Fire(a).raw`, `S_SpriteSheet3.raw`, the light map `Data\Spells\LightMaps\S_LMFireBall.raw`, `smokea.raw` | `.raw` | every land | data mod |
| Clouds and weather | the mist `Data\Landscape\mist.l3d`; cloud shadows `sclouds.raw`; the storm `sstorm.raw`; rain and snowfall `ATMOS(A).raw`; the rainbow `rainbow.raw` | L3D, `.raw` | every land | data mod |
| Sun and moon | `Data\WeatherSystem\sun.l3d` with `raw/sun`; `moon.l3d` with `weather(a).raw`; the glow `ATMOS.raw` | L3D, `.raw` | every land | data mod |
| Prints on the land | the footprints inside each L3D (baked into the land's block textures), the rivers `river.l3d`, `river2.l3d`; the creature's footprints `misc0.raw` | L3D chunks, `.raw` | each object | data mod |
| Shadows | the ground blob `human_shadow.raw`; dust puffs `Data\blobs(a).raw`; the meshes' shadows from their own skins' alpha | `.raw`, L3D | every land | data mod |
| Loading screen, logo, symbols | `Front_end_buttons.raw` with the `j0` font; the logo `Data\lhlogo.raw` or `userlogo.raw` on `D_SKY.l3d`; the symbols `OriginalChooseSymbol(a).raw`, `ChooseSymbol.raw` | `.raw`, L3D | every land | data mod |
| Other effects | night lights `light_hand.raw`, `village_diffuse.raw`; the ghost `cool_effect.raw`; the creature's ice and static `S_IceEnvMap.raw`, `S_Statica.raw` | `.raw` | every land | data mod |

No texture of night stars is loaded: the only stars are the in-loop logo's (`gatheringtext.raw`). The gesture paths
(`Data\Symbols\PathSymbol*.cam`) are paths, not textures.

A mod's own meshes and plants bring their own PNGs (`FromModRgbaTag`, [the SDK's meshes](api.md)); those add textures,
they replace none.

### The meshes' textures through the retexture role (2026-12-15)

With the retexture role's mod on and its "The meshes' textures" switch (`meshes`) on, as the game
starts, the pack's textures (`AllMeshes.g3d`) are decoded to 8-bit RGBA (`mesh_textures::RgbaOfDds`, bimg's decoder)
and those missing in the mod's `assets/textures/meshes/` are written there as `Texture_<id>.png`, with a catalog keyed by the SHA-1 of the decoded
texels. A file that differs from the export (by the catalog's size and time, then by its decoded texels' key) is drawn
in its texture's place, scaled down by halves to the "Largest texture size", with its mips and repeated as the pack's
textures are (`Texture2DLoader::FromRetextureTag`). The names are the ones a texture pack for the game already uses
(the user's `HD_Textures.zip`: `Texture_<id>.png`, 1024 by 1024), so such a pack's files dropped into the folder take
effect at the next start. A replacement with no alpha of its own over a texture with holes (leaves, fences) takes the
original's alpha by the nearest texel (`KeepOriginalAlpha`). The hand's pick of a tree keeps the original's alpha mask:
a mod changes only the look. Without the mod, with its switch off, or with no file changed, the pack's textures load as
always.

## Pending

- The loose `.raw` and L3D skins, each exported once into the retexture role's mod and used only once changed, as the lands'
  and the meshes' are.
