# Fights

## Summary

Two creatures fight in an arena. The original has no fight camera mode: the player's own camera keeps a fight state,
and when the fight starts it either watches it (flies to the arena and orbits the fighters) or only plays the spirits'
remark. The watched fight shows a panel of the two fighters' health and stamina; at its end the camera lingers 3 s.
Inside a fight, a miracle's blow goes to the fight health (taken at 0.1 while blocking) and makes the creature reel;
a faint, from a fight or from anything else (a destroying effect, the tornado), ends the fight.

openblack has the fight start's watch rule, the arenas list, the camera's watch and linger through the agreed
`camera::FightWatch`, the panel, blocking, the reel, fainting, the scripts' fight natives and the player's presses in a
fight. Land 1's creature lessons make the Guide's creature and fight it with the player's (`CreatureDevGuideTeachesFight`);
the verification runs end long before that, so none reaches a fight. This page owns the fight camera; the player
camera's other modes are in [The player camera](../camera/player-camera.md).

## The original

The `LH3DCreature` classes have no bodies in bw1-decomp; the camera's field names are those of
`src/Black/CameraModeNew3.h`.

### Fights: the camera

- **There is no fight camera mode.** The player's camera `CameraModeNew3` has a fight state (`HasFight` +0x44, the
  arena +0x48, `FightDistance` +0x58, `FightTimeLeft` +0x5C, `FightStatus` +0x64).
- **The creature's fight start** (an unnamed function at 0x5036C0, inside the wrongly sized symbol
  `SubStatePerformAddVillagersToDance`): once `LH3DCreature` fn 0x484410 has taken the arena's position and radius,
  it makes reaction 0x13, counts the fight (+0x178), and asks the camera: `GGame::GetCamera` 0x5037D8, its current mode
  `dynamic_cast` to `CameraModeNew3` (0x5037FB). Only the player's own mode calls `StartFight(GArena*)` 0x45A4D0
  (0x50380A); any other mode (a script's) does nothing, not even the remark. There is no owner test there.
- **`StartFight` 0x45A4D0:** nothing when the arena or either fighter (+0x38, +0x3C) is null (0x45A4DD..0x45A4F3).
  It sets `HasFight` and the arena, then a local "watch" flag = 1, cleared when `WantToQuitFight`
  (`WantToQuitFight(camera position, screen centre +0xF0, 1.0)` 0x45A390) is true (0x45A539). It **watches** when
  (either fighter's `GetPlayer` (vt 0x1C) is the local player's, and either fighter has `Flags` +0x24 & 0x400,
  controlled by script) or the watch flag is still set, that is the camera already looks at the arena
  (0x45A53D..0x45A5AC). Watching sets up the camera's fight state and flies to the arena (0x45A5B2..0x45A71D).
  **Not watching** (0x45A72A..0x45A7B7) clears `HasFight` and the arena and, when `MyInterfaceStatus` is set and a
  fighter is the local player's (the first fighter tested first), plays the spirits' `CreatureFight` remark
  fn_0071CD40 (help list 12, [audio](../audio/engine.md)) for it; fn_0071CD40 does not use its creature argument. The camera
  does not move.
- **The start, read whole** (0x5036C0) 📼 1.20 only: run by a creature in its Fight activity; it waits (returns 0) while its 3D
  body performs a body action (`IsPerformingBodyAction` 0x4842D0: +0x4994 ≠ 0), takes the arena from its own +0x10A0
  or else from the plan's object's (0x503737..0x503746), and calls the 3D start 0x484410 with the opponent's 3D, the
  arena's position (+0x14 / 6553.6, y = land + +0x1C) and its radius (vt+0x60). 0x484410 refuses while a body action
  runs, when the body lacks animation 0x7A, 0x7B or 0x7C, or while +0x51EC is set; else it stores the opponent
  (+0x528C) and the arena (+0x4A98..+0x4AA4) and enters state 0x16. Only then come the reaction, the count and the
  camera. Both fighters run it (read 2026-11-19): the fight's agenda gives the first creature the FIGHT sub-action as
  its main one and orders the other creature to run it too (bw1-decomp `CreatureAction.cpp` 740-744,
  `AddOrder(other, CREATURE_SUB_STATE_ACTIONS_FIGHT, ...)` then `AddMainSubAction(CREATURE_SUB_STATE_ACTIONS_FIGHT, ...)`),
  so each fighter's duel start makes its own reaction for its own player, counts its own fight and asks the camera:
  the camera is told twice a fight, the arena's maker as its first fighter both times.
- **The arenas the camera asks for.** Besides the arena `StartFight` is given, the camera reads the game's list of
  arenas (head g_game +0x205C7C, next +0x48, count +0x205C80) when it lingers over one or is double clicked onto one
  (0x45BB64.., 0x45DFC5..), and each frame asks its own arena `IsAvailable` (vt +0x2C, 0x45A9B1..0x45A9CA). Of an
  arena it reads the fighters (+0x38 the creature that made it, +0x3C its opponent, set by fn_00424AB0 at
  0x424AC7..0x424ACE), `GetPos` and `GetRadius` (vt +0x60, 0x424780: +0x30). A new arena (fn_00424820, made by
  fn_00424E70 from the creature's fight start at 0x507566 and from `GScript::GetArena` 0x6F4C36) is pushed at the
  list's head, so the list runs newest first. On the creature's path the arena's position is a MapCoords of the two
  creatures' middle, (FtoL(midX × 6553.6), FtoL(midZ × 6553.6)) with **altitude 0** (0x5074B1..0x50750C): `GetPos`
  gives the middle quantised to a map position, and the land's height there.
- **The arenas' list** 📼 1.20 only: only fn_00424E70 makes arenas (from the creature at 0x507566 and `GScript::GetArena`
  0x6F4C36). The creature's path 0x507480 does nothing when the partner (mind +0x1BE8) already has an arena
  (+0x10A0); else it takes the middle of the two 3D positions as MapCoords (altitude 0), calls `SetRequiredSpeed` on
  both, and d = [[3D+0x5198]+0x6403C] × 10 (the route follower's target speed). fn_00424E70(pos, a, b, d): r = fn_00424FB0
  (below); fn_00424E00 gives the nearest listed arena strictly closer than d, whose radius then becomes min(its
  radius, r) (0x424EA1..0x424ECD; the smaller, not the larger as once written) with +0x40 = 0; else, for t = 1.0,
  0.9 … while t > 0.59, a free-place search (0x4DFC80, a cell grid round pos; creature +0x400 = 250, +0x3FC = 2·t·r)
  and, where it finds a place, a new arena of radius t·r pushed at the list's head with +0x40 = 1; none found gives no
  arena and the sub-state returns 1. fn_00424AB0 then stores the fighters, sets +0x34 = 1 and plays sample 0xB0 at
  the arena. The maker's `StopWhatIAmDoing` (0x475BEB..0x475C07) deletes an arena it made (+0x40:
  `GArena::ToBeDeleted` 0x424960 unlinks it and, through `GameThing::ToBeDeleted` 0x56FB70, sets +0xA |= 1, so
  `IsAvailable` turns false), or clears a reused or script arena's fighters and +0x34 (fn_00424B60).
  `GArena::ToBeDeleted` also removes the reactions the arena started at once (0x4249C5 calls
  `Reaction::RemoveAllReactionsInitiatedByObject` 0x6E4750, its `ReactToFight`); openblack does the same in
  `ecs::ToBeDeleted` for a deleted `Arena` (test `DeadlistHookTest.ObjectDeleteOfAnArenaRemovesItsReactions`;
  openblack's arenas are the scripts' and the loaded ones, so a script's delete of one).
- **The radius and the range** 📼 1.20 only: fn_00424FB0 gives 15 × max(3D +0x90 of a, of b) × 2.6 ([0x9C95F8]), within
  [0, 60]. ✅ v1.42 (`GArena::GetArenaRadius` 0x424FB0, 2026-11-03): b's size × 15 is compared with a's
  (`fcomp`, `test ah, 1`), and a's taken when b's is less or either is not a number, else b's; that size is read again,
  × 15 (0x424FFE), × [0x9C95F8] (0x40266666, 2.6, in `.data` but written by nothing); below 0 or not a number 0
  (0x425014), above 60 60 (0x42502A), each step a float at the 24-bit FPU. The 3D's arena radius +0x4AA4 has three readers: `CheckFightQueue` 0x489546 takes the queue only while
  the opponent is within 0.8 R ([0x8CF09C]) of the middle; `StartFightAction` 0x4846E0 (state 0x17) refuses the steps
  0x8A, 0x8B and 0x8C (back, right, left) while the creature itself stands beyond 0.8 R and [0xC64214] is 0 (set to 1
  only by the keep-in rule's own steps, [below](#fights-the-arenas-edge)); the block recoil (0xC6, 0x486F27) moves the body only to a place strictly inside 0.8 R.
- **The end of a fight.** fn_0045A800 starts the camera's 3 s linger (if `FightStatus` is 0: `FightTimeLeft` = 3000
  when ≤ 0, `FightStatus` = 1; so a second call is harmless). The creature side calls it, after the same
  `dynamic_cast` to `CameraModeNew3`, from:
  - **fn_004845F0** (0x48466D), the `LH3DCreature`'s end of a fight: it clears the opponent (+0x528C), calls the
    linger with no owner test when the fight state +0x4994 is 0x16, 0x17, 0x18, 0x1A, 0x1B, 0x1D, 0x20, 0x21 or 0x22
    (start, stance, action, the block's start, block and end, the three cast states; not finish, the block recoil,
    faint or get up), and takes `(1 − fight health +0x4AA8) × 0.25` off the creature's life (vt 0x5B0);
  - **the "Fight" action's running sub-state 0x503830** (its sub-states are set up at 0x4F9FC4..0x4FA03A: 0x503600,
    the start 0x5036C0, this one, 0x503A50), at 0x5038A6, reached three ways, each time only for the local player's
    creature: (a) its body action is over (0x503842; exactly "the 3D body no longer performs a body action",
    0x50383D..0x503844); (b) the opponent's life (vt 0x11C, the plan's object's) is gone, at 0 or below, and it is not
    script-controlled (Flags +0x25 & 4 clear): the `GeneralGood` remark fn_0071CDF0, reaction 0x28, a win (+0x17C),
    fn_004845F0, then the linger (0x503A1F); (c) its `LH3DCreature` has no opponent any more (+0x528C = 0,
    0x5039B6): the `GeneralBad` remark fn_0071CD70, fn_004845F0, then the linger. Ours: the good remark in
    `CreatureFightSystem::Win` for the local player's winner not controlled by a script, the bad one where a duel ends
    because its opponent has gone; reaction 0x28 is not made yet.
  `EndFightNow` is never called by the fight.
- **No time limit** ✅ v1.42 by xref: the running sub-state 0x503830 returns 0 (goes on) while the body's opponent
  +0x528C is set and the opponent's life is above 0 (or it is script-held); it counts no time. `EndFightSoon`
  0x45A800 is the camera's linger only (all four callers pass 1). So a fight nobody directs, both sides fought by the
  computer, ends only when a landed blow takes a fight health to 0 or less (`DoFightActionAction` 0x48A5E0: loss
  0.05 high, 0.03 middle and low, × the force, × 0.1 blocked, through `ReduceFightHealth` 0x480380), the winner's
  show-off plan and the loser's `Faint`, or when something outside stops it.
- **The fight music** 📼 1.20 only: `GInterface::ResetActionState` sets interface state 0x10 when vt+0x40C holds, the camera
  mode is a `CameraModeNew3` with `HasFight` (+0x44, read at 0x5D2A3A), fn_005D2990 holds (g_game+0x250538 set and
  the interface player's creature fighting, `IsFighting` 0x47B1C0: 3D +0x528C ≠ 0) and the hand holds nothing
  (`GetFirstObjectInCurrentHand` 0x5DC130). fn_00427660 plays the fight music when the local player has a creature
  (+0xA64) and either that state is 0x10 or an arena in use (+0x34) with that creature as a fighter (fn_00425060) lies
  under 100 ([0x8AB41C]) from the camera's point [0xEA1DB8]
  ([GameMusic::ProcessMusic and its sources](../audio/music.md#gamemusic-processmusic-and-its-sources)).
- **Can it happen on Land 1 or Land 2?** Yes, on Land 1. Its creature lessons make the Guide's creature
  (`CreateGuideCreature`, refs/chl/CreatureGuide.txt:23404, `create 12 …`), and `CreatureDevGuideTeachesFight`
  (:25492, run from LandControl1.txt:68102) forces a fight between it and the player's creature, turns both creatures'
  own fighting off (:26001, :26004) and waits for the player's own moves: the Guide reeling from a blow (:26093), more
  than two blows queued (:26215), a block (:26336) and a step (:26502). Only the player's presses
  ([The player's presses](#fights-the-players-presses)) get the lesson past them. The other makers of a second
  creature are the playground scripts' `CREATE_CREATURE_FROM_FILE` and the debug spawner.

#### Player camera: watching a fight

`CameraModeNew3` keeps a fight of its own (bw1-decomp names, `CameraModeNew3.h`): `HasFight` +0x44, the `GArena` +0x48
(fighters at +0x38 / +0x3C), `Yaw0` +0x50, `Pitch0` +0x54, `FightDistance` +0x58, `FightTimeLeft` +0x5C (int ms),
`TimeInArena` +0x60 (int ms) and `FightStatus` +0x64 (0 on, 1 lingering, 2 ended). The addresses come from the
disassembly of the fight camera's functions.

- **`StartFight(GArena*)` 0x45A4D0:** returns at once without the arena or either fighter (0x45A4DD..0x45A4F3). Then
  HasFight = 1, the arena, and the in-view test `WantToQuitFight(GetPos, +0xF0, 1.0)` (0x45A530). It watches when a
  fighter's `GetPlayer` (vt +0x1C) is the local player and either has Flags +0x24 & 0x400 (controlled by a script), or
  when the arena is in view (0x45A53D..0x45A5AC). Watching (0x45A5B2..0x45A71D): FightDistance = 5.5 [0x9CE6C4],
  Yaw0 = π/2 (0x3FC90FDB), Pitch0 = 0.408407 (0x3ED11ABA), FightStatus = FightTimeLeft = 0, +0x4C..+0x4E = 0,
  +0x2D0 = 1 (the first frame), the turn zoomer +0x210 zeroed field by field and the focus Zoomer3d +0x240 / +0x270 /
  +0x2A0 `SetPosition(0)`, +0x78 = 0, then `FlyToPosFoc(pos, foc, 0)` (vt +0x50, 0x45A71D) to the view fn_00458E50
  builds (below), with P the arena's centre (`GetPos` vt +0x100: x and z × 1/6553.6 [0x8AA3A4], `GetAltitude` + its
  altitude; the quantised MapCoords summed at 0x45A646..0x45A68B) and Q = (P.x + r, P.y + r × 0.5, P.z) with
  r = `GetRadius` (+0x30). The creature's arenas are made with altitude 0 at the quantised middle of the two fighters
  (0x5074B1..0x50750C), so P.y is the land there. Not watching (0x45A72A..0x45A7B7): HasFight = arena = 0, and the
  `CreatureFight` help sprite fn_0071CD40 for the local player's fighter; the camera does not fly.
- **The fly-to view, fn_00458E50(from, focus, &pos, &foc) 0x458E50** (cdecl; its callers are StartFight 0x45A706 and
  `CameraModeFollow::Update` 0x44C867): foc = focus; heading and pitch from `GetHeadingAndPitchFromPoints(from,
  focus)` 0x4428D0; d = |focus − from| (3D, float subtractions, (dz² + dy²) + dx², a float); d < 50 [0x8C6CA4] →
  (50 − d) × 0.8 [0x8C4A04] + d, then d > 100 [0x8AB41C] → (100 − d) × 0.1 [0x8AB22C] + d (not a number passes both
  unchanged); heading = `FindBestAngle(heading, d, focus, &pitch, null)`; pos =
  `SetPointFromPointDistanceHeadingAndPitch(focus, d, heading, pitch)` 0x442810. It touches no zoomer. No random draw
  in its tree (`__ftol` is the only runtime call).
- **`CameraModeNew3::FindBestAngle(heading, distance, point, &pitch, &score)` 0x458F40** (static, cdecl): for each of
  32 headings heading + i × π/16 [0x8AB504] (a float), the score is the sum over j = 3..7 of point.y − the land's
  altitude at `SetPoint(point, j × distance × 0.125, that heading, 0)` (map coords (m × 65536) × 0.1, truncated), plus
  50 × cos(i × π/16) (50 a double, `fcos` of the float i × π/16); the first strict maximum wins (from −1e20,
  0xE0AD78EC; ties keep the lower i). The same loop computes `SetPoint(point, distance × 0.3, heading + i × π/16, 0)`
  and its altitude and does not use them. Then the pitch: pitch × 0.2 [0x8AB244] + (normal pitch × 0.5) × 0.2
  [0x8C7C68, a double] + 3π/25 (0.37699114390179034 [0x8C7C60], a double), where the normal pitch is
  `GetHeadingAndPitchFromPoints(point + n, point)`'s with n = `GetNormal` at the point's map coords (1.5393804 on level
  land); ≤ π/8 [0x8C6CA0] (or unordered) → π/8, else ≥ π/3 [0x8C79E0] → π/3. Returns heading + best × π/16; `score`
  gets the best score when not null. On level land the arena's view keeps the heading (3π/2, back towards the centre)
  and gets the pitch 0.2 × atan(−0.5) + 0.1539 + 0.3770 ≈ 0.4382. The double click's flight calls it too (0x45E22F).
- **The hand-over:** the fly-to runs once, in StartFight; the per-frame orbit never calls it. The orbit runs from the
  next `Update` and writes the frame's origin and focus, but while +0x100 is set the tail gives the zoomers the
  flight's legs instead (see [Player camera: flights to a place](../camera/player-camera.md#player-camera-flights-to-a-place)).
  After about 0.75 s the last leg is set and +0x100 cleared (that frame skips the orbit's place too); from the next
  frame on the orbit's place replaces the last leg. So the view of the arena is an approach, not reached and held. The
  orbit's zoomer time [esp+0xB8] (0 each frame at 0x45E359, set at 0x45E3C3..0x45E408) is 2.5 [0x8C581C] × (GCamera
  +0x68 > 2 [0x8C7BC0] ? 0.8 [0x9CE6C0] : 2 [0x8C7BBC] + (0.8 − 2) × +0x68 / 2): 2 s once the mode has run 2 s, 5 s
  right after a mode change. It is set only when the orbit runs, after its skips and its HasFight, arena and fighters
  tests (0x45E350..0x45E3A4). Not zero, it replaces the tail's time for the origin and the focus
  (0x460229..0x46024A, after the self tilt's 1 s at 0x460216); the flight's legs (0x460390..) keep their own times.
  - The mode seconds, GCamera +0x68 (see [GCamera and its zoomers](../camera/game-camera.md#gcamera-and-its-zoomers)):
    `GCamera::Update` adds the frame's camera seconds (`GGame::GetCameraTimeInc` × 0.001, at most 0.1,
    0x441F95..0x441FC1, also kept at +0x6C) at 0x441FCD, before the current mode's Update; `SwitchToViewMode` sets it
    to 0 for any mode pushed (0x441D30: the script mode, a dual camera, a follow camera), and `PopViewMode` for any
    mode popped (0x441C86, back to the mode below; 0x441CB9, the last one popped and a new CameraModeNew3 made);
    fn_0044BB30 sets it to 2 (0x44C141). StartFight does not touch it: the player's mode goes on, so a fight started
    2 s or more after the last mode change eases in over 2 s.
- **Its callers:** the creature's fight start 0x50380A (when the camera's mode `dynamic_cast`s to CameraModeNew3; a follow camera, Creature Mode's among them, is not one, so a fight starting while it follows is neither watched nor remarked on; openblack: only the player's model has a fight watch, test `CreatureCameraModel.HasNoFightWatchSoAFightStartingLeavesTheFollowAlone`);
  lingering in `Update` 0x45BB64..0x45BCA1 (not fighting, the screen-centre ray on the land +0xC8, and for an arena
  of the list g_game +0x205C7C, linked by +0x48, both the camera and its focus strictly within its radius across the
  land, with both fighters: TimeInArena += g_delta_time, StartFight above 1000 ms; TimeInArena is only reset while
  HasFight, 0x45A980; openblack: `DefaultWorldCameraModel::Update` with `fight_orbit::ArenaUnderView` over
  `CreatureFightSystemInterface::GetArenas`, the time in `_fight.overArenaMs`, then `StartFight`); and the double
  click's flight onto an arena 0x45DFC5..0x45E086 (feature 0x10; not the give-up flight [esp+0x4B], not fighting
  +0x44; for each arena of the list g_game +0x205C7C, linked by +0x48, its map position (vt +0x100, x and z × the map
  scale; the altitude `GetAltitude` 0x803090 read and dropped) against the target's x and z: d = √(dx² + dz²) as a
  float, and the first arena whose radius (vt +0x60) is greater than d, whoever is in it, gets `StartFight(arena)`
  0x45A4D0 and the flag [esp+0xC3] (the follow of the object double clicked, `CameraModeFollow` 0x45E321) cleared;
  the flight to the point goes on after it, 0x45E08B; openblack: `UpdateModeFlying` with `fight_orbit::ArenaAtPoint`,
  before its own test of the screen-centre hit; the follow itself is not ported).
- **`WantToQuitFight(camera, focus, k)` 0x45A390:** false without HasFight, the arena or +0xC8. With r = GetRadius
  (vt +0x60) × k and the across-the-land distances (dz² + dx², the arena's altitude read and dropped): true when
  r × 3.2 [0x8C7C8C] < |arena − focus| and r × 4.2 [0x8C7C88] < |arena − camera|, or r × 6 [0x8AB35C] < |arena −
  camera|. StartFight passes `LH3DCamera::GetPos` and the screen-centre hit +0xF0 with k = 1.
- **`Update` 0x45A971..0x45A9CA, first:** with HasFight, TimeInArena = 0; FightStatus 1 counts FightTimeLeft down by
  the frame's game ms g_game +0x205D48 and turns 2 below 0 (`jns`); FightStatus 2 → `EndFightNow(1)`; else an arena
  gone or not `IsAvailable` (vt +0x2C) → fn_0045A800(1) and arena = 0. Then (0x45AA7A..0x45AAB7) with HasFight, an
  arena and mouse mode 0 or 2: +0x12C = the focus and +0x4C..+0x4E = 0.
- **Dragging away 0x45BAFF..0x45BB5F:** after the screen-centre ray, when 1.5 × 3 [0x9CE60C × 0x8C2C50] < +0x78,
  `WantToQuitFight(camera, +0xF0, 0.75)` and the mouse mode +0x8C & 1 (the previous frame's: +0x8C is set later, at
  0x45BDE9): `EndFightNow(0)` and `UpdateClickParams(camera, focus, 1)`. +0x78 is the time since the camera's last
  flight began: += the camera's seconds every frame (0x4601A7..0x4601B7), 0 at StartFight, 0 / 0.75 / 0.75 / 0.01 for
  the double click's 100 / 60 / 30-15 / give-up flights (0x45E13D..0x45E1DD), 0 at a flight's last leg (0x4603EF).
- **The turn and tilt (0x45C6A8..0x45C8A9, 0x45D2B2, 0x45DCCF):** Yaw0 += turn × π / w (with feature 2) and the edge
  rotate's angle; Pitch0 −= tilt × 0.002 (with feature 1, or with a local flag, 🔍 inferred the self tilt), and +=
  the pitch drag's step (the other way from the camera's own pitch).
- **The keyboard skip [esp+0xCF] (0x45E36F):** 0 each frame (0x45B930). With feature 8 (`GetCameraFeatures` & 8,
  0x45C943..0x45C948) a keyboard move input [0xC5B0D4] or [0xC5B0D0] not 0 first reports Drag (`CameraHelpCallback`
  0x308 with the input mask [esp+0xB8], 0x45C94E..0x45C986, in any mouse mode); then, in mouse mode 2 (+0x8C,
  0x45C98E: camera input, nothing gripped), the move is added to the frame's origin [esp+0x14], focus [esp+0x3C] and
  the click focus (0x45C9A1..0x45CAA7), and with either input still not 0 the flag is set (0x45CAD0). That block is
  the only one in `CameraModeNew3::Update` that applies the keyboard moves; the other uses of [0xC5B0D0] / [0xC5B0D4]
  there test them (0x45AD12..0x45AD38, 0x45B86F..0x45B882) or clear them (0x45ADAF, 0x45AE68, 0x45BE2C, 0x45CC08).
  So in mode 2 a keyboard move skips the orbit that frame and the move stands; the watch goes on (no keyboard input
  ends it: the drag away needs mode & 1). The flag reads only the move inputs, not the turn [0xC5B0C8], tilt
  [0xC5B0C4] or zoom [0xC5B0CC]; and the move inputs are written only in `ProcessKeyMovement`'s branches without a
  modifier (0x4583E1, 0x458456, 0x4584BC, 0x458530; the edge scroll writes none), while during a watch
  `IsRotateKeyModifierActive` 0x457F30 is on (HasFight and the arena) unless ZOOM_ON, which zooms and turns. So with
  the watch on when the keys are read, a movement key tilts or turns (or zooms) and never moves the camera over the
  land: the skip is reached only when the keys were read without the watch and the next `Update` runs it (the keys
  are read after the update, `GGame::Loop`: a watch that starts between). Checked 2026-10-24.
  openblack's `TiltZoom` follows both needs (2026-11-09): it moves only with feature 8 and with the land not gripped
  (`_gripping`, mouse mode 2; mode 3, a grip with another camera input, reports Drag and does not move), as
  [the movement keys](../camera/player-camera.md#player-camera-features-camerahelp) say; the orbit, when it runs, still
  replaces the move (test `WorldCameraMouse.WithTheMiddleButtonTheKeysMoveTheCameraOnlyWhileTheLandIsNotGripped`).
- **Watching, each frame (0x45E37E..0x45E8D6):** skipped while +0x8C is 1 (the land alone dragged), or 2 with
  [esp+0xCF] (0x45E36F, above); needs HasFight, the arena and both fighters. With A = +0x38 and B = +0x3C, their
  LH3DCreature (+0x160 → +0x58) positions +0x78 and radii +0x5228 (`Creature::GetRadius` 0x4792C0; set by
  `LH3DCreature::SetSize` 0x48064C):
  - the middle (A + B) × 0.5, its y raised by (fn_004867B0(B) + fn_004867B0(A)) × 0.25;
  - d = |A − B| across the land; with a zoom ([esp+0xC8] = the zoom delta, [0xC5B0CC] × 0.0015 × the zoom scale) ≠ 0,
    FightDistance = ((((d + rB × FD) + rA) + zoom × 0.3) − d − rA) / rB (0x45E47D..0x45E51F);
  - FightDistance > 40 [0x9CE6C8] → `EndFightNow(0)` (0x45E538), and the frame goes on; then FD ≤ 0 → 0, FD < 40
    or 40; Pitch0 ≤ 0.241661 [0x8C78E0] → it, < 1.32914 [0x8C7C98] or it;
  - the distance (d + rB × FD) + rA (0x45E5A9..0x45E5EE);
  - the heading of B − A by fn_007FAA50 when |x| or |z| > 0.01 (the double 0x8C7A10), else the turn zoomer's value;
  - the first frame (+0x2D0): the turn zoomer and the focus Zoomer3d set to the heading and the middle, +0x2D0 = 0;
    otherwise the turn's destination value + W(W(heading) − W(value)) (W = fn_0045A8C0: as it is within [−π, π], else
    (t − ftol(t)) × 2π with t = a × 0.159155 [0x8C7C90], then twice: > π − 2π, < −π + 2π) and the focus' the middle,
    both speed 0 over 5 s (`SetDestinationWithSpeedAndTime`); both step with the camera seconds (the turn inline, the
    Zoomer's own update);
  - the origin `SetPointFromPointDistanceHeadingAndPitch(focus, distance, Yaw0 − turn, Pitch0)` 0x45E89C; +0x12C =
    the focus; the mode switch [esp+0xB4] = 3 (no mode case runs); RotateAroundPoint +0x88 = 0. The tail (the self
    tilt's height 0x45F10B with feature 0x40) still runs after it.
- **Ending:** `EndFightNow(int)` 0x45A830: with [0x9CE6BC] (= 1) or the argument, HasFight = arena = FightTimeLeft =
  0, FightStatus = 2. fn_0045A800(int) 0x45A800: with [0x9CE6BC] or the argument, and only while FightStatus is 0,
  FightTimeLeft = 3000 when ≤ 0, FightStatus = 1; a second call does nothing. Its callers: `Validate` 0x45A8AF,
  `Update` 0x45A9C5, fn_004845F0 0x48466D and 0x5038A6 (the fight's end, above).
- **Features (`GetCameraFeatures` 0x456260, vt +0x58):** HasFight ? EnabledFeatures & ~0x10 : EnabledFeatures. Of its
  17 calls in `Update` only 0x45DDA3 tests 0x10: the double click's flight and the give-up flight are off while a
  fight is watched, the 3 s linger included. EnabledFeatures itself does not change.
- **Tricons (`UpdateTricons` 0x459398..0x45939F):** with HasFight, +0x90 &= ~2, the Pitch zone; the classifier then
  cannot start an edge pitch drag. The pitch icon still shows from +0x94 & 2 (the tilt input, or HandStatus 5 / 6;
  0x45934B..0x45936E, 0x45943C..0x45946C).

#### The fight's panel

- **Where it is drawn** [V]. fn_005CCAB0, the help text's frame callback (symbols.txt wrongly folds it into
  fn_005CBEC0), is called only from fn_005CD020 (at 0x5CD037), registered at 0x5CAD75 (0x5CAD74..0x5CAD81) with
  `RegisterFinishFrameCallback(20000, after = 1, 0x5CD020)`, so it runs inside `LH3DRender::FinishFrame` 0x82F460 in
  the "after" callbacks. The whole callback is skipped when g_game+0x250188 is set (0x5CCAD4 → 0x5CCE41) or the
  HelpSystem (g_game+0x25005C) is null (0x5CD035). It calls fn_00456270 at 0x5CCCD5 (0x5CCC7E..0x5CCCD5) when the game
  runs (g_game+0x250538, set to 1 in `GGame::Init` 0x54FCDC and to 0 in `Close` 0x54ECE4), the camera's current mode
  (`[cam+0x58]` index into `cam+0x28`) is a `CameraModeNew3` (a `dynamic_cast` at 0x5CCCC0, so no panel under a
  script camera mode) and its `HasFight` (+0x44) is set (loaded at 0x5CCCCC).
- **fn_00456270, the panel's draw** [V]: it needs the mode's arena (+0x48), the arena's two fighters (+0x38 and +0x3C)
  and each one's `LH3DCreature` (`[creature+0x160]+0x58`) (0x456270..0x4562A5), and calls
  `fn_00516CB0(h0, s0, name0, h1, s1, name1, 0xFF)` (0x4562A7..0x4562D6) with each fighter's fight health
  (LH3DCreature +0x4AA8), stamina (+0x4AAC, as `CastSpellOnObject` reads it) and name (Creature +0xE0).
- **fn_00516CB0** [V]: draws nothing in the sequence mode (g_game+0x205A28), under an active SetupBox (+0x94) or with
  alpha below 1 (0x516CB5..0x516CDD); sets `SetupThing::DrawAlpha`; then one see-through box (`DrawBox` 0x5F000000,
  0x516DD0) and a loop of two rows (0x516E46..0x51705E), fighter 0 first and the second row 3.5 units below it
  (0x516E3A, 0x517049); per fighter the health and the stamina clamped to [0, 1], two bars (fn_00516B00) and the name
  twice (`DrawText`, a black shadow 2 pixels down and right, then white, 0x516FB0..0x517038). The health bar's colour
  runs red → yellow → green around 0.5 (0x516F27..0x516F94); which bar is which colour on screen 📼 1.20 only.
- **The layout** 📼 1.20 only: its unit is u = the screen height (word [0xE8505A]) / 70, a whole number (0xEA0EA0EB, sar 6);
  33·u and 9·u are formed (0x516D6C..0x516D86); fn_00516B00 draws each bar's frame (0x413C20) and its fill to
  ftol((x1 − x0 − 6) · v + x0 + 3), kept within [x0, x1], with black one-pixel lines. The pixel layout was
  transcribed against v1.42 on 2026-11-15 ([the panel](#the-panel), `creature_fight_hud::Compute`).
- **Which fight** [V]. Only the one the camera watches: `HasFight` is set by the camera's `StartFight` 0x45A4D0
  (0x45A50A) and cleared there at once when it does not watch (0x45A72A); nothing searches the duels. So the local
  creature's own fight shows no panel unless it is watched.
- **The linger** [V]. The 3 s linger (fn_0045A800) only sets the time left and the status (0x45A818..0x45A826);
  `HasFight` and the arena are cleared by `EndFightNow` when the time runs out (0x45A983..0x45A9AA; it clears them at
  0x45A842..0x45A84B), or the arena alone earlier when it is no longer available (`IsAvailable`, vt +0x2C = GameThing
  0x401810, `!(byte +0xA & 1)`; 0x45A9B1..0x45A9CA). So the panel stays up through the linger while the arena is
  there.
- **The rows** [V]. The first row is the arena's +0x38, the creature that made the arena (the maker 0x507483, only when
  the opponent has no arena +0x10A0 of its own, calls fn_00424E70 then fn_00424AB0(maker, opponent) at
  0x507579..0x50757D, which stores +0x38 and +0x3C at 0x424AC7..0x424ACE), the second its opponent: not "the local
  player's creature first".

##### The frame order around the panel

`FinishFrame` 0x82F460 [V unless marked]: the Z-sorter's flush fn_0082F280 (0x82F480); the "before" callbacks
(0x82F49C..0x82F4C7); the sun glare fn_0086BB60 (0x82F4C9); a Z-reset full-screen quad (0x82F5F6..0x82F614); the
**cinema bars**, two rectangles drawn at once by fn_0081E590 (it draws through DrawAndClip2D, it does not queue) when
[0xEB9950] is set (0x82F652..0x82F6DD); the "after" callbacks (0x82F6E5..0x82F718), in ascending priority 📼 1.20 only, among
them the help text's 0x5CD020 (20000): fn_005CCAB0 draws the dialogue box and texts (fn_005CC760 at 0x5CCC72,
fn_005CBF10 at 0x5CCC79), then **the fight's panel** (0x5CCCD5), fn_0050B2B0, the multiplayer block and the KMIcons
(0x5CCE41), then **the status panel** fn_005178D0 (0x5CD03C); then the video callback (0x8000) and later ones;
fn_00836200 (0x82F74E); the **screen fade** fn_0086FEE0 (0x82F753), only when the fade alpha byte [0xFA51DB] is set,
a full-screen quad with **the bars drawn again** over it when [0xEB9950] is set (0x870130..0x8701AB); EndScene
(0x82F7D3). So both panels are drawn after the bars and after the dialogue and help text, and before the fade; under
a fade the fade covers them and the bars are drawn again on top. Whether the SetupThing text
(`GatheringText::DrawTextRaw`) is drawn at once like `DrawBox` / `DrawQuad` was not checked [L: at once].

##### The creature's status panel, drawn after it

Who sets it and when it shows is on [the creature's overview](overview.md#audio-status-panel-and-the-follow-camera);
the reading also corrects an older note: `Creature::DisplayStatistics` 0x476070 (`DisplayStatistics`) is not the status panel but a
developer text dump through `GDebug::SetMessage(0xCD3B24, 2, ...)` ("Age: %d Life: %.2f ..." at 0x4765E5), its first
block gated by [0xCD3C68] (0x47607C), called only from `Creature::ProcessState` 0x473952 for [0xC64144], the first
creature initialised (set at 0x4744F1, cleared at 0x4751E6), and written only when GDebug's channel 2 is on
(0x511DB1). The real panel is fn_00517080 (bw1-decomp's `DrawCreatureStats` 0x517265 is a mis-sized label inside it),
drawn by fn_005178D0 as `fn_00517080([0xCC62EC], [0xCC62E8], [0xCC62E4], [0xCC62E0], [0xCC630C])`, alpha and the
layout flag cleared after it every frame (0x5178D0..0x517905). [V unless marked]:

- **The values.** `Creature::Draw` 0x517910 (0x51791D..0x5179D7) writes them for the creature with Flags +0x24 & 0x10
  that is `MyInterface()->GetInteractObject()` (0x5CED10: the interface's +0x400 only when it has Flags & 0x10 and
  `ValidAsInterfaceTarget`, vt 0x6F0): alpha 0xFF, the layout flag [0xCC6310] = 1, damage 1 − `GetLife` (0x517958),
  hunger 1 − physical +0x1C, tiredness physical +0x30, and the reward [0xCC62E0] = `HandStateCreature` +0xD8 of the
  creature's player's render hand (`GetPlayer()->GetRenderHand()`, 0x51799D), only while that hand's state
  `dynamic_cast`s to `HandStateCreature` (0x51799D..0x5179D7, the only RTTI user of it, refs to 0xBE8ED8), else the
  last value stays. Flags & 0x10 is set by fn_005DA950 (vt 0x190, then `NetworkFriendlyStartLockedSelect` vt 0x6D0,
  Creature 0x476E70; `Flags |= 0x10` at 0x5DA99C) and cleared by fn_005DAA10 (`NetworkFriendlyEndLockedSelect` vt
  0x6EC; 0x5DAA5A), both called only from `GPacket::ProcessPacket` (0x63CBC9, 0x63CBE5); no other write of 0x10 to
  +0x24 exists (a byte-pattern scan). `CameraModeFollow::Update` (0x44C1E5..0x44C23F) writes the three values with
  the flag 0 and the reward untouched when `GetFocusThing()` (vt 0x48 = 0x44B980) is a creature (vt 0x34); its
  constructors are called from `GGame::DoAction` 0x63FB4B, `CameraModeNew3::Update` 0x45E34B,
  `GatheringBox::InitControls` 0x573131 / 0x573342, fn_00441650 (from `GCamera::Load`) and fn_00461180; which is the
  player's "follow my creature" is not known. The four values are zeroed only by fn_0044A850, the
  `CameraModeCtrInteract` constructor (vtable 0x8C7740), which `CHand::OperateInteractionCamera` 0x46CC2A builds right
  after `SwitchToViewMode` (0x44A8C9..0x44A8F2). If both writers run in a frame, the later one's flag wins [L: the
  camera first]. In openblack's terms 📼 1.20 only the flag is set by the action press on the creature (only the player's own
  or an allied player's, `StartTapOrLockedSelect`) and stays set through action states 3..6, the button held and the
  let-go until the end packet has run: the hand pressed and held on the creature (openblack's `ApplyStartLockedSelect`
  and the creature hand's `Grab`), not hover, and not the leash (action state 21).
- **The reward, `HandStateCreature` +0xD8.** `Enter` 0x5B13F0 sets it to 0 (0x5B1431, with +0xCC, +0xD0, +0xD4,
  +0xDC, +0xE0, +0x110, +0x118, +0x11C); `Exit` 0x5B2A80 only calls `StopImmersion`. A slap (after
  `ForceIndividualAction` 0x5B1E51 and packet 0x27): k = 1 or 2 (1 when [esp+0x20] < [esp+0x54], else 2,
  0x5B1D1D..0x5B1D46; k = 1 also picks action +6 and immersion 1; the two compared values are not known), then
  `if (r > 0.25) k *= 2; r = r − (float)k × 0.1f; if (−1 > r) r = −1` (0.1f at [0x900AA4], 0x5B1ED4..0x5B1F19). A
  stroke (after `ForceIndividualAction` 0x5B2218 and packet 0x27), only when the stroke counter +0xCC ≥
  `ftol((1.0f − r) × 0.5f × 2500.0f)` (2500 at [0x900AD0], 0x5B2154..0x5B2177), the stroked bone (nearest of 9)
  differs from the last one +0x108, +0xD0 ≥ 2000 and the body action is done or past 0.8: `r = 0.1f + r`, at most 1,
  and +0xDC = 0 (0x5B2243..0x5B2266). +0xCC and +0xD0 are timers set to 0 and 1000 after each slap or stroke (that
  they count ms 📼 1.20 only). So r runs within −1..1 since the CREATURE state was entered, and is kept after the let-go until
  the next `Enter`; it is the creature's "player feedback" the hand sends on leaving state 7 (fn_0046CF80 reads
  `[CHand+0x4898]+0xD8` at 0x46CFF6 / 0x46D009 and clamps it, packet 0x59).
- **Hidden** in the sequence mode (`GGame` +0x205A28 not 0, 0x517085..0x517093: inside the citadel or the falling
  spell; openblack's `creature_panel::Drawn` with `game_clock::SequenceMode`, 2026-11-15), while a script holds the
  widescreen (HelpSystem +0x45E8 and +0x45EC, 0x517099..0x5170B1), under an active SetupBox (+0x94), or with alpha
  below 1. `HelpSystem::SetWideScreen(on, b)`
  0x5C6AD0 writes +0x45E8 = on and +0x45EC = b while on and calls `GInterface::SetActive(!(on && b))`; the same pair is
  `HelpSystem::IsDialogueControlled` 0x5C6740 without its +0x45CC test; the script side `GScript::SetWideScreen` reads
  +0x45EC at 0x6F7C16 (its arguments not read). The panel does not read the interface's active flag: `SetActive` has
  four other callers (`DialogBoxBase::HideAll` 0x51373D, `InterfaceActionValidateObjectsForStates` 0x5D1050,
  `StartPlayBack` 0x5DAE3D, `EndPlayBack` 0x5DB41C), so "interface inactive" and "a script's wide screen" differ, as
  during a hand demo under a script's bars.
- **The layout of fn_00517080(damage, hunger, tiredness, reward, alpha).** W = word [0xE85058], H = word [0xE8505A];
  every division is a truncating integer one. Alpha is kept to 255 and `SetupThing::DrawAlpha` restored at the end;
  damage, hunger and tiredness are clamped with `!(v > 0) → 0, !(v < 1) → 1`, the reward the same with −1. With the
  flag f: x0 = W/40, x1 = W/4 + W/40, y0 = f ? H/4 : H/40 (0x517234..0x517263), scale = f ? 1.0f : 0.75f,
  y1 = ftol((float)(H/3) × scale + y0); `SetupThing::unadjust` takes both corners into the centred 800×600 setup
  space (at W ≥ 800 and H ≥ 600 it subtracts (W − 800)/2 and (H − 600)/2; smaller screens, read whole 2026-11-21:
  s = max(850.0f/W, 650.0f/H), x = (int)(x − (W − 800/s) × 0.5f), then (int)(x × s), and y the same with H and 600;
  `adjust` 0x411B40 takes a point back as (int)((W − 800/s) × 0.5f + x/s); both checked through the oracle at
  640 × 480 and 800 × 480). Every primitive after it (the box, the bevel box and its lines, the bars' boxes, the
  texts) is given in that space and takes each corner back through `adjust` on its own; `DrawTextA` 0x4119B0 divides
  the text's size by s and right-justifies after `adjust`, by the width at that size. openblack since 2026-11-21:
  `creature_panel::Compute` lays the panel out in the dialogs' space and `Layout::ToScreen` /
  `creature_panel::DialogsToScreen` take each corner back, in `GameInterface::DrawCreaturePanel` and `DrawStatBar`. The box is `DrawBox(x0, y0, x1, y1, 0x5F000000, 0, 0, 0x5F000000, 0, 1)`, black at alpha 0x5F on
  the left fading right, of a fixed width (a value from the label width at [esp+0x1C], 0x5174CC, is never read).
  size = `unadjustsize(H/16)` (the int one, 0x411FC0: (int)(n × s) below 800 × 600), the text size size/2; the first row at y0 + (2·size)/3, the rows size apart, and
  size/3 more before the reward row. The label column labelW is the widest of the four labels by
  `GetTextWidth(text, (float)(size/2), 0, 1.0f)` plus (float)(size/2), worked out once while the static float
  [0xCC6314] is 0 and never reset. Rows: 3 + (f ≠ 0): the reward row only with f = 1, and then always. Per row:
  L = ftol(x0 + labelW), R = ftol((float)L + labelW); the label black at (L − size/4 + 2, y + 2), then white at
  (L − size/4, y), `DrawText(…, 800, 2, label, size/2, colour)`, right-justified 📼 1.20 only; the value black at
  (R + size/4 + 2, y + 2), white at (R + size/4, y), left-justified 📼 1.20 only; the bar `fn_00516B00(colour, L, y, R,
  y + size/2, fill, row == 3)`. Labels (help texts, 12-byte entries with the text at +8; ADDITION_n = id − 6690 📼 1.20 only):
  row 0 0x1A52 (6738), `swprintf("%d%%", ftol(damage × 100))`; row 1 0x1A66 (6758), hunger; row 2 0x1AAB (6827),
  tiredness; row 3 0x1A98 (6808), fill = r × 0.5 + 0.5, its value text 0x1A39 (6713) with `ftol(r × −100)` when
  r < −0.01f, else 0x1A63 (6755) with `ftol(r × 100)` when r > 0.01f, else 0x1A85 (6789) and " 0%" (0xBE8ECC). Bar
  colours: rows 0..2 0xFFFFFF00 (yellow); row 3 0xFFFF0000 (red) below 0.5, else 0xFF00FF00 (green).
- **fn_00516B00(colour, x0, y0, x1, y1, fill, fromMiddle)**: `DrawBevBox(x0, y0, x1, y1, 1, 0x10, −1, −1)`; dim =
  each channel less half of it, alpha 0xFF; end = ftol((float)(x1 − x0 − 6) × fill + (x0 + 3)), clamped to [x0, x1];
  from the middle mid = (x0 + x1)/2, `DrawBox(mid, y0 + 3, end, y1 − 3, dim, colour, colour, dim)` and a black
  one-pixel line at mid, else `DrawBox(x0 + 3, y0 + 3, end, y1 − 3, dim, colour, colour, dim)`; then two inner
  shadows 3 px wide, black to clear: top (x0 + 3, y0 + 3, x1 − 3, y0 + 6) and left (x0 + 3, y0 + 3, x0 + 6, y1 − 3).
  The frame (`SetupThing::DrawBevBox` 0x413C20, read 2026-11-15): the button material's cell 1 at one point, point
  filtered (u = v = 1/32 plus the cell), which is black at 191 in `Front_end_buttonsa.raw`; the game keeps that atlas
  in ARGB4444 (its load 0x4120CA, [textures.md](../rendering/textures.md#argb4444-textures)), so the frame's alpha is
  0xBB (187); the four lines two pixels in are `BevelColours[style & 3]` (0x8AB250: white, white, orange, black)
  times the box's colour, each channel (a·b) >> 8 (0x413E12..0x413E62), so 0xFFFEFEFE for the bars. openblack:
  `GameInterface::DrawStatBar` with `creature_panel::k_BarFrameAlpha` and `k_BarLineGrey`.

### Fights: a fight a script forces

✅ v1.42 by xref, with bw1-decomp `CreatureAction.cpp` for the builder's body. A script's `CREATURE_DO_ACTION`
(creature, 21, the other creature) forces the action row 21 `Fight` (`CREATURE_FIGHT`), as every forced action is
([An action forced by a script](script-control.md#an-action-forced-by-a-script-creature_do_action)).

- **The builder** `CreatureAgenda::ConstructSubActionsForFight` 0x49BCD0 (its address is in the action table, at
  0x492436; its one direct caller is `ConstructSubActionsForTellCreatureToSodOff` 0x4B947C). As it builds, it sets:
  creature +0x3B8 = 1 and `FightStarted` = 1 (neither reader read); the lean: the mind's learning +0x17D04, first set to
  −alignment when the creature has never learnt the fight (learning +0x15C40[21] = 0), copied to the 3D body's
  +0x4AB0; then, with the other thing a creature (else `FinishActionUnsuccessfully("no other creature")`), for each of
  the two the fight health +0x4AA8 = (life + 1) / 2, the stamina +0x4AAC = energy − exhaustion kept in 0..1, and who
  fights for it +0x579C = 1 for a human player's creature, 2 for any other.
- **Its sub-actions**, in order: REQUEST_PARTNER (the other, request 2) with `LookAtObjectArgument` and the angry face
  `SetFaceForActionAnger`; DEMOBILISE_OBJECT (the other); the other ordered to TURN_TO_FACE_OBJECT it, and it turns to
  face the other (0.1); both play an individual action, 0xDE or 0x46 by a draw of 2 each; CREATE_ARENA; POINT_AT_ARENA;
  both MOVE_TO_ARENA, looking at the partner; WAIT_FOR_OBJECT (the other); both TURN_TO_FACE_OBJECT again; then the
  other ordered to FIGHT, and the main sub-action FIGHT (the other); both RESPOND_AFTER_FIGHT; REMOBILISE_OBJECT.
- **The two individual actions** (read in the exe 2026-11-19, 0x49C140..0x49C15C and 0x49C1C5..0x49C1E3: `neg; sbb;
  and 0x98; add 0x46`): a draw of `GameRand(2)` other than 0 gives 0xDE (222, the rude gesture), a 0 gives 0x46 (70,
  the taunt); the other's order draws first, then its own, as the agenda is built. `StartIndividualAction` draws
  `GameRand(2)` again for the mirror when nothing is held. The draws are made only where the agenda is built
  (bw1-decomp `CreatureAction.cpp` 721-724, `ConstructSubActionsForFight`, reached from the plan's agenda and from
  `ConstructSubActionsForTellCreatureToSodOff` 5418-5421 after its own draw), and only when the plan's object is a
  creature. openblack (2026-11-19): a fight the creature's mind plans (the Fight action's agenda through
  `CreatureMindSystem::PlanAgenda`, and the sod-off's fight half, `creature_mind::TellCreatureToGoAway`) draws the
  two as the agenda is made (`creature_mind::FightCreature(other, random)`, `creature_mind::DrawFightTaunts`,
  `creature_fight::DrawTaunts`), keeps them in the fight step (`Step::taunts`) and hands them to
  `CreatureFightSystem::StartFight` two turns later, which then draws none (tests
  `CreatureFriendship.AFightsAgendaDrawsTheOtherCreaturesTauntThenItsOwn`,
  `CreatureFightStep.TheFightStepStartsItsFightWithTheTauntsItsAgendaDrew`,
  `CreatureMindSystemTest.AFightsAgendaDrawsTheTauntsAsItIsMadeAndStartsTheFightWithThem`,
  `CreatureFightTurnsTest.AFightGivenItsAgendasTauntsDrawsNoneOfItsOwn`); before, `StartFight` drew them for every
  fight, two turns after the agenda was made. Scripts' forced fights and the testbed's go through the same agenda. A
  fight with no agenda still draws the two as it starts, the other creature's first, before the request is answered
  (`CreatureFighting::rude`): the leash's (in the original the leashed fight is a plan, `CreatureDecision.cpp` 120-131, whose
  agenda draws them; ours starts that fight without the agenda, so it draws as it starts), the anger switch's and the debug spawner's, and a saved
  agenda made again by the load (the saved taunts are not read). Each try to start the taunt draws the mirror first,
  also a try the busy body refuses, and plays `creature_fight::FaceOffAnimation` (tests
  `CreatureFight.OutcomesAndStarting`, `CreatureFightTurnsTest.TheTauntsAreDrawnAsTheFightStartsAndEachTryDrawsASide`).
  Before, the taunt stage drew both as it played; before that, it played the taunt for a draw other than 0 and nothing
  for a 0.
- **The FIGHT sub-state's start** sub_5036C0 (registered by `crt_xc_fn_CreatureSubAction_004F8D70`, 0x4FA01F) calls
  `LH3DCreature::StartFighting` 0x484410 at 0x5037A6, its only caller, which sets the opponent +0x528C: from there
  `IS_FIGHTING` is true. The same start tells the player's camera (`CameraModeNew3::StartFight`) and makes a reaction
  (`Reaction::CreateReaction`).
- **No desire picks it by itself here**: the anger that picks a fight goes through the fights' own start
  ([The fight start and the camera](#the-fight-start-and-the-camera)).
  openblack's anger start (`CreatureFightSystem::FightWantedBy`, off unless switched on) picks the nearest creature
  of the game's list of creatures, so neither the angry creature nor its opponent is one waiting on the dead list; a
  creature's deletion does not end the fight it is in (`Creature::ToBeDeleted` 0x474F00 has no fight step).

### Fights: the player's presses

✅ v1.42 by xref and the oracle (2026-10-29): Ghidra's C for the interface (bw1-decomp has none of it) and bw1-decomp
`Creature3D.cpp` for the 3D body's side.

- **The fight state.** `GInterface::ResetActionState` 0x5D29C0 puts an idle interface in action state 0x10 while the
  player's camera mode is a `CameraModeNew3` that `HasFight`, the interface's player's creature fights (fn_005D2990:
  `Creature::IsFighting`) and the hand holds nothing (see the fight music above). Its process sub_5D4AC0 (the table's
  row 16 at [0xD180A8], set by the table's init 0x5D0890) leaves it through `ResetActionState` as soon as the camera or
  the duel fails; otherwise a press of the grab button (+0x39 & 1, message 1) or else of the action button (+0x39 & 2,
  message 3) clears the gesture buffer and goes to the fight, and to nothing else: no land grip, no pick-up, no tap, no
  leash. A double click is the idle state's, so it is not taken either.
- **On a thing.** With an object under the hand (the action collide's +0x400, valid as an interface target, vt+0x6F0)
  the press goes to sub_5D3EF0 (the object, 0x23 for the grab button, 0x22 for the action button) and ends there
  whatever happens: nothing for a thing that is not a creature, nor for a creature other than the player's own
  (player +0xA64) or its opponent (its mind's +0x1BE8), nor while its 3D body's twelve marks are taken (+0x4B30 ≥ 12).
  The line from the camera through the cursor must meet the pressed creature's current mesh
  (`GetNearestIntersection` 0x865020). On the player's creature the move is 3, a block; on its opponent a blow by how
  far up the hit is over its head height, (hit y − its y) / `GetHeadHeight` 0x4867B0: below 0.33 (float [0x8CA268]) 2,
  low; above 0.66 ([0x8CF128]) 0, high; else 1. Then, only while no apply waits (+0x444 = 0): the mark
  (`AddFightIntersection`), the packet (fn_00550BE0: the creature, the move), the press's render time (+0x454) and turn
  (+0x458), action state 0x17 (grab) or 0x16 (action), and a sound tag at the creature's MapCoords (`SoundTag::Create`
  sample 1, no track, mode 3, no loops, 2D, InGame).
- **On the ground.** With nothing under the hand, `SendFightSelectPoint` 0x5D2C40 (grab) or `SendFightApplyPoint`
  0x5D2E60 (action) at the interface's action point (+0x3F0): nothing while an apply waits or with no fighting creature;
  `FailApply` when the point is off the map or the creature no longer fights; nothing outside the arena (the 3D body's
  centre +0x4A98 and radius +0x4AA4: a radius at or within the distance refuses) or with more than eleven marks taken;
  else the mark, packet 0x0F or 0x10 with the point, the apply's turn (+0x444, fn_005D36A0) and the sound tag at the
  point. The arena part of these functions casts the creature to a `GArena`, which always fails (+0x44 is never
  written).
- **The let go.** States 0x17 and 0x16 (0x5D5650, 0x5D5670) wait for their own button's release (+0x39 & 0x20, & 0x40),
  then sub_5D4650, also the states' end: packet 0x24 with min(render time − the press's, (turn − the press's + 1) × 100),
  `ValidateLastFightIntersection` and `ResetActionState`. The render time is the visual clock g_game +0x25053C.
- **The turn** (`GPacket::ProcessPacket`, jump table 0x63DDCC): 0x22 fn_005DAAD0 and 0x23 fn_005DAB50, while the thing
  pressed on is interactable and the player has a creature, `AddToFightQueue(move, add / replace)` on it; 0x24
  fn_005DAB20 `ValidateFightEvent(held)`; 0x0F / 0x10 (`Pkt_FightSelectPoint` 0x5DA4D0, `Pkt_FightApplyPoint` 0x5DA590)
  note the apply's handled turn (+0x448), then with the creature there, available and fighting
  `SelectFightThisToMapCoord` 0x4C6460 / `ApplyFightThisToMapCoord` 0x4C64D0, `FightClickGround(point, replace / add)`;
  else the spot visual 0xB (a failed command) at the point.
- **The step** (`FightClickGround` 0x489B90, bw1-decomp Creature3D.cpp:4831): the way to the point turned by −Heading
  (the cosine stored as a float, the sine kept unrounded for the first axis): forward when −z′ > |x′|, back when
  z′ > |x′|, right when −x′ > |z′|, else left, each `AddToFightQueue(0x8000 | the step's animation)`. Oracle
  2026-10-29: 22 cases, pinned in `CreatureFight.AGroundPressStepsAsTheOriginal`.

### Fights: the arena's ring

✅ v1.42 by xref and the oracle (2026-10-29).

- **When.** `GGame::Draw` runs fn_00424D10, which calls `GArena::Draw` 0x4249E0 for every arena of the game's list,
  each frame. An arena whose fight is on (+0x34, set by fn_00424AB0 as its fighters are stored, cleared by fn_00424B60)
  makes its sheet the first time (+0x38 → `new(0x84)`, the game's `operator new` 0x7DB790, which is `calloc`: the
  memory starts cleared), and draws it every frame it is on; with the fight off nothing is drawn, the sheet kept.
- **What.** `GLightSheet::GLightSheet` 0x4244D0 (the arena's MapCoords as metres, its radius +0x30, the colour
  0xFFFFFFFF, the height radius × 0.16666667, the spread 1.01 (0x3F8147AE) and 32 points; pushed at 0x424A16..0x424A5C).
  `LightSheet::Init` 0x83E710 sets the shift every 0.03 s (+0x18, 0x3CF5C28F), the slide speed 1.0, the default
  spread 1.1 and height 10, which the arena's then replace (+0x10, +0x14). The points (fn_00424550): for i of 32,
  angle = i × 6.2831855 / 31 at float precision, x = cos stored as a float × radius + the middle's x, z = sin × radius
  + the middle's z, so the last point closes on the first; each on the land at the MapCoords
  ((x × 65536) × 0.1, (z × 65536) × 0.1) truncated (`GetAltitude`). Oracle 2026-10-29: four arenas, 128 points, all
  matched. The arena's earlier note "a grey 180 light" was wrong: the colour is white.
- **Each frame** (`GLightSheet::Draw` 0x424650): the colour masked to 0xFFFFFF, the strength fed in (+0x38) the
  arena's +0x80, 1.0 from the constructor, the sheet's `Update` by the frame's game time (`g_game_time_inc` × 0.001),
  and its Z object at its middle (+0x4, zero until it is first built).

### Fights: the arena's edge

- **The keep-in rule** ✅ (2026-11-11, v1.42 `LH3DCreature::CheckKeepInArenaRule` 0x486800, bw1-decomp
  `Creature3D.cpp:3441`): called from the stance (`DoFightMainAction`, after facing the opponent) and the block
  (`StateAction`, state 0x1B), before anything else they do. When the opponent (+0x528C, its +0x78 / +0x80) and the
  creature itself both stand strictly within 0.8 R ([0x8CF09C] `ArenaEdgeFraction` × +0x4AA4, stored as a float) of the
  arena's middle (+0x4A98 / +0x4AA0), each distance `sqrt(dz² + dx²)` at the 24-bit FPU, the opponent first, it returns
  0 and the stance goes on to the pull-apart and the computer's choice or the queue, the block to the queue or its
  random end. Otherwise it returns 1, so none of those happen that turn, and: in the block it ends the block
  (`StateSet(0x1D)`); in the stance, when the way to the middle (+0x4A98..+0x4AA0, its height the land's there plus the
  arena's +0x1C, minus the creature's +0x78..+0x80) is longer than the body radius +0x5228 (`sqrt(z² + y² + x²)`), it
  sets [0xC64214] (`ForcedArenaStep`) and starts a step (`StartFightAction(step, 0)`, which then takes the back and side
  steps wherever it stands), turning the way into its frame by −Heading (cosine stored as a float, the sine kept on the
  FPU): side = −sin·z + cos·x, ahead = cos·z + sin·x, each + 0.0. A side for which |ahead| < 1.5 |side| (or not a
  number) gives the right step 0x8B when side < 0, else the left 0x8C; otherwise the forward step 0x89 when ahead < 0,
  else the back step 0x8A. Its other states do nothing but return 1.
- **openblack:** `creature_fight::BothKeptIn` and `creature_fight::KeepInStep` (`CreatureFight.cpp`, worked through the
  x87 helpers), applied in `CreatureFightSystem::ProcessDuels` to a fighter in its stance or its block before the queue
  and the computer; the step is entered as the computer's steps are, past `CanStep`. The arena's +0x1C is taken as none
  (the land's height at the middle). Before, a fighter past the edge fraction (a blow's or a reel's carry takes it
  anywhere) left both fighters waiting for good, the queue and the computer holding their moves (the player's report
  of a fight that froze at the ring's edge, 2026-11-11). Tests `CreatureFight.TheKeepInRuleHoldsTheFightWithEitherAtTheEdge`,
  `CreatureFight.TheKeepInRuleStepsTowardsTheMiddle`,
  `CreatureFightTurnsTest.WithEitherPastTheArenasEdgeABlockEndsAndTheStanceStepsBackIn`; debug: the creature spawner's
  fight panel shows whether both are inside the edge.

### Fights: the marks of the presses

✅ v1.42 by xref (2026-10-29), bw1-decomp `Creature3D.cpp` for the 3D body's side and the frozen exe's
`DrawFightSparkles` 0x48DD70 for the colours.

- **The list** (the 3D body of the creature that presses, +0x4B30 its count, at most 12): `AddFightIntersection`
  0x48A420 (a mesh hit: kind 0 on the opponent, 1 on its own skin; the press now held, `LastFightIntersectionPending`)
  and 0x48A490 (the ground: kind 2, the point (+0x4E34) and the point in the creature's frame (+0x4DA4)), each with a
  held time (+0x4B64) and a frame (+0x4B94) of 0. A body press marks only while fewer than 12 show and no apply waits;
  a ground press only while 11 or fewer show, and only for the local player's creature.
- **What takes them away.** `AddToFightQueue` 0x489A20 with replace: only the newest stays, now first. `ShuntFightQueue`
  0x489930, as each move is taken: the oldest goes. `ReceivedFightImpact3d` 0x48B6E0, a hit taking the waiting blow:
  for the local player's creature, the newest goes and its press is no longer held. `ValidateLastFightIntersection`
  0x48A570, as the press is let go: no longer held.
- **Each turn** of the creature (Creature3D.cpp:1440..1460): the held mark counts the creature's turn milliseconds, up
  to 1200; for the local player's creature with an opponent, each ground mark's point is its frame point turned and
  moved by the creature's matrix (z, then y, then x, then the place).
- **Each frame** (`DrawFightSparkles`, from `GGame::Process3dEngine`, with an opponent): a mark on the opponent is its
  spot on the opponent's mesh as posed now (`GetWorldPositionAndInwardNormal`), its frame stepped (frame + held × 8 /
  1200) & 15; on its own skin, its spot there, frame 0; on the ground, the turn's point plus (the frame point by the
  matrix now − it) × the turn fraction. The share (12 − i) / 12, against the doubles 0.33 and 0.66 ([0x8CF1B0],
  [0x8CF198]): below a third red = share × 3.0303… × 255, else below two thirds red 255 and green = (share − 0.33) ×
  3.0303… × 255, else red and green 255 and blue = (share − 0.66) × 3.0303… × 255, each truncated; the colour is
  ((red | 0xFFFFA000) << 8 | green) << 8 | blue, so the first's blue of 262 spills into the green. Drawn half way to
  the camera, the creature's drawn size (+0x90), by `DrawASparkle` 0x8465A0: the liquid particles' sprite, the
  additive material of data\blobs.raw (mode 0xD, made by 0x845DF0), its cell the frame.

### Fights: miracles, a tornado and fainting

The `LH3DCreature` fight states (+0x4994) are those of openblack's `creature_fight::State` from `Start` = 0x16 on, in
the same order (`Stance` 0x17, `Action` 0x18, `BlockStart` 0x1A, `Block` 0x1B, `BlockRecoil` 0x1C, `BlockEnd` 0x1D,
`Faint` 0x1E, `CastStart` 0x20, `Cast` 0x21, `CastEnd` 0x22): every test below fits that order (🔍 inferred from the
fit; no table names them). The faint's states are confirmed by their writers: 0x1E the fall, 0x24 lying fainted
(openblack's `Lying`, last in its list), 0x1F getting up (openblack's `GetUp`); 0x23 is a turn on the spot, not a
fight state ([Struck by a thrown thing](hits-and-catch.md#struck-by-a-thrown-thing)). The cast states (CastStart
0x4852A8, Cast 0x485575, CastEnd 0x4853C9), the fight's spells and the blow that ends an opponent's cast are on
[the fight's cast](casting.md#the-fights-cast).

- **Blocking** fn_0048A580: state 0x1B; 0x1A once its time (+0x47D0) is past half of animation 0x8E (142, start
  block); 0x1D while before that half.
- **A miracle's blow in a fight**, in `Creature::ApplyEffect` 0x478C80: a harmless effect from anything but the
  creature itself or its own player does nothing to a fighter (0x478CA9..0x478CC6); harm from itself does nothing
  (0x478CD5). Fighting, unless [0xC6414C] (set around a fight blow's own effect, `ReceivedFightImpact` 0x479068) or
  [0xC6414D] (set around a thing striking it in the physics, `ReactToPhysicsImpact` 0x479AF4) is set: blocking, the
  effect's numbers are taken at 0.1 (0x478D24), but the harm was read before and is taken whole; then fn_00484790(184)
  (0x478D3F); a heal goes to the fight health +0x4AA8 (clamped to 0..1) and
  `TimeWarpHeal(heal × 9600)`, harm comes off it, and at 0 or below the creature faints, its opponent (+0x528C) being
  made to want to show off (desire 0x18, action 0x27, or 0x13 when its `LH3DCreature` +0x9C, read as the alignment,
  is below −0.5) and counting a win (+0x17C).
- **The reel** fn_00484790(animation): nothing while fn_00489CB0 holds (the fight animation +0x49A0 in 179..193, the
  reels, or state 0x1C or 0x1E); blocking, animation 198 and state 0x1C; in state 0x17, 0x18, 0x20, 0x21 or 0x22 the
  animation given and state 0x18 (jump table 0x48481C / 0x484824); otherwise nothing.
- **Fainting** `Creature::Faint` 0x476FA0: nothing if fainted already (+0x384); the spells on it brought to their end
  (fn_004F4B60 on `CreatureReceiveSpell` +0x370: each of the 16 slots' +0x10 = 0, and +0x8 = 0 for one in phase 3,
  holding; true when none is left), `EndAnyAnimsRapidly`, `StopMoving`, the leash let go (`GLeashStatus::SetOn`), a
  forced plan (desire 0x18, action 9), mind +0x1C14 = 1, fainted = 1, fn_004C9FE0(0x25, 3, 0, 0, 0). There is no fight
  code in it. Its callers: `DestroyedByEffect` 0x476F7A, `ApplyEffect` (0x478EF2, 0x478F06), fn_0047CF00 (three),
  `ReduceLife` 0x47DDF5, and fn_00477060, a jump to it that the tornado's pick-up fn_006D21B0 calls for a creature
  (0x6D2464).
- **A faint in a fight** 📼 1.20 only: the forced plan ends the fight. `ForceActivityAndForceAction` 0x4C44D2 →
  `FinishActionUnsuccessfully` ("stopping because new action forcing me", [0x9D9744]) → `FinishActionGeneric`
  0x475880 → `StopWhatIAmDoing` → fn_0048F710 (0x475B76) → fn_004845F0 (+0x528C = 0, the linger in the fight states,
  the life loss); then, with mind +0x1BE8 set, it clears it and +0x20D30 and stops the partner ("Stopping because my
  partner told me to", [0x9CFA7C], 0x4758A6..0x4758C1), whose own stop ends its side the same turn. No win (+0x17C),
  remark or reaction 0x28.
- **The two creatures' spells.** The sub-state 0x508C10 waits until both creatures' spells are over; which activity
  runs it is not decoded (its table at [0xBE5A28]).
- **A creature's defence and the pen**: the defence divisor (`Creature` 0x478C00, (clamp(size, 0.001, 2) × 1.5 + 1))
  takes LH3DCreature +0x90, the size it is drawn at, so in its temple's pen the pen size.

### Fights: the move queue and the lean

- **The release flag** ✅ (v1.42; bw1-decomp `Creature3D.cpp`): `LH3DCreature` +0x4B24 says the move added last is a
  blow waiting to be let go. `AddToFightQueue` 0x489A20 sets it for a blow (charge −1) and clears it for the special
  move or a miracle (charge 1200) and for a block or a step (charge 0); on a full queue (+0x4AC0 = +0x4ABC) it clears it
  and adds nothing (0x489B00). `ValidateFightEvent` 0x48A530 (packet 0x24, the button let go) gives the charge,
  min(1200, time), only with the flag and a queue not empty, to the **last** queued move, and clears the flag.
  `ReceivedFightImpact3d` 0x48B6E0 (a landed hit) takes the last queued move off only with the flag and a queue not
  empty, clears the flag, and for the local player's creature takes its last mark too (+0x4B30, and the pending
  intersection). `ShuntFightQueue` 0x489930 never touches the flag; `StartFighting` 0x484410 clears it with the
  queue. `DoFightMainAction` 0x489180 shows the power-up (`C_FIGHT_EXTRA_SPARE0`, else the stance) while the flag holds.
  So a blow followed by any other move keeps its charge −1 for good: `CheckFightQueue` never takes it from the front.
  The queue then holds: every move pressed after it waits behind it, the queue fills to its twelve and refuses the
  rest, and the creature stands in its stance until a press that replaces the queue (packet 0x23's `AddToFightQueue` with replace) or the fight's end clears it; pressing a blow, then the other button before the
  blow's comes up, is enough. openblack holds the same way (`MoveQueue`, `creature_fight::TakeOrder`; test
  `CreatureFight.AnUnchargedBlowAtTheFrontHoldsTheQueueUntilItIsFull`; checked 2026-12-01 for the user's report of a
  fight queue that "overflows and locks", the Land 1 game of 2026-12-01).
- **The queue held while the opponent is past the edge** ✅ (bw1-decomp `Creature3D.cpp`, checked 2026-12-01):
  `CheckFightQueue` (:4634) takes nothing while the opponent stands farther than `ArenaEdgeFraction` (0.8, :83) of the
  arena's radius from its centre; `StartFightAction` (:2391) refuses a step left, right or back past that edge unless
  forced; `CheckKeepInArenaRule` (:3441) has a fighter in its stance step towards the centre, forced, while either is
  past it; only the block's recoil is held inside the edge (:3606), and the pull-apart moves each only if it stays
  inside (:5394): a hit's reel and the other fight moves carry a creature out freely. openblack has each
  (`creature_fight::WithinRange`, `CanStep`, `KeptIn`, `ActionMoveTo`). So a creature whose blows reel its opponent
  past the edge holds its queue until the opponent's keep-in steps it back, and fast presses fill the queue meanwhile:
  in the user's Land 1 game of 2026-12-01 (the guide's fight lesson twice) the player's
  creature held its queued move for the opponent out of range on 63, 57 and 82 turns in the first lesson's minutes
  and 160, 130 and 253 in the second's (03:53 to 03:55), the guide reeled out to 34 from a centre with a radius of
  29.3 ("lands on ... reel 179"); the original's rules, not a fault.
- **The lean a move teaches** ✅ `CheckFightQueue` 0x489540 (v1.42), as the move is taken from the front of the queue
  (+0x4AC4) in the stance (state 0x17): the lean is the mind's learning +0x17D04 (bw1-decomp `field_0x1522c`), kept
  in −1..1. A step (the 0x8000 bit) is taken by `StartFightAction(value & 0x3FFF)` and teaches **every** creature
  towards defence, × 0.98 − 0.02 (0x48964E..0x48967E, [0x8CF17C] 0.98, [0x8CF178] 0.02), with no test of the player;
  a miracle (the 0x4000 bit, 0x4896DA..) teaches nothing; a blow (0, 1, 2), a block (3) and the special move (4) teach
  only the human player's creature (`MyPlayer() == GetPlayer()`): a block towards defence (0x4897AB..0x4897C9), the
  rest towards attack (0x489856..0x489874).
- **No facing test** ✅ (2026-11-03, v1.42): `CheckFightQueue` 0x489540 tests only the opponent within 0.8
  ([0x8CF09C] `ArenaEdgeFraction`) of the arena's radius from its middle and a queue not empty, then the state (block
  or stance, 0x17); it reads no heading and holds no angle (its constants are 0.8, 15000, 0.98, 0.02, −1 and 1). Its
  caller `DoFightMainAction` 0x489180 faces the opponent outright first (`heading_from_direction_vector`,
  `angle_correct`) and then, the arena rule kept, lets the computer choose or calls `CheckFightQueue`, with no test of
  the heading either (its constants are 1, ±0.33 and the file name). So a move is taken from the queue, or chosen by
  the computer, whichever way the creature faces; the queue's other callers (`StateSwitch`, `StateAction`,
  `AddToFightQueue`) go through the same function.
- **The fights performed** ✅ (2026-11-15, v1.42 and bw1-decomp): the count the starter's lean is read by is the
  mind's `NumTimesActionPerformed[CREATURE_FIGHT]` (learning +0x15C40[21]), which only `FinishActionSuccessfully`
  0x475450 adds to, for the plan's own action (`CurrentPlan.creature_action`), unless the creature is controlled by a
  script, as the plan's sub-actions run out (`ProcessSubAction`). The fight plan's agenda
  (`ConstructSubActionsForFight`) ends with the fight, `RespondAfterFight` and `RemobiliseObject`;
  `SubStatePerformFight` returns finished however the fight ends (its body action over, the opponent's life at 0 or
  below, or its opponent gone), but `SubStatePerformRespondAfterFight` 0x506240, after the happy or sad animation,
  finishes only while the opponent's life is below its own (`fcomp`, C0: unordered too) and otherwise calls
  `ForceActivityAndDecideAction(CREATURE_DESIRE_FEAR, ...)` 0x4C43A0, which fails the plan first
  (`FinishActionUnsuccessfully`). A knock-out never counts: the blow that takes the loser's fight health to 0 forces
  the winner's plan to show off or poo (`ForceActivityAndForceAction`, which fails the fight plan; v1.42
  `DoFightActionAction` 0x48B2CB) and faints the loser (`Faint` forces its own plan, 0x477022). Only plans whose
  action is the fight count it: the evil leash's fight is one (`FindSomethingToDoOnParticularObject`,
  `CreatureDecision.cpp`), while telling a creature to go away, whose agenda is the fight's one time in two, counts
  its own action. The opponent, under orders, has no plan of its own to count.

### Fights: the blows' force and the computer

- **A blow's force** ✅ `DoFightActionAction` 0x48A5E0 (v1.42 0x48B064..0x48B0CA; bw1-decomp `Creature3D.cpp`
  `DoFightActionAction`): (W + 3) / (W' + 3) ([0x8C2C50] 3), times size +0x90 / size' +0x90, times the speed +0x49A4,
  in that order. The speed is the one `StartFightAction` 0x4846E0 was asked for plus 0.5 ([0x8AA3B4], written at every
  call, also a refused one): `CheckFightQueue` asks a blow for the charge (an integer, `fild`) times the float 1/1200
  ([0x8CF174] 0x3A5A740E) plus the double 0.5 (0x48990E), the special move for 1.5, a step for 0, the computer for its
  +0x49A8; it is read only here, the fight animations moving on by `GetFightMul` (1.1 × 0.9 for steps, × 0.6 else)
  alone (ours since 2026-11-15, raffclar's 11bc848ea refitted: `creature_fight::ActionSpeed`, `PlaybackSpeed`); at or below 0.04 ([0x8CF190]) it is 0.04, not below 2 ([0x8AB478]) it is 2; then `fadd st0, st0`
  doubles it only when the animation +0x49A0 is 130 (`cmp 0x82` at 0x48B0BE). W is the weak-strong target 3D +0xAC,
  clamp(`ConvertStrengthTo3D` 0x4F02B0 (strength, species), −1, 1) = 2 × (0.8 × strength + 0.2 × the species'
  strength) − 1 ([body](body.md)); its only readers are `GetMass` and these two loads. The oracle's 0x4F02B0 for a
  species of 0.6: strength 0.37 → 0xBE2C0830, 0 → 0xBF428F5C, 1 → 0x3F570A3E, 0.9 → 0x3F2E147A.
- **The reach of the first special move** ✅ the same function (0x48A8F4): the swing's puff (2 × size × the scale)
  and the radius a blow lands within (scale × size × 0.2 × 15) take the scale 2 only for animation 130, else 1. The
  second special move, 136, is neither doubled nor reaches further.
- **The computer's wait before it takes over** ✅ +0x4AB8, whole milliseconds, while +0x579C is 1 (the player with
  the computer waiting). `StateAction` 0x486A00 takes the creature's own turn milliseconds (+0x48B4, bw1-decomp
  `IntTimeInc`) off it in four states: the block (0x486AE0, 143), the reel in a block (0x486E37, 198), the stance
  (0x487293, before `DoFightMainAction`) and an action, a blow, a step or a reel (0x4873D5, before
  `DoFightActionAction`). Only the block and the stance hand over (`jns`: below 0, +0x579C = 2); in an action or a
  reel in a block it goes on below 0, and the computer takes over as soon as the creature is back in its stance or its
  block. The block's start and end, the casts and the faint do not count. 15000 ([0x8CF0AC] through `__ftol`) is
  written by `AddToFightQueue` 0x489A43 (also turning 2 into 1) and by `CheckFightQueue` 0x4895AE, which the stance
  and the block call only when +0x579C ≠ 2: there, with the opponent within `ArenaEdgeFraction` of the arena's radius
  of its middle and a move queued, before it looks whether the move can be made (a blow still waiting for its charge
  stays queued and still renews the wait). `StartFighting` 0x4844FD writes the 3000 of the start. With +0x579C = 2
  the stance chooses its own moves and the block ends at random (`GameRand(8) == 1`); neither reads the queue.
- **What the computer sees of its opponent** ✅ `DoFightMainAction` 0x489180 (v1.42): a jump table at 0x4894F4 on the
  opponent's state − 0x17. The stance (0x17) and the end of a cast (0x22) give the lot to attack (16, 8 or 1); an
  action (0x18), the start of a cast (0x20) and a cast (0x21) read the opponent's animation +0x49A0: 125..136 a blow
  (0x48934F), 137 a step in (0x4893E1), any other an attack at once (0x489488), which is what a cast's own animation
  gives; the block's start, the block and its end (0x1A, 0x1B, 0x1D) the block's choice (0x48942E); the reel in a
  block (0x1C) an attack at once; the others nothing. The lot to strike back, `GameRand(5)` (0x489377, 0x4893FE,
  0x48943F), is drawn only by the style 2 (`cmp ecx, 2` before each) and only against a blow, a step in or a block.

### Fights: the script natives

✅ Read in the v1.42 exe (bw1-decomp has only their declarations, `src/Black/Script.h`). Each pops as listed, looks the
thing up with `GetScriptGameThing` 0x70D220 and tests it with vt +0x34 (is a creature): a thing that is not one prints
"Thing not creature!" ([0xC0CF98]) and the native does nothing (pushing 0). Only IS_FIGHTING prints "Thing not
found!" ([0xC0CFAC]) for no thing; the others say nothing of it. The per-creature fields are `LH3DCreature`'s
(`Creature::GetCreature3D` 0x477850).

- **IS_FIGHTING 229** `GScript::IsFighting` 0x6F4D40: pops the thing, pushes `Creature::IsFighting` 0x47B1C0 as a
  bool: the fight opponent +0x528C (bw1-decomp `FightCreature`) is set. `StartFighting` 0x484410 sets it as the duel
  begins (state 0x16, the start, after the walk to the places); the fight's end fn_004845F0 clears it. So the
  scripts' "fighting" is the duel only.
- **SET_CREATURE_AUTO_FIGHTING 390** 0x6F5CF0: pops the creature, then the bool; `SetAutoFightStatus` 0x47D2F0 writes
  +0x579C = 2 for on, 0 for off. +0x579C is who fights for the creature (bw1-decomp's `FIGHT_CONTROL_AI` names): 0
  nobody, 1 the player with the computer waiting (+0x4AB8 counts down in the stance, the block, its reel and the
  actions, by bw1-decomp; below 0 it becomes 2), 2 the computer. The creature fight action sets 1 for a human player's creature and 2 for any other as a
  fight begins (bw1-decomp `CreatureAction.cpp`), whatever a script set before. `AddToFightQueue` 0x489A20 turns 2
  into 1 and leaves 0 alone; with 2, `ShuntFightQueue` takes nothing off the queue and the stance does not read it.
- **IS_AUTO_FIGHTING 391** 0x6F5D70: pushes +0x579C ≠ 0 (fn_0047D310) as a bool. It reads the field the last fight
  left, in or out of a fight.
- **SET_CREATURE_QUEUE_FIGHT_MOVE 392** 0x6F5DF0, **_SPELL 393** 0x6F5E60, **_STEP 394** 0x6F5ED0: pop the number,
  then the creature; fn_0047D320 / fn_0047D340 / fn_0047D360 call `AddToFightQueue(number, false)`, the spell with
  | 0x4000 and the step with | 0x8000, at the back of the queue. The queue's numbers (`CheckFightQueue` 0x489540,
  `AttemptAttack` 0x489CE0): 0, 1, 2 a blow high, in the middle, low; 3 a block; 4 the special move; 0x8000 | an
  animation played by `StartFightAction(value & 0x3FFF)`; 0x4000 | a miracle. A blow is queued waiting for its charge
  (+0x4AF4 = −1, +0x4B24 set), which only `ValidateFightEvent` (the hand let go) gives; a hit takes it away
  (`ReceivedFightImpact3d`). So a blow a script queues for another god's creature is never made, and blocks the
  moves behind it until the creature is hit.
- **GET_CREATURE_FIGHT_ACTION 395** 0x6F5F40: pushes as an integer `Creature::GetCurrentFightAction` 0x47D380 of the
  animation +0x49A0 (bw1-decomp `CurrentAnim`), by the byte table 0x47D410 for 106..193 and else 10 (bw1-decomp
  `FIGHT_ACTION` names): 106 → 9 fainting; 110..112 → 4 casting; 122..124 → 0 nothing; 125..129 and 131..135 → 3
  hitting; 130, 136 → 5 the special move; 137..140 → 2 stepping; 142..144 → 1 blocking; 179..183, 184..188, 189..193
  → 6, 7, 8 reeling high, in the middle, low; every other (0, the power-up 108, the reel in a block 198) → 10.
  +0x49A0 is not the animation playing: `StateSet` 0x484EC0 writes 0 entering the stance (state 0x17, 0x4850B3) and
  standing (state 0, 0x484F20); `StartFightAction` 0x4846E0 and the reel `StartFightRecoilAction` 0x484790 write the
  action's animation (the reel in a block 198); `AttemptAttack(3)` writes 143 as the block starts (the end of a block
  keeps it); `CheckFightQueue` writes 111 as a miracle's cast starts; the faint writes 106, getting up 107; the start
  and the finish keep what was there. So in its stance a fighter answers 10, not 0: the guide's bout test
  `GET_CREATURE_FIGHT_ACTION(MyCreature) == 0` ("Go on. Hit him!" (`HELP_TEXT_NEW_DEVELOPMENT_STAGE_GUIDE_TEACHES_FIGHT_33`), CreatureGuide.txt 26681) never holds.
- **CREATURE_FIGHT_QUEUE_HITS 396** 0x6F5FC0: pushes as a float fn_0047D470, the count of queue entries (+0x4AC0
  of them at +0x4AC4) that are 0, 1 or 2.
- **SET_FIGHT_EXIT 420** `GScript::SetFightExit` 0x6F6060 (no shipped script calls it): pops one value and writes it
  as it is to `CameraModeNew3::AutoEndFight` [0x9CE6BC] (1 from the start; its only writer). `EndFightNow` 0x45A830 and
  `EndFightSoon` 0x45A800 act only with it or their argument set, and every call passes 1 but two `EndFightNow(0)`: the
  drag away (0x45BB4C, [Dragging away](#fights-the-camera)) and the zoom out past 40 (0x45E538). So with it 0 the
  player cannot leave a watched fight by either; the zoom still stops at 40, the drag still re-grips the camera
  (`UpdateClickParams`), and the fight's end, its arena gone or a fighter gone still end the watch. Not saved, and kept
  across lands.

### Fights: the battles fought and won

- **Battles fought** ✅ (2026-11-19, v1.42): the creature's `NumBattlesFought` (+0x178) is set to 0 by the two
  `Creature::Creature` constructors (0x473BB8 and 0x4746EA) and read from the mind file as it loads (bw1-decomp
  `CreatureMentalSaveAndLoad.cpp`, after the kill counts), and the FIGHT sub-state's start adds one to it for each
  fighter as its duel starts (`xref.py field Creature 0x178`: `inc edi` at 0x5037CB, written at 0x5037CC, just after
  the reaction's `CreateReaction` 0x5037BD; bw1-decomp `CreatureSubActions.cpp` 1543 `NumBattlesFought++`). The
  fight's own start (`StartFight`) does not touch it. So the statistics' "Battles Fought:"
  (`GameStats::GetCreatureNumBattlesFought` 0x5653E0) counts the duels the creature started. Until 2026-11-19 this
  line said nothing but the constructors and the load wrote it: the write at 0x5037CC was missed. The battles won (+0x17C) go up for the winner in `Creature::ApplyEffect` (0x478ECA..0x478ED5)
  and `Creature::ReduceLife` (0x47DDD1..0x47DDDC).
- **The winner's plan** ✅ (2026-11-14, v1.42 bytes; bw1-decomp `Creature3D.cpp` 5328, `Creature.cpp` 2517 and 4585):
  every knock-out forces a plan on the winner before the loser faints: `CreaturePlan(desire 0x18 ObeyPlayer, action
  0x27 ShowImpressiveAnimation, or 0x13 Poo when LH3DCreature +0x9C is below −0.5, the belief about the loser as
  activity and act-on object, nothing used, priority 1.0)` (`0x4F1230`, the float written to every priority of the
  plan), then `ForceActivityAndForceAction(plan, 1, 1)` 0x4C44B0. By a blow (`DoFightActionAction` 0x48A5E0 at
  0x48B2A5..0x48B2DA) nothing more: mind +0x1C14 stays as it was. By a loss of life (`ReduceLife` 0x47DDC5..0x47DDCB)
  and by a miracle (`ApplyEffect` 0x478EBE..0x478EC4), mind +0x1C14 = 1, the plan carried out as an order. Then the
  win is counted (+0x17C) and +0x10B0 set.

- **No attitude of its own after the fight** ✅ (2026-11-16, bw1-decomp `CreatureSubActions.cpp` 2545 and 2558,
  `CreatureAction.cpp` 121, `VillagerReactionToCreature.cpp` 485): the response after a fight plays the happy or sad
  action and, left no stronger, plans its fear; it touches neither creature's `CreatureAttitudeToCreature` (its
  `HowNice`, `HowImpressive` and `HowMuchAttentionPaidToMe`). The Fight action's own attitude entry is
  `AttitudeToCreatureNone`, which answers a town's attitude and changes nothing. What the two remember of each other
  after a fight is only what the blows left while they fought: a hit lowers the victim's `HowNice` of its attacker in
  `Creature::ApplyEffect` (bw1-decomp `Creature.cpp` 2546..2561, through `UpdateHowNiceIsCreature`), once per the
  niceness wait, and the win and loss counts above. So no further attitude change is due after the response.

## openblack

The fight camera, the panel, blocking, the reel, fainting and the fight's miracle side (`ApplyEffect`, inventory R22)
are done. Porting decisions: [Port decisions: the creature](../project/port-decisions-creature.md).

### The fight start and the camera

The camera's side of the watch (`camera::FightWatch` in `src/Camera/FightWatch.h`, the orbit in `src/Camera/FightOrbit`) is on
[the player camera: watching a fight, the camera's side](../camera/player-camera.md#openblack); this section is the
fight system's side.

- `creature_fight::ViewAtFightStart` is the rule; each fighter's duel start (`CreatureFightSystem::BeginDuel`, through
  `WatchFightStart`) asks it, as the original's FIGHT sub-state's start does, through the agreed
  `camera::FightWatch` that the player's camera model gives (`CameraModel::GetFightWatch`, null for every other model)
  and either calls `FightWatch::StartFight` with the two fighters (the one that made the arena first), the arena's
  middle on the ground and its radius, or plays `audio::guidance::RemarkCreatureFight`. Not while a script camera mode
  is on or the script has the screen (`interface_active`), which stands for the failed `dynamic_cast`. The fight
  system no longer moves the camera itself: the flight to the arena and the following of the fighters are the
  camera's (0x45A5B2.., `Update` 0x45E37E..0x45E8D6). The debug window's camera switch keeps only the watching off.
  openblack asks at each fighter's duel start, so twice a fight, as the original (since 2026-11-19; before, once a
  fight as its arena appeared). Tests `CreatureFightCameraTest.*`.
- **The arenas:** `CreatureFightSystemInterface::GetArenas` lists the fights now on, newest first, each as an
  `ArenaView` (maker, opponent, middle, radius), from the `CreatureFighting` of the creature that made the arena
  (`madeArena`), read through the const registry. The view's middle is `map_coords::Quantise` of the float middle
  `MakeArena` keeps (ToFixed then ToMetres), the position as the original's arena stores it; its height is left to the
  reader (the land under it, as the altitude is 0); `ArenaOf` gives the arena a creature made or was called into. The
  order comes from `creature_fight::Arena::serial`, counted by the fight system as each arena is made. `GetArenas` is
  read by the fight music's arena branch (`CreatureFightMusic` in `src/ECS/AudioQueries.cpp`), and `ArenaOf` by the
  panel and by the villagers' reactions (a creature in an arena stops a villager's reaction to it,
  `VillagerCreature.cpp`); the count is only written where an arena is made, and no part of the turn state hash
  reads `CreatureFighting`'s contents, so the verification runs are identical. A fight takes the nearest arena on the list (the
  fights' own, then the land's, the newest first) strictly closer than `creature_arena::ReuseDistance` (10 × the
  run pace) to the middle in 16.16 (`creature_arena::Nearest`, `GetDistanceInMetres`), at min(its radius, the fight's) (0x424E70's reuse; `CreatureFightSystem::ArenaToTake`,
  `CreatureFighting::tookArenaOf`), else looks for a new one on clear ground: `FindNearestArenaOrCreateNew` 0x424E70 sets the creature's clear-area
  search to 500 m (51 cells, `ClearAreaState::FindClearArea` 0x4DFC80 `Size = SearchRadius / 10 + 1`) and its width
  to 2·t·R, sets `UseFightCheckForActivity` (0xD38338) around the search, and tries t = 1.0, 0.9, … while t > 0.59
  (t a float stepped by the float 0.1); the first found makes the arena at the found middle with radius t·R and
  CreatedForFight 1; none makes the sub-state fail (`SubStatePerformCreateArena` 0x507480). The fight's cell test
  (`IsSquareClearForActivity` 0x6059A0) keeps a temple's heart's cell out and keeps the cell clear of the shapes of
  the things `CanFightAroundObject` 0x481A40 says no to: not living, with a model, and a storage pit or a town centre,
  or taller than 15 × the creature's drawn size, or neither an abode nor a thing that can become a physics object
  and is not immovable (`creature_cast_moves::CanFightAround`, `mind_detail::BlockerOf`'s `fightCheck`). openblack:
  `creature_arena::Place` over `creature_cast_moves::FindClearArea`, `StartResult::NoRoom` without room. As a fight takes its arena it plays the in-game sample 176 there, as
  fn_00424AB0 does (0x424AB0..0x424B3A: bank +0x3AC, sample 0xB0, positional, not following, the arena's MapCoords
  point): `StartFight` at `creature_fight::ArenaSoundPoint` (the middle quantised) on the land there, 3D, not
  tracked, owned by the arena (its thing on the game's list, `CreatureFighting::arenaThing`), as the original's; test `CreatureFight.ArenaIsSizedByTheBiggerCreatureAndCapped`.
- **The radius and the range:** `creature_fight::ArenaRadius` is `GetArenaRadius` 0x424FB0 step for step (the units
  of each, the choice, then × 2.6 and the bounds; test `CreatureFight.ArenaIsSizedByTheBiggerCreatureAndCapped` pins
  a size where the order of the products shows), on the bodies' drawn sizes (`creature_pose::DrawnSize`, the pen's
  in a temple's pen; test `CreatureFightTurnsTest.TheArenaIsSizedByTheBodiesAsDrawn`) since 2026-11-03, where
  openblack had passed `Creature::size` and taken 39 × the larger. `CheckFightQueue`'s 0.8 R is openblack's `TakeOrder`; a back or side step is refused beyond 0.8 R at every
  start of a step, as the original's (`creature_fight::CanStep`).
- **The stamina's regain** ✅ (2026-11-03): `creature_fight::k_StaminaPerTurn` is the exe's own float, 0.0016666
  (0x3ADA71D1 at [0x8CBF54], read by `Creature::ProcessState` at 0x473AA9 while the creature has an opponent, the
  stamina then kept in 0..1), in place of openblack's 1/600 (0x3ADA740E), as raffclar's still is. Test
  `CreatureFight.HealthStaminaAndLife` pins its bits.
- **The fight health and the life below none** ✅ (2026-11-03): a landed blow takes its damage off the victim's fight
  health with no lower limit (`creature_fight::HealthAfterBlow`, as `ReduceFightHealth` 0x480380), and the fight's end
  takes `(1 − fight health) × 0.25` off the life with neither kept within 0 and 1 (`LifeAfterFight`, as
  `EndFighting` 0x4845F0 at 0x484685..0x484698), so a knock-out below none costs more than a quarter and the life may
  go below none. The life is set through `ecs::life::SetLife`, as the original's goes through the creature's
  `SetLife` (`Object::SetLife` 0x63A140): an indestructible creature keeps its life against one of a hundredth or
  less. openblack had stopped the fight health at none and kept the life within 0 and 1. Tests
  `CreatureFight.HealthStaminaAndLife`,
  `CreatureFightTurnsTest.TheFightsEndPaysForAFightHealthBelowNoneAndTheLifeMayGoBelowNone`. raffclar's
  `HealthAfterBlow` and unclamped `LifeAfterFight` (his PR #1063) taken.
- **The end:** fn_004845F0's life loss is openblack's `EndFightFor` (`creature_fight::LifeAfterFight`), so
  `EndFightFor` tells the camera (`FightWatch::EndFight`) and takes the life loss when
  `creature_fight::CameraLingersOnEnd` holds for the fighter's state (the life loss under it since 2026-11-20). Of the running sub-state's three ends only (c) is matched: a duel whose opponent has gone or left
  the duel (`ProcessDuels`) calls `EndFightFor` and then, for the local player's creature, `EndFight`.
- **The stop chain pays the life again** (read 2026-11-21, issue #277; bw1-decomp `Creature3D.cpp` 2349, 2805-2950,
  6862, `Creature.cpp` 1209-1310, 1818, 2480-2568, 4585, `CreatureAction.cpp` 6993; xref note #8124 for the exe's
  partner call): `EndFighting` 0x4845F0 changes no state: it clears the opponent, starts the linger, pays
  `(1 − fight health) × 0.25` (0.25 = 0x3E800000 at [0x8CF080], 1.0 at [0x8AA390], oracle) and sets +0x5238, which
  `StateSwitch` reads only as the body's animation moves on (the start's, the block's and the cast's at their ends, the
  stance at once), so the body stays in its fight state at least through the stop that called it, and every
  further `EndFighting` before then pays again. Its callers: `EndAnyActions(_, 1)` 0x48F710, which `StopWhatIAmDoing` 0x4758D0 calls at its
  end for every stop (after failing its 3D opponent: the opponent's strength gain, its +0x528C cleared, its
  `FinishActionUnsuccessfully`), and `FinishActionGeneric` 0x475880 fails the mind's partner (+0x1BE8) after its own
  stop; and the fight sub-state 0x503830 twice, at its ends (b) and (c), each returning finished, so its next sub-state
  (`SubStateFinishFight`, which waits for the body to stand) never calls it again, and the plan's later end finds the
  body standing. A knock-out (a blow, `DoFightActionAction` 0x48A5E0; a miracle, `Creature::ApplyEffect`; a loss of
  life, `Creature::ReduceLife` 0x47DD00) forces the winner's plan (`ForceActivityAndForceAction` →
  `FinishActionUnsuccessfully`), which stops both, then `Faint` stops the loser again (`EndAnyAnimsRapidly` only marks
  the animation, `StopMoving` acts only on a walk): with both minds partners the winner's body ends its fight twice
  and the loser's four times, with none once and twice. Each end pays while the body is in the midst of the fight, so
  a knocked-out loser at fight health 0 or below loses its whole life or more. It does not die of it (read 2026-11-21): every
  payment goes through vt +0x5B0, `Object::SetLife` 0x63A140 for a creature, which only stores the life (refusing
  0.01 or less only for an indestructible thing, or one a script holds while a script owns the widescreen bars), and
  nothing in the creature's code kills it for a life of none: `RespondToPhysicalProblems` makes a creature with no
  life `Faint` (the plan `CREATURE_DEAD`, a faint), which returns at once for one already fainted. Three of the
  loser's four payments come before its `Faint`, the fourth inside it (its `ForceActivityAndForceAction`, before
  `Fainted` is set); none of them can kill, so the loser lies fainted with its life below none until its rest
  brings it round. openblack's the same: `ecs::life::SetLife` stores the creature's life with no death branch, its
  faint does not read the life, and a creature out cold does not faint again (test
  `CreatureFightTurnsTest.AKnockOutPaysTheWinnersLifeTwiceAndTheLosersFourTimesBetweenPartners`: at fight health
  −0.2 the loser's life is −0.2 and it lies knocked out, not killed). Since 2026-11-21 `ecs::life::SetLife` keeps the
  life of a thing a script holds while a script owns the widescreen bars as well as an indestructible one's, as the
  object's setter (`ecs::life::ProtectedFromDeath`, test
  `LifeRules.TheObjectsSetterProtectsAnIndestructibleThingAndOneAScriptHoldsUnderTheWideScreenBars`; the hundredth
  0x3C23D70A at [0x8C5840], oracle), where only a script's SET_PROPERTY had. Since 2026-11-21 openblack's `Win`
  counts the ends with `creature_fight::RunStopChain` (raffclar's `RunStopChain` and `KnockOutSteps` from his
  7070d5c97, checked against the C above; `StepsOf` and `LifeAfterPayments` not taken: each payment goes through
  `ecs::life::SetLife` in turn) and `EndFightFor` pays that many times (tests
  `CreatureFight.TheCallsOfAStopChainEndTheBodyOfEachCreatureAgainAtEachStop`,
  `CreatureFightTurnsTest.AKnockOutPaysTheWinnersLifeTwiceAndTheLosersFourTimesBetweenPartners`). The camera's linger
  at each end is harmless twice. The strength gains the chain counts (`FinishActionUnsuccessfully`'s own while its body has an opponent, and
  `StopWhatIAmDoing`'s for the opponent, the creature action table's fight row) are given since 2026-11-21: two each
  between partners, one each with none, in a knock-out (`Win`, where openblack had given none) and a faint by other
  causes (`ForceFaint`, where it had given one each); test
  `CreatureFightTurnsTest.AKnockOutOrAFaintBetweenPartnersGainsEachCreatureTwoFightsStrengths`. A landed blow itself costs no life:
  `ReceivedFightImpact` applies a hit of 1.0 × 0.5 × 0.05 = 0.025 (0x3D4CCCCD at [0x8AC3F4], oracle) with its byte set,
  and `Creature::ApplyEffect`, the victim fighting, skips the fight branch and returns 1.0 before `Object::ApplyEffect`,
  so only the opinion step acts ([a landed blow's opinion](#miracles-blocking-and-fainting)).
- **The fight music:** `GameQueries::creatureFightMusic` is assigned (`CreatureFightMusic`: the interface's creature
  fight state 0x10 as the predicate `ecs::audio_queries::LocalPlayerDirectsFight`, then the arena branch;
  [Fight music](../audio/music.md#fight-music)). The gesture pass reads the same state (`gestures::CurrentFight`,
  `FightGestures::controlsUp`): while the local player's creature duels with the fight controls up, the gesture stage
  is the fight's, and holding the move button wipes the path. In that state the fight's miracles are looked for: one
  drawn whose line from the creature to its opponent meets the opponent's skin sends packet 0x5A, which queues the
  miracle in the creature's fight at the next turn
  ([gestures](../magic/gestures.md#what-is-looked-for-and-when)); before them the special move's gesture (the star),
  which sends packet 0x22 with move 4 when the same line meets the opponent. Its presses are ([The player's presses](#the-players-presses)).
- **Seen through the real input path** (2026-11-13, `refs/realinput/fight_watch_turn.log`,
  `tools/checks/realinput/fight_watch_turn.txt`, the testbed scene combat.fight_panel with the world camera trace): the
  player's creature's fight is watched as it starts (line 131, the first frame round the fighters); the rotate left key
  turns the orbit from 1.5708 to 0.3927 (lines 131-522), the tilt up key tilts it from 0.40841 down to its least,
  0.24166 (lines 587-665), the rotate right key turns it back up (858-916), and the land dragged away with the Move
  button ends the watch (line 1112, "watching 0 (was 1)"); a double click of the Move button onto the arena after
  it watches it again as the flight to the point starts (line 1122, "watching 1 (was 0)"; the ref of the recipe's run
  with the double click at (512, 255), over the arena).
- **Fights on Land 1:** only from the Guide's fight lesson on, which no verification run reaches, so the runs are
  identical.
- Since 2026-11-09: the arena's centre: the in-view test and the drag away read it as a map position keeps it, as
  the original's `GetPos` everywhere (`CreatureFightSystem::WatchFightStart` quantises it).
- Since 2026-11-09: the zone test of `FlyToPosFoc` (`InsideInclusion`) on the fight's flight, as on every flight to a
  place (`camera_flight::FencedPlace` in `DefaultWorldCameraModel::FlyTo`).
- The two starts of the camera's own are ported (35171c8ab, 712707382): lingering over an arena for more than 1000 ms
  (`fight_orbit::ArenaUnderView`, `k_ArenaLingerMs`) and the double click onto one (`fight_orbit::ArenaAtPoint`),
  over `CreatureFightSystemInterface::GetArenas` (tests `FightOrbit.TheArenaLingeredOverTakesInWhereTheCameraIsAndWhereItLooks`,
  `FightOrbit.TheArenaDoubleClickedOntoIsTheFirstWhoseRadiusReachesThePoint`); the follow of the creature double
  clicked is too (2026-11-09).
- Since 2026-11-09 (`fight_orbit::RaisedMiddle`, `CreatureFightSystemInterface::HeadHeight`): the middle's raise by a
  quarter of fn_004867B0 for each fighter. Read 2026-10-24: fn_004867B0 is
  `LH3DCreature::GetHeadHeight` (0x4867B0..0x4867E3), the y of `GetHeadPos` 0x4813B0 less what the creature's vt +0x28
  gives for that point (`fsubr`, a float); `GetHeadPos` is the translation (+0x24) of bone [+0x51B8] (48 bytes a bone)
  in `GetSafeBuffer` 0x4842B0's pose. Porting it needs the creature's posed head bone in the camera's orbit, and
  vt +0x28 is not read. Read 2026-11-09 in bw1-decomp: vt +0x28 is the land's altitude under the point
  (`Creature3D.cpp:3433-3437`, `GetAltitude`), the raise (second fighter's + first's) × 0.25
  (`CameraModeNew3.cpp:3407-3408`); `CreatureFightSystem.cpp`'s `HeadHeightOf` already gives this from the turn's
  pose. The orbit's radii are `LH3DCreature::BodyRadius` (`Creature3D.cpp:688-696`, Size2, the standing height over a
  model height, times Radius2D), which openblack's orbit takes through `ecs::object::GetRadius` (a creature's
  `creature_morph::Radius`, [the camera's domes](../camera/player-camera.md#the-domes-and-the-land-probe-in-openblack)).
- Since 2026-11-09: the double click on a creature (`CameraModeNew3.cpp:3270-3392`): the original flies as to any
  object (fence, help, map disc, arena under the point with no fight watched in place of the follow, the
  woosh), then pushes a `CameraModeFollow` on the creature; openblack's `UpdateModeFlying` does the same
  (`camera_flight::FollowAfterFlight`, Creature Mode's lock-on).

### The player's presses

The interface's fight state is the hand's (`HandSystem::InFightState`, `HandFightPress.cpp`, the rules in
`ecs::hand_fight`, `src/ECS/HandFight.h`): its action state number is 0x10 while the player's camera watches the local
creature's duel and the hand holds nothing (`ecs::audio_queries::LocalPlayerDirectsFight`) and nothing else holds the
hand, and 0x17 / 0x16 while a press on a body is held. In it the grab button's press (the left or the middle button)
and else the action button's go to the fight, paused or not, and nothing else of the hand takes them, the double click
and the land grip among them; each wipes the gesture's path.
- With an object kept by the interface the press is a body's: only the player's creature or its opponent, where the line
  through the cursor meets its skin as drawn (`CreatureFightSystemInterface::BodyHit`: every triangle of the creature's
  own mesh the game's mesh test looks at, posed by the drawn bones and shaped as the body is, from either side, the
  nearest ahead, `creature_skin_ray::Nearest` after `MeshIntersect::GetNearestIntersection`, the spot on a
  triangle worked out through its second edge's x, or its first's when the second has almost none, and a triangle
  with almost no x along either edge left out, as there (the frozen exe's second branch, 0x865020, read 2026-11-14:
  1.20's too; `creature_skin_ray::SpotOn`; before then the first-edge branch was missing); the band by the hit's height over the body's foot,
  shared by its head bone's height above the land, `GetHeadHeight`, the species' head action point in the turn's pose),
  while fewer than twelve moves wait
  (`QueuedMoves`) and no apply waits (the hand's apply gate): `game_packets::Type::FightMoveReplace` / `FightMoveAdd`
  with the move as the scripts number it (`hand_fight::BodyMove`), held until its own button is let go (or the
  interface stops acting, or the map's clear), when `FightCharge` carries the held time (`hand_fight::HeldMs`, on the
  visual clock).
- With none it is the ground's, at the hand's action point: `FailApply` off the map or with the creature not duelling,
  nothing outside the arena (`hand_fight::InsideArena`, strict, in the FPU's float steps) or with twelve moves waiting,
  else `FightSelectPoint` / `FightApplyPoint` with the point's map position, which shuts the apply gate until its turn.
- Each press plays sample 1 of the game's sounds where it lands.
- Each press leaves its mark (`creature_fight_marks`, on the fighter's `CreatureFighting::marks`; the hand calls
  `MarkOnSkin` / `MarkOnGround` as it presses and `LetGoOfMark` as it lets go), at most twelve, which a replace, each
  move taken (`CheckQueue`) and a hit on the waiting blow take away as the original's; each turn the held mark counts
  the turn and the ground marks follow the creature (`TurnMarks`); each frame the fight system works out their
  sparkles (`UpdateSparkles`, `Sparkles`), which the renderer draws as one-frame puffs of the blobs sheet, added
  (`DynamicsSystemInterface::AddedSprite`). The colours are pinned by `FightMarks.EachSparkleIsColouredByItsPlace`.
- At the turn (`ecs::creature_fight_packets`, registered with the hand's packets): a ground press steps the sender's
  creature (`CreatureFightSystem::GroundPress`, the step by `creature_fight::GroundStep`, bit for bit with
  `FightClickGround`) or, with the creature gone or not duelling, shows the failed command's spot visual; a body press
  queues its move while the body is there (`QueueMove`); the charge goes to the blow (`ReleaseCharge`).
- Refitted from raffclar's 83e1943cb, 42e099769 and 98b0b5ea9 (his Move and Action buttons, the presses only while
  the fight is shown, every press of the empty hand to the fight), wired at the original's interface state instead of
  his `Game.cpp`. The dormant `CreatureFightSystem::Press` and its `CreatureFightPress` component, which nothing in the
  game called, are gone, and with them the old ground rule (the longer axis, within 1.5 radii), which was not the
  original's.
- Tests: `HandFight.*`, `HandFightPacketsTest.*` (`test/creature/test_hand_fight.cpp`),
  `CreatureFight.AGroundPressStepsAsTheOriginal`, `CreatureFightTurnsTest.AGroundPressQueuesTheStepTowardsThePoint`,
  `CreatureFightTurnsTest.ALineOfSightMeetsNoCreatureWithoutItsSkin`, `CreatureSkinRay.*`. The Land Island window's "Hand's action state"
  shows 16, 22 and 23 in a fight. Testbed `combat.player_clicks`: neither tiger fights by itself, as in Land 1's
  lesson, and the scenario's mouse (the pointer put on a creature, `PointerTo` with `atCreature`, and its buttons through
  the hand's own input) clicks the opponent's middle with the action button, the player's tiger, then the opponent's
  head with the grab button. Testbed `combat.fight_miracle_gesture`: the same fight, the player's tiger knowing the
  lightning, whose gesture (the fork up) the scenario's mouse draws with no button held, through the gesture pass's fight
  stage ([Fights: miracles, a tornado and fainting](#fights-miracles-a-tornado-and-fainting) for what the lightning
  then does to the opponent); six seconds later it draws the special move's star.

### The arena's ring

`CreatureFightSystem::UpdateRings`, from the fight system's frame update: each arena now in use
(`GetArenas`, keyed by its number `ArenaView::serial`) is given a ring the frame it is first seen, a
`particles::LightSheet` started on `creature_arena_ring::Points` (bit for bit with the original's, each point on the
land at its map position), white, `creature_arena_ring::Height` high, its strength moving one point every 0.03 s, fed
in at 1.0, spread 1.01, its middle at the origin until first built; the particles move it on and draw it each frame
(`ParticleSystem::UpdateFrame`, `AddLightSheets`) while the fight system keeps it, and an arena no longer in use lets it
go. Refitted from raffclar's 885337343 and fa3fef479 (his `creature_arena` ring), with the original's white where his
was grey. The script's arenas (`CREATE_ARENA`) have no fights yet, so they draw none. Tests:
`CreatureArenaRing.ThePointsAreTheOriginals` (36 oracle points), `CreatureArenaRing.ItStandsASixthOfTheRadiusHighInWhiteLight`,
`CreatureFightTurnsTest.AnArenaStandsInARingOfLightWhileItsFightIsOn`. Testbed: every `combat.*` scenario shows it.

### A fight a script forces

- `Fight` is an executor the planner chooses from anger and the leash and scripts force (`creature_plan_actions::For`,
  `Build::Fight`, target a creature; 2026-11-20): the game's info.dat lists it under anger, the first desire-action
  table (right after the 328 action rows at 0x4BD40 + row x 0x100, 30 int32 words a desire, a desire's list at index
  desire - 1): anger (desire 2) at index 1 holds 238 PutOutFireWithMagicWater, 21 Fight, 18 Stomp, 236 Kick, 15 Hurl,
  45 CastLightningBolt (the layout checked by tiredness, desire 8: 17, 78, 313, its three sleeps); the other two
  tables list 21 nowhere. Its object is another creature unless that one's plan is to die or to lie dead for good (`Target::FightableCreature`, as the row's `CanBeFoughtByCreature`, `Creature::IsDead`: the current plan's action CREATURE_DEAD "Die" or CREATURE_DEAD_FOREVER "DeadForever"). Its row's own test, life above a tenth (`IsCreatureHealthyEnoughToFight`), is the
  planner's, never a forced plan's. Before, openblack kept it among the forced-only actions (since 2026-10-18), so an
  angry creature never planned a fight. Its agenda (`creature_mind::FightCreature`) follows the builder's shape:
  - the request to the other to fight (`RequestPartner`, `RequestKind::Fight`, with an angry face): the other agrees
    only when it is free for it, under a script's control as the asker is, and of a height from half to twice its own
    (`creature_friendship::AnswerOf`);
  - the other stood still in its mind (`Demobilise`);
  - the main step `Step::Kind::Fight`: as it starts, the mind asks `CreatureFightSystem::StartFight(creature, other)`.
    One that does not start gives up the rest of the agenda. A fight that starts runs the sub-actions from
    TURN_TO_FACE to the duel as the fight's own stages, in the original's order (below), then the duel and the
    response. The mind leaves the body alone while it is fighting or knocked out, and the step is done on the first
    turn it thinks again;
  - the other let go (`Remobilise`).
- **The set-up's stages** (2026-11-19, refitted from raffclar's 09704443f, deebc1da3 and cabae485e and their
  refinements through d23d2227b; his tree was the source): `CreatureFighting::Stage` FaceOff, Taunt, Point, Approach,
  Ready, Square, then Duel, as the sub-actions. The creature that started the fight leads, counting its turns of the
  face-off: on the first it asks (an angry face), on the second the other's mind stands still, on the third the other
  is told to turn to face it (an angry face), and from the fourth it turns itself (TURN_TO_FACE_OBJECT 0.1: the
  turn asked for until the body takes it, checked once the body is free, then held 0.1 s in whole turns,
  `creature_turn_to_face::Step`, his `CreatureTurnToFace.h` taken whole). On the turn after its own turn is done
  both taunt (INDIVIDUAL_ACTION, above). At the end of its taunt the arena appears (CREATE_ARENA:
  `CreatureFightSystem::TakeArena`, the search above, from where the two stand then; with none both leave the
  fight); until then the fight has no arena on the list nor in a save (`CreatureFighting::awaitsArena`). It points
  at the arena's middle on the ground once its body is free, for 20 turns (POINT_AT_ARENA:
  `PointUntilStopped`, then `StopPointing`), then both set off for their places (MOVE_TO_ARENA: the step ends on
  the turn the walk starts, below, and each walks on until its next order stops it), it
  waits until the other is there (WAIT_FOR_OBJECT), tells it to turn to face it on the next turn and turns itself
  on the turn after, and on the turn after its own turn is done tells it to start its duel; each starts its duel
  once its body is free and has the start, stance and finish animations, the other first, and a duel whose
  opponent has its order to start is not over (his `OpponentStartsDuel`). Before the duel only the first creature
  shows anger (on each order's turn, and through its own turns, walk and wait every 4.2 s), as his
  `SetFaceForActionAnger` reading; in the duel both still show it every 4.2 s, as before. The camera's watch of the
  fight starts as the arena appears. Tests: `CreatureTurnToFaceTest.*`,
  `CreatureFightTurnsTest.AFightFacesOffAndTauntsBeforeItsArenaAppears`,
  `CreatureFightTurnsTest.AfterItsPointBothWalkInSquareUpAndTheOtherCreatureIsToldToDuelFirst`,
  `CreatureFightTurnsTest.AFightWithNoRoomForAnArenaStopsAtTheEndOfTheTaunt`. Before, stand-in stages walked both
  to their places first, then turned and taunted, then waited (30 s limits), with the arena made as the fight
  started. Since 2026-11-19 the fight system's side of his `Part` is taken: the start stops only the first creature;
  the other's walk, hands and action carry on until its first order (the order to turn), when they are stopped and
  the mind is told (`CreatureFighting::ordered`, `StopForTheFight`, the mind's `FightOrdered`, also at the order to
  respond once the first creature's duel is over; test
  `CreatureFightTurnsTest.AFightFacesOffAndTauntsBeforeItsArenaAppears`); the mind's side (thinking until the order,
  standing still from the second turn, a new plan calling the fight off) is in, below. Not taken: the hands' check
  before the taunt (ours drops what the creature holds as it stops), the first creature's looks of the set-up
  (`FirstCreatureLook`). Since 2026-11-19 the camera's watch, each fighter's fight reaction and its battles fought
  start at its own duel's start, as the FIGHT sub-state's start makes them (`CreatureFightSystem::BeginDuel`; before,
  the watch as the arena appeared and the reactions as the fight started).
  The longer set-up makes the fight scenes run longer, the testbed's scene lengths being their references' frames:
  1300 frames for most, 1500 for combat.fight_panel, fight_panel_under_fade, player_clicks and villagers_watch, and
  1700 for combat.anger and combat.fight_casts, whose first blow lands later (measured 2026-11-20 at 1700: anger 9
  tried and 2 landed, fight_casts 7 and 1; the set-up's scene commit gave 1300 for these two, too short).
- **The asked creature's mind until its first order** (2026-11-19, refitted from raffclar's `Part` and `onlyAsked`,
  947a32bcd and 82baaf123, and his `FightOrdered` body; bw1-decomp `CreatureAction.cpp` 667, `CreatureSubActions.cpp`
  `SubStatePerformDemobiliseObject`, `SubStatePerformOrderCreature`, `Creature.cpp` 359 and `FinishActionGeneric`): the
  original's other creature is only asked on the first sub-action, and its mind runs on; DEMOBILISE_OBJECT sets its
  mind's `IsDemobilised` until REMOBILISE_OBJECT, so from the second its desires, attitudes and decisions stand still
  while its own sub-actions go on; the first order (`SubStatePerformOrderCreature`) stops what it does
  (`StopWhatIAmDoing(1, 1)`) and gives it the plan to obey the asker (ObeyCreature, priority 1.0), its agenda the
  ordered sub-action then WAIT_FOREVER watching the asker, copied to its previous context. A new plan it takes while
  only asked ends the asker's action through the partner (`FinishActionGeneric`: "Stopping because my partner told me
  to"), so the fight's set-up stops. openblack reads the part from the asker's face-off turns
  (`creature_asked_to_fight::PartOf`, from `mind_detail::FightOf`): asked before the second turn, standing still on
  it, obeying from the order. While asked, `CreatureMindSystem::ProcessTurn` runs its mind whole (before, a fighter's
  mind left its body at once); from the stand-still to the fight's end its desires stand still and it chooses nothing
  (`MindStandsStill`, as `CreatureDemobilised`; a winner made to act on the loser thinks again), its agenda still
  carried out until the order; a plan taken while asked calls the fight off (`Replan`, `CallOffFightItWasAskedTo`,
  `NewPlanCallsOff`). `CreatureMindSystem::FightOrdered` takes the order as a partner's order (`Obey`, shared with
  `TakeOrder`): it stops what it does, its plan is to obey the asker, remembered for the player's feedback, and its
  agenda is the fight under way (its step marked started, so it starts no other, and not set out on by itself), then
  with the asker for its partner the wait for ever. The fight system calls `FightOrdered` at the order and leaves the body
  alone until then (`CreatureFightSystem`, the order turn of the face-off). The debug spawner's mind panel shows the part.
  The order never calls the fight off (2026-11-25): the original's stop (`StopWhatIAmDoing` 0x4758D0, from the order 0x5062F0) clears `FightStarted` and ends a fight only through its body's opponent (`FightCreature`, set from the duel) and an arena it made itself, so a creature whose own plan was to fight the asker, its fight step not reached, obeys with the asker's fight going on; openblack marks it as not set out on a fight before `Obey` ends what it did (test `CreatureMindSystemTest.AnOrderToACreatureThatPlannedToFightTheAskerCallsNothingOff`). Before, its plan's fight step made `EndFightItSetOutOn` call the fight off for both, which, with each creature's whole turn before the next's, kept combat.ai_duel and combat.big_vs_small from any blow. Tests
  `CreatureAskedToFight.*`, `CreatureMindSystemTest.AnAskedFighterCarriesOnUntilTheAskersFirstOrder`,
  `CreatureMindSystemTest.TheAskersFirstOrderGivesTheAskedCreatureThePlanToObeyTheFight`. Changed from his: the part read
  from the asker's turns rather than a field of the fight (the same turns his fight system sets it on), and the
  original's wait for ever after the order where the asker is its partner (his agenda is the fight alone).
- The builder's settings are made by `StartFight` for both creatures: the fight health, the stamina, who fights for
  it (`fight::Control::Player` for the local player's creature, `Computer` for any other) and the lean
  (`fight::FirstTendency` of the alignment for a creature that has not fought before, else what its record keeps).
- The guide's lesson (CreatureGuide.txt, CreatureDevGuideTeachesFight): `CREATURE_DO_ACTION(Guide, 21, MyCreature)`
  puts the guide under the script's control, and MyCreature is under it already (its own forced actions just before).
  So the request finds both alike, and the two must be of a height within half to twice each other.
- Tests: `CreatureFriendship.AFightIsAskedForThenFought`,
  `CreatureFightStep.TheFightStartsAsTheStepStartsAndIsDoneWhenTheMindThinksAgain`,
  `CreatureFightStep.AFightWithNobodyGivesTheAgendaUp`, `CreatureKindActions.AFightIsOnlyForcedAndOfAnotherCreature`,
  `CreatureMindSystemTest.AFightAScriptForcesAsksTheOtherFirstThenStartsTheDuel`,
  `CreatureMindSystemTest.AForcedFightThatCannotStartGivesTheRestUp`.
- A forced fight nobody directs ends as the original's, with a knock-out: Land 4's quest run (run ev292_qrp3_q7,
  2026-10-29, `refs/story/evidence/qrp3_q7.log` line 2249199) has Sleg's fight, started at turn 6092, end at turn
  9132 with the player's creature at fight health 0 and Sleg at 0.934, and the script go on to its losing branch.
- The verification runs stay identical: none reaches a forced fight (Land 1's Guide is made and fought only in its
  creature lessons, far past the runs' end), and the planner never picks it.
- **The asked creature's partner in a save** (2026-12-03, bw1-decomp `CreatureSubActions.cpp` 1640 and 3001,
  `CreatureMentalSaveAndLoad.cpp` 154 and 222): the request's answer sets each creature's sub-action agenda `Partner`
  (+0xC40) to the other, and the agenda is saved whole while the creature is script controlled, fighting or keeping
  dancers. An asked creature a script holds therefore keeps its own plan with the asker as its partner, and the
  asker's ordered MOVE_TO_ARENA reads the arena through it (`SubStateInitiateMoveToArena`: no arena of its own, so
  `Partner->arena`). openblack wrote that plan with no partner, and the original crashed loading such a save
  (`refs/story/natural_saves/land1_guide_fight_asked`: a read of 0x10A0, the arena's place in a creature, from a null
  partner, at the asker's order). openblack now writes the asker there
  (`CreatureWrite.ACreatureOnlyAskedToFightKeepsTheAskerAsItsPartner`, read back the same). That first fix covered only a fight already under way (both creatures fighting, the other only asked): the library save's fight is one a script forces, kept at its request before the fight starts, so neither creature is fighting yet, and a save of the same moment by the fixed build still wrote no partner (the player's creature's plan `creature, other = (14, 0)`) and the original crashed on it the same way, at 33.5 s (run ask843, 2026-12-03). openblack's counterpart of the original's two Partner writes is `CreatureMindSystem::RequestPartner`, which on a yes gives each creature a `CreaturePartner` naming the other, at the same moment; a kept plan with no other partner now names that one (`CreatureWrite.ACreatureWhoseRequestWasAnsweredKeepsItsPartnerInItsPlan`). Shown in the original 2026-12-03: the same guide fight lesson, quick saved at the asked moment by the build with this fix, writes the player's creature's plan with the guide as its partner (`creature, other = (14, 15)`), and the original loads it and plays on with no fault for 34 s after the load, to the run's end, the fight's health bars of both creatures up (runs ask846 and ask846long); the save before the fix crashed 1.3 s after the load.

### The panel

`CreatureFightSystem::GetPanel` gives the panel of the fight the player's camera watches
(`camera::FightWatch::IsWatchingFight`, lingering too, and `GetWatchedFighter`), while the fight's arena is there
(`ArenaOf`): its maker first, then its opponent. `Game::UpdateHandInterface` hands it to the interface each frame
(none in the temple), which draws it with `creature_fight_hud`'s layout. Checked 2026-11-15 against v1.42's `DrawCreatureFightStats`
0x516CB0: the unit is the screen's height / 70 in whole pixels, the shade 33 × 9 units, each row's stamina bar drawn
first from 1.5 to 3 units down and the health bar over it from the row's top to 2 units down, both from 1 to 26 units
across, the name at 27 units, 30 wide and 3 high, the second row at (int)(top + 3.5 units); the stamina colour is the
blend of 0xFF2080FF to 0xFF8080FF by (int)(stamina × 255), the health colour red to yellow by (int)(health × 512)
below a half and yellow to green by (int)((health − 0.5) × −512) above, each value first held within 0 and 1. This is
`creature_fight_hud::Compute`, `HealthColour` and `StaminaColour`.

Read again 2026-11-21 (0x516D42..0x516DA3, 0x516EC6..0x516EEE, 0x51703F..0x51704D): the shade's corners (0, 0) and
(33·u, 9·u) go through `SetupThing::unadjust` and u through `unadjustsize` (the int one), so the panel is laid out in
the dialogs' space as the creature's status panel is ([its layout](#the-creatures-status-panel-drawn-after-it)): the
rows start at the shade's corner plus u, and the stamina bar's ends and the next row are ftol((float)y + u × 1.5f),
ftol((float)y + u × 3.0f) and ftol(y + u × 3.5) there, with y the space's point. At 800 × 600 and above the space's
corner is (−(W − 800)/2, −(H − 600)/2), so y is negative on a taller screen and the half units are cut towards zero:
at 1440 × 1080 (u = 15) the second row is 68 pixels down and the first stamina bar 38, where cutting in the screen's
pixels gives 67 and 37; an even u (1280 × 720) cuts nothing. Below 800 × 600 the space shrinks and every corner comes
back through `adjust` (at 800 × 480 the shade starts a pixel in from the left), the names' size and widest divided by
the space's scale. openblack since 2026-11-21: `creature_fight_hud::Compute` in the dialogs' space,
`Layout::ToScreen` (`creature_panel::DialogsToScreen`) at each corner in `GameInterface::DrawFightPanel` and
`DrawStatBar`; tests `CreatureFightHud.TheRowsHalfUnitsAreCutTowardsZeroInTheDialogsSpace` and
`BelowTheDialogsSizeThePanelShrinksWithItsSpace`, their small-screen points checked through the oracle. The name is cut
to fit as `DrawTextA` 0x4119B0 cuts it: a letter off its end at a time while its width, cut to a whole pixel, is more
than the room (`creature_fight_hud::FitName` since 2026-11-21, test `CreatureFightHud.ALongNameIsCutToFit`).

### Asking first and calling a fight off

- **Asking first** (his #396). `CreatureFightSystem::StartFight`, after the busy and too-weak answers, asks the other
  creature with `creature_fight::AgreesToFight`: from half to twice the asker's height (`DrawnHeightOf`, the drawn
  size × the height at size one), not while it lies knocked out, and only when both or neither are under a script's
  control (`script_held::IsControlledByScript`). Otherwise it answers `StartResult::Refused` and nothing starts. Every
  starter goes through it: the leash tie to a creature, an angry creature, a script, the debug tools. The player is not
  told why, as in the original (vanilla bug). `creature_friendship::AnswerOf` (the port of his #616, the same request rule for the
  mind's joint actions) covers the same fight answer; whichever lands second keeps one copy.
- **Calling a fight off** (his #396). `CreatureFightSystem::CallOff`: duelling, both sides end their fight with no
  winner (`EndFightFor(self, std::nullopt)`: the life loss and the camera's linger as any end, no `FoughtFight`), go to
  `Respond` with nothing to play, clear their queues and wind down (`Fighter::stopping`,
  `creature_fight::StopTransition`): the stance finishes, a block or the cast pose ends at once, a start, a block's
  start and a cast's start play out first, and a cast started is never cast; a blow, a step or a block's reel plays
  out and comes back to the stance or the block, which ends at once the turn after, as the original (no stop test in
  its blow and reel states). No blow lands
  once the duel is over. Still setting up, each side simply leaves. The trigger is `LeashSystem::PullAwayFromAction`
  (a leash tie that takes the creature elsewhere), the game's unsuccessful end of the action.
- The creature window's fight panel has a "Call off" button beside "Abort fight"; the testbed has `combat.big_vs_small`
  and `combat.too_small`.

### The fight states and their own end tests

- In the original the body's state switch (`LH3DCreature::StateSwitch` 0x4851A0) runs before its state action
  (`StateAction` 0x486A00) in each update: a state that ends there sets the next one, whose action then moves its
  animation on in the same update. The start (`START_FIGHT`) tests and moves on by the clip span
  (`AnimTimeInc`, (1.6 - 0.425 × size) of the turn, doubled when hurried); the finish (`FINISH_FIGHT`) tests by that
  span but moves on at the fight speed (`GetFightMul() × IntTimeInc`, vanilla bug: it ends a little before its last
  frame); the start and end of a block and of a cast test and move on at the fight speed, in whole milliseconds,
  through `AdvanceCyclic` 0x617A10 (round once at most); the cast pose (`FIGHT_CAST`) adds the turn's milliseconds and
  ends past 2. A stop (+0x5238) is tested there too: the stance, the block and the cast pose end at once; the blow
  (`FIGHT`) and the block's reel (`BLOCK_RECOIL`) have no stop test and go back to the stance or the block.
- openblack (raffclar's 724c640a8, refitted): `CreatureFightSystem::StepFighters` tests those states first
  (`creature_fight::EndsByOwnTest`, `EndTestMs`, `OwnTestEnds`, the cast's `HoldFightCast`), enters the next state and
  moves it on in the same turn (`StateAdvanceMs`, `creature_layers::AdvanceLooping`); tests
  `CreatureFight.TheStatesThatTestTheirOwnEndBeforeTheyMoveOn`, `TheStartPlaysByTheSpanOfTheTurnAndTheFinishTestsItsEndByIt`,
  `AnAnimationEndsByItsOwnTestInWholeMilliseconds`, `CreatureFightTurnsTest.TheStartAndTheFinishEndByTheSpanAndWhatFollowsMovesOnInTheSameTurn`,
  `TheEndOfACastMovesOnInTheTurnThatThePoseEnds`, `CalledOffItFinishesFromItsStanceAtOnceAndABlowComesBackToTheStanceFirst`.
  A forced finish doubles only the span (`TestSpanMs` times `k_HurriedPace`), as the original's `AnimTimeInc`
  (`UpdateTime` 0x481DF0); the advances at the fight speed (`TurnAdvanceMs`, `AdvanceClock`) keep the turn's
  milliseconds, as `GetFightMul() × IntTimeInc` (2026-11-15; test
  `CreatureFightTurnsTest.AHurriedFighterHasTheSpanOfItsTurnDoubledAndKeepsTheFightSpeed`).
- A queued move is taken as the end of a block or of a cast ends (2026-11-21): the original's state switch, as
  `FINISH_BLOCK` and `FINISH_FIGHT_CAST` end into `FIGHT_MAIN`, calls `CheckFightQueue` unless the computer fights
  (`AutoFightStatus != FIGHT_CONTROL_AI_FULL_ON`; bw1-decomp `Creature3D.cpp`, `LH3DCreature::StateSwitch`), so the
  move it takes is the state its `StateAction` moves on in that same update. openblack looks at the queue there too
  (`creature_fight::ChecksQueueAsItEnds`, `CreatureFightSystem::StepFighters` through `CheckQueue`) and the move plays
  on in the same turn; it had entered the move only in the duel's step after the fighters', so the move moved on only
  from the next turn. The lean and the help record are taught at that look too, as the original's, and again at the
  stance's own look while the move stays queued (a blow not let go). raffclar's tree was checked: his
  `CreatureFightBlows.cpp` looks at the queue at the same two ends, refitted. Test
  `CreatureFightTurnsTest.AMoveQueuedForTheEndOfABlockOrACastPlaysOnInTheTurnItEnds`,
  `CreatureFight.TheQueueIsLookedAtAsABlockOrACastEndsIntoTheStance`.
- The blow, the step, the reel, the block's reel, the stance and the block on the original's clock (2026-11-21):
  `StateSwitch` ends `FIGHT` (a blow, a step or a reel) and `BLOCK_RECOIL` once `CycleTime[0] + (long)(GetFightMul()
  × IntTimeInc) >= Duration`, before they move on and with no stop test, into `FIGHT_MAIN` (looking at the queue,
  as above, unless the computer fights) or `BLOCK`; `StateAction` then moves the new state on in the same update
  (`DoFightMainAction`, the block's own case), and every one of these states moves on through `AdvanceCyclic` in
  whole milliseconds (`DoFightActionAction`, the stance, the block, the block's reel). openblack does the same
  (`creature_fight::EndsAsItsTurnBegins`, `MovesOnInWholeMs`, `ChecksQueueAsItEnds` in
  `CreatureFightSystem::StepFighters`; `StopTransition` gives a move and a block's reel no stop of their own). It had
  moved these four on by a fractional advance (`AdvanceClock`), tested a move's end after it moved on, entered the
  stance or the block only then and moved it on from the next turn, and taken a move queued behind a blow only in the
  duel's step after the fighters'. A 1000 ms blow at 66 ms a turn plays 15 turns, to 990, and ends as the 16th
  begins, its stance moving on to 66 in that turn. A move or a reel with no animation (no fighter in a game) still
  ends after its turn. raffclar's tree was checked: his fight step keeps the fractional advance and tests a move's end
  after it, so nothing was taken. Tests `CreatureFight.AMoveAndABlocksReelEndAsTheirTurnBeginsAndTheDuelMovesOnInWholeMilliseconds`,
  `AFightCalledOffWindsDownAndFinishes`, `TheQueueIsLookedAtAsAMoveABlockOrACastEndsIntoTheStance`,
  `CreatureFightTurnsTest.ABlowAndABlocksReelEndAsTheirTurnBeginsAndWhatFollowsMovesOnInThatTurn`,
  `AMoveQueuedBehindABlowPlaysOnInTheTurnTheBlowEnds`.
- A move's and a block's reel's carry each turn as the original's (2026-11-21): `DoFightActionAction` moves the
  creature, before its clock moves on, by the clip's root travel (`CAnim::Movement`) times `GetFightMul() ×
  IntTimeInc × Size2 / (long)Duration`, worked left to right at the FPU's 24-bit precision (the pace times the
  turn's milliseconds kept as a float, not cut to whole milliseconds as the clock's advance is; `Size2` the scale the
  creature is drawn at, `DrawnScaleOf`), turned by `LHMatrix::SetRotationY(Heading)` (its sine and cosine
  stored as floats) through `TransformPoint`, with no range test; the block's reel (`StateAction`'s `BLOCK_RECOIL`)
  by `Size2 × AnimTimeInc / (long)Duration`, the clip span and not the fight's pace, only to a point strictly within
  0.8 of the arena's radius (bw1-decomp `Creature3D.cpp`). So each turn of a move carries the same, and a move that
  ends as its turn begins carries nothing in that turn. openblack does the same (`creature_fight::TurnCarry`, its
  turn in `CreatureFightSystem::StepFighters`, the range kept by `ActionMoveTo`); it had carried the share of the
  clip played since the turn before (`CreatureFighting::movedShare`, removed), at the fight's pace for the block's
  reel too, unrounded, so a whole move carried exactly its clip's travel. raffclar's tree was checked: his
  `TurnRootMove` (the same order, his heading the original's sign) is refitted, with the block's reel by the clip
  span, where his takes the fight's pace. Test
  `CreatureFight.AMoveCarriesTheSameShareOfItsTravelEachTurnAndABlocksReelByTheClipSpan`, its bits worked out step
  by step at float precision from that C (no oracle run: the sum has no constants of its own).
- The power-up's loop on its own length (2026-11-21): while the release flag holds, `DoFightMainAction` moves the
  stance's clock round `C_FIGHT_EXTRA_SPARE0` (the power-up, animation 108) through `AdvanceCyclic` at the fight's
  pace, its time first set back to 0 when strictly past the power-up's end (a time the stance's own loop left), and
  round the stance (`C_FIGHT_STANCE`) when the body has no power-up or the flag is off; the two share the one clock.
  openblack does the same (`creature_fight::StanceLoopFrom`, `ClockDurationOf` in `CreatureFightSystem`, also the
  length the drawn body is clamped to); it had gone round the stance's length while it showed the power-up. raffclar's
  tree was checked: his stance keeps the stance's length, so nothing was taken. Tests
  `CreatureFight.ThePowerUpGoesRoundFromItsStartWhenTheStanceLeftItsTimePastItsEnd`,
  `CreatureFightTurnsTest.WhileABlowWaitsTheStanceGoesRoundThePowerUpsLength`.

### Miracles, blocking and fainting

- `IsBlocking`, `Recoil` and `ForceFaint` are on the fight interface. Blocking is `creature_fight::IsBlocking`, asked
  through `CreatureFightSystem::IsBlocking`; the reel is `CreatureFightSystem::Recoil` (animation 184, `k_RecoilMid`,
  as `ApplyEffect` passes).
- `ForceFaint` is `Creature::Faint` from outside a fight's loss: fainted already, nothing; a fight it is in is left
  with no winner (`Leave`: no life loss, no linger; the opponent ends only at its next `ProcessDuels`), then it faints
  as the knocked-out do. Every faint now brings the spells on it to their end (`creature_spells::TryFinishAll`,
  fn_004F4B60). `ForceFaint` is called by an effect that destroys a creature that can die (`src/ECS/Effects/EffectValues.cpp`,
  `DestroyedByEffect` 0x476F7A) and by the tornado's pick-up for a creature it reaches
  (`TornadoSystem::CatchCreature`, fn_00477060). On Land 1 and Land 2 no creature has a spell on it, so a faint there
  is as before.
- **A miracle's effect on a fighter** (`CreatureApplyEffect` in `src/ECS/Effects/EffectValues.cpp`): with an opponent
  (`HasOpponent`: the duel, its end not paid) and unless a thing struck it in the physics (`EffectValues::blow`, set
  from the source's `blow` by the miracles' `ApplyEffect`, as [0xC6414D]; the fight's blows take no effect in
  openblack, so [0xC6414C] has nothing to guard): blocking (`IsBlocking`), the numbers × 0.1
  (`creature_fight::k_BlockedMiracleShare`), the harm kept as read before; `Recoil`; the heal mends the marks
  (`creature_marks::k_HealEffectCounts`); `TakeMiracle(heal, harm)` (`creature_fight::TakeMiracle`: the heal on, kept
  to 0..1, the harm off, at none or less `KnockOut`, which gives its opponent the win as a blow's knock-out does: the
  winner is made to show off or, evil below −0.5, to poo, as an order, counts a win, both fights end, the loser faints). Then the heal mends the
  marks again, and the fight is asked again: knocked out, the object's effect follows (its life), as the original's
  second `IsFighting`. Tests `CreatureSpellHooksTest.InAFightAMiracleReelsTheFighterAndGoesToItsFightHealth`,
  `CreatureFightTurnsTest.AMiracleThatTakesTheLastFightHealthLosesTheFight`,
  `CreatureFight.AMiraclesHealThenItsHarmGoToTheFightHealth`. The fight's spells (`CastFightSpell`, from the player's
  gesture's packet 0x5A or the scripts' SET_CREATURE_QUEUE_FIGHT_SPELL) reach it through the miracle's own effect. The
  computer never casts in a fight by itself: the fight's spell (`LH3DCreature` +0x4B28) is written only by
  `CheckFightQueue` 0x4896EC from a queue entry with 0x4000, and `AddToFightQueue` 0x489A20 is called only by the
  scripts' natives (fn_0047D320 / 340 / 360), the ground press (`FightClickGround`) and packets 0x22, 0x23 and 0x5A;
  `DoFightMainAction` 0x489180 chooses blows, blocks and steps only. Not ported: the
  600-turn opinion of a creature applier for a miracle a creature casts.
- **A landed blow's opinion** ✅ (2026-11-04): `DoFightActionAction` 0x48A5E0, after `ReduceFightHealth`, calls
  `ReceivedFightImpact3d(impact, 1.0, attacker)` 0x48B6E0 → `Creature::ReceivedFightImpact` 0x479040 (strength × 0.5):
  creature +0x10A8 = the turn, then with [0xC6414C] set `ApplySingleEffect(Hit, strength × 0.05 = 0.025, attacker)`
  (0x8AC3F4 = 0.05) → `Object::ApplySingleEffect` 0x637FF0 → `Creature::ApplyEffect` 0x478C80. In a fight, with the
  byte set, only its creature-applier step acts: when the victim's mind `GameTurnNicenessLastUpdated` (+0x18C3C) is 0
  or more than 600 turns old, it is set to the turn and `UpdateHowNiceIsCreature(attacker, Σ)` 0x4C4D50 runs, Σ over
  the burn, crush, hit and heal numbers above 0 of each × `GAlignmentInfo` row's creature column (from
  `Infos`+0x18, rows 0x48 apart: each row's floats follow a 0x10 header); then it returns 1.0, so no life is lost.
  openblack: `CreatureFightSystem` after `HealthAfterBlow`, `creature_fight::BlowNicenessChange(alignment row Hit,
  column Creature)` = 0.025 × the weight, through `CreatureMindSystemInterface::ChangeHowNice` at once, on the stamp
  the leash's tied-creature steps keep (`CreatureLeashAttitude`, the same mind field). raffclar's 1f5eb39e1 gave a
  hit of 0.05. The +0x10A8 turn is not read here. Test
  `CreatureFight.ALandedBlowChangesHowNiceTheVictimFindsItsAttackerByTheHitsWeight`.
  `IsCameraOnFight` answers from the player's camera (`FightWatch::IsWatchingFight`, the original's `HasFight`); its
  reader is the camera's port.
- **Life lost or gained by anything else in a fight** ✅ (`Creature::ReduceLife` 0x47DD00, `Creature::IncreaseLife`
  0x47DE20, [the original](../magic/spell-core.md)): `ecs::life::ReduceLife` and `IncreaseLife` hand every change of
  a creature's life to the fight first (`CreatureFightSystem::LoseFightHealth`, `GainFightHealth`), which acts only
  while it has an opponent (the duel, its end not paid): a loss comes off the fight health and stops at none
  (`creature_fight::HealthAfterLifeLost`, the original's `< 0` test at 0x47DD33), and at none or less `KnockOut`, the
  same win for its opponent as a miracle's; a gain goes on it, at most 1 (`HealthAfterLifeGained`, 0x47DE48), with no
  lower limit. Then the life changes as before. Fire is what reaches it in a fight (`ReduceLifeDueToBurning`), as a
  miracle's own fight side never changes the life. Tests `CreatureFight.LifeLostOrGainedInADuelMovesTheFightHealth`,
  `CreatureFightTurnsTest.LifeLostOrGainedInADuelMovesTheFightHealth`,
  `CreatureSpellHooksTest.ACreaturesLifeChangesGoToItsFightHealth`. raffclar's `LoseFightHealth` (his PR #563)
  refitted, with the gain added.
- A script's force on a knocked-out creature leaves its fall playing (2026-12-13, a Land 4 run): Land 4's ogre script, its creature losing, sets its
  life to 0 and forces row 9 on it (land4ogre.txt 121715-121723) in the turn it faints. The original's knock-out is the
  death move state, which turns dead only when its clip ends, and the forced faint waits for that (`IsActuallyDead`).
  openblack's script hold and forced plan ended the body's action, so the fall was cut to its getting up 148 ms in,
  the body stood 27 turns later, and the knock-out, waiting to see it lie, never went on. Now a knocked-out creature's
  body plays on through a script's hold, its release and a forced plan (test
  `CreatureMindSystemTest.AScriptsForcedActionLeavesAKnockedOutCreaturesFallPlaying`).
- Every faint lies as the Die action it is (2026-11-10): `Creature::Faint` 0x476FA0 forces row 9 on the creature, so
  each knock-out lies `WAIT` ftol((drawn size × 4 + 8) × turns a second) turns from the turn after it is first seen
  lying ([Die](plans-and-needs.md#the-agendas-of-the-lesson-actions)); openblack's `Faint` lays `CreatureKnockedOut::lieTurns` for
  every faint (test `CreatureFightCarriedHomeTest.AFaintLiesTheTurnsOfItsDrawnSizeFromWhenItIsSeenLying`). Before, a
  faint not forced by a script lay `FaintSeconds` of the body's size counted from the faint. A knock-out with no
  turns laid (none in play: every faint and every load lays them) lies `FaintSeconds` of its drawn size since
  2026-11-20, as `Faint` 0x476FA0's `WAIT` reads the drawn size (+0x90), where it read `Creature::size` (test
  `CreatureFightCarriedHomeTest.AKnockOutWithNoTurnsLaidLiesTheSecondsOfItsDrawnSize`).
  Its `FAINT` makes a REACT_TO_DEATH reaction with no player for every faint as well (test
  `CreatureFightCarriedHomeTest.AFaintIsReactedToAsADeath`); before, only a Die action a script forced made one.
- Every faint is the mind's plan to obey the player by dying (2026-11-15): `Creature::Faint` 0x476FA0 builds
  `CreaturePlan(desire 0x18 TO_OBEY_PLAYER, action 9, activity none, the belief about itself, nothing used, 1.0)`
  (every priority of the plan 1.0, `CreaturePlan::Force`; 0x476FFA pushes 0x3F800000) and forces it with
  `ForceActivityAndForceAction(plan, 1, 1)` (forced by its player, what it did stopped as a failure), then sets the
  Commanded flag. openblack's `CreatureFightSystem::Faint` forces `Die` on the creature itself through
  `ForceActivity` with the same desire, priority and flags, after the leash is let go and before the fall is laid; its
  agenda is the Die action's one step that waits for the body to be free, since the knock-out lays the Die action's
  steps; a Die action a script forces already is the plan and forces no second one (tests
  `CreatureFightCarriedHomeTest.AFaintForcesThePlanToObeyThePlayerByDyingOnItself`,
  `CreatureFightCarriedHomeTest.ForcedToDieItsFaintForcesNoSecondPlan`). Before, a faint left the plan it had.
- A faint is got up only once the creature lies, as the original's creature update resurrects only a creature
  lying (`IsActuallyDead` 0x472F0C in `Creature::ProcessState`, and the faint sub-action's next stage waits for it at
  0x502320): the fight's get-up (`ProcessKnockedOut`) waits for the fall to end, and so does the mind's faint step
  (`creature_mind::Think`). A script taking the creature (`PrepareForScript`, the original's `StopWhatIAmDoing` →
  `Resurrect` 0x475966) still cuts a fall to the get-up. The fall can outlast the waits: the faint clip (106) lasts
  1266 to 2364 ms for the creatures (3366 ms for `Bgreek`), and its step is the turn's ms × (1.6 − size × 0.425), so
  at 100 ms turns it outlasts the mind's 10 s from size 3.21 (2364 ms; 3.42 for 1476 ms, 3.46 for 1266 ms) and the
  fight's shortest wait, 8 + 4 × size + 3 s for a neutral creature, from size 3.53; above size 3.74 the step is 0 or
  less and the fall never ends (`k_MaxSize` is 4).
- `CreatureKnockedOut::Stage::WaitingForSpells` and `CreatureKnockedOut::rest`, two additions of the imported code,
  are not taken.
- The defence divisor takes `creature_pose::DrawnSize`, the size the creature is drawn at.

### The move queue and the lean

- The release flag ✅ (2026-11-03) is `creature_fight::MoveQueue`'s `AwaitsRelease`, as
  [the original's](#fights-the-move-queue-and-the-lean): `Push` sets it for a blow and clears it for any other move,
  and on a full queue clears it and adds nothing; `Release` charges only the move added last, while it holds;
  `TakeWaitingBlow` (a landed hit, `CreatureFightSystem`'s blow) takes off only that move, while it holds, and then
  the local player's creature's last mark; `Pop` leaves it. The stance's power-up shows while it holds
  (`ShownBody`). openblack had charged the first blow still waiting, taken every waiting blow off at a hit and shown
  the power-up while any blow waited. Tests `CreatureFight.QueueHoldsTwelveAndAClickReplacesIt`,
  `OnlyTheBlowAddedLastIsLetGo`, `GettingHitTakesAWaitingBlowAway`. raffclar's `MoveQueue` flag (his PR #144,
  83e1943cb) taken, but for the hit, which he still takes as every waiting blow, and `Pop`, which he lets clear it.
- The queue's move is taken (`CreatureFightSystem::CheckQueue`), and the computer chooses its move
  (`ProcessDuels`), whichever way the fighter faces, as [the original](#fights-the-move-queue-and-the-lean) has no
  facing test (2026-11-03). openblack had refused both in the stance while the fighter faced more than 0.35 radians
  (`k_FacingTolerance`, not the original's) away from its opponent; the test and the constant are removed, as raffclar's
  d31780a5c also removes them. Test `CreatureFightTurnsTest.AMoveIsTakenFromTheQueueWhicheverWayTheFighterFaces`.
- `creature_fight::LearnTendency` nudges the lean as [the original](#fights-the-move-queue-and-the-lean) does by the
  move's kind: a block or a step (`Move::Kind::Animation`) towards defence, a blow or the special move towards attack,
  and a miracle not at all (test `CreatureFight.AStepTeachesDefenceAndAMiracleTeachesNothing`). Since 2026-11-03 it
  nudges where the original does, in `CheckQueue` each time the creature looks at the front of its queue from its
  stance with its opponent in range (`CheckFightQueue` 0x489540, the help event's own test), whoever queued the move
  and a blow still waiting to be let go too: a step for every creature, the other moves but a miracle only for the
  local player's creature (`creature_fight::LearnsFromMove`, the original's `MyPlayer() == GetPlayer()`); the learnt
  lean is the fight record's (`CreatureFightRecord::tendency`, the mind's +0x17D04). The computer chooses by the lean
  the fight began with (`Fighter::tendency`, `LH3DCreature` +0x4AB0): only the creature that starts the fight sets it,
  from what it has learnt (`ConstructSubActionsForFight`, bw1-decomp `CreatureAction.cpp`; `TendencyAtStart`), and the
  one it asks keeps the one it chose by in the last fight it started, none before (`LH3DCreature::Init` 0x47FDB6,
  `CreatureFightRecord::choosingTendency`). openblack had nudged as the move was queued, and its computer had read the
  lean as it was nudged, both fighters' set as the fight began. Tests
  `CreatureFight.OnlyTheLocalPlayersCreatureLearnsFromAllButStepsAndMiracles`,
  `CreatureFightTurnsTest.TheLeanIsLearntAsAMoveIsLookedAtAndTheComputerKeepsTheOneItBeganWith`,
  `OnlyTheCreatureThatStartsAFightTakesItsLearntLeanToChooseBy`. raffclar's `LearnsFromMove` and choosing lean (his
  PR #579) refitted.
- The starter's lean is set against its alignment while its mind has [performed no
  fight](#fights-the-move-queue-and-the-lean) (2026-11-15; `TendencyAtStart` with
  `CreatureMindSystem::GetActionCount` of the fight action, as raffclar's 60dc887bd reads it). A fight counts as its
  response ends (`CreatureFightSystem`'s `Respond` stage, `CountFightPerformed`): for the creature that made the
  arena, when it set out to fight as its mind's plan to fight (the evil leash's fight too, which the leash forces as
  that plan; `CreatureFighting::leashFight` is gone since 2026-11-19), and is left with more life than its opponent (`creature_fight::FightPerformed`);
  the mind counts it unless a script controls the creature (`CreatureMindSystem::PerformedFight`), and the end of the
  fight plan's agenda no longer counts it (`creature_training::CountedAtItsAgendaEnd`). A knock-out's winner, which
  shows off or poos, counts none. openblack had set the lean against the alignment until the creature's fight record
  had any fight ended, the opponent's and a lost one too (`CreatureFightRecord::foughtBefore`, removed), and had
  counted a fight plan whenever its agenda ended, lost too, and a leash fight never. Tests
  `CreatureFight.AFightPlanCountsOnlyWonOnLife`, `CreatureTraining.EveryActionButTheFightCountsAtItsAgendasEnd`,
  `CreatureFightTurnsTest.AFightPlanCountsAsPerformedWhenItsResponseFindsItTheStronger`,
  `AFightPerformedKeepsTheLearntLeanAtTheNextStart`.
- The response after a fight that ended otherwise is happy only while the other's life is below its own, by the same
  test (`creature_fight::Response` through `FightPerformed`), as `SubStateInitiateRespondAfterFight` 0x5061B0 picks
  animation 0x37 only with the C0 flag of its `fcomp` of the other's life against its own, else 0x38 (2026-11-15).
  openblack had been happy at an equal life (`life >= otherLife`), as when a fight is called off before a blow lands.
  Test `CreatureFight.OutcomesAndStarting`.
- The help record counts the local player's creature's moves (2026-10-19, raffclar PR #525, unverified against
  v1.42): `creature_fight::HelpEventOf` gives a block, an attack (a blow, also while it waits to be let go, or the
  special move), a miracle or a step, and `CountsHelpEvent` counts it each time the creature looks at the front of its
  queue from its stance with its opponent in range; a move that ends a block counts nothing. The scripts read these
  counts; the record's file is read and written by `components/helpstats`, but no profile keeps it yet
  ([Advisors and help](../interface/advisors-and-help.md)).
- A fighter faces its opponent outright every turn of its fight action, as the original's `DoFightMainAction`
  0x489180 (bw1-decomp `Creature3D.cpp`, `DoFightMainAction`: `Heading = angle_correct(heading towards FightCreature)`). openblack
  had turned it at an invented 3 radians a second (`k_FaceTurnRate`), behaviour the original does not have; it was
  removed (`CreatureFightSystem::StepFighters`, `FaceHeading`). The heading is `heading_from_direction_vector`
  0x7FAA50 of the way to the opponent (`atan360(−z, x)`, 0 when x² + z² ≤ 1e-6), kept as a float and wrapped once by
  `angle_correct` 0x7FAAF0; openblack has both bit for bit since 2026-10-28 (`creature_locomotion::HeadingFromDirection`,
  minus the yaw `affine::GetYAngle` gives, and `affine::WrapAngle`), so a fighter right on top of its opponent faces
  heading 0. Before, it took `std::atan2` and an fmod wrap that rounds an angle already in range, and kept its heading
  when the way had no length. Oracle 2026-10-28: (3, 4) gives 0x401FE0BC, (−7, −24) 0xBE914D76, (0.0005, 0.0005) 0.
  Tests `CreatureLocomotion.AHeadingFromADirectionIsTheOriginals`,
  `CreatureFightTurnsTest.AFighterInItsStanceFacesItsOpponentOutright`. The original faces first, from the
  opponent's position as it is then (`FightCreature->GetPos()`), after the stance's clock and before
  `DoFightPullApart` 0x48B4B0 and the queue's moves; openblack faces in the same place of the fighter's turn since
  2026-10-28 (before, after the action's carry and the blow, which never run in the states that face, so the turn is
  the same). The pull-apart itself is not ported.
- Which states face (2026-11-14, refitted from raffclar's d31780a5c, read against bw1-decomp `LH3DCreature::StateAction`
  0x486A00 and `DoFightActionAction`): the start (after its turn on the spot, `START_FIGHT`), the stance
  (`DoFightMainAction`) and the block (`BLOCK`) face first each turn; a step or a reel (`FIGHT` with an animation outside
  the blows 125..136) faces after its carry, then `DoFightPullApart`, as the else of `DoFightActionAction`'s blow test;
  `START_BLOCK`, `FINISH_BLOCK`, `BLOCK_RECOIL`, the casts and the finish keep their heading. openblack had faced in the
  block's start and end, and not in steps and reels (`creature_fight::FacesOpponentEachTurn`; test
  `CreatureFight.AFighterFacesItsOpponentInItsStanceBlockAndMovesThatAreNotBlows`). The start's turn on the spot
  (`StartFighting` 0x484410 `InitialiseTurning` to the opponent's heading with `TurningCompleted` 0, then
  `START_FIGHT` runs `DoTheTurningBusiness` and returns until it is over, sets `CycleTime` 0 and plays the start that
  same turn) is ported (2026-11-14, refitted from raffclar's d31780a5c, PR 620): `CreatureFightSystem::BeginDuel` turns
  the fighter on the spot (`TurnToHeading`, the original's spins blended by the angle, a turn of none included, or the
  stand's length without spins) and `creature_fight::WaitsForStartTurn` holds the start's clock, its facing and its
  drawing until the turn ends (test `CreatureFight.TheStartWaitsForItsTurnOnTheSpotThenPlaysFromItsBeginning`). His
  removal of the rate turns and of the facing tolerance were ours already.

### The blows' force and the computer

- `creature_fight::DamageFactor` is [the original's](#fights-the-blows-force-and-the-computer) (2026-10-28, raffclar's
  #994 refitted): the shown strengths, each plus 3 (`k_StrengthShift`), divided first, then times the drawn sizes'
  ratio, then times the speed, kept in 0.04..2 and doubled for the first special move. The shown strength is the
  body's weak-strong target (`creature_pose::TargetMorph(...).weakStrong`, `creature_morph::FromAttributes`), which
  the drawn shape also takes. `Fighter::special`, which doubles the force and the reach, holds only for animation 130.
  Tests: `CreatureFight.DamageFollowsTheFormula`, `CreatureFight.StatesFollowOneAnother`,
  `CreatureMorph.TheShownStrengthIsTheOriginalsToTheBit` (the oracle's numbers),
  `CreatureFightTurnsTest.InItsPenABlowIsChosenByTheSizesTheFightersAreDrawnAt`, `CreatureFightTurnsTest.ABlowLandsOnlyOnBonesItsLinesMeet`.
- The computer's wait is the original's (2026-10-28, raffclar's #994 refitted): `creature_fight::CountComputerWait`
  takes the turn's milliseconds off `Fighter::computerWaitMs` of a player's fighter in its stance, an action, its block
  and a reel in its block, and gives the fighter to the computer only in the stance or the block, below 0.
  `TakeOrder` makes the wait 15 s again whenever, in range, in the stance or the block, a move is queued, also a blow
  still waiting for its charge. The duel turn reads the queue only for a fighter the computer does not fight for.
  The milliseconds are those the creature lives through in the turn (+0x48B4, `IntTimeInc`): the turn's, at its
  playback scale, so fewer while frozen (`creature_turn_pose::LivedMs`, since 2026-11-21; before, always the game
  turn's; [the turn's clocks](pose-and-animation.md#the-turns-clocks)).
  Tests: `CreatureFight.TheComputerTakesOverOnlyInTheStanceOrTheBlock`,
  `CreatureFight.AQueuedMoveInRangeMakesTheComputerWaitAgain`,
  `CreatureFightTurnsTest.TheComputersWaitCountsTheMillisecondsTheCreatureLivesThrough`.
- The computer's choices draw as the original's (2026-10-28, raffclar's #994 refitted): `creature_fight::OpponentOf`
  gives an opponent that starts a cast or casts as `Opponent::OtherAction`, attacked at once (it was a blow's), and
  `ChooseMove` draws the most aggressive tier's lot to strike back only against a blow, a step in or a block, where it
  drew it before every choice. Tests: `CreatureFight.ComputerChoosesByWhatTheOpponentDoes`,
  `CreatureFight.OpponentStatesAsTheComputerSeesThem`.

### The script natives

The natives of [Fights: the script natives](#fights-the-script-natives) are in `src/CHLApi.cpp`, through
`CreatureFightSystemInterface` (`Locator::creatureFightSystem`):

- IS_FIGHTING asks `IsDuelling`: the `CreatureFighting` stage `Duel`, from `BeginDuel` (the original's
  `StartFighting`) until `EndFightFor` moves it on. Through the set-up (the face-off, the taunt, the point, the walk
  to its place, the wait and the turn to face) it is in a fight (`IsFighting`) but not fighting for the scripts.
- SET_CREATURE_AUTO_FIGHTING sets `Fighter::control`: on `Control::Computer`, off `Control::None` (the original's 0:
  the computer never takes over, and a move queued for it leaves it so). Only a creature in a fight is changed, as a
  fight's start sets the control anyway. A move queued for a creature the computer fought for gives it to the player
  with the 15 s wait (`PlayerMove`), as `AddToFightQueue` turns 2 into 1.
- SET_CREATURE_QUEUE_FIGHT_MOVE / _SPELL / _STEP decode the number with `creature_fight::ScriptMove` and queue it at
  the back through `QueueScriptMove` (`creature_fight::ScriptQueueMove`): only a step teaches another god's creature,
  as the original's lean rule. A number the original would try as a blow at no band (5 and up) is not queued.
- GET_CREATURE_FIGHT_ACTION gives `creature_fight::FightActionOf` (the table 0x47D410) of `Fighter::actionAnimation`,
  which `Enter` keeps by `ActionAnimationOn` as the original keeps +0x49A0: none in the stance or out of the fight; an
  action's, a reel in a block's, a faint's or getting up's own animation; the block's 143 as a block starts and the
  cast's 111 as a cast starts; else what it was. Out of a fight, a creature knocked out answers 9 until it gets up and
  any other 10. Tests: `CreatureFight.TheFightActionIsTheGamesNumberForItsAnimation`, `WhatAFighterCountsAsDoing`,
  `CreatureFightTurnsTest.WhatAScriptIsToldACreatureDoes`.
- CREATURE_FIGHT_QUEUE_HITS counts the blows at a band in the queue (`creature_fight::QueuedBlows`), as a float.
- IS_AUTO_FIGHTING stays a stub: the original answers from the field the last fight left, which openblack does not
  keep once a fight is over.
- SET_FIGHT_EXIT sets `player_camera::State::fightExit` (`src/Camera/PlayerCameraScript.h`, kept in
  `Locator::scriptState` for the game's life, as the original's static); the player camera's drag away and zoom out
  past the furthest end the watch only while it is on, the re-grip and the clamp at 40 either way. Tests
  `WorldCameraFight.ZoomingOutPast40KeepsTheWatchWhileTheScriptsKeepThePlayerInTheFight`,
  `DraggingAwayKeepsTheWatchWhileTheScriptsKeepThePlayerInTheFight`.
- A script's fight (CREATURE_DO_ACTION 21, as the guide's lesson starts its fight) is the forced `Fight` agenda of
  [A fight a script forces](#a-fight-a-script-forces), so the natives answer for it as for any fight once its duel
  begins.
- Unchanged by these natives, the verification runs stay identical: no verification run reaches a fight, and the
  only caller of `SetAutoFighting` with off is the debug window's switch.

### The battles fought and won

- The fight record's battles fought (`CreatureFightRecord::fights`) go up by one for each fighter as its duel starts
  (`CreatureFightSystem::BeginDuel`), as [the original's](#fights-the-battles-fought-and-won) (2026-11-19; from
  2026-11-03 they stayed 0, and before that one was added for each fighter at every fight's start). `StartFight`
  makes the record but adds nothing to it. The winner's battles won still go up as the loser faints. Tests
  `CreatureFightTurnsTest.StartingAFightAddsNothingToTheBattlesFought`,
  `CreatureFightTurnsTest.EachFightersDuelStartMakesItsFightReactionAndCountsABattleFought`. A creature's mind file gives
  the record its battles fought and won as the creature's mind loads, and its saved mind writes them back
  (`SetCounts` and `CountsOf` in `CreatureMindLearning.cpp`, `creature_mind_model::CountsFromFile`; test
  `CreatureMindFile.TheCountsOfALifeAreTheFilesAndAreWrittenBack`).
- The winner's plan, as [the original's](#fights-the-battles-fought-and-won) (2026-11-14, refitted from raffclar's
  7ff1f1079): `CreatureFightSystem::Win` forces on the winner the ObeyPlayer plan to show off at the loser, or to poo
  on it (`fight::WinnerPoos`), with the priority 1 (`fight::k_WinPlanPriority`, in the planner's own units, so a plan
  of its own more than twice that can take over); knocked out by anything but a blow (`KnockOut`: a miracle, a loss of
  life), the plan is an order (`CreatureMindState::commanded`, `fight::WinPlanCommanded`). The winner's `Celebrate`
  stage only plays its finish and leaves the fight, and its mind then carries the plan out (the show-off's agenda goes
  near the loser, faces it and poses; the poo's goes to it and poos). Before, the fight played the show-off pose on the
  spot or walked the winner to the loser for a poo itself. Tests
  `CreatureFightTurnsTest.AKnockOutForcesTheWinnersPlanForTheLoser`, `CreatureFight.OutcomesAndStarting`. Still to
  match: the original forces the plan before the loser faints and its forced stop ends the winner's fight there and
  then; openblack forces it as the win ends, after the finish is set.

### Test hooks

- The debug window's camera switch turns the watching of fights off.
- The debug spawner's fight panel shows who fights for each fighter (player, computer or nobody) and its script
  action, and its "Fights by itself" switch turned off leaves nobody fighting for it, as SET_CREATURE_AUTO_FIGHTING
  off does.
- The testbed's `miracles.hand_grips_casting_creature` and `hand.status_panel` show the held creature's status panel
  (the latter strokes, slaps and lets go through `CreatureHandSystemInterface::Stroke`, `Slap` and
  `IsHeldByCommand`).

### Matched, moved from Pending

- **The user's report of a "force field" between fighters** (play 2026-11-06, item 15): fixed 2026-11-13. Each blow
  is measured as the original's `LH3DCreature::ValidateFightPositions` does: the bone the creature file gives it
  (`AttackBones`, read with `AttackHitTimes` and, from version 13, `AttackCutTypes` in `LoadBinary`, after the dance
  speeds) where that bone is at the file's moment, the root carried along to it (`z += hitTime × Movement.z /
  Duration`). openblack had taken the furthest reach of the right hand or foot over the whole animation, so it
  chose blows from 18 to 21 away and missed (`combat.ai_duel`). The rest of `AttemptAttack` (the 11 rays across
  ±0.15 of the opponent's standing height, the depth inside the body below half the attacker's standing height, up
  to ten steps either way) is `creature_fight::ChooseAttack`'s; its bands go by the opponent's drawn height where the
  original's go by its head height (`GetHeadHeight`), not checked yet.
  Whether a blow lands is `DoFightActionAction`'s test since 2026-11-13, refitted from raffclar's `TestBlow`: each
  turn, 30 moments through a span of `turn × (1.6 − 0.425 size)` ms (twice as long hurried), those within 0.6 of the
  span of the hit time; five lines from the `Anus` bone to points round the blow's bone (along its swing, either
  side, above and below, `size × 0.2 × 15` away, ×2 for the special) meet the opponent's `CollideBox` ellipsoids (one
  per bone, about the vertices it moves in the base mesh) between their ends; the last such line gives the point. No
  blow lands on a victim reeling (179..193), in `BLOCK_RECOIL` or fainting. openblack had tested a point at the
  blow's measured reach against the body's capsules, once, at the hit time, and tested a landed blow no more (the
  original keeps no such mark). At each test the original adds a still puff at the striking bone
  (`AddLiquidParticle(bone, 0, 0x30FFFFFF, 2 × size, 4)`, ×2 for the special), openblack's dust (`AddPuff`). How high
  a landed blow lands and its recoil's side stay the file's measured blow (`AttackPositions`, `AttackVelocities`), not
  where the line met the body. (done: the blow's test and choice, ef2f7b9e7b for the head height)
- **The reel a landed blow plays** (2026-11-14; `DoFightActionAction` 0x48B0CC..0x48B1F5, bw1-decomp
  Creature3D.cpp:5196, 5250-5315): the blow's "damage" is `AttackPositions[i].y × Size2 / FightCreature->GetHeadHeight()`
  (the striking bone's height in the attacker's unplaced body at the hit time, over the victim's head height above the
  land), unclamped, against the floats 0.66 and 0.33 (0x8CF128, 0x8CA268): above 0.66 `C_RECOIL_HI` (179) with
  `HeavyHitLoss` 0.05 and impact 0, below 0.33 `C_RECOIL_LO` (189) with `LightHitLoss` 0.03 and impact 2, else
  `C_RECOIL_MI` (184) with `MediumHitLoss` 0.03 and impact 1; the loss × the blow's strength, × `BlockedHitLossScale` 0.1
  blocking. The side comes from `AttackVelocities[i]`, filled by `ValidateFightPositions` 0x4EE6D0 as (the bone at the
  hit time − the bone 50 ms before) × 20, unmirrored, in the body's own space: if `sqrt(x² + y²) > −z`, x ≥ |y| → +2
  (`_L`), else −x ≥ |y| → +1 (`_R`), else y ≥ |x| → +4 (`_B`), else +3 (`_T`) (enum order HI, HI_R, HI_L, HI_T, HI_B,
  CreatureSpec.h), each only if the victim's species has it (`FightCreature->GetAnim(recoil + k, 0)`, ecx = +0x528C),
  else the plain one. The impact type only goes to `ReceivedFightImpact`'s hit effect, which ignores it. openblack had
  taken the band from the measured point's height over the victim's feet, clamped, over its drawn height, and the side
  from where that point stood from the victim's middle (beyond a quarter of its half width or half height, high taken
  as top, a guess). Since 2026-11-14 the band is the striking bone's measured height over the victim's head height
  (`HeadHeightOf`, the turn's pose; its drawn height for a body not posed) and the side the bone's measured move
  (`CreatureFighting::hitMoves`, `creature_fight::RecoilDirectionOf`); test
  `CreatureFight.RecoilsByHeightAndTheStrikingBonesMove`. The wobbles 194..197 (`C_RECOIL_HI_R_L`, `_HI_F_B`, `_LO_R_L`,
  `_LO_F_B`) are played in the original only by the forces on the body (`ForceOffsets`, CreatureMorph.cpp:756-790), not
  by this landing. openblack had played one of them on top of the victim on every landed blow (`creature_fight::WobbleAnimation`,
  by the band and the side); since 2026-11-14 a landed blow plays none, and the four lean the body only through its
  sway (`creature_sway`, [the sway](hits-and-catch.md#the-sway)). (done: dcb528783f, 2a16975bcf)
- **The fights' stops of a walk** (matched 2026-12-05): the fight's start brakes the walk and its turn to face waits
  for the stand, keeping what is held and letting the body's action end; the faint stands the creature at once, as the
  original's Die plan resets the route before the body moves; the taunt and the duel wait for a still body
  ([routes](../beings/routes.md#pending)). (done: 7704bc712f, 40520df9d9)
- **The walk to the arena** (read 2026-12-06, bw1-decomp `CreatureSubActions.cpp` `SubStateInitiateMoveToArena`,
  `Creature3D.cpp` `LH3DCreature::StartMovingToPoint`; the frozen exe on
  `refs/story/evidence/save_rt_fight_1121/guard_base_guide_fight`, breakpoints stamped with the game turn
  `[[0xD0195C]+0x205A40]`): `StartMovingToPoint` returns 4 once it has called `RPFollow::SetDest`, and the sub-action
  finishes on 3 and 4, so the walk's step ends on the turn the walk is set; 1 (not moving or standing, in the hand, no
  walk or run animation) carries on and asks again next turn; 0 and 2 finish the action unsuccessfully ("Stopping
  because navigation failed"). The creature goes on walking until its next sub-action's `StopWhatIAmDoing` stops it.
  In the guide's fight: `SetDest` (0x863B70) and `RPFollow::ActOnRouteSuccess` (0x8642C0, the straight line found in
  `RPlan::SetDest`) on 3378; the other creature's `StopWhatIAmDoing` 0x4758D0 → `EndAnyActions` → `StopMoving
  0x484260`, then `SubStateInitiateTurnToFaceObject` 0x5012D0 → `CreaturePhysical::StartTurning` 0x4F00E0 on 3379;
  `LH3DCreature::StartFighting` 0x484410 on 3389 and 3390 (`refs/story/evidence/guide_fight_arena_walk_1206/`, with our readouts). The circle the
  guide puts in the other's route plan there (0x47D548: r 3.298249 = (1.376786 + 1.491262) × 1.15, at (2474.262,
  2803.110), the arrive distance 5.042714) is ours to the bit. openblack: the Approach stage ends on the turn
  `MoveTo` starts the walk (`Busy` asks again next turn) and the order to square up stops the other's walk
  (`StopForTheFight`), since 2026-12-06; before, the step waited for the body to stand, so a creature a step from its
  place turned on the spot and walked there first (its duel on 3392, 3399 with the creature circle). Tests
  `CreatureFightTurnsTest.TheWalkToTheArenaEndsItsStepOnTheTurnItStartsAndTheNextOrderBrakesIt`,
  `ABodyThatCantSetOffForTheArenaAsksAgainOnTheNextTurn`. A destination nowhere a creature can stand (0) ends the
  original's fight action; openblack's fight stops for both since 2026-12-08, as with no arena (test
  `CreatureFightTurnsTest.AnArenaPlaceNowhereToStandStopsTheFight`). The orders do not wait for the other's step to end:
  `SubStatePerformOrderCreature` stops what the other does and clears its steps for the order, so an order to square up
  reaches the other still asking to set off for its place (test
  `CreatureFightTurnsTest.TheOrderToSquareUpReachesTheOtherStillAskingToSetOff`). (done: 492c8b135f)
- **The first creature's wait for the other** (read 2026-12-07): WAIT_FOR_OBJECT (`SubStatePerformWaitForObject`
  0x506150) goes on while the other creature `IsMoving` (its 3D body's move state moving) and is done otherwise, seen
  on the waiting creature's own turn. In the guide's fight (the frozen exe, `Creature`'s map place at +0x14 telling
  the two apart: the walker at x 2466.8, the guide at 2474.3) the guide's wait runs once, on 3378, before the walker
  sets off later in the same turn, so it is done at once; the walker takes the order on 3379 (`StopWhatIAmDoing`,
  then its turn to face, to 3384), the guide turns from 3380, and the duels start on 3389 (the walker) and 3390
  (`refs/story/evidence/guide_fight_arena_walk_1206/p3orig_gf5.txt`). A walk the waiting creature sees under way is
  waited for to its end. openblack: the Ready stage waits while the other moves (`!moving(opponent)`) since
  2026-12-07; before, it waited for the other's stage, so the guide's square-up came a turn late (3390 / 3391) and a
  walk under way was not waited for. Test
  `CreatureFightTurnsTest.TheWalkToTheArenaEndsItsStepOnTheTurnItStartsAndTheNextOrderBrakesIt`. (done: e4d63fc524)
- **A new plan ends the fight it is in** (2026-11-13; census c613's save 10, `refs/story/evidence/census_original_saves/c613_20261113/c613t10.log`): the original's `Creature::DecideOnNewPlan` (CreaturePlan.cpp) calls `FinishActionUnsuccessfully("overriding action with new one", 1, 1)` first, so a creature taking up a new plan gains a fight's strength (`FightCreature` set), and `StopWhatIAmDoing` frees its opponent (its `FightCreature` cleared, its action finished unsuccessfully, a fight's strength), ends its own side (`EndAnyActions` → `LH3DCreature::EndFighting`), deletes the arena made for the fight and clears `FightStarted`, so a fight still being set up never starts. openblack runs the set-up in its fight system (Approach, Taunt, Ready), and its new plan (`CreatureMindSystem::Replan`) had ended none of it: in save 10's census, creature 4847's sod-off (which makes the fight's agenda half the time, as `ConstructSubActionsForTellCreatureToSodOff`) gave way to eating while the fight it had started went on to a duel with eating for its maker's plan. Since 2026-11-13 `Replan`, when it ends what the creature does, calls the fight system's `FailsWhileDueling`, `PartnerStops`, `EndOwnFight` and, in the set-up, `CallOff`. Since 2026-11-25 it does so as the original's stop does, which never tests `FightStarted` (it only clears it): the duel's part for any creature in a duel (its `FightCreature` set from `LH3DCreature::StartFighting`), its plan its own or a script's, and the set-up's call-off only for the creature that made the fight (the arena its `SubStatePerformCreateArena` made, which the stop deletes; openblack's `madeArena`) (`CreatureMindSystem::EndFightAsItStops`; test `CreatureMindSystemTest.ANewPlanEndsItsFightAsTheGamesStopDoes`). It runs once per new plan, as the original's `DecideOnNewPlan` stops the creature once (`FinishActionUnsuccessfully` → `FinishActionGeneric` → `StopWhatIAmDoing`): a forced plan's own stop ends the fight and its `Replan` is told so (`fightStopped`), and the duel's part goes only for a creature in its duel, as the stop's own `FightCreature` test. Before, it was gated on `fightStarted` (set as an agenda with a fight step is made, as `ConstructSubActionsForFight`): a script's fight went on under a new plan, and a creature whose own plan was to fight its asker called the asker's fight off as it obeyed (see the first order, above). (done: 309c394281)
- **The pull-apart** (`DoFightPullApart` 0x48B4B0, bw1-decomp `Creature3D.cpp`): each stance turn, after facing
  and unless the opponent is in a blow's animation, two fighters closer than the sum of their forward extents
  (`GetForwardExtent`: the furthest bone ahead along the heading) are each pushed apart by half the overlap along the
  fighter's heading, each only when it stays within the arena's edge fraction. Ported 2026-11-06 (6e55436b7d,
  `creature_fight::PullApartOf` from the stance in `CreatureFightSystem::StepFighters`; test
  `CreatureFight.InTheStanceTwoTooCloseArePulledApartByHalfTheOverlapAlongTheFightersFacing`). Each pushed place is
  taken only strictly inside (`newPos.GetDistance2D(ArenaCentre) < ArenaEdgeFraction * ArenaRadius`, bw1-decomp
  `Creature3D.cpp` 5398 and 5403, the same form as the keep-in rule's 0x486800), and the pull-apart runs only when the
  keep-in rule let the stance go on (`!CheckKeepInArenaRule()`, `Creature3D.cpp` 4494); in a turn of a step or a
  reel it runs after the facing whatever the range (`Creature3D.cpp` 5372-5376). Since 2026-11-20 openblack tests
  the places with `creature_fight::KeptIn` and the stance's gate with `BothKeptIn` (the 24-bit FPU's distance,
  strict), and pulls apart in a step or a reel with no gate; before, both paths were gated on both standing within
  the range and took its edge itself (`WithinRange`, `<=` in floats); test
  `CreatureFight.ThePullApartMovesAFighterOnlyStrictlyInsideTheRange`. (done: 6e55436b7d, then the strict range of 2026-11-20)

## Pending

- **The rest of a new plan's stop**: the rest of `FinishActionUnsuccessfully` in a new plan (the desire's turns since done, the order flags) is not compared with openblack's `Replan`; a read of `Creature::DecideOnNewPlan`'s call settles it ([a new plan ends the fight it is in](#matched-moved-from-pending)).
- **No refusal of leash orders for the creature that started a fight** (read 2026-12-02): the leash's orders (`Creature::LeashForceCreatureToActOnHandObject` 0x4CECF0, bw1-decomp `CreatureLeash.cpp:376`; `LeashForceCreatureToActOnAttachedObject` 0x4CEE70, `LeashMakesCreatureStop` 0x4CEC00) check only that no script controls the creature (unless the leash overrides scripts) and, on a thing in a town, the strongest physical desire; none of them or their callees reads a fight or an arena. So a creature that started a fight takes leash orders as any other, as openblack does; raffclar's tree refuses them out of the duel until a stop (his 0ba26ebaf and the commit before it), which the original does not.
- **Which leash order on a creature starts a fight** (read 2026-11-14): the leash's order to act on a thing
  (`Creature::ForceActOnObject` 0x4C5FF0, from the tie packet 0x5C and the act-on packet 0x5D) reaches a fight only
  through `CreatureMental::FindSomethingToDoOnParticularObject` 0x4C52D0 (bw1-decomp `CreatureDecision.cpp:115`): on
  the aggression (evil) leash, with the other creature closer than 8 times the creature's height
  (`LEASHED_FIGHT_REACH_IN_HEIGHTS`, the float at 0x4C532F), a forced Anger plan to fight at priority 1; on any other
  leash, or further away, the ordinary search on that creature. `Creature::FightThisToObject` (vt +0x770, which only
  calls `ForceActOnObject`) has no call site in the exe. Since 2026-11-14 openblack's
  `CreatureFightSystem::StartFightsFromMinds` fights a creature the leash sends its creature to act on under the same
  rule (`creature_leash::LeashedFightsCreature`, the height as drawn) and leaves any other to its mind's search on it;
  before, it fought every one, on any leash and at any distance. Since 2026-11-20 the leash's fight goes through the
  forced Anger plan's Fight agenda as the original's, no longer straight to the duel. In play (2026-11-20, a natural Land 1
  run from the library save `land1_guide_impress_town_u1118` against the guide creature,
  `refs/story/evidence/play_leash_fight_1120/`): close on the aggression leash, the creature plans Fight on the other;
  farther, or on the learning leash, the ordinary search (ExamineByLooking, InspectCreature). The fight then did not
  start: the plan gave way to TellCreatureToSodOff within 30 turns. That is likely because the guide refuses the
  agenda's first ask: its lesson script holds it, and it is about ten times the player's creature's height, outside
  half to twice. A started leash fight still needs a creature of about the same height that no script holds
  ([the progress row](../project/progress/creature/fighting.md)).
- **The guide deformed in its block** (item 16): the head's look is the original's since e432780d59 (the opponent's
  head only in the stance, the main fight state; the block, the blows and the steps are other states, where the look
  eases ahead); the deformation itself is not reproduced in a scene yet.

- **The arena's ring** ([Fights: the arena's ring](#fights-the-arenas-ring)): openblack makes the ring in the fight's
  frame update, before the particles move it on; the original makes it in the arena's draw, then moves it on at once,
  so on its first frame it has moved one frame further. Read 2026-11-20 (parked): openblack's frame
  (`k_Frame` in `src/GameFrameOrder.h`) makes the ring in the creatures' frame step (`FrameEffects`), draws in
  `Draw3D` and moves every light sheet on in the hand's step after it (`Hand` → `MagicSystem::Update` →
  `hand_casting::Update` → `ParticleSystem::UpdateFrame`), so each frame may draw the sheet one move behind, not
  only the first; whether `Draw3D` builds the sheet's geometry then or at the frame's end is not read. The fix is
  the light sheets' place in the frame (every sheet, the force fields too), not the ring's. Its arenas are the fight's own (their middle and radius as
  [the arenas' list](#fights-the-camera) notes).
- **The player's presses** ([The player's presses](#fights-the-players-presses)), each its own fix:
  - the skin a press meets is the body as drawn this frame (`BonesDrawn`), where the original's matrix buffer +0x47F0
    may be a turn's pose: which buffer +0x47F0 holds at the press is not read;
  - the marks: a hit takes the waiting blow's mark whenever openblack's queue loses a waiting blow, where the original
    needs its release flag (+0x4B24, a pending fix of the queue); the sparkle's half size is the creature's drawn size,
    as the puffs take an `LH3DSprite`'s size; the hand's move to the mark of a held press (the hand's fixed point
    [0xD13F70]) is not ported; the special move's and the fight miracles' marks wait for the fight's gestures;
  - the arena the ground press is tested against is the fight's (`ArenaOf`, the quantised middle), not the 3D body's
    own copy (+0x4A98, the arena's MapCoords / 6553.6);
  - the fight's own gestures are not ported; the hand's tooltip over a fighter (Block, Attack, Manoeuvre) is, since
    e4aea321c ([tooltips.md](../interface/tooltips.md#the-text-of-each-state)).

- **The creature guide's fight drill never lands a blow** (read 2026-11-05, open, fork issue #247): the lesson's script places the guide at
  (2472.35, 2788.71) and the player's creature at (2498.97, 2780.87), 27.7 apart (refs/chl/CreatureGuide.txt:25493,
  :25503), and its first drill waits for the guide to reel (`GET_CREATURE_FIGHT_ACTION` 6, 7 or 8, :26036..:26131). In
  a Land 1 quest run the duel then stands them about 12 apart; every queued blow is taken (the queue asks only that the
  opponent is within 0.8 of the arena's radius, [No facing test](#fights-the-move-queue-and-the-lean)), carries the
  attacker almost nowhere (its clip's own movement, the `.anm` header's displacement, is near none) and misses by about
  7 (reach 2.4, tolerance 0.7), so the answer stays 10 (the stance) and the drill repeats its line for ever. The
  guide's size is not it (CREATURE_AUTOSCALE to 1.2 × the player's creature's, as the original's). The original's duel
  has no approach of its own in the stance (`DoFightMainAction` 0x489180 faces, keeps in, pulls apart, then the
  computer's lot or the queue): it closes in only by the steps `AttemptAttack` 0x489CE0 takes before a blow, read
  2026-11-14 (bw1-decomp Creature3D.cpp:4851, Ghidra and the disassembly of the v1.42 exe): for each blow of 125..136
  but the special 130 that the species has, the point `GetPositionMatrix × (0, AttackPositions[i].y,
  AttackPositions[i].z)` (the body's matrix, with its slope shear and `Size2`), skipped when `Size2 × y` is above the
  victim's `GetHeadHeight`; 11 lines from that point along `dir` (the unit vector to the victim, 3D, `1/sqrt((z² + y²)
  + x²)`), across `(dir.z, 0, −dir.x)` × `InverseSquareRoot` 0x841170, from `w = victim.Size1 × 15 × 0.15` (the 0.15
  a double, 0x8CF188) to one side, each `(w + w) × 0.1` further, against the victim's collide box
  (`GetNearestImpactPoint`); the blow's distance is the least `(impact − point) · dir` (added z, y, x) over the lines
  that meet it, 1000 before any. A blow none meets is not used; one met scores 2 in the band asked for (`lowest ≤ Size2
  y ≤ highest`, the limits 0.66 and 0.33 of the head height), else 1. Then for k from −10 to 10 (the moved distance
  `k × step back's Distance × Size2` below 0, `k × step forward's` above, the `.anm` header's own stride, CAnim +0xC),
  for each blow in order: `distance − moved` below 0 and above `Size1 × −7.5` (the attacker's); the cost |k|, 999 out
  of the band; a lower cost takes the blow and k, the same cost takes the blow that goes in less but keeps the k found
  first. k < 0 starts a step back, k > 0 a step forward, k = 0 the blow (`FightMove`, then the queue shunted); with no
  blow found, nothing. Since 2026-11-14 openblack does the same (`creature_fight::ChooseAttack`, `DepthToBody`,
  `DepthRowHalfWidth`, `BandLimits`, from `CreatureFightSystem::AttemptBlow`; refitted from raffclar's 054abbfa8);
  before, it measured the blows from the attacker's own place by rays across 0.15 of the opponent's drawn height against
  its capsules, took the forward step's displacement for both ways, tried each blow's steps nearest first (forward
  before back), kept the deepest on a tie, measured neither special blow and stepped not at all when the forward step
  carried nothing; tests `CreatureFight.ABlowIsChosenThatLandsAtTheBand`,
  `CreatureFight.ABlowNeedsTheStepsOfItsOwnWayAndTheSecondSpecialBlowIsChosenAsAnyOther`,
  `CreatureFight.OnTheSameScoreTheBlowChangesButTheStepsStay`, `CreatureFight.TheDepthToTheBodyIsTheNearestOfARowOfLines`.
  Still different: the body's matrix has no slope shear (as the blow's test, `DoFightActionAction`'s), the collide box is
  the bones' ellipsoids (as the hit test's), the blows are measured once per fight where the original reads
  `AttackPositions` and `Size2` at each attempt, and an opponent with no body loaded (only in tests) is measured by its
  walking radius. Whether the guide's drill now lands a blow from 12 is not measured yet (fork issue #247, item (a)
  ported; the drill's run is still to be made).
- **The push-apart in a blow's turns** (`DoFightActionAction` 0x48A5E0, bw1-decomp `Creature3D.cpp`, the block after the
  hit test): on every turn of an attack animation (high to special 2), hit or not, with a fight opponent: the
  attacker's heading `dir = (sin h, 0, −cos h)`, the ground distance between the two, and `extent =
  GetForwardExtent(attacker) + GetForwardExtent(victim) × 0.5`; closer than that, `push = dir × (extent − distance) ×
  0.5` is taken off the attacker and added to the victim, each put back on the land's height. In a turn that is not an
  attack animation the fighter faces the opponent and `DoFightPullApart` runs instead. `GetForwardExtent` 0x48B650 is
  the largest of 0 and `dir · (bone − position)` over every bone of the pose buffer (`GetSafeBuffer`), here the pose the
  hit test's 30 steps filled last. openblack (2026-11-05, fork issue #245): a blow's own movement is no longer held
  back by the keep-apart (the stance and the other actions keep it, standing in for the pull-apart below), and after
  the blow's test, in every turn of an attack animation, `creature_fight::BlowPushOf` moves the attacker back and the
  opponent on along the attacker's facing (`CreatureFightSystem::StepFighters`), each forward extent the furthest of
  the fighter's bones ahead at its fight animation's time (`ForwardExtentOf`, from the animation system's
  `BoneInAnimation`, at the drawn size; `creature_fight::ForwardExtent`); before, only a landed blow pushed, only the
  attacker, along the line between the two, by the locomotion radii, and the carry's keep-apart held a blow ~10 short
  of a twice-size opponent (the creature guide's fight drills never landed one). Which buffer `GetSafeBuffer` returns is
  read (2026-11-14, bw1-decomp `GetSafeBuffer`, `DisconnectFromGame`; raffclar's d482f9769, PR 718): `SafeBuffer0`,
  the pose the creature's turn (0x481DF0) makes after its state step (0x486A00 at 0x482571, then 0x4EC590 at 0x48257F),
  unless the hand took it off the game (`SafeBufferSelector`, then `SafeBuffer1`, its copy); the hit test fills
  `SafeBuffer1` for its own sub-steps only. So a fighter's extent is its pose of the turn before, measured from where it
  stands now along its heading now: a move this turn (its carry, a push) changes it. Since then openblack measures it so
  (`ForwardExtentOf` from the turn's pose, `creature_turn_pose::Safe`, the hand's kept copy included;
  `creature_fight::ForwardExtentFrom`; test `CreatureFight.TheForwardExtentIsMeasuredFromThePlaceNowToThePosedBones`);
  before, it read each fighter's clip at its own time this turn. As the original, each creature is posed right after its own state step, so the fighter whose turn comes second reads the first's pose of this turn (openblack since 2026-11-23: `PoseCreature` in each creature's own turn, `creature_loop::ProcessCreature`, 586e2f0454). Tests
  `CreatureFight.TheForwardExtentIsTheFurthestBoneAheadAndNeverBelowNone`,
  `CreatureFight.ABlowPushesTheTwoApartAlongTheAttackersFacingByHalfTheOverlap`.

- **The order of the two fighters' turns** (read 2026-11-24): the creature that started the fight leads, and its
  orders to the other (to turn to face it, to taunt, to start its duel) take effect on the turn after its own. The
  original walks the living list newest first, each creature's whole turn at once, so when the leader is the older
  creature the other runs first in each turn and reads each order one turn after it was given. openblack's per-creature
  turn (issue #6) does the same; before it, the fight's stages ran for every creature in the registry's order, so the
  newer creature read the older leader's orders on the same turn. The two fighters' taunts then fall a turn apart
  (one mirror draw on each turn), which moves the fight scenes combat.big_vs_small and combat.ai_duel. Readout:
  OPENBLACK_FIGHT_STAGE_TRACE, each fighter's stage, turn to face, heading and place as its stage and duel run.
- **A fight a script forces** ([Fights: a fight a script forces](#fights-a-fight-a-script-forces)):
  - creature +0x3B8, which the builder sets, has no reader read and nothing in openblack; `FightStarted` is
    `CreatureMindState::fightStarted` since 2026-11-13 ([a new plan ends the fight it is in](#pending));
  - the original sets the fight health, the stamina and who fights for it as the agenda is built, before the walk;
    openblack as the fight starts, the same turn as the request in openblack's agenda;
  - the original's turns to face, taunts, arena, point, walk to the arena, wait and response are sub-actions of the
    agenda (each with its look and face); openblack's are the fight's own stages in the same order, for a fight
    however started, with their looks since 2026-12-07 ([the looks](script-control.md)) (the other creature carries on until its order to turn since 2026-11-19; its
    mind's side is its own car).

- **Calling a fight off, the rest of the original** (read 2026-10-18):
  - the creature's stop (`Creature::StopWhatIAmDoing` 0x4758D0, from `FinishActionGeneric` 0x47588F): when its 3D body
    has an opponent (3D +0x528C), the opponent's creature takes `ModifyStrength` by a value of the creature action
    table (`[g_CreatureActionInfos + 0x1660]`, 0x475B37..0x475B44; which row and field is not read), loses its opponent
    (+0x528C = 0) and finishes its action unsuccessfully (0x475B5E); then the creature's own `EndAnyActions` 0x48F710
    ends its fight (`EndFighting` 0x4845F0). openblack does both sides since 2026-11-09 (`CreatureFightSystem::PartnerStops`: the opponent gains, loses its opponent and fails while the stopper's own duel stands; test `CreatureFightTurnsTest.AStopReachesTheOpponentThroughTheStoppersOwnDuelAlone`; every stop of the creature's shares it, a script's play's too);
  - `EndFighting` 0x4845F0 returns at once, with no camera linger and no life loss, unless the fight state is one of
    0x16, 0x17, 0x18, 0x1A, 0x1B, 0x1D, 0x20, 0x21, 0x22 (start, stance, action, the block's start, block and end, the
    three cast states). Read 2026-11-20 (bw1-decomp `Creature3D.cpp` 2349, 5322-5345, `Creature.cpp` 1818): the
    loser of a knock-out by a blow is not put in a fainting state first: `DoFightActionAction` forces the winner's plan,
    then `Creature::Faint` (`EndAnyAnimsRapidly` only marks the animation, `ForceActivityAndForceAction` stops the
    fight), so its `EndFighting` runs in the state it was struck in and pays as the winner does. Since 2026-11-20
    openblack takes the life loss only under the same test as the camera's (`creature_fight::CameraLingersOnEnd` in
    `EndFightFor`), where it took it whatever the state; a fighter ending its fight while finishing, reeling from a
    block or fainting loses none (test `CreatureFightTurnsTest.AFightsEndCostsLifeOnlyInTheMidstOfTheFight`);
  - the original's other ways to stop what a creature does (a script's forced action, other leash pulls) also end a
    fight there; ours ends it from a new plan (`EndFightAsItStops`, test `CreatureMindSystemTest.ANewPlanEndsItsFightAsTheGamesStopDoes`), the leash's pull-away and walk back, and ends the creature's own side (with the
    state test above, `CameraLingersOnEnd`) when the hand takes hold of it and when a script takes it or lets it go
    (`CreatureFightSystem::EndOwnFight`, from `HandTookHold` and `PrepareForScript` / `ReleasedByScript`, tests
    `CreatureFightTurnsTest.EndOwnFightEndsOnlyItsSideAndOnlyInTheMidstOfTheFight`,
    `CreatureMindSystemTest.AScriptsPlayAndReleaseEndADanceAndItsSideOfAFightThereAndThen`);
  - his "a creature on its way to a fight takes no leash orders" is not compared: openblack's leash orders (`LeashSystem::ActOn`, `ActOnPoint`) do not test for a creature on its way to a fight.
- **Asking first, the exact test**: the fight's request answer (0x4F62D0, from the request-partner sub-action 0x503A50,
  the fight action's first step at `ConstructSubActionsForFight`) refuses outside 0.5 ([0x8AA3B4]) to 2.0
  ([0x8AB478]) of the ratio of the two `GetHeight`s (vt+0x42C: asked / asker), then asks the availability (0x4F6270):
  refused when the asked creature's mind action (+0xF60) is 9 (dead) or 0x105 (dead for good), or when the script
  control bit (0x400 of +0x24) differs; already partners (+0x1BE8) answers "partner", a creature with another partner
  refuses, else it agrees. Ours tests "lies knocked out" for dead (already answered `Busy` before), and since 2026-11-14
  takes the partners' answers too (`creature_friendship::AvailabilityOf` from `CreaturePartner` in
  `CreatureFightSystem::StartFight`; tests `CreatureFight.ThePartnerOfTheAskerAgreesToFightAndOneWithAnotherRefuses`,
  `CreatureFightTurnsTest.APartnerAgreesToFightAndOneWithAnotherPartnerRefuses`).
  - The heights are the drawn size: `GetHeight` 0x477F50 is the 3D body's +0x90 × 15, so a test that changes only
    `Creature::size` after making a creature leaves its drawn size as it was made (`CreatureDrawPose::size`), and the
    fixture gives both.
  - The script bit is `ControlledByScript` (bw1-decomp `GameThingWithPos` Flags 1 << 10, the word at +0x24, compared
    by `xor` at 0x4F6294..0x4F62A3), the same bit the fight camera's watch reads (0x45A4D0). A fight that starts through
    the request, and so the camera's "a script controls a fighter" case, has both fighters or neither under a script;
    the camera's test controls both.

- **The body's size outside the turn**:
  - a script's height (`Creature::SetHeight` 0x47DE80: +0x90 = h/15 at once, unclamped) reaches the body at once, as
    ours (`player_creature::SetCreatureHeight`, `src/ECS/PlayerCreature.cpp`: the size times the float fifteenth,
    written to the drawn size too), its kept radius waiting for the next resize as the original's +0x5228 does
    ([SCALE and HEIGHT](players-creature.md)); a forced move (`ForceMoveMapObjectWithoutWalking` 0x479EB0, which calls
    `SetSize(physical->Size)`: `SET_POSITION`, the teleport, the trip home when carried there) gives the body its own
    size at once, out of its pen's, as ours (`player_creature::GiveOwnSizeOnForcedMove`, from `SET_POSITION` in
    `CHLApi.cpp` and `teleport::CreatureArrives`, which the carried trip home ends in; test
    `PlayerCreatureNativesTest.AForcedMoveGivesTheBodyItsOwnSizeAtOnce`);
  - the breath period: `SetSize` 0x480628..0x48063C writes 5·√size as current and target each turn; ours sets it at
    once each turn too (`CreatureAnimationSystem::ProcessTurn`), done;
  - `SpellCreator` and the script GET SCALE / GET HEIGHT read the body's size (0x4F8260): GET HEIGHT reads the drawn
    size (`player_creature::CreatureHeightProperty`); `SpellCreator` and GET SCALE are not compared;
  - readers read now as the drawn size (+0x90): the arena radius (as openblack's since 2026-11-03), the
    leash's heights and the anger reach (`GetHeight` 0x477F50), the look point
    ([What a creature looks at](mind.md#what-a-creature-looks-at)), the collar
    ([The leash's collar end](leash-rope.md#the-leashs-collar-end)), each queued with its own fix. The beliefs about
    another creature are now traced to the drawn size too (on its way: "harder than me" by the drawn height and the
    other creature's height in four bands of its drawn size,
    [beliefs about other creatures](mind.md#beliefs-about-other-creatures-and-buildings-in-openblack)). Still not traced to +0x6C or +0x90: the
    fight's places and faint time, the reactions, the throws, poo and puke, and the eyes.
- **The fight camera** ([Fights: the camera](#fights-the-camera)):
  - the end: which of our ends is (a) or (b) needs our fight states mapped to the 3D states 0x16..0x22; the remarks of
    (b) and (c), reaction 0x28 and fn_0048F710's call of fn_004845F0 are not ported;
  - the fight music's state (0x10) and the hand's fight state follow the same entry conditions and agree;
    which interface state index the handler of 0x5D4B16 (at [0xD180A8]) belongs to is not computed (a read of the interface's state table settles it);
  - the fight's panel: fn_00516CB0 / fn_00516B00 in whole pixels (u = screen height / 70), done since 2026-10-17
    and checked against v1.42 on 2026-11-15 ([the panel](#the-panel)). How long
    the panel stays in the linger depends on when an arena is deleted after a fight (`GArena::ToBeDeleted` 0x424960 is
    reached only virtually, as GArena vt+0xC, and none of the 527 `call [reg+0xC]` sites is in an arena or fight
    function: the arena owner's delete path is still to trace);
  - the status panel below 800 × 600 is laid out in the dialogs' space as the original's since 2026-11-21
    ([the layout](#the-creatures-status-panel-drawn-after-it)), and so is the fight's own panel since 2026-11-21
    ([the panel](#the-panel));
    which of the follow camera's makers is Creature Mode's (`GGame::DoAction` 0x63FB4B,
    `CameraModeNew3::Update` 0x45E34B and others) is not known;
  - the arena list: the reuse within d at the smaller radius is ported (d = 10 × MaxSpeed, MaxSpeed = clamp(info
    RunSpeed) × the 3D run speed × 1.1, `creature_arena::ReuseDistance`); the shrink until a free place is found is ported too; and a made arena is deleted at the end (fn_00424E70, `GArena::ToBeDeleted` 0x424960), ported:
    a fight's own arena is a thing that goes with its reaction once its maker leaves the fight. The script's arenas (`GET_ARENA`, `CREATE_ARENA`) are not in `GetArenas`; d's field ([3D+0x5198]+0x6403C)
    is the route follower's target speed;
  - the arena's middle (read again 2026-11-18): the creature's path sums the two 3D bodies' float positions
    (+0x78, x and z), halves them and makes the MapCoords by ftol(× 6553.6) (0x5074B1..0x50750C), as openblack's
    `MakeArena` middle and its `FromMetres`; the camera reads the arena's quantised place (`GetPos`, 0x45A646..0x45A68B),
    as openblack's since 2026-11-09 (`map_coords::Quantise` of the centre). How the camera turns `GetPos` back into
    metres is not read;
- **Fainting and the fight's additions**
  ([Fights: miracles, a tornado and fainting](#fights-miracles-a-tornado-and-fainting)):
  - a faint by other causes ends both fighters' fights in the same turn with no winner (the forced plan's
    `FinishActionGeneric` → `StopWhatIAmDoing` → fn_004845F0, and the partner's stop); ported 2026-11-07 (16adbfc864,
    test `CreatureFightTurnsTest.AFaintEndsBothFightsThatTurnTheOpponentsFirstAndEachGainsAFightsStrength`);
  - which activity runs the sub-state 0x508C10 (its table at [0xBE5A28]) is not decoded;
  - the winner of a miracle's knock-out: the original forces its plan (desire 0x18, action 0x27 or 0x13) and sets
    mind +0x1C14 and +0x10B0 in `ApplyEffect` itself (0x478E50..0x478EDB); openblack gives it through `KnockOut`,
    then `Win`, which forces the same plan as an order ([the winner's plan](#the-battles-fought-and-won), 2026-11-14);
    whether the two match turn for turn is not measured.
- **The queue, the blows and the stamina against v1.42** (the re-measure of 2026-10-21; the rows and their evidence are
  in [the fighting tracker](../project/progress/creature/fighting.md)). Out cold uses the drawn size (every faint's
  lie since 2026-11-10, a knock-out with no turns laid since 2026-11-20).
  The fight's life paid again at a later stop ([the stop chain](#the-fight-start-and-the-camera)) is ported for a
  knock-out and, since 2026-11-21, for a faint by other causes (`ForceFaint`: between partners the fainter pays twice
  and its opponent three times, test
  `CreatureFightTurnsTest.AFaintBetweenPartnersPaysTheFaintersLifeTwiceAndItsOpponentsThreeTimes`; its strength gains
  as the chain gives them); the stops of a creature in the duel of both, partners, since 2026-11-21 too.
  `StopWhatIAmDoing` 0x4758D0 is called only from `FinishActionGeneric` (and `SubStatePerformOrderCreature`
  0x506329), so every stop that fails or finishes an action runs the partner's failure after it; openblack's
  `PartnerStops` (the stop's failing of the opponent) adds what that recursion does: one more fight's strength for
  each, two more payments for the opponent, and the creature's own duel ended with one payment, the creature's own end
  later in the same turn (`EndOwnFight`) paying once more. So a new plan (`EndFightItSetOutOn`), a faint
  (`ForceFaint`), a script's start (`PrepareForScript`, which now also gains the failure's own strength, as
  `PrepareCreatureForScriptedAction` 0x4F6A90's `FinishActionUnsuccessfully(0, n, 1)`) end the stopper's body twice and
  its partner's three times, gains two each; a stop that keeps its own body (`StopWhatItWasDoing` with no own end, as
  `StartPlanAgain`) once and three times; with no partners once each, unchanged (test
  `CreatureFightTurnsTest.AStopBetweenPartnersInTheirDuelPaysTheOpponentThreeTimesAndEndsBothDuels`). The hand's
  hold (`HandTookHold` → `EndOwnFight`) is `EndAnyActions(1, 1)` alone, with no stop, so it pays once, as ours. Since
  2026-11-22: the walk back (`LeashSystem` → `WalksBack`: the body's end, then a stop keeping it,
  `creature_fight::WalkBackSteps`, test
  `CreatureFightTurnsTest.TheLeashsWalkBackEndsTheCreaturesFightAndBetweenPartnersItsOpponentsToo`), the leash's stop
  (`StopWhatItDoes` → `StopsAsAFailure`, a chain of one failure, test
  `CreatureFightTurnsTest.StoppedAsAFailureInItsDuelBothSidesEndAsTheChainOfOneFailureGives`) and the script's release
  (`ReleasedByScript` fails as the script's start does, `FinishActionUnsuccessfully(…, 1, 1)`, test
  `CreatureMindSystemTest.AScriptsReleaseEndsItsFightAsTheScriptsStartDoes`). `CallOffFightItWasAskedTo` (`CallOff`)
  already matches: a fight still being set up has no duel, so nothing is paid or gained. A stop where only one of the
  two is still in its duel follows the stopper's own (`StopWhatIAmDoing`, bw1-decomp `Creature.cpp:1297-1306`, reads
  only its own `FightCreature`): since 2026-11-23 `PartnerStops` gains the opponent a fight's strength, clears its
  opponent and fails it whenever the stopper's own duel stands, the opponent's own fight ended or not, and does nothing
  once the stopper's own has ended though its opponent still duels it (test
  `CreatureFightTurnsTest.AStopReachesTheOpponentThroughTheStoppersOwnDuelAlone`). A victim whose own body ended its fight while its
  attacker still fights it (`EndAnyActions` from a turn to a heading, a forced walk, the tattoo editor or a packet
  clears only its own opponent) takes a landed blow's hit through `Object::ApplyEffect` (`Creature::ApplyEffect`
  0x478C80 is past its fight branch once `IsFighting` is false), a real loss of life. Modelled since 2026-11-23: the
  attacker finishes only when its own opponent is gone (`SubStatePerformFight`, bw1-decomp `CreatureSubActions.cpp:1587`,
  reads only its own `FightCreature`), so an opponent past its set-up whose own side ended is fought on and its blows
  tested (`HasItsOpponent`); every landed blow is then the hit `ReceivedFightImpact` applies
  (`ApplySingleEffect(HIT, strength × 0.5 × 0.05)`, `Creature.cpp:2575-2580`) after the wound's draws and before the
  spell is let go (`Creature3D.cpp:5199-5320`), through `effects::ApplyEffect` as a thing striking it
  (`effects::FightBlowHit`): still fighting, only the opinion of the attacker changes (as before); its own side ended,
  it is cut and loses `k_BlowHit` over its defence from its life (tests
  `CreatureSpellHooksTest.AFightsBlowCostsLifeOnlyOnceTheVictimsOwnSideOfTheFightHasEnded`,
  `CreatureFightTurnsTest.AFighterFightsOnAnOpponentWhoseOwnSideEndedAndFinishesOnlyWithNoOpponent`).
- **The fights performed** ([Fights: the move queue and the lean](#fights-the-move-queue-and-the-lean)): openblack
  counts the fight as the starter's response animation ends, where the original counts it a sub-action later, as its
  plan's agenda runs out after the opponent is let go (`RemobiliseObject`); a script reading the count, or something
  stopping the creature, between the two is not matched. Since 2026-11-15 each creature left with no more life than
  its opponent is made afraid of it as its response ends, as the original's
  `ForceActivityAndDecideAction(CREATURE_DESIRE_FEAR)` (ours `ForceDesireOn`, which fails the fight's plan first); the failing plan fails its partner's
  (`FinishActionGeneric` 0x475880), so an opponent still responding stops, and of two left with the same life only the
  first to finish is afraid. The stronger starter's plan ending after its response (its agenda's `RemobiliseObject`)
  stops a partner still responding in the original; openblack lets that partner finish.
  The rest of a successful finish (the last successful action, the tykes, the development phase, how nice it finds its
  opponent, the learning context) is done by openblack's mind for the fight plan whenever its agenda ends; a leash fight, with no plan, does none of
  it. Telling a creature to go away counts its own action whenever its agenda ends, where the original counts it only
  won on life when its agenda is the fight's. A fight whose opponent is gone at the response is not counted: what the
  original reads then is not read.
- **The script natives** ([Fights: the script natives](#fights-the-script-natives)): IS_AUTO_FIGHTING waits for who
  fights for a creature to be kept after its fight (+0x579C outlives the fight).

### Watching a fight, the camera's side, not ported

- the arena's own altitude for the arenas a script makes (`GScript::GetArena` 0x6F4C36, not read): openblack's flight
  takes the land's height at the centre, which is right for the creature's arenas (altitude 0);
- g_game +0x250538 (fn_005D2990, the interface's fight state 0x10 for the fight music and sound filter), and the other
  readers of HasFight: 0x5D4B16, in sub_5D4AC0, the fight state's interface action (its pointer stored at [0xD180A8]
  by the InterfaceAction table's init, 0x5D0DA9): it leaves the state through `ResetActionState` (0x5D4BF5) as soon as
  the fight camera or fn_005D2990 fails, and its presses (+0x39 & 1 or & 2) clear the gesture buffer (g_game +0x25006C)
  and start the fight gestures 0x23 / 0x22 on the creature under the hand (sub_5D3EF0), else sub_5D2C40 / sub_5D2E60
  [V]; `HandStateHolding::Update` 0x5B5F61, which notes a fight camera in a local flag [V]; the draw fn_00456270 from 0x5CCCCC;
- the flags +0x4C..+0x4E (set by the turn, the tilt and the edge rotate; cleared each frame in modes 0 / 2), with no
  reader found;
- the mode seconds are not set to 0 by openblack's camera models outside the script camera (Creature Mode's, the
  temple's); which of the original's mode switches those models stand for is not read, so the orbit's ease time after
  them is not known to match;
- the arenas' radii in play, not measured; `GArena::IsAvailable` (vt +0x2C), read 2026-12-09: GArena keeps the base `GameThing::IsAvailable` 0x401810 (`xor eax, eax; mov al, [ecx+0xA]; not
  al; and eax, 1`: not flagged unavailable, bw1-decomp GameThing.h:366), asked with both fighters by the watch's start
  and its end (CameraModeNew3.cpp:1555, :2185, :2241), so the arena counts while it is not being deleted; openblack since 2026-12-09 asks it too: the watch keeps the
  arena's thing (`FightWatch::StartFight`'s arena) and gives the watch up once it is unavailable, its fighters set or
  not (`fight_orbit::WatchedArenaThere`, `DefaultWorldCameraModel::FightersThere`; tests
  `FightOrbit.AWatchedFightNeedsItsArenaAvailableAndBothFighters`, `WorldCameraFight.AnArenaNoLongerAvailableEndsTheWatch`);
- The in-view test at a fight's start measures from the camera as last drawn, its shake included, as the original's
  creature path does (since 2026-12-12, `DefaultWorldCameraModel::WantToQuitFight` from `Locator::camera`'s current
  origin, which carries the draw offset, where it took the model's own origin without the shake; test
  `WorldCameraFight.TheQuitTestMeasuresFromTheCameraAsDrawnWithItsShake`). Read 2026-12-12: `StartFight` 0x45A4D0
  measures from `LH3DTech::GetCameraPosition()`, `g_camera.pos` [0xEA1DB8] (CameraModeNew3.cpp:2091), which the camera
  mode's own `Update` writes (0x45D420, 0x45D489) besides `LH3DTech::UpdateCamera` (0x819A1C, 0x81A03F; the shake is
  added before them by `LH3DCameraChecker::AdjustCameraPosTarget`, called at 0x819A0B), and `StartFight` is called from
  that `Update` (0x45BCA1, 0x45E086) and from a creature's fight sub-state on its turn (`SubStateInitiateFight`
  0x50380A). Seen in the original (a run of the guide's fight lesson in Land 1, armed at
  `SubStateInitiateFight` 0x5036C0): the fight lesson's two `StartFight` calls both came from the creature's sub-state
  (returning to 0x50380F) on its turn, each reading the place the last `UpdateCamera` (0x819A1C) wrote; the camera
  mode's own writers did not run. (The run held the camera at a pose, so it had no shake to show.)
- 🔍 The camera mode's own calls of `StartFight` (a double click onto an arena, 0x45BCA1 and 0x45E086) were not
  reached in that run: which place they read, after or before the mode's own writes of the frame, is not seen;
  openblack's double click measures as before.
- the creature's own radius (LH3DCreature +0x5228) and so the orbit's distance: `ecs::object::GetRadius`, whose
  creature branch gives the body's radius at the drawn size ([The creature's radius](body.md#the-creatures-radius));
  a creature made without its body's measures keeps the generic mesh-box radius;
- a fighter's radius of 0 (no loaded mesh in openblack; the original's creatures always have a radius from
  `LH3DCreature::SetSize`), which openblack takes as the original does, IEEE floats under /fp:precise with no trapping
  (a `static_assert` on `is_iec559` beside the division). The original, at rB = 0, divides in floats without a crash,
  and only in frames with a zoom (the division is skipped when [esp+0xC8] == 0); without a zoom it watches on at the
  distance d + rA. With a zoom out the numerator is about 0.3 z > 0, so FD = +inf and FD > 40 ends the watch on that
  same frame (0x45E538), then FD is clamped to 40; with a zoom in FD = −inf, which does not end it (FD ≤ 0 → 0); and
  when the numerator rounds to exactly 0 (0.3 z lost against d + rA) FD = 0 / 0 = NaN, which compares false with 40
  (fcomp unordered, so no end) and then clamps to 0. rA = 0 is never divided by and the original watches on. Ours
  matches it: the end is the same `FD > 40`, and the clamps make the original's two comparisons in its order (not
  above 0 → 0, then below 40 or 40; not above the lower pitch → it, then below the upper or it), so not a number goes
  to 0 as there. Tests: `WorldCameraFight.ASecondFighterWithNoRadius…` (three),
  `FightOrbit.TheDistanceCountsTheSecondFightersRadii`.
