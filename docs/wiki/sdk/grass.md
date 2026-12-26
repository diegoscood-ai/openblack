# Grass: the mods' tufts round the camera

**Status: rendering only (user, 2026-12-23).** A grass mod declares one row of the data stage's `grass` table
(temporary: a data row until the SDK's define), and the game draws its tufts over all the land round the camera. It is not a placement yet: there is no habitat, no edges, no
ground types and no footprints. Those come with placement (coordination/sdk_veg_step5_draw_design.md). The original has
no grass ([the API](api.md#b-vegetation-and-grass)). With no grass row, or with no mods, nothing of it runs and the game
is identical.

## Summary

- **Declared** in the mod's `data.lua`, one field at a time, as any data row:
  ```lua
  local meadow = data.grass.meadow
  meadow.pictures = "a.png,b.png,c.png" -- files of the mod's assets/, up to 3
  meadow.height_min = 45                -- centimetres, 5 to 500
  meadow.height_max = 85
  meadow.density = 200                  -- tufts per 100 square metres, 1 to 6400
  ```
  A row takes any name (lower case letters, digits and _). Only the first row is drawn for now; a second, an unknown
  field or a value out of its range is said in the log, one line each, and left out (`mod_grass::RowOf`). The grass's
  rows are the grass pass's alone: they are never applied to the game's tables and make no data claims.
- **Drawn** by the Serapeum Library's `vs_grass.sc` and `fs_grass.sc` (the program "Grass"), one instanced draw for each
  run of the field's blocks the view may see (`Renderer::DrawModGrass`, `src/Graphics/RendererGrass.cpp`), in normal and debug mode. The debug Mods menu's
  "Mods' Grass" switches it off (debug control, on by default).

## Settings

The grass mod's own settings page holds four sliders ("Patches" is described with the field, [The field](#the-field)), each player's own, only the look, taken at the next turn after
the pause menu closes (never mid-drag). The row in `data.lua` states the grass's look (the example meadow: tufts of 90
to 170 cm, 1000 a hundred square metres, the look the user played and chose on 2026-12-25); the sliders only scale it.
- "Density" (`density`, 0 to 100 in steps of 5, 50 by default): half of it is the row's own density, 100 twice it, 0
  no grass (`mod_grass::Grass::densityScale`, `DensityScaleOf`, clamped; logged: `its density at N% of the row's`).
- "Draw distance" (`draw_distance`, 80 to 410 m in steps of 10, 250 by default): how far from the camera, along the
  ground, the tufts are drawn ([Distance](#distance); `mod_grass::Grass::drawDistance`, `DrawDistanceOf`). Its maximum
  is the farthest step at which the field's rows at the most density stay under 256 MB: they grow with density times
  the distance squared (a row is 16 bytes: 248 MB and 16.2 million rows at density 100 and 410 m, made again in about
  0.35 s when a setting changes; 124 MB at the default density there, 47 MB at the defaults).
- "Size" (`size`, 25 to 200% in steps of 5, 100 by default): multiplies the row's heights (`mod_grass::Grass::sizeScale`,
  `SizeScaleOf`); it costs next to nothing, since the grass's GPU time is its vertices' and a tuft's size changes
  neither their count nor their work.

The grass's GPU time, measured on Land 1's meadow (mid camera, 1024 x 768, the field culled to the view, 2026-12-25):
about 2.4 ms at the defaults (density 50, 250 m); 0.2 ms at density 10 and 160 m (the earlier defaults' look: the row
before 2026-12-25 was a fifth as dense and half as tall); 5.4 at density 50 and 410 m; 9.7 at density 100 and 410 m
(each the frame's GPU time less the same view's with no grass, 0.3 ms).
Before 2026-12-25 the row stated a fifth of this density and half these heights, and the sliders went to 1000%, 400%
and 290 m of it. Past 410 m, or for less memory, the fix is per-tile buffers of the kept tufts rather than one buffer of
every square.

## The field

- A grid fixed in the world, its side one over the square root of the density, with a tuft in each square. Each tuft's
  place, turn, height, lean, picture and pick are hashed from its square alone (`FieldHash`, no sine), and its foot
  is on the land's altitude (`LandAltitude`). Its height is a triangle between the row's least and most (the mean of
  two even draws, so fewer at the ends), its lean even between 0.15 and 0.45 rad. The CPU twin `grass_field::TuftOf`
  makes the same tufts for the field's statistics (`lndtool grass`, `tools/checks/veg/grass_stats.py`).
- **Patches and tussocks.** The grid is laid at 1.5 times the row's density (`k_FieldPeak`; enough for the densest patch's 1.4 and
  no more, since every square costs the GPU its vertices: 3 before 2026-12-25), and each square's tuft
  is kept by its own draw below the share its patch keeps (`KeptShare`): a value noise fixed in the world of three
  sizes, 1.7, 6.1 and 23.3 m weighed 0.15, 0.45 and 0.4 (the larger sizes lead, so the patches are broad and soft;
  before 2026-12-24 0.45, 0.35 and 0.2, which drew small hard islands), each on a lattice turned its own way so no
  lattice line runs along the land's cells (`PatchAt`), through a contrast even about its middle (one smooth step;
  before, two, which pushed the values to the ends). How strongly is the player's: the grass mod's "Patches" setting (`patches`, 0 to 100%
  in steps of 10, 30 by default, `grass_field::PatchesOf`) sets the clumping, from 0 to 0.5 (the patches hold up to 1 +
  it times the row's density and the gaps 1 - it; the row's density is kept on average), and the tufts' size in the
  gaps, from 1 to 0.5 (a tuft's height is its row's draw times its patch's size, `PatchSize`, from that in the gaps to
  2 minus it in the densest patches by the same contrast), both along one line. 0% is a uniform prairie, every tuft
  kept alike at its full size; 100% is stronger patches than before; the look of 2026-12-24 (a clumping of 0.4, the
  gaps at 0.6) is 80%, and the default of 30% (0.15, 0.85) is smoother than it, since the meadow read in patches with
  pale ground between them (the user's report, 2026-12-25; before 2026-12-24, 0.85 and every size alike). The sizes times a scale hold the field's mean tuft area at the row's: one over the
  square root of the kept-weighed mean of the size squared over a fixed 400 x 400 grid of the patches
  (`PatchSizeScale`), worked out at import and again when the patches setting changes, and logged (`its tufts'
  size by their patch`, `its patches at N%`). A kept tuft is then drawn its own share, up to 0.8 of the way, towards the nearest jittered
  centre of a 2.5 m lattice turned 29 degrees (`ClusterPull`, `k_ClusterCell`, `k_ClusterPull`), so tufts gather in
  tussocks. Engine defaults for now, not fields of the row. `lndtool grass` dumps the field's tufts as the game makes
  them at the default patches, for `tools/checks/veg/grass_stats.py`.
- **Pictures by patch.** The import orders the row's pictures from the sparsest to the fullest by their drawn area
  (the share of their texels drawn times their width over their height, `grass_pictures::FullnessOrder`, logged as
  `its pictures from the sparsest to the fullest`), so "fuller" is measured, not the order the mod lists them. A
  tuft's picture draw is its own even draw shifted by its patch's contrast by up to 0.15 (`PictureDraw`,
  `k_PictureBias` 0.3): the fullest pictures in the patches, the sparsest in the gaps.
- The grid's squares are drawn as a disc about the camera's square, within the draw distance (`grass_field::AcrossFor`,
  `RowsRadiusFor`, `BlockedRowsOf`). It follows the camera a whole square at a time, so no tuft swims or changes as the
  camera moves (`graphics::grass_field`).
- None on the sea or in its shallows: a tuft shrinks away over the last fifth of the land's coast fade (its block
  texture's alpha), and is gone where the water shows at all.

## A tuft

A cross of two upright planes at right angles through its foot (`grass_field::k_Cards`), each leaning 9 to 26 degrees
along its face's normal (`k_LeastLean`, `k_MostLean`, a tuft's own), so a camera from above still sees their faces. Its picture stands on its
texture layer's bottom edge, at its own shape. The pictures are imported once, as the mods' pictures are, into one
texture array with their coverage kept down the mips (`mod_grass::k_ArrayName`). A tuft's picture is sampled at the
mip level its own height on the screen asks (its picture's texels tall over its pixels tall, `vs_grass.sc`), the same
whichever way its card faces: the GPU's own choice follows a foreshortened card's longer derivative and takes a
blurrier level, whose cut-out keeps less of the tuft (the coverage probe, 2026-12-24).

The grass's GPU time is its vertices', not its fragments' (probes of 2026-12-25 on Land 1's meadow: drawing every
vertex and rasterizing nothing, or discarding every fragment at once, cost what the normal draw costs). So a tuft its
patch drops or past its share of the draw distance leaves the vertex shader as soon as that is known, before its
height, light and colour. And the field's rows are a disc: only the squares some point of which lies within the draw
distance, and the most a tuft's tussock draws it, of the camera's square (`grass_field::BlockedRowsOf`, `RowsRadiusFor`).
And only the part of the disc the view may see is drawn: the rows are laid in blocks of 16 x 16 squares, and each frame
a block is drawn only when its padded box is not wholly outside the view (`grass_field::BlockedRowsOf`, `SeenRuns`);
about four fifths of the disc lies outside a 70 degree view. Measured on Land 1's meadow (2026-12-25), the grass's GPU
time at 100% and 160 m: 1.52 ms before these three, 0.33 to 0.47 after; at 500% and 250 m 19.9 before, 3.75 after.

A caveat for measuring the grass by shots: at high density the frames are heavy enough that the sea's wave phase at a
shot's frame differs between launches of the same build (the sea follows the game's visual clock), so a 500% shot over
the sea is compared by the whole frame's states, not one launch against one.

## Its light

As the land under it is lit:
- the land's own light at the tuft's foot, as the land draws it there: the cell's four corners (the land light table at
  each corner's luminosity, and its colour as the specular), read through the cell's own block as the land's vertices
  are, and interpolated over the land's triangle under the foot (the diagonal the cell's split bit chooses), as the
  GPU interpolates the land's vertex light. It is this frame's cells, so the light and shadow stamps (the night lights
  and the hand's glow, fires, lightning, the clouds' shadows) light the tufts as they light the land;
- no model light;
- the distance haze once at the foot;
- then its colour: the ground's colour under the foot (the land's block texture there, before its light) at the root,
  fading to the picture's own at the tip, both lit as above (the user's choice, 2026-12-25, of three ways shot: half
  the ground's colour at the root, or the ground's hue under the picture's luma). The tufts carried the
  trees' brightness tint before and stood about half as bright as the ground under them, so a meadow near the camera
  read as dark specks (shots of 2026-12-24, `coordination/sdk_ui_1222/grass_ab/colour_abc_low_crop.png`: 0, 1 and 2
  stood at 0.64, 0.49 and 0.58 of the ground's luma by day). Near the camera the land also draws its small bump's
  detail over its block colour, brighter than it, which a tuft does not see, so none of the three reaches the
  ground's brightness there.

Every mod shader reads the land's light this one way (the user's rule, 2026-12-24): a thing standing on the land through
the Serapeum Library's `land_light_at.sh` (`LandLightAt`, the tufts' light above), a thing drawn as part of the land
through the land pass's own interpolated light; never a sampling of its own.

Shown on 2026-12-25 with the testbed scene `particles.light_maps` at night, its landscape vortex's steady pool of
coloured light on the ground (`coordination/sdk_ui_1222/grass_ab/coloured_light_vortex_sheet.png` and
`coloured_light_vortex_crop.png`): the tufts' mean chroma follows the pool's as the ground's does (r g b 0.273 0.459
0.269 in its green part and 0.278 0.377 0.345 in its purple part, against 0.311 0.421 0.269 outside it). The burning
tree of `animals.fire_flight` shows no light on the land at all, tufts or ground: that fire puts no stamp on the land,
so it is no test of this.

They were lit as the game's trees are (the land light by the trees' mode, one value a cell), so where the light
changes, a hill's shadow's edge or a light stamp, the tufts showed the cell grid in steps and did not follow the
ground's colour under them (a user's report from play, 2026-12-24).

The texel is drawn as fs_object.sc draws a lit model's: its colour times the light, plus the specular.

## Sway and the hand

The game's wind where the camera is (`weather::PeekWindAt`, eased) sways the tufts' tops. The Serapeum Library's
"Nature: wind" setting scales it; the debug Weather window (Debug, Windows, Weather) sets the wind.

The hand's trail bends the tufts near it, scaled by "Nature: hand bend" (`graphics::nature_sway`,
`src/Graphics/NatureSway.h`, and its shader twin `nature_sway.sh`). The library's two nature settings are its only
ones; each player's own, they change only the drawing.

## Distance

The tufts are drawn up to the player's draw distance, measured from the camera along the ground, and no further: all
of them up to its last fifth, then fewer and fewer, none past it. Each tuft goes by its own pick and grows in over the
share above it, so the edge is a thinning band, not a line. Past it the land is the game's own, as the game's own far
drawing thins its villagers, animals and plants (the user's direction, 2026-12-24: far away they are simply removed);
a camera high above sees the original ground. One curve and no rule of pixels: at the default 160 m a mean tuft is
still 4 to 5 pixels tall where it ends on a 768-line screen, so a pixel rule would not bite before the band. Before
2026-12-24 the tufts followed the one distance rule of the land's detail line and thinned from 10 to 5 pixels tall
(a 0.65 m tuft gone by about 95 m), and a tint past them repainted the land towards the tufts' colour by the cover
they no longer gave (a random-cover model with a Monte Carlo of the real tufts' cover measured at import). It was
retired on 2026-12-24: it read as a flat green wash over the ground's own variety at high density, and the A/B shots
of that day (`coordination/sdk_ui_1222/grass_ab/`, three cameras, day and night, 100% and 300%) showed no ring at the
draw distance's band without it (the land's luma steps at most 1.1% across it) and the far ground's own texture kept.

## Pending

- **The draw distance's maximum** (by the rows' memory at the most density): per-tile buffers of the kept tufts would lift
  it ([Settings](#settings)).

