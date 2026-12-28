# Haze and mist

## Summary

The original's distance haze is done in software, per land vertex and once per model at its origin, with a near, a
far, a colour and a strength computed every frame from the light table's base (storms pull it in to 15 / 350,
lightning whitens it); it is on from detail level 3 (the "Fog" key) and not applied to the sea, the sky, the hand
or the particles drawn with a set colour (the particles drawn with the land's colour take it). Models take their light from the land under them in one of four ways, and light and shadow stamps
(clouds, storms, light maps, the flash) are written straight into the land's cells. Map mists (`CREATE_MIST`) are
domes of `mist.l3d` turned to face the camera, queued with the transparent objects.

openblack has one haze API (`graphics::haze`, `haze.sh`) and one land light API (`land_light`) with the original's
rounding, and draws the mists in the shared transparent queue.

## The original

### Map mist (CREATE_MIST)

- `CREATE_MIST` "AFNFF" (0x7155C9) → `Mist::Create` 0x6063D0(pos with relY = F1, size F3, colour N2, k F4) →
  `CallVirtualFunctionsForCreation` 0x606420: `LH3DObject::Create(7)` (LH3DMist) at `GetAltitude(x, z) + F1`,
  +0x88 = F3, +0x90 = N2 >> 24 (alpha), flag +0x80 bit 1; only if F4 ≠ 1, +0x8C = F4 and bit 2. The constructor of
  LH3DMist 0x7F9560 sets +0x88 = 1, +0x8C = 3, +0x90 = 0x80 and the counter +0x84 = Random(0, 16) & 15.
- `Mist::SetFade` 0x606800(initial size, final size, initial alpha, final alpha, seconds): steps +0x40 = seconds ×
  10.0 (0x8AB414); the fade bit +0x4C bit 0 set; the size +0x2C and the LH3DMist's +0x88 = the initial size; the
  steps taken +0x44 = 0; the size step +0x38 = (final − initial size) / steps; the LH3DMist's alpha +0x90 =
  `__ftol`(initial alpha), the float alpha +0x48 = the initial alpha and its step +0x3C = (final − initial alpha) /
  steps. `Mist::Process` 0x606880, each game turn from `GlobalGameLists::Process` (after the walks along paths):
  with the fade bit, n = taken + 1; n > steps (`fcom`, `test ah, 0x41`) clears the bit and stops, else taken = n,
  size += its step (+0x2C and +0x88), alpha += its step, below 0 is 0, above 255 is 255, and +0x90 = `__ftol`(alpha).
  The mist stays when the fade ends. `Get2DRadius` 0x606660 = scale × the largest x/z half-extent of the mesh.
- `CREATE_MIST` 263 of CHL (`GScript::CreateMist` 0x6F1DA0) pops the height ratio, the transparency, blue, green,
  red, the scale and the point (z, y, x); the point goes to MapCoords (0x603160) and fn_00606380 packs the colour as
  `__ftol`(transparency × 255) << 24 | `__ftol`(red) << 16 | `__ftol`(green) << 8 | `__ftol`(blue), each byte masked
  to 0xFF, for `Mist::Create`(coords, scale, colour, 1 / height ratio). The mist is added with
  `AddScriptGameThing(mist, 1)` and named after the script (`SetScriptNameOfCreate`); a mist not made is "Thing not
  created" (0xC0CBF4) and 0.
- `SET_MIST_FADE` 264 (`GScript::SetMistFade` 0x6FD940) pops the seconds, the end transparency, the start
  transparency, the end scale, the start scale and the mist; none is the warning "Thing deleted" (0xC0DA08), a thing
  that is not a mist (`IsMist`, vt +0x1F8) "Must be mist object!" (0xC0D9F0); else `SetFade`(start scale, end scale,
  start transparency, end transparency, seconds). Its transparencies are 0..255 as they are, where CREATE_MIST's is
  0..1.
- `GET_OBJECT_FADE` 265 (`GScript::GetMistFade` 0x6FDA30) pops the mist and pushes its fade's progress,
  `fn_00606870`: the steps taken +0x44 over the steps +0x40 (`fld`, `fdiv`), both floats of the Mist (`SetFade`
  0x606800 sets +0x40 = seconds × 10 and +0x44 = 0; `Process` 0x606880 adds 1 to +0x44 each turn while it is below
  +0x40 and then only clears the fading bit of +0x4C, so the two stay as they ended). None: the warning "Thing deleted",
  a thing that is not a mist: the error "Must be mist object!", and both push 1.0. A mist never faded: its
  constructor 0x606270 does not write +0x40 or +0x44, but `Base::operator new` 0x4366F0 → fn_00436870 fills the new
  block with zeros (`rep stosd` 0x4368C4), so it is 0 / 0 on the x87: the default not-a-number, bits 0xFFC00000. No
  shipped script calls it.
- One call of each in challenge.chl, Land 2's twinkle tune (`TwinkleSequence`, `SingingStonesSongs.txt`): a white
  mist of scale 0.8, transparency 0.1 (alpha 25) and height ratio 0.6 (k = 1 / 0.6), then a fade from scale 1 and
  alpha 50 to scale 2 and alpha 0 over 10 s.
- Land1 has 17 (swamp, the piper's cave...).
- **Saved with the game.** `Mist::Save` 0x606920 / `Mist::Load` 0x606A10 write and read its position thing's part and
  then +0x2C, +0x30 and +0x34; a saved game makes it again as its own type (`GAME_THING_TYPE_MIST`, the type switch of
  `GameOSFile`, bw1-decomp `GameOSFile.cpp`). openblack's load of a saved game makes each mist again through the mist
  archetype with its saved place, altitude, size, colour and edge-on shrink (`ecs::saved_world_load::MakeMistEntity`;
  test `SavedWorldLoad.TheFrozenLandOneAutosavesRiversAndMistsAreTheirScripts`), and its save writes each from its
  entity, a loaded one as its record (`src/ECS/SavedWorld/WriteRiversAndMists.cpp`; tests `RiverAndMistWriteTest.*`;
  [saved games](../engine/saved-games.md#openblack)).
- **Not a thing creatures see.** The constructor 0x606270 only links the mist at the head of the game's mist list
  (g_game +0x205C24, walked by `GlobalGameLists::Process` for `Mist::Process`); neither it, `Mist::Create` 0x6063D0
  nor `CallVirtualFunctionsForCreation` 0x606420 links it into a map cell. A creature looks only at what is linked into
  the map cells about it (`Creature::Look`, [mind.md](../creature/mind.md)), so it never comes across a mist. The mist's
  belief kind (`GetCreatureBeliefType` 0x55EBA0, vt +0x10C, 18, shared with the spell seeds) is read only for a thing
  already in a creature's beliefs, which for a mist means one a script hands it.

#### Drawing

- Same mesh `mist.l3d` (dome of radius 20, base at the origin), smoke material 0xEA1ABC (`fn_0080BBD0`, mode 6:
  SRCALPHA/INVSRCALPHA blending, colour and alpha = texture × diffuse, no Z write, two-sided) and 8×8 atlas as the
  clouds. Creation (`CallVirtualFunctionsForCreation` 0x606420): +0x80 |= 1 always; if F4 ≠ 1, +0x8C = F4 and
  +0x80 |= 2 ("effect" branch). Colour N2 at +0x4C (ARGB), +0x50 (specular) = 0.
- **Rotation** (key): 0x7FA38F copies into the object's matrix the one at 0xEA1C98, which `UpdateCamera` 0x819A62 builds in two
  steps. First it permutes the columns of the world→camera A = 0xEA1D28: row i = (A[3i], −A[3i+2], A[3i+1]),
  translation 0. And **then** (0x819AC5 `mov ecx, 0xEA1C98`, 0x819AF3 `call fn_007FB3F0`; the other copy of
  `UpdateCamera`, 0x81A1AD, does the same at 0x81A265) it **inverts it in place**: `fn_007FB3F0` is the inverse of
  the 4×3 matrix (cofactors / determinant, translation = −t·M⁻¹). Being orthonormal, the inverse is the transpose, so
  the final rows are right, −forward and up. A uses row vectors and the object's matrix is applied the same way
  (x' = m0 x + m3 y + m6 z, `fn_0084BA90`), so row k is the image of local axis k: in glm
  **mat3(right, −forward, up)**, that is, a **billboard**. Local X = screen right, local Y (the axis of
  the dome) towards the camera, local Z = up, so the dome is always seen face-on, like a smoke disc, and
  never edge-on (checked by emulating 0x819690 + the permutation + 0x7FB3F0 with several cameras). Its centre is on the ground, so the Z test cuts off the lower half of the disc (also
  in the original).
- **Effect branch** (bit 2; in Land1 they all have k = 1, in Land4/Land5 k = 3.78 / 2.64): s = size/(1 + (k − 1)
  (1 − |dy|/|d|)); 0x7FA4DC..0x7FA539 scale row 0 (local X) by the size and rows 1 and 2 (Y, Z) by s: **non-uniform
  scale**. Light at (0, 500000, 0), ambient 0xD2 (confirmed: xref immediates), no land light, atlas V + 0.25 (0x7FA44D: rows 2-3).
- **Normal branch** (0x7FA5B0): the 9 cells × size. `fn_00801C90` gives the light (table[lum] bilinear over the 4 cells)
  and leaves at +0x50 the bilinear RGB of those cells (the first dword read as D3DCOLOR: red = blue byte). `fn_007FEB30`
  applies the haze: light × (256 − trunc((256 − k) t)) >> 8 and specular += round(haze colour × t) (confirmed: oracle). Then each
  channel = floor(N2 × light / 255) (confirmed: xref immediates), alpha = alpha of N2, and the model lighting (light at (−500000, 500000, −500000),
  ambient 90). **Without** the + 0.25 of the atlas (0x7FA675: rows 0-1 of `smokea.raw`, peaks 171-197; rows 2-3 reach
  228-248).
- Per-vertex light (`fn_0084BA90`): I = round(255 · n_local · L_local), L_local = normalize(M⁻¹ (Lpos − pos)); with
  non-uniform scale it is not the light of the rotated normal.
- Counter +0x84 += ftol(g_game_time_inc · 0.255), modulo 900 only if it goes past 900; frame (counter/20) & 15. It only
  advances inside Draw, that is, with the mist on screen.
- Order: `LH3DMist::AddDrawing` 0x7FA7F0 discards with `CheckRegionOnScreen` (radius = mesh radius × size ×
  0.55) and sends the mist to the `LH3DZSorter` (key |pos − camera|², callback 0x7FA980), together with the transparent
  models and the sprites.
### Distance haze (original, "Fog" detail, levels 3–6)

- Per-frame parameters in `fn_00869850` (0x869CB8..0x869F78 → `fn_007FEAA0` / `fn_007FEAD0`), from the base of the
  light table (with the cloudy weather cap): `k = min(255, (R + 4G + 3B)/8 + 8)`, colour = (R/3, G/3, B/3); with v' = 0
  by day and by night and 1 at sunset: `near = 1/(0.0025 + 0.0075·v'²)`, `far = 1/(0.00111111 +
  0.000138889·v'²)` (400→900 / 100→800). Storm: colour → (c>>3)+32, k → 48, near/far → 15/350 by w;
  lightning: colour and k → 255. The 15/400/64 of the static initialisers are not used.
- `t = clamp((z − near)/(far − near))`, z = view depth along the camera axis. Diffuse ×
  `(256 − trunc((256 − k)·t))/256`; specular += `round(color·t)` with saturation.
- Land: per vertex (`fn_00874AA0` 0x874C5B, SSE `fn_007A1800`), block classes 0/1/2 (block+0x940); the land's
  specular = RGB of the cell (its first dword as a D3DCOLOR: bytes 0..2 blue, green, red) + haze, added after the small bump.
  Models: once per object at its origin (`fn_007FEB30`), no haze closer than near. It is not applied to the sea, the
  sky (only storm tint), the sun and the moon (alpha ÷ (1 + 8w)), nor to PSys particles drawn with a set colour, shadows or the hand: a PSys mesh drawn with the land's colour takes
  the land light, its tint and then the haze (`CombineColorFromPos` 0x80BEC0: light 0x80BED7, tint 0x80BEEA,
  `GetFogValue` 0x80BEF4), and so does a UseLandscapeColor sprite (`Particle3DSprite::DrawAt`, `GetFogValue` 0x67B073).
- Values (neutral, clear): noon near 400 far 900 k 211 colour (63, 70, 65); sunset 100/800 k 120 (56, 37,
  31); midnight 400/900 k 81 (16, 24, 28).
- The haze globals: the "Fog" key [0xC37204] (written by `fn_008237B0` 0x8239E2 and `fn_00823AD0` 0x823C1F); near
  [0xC37220] (static 15), far [0xC37224] (static 400), range = far − near [0xE9B6DC] (`fn_007FEAA0`
  0x7FEAB0..0x7FEABB); k [0xC37228] in 1/256 (static 256, an int argument of `fn_007FEAD0`, 0x7FEAE0..0x7FEAF5);
  colour [0xC37214] / [0xC37218] / [0xC3721C] as floats (static 64).
- The packed colour [0xE9B6D8] is `__ftol` of each float: b in byte 0, g in byte 1, r in byte 2, alpha 0
  (0x7FEAFA..0x7FEB26).
- The depth z is the z column of `g_world_to_clipping` 0xEA9E40 (+0x08, +0x14, +0x20, translation +0x2C)
  (0x7FEB4A..0x7FEB75, also 0x874C14 and 0x8773BC).
- Objects (`fn_007FEB30`): with Fog off the specular comes back untouched (0x7FEB36..0x7FEB49); strictly closer than
  near nothing changes (0x7FEB7D..0x7FEB94); t uses fdiv (0x7FEBAD..0x7FEBBE); the diffuse is scaled only when f < 256
  (unsigned, 0x7FEBEB); the haze colour gets alpha 0xFF (0x7FEC80..0x7FEC99); a zero specular becomes that colour as
  it is (0x7FEC9B), any other gets it added with saturation, alpha 0xFF either way (0x7FECA2..0x7FED0D).
- Land vertices (`fn_00874AA0`): with no haze the loop at 0x874B5E jumps to 0x875024; class 1 is 0x874C5B..0x874D1E;
  the specular keeps its **own** alpha (0x874D83), or becomes the haze colour with alpha 0 when it was 0 (0x874D9E);
  then the diffuse (0x874DA1..0x874DF0), only when f < 256 (0x874DA7).
- Seen on this PC 2026-12-01 (crashcatch on the frozen exe, bp 0x7FEAD0, land1_meet_guide_start_u1118 from
  1441,400,2081): the Fog key 1, near 400, far 900, k 211, colour (63, 70, 66), the
  noon values above; the detail index [0xC381EC] 4. The start reads it from the registry's BWSetup `detailidx`
  (`start_system` 0x642FCB..0x643004): absent, or 5 and above, gives 4, so the original never starts above 4 from
  the registry; the Fog key is the detail table's (0x9A3854: 0, 0, 0, 1, 1, 1, 1 for indices 0..6, 0x823BEC). Its
  shots under dgVoodoo2 (no specular) show the far land without the haze's colour: openblack's far mountains less
  (63, 70, 66) give (71, 71, 34) against the original's (72, 75, 37), the specular's part only, the card's (as
  refs/original/hand_glow_fire_1123/README.md); openblack at detail 4 and at 6 give the same there.
- The haze distances' constants, as floats: [0x9A3B18] 0x3B23D70A = 0.0025, [0x9A3BDC] 0x3BF5C28F = 0.0075, [0x9A3BE0] 0x3A91A2B4 = 1/900, [0x9A3BD8] 0x3911A2B0 = 0.00013888883, [0x9A3BD4] 0x3B3B3EE7 = 1/350.
### Haze and land light: the common API

One haze formula with three implementations (objects `fn_007FEB30`, x87 land `fn_00874AA0`,
SSE land `fn_007A1800`) and four ways of taking the land light under an object, which are not merged:

| Routine | What it does | Users |
|---|---|---|
| `fn_00801C90` (SSE `fn_007A3EC0`) | **integer** bilinear over 4 cells: weights `ftol(frac·256)` [0x8D45CC], first in z (+0x08) and then in x (+0x88), `a + ((b − a)·w >> 8)` per byte; outside the map table[255] and specular 0xFF000000 (0x8020F8) | almost all the models (48 calls) |
| `fn_00802120` (SSE `fn_007A4170`) | the same, with weights `CellX >> 8` and `CellZ >> 8` (0x802206, 0x802237): **almost no interpolation** | `Tree::Draw` 0x74AB1B (and the haze at 0x74AB60), `Tree::DrawOutOfMap` 0x74B2AF, `Scaffold::Draw` 0x6EA6CA, `Scaffold::DrawInHand` 0x5185E4, `Workshop::DrawScaffold` 0x51CB14 |
| `GetAltitudeAndSetColorSpecular` 0x803340 | the cell alone (0x8033FA..0x803413), no haze | `WorshipSite::Draw` 0x519460 (except if it is burning: with `Object +0x44`, the FireEffect, it goes through `fn_00518050` → `fn_0080BEC0`, bilinear and haze; 0x5193FF..0x51940A), `SpellIcon::Draw` 0x5196CC, `Totem::Draw` 0x51ACD1 |
| `fn_00801C90` without `fn_007FEB30` | the bilinear, no haze | `MultiMapFixed::DrawBuilding` 0x517F90 (0x517FB2; with fire only the tint `fn_0080BF10` 0x517FD4): the half-built building. It is called by `MultiMapFixed::Draw` 0x5180A6 if `IsDrawBuilding` (vt +0x8A4: the building plot +0x74, 0x52F0C0; for a Feature, 0x527790: the unfinished ArkDryDock), `Abode::Draw` 0x516129 (with DestructionMesh +0x90: the repaired part) and, with `IsBuilt` (vt +0x890) = 0, `WorshipSite::Draw` 0x5193E9, `SpellIcon::Draw` 0x519668 and `Totem::Draw` 0x51ABC3. `PetitNavire::PreDraw` 0x5DFF20 (hull +0x28, 0x5E018D and 0x5E03DF) and `PostDraw` 0x5E03F0 (sailors 0x5E073B; the deck copies the hull's +0x4C, 0x5E099C..0x5E09A2) never call `fn_007FEB30`. `Scaffold::Draw` 0x6EA5C0: the scaffold through `MobileObject::Draw` (with haze) and the ghost building +0x74 with `fn_00802120` (0x6EA6CA), no haze |
| [0xEDDD08] = table[255] | fixed light | `Dove::Draw` 0x41F75B, `CitadelHeart` 0x466958, clouds `fn_005E1DE0`, sea `fn_00879930` (confirmed: xref constants) |

Haze class of each block (`fn_00877210` 0x87743D..0x87749B): the depth of the 8 corners of its box
(0x877232..0x877370, one per case of the jump table 0x877D04: centre +0x90C / +0x910 + 80 [0x8D060C] ± 80; in y,
from 0 to `fild(+0x924)` × 0.67 [0xC3720C], or ± that height with [0xE9CD8C]). 🔍 inferred +0x924 is
`LNDBlock::highestAltitude` and [0xE9CD8C] the LandRef detail key.
Bit 2 if a corner goes past far, bit 1 if it is in (near, far]. Class 0 with Fog off or without bits, 1 if there is any
bit 1, otherwise 2.
- Cell layout: every LandBlock holds 17×17 cells of 8 bytes, index (x & 15)·17 + (z & 15) (0x83AED6..0x83AEEC); the
  first dword is the cell colour read as a D3DCOLOR (bytes 0..2 blue, green, red, named so in `LNDCell`), byte 3 the
  luminosity. The specular store at 0x874B7A (`mov eax,[cell]; or eax,0xFF000000`) and the haze sum at
  0x874D08..0x874D99 (byte 2 + R, byte 1 + G, byte 0 + B) read the bytes in this order, with no swap. bw1-decomp's
  `LandCell` and the 2015 `lnd.h` call them r, g, b (byte 0 first), which does not match. The 4 corners are at +4, +0xC, +0x8C, +0x94 (`fn_0083AE80` 0x83AEF7..0x83AF17).
- Cells are global, 0..511 along x and z (world / 10); `g_index_block` 0xE9C964 is 32×32 blocks of 16 cells, index (cx
  >> 4)·32 + (cz >> 4) (0x874650..0x87466F).
- `fn_00801C90`: cell = `__ftol(x·0.1)`, `__ftol(z·0.1)` (0x801CB8..0x801CDC, clipped to 0..0x1FF), weight ftol((f −
  ftol(f))·256) (0x801DCB..0x801E06); the byte lerp a + ((b − a)·w >> 8) with the masks is a + floor((b − a)·w/256),
  alpha 0 (0x801E0B..0x8020F0); off the map 0x8020F8..0x802113.
- `fn_00802120` reads CellX = word [mc + 2] and CellZ = word [mc + 6]; SSE weights 0x7A42AC / 0x7A42BC; off the map
  0x802525.
- `GetAltitudeAndSetColorSpecular` 0x803340: off the map or without a block it exits at 0x803365 / 0x8033DA.

**Light and shadow stamps on the land.** There is no separate texture: they are written into the LandBlock's cells.
- `fn_0086CFF0(pos, texels, pitch, centre, alpha, mode, maximum)` → `fn_0086CF50`: up to 200 stamps (0x86CFF5) in the
  list 0xFA2920 (0x34 bytes, count [0xFA51C0]). The alpha × 255 is clipped and goes through `ftol`. With `centre`, the
  position moves back (pitch − 1)·5 [0x8AB6E4] in x and z.
- `fn_005E5830` → `fn_0086D360` (0x5E592F) applies the list with `fn_0086D060`: cell `ftol(x·0.1)`, weight
  `fistp(255 − frac·255)` & 0xFF, clipping to 0x200 cells and only blocks with +0x920 & 4. Modes 1..8 of the table
  0x86D338 only set a bpp (3, 1, 1, 1, 1, 1, 1, 4); only 1 and 2 stamp.
  - Mode 2, shadow (`fn_00878C70`): bilinear of the map (z with wz, then x with wx), `v = 255 − (255 − r)·alpha/255`
    (0x80808081), **floor 0x30** (0x878DAD) and brightness = **min**(brightness, v) (0x878DBD..0x878DC6).
  - Mode 1, light (`fn_00878780`): per channel, `v = r·alpha/255` added to the cell's colour capped at 0xFF (0x878B09),
    or the maximum if the last argument is not 0 (0x87890D). The map's R goes to the D3DCOLOR's red.
- `ClearLight` 0x5E57B0 → `fn_0086D460`: `fn_00878700` leaves colour 0 and brightness = byte +5 (which in the .lnd files
  has the same value as +3: checked in Land1, Land2 and Norse) and empties the list (0x86D487).
- Callers:
  - PSysLightMaps `fn_006CA280`: + (10, 0, 10) [0x8AB414], centred, mode 1 with bpp 3 and 2 with bpp 1. It is fed by
    `ParticleLightMap::DrawAt` 0x67B220, the shadow of the PSys clouds (0x67A7BE, `GetBitmap` 0x6AA540) and
    `FireGraphic` (0x731633).
  - The map's clouds, `fn_005E25C0` 0x5E2800: sclouds.raw of 40, not centred, mode 2. It covers pitch − 1 = 39
    cells. The map's rows go along x (`fn_0086D060` 0x86D1EC advances `ix·pitch·bpp`) and the bytes along z
    (`fn_00878C70` 0x878DD1): the shadow ends up **transposed** with respect to openblack's earlier one, which read
    `image[z·40 + x]` and covered 41 cells.
  - The storm's shadow, `GWeather::DrawClouds` 0x8400C6: sstorm.raw of 40, centred, mode 2, s = (blackness +
    0.7)·fade.
  - The flash, `fn_00837200` 0x837278: the radial map 0xED92F0 of 64, mode 1.
  - `DanceLight` 0x50F919: not ported.
- `fn_0086D060`'s weight below 0: fistp((i − f)·255) and the cell one less (0x86D110..0x86D135); above 0
  0x86D0E7..0x86D106; & 0xFF at 0x86D19A..0x86D1A7; clipping 0x86D1B5..0x86D241; only modes 1 and 2 stamp (0x86D2E8).
- Light stamp (`fn_00878780`): texel byte c goes into colour byte 2 − c (texel R → D3DCOLOR red), capped at 0xFF
  (0x878B09..0x878B19).
- `ClearLight` goes `fn_0086D460` → `fn_0086D390` → `fn_00878700`.
- The "drawn this frame" bit 4 of block +0x920 is set by `fn_00877210` (0x8774E8).
- The map clouds' stamp: only clouds with an alpha (0x5E27CB), at the cloud's world x, z with y 0
  (0x5E2769..0x5E27B5), `fn_0086CFF0(pos, [0xD1A25C], 40, 0, alpha·(1/255) [0x900058], 2, 0)` (0x5E27DE..0x5E2800,
  `push 0x28` 0x5E27FE). [0xD1A25C] holds `sclouds.raw`; the detail key is "CloudShadows".
- The routines' full names: `LH3DIsland::GetAltitudeAndSetColorSpecular` 0x803340, and the block index `LH3DIsland::g_index_block` 0xE9C964.

### Map mist

The drawing of the map's mist (`fn_007FA300`, billboards, order, fade and the other mists of `mists::Submit`)
is in [drawing](#drawing), together with its creation (CREATE_MIST).

## openblack

Status: **done** for the distance haze, the land light and its stamps, and the map mists; the differences still open
are in [Pending](#pending).

### The haze and land light in openblack

- A single API, `graphics::haze` (`src/Graphics/Haze.{h,cpp}`) and `assets/shaders/haze.sh` (see the
  next section). Faithful in the rounding: `f = 256 − ftol((256 − k)·t)` (0x7FEBC3), diffuse `(c·f) >> 8` per byte
  with the alpha kept (0x7FEBED), colour with `fistp` (round-to-even, 0x7FEC4A), class 2 with the truncated colour
  [0xE9B6D8] (0x874C48, packed at 0x7FEB26) and saturated add.
- `graphics::haze`: `Params` (the 7 globals), `Frame()` (the Fog key in a single place), `ApplyObject` =
  0x7FEB30, `BlockClass` = 0x877210, `ApplyVertex` = 0x874AA0 and `Uniforms`. `haze.sh`: `HazeT`,
  `HazeFactor`, `ApplyHazeDiffuse`, `HazeColour` (round-to-even), `HazeColourFull` and `HazeAddSaturated`.
- `land_light` (`src/3D/LandLight.{h,cpp}`, `assets/shaders/land_light.sh`): the frame's cells (`BeginFrame`,
  `ApplyStamps`), `At` / `AtCellShift` / `AtCell` / `FullLight`, `AddStamp` / `ApplyStamp` and `LoadBitmapFile` (it
  reads the file and passes it to `psys::LoadStackedBitmap`, the original's bitmap load at 0x57CA90,
  with the frame layout of 0x57CB40; `psys::StackedBitmap::Frame` gives one frame, 0x6CA2E3). `Renderer::UpdateClouds`
  uploads the cells as an RGBA texture (colour and brightness) read by `vs_terrain` and `vs_object`.
- The haze class of each block: `haze::BlockCorners` (the 8 corners) and `haze::BlockClassOf`.
- `vs_object`: each instance carries its own light in the w of its fifth column (`argb_colour::PackInstanceLandLight`,
  4 × `land_light::RowLightCode` = 4 × (1 + no haze + 2 × `land_light::ObjectMode`), above the two flags), so that
  two things drawn with one mesh each take theirs, as the original chooses the light in each object's draw: there is no
  light per mesh. Every entity row and every mesh atom drawn with the land's colour carries its own; a row with none
  takes its draw's, `u_objectLight.w` = `land_light::DrawLightField` (1 = no haze for the whole draw, the hand, + 2 × the
  mode + 8 = no haze for it, the bilinear with the haze for the models' draws); `land_light::ResolveObjectLight` is the
  shader's CPU twin. (2026-12-18) Until then the atoms with no row light took a light per mesh folded from the entity
  rows of their mesh in row order, so an atom whose mesh other things drew another way took theirs. The trees go with `CellShift` and haze; the worship sites (if they are not burning)
  and the icons, with `Cell` and no haze; the Dove class, with `Full` and no haze (the flocks' `SpellDove` and `SpellBat` draw with `Dove::Draw` 0x41F680 too, vt
  +0x610, read 2026-11-16; `Dove::Draw` only writes +0x4C;
  🔍 inferred +0x50 stays at 0). The half-built ArkDryDock (`ecs/FeatureBuild.h`), a worship site not built yet
  (`WorshipSite::IsBuilt` 0x77BDD0: not under construction (+0x58 bit 2) and built to 100 %, `abodes::IsBuilt`), the
  boat's hull (`missionary_boat::GetHull`, was `petit_navire`), the ground marks (`ground_marks::IsMark`: the
  explosion's crater and the uprooted tree's mound, `RootsPile::DrawAll` 0x825350, which calls 0x801C90 and no
  `GetFogValue` before `AddDrawing`) and every SuperVillager, with its HD mesh or its own
  high one (0x825530 0x82555D) go bilinear and without haze (`DrawBuilding` 0x517F90, `PetitNavire` 0x5E03DF).
  Readout: the Land Island window's "Land light by row", with the number of things taking each light on their row.
- The boat's deck and the five sailors pushing the boat down its dry dock take the land light as a set colour, with
  no haze and no specular, as `PetitNavire::PostDraw` 0x5E03F0 does (the sailors' `GetColorAndSpecular` at 0x5E073B
  writes the specular, then the colour, into the same +0x4C, so off the map or in a missing block the specular
  0xFF000000 comes last and they are black): `missionary_boat::PeopleLightOf` / `PeopleColoursAt`, tests
  `MissionaryBoatDeck.TheDeckTakesTheHullsColour` and `MissionaryBoatDeck.TheSailorsAtTheLaunchTakeTheLightOfTheirPlace`
  (2026-10-22; before, the sailors took the villagers' light, its specular and the haze). See
  [the missionaries' boat](sea-life-and-scenery.md#the-missionaries-boat-petitnavire).
- Off the map or with its first cell in a missing block (0x801D17..0x801D43 → 0x8020F8; 0x802120 0x802525), an
  object's bilinear or cell-shifted light is table[255] and specular 0xFF000000, which `land_light::At` gives on the
  CPU. vs_object reads the cells alone, with no map of the blocks, so the row says it: `land_light::FullLightAt` (the
  cell trunc(x 0.1), trunc(z 0.1) of the row's drawn place, against `land_light::BlocksOf` the land's blocks) turns the
  row's mode into `Full` with its haze kept (`land_light::AtItsPlace`). The one-cell light already reads a missing
  block's cell as luminosity 255 and colour 0, the full light. A PSys mesh atom drawn with the land's colour lights
  itself, whatever else draws its mesh: its own 3D object's colour is made in its draw (`Particle3DObj::DrawAt` 0x67A01C
  → `LH3DObject::CombineColorFromPos` 0x80BEC0: `GetColorAndSpecular` 0x80BED7, the bilinear light at its place, the
  colour combined, then `GetFogValue`, the haze, with no flag that skips it; bw1-decomp `PSysDraw.cpp:246`,
  `LH3DObject.cpp:413`). So its row carries the bilinear light with the haze, the full light off the map or with its
  first cell in a missing block (`land_light::AtomRowLight` in `RenderingSystem::WriteAtomRows`; test
  `LandLight.ALandColouredAtomTakesItsOwnLight`; the Land Island window's "Land light by row" counts them, "Particle
  meshes in the full light"). The spell files with `DrawWithLandscapeColor` 1: the tornado's funnel
  (`SF_LightningStormPush`, its own `S_TornadoNonFade.l3d`) and the wood the hand picks up and puts down in bulk
  (`SF_MultiPickUpWood`, `SF_MultiPutDownWood`, `MSH_I_OFFERING_WOOD`). The objects' ghosts, drawn through the same rows with the
  land's colour, take it too (**🔍 inferred**: the ghost's draw 0x5E6390 samples no light of its own, so it keeps
  the light its object's draw took at that place): a ghost keeps the light its object's row was last drawn with
  (`particles::mesh_atoms::Instance::sourceLightCode`, `ecs::object_ghosts::Add`).
- `vs_terrain`: the light and colour of the frame's cell, and the haze according to the block's class (`u_hazeBlock`).
- The shadow of the map's clouds is no longer a separate cap: they are mode 2 stamps (`Clouds::StampShadows`).
- Only the blocks drawn this frame are stamped, as 0x86D060 stamps only a block whose `+0x920 & 4` is set
  (0x86D2DF), the bit the cull sets and clears with bit 0 (0x877210, 0x8774E8 / 0x877CDD) and the land pass does
  not touch: `draw_list::DrawnBlocks` (the cull's `k_InViewSecondBit`, `ObjectDrawListSystemInterface::DrawnBlocks`, by
  block slot) gives `land_light::StampedCellsInto`, the cells `ApplyStamp` may write. The object draw list runs in the
  frame's logic before the renderer's PreDraw applies the stamps, as LH3DIsland::PreDraw runs before 0x5E5830.
  (openblack's cost only, 2026-12-17) a stamp whose clipped cells meet no drawn block that exists (a cloud off the
  screen) writes no cell and changes nothing else, so it is passed over (`land_light::StampMeetsDrawnBlocks`); with
  `OPENBLACK_LAND_LIGHT_VERIFY=1` every stamp is also applied to a copy and the two compared each frame. The
  marks of the cells a stamp may write are kept from frame to frame: only the blocks the last frame marked are
  cleared before this frame's are marked (`land_light::StampedCellsKept`, compared with the marks made afresh
  under the same switch). (openblack's cost only, 2026-12-18) the stamps are applied in bands of the cells' rows, a band a lane (at least 8 rows),
  on the shared worker pool, each band taking every stamp in the frame's order over its own rows, so each cell takes
  its stamps in the order one pass gives them and no two bands write a cell (`land_light::ApplyStampsInBands`, test
  `LandLight.StampsInBandsAreTheOnePass` with 1, 2 and 3 lanes).
  A cell on the edge of two blocks has a copy in each block, as in the original (below); readout: the Land Island
  window's "Blocks stamped this frame", "Edge cells whose drawn and undrawn copies differ" and the hand's cell's
  copies, block by block. Read 2026-11-07 (Ghidra C, unchecked, and bw1-decomp's `GetCell`/`GetColorAndSpecular`):
  - Each block holds its own 17 x 17 cells of 8 bytes (row x of 0x88 bytes, `Cells[x & 15][z & 15]`), so the cells
    x = 16k (and z = 16k) are held twice, in block k - 1 as its index 16 and in block k as its index 0 (four times at a
    corner).
  - The stamps (0x86D060 → 0x878780 mode 1, 0x878C70 mode 2) loop over the blocks the stamp's square
    touches and write only the drawn ones (`+0x920 & 4`), each into its own copy: the block's cells start at
    (`+0x914`, `+0x918`) x 16 and the write is clipped to 0..16 (`0x11`), so a drawn block's copy of an edge cell is
    stamped and an undrawn neighbour's copy is not.
  - The model light (`LH3DIsland::GetColorAndSpecular` 0x801C90, LH3DIsland.cpp:1425) takes `GetCell(trunc(x 0.1),
    trunc(z 0.1))` (0x516AA0: the block `g_index_block[x >> 4][z >> 4]`, its `Cells[x & 15][z & 15]`) and reads the
    other three cells as `cell[1]`, `cell[17]` and `cell[18]` of that same block: every read goes through the block of
    the first cell, its index 16 included. So a model whose first cell is in an undrawn block reads that block's
    copies, unstamped, even where the drawn neighbour's land shows the stamp.
  - The night lights (`DrawLightLikeHand` 0x8229B0) write every copy themselves: the cell's own (+3) and, at z & 15 =
    0, the block z - 1's index 16 (+0xB), at x & 15 = 0 the block x - 1's (+0x8B) and at a corner the diagonal one's
    (+0x93), drawn or not, each by its own test (above 0x2F, or below the new value) against that copy's byte, so the
    copies stay apart where a stamp made them differ. The value comes from the own block's copy: at or under that
    copy's threshold it is that copy's byte (0x822D2F..), which the other copies then take by their own test.
  - openblack (2026-11-07): every drawn block's copy of a cell holds one value and every undrawn block's copy another
    (the stamps write each drawn copy alike, the night lights each copy by the same rule), so `land_light::Cells`
    keeps the two, `cells` and `undrawn`, with the frame's drawn blocks (`drawn`, set by `ApplyStamps`).
    `land_light::CellIn(cells, block, cell)` is the copy a block holds; `At`, `AtCellShift` and `AtCell` read through
    the first cell's block (`BlockOf`), the night lights write both copies (`night_lights::LightCell`, the own block's
    deciding), and the shaders take `land_light::Texels`, each block's 17 x 17 copies side by side (544 x 544, block x,
    z from texel 17 x, 17 z): vs_terrain reads its own block's (`u_hazeBlock.yz`), vs_object through its first cell's
    block (`LandLightFour`, `LandCell` in land_light.sh). Tests `LandLight.AModelReadsTheEdgeCellsThroughItsFirstCellsBlock`,
    `LandLight.ACellOnTheEdgeHasACopyInEachBlockAroundIt`, `LandLight.TheShadersCellsAreEachBlocksOwnCopies`,
    `NightLights.ALightWritesEveryCopyOfACellByItsOwnTest`. openblack's night light keeps its own minimum against the
    loaded luminosity for every copy (above). The last cell of a block at the map's far edge (cell 512) is read through
    its block as the original's model light reads it; the CPU light gave the whole sample the full light there before.
- The night lights (`night_lights`, 0x8229B0) write into the frame's brightness, after the stamps. 0x8229B0
  reads byte +3 of the cell and writes it directly (0x822D9D, 0x822DC3). Before, openblack clipped them with
  `min(loaded brightness, cap)`, so a light did not raise a cell with brightness < 48; now it does.
- `Particles/Creators/LightMap` is no longer a flat sprite: it stamps on the land (`light_map_atoms::SubmitFrame`, once per
  frame: one record per atom, like `DrawAt` 0x67B220). Each atom runs through the map's frames
  (`LightMapCreator::InitAtom` = `CreateParticleLightMap` 0x6A9DEF..0x6A9E16: FrameRate at +0x110, NumFramesInUse at
  +0x114, PlayAnim at +0x118), so the light fades out; stuck on frame 0, the lightning left the ground white. The `UseRandJitter` jitter comes from
  `game_random::LocalFloatRand` (GRand's local seed, the same one `FireGraphic` uses): the 1st draw goes to z, the 2nd
  to y and the 3rd to x (0x67B264..0x67B2A3).
- There is no separate local generator (the former `grand_local`, 3D/LH3DRandom, is removed): `game_random::LocalRand`
  / `LocalFloatRand` (LHRand over GData +0xC, `src/Common/GameRandom.cpp`) are called directly, and
  `game_random::crt::Random` for the CRT's `Random`.

- **The land light at the land's size (2026-12-19).** The cells' block table (`land_light::Cells::blocks`, entry
  x * blocksASide + z), the cells' map clamp (the original's 0..0x1FF becomes the land's cells, so it is 0x1FF on
  its maps), the stamps' clip and the copies' texture (`CopiesSide`: the land's blocks a side x 17, 544 on the
  original's maps) follow the land's own blocks a side (its cells a side / 16), and the shaders read the side from
  `u_landCellsSide` (land_light.sh; unset, the original's 32 and 544). On a bigger map a block past the 32nd keeps its
  light and its stamps where it took the full light. Identical on the original's maps (`test_haze_land_light`).
- **The cells' passes by blocks (2026-12-19).** Each frame's three passes over the cells work on the blocks that
  changed alone: the cells are put back only over the blocks written since the last frame
  (`land_light::RestoreBlocks`, the marks in `land_light::BlockMarks`: each applied stamp's box, `StampBox`, and each
  night light's); the night lights write the luminosity bytes in place (`RenderFrameSystemInterface::WriteLandCells`)
  rather than through a copy of every cell's byte; and the texels are written over the last frame's only for the
  blocks put back, written or whose kind (missing, drawn, not drawn) changed (`land_light::WriteTexelBlocks`), each
  run of changed blocks along x sent as one rectangle (`TexelRuns`). A new layout puts back and writes every cell.
  The same bytes as the whole passes (`test_land_light`, frame after frame against `TexelsOf`); with
  `OPENBLACK_LAND_LIGHT_VERIFY=1` the cells put back and the texels are checked against the whole land's each frame.
- **Totems, workshops and scaffolds.** The totem buildings (a town's and a script's puzzle totem) take the one-cell
  light with no haze, and a burning one a burning object's light (`land_light::ObjectLightOf`). A drawn workshop's
  scaffold taken from its slot is drawn again at the slot in the cell light there, blended by a third of the light's
  alpha pulsing over 2000 game ms, stepped once per drawn workshop per frame in the Z sorter's drain order
  (`AdvancePreviewPulse`, `draw_steps::DrainOrder`), its alpha reference alpha x 250 / 255 - 10
  (`graphics::scaffold_ghosts`, `AddWorkshopPreviews`). A site's ghost building takes `land_light::AtCellShift` at the
  scaffold's place, and the held scaffold's ghost the same at the hand's place, with no haze
  ([the phantom in the hand](building-sites.md#the-phantom-in-the-hand)). A damaged building's repaired part is drawn
  with no haze, apart from its broken pieces, which carry it (`landLightNoHaze`).

### The mists in openblack

- The map mists: `MistArchetype`, `components::Mist`, `Renderer::CollectMists` / `DrawMist`.
- The scripts' mists: `CreateMist` (`src/CHLApi.cpp`) makes one through `MistArchetype` (the point through
  `map_coords::FromWorld`, its height above the land kept as the altitude); `SetMistFade` and `ecs::mist_fade`
  (`src/ECS/MistFades.h`, the `components::MistFade` of a fading mist, stepped by `ProcessTurn` in the turn's global
  lists after the walks along paths; a fade that is over stays on its mist, every step taken, as the original keeps
  its fields). GET_OBJECT_FADE answers `mist_fade::Progress` (the not-a-number for a mist never faded). The Weather
  debug window lists the mists with what GET_OBJECT_FADE reads and a fade-out trigger. The LH3DMist's alpha +0x90 is the top byte of `Mist::colour` (what the draw
  reads as the alpha). Tested by `test_mists` (`MistFade...`) and `test_script_mist_natives` (`ScriptMist...`).
- `Renderer::CollectMists` / `DrawMist` (RendererMists.cpp) enter the back-to-front list of the
  main pass (`DrawPass`, `ZObject::mist` of the `graphics::zsort` queue); without entities the mists go into the
  same queue as the clouds (there is no `DrawMists` any more). `vs_cloud`
  receives `u_cloudLight` (L_local) and `fs_cloud` adds `u_cloudSpecular` (0 in the clouds and in the effect branch).
  The counter takes the frame's whole game milliseconds and the whole part of its step only, the fraction dropped
  every frame as the original (0x7FA5FC..0x7FA608; `frame_anim::MistAdvance`, 2026-10-22: it kept the fraction
  before), so a frame under 4 ms leaves it where it is. The alpha texture `smokea.raw` is cut to 4 bits on load, as in the
  original (ARGB4444, `a.raw` 0x8375C1: 228 → 238/255; see
  [ARGB4444 textures](../rendering/textures.md#argb4444-textures)).
- **Other mists** (API `mists::Submit(const MistDesc&)`, `src/Graphics/Mists.h`): whoever has their own
  LH3DMist objects (the storm puffs of `GWeather::DrawClouds` 0x83FC90) sends them every frame with position,
  size, ARGB colour, effect/normal branch, k and its counter; `CollectMists` clips them with the same sphere and they go into the
  same back-to-front list as the map ones and the blended models (`_frameMists`, `DrawMist(index)`).

### Code map

The source files of this page and the symbols their notes describe:

- `src/3D/LandColourStamps.cpp`: `CellAndWeight`.
- `src/3D/LandLight.h`: `Clouds::GetLandscapeGeneration`, `LerpBytes`.
- `src/3D/LandLightTable.cpp`: `LandLightTable::Load`.
- `src/Graphics/Haze.h`: `BlockCorners`, `DetailLevel::landReflection`, `FromTable`, `LandLightTable::Haze`, `ScaleDiffuse`.
- `src/Graphics/Mists.h`: `InView`.
- `src/Graphics/RendererMists.cpp`: `Camera::Interpolation::Current`, `MistSphereRadius`, `Renderer::DrawEffectMist`.

### Test hooks

- `test_haze_land_light` (haze, land light and stamps); `OPENBLACK_TEST_STORM_CLOUDS`, `OPENBLACK_TEST_SPELL` and
  `OPENBLACK_TEST_WEATHER` show the stamps (storm shadow, lightning light and fireball)
  ([Test hooks](../rendering/frame.md#test-hooks)). The full list:
  [Debug environment variables](../project/debugging.md#debug-environment-variables).

## Pending

### The scripts' mists

- 🔍 A fade's alpha outside 0..255 at its start (`__ftol` of the start transparency into the LH3DMist's +0x90, a
  whole dword) is kept as its low byte in openblack's colour; what the original's draw does with a larger value is
  not read (settled by reading the mist draw's use of +0x90 above 255). The one shipped call starts at 50.

### Haze and land light: still to do

- 🔍 inferred In `FireGraphic`, `Object +0x24 & 2` = map object and +0x98 = the object's position (settled by
  reading the Object layout in bw1-decomp).
- 🔍 inferred In `FireGraphic`, the light map's noise (`graphic::GlowNoise`, the original's 0x590C30, at the turn and
  its fraction) takes the fire's id instead of `this & 0xFFFF` (settled by showing the id's low 16 bits give the same
  noise, or by passing the original's value).
- Fix owed: the reflection under the water (`vs_object` x = 3) goes without haze, but the original stores in
  +0x4C / +0x50 the light already with haze (`MobileObject::Draw` 0x51818E, `PhysicsObject::DrawAll` 0x646FB1), which
  `DrawUnderWater` reuses; settled by keeping the hazed light for the reflection and measuring the water shots.
- The +0x10C branch of `SpellIcon::Draw` (0x519672) is not read (settled by reading it). The `vt+0x890 == 0` branch
  (0x519658 → `DrawBuilding`) is done: a worship site's spell icon draws nothing until its site is built
  (`icon::IsBuilt`, `icon::UpdateBuiltDraw`; [the worship sites' icons](../magic/worship.md#the-worship-sites-icons)).
- `RendererSea.cpp` (the sea's colour, `u_seaColour`, from `land_light::SeaColour` in `src/3D/LandLight.cpp`)
  reads table[255] with `GetColour(255)` and not with `land_light::FullLight` (settled by a test that the two agree,
  or by switching to `FullLight`).
- The "light without haze" of `DrawBuilding` for the building plots (MultiMapFixed +0x74): owed when building on
  plots is ported (openblack does not build on plots).
- `RenderParticleGJMesh` (0x67C184) is not read for its light (settled by reading it against
  `land_light::AtomRowLight`).
