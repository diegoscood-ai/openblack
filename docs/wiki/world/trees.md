# Trees and forests

## Summary

Trees grow, sway, bend round what the hand carries and can be pulled up, thrown, replanted, felled, burned and
sacrificed; forests group them for the town's foresters. This page holds the trees' table and wood, the searches for
trees and forests, their growth, alignment and drawing, the flowers, and the sacrifice; the tug and the pick-up rules
are on [Grab, hold and throw](../hand/grab-hold-and-throw.md#tug), the tree's fire on [Fire](fire.md#fire-trees).

openblack ports the growth, the drawing, the bending and the searches, and the replanting in the original's order;
the sacrifice is in ([Worship](../magic/worship.md)), and a few searches without callers wait (see
[Pending](#pending)). Everything is ✅ faithful (read in
runblack.exe or in info.dat) except what is marked **🔍 inferred**, **⚠️ approximate**, [assumed], *deviation* or
**pending**.

## The original

### Trees

The uprooting and the drop are on [Grab, hold and throw](../hand/grab-hold-and-throw.md#tug); the forests and the
growth are in [Growth](#growth), the drawing in [Drawing](#drawing).

### Flowers

`Flowers::CallVirtualFunctionsForCreation` (0x527A30), after the multi-cell fixed creation (0x52E890), calls four
virtuals on the 3D object:
- +0x1E8 `UpdateMelting` 0x8168F0: it morphs to the land once (`Flowers::Get3DType` 0x527980 = 1, morphable);
- +0x58(0) `SetDynamicLighting` 0x8168C0: unlit;
- +0x78(0) 0x8168A0: it receives no projected shadows (0x527A5D);
- +0x80(0) 0x7F9880: clears bit 0x1000 of obj+4, so it casts no shadow on the texture.

- BigForest::Create -> MultiMapFixed::CallVirtualFunctionsForCreation 0x52E890 (0x439057) -> InsertMapObject vt +0x544 (0x52EA14) = MultiMapFixed 0x52E650: the head of the fixed list of every cell of its descriptor

### Alignment

Uprooting a tree with the hand is an **evil** act (`Tree::InterfaceSetInMagicHand`) and replanting it (`Tree::EndPhysics`)
or the tree that the water plants (`Tree::ApplyWaterSpell`) are **good**: ±`treePullPutAlignmentChange` via
`GAlignment::Update` 0x4145A0. The value (`GAlignment`, GPlayer +0x60), the weight by the current alignment, the rate per
turn, the scripts and what is missing are in
[Influence and alignment](../magic/influence-and-alignment.md)
(`src/ECS/Effects/Alignment.*`, `components::Alignment`).

- DeadTree::DeadTree 0x510880 takes over the tree's 3D object (mesh, matrix, scale: 0x5108B2..0x5108B7) and keeps its tree info at +0x94 (its Object info is the "Dead Tree" static row, see [A dead tree's two info rows](#a-dead-trees-two-info-rows)); SetScale 0x51092D may rebuild the matrix (below). The roots do not break off (only Tree::EndPhysics sets that flag)
- The DeadTree ctor fn_00510880's last call (0x51094A..0x510957): Reaction::CreateReaction(this, 12 REACT_TO_WOOD, GetPlayer (Rock 0x6E77A0: the ctor's player, +0x90), 0): every new DeadTree tells the villagers near it ("wood here", V8_V9_spec §9.2). Only that ctor makes it: a dropped log (fn_00510BB0 -> ctor 0x510A30, 0x510BF4) and the scripts' DeadTrees (CallNearInState 0x6F14E6 / 0x716EE4, the same 0x510A30 path) get none. Its two callers: FelledTree::Create 0x51176F with the **neutral** player (the byte at GGame +0x205A5B is `NeutralPlayerIndex`, 7, bw1-decomp Game.h; the local player's index is +0x205A59; 0x511747..0x511759, ebp; openblack `ecs::FellTree`, `k_FelledTreePlayer`), and Tree::EndPhysics 0x74BBE2 via fn_00510B70 with the thrower's PhysicsObject::GetPlayer (0x74BBDB) when a thrown tree does not replant (openblack `ecs::TreeBecomesDeadTree` from the hand's MakeDeadTree: the hand's player when it threw the tree or what hit it, else none). The reaction is made before the tree is deleted (0x74BC37), on the new object; openblack's dead tree is the same entity, so it is made right after the tree's deletion listeners have run

### Growth

- Only the trees **of a forest** grow: in the original only `Forest::Process` 0x539DA0 walks its trees, so
  the loose trees of the script (all those of Land 1 and Land 2, which have forest −1) never grow. Those of Land 3
  (65), Land 4 (82) and Land 5 (164) do.
- A tree is born "growing" (bit 0 of +0x5E) only if its `maxSize` differs from the size it is created with, and its
  counter (+0x60) starts at a random turn in [0, growTurns) (ctor 0x749E00).
- `Tree::Process` 0x74A290 ticks the 16-bit counter down before it reads it (`dec word [esi+0x60]` at 0x74A296, the
  growth only when it is then 0) and sets it again from the info's growTurns (+0x118, 0x74A2B5), with no floor. A
  counter drawn 0 thus wraps to 65535 and that tree waits 65536 turns for its first growth (about one in ten of the
  growing trees). openblack took 0 as due at once and floored the reset at 1, until `ecs::TickGrowCounter` (test
  `TreeGrowth.TheCounterTicksBeforeItIsRead`).
- Every `growTurns` turns (10 in the 22 types, i.e. 1 s): `amt = growAmt · (1 + 0.01·rainMultiplier·rain) ·
  (1 + 0.5·terrain alignment)`, and `scale = min(scale + amt, maxSize)`. `growAmt` 0.01 (0.02 conifer/pine, 0.005
  oak/olive/palm). On reaching the maximum it stops growing. `SetScale` is virtual and rebuilds the collision: the obstacle
  circle follows the size.
- **Forests** (`Forest`, ctor 0x539BD0; `ECS/Trees.cpp`): a forest is an object with a centre and an id (CREATE_FOREST, or
  `new Forest(pos, 0)` when replanting outside any forest). The id ✅ (ctor 0x539C0A..0x539C28): 0 takes the counter
  [0xBEA238] and the counter goes up by one; a given id raises the counter to id + 1 only when the counter is below it,
  so ids can repeat (CREATE_FOREST(0) then CREATE_FOREST(1) on a fresh land both have id 1, as comp.txt's first two do;
  `Forest::OnClearMap` 0x53B2F0 sets the counter to 1. openblack: `ForestSystem::Create` keeps each forest under its
  own key (`ForestData::id` is the original's id). CREATE_TREE and CREATE_NEW_TREE
  look up the script's id in the forest list from its head, the newest forest (0x7162BE..0x7162DB), and take the
  first with the id (openblack: `ResolveForestId`, the newest by creation); if none, the tree **has no forest**: ids 0-6
  of Land5 and the −1 of Land1/Land2 are left without a forest. Every turn (`Forest::Process` 0x539DA0): an empty forest waits
  2000 turns and is deleted; otherwise, its trees grow and it can plant a new one: `r = 2000 + random(1000)`,
  `f = min(1, 0.05·grown)`, `T` = turns since the last tree that any forest planted (global 0xCD04C8),
  `c` = attempts of the forest (+1 per turn); if `c·f·T/300 > r`, it plants next to one of the `random(n/2+1)` grown trees nearest
  to its centre (`Forest::CreateNewTree` 0x539FD0) and `c` goes back to 0. **Planting next to a tree**
  (fn_0053A010): 32 angles from a random one (2π/32 between them) × 5 radii (random integer 5-9, then `(r+2) % 10`),
  the first free spot; the new tree is of the parent's type, size 0.1, maximum `0.8 + random(0.4)` and random angle.
  "Free" (fn_0074C180) = `(collide & 8) == 0 || IsWater`: no fixed object within a 0.5 m circle, or else a water
  cell. It is read literally, in the original and in openblack (`IsFreeForTree` in `ECS/Trees.cpp`): there is no land
  test, so a new tree can be planted on a water cell (details below). With a forest of 20 grown trees
  roughly one new tree appears in the world every minute and a half (checked in Land3: forest 19 planted one).
- The rain (`GClimate::GetMaxRainingOrSnowing`) and `MapCoords::GetAlignment` are both read at the tree's `MapCoords::GetLHPoint` 0x605C40, which is the land altitude plus the MapCoords' own y (0x74A2E5..0x74A31A).
- Planting next to a tree (fn_0053A010): GameFloatRand(2π) is drawn once (0x53A043); GameRand(5) + 5 at the start of each ring (0x53A065..0x53A073). The point is origin + GetPosFromAngle(a, float(r)) via `MapCoords::operator+` 0x605520 (0x53A086..0x53A0A6), tested by fn_0074C180 at 0x53A0B0. Between rings the angle grows by the float [0x8AB504] = 0x3E490FDB (π/16, `fadd` then `fstp` to the float at 0x53A0F7..0x53A0FD); openblack added 0.19635 (0x3E490FF9, 30 ulps more) until `ecs::k_TreeRingStep` (test `TreeRings.TheRingsAreASixteenthOfAHalfTurnApart`).
- `Tree::Create`'s arguments are drawn right to left: size 0.1, then yAngle GameFloatRand(2π) (0x53A14E), then maxSize GameFloatRand(0.4) + 0.8 (0x53A168..0x53A16D).
- fn_0074C180 (its only caller is fn_0053A010, at 0x53A0B0): free when a 0.5 m circle at the point touches no collide data of the cell's fixed list (`MapCoords::CollideCollideWithFixe` 0x604FE0 at 0x74C187, `test al, 8` 0x74C18C). Otherwise it returns `MapCoords::IsWater` (0x74C192, returned at 0x74C199).
- Read literally, fn_0074C180 makes a water cell always free, and neither it nor fn_0053A010 (0x53A010..0x53A18F) tests land before `Tree::Create` 0x749EE0. Off the map CollideWithFixed is 0xFFFFFFFF (bit 8 set) and IsWater is 1.
- `Forest::Process`: r = GameFloatRand(1000) + 2000 is at 0x539F04..0x539F0C. The test is `c·((T·(1/300))·f) > r` in that order (0x539F1A..0x539F87): f = min(n·0.05, 1), T the turns as an integer times the stored float 1/300 (0x8C7B0C = 0x3B5A740E, oracle), then times f, then times the attempts c (+0x36, a 16-bit count); openblack `ecs::ForestPlantsATree`, which divided the product by 300 until it took this order. `CreateNewTree` draws GameRand(n / 2 + 1) at 0x539FE4, with n = the grown list's count (+0x4C), so the pick is always < n.
- **Water on a tree** (`Tree::ApplyWaterSpell` 0x74C390, `ecs::ApplyWaterSpell`): one
  that is growing grows `waterMultiplier·growAmt`; with spell subtype 0x17 an adult one too, half via
  `GetDistanceModifier(size, 3)` (= `SigmoidThreshold(0.5, 1 − min(size,3)/3)`, 41-step table at 0xC23284),
  above its maximum. An adult one of a watered forest without 0x17, 40 turns after the last tree in the world, plants
  another next to it (the caller gives the good alignment and statistic 0xE). It sounds 0x78 + tick%9 (`G_TreeGrow`).

- Tree::Create(pos, GTreeInfo 0xDA49D8 = Pine (the GTreeInfo array: base 0xDA3AD8, stride 0x140, filled at 0x749D30; index 12), the BigForest's forest, maxSize 0.75 (0x8AC3F8) + GameFloatRand(0.5), yAngle GameFloatRand(2pi), size 0.05; the ctor keeps arg 4 as +0x64 maxSize, 0x749E4A): maxSize drawn first (0x4392FC, + 0.75 at 0x439309), then yAngle (0x439322)
- 0x539F04..0x539F0C
- CreateNewTree 0x539FD0: GameRand(n / 2 + 1) (0x539FE4), n = the list's count +0x4C, always < n
- 0x74A2E5..0x74A31A: GClimate::GetMaxRainingOrSnowing and MapCoords::GetAlignment are both asked at the tree's MapCoords::GetLHPoint 0x605C40, which is the land altitude plus the MapCoords' own y: that is what Transform::position already holds for a tree (TreeArchetype is created at GetHeightAt)
- Tree ctor 0x749E00: a tree grows only when maxSize differs from the size it is created at, and its first growth step falls on a random turn of [0, growTurns): GameRand(info +0x118) at 0x749E69 into the word +0x60 (0x749E71), 0 for 0 without a draw. CallVirtualFunctionsForCreation 0x74A0E7: the wind slot from the angle, so that trees facing the same way sway together.
- Tree::Create 0x749EE0 -> CallVirtualFunctionsForCreation vt +0x658 (0x749F49) -> InsertMapObject vt +0x544: SingleMapFixed 0x52E620 -> 0x52F440 -> Fixed::InsertMapObjectToCell 0x52DEA0, the head of its cell's fixed list

### Drawing

- **Unlit**: `Tree::CallVirtualFunctionsForCreation` (0x749F70) calls `SetDynamicLighting(0)` (vt+0x58, 0x749F87..
  0x749F89) on its 3D object, so the object draw takes the unlit path: every vertex gets the tree's colour as
  `Tree::Draw` leaves it, with no per-vertex N·L and no ambient 90 ([Model lighting](../rendering/model-lighting.md#model-lighting),
  "Unlit objects"). BigForest and DeadTree do the same (a dead tree also keeps the tree's 3D object). The colour, per
  byte: `rgb = (((Lcell · f) >> 8) · b) >> 8`, with Lcell the cell's light, f the haze and b the brightness below; the
  specular is the land colour plus the haze, saturated. Before, openblack lit the trees with the model light, darkening the faces turned away from it down to
  90/256 and the others to at most 254/256.
- **Swaying** (the same wind as the ripe fields, table `T0` and `Tree::PreDraw` 0x74A7C0 in
  [Objects](objects.md)): the trees
  (`Tree::Draw` 0x74B016) use the same table with factor 1: x of column 1 = 0, z = scale × T0[i], `i` = bits 2-5 of
  +0x5C; ported in RenderingSystem except with the tree tilted by the hand. The bending next to what passes nearby (bits
  6-9 of +0x5C, table 0xD19A48) is ported for the hand, the physics objects and the player's creature (see "Bending",
  below).
- **Carried by a particle** (a vortex drawing it in, a tornado): `RenderParticleGameObject::DrawAt` 0x67B170 copies the
  atom's 3×4 frame and scale into the 3D object and calls `Tree::DrawOutOfMap` 0x74B270 (vt +0x614), which draws the
  roots, the colour and the fire but never `Tree::Draw`'s sway or bend, so the tree keeps the particle's matrix.
  openblack (2026-11-06): `ecs::TreeDrawnInTheMap` is false for a carried tree as for a held or flying one, and
  RenderingSystem leaves its matrix alone (before, the sway overwrote the up axis of the turning tree, which drew it
  sheared as it fell into the vortex). Test `TreeDraw.ATreeCarriedByAParticleIsDrawnOutOfTheMapWithNoSway`; the debug
  bar's Vortices window counts the carried trees drawn without their sway. Read again 2026-11-13 against the user's play report of 2026-11-06 (item 18, trees deform falling into the vortex; played on the joint439 exe, built before this fix): the vortex's take sets the atom from the thing's world matrix as fn_00674150 does (the scale the length of its second row, the rows divided by it; openblack's unit rows and `ruleScale` from the up row times the thing's scale, the same for a tree's even scale), and the carried thing is drawn with the atom's drawn rows (its turn × its scale, the second row × its stretch: `Effect::DrawAtom::rotation`, `vortex_attract::UpdateCarriedObjects`), as `RenderParticleGameObject::DrawAt` copies them; nothing else differs.
- **Wind slot**: `__ftol(yAngle × 2.54647899 + 0.5) & 15` (`Tree::CallVirtualFunctionsForCreation` 0x74A0E7..0x74A11A,
  the single float 16/2π at [0x99A160], cut towards zero) of the angle the tree keeps, which `Tree::Create` 0x749EE0
  brings within a turn of zero on its own side: `y − (int)(y × 0.159154937) × 6.28318548` (0x749F01, 0x749F26). It is
  set when the tree is made and again at a load's resolve, so trees with the same orientation sway together
  (`components::Tree::windSlot`). openblack (2026-10-26): the same (`ecs::tree_angles::StoredYAngle`, `WindSlotOf`,
  tests `TreeAngles.*`); before, it rounded down (`floor`) the angle as given, with 16/2π worked out, so a tree turned
  more than about a 32nd of a turn the negative way, or one at a slot's edge, swayed in another slot, and a tree made
  with an angle of more than a turn kept that angle.
- **Sway, where it is worked out** (openblack, 2026-12-16): an upright opaque tree drawn in the map is leant in the
  object shader, not on the CPU. Its row keeps its up axis unswayed, (0, scale y, 0), and names its slot in the third
  column's w (the slot + 1); `vs_object.sc` sets x to 0 and z to scale y × the slot's lean (`u_treeLean`, the leans the
  walk took as it wrote the rows, `RenderContext::treeLeans`), the same single multiply the CPU made. A fading, queued,
  bent, held, predicted or computer-held tree, and a field, keep the CPU's lean, and the CPU readers of a swaying row's
  axes (the shadow casters, the culls of queued and fading rows) take them through `tree_sway::RowMatrix`. Measured
  bit-identical (joint1002: 0 differing pixels in the vis shots and the hands; Kapa2's 8420 trees all swayed on the
  GPU), so it is no chosen difference; Kapa2's frame 16.21 → 15.40 ms without mods. `src/Graphics/TreeSway.h`, test
  `TreeSway.*`; the frame stats' "trees swayed" line counts the GPU's and the CPU's.
- **Brightness by camera** (`Tree::PreDraw` 0x74A883 → global 0xC22FA0, read only by tree code):
  `d = normalize(camera focus − light position)`, `v = normalize_xz(view direction)`,
  `b = dot < 0 ? 200 : 200 + 55·dot`, and `Tree::Draw` 0x74B077 multiplies each RGB channel of the tree's colour by `b/256`
  (0.781 … 0.996). The light is the only one LH3D keeps, [0xEA9E90], the same one for all models
  ([Model light](../rendering/model-lighting.md#model-lighting), `src/Graphics/ModelLight.h`): by day the default sun
  [0xEA1C88] = (−500000, 500000, −500000), which is indeed initialised (`fn_00818920` 0x818930; the "(0,0,0) because its
  `setter` is dead code" was a mistake of an earlier note). Only in **deep night** (sky type > 1.5, the double at
  [0x8C5838]; `fn_005E5830`, which places the light after `Tree::PreDraw`, so the trees use that of the previous
  frame) does the light go 3 units from the **hand** towards the camera, with the hand raised at least 10 above the terrain:
  then `dot ≈ cos(camera pitch)` and the trees look lighter.
- **The tree's own colour**: `fn_00802120` in `Tree::Draw` 0x74AB1B takes the 4 cells with weights `CellX >> 8` and
  `CellZ >> 8` (0x802206, 0x802237; SSE 0x7A42AC / 0x7A42BC), not the fraction: in practice, the cell alone (same
  tables 0xEDD90C and cells +3/+0xB/+0x8B/+0x93). Then the haze (0x74AB60).
- **Ambient leaf sound** (0x74B111): trees taller than 10 with the camera at ≤ 10 in x and z (and < 18 in y)
  sound ~once per second (`LocalRand(1000/frameMs) == 1`): row `{*,*,20,*,70}` of `editor.sad` =
  `G_TreeRustle_01..11` + `G_TreeCreak_01/02`.
- **Bending next to what passes nearby** (`Tree::Draw` 0x74AB8B, `fn_005DF1B0`, table 0xD19A48): every frame the table
  records the object the hand carries (slot 1: every object in the hand is "drawn in the hand"), the physics objects
  in flight (slots 3-13 per turn, `fn_00646FE0`) and the player's creature (slot 2), each with its position; the held
  object and the physics objects with a radius = scale × the half-diagonal of its mesh (LH3DMesh +0x30). The creature
  (`GLandscape::Draw` 0x5E49E1..0x5E4B1E, after `fn_00646FE0` at 0x5E49DC, read 2026-11-14) is the local player's (the player at `PlayerIndex`), passed
  after the physics objects whenever its body's 3D object (`[[creature+0x160]+0x58]+0x482C`) exists (null: 0x5E4B04),
  at that object's position (+0x38, where its body is drawn) and with the body's radius `LH3DCreature` +0x5228, its 2D radius
  ([The creature's radius](../creature/body.md#the-creatures-radius)); the block-visibility test before it only decides
  an extra draw. Each source marks the trees of the 3 × 3
  10 m cells around it (the last one wins). A marked tree bends if its crown is not below the source
  (base + height ≥ y of the source) and the horizontal distance `d` is less than the radius `r`:
  `angle = 0.471239 · (1 − ((r − 0.75)·d/r + 0.75)/r)` (27° at most), around the horizontal axis perpendicular to the
  source→tree direction, the crown **moving away** from the source; only the drawn matrix, and in that frame without swaying.
  Sound on starting to bend: key `{c, *, *, 10, 75}` of `editor.sad` with `c = 3` if the bend is < 0.3 (no
  samples), 2 if < 0.67, 1 otherwise: `G_Crash_Tree_M_01..08` ("rubbing trees"). Checked with a rock in the hand (`OPENBLACK_HAND_TEST_HOLD=1.5`): the nearby trees move aside and play `G_Crash_Tree_M_05/07`.
- The bend table is fed each frame from `GLandscape::Draw` 0x5E4960 / 0x5E49DC and fn_00646FE0 (fn_005DF1B0). The held object is passed with the G3D's drawn position in the hand (0x5E49C1..0x5E49CA). The physics objects are passed with their interpolated position (0x647182..0x6471A4).
- **The hand put away bends nothing.** `GLandscape::Draw` takes the hand's LH3DObject (the local player's CHand, player +0x3A0, its +0x482C) and passes slot 1 only when that object has a mesh (vt 0xF8, 0x5E492D) and is drawn: +0xAC == 0 (0x5E495A..0x5E4962, else to 0x5E49DC, the physics objects). Slot 1 is then the object hung on the hand's LH3DObject (+0x8C, 0x5E4994), with radius its scale (+0x44) × its mesh's +0x30 (0x5E49A8..0x5E49BD). The hand itself is never a source. +0xAC is the "not drawn" flag `CHand::Hide` 0x46C2E0 sets (0x46C2E9) and `CHand::Show` 0x46C1B0 clears (0x46C1B9), from `HandStateInvisible::Enter` / `Exit`: the hand's INVISIBLE state, required for the interface hand states 1, 2, 12 and 25 (25 = the interface inactive, as under a script's cinema bars) ([Hidden hand and CHand's states](../hand/animation-and-placement.md#hidden-hand-and-chands-states)). In `GGame` the frame's order is `CHand::PrepareForDrawing` (the state change, so the Hide) and then `GLandscape::Draw` (bw1-decomp `Game.cpp`), so the hand put away bends nothing from the frame it is put away. Testbed scenario `hand.put_away_over_trees`.
- Ambient leaf sound: the random draw comes first, for every tree drawn, before the distance tests (0x74B111..0x74B140): n = ftol(1000 (float [0x8AB228]) / g_game +0x205D48). With 0 ms (pause) 1000 / 0 is +inf, which __ftol 0x7A1400 turns into 0x80000000, so LocalRand divides by 2^31. The comparison with 1 is at 0x74B135..0x74B13D.

### Sacrifice

- **Sacrifice**: dropping a tree aimed at the **WorshipTotem** (CitadelPart of the worship
  site; `ValidToApplyThisToObject` 0x74BD50): v = sacrificeValue·life·(0.5 + 0.5·life) to the site's mana
  (+0xF0) and to the total (+0xF4), ghost of the tree (`GoolooGooloo`), `G_SACRIFICE_01`, red floating number "%3.0f".
  Villagers ×1.25; food, rocks and pots no. openblack: the offering is `altar_offering::Offer`
  (`ECS/AltarOffering.cpp`, ported from raffclar PR #551, unverified against v1.42), with the value
  `altar_sacrifice::SacrificeValue`, the sound at the hand (`altar_sacrifice::PlaySounds`) and the tree's 500 ms
  fading ghost; `GET_SACRIFICE_TOTAL` reads the site's total. See
  [Worship](../magic/worship.md).

### Tree details

- Vt +0x42C (0x53A75D, 0x53A78E)
- CleanupWhenDeleted 0x6377F0: RemoveMapObject vt +0x548, out of its cell's fixed list
- fn_0053AE10: every town (g_game +0x205C84) drops the forest from its list Town +0x608 (fn_00741A70)
- BigForest::GetCarriedTreeType 0x438DE0: info (+0x28) +0x124. 🔍 inferred BigForestArchetype keeps no info index (BigForest::type stays 0); the four GBigForestInfo rows of info.dat all have carriedType 3 (file 0x8614C, 0x86264, 0x8637C, 0x86494), so the row is exact whatever it is
- fn_00510880 0x51094A..0x510957: CreateReaction(this, 0xC, GetPlayer (Rock 0x6E77A0), 0)
- 0x511404..0x511413: PhysicsObject::GetPlayer 0x647460 = +0x24 (the GInterfaceStatus) ? its GetPlayer : 0. openblack's PhysicsEntry::throwerPlayer is that player
- 0x7509A6..0x7509C1: fn_00510BB0(pos, Pine, 0, 1.0, pi/2, 0, 0, mesh); the ctor 0x510A30 and SetXYZAngles (vt +0x518) are DeadTreeArchetype::Create's
- The scripts' dead trees take their player ✅: DeadTree::Create 0x510BB0 (coords, info, player, life, x, y, z, mesh) passes its player to the ctor 0x510A30 (0x510BE6..0x510BF4), which gives it to the Rock ctor 0x6E6F70 (kept at +0x90, the neutral player for NULL; Rock::GetPlayer 0x6E77A0). Its three callers: the CHL CREATE of type 13 (fn_006F11A0, jump table 0x6F1A70 entry 12 -> 0x6F14CB..0x6F14E6): player NULL (ebp, cleared at 0x6F11B0), life 1.0, angles 0, no mesh, the sub-type not range-checked: the **neutral** player's; the land script's CREATE_DEAD_TREE ("ALNFFFF", GSetup sub_7165CA 0x716E64..0x716EE4): GPlayer::GetPlayerFromText 0x64B5E0 of its second argument (a case-blind `_stricmp` against `PlayerNameText` of each of the eight players, GGame::GetNextPlayerAndNeutral 0x550980; no match gives the neutral player, byte GGame +0x205A5B); and the dropped log (0x7509A7 pushes 0: neutral). openblack: `DeadTreeArchetype::Create`'s `owner` into `DeadTree::owner` (until 2026-10-20 every script dead tree was neutral; Land1.txt makes three with "PLAYER_ONE", lines 1093, 1096, 1171). Read by the harm a player keeps ([the computer players' minds](../hand/computer-minds.md#openblack)) and the land save's CREATE_DEAD_TREE line
- No reaction here: the ctor 0x510A30 (0x510BF4) makes none (0x510A30..0x510A8B calls only the Rock ctor 0x6E6F70, fn_00510A80 and SetLife); the log tells the villagers only when it lands (DeadTreeEndPhysicsReaction, 0x511413)
- 0x510BFF..0x510C03: [0xCC5F10] = mesh while CallVirtualFunctionsForCreation runs: GetDeadTreeMesh 0x510C60 gives it instead of the tree type's mesh
- 0x510C30 `and word [esi+0x98], 0xFFEF` clears bit 0x10 of +0x98, bw1-decomp's `CreateFallingRoot` (DeadTree.h `DeadTreeFlags`; [info.dat](../formats/info-dat.md)): set only by `Tree::EndPhysics` 0x74BC10, read by the first `DeadTree::Draw` 0x5107F3 to make the falling roots. `CallVirtualFunctionsForCreation` 0x510A95 (through vt +0x658, called just before) has already cleared the low five bits, so the clear changes nothing: a dropped log makes no roots. openblack makes none for it either (`ecs::CreateDroppedLog`); nothing to port (read 2026-10-28)
- 0x51179E: |d|^2 <= 0.001 (0x8AA3B0) gives a = 0 (fld [0x8AA398] 0x5117BE); else call 0x7FAA50 (0x5117A8), whose value stays on the FPU stack for the fsin / fcos (0x5117C4..0x5117F8): the double, not rounded to a float
- The spin is a BODY-space angular velocity in the original's sign: PhysicsObject::AddObject 0x6443A0 builds the angular momentum from it as (w M8) summed over the body's rows (0x6445DB..0x644691), the new DeadTree's matrix (SetUpPos 0x63A603): the tree's yaw at scale 1.0, else the identity (below): PhysicsObjects::BodySpin. w = (cos a k, 0, sin a k) x (1 / h2), each product a float (0x5117F8..0x511838: the stored velocity components times the stored 1 / h2; about 0.4 (cos a, 0, sin a))
- Villager::ForesterChopsTree 0x75FAE7 then calls tree->ToBeDeleted(0): the tree leaves its forest and whoever listens (hand, reactions) lets go of it. Its fire (+0x44) moves to the DeadTree (fn_00730960): kept here because it is the same entity.
- The ToBeDeleted of 0x75FAE7 -> CleanupWhenDeleted 0x6377F0: RemoveMapObject vt +0x548. The DeadTree enters the map when the physics puts it to rest (EndPhysics, vt +0x544)
- The DeadTree ctor (FelledTree::Create -> 0x510880, its player the NEUTRAL one: ebp = g_game + 0x18 + 0xA60 x (byte g_game +0x205A5B, `NeutralPlayerIndex`), 0x511747..0x511759) ends in CreateReaction(this, 12, GetPlayer, 0) (0x510957): spread at once. FelledTree::Create's own CreateReaction(this, 12, ebp, 0) (0x51187D..0x511889) passes the same neutral player
- SetScale(the tree's scale) 0x51092D -> Object::SetScale 0x639200: only when it differs from the DeadTree's own 1.0 (fcomp 0x63920B) is the matrix rebuilt from the DeadTree's angles, all 0 (SetYAngle(0) 0x52DDFB): axis-aligned. At scale 1.0 the tree's matrix, with its yaw, stays
- GUtils::Spiral 0x74D7E0 with the step table 0xDA59FC {(1,0), (0,1), (-1,0), (0,-1)}, started with dir 1 and steps 1 (Villager::FindTreeNearVillager 0x75FD1A, Town::MakeScenicForest 0x741BB9): each call does `if (--steps == 0) { ++dir; steps = dir / 2; }` and moves by table[dir & 3]. The offsets it visits, the centre first: (0,0) (-1,0) (-1,-1) (0,-1) (1,-1) (1,0) (1,1) (0,1) (-1,1) ...
- 0x47C34F80
- MapCoords::FindType(6, 0) 0x75FD57: only the first FOREST_TREE of the cell's fixed list; when it is not a Tree (__RTDynamicCast 0x75FD5D) the cell is skipped. INDESTRUCTIBLE (+0x25 & 0x40, 0x75FD6B) is never set on a tree outside puzzles
- R = 250 (GTownInfo +0x164) + 10 (0x8AB414). The spiral (GUtils::Spiral 0x74D7E0 at 0x741CC5, MapCoords += JustMapXZ 0x605470) walks a copy of the town centre's MapCoords (fn_0073AE10), at most 99999 (0x1869F) cells, and stops at the first one farther than R from the centre (fn_00605CD0; "fcomp; test ah, 0x41" 0x741BC2..0x741BD0). In each cell FindType(-1, 0) 0x741BDE .. FindType(-1, obj) 0x741CA1: the fixed list, then the mobile one, each from its head; CastTree vt +0xBC. The trees join the scenic forest in that order
- GetForest vt +0x86C: none (0x741C17), or a scenic one (+0x3C, 0x741C1B) whose centre is farther from the tree than the town centre (0x741C21..0x741C44, then fn_0053A220 takes it out of it)
- The global list, newest first; fn_00741AF0 inserts at the head (no duplicates)
- BigForest::ToBeDeleted 0x438EA7: forest +0x38 = 0, the Forest stays
- CleanupWhenDeleted 0x6377F0: RemoveMapObject vt +0x548 (MultiMapFixed 0x52E7B0), out of all its cells
- 0x439250..0x439274: position + GetPosFromAngle(GameFloatRand(2 pi), R)
- 0x43928E..0x4392C9: MapCoords::FindType(-1, 0) / FindType(-1, obj) over p's cell (the fixed list, then the mobile one; the BigForest itself counts too): none with fn_00605CD0 (GetDistanceInMetres, 0x4392A1) plus its GetRadius (vt +0x60 at 0x4392AE, not Get2DRadius) under 4 ("fcomp 4.0; test ah, 1")
- 0x74A2FA (x 0.01), 0x74A306 (x info +0x130), 0x74A30E / 0x74A312 (x growthAmount, + growthAmount), then 0x74A31F (x 0.5), 0x74A329 (+ 1) and 0x74A32F (x the running value)
- GetCarriedTreeType (Tree 0x55D900: info carriedType; DeadTree 0x511A20: 0-3 when its mesh is one of the four CarriedObject::Init 0x462600 logs, MeshPack 406 / 347 / 348 / 349, else the tree info's carriedType; BigForest 0x438DE0: its GBigForestInfo carriedType, info +0x124): the log a villager carries it as.
- DeadTree::EndPhysics 0x5113F0: Rock::EndPhysics 0x6E7000, then CreateReaction(this, 12, PhysicsObject::GetPlayer 0x647460 (the GInterfaceStatus that threw it: the hand's player, else none), 0) (0x511404..0x511413): a log that lands tells the villagers again. Not for a felled tree (FelledTree::EndPhysics 0x511970 = Fixed::EndPhysics only). openblack: called by the dead tree's end of physics (`PhysicsGameHooks.cpp`, with a body and without one); `throwerPlayer` is PhysicsEntry::throwerPlayer
- The log a loaded villager drops (Villager::CreateDroppedResource 0x7509A6..0x7509E7): DeadTree::Create fn_00510BB0( pos, GTreeInfo 0xDA49D8 (Pine), player 0, life 1.0, x angle pi/2 (0x3FC90FDB), 0, 0, mesh) with the mesh override (0xCC5F10, read by DeadTree::GetDeadTreeMesh 0x510C60) and DeadTree +0x9C = woodMultiplier. Not put into physics here (the caller does). The trees have no owner (2026-10-17).
- Villager::FindTreeNearVillager 0x75FD00: the 9 cells around `who` in the order of GUtils::Spiral (0x74D7E0, table 0xDA59FC, dir 1 steps 1: (0,0) (-1,0) (-1,-1) (0,-1) (1,-1) (1,0) (1,1) (0,1) (-1,1)), in each only the FIRST tree of the cell (FindType(6) 0x6045C0) that is not INDESTRUCTIBLE (Object +0x24 bit 0x4000; set only by puzzle objects: no tree has it in a normal game); the nearest by Dist2D(who, its working position), from 99999 (0x47C34F80). No other rule (no distance limit, no scenic bit, no size, no forest). entt::null when none; the caller tells "touching" (10) from "found" (1) with IsTouching.
- Town::AssignForestsToTown 0x73EB00: the town's forest list (Town +0x608) cleared and filled again with every forest whose nearest point (a BigForest's nearest edge, otherwise its centre; fn_0053ADB0) is within GTownInfo::maxDistanceForTownForest (250, +0x164) of `reference` (the town's storage pit, or its temporary store point) and that has wood (fn_0053B280 > 0). Called by Town::AsssignTownFeature 0x73EAC0 (after MakeScenicForest, for every town) and Scaffold::BuildBuilding 0x6E932C (only when the scaffold founds a new town: it has no pit yet, so the reference is the MagicWood pot it makes then, [building sites](building-sites.md#building)); not when trees are made or planted.
- Town +0x608: the town's forests (head first: fn_00741AF0 inserts at the head)
- BigForest::RemoveResource 0x4390D0 (WOOD only): n / life wood taken; when it has no more than that, it gives what it had (ftol of GetWoodValue) and is deleted; otherwise its wood (+0x84) goes down, and once its GetWoodValue is more than 250.0 (0x8C6210) away from life x scale x woodValue it is rescaled to GetWoodValue / (life x woodValue) and a sapling is planted at its edge (AddTreeAround 0x439220: up to 10 random angles at its radius, on land with no object nearer than 4; a Pine (GTreeInfo 0xDA49D8) of its forest, size 0.05, maximum 0.75 + rand(0.5), random angle). Returns what was taken (n, or what it had).

### A dead tree's two info rows

- ✅ The DeadTree ctor 0x510880 calls the Rock ctor 0x6E6F70 with `GMobileStaticInfo::Infos + 0x384`, the mobile
  static row 3 "Dead Tree" (rows are 0x12C bytes; the fragment's row 2 is +0x258). So the Object info (+0x28) of every
  dead tree, a felled tree's too, is that row; info.dat gives it combustion 100, heat capacity 1000 and burn defence
  0.01. The GTreeInfo it was made from is kept apart at +0x94 (`mov ecx,[edi+0x28]; mov [esi+0x94],ecx`, 0x5108EA).
- ✅ The DeadTree vtable 0x8D6064 has 43 entries of its own (0x5107F0..0x511B20, plus 0x71BE30); the ones that read
  +0x94 are the only readers of the tree row:
  - `GetWeight` 0x511590 (vt +0x638): scale³ × tree info weight (+0xAC). Its readers: the body's mass
    (`Object::SetUpPhysOb` 0x6376B0 at 0x6376CB, and `DeadTree::SetUpPhysOb` 0x511170 at 0x5111D6 for a tree mesh,
    through `SetUpPhysObAsATree` 0x63A230) and the creature's pick-up test
    (`CanBePickedUpByCreatureIgnoringWhetherItIsInTheMap` 0x4E3960 at 0x4E39B3);
  - `GetWoodValue` 0x511AD0 (vt +0x664): life × tree woodValue (+0x6C) × scale³;
  - `GetDefaultResource` 0x511330 (vt +0x694) and `RemoveResource` 0x511370: tree woodValue × scale × wood multiplier
    (+0x9C);
  - `GetCarriedTreeType` 0x511A20 (vt +0x820): one of the four logs by its mesh, else tree carriedType (+0x138);
  - `Save` 0x5115C0 / `Load` 0x511630 and the land script's line (`SaveObject` 0x511430, 0x5114AC): the tree info.
- ✅ Everything else reads the Object info, the "Dead Tree" row: `GetCollideSoundType` 0x511130 is 0x12 for the log
  mesh (MeshPack 0x196) and else `[+0x28]+0x48` (as `Object` 0x637690); the collision sound's level divides the
  impact by the unscaled `[+0x28]+0xAC` × 9.81 (`PhysicsObject::GameTurnUpdate` 0x6462F5..0x646301); the fire's
  `Object::GetCombustionTemperature` 0x639A30 (+0xB4) and `GetHeatCapacity` 0x637CE0 (+0xB0); `GetImpressiveValue`
  0x639390 (+0xE8); `GetSacrificeValue` 0x63AAF0; and the plain reads of the defence multipliers, alignment type,
  artifact multiplier, aggressor value and help texts. DeadTree overrides none of them, and neither do Rock or
  MobileStatic with an info read of their own (bw1-decomp `Rock.h`, `MobileStatic.h`).

### Tree roots

- fn_00511270's factor, 0.15 [0x8CF110] x the tree mesh's extent (LH3DMesh +0x24, 0x5112B2..0x5112BD): the nine rotation elements of the tree's drawn matrix are multiplied by it, the translation is not (0x5112C3..0x511304)

### Making a tree

- 0x74A06B..0x74A0C7
- A land script's CREATE_TREE and CREATE_NEW_TREE make nothing where the spot is taken: `GObjectInfo::IsOkToCreateAtPos`
  0x638C40 asks `MapCoords::CollideWithFixed` 0x604FE0 whether a 0.5 circle there touches the collide data of the
  cell's fixed objects ([Objects](objects.md)), and a refused tree is dropped with no message. That collide data is the
  object's own: a tree's is a 0.3 m trunk (`Tree::CreateCollideData` 0x74C622), but every other fixed object's
  (`SingleMapFixed` / `MultiMapFixed::CreateCollideData` 0x52F536 / 0x52F576, the citadel heart, the worship site and
  `NewCollideDescriptor::Init`) is built by `NewCollide::NewCollide(LH3DObject*)` 0x829390 from the bounding box of
  its 3D object, that is of its mesh in `Data\AllMeshes.g3d` (a box more than 1.4 times longer than wide becomes a row
  of circles). So which of a land's trees exist depends on the meshes: a mesh pack with bigger scenery meshes refuses
  more of the land script's trees. ✅ [V: the callers of 0x829390 in the xref index; openblack's refusals measured on
  both mesh sets, below] (what it reads of the 3D object, its vt +0xF8, not run in the oracle)
- The non-scenic flag (Tree +0x5E bit 2). A new tree starts non-scenic (`Tree::Tree` 0x749EB1 `or [esi+0x5E], 2`).
  CREATE_NEW_TREE then sets it to its fourth number `== 1` (`GSetup::FeatureMapCommandProcess` 0x71632A `cmp ecx, 1;
  sete`), so 0 and also -1 (Creature Isle's `Eruption\mod_land.txt` passes -1 2465 times; the main lands' scripts pass
  only 0 and 1) make a scenic tree; CREATE_TREE leaves it set. A scan of every `[reg+0x5E]` byte access in the frozen
  exe's code finds the bit read or written only there and in the tree's own replanting (`Tree::EndPhysics` 0x74BB14
  write, 0x74BB67 test) and saved line (`Tree::SaveObject` 0x74AA76); no wider read covers it. ✅ [R: capstone sweep of
  .text for byte +0x5E and dword +0x5C operands, 2026-11-14] openblack: `ecs::ScriptTreeIsNonScenic`, test
  `TreeScript.OnlyTheNumberOneMakesANonScenicTree`.

### Sources

- bw1-decomp `src/Black/Object.cpp` (`Object::InitialisePhysicsFromHand`): the normal test on dropping (only living beings and fences).
- info.dat: the values of the trees (wood, weight, `defenceMultiplierBurn` 0.01…).

## openblack

Status: **partial**. Progress rows: [trees](../project/progress/nature/trees.md) (76%),
[forests](../project/progress/nature/forests.md) (73%), [plants and flowers](../project/progress/nature/plants_and_flowers.md)
(84%).

- `src/ECS/Trees.{h,cpp}`, `src/ECS/Components/Tree.h`, `src/ECS/Components/TreeRoots.h`,
  `src/ECS/Archetypes/TreeArchetype.cpp` and `BigForestArchetype.cpp`; `ECS/TreeReplant.h` (the replanting steps,
  run by `HandSystem::Replant`, in `src/ECS/Systems/Implementations/HandTrees.cpp`). The replant's search for the town
  the tree lands in takes, besides an abode, a field, a fish farm, a totem statue and a store pile, a town desire flag
  as its town's, as the game's flag does, so the tree joins that town's scenic forest (2026-10-21;
  [The desire flags](../beings/towns.md#the-desire-flags));
- tree and forest state lives in components and the systems are reached through Locator services; the growth, wood
  and search formulas are pure functions tested with fakes;
- a forest's planting is read as the original's: whether it plants (`ecs::ForestPlantsATree`), how many of its
  nearest grown trees the parent is drawn from (`ecs::ParentTreeDraws`) and the spot round the parent
  (`ecs::FindTreeSpot`), each a pure function (tests `TreeGrowth.AForestPlantsWhenItsAttemptsOutgrowItsThreshold`,
  `TreeRings.TheSpotIsTheFirstFreeOfFiveRadiiARingAndThenTheNextRing`, `TreeRings.NoFreeSpotAfterThirtyTwoRingsOfFive`);
- a tree or a dead tree let go by the hand over a building going up goes into its building site, before it is put
  down or thrown (2026-10-24; `held_apply::ApplyHeldToMapCoord`, test
  `HeldClassApply.ATreeADeadTreeAPotAndAFenceLetGoLookForABuildingSiteAndNothingElseDoes`,
  [The apply's result](../hand/grab-hold-and-throw.md#the-release));
- a tree a fire burns away goes through the tree's own deletion, `ecs::DeleteTree` (out of its forest, the hand and
  the reactions told), from `fire::traits::DestroyedByEffect` (test `BurntTree.ATreeBurntAwayGoesThroughTheTreesOwnDeletion`;
  [Fire](fire.md#fire-trees)).

Porting decisions taken from raffclar's tree (unlit trees, the forests' slot, the forest's camera creator, flowers):
[Port decisions: engine and world](../project/port-decisions-engine-world.md#world).

#### General

- `src/ECS/MemberLists.cpp` (openblack, speed only; [the pattern](../project/refactor-conventions.md#member-lists)): each forest's trees, kept as lists in the order a walk over the
  trees meets them, and made again from that walk whenever the registry's tree count of changes moves. `ForestTreeCount`,
  the forest's tree list and its growing and grown lists (`ListedTrees`) in `Trees.cpp`, `ForestSystem::HasTrees`, `FindClosestForest` and `GatherTrees` read them
  instead of walking every tree, with the same results in the same order. The count moves when a tree is made,
  replaced or gone, at a registry reset, and at every write to a tree's forest number: `SetTreeForest` and the
  tree's removal from its forest (`Trees.cpp`) and the hand's replanting (`HandTrees.cpp`).
  `OPENBLACK_MEMBER_LISTS_VERIFY=1` compares the kept lists with a fresh walk at each read and logs a difference.
- openblack code: `src/ECS/Trees.{h,cpp}`, `src/ECS/Systems/Implementations/HandTrees.cpp`.
- A creature's route goes round a tree only when the tree is one and a half times the creature's height or taller, or
  burning, and round a dead tree only when it burns and no script controls the creature (`route_plan_world::AvoidRuleOf`
  and `MustAvoidByRule` in `src/ECS/RoutePlanWorld.cpp`, 2026-10-19; test
  `RoutePlanWorldRules.EachKindOfThingIsAvoidedByItsClassRule`; [Routes](../beings/routes.md)).
- `BigForestArchetype::Create`: inserts the forest into the fixed list of every map cell of its shape, at the head.
- The land script's trees are refused as the original refuses them (`FeatureScriptCommands::CreateNewTree` →
  `map_collide::IsOkToCreateAtPos`; a tree's collide data is the 0.3 m trunk, every other fixed object's comes from its
  mesh's box, `CellsAndCollide` in `src/ECS/MapCells.cpp`). Measured on 2026-10-22: Land 1 has 25 more trees with the
  shipped `AllMeshes.g3d` than with the user's mesh pack: 25 of its CREATE_NEW_TREE lines (for instance at
  2174.56,2514.97, 2125.98,2506.06 and 1485.33,2130.12) make a tree only with the shipped meshes.
  `OPENBLACK_LOG_ISOK=1`, which logs each refused create with its position, shows it: on Land 1's load 44
  CREATE_NEW_TREE are refused with the pack and 19 with the shipped meshes, and the 25 between are exactly those trees.
  With them the state hash's transform part and the random trace move from the land's first turn (the first moved
  draw is a growing extra tree's) and its footpaths part from turn 6; the other parts follow later in the story run.
- `SpiralOffsets` (Trees.cpp): the cell offsets of the original's spiral walk, the centre first; `FindTreeNearVillager` walks 9 of them and takes only the first `ObjectType::ForestTree` of each cell.
- `TownForests` (Trees.h): the town's forests, newest first.
- A dead tree's info is the "Dead Tree" static row (`DynamicsSystem::InfoOf`, and through it `ObjectInfo` and
  `fire::traits::InfoOf`: its collision sound and its level, its fire, its values and its texts; `map_cells::TypeOf`
  the same row), and its tree's row only for its weight (`DynamicsSystem::WeightOf`: the body's mass and the
  physics hooks' thing weight), its wood (`TreeWood`, `TreeWoodValue`, `RemoveWood`), its carried log (`TreeCarriedType`) and the creature's
  pick-up test, as the original ([A dead tree's two info rows](#a-dead-trees-two-info-rows); until 2026-10-23 every
  reader took the tree's row). Tests `ParticleCarriedObjectsTest.ADeadTreeIsARockOfTheDeadTreeRowThatWeighsAsItsTree`
  and `MapCells.TypesFromInfoDatSynthetic`.
- `DeadTreeArchetype::Create` (the land script's CREATE_DEAD_TREE with the player its text names, the CHL CREATE of a dead tree and `CreateDroppedLog` with the neutral player) keeps the player in `DeadTree::owner`.
- `FellTree` (Trees.cpp): a felled tree gives its two `Reaction::ReactToWood` with the neutral player (`k_FelledTreePlayer`, as the original; until 2026-10-19 openblack gave them player one's), then `NotifyTreeDeleted(tree, TreeDeletion::BecameDeadTree)` makes the hand and the reactions let go; its fire stays with the dead tree, which is the same entity. `CreateDeadTreeReaction` gives a dead tree the same reaction. Only a forester fells a tree, as in the original (`FelledTree::Create` 0x5116A0 has the one caller `Villager::ForesterChopsTree`): a creature's kick sends a tree flying and its knock-down leaves it standing ([Kicking and stomping a thing](../creature/plans-and-needs.md#kicking-and-stomping-a-thing)); until 2026-10-20 both felled it.

#### Flowers

- openblack: `FlowersArchetype` gives `MorphWithTerrain` (made once) and `Unlit`, and `RenderingSystem` keeps flowers out of the static shadow casters (with `ShadowList`) and the receivers (`shadow_receiver::Object::flowers`).

#### Growth

- openblack: `src/ECS/Trees.cpp` (`ProcessTreesTurn`, `GrowTree`), called from the world turn (`src/Magic/MagicLoop.cpp`). The rain and the terrain alignment are read: `TreeGrowthAmount` computes `amt` in the original's order (test `SpellForest.treeGrowthAmount`; the rain is
  `weather::GetMaxRainingOrSnowingAt` and the alignment `effects::alignment::LandAlignmentAt`, both at the tree's position) (and `ProcessField` in `src/ECS/Fields.cpp` does the same for the fields). Hooks `OPENBLACK_TEST_TREE_GROWTH="x,z"` (two saplings, one with a forest and another without), `OPENBLACK_TREE_TRACE=1` (each growth step and the brightness) and `OPENBLACK_TEST_REPLANT="x,z,tiltDegrees"` (drops a tree there and says whether it is replanted, falls or stays dead).

#### Drawing

- openblack: `components::Unlit` on the Tree, DeadTree and BigForest archetypes, `argb_colour::PackInstanceUnlit`, and `vs_object` leaves out the model light for those instances.
- openblack: `land_light::ObjectMode::CellShift` (`vs_object`, `LandLightCellShift` of `land_light.sh`); see [Haze and land light: the common API](haze-and-mist.md#haze-and-land-light-the-common-api). openblack: `ecs::TreeBrightness()` in `ECS/Trees.cpp`, carried as a tint in the x of the instance's fifth column with w = 1 (`argb_colour::PackInstanceTreeTint`, [The object colour fields in the instance](../rendering/model-lighting.md#the-object-colour-fields-in-the-instance)): `vs_object` applies it after the haze, like `Tree::Draw`, which does not call `fn_0080BF10` but multiplies the +0x4C already hazed (0x74AB60 → 0x74B077..0x74B0C4; burning, `fn_0074B3A0` 0x74B48F..0x74B4D3).
- openblack: `ecs::UpdateTrees` + `AnimationSounds::PlayFromTable`. The rustle (following the tree), the bend's crash
  (not following it) and the water miracle's `G_TreeGrow` are all played through the audio service with the tree as
  their owner, as the original's (tests `AnimEffectsSyntheticTest.ATreesSoundsAreOwnedByTheTree` and `TreeRustle.*` in
  `test/audio/test_anim_effects.cpp`; [World sounds](../audio/world-sounds.md)).
- openblack: `ecs::UpdateTreeBends` (after the hand, [The original loop](../engine/loop.md#the-original-loop); `Tree::bendAngle/bendDirection`) and `RenderingSystem.cpp`.
- openblack: the player's creature is a source too (`PlayerSystemInterface::GetPrimaryCreature` of the local player),
  after the physics objects, at `DrawnPosition` with `object::Get2DRadius` (raffclar's a73bd05c9 creature slot and
  274cc5d82 drawn place, refitted onto `UpdateTreeBends`, 2026-11-14); which source marks a tree is
  `ecs::MarkingBendSource`, the last of them (test
  `TreeBends.TheLastSourceRoundATreeMarksItSoTheCreatureWinsOverTheThingsInFlight`). `OPENBLACK_TREE_TRACE` logs each
  bend that starts with the source that made it.
- openblack: `UpdateTreeBends` takes the held object only when the player's hand has no `NotDrawn` (`ecs::HeldBendSource`), and runs after the hand's frame update, so the cut comes in the same frame as the original's, 2026-10-11; raffclar's version (the hand itself as a bend point, cut by a dialog or an inactive interface) is not taken, as the original bends round what the hand holds, not round the hand.

### Test hooks

- `OPENBLACK_TEST_TUG="x,z,wait,hold"` (+ `OPENBLACK_TEST_TUG_MOUSE2="x,y"`) and `OPENBLACK_HAND_TRACE=1`: the tug of a
  beech made at x,z. With the mouse still, pressed within about a metre of its grip it stays in the ground, pressed
  higher up it comes out after the hand's 0.13 s fade. The testbed's `hand.tug_*` scenes show the grip, the crown, a release and a tree too heavy to come out.
- `OPENBLACK_TEST_REPLANT="x,z,tiltDegrees"`: drops a tree and says whether it is replanted, falls or stays dead.
- `OPENBLACK_TEST_FELL="x,z"`: felling.
- `OPENBLACK_TEST_TREE_QUERIES="x,z"`: searches for trees and forests, `MakeScenicForest`, `AssignForestsToTown`.
- `OPENBLACK_HAND_TEST_FOREST=1`: taking from a BigForest.
- `OPENBLACK_TEST_TREE_GROWTH="x,z"` and `OPENBLACK_TREE_TRACE=1`: growth and brightness.
- `OPENBLACK_HAND_TEST_HOLD=1.5`: bending of the trees next to what the hand carries.
- Fire: the hooks of [Fire](fire.md#test-hooks) (`OPENBLACK_TEST_FIRE`).

## Pending

- **Verify with xref/oracle:** the 1 **🔍 inferred** mark in The original above. Each is settled by reading the function named next to it (`python tools/re/xref/xref.py show <function>`) and, where a number is in doubt, by an oracle run of that function (`tools/re/oracle/GUIDE.md`).

- Tug: the press frame. openblack takes the pull's plane at the press, one frame before the original's state Enter,
  because its hand already takes its tug placement on the press frame (see the Tug section); the hand's placement
  following the hand's state is a change of its own, not made yet.
- Replanting: the original's order is read (`Tree::EndPhysics`: `SmokyStuff::Create` 0x74B95A at the ground altitude,
  then `StartImmersion(0x2E, 0x80000000)` 0x74B97D on `GetInterfaceStatusWhoLastDroppedMe` 0x74B964 when there is one,
  then the forest search from 0x74B982, the forest at 0x74BB04..0x74BB62, the spot visual 0x74BB7C (given the body's
  player through its vt +0x20), and with a player the mimicry 0x74BBB1 and the alignment 0x74BBBD) and ported as
  `ECS/TreeReplant.h`; `HandSystem::Replant` runs its steps in that order (2026-10-16, tests `TreeReplant.*`).
  The immersion is force feedback, not ported (haptics are ignored, user 2026-10-27). Open: the mimicry and the alignment are the body's player's
  (the hand's status +0x24, inherited from what hit it: `PhysicsEntry::throwerPlayer`; openblack's only hand is
  player one's, as on every hand path), and neither runs without one. The spot visual is given that player (vt +0x20, `GParticleContainer::SetPlayer` 0x63E3C0, which passes
  it on to its effect's own SetPlayer; SF_ForestCreated has a point creator, green spangles with UsePlayerColor 0
  and a white vortex mesh, so nothing on screen depends on it); openblack gives it too
  (`SetSpotVisualPlayer`, 2026-10-16).
- Bending: the original's held source is the object hung on the hand's 3D object (+0x8C, read at 0x5E4994 in
  `GLandscape::Draw`), while openblack takes the hand's held object (`HandSystem::_held`, `GetHeldObject`). Who sets
  +0x8C is not traced, so whether the two are always the same object is not known.

