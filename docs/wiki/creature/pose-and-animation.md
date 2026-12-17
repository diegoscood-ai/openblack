# The creature's pose and animation

## Summary

The game's logic reads a creature's bones from a skeleton posed once a game turn, not from the frame being drawn. At
the end of each creature turn the body's clocks are set from the turn's whole milliseconds, its animation layers
(face, gesture, breath, body action, head) move on in whole ms, and the body is posed once in world space, leaned onto
the slope; the frame then draws a blend of the last two turn poses. A turn on the spot blends the species' spin
animations by the angle.

openblack poses the creature once a turn through `CreatureAnimationSystem::AdvanceTurn` and `PoseTurn`, with the
clocks, the layers' integer advances, the lean and the turn on the spot pinned to the oracle, and draws the blend of
the two turn poses. Some readers and tracks still take the frame's pose or float times; they are listed under
[What openblack does with the turn's pose](#what-openblack-does-with-the-turns-pose) and in [Pending](#pending).

## The original

#### Movement, body over time, spells, fights, throws

The creature's movement, its body over time, its spells, fights and throws are separate components in openblack (see
[openblack](#openblack)); the creature's sound actions per spell are 0x76..0x7E.

##### The turn on the spot

Read in v1.42 and pinned with the oracle. Two ways in reach the same `InitialiseTurning` 0x48B790: the walk's start
(`GetStartState` 0x483AB0, motion 4 when the route's next point is not within π/12, 0x8C7A08, of the heading and no
step fits) and the body action of state 0x23 (`StartTurningAction` 0x481160, refused while a body action plays; from
fn_004F00E0 = `StopMoving` + it, which the mind's turn-to-face sub-states call, `EndAnyActionsThenTurnToHeading` and
the creature room).

- `InitialiseTurning(target)` keeps the target at +0x4840 and takes the angle `angle_correct`(target − heading
  +0x84), a float: above 0 the spins 6, 7, 8 (+0x521C = 1), else 3, 4, 5 (+0x521C = 2) with the angle negated
  (`fcomp 0; test ah, 0x41`: 0 and a NaN go to 3, 4, 5). Without all three of the side's no blend is made (+0x5220 =
  0); a blend (0x38 bytes) is kept at +0x5220. +0x522C (the mirror) is set to 0.
- Below a quarter turn (1.5707964f [0x8C78D8], `test ah, 1`: a NaN counts as below) the first two are blended by
  angle × 0.63661975f ([0x8CF14C], a multiplication), else the last two by (angle − 1.5707964f) × 0.63661975f;
  neither the angle nor the weight is held anywhere. The blend is `CAnim::CAnim(a, frame, b, frame, w)` 0x85E9D0,
  whose length is `fistp`(float(float(len b − len a) × w) + len a): every step a float at the game's 24-bit
  precision, then to the nearest, halves to even (a NaN weight gives 0x80000000). The time +0x47D0 starts at 0.
- Each step `DoTheTurningBusiness` 0x48B970: with the blend its time goes on by the animation step +0x48BC and, at
  its length or beyond, the heading takes the target, the time is zeroed and the blend freed (it returns 1); without
  one, the heading becomes `angle_correct`(float(time × `angle_correct`(target − heading) / stand's length) + heading)
  with the time before the step, then the time goes on, the heading taking the target at the stand's length.
  The blended turn plays through `CheckSounds(4, from, to)`, which queues its sound events; they are played later with
  `LocalRand` (`UpdateTime` → `fn_004818D0` → `fn_004ED250`), the only draw a turn can make, and only if the turn
  animations carry sound events. There is no angular rate: a turn lasts one length of the (blended) animation,
  whatever its angle.
- The walk's turn (`UpdateMotion` 0x490C3A) sets off as soon as it returns 1 (`ProcessMoveStraight` with a route,
  else motion 0): `Heading = RequiredHeading`, state 6 and the walk's times at 0, and the walk runs in the same turn
  without judging the way again (bw1-decomp Creature3D.cpp, `UpdateMotion`). openblack: `TurnStep` returns that it set off,
  and `Walk` runs in the same turn (before, it judged the leg again, `BeginLeg`, and could turn a second time). The body action's turn ends only in `StateSwitch` (state 0x23, 0x485CBD), run before the step on
  each `UpdateTime`: |heading − target| (a float) not at least 1e-4 (the double [0x8C79D8], 1e-4f widened; a NaN
  counts as within) puts the heading on the target, `StateSet(0)` and frees the blend; so a turn whose spins have run
  out is over at the next step, and a turn already within 1e-4 at the first.
- Oracle (`InitialiseTurning` with `GetAnim`, `new` and the `CAnim` constructor stubbed, the constructor itself with
  fake animations of no frames, `StateSwitch` in state 0x23, `DoTheTurningBusiness` both ways): target 0x39561F77
  from 0 gives the weight 0x3908509B (a division by float(π/2) gives 0x3908509C); 1200 and 1701 ms blended by
  0x3F000001 give 1450 (1450.50003 is the float 1450.5); the heading 0 is not within 1e-4 of 0x38D1B717 and is of
  0x38D1B716.
- **The blend drawn** (bw1-decomp CAnim.cpp, the two-animation `CAnim::CAnim` 0x85E9D0; Creature3D.cpp,
  `DoTheTurningBusiness` and `UpdateMotion`'s state 5) ✅: the turn's and the step's blend is one animation, played
  alone (`CycleAnim[0]` = the blend, `CycleWeight[0]` = 1) through `CAnim::FillBuffer` 0x860E00 like any other. It
  takes the first's frame count and looping; its bones are every bone either moves, in the bones' order; a bone one
  side leaves alone takes the stand's first frame (`GetAnim(C_MOVE_STAND, 0)->frames[0]`, the same frame for both
  sides). Frame i of each (the second's read at the first's i) gives each bone's angles to `SetYXZMatrixOnly`, the
  two matrices are blended cell by cell, (b − a)·w + a in floats (0x85ED38..0x85EDF7), and `GetYXZ` 0x7FAB30 reads
  the blend back as angles; translations are blended the same way. So every bone of the drawn turn is a rotation
  again, at whatever angle the two spins are apart. Oracle (`SetYXZMatrixOnly` of each side, the blend in floats,
  `GetYXZ`): y 0x3FC90FDB and 0x40490FDB blended by 0.5 read back as y 0x4016CBE5 (three eighths of a turn).
- The step off (`UpdateMotion` 0x490960, state 5; bw1-decomp Creature3D.cpp, `UpdateMotion`) ✅: each turn, before the step moves on,
  the route's heading (the follower's +0x64040) is compared with the one kept at the last turn (`RequiredHeading`).
  More than 0.5235988 (30°) apart in that one turn ends the step: `Heading = RequiredHeading`, the position put back
  at the node's start, the step's blend freed and `GetStartState` again. Otherwise the change is added to the heading
  (`Heading = angle_correct(Heading + angle_correct(route − RequiredHeading))`) and kept; when the step's animation is
  over, `Heading = RequiredHeading` and the walk goes on in the same turn. There is no turn rate: the body turns with
  the step's own root, and its heading follows the route's turns as they come. openblack: `CreatureLocomotionSystem`'s
  `StepOff` with `creature_locomotion::StepHeadingFollowingRoute` (tests
  `CreatureLocomotion.AStepsHeadingFollowsTheRouteTurnByTurn` and
  `CreatureLocomotion.TheStepsHeadingAndTheWalksCornerWrapAsTheOriginal`). Both wraps are `angle_correct` 0x7FAAF0,
  once: above π less 2π, below −π plus 2π, otherwise the angle itself, which openblack has bit for bit as
  `affine::WrapAngle` (oracle 2026-10-28: −6.1 − 3 gives 0x3E3B9500, 3.1 + that gives −3, 0x3F060A92 stays); until
  2026-10-28 the sum used an fmod wrap that rounds an angle already in range (0.15 came out 0x3E199990, and a turn
  of exactly 0.5235988 in one turn ended the step). Before, it kept the heading of the step's start and
  ended the step on 30° counted from that start, back at the start's heading: in one turn the body lost whatever the
  step's root had turned, up to 180°, and the drawn body's blend between turns (`PrepareForDrawing`, below) drew it
  flattened, and kept the place it had reached; the step given up now also puts the follower back at the node's start
  (`RouteFollower::BackToNodeStart`).
- The step off a turn behind its follower ✅: state 5 reads the follower's heading before it moves the follower this
  turn, and while the step goes on it puts the creature where the follower is (`SetPos` of +0x6402C, the follower's
  position after the last turn's `MoveAlongRoute`), then sets the follower's speed to the step's move × 10 and calls
  `MoveAlongRoute` (bw1-decomp Creature3D.cpp, `UpdateMotion`'s state 5). So through a step the creature stands a
  turn behind its follower, and its heading follows the route's heading of the turn before; the step given up is decided
  before the follower moves that turn, and a follower that came to the route's end is seen the turn after (no route:
  `Heading = RequiredHeading`, state 0). openblack: `StepOff` in that order since 2026-10-28 (test
  `CreatureLocomotionSystemTest.SteppingOffItIsATurnBehindItsFollower`); before, it moved the follower first and put the
  creature where the follower got to, a turn ahead of the original, and tested the route's heading after the move.
- The step's end ✅: state 5 tests `CycleTime + IntTimeInc >= Duration` (whole ms) before the step moves on that turn
  (0x490E58..0x490E7B). Over, it sets `Heading = RequiredHeading`, takes up the walk at `Duration × t` after a right
  step (+0x521C = 2) or `(t − 0.5) × Duration` after a left one, t = `CycleTime / Duration` of the step as a float,
  each product cut to whole ms (`__ftol`, 0x490E87..0x490EC3), sets `CurrentSpeed = WalkSpeed`, frees the step's blend
  and runs `ProcessMoveStraight` in that same turn, which accelerates the follower from the speed the step last gave it
  (its move × 10) and overwrites `CurrentSpeed` with it. The step given up sets the follower's speed and `CurrentSpeed`
  to 0. openblack: `StepOff` returns that it is over and `Walk` runs in the same turn, from the step's speed, with
  `creature_locomotion::WalkTimeAfterStep`, since 2026-10-28 (tests
  `CreatureLocomotion.AfterAStepTheWalkIsTakenUpByHowFarThroughTheStepItWas`,
  `CreatureLocomotionSystemTest.AStepOffOverWalksOnInTheSameTurn`); before, the step moved its last part and the walk
  began the next turn at the walking speed, its walk time where the last walk had left it. Not read: how the original's
  walk advance treats a negative walk time (a left step over before its half; openblack loops it round).
- The step's move each turn ✅ (`UpdateMotion` 0x490F59..0x49111B; bw1-decomp Creature3D.cpp): the step's
  blend (`CAnim::CAnim` 0x85E9D0) lasts `fistp`(float(float(len b − len a) × w) + len a) whole ms, halves to even, and
  moves by the two moves blended part by part and rescaled to the two strides blended
  ([routes](../beings/routes.md#the-creatures-walk-on-the-follower)). Each turn k = float(`IntTimeInc` × Size2 +0x94) /
  that length (`fidiv`); the move is k × each part, its height set to 0, turned by the yaw +0x84 (x' = cos × x − sin ×
  z, z' = sin × x + cos × z; the cosine stored as a float, the sine kept on the FPU), and the follower's speed +0x64034
  is √((x'² + z'²) + 0) × 10 ([0x8AB414]) before `MoveAlongRoute`, every step a float. Oracle 2026-10-29 (entered at
  0x490F59 on a fake body, `SetPos`, `IsDestinationValidForCreature` and `MoveAlongRoute` stubbed): the move
  0x3F76D5FB 0x3D03C906 0xC00D2213 over 1074 ms at a scale of 1.3, 100 ms and the yaw 0.7 gives 0x403A728B; at 2.6
  and the yaw 0, 0x40BA728A. openblack: `creature_locomotion::BlendedLength`, `BlendedMove` and `StepFollowerSpeed`
  in `StepOff` since 2026-10-29 (tests `CreatureLocomotion.AStepsBlendLastsItsTwoLengthsBlendedToTheNearestMillisecond`,
  `EachTurnAStepOffGivesItsFollowerTheSpeedOfThatTurnsShareOfItsMoveAsTheOriginal`); before, the step lasted its two
  lengths blended as a float, moved by its two flat moves blended and not rescaled, and set the follower's speed from
  that distance over the turn's seconds.

- The start (`GetStartState` 0x483AB0, bw1-decomp Creature3D.cpp) ✅: without its side's three step
  animations it always turns on the spot (`InitialiseTurning`, state 4); with them, too close for a step, it walks
  straight on within 0.2617994 (15°) and turns otherwise. A turn to face (`InitialiseTurning`) has no shortcut: any
  angle turns through the spins. openblack: `creature_locomotion::ChooseStart` and `TurnToFace` (test
  `CreatureLocomotion.StartsByStepWalkOrTurn`); before, both put the heading on the way at once within 15°, in one
  turn.
- What the start aims at ✅: every caller of `GetStartState` on the way (the start from standing, `UpdateMotion`
  0x490960 state 0; the step given up, state 5; the corner, `ProcessMoveStraight` 0x491180 at 0x491532..0x491575)
  passes the creature's position and that position plus (sin h, −cos h) × L, h the follower's heading where it is
  (+0x64040) and L the whole length of its node (`RouteNode::GetLength`, at least 0.01 at 0x8C5840): each product
  rounded once (x87 at 24 bits), then added to the position. `GetStartState` takes `RequiredHeading =
  heading_from_direction_vector` 0x7FAA50 of the difference, its side, the distance against the step strides and the
  walk-on angle from it (0x491538..0x491564: `fsin` / `fcos` of the heading, `fmul` by L, `fchs` for z, `fadd` the
  place). openblack: `creature_locomotion::RouteStartTarget` (since 2026-11-24 on `game_math::x87`'s sine and cosine,
  as are `SlopePoint` and `StepFollowerSpeed`; the runtime's double ones gave the same bits in 3000 random cases on
  the oracle; test `CreatureLocomotion.AWalksStartTargetIsTheFpusSineAndCosineRoundedOnce`) and `HeadingFromDirection` in
  `CreatureLocomotionSystem`'s `BeginLeg`, with `RouteFollower::GetCurrentNodeLength` and the one wrap
  `affine::WrapAngle`, since 2026-10-28; before, it aimed at the end of the first node not where it stood (the route's
  next point) with `std::atan2` and an fmod wrap, so a restart on an arc aimed at the arc's end, not along its
  tangent, and the stride test measured the way to that point (⚠️ approximate the sine and cosine are taken in
  double, the original's in 80 bits; they may differ in the last bit of a product). Test
  `CreatureLocomotion.AWalkSetsOffAlongTheRoutesHeadingForTheWholeNode`.
- The walk (`ProcessMoveStraight` 0x491180, bw1-decomp Creature3D.cpp) ✅: each turn the heading is the
  follower's own (+0x64040: its straight's way, or the tangent round an arc), with no turn rate. A heading 30° or
  more from the last one stops it: speed 0, and on a node it has just come on to the follower goes back to that
  node's start (+0x64038 = 0, `FillPosAndHeading`), where it sets off again (`GetStartState`). openblack:
  `CreatureLocomotionSystem`'s `AdvanceAlongRoute` takes the follower's heading (`RouteFollower::GetHeading`, the
  other way round) and the corner puts the follower back with `RouteFollower::BackToNodeStart`; before, the heading
  was the way of the step's chord, half a step behind the tangent, and the corner kept the place reached. The corner
  test is `creature_locomotion::MeetsCorner`, with the original's one wrap (`affine::WrapAngle`) since 2026-10-28.

##### The hands' start after a walk

✅ Read in bw1-decomp (`Creature3D.cpp`: `StartBlendedAction`, `IsPerformingBodyAction`) and the v1.42 exe (xref
notes on 0x4FF9F0 and 0x502830). `Creature::ProcessState` runs `ProcessSubAction` (0x4737B0) before the 3D
creature's `UpdateTime` (vt+0x14, 0x473939), whose `StateAction` walks and, at the arrival (`DoMovingAction`), puts
the body's state (+0x4994) back to 0.

- The pick-up's sub-action (0x4FF9F0, state 0xE) and the knock-down's (0x502830, state 0x10) ask
  `GetBlendedActionStatus` each turn: in reach they call `StartBlendedAction` (0x4FFD03, 0x502AE8), which refuses
  while `IsPerformingBodyAction` (state not 0), and the sub-action then waits (returns 0); out of reach they walk
  (0x47A880).
- ✅ The pick-up's sub-action (bw1-decomp CreatureSubActions.cpp, `SubStateInitiatePickUpParameter`; its four
  `SetNavigationBlockedFlag` calls 0x4FFA44, 0x4FFB14, 0x4FFB92, 0x4FFC3C) runs every turn, the walk's included: a thing
  no longer available fails it with nothing else; one the creature can't pick up (`CanBePickedUpByCreature`), out of
  the map (but a ball), whose walk is refused (`StartMovingToPoint` 0 or 2) or whose 3D pick-up fails marks the belief
  navigation-blocked and ends the action unsuccessfully. openblack: `CreatureObjectActionSystem` fails such a pick-up
  with `creature_object_actions::Failure::NoWay` (at its start, on every turn of its walk, and on a refused walk) and
  the mind marks the thing (`creature_object_actions::LeavesThingAlone`, `CreatureMindSystem::ProcessTurn`; test
  `CreatureObjectActionSystemTest.APickUpOfAThingItCantPickUpFindsNoWayToIt`), refitted from raffclar's 9943c0b03.
- ✅ No limit to the walks up to a thing. Neither sub-action counts its walks: out of reach it walks again every turn
  it stands, until the thing is in reach or the action fails. Their "3D pick-up failed" / "3dstomping failed" is never
  reached: `LH3DCreature::GetBlendedActionStatus` (0x485F40) answers only 0 (in reach, 0x485FDD) or 1 (walk to the
  point, 0x48614D). openblack: `CreatureObjectActionSystem` walks again with no limit
  (`creature_object_actions::NextApproachStep`, test `CreatureObjectActions.AWalkUpToAThingGoesOnUntilTheThingIsInReach`),
  refitted from raffclar's 5061f582b and 8c7b71e40; before, it gave up as "couldn't get in reach" after four walks or
  turns. Standing nearer than it reaches at most, it no longer walks: it sets about the action at once, its turn
  inside it (`ApproachStep::TurnThenBegin`; below).
- ✅ The stomp's sub-action (bw1-decomp CreatureSubActions.cpp, `SubStateInitiateStomp`; v1.42 0x502830, its four
  `SetNavigationBlockedFlag` calls and the strings "Stopping stomping cos object isn't in the map", "... cos navigation
  failed", "Stopping cos 3dstomping failed") runs every turn, the walk's included, the same way: a thing out of the map
  (`IsObjectInMap`, vt +0x178), a refused walk (`StartMovingToPoint` 0 or 2) or a failed 3D stomp marks the belief
  navigation-blocked and ends the action unsuccessfully; unlike the pick-up it has no availability test. Both, before the reach, ask `Creature::CanSeeAnObject` 0x477370 (within 10 m of the body, by `fsqrt`, or within 50 times the thing's height): out of sight they walk to the belief's place to within twice the two radii (`(object->Get2DRadius() + Get2DRadius()) * 2`) every turn; openblack since 2026-11-21: `SeesThing` and `WalkToWhereItSawIt` in `CreatureObjectActionSystem` (test `CreatureObjectActionSystemTest.OutOfItsSightItWalksToWhereItSawTheThingNotUpToItsReach`). openblack:
  `CreatureObjectActionSystem` fails a stomp of a thing out of the map (`ecs::map_cells::IsObjectInMap`, at its start
  and on every turn of its walk) and a refused walk with `Failure::NoWay`, and the mind marks the thing
  (`LeavesThingAlone` takes the action's kind: a pick-up or a stomp; test
  `CreatureObjectActionSystemTest.AStompOfAThingOutOfTheMapFindsNoWayToIt`), refitted from raffclar's 974e5d432. The
  kick's own step (KICK_OBJECT, sub_507CE0) fails with no mark; its walk is the go-near step before it, which marks
  the thing when it finds no way ([going near](casting.md#going-near-backing-off-and-turning)).
- So a walk that ends in a turn's `UpdateTime` leaves the state 0 only after that turn's `ProcessSubAction`: the
  pick-up or knock-down starts in the next turn. The turn to face the thing is not a separate state: it is played
  inside 0xE / 0x10 (`TurningCompleted`, `InitialiseTurning`), as the throw's (0xD) and the point's (8, 9), so the
  clip follows it with no turn between.
- ✅ The pick-up's four corners are where the right hand grasps, not the hand bone (2026-11-16): `ValidatePickUpPositions`
  (bw1-decomp CreatureMorph.cpp:1184) fills each with `LH3DAnim::GetGraspPoint` 0x83A0E0, the mean of the ends of the
  skeleton under the hand bone (`AddUpRecursive`), at the pick-up time; the blow's corners are the right foot's own
  matrix (`ValidateDestructionPositions`). openblack measured both at the bone, so a pick-up reached a hand's length
  short and a thing just within the game's reach could fail once turned ("it couldn't get in reach": the ape's Hurl of
  the trainer in The Creature's Learning's punishment lesson, whose cut scene then waits on her flight for ever). Now
  the pick-up's corners are the grasp (`CreatureAnimationSystem::GraspInAnimation`, `creature_turn_pose::LeafMean`, in
  `MeasureReach`); test `CreatureObjectActionSystemTest.APickUpReachesFromWhereTheHandGraspsNotFromTheHandBone`.
- ✅ In reach (`GetBlendedActionStatus` 0x485F40 answers 0) is, standing, the thing nearer along the ground than
  `CalculateMaximumActionRange` (0x485DF0: the corners weighted −0.39999998, −0.39999998, 0.9, 0.9, length in all
  three directions) or in the blend's reach (`IsInRangeImmediately` 0x486160: its factors within (−0.5, 1.5),
  (−0.5, 1.5), (−0.8, 1.8)); while walking, nearer than `CalculateAverageActionRange`. `StartBlendedAction` turns the
  body only when the thing is out of the blend: by `IsInRangeImmediately`'s heading, the heading to the thing less
  that of the middle of the reach on the side nearer the thing (that side kept for the blend). Once turned,
  `DoBlendedAction` 0x48BCC0 reaches with that side, and a thing out of the blend then fails the action (status 2,
  the sub-action's abort). openblack (`CreatureObjectActionSystem`, `Approach`, 2026-11-14): standing nearer than
  `creature_reach::MaxReach3D`, the action is set about at once, turning first when out of the blend
  (`CreatureObjectAction::turningToIt`, the side in `mirrored`), and fails if still out of the blend once turned;
  test `CreatureObjectActionSystemTest.NearerThanItReachesItTurnsAsItSetsAboutTheBlowAndWalksNowhere`. Before, a
  step of its own turned once after each walk when within half the distance to the middle of the reach, and judged
  again ([not in the original](../project/not-in-the-original.md#creatureobject_actions)). While walking
  (`MoveState` 1) the answer 0 starts nothing, as `StartBlendedAction` refuses a body that is not standing
  (`IsPerformingBodyAction`, state not 0): it only keeps the walk as it is; the answer 1 aims the walk afresh at the
  thing (`StartMovingToPoint` keeps a walk whose new point is within 0.1 of its old one). openblack (2026-11-14):
  `ReaimWalk` in `CreatureObjectActionSystem` (a point within 0.1 of `CreatureObjectAction::walkPoint` keeps the
  walk), each turn of the walk unless the thing is nearer than
  `creature_reach::AverageReach` (the corners' mean depth, as `CalculateAverageActionRange`); tests
  `CreatureObjectActionSystemTest.WalkingUpToAThingItAimsItsWalkAtWhereTheThingIsUntilItIsNearerThanItsAverageReach`,
  `CreatureReach.TheAverageReachIsHowFarAheadTheCornersAreOnAverage`. Not ported: the moving living thing's
  predicted place (`AddToVectorOfMovingLiving` 0x47F3A0: its place plus its speed (+0x5A × 100 / 0x10000 a second,
  only above 0.1) times the time along its game angle; the walk's time from the run speed, the creature's size and
  acceleration, worked out twice); openblack aims at where the thing is now. The weights are the
  exe's (the back pair's 0xBECCCCCC, one ulp short of 0.4), each scaled before it takes its corner and the corners
  added in order, as the original (`creature_reach::MaxReach3D`, also the pick-up test's reach; test
  `CreatureReach.TheBackPairWeighsAHairShortOfFourTenths`; 2026-11-14).
- ✅ The blend's weights (`DoBlendedAction` 0x48BCC0, bw1-decomp `Creature3D.cpp:5568`, its weights at lines 77..80):
  from `GetMultipliers`' three factors, back left (1 − depth)(1 − across the back), back right (1 − depth) × across
  the back, front left depth × (1 − across the front), front right depth × across the front, on the destruction
  animations 116, 115, 114 and 113 (or the pick-up's 84..81) in that corner order. openblack: `creature_reach::Solve`,
  set by `CreatureObjectActionSystem`'s approach; test
  `CreatureObjectActionSystemTest.InReachTheBlowPlaysTheFourStrikingAnimationsBlendedByWhereTheThingLies` (halfway
  across, a quarter of the way to the front: 0.375, 0.375, 0.125, 0.125).
- ✅ The walk up to the thing: out of reach, both sub-actions walk with `StartMovingToPoint(belief, pos,
  CalculateMaximumActionRange, 0)` (bw1-decomp CreatureSubActions.cpp, case 1; `Creature::StartMovingToPoint` makes a
  far distance of 0 or less 0.01): no near distance and the furthest reach as far, so by the walk's two distances
  (below) the walk goes right up to the thing's point. openblack (2026-11-14): `MoveTo(thing, Walk, 0,
  creature_object_actions::WalkUpToWithin(maxReach))`; before, 0.6 to 1.0 of the distance to the middle of the reach,
  openblack's own. Tests `CreatureObjectActions.AWalkUpToAThingGoesOnUntilTheThingIsInReach`,
  `CreatureObjectActionSystemTest.NearerThanItReachesItTurnsAsItSetsAboutTheBlowAndWalksNowhere`.
- ✅ A walk the body can't start now is asked again. `LH3DCreature::StartMovingToPoint` (0x483FE0, bw1-decomp
  Creature3D.cpp:2164) answers 1 for a body neither standing nor walking (`IsMovingOrStanding`), one held in the hand
  or a species without its walk or run, 0 only for a point where the creature can't stand (`IsDestinationValid`);
  both sub-actions fail only on 0 or 2, so on 1 they go on and walk again on the next turn. openblack until
  2026-11-14 failed the action as "navigation failed" on any walk that did not start (`MoveResult::Busy` included);
  now `ReaimWalk` and `Approach` fail it only on `MoveResult::InvalidDestination`, and a busy walk keeps the walk's
  aim as it was (`creature_cast_moves::WalkStartOf`, refitted from raffclar's 5061f582b; test
  `CreatureCastMoves.AWalkToAThingFailsOnlyWhereItCannotStand`).
- ✅ A thing in reach too high to pick up. When `GetBlendedActionStatus` answers 0 (in reach, standing or walking),
  the pick-up's sub-action first takes `height = fabs(object->Pos.altitude − Pos.altitude)` (the two heights above
  the ground, `MapCoords` +8) and fails, with no mark on the belief and no `FinishActionUnsuccessfully`, when
  `object->Pos.GetDistance(Pos) < height && height > 5.0` (`MapCoords::GetDistance` 0x605CD0, the game's 2D metres;
  the float 5 at 0x8AB6E4, compared at 0x4FFCE2; bw1-decomp CreatureSubActions.cpp:168-172), before
  `StartBlendedAction`; the stomp has no such test. openblack until 2026-11-14 had none; now `Approach` (standing
  in reach, before the turn or the reach) and `ReaimWalk` (nearer than the average reach as it walks) fail the
  pick-up as "it is too high" (`creature_object_actions::TooHighToPickUp`, the heights from `map_coords::FromWorld`,
  the distance `game_math::GetDistanceInMetres`; refitted from raffclar's 5061f582b; test
  `CreatureObjectActions.AThingInReachHighAboveItAndNearerThanItIsHighIsTooHighToPickUp`).
- The walk begins in the turn it is asked. 0x47A880 calls `StartMovingToPoint` 0x483FE0 (bw1-decomp: the follower's
  `SetDest`, `MoveState` 1 and +0x519C = 1 when it was not walking) from `ProcessSubAction`; the same turn's
  `UpdateTime` → `StateAction` (state 1) → `DoMovingAction` then runs the route's first `GameTurnUpdate` (with the
  encounter callback, as +0x519C is set) and `UpdateMotion`.
- ✅ The walk's two distances: `StartMovingToPoint` makes min = min(near, distance − 0.05) and max = max(far, min +
  0.001), and calls `RPFollow::SetDest(dest, min, max, navRadius, maxLength)` (the pushes at 0x4841C3..0x4841DC;
  bw1-decomp Creature3D.cpp, `StartMovingToPoint`). The follower hands them on as `RPlan::SetDest(dest, r = min, near = max)`
  (0x863B70 → 0x86E250): the route's last leg is cut short by r (+0.005, 0x83BB60), and max is only how near a way
  round an obstacle must come to count as found. Nothing else stops the walk by its distance to the point, so a
  walk with min 0 (a script's move to a point) ends on the point. openblack: `CreatureLocomotionSystem::StartMove`
  passes (min, max) in that order since 2026-10-28 (before, swapped, every walk stopped at its max); tests
  `CreatureLocomotionSystemTest.AWalkWithNoInsideGoesRightUpToThePointWhateverItsOutside`, `AWalkStopsAtTheRingsInside`.
- ✅ Before that, the creature's point walk (`Creature::StartMovingToPoint` 0x47A880, 0x47A912..0x47A927 with 0.01 at
  [0x8C5840]; bw1-decomp Creature.cpp, `StartMovingToPoint`) puts its far distance 0.01 beyond its near one whenever
  the caller's far distance is not beyond it. openblack: `CreatureLocomotionSystem::MoveToPoint` since 2026-12-01 (before,
  only some callers added it, and a ring asked as 0 to 0 ended within 0.001); test
  `CreatureLocomotionSystemTest.APointWalksFarEdgeLiesAHundredthBeyondItsNearOneWhenAskedNoFurther`.
- ✅ The 22 callers of the point walk, compared 2026-12-01 with openblack's actions (the pick-up, the stomp, the move to
  a position, the two runs away, the walks to throw and to throw at, following the camera and the hand, the dance, the
  walk to the arena and the walk away from a thing): 16 pass the same near and far distances; the two in the approach
  sub-action (0x5032A1, 0x5033F5) and the one in the dance during editing (0x5046B0) are never reached in the original
  (no callers); open: the two in the go-near sub-action for a thing that is not an object (0x50593B, 0x505AA2: near 0,
  far twice its own 2D radius plus the distance), which openblack's go-near never takes (it always walks the object's
  ring), as long as it is not known whether a go-near step is ever given such a thing.
- ✅ The walk's last argument, 2 ([0x8CC568]) × distance + 5000 ([0x8CC56C]) from 0x47A880 and 0x47A7A0, is the
  longest route the follower's plans may take (RPFollow +0x64084, every RPlan's `maxLength`), not a planning time
  limit; the follower's search turns, its plan ends and the give-up (`CantFindRoute`) are on
  [the creature's walk on the follower](../beings/routes.md#the-creatures-walk-on-the-follower). openblack: as the
  original (the next point).
- ✅ The route's longest length. The moves to a point and to an object (0x47A880, 0x47A7A0) pass 2 × the distance
  + 5000 (the floats at 0x8CC568 / 0x8CC56C) as `StartMovingToPoint`'s last argument, which `RPFollow::SetDest` keeps
  (+0x64084) and hands to every plan as its max length (`RPlan::SetDest`'s maxLength, the visited points' limit). It
  is not a time: neither the creature (`DoMovingAction`) nor the follower gives a plan up on time; a plan ends found
  or failed. openblack: `creature_locomotion::MaxRouteLength` since 2026-10-28; before, it took the number for a
  planning time limit in milliseconds and capped the plan at 5 × (distance + 1), so a way round longer than that was
  no way there (fork issue #212). Test
  `CreatureLocomotionSystemTest.AWayRoundManyTimesLongerThanTheWayThereIsStillAWayThere`.
- ✅ The plan's ends. The follower's done callback (`LH3DCreature::FollowerCallbackFunction` 0x47F1F0) acts on ends 0
  (the destination inside an obstacle, nothing left to plan) and 3 (a failed plan, nothing left to plan) only, with
  `Creature::CantFindRoute`; it ignores 1 (a failed plan whose newer destination the follower plans at once,
  `fn_008641F0` 0x86423D..0x864284) and 2, and the walk goes on with that plan. openblack:
  `creature_locomotion::PlanningOutcome`; since 2026-10-28 end 1 waits for the newer plan (before, it stopped the
  walk) and end 0 is no way there, the walk given up where it stands (before, it was taken as a route ready). Ends 0
  and 3 then give up what the creature was doing and play the Refusal (`CantFindRoute`, since 2026-10-28; see
  [the creature's sounds](../audio/creature-and-interface-sounds.md#the-creatures-sounds-in-openblack)). Test `CreatureLocomotion.ThePlanningEndsReadyWithARouteFailedWithNoWayThereAndWaitsOtherwise`.
- ✅ A new point while on its way. `StartMovingToPoint` takes two ways by the 3D creature's `MoveState`
  (bw1-decomp Creature3D.cpp, `StartMovingToPoint`). Standing, it puts the creature back where it can stand, calls `RPFollow::SetPos`
  and marks the walk's first search. Already moving (from the follower's `SetDest` until the walk ends: waiting for
  the route, turning, stepping off or walking), it returns at once for a point within 0.1 of the follower's
  destination, and otherwise only calls `SetDest` on the same follower, which plans the new point now when it moved
  by more than half the way left, else after the plan under way (`SetDest` cases 2 / 4), or re-plans the route ahead
  (case 3). openblack: `CreatureLocomotionSystem::StartMove` since 2026-10-28, for every moving motion with a follower
  that is not idle; before, only a creature walking its route kept its follower, and one waiting for its route,
  turning or stepping off was given a fresh follower and planned again from where it stood, its fidget timer reset.
  Test `CreatureLocomotionSystemTest.SentElsewhereWhileItsRouteIsPlannedTheSameFollowerTakesTheNewPoint`.
- ✅ A walk from standing starts afresh. `RPFollow::SetPos` 0x863B00, which `StartMovingToPoint` calls when the
  creature is not moving, drops the route and every plan (fn_00863A80), empties the obstacle grid
  (`RPHolder::Empty`), takes the nav radius as its margin, puts the follower and the next plan's start on the
  creature, and sets the state to 1 with no pending destination and no speed. So no obstacle seen by an earlier walk
  is known: every square is filled again as the new search reads it. openblack: `StartMove` makes a fresh follower for
  every walk from standing since 2026-10-28; before, an idle follower was kept with the squares it had filled, so a
  thing that came or went since its last walk was missed there. Test
  `CreatureLocomotionSystemTest.AWalkFromStandingKnowsNoObstacleFromAnEarlierWalk`.
- ✅ The search turns. The creature's follower is set up with 16 search turns a game turn (the constructors
  0x47F490 / 0x47F770 pass +0x571C = 0x10 to `RPFollow::Init`). A walk from standing sets +0x519C
  (`StartMovingToPoint`, unless the creature is marked trapped), and the next `DoMovingAction` 0x48D2A0 runs that
  walk's first `GameTurnUpdate` with the encounter callback as the obstacle hook and 256 turns, then clears it; every
  other update passes no hook (its 0x80 is then unused: the follower takes its own count, Init's 16 until
  `Living::ProcessLiving` 0x5EC810 writes each turn's share of 32, [routes](../beings/routes.md#the-creatures-walk-on-the-follower)). With the hook a plan that
  fails is given up as trapped when the destination is farther than the worst cost the search turned back
  (`RPFollow::Update`), and then the creature stands, its follower reset (`SetPos`), and `TrappedInEnclosedSpace`
  0x47D9A0 may force a plan to clear one of the things met. A walk sent while moving clears +0x519C. openblack:
  `creature_locomotion::k_SearchTurnsPerUpdate` / `k_FirstSearchTurns` and `CreatureLocomotion::firstSearch` since
  2026-10-28 (before, 64 turns every update and never a hook), and the turn's share (`ShareSearchTurns`,
  `CreatureLocomotion::searchTurns`); a trapped give-up stands the walk with no refusal.
  Test `CreatureLocomotionSystemTest.AWalksFirstSearchRunsLongerNotingWhatItMeetsAndTheOthersRunTheFollowersOwn`.
- ⚠️ **Shut in** (since 2026-11-14, refitted from raffclar's PR 559). The encounter callback
  (`FollowerCallbackObjectEncountered`, bw1-decomp Creature3D.cpp) keeps at most 16 things, no repeats, only those
  `FindSuitableActionToRemoveObstacle` 0x47DAA0 has an action for, the count emptied as the first search starts. On
  the trapped give-up `DoMovingAction` (Creature3D.cpp:6085-6098) stands the creature, resets its follower, sets the
  kept point `ForcedActionPos` to the follower's destination at height 0, then `Creature::TrappedInEnclosedSpace`
  0x47D9A0: nothing when already trapped or nothing was met; else `GameRand(4)`, 0 picking among all met, else among
  the first min(n, 3), a second `GameRand` for the index; the belief about the thing is added; with an action
  (none for a citadel heart, a built storage pit (`StoragePit::IsStoragePit` = `IsBuilt`) or a town centre; 0x107
  ThrowAround if it can pick it up, 0xEC Kick if it can kick it, else the first of the 42 magic types it knows whose
  mimicking action is not 0 and whose desire (decomp +0x50, the info file's +0x40) is 2, anger), the plan is forced
  (ObeyPlayer, priority 1, by its player, ending what it does), Commanded set and the kept action
  `GoToLastSpecifiedPos` 0x50A7E0; Trapped is set either way. The kept action, run when it is next free to choose:
  d = max(GetHeight, 8) (`fcomp`, a NaN kept), a forced ObeyPlayer MoveToPos plan about itself with one move-to-pos
  sub-action to the kept point within d, looking where it goes, Commanded set. Trapped is cleared by
  `StopWhatIAmDoing` (Creature.cpp:1351, so by every forced plan through `FinishActionUnsuccessfully`, the kept walk's
  included) and at creation; while set, `GetNavRadius` (Creature3D.cpp:811) is the plain body radius,
  `StartMovingToPoint` (Creature3D.cpp:2192) sets no first search, the confinement walk-back (Creature.cpp:250) and
  `LeashMakesCreatureMoveToHand` 0x4CE8E0 (CreatureLeash.cpp:248) do nothing. openblack: the callback is
  `MetObstacle` (`CreatureLocomotion::met`, `creature_clear_way::MayNote`), the action
  `CreatureMindSystem::ActionToClear` (`creature_clear_way::ClearingAction`), the give-up `StepPlanning` reporting
  the destination and the end of the creature's locomotion turn calling `CreatureMindSystem::ShutIn`
  (`creature_clear_way::Choose`), the kept action `AfterFeedback::WalkToKeptPoint` (`WalkToKeptPoint`,
  `creature_clear_way::WalkOn`), the mark `CreatureMindState::trapped` (cleared by `Abandon` and
  `StopWhatItWasDoing`; read by `ecs::object::GetNavRadius`, `StartMove`'s first search and the leash's
  `WalkBackCheck::clearingWay`). The leash's move-to-hand has no port to gate: its one caller is a packet no running
  path sends ([leash-rope.md](leash-rope.md)). Met in play 2026-12-04 (Land 4 quest runs of The Defending Ogres,
  testbed, refs/story/evidence/gremlins_raid_1204/): a gremlin the script makes within 15 of the standing Sleg starts
  inside his circle; each walk's first search gives up, the mind forces a Kick on Sleg (the original's choice too:
  `Object::CanBeKickedByCreature` is true for any creature), the kick's walk to him finds no route ("failed", 15.03
  away) and its agenda is empty two turns later, and the gremlin stands until the script's next move, every 150 turns
  for the whole run. In the original a plan that ends clears Commanded (`ConsiderDecision`, CreaturePlan.cpp:85) and
  the next choice runs the kept `GoToLastSpecifiedPos` (CreaturePlan.cpp:226). Two possible differences, to read, not
  accepted: (a) openblack's kept walk on never runs after the failed kick (no step in the 148 turns after it); (b)
  openblack's walk to a creature it acts on counts that creature as an obstacle (not read: whether the original's
  kick sub-actions or its route plan leave the walk's own target out). Not read: whether a
  save writes the mark (openblack saves none). Tests `CreatureClearWay.*`,
  `CreatureMindSystemTest.AShutInWalkKeepsItsPointAndStoppingEndsIt`.
- The actions on what is held or on the thing in front of it wait the same way. Their sub-actions return 0 (go on
  next turn) while `IsPerformingBodyAction` and start once the body stands: the remove action of the sub-action's
  animation (0x5001F0 → `StartObjectRemoveAction` 0x484E60; 1, failed, with nothing held), the eating (0x5002B0, the
  test first, then `StartObjectRemoveAction(0x60)`), the keep (0x500860 → `StartObjectKeepAction` 0x484C80), the kick
  (0x507CE0, the test first → `StartKickingAction` 0x480C00) and the take from the hand (0x506CF0, the test first →
  `StartPickUpFromHandAction` 0x480FC0). Each start itself refuses while the body is busy (bw1-decomp
  `Creature3D.cpp`), so none of them stops a walk or an action of the body's own.
- The hand's gift while the take waits. The take's state (0xF, `IsPickingUpFromHand` 0x481030) begins only when
  `StartPickUpFromHandAction` is let start, and the call-off packet (`GPacket::ProcessPacket`, 0x63DAAD..0x63DB28)
  finishes the creature's action unsuccessfully (0x63DAE7), a waiting sub-action with it, unless the action is
  `CREATURE_TAKE_OBJECT_FROM_HAND` (142, +0xF60) at its sub-state `PICK_UP_FROM_HAND` (0x56) with the thing already
  held (physical +0x28); it clears +0x48CC only while the take's state plays (0x63DAF7), then ends the hand's give
  (`CHand::EndGiveToCreature` 0x46C0B0). The abort runs only with sub-actions under way (mind +0xFBC above 0,
  0x63DAA9), and the held-already exception skips both the abort and the clear (0x63DADA → 0x63DB0A).
- The call-off while the take plays. +0x48CC is the 3D body's action object (`ActionObject`), which
  `StartPickUpFromHandAction` sets to the hand's thing (0x480FFA). While the take's state plays only
  `DoPickupFromHandAction` reads it (0x487B8A), at the take moment: set, the thing is taken; cleared, the body stands
  there (`StateSet(0)` and `DoAppropriateAction`, 0x487BA0..0x487BAA), nothing taken, the clip cut at its moment. Its
  other readers are other states' (`DoBlendedAction`, `DoKickingAction`, the catch's, `UpdateLook` only in states 0x13
  and 0x14) and `UpdateTime`, which clears it when the thing is no longer valid (0x482536..0x482549). Nothing else
  stops the take's clip: the abort's `StopWhatIAmDoing` ends the body's actions through `EndAnyActions` 0x48F710
  (dance, fight, static action, pointing and walking, not state 0xF), and the take's sub-action row has no abort
  (row +0x80 = 0, written at 0x4FC85C). So a call-off before the moment lets the reach play on to it and close on
  nothing; after the moment the thing is already taken and +0x48CC already 0.
- A second request while the hands play. The hands' clips are the 3D body's own states, run by `UpdateTime`
  whatever sub-action asked for them: the blended pick-up takes hold at its moment in `DoBlendedAction` (bw1-decomp
  `Creature3D.cpp`, `ObjectActionStatus` 3 once `CycleTime[0]` reaches `PickUpTime`), and the state goes back to 0 only
  at its clip's end (`StateSwitch`). The next sub-action's start refuses meanwhile, and its sub-action waits (above), so
  the one playing ends as it would have, its moment included, and the next starts the turn after.
- A catch is the same: its states 0x13..0x15 are body states, so every start above refuses while it lasts and the
  sub-action waits (`StartCatching` 0x480AC0 itself refuses while the body is busy, line 846).
- The take from the hand with something held. Its sub-action (0x506CF0), once the body stands and the hand holds a
  thing, calls `StartPickUpFromHandAction` (0x506D2F), which refuses while `HeldObject` is set, and then sets +0x394
  and returns 2 (done) whatever it answered: the step is done and nothing is taken.
- The take with nothing in the hand. The same sub-action, once the body stands, returns 1 (failed) when the creature
  has no giver's interface status (mind +0x1BEC, which the give's handler fn_0047A1D0 sets at 0x47A298) or when that
  status's `GetFirstObjectInCurrentHand` (0x506D1C) is NULL (0x506D15..0x506D23); it sets no +0x394 then. The thing
  the take starts on is the hand's first object at that turn (pushed at 0x506D2E), not the one given: the give's
  handler keeps no object (it forces `CREATURE_TAKE_OBJECT_FROM_HAND` 142 on the creature's own belief, 0x47A2AD).
- A catch and a waiting request. A catch is started only by its own sub-action, which takes the agenda's place of
  the waiting one; `StartCatching` refuses only for +0x51EC or a busy body (state not 0), and a request that only
  waits is no body state, so it does not keep the catch from starting.

### The spec file's animation numbers

`Data/ctrspec27.txt`, counted from the first animation after the version line, skipping `=` section lines:

| Number | Animation |
|---|---|
| 0 | stand |
| 16-27 | faces (the first ten pulled when idle) |
| 28-30 | sleep: start, loop, end |
| 31-33 | poo: start, loop, end |
| 34-36 | puke: start, loop, end |
| 37-39 | sit: start, loop, end |
| 52-74 | actions |
| 75 | head turn right / left |
| 76 | head down / up |
| 77, 78 | the same while sitting |
| 96 | eat |
| 106, 107 | faint, get up |
| 200-206 | gestures (202 yawn) |

The action 68 (`play_action` in the spec, between "feel playful" 67 and "look at me" 69) is played by nothing in the
frozen exe (read 2026-10-31): no agenda builds an individual-action sub-action with it (every `SubArgumentInteger`
of 0x44 searched with `gx.py grep`; the same search finds feel playful's 0x43 in six agendas), the desires' table
(`CreatureDesireTableEntry::Table`, filled by its initializer 0x4DB5F0) gives none of its 40 rows that clip, the
other callers of the starts give constants or table clips (`StartIndividualAction` 0x484B00: the dance moves, read
from every file in `Scripts/Dance`, play 52, 55, 56, 60, 61, 65, 67, 70 and 72, the second action 0xDA; the fight's
response 0x37 or 0x38; the swap 0x6D; the tattoo editor 0x41 and 0x3C; the falling spell 0xD7;
`ForceIndividualAction` 0x484C20: the hand's rewards and punishments from 154 on, and the network's packets), and
no shipped script plays it (`play 68` appears in no file of `refs/chl`). Only a script could, through its play.

The morph animation header's fields: duration +0x0, looping +0x4, stride rate +0x8, stride length +0xC, displacement
+0x10..+0x18 (still `unknown0x0..` in our `MorphFile.h`). `HairHeader`'s +0x0 is the species' sound-object key.

### The faces a creature pulls

Read in v1.42 (2026-10-18) [V]. Each sub-action carries a face, a `Creature` member function stored at sub-action
+0x50 (agenda entry +0x78, `AddSubAction` 0x4FF33D..0x4FF376), or none (0). `ProcessSubAction` 0x4FEDA0 calls it
(0x4FEFE2..0x4FF0A5) through a face clock, `CreatureFaceState` at mind +0x1D40C: the counter +0x1D40C, the seconds
+0x1D410 and the variety +0x1D414, made {−1, 4.0f, 0} by fn_004C8490 (from the `CreatureMental` constructor,
0x4D2419):

- each new sub-action sets the counter to −1 (0x4FEEA4);
- every turn of the sub-action, the counter is compared (unsigned) with `ftol((1000 / [0xD01A38]) × 4.0)` = 40 at
  100 ms a turn. Above it, and only when the sub-action has a face: the face is called, the counter becomes 0 and the
  variety moves on by `GameRand(7)` (line 0x131, 0x4FF084..0x4FF096). Not above it: the counter goes up by one;
- with no face nothing is called, reset or drawn (0x4FF04B), so a sub-action without a face draws nothing;
- so a face is pulled on the sub-action's first turn (−1 is above everything) and again every 42 turns (0 to 40 is
  counted over 41 turns), for as long as the sub-action lasts.

The faces call `StartFacialAction` 0x480C60(animation, ms). The variety picks between faces where there are two or
three; the draw on the game's stream is only the idle face's:

| Face function | Face (animation) and ms | Draws |
|---|---|---|
| `SetFaceForActionReflectAttitudeToPlayer` 0x4C8620 | mind +0x18C58 (the attitude to the player) < 0: Sad (20); else Smile (16); 2000 | none |
| `SetFaceForActionCuriosity` 0x4C8660 | variety % 3: 0 Puzzled (22) 1000, 1 Amazed (21) 1000, 2 Aah (25) 800 | none |
| `SetFaceForActionAnger` 0x4C86D0 | variety even Growl (18) 2000, odd Grimace (17) 1000 | none |
| `SetFaceForActionFear` 0x4C8720 | a jump to `SetFaceForMoodFrightened` 0x4C84B0: even Scared (19) 2000, odd Ooh (24) 500 | none |
| `SetFaceForActionCompassion` 0x4C8730 | even Smile (16) 2000, odd Aah (25) 1000 | none |
| `SetFaceForActionPlayfulness` 0x4C8780 | even Smile (16) 1000, odd Puzzled (22) 1000 | none |
| `SetFaceForActionSmile` 0x4C87D0 | Smile (16) 2000 | none |
| `SetFaceForActionGrimace` 0x4C87F0 | Grimace (17) 2000 | none |
| `SetFaceForActionGrowl` 0x4C8810 | Growl (18) 2000 (no agenda uses it) | none |
| `SetFaceForActionAmazed` 0x4C8830 | Amazed (21) 3000 | none |
| `SetFaceForActionPuzzled` 0x4C8850 | Puzzled (22) 3000 | none |
| `SetFaceForActionIdle` 0x4C8870 | `GameRand(10)` + 16 (line 0xC5): one of the first ten faces, 3000 | `GameRand(10)` |
| `SetFaceForMoodSad` 0x4C8550 / `SetFaceForMoodExhausted` 0x4C85E0 | Sad (20) 2000 / Grimace (17) 1000 | none |
| `SetFaceForMoodInPain`, `Irritable`, `Lonely`, `Happy` (0x4C8500, 0x4C8570, 0x4C85C0, 0x4C8600) | no agenda uses them | none |

So a face's draws, in order, are the idle face's `GameRand(10)` (inside the face function), then the variety's
`GameRand(7)`; every other face draws only the `GameRand(7)`, and no face draws nothing. Only two agenda builders
take the idle face: `BeingIdle` (once) and `HangAroundAtHome` (three times) (the references to 0x4C8870). The
village dance (`ConstructSubActionsForDanceWithVillagers` 0x49C9A0) has no face on its sub-actions but the point at
the dance's place (main sub-action 0x50, `LookAtPosition`, `SetFaceForActionSmile` at 0x49CDB4..0x49CDF8). The oracle
runs `SetFaceForActionIdle` with `StartFacialAction` stubbed: seed 0x88F89F gives animation 24 (Ooh), 3000 ms, seed
after 0xE6F4C8D6, then `GameRand(7)` = 5 (seed 0x5BAD6184); seed 0x12345 gives 18 (Growl), then 4 (seed
0x9A39EEA3).

### The body posed for the turn

**Who poses, and when.** `LH3DCreature::UpdateTime` 0x481DF0 (vt +0x14) is called on a game creature's body only from
`Creature::ProcessState` 0x473939, so the body is posed once per game turn, at the end of the creature's turn: after
`ProcessSpells` (0x472EBB, which reads the hand and its mirror of the pose before), `fn_004EFCE0` (`SetSize`), the
leash, the look, the plans and `ProcessSubAction`. It is skipped (a jump to 0x47393C) when [0xD00DE4] is 0 or the
mind's +0x20CE8 is 0 (0x4737B5, 0x4737DB, 0x4737ED). Its argument is `ftol(physical+0x48 × [0xD01A38])`, the turn's
ms. A held creature (+0x24 bit 0x10, +0x3CC == 1, not `IsPerformingBodyAction`) goes straight there after the freeze
below; +0x3CC == 2 calls `fn_00477D70`, which returns 0.

#### The turn's clocks

[V] The argument (0x473917..0x473936) is `fld` physical+0x48 (f32), `fimul` (int)[0xD01A38]
(`GGameInfo.MillisecondsPerGameTurn`), `__ftol`: at the game's control word (PC24) the exact product is rounded once
to a float and cut towards zero. Physical +0x48 is 1.0, or 1 − ratio while frozen (the freeze's ease, 0x4F54C3,
clamps the ratio to 0..1 first), so a 100 ms turn frozen by 0.1 lives 90 ms (0.89999998 × 100 rounds to 90.0), by
0.333 66, by 0.9 10 (10.000002), by 0.99 0. `UpdateTime` then sets, once (0x481E01..0x481E7C), from that one whole
number:

- `IntTimeInc` +0x48B4 = the ms;
- `FloatTimeInc` +0x48B8 = `fild` ms × the float 0.001 [0x8AC418] (0x3A83126F), stored as a float: 100 ms is
  0x3DCCCCCD, 33 ms 0x3D072B02;
- `AnimTimeInc` +0x48BC, **the step**: the ms when +0x4A90 (real-speed animation) is set, else
  `ftol((1.6 [0x8CF024] − (size +0x90 × 0.5 [0x8AA3B4]) × 0.85 [0x8CEFAC]) × ms)`, every constant a float, each
  operation rounded to a float, `__ftol` cutting towards zero; then doubled (`shl 1`) when +0x5730
  (`EndAnyAnimsRapidly`) is set, after the cut and whichever way the step was made.

Oracle (`UpdateTime` run to its +0x47BC early exit, its callees stubbed): 214 cases (sizes 0.05..4, ms 0..200, both
flags, the frozen turns above), the values openblack's tests pin (see [openblack](#openblack)). Some steps:
(1 ms, size 0.05) 1; (100, 0.05) 157; (100, 0.5) 138; (200, 0.05) 315; (100, 1) 117; (99, 1.3) 103; (50, 0.7) 65;
(100, 1.75) 85; (100, 2) 75; (100, 3) 32; (200, 3) 64; (33, 4) −3; (117, 4) −11 (past a size of about 3.76 the step
goes back); (1, 1.5) 0; ms 0 → 0; doubled (100, 1) 234, (50, 0.7) 130; at the real speed 100, both flags 200.

The real-speed flag +0x4A90 (read in the v1.42 exe 2026-10-28) is 0 from `LH3DCreature::Init` (0x47FCD1) and written
only by the script's `SET_ANIMATION_MODIFY` (native 202, `GScript::SetAnimationModify` 0x6F5570: pops the creature, then
the value; no thing "Thing not found!", not a creature "Thing not creature!"; a creature
`Creature::SetAnimationTimeModify(value == 1)` 0x47C650 on its 3D creature). Its readers are this step and
`StartStaticAction(action)` 0x484310, whose side is its draw (`GameRand(2)` with a creature, else `LocalRand(2)`), or 0
while the flag is set, the draw made all the same (0x48433D..0x48434F). The only shipped call is "disable MyCreature anim
time modify" (refs/chl/finalcreaturesequence.txt:45), which writes 0 over the 0 it has: no shipped script sets it.
openblack: `CreatureAnimation::realSpeed`, set by `SetAnimationModify` in `src/CHLApi.cpp` (raffclar's piece, refitted):
the turn's step (`creature_turn_pose::ClockOfTurn`), the turn on the spot, an object action's time and its drawn share
(`creature_layers::BodyRate`), and the unmirrored start of the dance pose and of the static steps that draw their side
(`Senses::realSpeed`), the casting pose's among them (see [casting](casting.md)). Every static start a plan
plays (a sit, a sleep, a rest, a poo, a puke, a script's static play, the casting pose) is played on the side the mind
drew for it: `CreatureMindSystem` passes `commands.mirrored` to `creature_layers::PlaySequence` (2026-11-16, refitted from
raffclar's master; test `CreatureMindSystemTest.AStaticActionPlaysOnTheSideItsStartDrew`). Readout: the creature
spawner's "Real time (script)". Tests `CreatureAnimationModifyNative.*`, `CreatureRealSpeed.*`.

The bounding-sphere and mesh-intersect caches (+0x5274, +0x57A8) are cleared here and filled by whichever reader comes
first afterwards; a reader inside `StateAction`, before the pose, fills them from the pose before.

#### The layers' whole-ms advances

[V] Every animation time `UpdateTime` moves is an `int32` moved by one of two functions, `GetAnim(anim, 0)`'s first
dword being the animation's duration (signed), and `CheckSounds(anim, old, new)` 0x617970 looking for its moments
(sounds, hair) over a stretch:

- `Morphable::AdvanceSimple` 0x617A80 (played once): `n = t + d` (32-bit add); `n = dur` when `dur < n` (`jl`,
  signed), i.e. `min(dur, t + d)`; then always `CheckSounds(t, n)`, even when `n == t` or `t` was past the end (it
  comes back to `dur`); returns `n`. A negative `d` moves it back.
- `Morphable::AdvanceCyclic` 0x617A10 (looping): `d == 0` returns `t` at once, even past the end, with no check.
  Else `n = t + d`, `CheckSounds(t, n)`; when `n ≥ dur`: `n −= dur` once (not a modulo) and, when `n > 0`,
  `CheckSounds(t − dur, n)` (the duration reread from the anim); then `n ≥ dur` gives `dur − 1`. So exactly reaching
  the end gives 0 with one check, a step of two lengths or more holds at `dur − 1`, and a duration of 0 gives −1 (two
  checks of the same stretch).
- `OperateFace` 0x480D40 (the first thing after `PlayQueuedSoundEffects`), on FacialActionTime +0x49B4, Requested
  +0x49B0, Current +0x49AC and FacialAnimTime +0x49B8: when +0x49B4 > 0 it becomes `+0x49B4 − IntTimeInc`, held at 0
  (`sub; sets; dec; and`: 0 when the 32-bit difference is negative); a value below 0 is never counted down. When
  +0x49B4 == 0, Requested := 0. When Requested ≠ Current: if Current, the delta is IntTimeInc, `sar 2` (0x480D96, an
  arithmetic shift: a quarter rounded towards −∞) when Requested is 0, FacialAnimTime := FacialAnimTime − delta held
  at 0 the same way, and at 0 Current := 0; then if Current is 0, Current := Requested (FacialAnimTime is not reset).
  Else (Requested == Current) when Current and `GetAnim(Current, 0)`: FacialAnimTime := `AdvanceSimple(Current,
  FacialAnimTime, IntTimeInc)`.

Oracle (`GetAnim` stubbed to a duration cell or to 0, `CheckSounds` stubbed and its arguments captured): 27 (t, d,
dur) cases through each advance and 23 + 2 face cases, the values openblack's tests pin (see [openblack](#openblack)). Some: once (1200, 0, 1000) → 1000, check (1200, 1000); looping (900, 117,
1000) → 17, checks (900, 1017), (−100, 17); (883, 117, 1000) → 0, one check; (0, 2500, 1000) → 999; (950, 117, 100)
→ 99, checks (950, 1067), (850, 967); (0, 117, 0) → −1; (1200, 0, 1000) → 1200; (2147483647, 1, 1000) →
−2147483648 both ways. Face relaxing from 300 by 103 ms → 275; by 3 → 300; by −3 → 301; by −100 → 325; held at −5
keeps playing (300 → 400); a face without its animation stays.

#### The order of the turn's advance

[V] After the clocks, the blink timer (+0x5468 −= IntTimeInc, 0x481FF1), the breath period's ease (`ProcessBreath`)
and the sway spring, and unless +0x47BC sends it straight to `UpdateBuffers` (0x48248E..0x4824A7):
`PlayQueuedSoundEffects` (0x4824AA, the sounds the turn before queued), `OperateFace` (0x4824B1), the gesture
(0x4824B6..0x482514), `StateSwitch` (0x48256A), `StateAction` (0x482571), `UpdateLook` (0x482578), `UpdateBuffers`
(0x48257F). The frame's `PrepareForDrawing` (below) moves none of these times.

- The gesture (+0x5738, its time +0x5734): skipped when +0x5738 is 0; delta = AnimTimeInc, halved (`cdq; sub; sar 1`,
  rounding towards 0) when +0x5730 is set; when `t + delta ≥ Duration` (`jl`, signed) it is finished and delta :=
  Duration − t; +0x5734 := `AdvanceCyclic(g, t, delta)`; then, finished, +0x5738 := 0. So the last turn plays it to
  its end (one check of (t, Duration)) and it is gone.
- `StateSwitch` ends an action when `CycleTime[0] + AnimTimeInc ≥ Duration`, then plays it to the end with
  `AdvanceSimple`.
- **The breath's ease** (`ProcessBreath` 0x4907C0, bw1-decomp `Black/Creature3D.cpp`): the period +0x498C goes
  `(target − period) / ticks` of the way to the target +0x4990, ticks = `ConvertRealWorldSecondsToGameTicks` of 10 s
  when the target is the resting `5 / (1 / √s)`, else of 0.5 s (5 turns at 100 ms). `SetSize` writes both to the
  resting one, and the pen shrink (`ShrinkDownIfNearCitadel`, `ProcessState` 0x472F72) calls it every turn before the
  sub-action; `StopMoving` 0x484280 writes the target back to the resting one; the mind's moves
  (`Creature::StartMovingToObject` 0x47A7A0, `StartMovingToPoint` 0x47A880) write it, before the move, to
  `1.4 / (1 / √s)` when the required speed +0x483C is the species' run speed (CreatureInfo +0x258) and `3 / (1 / √s)`
  otherwise. So a turn that sets off on a walk breathes a fifth of the way faster, and the next turn starts at rest
  again. openblack: `creature_animation::WalkBreathPeriod`, `BreathEaseSeconds`, `EaseBreath`, the target
  `CreatureAnimation::breathTarget` set by `CreatureAnimationSystem::ProcessTurn` (rest), the locomotion's walks to a
  point or thing and its run away (faster, by the pace asked) and its stops (rest), eased at the start of
  `AdvanceTurn`; tests `CreatureAnimation.AWalkAsksForAFasterBreathWhichItEasesTo`,
  `CreatureLocomotionSystemTest.SettingOffItIsToBreatheFasterTheFasterStillAtItsRunAndStoppedAtRestAgain`. The
  leash's walks set it before the rest of the turn does, so they keep no faster breath; which of the original's
  other walks (the leash's, the script's) write it is not compared.
- `StateAction` starts with the breath (0x486A07..0x486A34): +0x4988 := FloatTimeInc / +0x498C + +0x4988, less its
  `__ftol` (the fraction kept), before any state's action. Then (bw1-decomp, `Black/Creature3D.cpp`): the static
  actions `CycleTime[0] = AdvanceCyclic(anim, t, AnimTimeInc)`; the fight's moves by
  `(long)(GetFightMul() × IntTimeInc)`; the kiss by IntTimeInc; the walk by distance,
  `AdvanceCyclic(walk, t, (long)(Duration × cycles))`, the stand at `(long)(Duration × breath)`, the run at
  `CycleTime[1] × Dur0 / Dur1` (integer division).
- `UpdateLook` turns the head by FloatTimeInc (`RotateSmoothly`'s argument read at 0x482FE2 and 0x48300D); +0x5744 −=
  AnimTimeInc.

**Inside `UpdateTime`**, in order: the sparkles and blood, the sway spring and `UpdateLook` read the pose before;
`StateAction` 0x486A00 sets the slot animations and times (its state handlers `fn_0048A5E0`, `fn_0048BAB0`,
`fn_0048C6C0`, `fn_0048CEB0` and `fn_0048F200` read the pose before); then `UpdateBuffers` 0x4EC590 poses; then the 8
destruction points, a carried creature (put at the leaf mean of this one's hand, then posed itself) and the physics
sphere read the new pose. The sparkles are in
[The evil and good sparkles](drawing.md#the-evil-and-good-sparkles).

#### A loop that ends: its end plays in the same step

[V] A static action (sit, sleep, poo, puke, the casting poses: `StartStaticAction` 0x4843A0, its start, loop and end
`CurrentAnim − 1`, `CurrentAnim`, `CurrentAnim + 1`) is ended by `EndStaticAction` 0x4848C0: from `DO_STATIC` (state
3) it calls `StateSet(4)` (`FINISH_STATIC`) at once, which sets `CycleTime[0] = 0` (0x4848CB); from `START_STATIC`
(state 2) it only sets +0x5238 (0x4848E2). The fight's get-up is the same: `Resurrect` 0x484E20, from `DEATH` (0x1E)
or `DEAD` (0x24), sets `CurrentAnim` +0x49A0 = 0x6B (107, the get-up), loads it (`GetAnim(0x6B, 1)`) and calls
`StateSet(0x1F)` (`RESURRECT`: `CycleTime[0] = 0`, +0x5460 = 2).

The end then plays in the very next `UpdateTime` 0x481DF0 (`StateSwitch` at 0x48256A, `StateAction` at 0x482571),
not a step later:

- `StateSwitch` 0x4851A0 (jump table 0x485D5C, from state 2): state 4 at 0x485753 checks `CycleTime[0] + AnimTimeInc
  ≥ Duration` of `CurrentAnim + 1` (`jl` at 0x48577D); if so it plays it to its end (`AdvanceSimple`) and stands.
  State 0x1F at 0x485C80 does the same with the get-up. State 3 at 0x485539 only goes on to state 4 when +0x5238 is
  set (it never moves the loop).
- `StateAction` 0x486A00 (jump table 0x48752C): state 4 at 0x486CEE moves `CycleTime[0]` on by `AnimTimeInc` with
  `AdvanceCyclic` (0x486D27); states 0x1E and 0x1F at 0x487452 by `AdvanceSimple` (0x487486).
- In `Creature::ProcessState` 0x472DC0, `Resurrect` (0x472F3D) and the mind's actions (`ProcessSubAction`
  0x4737B0, where the action handlers call `EndStaticAction`) come before `UpdateTime` (vt+0x14 at 0x473939). An end
  asked for after a creature's `UpdateTime` (a script, say) is still at 0 at the next one, so either way the end's
  first step is a whole `AnimTimeInc`, from 0.
- The Creature Cave's copy: `CreatureRoom::Draw` 0x786840 calls `TempleRoom::Draw` (0x786874, the copy's
  `UpdateTime` in `DrawAdditional`) before its `EndStaticAction` (0x786CB5, 0x786EE6), so the copy's end plays from
  the next frame's `UpdateTime`, by that frame's whole step.

The same holds for every state that `StateSwitch` sets before `StateAction` runs: `START_STATIC` reaching its end
goes to `DO_STATIC` (0x4854BC) or, with +0x5238, straight to `FINISH_STATIC` (0x4854AC), and `StateAction` then moves
the new state's clip on in the same step (`DoStaticAction` 0x4875D0 → `AdvanceCyclic` 0x487605, or state 4 above).
So a static's loop starts at 0 (`StateSet(3)`, `CycleTime[0] = 0`) and moves on by the whole `AnimTimeInc` in the
turn its start ends, not by what was left of the step. Both `AdvanceSimple` 0x617A80 (the start played to its end in
`StateSwitch`, 0x48549D) and `AdvanceCyclic` 0x617A10 (the loop in `StateAction`) call `CheckSounds`, so that turn
checks the start's last stretch, then the loop's first.
An end asked for while the start still plays (+0x5238, from `EndStaticAction` in state 2) skips the loop: the start
played to its end goes to `FINISH_STATIC` (0x4854AC, `CycleTime[0] = 0`), and `StateAction` state 4 moves the end on
by the whole `AnimTimeInc` with `AdvanceCyclic` (0x486D27) in that step. `StateSwitch` has already run for state 2, so
the end's own check (state 4 at 0x485753) only comes on the next update: an end shorter than the step comes round as a
loop does for that one update.
The faint is not a static: the faint action's first stage starts it with `StartDeathAction` 0x484CE0 (0x5022FF),
as `DEATH` (0x1E, `CurrentAnim` the faint), which `StateSwitch` (0x485C31) takes to `DEAD` (0x24)
once played to its end, and `Resurrect` takes either straight to the get-up
(`RESURRECT`, above), with no +0x5238 and no wait for the fall to end. So a get-up asked for while the creature still
falls cuts the fall there and then: in that update `StateSwitch` checks the get-up (state 0x1F) and `StateAction`
moves it on from 0 (0x487486); the fall is not moved on or its sounds checked.
When the fall reaches its end, `StateSwitch` state 0x1E plays it to the end with `AdvanceSimple` (0x485C6B, so its
last sounds are checked) but does not store the result: `CycleTime[0]` keeps the time the fall's last `StateAction`
stored (0x48748B), short of its end, and `StateSet(0x24)` (0x485C74) leaves it. `StateAction` state 0x24 (0x4874D6)
only sets the clip and its weight (0x4874EC), never the time. So the creature lies at that time, and it does not
move while it lies; no frame at time 0 is shown in between.
- Ours cuts the fall to the get-up whenever the end is wanted during the fall, as `Resurrect` allows (0x1E or
  0x24); the original's `StopWhatIAmDoing` (0x475966) calls it, as ours does from a script taking the creature
  (`PrepareForScript`). `Creature::ProcessState` resurrects only a creature already lying (`IsActuallyDead`
  0x472F0C), and the end can come during the fall (read from the frozen data's `Data/CTR/*.CBN`, every mesh of every
  species: the faint clip 106 lasts 1266, 1333, 1476 or 2364 ms, 3366 for `Bgreek`; a big creature's slow step makes
  the fall outlast the mind's 10 s from size 3.21 and the fight's shortest wait from 3.53), so the mind's faint step
  and the fight's get-up wait for the creature to lie
  ([Miracles, blocking and fainting](fights.md#miracles-blocking-and-fainting)).
The dance's start does the same: `StateSwitch` state 5 (0x4851C1) checks the start (0x91, 145) against `CycleTime[0] +
AnimTimeInc`, plays it to its end (`AdvanceSimple` 0x4851F7), then with +0x5238 (`EndDanceAction` during the start)
goes to `FINISH_DANCE` (`StateSet(7)` 0x48520A; `CycleTime[0] = 0` at 0x4850E4), else to `DO_DANCE` (`StateSet(6)`:
the first move drawn with `GameRand(7)` + 0x93 until the species has it, 0x484F41..0x484F6B, then `CycleTime[0] = 0`
at 0x484F6D). In that same update `StateAction` moves the first move on by `IntTimeInc` +0x48B4 (with no line input:
0x486FD3 → `AdvanceCyclic` 0x487283), or the finish (0x92) by `AnimTimeInc` (`AdvanceCyclic` 0x4872FB).

#### Rotating the buffers

**`UpdateBuffers`** rotates the buffers: +0x5174 (the previous pose) := +0x5178, the work goes into +0x517C, and at
the end +0x517C and +0x5178 swap (unless +0x5218, which nothing ever sets: `fn_00480C50`, its only writer besides
`Init`, has no call, jump or pointer anywhere in the image). The first time (+0x51DC == 0) +0x5178 is also copied
into +0x5174. The pose is built in world space under the body's matrix (`fn_004EBE10`,
[The lean onto the slope](#the-lean-onto-the-slope)). `ResetLook` 0x483269 re-poses through `UpdateBuffers` too,
from `ReconnectToGame`, `ForceMoveMapObjectWithoutWalking` (which then copies +0x5178 into +0x5174),
`FallingSpell::Init`, `fn_00490960` (inside `StateAction`, after a `SetPos`) and the function at 0x4912F0: a creature
can be posed more than once in a turn, and every pose moves the current pose to the previous.

#### The frozen copy

`fn_004806E0` (from `fn_00477D00`, the held branch of `ProcessState`, before the pose) sets +0x5270 and copies
+0x5178 into +0x5180; the hand's start of a locked select on a creature (`NetworkFriendlyStartLockedSelect`
0x5DA950, at 0x5DA9CA; not `GInterface::PlaceObjectInMagicHand`) copies it again. `ReconnectToGame` 0x480730
re-poses and clears +0x5270. `GetSafeBuffer` 0x4842B0 is +0x5180 while +0x5270 is set, else +0x5178; while frozen,
+0x5178 keeps being rebuilt each turn, from one action only. The +0x526C flag that `fn_004806C0` sets with the freeze
is what lets `HandStateCreature::Update` run (it returns at 0x5B17F4 without it).

#### The drawn body

`LH3DCreature::PrepareForDrawing` 0x4ED320, every world-view frame (`Process3dEngine`): f = min(turn fraction, 2.0)
(the double constant 2 at 0x4ED33A); the drawn bones +0x47F0 = `fn_004EECD0`(+0x5178, f, first) then (+0x5174,
1 − f, add): f·current + (1 − f)·previous, float by float, in world space, not normalised again. `fn_004EECD0` is
`dst = w·src` (first) or `w·src + dst`, per float, over bones·12 floats (the count at 0x4ED340 is bones·3·4): the 3×4
matrices, which have no bottom row. No animation is sampled and no clock moves per frame. The frame's own ms reach
only the hair (`fn_00848350` at 0x4ED5DC, TimeInc [+0x205D48] × 0.001 held to 0..1, or g_delta_time in the citadel or
while [0xC4CCEE]) and the sounds with a fraction below f. So the body is posed once a turn and drawn moving from the
last turn's pose to this one, a turn behind. What the drawing does around it is in
[Drawing between turns](drawing.md#drawing-between-turns).

The blend shrinks the body's axes when the yaw changes a lot from one turn to the next: halfway through a change of θ
each horizontal axis is cos(θ/2) long (180° draws a sliver, 90° 0.71). The frozen exe blends as 1.20 does (`PrepareForDrawing`
0x4ED320 makes the same two blend calls), so the original flattens too; its own motion keeps the per-turn yaw change small (see
[The turn on the spot](#the-turn-on-the-spot): the step off, the walk, the start and the turn to face). In openblack
only the editor's rotate writes a heading at once without telling the drawing it was moved
(`src/Editor/EditorEntities.cpp`), so it can draw a creature flattened for a frame; it is a tool, not the game.

#### Animations played together

`LH3DCreature::UpdateBuffers` 0x4EC590, with a second cycle (`CycleAnim[1]`) and the safe buffer not selected (it is
only while the creature is disconnected from the game): for each of the four cycles whose weight `CycleWeight[i]` is
not 0, `CAnim::FillBuffer` 0x860E00 poses it (0x4EC805), `fn_004EC0C0` grows its head, hands and feet, and
`LH3DAnim::FinishTransform` carries it down the skeleton into the world (the creature's placement matrix,
`GetPositionMatrix`); `fn_004EECD0` adds it in by its weight, 12 floats a bone (the first `w·src`, each next `w·src +
dst`). Only then `LH3DAnim::UnFinishTransform` 0x83A020 (`SetInverse` of the parent, `PostMultiply`) sets the bones back
relative to their parents, before the head's look and the layers. So the walk into the run, the stand into the walk,
the catch's and the reach's four are blended in space, not bone by bone relative to the parents: each bone's place is
the blend of its places, where a sum of the bones' own turns would shrink each one and the shrinking would compound
down every chain. A single cycle (the turn's and the step's blend among them) is posed alone with `FillBuffer`.

openblack: `skeletal_animation::BlendInMeshSpace` in `CreatureAnimationSystem::SampleBody`, in the mesh's space (the
placement is the same for every cycle, so the blend is the same); one slot of weight 1 plays as it is. Before, the slots'
poses were summed relative to their parents (`WeightedSum`). Test
`SkeletalAnimation.AnimationsPlayedTogetherAreBlendedInTheMeshsSpace`. The inverse is the plain one, where the
original's `SetInverse` clamps a determinant below 1e-10 (reached only by a bone whose two turns are half a turn apart).

#### The hand's leaf mean

`fn_0083A0E0`, used by `FillAverageHandPos` 0x48CC80 and for the carried creature: from the start bone along its
following siblings, a bone without children adds its translation to the sum (rounded to a float after each add) and
is counted, a bone with children recurses into its first child; the sum times 1 / count. The mirror bone is the
file's table (`GetMirrorBone` 0x481390, +0x51F0: the creature block's last number for each bone).

#### When the spell info reads it

📼 1.20 only `Creature::UpdateSpellInfo` 0x4F8750 is vt+0x5C, reached from `Spell::ProcessSpells` (the game turn at 0x54E66F)
→ `ProcessMaintainRequests` 0x720315 → `ProcessMaintainRequest` 0x7203B5 → 0x72055D, after `ProcessLiving`
0x54E65B: it reads this turn's pose. Physical +0x48 is 1.0 from the `CreaturePhysical` constructor (0x4EF461) and at
the freeze's end (sub_4F54F0, 0x4F5506), 1 − clamp(ratio, 0, 1) during the freeze's ease (sub_4F5430, 0x4F54CB), and
restored by `Creature::Load` (0x4E68A6); no other store reaches it [V].

#### Which pose each reader takes

📼 1.20 only

- **The footprints** read the drawn bones +0x47F0, the world blend, as the drawing left them: a footstep (sound
  actions 3 to 5) in `PlayASoundEffect` takes the foot bone [+0x51CC] and its mirror from +0x47F0
  (0x4834C0..0x4834F9), keeps the lower by the translation's y (+0x28), and lays the print at that bone's
  translation, turned by `GetYXZ` of its matrix (0x48354C..0x4835A0). The queued sounds play in `PrepareForDrawing`
  before its blend (0x4ED39C..0x4ED434, the blend at 0x4ED43A), and the leftovers in `UpdateTime`'s
  `PlayQueuedSoundEffects`, so both read the blend of the frame before.
- **The hand's touch** reads the drawn bones of the same frame: the hand's mesh test (fn_00865020) takes a
  creature's `TransformedMatrices` +0x47F0, and `HandStateCreature::Update` (its mesh hits, the parts it strokes)
  runs inside `CHand::PrepareForDrawing`, which `Process3dEngine` calls after the creatures' `PrepareForDrawing`
  ([The frame order](../hand/animation-and-placement.md#the-frame-order)).
- **What the creature holds** is placed by `FillHeldObjectMatrix` 0x48F280, which takes the bones to read as its
  argument: the hand bone [+0x51C8] (or its mirror while +0x5230), its leaf mean (`GetGraspPoint` 0x83A0E0) and the
  bone's rotation, normalised, write the held object's 3D matrix and place (0x48F2AD..0x48F53B). It has three
  callers: the drawing (`DrawNow` 0x48E299 → 0x48F550, which passes +0x47F0, 0x48F584), the let go
  (`DoDiscardAction` 0x48C6C0, from `StateAction`, which passes +0x5178, 0x48C930: the turn pose as the last turn
  left it, before this turn's `UpdateBuffers`) and `SaveCreatureSnapshot`.
- **The arm that holds** [V]: while `HeldObject` is set, `UpdateBuffers` 0x4EC590 fills the last frame of animation 85
  (`C_PICKUP_HOLD`, Duration − 1) over the pose, with the mirror bones while +0x5230 (the left hand), then scales the
  holding hand's turn by `GetExtraFeetScale`, before the head's look. It skips this in the states 0xB (keep), 0xC
  (put down, toss, eat, lob), 0xE (pick up), 0xF (take from the hand) and 0x15 (the catch itself), and in 0xD (the
  throw) once the turn to throw is done. openblack (2026-10-30, refitted from raffclar's 24175fb0c): `SampleBody` lays
  the hold's last frame over the bones it moves after the body's blend in the mesh's space and before the look, and
  grows the holding hand again (`creature::GrownJoints`); `ecs::creature_hold_pose::HoldingHandOf` and
  `creature_object_actions::ShowsHoldPose` give the states (an action playing its animation for those kinds, the
  catch while it reaches; a throw still turning to face is in its approach and keeps the pose, where raffclar's hid
  it for the whole throw); tests `CreatureAnimationSystemPose.HoldingAThingTheArmTakesTheLastFrameOfTheHoldAnimation`,
  `CreatureHold.TheHoldPoseShowsUnlessTheBodyPlaysWithWhatItHolds`; readout in the spawner's Hands section. The turn
  pose takes it too, so what the hand holds is placed from the held arm.
- **What the creature holds is out of the map** from the take until it lets go: the pick-up calls `RemoveMapObject`
  (bw1-decomp Creature3D.cpp:5707), and nothing files it again while held; the creature's draw draws it out of the map
  (0x48F550 → `DrawOutOfMap`, `Object` 0x51C820, `Pot` 0x51BBC0, which asks only that the amount is not 0). openblack
  took it out at the take but the turn's refiling (`map_cells::Sync`) put it back the next turn, and the object list's
  gate then hid what the list had not drawn since its last rebuild: a portion from a store, field or tree and a pot
  handed over by the player's hand were not drawn until eaten. Since 2026-10-30 the cells' read filter leaves every
  `CreatureHeldObject`'s object out, as it does a computer hand's (test
  `MapCellsIndex.AThingACreatureHoldsStaysOutOfTheMap`; readout in the creature spawner's Hands section).
- **The let go** [V]: the Discard sub-action's start 0x5001F0 calls fn_00484E60(body, anim), which fails while
  `IsPerformingBodyAction`, without the animation or with nothing held (3D +0x48D0), else sets +0x49A0 = anim and
  `StateSet(0xC)`, keeping the holding hand's mirror. State 12 (`DoDiscardAction` 0x48C6C0) plays that animation alone
  and lets go once the animation time +0x47D0 reaches its release time from the body file (`LH3DCreature::LoadBinary`):
  95 → +0x4908 "DiscardTime", 96 → +0x4960, **97 → +0x4A40 "PutDownTime"** (0x48C6E2..0x48C727). For 97 the velocity is
  zero (95 throws with 0.6 × the hand's velocity) and the object, placed at the hand bone, goes to
  `InitialisePhysicsFromHand`; 96 drops it with no physics (eaten).
  The hand's velocity for 95 (`DiscardVelocity`, ✅ read in the v1.42 exe 2026-11-14) is measured by
  `ValidateRemovePositions` 0x4EE2B0: the grasp point (`GetGraspPoint` 0x83A0E0, the leaf mean) of the right hand
  (+0x51C8, 0x4EE38B / 0x4EE40F) in animation 95 at DiscardTime and at max(DiscardTime − 100, 0), the difference × 10
  (0x4EE457), unmirrored. It is measured when the remove action starts (`StartObjectRemoveAction`, and
  `GetPutDownDistance`) unless already valid; `ResetMorphAnims` clears it with every change of the body. openblack:
  the grasp point's speed (`GraspInAnimation`, `creature_turn_pose::LeafMean`) measured at the let go, with the body
  as it is then (test `CreatureObjectActionSystemTest.ATossIsAsFastAsWhereTheRightHandGraspsInTheTossingAnimation`;
  refitted from raffclar's 820e7859b, whose bone list is our leaf mean's). 🔍 A body changed between the action's
  start and its let go: the original keeps the start's measure, ours takes the body at the let go.
- **The last thing let go of** [V] (`Creature` +0x11C8, read only by `GET_OBJECT_DROPPED` 88 and cleared by
  `CLEAR_DROPPED_BY_OBJECT` 89; no shipped script calls either; not saved): 0 at `Creature::Initialise` (0x4745E0);
  the held thing (physical +0x28) once the Discard sub-action's start succeeds (0x500238, any of 95, 96, 97) and once
  the THROW-at-a-thing Initiate's `ThrowAtPointGivenTime` succeeds (0x50126A; not `THROW_AT_POS` 0x500E60 nor
  `THROW_IN_PILE` 0x500F30); again at the let go in `DoDiscardAction` for 95 and 97 unless the thing is a creature
  (bw1-decomp `Creature3D.cpp` 5901) and in `DoThrowingAction` for every throw (6071); 0 when the thing is deleted
  (`CreatureMental::RemoveBeliefsAboutDeletedObjects`). `GScript::GetObjectDropped` 0x6F5210 pops the thing: none,
  "Richard: no creature"; not a creature (`dynamic_cast`), "Only coded for creatures"; both push 0; else the field
  through `AddScriptGameThing(it, 0)`, or 0. `GScript::ClearDroppedByObject` 0x6F52A0: none, "no creature"; not a
  creature, "Not creature" and "Only for creatures"; else the field = 0.
- **The leash's collar** is read every frame after the drawing, from the drawn bones +0x47F0 at the leash bone
  ([The leash's collar end](leash-rope.md#the-leashs-collar-end)); `GetLeashStartPoint`'s flag chooses +0x5178 (set)
  or +0x47F0 (clear, as `UpdateAllLeashes` passes it) for a creature the leash is tied to (0x5D8ED0..0x5D8EE6).
- **How far through the body's action is**, for a slap or a stroke (`HandStateCreature::Update`), is
  `GetBodyActionFraction` 0x484C60: `fild` CycleTime[0] +0x47D0, `fidiv` the animation's whole-ms duration, so the
  turn's whole ms, which move only in `UpdateTime`. A slap is skipped while it is at or below the float 0.35
  [0x8D6974] (`fcomp`, `test ah, 0x41`, 0x5B1DF0..0x5B1E00) and a stroke while at or below the double 0.8 [0x900AC8]
  (0x5B21CF..0x5B21DF).

#### The lean onto the slope

Read in the v1.42 `runblack.exe` and run in the oracle. `LH3DCreature::GetPositionMatrix` 0x4EBE10 builds the body's
matrix; bw1-decomp has no body for it (`Creature3D.h` declares it, and the radius as `field_0x5228`).

- **The radius** d = +0x5228 = +0x94 × +0x5224 (`SetSize` 0x480642..0x48064C): the drawn scale (size clamped to
  0.05..4, × 15 / rest height) times `CalculateRadius2D` 0x48F5B0 (0x4EBD32 in `LoadBinary`, stored at +0x5224): the
  furthest of the first stand frame's bones from the vertical axis, 0 without bones or without the animation. It is
  the creature's `Get2DRadius` (0x477F49 reads +0x5228), see [The creature's radius](body.md#the-creatures-radius).
- **The four heights** (0x4EBE18..0x4EBEF6): the land at (x + d, z), (x, z + d), (x − d, z) and (x, z − d), in that
  call order, through vt+0x28 (`LH3DCreature::GetAltitude` 0x47F720: `ftol(x × 65536 × 0.1)`, the same for z,
  `LH3DIsland::GetAltitude` of those map coords), x, y, z the object's position +0x78..+0x80. While +0x51EC is set
  all four are the creature's own y (0x4EBEA9..0x4EBEB8), so it leans on nothing.
- **+0x51EC** is written only by `Init` (0, 0x4801EC) and `LH3DCreature::SetInHand` 0x490860 (1 when
  `Creature::CanCurrentlyBePickedUp`, else unchanged; 0 when let go), which is called only from `DoBlendedAction`
  0x48C087 and `DoDiscardAction` 0x48C8C1 on the creature another creature picks up or puts down (a scan of every
  `[reg + 0x51EC]` in the image). The player's hand does not set it.
- **The lean** (0x4EBF33..0x4EBFB7): a = (h(x+d) − h(x−d)) × 0.6 / (d + d) and b = (h(z+d) − h(z−d)) × 0.6 /
  (d + d), each operation a float; then a ≥ 0.3 → 0.3 and "not > −0.3" → −0.3 (`fcomp`, `test ah, 1` /
  `test ah, 0x41`), the same for b. A lean that is not a number takes −0.3: a body of radius 0 on flat land (0 / 0)
  leans −0.3 both ways (oracle). No smoothing, no other limit, no foot placement.
- **The matrix.** Rows (cos, 0, sin), (0, 1, 0), (−sin, 0, cos) from the angle +0x84 (`fcos` / `fsin`, each stored
  as a float), post-multiplied (`LHMatrix::PostMultiply` 0x7FAFF0, this = this × M) by M = rows (1, a, 0), (0, 1, 0),
  (0, b, 1): each row r becomes ((r.z × 0 + r.y × 0) + r.x, (r.x × a + r.z × b) + r.y, (r.x × 0 + r.z) + r.y × 0),
  in that order (signed zeros: the −0 of −sin 0 becomes +0). Then all twelve cells × +0x94 and the position added to
  the translation (0x4EC024..0x4EC0A9). A point of the body rises by a × its world x offset + b × its world z offset:
  a shear in world axes after the turn.
- **When.** Its callers: `UpdateBuffers` 0x4EC5AD (the pose, from `UpdateTime` and `ResetLook`: once a game turn),
  whose world bones the drawing blends, and `DoCatchMain` 0x488600, `DoKickingAction` 0x488812, `AttemptAttack`
  0x489DEE and `DoFightActionAction` 0x48A77F (their points). So the drawn body leans as its two turn poses blend;
  nothing recomputes it per frame.
- **Oracle**: `GetPositionMatrix` run natively on a creature buffer whose vt+0x28 is a made-up land
  a x + b z + c x z + d (code written into the stub pool), nine cases: flat, along x, along z, both with the body
  turned and scaled, both limits, curved, carried, radius 0, a lean of exactly 0.3. Pinned in `test_creature_lean`.

#### The knock

Read 2026-11-19 in bw1-decomp (`Creature3D.cpp`, `HandStateCreature.cpp`) and the v1.42 `runblack.exe` (constants
peeked with the oracle). While the body's knock flag +0x5044 is set, `LH3DCreature::UpdateTime` 0x481DF0, right after
`UpdateBuffers` (0x482584..0x482B4B), knocks with eight bones (`DestructionBones` +0x4F54, 0x14 bytes each: the last
place, the radius +0xC, the bone +0x10).

- **The flag.** `StartDestruction` 0x48D8E0 sets it and takes each bone's place from the safe buffer (the turn pose
  the game reads); `ClearField5044` clears it. `StateSet` 0x484EC0 starts it entering START_FIGHT (0x16), FIGHT (0x18:
  a blow, a step, a reel), START_FIGHT_CAST (0x20), DEATH (0x1E, the faint; with `InitialiseDestructionBones` first),
  and START_STATIC and FINISH_STATIC (2, 4) when the static is the sleep (`CurrentAnim` = `C_STATIC_SLEEP`; set up
  first); it clears it entering STANDING (0), DO_STATIC of the sleep (3), FIGHT_MAIN (0x17, the stance) and DEAD
  (0x24); `ResetLook` clears it too. Every other state leaves it, so it stays on through a fight's finish, blocks and
  cast; every end of a state goes to STANDING (`StateSwitch` 0x4851A0). `StartFighting` sets the bones up
  (`InitialiseDestructionBones`) before the fight's start. `HandStateCreature::Update` (0x5B1E8B) sets them up and
  starts the knock when a slap starts the creature's reeling (`ForceIndividualAction` took) in a game of one player,
  not as the hand lets the creature go.
- **The bones** (`InitialiseDestructionBones` 0x48D7B0): the head, the anus (openblack's groin), the right hand and its
  mirror, the right foot and its mirror, the right armpit and its mirror. With h = 15 × the drawn size +0x90: the head
  h × head scale × 0.125, the anus h × 0.16666667 (0x3E2AAAAB), the hands and feet h × feet scale × 0.125, the armpits
  h × 0.125; head scale 1.8 − 0.5 s and feet scale 1.5 − 0.25 s, s the drawn size kept to 0..2 (`GetExtraHeadScale`
  0x4EC450, `GetExtraFeetScale` 0x4EC4B0).
- **The move.** The threshold is (+0x90 × 0.75)², 0.75 the float at [0x8CF138] (not 15 × 0.05). A bone whose place in
  the safe buffer less its last place has (x² + z²) + y² above it takes the new place and knocks in the map cell
  (`ftol`(x × 0.1), `ftol`(z × 0.1)), its fixed list then its mobile list, the next taken after each thing.
- **What it may knock** (`CanKnockObject` 0x481B10): never a thing without a 3D object, marked indestructible
  (flag 0x4000), a creature, the citadel heart, a tree, a storage pit, a town centre or a fragment; a villager, or an
  animal but a `Dove`, unless immovable; never another living thing nor an animated model; an abode unless a field;
  else what `CanBecomeAPhysicsObject` and is not immovable.
- **What it does.** The thing's place is its map coordinates × 1/6553.6 (0x8AA3A4). A villager or an animal within its
  `Get2DRadius` + the bone's radius × 0.3 (squared, dz² + dx², strictly less) is given `InitialisePhysics` with the
  move × 7 (0x8CF140), no spin, the creature as thrower, its player's leader status. An abode within its radius + the
  bone's whole, whose model's near-level points the bone meets (`DoesPosIntersectAnyVertices` 0x481C60: never a boned
  mesh; the submeshes with bit 0x20000000; each point through the world matrix as ((r1 × y + r0 × x) + r2 × z) +
  place, then (dz² + dy²) + dx² below the radius squared), and that `CanBeKickedByCreature` (built, not burning), has
  its `FragMesh` made if none, then `Impact` at the bone's place with the move normalised times (its length × 10) × 0.4
  and the bone's radius; nothing lost deletes the broken model, else `ApplyEffectsDueToPhysicalDestruction` for the
  creature and its player (the kick's `SmashedByCreature` is not set). Anything else within its radius + 0.3 × the
  bone's that it meets the same way is pushed as a villager is. The move is one variable through the cell: each push
  leaves it seven times bigger and each home's blow leaves it of length one, for the next thing.

## openblack

The creature's movement and body over time are components: `CreatureLocomotion` (speed towards a fraction of the top
speed, slower uphill, walk and run blended by distance), `CreaturePhysiology` (age, growth, energy and fat,
tiredness, thirst, warmth through `game_math::SigmoidThreshold`, strength, poo), `CreatureSpells` (freeze, small, big,
weak, strong, fat, thin, invisible, nice, nasty, itchy and the unfinished ones; each eases in, holds and eases out),
`CreatureFight` and `CreatureFightHud` (the duel in a circular arena and its panel) and `CreatureThrow` (the release
velocities). The porting decisions (what of raffclar's creature code is taken and what is left out) are in
[Port decisions: the creature](../project/port-decisions-creature.md).

Each species' rig (`CreatureRigLoader`) is read from its `.cbn` file's Creature block, and the spec file the block
names (`ctrspec27.txt`) is read through the blob cache (`resources::LoadBlob`) and handed to the morph reader by name
(`morph::SpecFileReader`), since 2026-10-26; before, the spec was opened from the data folder with a plain file stream.
The animations read are the same; test `CreatureRigLoaderTest.TheSpecFileGivenByItsNameGivesTheSameRig`.

**The turn on the spot.** `creature_locomotion::SpinsFor(yaw, targetYaw, lengthMs)` gives the spins and the blend's
length, `TurnIsOver` the 1e-4 end and `SpinlessYaw` the heading without spins, all in the original's yaws (a
locomotion heading h is the yaw −h, so the left spins 6, 7, 8 turn a heading down). `CreatureLocomotionSystem`'s
`StartTurn` is `InitialiseTurning` for both ways in, by the species' animations' own lengths; its `TurnStep` checks
`TurnIsOver` first when turning to face something (`TurnToFace`), and when the time is up puts the heading on the
target and, turning to face, leaves the turn to end at its next step. Tests:
`CreatureLocomotion.ATurnOnTheSpotBlendsTheSidesSpinsByTheAngleAsTheOriginal`,
`ATurnThatIsNotANumberTakesTheFirstPairAndTheIndefiniteLength`,
`WithoutAllThreeOfTheSidesSpinsATurnHasNone`, `ATurnToFaceIsOverWithinATenThousandthOfItsTarget`,
`WithoutSpinsTheYawComesRoundByTheShareOfTheStandGoneOfWhatIsLeft`. The turn and the step off are drawn as the original's one blended
animation ([the blend drawn](#the-turn-on-the-spot)): the first of the two tracks and slots carries the pair
(`CreatureLocomotion::Track::pair`, `CreatureAnimation::Slot::pair`), and `CreatureAnimationSystem::SampleBody` plays
`skeletal_animation::BlendPair` of the two in place of both, kept in `CreatureAnimation::pairBlend` while the pair,
weight and length stay; the two slots stay for the sounds. Before, the two were posed apart and their poses summed by
weight, matrix cell by cell, which squashed the body across the turn (to 0.71 of its width halfway between spins a
quarter turn apart). Tests `SkeletalAnimation.ATurnsTwoSpinsAreDrawnAsOneAnimationThatStillTurns`,
`ATurnsBlendMovesTheBonesEitherMovesFromTheStandOnTheOtherSide`. The creature spawner's Movement part shows what the body is drawn from
(each slot's animation, weight, time and mirror, a pair drawn as one with its partner, weight and time through its
length) and how far its animations are pulled towards evil or good and thin or fat (`src/Debug/CreatureSpawner.cpp`).

**The hands' start after a walk.** `CreatureObjectActionSystem` has two passes, as the original's turn: in
`ProcessApproach`, after the minds and before the locomotion (the sub-action), the hands set about what they were asked:
a walk up to the thing (`MoveTo`, so its route planning and first step come in that turn's locomotion), a turn to face
it, or the start of the animations; in `ProcessTurn`, after the locomotion (`UpdateTime`), the actions play on. A walk
that ends in the locomotion is seen by the next turn's `ProcessApproach`, so the hands start then. Its own turn to face
the thing (`CreatureObjectAction::turningToIt`) is part of acting on it: `ProcessTurn` goes straight on from a turn that
ended there. The actions on what it holds or on the thing in front of it (put down, toss away, lob, eat, keep, kick,
take from the hand) start at once only while the body is free (not moving, `creature_layers::IsPlaying` false); else
they wait, set up, and `ProcessApproach` starts them on the first turn it finds the body free (a held thing gone by
then fails them). The
pick-up, knock-down, throw and point also wait while the body plays an action of its own. Test
`CreatureObjectActionSystemTest.WhatItDoesWithWhatItHoldsWaitsWhileItsBodyIsBusy`. The last thing let go of
([the original](#movement-body-over-time-spells-fights-throws)) is `CreatureDroppedObject`: the hands write it as a put
down or a toss away starts playing (the original's Discard start; the eating, which openblack does not play through the
discard, writes nothing) and as a throw at a thing starts playing (`ThrowAtThing`, from the mind's throw at a thing;
`CreatureObjectAction::atThing`), and again as they let go of what they put down, toss away (not a creature) or throw;
`GET_OBJECT_DROPPED` gives it while it is still there (a destroyed thing's handle is no longer valid, as the original
clears it) and `CLEAR_DROPPED_BY_OBJECT` removes it, with the original's messages. Test
`CreatureObjectActionSystemTest.WhatItLetsGoOfCountsAsDroppedFromWhenItSetsAboutIt`. A take from the hand that waits so keeps
the hand's give as the original's: `GetTakingFromHand` answers only once the take plays, so the hand stays where the
player holds it until then (`HandSystem::GivingTarget`, `creature_giving::ReachFrame`); a call-off
(`creature_hand_packets::ApplyGiveCallOff`) abandons the creature's action through the mind, whose
`StopWhatItWasDoing` cancels the object action, a waiting one included, unless the creature is at its take with
something in its hand (`IsTakingFromHand`, `IsSetOnTakingFromHand`, held: the original's held-already exception). A
call-off while the take plays, before its moment (`CallOffTake`), leaves the reach playing for nothing: `Cancel`
leaves such a take alone (`IsCalledOffTake`), and at its moment the hand closes on nothing and the creature stands
there, its hands free (the moment fails it, "the giving was called off"). The creature window's Hands part says so. Tests
`CreatureObjectActionSystemTest.ACalledOffTakePlaysOnToItsMomentAndClosesOnNothing`,
`CreatureHandPacketsTest.TheGivingCalledOffEndsTheReachAndWhatTheCreatureWasAbout`. No call-off is sent once the
hand has handed the thing over (`HandSystem::HandOver` clears the give). The call-off's distance
(`creature_giving::CallsOff`) adds its squares z, y, x, as the holding hand's (`HandStateHolding::Update`
0x5B41F4..0x5B4225 in the v1.42 exe), and is compared with 15 × the body's size, more calling off; since 2026-11-14,
refitted from raffclar's 90b7a82d8 (it added from x); test `CreatureGiving.TheCallOffDistanceAddsItsSquaresFromZToX`. An action asked while the hands still play another (`Phase::Playing`, running or
in contact) is kept as `CreatureObjectActionWaiting`, in place of one asked before it; the one playing goes on to its
end, its moment included, and `ProcessApproach` sets about the waiting one on the first turn the hands are free. Until
then `GetState` answers Busy, and `Cancel` drops both. The
creature window's Hands part shows what waits. Test
`CreatureObjectActionSystemTest.WhatIsAskedWhileTheHandsStillPlayWaitsForThemToEnd`. A request during a catch
(`IsCatching`) waits the same way until the catch is over. Test
`CreatureObjectActionSystemTest.WhatIsAskedWhileItCatchesWaitsForTheCatchToEnd`. A catch is kept off only by an action under way
(`KeepsFromCatching`: running or in contact), not by a waiting request, which the catch drops as it starts. A take from the hand asked while the creature holds something is
done at once and takes nothing (`BeginAtOnce`; `Start` answers true for it). Tests `CreatureObjectActionSystemTest.HoldingSomethingItTakesNothingFromTheHandAndTheTakeIsDone`,
`OnlyAnActionUnderWayKeepsACatchFromStarting`. As it sets about the take (`BeginAtOnce`), it reaches for what the
player's hand holds then, and the take fails when the hand holds nothing or there is no hand. Test
`CreatureObjectActionSystemTest.TheTakeFailsWithNothingInThePlayersHandAndReachesForWhatItHolds`. The creature window's Hands
part shows, while it sets about the action, whether it turns to face the thing or waits for a walk to end. Tests
`CreatureObjectActionSystemTest.AfterAWalkTheHandsActFromTheNextTurnAndStraightAfterTheirOwnTurn`,
`CreatureLoopTest.TurnCallsTheServicesInOrder`.

**The lean.** `creature_lean` (`src/Creature/CreatureLean.h`), pure: `Sample` (the four points, the carried case),
`FromHeights`, `Leaned` (the product in the original's order) and `Model` (then `affine::Model`'s scale and
position). `creature_pose::LeanedModel` takes the land (`GetHeightAt`, as the sway's kick), the radius
(`creature_morph::Radius(DrawnSize, restHeight, reach)`) and `HeldByCreature` for +0x51EC; without the land or the
body's measures it places the body upright. `CreatureAnimationSystem::PoseTurn` places the turn's pose with it, so
the drawn body (the blend of the turn poses) and every reader of the turn's pose lean. The kick's point (`KickPoint`:
where the foot meets the thing, for a home's blows and a tree's creak) is placed with `LeanedModel` too, as
`DoKickingAction` places it (test `CreatureObjectActionSystemTest.TheFootMeetsWhatItKicksWithTheBodyLeanedOntoTheSlope`).
The fight's choice of a blow (`CreatureFightSystem::AttemptBlow`, the original's `AttemptAttack`) places each blow's
own point with `LeanedModel` at where the turn takes the body, as the original places it with the leaned matrix (test
`CreatureFightTurnsTest.ABlowsPointsArePlacedWithTheBodyLeanedOntoTheSlopeWhereItsTurnTakesIt`, which pins the
placement the fight's readers take). The blow's test as it plays (`CreatureFightSystem::TestHit`, the original's
`DoFightActionAction`) places the striking bone and the groin, and so the puffs at the bone and the lines that test
the hit, with `LeanedModel` at where the turn's move left the body.

**The faces** ([The faces a creature pulls](#the-faces-a-creature-pulls)). A step's face is a `creature_face::Cue`
(`Step::face`, `Cue::None` for none), chosen by `creature_face::Choose` as the face functions choose, with the
variety `IdleMind::faceVariety`. `creature_mind::PullFace` pulls it as the step starts and again every
`k_FaceRepeatSeconds` (4.2 s, 42 turns) while it lasts; the fight's anger goes through the same function
(`ShowFeeling`). Only `Cue::Idle` draws, `random(10)` for its pick, then every face that is pulled draws the variety's
`random(7)`; `Cue::None` and the cues whose faces are pulled elsewhere (stroked, tattooed, lost, told) draw nothing
(fixed 2026-10-18: every cue, `Cue::None` too, drew the idle pick before). Tests (`test_creature_mind`):
`CreatureIdleMind.TheIdleFaceDrawsItsPickThenTheVarietyStep` (the oracle's two seeds),
`EachReason/CreatureIdleMindOtherFace.DrawsOnlyTheVarietyStep/<cue>` (one per other cue), `NoReasonDrawsNothing`,
`AReasonWhoseFaceIsPulledElsewhereDrawsNothingHere`, `AStepWithAnotherFaceDrawsOnlyTheVarietyStepAsItStartsAndAgain`.
The creature spawner's **Feel** buttons pull each cue's face through `ShowFeeling`, and its face line shows the face
pulled.

#### What openblack does with the turn's pose

- `ecs::components::CreatureTurnPose` (`src/ECS/Components/CreatureTurnPose.h`) on the creature: `current`
  (+0x5178), `previous` (+0x5174) and `frozen` (+0x5180 while +0x5270 is set). Empty bones are "no pose yet": a
  reader then has no bones, as a spell then keeps its old hand position.
- `creature_turn_pose` (`src/Creature/CreatureTurnPose.h`), pure: `Step` (the step above), `LivedMs` (the turn's ms
  at the playback scale), `ClockFor` / `ClockOfTurn` (the three clocks from one whole number, pinned to the oracle's
  numbers; `ClockOfTurn` gives the turn's advance its clock), `Advance` (once per pose: previous = current, current =
  the new one, and the first time previous too), `Freeze` / `Reconnect`, `Safe` (`GetSafeBuffer`), `BlendInto`
  (`fn_004EECD0`), `Drawn` (`PrepareForDrawing`'s blend, f taken up to 2), `InWorld`, `MirrorBone` (the file's table,
  `CreatureRig::fileTail`) and `LeafMean` (`fn_0083A0E0`; openblack's skeletons put a bone's first child at the
  lowest index and its siblings in index order). Tested with made-up bones (`test_creature_turn_pose`).
- `creature_layers` (`src/Creature/CreatureLayers.h`), pure, in whole ms: `AdvanceOnce` (`AdvanceSimple`),
  `AdvanceLooping` (`AdvanceCyclic`), each giving the new time and the stretches passed (`TimeAdvance::Passed`, in
  the order `CheckSounds` looks at them, so the sound queue of `CreatureSoundQueue` can take its moments from them),
  and `AdvanceFaceByTurn` (`OperateFace`, the `>> 2`) over a `TurnFace`. Pinned to the oracle's cases above
  (`test_creature_layers`). On them, the layers' turn: `AdvanceFaceLayerByTurn` (the face's times taken to whole ms,
  and relaxed, its cue cleared, once let go of), `AdvanceGestureByTurn` (the gesture's cut to its end, above; a
  blow's wobble too) and `AdvanceBodyByTurn` (an action played once, a sequence's start and its end are over the turn
  their step reaches their end, played to it by `AdvanceOnce`; until then, and in the loop, `AdvanceLooping`). A loop
  told to end (`creature_layers::EndLoop`: the mind's end of a sit, a sleep or a static, the fight's get-up, the walk
  that gets the creature up, the Creature Cave's copy) starts its end at 0 and plays it on by the same turn's step,
  as an end does, as [A loop that ends](#a-loop-that-ends-its-end-plays-in-the-same-step) shows; the caller gives the
  end's own length (before 2026-10-18 the end only started in that turn and every end ran one turn behind). A start
  that reaches its end starts the loop at 0 and moves it on by the same whole step (`LayerByTurn::then`, queued for the
  sounds after the start as `TurnPassed::nextAction`), unless the loop holds (the faint), is missing or is already
  told to end (before 2026-10-18 the loop stood at 0 for that turn). A start already told to end, and not held, goes
  from its end straight into the sequence's end, moved on by the same step with `AdvanceLooping` (passed as `then`),
  whether it is over seen on the next turn (before 2026-10-18 it went on to the loop, and the end started a turn
  later). A held start (the faint, the only sequence that holds its loop) told to end cuts to its getting up at once,
  which plays as an end does in that same turn (before 2026-10-18 the fall played out first). A dance's start that
  reaches its end leaves its first move wanted with the turn's real ms already played, or, told to end, goes into its
  finish moved on by the step with `AdvanceLooping` (before 2026-10-18 both stood at 0 for that turn). The moves'
  own timing (each lasting the dance's milliseconds) is raffclar's port, not yet compared with `DO_DANCE`'s.
  A faint's fall played to its
  end leaves the creature lying at the time the fall was at before that step, its last stretch passed, and that time
  never moves while it lies (before 2026-10-18 it showed the fall's first frame for that turn, then lay one
  millisecond short of the fall's end).
  The callers give the three animations' lengths
  (`BodyLengths`, `BodyDurations`). Each gives what of its animation it passed. The float `AdvanceBody`, `AdvanceFace` and `AdvanceGesture` are left to the
  Creature Cave's copy, moved by its frames.
- **The turn's advance.** `CreatureAnimationSystemInterface::AdvanceTurn`, called in `creature_loop::ProcessTurn`
  just before `PoseTurn` (where `UpdateTime` advances, before its `UpdateBuffers`), moves each creature's layers once
  a turn by `ClockOfTurn(playbackScale, MsPerTurn, DrawnSize)` (neither flag is set by anything yet), in the
  original's order (`AdvanceTurnLayers`): the face by the ms, the gesture by the step (a landed blow plays no wobble layer), the breath by
  the seconds, the body's action by the step, the head by the seconds. The work is in `CreatureAnimationSystem`. A creature whose rest pose is not built for
  its shape, or without its rig or stand, moves nothing. The frame (`Update`) no longer moves any layer or the
  breath: it samples the layers as the turn left them (before, the frame's `AdvanceLayers` moved them by its
  `FrameClock`, in float ms, about a turn late). `AdvanceTurn` is characterised with fake layers: one turn of 100 ms
  at size 1 moves the body by a 117 ms step and the face by 100 ms; a frozen case at scale 0.5 lives 50 ms, step 58. The blink counts the ms the creature lives in the turn
  (`LivedMs`), not the 100 of the turn. What each layer passed (`TurnPassed`, in the order the original checks its
  moments) is handed back by `AdvanceTurn` (`creature_loop::ProcessTurn`, `src/ECS/CreatureLoop.cpp`), and the sounds
  are queued from it once a turn (`creature_audio::QueueTurn`, c17e99575; see
  [The creature's sounds](../audio/creature-and-interface-sounds.md#the-creatures-sounds)); the original's
  `PlayQueuedSoundEffects` comes before the face.
- `CreatureAnimationSystemInterface::PoseTurn`, called last in `creature_loop::ProcessTurn` (after the miracles and
  the autoscale, which change the size, as `ProcessSpells` and `SetSize` come before the original's pose), fills
  `current` through `Advance` with the body sampled as it plays at the turn's end
  (`creature_loop::AnimationInputsAt(1)`: the fight's, the walk's and the object actions' animations at the whole
  turn, in the frame's order), placed by the creature's Transform at the scale it is drawn at, leaned onto the land
  there (`creature_pose::LeanedModel`, `creature_pose::DrawnScale`; [The lean onto the slope](#the-lean-onto-the-slope)).
  It only samples: no animation clock moves. The spell info reads this turn's pose, as openblack's creature loop runs
  before the magic's turn (`Game.cpp`, then `creator::UpdateSpellInfo`).
- **What openblack draws now.** Every frame, after the body is posed, `CreatureAnimationSystem::Update` gets the turn
  fraction f (the game clock's, 0..0.99, passed from `creature_loop::UpdateFrame`) and sets
  `CreatureAnimation::drawnBones` to `Drawn(pose, f)` (`PrepareForDrawing`'s blend) seen from the body's drawn
  matrix: `creature_turn_pose::RelativeTo(row, bones)`, the row's inverse times each bone, in double. openblack's 4×4
  matrices blend the same twelve values and keep the bottom row (0, 0, 0, 1). The instance row
  (`ecs::DrawnBodyModel`) stays what it was, so the land melting, the light, the culling, the sorting and the hair's
  light keep it; the GPU's row × drawn bone is the original's blended bone, rounded to a float, and the body is placed
  by the blend alone. So the body is drawn one turn behind the game, between its last two turn poses, and the pen's
  size grows smoothly within each turn instead of stepping once a turn. `creature_turn_pose::BonesDrawn` chooses the
  drawn bones over the frame's own pose (`boneMatrices`) for the body and its shadows (`ecs::PosesByInstance`,
  `creature_draw::Body::bones`), the eyes, the hair's roots and the drawing of a held object (not its per-turn
  placement, which is hashed).
- The drawn bones are empty, and the body is drawn as the frame poses it, when it has no turn pose yet, when a turn
  pose has not as many bones as the mesh, and while it is drawn in the hand or in the physics (both move it every
  frame; what the original draws for a held creature is open). The frozen copy is not drawn: `PrepareForDrawing`
  reads +0x5178 and +0x5174 directly. A teleport (`ecs::SnapTurnStart`: a script's SET_POSITION, the hand's release,
  the end of the physics) drops `current` and `previous`, keeping `frozen`, so the body is drawn as the frame poses
  it until it is posed for a turn at its new place; the original re-poses at once and copies +0x5178 into +0x5174
  (`ForceMoveMapObjectWithoutWalking`), so ours differs for at most the rest of that turn. Nothing of this is hashed
  and no random number is drawn for it.
- **Which pose each reader takes:**
  - **The footprints**: openblack keeps the drawing's blend in the world (`CreatureAnimation::drawnInWorld`,
    `CreatureAnimationSystem::DrawnInWorld`) beside the drawn bones, and `creature_loop::UpdateFrame` plays the
    sounds the drawing has reached before `CreatureAnimationSystem::Update` blends the body again, so
    `FootprintSystem::Step` lays the print under the body as it was last drawn. A body not drawn from its turn poses
    (in the hand, in flight, before its first turn) lays it under the frame's pose and its drawn matrix, as before.
  - **The hand's touch**: the capsules and stroke parts (`CreatureHandSystem`'s `BodyOf`, `PartsOf`) take
    `creature_turn_pose::BonesDrawn` under the drawn matrix; the hand's update runs after
    `creature_loop::UpdateFrame`, so it sees that frame's blend. The capsules themselves stay a stand-in for the mesh
    test.
  - **What the creature holds**: since 2026-11-29 the held thing's Transform is the creature's place, taken as each
    of its turns starts (`CreatureObjectActionSystem::StartCreatureTurn`, as the original's `ProcessState` copies it;
    [mind.md](mind.md#pending)); the palm of `CreatureTurnPose::current` is read only as it lets go (a body not posed
    for a turn yet, or posed with other bones, as the frame poses it under its Transform). The drawing takes the drawn
    bones (`UpdateHeldDraw`). Since 2026-10-30 the drawing is the original's (`FillHeldObjectMatrix` 0x48F280, matched in
    bw1-decomp Creature3D.cpp:6775): the hand bone's rows (its mirror's in the left hand) made of unit length
    (`NormaliseMatrixOnly` 0x7FB5C0, summed x, y, then z: the oracle gives `affine::NormaliseRows`' bits), times the
    thing's scale, the Y and Z rows swapped, then X and the new Z turned back in the right hand, X and the new Y in the
    left; the origin at the grasp point less the new Y row set to the length height × hold lowering
    (`LHPoint::SetSize`: lowering / sqrt(x² + y² + z²)); the grasp point is `GetGraspPoint`'s leaf mean (since 2026-11-29 `GraspOf` over `creature_turn_pose::LeafMean`, and at the take and the let go `creature_turn_pose::EndsFrom` sampled at the moment, as the original's let go sets the thing's place to it; before, the hand bone and the bones right under it). `creature_hold::Place`, the lowering by the hand's hold class
    (`ecs::hold_lowering`); tests `CreatureHold.*`; readout in the creature spawner's Hands section. A creature held by
    a creature is placed by the holder's turn as the original's `UpdateTime` places it (0x482B53..0x482BBF, bw1-decomp
    Creature3D.cpp:1686-1691): once the holder has its pose for the turn, the held body's own origin goes to the grasp
    point of the holder's hand in that pose (`GetGraspPoint`, the mean of the ends under the hand:
    `creature_turn_pose::LeafMean`), its own heading kept, and it is posed there (`CreatureAnimationSystem::PoseTurn`);
    it is drawn from its own turn poses, as any creature (its draw through the holder's `DrawNow` case 1, 0x48F550,
    draws the same body). The take does not move it: the original's take of a creature (`DoBlendedAction`, bw1-decomp
    Creature3D.cpp:5667: `DropHeldObject`, `SetInCreatureHand`, `SetInHand(true)`, `RemoveMapObject`) leaves its place
    and heading alone, and the same holder's `UpdateTime` then places it at the grasp point after the actions; ours
    leaves it where it stands and `PoseTurn` places it in the same turn. Since
    2026-10-30 the per-turn Transform and the take (`TakeIntoHand`, `TakeCaught`) are placed by the same turn and hang
    from the bones the turn reads. As the hand puts a thing down, tosses it away or throws it, it takes the angles of
    that matrix at its scale (`UpdateHeldObjects3Angles` 0x48CA10: `GetYXZ`, then `SetXYZAngles`, from the last turn's
    pose, in `DoDiscardAction` 0x48C6C0 for 95 and 97 and in the throw), through `affine::DecomposeYXZ` and
    `placed_turn::SetAngles`; test `CreatureObjectActionSystemTest.WhatItPutsDownTakesTheAnglesOfItsHandsBoneAsTheBodyWasPosedForTheLastTurn`,
    readout of its angles in the spawner. 🔍 By the C (bw1-decomp Creature3D.cpp:5830-5902, not run), the gentle lob (98) has no release time in that switch and lets go with no angles and
    no physics in the original; ours still throws it gently (Pending). The held thing's own place is the creature's,
    copied as each of its turns starts, and the hand's only as it lets go; ours since 2026-11-29
    ([mind.md](mind.md#pending)).
  - **The leash's collar**: `CollarPoint` (`LeashSystem`) takes `creature_turn_pose::BonesDrawn` under the drawn
    matrix, in the frame's leash update, after the creatures are drawn; for the rope's end, a creature it is tied to,
    and the rope's seed alike.
  - **How far through the body's action is**: `CreatureMindSystem::ForceAction` reads `body.timeMs`, which the turn's
    advance moves in whole ms, so it already reads the same time; the test is `creature_feedback::MayInterrupt` (at
    or below is refused; the float share compared with the slap's float and the stroke's double,
    `k_SlapInterruptsAfter`, `k_StrokeInterruptsAfter`). Before, a share exactly at the slap's 0.35 was let through.
- Not yet as the original:
  - what still reads the frame's time or pose: the frame still samples the body every frame (`boneMatrices`), which
    no game reader takes now but the fight's body (the sounds are queued by the turn, `creature_audio` sound queue, and each
    frame plays those the drawing has reached, as the original); the object
    actions' drawing between turns (`SlotsAt`) still looks ahead by the float rate, though their turn now steps by the
    whole `AnimTimeInc` (`creature_turn_pose::Step`); a still turn's stand track follows the breath, where the
    original's stand time stays put; below the still speed the gait keeps the last turn's tracks at their end, as
    the original's `AdvanceMovementAnimations` 0x48D940 changes nothing there (its run
    weight past running speed is unclamped, as ours since 2026-11-22: the blend's plain weighted sum, `CombineFloats`,
    as `skeletal_animation::BlendInMeshSpace`); the object actions drawn through `SlotsAt`; the Creature Cave's copy by
    its frames as floats;
  - +0x4A90 (real-speed animations) and +0x5730 (`EndAnyAnimsRapidly`, which doubles the step and halves the
    gesture's share) are not set by anything, and `UpdateTime`'s skip gate ([0xD00DE4], the mind's +0x20CE8) is not
    modelled;
  - the pose is made in mesh space and placed, with the slots blended as local poses (the head, hands, feet and
    eyes are grown by the drawn size as the original's `UpdateBuffers` grows them, see
    [The eyes' size](drawing.md#the-eyes-size-and-a-young-creatures-bigger-parts));
  - the fight's body still reads the frame's pose under the Transform; the hand freezes the pose as its CREATURE state
    begins and reconnects it at the end packet ([hand states](../hand/states.md#the-hand-on-a-creature-in-openblack));
  - what the creature holds is turned with the creature's Transform, not by its hand bone's normalised rotation as
    `FillHeldObjectMatrix` turns it; the palm at an action's moment, when the animations can't give it, falls back to
    the frame's pose.

#### The knock in openblack

`creature_knock` (`Creature/CreatureKnock.h`) holds the knock's rules as pure functions; `ecs::creature_body_knock`
(`ECS/CreatureBodyKnock.cpp`) runs it on the `CreatureKnock` component, as [The knock](#the-knock) describes. The
body's state changes reach it as marks, taken as the creatures' turn begins and again after their animations move on,
before the bodies are posed, so that a start reads the turn pose before: the fighter's last start or stop since it
looked (`creature_fight::Enter` leaves it, `FightMark`), then a change of what the body plays (`BodyStateOf`,
`BodyMark`: standing, the sleep's three parts, the faint's three parts; a body the fight plays is the fighter's), then a
slap that made the creature reel (`CreatureHandSystem`). The knock runs once the bodies are posed
(`ecs::creature_loop`), the creatures one after the other rather than each within its own update. A home is struck
through `BuildingDamageSystem::StrikeWithoutBody`, a pushed thing flies through `DynamicsSystem::AddObject` as the
creature's throw for its player. `OPENBLACK_CREATURE_KNOCK_TRACE` logs each start, stop, push and strike. Not ported:
the network game's one-player test for the slap (openblack plays alone), and a knock flag kept in a saved game (a
loaded creature starts with its knock off; not read whether the original saves it).

### Test hooks

None of the page's own; the creature's debug controls are listed in [Debugging](../project/debugging.md).

## Pending

- **A cycle played mirrored** (issue #231): ported 2026-11-21 from `CAnim::FillBuffer` 0x860E00 (bw1-decomp
  `CAnim.cpp:1038`): each bone of the cycle fills its mirror bone, its keys' angles as (x, −y, −z), its move about its
  own stand place flipped in z (in x for the root, in y for bone 1 of a bear) and set off from the mirror bone's stand
  place, and a bone the cycle leaves alone stands as the stand has its mirror bone (`skeletal_animation::SampleCycle`
  with a mirror; tests `SkeletalLayers.AMirroredAnimationMovesTheOtherSide`,
  `AMirroredBonesMoveFlipsAboutItsStandAndSetsOffFromItsMirrorsStand`); a mirrored layer (`ModifyBufferByDifferenceFromFrame`,
  `CAnim.cpp:1210`) takes the bear's flip too (`skeletal_animation::AddLayer`, test
  `SkeletalLayers.AMirroredLayerFlipsABearsBoneOneInY`); the bear (`LH3DCreature::IsBear`) is the creature file's number
  just before the mirror table from version 21 on, before that the brown and polar bears' files
  (`CreatureRig::IsBear`, `CreatureAnimation::bear`). Before, openblack sampled the cycle unmirrored and reflected the
  poses in the mesh's space (`skeletal_animation::MirrorPoses`, now used by no draw). Compared 2026-11-21 with the original's
  fill through the oracle (`CAnim::FillBuffer` on a cycle of two frames at its middle, bones 0 and 1 keyed, the mirror
  pairing 1 and 2, the inverse square root's table built as the game builds it): every bone's rotation and place, for an
  ordinary creature and for a bear (bone 1's move flipped in y), the same bits (test
  `SkeletalLayers.AMirroredCycleIsFilledAsTheOriginalFillsItForACreatureAndABear`). The readout
  `OPENBLACK_MIRROR_POSE_TRACE=<bone>` logs that bone's pose for every animation the body samples mirrored.
- **The turn on the spot, not compared yet** (our `TurnToFace` turns through the spins however small the angle, as
  `StartTurningAction`, since d660d9ba8; before, it faced a point within π/12 at once): the step +0x48BC goes by the body's whole-millisecond step since 2026-11-23 (test `CreatureLocomotionSystemTest.TurnToFaceTurnsOnTheSpot`); the steps' pair (`GetStartState`'s motion 5 reads the same two
  constants and builds a `CAnim` too) keeps `PairFor`'s division and clamp. Still open with it: a run-time read of
  a turning body's heading against ours. Three runs of the original broke at `GetPositionMatrix` (`run_original.sh`
  with `--bp 0x4EBE10 --regmem ecx+0x78:16`): from land1_creature_initial_u1118 and land1_leash_house only the two
  load-time bodies were posed, none in the 75-100 s after Continue; the third, meant for the original's own Land 2
  save, loaded another run's slot-20 save (the lock was then taken after the slot's copy) and faulted at Continue, so
  land2_resumed_save60 is still to be run.
- **The lean onto the slope** ([The lean onto the slope](#the-lean-onto-the-slope)), ported, still open:
  - the turn pose, the kick's point, the blow's choice and the blow's test take `LeanedModel`. The catch's one reader
    is the side step's end, which only `IsDestinationValidAndClear` reads; that test is ported with the lean (the end
    through the body's leaned placement, the square searched (`ftol`(x / 80), `ftol`(y / 80)), the point's height and
    not its z, 0x4837AB..0x4837D5; `route_plan_world::IsStepEndClear`, [the catch](hits-and-catch.md));
  - a creature is never in the player's hand and never flies, in either game: the only way into the hand,
    `PlaceObjectInMagicHand` 0x5DA6F0, refuses anything whose `ValidForPlaceInHand` (0x5DA73B) is not 1, and
    Creature's 0x473F60 returns 0; `PhysicsObject::AddObject` 0x6443A0 tests `CanBecomeAPhysicsObject` first
    (0x6443AD) and Creature's 0x479D10 returns 0. openblack has both rules (`PlaceInHandRule::Never` for a creature, no
    Creature in `DynamicsSystem::CanBecomeAPhysicsObject`), so its upright `HandDrawPose` and `PhysicsDrawPose` draws
    are never used for a creature. A creature held by another creature is posed at its holder's grasp point with
    +0x51EC set (the holder's `UpdateTime`, 0x482B53..0x482BBF), so all four heights are its own and it does not lean,
    as openblack's carried case (`creature_lean::Sample`, `HeldByCreature` in `creature_pose::LeanedModel`); a body of
    radius 0 would lean −0.3 both ways there, and no shipped creature has one;
  - the land's height (compared 2026-11-20): `LH3DCreature::GetAltitude` 0x47F720 takes `ftol(x × 65536 × 0.1)`,
    the product exact and then rounded once by 0.1f, and `GetHeightAt`'s `map_coords::ToFixed` takes `x × 6553.6f`;
    6553.6f is 65536 × 0.1f exactly, so both round the same real product once and give the same map coords, then the
    same integer triangle read (`LandIsland::HeightAt`); the turn's cos and sin: the original's `fcos` / `fsin` stored
    as floats against `affine::AngleY`'s double `cos` / `sin` stored as floats, the same bits for 4000 angles (3000 in
    ±π, 1000 in ±20) through the oracle on `LHMatrix::SetYXZMatrixOnly` (the same x87 instructions); the angle's
    convention (compared 2026-11-22): the body's yaw +0x84 is `heading_from_direction_vector` 0x7FAA50 of the way it
    faces (`GetLookDirection` 0x480C90 returns it, `atan360(−z, x)`), and openblack's heading is
    `creature_locomotion::HeadingFromDirection`, the negation of `affine::GetYAngle` (`ArcTanOctant(−z, x)`, the same
    function), so `-toHeading` is +0x84 for the same facing and `AngleY(-toHeading)` builds the same rows; a body
    loaded from a save starts at 0 in both (the original's two bodies made at the load are posed at angle 0, run
    below; openblack's archetype reads no heading). The
    idle mind's and the dance's facing tests (`creature_locomotion::HeadingOf`, `atan2(−x, −z)`, against the locomotion
    heading) take the same convention: `atan360(x, y)` is the angle of (x, y), so `heading_from_direction_vector` is
    atan2(x, −z) and `HeadingOf` and `HeadingFromDirection` both give its negation, as the original's facing tests take
    it (0x502E70: |`angle_correct`(the way to the point − the body's heading)| over π/2; `TurnToFacePos` 0x501660 over
    π/8). Since 2026-11-22 the idle mind's four (the camera watches, the hand watch, a script's point) wrap the angle
    once with `affine::WrapAngle`, the port of `angle_correct`, not the locomotion's remainder wrap, and a script's
    point exactly π/8 off needs no turn ([Turning to the focus](script-control.md#turning-to-the-focus)); the dance's
    test is not checked against the original.
- **The body posed for the turn** ([The body posed for the turn](#the-body-posed-for-the-turn)):
  - the gates [0xD00DE4] and [0xD00DE8] are 0 at load and no writer is found; the creature plainly animates, so only
    a run-time read settles it (what turns them off: a mind turned off by a packet, the citadel?); **verify with
    xref/oracle**: `python xref.py writers 0xD00DE4`;
  - [0xBE007C] (the extremity scaling on, 1 in the file): only the read at 0x4EC0C1 was found;
  - several creatures: the original poses each inside its own `ProcessState`, and openblack each inside its own turn on the living list since 2026-11-23 (`creature_loop::ProcessCreature`);
  - whether the body's position moves inside `UpdateTime` (`StateAction`) or in `ProcessSubAction`, and
    `fn_004EBE10`'s operand order;
  - +0x4A90: which bodies play at the real ms (its writers are not read); +0x5730 is `EndAnyAnimsRapidly`;
  - whether our `DrawnSize` is the original's size +0x90 at `UpdateTime`'s time (`SetSize` runs before it in
    `ProcessState`);
  - the layers: which of openblack's face and gesture are +0x5738 and +0x49AC (the sway's leans 0xC2..0xC5
    and its springs are ported, [Struck by a thrown thing](hits-and-catch.md#struck-by-a-thrown-thing));
  - the purposes of `fn_0048B650`, `fn_0048F200` and `fn_0048BAB0`; the caller of the function at 0x4912F0; when
    `fn_00490460` runs in the turn;
  - the fight's look-ahead (0x48A791..0x48A8C2) writes +0x5180 without checking +0x5270;
  - the drawn bones' (+0x47F0) readers are not all known (the creature-side ones found: `fn_0048F550`,
    `fn_0068E430`, `DrawFightSparkles`, `Creature::Draw` 0x517DC8, `fn_00483290` 0x4834C6, `fn_005CFDE0`,
    `fn_005D3DD0`, `HandStateCreature::Update`); `fn_0048F280` places the carried object twice, from two poses;
  - what `fn_0048F180` does (from `FallingSpell::Close` 0x526580);
  - the hair's per-frame time (`fn_00848350`): its argument at 0x4ED553 ([esp+0x14]) is not decoded;
  - the reconnect's look reset and re-pose, the re-poses inside `StateAction`, the two per-turn caches and every reader wait
    on the 3D creature's states.
- **The animation clock, still to port** (each its own measured commit): the object actions take the turn's step
  as whole ms (`action.timeMs += Step(LivedMs, size)`), which moves the catch's grasp and the kick's contact moments
  by up to a turn; the walk's `(long)` cycle times and the
  integer run ratio. The fighters' step, `(long)(GetFightMul() × IntTimeInc)`, is ported (`creature_fight::TurnAdvanceMs`, 2026-11-21). The turn clock's readout (ms, step, seconds) is in the creature spawner's Body part
  (`src/Debug/CreatureSpawner.cpp`, fdbf4d95b).
