# Plans and building sites

## Summary

A town in Black & White does not invent buildings. Something first lays down a **plan**: the script, a building
that was destroyed and must be repaired, a scaffold the player drops, or the rival AI. When the town wants that
building, the plan turns into a **building site**: the building stands there under construction, villagers gather
around it, bring wood to a pile beside it and build it up until it is finished and starts working. The citadel's site
is special and has six piles of wood. The **workshop** turns wood into **scaffolds**; the player carries a scaffold in
the hand, and where it is dropped it chooses which building to raise (and, for a wonder, how strong it will be). The
page also covers where a building may be placed, the buildings the scripts create directly, and the graveyard.

openblack ports the plans, the sites, the workshop, the scaffolds and the citadel's plan from the original; the
scaffold's phantom and the workshop's ghost scaffold are not drawn, and a few details wait (see [Pending](#pending)).

## The original

### Plans and building sites

The life of a building, in order. Each step has its details in the sections below.

- **Plans** (PlannedMultiMapFixed, a GameThingWithPos: not drawn, Draw 0x648930 = `ret`; not in the map cells) live in
  the town's list, oldest first (Town::AddPlanned 0x73D080). The town never invents them: the script
  (CREATE_PLANNED_ABODE), destroyed buildings (repairs), scaffolds and the rival AI make them.
- **Choosing**: GetDesireToBeBuilt 0x73A1A0 per type (houses by free adult places, civic buildings once, wonder by the
  For_Wonder desire...), GetBestPlanned 0x73A140 (strictly better, the first on ties), RequestBestPlanned 0x73A650
  (mask 4, no fixed check; fields pass too), RequestANewAbode 0x73B330 (mask 2, with the fixed check
  IsSuitableForFixedAbodeInTown 0x603860: inside the nearest other town's area widened by 4 cells it is accepted with
  no other test).
- **Converting** a plan (CreatePlannedNoFixedCheck 0x405770): the abode is created under construction (+0x58 bit 1,
  percent 0, life 1.0 from the Object ctor), then its building site (BuildingSite 0x43B7E0: the 128 builder positions of
  PosBuilder 0x43AE10 around the mesh, the repair base 1.1 x life - 0.1 for a damaged built building). CHL
  BUILD_BUILDING 130 (GScript::BuildBuilding 0x6FAB30 -> ForceBuildingOfPlannedAtPos 0x73E560) converts the plan at the
  point within the same call, with the desire boost x 5.
- **Building**: BuildBy 0x52ED40 adds to the percent built; at 1 Built 0x52EBB0 / Abode::Built 0x404720 deletes the
  site (builders back to state 163, the wood pile released) and MakeFunctional 0x4047E0 runs (the town's statistics count
  the abode from then on: Add(Abode) 0x7498C0). On a built but damaged building BuildBy repairs (IncreaseLife 0x405ED0,
  Repaired 0x4047B0).
- **Drawing**: DrawBuilding 0x517F90 draws the partial model with GetPercentForDrawBuilding 0x52EFD0, nothing at
  exactly 0 % but the ground footprint stays (SetFootPrintOnTexture 0x52EA33), no static shadow until built
  (SetShadowOnTexture 0x1000), and no land haze (only fn_00801C90). The inner walls of the partly built draw are pushed
  along the L3D vertex normal (+0x14) (fn_0085C0E0 0x85C0EB..0x85C111); the rest of the partial draw is in
  [Sounds, dust and the look of impacts](../physics/physics-impacts.md#sounds-dust-and-the-look-of-impacts).
- **Graveyard**: Town +0x748; AddDead fn_00595E50 counts the dead below 50 and sets the graves stage
  max(1, ftol(n x 0.18)) & 7 on the 3D object (details under [Graveyard](#graveyard)).

#### Plans

##### The plan object

- PlannedMultiMapFixed ctor: +0x3C = creation turn (g_game +0x205A40) (0x6487F6); Town::AddPlanned puts them at the
  end, +0x9AC++ (0x73D080).
- Town::RemovePlanned (0x73D0D0) (PlannedAbode::ToBeDeleted 0x4056B0): unlinks and +0x9AC--.
- GetAbodeType: PlannedAbode (0x4061E0) = info +0x120 (PlannedTownCentre the same); PlannedTownCitadelHeart (0x467E30)
  = 0x804 (bit 2 makes it eligible with mask 4).
- IsCivic (vt +0x50C): PlannedAbode (0x4060C0) = the type is in the civic list (table 0x406118 / 0x406120);
  PlannedTownCentre (0x55DBE0) = 1; PlannedTownCitadelHeart (0x467E10) = 0 (its type 0x804 has the civic bit but
  TownStats +0x24 does not count it).
- GetDesireToBeRepaired of a plan (vt +0x514) (0x648910) = +0x30 (was built) ? info +0x118 : 0.
- The mesh of an info is its GetMesh (vt +0x2C, MeshPack 0xE9FE34); 0 for none.

##### Turning a plan into a building

- PlannedAbode::CreatePlanned(life) (0x405710) (vt +0x500): GAbodeInfo::IsOkToCreateAtPos(info, pos, angle +0x28,
  GetScale, town +0x48) (0x404B10) or null; otherwise CreatePlannedNoFixedCheck.
- CreatePlannedNoFixedCheck (0x405770): Abode::Create(pos, info, town, angle, scale, food 0, wood 0, life, 1, 1)
  (0x402E20, 0x4057AC) → MultiMapFixed ctor (0x52E1E0) with underConstruction 1 → Abode::Init (food and wood 0, no
  MakeFunctional) → CreateAbodeSurroundingObjects (0x403E00); the life argument is ignored.
- MultiMapFixed ctor 0x52E1E0(pos, info, angle, scale, percent = life, underConstruction): 1 → +0x58 bit 1 and +0x5C
  = 0 (bit 3 clear); 0 → bit 3 and +0x5C = life (0x52E20B..0x52E234).
- After creation: PostCreatePlanned (0x648C50) moves the footpath link (+0x64 ← plan +0x38) and, with the plan's town,
  CheckWhenNewBuildingCreated (0x741500); PlannedAbode only: +0x30 → building +0x58 |= 4 (0x4057C5..0x4057CC); then the
  plan is deleted.
- PlannedTownCentre::CreatePlannedNoFixedCheck (0x744550) calls TownCentre::Create (0x743C90) directly and does not do
  the +0x30 step.
- The way back, PlannedAbode::Create(Abode*) (0x405660) (from Abode::MoveAbodeToPlannedAbodes 0x40453E): a plan where
  the building is (PlannedMultiMapFixed(MultiMapFixed*) 0x648820): +0x14 pos, +0x28 GetYAngle, +0x2C GetScale, +0x40
  info, +0x30 = bit 3 of +0x58 (built) (0x6488B4..0x6488CB); always PlannedAbode (also from a centre, 0x405681); the
  footpath link moves to the plan (+0x38 = b +0x64, b +0x64 = 0); Init(GetTown) (0x4055A0) → AddPlanned; it only fails
  when allocating memory (`new 0x4C`, Abode.cpp 0x560).
- PlannedAbode::CreateNoInit(pos, 0, 0, 0, 1.0) 0x4055C0 (the scaffolds' plans): no info, angle 0, scale 1.0, in no
  town list. **🔍 inferred** the argument order (pos, info, town, angle, scale): its body is (pending), as is that of
  Init 0x4055A0, taken as "sets its town" (spec workshop_scaffold_spec.md §2.6).

<a id="the-desire-to-be-built"></a>
##### The desire to be built

- GetDesireToBeBuilt (0x73A1A0): b = info +0x114; type = the info's GetAbodeType (vt +0x40); s = building sites of
  +0x790 whose building is of that type; b == 0 → 0 (0x73A1AC..0x73A1FD).
- Constants: 0.8 (0x8C4A04), −10 (0x8C7670), 0.2 (0x8AB244), 0.6 (0x8C7BDC), 10 (0x8AB414), 0.3 (0x8AB23C); a wonder
  with 7 or more scaffolds is worth 1.0 (0x73A446).
- Cases by type: LIVING_QUARTERS 0x73A2EF (u = (adults + children) / 10 + 1 unsigned; the comparison of free places > u
  is signed, and only with no scaffolds); TOTEM 0x73A279; STORAGE_PIT 0x73A2BE (GetStoragePit); CRECHE 0x73A2E4
  (+0x744); WORKSHOP 0x73A23C (byte +0x721 = stats +0x111 = abodes of number 9); WONDER 0x73A446 (GetDesire(14) against
  GTownDesireInfo(14) +0x18); FOOTBALL 0x73A502 returns 0 at once with football off.
- Correction by abode number: m = byte stats +0x108[number]; b −= b / max(m + 1, 10) × m (0x73A3F4..0x73A43D).
- The "undivided" exits only skip the common division r / s (0x73A557); with scaffolds c = (float)(u32)(n − info
  +0x10C ScaffoldsRequired) × 0.3 × r and r −= min(c, r): with n below ScaffoldsRequired the subtraction wraps around
  and r ends up 0 (literal) (0x73A571).
- Football: GGame::FootballEnabled 0xD0196C is 0 in .data (single-player game). Its one writer is GGame::Init 0x54F53F..0x54F54F = BWCheckFeatureIsEnabled("football") 0x5259D0 (the build's feature table). It is read by
  GetDesireToBeBuilt 0x73A4DF, Town::Process 0x747415 and ValidToApplyThisToObject 0x6E9924 (the max is info +0x124 -
  (FootballEnabled ? 0 : 1)).
- GetPlannedAtPos: best = r; with no plans (+0x9AC == 0) → 0 (0x73E4C6); the radius is fn_636E30(info, scale) = scale
  × max(mesh +0x24, mesh +0x2C) (MeshPack 0xE9FE34; the citadel heart uses info +0x124, GetMesh 0x464370).

#### Building sites (BuildingSite)

<a id="building-site-details"></a>
##### The site object

- BuildingSite (0x644 bytes) / StandardBuildingSite (0x648, vtable 0x8C6DF4) of runblack.exe (spec
  dev\docs\collected\documentacion\edificios\V6_spec.md §2.1). It is kept by the town's list Town +0x790 (head first)
  and by the building's +0x74. Fields named on this page: +0x00..+0x13 GameThing (+0xA bit 0 is "being deleted"), +0x14
  the root building, +0x1C the builders' node count, +0x20 / +0x24 the scaffolds' list and its count, +0x28..+0x30 the
  scaffolds "on the way" (no caller in the exe: workshop_scaffold_spec.md §2.7), +0x634 the builder count, +0x638 the
  repair flag, +0x63C the desire boost, +0x640 the repair base, and on a StandardBuildingSite +0x644 Pot* WoodPile
  (GetPileWood 0x43D6E0 / SetPileWood 0x43D6F0). Every site is also in the global list g_game +0x205CAC (head insert 0x43B809..0x43B82D).
- MultiMapFixed::CreateBuildingSite (0x52F590) (`new 0x648`, Fixed.cpp 0x50C) → BuildingSite(MultiMapFixed*)
  (0x43B7E0): +0x638 = bit 2 of the building's +0x58 (repair site), root, building +0x74 = the site (fn_52E3F0), +0x640
  = life or 1.1 × life − 0.1 (0x8AB230, 0x8AB22C) if it has no DestructionMesh (+0x90) and is built; ring with
  fn_43CDB0 → PosBuilder::Process.
- The site's class (its vtable) by building: a workshop creates WorkshopBuildingSite (Workshop::CreateBuildingSite 0x77A6D0, `new 0x644`, vtable 0x8C6F24: no pile of its own, its pile is the workshop's +0xD0;
  workshop_scaffold_spec.md §1.7); CitadelHeart::CreateBuildingSite (0x468DC0) (`new 0x65C`) creates
  CitadelBuildingSite (ctor 0x43D1E0, then CreatePilesOfWood 0x43D2A0); the rest, worship site included,
  StandardBuildingSite (vtable 0x8C6DF4).

##### The ring of builder positions

The ring has 128 entries (PosBuilder::Process `mov edi, 0x80` 0x43AEF0, GetNearestEdge `& 0x7F`,
ArrivesAtBuildingSite `cmp eax, 0x80` 0x758B20; the bw1-decomp header's 0x7F is wrong).

- PosBuilder::Process (0x43AE10): 1) the 128 entries = the translation and the static array of best distances
  0xC58CD4[128] = 0; 3) with no mesh, x = sin a × R + c.x, z = cos a × R + c.z (a accumulated), y = GetAltitude
  (0x43AEE8..0x43AF74).
- With a mesh: each triangle of each primitive of each submesh in file order; the two vertices with the lowest LOCAL y
  (strict < 2.5, 0x8C581C); to world; u = normalize(S − L) (0x43AF77..0x43B3EA). A ray c → P2 = (c.x + R cos a, c.y,
  c.z + R sin a) with a = i × 2π/128 (0x8C6B64 = 0x3D490FDB) is cut against the edge L → S in XZ (fn_43B630,
  fn_43B4F0; inclusive XZ box fn_43B5A0); the hit's y is interpolated along the edge (0x43B2A2..0x43B316).
- 5): each entry is pushed 1 m outwards along its 3D direction from c (with no hit, from the translation)
  (0x43B3F0..0x43B4D2); ComputeRing fn_43CDB0 passes IsFootball (vt +0x464).
- GetNearestEdge (0x43CE40): angle < −6π (0x8C6CB4) → index 0; > 6π → π; normalises to [0, 2π] (2π stays); 0 → 0;
  otherwise ftol(angle × 1/2π (0x8C6CAC) × 128) & 0x7F.
- GetRandomBuildPos (0x43CDE0) (vt +0x128): a = Get3DAngleFromXZ(building, villager) + GameFloatRand(π/2) − π/4
  (BuildingSite.cpp 0x37C; ±45°).
- GetNextPosFromIndex (0x43CF40) (vt +0x124): with no building (0, 0, 0); step = 2.0 / (Get2DRadius × 2π × 0.0078125);
  k = ftol(GameFloatRand(step × 0.5) + step) (line 0x3B7), then GameRand(2).
- GetBuildPos: ArrivesAtBuildingSite reads the entry directly as (ftol(x × 6553.6), ftol(z × 6553.6), 0) only for 0 ≤
  index < 128 (0x758B12..0x758B6A).
- GetClearAreaRadius (0x43BDE0) = Get2DRadius × 1.2 (0x8C6C98); GetRadius (0x43D050) (vt +0x60).

##### Wood

- ShouldIGetWood (0x43C680): "near the building" = 50.0 (0x8C6CA4); GetDistanceModifier maximum 5000.0; m =
  GetResource(WOOD); GetResourceDropoffPos(WOOD) (0x753E20) is only requested at 0x43C78E.
- Wood pile position (GetResourcePosAndYAngle 0x43C220, vt +0x114): type not WOOD → angle 0 and the root's position;
  worship site → the local point (9, 0, −50) through the 3D object's matrix and its Y angle (0x43C24D..0x43C2CF).
- Pile with no worship site: a = Get3DAngleFromXZ(door, centre) + π/8 (0x8C6CA0) − GameFloatRand(π/4) (line 0x2B8);
  d = distance(centre, door) + 4; centre + GetPosFromAngle(a, d); Y angle = a − π (0x8C36A0): the pile ends up on the
  other side of the door (0x43C361..0x43C426).
- CreatePileWood (Standard) (0x43D760): only an available Standard site with no pile; Pot::Create(pos, GPotInfo
  0xD4D1C4 (9 "Magic Wood"), 0, building, town 0, 0, angle, 1.0, 1); the MagicWood ctor (0x600E20) ignores angle and
  scale (0x600E30..0x600E48), although the angle draw is consumed.
- GetResource (Standard) (0x43C5B0; the workshop's site has the same): `GetPileWood(0)` (vt +0x108), then the pile's
  JustGetResource(type) or 0; openblack: `building_sites::GetResource`, reached from `object_resources::GetResource` for
  a site; GetWoodForStats (0x43C5E0) = GetResource(WOOD);
  WorkshopBuildingSite::GetWoodForStats (0x43DB90) = 0.
- AddResource (Standard) (0x43C490): WOOD only; with no pile it creates one; if available JustAddResource; returns what
  was added. RemoveResource (Standard) (0x43C530): WOOD only, JustRemoveResource(WOOD, n, 0) of GetPileWood(status ?
  status->vt +0x100 : 0).
- GetPileWood: Standard (0x43D830) = +0x644; BuildingSite (0x43D0A0) = 0.
- GetWoodValue (0x43C0C0) = (float)(u32) info +0x6C × GetScale / TribalPower[5] of the site's GetPlayer, which is
  GameThing::GetPlayer (0x570130) = the neutral player for every site.
- GetWoodNeededToBuild (0x43C5F0) = (root built ? 1 − life : 1 − percentage) × GetWoodValue − the pile's wood (caller
  IsInterestedInWoodObject 0x76501C).
- fn_73B620 (0x73B620) (from Villager::Building 0x758D71): TownStats +0xEC += wood used; also the player's GameStats
  +0xA44 +0xA8.

##### Builders, scaffolds and the building

- AddBuilder (0x43BE40): the duplicate search is useless (dead loop): node at the head, +0x1C++, +0x634++.
  RemoveBuilder (0x43BE90): each of the villager's nodes removed (+0x1C-- each) and +0x634-- once even if he was not
  there.
- AddScaffold (0x43BEF0): node at the head of +0x20, +0x24++ (the scaffold's +0x68 = site is written by the caller,
  0x43BF18); RemoveScaffold (0x43BF20): each node removed, without clearing the scaffold's +0x68.
- GetBuilding (0x43BC70): +0x14 available ? GetBuildingObject (vt +0x8BC, MultiMapFixed 0x401520 = this) : 0;
  GetRootBuilding (0x43BCA0) = +0x14; GetTown (0x43C0B0): the root's GetTown (0 for the citadel heart and a worship
  site).
- BuildBy (site) fn_43D080: GetBuilding()->BuildBy (vt +0x900).

##### Desire and progress

- GetDesireForVillagers (0x43BD70): clamp(GetBuildersNeeded / max (fn_43BBD0 = info +0x110 MaxVillagerNeededToBuild)
  + boost +0x63C, 0, 1); a maximum of 0 divides by 0 (literal). GetBuildersNeeded (0x43BC00) is signed.
- GetDesireToBeRepaired (site) (0x43BE00): with a building, GetDesireForVillagers × the ROOT's GetDesireToBeRepaired
  (vt +0x8D8); otherwise 0.
- GetPercentBuilt (site) (0x43BCB0) = GetPercentRepaired × the building's GetPercentBuilt.
- SetDesireBoost: +0x63C (fn_464F50 0x464FCE, ForceBuildingOfPlannedAtPos 0x73E560); SetRepairBase: +0x640
  (Abode::ReduceLife 0x405EA7).

##### The town's list of sites

- Town::AddBuildingSite(BuildingSite*) (0x73B910): already in the list → nothing (no pulse); otherwise node at the
  head, +0x794++ and pulse (0x73B96D..0x73B977). Town::IsBuildingHappening (0x73E2F0) = +0x794 != 0.
- Town::AddBuildingSite(MultiMapFixed*) (0x73B8E0): CreateBuildingSite (vt +0x4D4) and insertion; used by
  Abode::ReduceLife 0x405E7A, ProcessTownRepairs 0x747E75 and SetupBuildingObject 0x758565, and by a script's
  SET_PROPERTY BUILT_PERCENTAGE below 1 on a building of a town not in its list (0x70ECD4; openblack since 2026-11-03,
  [script commands](../scripts/script-commands.md#properties-and-flags)).
- Town::AddBuildingSite(PlannedMultiMapFixed*) (0x73B860): CreatePlanned(0.0) with the fixed check, then the site.
  0x73B8A0 (from Scaffold::TryToBuildPlannedBuilding 0x6E914C, plan from PlannedAbode::CreateNoInit 0x4055C0 in no
  list): CreatePlannedNoFixedCheck and the site.
- Town::RemoveBuildingSite (0x73BA20): the first site whose GetBuilding is b → ToBeDeleted(0). GetBuildingSiteInList
  (0x73CE40). IsBuildingSiteValid (0x73CF00): in the list, building != 0 and !(IsBuilt && IsRepaired).
- Town::GetBestBuildingSite (0x73CF60): from the head, score = distance(pos, the building's GetNearestEdgeToPos) ×
  (GetDesireForVillagers × 0.9 + 0.1) below 99999 (strict); the LOWEST wins (literal: it favours sites that need FEWER
  builders); a GetBuilding of 0 midway aborts with 0 (0x73CFB6).
- Town::GetBestRepairBuildingSite (0x747EA0): among the sites with +0x638, the largest GetDesireToBeRepaired > 0
  (strict; the first on a tie).
- Town::ProcessTownRepairs (0x747DE0): best = 0; plans with +0x30 by GetDesireToBeRepaired (strict, NaN never wins),
  then abodes of +0x754 with no site (+0x74) nor bit 2 of +0x58 against the SAME best; abode → +0x58 |= 4 (0x747E6E)
  and AddBuildingSite (repair site +0x638 = 1); otherwise plan → AddBuildingSite(plan) with the fixed check; at most one
  site per turn (0x747DE6..0x747E87).
- Pruning fn_43BD00 (step 2): each node (reading the next one first) with a null root, not available, or built and
  repaired → ToBeDeleted if the site is available.

##### Process and deletion

- Process (Standard) (0x43D8D0): pile +0x644 not available → +0x644 = 0.
- BuildingSite::ToBeDeleted (0x43B960): 2) out of g_game +0x205CAC; 3) out of each town of +0x205C84 that lists it
  (fn_73B990); the available builders (Villager::IsAvailable 0x751D50) to 163 moving out to Get2DRadius + 2
  (0x8AB478); 5) list emptied, +0x634 is NOT reset; 6) each scaffold of +0x20 → ToBeDeleted(0) (on a copy); 9)
  GameThing::ToBeDeleted (0x56FB70, 0x43BB97).
- **A site can outlive its building** (read 2026-11-19 in bw1-decomp): `MultiMapFixed::CreateBuildingSite` (Fixed.cpp:885)
  always makes a new StandardBuildingSite and sets the building's site to it, without checking for one already there;
  the script's built percentage (ScriptProperty.cpp:670-679) checks only `Town::IsInBuildingList`, and
  `Town::AddBuildingSite` (Town.cpp:1342-1365) checks nothing. The earlier site keeps the building as its
  `RootBuilding`, a raw pointer (BuildingSite.h:32), and once the building goes, nothing deletes that site. A destroyed
  abode (`MoveAbodeToPlannedAbodes`, Abode.cpp:699-713) and a built and repaired one (Abode.cpp:849-852) remove the
  town's site for it. What the original's save writes for such a site's freed root, and what its load does with it, is
  undetermined (the C writes the pointer as it stands).
  openblack: the same (`building_sites::Create` sets the building's link to the new site; the earlier one keeps the
  building as its root). Its save writes a gone root as none (`WriteBuildingSites.cpp`), and its load does not make a
  site whose building it did not make (`MakeBuildingSiteEntity`: "its building is not made"). Seen once, in the
  user's Land 3 save of 2026-11-14 (the base of `refs/story/evidence/rt_water_1119/`, object 40257: a standard site
  with no root, builders, scaffolds or pile, in no town's list), from play with no log; parked (2026-11-19).

#### Citadel building site (six piles)

CitadelBuildingSite (0x65C bytes, vtable 0x8C6CC0) is the citadel heart's site (CitadelHeart::CreateBuildingSite
0x468DC0, ctor 0x43D1E0): a BuildingSite whose own pile (+0x644 of a StandardBuildingSite) is not used. Instead it has
six wood piles 22 m out (CreatePilesOfWood 0x43D2A0), in +0x644..+0x658 Pot* [6] (slot i at
GetResourcePosAndYAngle(WOOD, i), 0x43D470).

- Where the piles are: CitadelBuildingSite::GetResourcePosAndYAngle (0x43D470): GetWorshipSiteAngle(index) − 1.1424
  (0x8C6DEC) and GetPosFromAngle(that, 22.0) from the root; it does not write the output angle.
  Citadel::GetWorshipSiteAngle (0x463610): the heart's Y angle (+0x30, vt +0x508) + slot × 2π/7 (0x8C836C = 0.897598).
- CreatePilesOfWood (0x43D2A0): an empty "Magic Wood" in each empty or unavailable slot (Pot::Create 0x43D303).
- GetResource (0x43D320): sum of the six JustGetResource with no IsAvailable test. AddResource (0x43D360): pos NULL →
  nothing; otherwise the nearest slot (with none, CreatePilesOfWood and again), JustAddResource of any type, and
  GetTown (0) +0x710 += what was added.
- RemoveResource (0x43D3F0): with an interface, BuildingSite::RemoveResource (0x43C530) on the pile nearest to
  IS->GetPos; without it the slots in order while any remains (0x43D410..0x43D422).
- GetPileWood (0x43D500): pos NULL → 0; otherwise the nearest slot with (float)(u32) distance strictly less than FLT_MAX
  (0x8C6B50); IsLinkedToThisBuildingSite (0x43D580) = one of +0x644[0..5].
- The slots are emptied only by Process 0x43D660 and RemovePotFromStructure 0x43D5B0. CitadelBuildingSite::Process 0x43D660 does for its six slots what the Standard one does for its pile (inferred: not reached,
  CitadelHeart::Process 0x4665A0 does not call MultiMapFixed::Process).
- CitadelBuildingSite::ToBeDeleted (0x43D220): for each slot SetMultiMapFixed(0) and, with wood and without g_game +0x14
  & 0x8000, Pot::SetupReaction (0x66D660), otherwise ToBeDeleted; SetPileWood(0) is a no-op (0x43D180) (the slots keep
  the piles).
- A citadel site's town: its GetTown (0x43C0B0) is the heart's `MultiMapFixed::GetTown` (0x4220A0), which is 0, so the
  site belongs to no town.

#### Workshop

<a id="workshop-details"></a>
##### The workshop object

The Workshop class of runblack.exe (Workshop.cpp 0x779190..0x77A720, 0xE8 bytes, vtable 0x99BB20; an Abode, 0xC4
bytes, plus +0xC4..+0xE7; spec dev\docs\collected\documentacion\edificios\workshop_scaffold_spec.md §1.1). Its fields:
+0xC4 the production countdown, +0xC8 the scaffolds waiting, +0xCC the "ghost scaffold" Game3DObject drawn on a
taken-away slot (Draw 0x51CBF0 / callback 0x51CA10), +0xD0 the wood pile, +0xD4 the ShowNeedsVisuals, +0xD8 the next
workshop in the town's list, +0xDC the three slot bytes, +0xE4 its scaffolds.

- It converts 2500 wood (GScaffoldInfo +0x6C WoodValue, global 0xD959D0, GetInfo 0x779A50) into a scaffold of value 1
  every 200 town turns (info +0x1AC TimeEachMobileObjectTakesToProduce); at most 3 waiting (literal `mov edx, 3` at
  0x779B05; info +0x1A8 is not read). GScaffoldInfo::GetInfo 0x779A50 returns the single global 0xD959D0 (static
  init 0x6E8310).
- Special points of its mesh: 4 the wood pile, 6 / 7 / 8 the slots, 9 the ShowNeeds icon (GetShowNeedsPos 0x77A638), 10
  the centre of the drop-off area.
- Workshop::Create (0x779590) (`new 0xE8`, line 0x82): ctor (0x779350) all to 0 (fn_779450);
  CallVirtualFunctionsForCreation (0x7793E0): +0xCC = Game3DObject::Create(0) (0x63ABB0) and a ShowNeedsVisuals
  (0x719D60) (GShowNeedsInfo 0xD99A74, an Object with a creation index); then Abode::CallVirtualFunctionsForCreation
  (0x403200); CreatePileWood (0x7795EA) after InsertMapObject (0x7795E2), so the pile enters the cells after the
  workshop.
- Workshop::CreatePileWood (0x779630): with +0xD0 null, Pot::Create at point 4 with 0 wood and last argument 0, so
  PotStructure +0x78 = workshop and +0x80 = 0 (no SetupReaction on creation; the Standard site passes 1). Its player:
  `Pot::Create` makes the MagicWood (0x600E20) with none (0x66CF92), which it takes as the neutral player (+0xB4,
  0x600E8A), and `MagicWood::GetPlayer` 0x600DA0 answers that, never the workshop's.
- fn_779690 (0x779690): WOOD with a 3D object and point 4 → that point (altitude above the ground kept) and its angle;
  otherwise the workshop's position and angle 0.
- Workshop::MakeFunctional (0x7797B0): after Abode::MakeFunctional, with a town the pulse and Town::AddWorkshop
  (0x740180) (at the head if not there: +0xD8, +0x74C, +0x750++). Town::RemoveWorkshop (0x7401D0) (+0x750--, +0xD8 = 0)
  from DeleteDependancys 0x779509 and RemoveStructureFromTown 0x739B12.
- Workshop::DeleteDependancys (0x7794F0): RemoveWorkshop; each of its own scaffolds loses its owner (+0x58 = 0 if
  available) and all its nodes, without touching +0xC8 or the slots (literal).
- Workshop::ToBeDeleted (0x779480): DeleteDependancys; the pile SetMultiMapFixed(0) (Pot 0x55D570) and ToBeDeleted: its
  wood is lost (no pick-up reaction); the ShowNeedsVisuals ToBeDeleted and +0xD4 = 0.

##### Making scaffolds

- Workshop::Process (0x7797F0): functional → --(+0xC4) and at 0 FinishScaffold (fn_779910); otherwise, with room and
  wood ≥ WoodValue → StartScaffold (fn_7798A0); then only the head scaffold (Scaffold +0x98 is only written by the
  ctor, to 0) is released if it is no longer adjustable (fn_6EAA40 → RemoveFromWorkshop 0x6E9200); ShowNeeds +0x5C =
  GetVisualWoodDesire with no null test (fn_719E80); at the end Abode::Process (the workshop's site has an empty
  Process 0x43DBA0).
- StartScaffold fn_7798A0: RemoveResource(WOOD, WoodValue) (from the pile and the mirror), +0xC4 = ftol(200.0),
  SoundTag::Create(this, 0x4A, 0, 2, −1, 0, 1, 1, 0) (0x71E840) (work loop of the InGame bank).
- FinishScaffold fn_779910: first free slot (fn_779610); Scaffold::Create(pos of the point, GScaffoldInfo, GetTown,
  this, the point's Y angle, 1.0) (fn_6E8460); SetScaffoldValue(1) (0x6E9D40); AddScaffold; the scaffold's slot bits;
  slot byte = 2; G_ScaffoldReady 150 (0x779A03) at the workshop; always +0xC4 = 0 and SoundTag::Remove(this, 0x4A, 1)
  (0x71EBE0).
- GetSpaceInStore (0x779AF0) = 3 − (+0xC4 != 0) − +0xC8 (signed).
- GetVisualWoodDesire (0x779B90) = 1 − min((wood + 0.0001) / (WoodValue + 0.0001), 1) (0x8BF518 = 0.0001);
  GetDesireToBeSupplied (0x779B60) = room != 0 or GetVisualWoodDesire > 0 ? 1 : 0.
- fn_779B20 (tooltip over the workshop, GInterface::CalculateOverObject 0x5CA1E8): room > 0 ? WoodValue × room − wood
  (uint32 that wraps around, literal) : 0.

##### Wood in and out

- Workshop::AddResource (0x779E00): n == 0 → 0; pulse if it had none of that type; WOOD: with no pile it creates one,
  available pile → JustAddResource; then DoResourceAdding with status 0 (only JustAddResource 0x404D40: +0xBC[type] +=
  added; no desire, alignment, belief or mimicry). The pile is magic wood (never clipped) and a pot's amount is 32 bits,
  so a workshop's wood has no limit. ✅ openblack: `workshops::AddResource`, with `Pot::amount` 32 bits (test
  `BuildingSitesTest.AFinishedWorkshopsWoodHasNoLimit`).
- Workshop::RemoveResource (0x779EC0): WOOD with a pile → JustRemoveResource and DoResourceRemoving(WOOD, r, status);
  otherwise DoResourceRemoving(type, n); there is no redirection to a site (Abode's 0x404F1A is not called).
- PotStructure::RemoveResource (0x66EE10) on the workshop's pile: over = CalulateAmountOverMaximum (MultiMapFixed
  0x4015D0 = 0); r = JustRemoveResource (the pile stays even if emptied, 0x66D9D3); r != 0 → the workshop's
  DoResourceRemoving; r < n → r += the workshop's RemoveResource(n − r).
- Workshop::IsResourceStore (0x77A650) = MultiMapFixed 0x52F1F0 (WOOD with a site) || WOOD || ANY (−2).
  Workshop::RemovePotFromStructure (0x779750): DoResourceRemoving(the pile's type and amount) and +0xD0 = 0, then
  MultiMapFixed::RemovePotFromStructure (0x52F160).
- WorkshopBuildingSite: AddResource (0x43DB20) and RemoveResource (0x43DB60) go to the root (Workshop 0x779E00 /
  0x779EC0); GetPileWood (0x43D9B0) = root workshop ? +0xD0 : 0; GetResourcePosAndYAngle (0x43DA80); CreatePileWood
  (0x43D9F0) creates a pile whose +0x78 is the workshop and then SetPileWood (no-op 0x43D9E0) leaves +0xD0 null.
- Town::GetBestWorkshop(pos, useDesire, onlyFunctional) (0x740250): best = 0; v = GetDistanceModifier(distance, 500) ×
  (useDesire ? GetDesireToBeSupplied : 1), strictly greater and (not onlyFunctional or functional); callers
  CheckSatisfySupplyWorkshop 0x7593BE, ArrivesAtStoragePitForWorkshopMaterials 0x7594A0 (state 211) and
  ArrivesAtWorkshopForDropOff 0x759542 (state 210), all (pos, 1, 1).

##### Slots and snapping

- The workshop slot of a scaffold is its +0x88 bits 6-7: (+0x88 >> 6) & 3 (0x779CDD..0x779CE8, 0x77A616..0x77A61F,
  0x6EA910); 0 for anything that is not a scaffold. It is written as +0x88 = (+0x88 & 0xFF3F) | (slot & 3) << 6
  (0x779981..0x7799A5, 0x77A4E9..0x77A503, the split 0x6EA030..0x6EA058).
- IsPosWithinScaffoldAreas (0x77A3A0): distance ≤ 50 (0x8C6CA4) and (IsCloseToEP(10, p, 10) | IsCloseToEP(6 / 7 / 8, p,
  5)), all four evaluated. IsCloseToEP (0x77A420): distance to the point < r (with no point, (0, 0, 0)).
- Town::IsScaffoldAwayFromWorkshops (0x740300) (ProcessInHand 0x6E874C, ChoosePlan 0x6E8D34, TryToBuildPlannedBuilding
  0x6E909B); Town::CheckScaffoldSnapToPoint (0x740340) (Scaffold::EndPhysics 0x6E87D1): CheckSnapToPoint of all
  workshops, results ORed.
- CheckSnapToPoint (0x77A480): within 2 m (0x40000000) of point 6, 7 or 8 (all three evaluated); from another owner
  with no room → nothing; otherwise RemoveFromWorkshop, AddScaffold, owner = this, slot = first free & 3; then snapping
  fn_77A530. It reads and writes the scaffold's owner (MobileObject +0x58): Workshop::CheckSnapToPoint 0x77A4C0..0x77A4F6, as
  DeleteDependancys does at 0x77950E..0x779573.
- Snapping fn_77A530: the slot's point (0 → 6, 1 → 7, 2 and 3 → 8); RemoveMapObject, altitude 0, SetPos, SetXYZAngles
  with the point's GetYXZ angles (the Transform's scale is kept), InsertMapObject, slot byte = 2; with no point (0, 0)
  and angles 0.
- AddScaffold fn_779C10: node at the head, +0xE4++, +0xC8++ always (no duplicate test). RemoveScaffold fn_779C60 (only
  from Scaffold::RemoveFromWorkshop 0x6E923E): if it is there, nodes removed, +0xC8--, slot = 0; with +0xC8 == 2 and a
  town, the pulse.
- fn_779610: first slot with byte 0, otherwise 0 (literal: 0 even if occupied); fn_779A60: point 6 + slot (any other
  value is passed as-is), x / z and altitude 0; fn_779D30: slot < 3 → 0; ScaffoldMoved (0x77A610)
  (InterfaceSetInMagicHand 0x6E975A, InitialisePhysics 0x6EA87D): slot = 1 (reserved);
  Scaffold::CanBecomeAPhysicsObject (0x6EA910) reads +0xDC + slot == 2.
- The byte +0xDF (padding after the three slots) receives the write of a slot value of 3 (0x779CEB / 0x77A5FD /
  0x77A622).

##### The needs sign

- ShowNeeds.cpp: ShowNeedsVisuals 0x719D60..0x71A230, GShowNeedsInfo 0xD99738, 4 rows of 0x114 bytes; the workshop's
  row is 3, 0xD99A74, pushed by Workshop::CallVirtualFunctionsForCreation 0x779420. The ShowNeedsVisuals is an Object
  (the next creation index) that copies its owner's MapCoords as they are (Object::Object 0x636547..0x63658D);
  CallVirtualFunctionsForCreation 0x719E00 gives it the info's mesh, +0x54 = 0 and SetScale(1); SetDesire fn_00719E80
  writes +0x5C; ShowNeedsVisuals::ToBeDeleted 0x719DD0 runs from its owner's ToBeDeleted.
- The sign is drawn by Workshop::Draw (0x51CC41..0x51CC67) only while the workshop is functional and not on fire
  (FireEffect::IsOnFire 0x730360) → fn_00719E90: with the desire not above ShowNeedGreater (+0x10C) the height Zoomer is
  set to the desire and nothing is drawn (0x719EB0..0x719EC1, 0x71A16C..0x71A19F); otherwise, every frame,
  SetDestinationWithSpeedAndTime(min(desire, MaxNeedValue) / MaxNeedValue, 0, 1.0) (fn_0071A200, 0x719ED0..0x719EEB),
  the Zoomer advanced inline by the frame ms × 0.001 (0x719EF0..0x719F77, its own sum order, not Zoomer::Update
  0x442720's), height = value × MaxHieght (+0x110) (0x719F7E..0x719F90).
- Where the sign stands: the owner's GetShowNeedsPos (vt +0xE4; Workshop 0x77A630 = GetSpecialPos(9) 0x63B060) with
  the height as its altitude (GetAltitude 0x803090 is computed and dropped, 0x719FBF), turned to face the camera
  (atan2(dz, dx) + π/2, 0x8C78D8, 0x719FC1..0x71A02A), LH3DObject::SetPosition(point, yaw, 1.0) 0x423140 (0x71A051).
  Below L = (MaxNeedValue − ShowNeedGreater) × 0.2 the 3×3 is scaled for the draw only by (value − ShowNeedGreater) /
  (L − ShowNeedGreater) (0x71A056..0x71A0E4, restored at 0x71A116).

#### Scaffolds: choosing the building and the wonder's power

##### The building a scaffold chooses

- Town::GetNewPlannedBuilding (0x73D980): best = 0; abode numbers 0..15 (or only `limit`); the scale is reloaded each
  iteration; tribe = GetTribe +0x10, for the WONDER (10) the scaffold's if not −1 and scale WonderScale(pos)
  (fn_73DC40); info GAbodeInfo::Find; skipped if ScaffoldsRequired is 0 or greater than n (unsigned) or, without force,
  if the position does not suit its mesh (IsSuitableForFixed 0x603DC0, 0x73DA34); the strictly greater
  GetDesireToBeBuilt wins. It does not write the scaffold's +0x14 MapCoords.
- fn_73D8D0 uses GameFloatRand(2π) (Town.cpp 0xB31) and π/4 (0x8C6C9C).
- Town::TryToCreateNewBuildingAt (fn_73D8D0, the scaffold's choice of a building in a town): a = GameFloatRand(2π); up
  to 8 tries (0x73D90E..0x73D95B) of GetNewPlannedBuilding(out, pos, &a, 1.0, n, under, tribe, limit, force): the first
  above 0 (`fcomp 0; test ah, 0x41; je` 0x73D93F) returns 1, the plan at that angle; otherwise a = a + π/4 stored
  as a float (0x73D941..0x73D957); none of the eight returns 0.

##### The wonder's power

- Town::GetWonderPower (0x73DAF0): raw = GetRawDesire(14); r = 15 × raw if > 15, otherwise 15 (also NaN); sums
  GetTownArtifactValue (vt +0xC8) + GetImpressiveValue (vt +0x66C) × 0.1 of the objects (fixed and then mobile) at
  distance < r; result ≥ 0.25 (0x8AB3D4); constants 15.0 (0x8C2C40) and 0.1 (0x8AC404).
- Literal in GetWonderPower: GetFirstIterator (0x6034D0) is always called on `pos` (0x73DB67) and not on the copy the
  spiral moves, so the same cell is walked n times (0x73DBF7..0x73DC04).

<a id="wonder-details"></a>
##### The wonder object

- The Wonder class of runblack.exe (Wonder.cpp, 0xC8 bytes, vtable 0x8DF96C; an Abode, 0xC4 bytes, plus +0xC4; spec
  dev\docs\collected\documentacion\edificios\workshop_scaffold_spec.md §3).
- Wonder::Create (0x778E80) (`new 0xC8`): ctor 0x778E00 (SetToZero 0x779060), SetPower(fifth argument, inferred: the
  scale) (0x778ECB..0x778ED0), CallVirtualFunctionsForCreation (0x779160), built → AddToPlayer (0x778EE1..0x778EF3): a
  script wonder counts at once, a plan one from Built.
- +0xC4 power: SetToZero 0x779060 (the ctor 0x778E00) = 0; Wonder::SetPower (0x779070, vt +0x8C8) = +0xC4 (Create
  0x778ED0 passes the script's scale, Scaffold::TryToBuildPlannedBuilding passes Town::GetWonderPower); GetPower inline
  fn_779030. Saved after the Abode's (Save 0x779080 / Load 0x7790F0).
- AddToPlayer (0x778FC0): with a player, tribe (GetTribe 0x779040 = &GTribeInfo[info +0x158]) and built, GPlayer
  +0xB8[tribe] += power; RemoveFromPlayer (0x778F50) subtracts it. The player is Abode::GetPlayer (0x405F70): the
  town's, else GameThing::GetPlayer (0x570130), the neutral player, so a wonder with no town counts for the neutral
  player (openblack's `wonders::AddToPlayer` too, from 2026-11-03; [towns](../beings/towns.md)).
- Wonder::Built (0x778F30) = Abode::Built and then AddToPlayer; DeleteDependancys (0x778E60) (ToBeDeleted 0x778E40) =
  RemoveFromPlayer and Abode::DeleteDependancys; MakeFunctional 0x778F20 = `jmp Abode::MakeFunctional`.

##### The wonder's model and its draw

- The wonder's mesh is its info row's, as for every abode: Wonder has no GetMesh of its own (vtable +0x608 is
  Abode::GetMesh 0x404AA0 = info vt +0x2C), and GAbodeInfo::GetMesh 0x401240 returns the row's +0x15C (the mesh,
  right after the tribe +0x158), an index into the meshes of `Data\AllMeshes.g3d`. The rows in `info.dat` (each tribe's
  ABODE_WONDER, abode number 10): Celtic 91, African 122, Aztec 72, Japanese 146, Indian 59, Egyptian 122, Greek 136,
  Norse 217, Tibetan 248 (the African row uses the same mesh as the Egyptian one). Wonder::Get3DType 0x779190 reads
  the row's tribe (+0x158), and `cmp eax,7; ja` returns 1 (morphable) for any tribe above 7 compared unsigned, so for
  Tibetan (8) and for no tribe (-1) too; tribes 0..7 go through the jump table at 0x7791B0, which gives 1 for Celtic,
  Japanese, Indian and Norse and 0 for African, Aztec, Egyptian and Greek (the frozen exe's bytes, xref note #1334).
- Every wonder model (like every house) carries a wooden scaffold as a status-1 sub-mesh beside its status-0 model
  and a physics sub-mesh: mesh 91 has sub-mesh 1 (status 1, a TexturedChroma ring of 126 triangles up to 10.8 units
  high, wider than the model), 2 (physics) and 3 (status 0, the stone ring, 420 triangles, 7.5 high); the other
  wonders split the same way (packtool + l3dtool on the frozen data). The whole draw shows only status 0 (the scaffold
  never shows on a built wonder); the partly built draw (`DrawPartialyBuilt`, [Physics](../physics/physics.md)) shows status 0
  cut at the build plane and the highest status as the scaffold, risen from the ground below 20 %, whole up to 80 %,
  then cut from the top. Nothing is drawn at 0 % (`DrawBuilding` 0x517FE0) and a planned abode draws nothing
  (PlannedMultiMapFixed::Draw is empty). So a wonder site early in its build shows mostly the wooden scaffold: that is
  the original's draw, not a wrong mesh.
- The heights the Celtic wonder's draw is cut at (mesh 91, scale 1): the cut's "half" is the mesh's bounding box
  size.y (`LH3DMesh` +0x28), which `LH3DMesh::ComputeBoundingBox` (0x8081B0) makes half the y extent of every vertex of
  every sub-mesh, scaffold and physics included (`LH3DSubMesh::ComputeBoundingBox` 0x87FB20 has no filter), so
  (10.797 + 0.002)/2 = 5.3999. The stone is cut at 10.8·pct and is 7.45 high, so it stands whole from pct ≈ 0.69;
  above 0.8 the scaffold is cut at 10.8·(1 − 5·(pct − 0.8)), 5.40 at 0.9. The scaffold (read from the frozen data) is
  an outer cage at most 4.73 high (radius 14–17), spars over the inner stones up to 6.3 and a middle mast to 10.8, so
  at 0.9 only the mast and the inner spars go and the outer cage stays whole: the testbed's
  `examples.wonder_built_90` shot is the original's draw.

##### Script commands on a scaffold

- `SET_SCAFFOLD_PROPERTIES` (`GScript::SetScaffoldProperties` 0x6FEAB0): POP destroy (ebx), size (a float), type
  (stored raw), the object; none → "Object no longer valid!" (0xC0DA90); not IsScaffold (vt +0x49C) → "Thing must be
  scaffold" (0xC0DA78) and nothing (the next test 0x6FEB4A fails). Then (0x6FEB54..0x6FEB82): +0x90 = type,
  `SetScaffoldValue(ftol(size))`, flags bit 0x800 = destroy & 1 (0x6FEB74..0x6FEB82).
  ✅ The type is the script's whole number, never a float's bits: the compiled statement pushes it as an int
  immediate (beginland2's GiveScaffold, `challenge.chl` instruction 76601 `PUSH int 12`, then 76602 `PUSH float 5.0`,
  76603 `PUSH bool 0`, 76604 `SYS 363`; Scaffold2 7 / 3.0 at 77129, Scaffold3 4 / 2.0 at 77156), and
  `ScriptLibraryR.dll` keeps a slot's raw 32 bits with its type apart: PUSH immediate (opcode 2, 0x10008B40 →
  0x10008AC0) stores the instruction's data as it is, and the exported POP (0x10002760 → 0x10008B00) that
  `ScriptDLL::POP` 0x6F6BC0 calls gives them back unconverted (read with capstone, 2026-11-02). openblack's
  `SetScaffoldProperties` (`src/CHLApi.cpp`) takes the popped whole number as it is, and its VM pushes an
  immediate's data raw (`LHVM::Opcode02Push`): the same.
- `SET_ACTIVE` on a scaffold (vt +0x49C, 0x6FD7A1..0x6FD7B7): active → `ForceBuildBuilding(0)` 0x6E8860; inactive:
  nothing. ForceBuildBuilding(player) 0x6E8860: BuildBuilding(player, 1) -> SetPhantomMeshAndPosition and +0x94 = turn
  (callers Abode::DestroyedByEffect 0x404031, GScript::SetActive 0x6FD7B7).

#### Citadel plan

- CREATE_PLANNED_CITADEL (handler 0x715E91) → PlannedTownCitadelHeart ctor 0x467DD0(pos, heartInfo, town, angle,
  scale): PlannedMultiMapFixed ctor 0x648780 (+0x14 pos, +0x28 angle, +0x2C scale, +0x30 = 0, +0x38 = 0, +0x3C the
  creation turn, +0x40 info, +0x44 = 0), vtable 0x8C9D4C, +0x48 = town; with a town Town::AddPlanned 0x73D080, at the
  tail of the town's list. It is only a plan: not drawn, not in the map cells, no land flattening, no creation index.
  `heartInfo` is the script's N3: 0xC5E270 + N3 x 0x158.
- PlannedTownCitadelHeart::CreatePlanned 0x467EA0 (vt +0x500): fn_4695E0(info, &+0x14, +0x28 angle, GetScale vt
  +0x120) 0x467EC8 = MapCoords::IsSuitableForFixed(info vt +0x2C GetMesh 0x464370 (= info +0x124), angle, scale)
  0x6038B0 != 0 (`neg; sbb; neg`), the heart info's IsOkToCreateAtPos; null if not, otherwise vt +0x504 (0x467EDA).
- PlannedTownCitadelHeart::CreatePlannedNoFixedCheck 0x467EF0 (vt +0x504), returning the heart or null:
  1. player = +0x48->GetPlayer (town vt +0x1C, 0x467EFB; +0x48 used without a NULL check, 0x467EF5); none -> 0
     (0x467F02), and the plan survives.
  2. citadel = player +0xA48 (0x467F08); none -> `new 0x80` (CitadelHeart.cpp line 0x714) Citadel ctor
     0x462B10(&+0x14, GCitadelInfo 0xC5E1E8, player): made with the heart below.
  3. CitadelHeart::Create(&+0x14, +0x40, citadel, +0x28 angle, GetScale, life, 1) 0x464E20 (0x467F72), under
     construction at 0 %; none -> 0.
  4. heart +0x94 = +0x48, the plan's town (0x467F83).
  5. +0x30 -> heart +0x58 |= 4 (0x467F90: a rebuild plan's site is a repair site).
  6. PostCreatePlanned 0x648C50 (0x467F99): heart +0x64 = plan +0x38 (footpaths); plan->GetTown() (GameThing
     0x56FF10 = 0): no Town::CheckWhenNewBuildingCreated.
  7. plan->ToBeDeleted(0) (vt +0xC 0x467E80 -> Town::RemovePlanned, 0x467FA5).
- CitadelHeart::Create 0x464E20(pos, info, citadel, angle, scale, life, underConstruction): the heart (ctor 0x4649B0
  over CitadelPart 0x4693F0 over MultiMapFixed 0x52E1E0), its CallVirtualFunctionsForCreation 0x4675A0 and, at
  life >= 1 (fcomp 1.0; test ah, 1; jne), fn_464F50(citadel, 0): CREATE_CITADEL; never in the conversion of a plan.
  With `citadel` null the player's citadel is made with this heart.
- CitadelPart ctor 0x4693F0: +0x80 = citadel (0x469443), SetLife(info +0x128 StartLife) (0x469452), +0x7C = info
  +0x11C, the part at the head of citadel +0x4C. Citadel ctor 0x462B10 when the player has none (from 0x467F3D); the
  heart ctor 0x4649F9..0x464A4D makes it the citadel's heart (+0x30) when it has none, and +0x6C its influence
  (InfluenceSources' CitadelInfluence). Heart +0x94 = the plan's town; InsertMapObject (0x46776C) puts it in the map
  cells.

#### Placement and town area

- Town::SetTownArea (0x73AAF0): min = 0x7FFFFFFF, max = 0 (0x73AB00..0x73AB1B); fn_73AC90 for each abode (+0x754) and
  each field (+0x780); only called by AddStructureToTown (0x739A0A) and RemoveStructureFromTown (0x739BB6).
- fn_73AC90 (0x73AC90): the object's GetRadius (vt +0x60: Object 0x638110 → Get2DRadius) around its +0x14 in metres (x
  × 10 × 2⁻¹⁶, no height); below the minimum → min = ftol(v × 65536 / 10); z with +0x72C / +0x738.
- The Abode ctor calls AddStructureToTown (0x4013BB → 0x7399A0) before its 3D object exists (+0x40 = 0, 0x63657B), so
  Get2DRadius (Object 0x638180) gives 0 (0x6381E9): the newcomer counts as a point.
- The Field ctor puts the field at the head of +0x780 and calls fn_0073AC90 with its own radius 5.0 (Get2DRadius
  0x528E80) (0x527E64..0x527E82); it stores the GFieldTypeInfo in +0x120 (0x527E23) and GameRand(10) in +0x11C
  (0x527E90).
- SetTownArea also computes a camera point at +0x598 from +0x740 (or the storage pit, or the centre of the rectangle)
  with GCamera::SetPointFromPointDistanceHeadingAndPitch (0x442810); only Town::Save / Load read it (0x73ED70 /
  0x73F490) (0x73AB5C..0x73AC7F).
- fn_0073AE10 (0x73AE10): centre of the rectangle x = ftol((maxX × 10 / 65536 + minX × 10 / 65536) × 0.5 × 65536 /
  10), z with +0x738 / +0x72C, altitude 0 (constants 0x999AA0, 0x8AC41C, 0x8AA3B4, 0x8AC408).
- Town::AsssignTownFeature (0x73EAC0) (at the end of GSetup::LoadMapFeatures 0x71813D): MakeScenicForest (0x741B40)
  for each town (newest first) at the centre of the rectangle (0x741B8C), and in a second pass AssignForestsToTown
  (0x73EB00).
- MapCoords::IsSuitableForFixed (0x6038B0) → fn_604020: uses the static Game3DObject g_tmp (0xD38330) with mesh, angle
  and scale; with no mesh 0 (0x603B10); walks the cells of the NewCollideDescriptor (GetNext 0x46AD80 stops at a cell
  outside the map and ends with 1).
- In each cell: the POSITION's cell in 0..0x1FF, with a block and not water (lc +6 & 0x10); no MultiMapFixed of the
  fixed list (+0x24 & 2 and IsSolidToNewAbode vt +0x7D8) with d < R_obj + scale × max(+0x24, +0x2C) (strict)
  (0x6040A9..0x604170).
- The variant (Game3DObject*, angle, scale, under) (0x603DC0) also rejects the coastline (lc +6 & 0x20,
  MapCoords::IsCoastal 0x6036A0) (0x603F16..0x603F75) and does not count `under` as an obstacle (0x603F96); it is used
  by the scaffolds (0x6E8E37, 0x6E873C, 0x6E9118) and GetNewPlannedBuilding (0x73DA34).
- IsSuitableForFixedAbodeInTown only acts with a town (0x603865); GetNearestTown(&near, &dist, excluded = town, tribe =
  −1) by octagonal cell distance (0x60387B); code 1 → 0xE, which IsOkToCreateAtPos (0x404B10) turns into "accepted"
  (`neg; sbb; neg` 0x404B2E..0x404B32).

#### Script buildings

Complements "Converting" above.

- Abode::Init (0x403130) does the MakeFunctional of a whole abode (the script one); a plan one does it in Built.
- StoragePit::MakeFunctional (0x732F30) → SetStoragePit: the last one wins; Creche::MakeFunctional (0x50AB50): +0x744 =
  this only if null (the first one wins, 0x50AB72).
- Abode::Create (0x402E20) calls CreateAbodeSurroundingObjects (0x403E00) last (0x40308E, after Init 0x403087): the
  "did you know?" sign and the lantern.
- Abode::GetNewEp 0x403590 takes the first entrance point of a type from the NewEP block (flag ContainsNewEP; ABODE_EPP
  type and position, in block order).
- TownCentre::MakeFunctional (0x743E80): the town's +0x9A4 = this if still null (like CREATE_TOWN_CENTRE 0x71577C)
  (0x743EAB), and CreateTotemIfNecessary (0x743DA0) → TotemStatue::Create (0x737CC0).
- Totem: the tribe's pedestal (GTotemStatueInfo, table 0xDA1D18 by Abode::GetTribeType) at the centre's special point 6
  (TownCentre::GetTotemPos 0x743F20, through its full matrix), with its Y angle and scale (0x737B20) and the icon on
  top; it rises with the morphed centre: (H(p) − H(pos)) + p.y (GetExtraPos 0x80FF20, IsStaticMorphable 0x81002E,
  0x8100B7..0x8100D0); it faces the worship site (AddToPlayer 0x738130) and carries the creature's icon
  (SetPlayersCreature 0x7381C0).
- The totem's life is its town centre's: `ReduceLife` 0x737C90 and `IncreaseLife` 0x737C60 pass the call on to the
  centre (+0x7C, vt +0x5B8 / +0x5BC, every argument), and only without a centre act on the totem itself
  (MultiMapFixed's 0x52F5E0, Object's 0x637870). It takes no effect: `IsEffectReceiver` 0x561130 = 0.

#### Graveyard

- Graveyard.cpp 0x595CB0..0x595FB0; the dead in +0xC4 are saved by Graveyard::Save (0x595EE0).
- Town::SetGraveyard fn_0073D690: +0x748 = g only if +0x748 is null or g is null: the first functional one stays
  (0x73D69C..0x73D6A2).
- AddDead fn_00595E50: requires a town and IsFunctional and (float) +0xC4 < 50 (0x8C6CA4); the 0.18 factor is at
  0x9003E0; the stage goes to LH3DObject +4 bits 21..23 through vt +0x1D8 (fn_007F9C40), so stage 8 shows as 0
  (0x595E58..0x595EC5).

#### The graves on the model

- LH3DObject vt +0x1DC (fn_007F9C60, `shr 0x15; and 7`) reads that status back. Every object draw (fn_0080C050 and
  the other callers of vt +0x1DC) keeps it in [0xFA93C0]; the submesh loop (sub_807720 0x8077CB..0x8077D9) skips a
  submesh whose status (its flags' bits 4..9) is **above** it. So an object draws every submesh whose status is no more
  than its own; vt +0x1D8 has one caller (`Graveyard::ProcessNewDeath`), so only a graveyard has a status above 0, and
  its graves (the parts with status 1 to 9) appear as its burials make them. The scaffold part (status 10) is never
  shown by it.
- No other object gets a status (checked over the whole code of the exe): the setter fn_007F9C40 (`and 0xFF1FFFFF`
  at 0x7F9C49, then `or` of the stage shifted by 0x15) is the only code that writes bits 21..23 of +4 (no other
  `and 0xFF1FFFFF`, no `or` of 0x200000..0xE00000 and no other `shl 0x15` into that field); it is reached only
  through vt +0x1D8, and `call [reg+0x1D8]` has one site in the exe, 0x595EC5 in `Graveyard::ProcessNewDeath`. So the
  parts with a status above 0 of every other model (the scaffold part, status 10, among them) are never drawn, and a
  building going up is drawn as its model cut at the height reached (the partial build), not by status. openblack
  does the same: its common draw takes only the status 0 parts, and only a graveyard fills `objectStatuses`.
- The draw side read too (2026-11-14, xref over the frozen exe): the drawn status (0xFA93C0) has 50 writers; 45 store
  the object's own status (each right after `call [reg+0x1DC]`, and every 3D object class's slot 0x1DC is the one
  getter fn_007F9C60), and the other five store 0 (`xor` just before): the physics-only draw, `DrawPartialyBuilt`, the
  two special-light draws and the high-detail villager's draw. So no model but a graveyard's shows parts by status.
- openblack (2dcfc5741): `graphics::mesh_status` (`ShownBy`, `Drawn`); `RenderingSystem` keeps a graveyard's non-zero
  stage by instance row (`RenderContext::objectStatuses`), and the main draw draws that row once more with the parts
  1..stage (`L3DMeshSubmitDesc::statusParts`) right after its batch, before the shadows over it. The View menu's
  "Graves" switch (on, as the original) turns them off. 🔍 The static shadow keeps only the status 0 parts (its draw is
  not read), and a Z-sorted graveyard mesh (queued draw) would not get the parts: no graveyard mesh is Z-sorted as far as
  known.
- Graveyard::MakeFunctional (0x595E00): after Abode::MakeFunctional, with a town without a graveyard SetGraveyard(this)
  and AddDead (literal: it counts one dead) (0x595E0C..0x595E3A).
- Graveyard::DeleteDependancys (0x595CE0) (from ToBeDeleted 0x595CB0): if the town has it as graveyard, it searches
  +0x754 for the first other functional abode whose ABODE_TYPE has bit 2 or bit 9 (`test 0x204`, so any civic one,
  e.g. the storage pit, passes) and does SetGraveyard(0), SetGraveyard(found or 0); then Abode::DeleteDependancys
  (0x403F00) (0x595D05..0x595D59).

### Scaffold details

#### The scaffold object

Scaffold (MobileObject, 0x9C bytes, vtable 0x8E552C, Scaffold.cpp of runblack.exe), its own part +0x58..+0x98 (spec
dev\docs\collected\documentacion\edificios\workshop_scaffold_spec.md §2.1, §4.1). Its fields:

| Offset | What it holds |
|---|---|
| +0x14 | MapCoords: the scaffold's position at CreateNoInit and at TryToBuildPlannedBuilding's SetPos 0x6E9137 |
| +0x50 | the object's scale, which is the scaffold's value (how many scaffolds it stands for) |
| +0x58 | MobileObject::object: the owner Workshop (RemoveFromWorkshop 0x6E9200 dynamic_casts it), or null |
| +0x68 | the BuildingSite it belongs to (BuildingSite::AddScaffold 0x43BF18; cleared 0x6E83F1, 0x6E9636), or null |
| +0x6C | the current plan (what the phantom shows; SetPlannedAbode 0x6EA9F0), or a null pointer |
| +0x70 | the newest candidate plan |
| +0x74 | Game3DObject (type 1, CallVirtualFunctionsForCreation 0x6E855D): the phantom building; its mesh is set by vt +0xF4 SetMesh in SetPlannedAbode / SetPhantomMeshAndPosition and read by vt +0xF8 in ProcessInHand 0x6E871B; 0 = no mesh. Drawn by Scaffold::Draw 0x6EA5C0 |
| +0x78 | the cross-fade timer |
| +0x7C | the GPlayer who holds / dropped it (InterfaceSetInMagicHand 0x6E9704; 0 at EndPhysics 0x6E8827) |
| +0x80 | the phantom's rotation |
| +0x84 | the plan's scale shown |
| +0x88 | the flags (uint16, below) |
| +0x8C | Town* (GetTown 0x55E120): Create's argument 3, GetCombinedTown fn_6E8F50 |
| +0x90 | the type (SET_SCAFFOLD_PROPERTIES; −1 for a new one, fn_6E8500) |
| +0x94 | the game turn when it was placed (EndPhysics 0x6E883A, ForceBuildBuilding 0x6E8886); 0 while held (InterfaceSetInMagicHand 0x6E9707) and for a new one (fn_6E8500) |
| +0x98 | 0, written only by the ctor 0x6E83B3; Workshop::Process reads it as "next" |

- The value: fn_6E9D10 = ftol((GetScale() - 0.5f) * 5.0f + 0.5f) ([0x8AA3B4] = 0.5, [0x8DAD58] = 5.0), the scaffolds
  it stands for; SetScaffoldValue(n) 0x6E9D40 = SetScale(float(n) * 0.2f + 0.5f) ([0x8AB244] = 0.2).
- The +0x88 flags:
  - bit 0: the cross-fade phase (UpdatePhantomBuildingPointers 0x6E8B20, ProcessInHand step 3);
  - bit 1: the hover test was done this hand turn (ProcessInHand 0x6E86CF / 0x6E86DE);
  - bits 2..5: the "no building here" feedback counter (ProcessInHand 0x6E8581..0x6E8595 and 0x6E86C0);
  - bits 6-7: the workshop slot (see [Slots and snapping](#slots-and-snapping));
  - bit 8: the plan founds a new town (ChoosePlan fn_6E8D20 town-less branch; BuildBuilding 0x6E92A2);
  - bit 9: no phantom rotation (ProcessInHand 0x6E85A3, 0x6E8639): set only by a script's SET_PROPERTY ANGLE
    (0x70E8E3, with +0x80 the angle given; [Properties and flags](../scripts/script-commands.md#properties-and-flags)),
    and never cleared;
  - bit 10: dropped gently (InitialisePhysicsFromHand 0x6EA8D2..0x6EA903: PhysicsObject::Landed && !dontReplant);
    cleared by EndPhysics 0x6E8840;
  - bit 11: SET_SCAFFOLD_PROPERTIES' destroy (0x6FEB74..0x6FEB82): DestroyThingsInWay when it leaves the hand, and the
    `force` of BuildBuilding / ChoosePlanForScaffold ((flags >> 11) & 1).
- The cross-fade timer starts at 0x190 (ProcessInHand 0x6E8654, UpdatePhantomBuildingPointers) and steps by 0x64 per
  hand turn (0x6E85E5).
- Constants: [0x8AB210] = 0x40C90FDB (2 pi): ProcessInHand's phantom rotation wrap (0x6E85BF); [0x8C78D8] = 0x3FC90FDB
  (pi / 2): the tap split's quarter turns (0x6E9EFA), GameRand(4) (Scaffold.cpp line 0x38C); [0x8C6C9C] = 0x3F490FDB
  (pi / 4): ChoosePlan's town-centre angles (0x6E8E48).

#### Creation

- Scaffold::Create(pos, info, town, owner, yAngle, scale) fn_6E8460: `new 0x9C` (Scaffold.cpp line 0x42), the ctor
  fn_6E8390 (MobileObject(pos, info, owner, yAngle, scale) 0x606E40 with the owner workshop as its object +0x58,
  fn_6E8500: +0x90 = -1), +0x8C = town, CallVirtualFunctionsForCreation 0x6E8540 (the map cells; the phantom +0x74).
  The info is always the global GScaffoldInfo 0xD959D0. Registers the class's tap handler once (RegisterTapHandler).
  Everything an object reads of its info comes from that row (2026-11-14, read from the frozen `Scripts\info.dat`):
  the row "Scaffold" (type 20, MOBILE_OBJECT; wood 2500) has weight 400 and collision sound 32 (SOUND_COLLISION_SCAFFOLD),
  where the mobile objects' table's row 16 ("N/A") that openblack's scaffold is made from has weight 70 and sound 0.
  Its physics constants are row 17, PHYSICS_CONSTANTS_TYPE_MOVABLE_SCAFFOLD (bw1-decomp `Scaffold.cpp:13`).
  openblack's physics reads the scaffold info for a scaffold (`DynamicsSystem::InfoOf`, so its weight, collision sound,
  fire values and impressiveness; test `ScaffoldsTest.AScaffoldWeighsAndSoundsByTheScaffoldInfoNotTheMobileObjectsRow`).
- CallVirtualFunctionsForCreation 0x6E8540, after MobileObject's (InsertMapObject vt +0x544): +0x74 =
  Game3DObject::Create(1) unless being deleted (the phantom: Scaffold::phantomMesh 0);
  SetPlannedAbode(PlannedAbode::CreateNoInit(pos, 0, 0, 0, 1.0)) 0x4055C0; +0x70 = CreateNoInit(pos, 0, 0, 0, 1.0).
  The two plans are in no town list.
- SetPlannedAbode(p) 0x6EA9F0: +0x6C = p; HasPlan(0) -> the phantom's mesh = the plan info's (vt +0xF4; an out-of-range
  mesh -> 0).
- SwapPlannedAbodes 0x6E8C60: t = +0x6C; SetPlannedAbode(+0x70); +0x70 = t.
- SetPlannedInvalid(k) 0x6EA9B0: k == 0 -> +0x6C info = 0; always +0x70 info = 0. The original writes through a null
  pointer.
- GetTown 0x55E120: +0x8C.

#### In the hand

- InterfaceSetInMagicHand(status) 0x6E96E0, after Object::InterfaceSetInMagicHand 0x637660 succeeded: +0x7C =
  status->GetPlayer(), the holder; +0x94 = 0; the old site cancelled without a rebuild plan (RemoveOldBuildingSite
  between Set/GetShouldNotBeAddedToPlanned); the owner workshop's ScaffoldMoved (slot = 1).
- RemoveOldBuildingSite 0x6E9610: site -> site's RemoveScaffold 0x43BF20, site->GetBuilding()->ToBeDeleted(0), +0x68
  = 0; a missing or unavailable +0x6C / +0x70 -> a new CreateNoInit(pos, 0, 0, 0, 1.0).
- ProcessInHand 0x6E8570, every turn while held: the feedback counter, the phantom's rotation, the cross-fade and the
  plan choice. Returns 1 (the scaffold stays in the hand), always.
  1. 0x6E8573..0x6E8595: flags & 0x3C -> the bits 2..5 of ((flags & 0xFFFC) + 4) (the counter +1, 15 wraps to 0).
  2. 0x6E859C..0x6E85E0: +0x80 += (flags & 0x200) ? 0 : info +0x114; above 2 pi (`test ah, 0x41; jne` keeps <=) -= 2
     pi.
  3. 0x6E85E2..0x6E8654: +0x78 -= min(+0x78, 100) (signed: a negative one becomes 0); <= 0 and !(flags & 1): Swap;
     SetPlannedInvalid(1); HasPlan(0) -> +0x84 = its GetScale, !(flags & 0x200) -> +0x80 = its +0x28; flags |= 1;
     +0x78 = 400.
  4. GetInterfaceStatusHoldingThis 0x63A1B0: what ProcessInHand reads of the interface status holding it.
     GInterfaceStatus +0xA0 != 0 (0x6E8662, `test; jbe`). (pending) its meaning (inferred: the turns the hand has been
     still / over the land).
     0x6E866C..0x6E86DD, that test passed: a valid plan (IsPlannedValid(0)) with flags & 2 -> return 1; else
     fn_6E8EB0(GetTownForBuilding()); none chosen and flags & 0x3E == 0 (no counter running, no hover test yet) ->
     CreateSpotVisual(+0x14, 4, 1.0, 0) 0x6E86AF and the counter bits = 1 (flags & 0xFFC7 | 4, 0x6E86C0); then flags |=
     2 (0x6E86CF) and return 1: one puff while the hand stays still.
  5. 0x6E86DE: flags &= ~2; town = GetTownForBuilding().
  The SPOT_VISUAL 4 is the "no building here" puff (ProcessInHand 0x6E86AC, EndPhysics).
- UpdatePhantomBuildingPointers 0x6E8B20: the cross-fade between +0x6C (shown) and +0x70 (the newest candidate)
  (approximate semantics, literal steps): a = HasPlan(0), b = HasPlan(1).
  - 0x6E8BC6 (the fade): flags & 1 -> clear it, +0x78 = 400 - +0x78; else +0x78 < 1 (`cmp 1; jge` returns) -> flags |=
    1, +0x78 = 400.
  - a && b, the same mesh (info vt +0x2C, 0x6E8B57..0x6E8B6B): Swap; a WONDER (vt +0x44) -> +0x84 = its scale;
    SetPlannedInvalid(1).
  - a && b, a different mesh (0x6E8BA9): the +0x70 number != TOWN_CENTRE -> flags &= ~0x100 (0x6E8BBD); then the fade.
  - a && !b (0x6E8B40 je 0x6E8BBD): flags &= ~0x100; then the fade.
  - !a && b (0x6E8C09): +0x78 = 400; Swap; +0x84 = the plan's scale; SetPlannedInvalid(1); flags |= 1.
  - !a && !b (0x6E8C3F): Swap; SetPlannedInvalid(1).
- ChoosePlan fn_6E8D20: town && !town->IsScaffoldAwayFromWorkshops(this) 0x740300 -> 0; 0x6E8DDA: a town-less
  scaffold (CHL CREATE) never founds a town. The mesh = fn_73DAA0(info) (a static Game3DObject 0xDA2914 with the
  info's mesh); 8 angles k x pi / 4, the float accumulated from 0 (0x6E8E40..0x6E8E56). 0x6E8E68: +0x70 info, pos (Set
  0x603320), +0x28 = a, +0x2C = 1.0; flags |= 0x100.
  The town-less branch (0x6E8DDA..0x6E8E07): the scaffold's own town (vt +0x48), its tribe (+0x5B8) and
  GAbodeInfo::Find(tribe, TOWN_CENTRE 12) 0x405B30; its ScaffoldsRequired (+0x10C) 0 (`jbe`) or above the value (`ja`,
  unsigned) -> 0. Each angle's fit is IsSuitableForAbodeBuildFixed 0x603DC0 at scale 1.0 (0x6E8E37). In info.dat every
  tribe's ABODE_TOWN_CENTRE needs 5 scaffolds.
- GetTownForBuilding 0x6E8F70: a = pos.FindNearType(ABODE 0, 50.0) 0x6045F0 (the nearest, not cut at r); a &&
  CastAbode -> a->GetTown() (even 0); else the nearest town or town plan below 50 m of every player (GetNextPlayer
  0x5508A0). The 50.0 is FindNearType's radius and the town / plan start distance.
  `GetNextPlayer` walks the seven players' slots only (game +0x18, 0xA60 apart, below +0x48B8), never the neutral
  one's, and stops early at a slot whose kind (+0x8E0) is 3. Only the neutral slot (+0x48B8, beyond the bound) ever
  has kind 3: `GGame::SetupPlayers` 0x550410 inits it with 3 and every other slot with 0 (unused) or, through
  `InitReal`, 1; the other writers of +0x8E0 are `TOGGLE_COMPUTER_PLAYER` (2), `GPlayer::SetToZero` (0), the end of
  a land (2 back to 0) and `GPlayer::SetType` 0x64C3A0, which nothing calls. So the early stop never cuts the walk
  short, and openblack's walk of the seven slots matches it. With no
  abode within 50 m a scaffold finds no town of the neutral player: a neutral town with no building near (a town that
  believes in no one goes neutral at its first turn) gets no building from a scaffold put down by it. openblack's
  `scaffolds::GetTownForBuilding` does the same (`k_PlayersWithoutNeutral`); the testbed's
  `objects.scaffold_put_down_watched` keeps its town the player's for that reason.
- GetOverwriteDropToolTip 0x6E9860: HasPlan(0) == 1 ? the plan info's ToolTipsForBuild (+0x1BC) : 0xEF0 (without a
  plan). GetOverwritePickUpToolTip 0x6EA9D0.
- ValidForPlaceInHand 0x6E96A0: no site -> 1; a site, CanStillBeAdjusted (fn_6EAA40) and the site's percent built == 0
  (`test ah, 0x40`) -> 1; else 0.

<a id="the-phantom-in-the-hand"></a>
##### The phantom in the hand

`Scaffold::DrawInHand` 0x5181A0 (vt +0xD0), every frame the interface draws what its hand holds, after
`Object::DrawInHand` (the scaffold itself). ✅ read in bw1-decomp (`src/Black/DrawingObject.cpp:1093`), the Ghidra
export and the disassembly of the frozen exe:
- Nothing unless `IsPlannedValid(0)` 0x6EA950 (a plan with a building) and the status is the local interface's
  (`MyInterface()+0x39C`): the phantom is seen only by the player whose hand holds it, never in another player's hand.
- f = +0x78 (the fade timer) − min(RenderTime [g_game+0x25053C] % 100, +0x78), the min unsigned (`jb` 0x5181FA). The
  sounds are the ones in [world-sounds.md](../audio/world-sounds.md) (row "Scaffold phantom").
- The size, from s = +0x84 (the phantom's scale): f < 1 and not fading in (+0x88 bit 0 clear) → nothing drawn; f < 1
  fading in → s. f ≥ 1 fading in: (1.0 − f × 0.0025 [0x8CF154]) × s (0x5182AB..0x5182BF, `fsubr` 1.0); fading out:
  (f × s) × 0.0025 (0x5182F2..0x518300). 0.0025 is the float 0x3B23D70A.
- No phantom object (+0x74, the phantom's 3D object) → nothing. Its `SetNeedSorting(1)` (vt +0x40) and
  `SetDrawWithGlobalAlpha(1)` (vt +0x48).
- Where: the hand's point (`MyInterface()+0x3A0` → CHand +0x482C → +0x38) through `MapCoords::MapCoords(LHPoint)`
  0x603160 and back (0x51838F..0x5183B4): x, z = the fixed point × 10 / 65536 [0x8AA3A4], y = `GetAltitude(coords)`
  + the coords' altitude. So it stands at the hand, on the map's grid, as high above the land as the hand.
- The angle: ((RenderTime % 100) × 0.01 [0x8C4B10]) × info +0x114 (`PhantomBuildingRotationPerGameTurn`, the spin the
  hand's turn adds) + +0x80 (the phantom's angle as the turn left it) (0x51836E..0x51838B, each step a float): it turns
  on smoothly between turns, with the info's spin even when a script stopped its turning (+0x88 bit 9 only stops the
  turn's own step, ProcessInHand step 2). The angle may pass 2π within a turn; only the hand's turn wraps it.
- `LH3DObject::SetPosition(pos, angle, size)`: the four branches of the yaw placement (angle 0, size 1).
- The colour: `LH3DIsland::GetColorAndSpecular` 0x802120 at the coords (0x5185E4): the cell's light, almost unmixed
  (weights CellX >> 8, [haze-and-mist.md](haze-and-mist.md)), no haze; the alpha byte becomes ftol((colour >> 24) ×
  0.666666687 [0x8AB4C8]) (0x5185FA..0x51861C): 170 on the map, where the light's alpha is 255. `SetColorSpecular`,
  `Game3DObject::AddForDrawing(null)` 0x63B5D0: a Z object of its own, blended with the global alpha.
- openblack (fixed 2026-11-12): the ghost is drawn as a particle atom (`drawAtom` in
  `src/Graphics/Renderer.cpp`), which set no face turn of its own and so kept the turned triangles of the mirrored hand
  drawn just before it: its front faces were culled, and the hut showed its inside (the user's play of joint602, Land 2
  item 2; the original's Norse long hut ghost on `land2_resumed_save60` shows the near roof slope and the corner
  poles, `refs/original/ghost_compare_norse_hut.png`). An atom now takes its own face turn, as every
  other draw does.

<a id="the-phantom-on-a-site"></a>
##### The phantom on a site

`Scaffold::Draw` 0x6EA5C0 (vt +0x610), read in the Ghidra export and the disassembly of the frozen exe (2026-11-14;
raffclar's 583367b39 read the same function):
- `MobileObject::Draw` first (the scaffold itself), then only with a site (+0x68) and a phantom with a mesh (+0x74,
  vt +0xF8). The phantom gets `SetNeedSorting(1)` (vt +0x40, its flag 0x10), so `AddDrawing` hands it to the Z
  sorter (`NewZObject` 0x815F53): drawn later in depth order.
- The scaffold shrinks: s = (1.0 − p × 1.5 [0x8AB24C]) × +0x84 (the phantom's scale, the plan's), p = the site's
  building's `GetPercentBuilt` (vt +0x880, `MultiMapFixed`'s for every class); s ≤ 0.01 [0x8C5840] gives 0.01
  (0x6EA601..0x6EA664). `Game3DObject::SetPosition(+0x14, GetXAngle, GetYAngle, GetZAngle, s)` is called on the
  scaffold's own 3D object (ecx = +0x40, 0x6EA691), after its draw: the scaffold is drawn at the size the previous
  frame left, a hundredth of it from two thirds built on. openblack: `scaffold_ghost::ScaleOnSite`
  (raffclar's 583367b39); the renderer keeps each site scaffold's size from frame to frame and draws the last frame's
  (`RenderingSystem::WriteEntityRow`).
- The phantom stays where `SetPhantomMeshAndPosition` 0x6E8890 put it (on joining the site, a combine, a forced build,
  a load): the building's map position with the land's altitude, the building's Y angle and scale, the yaw placement's
  four branches. `SetDrawWithGlobalAlpha(1)` (vt +0x48).
- Its colour: `LH3DIsland::GetColorAndSpecular` at the building's coords (+0x14 of `GetBuilding`), the alpha byte
  becomes ftol((colour >> 24) / (p × 15 [0x8C2C40] + 3 [0x8C2C50])), one float step each (0x6EA6AC..0x6EA726);
  `SetColorSpecular(colour, specular)` (vt +0x2C).
- g_alpha_ref 10 with its switch on only around the phantom's `AddForDrawing(null)`: its only readers are the render
  mode setters (`SetRenderModeTexturedChroma` and the five others), run when the Z sorter draws the phantom later,
  after the switch is off again, so the cut-off never reaches it. Flags2 |= 0x20 (0x6EA747): no snow on it
  ([weather](weather.md)).
- openblack (2026-11-14): `graphics::scaffold_ghosts` adds, after the held ghost, the ghost of every scaffold with a
  site and a phantom mesh, at the building's place on the map's grid, its Y angle and scale (`affine::PlacementMatrix`),
  its alpha `scaffold_ghost::SiteAlpha` (test
  `ScaffoldGhostRules.AGhostOnABuildingSiteHasTheLandLightsAlphaOverFifteenTimesTheShareBuiltPlusThree`), drawn as the
  held one (a sorted see-through mesh atom, which takes no snow). The debug bar's land window counts them; its "Hide
  the scaffolds' ghosts" switch hides them too. raffclar's piece (583367b39) does the same with the land light's alpha
  taken as 255 and the cut-off of 10 forced on the phantom's materials, which the reading above does not bear out.
  Not ported: the scaffold's own shrinking size.

#### Combining and splitting

- FindTouchingScaffold fn_6E8C80: only when held (+0x7C): o = fn_604AF0(pos, IsScaffold 0x6EB0A0, 15.0, this) (radius
  0x41700000 = 15.0); o && IsTouching(o, 0.001) (vt +0x6B8, margin 0x3A83126F = 0.001) && both +0x90 == -1 && (this has
  no site || (CanStillBeAdjusted && this site's percent built == 0)) -> o.
- ValidToApplyThisToObject(status, o) 0x6E9900: another scaffold that may combine with it (o IsScaffold (vt +0x49C) &&
  !(o +0x24 & 0x40, IN_PHYSICS: PhysicsObjects::IsFlying)), or a storage pit that stores wood.
- ApplyThisToObject(status, o, packet) 0x6E99E0: a scaffold not flagged (+0x24 & 0xC) -> Combine, the spot visual 0x1B
  (the combine, 0x6E9A1D) and G_ScaffoldCombine at `handPos` (GInterfaceStatus +0xC8; with an interface status), return
  1. The sound's options (0x6E9AB1..0x6E9AC1): owner +0x20 = this (edi), the held scaffold that Combine has just
  deleted; is3D +0x08 = 1, track +0x0C = 0. `GAudio::PlaySoundEffect` 0x429E30 tests the owner (fn_00429D20) only
  for is3D and track both 1 (0x429FBA..0x429FD9), and `LHSampleUpdate3DChannels` moves only tracked channels, so the
  deleted owner is never asked for a point: the sound plays to its end at the hand's point, and its owner only keys
  the channel (modes 2 and 3). No object deletion stops a channel by owner (the callers of `StopPlayingSoundEffect`
  0x42A210 are the fire's sound, `GGame::Loop`, the help system, the pick-up, the script, the sound tags, the virtual
  influence and the temple; the other `LHSampleStop` callers are sub_526E00, `HelpDude::StopSentence` and the creature
  room). On 1 the HAND then calls status->GetInterface()->StartImmersion(0x2C, 0x80000000) 0x5D8A10
  (0x6E9AEB..0x6E9AFB); a
  storage pit that takes it (StoragePit::DeleteObjectAndTakeResource) -> 3; else 0.
- GParticleContainer::CreateSpotVisual(pos, type, 1.0, 0) 0x63E540: the float is not a duration (0 = the entry's own
  life, see MagicTeleport.cpp).
- Combine(o) 0x6E9B60: this (in the hand) goes into o (on the ground); o survives with both values and this one's
  plan. fn_6E8F50: both +0x8C = GetCombinedTown(o).
  - GetCombinedTown(o) 0x6E8ED0: one town null -> the other; equal values -> this town when this +0x7C is that town's
    player (0x6E8F11..0x6E8F1D: this +0x7C == this town's GetPlayer, vt +0x1C), else o's; else the town of the larger
    value (unsigned, `ja`).
  - 0x6E9B83..0x6E9C1E, o in physics (+0x24 & 0x40) only: v = po +0x104 (PhysOb +0xDC, the linear velocity) and L = po
    +0x90 (PhysOb +0x68, the angular momentum), both whole; PhysicsObject::RemoveObject(o, 0, 0).
  - 0x6E9CA4..0x6E9CDB: o was in physics -> InitialisePhysics(v, 0, thrower 0, add 1, status 0) (vt +0x784); a body ->
    po +0x90 = L.
- Scaffold::InterfaceValidToTap 0x6E9D80 / Scaffold::InterfaceTap 0x6E9DD0 (the tap split):
  - InterfaceValidToTap: value > 1 && not flying (!(+0x24 & 0x40)) && (no site || CanStillBeAdjusted) && +0x90 == -1.
  - The owner workshop (RTDynamicCast, Dynamic_cast<Workshop*>(+0x58) at 0x6E9FFE) with GetSpaceInStore() != 0: slot =
    first free (fn_779610); w->AddScaffold(x) fn_779C10; the slot byte = 1 (taken away, 0x6EA03D); x slot bits = slot
    & 3; x +0x58 = w. The byte is written through Workshop::ScaffoldMoved 0x77A610 (slot[x bits 6-7] = 1) once x has
    its bits: the same byte, the same 1.
  - 0x6EA062..0x6EA0DB, in physics (+0x24 & 0x40) only: L = 0.5 x po +0x90 (PhysOb +0x68, the angular momentum), v =
    po +0x104 (PhysOb +0xDC, the linear velocity, WHOLE); PhysicsObject::RemoveObject(this, 0, 0). The same pattern as
    Rock::SplitInTwo (PhysicsObjects.cpp).
  - ✅ (2026-11-14) After x has entered the physics, `FireEffect::CopyFromObjectToObject(this, x)` 0x6EA123 (push edi
    = x, push esi = this): a burning scaffold's fire passes to the piece, as a split rock's. openblack:
    `scaffolds::Split` calls `FireSystemInterface::CopyFire(s, x)` there (test
    `ScaffoldsTest.ABurningScaffoldPassesItsFireToThePieceBrokenOff`).
  - ✅ (2026-11-14) A scaffold's fire reads its own GScaffoldInfo row as any object's does (no override in the class:
    the info's +0xB0 heat capacity, +0xB4 combustion temperature, the burn defence multiplier): info.dat's Scaffold row
    gives combustion 200, heat capacity 400, burn defence multiplier 0.2 and burning priority 0.6 (read 2026-11-14).
    openblack: `fire::traits` reads `InfoConstants::scaffold` for a scaffold (test
    `ScaffoldsTest.AScaffoldBurnsByItsOwnRowOfTheTables`); the other readers of a thing's row (miracles' defences,
    impressiveness) still find none for a scaffold.
  - This: IsObjectInMap -> RemoveMapObject; pos = pos - off (operator- 0x6055C0); InsertMapObject; then the 3D
    object's identity matrix with the new translation, +0x44 = 1.0, +0x48 = 0 (0x6EA180..0x6EA1DD).

#### Leaving the hand and the physics

- InterfaceSetOutMagicHand(status) 0x6E9770 (the scaffold leaves the hand): status && its player (vt +0x1C,
  GInterfaceStatus::GetPlayer 0x5DBC20) && player +0x8E0 != 2 (bw1-decomp `GPlayer::type`, 2 = PLAYER_TYPE_COMPUTER,
  set only by GPlayer::ToggleComputerPlayer 0x64C400; 0x6E9782..0x6E97A1: a computer god's hand puts it down whole;
  openblack: `PlayerMagic::playerType`) && HasPlan(0) && flags & 0x400 && e = value - plan ScaffoldsRequired > 0 (signed,
  `jle`): a new scaffold of the surplus is made, and the hand must put it in the hand
  (GInterfaceStatus::PlaceObjectInMagicHand 0x5DC870). It starts no immersion: 0x6E9770 has no call to
  StartImmersion 0x5D8A10 in v1.42, and its caller fn_005FB060 does not read its return.
- InitialisePhysicsFromHand 0x6EA8A0: before Object's 0x636F00 (0x6EA8A3..0x6EA8AD): +0x89 & 8 (flags 0x800) ->
  DestroyThingsInWay 0x6EAB90; after Object's returned a body (0x6EA8D2..0x6EA903): flag 0x400 = (po.flags &
  PhysicsObject::Landed) && !dontReplant.
- InitialisePhysics 0x6EA840: Object::InitialisePhysics 0x637480; a body and an owner -> owner->ScaffoldMoved(this) (vt
  +0x5E0). The hand's path does not come here: Object's InitialisePhysicsFromHand 0x636F00 calls AddObject 0x6443A0
  directly (0x636FB1).
- CanBecomeAPhysicsObject 0x6EA910: snapped in a workshop slot (owner and slot byte == 2) -> 0; a site (+0x68) -> 0;
  else MobileObject's 0x607AA0 (`mov eax, 1`).
- EndPhysics(po, insert) 0x6E8780: the snap to a workshop slot, or BuildBuilding for a gentle drop from the hand, or
  the "no building" puff. GetPlayer && po -> player->ConsiderMakingCreatureMimicPlayer(po +0x24, 6 BUILD_HOUSE, this, 0)
  0x4EA900 (the creature). The class calls r = Object::EndPhysics 0x6375A0 itself first (PhysicsObjects::BackInMap,
  0x6E87B6): back in the map, or ToBeDeleted outside it. The original goes on with the rest either way (0x6E87BB: only
  r is kept).
- Insert (bl, the 2nd argument): town = GetTownForBuilding; snapped = town ? town->CheckScaffoldSnapToPoint(this)
  0x740340 : 0.
- DestroyThingsInWay 0x6EAB90: the objects inside the plan's radius are pushed away (bodies) or deleted.
  - own = Get2DRadius (vt +0x64); R = HasPlan(0) ? the plan mesh's max(+0x24, +0x2C) (ties +0x2C) x the plan's
    GetScale : own. The temporary Game3DObject(0) 0x6EABC3 is never freed (a leak, literal).
  - 36 (0x24) spiral cells (0x6EAC74).
  - 0x6EACE7..0x6EAD09: o not (+0x24 & 2, the MultiMapFixed class bit), CanBecomeAPhysicsObject (vt +0x7B0) and !(+0x25
    & 0x10) -> pushed; else deleted. (pending) the Object +0x25 bit 0x10, taken as clear.
  - 0x6EAD0F..0x6EAE25: e = GetNearestEdgeOfObject(o) 0x636CD0 (GetLHPoint of GetNearestPosOfObject); p =
    Get3DPoint(pos); dx = (e.x - p.x) x 2, dz = (e.z - p.z) x 2 (dy replaced by 0.5); m = dx > dz ? dx : dz (signed,
    `test ah, 0x41; jne`); v = (dx / m x 2, 0.2, dz / m x 2); the push 0.5 / 0.2 (0x6EAD47, 0x6EAD85).

#### Building

- BuildBuilding(player, force) 0x6E9250: the scaffold becomes a site (a new town first for a founding town centre).
  True when a site was made.
  - 0x6E925C: town = GetTownForBuilding(); !HasPlan(0) || plan ScaffoldsRequired > value (`jbe` skips) -> fn_6E8EB0.
  - The new town: Town(pos, GTownInfo 0xDA2780, player, GetTown() +0x5B8, 0, 0xABA52, 1) 0x739350 (0xF28 bytes, line
    0x20D); 0x6E930B push 0xABA52 -> +0x5B4, the 6th argument of Scaffold::BuildBuilding's Town ctor 0x739350, the same for every founded town. (pending) the ctor's
    5th argument 0. The ctor's last argument (push 1 0x6E9309 -> +0x5F8, 0x739583): no influence until
    TownCentre::Process 0x743E53 clears it.
  - fn_740D90(t, GetTown()): t holds every magic type the old town holds (0..0x29), each with its first seed's base
    magic when t lacks it (bw1-decomp `Town::GiveTownAllOtherTownsSpells`, Town.cpp). With a player -> t +0x798
    GBelief::SetBelief(player number, t info +0xF0) 0x4387D0 (0x6E9344..0x6E935C): ✅ (2026-11-14) t's info is the
    GTownInfo the ctor was given, whose +0xF0 is `startingBeliefForCreatedTown` (after +0xB8 beliefInNeutralPlayer,
    +0xBC MaxAlignmentChangePerGameTurnForDesires, the five story influences +0xC0..+0xD0 and the six floats
    +0xD4..+0xEC), so the founder's belief starts at that value, capped as SetBelief caps. openblack:
    `scaffolds::BuildBuilding` calls `worship::town::GiveTownAllOtherTownsMagic` and `town_belief::SetBelief` there
    (tests `LandScriptTownSpellCommandsTest.AFoundedTownTakesEveryMiracleItsOldTownHoldsWithItsBaseLevel`,
    `ScaffoldWorld.AFoundingVillageCentreFirstMakesTheNewTownWithItsForests`).
  - 0x6E9300..0x6E933B: the Town ctor's arguments are the scaffold's MapCoords (+0x14), GTownInfo 0xDA2780, the player
    (ebx), the old town's tribe (+0x5B8), 0 for its fifth, a `char*` by the mangled name (`PAD`: no name), 0xABA52 and
    1; then Town::AssignForestsToTown 0x73EB00 with no argument (0x6E932C), then fn_740D90
    (`Town::GiveTownAllOtherTownsSpells`, 0x6E933B) with the old town.
  - The founded town's forests (0x6E932C -> 0x73EB00): the new town has no storage pit and no temporary pots (the ctor's
    Town::SetToZero 0x73C710 clears the storage pit +0x30 at 0x73C751, the temporary pots +0x600 / +0x604 at
    0x73C7CD / 0x73C7D3 and the congregation cache +0xF10..+0xF18 at 0x73C81D; the ctor clears the cache again at
    0x739501), so AssignForestsToTown takes GetTemporaryResourceStorePotOrPos(town +0x14, &ref, WOOD 1) 0x73E900
    (0x73EB40..0x73EB4D). That makes the town's MagicWood pot (Pot::Create 0x66CF10, pot info 9, the town passed,
    0x73E9D9..0x73EA11) at GetCongregationPos 0x7408B0 + GetPosFromAngle(0, 5.0) (0x73E96B..0x73E999), moved by
    FindClearArea(45, 1.5, 2.0) 0x7412F0 (0x73E9D4). The town has no abodes and no planned buildings yet, so the
    congregation point is the town's own position (the scaffold's MapCoords) + GetPosFromAngle(GameFloatRand(2 pi),
    GameFloatRand(10) + 10) (two game draws, distance first). The reference is that pot's nearest edge to the town's
    position (vt +0x83C, 0x73EA1D). Then every forest of the global list g_game +0x205BB4 (head first, next +0x44)
    whose Forest::GetNearestEdgeToPos 0x53ADB0 is within GTownInfo +0x164 (maxDistanceForTownForest, 250; strict
    `fcomp`, `test ah, 1`, 0x73EBD1) and whose GetWoodValue 0x53B280 is not 0.0 (0x73EBE5) is added (AddForest
    0x741AF0), after the list +0x608 is emptied (0x73EB52..0x73EB9E). A forest another town holds is taken too: no
    owner test.
  - G_PlantScaffold 174: GetInterfaceStatusWhoLastDroppedMe 0x63A710 == GGame::MyInterfaceStatus 0x555880 (BuildBuilding 0x6E9413) -> 2D, owner 0; else 3D at the own GetLHPoint with the owner this; track 0 (0x6E93DE..0x6E9470).
  - The villagers' own reaction to the scaffold comes from CreateReaction's spread (BuildBuilding 0x6E93C7).
    Its info.dat row (REACTION 38, REACT_TO_SCAFFOLD): priority 55, 25 turns to react, 100 before reacting again,
    impresses, finishes when its initiator is in a hand, maxReactionDistance 60, howImportantIsDistance 0.75, does not
    grow: the reaction reaches out to 60 m.
- TryToBuildPlannedBuilding(town, force) 0x6E9080: 0x6E9080: plan = fn_6E9060(); none -> 0.
- DeletePlannedBuildingsUnderMe 0x6E94A0: the town plans under the new site go, within 100.0; the radius is the site
  root's Get2DRadius, without a site 0.
- SetPhantomMeshAndPosition 0x6E8890: with a site and a building, the phantom takes the site's building mesh (the
  building's info mesh, vt +0xF4). The phantom's matrix (the building's scale / Y angle at its pos, 0x6E8952..0x6E8AF0),
  +0x44 / +0x48 and vt +0x1E8 0x6E8B03 are also set.
- fn_6EAA80(reaction): every town of the global town list g_game +0x205C84 (newest first; the first node, then town
  +0x75C) with GetDistanceInMetres(pos, town) < info +0x11C (300 m, `fcomp`, `test ah, 1`): k = ftol(int64(adults
  +0x618 + children +0x61C) × info +0x120 (0.1)), 1 when that is 0 or 1 (`cmp eax, 1; ja`); then the town's abodes
  (+0x754, next +0x9C) and each one's villagers (+0xA0, next +0xE4), the first k of them impressed by the reaction
  (vt +0x98C Villager::UpdateHowImpressed(r, 0): belief only, no state change). k running out ends only that town's
  walk; the next town gets its own k (0x6EAB09..0x6EAB45).

#### Deletion

- GameThing::ToBeDeleted (vt +0xC) of a scaffold, Scaffold::ToBeDeleted 0x6E83E0: the class part, then
  MobileObject::ToBeDeleted 0x606F00. The class part (DeleteDependancys): site -> site->RemoveScaffold(this) 0x43BF20,
  +0x68 = 0; RemoveFromWorkshop; the phantom; both plans' ToBeDeleted.
- 0x6E8421: +0x68 still set and its percent built == 0 -> site->ToBeDeleted(0): dead (+0x68 was cleared above,
  literal).
- RemoveFromWorkshop 0x6E9200: w = dynamic_cast<Workshop*>(+0x58); in w's list (fn_779DD0) -> w->RemoveScaffold(this)
  fn_779C60; +0x58 = 0 in both cases when w (0x6E9236: edx = 0).

### The citadel's parts

- fn_882AC0: LH3DMesh::CreateFromHD("Data\Citadel\OutsideMeshes\B_FIRST_TEMPL...", 0) 0x882AC7, the heart's mesh (Game.cpp
  loads Data\Citadel\OutsideMeshes as "temple/<file>").
- CitadelHeart::CallVirtualFunctionsForCreation 0x4675A0 skips the creation index of the heart, its CitadelEntrance
  (Object ctor 0x636520 from 0x4676CD) and its TempleLeash (CreateLeashes 0x464950). Its steps:
  1. SetPosition 0x467648: the point of the MapCoords, the Y angle (vt +0x508) and scale 1.0 (0x46761F; the plan's
     scale only feeds the influence).
  2. The land flattening of fn_882730 (LH3DCitadel vt +0x234, from 0x46767F); 2.3 InitialiseIsFixedForMapList vt
     +0x850; 2.4 the entrance +0xDC (0x46768F..0x467765); 2.5 InsertMapObject vt +0x544 (0x46776C), with its collide
     shape from CreateCollideData 0x468FB0; 2.6 (pending) +0xE0 fn_454960(2, ..., 15.0, ...), the global heart list
     [0xC5E3D4], +0x90 fn_8499C0, CreateLeashes 0x464950, the +0xA8 object; fn_468DB0 (0x467856).
  3. heart +0x98 = fn_4651D0: the alignment bird flock (Flock 0x52F780, GFlockInfo 0xC5E624).
  4. life >= 1 (fcomp 1.0; test ah, 1; jne) -> fn_464F50(citadel, 0): CREATE_CITADEL; never a plan's conversion.
- The land flattening, fn_882730 0x8827C7.. 0x882962: cx = ftol(x x 0.1) (+0xB8), cz = ftol(z x 0.1) (+0xBC); A = the
  altitude byte (+4) of the land cell (cx, cz), 0 outside 0..0x1FF or without a block; for x = cx - 8..cx + 8
  (outer), z = cz - 8..cz + 8: t = fn_8826C0(x - cx, z - cz), a = the cell's altitude (0 outside), fn_800DA0(x, z,
  ftol(a x t + (1 - t) x A) & 0xFF). It runs when the heart is created: at load for CREATE_CITADEL, at the plan's
  conversion for a planned citadel.
  - fn_8826C0(dx, dz) 0x8826C0: d = sqrt((10 dx)^2 + (10 dz)^2) stored as a float; d > 70 ([0x92B2C8]; fcomp; test ah,
    0x41) -> 1; d < 35 ([0x9A3D7C]) -> 0; else (d - 35) x 0.0285714 ([0x9000D4] = 0x3CEA0EA1). The game thread's x87
    is at 24 bits (fn_007DEE00, `and 0xFCFF` 0x7DEE0D): every step rounds to a float, so d == 70 gives exactly 1.
  - The blend for one cell (dx, dz) from the heart's, of altitude `altitude`, the heart's cell `centreAltitude`
    (0x882919..0x88292D: fild a; fmul t; fld 1; fsub t; fmul A (a float, fstp [esp + 0x10]); faddp; __ftol; & 0xFF):
    ftol(a x t + (1 - t) x A) & 0xFF, in float.
- CitadelEntrance ctor 0x468EB0 (`new 0x68`, CitadelHeart.cpp line 0x5E0; from CallVirtualFunctionsForCreation
  0x46768F..0x467765): Object ctor 0x636520(pos, GObjectInfo 0xD41F68), +0x54..+0x64 = 0, vtable 0x8CA294; its 3D
  object LH3DObject::Create(type 1) with the Entrance mesh, SetPosition at the heart's point (heart angle, scale 1), vt
  +0x1E8; entrance +0x54 = heart. Its Draw (vt +0x610, 0x4648B0) is a bare `ret` and nothing puts it in the map cells.
  (pending) its mesh (vt +0xF4 with the LH3DCitadel's vt +0x204 0x80BBC0, **🔍 inferred** Entrance.l3d, [0xFAA7E4]
  0x88297B) and how the hand reaches it.
- CitadelEntrance (vtable 0x8CA294): vt +0x740 InterfaceValidToTap 0x468F50, vt +0x744 InterfaceTap 0x468EF0.
- `CitadelHeart::ToBeDeleted` 0x464C50: the CitadelEntrance +0xDC ToBeDeleted(now) (0x464CCF), the doves or bats'
  flock and its birds (0x465230 at 0x464D5A, [The temple's doves or bats](../magic/temple-and-citadel.md#the-temples-doves-or-bats)),
  then the building site (MultiMapFixed::ToBeDeleted, through `CitadelPart::ToBeDeleted` 0x464D62).

## openblack

Status: **partial**. Progress rows: [construction](../project/progress/building/construction.md) (92%),
[workshop and scaffolds](../project/progress/building/workshop_and_scaffolds.md) (78%),
[building by the creature](../project/progress/building/building_by_creature.md) (52%).

Porting decisions taken from raffclar's tree: [Port decisions: engine and world](../project/port-decisions-engine-world.md#world).

### Where the original's objects live

- The draw of a partly built building: the partial model is `components::DrawMesh` with the mesh of
  `physics::PartialBuild::BuildMesh`; nothing at 0 % is `components::NotDrawn`; the static shadow is
  `abodes::CastsShadowOnTexture`.
- Plans and sites: `ecs::plans` and `ecs::building_sites` (`src/ECS/BuildingSites.h`, `src/ECS/Components/BuildingSite.h`),
  the building's own state in `ecs::abodes` (`src/ECS/Abodes.h`). The graveyard is `src/ECS/Town/Graveyard.h`.
- The building site: one per entity; ecs::building_sites is its only writer and building_sites::Create sets its class.
  The town's list is Town::buildingSites and the building's +0x74 is Abode::buildingSite. Of the GameThing part only
  `beingDeleted` is kept; the global list g_game +0x205CAC and the scaffolds "on the way" are not. On a
  WorkshopBuildingSite `woodPile` stays null. The citadel heart's site also carries components::CitadelBuildingSite.
- The workshop: one per workshop abode entity, assigned by ecs::workshops::Create (from AbodeArchetype);
  ecs::workshops is its only writer. +0xD8 (next in the town's list) is Town::workshops. The "ghost scaffold" +0xCC
  and its draw are the workshop's previews (`AddWorkshopPreviews`,
  [haze and mist](haze-and-mist.md#the-haze-and-land-light-in-openblack)).
- The wonder: one per wonder abode entity, assigned by ecs::wonders::Create (from AbodeArchetype); ecs::wonders is its
  only writer. Wonder::Get3DType is the archetype's `MorphsWithTerrain`: every wonder drapes over the land but the
  African, Aztec, Egyptian and Greek ones, a wonder of no tribe included, as the original (test
  `AbodeMorph.ThePitchAndFiveTribesWondersDrapeOverTheLand`). Its power is saved and loaded with it
  ([the wonders](../engine/saved-games.md#the-wonders)).
- The wonder's power goes to its player's most tribal power (`PlayerMagic::maxTribalPower`, GPlayer +0xB8, 1 when made
  and when the map is cleared; `wonders::AddToPlayer` / `RemoveFromPlayer`). Every player's turn, after its computer
  mind and before its influence power, sets TribalPower[i] = MaxTribalPower[i] = max(Max, 1)
  (`magic::players::ProcessTribalPowers`, as GPlayer::Process 0x6496EC..0x649719), so the miracles, the worship, the
  fishing, the hunger and the wood value read the raised power from the next turn on, and the villagers' speed reads
  MaxTribalPower[4] itself. **✅ exe match** (code read); test `PlayerSystem.eachTurnTheMostTribalPowerAtLeastOneBecomesTheTribalPower`.
  The copy is at the end of each player's own turn (`GPlayer::ProcessPlayers` 0x649A20 calls `GPlayer::Process` for
  the slots 0..7, the neutral one last, and nothing else calls it), so the order matters when a town is taken over: the
  take-over runs in the old owner's town turn (`Town::Process` 0x747380 → the belief fold 0x4383D0 0x438733 /
  0x43875D, or `Town::SetTownEmpty` 0x7410DA → `GPlayer::ClaimTown` 0x649810 → `RemoveTownFromPlayer` 0x73A7D0 /
  `AddTownToPlayer` 0x73A8F0 → the wonder's `RemoveFromPlayer` / `AddToPlayer`). The old owner loses the power in the
  same turn, at its own copy. A new owner in an earlier slot (the player taking a neutral town) has the most tribal
  power raised at once, but its TribalPower only at its next turn's copy. Until then the spells, living things and
  scripts of the rest of the turn, and its own citadel and towns at the start of its next turn, read the old power.
  Nothing else in the players' loop moves the most tribal power from one player to another: going by direct calls
  (xref, 2026-10-30; virtual calls not traced), the citadel's process 0x462D70, the teleports 0x5FCC70, the alignment
  0x4141A0 and the computer mind's `NewProcess` 0x657420 reach no wonder, take-over or town owner change. The only reader they reach is
  `WorshipSite::GetChantsVillagerCanSupply` 0x77E060, through the computer hand's virtual influence 0x76D2A0, and
  that reads the player's own sites. openblack does the same: `magic::players::ProcessTribalPowers(player)` runs in
  each player's own turn after its computer mind, as the original (`player_turn::Part::Powers`,
  `src/Magic/MagicLoop.cpp`);
  test `PlayerSystem.aWonderGivenToAPlayerWhoseTurnHasGoneRaisesItsTribalPowerAtItsNextTurn`. The debug bar's
  Artefacts window lists the raised powers ("Tribal powers raised by wonders").
- The scaffold: ecs::scaffolds is its only writer. The value is the Transform's scale (scaffolds::GetValue /
  SetValue); the workshop slot helper is the one of both sides (ecs::workshops and ecs::scaffolds). +0x98 is not kept
  (workshops' business). Of the phantom +0x74 only its mesh is kept; the phantom's draw on a site (Scaffold::Draw
  0x6EA5C0) is `graphics::scaffold_ghosts` ([the phantom on a site](#the-phantom-on-a-site)). +0x6C nullopt = a null
  pointer.
- A scaffold's plans: only what the scaffold reads of them is kept; Town::plannedAbodes never holds them.
- The citadel: `src/ECS/Archetypes/CitadelArchetype.{h,cpp}` (the citadel's parts and its plan); the Citadel is kept
  on its first heart's entity, components::CitadelWorship.
- Files: `src/ECS/Scaffolds.{h,cpp}`, `src/ECS/Components/BuildingSite.h`, `Scaffold.h`, `Workshop.h` and `Wonder.h`.

### Differences and approximations

<a id="building-sites-buildingsite-1"></a>
<a id="citadel-building-site-six-piles-1"></a>
<a id="scaffolds-choosing-the-building-and-the-wonders-power-1"></a>
<a id="citadel-plan-1"></a>
<a id="scaffold-details-1"></a>
<a id="the-citadels-parts-1"></a>

- The join sound: as the original, owned by the held scaffold, already destroyed by the join (`ApplyThisToObject`);
  untracked, it plays at the hand's point to its end on a channel no live thing shares (tests
  `ScaffoldsTest.JoiningShowsThePuffAndPlaysTheNextOfItsFourSoundsAtTheHand`,
  `SamplePlayTest.AnUntrackedSoundOfAGoneThingPlaysOnWhereItStartedOnAChannelOfItsOwn`). openblack's destroyed entity
  keeps its version, so its key never matches a later thing; the original's freed pointer could be reused by a later
  object, which no run can reproduce.
- Plans and sites: **⚠️ approximate** the town areas recomputed at the query. A deleted site waits on the dead list and is
  freed by its second pass after it, as the original's every game thing (d7357c6f62; test in `test/test_building_sites.cpp`).
  openblack walks the components where the original walks its lists.
- The citadel site: openblack keeps the Citadel on this entity (CitadelWorship).
- Football: `football::IsEnabled` (`EngineConfig::footballEnabled`), on as with the Soccer Add-On, a chosen
  difference ([buildings](buildings.md#the-football-pitch)).
- The wonder's mesh: openblack loads the pack by index and gives the abode `info.meshId` (AbodeArchetype), so the mesh
  is the same. Its draw's cut uses the same bounding box the original computes (`L3DMesh`'s, over all sub-meshes).
- The citadel plan: openblack's towns always have an owner (the neutral player too). The heart info: **⚠️ approximate**
  openblack keeps the one record (N3 = 0, every shipped land); another N3 reads past it into the pens' records in the
  original. The heart's footpath link (+0x64): the plan's link moves to the heart and the heart's own is deleted
  (`CitadelArchetype.cpp`, fe8df3eff; test `CitadelPlanTest.ThePlansFootpathLinkGoesToTheTempleAndIsDeletedWithIt`).
- The heart's creation: its collide shape (CreateCollideData 0x468FB0) is the mesh's circle with the heart's own child
  circles (`map_collide::CitadelHeartCircles`). Its map list setup (2.3) is map_cells' own. The alignment bird flock (step 3): the original makes it with the heart (`CitadelHeart::Create` 0x464E20 calls `CreateAlignmentFlock` 0x4651D0); openblack's heart starts without one and the citadel's process makes it on the first turn that is a multiple of 100 (`ProcessAlignmentFlock` in `src/Worship/Citadel.cpp`, 273e745fc), a difference still open. The
  entrance: openblack makes the entrance without one, and no leash; it keeps no model for it (a Mesh would also print a
  footprint). CitadelEntrance::InterfaceValidToTap 0x468F50 / InterfaceTap 0x468EF0 are in ecs::hand_tap
  (Register<CitadelEntrance>).
- The totem: `life::ReduceLife` / `IncreaseLife` (`life::LifeTarget`) and `effects::IsEffectReceiver`
  (the plinth and its icon).
- Scaffold creation: CallVirtualFunctionsForCreation's MobileObject part is the central MobileObjectArchetype (the
  creation index, the Transform: Y angle only, uniform scale, the components::MobileObject the map cells and the
  physics tell the class by **🔍 inferred**, the map cells). **⚠️ approximate** the cells' insert runs before the
  Scaffold part is assigned: nothing in it reads that part. SetPlannedInvalid skips a null pointer. The info is
  info.scaffold.
- Town founding: TownArchetype::Create with a new unique key (openblack's Town::id: the highest + 1) and +0x5B4 =
  0xABA52 (Town::scriptId). The town's magic types, `SetBelief` and GTownInfo +0xF0 at the founding are listed in
  [Pending](#pending).
- **✅** the founded town's forests are measured from its store, as the original: `scaffolds::BuildBuilding` passes
  `town_features::ForestReference(newTown)` (no storage pit yet, so the town's temporary wood pot is made by its
  congregation point and its nearest edge to the town is the reference) to `AssignForestsToTown`. World test
  `ScaffoldWorld.AFoundedTownMeasuresItsForestsFromItsWoodStore` (`test/test_scaffold_world.cpp`): a ring of forests
  1 m inside and outside the reach of the scaffold, taken by the store's distance.
  Testbed scene `building.scaffold_founds_town` (`src/Debug/TestbedScenarioScaffolds.cpp`): a scaffold of five set
  building by a script's SET_ACTIVE 120 units from the only village founds a town by a small wood; the log gives the
  new town, the forests it took and where its temporary wood store stands.
- **⚠️ approximate** map_cells::ForEachTown's order in fn_6EAA80 (`Scaffold::ImpressTowns`): the original walks the
  game's one town list (`GameLists.TownList`, each town's next at +0x75C; the Ghidra export through `xref.py brief`,
  read 2026-11-26), openblack each player's towns in turn, slot 0 to 7 (`src/ECS/MapCells.cpp`); whether the two
  orders agree is not checked.
- **⚠️ approximate** SetPhantomMeshAndPosition: only the mesh is kept; the phantom's matrix, +0x44 / +0x48 and vt +0x1E8
  are not.
- **✅** the plant sound: Object::GetInterfaceStatusWhoLastDroppedMe 0x63A710 == GGame::MyInterfaceStatus 0x555880
  (the plant sound is 2D then). The record is one `LastDroppedObject` (+0x124) per interface status (0x5DC1E0
  0x5DC273..0x5DC28A, and the throw's in `Object::InitialisePhysicsFromHand`), so the local hand's next drop of
  anything else also ends it: openblack's `ecs::last_dropped::WhoLastDropped(s) == creature::LocalPlayer()`, the
  record kept per player's interface (see
  [the last dropped object](../hand/grab-hold-and-throw.md#the-release)). Until 2026-10-21 openblack kept a mark on
  the scaffold, set as a hand let that scaffold go, which another drop did not end.
- Insert is always 1 in openblack.
- The tap split: (not ported) the 3D object's identity matrix with the new translation, +0x44 = 1.0, +0x48 = 0:
  openblack's Transform is both the object's scale (the value) and the drawn one, so only the position moves.
- DestroyThingsInWay: the temporary Game3DObject leak is not ported.
- The creature's mimicry in EndPhysics: a scaffold whose physics ends with a player first offers
  that player's creature the deed of building a house (6 BUILD_HOUSE, 0x4EA900), before the rest of its end and
  without asking whether it was thrown from the hand (`scaffolds::OnEndPhysics` → `creature_mimic::Consider` with
  `creature_watching::Deed::BuildHouse`; test
  `ScaffoldsTest.AScaffoldsEndOfPhysicsOffersItsPlayersCreatureTheDeedOfBuildingAHouse`;
  [the deed table](../creature/mimicry.md#deed-table)).
  Without the deferred deletion the entity is already destroyed
  after Object::EndPhysics, so only then the rest is skipped (its Scaffold::ToBeDeleted part runs through the dead-list
  hook).
- Scaffold deletion: GameThing::ToBeDeleted (vt +0xC) of any object the scaffold deletes is an abode's own clean-up,
  else ecs::ToBeDeleted. The dead-list hook of ecs::ToBeDeleted (abodes::OnToBeDeleted -> DeleteDependancys) calls the
  scaffold's class part for an entity with components::Scaffold, so every generic deletion (the storage pit's
  DoDeleteObjectAndTakeResource 0x63AAB1, DestroyThingsInWay, the physics' BackInMap outside the map) runs it. The class
  part is idempotent, safe to run twice; never call it from inside ecs::ToBeDeleted (it would recurse). The dead branch
  0x6E8421 (+0x68 still set) is not ported.
- Guards: openblack adds a null guard in three places of the scaffold code where the original has none, besides
  SetPlannedInvalid skipping a null pointer.

<a id="where-it-is-in-the-code"></a>
### Where it is in the code

`src/ECS/Scaffolds.cpp` and `Scaffolds.h`:
- `NewPlan`: a new plan at a point, with no info, angle 0 and scale 1.
- `WorkshopOwner`: the scaffold's owner when it is a workshop (used when it leaves the workshop and by the tap split).
- `SpotVisual`: a spot visual at a point; its time argument is not a duration (0 keeps the entry's own life).
- `scaffolds::GetTownForBuilding` looks for the nearest abode with `ObjectType::Abode` within 50 m and takes its town.
- `OnPickedUp`: the hand took the scaffold; the old site is cancelled with no rebuild plan and the owner workshop told.
- The physics hooks of the Scaffold class: `CanBecomePhysicsObject` (no while snapped in an occupied workshop slot,
  `Workshop::k_SlotOccupied`, or as a site), `OnBeforeInitialisePhysicsFromHand` (the destroy flag clears the things
  in the way), `OnInitialisePhysicsFromHand` (sets "dropped gently" when it landed and may replant),
  `OnInitialisePhysics` (tells the owner workshop the scaffold moved) and `OnEndPhysics` (the snap to a slot, the
  building for a gentle drop, or the "no building" puff). `OnEndPhysics` returns the entity that stays, or
  entt::null when it was deleted out of the map; the surplus scaffold of InterfaceSetOutMagicHand is returned, or
  entt::null, and is called after the physics' InitialisePhysicsFromHand (which sets the flag 0x400).

`src/ECS/ScaffoldGhostRules.cpp` and `src/Graphics/ScaffoldGhosts.cpp`, the phantom's draw ([the phantom in the
hand](#the-phantom-in-the-hand)):
- `scaffold_ghost::HeldPoseOf`: the size over the cross-fade and the angle between turns, from the timer, the fade
  phase, the phantom's scale and angle, the drawn time (`game_clock::VisualMs`) and the info's spin, each step a float.
  `scaffold_ghost::HeldAlpha`: the land light's alpha × 0.666666687, truncated.
- `graphics::scaffold_ghosts::Instances`: the ghost of what the player's own hand holds (`GetHeldObject`), while it
  offers a building and has its model (`phantomMesh`), at the hand's Transform through `map_coords::FromWorld` and
  `ToWorld`, placed by `affine::PlacementMatrix`; drawn as a PSys mesh atom is (`RenderingSystem::CollectMeshAtoms`):
  see-through with the global alpha table, sorted on its own, with the cell light `land_light::AtCellShift` at the
  coords as its set colour (no haze) and the cell's colour as its specular. Draw state only: no entity, so the turns'
  state is untouched. Debug: the Land Island window's hand part shows its size, angle and alpha, and "Hide the
  scaffolds' ghosts" leaves it undrawn.

`src/ECS/Components/Scaffold.h`, the flags and timers:
- `Scaffold::k_FadePhase` (bit 0, the phantom's cross-fade), `Scaffold::k_HoverDone` (bit 1, the hover test done this
  hand turn), `Scaffold::k_FeedbackMask` (bits 2..5, the "no building here" counter), `Scaffold::k_FoundsTown` (bit 8,
  the plan founds a town; cleared when the phantom changes to a building that is not `AbodeNumber::TownCentre`),
  `Scaffold::k_NoPhantomRotation` (bit 9, set by SET_PROPERTY ANGLE through `scaffolds::SetPhantomAngleByScript`), `Scaffold::k_DroppedGently` (bit 10) and
  `Scaffold::k_Destroy` (bit 11, SET_SCAFFOLD_PROPERTIES' destroy).
- `Scaffold::k_FadeStart` (400) and `Scaffold::k_FadeStep` (100 per hand turn): the cross-fade timer.

`src/ECS/Archetypes/CitadelArchetype.cpp` and `CitadelArchetype.h`:
- `CitadelArchetype::CreatePlanned`: null unless the heart info's mesh suits a fixed object at the plan's point,
  angle and scale; else it goes on with `CreatePlannedNoFixedCheck`.
- `CitadelArchetype::FlattenedAltitude` (`FlattenedAltitude`): the land flattening's blend for one cell,
  `truncate(a t + (1 - t) A) & 0xFF` in float.
- `HeartInfo`: the heart info record of the script's N3 (one record kept, N3 = 0 on every shipped land).
- `CreateEntrance`: the entrance object at the heart's point, pointing back at its heart, with no Mesh and not in the
  map cells.
- `CitadelArchetype::RegisterTapHandlers`: registers the entrance's tap handlers once (later calls do nothing);
  `CreateHeart` calls it.
- The citadel plan tests check that a citadel plan's abode type is `AbodeType::Citadel` (GetAbodeType 0x467E30 gives
  0x804) and that its site has no town.

### Test hooks

- `OPENBLACK_TEST_BUILD_AT="<x>,<z>[,<desire>]"`: forces the building of the planned building at that point, as
  the script command BUILD_BUILDING does (desire 1 by default).

## Pending

- **Verify with xref/oracle:** the **🔍 inferred** and **⚠️ approximate** marks on this page. Each is settled by reading the function named next to it (`python tools/xref/xref.py show <function>`) and, where a number is in doubt, by an oracle run of that function (`tools/oracle/GUIDE.md`).

- A wonder drawn with wooden fences: the mesh choice and the sub-meshes drawn were read and match (see
  [Scaffolds](#scaffolds-choosing-the-building-and-the-wonders-power)); the fences are the model's own scaffold
  sub-mesh, drawn while the wonder is below 80 % built. Still to measure in a run: that a wonder site's build percent
  rises as in the original (a site that stays low keeps showing mostly the scaffold), with a testbed scenario that
  builds one (settled by that scenario's run).
- Town founding: the town's magic types (IsMagicTypeHeld / AddMagicTypesHeld), `SetBelief` and GTownInfo +0xF0 are
  not set at the founding as the original's (settled by porting those three steps of the founding with a test).
- The tap split: the 3D object's identity matrix with the new translation (+0x44 = 1.0, +0x48 = 0) is not ported, as
  openblack's Transform is both the object's scale and the drawn one (settled by showing the drawn split piece the
  same, or by porting the matrix).
