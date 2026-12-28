# Animals: species and the turn

## Summary

The original's animals are three classes: the grazers (sheep, tortoise, cow, horse, pig: the Cow class), the
predators (lion, tiger and leopard on the Lion code, and the wolf) and the birds (crow, dove, swallow, rock dove,
seagull, bat: the Dove class). Each turn an animal counts its hunger, tiredness and urge to breed and runs its state:
grazers wander with their flock, graze, sleep standing and breed; predators also hunt (stalk, sprint, pounce, eat),
have lairs and may take villagers; birds fly legs round their flock's home and never land. bw1-decomp has only empty
stubs of the animal code, so everything here comes from the executable.

openblack ports the whole animal AI; an audit of the animal AI found differences, listed in Pending. Their
reactions, flocks, bodies and the hand are on [Animals: reactions, flocks and bodies](animal-life.md); their walk round
obstacles on [Walking round obstacles](wall-hugging.md).

## The original

### Turn

Every turn, after the villagers (in the one living list, see [The turn](villager-states.md#the-turn)):
TurnsSinceStateChange + 1; if the state has the needs flag (info.dat `animalStateTable.field0xa4`) `ProcessNeeds`
(hunger, sleep, breeding +1 up to their info.dat maximum; the leader counts its turns as leader); then the state's
function (`g_AnimalStateTable` 0xD12108). There are no entry / exit clips nor speed changes per state
(`Animal::SetStateSpeed` empty). `SetTopState`: exit filter (in the hand only FLYING, LANDED or death; flying only
IN_HAND, LANDED or death), state, counter to 0 and the state's clip. `PlayAnimThenSetState`: WAIT_FOR_ANIMATION with
the clip unchanged until turns × 100 ms ≥ its duration.

- `Animal::SetStateSpeed` is at 0x41A2B0 (empty). `Animal::GetFinalState` 0x41A240: the top state if the table marks
  it final, otherwise the destination.
- The exit filters of the hand and of flight are `Living::ExitInHand` 0x5ED500 (only FLYING, LANDED or dying) and
  `Living::ExitInFlying` 0x5ED540 (only IN_HAND, LANDED or dying).
- <a id="the-exit-functions"></a>The exit functions. `Animal::CallExitStateFunction` 0x41A2C0 calls the exit of
  `GetFinalState` (vt +0xB04), the field at +0x20 of its row in `Animal::StateTable` 0xD12108 (rows of 0x90 bytes,
  nine 16-byte member pointers; the column is written by the table's initializer 0x5AC9F0), with the new state; no
  exit → 1. The exit column, read from that initializer's stores (each entry a vcall thunk; the Animal vtable
  0x8AB7CC sends +0x914 to `Living::ExitInScript` 0x5ED9C0 and +0x930 to `Living::ExitMoveToPos` 0x5EDDA0 for
  every animal class), matches bw1-decomp's `Animal::StateTable`:
  - vt +0x930 `ExitMoveToPos`: 1, 2, 3, 27, 28, 29, 41, 42, 44. `CircleHugInfo::Reset` 0x60A9F0 on +0x70
    (0x5EDDA7), target +0x60 = 0 (0x5EDDAC) → 1.
  - vt +0x914 `ExitInScript`: 4 only. `CircleHugInfo::Reset` first (0x5ED9C4..0x5ED9C8), whatever follows;
    `IsDancing` vt +0x978 read and unused; `Animal::IsScriptState` 0x417570 (info.dat state +0x24, our
    `field0x14`: 4, 5, 27) → 1. Otherwise the DataForScriptRemind is made if missing and keeps `GetFinalState` in
    mind (0x5ED9FB..0x5EDA33), then `Living::ExitNoChangeState` 0x768780: `Animal::IsScriptInterruptableState`
    0x417590 (state +0x28, our `field0x18`: 4, 10, 11, 13..18, 24), `IsStateForInterface` 0x417070 (next = 24
    IN_HAND) or `Animal::IsStateExitFunctionSameAs` 0x41B100 (the 16 bytes of the two states' exit entries equal, or
    both empty; only state 4 has this exit) → 1, else 0. So IN_SCRIPT, and a walk whose final state is IN_SCRIPT, only
    lets the animal go into a script state, an interruptable one or the hand. The villagers' side of the same function
    is on [Villager speed and scripts](villager-speed-and-scripts.md#the-original).
  - vt +0x910 `Animal::ExitReaction` 0x41B170: 6..9, 19..22, 25, 26, 30, 49. `CircleHugInfo::Reset` first
    (0x41B177), then the reaction is stopped (vt +0x998) unless the next state has the same exit (vt +0x96C) → 1.
  - vt +0x920 `ExitInFlying` (10), +0x924 `ExitInLanded` (11, → 1), +0x934 `ExitBeingEaten` (18, → 1), +0x91C
    `ExitInHand` (24). Every other state has no exit.
  - `CircleHugInfo::Reset` (the same in the exe as in bw1-decomp): `SetObjectPtr(NULL)` 0x60A770 (off the hugged
    object's walker list, +0x70 = NULL), TurnsToObj +0x74 = 0xFF (0x60AA17), EntryDistance +0x76 = 0 (0x60AA1B), off
    the look-ahead sets and the extended entry distances (0x60AA21..0x60AAB8).
  - info.dat's animal state table (`Scripts/info.dat`, 53 rows of 0xA8 bytes from the file offset 0x833BC, name at
    +0x24): final (+0x1C in the exe, our `field0xc`) for every state but 0..3, 23, 28 and 29.
- `Animal::ProcessNeeds` 0x417DC0. `Animal::CheckNeeds` 0x418450 returns 3 ready to breed (otherwise the breed counter
  restarts when the flock is full), 1 hungry, 2 sleepy, 0 none. Every reader of the age asks for the live age:
  ProcessNeeds 0x417DFD, `Cow::ReactToAnimalNeeds` 0x41D333 and `Animal::IsChild` 0x41BB06 all do `call [eax+0x8D0]`
  (`Living::GetAge` = (turn − birth) / 1500), then `cmp eax,[info+0x138]`.
- `Living::ProcessLiving` calls ProcessReaction first (0x5EC8C6), then ProcessState 0x417EE0, whose first instruction
  is `inc word [esi+0x90]` (0x417EE6).
- At the start of a turn a target (+0x60) that is no longer available is dropped, and the flock's +0x84 likewise
  (fn_00417E90, called again just before the state function, 0x417F61); a young one grows four times a year, every
  1500 / 4 turns (fn_004179F0). The food target (+0xFC) is dropped when it is not available (vt +0x2C, 0x417F2B) or
  when its `GameThingWithPos::Flags` +0x24 & 4 is set (0x417F38): that bit (`UNAVAILABLE_FOR_STATE_CHANGE`) is set
  only by the magic hand's add to the hand (fn_005FAFC0, `or byte [esi+0x24], 4` at 0x5FB014), so it is the thing the
  player's hand holds ([script commands, IN_HAND](../scripts/script-commands.md)). Then the counter +0x58 is 0, the
  state DECIDE_WHAT_TO_DO (0x2B, vt +0x8E8) and the turn ends (0x417F3E..0x417F5E). ✅ [V: xref, the exe's bytes]
- `Animal::InteractDecideWhatToDo` 0x417D80 (vt +0xB88): with a flock (+0xB8) `LookForFlocksInSpiral(Pos, info, 2 ×
  domainRadius (+0x25C), merge 1)` 0x41A690 (0x417D83..0x417DA2), then `StartWander` (vt +0xB48, 0x417DAB): the Dove
  class has its own, `Animal::StartWander` 0x417C90 serves the grazers, the hunters and the SpellWolf.
- `Living::GetNumTurnsToDieOver` 0x5EC3E0 = 600 (the corpse time).
- `Animal::Animal` 0x416EB0 with `Living::Living` 0x5EBEC0: counters 0, speedDefault, DECIDE_WHAT_TO_DO, the info.dat
  life; the sleep place is the flock's domain-centre cell at creation (fn_005E18E0).
- Animals are created aged GameRand(20)+5 with a flock (0x419D47, Animal.cpp line 0x5C8) or GameRand(40)+5 alone
  (0x419C34, line 0x597), before the class factory (fn_00419E00). The creation with a flock (fn_00419D10) removes a
  non-shepherdable animal from its town, sets the flock's +0x88 = max(+0x88, count) and the sleep cell; alone
  (fn_00419C20) it calls CalculeLairPos (vt +0xBD0) at creation for **every** species (0x419CD2), then sets the sleep
  cell (0x419CE8).
- The wander's step (`MobileWallHug::MoveToWander` 0x60BD00, from `Animal::Wander` 0x418062, `Cow::Wander` 0x41D2D2,
  0x421C9A and `MobileWallHug::MoveTo` 0x60AF5E): `MoveByStep` 0x60BEA0 moves by the step; on 7 (another cell) it
  sets a new wander (vt +0x870, `Animal::SetNewWander` 0x41A3F0). Only on 8 does it try up to three of the four axes
  (`MapXZDirections`, the bounds, `CollideWithMapCell`) and face the first free one (quadrant << 9, the step rebuilt
  as LHSinTable × (speed >> 4) >> 12, 0x60BE52..0x60BE86). That 8 never comes for an animal: `MoveByStep` is
  `MoveMapObject` (vt +0x55C), which is `Object::MoveMapObject` 0x636A40 for all 36 animal classes (and the
  villagers), and it returns only 6 (the same cell, 0x636A6B) or 7 (another cell, 0x636A7C); only the creature's,
  fixed objects' and spell icons' have their own. So the tries are dead code for the animals, and openblack's `MoveBy`
  (6 or 7) matches them. ✅ [V: xref, the exe's bytes; bw1-decomp `MobileWallHug::MoveToWander`]
- No step of an animal tests the land's edge. `MoveByStep` 0x60BEA0 adds the step to the position (the height kept)
  and calls `MoveMapObject` (vt +0x55C); `MobileWallHug::MoveTo` (STEP_THROUGH 0x60B074, ARRIVED 0x60B00F, FINAL_STEP
  0x60AFAD on the goal) and `MoveToCircleHug` 0x60DA79 call the same slot, and none of them reads the map's size
  (g_game +0x59C4 / +0x59C8). `Object::MoveMapObject` 0x636A40 compares the high words of x and z: the same, it sets
  the position and returns 6; else `ActualMoveMapObject` 0x638040 (`RemoveMapObject` 0x6367A0, `SetPos` 0x401940,
  `InsertMapObject` 0x636740) and 7. Remove and Insert both skip when `MapCoords::ToMap` 0x603430 is null (a high
  word, unsigned, at or past the map's side): an animal off the map is in no cell, and the step that brings it back
  puts it in its new cell again. Every animal class has `Object`'s four slots (+0x544, +0x548, +0x55C, +0x560) and
  `GameThingWithPos::SetPos` (+0xFC). ✅ [V: xref, the vtable slots and the exe's bytes]
- The height a step keeps (MapCoords +0x1C, rebuilt from the current one at 0x60BEB3..0x60BEC4) is the height **above
  the land**, not a world height: the world point is `MapCoords::GetLHPoint` 0x605C40, `LH3DIsland::GetAltitude`
  0x803090 at x, z plus that altitude (0x605C4D..0x605C52). Neither `Object::MoveMapObject`, `ActualMoveMapObject`,
  `SetPos` (a plain copy), `InsertMapObject` nor `InsertMapObjectToCell` writes it, so a ground animal (altitude 0) is
  on the land at its new place, and any other keeps the same height above the ground there.
  openblack's `StepTo` sets the world height to the land's height at the new place plus `AnimalBrain::altitude` (the
  same above-ground value), the same sum. ✅ [V: xref, the exe's bytes; not a difference]
- The initial heading comes from `MobileWallHug::SetToZero` 0x60F760: game angle 0, facing +x; nothing at creation
  sets another.

### Herbivores (sheep, tortoise, cow, horse, pig)

A single class (constructor 0x41D0B0, vtable "Cow"); only the clips change. Cycle:

- **DECIDE_WHAT_TO_DO** (`Cow::DecideWhatToDo` 0x41D1B0): breed if it is time; the leader (first member of the flock)
  takes the herd to a random point of the domain every `stayTime` turns (cow 200, the rest 1000) or if it left the
  domain; a member more than `flockDistance` from the leader goes back to its side; otherwise, the needs; otherwise,
  START_WANDER. The flock's +0x58 is 0 in a new game (set by `Flock::SetToZero` 0x5302E0 at 0x5302F5, called by both
  Flock constructors 0x52F809 / 0x52F9EC and `GameOSFile::LoadInstance` 0x55AAD4; only a saved game's `Flock::Load`
  0x530930 sets it, at 0x530C15), so the leader always takes the domain branch. Its only reader is
  `Cow::DecideWhatToDo` 0x41D20D: when it is not 0 the leader skips `KeepLeaderWithinDomain`.
- **WANDER** (`Cow::Wander` 0x41D280): in a straight line at `step` per turn and it only changes heading on entering
  another 10 m cell (no wall-hug nor water). The new heading (`SetNewWander` 0x41A3F0) adds, with a speed budget along
  the major axis (`fn_0041A5B0`, its budget fn_0041A660), 0.9 × speed towards the leader if it is far (the distance in
  whole metres, `__ftol` 0x41A421, compared as int with the int radii; the scale is `(9·speed)/10` over `speed`,
  0x41A474..0x41A492, fn_0041A590(v, 9·speed/10, speed)), the flock (`fn_0041AD70`: 1/5 towards the centre of the
  others, the nearest neighbour by axes, the cohesion vector **again**, 3/5 of the neighbour's step, ±(speed/5·8/5),
  −2·speed/5; the distance is compared with raw MapCoords, so it almost always attracts) and a random turn of
  ±turnAngle/2. The step itself (fn_0060BD00 → fn_0060BEA0 → `Object::MoveMapObject` 0x636A40) has no bounds test.
- **Hunger** (50 turns, horse 100): `LookForGrazePos` walks in a spiral ftol((domain / 10.0)²) cells (0x41A8B0, the
  tenth and its square in floats, 0x41A8B3..0x41A8DD, so a 15 m domain goes round 2 cells) from its own, in front
  (±viewAngle/2 = ±90°), neither its own nor that of another member (or its destination), without water nor a fixed
  object (`FindGrazingPosition` 0x41A980: fn_00418CD0, not its own cell's high words, fn_00419980, `MapCoords::Collide`
  with `GetCollideMask` 0x41A9CA, then 0x41A9D3 `call 0x603790` `MapCoords::IsFixed` → `MapCell::IsFixed` 0x601EA0:
  the head of the cell's fixed list (+4) has bit 1 of its flags (+0x24, GAME_THING_WITH_POS_FLAG_FIXED, set only by
  the MultiMapFixed constructor in bw1-decomp), so a building, rock or feature at the head refuses the cell and a tree
  or no fixed object does not); MOVE_TO_POS there → **START_TO_EAT** (head-lowering clip once) →
  **EAT** 20..34 times (GameRand(15) + 20), each time one of the two eating clips at random → **FINISH_EATING** (raise
  the head) → DECIDE.
- **Sleep**: a pure counter, without day / night. Full (1000) → SEEK_SLEEP to the sleeping spot (the cell at the
  centre of the domain at birth) → SLEEPS standing (−2 per turn, +1 from ProcessNeeds: ~100 s).
- **Breeding** (3000 turns): only if the flock has fewer members than it had (`maxMembers`): GIVES_BIRTH creates one
  of age 1 in the same flock. `Cow::ReactToAnimalNeeds` adds 1 to the breed count (0x41D343 `call 0x418220` = `inc
  word [ecx+0xEA]`) with no other conditions than `needToBreed != 0 && GetAge >= grownUpAge`, so a lone survivor
  refills its herd.
- Speed: always `speedDefault` (cow, sheep, pig 0.75 m/s; horse 1.5; tortoise 0.25), so always the walking clip.
  Turning in MOVE_TO_POS: `Animal::SetTowardsAngle` 0x418560, at most turnAngle per turn (cow 34 = 6°); with the
  destination inside its turning circle (R = 2 × speed / turnAngle in radians) it turns |diff| − turnAngle × d / R,
  almost fully when close (0x4186B4..0x4186FC), so it does not keep circling the destination. The distance is from
  the target +0x60, else the goal +0x80.
- `Living::KeepLeaderWithinDomain` 0x41AAD0: the leader takes the herd to a new place every stayTime turns;
  `KeepFlockMemberWithinFlockArea` 0x41ABB0 brings a member back: in place while it is within its domain (scale 1) and
  within the flock distance of the flock's position; else a random point within that distance of the flock's position
  (`CalcRandomPos`, minimum 0), walked to when that point is within the domain or the flock's position is not
  (openblack: `animal_ai::detail::IsWithinFlockArea`, `MovesBackToFlock`; test
  `AnimalFlockRules.AMemberFarFromItsFlockWalksBackToAPointByItUnlessThatPointIsOutsideItsDomain`).
- `Cow::ReactToAnimalNeeds` 0x41D310: breeding, then hunger, then sleep.
- The wander's straight move is fn_0060BD00. In `SetNewWander` the random turn is `GameRand(turn)` (0x41A509; 0 for
  0, without a draw); the heading follows the step at once (fn_0060C000).
- The speed budget's scale is fn_0041A590 = v × num / den, truncated.
- openblack's `SetNewWander` (`src/ECS/AnimalAI.cpp`) scales the pull towards or away from the centre by
  `(9·speed)/10` over `speed`, as the exe (2026-11-14; it took v × 9 / 10 before, a unit longer on some axes: the
  exe's own function, run on the oracle with `GUtils::SetupUtils` first, gives (-430, 98) where that gave (-431, 96)).
- The flock steering's neighbour distance is fn_0074D090: |dx| + |dz| of the two MapCoords (`GUtils::Abs` 0x74DD00 on each axis, read 2026-10-31).
- The flock steering itself, `fn_0041AD70` (from `SetNewWander`), adds to the step within the speed's budget
  (`fn_0041A5B0`: the budget is the speed less the step's larger axis; the pull's larger axis, held to the budget,
  scales both its axes over the speed, z first, each truncated): a fifth of the speed towards the others' centre, the
  nearest member per axis (8/25 of the speed towards it past the flock distance, 2/5 away inside it, compared with raw
  MapCoords), then three fifths of its step. openblack's `FlockSteer` gives the same step and answer in ten oracle
  runs of the frozen exe's function (test `AnimalBehaviourTest.TheFlocksPullOnAWanderersStepIsTheOriginals`).
- `SetTowardsAngle`: the side and the size of the turn come from `GetAngleSign` 0x74D6F0 and `GetAngleDifference`
  0x74D740 (0x4185E9).
- `Cow::LookForFoodPos` 0x41D440 → `Animal::LookForGrazePos` 0x41A8B0 / `FindGrazingPosition` 0x41A980; fn_00419980
  refuses a cell where another member of its flock stands or is going. The spiral is `GUtils::Spiral` over a copy of
  its own MapCoords (0x41A8C5..0x41A8D5): PosWithinDomain 0x41A906, InBounds 0x41A913, FindGrazingPosition 0x41A924,
  then += 0x41A945 (whole cells on the high words).
- `Animal::MoveToPos` 0x41BAF0 → `Living::MoveToPos` 0x5EC270 (`MobileWallHug::MoveTo`; arrived (0xA) →
  SetTopStateToFinal 0x5ECA80).
- Eating: `Animal::StartToEat` 0x418280 gives 15..24 eat clips (GameRand(10) + 15, 0x41828F, Animal.cpp line 0x22E);
  the grazers' `Cow::StartToEat` 0x41D4A0 then makes it 20..34 (GameRand(15) + 20, 0x41D4B4, AnimalCow.cpp line
  0xB7). `Animal::Eat` 0x4182D0.
- Sleep: `Animal::SeekSleep` 0x4180D0 goes to a spot in a square around its sleep cell, 2 m per flock member
  (fn_0074F310); `Animal::Sleeps` 0x418330.
- Breeding: `Animal::GivesBirth` 0x418230.
- Landing: `Animal::Landed` 0x417D50 (CalculeLairPos, then the flock centres where it landed; the predators: their
  lair).
- Flocks: `LookForFlocksInSpiral` / `LookForFlocksAtPos` / fn_005302A0 (0x41A690 / 0x41A790 / 0x5302A0); flocksCanMerge
  is 0 for all 31 animal rows of info.dat, so the merges of DecideWhatToDo and of the wander's new cells (Wander
  0x418010 / 0x41D280, openblack's `Wander` too) never happen ([Flocks, age and smoke](animal-life.md#flocks-age-and-smoke)).
- `StartWander`'s SetTowardsAngle(own angle) only resets the bank zoomer: no effect on the ground. The predators'
  Wander 0x418010 is the same as the Cow's 0x41D280.

### Predators (lion, tiger, leopard, wolf)

Tiger and leopard use the lion's code (the tiger puts its lair in a forest); the wolf has its own. They wander, sleep,
breed and land with the herbivores' functions.

- **Felines** (`Lion::DecideWhatToDo` 0x41FE70): breed; after 22:00 (visual time, `test ah,0x41`) to sleep with the
  counter full (sleep = info.sleep); the leader moves the herd (stayTime lion 200); otherwise, hunger (lion
  12000 turns, tiger 9000, leopard 1200), then sleep; otherwise, wander at 1.5 m/s.
- **Lairs**. The forest list (g_game +0x205BB4) goes from the newest to the oldest; the first is taken without
  scoring and the others score with `fn_0053AD00` = `SigmoidThreshold(-0.9, -(MapCoords distance / 1000))` (the sigmoid
  of the number of trees is computed and discarded; openblack does not work it out, as it changes nothing), changing
  only if they score strictly more. Every forest more than
  1000 MapCoords (0.15 m) away scores 0.1144, so in practice **the lair is the second newest forest** (with only one,
  that one), at its grown tree nearest to the centre.
  - Tiger (`Tiger::CalculeLairPos` 0x421470): that rule; without forests or without a grown tree, where it is. Land5:
    the tiger at (2841, 2918), next to forest 19, puts its lair in forest 18 (1358, 3577), 1600 m away.
  - Wolf (`Wolf::CalculeLairPos` 0x421730): the nearest big forest; if there is none, the tiger's rule; if the chosen
    forest has no grown tree or there are no forests, the nearest tree (all of them); otherwise, where it is.
  - Lion and leopard (`Lion::CalculeLairPos` 0x420010): where it is. Land2 has no forests: the tiger stays where it
    is.
- **Wolves** (0x4216B0): to the lair (a square the size of the pack around the centre of the domain, see Lairs) and
  lying in it (HIDE_IN_LAIR, sleeping clip). When hungry (120 turns) they only go out after 23:00: towards the nearest
  flock that is not stronger at 1.2 m (in practice their own: the leader hunts where it is) or towards the nearest
  village.
- **Prey** (`fn_004196D0`): the first in a spiral of 64 cells (±40 m, farSightDistance): another species, on the
  ground, alive, with meat (all except the tortoise), outside their turning circles; a cub only a downed prey
  (0x419808..0x419819). It is chased from the next check, at 8 m/s. **Villagers are also prey** (see
  [Hunted villagers](villager-reactions.md#hunted-villagers)). What cannot be eaten (+0x25 & 0x40) is never prey, nor
  what is controlled by a script (+0x24 & 0x400) except for a hunter that is in a script (see
  [Scripts and flags](animal-life.md#scripts-and-flags)). A hunter whose own flock is calmed (the hunter's flock +0x5C,
  `mov eax,[esi+0xB8]` at 0x419783, `cmp [eax+0x5C],ebx; jne` at 0x419791; a script's CHANGE_INNER_OUTER_PROPERTIES
  calm) takes no prey at all. A calmed wolf pack does not hunt when hungry (0x4219B3 → 0x24), does not leave its lair
  at night (0x421A87) and keeps the lair it has (0x421747).
- **Chase** (HUNTING_MOVE_TO_POS 41, 0x418DB0): stalks at 1.25 m/s (stalking clip) from 100 to 50 m, sprints at
  10 m/s below 50 m; pounces when it is at pounce stride × scale × 0.5 (~2.3 m) and the prey is within ±22.5° of its
  heading; gives up after 20 s (chaseTime) or beyond 100 m. The step fn_0060ADC0 (0x418DFE) comes before the chaseTime
  and IsHuntingTargetValid tests (0x418E0E..0x418E3E); after the angle abandon (0x418EF6) it does not return: it sets
  the sprint speed and SetAnim(0) for that one turn. Both the chase and the current-target check (fn_00419340
  0x419368, HuntingMoveToPos 0x418DC5) call `IsReachable` (vt +0x530; Villager 0x756460: at home, +0x24 & 4, TOP 236 →
  0).
- **Pounce** (TARGET_POUNCE 40, 0x419010; clip POUNCE_HI, the wolf POUNCE): at 1 m or less the prey falls (life 0.05,
  DOWNED; IsCloseToEqual 0x4190BB, with no "already downed" test); when the pounce stride ends: if it fell,
  `FinishPouncing` (hunger 0, it places itself next to the prey to eat); otherwise, it goes back to chasing it. When
  the target goes, it clears +0xF4/+0xF8 (0x419098) and still moves (0x4190A6) before StartWander.
- **The prey**: DOWNED (falling clip) → BEING_EATEN (lying down) 300 turns → DEAD, carcass 50 turns; the one that
  cannot be eaten (+0x25 & 0x40, 0x5EC4E0) goes to LANDED and stays alive.
- **Eating**: START_TO_EAT → EAT 15..24 cycles; if the prey disappears it goes back to deciding (`Lion::Eat` 0x41FE40;
  also at the end of the meal, so the getting-up clip is never seen).
- `Lion::ReactToAnimalFoodNeeds` 0x41FF40, used by every predator: chase the target seen last turn, otherwise look for
  one.
- `Animal::ReactToAnimalNeeds` 0x4183C0: hunger (no food: on to sleep), then sleep. The wolf's is
  `Wolf::ReactToAnimalNeeds` 0x421950 (hungry and calm, 0x4219B3 → 0x24, no hunt).
- `IsHuntingTargetValid` (vt +0xBB4) of the Animal class, 0x418DA0, only checks that the target is not null; the
  SpellWolf's is 0x420D60.
- Prey search (`FindPrey`, fn_00419490): `GUtils::Spiral` at 0x41953E over a copy of its own MapCoords
  (0x41949A..0x4194B6), InBounds 0x4194D6; in each cell `GetFirstIterator` 0x6034D0 (at 0x4194E9) walks the fixed
  list, then the mobile one (0x41951B..0x419531), each from its head (GetMapChild 0x41950D); the first object that
  passes fn_004196D0 (0x4194F9) wins; the target goes to +0x60 (0x419565).
- fn_004196D0 refuses all but villagers and animals (info type 2 / 4, 0x41975A); the "cannot be eaten" test is at
  0x4196F4.
- `Living::IsSkeleton` (status bit 0x40) is never set for animals, so their corpses are prey too.
- fn_004196D0's "nearer than the stored candidate" compares 2 × Chebyshev(me, prey) in raw MapCoords against the
  Chebyshev of my cell indices and the stored raw MapCoords (fn_0074CF30 / 0x74CED0): a unit mix-up, so in practice the
  new one is always nearer.
- `Animal::SetupMoveToTarget` 0x418D20: a downed prey is eaten, any other is chased (the state only, the clip stays);
  the walk is `MobileWallHug::SetupMobileMoveToObject` 0x60ACD0 (STEP_THROUGH at it), then `Living::SetState`
  0x5F2A80.
- fn_005EC240 is the current move plus SetTopStateToFinal on arrival (used by the pounce). The step at the target
  (fn_0060ADC0) gives no early 0xA within one step; its result is not read.
- `Animal::HuntingMoveToPosAbandon` 0x418FD0: the target (+0x60) and the prey cell (+0xF4 / +0xF8) cleared
  (0x418FD5..0x418FDE), the default speed (+0x104), then START_WANDER 0x1F (0x418FFE). In HuntingMoveToPos the angle
  window is fn_00418CD0(target, 0x100): the heading within half of 0x100 of the angle to the target (0x418D11..0x418D18);
  the distance is `GUtils::GetDistanceInMetres` (0x418E57); beyond huntingDistance (+0x240) no speed is set
  (0x418F4D) before the abandon (0x418FAE). `Animal::FinishPouncing` 0x419120: fed, then it walks to the prey and
  stops one scale-metre short of it to eat.
- `Living::Downed` 0x5EC4B0 plays the dying clip, then BEING_EATEN; `Living::StateBeingEaten` 0x5EC4D0 counts the
  300 turns.
- `Wolf::HideInLair` 0x4219E0 (the in-script leader's test is at 0x421A0E; it reads the calm at 0x421A87 and walks
  every flock, g_game +0x205C44 (0x421A98), including villager flocks, strength +0x12C of any Living).
- `SpellWolf::Wander` 0x420A10. The SpellWolf's vt +0xB48 is `Animal::StartWander` 0x417C90 too: after a hunt it
  wanders, and its Wander runs on.
- Lairs: the forest list (g_game +0x205BB4) is linked by +0x44; the tiger's loop is at 0x4214D2 and the wolf's at
  0x42181A; the chosen forest gives its first grown tree (Forest +0x48: the one nearest its centre). The wolf's
  nearest big forest comes from the BigForest list g_game +0x205CE4.

### Birds (crow, dove, swallow, rock dove, seagull, bat)

All of them are the Dove class (constructor 0x41DCF0); only the clips and the info.dat values change. They are born at
`altitudeNormal` above the ground (20 or 40 m), at 8-10 m/s.

- **Leader** (`Dove::DecideWhatToDo` 0x41DE40 → `StartWander` 0x41DF50 → SPECIAL_MOVE_TO_POS 44): a leg to a random
  point up to 80 m (domainRadius) **from the flock's home**: `Living::GetFlockPos` 0x5ECF60 (called at 0x41DFB8)
  returns the flock's domain centre (+0x14), which CREATE_FLOCK sets (SetDomainCentrePos 0x52FC20) and nothing in the
  Dove code moves (a script's SET_POSITION on the flock copies the point into +0x14 alone, through
  `GameThingWithPos::SetPos` 0x401940, the Flock table's (0x8DD108) slot +0xFC; it leaves the member's destination
  +0x80, which only `SetDomainCentrePos` writes, and that is reached from MOVE_GAME_THING 0x6F9005, the lairs and the
  shepherds, never from SET_POSITION; openblack's SET_POSITION sets `Flock::domainCentre` alone, the same), so a land flock keeps about its home (the miracle's flocks move theirs, [Flocks](../magic/flocks.md));
  at its goal's height (vt +0x860 GetDestPos 0x416F70: +0x80, its goal's altitude +0x88; 0x41DFDB..0x41DFE4) ±
  altitudeVariance within altitudeNormal + [altitudeMin, altitudeMax]; another leg on arrival or every stayTime (100 turns). Dove DecideWhatToDo, by contrast, uses `Flock::GetFlockPos` 0x530570 (0x41DED0), the leader's position.
- **Followers** (FOLLOW_FLOCK 45): a point 10 m from the leader, then a formation slot (`fn_0041E890`, read literally)
  and MOVE_TO_POS in 2D at a constant height above the ground; start over. The formation's flight is
  `Living::MoveToPos3D` 0x5EC2A0: on arriving (0xA) it calls `SetTopStateToFinal` 0x5ECA80, so the state's clip is picked
  anew (a dove's or swallow's flap-or-glide draw, `SetStateAnim` from `SetTopState` 0x5F28E0) before the next place is
  set (`Dove::TriangleMovement` 0x41E890, the return 0x41E94A; seen on turn 20020 of the guide's Land 1 save,
  refs/original/guide_rand_after_load_1203/). openblack since 2026-12-05 (`Formation` in `src/ECS/AnimalBirds.cpp`).
  The follower's index in its flock (`Dove::GetFlockIndex`, inlined: a walk of the flock's list from its first, newest
  member, -1 for a bird the list does not hold) is walked every turn by the game but read only on arrival; openblack
  walks it on arrival only (the same value: the walk writes nothing and draws nothing), and gives -1 for a missing
  bird as the game does (`animals::birds::IndexFromNewest`, 2026-12-19; before, 0).
- **Height** (`Animal::MoveTo3D` 0x418AA0): in flight they keep their absolute height (they do not follow the hills)
  and rise or descend at most altitudeMovementChange per turn (0.2-0.6 m), never less than 2 m from the ground.
- **Banking**: when turning they tilt ±0.5 rad over 2 s (the Zoomer, `Animal::SetTowardsAngle`; TimeToBank /
  BankAngle 0x41F260 / 0x41F270) and level out again over 2 s; `Dove::Draw` 0x41F680 rotates the drawn matrix around
  its forward axis. The constants (frozen v1.42 exe, read 2026-10-25): Dove, Crow, Swallow, Pigeon, Seagull, Bat and
  Vulture 2.0 s ([0x8B5648]) and 0.5 rad ([0x8AA3B4]; never used: no vulture is ever made, [not in the
  original](../project/not-in-the-original.md#animalbirds)); SpellDove and SpellBat (`SpellDove::` 0x41F2D0 / 0x41F2E0)
  0.5 s ([0x8B564C]) and 0.5 rad ([0x8B5650]); every other animal 0 (`Animal::` 0x41B1D0 / 0x41B1E0).
- **They never land** in the original game: info.sleep is 0 in all of them, so LAND_AT_POS / SLEEPS are never
  reached. They have no hunger, breeding nor day / night (the bats fly by day).
- **Clips**: the moving one (and the deciding one) is a coin toss between flapping and gliding on each state change
  and on each SetSpeed (the swallow among three, the bat always flaps); its SetAnim never restarts the clip.
- They cannot be picked up nor hit (playerCanPickUp 0) and are not prey (more than 2 m up). When dead they fall with
  physics at the flight speed (`Dove::Dying` 0x41F1B0) and stay on the ground as a carcass.
  `Dove::Dying` (the dying of all nine bird classes: Dove, SpellDove, Crow, Swallow, Pigeon, Seagull, Bat, SpellBat,
  Vulture, vt +0x89C) asks nothing of the bird's height: one killed on the land, as one a tornado lets go of is put
  down, falls into the physics all the same. openblack did so only above the land until 2026-12-09 (the Dying state
  in `src/ECS/AnimalAI.cpp`; test `AnimalBehaviourTest.ABirdKilledOnTheLandFallsIntoThePhysicsAllTheSame`).
- The flock's altitude is fn_0041DF20: the flock's own, otherwise the info's altitudeNormal.
- A leg's height (`StartWander`, 0x41DFFD): (altitude + variance) − GameFloatRand(2 × variance).
- `Dove::SetCurrentAndDestinationState` 0x41EA40 (vt +0x8DC of every bird class: Dove, Crow, Swallow, Pigeon,
  Seagull, Bat, Vulture, SpellDove, SpellBat): the exit test, the entry function (both states), then SetStateSpeed
  (nothing for an animal); unlike `Living::SetCurrentAndDestinationState` 0x5F2980 it has no out-of or into clip and
  no SetStateAnim, so a bird set moving (`SetupMoveToPos`, the leg of `StartWander` among them) keeps the clip it plays
  and draws no flap-or-glide coin. Measured at turn 20020 of the Land 1 save of the meeting with the guide: no
  MoveAnimation call between a leader's StartWander SetSpeed and the next follower's clip
  (`refs/original/guide_rand_after_load_1203/`). openblack: `animals::birds::MovingPicksAClip`
  (`SetCurrentAndDestinationState` in `src/ECS/AnimalAI.cpp`; test `BirdRules.SettingABirdMovingKeepsItsClip`).
- The entry step of every animal's setting of the two states (`Animal::CallEntryStateFunction(current, destination)`,
  bw1-decomp `src/Black/Animal.cpp:1377`): after the destination's entry function, `SetState(TOP, current)` only when
  the top state is not `current` already, then `SetState(FINAL, destination)`. `LivingAction::SetState` 0x5ECC90 clears
  the turns since the state changed (+0x90) only for the top state, so an animal set moving while it is already in its
  move state keeps its count: a following bird given a new goal at turn 20020 of the guide save is still ready for its
  next clip once its clip has played (`Dove::UpdateFlockAnimation` 0x41E130, `IsReadyForNewAnimation` 0x5EC960) and
  picks it there (inferred to be the original's seventh such pick that turn, openblack's missing one). openblack (2026-12-05):
  `SetCurrentAndDestinationState` in `src/ECS/AnimalAI.cpp` sets the move state and clears its turns only when it
  changes (test `AnimalBehaviourTest.AWalkKeepsTheTurnsInTheMoveStateOnlyWhenItIsAlreadyIn`); before, every setting
  cleared them, and the bird drew its clip a turn late.
- `Dove::ReactToAnimalNeeds` 0x41E600: no hunger, no breeding (the sleep branch is dead data: sleep 0 for all birds).
- `Dove::SpecialMoveToPos` 0x41E160: the leader re-steers every stayTime turns and starts a new leg on arrival; it
  ends through fn_005EC2A0 (SetTopStateToFinal, then SetState(0, flock +0x7C)). Its `+0x5E == 2 && d <= 6`
  SetSpeed(speedDefault) at 0x41E1A6 changes nothing.
- `Dove::FollowFlock` 0x41E0B0: when its top state is not the flock's +0x78 it jumps to DecideWhatToDo (vt +0x8C8,
  0x41E0D4); fn_0041E130: once the clip has played it tosses flap or glide again, every turn until the state changes
  (the counter is not restarted). The follow mode 2 (fn_0041E7F0) is never set by the shipped birds. openblack:
  `FollowFlock` (`src/ECS/AnimalBirds.cpp`) decides afresh for a follower out of the flock's follow state too (test
  `AnimalBehaviourTest.AFollowerOutOfItsFlocksFollowStateDecidesAfresh`; the Animals window's "Flock's follow state").
- `Dove::Dying` 0x41F1B0 starts the physics with its flight velocity along its heading: s =
  ConvertGameAngleToScawenAngle(+0x5C) (0x41F1BB), velocity (sin(s)·v, 0, −cos(s)·v) (0x41F1D5..0x41F220, the
  trigonometry in extended precision, rounded once by the fmul).
- The formation slot (fn_0041E890, 0x41E98F..0x41EA05) does not use AddDistanceFromAngle: x = ftol(((cos(a) × row) ×
  10 + leader.x × 10 × 2^-16) × 65536 / 10), z the same with sin and column, with two roundings (fimul then fmul 10
  [0x8AB470]); a non-member's index is −1 (an edge case).

#### A creature and a bird

- `Dove::CanBePickedUpByCreature` 0x41F190 (vt +0x258): `fld [ecx+0x1C]; fcomp 1.0` → true while the bird's height
  above the land (MapCoords altitude +0x1C, 0 on the ground; `Animal::EndPhysics` zeroes it) is < 1.0, strictly.
- `Dove::CanBeStompedOnByCreature` 0x41F150 (vt +0x268): height < 0.25 x the creature's `GetHeight` (vt +0x42C,
  `Creature::GetHeight` 0x477F50 = size x 15), strictly.
- Every bird is the Dove class (types 11-16, 20, 21); no other animal class overrides either. The others take the base
  ones: pick-up `Object::CanBePickedUpByCreature` 0x4E3A20 (script, town artifact, in the map, size and weight), stamp
  `Living::CanBeStompedOnByCreature` 0x417430 (not dead). No direct caller of the stamp slot was found.
- The other animals' test, `Object::CanBePickedUpByCreature` 0x4E3A20 (also villagers, mobile objects, pots and the
  other classes that keep the base slot), in order:
  1. false when the creature's player kind (GPlayer +0x8E0) is 2, the computer, the creature is not controlled by a
     script (+0x24 & 0x400 clear) and the thing is in a script (+0x24 & 0x200);
  2. `IsTownArtifact` (vt +0x800): 0 for every class reaching here;
  3. false for a villager worshipping at a site (final state 60) of the creature's own player;
  4. false when the thing is not in the map (vt +0x178) unless it is `[[creature+0x160]+0x28]`, the object the
     creature's hand has taken (only set by the LH3DCreature take, fn_00487265 at 0x488301, after
     `PhysicsObject::RemoveObject`; every other writer clears it) (0x4E3AD1..0x4E3AEF);
  5. `CanBePickedUpByCreatureIgnoringWhetherItIsInTheMap` 0x4E3960: false when the creature's leash is tied to it;
     false unless rO + rC <= reach (the two `Get2DRadius`, the reach fn_00485DF0(0xE): the pick-up animations' hand
     points, -0.4 of the back pair and 0.9 of the front pair, its length **in 3D**); false unless the thing's
     `GetWeight` (GetScale³ x `GObjectInfo::weight`, no clamp) <= 0.8 x the creature's `GetWeight`
     (`LH3DCreature::GetMass` 0x47FA80); then the thing's `CanBePickedUp` (vt +0x628: Living / MobileObject not
     CannotBePickedUp, a villager also not inside its home, Object 0). Both comparisons pass when equal and on NaN.
- A villager (Villager and SpecialVillager, the same slots) takes the own-worshipper test at 0x4E3A7A..0x4E3ACE:
  `GetFinalState` (vt +0xB04, 0x751DD0; the top state +0x8C if its state row's +0x1C is set, else the destination
  +0x8D) is 0x3C (WorshippingAtWorshipSite) and `Villager::GetPlayer` 0x7502F0 (the town's +0x2C, none without a town)
  is the creature's player. Its weight is `Object::GetWeight` 0x638480 = GetScale³ x its GVillagerInfo row's `weight`
  (82.5 on every row of the shipped info.dat), its radius `Object::Get2DRadius` 0x638180, and its say
  `Villager::CanBePickedUp` 0x55CA50: no while +0xE0 & 4 (set by ArriveHome 0x751FAC, cleared by LeaveHome 0x751FE0),
  else not CannotBePickedUp. PieceVillager and PuzzleVillager are animals (IsVillager 0) and go the animals' way.
- A mobile object is made by `MobileObject::Create` 0x607000 as the class its row's MobileObjectType (+0x104) says:
  type 21 a Creed (the Creed row and the Eyes row 22), whose test 0x50B500 is always true; the Scaffold's 0x4E3FC0 is
  `ValidForPlaceInHand` 0x6E96A0 and then the base test, with the GScaffoldInfo row's weight; Poo, FieldCrop and the
  plain MobileObject run the base test with their row's weight and `MobileObject::CanBePickedUp` 0x425B30 (not
  CannotBePickedUp). A pot (`GPotInfo::potType` 0: the food and wood pots, the branches, logs, fruit, wheat and fish in
  the hand) runs the base test with its row's weight; every pile (`PileResource::CanBePickedUpByCreature` 0x66E390: the
  food, wood, magic and store piles, and the hand's food and wood piles) asks only `!CannotBePickedUp &&
  GPotInfo::canBecomeAPhysicsObject` and, as the pick-up starts, that it is on the map. So a pile on the land, whose
  row may not move, is never lifted; the creature eats from magic food through a wheat portion made before it.
- The hand points are measured at size one once per body build and kept, as fn_004EE130 keeps them behind +0x524C
  (set at 0x4EE29F, cleared by fn_0048D750 from `LH3DCreature::Init` and `MorphAnims`). The summed vector is scaled by
  the drawn scale (+0x94, written with +0x90 by `LH3DCreature::SetSize`) before its length. The creature's weight:
  `GetMass` of +0x90 (the drawn size, `SetSize` 0x480599 its only writer) and the thin-fat and weak-strong targets
  (+0xA4, +0xAC). The leash: the original takes the first of its player's interface statuses with a leash on (one
  leashable creature per player, so the same creature).

### Addresses

The original's functions each part of openblack's animal code reproduces, as an audit of the animal AI read them.

| openblack | The original |
|---|---|
| Priority 28 (FleeFromPredatorPriority) | Living 0x5F15D0, Lion 0x4203C0 |
| Priority 7 / 9, Score, Standard, TurnsToReact, TurnsBeforeReactingAgain | 0x5F1710, 0x5F1800, 0x6E4620, 0x5F18C0.. |
| IsAvailableForReaction | 0x5F11F0 |
| AnimalReaction (no reaction yet / the switch) | 0x6E40D0..0x6E412F / 0x6E4134..0x6E42E1 |
| AddReaction | 0x5F0F30 |
| StartReacting / SetupReactToFlyingObject | 0x420410 / 0x5F14C0 / 0x4204A0 |
| FleeingPosition | 0x420550 (moving) / 0x5F2010 (still); the draws Animal lines 0xCC then 0xCD, x then z, side test, 4 m |
| MovementOf | GetMovementDirection 0x60C040: the physics direction when +0x24 & 0x40, otherwise always the step (0x60C056) |
| ComingTowards | fn_005F1E60: 3D (0x5F1E71..0x5F1EE5), `>= 0.8` at 0x5F1FE6 |
| ProcessReaction | 0x5F1270 |
| FleeingFromPredatorReaction | 0x4201F0 (the block 0x420292..0x420322 is dead code in the exe) |
| FleeingFromObjectReaction + FleeFromObjectIfComingTowardsMe | 0x5F1D10 / 0x5F1D90 |
| FleeingAndLookingReaction (state 30) | 0x5B00E0 → vt +0x890 0x5F2420 → LookingAtObjectReaction 0x5F23A0 |
| StopReactingAndSetState / ResetStateAfterReacting | 0x5F11C0 / 0x41A280 |
| GotoFoodReaction / ArrivesAtFoodReaction | 0x5F2550 / 0x41A0A0 |
| IsGrazer / HunterOf / class dispatch | vt +0x8C8/+0xBBC/+0xB48/+0xB4C/+0xBD0 of every species |
| Step / AngleOfMapCoords / Scale / SquarePos | fn_0041A590 / fn_0074F310 |
| IsPosValidForTurnAngle | 0x41B210 |
| FlockPos / PosWithinDomain | 0x530570 / 0x5ED010 |
| CallExitStateFunction / SetTopState / PlayAnimThenSetState / SetupMoveToPos | 0x41A2C0 / 0x5F28E0 / 0x5ECAC0 / 0x5F2830 |
| InitialScaleForAge / ScaleForAge / SetAge / GetAge | 0x417B20 / 0x417A40 / 0x4179C0 / 0x5ECAF0 |
| IsDead | 0x417270 |
| CalculateLairOnCreation (the lone predator's lair, from AnimalArchetype's CreateAlone) | fn_00419C20 0x419CD2 |
| ReleaseFromScript | fn_0041AA00 (+0x24 & 0x44, own flock with info +0x25C / ftol +0x21C, SetDying then DEAD, InteractDecideWhatToDo at once) |
| Merge (flocks) | fn_00530210 (+0x88 += other's each step) |
| Leader / IsLeader | tail 0x5ECF70 |
| Dove follow mode 2 | fn_0041E7F0 (not ported, never set) |

### Sources

- The executable only (bw1-decomp's animal files are empty stubs), read with the xref index; info.dat dumps of the
  animal and state tables; the oracle for the land circles.

## openblack

openblack no longer differs from the exe in any of the audit rows D1 to D14 that an audit of the animal AI found in
openblack's code against the exe, each fixed as its own measured commit (the leads still open are in
[Pending](#pending)): D1 (a switch cleared the reaction before starting the new one, so the reaction's state was kept as
the one to go back to, the new type's record was not given the turn, and the same-type gate was missing; see below), D4
(a still animal gave no way where the exe gives its last step; the step is the exe's whole map units, not metres), D9
(an animal starting to watch a thing faced it at once, and one watching it turned at its kind's turn limit and banked,
where the exe turns 0x80 a turn), D2 (`Animal::age` was written only while below grownUpAge, so 20-40 % of the lions and
wolves never hunted; the reads now take the live age), D5 (the coming-towards test is 3D), D3 (a bird's next leg: its
centre was the leader's `FlockPos`, it is now the domain centre; its height starts from the last leg's goal height,
`animals::birds::NextLegAltitude`, test `BirdRules.ABirdsNextLegVariesAboutItsLastGoalsHeightWithinItsKindsLimits`), D6
(the grazing spot's fixed test, below), D7 (a grazer reacting to its needs counted towards breeding only with company
and room, so a lone survivor never bred; it now counts for any adult), D11 (the turns in a state were counted before the
reaction, and food in the player's hand was kept), D12 (a lone predator's lair was worked out at its first turn, not as
it was made), D13 (a hunter kept chasing a villager who went into a house until its chase time ran out; the chase now
asks whether the villager can be reached), D8 (a flock's calm was written but never read; a calmed flock now takes no
prey and a calmed wolf pack stays in its lair) and D14 (the hunt tested its chase time before its step and stopped at
the abandon; it now steps first and still sprints the turn it gives up). D10 (the wander's three tries along the axes)
was not a difference: see [Turn](#turn). The lead D10 left was one: openblack's step refused to leave the land, and the
snap to a goal off the land was skipped; both are taken now, out of every cell off the map and back into the new cell on
the way back (`StepTo`, `src/ECS/AnimalAI.cpp`; test
`AnimalBehaviourTest.AnAnimalStepsOffTheLandIntoNoMapCellAndBackIntoItsCell`). The Animals window shows whether the
animal is in a map cell.

**Done**: the whole animal AI, in `ECS/AnimalAI.*` (turn, herbivores, hand, death, movement states),
`ECS/AnimalPredators.cpp` (predators and hunting), `ECS/AnimalLairs.cpp` (lairs), `ECS/AnimalBirds.cpp` (birds; their
pure rules, the height steps of `Animal::MoveTo3D` among them, in `Animals/BirdRules.h`),
`ECS/AnimalFlee.cpp` (the reactions), `ECS/AnimalAIDetail.h` (what they share), `ECS/AnimalAnimations.*` (clip per state
and species; `BirdClip` for the birds), `ECS/AnimalApi.cpp` (functions for spells and scripts, in `AnimalAI.h`),
`ECS/AnimalDebugHooks.cpp` (test hooks), `ECS/DisappearSmoke.*` (smoke from the carcass),
`components::AnimalBrain` (the Living / MobileWallHug / Animal fields that the AI uses; `leaderTurns`),
`components::Flock`, `ECS/ScriptHeld.*` + `components::ScriptHeld` (what the scripts hold and their flags; "cannot
be eaten" is `components::Indestructible`) and `ECS/AnimalScript.cpp` (the animal that a script releases). Progress:
[animal](../project/progress/) (row by row). Animal state lives in ECS components and the systems are reached through
Locator services; the AI's formulas stay pure functions, unit tested with fakes (see
[Internals](../project/internals.md)).

- **A grazer's breeding** ([Herbivores](#herbivores-sheep-tortoise-cow-horse-pig)): `CowReactToAnimalNeeds`
  (`ECS/AnimalAI.cpp`) adds one to the breed counter for any adult whose kind has a need, alone, in a full flock or
  in a flock of one, as the original; at the need the counter starts again and only a flock with room gives birth.
  `ProcessNeeds` keeps its own conditions (two members, room, below the need), as the original. Tested by
  `AnimalAgeTest.AnAdultGrazerCountsTowardsBreedingAsItReactsToItsNeedsAloneOrInAFullHerd`
  (`test/test_animal_age.cpp`). The Path Finding window's selected animal shows its breed, hunger and sleep counters.
- **The turn's order** (`ProcessState`, `ECS/AnimalAI.cpp`): the reaction is processed first, then the turns in the
  state are counted, so a state a reaction ends into has counted one turn by the end of it; the food target is let go
  of when it is no longer available or the player's hand holds it (`animals::DropsFoodTarget`, `Animals/AnimalRules`),
  as the original ([Turn](#turn)). Tested by `AnimalSystemTest.TheTurnsInAStateAreCountedAfterTheReaction`,
  `AnimalSystemTest.AnAnimalLetsGoOfFoodThePlayersHandHolds` (`test/test_animal_system.cpp`) and
  `AnimalRules.AnAnimalLetsGoOfItsFoodWhenItGoesOrTheHandHoldsIt` (`test/test_bird_rules.cpp`).
- **A lone predator's lair** (`CalculateLairOnCreation`, `ECS/AnimalAI.cpp`, from `AnimalArchetype`'s making of an
  animal without a flock): worked out as it is made, from the forests there are then, after its town, as the original
  (fn_00419C20); `CalculateLairPosition` needs no brain for it. Its first turn only heads it there and takes its sleep
  place from it, so forests a map script makes after it, or the script's IN_SCRIPT hold that comes after a CREATE (a
  wolf in a script stays where it is), no longer change it. The other species keep the centre where they stand, as the
  original's base rule does. Tested by `AnimalSystemTest.ALonePredatorsLairIsWorkedOutAsItIsMade`.
- **A calmed flock** (`Flock::calm`, written by CHANGE_INNER_OUTER_PROPERTIES, `ECS/ScriptContainers.cpp`): the prey
  test (`HuntsWithItsFlock`, `ECS/AnimalPredators.cpp`) takes nothing for a hunter whose own flock is calmed; a calmed
  wolf pack does not hunt when hungry (`PredatorReactToAnimalNeeds`), stays in its lair at night (`HideInLair`) and
  keeps its lair (`CalculateLairPosition`, `ECS/AnimalLairs.cpp`), as the original. Tested by
  `AnimalBehaviourTest.AHunterWhoseFlockAScriptHasCalmedTakesNoPrey` and
  `AnimalBehaviourTest.ACalmedWolfPackNeitherHuntsNorLeavesItsLairAndKeepsIt` (`test/test_animal_behaviour.cpp`).
- **The hunted villager** is driven by `components::DownedVillager`; `ecs::villager::VillagerDead` kills it at the end
  of the turn.
- **The chase's reach**: the chase (`HuntingMoveToPos`) and the check of the target seen last turn (`CurrentTargetOk`)
  both ask `Reachable` (`ECS/AnimalPredators.cpp`): available, and a villager also `villager::IsReachable` (not at home,
  not in the hand, not hiding in a building), as the original's IsReachable. A villager who goes into a house is given
  up at once. Tested by `AnimalBehaviourTest.AHunterGivesUpAVillagerWhoWentIntoAHouse`
  (`test/test_animal_behaviour.cpp`).
- **The chase's order** (`HuntingMoveToPos`, `ECS/AnimalPredators.cpp`): the target and script tests, then the step at
  the target, then the chase time and `IsHuntingTargetValid`; the distance through `game_math::GetDistanceInMetres`; after
  the abandon for a prey it does not face, this turn's speed and the state's clip are still set; beyond the hunting
  distance it gives up with no speed set, as the original. Tested by
  `AnimalBehaviourTest.AHunterTakesItsStepAtThePreyBeforeItsChaseTimeIsTested` and
  `AnimalBehaviourTest.AHunterThatGivesUpAPreyItIsNotFacingStillSprintsThatTurn` (`test/test_animal_behaviour.cpp`).
- **The chase's step at its prey** (`StepAtTarget`, `ECS/AnimalPredators.cpp`): a target gone or unavailable gives it
  up; one closer than the hunter's speed in metres (a turn's step, `WithinAStep`) takes no step and leaves the goal
  where it was; otherwise the goal is the prey's position and it steps through, as the original
  ([animal life](animal-life.md#the-original)). Tested by
  `AnimalBehaviourTest.AHunterCloserToItsPreyThanAStepTakesNoStepAtIt` and
  `AnimalPredatorRules.ATargetCloserThanATurnsStepIsNotSteppedAt`; the Animals debug window reads it out ("Prey within a
  turn's step").
- **Birds**: the bank is drawn in `MobileDrawing`.
- **A creature and a bird**: `animals::birds::CreatureCanPickUp` / `CreatureCanStompOn` (`Animals/BirdRules`), the
  animal system's `CanBePickedUpByCreature` / `CanBeStompedOnByCreature` on `animal_ai::Altitude`; the creature's
  `CanPickUp` asks the first for a bird (`animal_ai::IsDoveClass`). The stamp test is not called (its caller is not
  known). The base test is `creature_pick_up::CreatureMayPickUp` (`Creature/CreaturePickUpRules`), the reach
  `creature_reach::MaxReach3D`, wired for the animals that are not birds and for villagers in
  `CreatureObjectActionSystem::CanPickUp` (`PassesPickUpTest`): `creature_pick_up::IsOwnWorshipper`,
  `components::AtHome`, `creature_pick_up::VillagerAllows`; the mobile object's type is `GMobileObjectInfo::mobileType`;
  the piles `creature_pick_up::PileAllows` and the creature eats from magic food through `EatFromFoodPile`. The hand
  points are kept in `components::CreaturePickUpReach`; the body is posed on demand when it has not been
  (`CreatureAnimationSystem::EnsurePosed`); the drawn scale is `creature_pose::DrawnScale`, the drawn size
  ClampScale(`creature_pose::DrawnSize`), the targets `creature_morph::FromAttributes`; the leash is this creature's
  worn leash.
- **Land 1's sheep**: `Land1.txt` creates none. The 9 sheep are created by the challenge "The Lost Flock"
  (`challenge.chl`, script `TheLostFlock`), which `LandControl1` launches only after the `FollowUs` and `CitadelGuide`
  intro. In openblack the intro does not finish, so without a skip they do not appear; with a SkipBox answer that
  skips the tutorial `LandControl1` starts `TheLostFlock` and its CHL `CREATE` makes them (not checked in game). The
  CREATE holds each one in IN_SCRIPT, so they keep still until brought back
  ([Animals and birds](../scripts/map-script-reader.md#animals-and-birds)). Land 2 does create them in the map.
- **The grazing spot** ([The original](#herbivores-sheep-tortoise-cow-horse-pig)): `LookForFoodPos`
  (`ECS/AnimalAI.cpp`) tests each cell of the spiral in the exe's order: not its own cell, in the domain and in bounds
  (the spiral's own tests), within half its view angle, no other member of its flock there or going there, the land's
  collide test, and last `map_cells::IsFixed`: a cell whose fixed list starts with a MultiMapFixed (a building, a rock,
  a feature) is passed over, one with a tree or nothing at its head is not. Tested by
  `AnimalBehaviourTest.AGrazerPassesOverACellUnderAManyCelledFixedThing` (`test/test_animal_behaviour.cpp`); testbed
  `animals.graze_beside_a_pillar` shows it.
- **Switching reactions** (`AnimalReaction`, `ECS/AnimalFlee.cpp`): an animal that follows a reaction weighs another
  of a different type, or of the same type only where the type table lets a living switch within it (10, 28 and 35:
  another predator's 28), never the one it follows (`animals::MayWeighAnotherReaction`). Past the score and time
  rule, `detail::SwitchReaction` gives the new type's record the turn (`SetReactionDoneWhen`) and starts the new one
  with the old one still held, so the state kept at its first reaction stays the one it goes back to. Tested by
  `AnimalRules.AnAnimalWeighsAReactionOfItsOwnTypeOnlyWhereTheTableAllowsIt` (`test/test_bird_rules.cpp`) and
  `AnimalSystemTest.SwitchingReactionsKeepsTheStateFromBeforeTheFirstAndRecordsTheNewType`
  (`test/test_animal_system.cpp`).
- **The way an animal goes** (`animal_ai::MovementDirection`, what a living running from it reads): in the physics its
  velocity, else its last step in whole map units, level, also on a turn it did not move (the end of a flight clears
  the step). Tested by `AnimalSystemTest.AnAnimalsWayIsItsLastStepEvenWhenItStandsStill`
  (`test/test_animal_system.cpp`).
- **Looking at the thing it watches** (`FleeingFromObjectReaction` as it starts to watch, and
  `FleeingAndLookingReaction`, `ECS/AnimalFlee.cpp`): a step of `animals::k_LookAtObjectTurn` (0x80 2048ths) a turn
  the short way, straight to it within the step (`animals::LookTowards`), the bank left as it is
  ([animal life](animal-life.md#reactions)). Tested by `AnimalRules.AnAnimalLookingAtAThingTurnsAStepATurnTheShortWay`
  (`test/test_bird_rules.cpp`), with the oracle's answers.
- **The exit functions** ([The original](#the-exit-functions)): `CallExitStateFunction` (`ECS/AnimalAI.cpp`) by the
  final state. The move states, IN_SCRIPT and the reactions first let go of the circle hug (`ResetCircleHug`:
  `AnimalBrain::hugCircle` emptied, `turnsToObj` 0xFF, `hugGoalDistance` 0, which holds both the entry distance and
  the extended one). The walker lists and the look-ahead sets have no counterpart (openblack finds a circle's huggers
  by their brains, and the animals' look ahead is not ported), as for the villagers. IN_SCRIPT answers with
  `InScriptLetsGoInto` (info.dat's `field0x14` script states, `field0x18` interruptable states, IN_HAND, IN_SCRIPT);
  the script's remembered state is not ported, since the animals' IN_SCRIPT has no entry function. Tested by
  `AnimalSystemTest.LeavingAScriptLetsGoOfTheCircle` and `AnimalSystemTest.LeavingAWalkOrAReactionLetsGoOfTheCircle`
  (`test/test_animal_system.cpp`).
- **The wander's flock search**: `Wander` (`ECS/AnimalAI.cpp`) looks for a flock to merge with after the re-steer of
  every new map cell, with twice its flock's domain radius and the kind's `flocksCanMerge`, as the original
  ([animal life](animal-life.md#openblack)); with the game's info.dat it never merges. Tested by
  `AnimalBehaviourTest.AWandererInANewCellMergesWithANearbyFlockOnlyWhenItsKindsFlocksCanMerge`.
- **What a creature believes of an animal**: alive only above a fifth of its life, as for villagers and buildings
  (`creature_tree::LifeValue`, `CreatureMindLearning.cpp`; [the creature's mind](../creature/mind.md#the-kind-of-belief-each-class-gives)).
  Tested by `CreatureAnimalFoodTest.WhatACreatureKnowsOfAnAnimal` (`test/creature/test_creature_animal_food.cpp`).
- Porting decisions: [Port decisions: beings](../project/port-decisions-beings.md).
- **A wandering pack and its moved domain** (asked 2026-11-05, settled 2026-12-01: faithful): in The Riddles' quest run
  (refs/story/evidence/a2_l2b_rdl_q1.log), the night wolf pack, once at the water's edge in script state 27
  (move in flock), did not follow `MOVE_GAME_THING` to the forest given by day: the first pack, ordered at turn 2490
  (10:00), stood until turn 3203, when the run set 22:00, and was removed at 3295 (line 826841); the third, ordered
  at turn 4432, stayed 43.03 from the forest point for the rest of the run, with no later night. A pack still
  walking when ordered (the second) went. `Flock::SetDomainCentrePos` 0x52FC20 writes only the tail's destination
  and the flock's position, as openblack does; `Animal::StartWander` 0x417C90 wanders round
  `Living::GetFlockPos` 0x5ECF40 (the leader's position), as openblack's `StartWander` does. Not determined: whether
  the original's wandering leader reaches its decision (`KeepLeaderWithinDomain` 0x41AAD0, the lair move) by day,
  which openblack's apparently does not until the night's sleep (`AnimalPredators.cpp`, after 22:00).
  The original's answer (read 2026-12-01): it does. Script state 27 is `Animal::MoveInFlock`, which is `StartWander`;
  `Animal::Wander` sends an animal outside its domain (the full radius) to `DECIDE_WHAT_TO_DO`, and
  `Wolf::DecideWhatToDo` (a pack wolf's own, not the lion's) then moves it to a random point round the flock's
  position, ending in `HIDE_IN_LAIR`. The domain centre is that same position (`Living::GetDomainCentrePos` returns
  the flock's Pos, which `Flock::SetDomainCentrePos` writes), and `CHANGE_INNER_OUTER_PROPERTIES(5, 10)` makes the
  radius 10: after the day's move order a wolf at the water's edge, 43 m away, leaves its domain on its next wander
  step and heads for the forest, with no night. openblack's code follows the same steps today (`Flocks.cpp`
  `SetDomainCentrePos`, `AnimalAI.cpp` `Wander`, `AnimalPredators.cpp` `PredatorDecideWhatToDo`). Settled the same day (a run with the animals' trace, kept as refs/story/evidence/riddles_pack_1201/): that holds only for a wolf still wandering. At the water's edge the script's
  state 27 starts each wolf's wander, the wander sends it to its decision, and `Wolf::DecideWhatToDo` walks it to the
  flock's position ending in `HIDE_IN_LAIR`, all before the day's order (the five wolves 27 -> 32 -> 43 -> 1 -> 51).
  `Wolf::HideInLair` (bw1-decomp AnimalWolf.cpp:168) recovers tiredness, and only a hungry wolf after dusk leaves it
  to hunt a flock in reach; it reads no domain. So a pack lying in its lair stays by day, in the original as in
  openblack, until hunger at night moves it: what the 2026-11-05 run showed is faithful.

### Test hooks

`OPENBLACK_ANIMAL_TRACE=1` (state changes, landType and every 50 turns how many there are in each state),
`OPENBLACK_TEST_VIEW_ANIMAL="n[,distance[,angle[,every]]]"`, `OPENBLACK_TEST_THROW_ANIMAL="n,turn[,vx,vy,vz]"`,
`OPENBLACK_TEST_KILL_ANIMAL="n,turn"`, `OPENBLACK_TEST_ANIMAL_SPECIES=<AnimalInfo>` (n only counts that species),
`OPENBLACK_TEST_HUNGRY=<AnimalInfo>` (that species hungry on turn 1), `OPENBLACK_TEST_SPREAD_REACTIONS=<turn>` (every
predator makes a new flee reaction, spread at once: a trigger, not the game's own one-a-turn walk), `OPENBLACK_TEST_HUNT_VILLAGER="<species>,<turn>"`,
`OPENBLACK_TEST_FOOD_PILE="<species>,<turn>"`, `OPENBLACK_TEST_FOOD_BEHIND="<species>,<turn>[,<type>[,<m>]]"` (the
first of that species, hungry, 8 m in front of the nearest building (0; not a field, which the circle iterator skips)
or feature (2) of 2..8 m radius or tree (1) and a food pile m (6) behind it; its route every 2 turns; with the trace,
each change of the detour), `OPENBLACK_TEST_SMOKE=<n>`, `OPENBLACK_TEST_CORPSE_TURNS=<n>`,
`OPENBLACK_TEST_LAIRS=<turn>` (lists the forests and each predator leader recomputes its lair; with the trace, the
chosen lair and the rule), `OPENBLACK_TEST_SCRIPT_HELD="n,turn[,release]"` (the n-th animal is held by a script as if
it had been created by a CREATE; at `release` it loses the reference; every 25 turns its state, counter and flags),
`OPENBLACK_TEST_CANNOT_BE_EATEN=<turn>` (on that turn all the animals and villagers receive the vortex flag; with
`HUNT_VILLAGER` before the downing there is no hunt, after it the villager gets up), `OPENBLACK_TEST_VIEW_LOCK=1` (the
camera is placed every turn next to the animal, for the birds). Land2 (`-s Land2.txt`) has lions, tigers and wolves.

Debug > Windows > Animals reads out the animal nearest the hand (its states, reaction, prey and food, flock and lair, needs); it is closed by default and writes nothing ([the debug windows](../project/debugging.md#windows)).

## Pending

- **The order** of forests and animals in the map scripts is unverified; none of the
  in-game effects above was seen on screen. Settled by an original run's object trace of a land's load beside
  openblack's.
