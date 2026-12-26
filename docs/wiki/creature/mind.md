# The creature's mind

## Summary

The creature's mind is what makes it choose what to do: 40 desires that grow from their sources and fade, two
decision trees per desire (how good a thing is as what a plan is for, and how good it is to act on), learning from
the player's strokes and slaps,
learning skills and miracles by watching them, the things it looks at and the things that frighten it. The mind is
kept in a mind file (`.erc`), which a profile's creature is loaded from and saved to.

openblack reads and writes the mind file byte for byte, and has the desires, the decision trees, the learning, the
watching, the look and the fear test as pure functions with tests. The planner that turns desires into plans is on
[Plans and needs](plans-and-needs.md). The game reports miracle sightings (the miracle reactions, deeds done
with a miracle and a given one-shot globe cast) and skill sightings (the hand's totem and storage pit, a villager seen
again), and the creature help tells the learning messages. Not yet ported: the learning meter's display, and the original's candidates
for the look and for fear, which come
from the creature's beliefs about the scanned map cells rather than from the whole world.

## The original

### The mind and its file

#### The mind file's format

- The names in a mind file are enciphered with MSVC `rand`'s LCG (214013 / 2531011, `>> 16 & 0x7FFF`) seeded with
  0x913 for each name.
- The two `.erc` files in `Scripts\CreatureMind`, `C4ba71b36.erc` (a Mandrill, row 14) and `Cacab45d4.erc` (a Tiger,
  row 2), are version 33. They are not templates: they are two profiles' creatures, the files `LOAD_MY_CREATURE` reads
  ([The player's creature](players-creature.md#the-players-creature)).
- `Profiles\<name>\creature.lhp` is not a mind file (both profiles' files are refused as an unsupported version): it is
  an export the game writes and never reads back.

#### The counts by object type

`CreatureMental::SaveMind` 0x4E79D0 writes, for each of 45 object types (0x2D, 0x4E7F57), three words: mind +0x183A8
+ 4t (0x4E7F5C), +0x1845C + 4t and +0x18510 + 4t; the reader fn_004E84A0 reads the first two from version 0x1D (29)
and the third from 0x1F (31) (0x4E8B88..0x4E8BCD). The first is `HeldObjectActionCounts`, how many times the creature
played with a thing of the type it held up (`ConstructSubActionsForHoldObject`, 0x4A2CBF / 0x4A2D5A; the first gift of
a kind from the hand reads and sets it too, see [grab-hold-and-throw.md](../hand/grab-hold-and-throw.md)); the third
is the not-food count (+0x18510). openblack keeps them as `creature_mind_model::ObjectTypeCounts::heldPlays`, `eaten`
and `notFood`, read and written through `MindFileData::learningCounts`.

#### The body's fields

Checked in the game's writer 0x4E8E70 and reader 0x4E8FF0:

- physical +0x70 is unnamed (it reads like a turn number);
- then +0x08 the age, +0x0C the strength, +0x14 the fatness, +0x18 the previous fatness, +0x1C the energy, +0x20
  (from version 6), the u16 flags, and six needs from +0x2C (the amount of poo, the exhaustion, then four more);
- from version 22, an int from +0x50 and the size.
- The names Age, Strength, Fatness, PreviousFatness, Energy, AmountOfPoo and Exhaustion are the format strings of
  `Creature::OutputCreatureInformation` (0x4785A0 is inside it).
- The fatness and previous fatness were first named by bw_creature_editor.py, a creature-editor tool shared on the
  openblack Discord (credited in `MindFile.h`), which walks the same sections as openblack's reader up to the body.

Where that tool differs from the original, which openblack follows:

- a belief's two numbers are the object's x/z position (`UpdateAttributes` 0x4D7E80), not object ids;
- the 42-entry table holds (count, last turn) per spell (`ConsiderLearningAction` 0x4E2443, 0x4E2499);
- the physique file's first number is the species row, not a version (it equals the mind file's species in every
  copy checked).

#### Saving a mind

- `SaveMind` 0x4E7820 and its writers reseed nothing: none of `srand`'s four callers (0x577727, 0x87AF37, 0x8861F7,
  0x88BB89 [V]) lies in them.
- The writer `fn_004E79D0` takes the spells' before-values (`fn_004F5E60` / `F00` / `FA0` on +0x370): the size, the
  strength and the alignment the creature had before any spell of that kind began (before big, else before small;
  before strong, else before weak; before nice, else before nasty).
- For the local player's creature while the land's `CreatureCurse` script runs (0x6EB760) it takes instead the script's
  globals `OriginalSizeOfMyCreature` × the float 0x3D888889 ([0x8C9D38], 0.0666666701; in `CreaturePhysical::SaveBody`
  0x4E8E70 at 0x4E8F00, which `SaveMind` calls at 0x4E7E94) [V], `OriginalStrengthOfMyCreature` and
  `OriginalAlignmentOfMyCreature` (0x6EB790). The four names sit in the exe near the "Save Mind" and `CreatureMentalSaveAndLoad.cpp` strings
  (0x7DFF00..0x7E0010), and `Scripts\Quests\challenge.chl` holds them as script names. The exe has no
  `OriginalFatnessOfMyCreature`, though the script keeps one.
- The game also keeps the cursed creature's values natively, as `ScriptCreatureCurse {height, strength, alignment}` in
  `GGame::script_creature_curse` (bw1-decomp `Game.h:224`). `GGame::Save` calls `ScriptCreatureCurse::Init` on the
  local player's creature (0x6F6190; `GGame::Save` 0x5541FC is its only caller) and writes the record last
  (`GameOSFile::WriteIt`, 0x556F80); `GGame::Load` reads it back (`ReadIt`, 0x557070) and the load's resolve hands it
  to `ScriptCreatureCurse::ResolveLoad` with that creature (0x6F61E0), called from `GameOSFile::ResolveAllLoads` (0x561D50) [V]. `Init` keeps the
  creature's height (`GetHeight`, vt+0x42C = 0x477F50), strength (physical +0xC) and alignment (+8), or 0, 0, 0 without
  a creature. `ResolveLoad`, while the CreatureCurse script runs (`GScript::IsScriptRunning` 0x6F61FC) and the kept
  height is above 0, puts them back (`Creature::SetHeight` 0x47DE80, `CreaturePhysical::SetStrength` at 0x6F6231,
  `GAlignment::CrudeSet` at 0x6F6240) after the mind file is read: the record does not go through the mind file.

#### The examples a mind file saves

- `DecisionTreeAgenda::SaveExamples` 0x4E92D0 writes the tree's example count (+0x10), then per example its context's
  (episode +8) lesson kind (+8), desire (+0xC) and action (+0x10) with `fn_00712160`, the context's belief (+0x14)
  through `CreatureBelief::Save` 0x4E8D90 (its type, its place +0x24 / +0x28, the attribute count and values), then
  the feedback (episode +0xC, `fn_007121E0`).
- Every example is made in two places. `fn_004E14C0` (its only callers are `LearnParticularLessonFromFeedback`
  0x4E11C0's four, 0x4E12DD..0x4E1440) puts a new episode {context, feedback} in the tree that `fn_004E1530` picks
  for the context's kind (kind 1: the first tree, kind 2: the second); `fn_004D42C0`, its add, has no other caller.
  `LearnParticularLessonFromFeedback` makes those four contexts with `fn_004E1CF0(kind, desire, belief, 0)`
  (0x4E12C5..0x4E12CC and 0x4E1323..0x4E132B with kind 1, 0x4E13C2..0x4E13C9 and 0x4E1420..0x4E1428 with kind 2):
  the action is always 0, and the belief is a copy (vt +0x34; `CreatureBelief::operator=` 0x4DA010 copies the place +0x24) of the creature's own,
  with the place it had then. The
  other is the starting lesson (below; kind 2, desire 4, action 0, `fn_004CE200`). `sub_4CBC20`, `sub_4CC990` and
  `sub_4CD800` also build kind 2 contexts and add them with `fn_004CE200`, but have no callers.
- So every example the game teaches is saved with the kind of its tree (1 in the first, 2 in the second) and action 0;
  only one read from a mind file keeps that file's own fields.

#### The starting lesson

📼 1.20 only `Creature::Initialise` 0x4744B0 calls `fn_004CB3C0` (its only caller; the source file named in it is
CreatureInitialLesson.cpp):

- It switches on the creature info's +0x1F4 into five empty cases (jump table 0x4CB3F4), so no species has a lesson of
  its own.
- It builds one villager belief (`CreatureBeliefAboutVillager` ctor 0x4DB110) with allegiance 1 (`ALLEGIANCE_ENEMY`),
  origin 0, animate 0, player 0, harder-than-me 0, creature type 0, type 6 (a villager), sex 0, job 0, life 1 and on
  fire 1 (not on fire), a context of the lesson kind 2 for desire 4, Hunger (`fn_004E1CF0`, 0x4CB660..0x4CB668), and an
  episode with the feedback [0xBDEA94] = 0.8 (0x4CB688; the 10th entry of the feedback scale at 0xBDEA70).
- Only when the hunger act-on tree (Creature +0x164, the mind, → +0x2528) has no example yet (+0x10 = 0, 0x4CB6B4) is
  it added (`fn_004CE200`) and the tree grown again (`fn_004D4340`).
- One example makes the tree a single leaf of the step 0.6, the first within a quarter of 0.8, so a new creature finds
  every thing it may eat worth 0.6 (usefulness 0.125 against 0.1 for nothing known) until other examples split the
  tree.

<a id="how-a-tree-is-grown"></a>
#### How a tree is grown

✅ [V: the Ghidra export and the frozen exe read through xref, the maths run on the oracle, 2026-11-14] A desire's tree
is grown again from its examples after each new one (`fn_004D4350`: the root `fn_004D4270`/`fn_004D4D30`, then
`fn_004D4F70` on each node still to grow):

- **The attributes a node may test.** The root takes the desire's attributes (the desire attribute table, up to 10, up
  to the first 0x17) that every thing has, the seven up to the kind (`fn_004D68F0`, `fn_004D69A0`: attribute ≤ 6). A
  child takes its parent's less the one the parent tested; below a test of the kind (attribute 6) it also takes, from
  the attributes of the branch's own kind (the prototype belief `DAT_00c83ab8[value]`, vt +0x1C/+0x20), those that not
  every thing has and that the desire allows (`fn_004D69B0`, `fn_004D6950`).
- **A leaf.** A node with no attribute left, or whose entropy is below 0.01 (`fn_004D66E0`), or whose best gain is not
  above 0, is a leaf. The best attribute is the first of the highest gain: `fn_004D6780` puts each attribute, in the
  node's order, before the first with a smaller gain.
- **A split.** The test of an attribute has a child for every value of its range (`fn_004D6A50`, the attribute's
  `ValueRange` vt +0x20: 3, 3, 2, 8, 2, 17, 24, 2, 9, 4, 17, 3, 41, 4, 43, 45, 3, 17, 2, 32, 32768, 2 and 41 by
  attribute, slot 22 built with the dominant desire's vtable 0x8CFB3C), each with the examples of that value in the
  parent's order (`fn_004D6870`). A child with no examples is a leaf with the step of the node above it.
- **The step of a node** (`fn_004D6700`): the mean of its examples' feedback, added up in the list's order, newest
  first, one float step at a time, then divided by the count; the step is the first of the 11 within a quarter of it
  (`fn_004D6E70`, `|f - step| <= 0.25` as `test ah, 0x41`, so a feedback that is not a number takes the first step). A
  node with no examples takes its parent's. A mean further than a quarter from every step gives -1, and a walk down
  the tree (`fn_004D50F0`) never ends on such a node; openblack gives it the nearest end step.
- **The entropy** (`fn_004D6CD0`): the counts of the feedback's signs (`fn_004D6E20`: 0 ≤ f; not a number is
  negative) and of its steps (a feedback within a quarter of no step is in none), each `sum = sum − log2(share) ×
  share` in float steps, then `(sign + sign + steps) × 0.333333343`. The logarithm (`fn_004D6EA0`) is `fldlg2; fyl2x`
  times the double 3.3219279368523034, a little less than 1 / log10 2, so `log2(0.5)` is −0.99999994.
- **The gain** (`fn_004D6B10`): 0 when any example lacks the attribute; else the node's entropy less the sum of
  `entropy(part) × share` over the values in order, over the split's own bits (as the entropy's), at least 1.
- **The walk** (`fn_004D50F0`): a thing goes down the child of its value until a node with a step; a value out of
  the range matches no child, and the walk never ends (openblack: no leaf).

The oracle pins the logarithm (every share up to 128 examples), the entropy and the step of a node (3 031 sets of
1 to 16 examples each, 20 of them chosen so that the order of the sum changes the step):
`test/oracle/data/tree_share_log2.txt`, `tree_entropy.txt`, `tree_leaf_step.txt`. openblack: `creature_tree::Build`,
`MeanFeedback`, `Entropy`, `Gain`, `LeafOf` in `src/Creature/CreatureDecisionTree.cpp`.

#### Usefulness from a tree

A thing's usefulness to the planner comes from its tree's utility
(`DecisionTreeCollection::ConvertUtilityToUsefulness` 0x4D7670) [V]: below 0, or a value that compares with nothing,
gives 0, and it is capped at 0.125, so everything learnt to be worth more than about 0.028 is as useful as anything
else. The mind's sigmoids are `Creature::SigmoidThreshold` and `GUtils::SigmoidThreshold` over the game's 41 exact
floats ([GUtils distances](../engine/coordinates-and-angles.md#gutils-distances)).

#### The two trees of a desire

Each desire has two trees, and neither is about the thing used [V]:

- **Where they are**: the `DecisionTreeCollection` at mind +0x2478 is two arrays of 40 agenda pointers, type 0
  (`DECISION_TREE_TYPE_ACTIVITY_OBJECT`, +0x2478 + 4d) and type 1 (`DECISION_TREE_TYPE_ACTION_OBJECT`, +0x2518 + 4d).
  Its constructor 0x4D7220 builds, for each desire, the type 0 agenda then the type 1 one
  (`DecisionTreeAgenda(type, desire)` 0x4D43F0); an agenda keeps its type at +0, its desire at +4, its examples at +0xC
  (count +0x10) and its tree at +0x14.
- **Type 0, the goal tree** (what a plan is for): `GetActivityObjectUsefulness` 0x4E9900 reads it (bw1-decomp
  `GetActivityObjectUtility`: `agendas[DECISION_TREE_TYPE_ACTIVITY_OBJECT]`). Its callers choose or judge a goal:
  `CalculateDesirabilityOfProposedActivity` 0x4C45FA, `AssessParticularObject` 0x4C51EA, `ShouldNearestTownBeAttacked`
  / `Helped` 0x4D3322..0x4D33A4, `UpdateSourcesFromBelief` 0x4DE822, `IsObjectSuitableForDesire` 0x4E37A0, the goal
  search fn_004F08D0 0x4F094D and fn_004F0980 0x4F0A17, `SetupReactToFire` 0x4F2FB1.
- **Type 1, the act-on tree** (what the plan's action is done to): `GetObjectToActOnUsefulness` 0x4E9A70 reads it
  (`[mind + 4d + 0x2518] + 0x14`, 0x4E9B67..0x4E9B78) and multiplies the tree's usefulness by
  `CalculateDistancePriority` (0x4E9B5E) and by the desire's object factor (the desire table's +0x24 member, 1 when
  there is none; 0.01 for Curiosity on an `Object` whose vt+0x350 says no and whose type, by vt+0x10C, is marked at
  mind +0x1D420, 0x4E9B02..0x4E9B52); for a creature kept within an area, beyond its radius it is 0, except for
  HangAroundAtHome (35) on a thing whose vt+0x35C says yes. Its callers judge what to act on: the action choice
  fn_004F1A10 0x4F1ABF, the act-on choice without a goal fn_004F10A0 0x4F112B, `FindBestObjectToActOn` of the town,
  flock, creature, forest and citadel beliefs (0x4DAD7F..0x4DAFE9), the two gates of
  `FindSomethingToDoOnObjectUsingObject` (0x4C540E, 0x4C5476), `HowInterestingIsObject` 0x4C3B44,
  `SetupReactToCreature` 0x4F2D30 and the sub-action sub_50A380 0x50A64D.
- **The goal tree's tests** (`GetActivityObjectUsefulness` 0x4E9900, v1.42 bytes as bw1-decomp) [V], each giving 0
  before the tree is read: (1) a desire below 40 whose initial info +0x30 is set (`field0x20`, our `searchesForGoal`),
  on a belief with no associated beliefs (+0x1C, the count of the beliefs `AddBeliefAboutAssociatedObject` 0x4D8BB0
  hung on it: a town's abodes, villagers, fields and totem, a flock's animals, a forest's trees, a citadel's parts)
  whose type (vt+0x2C) is not 8, a creature; (2) the creature's leash on (`GetInterfaceStatusLeashOn` 0x4CF060) and
  tied to a thing (+0x12C → +0x24) the creature has a belief about (`GetBeliefAboutObject` 0x4D7B80, no new belief),
  whose associated belief (0x4D8BB0, which makes one if needed; a creature's is its own) is not this belief; (3)
  `IsConfinedToArea` 0x47CCE0 and the distance from the creature (+0x14) to the belief's place (+0x24) above the
  confinement radius (+0x11B4; `test ah, 0x41`, so not above for equal or NaN), unless the desire is 35 (hang around
  at home) and the thing's vt+0x35C says it is a temple part, which goes straight to the tree; (4) anger (2) at a
  thing whose vt+0x34 says creature and vt+0xA4 casts it, when either creature's friend list (+0x3D0, {next,
  creature} nodes) holds the other. Then the type 0 tree (`CalculateUtility` 0x4D4BF0, `ConvertUtilityToUsefulness`
  0x4D7670). openblack: `creature_planner::GoalUsefulness` (the tests on `GoalFacts`) under
  `mind_detail::GoalUsefulnessOf`, which reads the facts: the associated count is
  `creature_object_beliefs::Store::CountBelongingTo`, each new belief keeping the whole thing it was taken to belong
  to as `CreatureMindSystem::ComeAcross` makes it (`Belief::belongsTo`, from `BelongsTo`: a villager's, abode's,
  field's or totem statue's town, an animal's flock, a temple part's temple, and since 2026-11-23 a tree's forest, or
  with none the closest forest with trees nearer than 1000 m, while it is available, each forest's own entity,
  `ForestData::entity`); the leash's tied thing must be believed in and its whole thing is `BelongsTo`'s;
  the area is `KeptWithin`'s, the distance from where the thing stands now (no believed place); friends are
  `CreatureFriends`. Its users: the sightings' source stirs (`ActivityUsefulness`), the fire reaction, the planner's
  goal over its beliefs (`GoalAmongBeliefs`), `DesireAboutCreature`, `WorthAboutCreature`, the asked partner's worth
  (`RequestPartner`) and the nearest town to
  attack with a friend (`SituateFriends`). Tests `CreaturePlanner.GoalUsefulnessTakesWhatWasLearntUnlessATestRulesTheThingOut`,
  `CreatureObjectBeliefs.ItCountsTheBeliefsItTookToBelongToAWholeThing`. Not in ours: the side effect of (2) making or updating the tied thing's whole-thing belief, a re-association after the first
  sighting, and a forgotten whole thing's belief made again starting with no associated beliefs. raffclar's
  `ActivityUsefulness` (master fded0abfd) has (2), (3) and (4) without the tied thing's belief and without (1).
- **The mind file** keeps them by desire, type 0 then type 1: `DecisionTreeCollection::Save` 0x4E9150 writes 40, then
  for each desire the agenda at +0 and the one at +0xA0 (`DecisionTreeAgenda::Save` 0x4E9250: its type, its desire
  twice, its examples); the reader fn_004E9190 (from fn_004E84A0 0x4E8802) loads them in the same order by place
  (fn_004E9290 reads the type into +0 and the desire into +4, then grows the tree, fn_004D4340).
- **What teaches them**: every lesson goes through `LearnParticularLessonFromFeedback` 0x4E11C0 → fn_004E14C0, which
  takes its tree from fn_004E1530 by the lesson kind (context +8) and the desire (+0xC): kind 1 the desire's type 0
  agenda, kind 2 its type 1 agenda, kinds 0 and 3 (the lessons about the desire and about the action) and any kind
  above 3 (an unsigned compare) none (jump table 0x4E1560; run in the oracle on a fake collection for the kinds 0 to 4
  and the desires 0, 4 and 7). Kind 1: the feedback's lesson about what the plan was for (fn_004E0FC0),
  `UpdateHowNiceIsCreature` (±0.5, 0x4C4E48, 0x4C4EB7) and what the player shows on the aggression or compassion leash
  (`MimicPlayer`, ±1, 0x4E0EEA, 0x4E0F61). Kind 2: the feedback's lesson about what the plan was done to, and learning
  to eat what it holds (fn_004E06A0 0x4E085A, 1.0). Both kinds: copying the player (`DecideOnNewPlan` 0x4EA7B5, 0.5
  each) and the forgotten order (sub_4E1150). The starting lesson adds to the type 1 Hunger agenda directly (+0x2528).
  A kind 1 lesson teaches the plan's desire the feedback and every other desire with a dependency on it (the
  dependency table, non-zero) the dependency × the feedback, in the desires' order (bw1-decomp
  `LearnParticularLessonFromFeedback`), all about the plan's activity object. For the leash
  (`LearnLessonFromLeashInstruction` 0x4E0DE0) that is the shown thing's associated belief (0x4E0E40 into the plan's
  activity object, 0x4E0EA4: the act-on and used objects are the shown thing's own belief), so a villager shown
  teaches about its town; a thing with no associated belief makes no lesson. The encouraged desire's lesson (+1) comes first and the discouraged one's (-1) second on both leashes: anger then compassion (be-friends for a creature) on the aggression leash, compassion (be-friends) then anger on the compassion leash (the first plan from the encouraged register at 0x4E0E9F with +1 at 0x4E0E88, the second from the discouraged one at 0x4E0F16 with -1 at 0x4E0F4E; v1.42 bytes, as bw1-decomp's C); openblack's `leash::LessonsFor` teaches the compassion leash's in that order since 2026-12-21 (anger came first before). openblack: `LearnAboutGoal` in
  `CreatureMindLearning.cpp` (over `creature_learning::Spread`) for `ChangeHowNice` and the leash's shown things in
  `LearnTurn`, the leash's about `BelongsTo` of the shown thing (a tree shown teaches about its forest since 2026-11-23).
  Three more initial lessons (sub_4CBC20 on type 1 Hunger, sub_4CC990 on type 0 Anger, sub_4CD800 on type 0 Impress)
  have no caller.
- **In the data**: in both `.erc` files of `Scripts\CreatureMind` the type 0 trees hold towns (0), creatures (8) and
  flocks (22), the things plans are for; the type 1 trees hold villagers (6), animals (7), abodes (3), fields (11) and
  the like, the things done to; Hunger's type 1 tree holds the starting lesson's enemy villagers at 0.8.

#### The innate personality

The `CreatureMental` constructor 0x4D22F0 builds, after the desires and their sources, the innate personality
(`fn_004E2E70`, this = mind +0x1AA14, from the creature info): nine fields, kindness +0x1AA14 (info +0x350),
aggression +0x1AA18, lethargy +0x1AA1C, friendliness +0x1AA20, communicativeness +0x1AA24, an unnamed +0x1AA28 and
three unnamed +0x1AA2C..+0x1AA34. Each is the info's value jittered and clamped to [0, 1] when [0xD00DEC] is set (it
always is: [A creature with no plan](plans-and-needs.md#a-creature-with-no-plan)), with the spread 0.1 ([0x8AB22C]) for
the first five, 0.3 ([0x8AB23C]) for the sixth and 0.4 ([0x8C7A44]) for the last three, by a macro that draws again at
every test. The first five are what the innate desire sources read: the source table at 0xC8D478 (0x20 a source)
gives sources 5, 11, 26, 35 and 39 the getters 0x4DEF10, 0x4DEF30, 0x4DEF40, 0x4DEF50 and 0x4DEF60, each a plain
`fld [mind + 0x1AA14 + 4·i]`, which `CreatureDesires::UpdateSources` 0x4DE620 reads every turn before the fade, and
setters (0x4DEF70 and on) that `CreatureDesires::SetSource` 0x4DE6C0 calls, so `MakeAllSourcesMaximum` 0x4DE780 sets
the value to 1. Ours: `creature_desires::InnateTrait` in `ReadSource`, and `creature_desires::TakeMadeFull` before the
sources are read (read 2026-11-14). The other four (read 2026-11-15, xref `field Creature` and the Ghidra
export): the sixth (+0x1AA28) is read by nothing; the last three are the look's interest scales, by the kind of thing
looked at: `fn_004D1CB0` (from `ConsiderNewObjectToLookAt` `fn_004D1D70`, `ConsiderNewMountainsToLookAt` and
`ConsiderNewWaterToLookAt`) gives a candidate's interest as personality [+0x1AA2C + 4 · kind] (kind 0 a thing, 1 a
hill, 2 the sea: +0x1AA2C, +0x1AA30, +0x1AA34) × the candidate's own interest × a fall-off, 1 within half of
10 · √(vision range) and 1 − d / (10 · √range) past it (the distance clamped to 0 and that range); the hill and the sea
considerations also read their own scale directly. openblack's look reads all three since 2026-11-22. Then `fn_004F1FF0` (the `CreaturePreviousActions` constructor, mind +0x1CE98) gives each of the 328
actions a `GameRand(120)`. How many draws each part makes and where they fall:
[Where the creation draws fall](../engine/random.md#where-the-creation-draws-fall).

### Learning by watching

`ConsiderLearningAction` and the magic scroll, read in the disassembly (bw1-decomp has no bodies).

#### Considering a sighting

**`CreatureMental::ConsiderLearningAction(type, index)`** 0x4E2380, type 0 a skill, 1 a miracle. The mind's fields:
+0x20CE4 mind active, +0x1A9FC `CreatureActionsKnownAbout` (two lists, skills and miracles), +0x17D38 + 4·i a
miracle's sightings, +0x17DE0 + 4·i its last turn, +0x20D18 the creature. The turn is the game's (`g_game`+0x205A40).

1. With the mind not active it returns 0 at once (0x4E2388), for both types. The flag is cleared when the freeze spell
   starts (0x4F5449, after `FinishActionUnsuccessfully("frozen by spell")`) and set again at the thaw (0x4F54F6).
2. **The prerequisite**: a static table at 0xBDFAE0 (initialised data, nothing writes it), 8-byte entries
   `(type, index)` at `[type·42 + index]`, type 2 for none. When there is one and `KnowsAction(type, index)` 0x4E2890
   is false it returns 0: no message, nothing written. The miracle rows: 2 and 3 need miracle 1; 5 and 6 need 4; 8
   needs 7; 9 needs 8; 11 needs 10; 17 needs 16; 18 needs 17; 40 and 41 need skill 0 (building). Every other row is
   none. (The skill rows 0..17 are none; 18..41 read (0, 0), but there are only six skills.)
3. **A miracle**:
   - with the creature's phase (+0x1268) below the row's (0xCA9CD0 + 0x70·i): message 0xB, return 0, nothing counted;
   - when `now − last > 50` (unsigned, `ja`) or `last == 0`, the count goes up by 1, and by 2 more with the leash on
     and of type 2 (the rope; leash +0x12C → +0x1C): 1 or 3. A last turn of 0 is the "never seen" mark;
   - `last = now` always, also when the sighting did not count;
   - `AddActionLearnt(creature, 1, i, notify 0)` 0x4E28C0: the miracle is known about from this sighting on;
   - `needed = NumTimesMagicActionMustBeSeenBeforeItIsLearnt(i)` 0x4F8CA0, `fild(timesToSee)` times
     `fmul dword[CreatureInfo + 0x37C]`, 0 for i ≥ 42, not rounded. The game thread runs the x87 at 24 bits
     ([The game's FPU](../engine/floating-point.md#the-games-fpu-runs-at-24-bits)), so it is the float product:
     15 × 1.2 is 18 exactly;
   - `needed <= count`: message 7 and result 1, and the meter (`fn_0047CDA0(1.0)`) while `count − needed < 3`
     (the 3.0 at 0x8C2C50); return 1;
   - otherwise `share = count / needed` (float); `share >= 0.75` (0x8AB274) gives message 9; the meter
     `fn_0047CDA0(share)`; return 0.
4. **A skill**: phase against 0xCAAF40 (too young: message 0xA); the first-seen turn (0 again the mark) at +0x17D20,
   the count at +0x17D08; the whole seconds since the first sighting, `(turn − first) div (1000 div [0xD01A38])`, at or
   above the row's watching time (0xCAAF38) give the meter at 1.0 (only if not yet known), then
   `AddActionLearnt(…, notify 1)`; otherwise, not known, message 8 and the meter at 0.5.

`fn_004C9FE0(code, index, 0, 0, 0)` shows a learning message, only for the local player's creature (🔍 inferred from
its player check at 0x4CA036; codes 6 and 7 learnt, 8 and 9 nearly, 0xA and 0xB too young).

#### The meter

📼 1.20 only `fn_0047CDA0(share)` does nothing unless the game turn − Creature +0x1124 > 100 (`cmp ecx, 0x64; jbe`); then the
turn is kept, and a 0x98-byte floating text of share × 100 in the wide format "%.0f%%" (0x9D0668) is made
(`fn_00827A50`, list [0xEB9A74], white, 1.0) at the head (`fn_004813B0`, y + 1.0), sized `GetHeight` × 0.1.
`GLandscape::Draw` steps and draws the list (0x5E629B → `fn_00827B90`): each text lives 6000 ms, rises 0.003 × size a
ms, grows by 1 + t/6000 and fades near its end. No debug gate is on this path.

#### Who reports a sighting

The six calls ([V] byte scan, each 📼 1.20 only; `xref.py callers 0x4E2380`, read on the v1.42 exe 2026-10-29):

- `CreatureBeliefAboutVillager::UpdateAttributes` 0x4D8070 (the call at 0x4D8158), run for a villager the creature
  already believes in when it sees it again, after the common `CreatureBelief::UpdateAttributes` 0x4D7E80. It returns
  when the creature's phase (+0x1268) is below 3 or it is under a script's control (Flags +0x25 & 4), and for the
  current plan's desire (mind +0xF50, the byte table 0x4D8208 over the jump table 0x4D8200) of 0..5, 7, 8, 11, 14..16,
  19..23, 25, 26 or 39; it goes on for 6, 9, 10, 12, 13, 17, 18, 24, 27..38 and anything above 39 (40 is no plan). The
  villager's top state (`GetTopState` 0x5F27F0); for 0x17 (WAIT_FOR_ANIMATION) its final state (+0x8D); for 0x21
  (GOTO_STORAGE_PIT_FOR_FOOD) more than 40 m (0x8CF300, `test ah, 0x41`: strictly more) between the villager (+0x14)
  and its walk's goal (+0x80, `GetDistanceInMetres` 0x74CD70), 0xA3 (DECIDE_WHAT_TO_DO). The skill is the state row's
  `ActionKnownAbout` (`GVillagerStateTableInfo::Infos` 0xDB9E68, stride 0x114, +0xF0, so +0xE0 of the row's data);
  for 6 (none) or a skill already known (`KnowsAction(0, skill)` 0x4E2890) nothing; else `ConsiderLearningAction(0,
  skill)` and `ForceActivityAndForceAction(6 Curiosity, no activity belief, 0x4F ExamineByFollowing, this belief, no
  third, 0, 1)` 0x4C4450, every time it is seen again until the skill is learnt. Then, for a villager with a town
  (vt +0x48, Villager +0x12C) whose player (`Town::GetPlayer` vt +0x1C) is neutral (`IsNeutral` 0x64AC00) or not the
  creature's (vt +0x1C), mind +0x70C += 0.5 (0x8AA3B4), kept within 0..1 (0x4D81A2..0x4D81F0), only on this path:
  phase, script control and the plan's desire end the function first ✅ [V]. The value is
  `CreatureDesires::DesireToImpressFromVillagersWhoNeedIt` (the desires sit at mind +8, so desires +0x704): 0 in
  `Initialise` (0x4DC1F0), × 0.99 (0x8D005C) at the end of every `UpdateSources` (0x4DE69D..0x4DE6AB, after the sources'
  loop), and read only by source 1's getter 0x4DEF20 (`IMPRESS_FROM_SEEING_OBJECTS_WHICH_DESERVE_IT`; entry 1 of the
  source entry table 0xC8D478, filled by the static initialiser at 0x4DD494), which `UpdateSources` writes over that
  source's value each turn before the source's own × 0.999 (info.dat's source table). Source 1 is only the Impress
  desire's (info.dat's desire table, desire 0: sources 0 and 1). `xref.py field CreatureDesires 0x704` and a byte scan
  of `.text` for +0x70C behind a creature's mind pointer (+0x164) find no other access, so it is not saved with the
  mind 🔍. openblack: `creature_desires::Desires::impressVillagers`,
  raised by `CreatureMindSystem::WatchVillager` (`creature_watching::RaisesWishToImpress`,
  `creature_desires::SeeVillagerToImpress`), faded in `creature_desires::UpdateSources` and read for source 1
  (`creature_desires::sources::k_ImpressFromSeeingVillagers`) by the mind system's source reader; tests
  `CreatureDesires.TheWishToImpressVillagersGrowsByHalvesAndFadesWithTheSources`,
  `CreatureWatching.AVillagerOfAnotherPlayersOrANeutralTownRaisesTheWishToImpress`,
  `CreatureMindSystemTest.AVillagerOfAnotherPlayersOrANeutralTownSeenAgainMakesItWishToImpress`; the creature mind
  panel's "Desires and likes" shows it. So the reach is the creature's beliefs about villagers, the objects its eyes sweep, not a
  fixed radius.
- 0x4EA6ED `MimicPlayer` (labelled `DecideOnNewPlan`; magic): a deed done with a miracle it has not seen often enough.
- 0x4F2945 in `LearnActionFromReaction` 0x4F2930, which skips index 6 (`cmp eax, 6` on the index), from:
  - `SetupReactToHandPuttingStuffInStoragePit` 0x4F2B80 (reaction 22, made by the store the hand drops a resource into):
    `AddBeliefAboutObject(pit)`, skill 3, the reaction taken up; its priority 0x4F2BC0 is the table's (byte at
    `ReactionInfos` + 22 × 0x64 + 0x10) for a creature with a player (vt +0x1C) whose type (+0x8E0) is not 2, the
    computer's, else 0;
  - `SetupReactToHandUsingTotem` 0x4F3820 (reaction 17, made as the hand takes hold of a totem):
    `AddBeliefAboutObject(totem)`, `ForceActivityAndForceAction(6 Curiosity, none, 0x14 ExamineByLooking, the totem's
    belief, none, 0, 1)`, skill 2, the reaction taken up; its priority 0x4F37D0 as the pit's, and 0 also when
    `CanSeePos` 0x477440 fails for the totem's place;
  - `SetupReactToNiceMagic` / `NastyMagic` (magic).
- 0x4F2963 in `LearnActionAndConsiderShowingLesson` 0x4F2950, which also keeps an action at mind +0x21D0: no static
  caller and no reference to its address in the code or data [V], so it never runs.
- 0x50613D in sub_5060D0, stage 1 of the creature sub-action AddToHome (row 0x45 of the step table written by
  0x4F8D70: its stages at 0xBE32B8, its name "AddToHome" at 0xBE3268): it adds the sub-action's object to the home's
  list (Creature +0x120C, count +0x1210) and considers skill 0, building. The sub-action is queued only by
  `CreatureAgenda::ConstructSubActionsForBuildHome` 0x4A5340 (the push at 0x4A5724), which needs a home under
  construction that nothing makes ([home_and_pen.md](../project/progress/creature/home_and_pen.md)), so it never runs.
- 0x50A4EC in sub_50A380, what the creature does with the thing it carries after it was given one (the kept action
  at mind +0x21D0, set by the give and by `ForceActOnObject` for a thing whose vt +0xAC answers): for a one-shot
  globe (vt +0xAC the `OneOffSpellSeed`) with the creature at phase 8 or more, the globe's first miracle
  (`GetSeedInfo` 0x72A5F0, `GetFirstMagicType` 0x72B230); with its row's flag (+0x50 of the 0x70-byte row) 1 a plan
  of action 0xE5 (CastOneOffSpellInHandCompassionate), else 0xE4 (CastOneOffSpellInHandAggressive); for a miracle
  below 0x1A at the best thing for that plan (`FindBestObjectToActOnFromAction(plan, 0x18)`), from 0x1A at itself
  (compassionate) or at a thing nearby (`GetNearbyObject`, aggressive); when the plan is valid,
  `ConsiderLearningAction(1, miracle)`, then the plan forced and mind +0x1C14 = 1.

#### No miracle known at the start

The `CreatureMental` constructor 0x4D23D6 builds `CreatureActionsKnownAbout` through fn_004E21F0 with both lists
empty. Field +0x54 of `CreatureMagicActionKnownAboutEntry` (1 in 24 rows of `Scripts/info.dat`: 0, 1, 4, 10, 13..30,
34, 35) is read only by the computer players' creature code: every reference to 0xCA9CD4 in the code is in fn 0x4E1F70
(counts the flagged miracles not known about), called only from fn_0065BCB0 and from the thunks 0x47C940 / 0x47C950
(no caller, no pointer), and in the helpers 0x4E29E0..0x4E2C80 ("the first flagged miracle not known about"), called
only from 0x659192..0x65A994 in the `PlayerComputerCreature` area.

#### The magic scroll

`CreatureRoom::MakeMagicScrollText` 0x789070: for i = 1..41 (never 0), only when `KnowsAction(1, i)` and the row's
text id (+0 of the 0x11C magic row) is not 0, the percent is `__ftol(min(1, count / needed) · 100)`, in float steps,
cut short. A miracle known about at 0 % is listed.

### What a creature looks at

#### The scan

`Creature::Look` 0x4D0700 → fn_004D07A0 scans up to 9 map cells a turn in a spiral (`CanSeePos` 0x477440), and
fn_004D0A20 hands every object in each cell (it skips those with flag `+0xA & 1`, UNAVAILABLE) to
`AddBeliefAboutObject` 0x4D7BD0 and to fn_004D1D70 (`CreatureInterestingThingToLookAt::ConsiderNewObjectToLookAt`).
That skips the creature itself, tests `CanSeePos` and fn_004774F0(pos, 6), and weighs the object by the virtual
`GetHowMuchCreatureWantsToLookAtMe` (vt+0x3E8) × the distance factor (1 within half the range, else 1 − d/range,
range = √(fn_004EFC70) × 10) × the boredom term (1 − min(watched, 20)/20) × the per-kind weight at mind+0x1AA2C.

#### How much each class is looked at

vt+0x3E8 by class (bodies 0x4D1AF0..0x4D1B80, read through every vtable): the Dove class 0.9 (the vtables of Dove,
Crow, Swallow, Pigeon, Seagull, Bat, SpellDove, SpellBat and Vulture), Citadel 0.9, Creature 0.85, Animal 0.7 (the
vtables of Lion, Tiger, Leopard, Wolf, SpellWolf, Cow, Sheep, Horse, Pig, Tortoise, Goat, Zebra and the Piece/Puzzle
ones), Villager 0.5, Abode 0.4, Tree 0.3, Fixed 0.25, MobileStatic 0.9 for a toy, else 0.4.

The other classes: slot +0x3E8 of all 138 vtables read with `xref.py vtcalls 0x3E8` (2026-11-22). 88 take the base
`GameThingWithPos` 0x4054F0, which loads 0.0 ([0x8AA398]): Town, Forest, Flock, Spell and its kinds, the piles, Pot,
Poo, Reward, Scaffold, the planned buildings, the script markers and highlights' base, Mobile and MobileObject,
WayPoint and the rest. 33 take `Fixed`'s 0x4D1B80 (0.25): Fixed, SingleMapFixed, MultiMapFixed, AnimatedStatic,
BigForest, the chess pieces, CitadelHeart, CitadelPart, CreaturePen, Feature, FishFarm, Flowers, MagicShield,
MapShield, PFootball, PhysicalShield, PrayerIcon, PrayerSite, ScriptHighlight, SpellIcon, TotemStatue,
TownCentreSpellIcon, TownSpellIcon, WorshipSite, WorshipSiteUpgrade, WorshipSpellIcon and WorshipTotem. A class
weighed 0 still takes an empty slot (below).

<a id="the-thing-kept-in-mind-to-look-at"></a>
#### The thing kept in mind to look at

✅ [V: read 2026-11-22 in the Ghidra export and the disassembly; ported the same day, see the openblack part] The mind keeps
one `CreatureInterestingThingToLookAt` (in `VisionState`, mind +0x1AA40; constructor 0x4D1B90 zeroes it): +0x0 set,
+0x4 kind (0 a thing, 1 the mountains, 2 the sea), +0x8 the thing, +0xC..+0x14 a MapCoords (x, z, altitude) for the
mountains and the sea, +0x18 its interest, +0x1C the turns it has been kept in view.

- **Its interest now** (fn_004D1CB0): 0 when not set; else personality +0x1AA2C + 4 · kind (the three look scales,
  [The innate personality](#the-innate-personality)) × +0x18 × the fall-off at the distance fn_004D1C20 gives
  (`GetDistanceInMetres` from the creature's `Pos` to the thing's `Pos`, or to the MapCoords; FLT_MAX when not set),
  clamped to 0 and the reach. The reach is √`GetVisionRange` × 10, where `GetVisionRange` 0x4EFC70 is the square of
  the odd number `(ftol(√(60 · user size + 160)) & ~1) + 1`, so the reach is that odd number × 10 metres. The fall-off
  is 1 below half the reach, else 1 − d / reach.
- **A thing met by the sweep** (`ConsiderNewObjectToLookAt` fn_004D1D70, from fn_004D0A20 with every available object
  of each cell the scan sees, beside `AddBeliefAboutObject`). It skips the creature itself and tests
  `CanSeePos`(thing) and `IsHeadingTowardsPos`(thing, 6) (`IsDirectionClose` against the 3D body's heading). The
  thing's interest is vt+0x3E8, and its fall-off is at its own distance, not clamped. The boredom is the turns kept
  / (1000 div ms per turn), an integer division, so in whole seconds, as a float clamped to [0, 20]. It takes the slot
  when the slot is not set, or when the interest now < (1 − boredom / 20) × scale[0] × fall-off × interest. Taking it
  writes set 1, kind 0, the thing, +0x18 = the interest, +0x1C = 0.
- **The mountains and the sea** (`ConsiderNewMountainsToLookAt` 0x4D1ED0, `ConsiderNewWaterToLookAt` 0x4D2050, both
  from `Creature::MoveMapObject` 0x479E50 before the long-range vision, so every turn `UpdateLocation` runs and as a
  script moves it). `CreatureExplorationMap::FindNearest`(type 6 HILL or 5 WATER, `Pos`, out, preference 0,
  allow the current region 1): the spiral from its region returns the first region of the type it has not visited,
  else the last one found; the point is the region's exact square where the type has one, else its middle cell,
  altitude 0. There is no see test. They are weighed as a thing is, with scale[1] or scale[2], an interest of 0.5,
  and the fall-off at the point's distance; taking it writes set 1, kind 1 or 2, the MapCoords, +0x18 = 0.5 and
  +0x1C = 0.
- **Each turn after the sweep** (fn_004D21D0, the last call of `Creature::Look` 0x4D0700, after the held thing's
  belief). When set: a thing (kind 0) with a thing kept stays and counts a turn (+0x1C + 1) while the thing is
  available (`+0xA & 1` clear), `CanSeePos` and `IsHeadingTowardsPos`(6) of its `Pos`. Otherwise both +0x0 and +0x8
  are cleared. Kind 0 with no thing is left as it is. A place counts a turn while `CanSeePos` and
  `IsHeadingTowardsPos`(6) of its MapCoords hold, else +0x0 is cleared.
- **What reads it**:
  - `Creature::LookAround` 0x4D1870 (from `LookAtMostInterestingObject` 0x4D03B0 when no sub-action look answers,
    and from `LookStoned`, `LookJustWokenUp` and `LookFrightened`) looks at its point when set, else at `DestPos`
    (Creature +0x1214, where it last set off to). The point (fn_004D1BB0) is the thing's x and z with `GetHeight`
    (vt+0x42C) as the height, else the MapCoords; the look is the ground there plus that height.
  - The walk's second look fn_004D0E70 also reads it ([The plan's things met by the sweep](#the-plans-things-met-by-the-sweep)).

#### Which animal is which class

- The animal factory fn_00419E00 jumps on info+0x1F4 (27 cases, table 0x419FD0, and above 26 it returns no object,
  0x419E0C); each case's create function sets its class's vtable, and the cases line up with `AnimalInfo` 0..26.
  Traced through the factory: 0-4, 6 and 8-10 the Animal class, the flying ones (11-16, 20, 21) the Dove class, 22-26
  (SpellWolf and the Piece ones) Animal. Cases 5 (Goat), 7 (Zebra) and 17-19 (Vulture, CitadelDove, CitadelBat)
  create nothing. So every bird the factory makes is looked at as much as a dove, not only the miracle's doves.
- [L/V] `GameOSFile::LoadInstance` 0x55AB4E..0x55B05D (the constructor calls of the save loader,
  `GameOSFile::LoadInstance` (0x55ACAA, 0x55AD10, 0x55B05D), pick the class by the saved type) builds Goat (vt
  0x8AF4E0), Zebra (0x8B1964), Vulture (`Vulture` ctor 0x55EAD0, vt 0x8BB7F8), Bat (0x55EA30), Dove, Crow, SpellDove
  and SpellBat by the saved class; vt+0x3E8 is `Animal` 0x4D1B20 (0.7, [0x8AB238]) for Goat and Zebra and `Dove`
  0x4D1B10 (0.9, [0x8C5844]) for Vulture, Bat, Crow, SpellDove and SpellBat. The `AnimalInfo` comes from the save's
  data, so the class goes with the object; nothing ships such a save.
- The Puzzle classes (PuzzleHorse, PuzzleCow, PuzzleTortoise, PuzzlePig; Animal at vt+0x3E8) are made only by the
  chess puzzle (`PuzzlePig::AddToBoxPositionForChessGame`, 0x6DD1BB..0x6DD384) with the Horse, Cow, Tortoise and Pig
  entries of the animal info table (0xC4E95C, 0xC4E690, 0xC4E0F8, 0xC4EC28: entries 9, 8, 6, 10 of the 0x2CC-byte
  table at 0xC4D030). So no object of the original is known to carry 27-30; whatever it carries, a Puzzle animal is
  of the Animal class (0.7).
- CitadelDove (18) and CitadelBat (19) have no create function and no vtable named for them, so their class is not
  known.

<a id="the-kind-of-belief-each-class-gives"></a>
#### The kind of belief each class gives

✅ [V: every vtable's slot +0x10C read with xref (`vtslots`), each override's body read, the info rows read from
`Scripts/info.dat`] `CreatureMental::AddBeliefAboutObject` 0x4D7BD0 files a belief in one of two lists by
`GetCreatureBeliefListType` (vt +0x110: 0 for Town 0x739200, Forest 0x539A90, Citadel 0x462A70, Flock 0x52F8B0 and
Creature 0x477DF0, 1 for the base 0x401990 and Spell 0x55CEB0); in the list, fn_004D7B00 asks `GetCreatureBeliefType`
(vt +0x10C, 0x4D7B0C) and keeps nothing of a type of 24 or more (`cmp eax, 0x18; jge`). The overrides:

| Type | Classes (vtables whose slot +0x10C holds it) |
|---|---|
| 0 | Town 0x7391F0 |
| 1 | Forest 0x539A80 (only Forest: BigForest keeps the base) |
| 2 | Citadel 0x462A60 |
| 3 | Abode 0x401740: Abode, Creche, Graveyard, PuzzleTotem, SpellDispenser, StoragePit, Totem, TownCentre, Wonder, Workshop |
| 4 | CitadelPart 0x464AA0: CitadelPart, CitadelHeart, CreaturePen, WorshipSite, WorshipTotem |
| 5 | Tree 0x55D950: Tree, MagicTree |
| 6 | Villager 0x55CA70: Villager, SpecialVillager |
| 7 | Animal 0x417840: every animal class (36 vtables) |
| 8 | Creature 0x473F70 |
| 10 | Spell 0x55CEC0: every spell class (13) |
| 11 | Field 0x527F20, FishFarm 0x52C4D0 |
| 15 | Feature 0x422140 (Feature, AnimatedStatic, Flowers, the chess pieces, WorshipSiteUpgrade), Football 0x531180 |
| 16 | Pot 0x55D580: Pot, PotStructure, PileFood, PileWood, PileResource, MagicFood, MagicWood, PuzzleGrain |
| 17 | SpellIcon 0x55D420: SpellIcon, TownSpellIcon, TownCentreSpellIcon, WorshipSpellIcon |
| 18 | SpellSeed 0x727F70, Mist 0x55EBA0 |
| 19 | PrayerIcon 0x670940 |
| 12 or 19 | MobileStatic 0x608B10: `IsRock` (vt +0x1F0) ? 12 : 19 (`neg; sbb; and 0xFFFFFFF9; add 0x13`). `IsRock` is 1 for Rock, Bonfire and Fragment (0x439730), 0 for DeadTree and FelledTree (0x5109D0) and for MobileStatic, MagicTeleport and the vortices (0x401B20) |
| 13, 14 or 19 | MobileObject 0x607430: its info's `MobileObjectType` (this +0x28, info +0x104): 4 → 14, 5 → 13, else 19. The classes: MobileObject, Ball, PBall, Arrow, Creed, FieldCrop, HanoiBlock, OneOffSpellSeed, Poo, PuzzleMobileObject, Reward, Scaffold, Whale |
| 21 | the base `GameThingWithPos` 0x405280, in 60 vtables, among them BigForest, GStreetLantern, GStreetLight, MagicShield, PhysicalShield, MapShield, ScriptHighlight, GBaseOnly (the singing stone's base, MOBILE_STATIC info 6), Fixed, Furniture, CitadelEntrance, HelpSpirit, LeashObj, MagicFireBall, InfluenceRing |
| 23 | TotemStatue 0x5610F0 |

openblack (2026-11-23): each forest has its own entity with `components::Forest` (`ForestData::entity`, made and
destroyed by the forest system), believed in as type 1; a big forest no longer carries that component, so
`mind_detail::BeliefKindOf` gives it the base's kind, as the original; the big forest's other tests that read the
forest's component (`LetsCreatureAct`, the poo's thing, `MovedSincePlaced`'s skip) name the big forest itself, as
before.

The info rows' `MobileObjectType` (file offset 0xEC past each row's debug string; rows 0x104 apart in the file): the
mobile object table gives row n the kind n, but row 16 (N/A) 17 and row 22 (Eyes) 21; so only row 4 (Magic Food) is
type 14 and row 5 (Lump of Poo) type 13. The ball rows (Normal Ball, the ball and football tables) are kind 8, every
reward row -1, and a one-off seed is made with mobile object row 25 (`fn_0072A3A0` 0x72A3B6 passes
`GMobileObjectInfo::InfoList` + 0x1AF4 = row 25), kind 25: all three are 19.

<a id="the-attributes-a-belief-reads"></a>
#### The attributes a belief reads

✅ [V: each `UpdateValue` read with xref and run on the oracle with fake objects, 2026-10-22] A belief's attributes
are refreshed by `CreatureBelief::UpdateAttributes` 0x4D7E80 (from `CreatureBeliefList::AddBeliefAboutObject`
0x4D7CE0, which passes the believer's own player, its vt +0x1C, at 0x4D7D04): each attribute's vt +0x28
`UpdateValue(thing, player)`, then the value is kept below its `ValueRange` (vt +0x20).
Only the attributes whose `IsDynamic` answers true are refreshed there (allegiance, life, on fire, harder than me,
creature type, a town's belief and need, a creature's desire, height, spells and load, a forest's size, a building
being built); the kind, origin, animate, player number, a villager's job and sex, tribe, town size and the kinds of a
building or a mobile object stay as `FillInAllAttributes` took them as the belief was made (bw1-decomp
`CreatureInitialLesson.cpp`), and an abode's belief is never refreshed (0x4D7F80). openblack since 2026-11-15: a belief
keeps its first sight (`creature_object_beliefs::Belief::firstSight`) and `mind_detail::BeliefOf` reads the kept
attributes from it (`creature_tree::KeptFromFirstSight`), the abode's whole (`creature_object_beliefs::KnownOf`); the
refreshed ones are still read as the thing is now, not as last refreshed.

- **Harder than me** (`AttributeIsHarderThanMe::UpdateValue` 0x4D40E0, range 2): 0 unless the thing is a creature
  (`CastCreature`, vt +0xA4: null for every other class), the player is given and has a creature (`GPlayer +0xA4C`);
  then 1 when the player's creature's `GetHeight` (vt +0x42C, `Creature::GetHeight` 0x477F50 = drawn size × 15) is
  below the thing's (`fcomp`, C0), so as tall gives 0 and a height that is not a number gives 1. Oracle: drawn sizes
  1 / 1 → 0, 1.0000001 / 1 → 1, 0.9999999 / 1 → 0, 2 / 0.5 → 1, 0.5 / 2 → 0, NaN / 1 → 1, no player → 0, a player
  without a creature → 0. Strength plays no part. openblack: `creature_tree::HarderThanMeValue` on
  `creature_pose::DrawnSize` × 15 of the thing and of the believer's player's creature
  (`PlayerSystemInterface::GetPrimaryCreature`), in `mind_detail::BeliefOf`; tests
  `CreatureDecisionTree.AnotherCreatureIsHarderOnlyWhenTallerThanThePlayersCreature`,
  `CreatureMindSystemTest.AnotherCreatureIsHarderWhenDrawnTallerThanTheBelieversPlayersCreature`.
- **A creature's height** (`AttributeCreatureHeight::UpdateValue` 0x4D3C70, range 4): the thing as a `Creature`
  (`__RTDynamicCast`), its `CreaturePhysical::GetUserSize` 0x4EF4F0 (the 3D body's +0x90, the drawn size) against
  0.25, 0.75 and 1.25 (0x8AB3D4, 0x8AB274, 0x8CF998): below 0.25 → 0, below 0.75 → 1, below 1.25 → 2, else 3; a size
  that is not a number fails the first test (C0) → 0. Oracle: 0 → 0, 0.2499999 → 0, 0.25 → 1, 0.7499999 → 1,
  0.75 → 2, 1.2499999 → 2, 1.25 → 3, 4 → 3, −1 → 0, NaN → 0. openblack: `creature_tree::CreatureHeightValue` of
  `creature_pose::DrawnSize`; test `CreatureDecisionTree.AnotherCreaturesHeightIsInFourBandsOfTheSizeItIsDrawnAt`.
- **What a creature carries** (`AttributeCreatureWhatHeIsCarrying::UpdateValue` 0x4D3D80, range 45): the thing as a
  `Creature`, its physical (+0x160) +0x28, the object it carries; none → 29 (`OBJECT_TYPE_DUMMY`), else that object's
  info +0x10, its object type (`GObjectInfo`'s type, the type its info.dat row has), not its kind of belief. openblack
  gave the held thing's kind of belief (a villager 6, not 2) until 2026-11-14; now `map_cells::TypeOf` of
  `CreatureHeldObject::object` through `creature_tree::CarryingValue`; test
  `CreatureAnimalFoodTest.AnotherCreatureCarriesTheObjectTypeOfItsThing`.
- **The miracles a creature knows** (`AttributeCreatureSpellKnowledge::UpdateValue` 0x4D3D10, range 43): mind
  (+0x164) +0x1AA10, the count of the magic list of `CreatureActionsKnownAbout` (at mind +0x1A9FC: `KnowsAction`
  0x4E2890 reads list `type` at +8 + type × 8, an `LHLinkedList` of a head and a count; the villager belief passes
  this +0x1A9FC at 0x4D8141), so the number of miracles it knows; a miracle joins the list once
  (`AddActionLearnt` returns the one there) and leaves it when it is forgotten (`SetKnowsAction` false,
  `ToggleKnowsAction`). openblack: `creature_tree::SpellKnowledgeValue` of the miracles set in
  `Knowledge::miraclesKnown`.
- **Alive** (`AttributeLife::UpdateValue` 0x4D39A0, range 2): the thing as an `Object` (`__RTDynamicCast`; not an
  object → 0), its `GetLife` (vt +0x11C; `Object::GetLife` 0x402600 = +0x48 for the animals, abodes and the other
  objects) against 0.2 (0x8AB244, `test ah, 0x41`): 1 only above it; 0.2 itself and a life that is not a number give 0.
  The same function for villagers and buildings, the two beliefs that have it; an animal's belief has no life
  attribute (below). Oracle, on a cow: 0, 0.1, 0.2 → 0; 0.2000001, 0.5, 1 → 1;
  NaN → 0. openblack: `creature_tree::LifeValue` of the villager's life and of `ecs::life::LifeOf` for abodes; tests
  `CreatureDecisionTree.BuildingsAndVillagersShowTheirLifeAndWhetherTheyAreBuilt`,
  `CreatureAnimalFoodTest.WhatACreatureKnowsOfAnAnimal`.
- **The attributes every thing has** (`CreatureBelief::CreateCommonAttributes`; v1.42's bytes read 2026-11-14):
  whose it is (`AttributeAllegiance::UpdateValue` 0x4D38C0, range 3): 0 when the thing's `GetPlayer` (vt +0x1C) is the
  believer's player, else 1, so a thing of no player (NULL) is another's to every believer with a player and 2 is never
  written (openblack gave another player's animal and creature 2 until 2026-11-14); where it comes from (`AttributeOrigin` 0x4D3900, the thing's vt +0x118 `GetOrigin`, range 3): the base
  `GameThingWithPos::GetOrigin` 0x405290 answers 0 (natural), `Abode::GetOrigin` 0x401760 1 (made), `Spell::GetOrigin`
  0x55CEF0 and `SpellSeed::GetOrigin` 0x727F80 2 (magic); alive (`AttributeAnimate` 0x4D3930, vt +0x164, range 2): the
  base `GameThingWithPos::IsAnimate` 0x4019E0 answers 0; its player's number (`AttributePlayerNumber` 0x4D4070, range 8):
  the `GetPlayer`'s +0xB5, 7 for none; harder than me 0 and the first species (`AttributeCreatureType` 0x4D4180 gives
  0, the ape, to every thing that is not a creature). Flocks, fields, spells and spell seeds get only these
  (`CreatureBeliefs::Initialise`: a `CreatureBeliefAboutFlock` with no attribute of its own, a `CreatureBeliefSmall`
  for the others).
- **A flock** (type 22): `Container::GetPlayer` 0x462A50 (+0x2C, the flock's player), the base origin (natural) and not
  alive. openblack: `creature_tree::CommonBelief` on `Flock::player` in `mind_detail::BeliefOf`; tests
  `CreatureDecisionTree.AThingIsTheBelieversOwnOnlyWhenItsPlayerIsTheBelieversPlayer`,
  `CreatureMindSystemTest.AFlockIsBelievedInAsItsPlayersNaturalThing`.
- **The temple** (type 2, `CreatureBeliefAboutCitadel`, the common attributes): `Citadel::GetOrigin` 0x462A80
  answers 2 (magic; `mov eax, 2`), not alive; its player is `Container::GetPlayer` 0x462A50 (Citadel vt +0x1C, the
  +0x2C owner), so it is the believer's own only when its owner is the believer's player, with the owner's number.
  openblack gave it origin 1 (made) until 2026-11-14, and until then took every temple as the believer's own, with
  the believer's number; now `creature_tree::CommonBelief` on its heart's `Temple::owner`; tests
  `CreatureMindSystemTest.TheTempleIsBelievedInAsAMagicThing`, `TheTempleIsBelievedInAsItsOwnersThing`.
- **A temple part** (type 4, `CitadelPart::GetCreatureBeliefType` 0x464AA0 in the CitadelPart, CitadelHeart,
  CreaturePen, WorshipSite and WorshipTotem vtables; `CreatureBeliefs::Initialise` makes its 50 places
  `CreatureBeliefSmall`, the common attributes only): `CitadelPart::GetPlayer` 0x469750 (vt +0x1C of CitadelPart,
  CreaturePen, WorshipSite and WorshipTotem: the citadel at +0x80, its +0x2C player; `CitadelHeart::GetPlayer`
  0x468020 the same with a citadel, else its town's), the base `GameThingWithPos::GetOrigin` 0x405290 (natural) and
  `IsAnimate` 0x4019E0 (not alive) in all five (`xref.py vtable`, slots +0x118 and +0x164). An altar is made with its
  site's citadel (`WorshipTotem::WorshipTotem`, the `CitadelPart` constructor's `site->GetCitadel()`). openblack gave
  a worship site and its altar no belief until 2026-11-14 (the altar not even a kind); now `mind_detail::BeliefOf`
  and `BeliefKindOf` give both the temple part's belief, their player the owner of the temple their site belongs to
  (`mind_detail::TempleOfPart`), none when it is gone; test
  `CreatureMindSystemTest.AWorshipSiteAndItsAltarAreBelievedInAsPartsOfTheirTemplesOwner`. Since 2026-12-09 the
  heart is a temple part too, apart from the temple: openblack's temple entity is the heart, and the citadel is an
  entity of its own (`components::TempleCitadel`, made beside a new citadel's first heart), believed in as the temple
  (type 2, its heart's owner, `mind_detail::TempleOwnerOf`); `TempleOfPart` gives a heart's, a site's and an altar's
  citadel through the citadel's first heart (until then the temple entity was believed in as the citadel itself, and
  its heart had no part belief of its own); tests `CreatureMindSystemTest.ComingAcrossATemplePartLeadsOnToItsTemple`,
  `SettingOffIntoItsTempleItComesToBelieveInTheHeart`.
  A new part's belief leads on to its citadel's (`Creature::AddBeliefAboutAssociatedObject` 0x4D8BB0, case 4:
  `GetCitadel`, vt +0x114 `CitadelPart::GetCitadel` 0x464A80 in all five, then `Citadel::IsObjectPartOfCitadel`
  0x4637E0: in the part list every part with a citadel joins as it is made and leaves as it is deleted,
  `CitadelPart::ToBeDeleted` 0x469540; no unavailable test, unlike the town's case). openblack:
  `CreatureMindSystem::BelongsTo` gives a worship site and its altar their temple since 2026-11-14 (refitted from
  raffclar's); test `CreatureMindSystemTest.ComingAcrossATemplePartLeadsOnToItsTemple`.
- **A villager** (type 6, `CreatureBeliefAboutVillager`, `CreateAttributes` 0x4D9BA0: the common attributes, then sex,
  job, life and on fire, and no tribe; the belief is 0x78 bytes, 11 attributes): `Villager::GetPlayer` 0x7502F0 (its
  town's owner, NULL without a town; a town's owner, Town +0x2C, is never NULL, the neutral player for a neutral town,
  [towns.md](../beings/towns.md#scaffold-plans-and-wonders)), the base `GameThingWithPos::GetOrigin` 0x405290
  (natural) and `Living::IsAnimate` 0x4173C0 (alive), slots +0x1C, +0x118 and +0x164 of the Villager vtable 0x8F7960
  (`xref.py vtable`). Its sex (`AttributeSex::UpdateValue` 0x4D3ED0, range 2): its info's +0x1F8. Its job
  (`AttributeVillagerJob::UpdateValue` 0x4D3E60, range 17): `Living::GetTopState` 0x5F27F0 (+0x8C, the state it is in
  now, not the final one), that state's `GVillagerStateTableInfo` row (0x114 bytes each) +0x14, the town desire the
  state serves; -1 for none is kept to 16 by the range. openblack gave the job as the kind of villager
  (`Villager::number`) and added a tribe until 2026-11-14, and a villager of no town was the believer's own to a
  creature of the neutral player; now `creature_tree::VillagerJobValue` of `state_info::ServedDesire` of the top
  state's row and `creature_tree::CommonBelief` on the town's player; test
  `CreatureAnimalFoodTest.AVillagersJobIsTheTownDesireItsStateServes`.
- **An animal** (type 7, `CreatureBeliefSmall`, the common attributes only: `CreatureBeliefs::Initialise` 0x4D8EA0
  fills the animal list, its ninth at +0xD8, with 0x68-byte beliefs of vtable 0x8CFB74 whose `CreateAttributes`
  0x4D99E0 is a jump to `CreateCommonAttributes`, and `CreatureMental::CreateBelief` 0x4D7B00 takes a thing's belief
  from the list of its type; so no life attribute): 35 of the 36 animal classes keep the base
  `GameThing::GetPlayer` 0x570130 (the neutral player); `SpellWolf::GetPlayer` 0x4208A0 answers its +0x198, the
  wolf miracle's player (NULL for none); all keep the base origin (natural) and `Living::IsAnimate` 0x4173C0 (alive).
  Harder than me 0 and the first species (no creature). openblack: `mind_detail::BeliefOf` reads `Animal::player`
  only for a `SpellWolf`, and gave an animal a life attribute until 2026-11-14; test
  `CreatureAnimalFoodTest.WhatACreatureKnowsOfAnAnimal`.
- **An abode** (type 3, the 11 classes of its row in the table above): `Abode::GetPlayer` 0x405F70 (its town's
  player, the base `GameThing::GetPlayer` 0x570130, the neutral player, without a town), `Abode::GetOrigin` 0x401760
  (made by people), not alive. openblack before 2026-11-14 gave every abode no player (7, another's); now
  `mind_detail::BeliefOf` takes the abode's town by its key; test
  `CreatureMindSystemTest.AnAbodeIsItsTownsPlayersAndTheNeutralPlayersWithoutATown`.
- **A football pitch** (type 15, `Football::GetCreatureBeliefType` 0x531180, `mov eax, 0xF`; the base list type, so a
  `CreatureBeliefSmall`): `Abode::GetPlayer` 0x405F70, `Abode::GetOrigin` 0x401760 (made by people), not alive, and
  none of the abode's own attributes. openblack gave it an abode belief until 2026-11-14; now `mind_detail::BeliefOf`
  gives it the feature kind with the common attributes, as `BeliefKindOf` already filed it; same test.
- **A field and a fish farm** (type 11, by their own slot +0x10C, so a field, which is an abode, is no abode belief):
  `Field::GetPlayer` 0x528940 (its town at +0x118, that town's vt +0x1C; NULL without a town) with
  `Abode::GetOrigin` 0x401760 (made by people); `FishFarm::GetPlayer` 0x52C850 (its `GetTown`, vt +0x48 = +0x8C, that
  town's player; NULL without one) with the base origin (natural); neither alive. openblack: `mind_detail::BeliefOf`
  takes a field or a fish farm before an abode, the field's town by its key, the farm's `FishFarm::town`, and
  `mind_detail::BeliefKindOf` files a field as a field before an abode; test
  `CreatureMindSystemTest.AFieldIsBelievedInAsItsTownsPlayersMadeThingAndAFishFarmAsANaturalOne`.
- **A miracle** (type 10, every one of the 13 spell classes: their slots +0x1C, +0x118, +0x164 and +0x10C are
  `Spell`'s or the base's, read with `xref.py vtable`): `Spell::GetPlayer` 0x55CDF0 (+0xA4, NULL for a spell of no
  player), `Spell::GetOrigin` 0x55CEF0 (magic), not alive. openblack: `mind_detail::BeliefOf` on the spell's player
  (`ReactionPlayerOf`, none when it has none); test `CreatureMindSystemTest.AMiracleIsBelievedInAsItsPlayersMagicThing`.
- **A miracle's seed and mist** (type 18): the seed keeps the base `GameThing::GetPlayer` 0x570130 (the neutral
  player, never NULL, so it is the believer's own only for a believer of the neutral player) with
  `SpellSeed::GetOrigin` 0x727F80 (magic); mist answers no player (`Mist::GetPlayer` 0x55EB70, `xor eax, eax`) with
  the base origin (natural); neither alive. openblack: `mind_detail::BeliefOf`; test
  `CreatureMindSystemTest.AMiraclesSeedIsTheNeutralPlayersMagicThingAndMistIsNobodysNaturalOne`.
- **A forest** (type 1, `CreatureBeliefAboutForest`: the common attributes and its size): `Container::GetPlayer`
  0x462A50 (+0x2C, which the constructor 0x539BD0 hands its `Container` base as NULL, 0x539BD8, and no Forest
  function writes again, `xref.py field Forest 0x2C`), so of no player, but the forest miracle's forest, made by
  fn_005399E0 with its caster's player ([forest.md](../magic/forest.md#pending)); the base origin (natural), not alive. Its size
  (`AttributeForestSize::UpdateValue` 0x4D3DF0, range 3): the counts of its two tree lists (+0x4C and +0x54) added,
  below 10 → 0 (small), below 20 → 1 (medium), else 2 (large). openblack: each forest has an entity of its own
  (`components::Forest`, since 2026-11-23), which a tree leads on to as its whole thing; its belief is of no player,
  natural and not alive, with its size from its grown and growing trees (`mind_detail::BeliefNowOf`,
  `creature_tree::ForestSize` refitted from raffclar's tree; test
  `CreatureDecisionTree.AForestIsSmallUnderTenTreesMiddleSizedUnderTwentyElseBig`, since 2026-12-09). Not kept yet: the
  forest miracle's forest as its caster's player's ([forest.md](../magic/forest.md#pending)).

<a id="the-last-moving-thing-seen"></a>
#### The last moving thing seen

✅ [V: `AddBeliefAboutObject` 0x4D7BD0..0x4D7C3B read, the writers and readers of mind +0x1D3C8..+0x1D3D8 found by
a scan of the code for the offsets] Before it files the belief, `CreatureMental::AddBeliefAboutObject` asks the thing
`IsMoving` (vt +0x174, 0x4D7BDC). When it moves, is not the mind's own creature (mind +0x20D18, 0x4D7BE6) and the
record's weight (+0x1D3D8, a float) is not above 0.5 (`fcomp [0x8AA3B4]` = 0.5, `test ah, 0x41; je`, so an
unordered compare keeps it too), it keeps the thing's MapCoords (+0x14, 12 bytes) at +0x1D3C8, then writes
`GetHeight` (vt +0x42C) over the MapCoords' altitude (+0x1D3D0), the game turn (`g_game` +0x205A40) at +0x1D3D4 and
0.5 at +0x1D3D8. This is the `CreatureLookState` at mind +0x1D3C0 (bw1-decomp `CreatureLook.h`: +0x8 `coords`, +0x14
`GameTurn`, +0x18 the weight).

- `IsMoving` by class (slot +0x174 of every vtable): `Object::IsMoving` 0x402710 (`Pos` x or z, +0x14 / +0x18, not
  the object's `coords` +0x2C / +0x30) in 132 vtables, every Object class; `GameThingWithPos` 0x4052B0 (0) in 51, the
  towns, forests, flocks, citadel, spells, mist, the planned buildings and the like; `Creature` 0x479E40
  (`LH3DCreature::IsMoving` 0x484300), `GCamera` 0x441B00, `FireFly` 0x52A1D0.
- The writers of `Object::coords` (+0x2C, 12 bytes from `Pos` +0x14), found by a scan of the whole code for a store
  through +0x2C beside a read of +0x14 (`mov [r+0x2C]`, `lea x, [r+0x2C]`, `add x, 0x2C`, then the stores):
  - the `Object` constructor 0x636592 (the made position; the default constructor 0x636476 zeroes it for the loader);
  - `Living::ProcessLiving` 0x5EC8B3, every living each turn before its reaction and state
    ([teleport.md](../magic/teleport.md#who-uses-a-stone)), and `Whale::Process` 0x775285 at the start of its turn;
  - `GScript::SetPosition` 0x6F8C45, after `MoveMapObject`, for an Object;
  - `Object::EndPhysics` 0x6375C7 (slot +0x790), when it has no physics object or the thing is in the physics (flag
    +0x24 & 0x40, IN_PHYSICS, cleared there): every class's end of physics reaches it (Fixed 0x52DF50, Pot 0x66DBD0,
    Villager 0x5F0A60, Animal 0x5F0D80, Scaffold 0x6E8780 and PuzzleGrain 0x561A40 call it; Rock, DeadTree, FelledTree,
    Fragment and Tree go through Fixed's), and `Tree::EndPhysics` 0x74BBF5 for the dead tree it makes.
  None of the moves writes it: `Object::MoveMapObject` 0x636A40, `MultiMapFixed::MoveMapObject` 0x52E4F0 and
  `SpellIcon::MoveMapObject` 0x7265D0 leave it, so a thing moved by them (a flag a storage pit moves, a building moved
  into place) goes on moving until one of the writers above.
- The only reader is fn_004D0E70, the second of the three looks on the way to a far point
  ([script-control.md](script-control.md#an-action-forced-by-a-script-creature_do_action), `LookWhileGoingTowardsPoint`):
  with no interesting thing (mind +0x1AA40), while the game turn less +0x1D3D4 (unsigned) is below
  `__ftol(2.0 × (1000 div` the ms per turn `))`, the look is the kept MapCoords (its altitude the height, over the
  ground there); otherwise it writes 0 to +0x1D3D8 and the look is the point. fn_004D0CD0 also tests +0x1D3D8 against
  1.0 (0x4D0D73), which nothing writes. The three writes of +0x1D3D8 are 0x4D7C3B (0.5), 0x4D0F18 (0) and none other.

<a id="the-plans-things-met-by-the-sweep"></a>
#### The plan's things met by the sweep

✅ [V: the writers and readers of mind +0x1AA60..+0x1AA6C found by a scan of the code for the offsets] Mind +0xF58 is
the plan's belief about the thing it acts on and +0xF5C the one about the thing it uses (the agenda's; 0x507C40 sets
+0xF5C). Through the sweep (mind +0x1AA38, cleared by fn_004D0390 0x4D0390, which zeroes +0x1AA60..+0x1AA70):

- `AddBeliefAboutObject` 0x4D7C45..0x4D7C6E: the thing is +0xF58's (belief +0x30) → +0x1AA60 = 1; +0xF5C's →
  +0x1AA68 = 1 (the thing was met).
- fn_004D0A20 0x4D0A55 / 0x4D0A83, the cell handed over (x, z): the belief's cell (its position's high words, belief
  +0x26 and +0x2A) is that cell → +0x1AA64 = 1 / +0x1AA6C = 1 (its cell was looked at).
- `Creature::StopWhatIAmDoing` 0x475C62..0x475C86 writes 0 to all four.
- The only reader is fn_004D2740, which fn_004D07A0 0x4D0807 calls as a new sweep starts (+0x1AA74 back to 0), when
  the plan's action row (`g_CreatureActionInfos`, 0x110 bytes a row, row mind +0xF60) has +0xC0 set, before the
  sweep's flags are cleared. For each of the two beliefs it calls fn_004D2780(belief, cell looked at, thing met): with
  a belief, its cell looked at and the thing not met, fn_004D2710 (true unless mind +0xFB8 is set and the body is not
  `IsMovingOrStanding` 0x4842E0) and the thing `IsObjectInMap` (vt +0x178), it finds the belief about the same thing
  in the mind's list (+0x222C, next +8) and copies the thing's `Pos` (+0x14) into that belief's position (+0x24).

So the plan's believed place of its thing is put right when the creature looked where it believed the thing was and
did not find it there. The believed position +0x24 is what the plan's distance and the look at an object's foot read
(`CalculateDistancePriority`, `GetObjectToActOnUsefulness`, `LookAtObjectArgumentBottom`).
openblack (2026-11-29, raffclar's sweep refresh refitted): the row's flag is `CreatureActionInfo::refreshesTargetsInSight`
(file +0xB0); the sweep keeps `creature_object_beliefs::SweepTargets` in `Sweep::targets` (cleared as a sweep starts
again and by `CreatureMindSystem::Abandon`), `ComeAcross` marks the plan's things met and `SweepEyes` the believed cells
looked at, and `CreatureMindSystem::TellPlanThingsWhereNow` puts the believed place right as a new sweep starts
(`creature_object_beliefs::TellsWhereNow`, the body's moving-or-standing read as its playing no action; tests
`CreatureObjectBeliefs.ANewSweepTells*`, `...ASweepStartsAgainWithNoMarksForTheThingsOfThePlan`).


📼 1.20 only `fn_004D1BB0` gives the thing's MapCoords x, z (+0x14 / +0x18) and `GetHeight` (vt+0x42C, 0x4D1BD6); its consumer
`fn_004D1870` (mind +0x1AA40 when set, else Creature +0x1214) ← `fn_004D03B0` 0x4D05F1 (from `ProcessState` 0x473593)
makes y = `LH3DIsland::GetAltitude`(MapCoords) 0x4D0602 + the height, x and z the fixed point / 6553.6 ([0x8AA3A4]),
for `fn_00482C90`. vt+0x42C: Villager, Abode, Tree, Animal, CitadelPart, CitadelHeart, Feature, Fixed and MobileStatic
take `Object::GetHeight` 0x638120 (mesh +0x28 × scale +0x50 × 2, 0 without a mesh), the Creature 0x477F50 (3D +0x90 ×
15), the Citadel `GameThingWithPos::GetHeight` 0x405500 (0); the slots read from the vtables.

#### The head's turn to its target

📼 1.20 only `LH3DCreature::UpdateLook` 0x482D90 normalises the direction from the eyes to the target and gives a sideways turn
only when both its x and its z are more than 1e-4 off 0 (`fabs` + `fcomp` against the double 1e-4 at 0x8C79D8,
0x482F54 and 0x482F67, each skipping the yaw on "not greater"). So a target straight north, south, east or west of the
eyes gives no sideways turn, only up and down.

### What frightens a creature, and the fire it believes

What a creature does about a fire (the ReactToFire row, the town-fire initiative) is on
[Fire: the creature and a fire](../world/fire.md#the-creature-and-a-fire); this section is the belief and the fear.

#### What can frighten

**`CanBeFrighteningToCreature`** is vt+0x238 (read through every class vtable). It answers 1 for `Creature` 0x4740B0,
`Spell` 0x55CED0 (and every Spell subclass), `Bat` 0x41EF20, `SpellBat` 0x41F000, `Vulture` 0x41F0D0, and `Lion`
0x41FC70, which Tiger, Leopard, Wolf and SpellWolf share (the same vtable entry). Every other class answers 0,
PieceLion/PuzzleLion and PieceWolf/PuzzleWolf (0x4200E0, 0x421D90), SpellIcon and Fixed included. The animals' part is
`AnimalSystem::IsFrighteningToCreature` ([API for other systems](../beings/animal-life.md#api-for-other-systems)).

#### The desires' object tests

- It is the Fear desire's object test. The per-desire table at 0xC87850 has one 0x28-byte entry per desire, filled at
  0x4DB5F0. Entry 5 (`CREATURE_DESIRE_FEAR`) +0x14 is 0x4DD0E0, a `jmp [eax+0x238]` thunk. This table is not
  `g_CreatureDesireDependency`, which is at 0xC85CD0, 40 rows of 0xB0 bytes, a 0x10 header and 40 floats each: how much
  one desire goes with or against each other, read by `SuppressDesiresAfterDecidingOnActivity`.
- `CreatureMental::IsObjectSuitableForDesire` 0x4E3730 calls entry[d]+0x14 on the object (0x4E37C5), after
  `IsSuitableForCreatureAction` vt+0x21C. The other entries: Impress → vt+0x244, Compassion → 0x4C33D0 (vt+0x23C
  `CanBeHelpedByCreature`; the Villager override is vt+0x628), Anger → vt+0x234 `CanBeAttackedByCreature`, Play →
  vt+0x240.
- Before those, for hunger (desire 4) only (0x4E3774..0x4E37B1): when the thing has a town (`GetTown` vt+0x48) the
  creature files a belief about the town (`AddBeliefAboutObject` 0x4D7BD0) and refuses the thing when
  `GetActivityObjectUsefulness(townBelief, 1)` (compassion) is above 0.1 (0x8D0574, `fcomp`, `test ah, 0x41`: strictly
  above). openblack, 2026-11-24, as raffclar's tree does it: `CreatureMindSystem::SuitableForDesire` (a town itself, a
  town's desire flag's town, else `ecs::town_queries::GetTown`; `ComeAcross`,
  `ActivityUsefulness(…, Compassion, town)`, `creature_planner::HungerSparesTownThing`). The searches that walk the
  creature's beliefs (a gift's globe target, the thing to use, the copy's thing) may file the town's belief while they
  walk them. That is safe, not deferred: the original files it at once and reads the new belief's usefulness, so the
  belief must exist then. The store's places never move (each kind's are made once, when the kind is first believed in,
  never while a walk is on that kind), a replace assigns into its place and frees nothing, the walk
  (`creature_object_beliefs::Store::ForEach`) reads each place by index as it reaches it, and every walk copies the
  thing out of the belief before the test. A belief that replaces the oldest in a place the walk has passed is not
  visited, one ahead of it is; how the original's list walk meets a replaced belief is not read.
- 📼 1.20 only Its gates, in order: it refuses when `fn_004D8E10(belief)` holds (belief +0x34 set and the turn − +0x38 within
  60 s of turns for an object with +0x24 & 2, else 10 s; past that it clears +0x34); when `fn_0047CD20(belief+0x24)`
  holds (the kept radius +0x11B4 above 0, with a leash status the leash working, and the object farther than the radius
  from the kept point +0x11A8); for an object with +0xA & 2; for Hunger (4) with an object whose belief's
  `fn_004E9900(…, 1)` is above 0.1; when vt+0x21C is false; then the desire's member function from the table 0xC87864 +
  0x28·d (written once by 0x4DB5F0): 0 Impress vt+0x244, 1 Compassion +0x23C, 2 Anger +0x234, 3 Play +0x240, 5 Fear
  +0x238, 6 Curiosity +0x248, 7 Poo +0x24C, 8 Tiredness and 23 Rest +0x254, 13 BringStuffHome +0x258, 16 BeFriends,
  31, 32 and 37 +0x250, 34 GetHigh +0x2A4; no other desire has one.
- ✅ BringStuffHome's (+0x258 on an object, `Object::CanBeBroughtBackToCitadel` 0x4E3BB0; bw1-decomp
  CreatureMentalObjectTests.cpp:259): the creature's own pick-up test, the info's CanCreatureBringMeBackToTheCitadel
  flag, and the object more than 45 m (the float at 0x8CF168, map distance) from the heart its mind believes in.
  openblack: `creature_activity::ThingSuits` with the facts `CreatureMindSuitability.cpp` gathers (the heart of the
  creature's player's citadel; none refuses); test `CreatureActivity.ItBringsHomeWhatItCanPickUpAndBefriendsOnlyCreatures`.
- Its eight callers (0x4C53FE, 0x4C5466 `FindSomethingToDoOnObjectUsingObject`; 0x4DAD43..0x4DAFAD
  `FindBestObjectToActOn` of Town, Flock, Forest and Citadel; 0x4F0FCA, 0x4F10EC on the mind's lists +0x2218) all take
  a belief [V], so a spell must have one to be offered.

#### Fear in the data

In `Scripts\info.dat` (the desire → action rows after the 328 actions), Fear (5) lists `RunAwayFromObject` (16),
`BeFrightenedOnTheSpot` (174) and `RunHome` (170), and no other desire lists 16. So, for this data, "the object of
RunAwayFromObject must frighten" is the original's per-desire rule exactly.

The run of RunAwayFromObject (row 16, its completion flag +0xC8 off) sees to Fear only by `ForceCompletion`: its
sub-state (`Creature::SubStatePerformRunAway`, bw1-decomp `CreatureSubActions.cpp:827`) waits for the body to stop,
then sets it when `GUtils::GetDistanceInMetres` from the creature to the belief's place is above the species'
`RunAwayDistance`. The run's start (`Creature::SubStateInitiateRunAway`, v1.42 0x501970..0x5019D0: the sub-action's
belief +0x34, its position +0x24) runs from that same believed place. openblack: the run step's `Effect::RanAway`,
measured since 2026-11-19 to the place its belief about the thing holds, where it saw the thing last, and run from
there (`creature_object_beliefs::Belief::place`, `BelievedPlaceOf` and `RanFarEnoughFrom` in
`CreatureMindSystem.cpp`, `creature_mind::RanFarEnough`), setting `Desires::achieved`; a thing it holds no belief
about is measured where it is now. The place is put in as the belief is made and at every sighting but an abode's
seen again, as `CreatureBelief::FillInAllAttributes` and `UpdateAttributes` 0x4D7E80 write +0x24 and the abode's
override does not call the common update (`SightingTakesInPlace`); the sweep's correction of the plan's places
([below](#the-plans-things-met-by-the-sweep)) is off for this plan, as row 16's flag (memory +0xC0, file +0xB0) is 0.

#### The Fear desire's numbers

Row 5 of `CreatureInitialDesireInfo` (`CREATURE_DESIRE_FEAR`, openblack's `Desire::Fear`; the name in the row is "Fear"), the same in
`Scripts\info.dat` (row at file offset 0x65414) and in `CreatureIsle\Scripts\info.dat` (0x6CFE0):

- sources 17, 18, 19 (`FEAR_FROM_DARKNESS`, `FEAR_FROM_BEING_DAMAGED`, `FEAR_FROM_SEEING_SCAREY_MAGIC`), then 61
  (none) five times; learnable 1;
- cap +0x4C (openblack's `field0x3c`) = 0x3F6B851F = 0.92;
- decay range +0x50 / +0x54 (`field0x40` / `field0x44`) = 0x3F7FBE77 = 0.999 / 0x3F800000 = 1.0; the range is
  1.0 − 0.999 = 0x3A831200 (0.00099998713);
- weight +0x78 (`field0x68`) = 1.0.

So a creature's Fear decay is drawn once, when the creature is made, as `0.999 + GameFloatRand(0.00099998713)` on the
synchronised stream (the 6th of the 40 draws of `Initialise`, see
[The desires at creation](../engine/random.md#the-desires-at-creation)): from 0.999 up to 1.0, the largest draws
rounding to 1.0 exactly (no fading at all). A mind file keeps it; feedback moves it in steps of 0.001 × feedback within
[0.999, 1.0]. Each turn without a positive increment, Fear is multiplied by it and held in [0, 0.92].

#### The OnFire belief

`ATTRIBUTE_TYPE_ABODE_ON_FIRE` = 22. `AttributeOnFire` is built only in
`CreatureBeliefAboutVillager::CreateAttributes` (0x4D9C3E) and `CreatureBeliefAboutAbode::CreateAttributes`
(0x4D9D05). Its `UpdateValue` 0x4D4020 asks `IsOnFire` vt+0x298 (Object → 0x637CC0: a FireEffect at +0x44 with T ≥ Tc,
[The heat model](../world/fire.md#the-heat-model)), and **0 is on fire, 1 is not**: its `ValueNames` at 0xBDE9D4 are
"IsOnFire", "IsNotOnFire", and its `ValueRange` is 2.

In the decision-tree attribute array (`CreateAttributeArray` 0x4D52B0), slot 22 "OnFire?" is built with the
`AttributeCreatureDominantDesire` vtable 0x8CFB3C. It looks like the original's own slip, and matters only if
openblack's tree learning ever builds attributes from that array.

### The creature action table

`g_CreatureActionInfos` (`CreatureActionInfo`, 328 rows) sits at 0xC6C490, rows of 0x110 bytes; each row's info.dat
data starts 0x10 into it (0xC6C4A0, after the `GBaseInfo` part), so a memory offset is the file offset + 0x10. Read
from the exe's readers [V]:

| file | memory | bw1-decomp | read by | what it is |
|---|---|---|---|---|
| 0x98 | 0xA8 | `PlanIndex` | `UpdateDesiresAfterPerformingAction` 0x4DC521 (`IsActivated`, the desire's value), `UpdateActionPriority` 0x4C3A03, `GetActionPriorityModificationFromWhenLastDone` 0x4F0CEB, fn_00474E45, fn_004F8850 | the action's desire, as the planner and the learning use it (openblack `desire`) |
| 0xB4 | 0xC4 | `Desire` | `GScript::DesireIs` 0x6FA31D, `AttributeCreatureDominantDesire::UpdateValue` 0x4D3C21, both on the current action's row | the desire the action counts as for scripts and for the dominant-desire attribute |
| 0xEC | 0xFC | `HowNiceChange` | fn_00475450 0x475643 (from `ProcessSubAction`, as an action completes), into `UpdateHowNiceIsCreature` 0x4C4D50 on the creature of the mind's act-on belief (+0xF58, a dynamic cast to `Creature`) | how much nicer the creature finds the creature the action acted on (openblack `creatureNicenessChange`); with no thing, sub-action 0x6C made the act-on belief the creature's own, so it changes how nice it finds itself |
| 0xD0 | 0xE0 | `LearnWindow` | `CalculateLearningPriority` 0x4E0669 | the learning window (openblack `learningWindowSeconds`) |
| 0xE0 | 0xF0 | (unnamed, `field_0xf0`) | the feedback handler 0x4E07B1 only | a stroke while it holds something teaches it to eat (openblack `eatWhenStroked`); set on 153 rows |
| 0xF0 | 0x100 | `Learnable` | `CalculateLearningPriority` 0x4E0611 | the action can be learnt from (openblack `learnable`) |

Readers through a row pointer, rather than the table's address, are not ruled out [?]. Two of bw1-decomp's names do
not fit the exe: memory 0xA8, which it calls `PlanIndex`, is read as a `CREATURE_DESIRES` by `IsActivated` and indexes
the desire values in `UpdateDesiresAfterPerformingAction`, so it is the action's desire; and memory 0xF0, which it
leaves unnamed (`field_0xf0`), has the feedback handler's eating check as its one reader, so it is the stroke's eating
flag.

### The player's feedback

The handler of a stroke or slap, the unnamed 0x4E06A0 (from the packets at 0x63D36B / 0x63D6B2 and the hand demo at
0x6540AF / 0x65419F) [V], in order:

- `FinishActionUnsuccessfully("player feedback", 1, 1)` first, for every feedback: the action, the walk, the agenda
  and the current plan end (its desire +0xF50 = 0x28); no learning context is touched. Then, only with Creature
  +0x1064 set (`LearningEnabled`: 1 from `Creature::Initialise` 0x4743F4; only fn_004F6610, the maker of
  `CREATURE_CREATE_RELATIVE_TO_CREATURE`, writes 0, and nothing else writes it, by `xref.py field Creature 0x1064` and
  `gx.py grep 0x1064`):
- |f| <= 0.01 (the double [0x8C7A10] = 0.01f widened; confirmed: xref constants): a forced plan {IdleAroundWithPlayer 9, LookAtCamera 82, itself}, every score 1.0
  (`ForceActivityAndForceAction`), and `ForceToolTips(0xEA2, 1.0)` (text 3746, HELP_TEXT_TOOLTIP_48 "Bring creature").
  LookAtCamera's one sub-action 0x42 turns the body to the camera when it is more than a right angle off and holds up
  to 5 s.
- The newest context (Nth(0) of mind +0x2AD8) decides two things: a stroke while the creature holds something, in an
  action whose row allows it, and from the first stage of growing up, makes Hunger fully dominant and forces the eating
  of what it holds; a stroke on RunAwayFromPlayer makes that desire least dominant, empties source 0x2B and raises its
  threshold by 0.2, and the current priority goes to 0.
- The eating's lesson [V] (0x4E07D8..0x4E085A): the belief about what it holds (`GetBeliefAboutObject`), a plan
  {Hunger, action 11, no goal, that belief as what it acts on and uses, 1.0}, its context (source 61, none), and
  `LearnParticularLessonFromFeedback(context, 1.0, lesson 2, 1, ...)` 0x4E11C0. That is the feedback's act-on lesson
  (the jump table's case 2, 0x4E1353): skipped when the plan is not valid (no belief), when what it acts on is the goal
  or the creature itself; 1.0 to Hunger's tree type 1, then, for every other desire in order whose dependency on
  Hunger (`g_CreatureDesireDependency` +0x10 + 4 (44 x 4 + other)) is neither 0 nor NaN (`test ah, 0x40`),
  dependency x 1.0, with no clamp. In both `Scripts\info.dat` and `CreatureIsle\Scripts\info.dat` Hunger's row
  (file offset 0x632A4 + 4 x 0xA0) is all 0, so only Hunger learns it there.
- f is pushed out to at least ±info +0x2A4; a slap clears mind +0x1C38 (mimicking) and the state at +0x21D0.
- The best context (`GetBestContextToLearnFrom` 0x4E0410): from the newest to the oldest, a strictly higher
  `CalculateLearningPriority` 0x4E0600, which is 0 for an action whose row's flag is off, 1.0 for a context not
  finished (+0x48), 0 for a finished one the player did not see finish (+0x3C), else 1 − age / T (T the row's window;
  the age is whole seconds: the turns since +0x4C cut by two unsigned divisions, 0x4E064A and 0x4E065E, so every turn
  of one second gives the same share; openblack `creature_learning::WholeSecondsSince`).
  Priority 0: nothing more. A stroke then counts for the mimicry and holds back Sadness for 90 s. From the second stage
  the lessons (0x4E0FC0); before it, sources 9 and 0x12 for a slap, 0xC, 0x26 and 2 for a stroke, each by
  |f| × 0.5 of the f already pushed out (0x4E0AB9 reads the slot 0x4E0984 wrote: at least a quarter), then the help
  request `SendCandidateHelpScript` fn_004C9FE0 (MISCELLANEOUS_STACKED, 5 SLAP_BUT_NOT_LEARNING or 4
  STROKE_BUT_NOT_LEARNING) and `GameRand(2)`: on 0 the mind keeps a next action (+0x21D0): for a slap Fear forced with
  `GameRand(3)` (1/3 RunAwayFromPlayer, 2/3 BeFrightenedOnTheSpot), for a stroke ManifestState CommunicateState.
- A slap (0x4E0BA4, every path) gives up the newest context's plan when `IsValid` 0x4F12E0 (desire < 40; its goal
  belief when the desire looks for one; the act-on belief; the action; the instrument when the action's row +0x44 asks
  for one): +0x1C28 = 0, FinishActionUnsuccessfully, `MakeDesireLeastDominant`(its desire, 1.3, the species' floor),
  every desire let go of, the current priority 0.
- Then creature +0x10E8 = 0 and the stroke repeat (0x4E0C5C): a stroke, the best context done to a thing other than
  itself, not mimicking: plan(its desire, its action, row 276 done as 11, scores 1.0), the thing of that kind most
  useful to act on (fn_004F10A0, strictly above 0, the same one allowed; itself with 0.1 for an action done to
  nothing), `CanCreatureCurrentlyPerformAction`, the associated object (its town, citadel or forest; the nearest town
  for a goal-searching desire), the instrument, `IsValid`, forced (+0x1C14 = 1).
- The lessons (fn_004E0FC0, from the second stage, only when the desire's initial info +0x38 is set) are
  `LearnParticularLessonFromFeedback` 0x4E11C0 called with the lesson types 0, 1, 2 and 3 in that order (the loop at
  0x4E0FF1..0x4E101A), each returning early when `CreaturePlan::IsValid` fails. The context's plan sits at +8: its
  desire at +0x10, the belief of what it is for (`ActivityObject`) at +0x14, of what it acts on at +0x18 (bw1-decomp
  `CreaturePlan.h`). Jump table 0x4E14B0 = {0x4E1288, 0x4E129F, 0x4E1353, 0x4E14A0} [V]:
  - 0, the desire (`UpdateDesireFromLesson` 0x4E15A0);
  - 1, **what the plan is for**: none without that belief (0x4E12A2); no test of the creature itself and no limit; a
    learning context of kind 1 (`fn_004E1CF0`) for the desire with f, then, for every other desire whose dependency
    (`g_CreatureDesireDependency` +0x10, a row of 44 floats per desire) is not 0 (nor NaN: `test ah, 0x40`), in
    ascending order, the dependency × f (`fn_004E14C0` adds the example and grows the tree);
  - 2, **what it acts on**: skipped when that belief is the one the plan is for (`cmp [ctx+0x14], ebx`, 0x4E1356: the
    same belief; a creature keeps one belief per thing, `CreatureBeliefList::AddBeliefAboutObject` 0x4D7CE0 returning
    the one `GetBeliefAboutObject` finds) and when it is the creature's own (0x4E135F..0x4E1368); for Poo (desire 7,
    0x4E1371) f is held to [-0.5, 0.5] first (below -0.5 it is -0.5, above 0.5 it is 0.5, 0x4E1376..0x4E13A2); then
    kind 2, spread as for 1 with the held f;
  - 3, the action's opinion (`fn_004E15E0`).
  There is no lesson on the instrument (+0x14 of the plan). Kind 1 goes to a desire's tree of type 0 at mind +0x2478
  (`DECISION_TREE_TYPE_ACTIVITY_OBJECT`), kind 2 to its tree of type 1 at +0x2518 (`ACTION_OBJECT`): `fn_004E1530`'s
  jump table 0x4E1560 = {none, +0, +0xA0, none}; the collection's constructor 0x4D7220 makes type 0 then type 1 per
  desire and `DecisionTreeCollection::Save` 0x4E9150 writes them in that order. The planner reads type 0 in
  `GetActivityObjectUsefulness` 0x4E9900 (0x4E9A3B) and type 1 in `GetObjectToActOnUsefulness` 0x4E9A70 (0x4E9B67).
  Each lesson that teaches also gives its line (`RespondToPlayerFeedback` 0x4E1670): lesson 1 names the thing it is
  for, lesson 2 the thing it acts on, with the same format (0xBDF9EC), at the unheld f. The oracle on 0x4E11C0 (the
  plan valid, the learning stubbed and its arguments captured) [V]: lesson 1, Poo, f 0.9, dependencies Play 0.5 and
  BuildHome -0.25 → Poo 0.9, Play 0x3EE66666 (0.45), BuildHome 0xBE666666 (-0.225); lesson 2, Poo, f 0.9 → 0.5, 0.25,
  -0.125; f -0.9 → -0.5; f 0.3, 0.5, -0.5 unchanged; 0x3F000001 → 0.5; Hunger 0.9 with Poo dependent 0.5 → 0.9 and
  0.45 (Poo's not held); act-on belief = goal belief, or its thing = the creature: nothing.
- The contexts: only the success path fn_00475450 finishes one (+0x48 = 1, +0x4C = the turn, +0x3C = 1 when
  `GetInterfaceStatusLookingAtCreature` 0x4775D0 finds a camera of the creature's player within 400 m and inside
  dot > cos(2/3 x 70 degrees)); a step's end in `ProcessSubAction` 0x4FF128 and the help callback 0x4CAA80 also set
  +0x3C. `PreviousContextStack::Push` 0x4F23D0 overwrites the newest in place while it is not finished.
- **Five contexts** ✅ [V]: the stack (`PreviousContextStack`, learning +0x2AD8 of the mind; bw1-decomp
  `CreatureContext contexts[0x5]`) is a ring of five, its next slot at +0x20 and its count at +0x24, both wrapped or
  capped at 5 in `Push`. With five held, `Push` first calls the stack's forget callback (+0x10, set by the
  `CreatureLearning` constructor 0x4E0290 to sub_4E1100) on the oldest, then writes the new one over it. openblack
  keeps five too (`creature_learning::k_MaxContexts`).
- **The forgotten context's lesson** ✅ [V] (raffclar's #560, refitted): sub_4E1100 takes the oldest context (through
  0x4E1E50 on learning +0x2AD8) and goes on when it was seen (+0x3C) or forced (+0x44), its lesson mark (+0x40) is 0,
  and its desire's initial-desire row has the flag at +0x3C of the exe's array (stride 0x1C0; info.dat's field 0x2C of
  the 0x1B0 row). sub_4E1150 then teaches only a forced one: the approval is the species' creature info +0x2A0
  (info.dat's `GCreatureInfo` 0x290, `orderApproval`, 0.3 in the shipped data), through
  `LearnParticularLessonFromFeedback` 0x4E11C0 twice, origin 2 (indirect, the player watching): type 1 (activity
  object, the context's +0x14) when there is one, and type 2 (action object, +0x18). Each lesson needs
  `CreaturePlan::IsValid`; both spread over the desires by `g_CreatureDesireDependency`; type 2 skips the creature
  itself, and for poo (desire 7) is held within ±0.5 (see the next item).
- **The lessons about a plan's things** ✅ [V] (2026-10-19): the context is `CreatureContext`, whose plan sits at +0x8
  (bw1-decomp `CreatureContext.h`, `CreaturePlan.h`), so its +0x10 is the plan's desire, **+0x14 the plan's
  `ActivityObject`** (what the plan is for), **+0x18 its `ObjectToActOn`** and +0x1C its `ObjectToUse`. The context's
  constructor 0x4E1B80 copies the plan field by field (0x4E1BAD..0x4E1BF0) and then replaces each of the three
  beliefs by its own copy (vt +0x34, `Copy`, 0x4E1BFF / 0x4E1C0E / 0x4E1C1D). `IsValid` 0x4F12E0 reads the same
  places (+0xC the goal when the desire looks for one, +0x10 the act-on, +0x14 the instrument when the action asks
  for one). `LearnParticularLessonFromFeedback` 0x4E11C0, the one function both the feedback (fn_004E0FC0, the lesson
  types 0 to 3 in turn, 0x4E0FF1..0x4E101A) and the forgotten order (sub_4E1150, types 1 and 2) teach through:
  type 1 (0x4E129F) takes +0x14 and makes a kind 1 context of it (0x4E12C8), so the goal tree; type 2 (0x4E1353)
  takes +0x18 and makes a kind 2 context (0x4E13C5), so the act-on tree, skipped when +0x14 is the same pointer
  (0x4E1356) or the belief's thing (+0x30) is the creature (0x4E1362), and for desire 7 held within ±0.5
  (0x4E1371..0x4E13A2). No type reads +0x1C: nothing is learnt about the thing used. The first skip never happens:
  the two pointers are the context's own copies, and every belief's `Copy` (0x4D9D60 .. 0x4DA9D0) allocates a new one
  (the base's 0x4D8B40 returns 0), so a plan done to its own goal teaches both trees.
- **What "forced" is**: +0x44 is the int `CopyPlanToPreviousContext` 0x4F1600 gives the context's constructor (stored
  at 0x4E1C42). `ForceActivityAndForceAction` 0x4C44B0 passes its own, and its read callers pass 1 (the leash and the
  stroke repeat in 0x4E06A0, fainting, the teleport, the catch, `ReduceLife`, the fight, the three mimicry copies,
  0x508C10, 0x509480, 0x50A1F0, 0x50A380); `ForceActOnObject` passes 1 and `ForceActivityAndDecideAction` 0. The
  register callers pass 1 too (`SwapMinds` edi = 1 at 0x47C178, `TrappedInEnclosedSpace` ebx = 1 at 0x47DA3D, the
  give handler 0x47A1D0 edi = 1 at 0x47A2BD, `ApplyEffect` ebx = 1 at 0x478EAB, `ReduceLife` ebx = 1 at 0x47DDB2);
  0x5073E0 (a fight's start, no direct caller) passes 0 (0x507444). Through the seven-argument form 0x4C4450 (its
  sixth argument is this flag, the seventh `FinishActionUnsuccessfully`'s): every reaction setup passes 0 (another
  creature 0x4F2D65, the fire 0x4F305F, a nice miracle 0x4F31C4, a nasty one 0x4F32C2, a flying thing 0x4F35FE, the
  hand 0x4F375B, the totem 0x4F3844, a crushed thing 0x4F396C, the teleport 0x4F3ADF, the faint 0x4F3BAE), as do
  the praised creature's eating of what it carries (`RespondToPlayerFeedback` 0x4E0801, ebx = 0) and the
  `CreatureBeliefAboutVillager` attributes 0x4D816C; the script's `ScriptDoAction` 0x4F7052, the emergencies
  (0x47D0E4, 0x47D29D), `BeFrightened` 0x509040, `BeHappy` / `BeSad`, the getting high 0x509557 and the gift's use
  0x50A731 pass 1 (the arguments read with capstone at each call). So nearly every plan forced on the creature counts,
  not only the player's orders; a reaction's does not.
- **openblack:** `creature_learning::Remember` returns the context forgotten to make room;
  `CreatureMindSystem::RememberAction` teaches `ForgottenOrderApproval` (the context's `ordered`, the rules'
  `approvesOrders`) through `creature_learning::ThingLessons` (below), by `creature_learning::Spread`, after
  `PlanIsValid`. `ordered` is set for every plan through `ForceActivity` (`ForcedActivity::byPlayer`), the path of
  all our forced plans, but for a reaction's: another creature's, a flying thing's and the hand's (`TakeUpReaction`,
  since 2026-10-30, test `CreatureMindSystemTest.AReactionsPlanIsNotRememberedAsItsPlayersOrder`) and a fire's
  (`ReactToFire`); the planner's own plans and the agenda's actions leave it off. Two vanilla bugs are kept: the
  lesson mark is set on a copy, so a slapped forced action still approves when forgotten; and a seen action passes the
  first test but teaches nothing.
  The praised creature's eating of what it carries is forced as `EatAlive` for hunger with `byPlayer` off, as the
  original's (`LearnFromFeedback`, test `CreatureMindSystemTest.StrokedWhileHoldingItEatsWhatItHoldsAsAPlanNoReactionsPlayerForced`).
- **Pending**: the int the planner's own plan (0x4CEC00) and the agenda's action (0x5062C0 passes 1) give.
- The action rows' instrument flag (+0x44 of the code-built table 0x9D1678, stride 0x50): set for 37 rows (14 15 24
  28 30 31 32 33 35 36 68 69 73 83 135 171 232 233 234 235 241 245 247 249 252 262 280 281 283 285 291 303 306 307 308
  326 327).

#### The attention its god pays it

The mind scroll's "how much attention" line is a share of the creature's life, not a fade over time alone (v1.42
exe; bw1-decomp has the `CreatureAttitudeToPlayer` names only).

- **The counter** ✅ [V]: `fn_00477A00`, called once a turn from `Creature::ProcessState` (0x47338C, inside the
  [0xD00DE8] block, always 1: written only by the GGlobal constructor 0x590F00). When
  `GetInterfaceStatusLookingAtCreature` 0x4775D0 finds a camera: +0x18C48 += 1 (the looked-at streak), **+0x18C50 +=
  1 (the turns looked at)**, +0x18C4C = 0; else +0x18C4C += 1 and +0x18C48 = 0. Always +0x18C54 += 1. The same
  counters are listed under "Seconds alone" in [Script control](script-control.md). The turns lived are the body's
  physical +0x70, `++` at 0x472FC2 on the same path; both are skipped while the creature is in a locked select (Flags
  +0x24 & 0x10, the jump at 0x472F7B), with no early exit between them (0x472FC5..0x4732FA).
- **The looking test** ✅ [V], 0x4775D0: only for a creature with a player (vt +0x1C). It walks that player's
  interface statuses (`GPlayer::GetNextInterfaceStatus` 0x64AAC0, 18 slots at +0x14), the camera origin +0xB0 and
  focus +0xBC of each (the camera the interface sends at the turn's start), and the creature's 3D body's place
  (physical +0x58 → +0x78). At 24-bit precision:
  1. A = focus − origin, P = point − origin;
  2. A ≠ 0: L = sqrt((Az² + Ay²) + Ax²), r = 1/L, A ×= r (0x47767A..0x4776A4);
  3. P = 0: D = 0, straight to the dot; else D = sqrt((Pz² + Py²) + Px²) stored to a float (0x4776ED), q = 1/D,
     P ×= q;
  4. D < 400.0f (0x47770D, [0x8C7728]), else not looked at;
  5. dot = (Pz·Az + Py·Ay) + Px·Ax (0x47771E..0x47772A);
  6. c = fcos(round24(1.2217305f [0xBF34D4] × 0.6666667f [0x8AB4C8])), kept unrounded: 0.68624164065…, while
     float(c) = 0.6862416267 lies below it;
  7. looked at iff dot > c (`fcompp`, C0, 0x47773E..0x47774B). With several statuses the nearest D is kept; P = 0 or
     A = 0 gives dot 0, not looked at.
- **The scroll** ✅ [V]: `CreatureRoom::MakePersonalityScrollText` 0x788D20 (its text ids are 4 below the bw1-decomp
  header's) adds ATTITUDE_TO_PLAYER (0x4A9) only when (double)(u32 +0x18C50) / (i32 physical +0x70) > 0
  (0x788EA5..0x788F00), then HOW_MUCH_ATTENTION_PLAYER_HAS_GIVEN_ME (0x4AA) always. Its word comes from
  `TempleRoom::AddText` 0x79A910, case 0x4AA (0x79B560..0x79B616): share = physical +0x70 == 0 ? 0 : (u32 +0x18C50)
  / (i32 +0x70), rounded to 24 bits; × 5.0f ([0x8AB6E4]), rounded again; `__ftol` (cut toward zero); `cmp eax, 4;
  jbe`, unsigned, so anything above 4 or below 0 is 4; text 0x471 + level, HELP_TEXT_HOW_MUCH_01..05. The creature's
  export text `fn_0047B440` (0x47B8CD..0x47B91B) maps it the same way.
- **Saved with the mind** ✅ [V]: `SaveMind` 0x4E79D0 writes +0x18C50 just before the attitude +0x18C58
  (0x4E7D72..0x4E7D89); the reader fn_004E84A0 reads it back (0x4E88D6).
- **Its readers** (a scan of the whole .text for the displacement): `DisplayStatistics` (a debug dump), the export
  text, `SaveMind` and its reader, and the scroll. No decision reads it.
- **The turns not looked at, desire source 36** ✅ [V]: `AttentionFromLoneliness` 0x4DEA10 (the source table's
  getter for type 36) = the turns +0x18C4C cut to whole seconds by two unsigned divisions (1000 `div` the ms a turn
  [0xD01A38], then the counter `div` that), `fild` and × 0.016666668f ([0x8C5818], 0x3C888889, no writer), 0 below 0,
  1 above 1 (`test ah, 1` / `test ah, 0x41`). Its setter 0x4DEA80 (reached by `SetSource`, see
  [the leash's desires](leash.md)) writes +0x18C4C = `ftol`(1000 / ms × value × 60.0f). The other readers of
  +0x18C4C (the same scan): `IsPlayerIgnoringMe` 0x4DF0C0, `HowNeglectfulIsPlayer` 0x4C3F60 (no direct caller),
  sub_4F0030 and `DisplayStatistics`. Nothing saves it: `SaveMind` writes only +0x18C50 of the four.
- **The turns since it was sent to act, desire source 37** ✅ [V]: `AttentionFromLackOfInteraction` 0x4DEAD0 = the
  same whole seconds of +0x18C54 × 0.008333334f ([0x8D006C], 0x3C088889, no writer), within 0..1; its setter
  0x4DEB40. +0x18C54 counts every turn of `fn_00477A00` and is zeroed in three places (the scan of the whole .text):
  `ForceActOnObject` (0x4C629B, after its tests, the big-forest hand-over to `ForceActOnMapCoord` and the fish-farm
  meal, as it acknowledges the order), `ForceActOnMapCoord` (0x4C6B11), and the feedback's lessons 0x4E0FC0
  (0x4E106C, at the end, on both of its paths: also when the context's desire can't be taught, the jump at
  0x4E0FE2). Its other reader is `DisplayStatistics`. Neither the rest of the feedback 0x4E06A0 nor
  `UpdateAttitudeToPlayerFromFeedback` 0x4E1080 touches +0x18C4C or +0x18C54.
- **Every player's camera** ✅ [V]: every player has an interface: the game's start gives one to each player left
  without a human interface (bw1-decomp `Game.cpp`, `players[i].Init(PLAYER_TYPE_0, …)` → `GPlayer::Init`, which
  makes `interfaces[player_id]`). `Citadel::CreateCitadel` (0x4632EC..0x46330E) sets every interface status of the
  citadel's player looking at the citadel (fn_005DBB40: focus +0xBC = the citadel's place, its height the land's
  altitude there plus the citadel's +0x1C; origin +0xB0 = focus + (0, 20, 20)). So a computer player's creature is
  looked at by its own player's still camera above its citadel, never by the human player's. Whether anything else
  moves a computer player's camera is not read.

### A thing that the creature uses goes

`CreatureMental::RemoveBeliefsAboutDeletedObjects` 0x4D83C0 walks the creature's beliefs. For each one whose object is
deleted (the object's +0xA bit 1): when `IsBeliefCurrentlyUsedInAgenda` 0x4D7D90 says it is in use, a flag is set. In use
means the plan at mind +0xF48 is valid (`CreaturePlan::IsValid`), the sub-action agenda has steps (+0xFBC) with the
current one (+0xFB4) not past the last, the agenda's state (+0xFB8) below 3, and the belief is one of the plan's three
(+0xF54, +0xF58, +0xF5C) or the belief of a sub-action from the current one on (+0xFDC, 0x60 bytes each). Each per-desire
plan (+0x718, 0x30 bytes, 40 of them) that the belief's bit set names is zeroed. Then every sub-action from the current
one on: when its belief's object answers 0 to its vtable +0x2C, or its other thing (+0x20) is deleted, the sub-action
agenda is cleared (`ClearSubActionAgenda` 0x4FF5C0) and the flag is set. With the flag set: when the plan's desire (mind
+0xF50) is 5, Fear, it is made least dominant (`MakeDesireLeastDominant`, factor 1.3, 0x4D85C4..0x4D85D8); the help gets
type 0x28 with 8 (`SendCandidateHelpScript` 0x4C9FE0, 0x4D85DD..0x4D85ED); and the creature reconsiders
(`ReconsiderDecision` 0x4E1570) [V]. It runs once a creature turn from `Creature::ProcessState` (0x472F6B), before the held test and before any test of the mind's processing, so a creature a script stilled or the leash leads lets go too; openblack's `CreatureMindSystem::LoseGoneThings` runs before its paused and leash return since 2026-11-17 (test `CreatureMindSystemTest.APausedCreatureLetsGoOfAnAgendaWhoseThingIsGone`). Before, a script-held creature kept a cast step at a miracle that had ended, and the save refused the gone spell. The vtable +0x2C test is `IsAvailable`: `GameThing::IsAvailable` 0x401810 (not being deleted, the flag byte +0xA bit 0) in every class but the villagers', whose `Villager::IsAvailable` 0x751D50 also needs the final state not to be dying (read 2026-11-09). It runs every turn, from `Creature::ProcessState` (0x472F6B). openblack: `CreatureMindSystem::LoseGoneThings`, `creature_lost_thing::Lost` with `unavailable`. The beliefs about gone things are forgotten in the sweep's own order (`creature_object_beliefs::Store::ForgetIf` over `HeldInListOrder`: its two lists from their heads, the whole things' then the rest, each the newest first, read 2026-12-17 at 0x4D83C0, two lists of 0x14 bytes from this+0x2210), which decides where a kind's oldest-kept marker ends; before 2026-12-17 they went in a hash table's order, the C++ library's own.

### The turn before it decides

`Creature::ProcessState` 0x472DC0 (bw1-decomp `Creature.cpp:164`), on a turn the hand does not hold it (no
INTERACTING flag), in this order before `ConsiderDecision`:

- **The body's desires before the first stage** ✅: with time passing on and the stage at least 1
  (`DEVELOPMENT_PHASE_LEARN_TO_TAKE_FROM_PLAYER_AND_EAT`) the body ages (`UpdateAttributesAsTimePasses`); otherwise
  every desire whose `CreatureInitialDesireInfo` row has `Physical` (+0x34 of the row; set for hunger, fear, poo,
  tiredness, puke, water, restore health, get warmer, get colder, run away from the player, rest, illness and get high
  in the frozen data) is set to 0 (`SetDesire`, clamped), also under a script's control. `UpdateDesires` later in the
  turn grows them by one turn only. openblack: `creature_turn_order::HoldBodyDesires` from `CreatureMindSystem::ProcessTurn`
  (after the dominant desire's step, before the emergencies and the sources), `creature_mind_tables::Tables::bodyDesires`;
  tests `CreatureTurnOrder.BodyDesiresStayAtZeroBeforeTheFirstStage`, `BodyDesiresGrowFromTheFirstStage` (raffclar's
  fc394dd76, refitted). Not compared yet: openblack's body physiology does not read the stage, where the original ages the body only from stage 1.
- **The start again after a hold** ✅: each held turn (INTERACTING, set through the hand's locked select) sets
  `agenda.StartActionAgain` (mind +0x1C28, `Creature.cpp:214`); the first turn after with a valid agenda (`IsValid`: the
  plan valid and a sub-action left) ends the action as a failure (`FinishActionUnsuccessfully("starting again", 1, 1)`),
  puts the plan back and builds its sub-actions again (`ConstructSubActionsFromActionAgenda`, not
  `ConstructCurrentPlanFromPlan`: no context copied, no desires suppressed). The mark is cleared by `CreatureAgenda::Clear`
  0x4D3760 (+0x1518 = 0 at 0x4D378A: every stop of what it does, a stage change, the leash's orders, `Look` when the
  carried thing goes) and by a slap on a valid context (`RespondToPlayerFeedback` 0x4E0BD3). openblack:
  `CreatureMindState::startActionAgain`, set in `CreatureMindSystem::ProcessTurn`'s held branch, cleared by
  `StopWhatItWasDoing`, `Abandon` (the slap's give up among them), the stop that any feedback starts with
  (`CreatureMindSystem::ReceiveFeedback`'s) and `MoveToStage`; the restart is
  `CreatureMindSystem::StartPlanAgain` (the duel's failure, the action counted as just done, the stop, the cast let go,
  then the planner's situation and `PlanAgenda`/`Replan` for the kept plan), gated by
  `creature_turn_order::RestartsAfterHold`; tests `CreatureTurnOrder.APlanStartsAgainOnlyAfterAHoldAndWithStepsToDo`,
  `CreatureMindSystemTest.AfterAHoldThePlanUnderWayStartsAgainFromItsFirstStep` (raffclar's fc394dd76, refitted; his
  note that the mark always outlives the release's feedback does not hold for v1.42: that feedback's stop clears it,
  and only held turns after it set it again). Not compared:
  `MoveToStage` does none of the rest of the agenda's clear, and `Look`'s clear when the carried thing goes.
- **Stuck** ✅ (`RespondToBeingStuck` 0x47CE80, only for a player's creature, not the computer's, not under a script):
  `Moving` is set by a valid agenda whose desire is not to follow the player (`Creature.cpp:343`) and by every walk the
  3D body starts (`Creature3D.cpp:2224`), cleared by `StopWhatIAmDoing`; each turn without it counts, and past
  ftol(ticks per second × 15) turns the count goes to 0, mimicking and `Commanded` end and the desire to follow the
  player is suppressed 60 s (15 and 60: [0x8C2C40] and the immediate 60.0 at 0x47CEE9). openblack:
  `CreatureMindState::setOffSinceStop` (set in `CreatureMindSystem::ProcessTurn` by a plan with steps whose desire is not
  to follow the player, `creature_turn_order::SetsOff`, and by every walk `CreatureLocomotionSystem::StartMove` sets off
  on, the port of `StartMovingToPoint`; cleared by the stops: `StopWhatItWasDoing`, `Abandon`, the feedback's stop) and
  `turnsStuck`, `creature_turn_order::StepStuck`; at the limit the mimicry ends, `commanded` goes and the desire to follow
  the player is suppressed (`creature_desires::Suppress`, which also voids its plan). Tests
  `CreatureTurnOrder.FollowingThePlayerDoesNotSetItOff`, `StuckOnTheTurnAfterFifteenSecondsOfNotSettingOff`,
  `TheStuckCountKeepsItsValueOnceItHasSetOff`. Refitted from raffclar's fc394dd76 (his copy timeout counted only plans;
  the walks are the original's too). Not compared: the original's walk start also refuses (no mark) while the body is
  neither moving nor standing or is in a hand, which `StartMove` does not test.
- **What a plan done to its end counts for** 🔍 (`UpdateOnCompletion` 0x475D30): the desire's rules run only when the
  agenda is not `Commanded` or was `ForcedByPlayerAction`; openblack gates on its plan's `forced` (`Completion::forced`).
  Not compared setter by setter yet; raffclar's `planForced`/`forcedPlanCounts` is not the original's gate either.

### Sources

- The v1.42 `runblack.exe` through the xref index and the disassembly; bw1-decomp for names (it has no bodies for the
  mind's functions).
- `Scripts\info.dat` and `CreatureIsle\Scripts\info.dat` (the frozen copy), `Scripts\CreatureMind\*.erc`.
- bw_creature_editor.py, the creature-editor tool shared on the openblack Discord.

## openblack

Status: the mind file, the desires, the decision trees, learning by feedback and by watching, the look and the fear
test are ported as pure functions; the game reports only miracle sightings (no skill sightings yet), and the look and
fear candidates come from the world, not the creature's beliefs. How raffclar's creature mind code was taken or
replaced, row by row: [Port decisions: creature](../project/port-decisions-creature.md).

### The mind file and the mind's parts

- **The mind file** (`components/creaturemind`, `MindFile`): the format, read and written from bytes; both `.erc`
  files read and write back byte for byte. The land change's save (`creature_mind_body::ToMindFile`) writes the fatness
  at that field on its strength.
- **The mind** (`CreatureDesires`, `CreatureDecisionTree`, `CreatureLearning`, `CreatureWatching`, `CreaturePlanner`,
  `CreatureMindModel`, `CreatureMindTables`, `CreatureMindFileBody`): the desires, the two trees per desire, learning
  from strokes and slaps credited to recent actions, learning by watching, and the planner. The usefulness is
  `creature_tree::UsefulnessFromUtility` (`k_MostUsefulness`); `Sigmoid` is `game_math::CreatureSigmoidThreshold` and
  `SigmoidStep` `game_math::SigmoidThreshold`.
- **Idle mind and actions** (`CreatureIdleMind`, `CreaturePlanActions`, `CreatureFeedback`, `CreatureReach`,
  `CreatureObjectActions`): the agenda a creature works through once a turn; which of the table's actions it can
  carry out; strokes and slaps; reaching by blending four animations; picking up, eating, tossing and throwing things.
- **The examples' saved fields**: `creature_mind_model::Learn` keeps an example taught without a lesson kind of its
  own with its tree's (1 for the first tree, 2 for the second) and action 0, as the original saves it; the starting
  lesson brings kind 2, and a file's examples keep the file's fields. The place of the thing (the belief's +0x24 /
  +0x28) is still saved as 0: openblack's beliefs keep no place (a port row). Debug: the creature spawner's
  Decision trees node lists each example's saved fields.
- **The two trees** are `creature_mind_model::TreeKind`: `Goal` is a mind file's type 0, `ActOn` its type 1, and
  `FromFile` / `ToFile` keep them by type. The planner's things carry both usefulnesses
  (`creature_planner::ObjectCandidate::goalUsefulness` and `usefulness`): a goal is chosen and counted by the first, a
  thing acted on by the second. The debug window's Decision trees node names them "what a plan is for" and "what to
  act on". As the original's ([The two trees of a desire](#the-two-trees-of-a-desire)):
  - the goal tree is read for the goals of the desires that look for one, over the whole things the creature believes
    in (`GoalAmongBeliefs`, [plans-and-needs.md](plans-and-needs.md#the-goal-over-the-creatures-beliefs-in-openblack)),
    for the desire a creature most wants about another creature (`mind_detail::DesireAboutCreature`,
    the original's `AssessParticularObject`), for the asked creature's answer to a friend's request and for whether
    to attack the nearest town (`CreatureMindFriends.cpp`, the original's `CalculateDesirabilityOfProposedActivity`
    and `ShouldNearestTownBeAttacked`), all of which read type 0 through `GetActivityObjectUsefulness`; it is taught
    by what the player shows on a leash and by two creatures leashed together (the original teaches both with the
    lesson kind 1), and by the feedback's and the forgotten order's lessons about what the plan was for (kind 1);
  - the act-on tree is read for what a plan is done to (`PlanWithoutGoal`, Anger's goal acted on, a whole thing's
    believed parts in `BestActOn`, a part counting only as that), for the food it eats first
    (`mind_detail::FoodUsefulness`), for what it does with a thing it is given (`UseGift`), for the thing a stroke has
    it act on again and for whether another creature is of use to look over (`ObjectToActOnUsefulness`, the original's
    `GetObjectToActOnUsefulness`, which reads type 1); it is taught by the feedback's and the forgotten order's lessons
    about what the plan was done to, by learning to eat what it is given (kind 2, all three) and by the starting lesson;
  - the feedback and the forgotten order teach a plan's things through `creature_learning::ThingLessons`, as the
    original's lesson types 1 and 2 ([The player's feedback](#the-players-feedback), "The lessons about a plan's things"): the
    context's `aboutBelief` (what the plan was for, the original's activity object) in the goal tree, its `belief`
    (what it was done to, the act-on object) in the act-on tree unless that is the creature, held within ±0.5 for poo;
    nothing about what it used (`used`, the instrument). Test
    `CreatureMindModel.APlanTeachesWhatItWasForToTheGoalTreeAndWhatItWasDoneToToTheActOnTree` and `CreatureLearning.FeedbackTeachesAboutWhatThePlanWasForThenWhatItWasDoneTo`;
  - `creature_mind_model::LessonKind` and `TreeOf` are the original's lesson kinds and the tree each teaches (the
    original's chooser, run in the original for the kinds 0 to 4: 1 the goal tree, 2 the act-on tree, the rest none);
    test `CreatureMindModel.ALessonAboutWhatThePlanWasForTeachesTheGoalTreeOneAboutWhatItWasDoneToTheActOnTree`.
- **The starting lesson** is `creature_mind_model::StartingLesson` (lesson kind 2) and `TeachStartingLesson`, on
  hunger's act-on tree and only while that tree has no example, from
  `CreatureMindSystem::SetUpLearning` and, for what a mind file does not hold, `TakeUpFile`. A mind file's examples
  are added after the fresh mind's, the starting lesson first, and those past the 16 a tree keeps are left out, as
  `DecisionTreeAgenda::LoadExamples` 0x4E9340 adds each to the end only while the tree holds fewer than 16
  (`creature_mind_model::FromFile`; before, a file's tree replaced the fresh one and kept its newest 16; 2026-11-03,
  refitted from raffclar's #529; test `CreatureMindFile.AFilesExamplesComeAfterTheFreshMindsUpToTheMostATreeKeeps`).
- **A mind file's trees** go by their place in the file, as `DecisionTreeCollection::Load` 0x4E9190 reads them: for
  each of the file's desires, the goal tree (`DECISION_TREE_TYPE_ACTIVITY_OBJECT`) then the act-on tree
  (`DECISION_TREE_TYPE_ACTION_OBJECT`); `DecisionTreeAgenda::Load` 0x4E9290 reads the tree's type and its desire twice
  into the tree (the second desire stays), and `Save` writes them back with that desire twice; each example keeps the
  desire (`Context->Goal`) the file gives it, and its lesson kind is read and dropped (the context's `Type` is left as
  the default constructor leaves it, unset, so what a loaded example's lesson kind is is not determined; openblack
  keeps the file's). The action opinions and the attitude to the player are read as the file has them, unclamped
  (`CreatureActionOpinions::Load` 0x4E9210, `HowNicePlayerHasBeenToMe`). openblack: `creature_mind_model::FromFile` and
  `ToFile` (`Learnt::treeHeaders`, `Episode::savedDesire`; before, a tree went by its type number and was written with
  its kind and desire, and the two values were clamped to -1..1), test
  `CreatureMindFile.TreesGoByTheirPlaceAndKeepTheirFilesNumbers`; refitted from raffclar's e953d94c1.
- **The starting opinions**: a new mind's opinion of each action is the action table's `startingOpinion` (file +0xD4,
  memory +0xE4), as the `CreatureActionOpinions` constructor 0x4C3930 (from the `CreatureMental` constructor) copies
  it for every action; openblack's `creature_mind_tables::StartingOpinions` into `creature_mind_model::Fresh`, in
  `SetUpLearning` and `TakeUpFile` (they were all 0 before; 2026-11-03, refitted from raffclar's #529; test
  `CreatureMindModel.ANewMindsOpinionsStartAsTheActionTableHasThem`).
- **Saving a mind as the creature itself**: `creature_spells::ValuesToSave`, `mind_detail::CurseValuesToSave` and
  `CreatureMindSystem::SaveMind` follow the before-values and the curse globals; the cursed size is multiplied by
  0x3D888889 as the original's (`creature_morph::k_SizePerHeight`, `mind_detail::CurseValuesToSave`,
  `src/ECS/Systems/Implementations/CreatureMindLearning.cpp`; pinned by
  `CreatureMindCurse.TheKeptSizeIsTheHeightTimesAFifteenth`, a height of 45 keeps 0x40400001).
  `SaveMind` is called by `player_creature::ToMindFile` (`src/ECS/PlayerCreature.cpp`), which writes the player's
  creature to its file at a land change (`SaveMyCreature`, from `Game.cpp`) and as a creature is removed, and swaps
  two minds (`CreatureMindSwap.cpp`); the curse rule is reached only while the curse script runs. The
  `ScriptCreatureCurse` record and its restore at load are ported since 2026-11-22 (`saved_game_load::CreatureCurseToSave`,
  `PutBackCreatureCurse`; tests `CreatureCurseRecord.*`, `PlayerCreatureNativesTest.ALoadPutsTheCurseBackOnlyWhileItsScriptRuns`).
- The action table's fields keep openblack's names (`desire`, `learningWindowSeconds`, `eatWhenStroked`,
  `learnable`).

### Learning by watching in openblack

`src/Creature/CreatureWatching`, `CreatureMindSystem::SeeSkill` / `SeeMiracle`, the cave's snapshot and scroll facts:

- The miracle known about is `Knowledge::miraclesKnown`; the prerequisite table is
  `creature_watching::MiraclePrerequisite`; `TimesNeeded` is the float product, rounded once (exact for any count below
  2^29).
- The messages (`Progress::event`, and for a skill what `SeeSkill` returns) are told by the creature help
  (`CreatureMindSystem::SeeSkill` and `WatchMiracle`: too young, nearly learnt, learnt); the meter (`Progress::meter`)
  is returned as data that nothing shows yet.
- A paused mind (the freeze spell sets it) skips both kinds of sighting.
- The scroll lists every miracle from 1 known about, with the percent cut short. The text-id test of the scroll is not
  ported: the scroll names each miracle by its place.
- The "I've learnt" thought of the mind's log is openblack's: it comes once, at the sighting that reaches the times
  needed.
- The game reports miracle sightings: the two miracle reactions (`ReactToNastyMagic` / `ReactToNiceMagic`, from
  `CreatureReactions.cpp`, when the handler says it learns) and a deed done with a miracle it has not seen often
  enough (`NoticeDeed`, from `CreatureMimic.cpp`, `creature_watching::CastDeedGate`) reach `WatchMiracle`; tests
  `CreatureMindSystemTest.AMiracleItReactsToTeachesItOnlyWhenTheHandlerSaysSoAndItsMindIsNotStilled`,
  `CreatureReactionHandlerTest.ItRunsFromANastyMiracleAndLearnsIt`,
  `CreatureCopyActions.CastDeedGateCountsWhatIsStillNeeded`.
- The game reports skill sightings to one creature through `CreatureMindSystem::WatchSkill`: the hand using a totem
  (reaction 17) and putting things in a storage pit (reaction 22) are taken up by the creature's reaction handler
  (`creature_reaction_rules::Priority` / `SetupFor`, `Setup::watchesSkill`), the totem making it look at the totem
  (ExamineByLooking) first; tests `CreatureReactionRules.TheHandUsingATotemOrFillingAStoragePitMattersUnlessTheComputerPlaysItsPlayer`,
  `CreatureReactionRules.TheHandUsingATotemOrFillingAStoragePitShowsTheCreatureTheSkill`,
  `CreatureReactionHandlerTest.TheHandUsingATotemOrAStoragePitShowsItsCreatureTheSkill`,
  `CreatureMindSystemTest.ASkillWatchedTeachesOnlyTheCreatureWatchingIt`. A villager the creature comes across again
  (`ComeAcross` for a known belief of the villager kind, so the villagers its eyes sweep and those it comes across
  otherwise) reports the skill of its state (`CreatureMindSystem::WatchVillager`: `creature_watching::WatchesVillagers`,
  `StateShown`, the state row's `field0xe0`), then the creature is forced to follow the villager to look
  (ExamineByFollowing, Curiosity); tests `CreatureWatching.AVillagerTeachesACreatureFreeToWatchWhatItsStateShows`,
  `CreatureMindSystemTest.AVillagerSeenAgainShowsItTheSkillOfWhatItDoes`. The plan's desire is the planner's current
  plan's, none read as the original's 40. The same sighting then raises the wish to impress villagers who need it
  (`creature_desires::Desires::impressVillagers`, see above). `SeeSkill` and `SeeMiracle` (every creature within 150 of a point) stay for the
  debug spawner and the testbed.
- Not reported, as in the original: the lesson caller and the home's AddToHome step, which never run. The gift of a
  one-shot globe is reported as the creature casts it (`CreatureMindSystem::UseGift` reaches `WatchMiracle`), only
  when that plan can be made (`creature_giving::GlobeCastIsPlan`), as `ActOnObjectInHand` 0x50A4EC does.
- No miracle is known at the start, as in the original.
- Testbed: `creature.watches_hand_pour_water` plays the player's side through the pointer and the Action button (a water
  globe tapped, the water poured over the tiger) and logs the creatures' sightings and the reaction each follows
  (`Scenario::logSightings`).

### What a creature looks at in openblack

- Since 2026-11-22 openblack keeps [the thing kept in mind to look at](#the-thing-kept-in-mind-to-look-at) as the
  original: `creature_look::Target` (`CreatureMindState::look`, raffclar's slot from d328f0a80), weighed by `Consider` for each available
  thing the eyes' sweep meets (`CreatureMindSystem::ConsiderThingToLookAt`, from `SweepEyes`, its own view by
  `CanSeePos` and `IsDirectionClose`), by `ConsiderLand` for the nearest hill and sea regions as its place is filed
  (`ConsiderPlacesToLookAt`, before the long-range vision), kept up after the sweep by `Watch`, with the
  personality's three scales (`CreatureMindState::personality` 6 to 8), the weighing's reach from the vision cells and
  the boredom in whole seconds. The look about and the walk's look read it (`mind_detail::LookPointOf`: a thing's place
  on the map and `ecs::object::GetHeight`, a place's height over the ground), else where it last set off to
  (`CreatureLocomotion::lastDestination`).
- `mind_detail::LookInterestOfThing` gives each class's value: creature, villager, temple (the citadel), abode, tree,
  animal by `LookInterestOf`, the loose statics by `StaticInterest`, the fixed things (features, fish farms, flowers,
  worship sites, totems, animated statics, spell icons, shields) 0.25, and nothing for the rest.
- `mind_detail::LookInterestOf` (`LookInterestOf`, taking the class with the object) gives Dove for `animal_ai::IsDoveClass` (`IsFlyingSpecies` and the Vulture, the same
  test the script types and the heal rule use), Animal for the rest; `AnimalInfo` 5, 7 and 17 get the class of the same
  name, 27-30 the Animal class (0.7), CitadelDove and CitadelBat Animal (0.7) as a placeholder.
- Not compared: the classes whose openblack entities have no counterpart of the original's (the citadel's parts and
  heart are one temple entity, weighed as the citadel), and which things openblack files in the map cells against the
  original's.
- The head's turn: `creature_layers::AnglesTowards` gives no sideways turn when either part is within 1e-4 of 0, as
  the original (it used to test the flat length).

### Fear and the fire belief in openblack

- `Target::Frightening` (`creature_plan_actions`) is RunAwayFromObject's target; `mind_detail::Accepts` takes another
  creature, a `Spell` or an animal `IsFrighteningToCreature` says yes to. `mind_detail::AmongBeliefs` offers it no spell (a spell has no
  `Transform`, so a believed one is passed over): how a spell reaches the Fear test in the original is not known, so only creatures and animals are its candidates. The
  test `CreatureFrightening.OnlyFearListsRunningAwayFromAnObject` pins the data side; it skips without the game's data.
  Before this, openblack ran from any villager, animal or creature.
- The Fear decay follows the original for a fresh mind: `creature_creation::SetupFor` reads the cap and the range,
  `creature_creation::Make` draws the decay as the creature is made (`CreatureArchetype::Create`), as
  `GameFloatRand(b − a) + a`, stored by `creature_desires::Create`, applied and clamped to [0, cap] in `UpdateDesires`
  (`creature_desires::UpdateDesires`), moved by feedback as the original (`creature_learning::LearnDesireLesson`, `k_DecayStep`
  0.001). The 40 draws are made inside the creature's creation, after the strength and fatness, each followed by its
  increase time's jitter, as in the original
  ([Random streams](../engine/random.md#random-streams)).
- A mind taken up from a file keeps its drawn decays (fixed): `FromFile` keeps the decays of the desires it is given
  to stand in for what the file lacks; before the fix those stand-ins sat at the middle of the range, so every desire
  of a creature taken up from a file faded at its range's middle (Fear 0x3F7FDF3C, 0.9995). `TakeUpFile` puts the
  drawn decays back, and its stand-ins are the desires drawn as the creature was made. The weights come from the table
  either way.
- The floor is openblack's constant 0 (in `creature_desires::UpdateDesires`), not the species' `desireFloor`; every row of both
  info.dat files holds 0, so the result is the same with the game's data.
- The OnFire belief is `mind_detail::OnFireValue(ecs::fire::IsOnFire(thing))` for villagers and abodes (it used to be
  always 0, which in the original's values is "on fire").
- `IsObjectSuitableForDesire`'s gates: openblack has no failed-belief memory and keeps only Compassion's town members
  to the confinement, measured from the creature.

### The player's feedback in openblack

`CreatureMindSystem::ReceiveFeedback` stops first; a creature with `components::CreatureLearningOff` (the original's
Creature +0x1064 clear, `LearningEnabled` in bw1-decomp's `Creature.h`, which only `CREATURE_CREATE_RELATIVE_TO_CREATURE`'s
maker fn_004F6610 clears) is then done (test `PerceivedDesiresMindTest.ACreatureThatLearnsNothingFromFeedbackOnlyStops`).
Otherwise it forces LookAtCamera for a slight touch (the idle mind's
`LookAtCamera` step, as in
[Looking at and pointing at the camera](script-control.md#looking-at-and-pointing-at-the-camera)), then
`LearnFromFeedback`:

- the eating and the running away on the newest context, nothing more without a context worth crediting
  (`creature_learning::BestContext`, the newest of equals);
- the young creature's plain stroke or slap; after it, one time in two (`GameRand(2)`) it keeps something to do next
  (`CreatureMindState::afterFeedback`, the one slot it shares with a fizzled miracle): done once it is free to choose,
  the slap's fear (`GameRand(3)`: RunAwayFromPlayer one time in three, else BeFrightenedOnTheSpot, forced) or the
  stroke's happy action under ManifestState;
- the eating's lesson for Hunger and, in proportion, every desire depending on it
  (`creature_learning::EatWhatItHoldsLessons`, the feedback's `Spread`), in `TreeKind::ActOn` (index 1, the original's
  type 1);
- the slap's give-up on the newest context (`creature_learning::PlanIsValid`, `creature_mind_tables::NeedsInstrument`);
- the stroke repeat forced at score 1.

**A plan that names nothing is a plan on the creature itself** ✅ [V] (`creature_learning::OnItself`). In the original
every plan holds a belief to act on, and an action done on the spot holds the creature's own belief: the planner gives
it (fn_004F10A0 at 0x4F118E), and the forced on-the-spot actions pass `GetBeliefAboutObject(itself)` (fainting
0x4F3B9D..0x4F3BAE, the hand pick-up 0x4F374C..0x4F375B, the kept next actions 0x509083..0x509094,
0x509143..0x509154, 0x509543..0x509557, and the others at 0x4F76CD, 0x4F77CD, 0x4F77FD, 0x47D0D7, 0x4C7299; the reactions' calls of
`ForceActivityAndForceAction` 0x4C4450 pass the belief about what they react to, `ScriptDoAction` 0x4F7021 the
script's target; the slap's kept fright 0x509010 passes the one it was kept with, not read here). openblack's on-the-spot plans name no thing, so its readers take "nothing" for "itself":

- `CreaturePlan::IsValid` 0x4F12E0 always needs the act-on belief (+0x10, 0x4F1305), which an on-the-spot plan has, so
  the slap gives up such a plan too: `PlanIsValid` no longer refuses a context with no thing (it did, so a slap after
  a sleep, a sit or a look left the desire as it was);
- the lesson about the thing acted on (`LearnParticularLessonFromFeedback` 0x4E11C0, lesson 2 at 0x4E1353) is skipped
  when that belief is the creature's own (its +0x30 against the mind's creature +0x20D18, 0x4E135F..0x4E1368): no
  lesson about itself, whether the context names it or nothing (openblack learnt one when it named itself, as the
  cut-scene look does);
- the stroke repeat needs a thing other than itself (0x4E0C5C), as before, now through the same test;
- the creature spawner's readouts (the planner, the plans table and the recent actions say "itself").

**The stroke repeat's action and thing** ✅ [V] (`CreatureMindSystem::RepeatLastAction`). `Creature::RepeatLastAction`
0x50A1F0 forces the best context's action (row 276 as row 11) from the whole action table: nothing asks whether the
planner may choose it, so an action only ever forced on a creature (LookAtReflection, RunAwayFromPos, ...) is done again
too; openblack looked the action up among the planner's executors (`creature_plan_actions::For`) and so never repeated
those. Its thing is `FindBestObjectToActOnFromAction` (bw1-decomp `CreaturePlan.cpp`) with the old belief's type
(vt+0x2C): an action whose row needs no thing to act on (info.dat row +0x94 clear) takes the creature's own belief and
is never refused for want of a thing; else, over the beliefs it holds, the one suitable for the desire
(`IsObjectSuitableForDesire`) and the action (`CreatureAgenda::IsObjectSuitableForAction` 0x4E3880: not the carried
thing when the row's +0xA8 is set, and the action table's own filter), of that type, with the highest
`GetObjectToActOnUsefulness` above nothing, never itself; none found, no repeat (the plan's act-on belief is checked right after the search).
openblack now asks the row's `needsObjectToActOn` in place of the executor's target, searches the beliefs
(`SuitableForDesire`, `excludesCarriedObject`, `mind_detail::Accepts` with the executor's target as the table's filter,
`ObjectToActOnUsefulness`) in place of the things gathered from the world, and passes the creature itself for an
action done to nothing. After the action's own test the original takes the thing's associated object
(`AddBeliefAboutAssociatedObject` 0x4D8BB0, bw1-decomp `CreatureMentalBelief.cpp:534`: a villager's, abode's, field's or
totem statue's town, a citadel part's citadel, a tree's forest or else the closest forest within the search radius, an
animal's flock, a creature itself) and, with none and the desire's info record +0x30 set (`g_CreatureInitialDesireInfos`
0xC67E90, 0x1C0 a desire, read at 0x50A2E7), the town nearest the creature at any distance (`MapCoords::GetNearestTown`
of its position with FLT_MAX, then a belief about it). openblack does both (2026-11-24): the plan's activity is
`CreatureMindSystem::BelongsTo` of the thing, else, with `DesireRules::social` (the record's +0x30), the
nearest town by `map_cells::GetNearestTown`, which it then comes across (test
`CreatureMindSystemTest.AfterAStrokeWhatItDoesAgainToItselfIsAboutItself`). Then the thing to use
(`FindBestObjectToUseIfNecessary` 0x4F11B0, bw1-decomp `CreaturePlan.cpp:658`): for a row whose code table's
`NeedsObjectToUse` (+0x44) is set (the 37 rows above), `FindBestObjectToUseForAction` (`CreaturePlan.cpp:1099`) over
the object beliefs but the act-on one, each passing `IsObjectSuitableToUse` 0x4E3820 (navigation not blocked recently,
not outside the confined area, the thing's `IsSuitableForCreatureAction` vt+0x21C, and the row's use tests +0x38 /
+0x3C, or with no +0x38 the thing's `CanBePickedUpByCreature` vt+0x258, fn_004E38E0), worth
`GetUsefulnessOfUsingObject` 0x4E9BB0 (0.1, `MinimumUsefulness`, whatever the thing) times `CalculateDistancePriority`,
clamped to 0..1, the first of the best above 0; none, no repeat. openblack does the same (2026-11-24,
`CreatureMindSystem::BestObjectToUse`, the column `creature_mind_tables::ActionInfo::needsObjectToUse`, filled from `creature_mind_tables::NeedsInstrument`, openblack's one list of those rows; raffclar's `k_NeedThingToUse` lists the same set by name): the
row's use tests are its executor's `use` target (`mind_detail::Accepts`), as the act-on filter is its `target`, else
`CanPickUp`; the distance by `DistancePriorityOf` (test
`CreatureMindSystemTest.AfterAStrokeAnActionThatUsesAThingIsNotDoneAgainWithNothingToUse`). Test
`CreatureMindSystemTest.AfterAStrokeAnyActionIsDoneAgainToItselfOrOnlyToAThingItKnowsOf`.

**The desire lesson's source** (2026-12-21): `UpdateDesireFromLesson` 0x4E15A0 teaches the plan's desire only when
the context keeps a source that says why (`cmp [edx+0x58], 0x3d`, `jl`: below 61), and moves that source's threshold
(`ModifyDesireAfterFeedback` with the context's `DesireSource`). The source is the one the context took as it was
made: `CopyPlanToPreviousContext` 0x4F1600, the desire's dominant source then (`GetDominantSource` 0x4F1627), else its
first, and no context at all with neither; the contexts made from feedback, from copying the player and from the
leash keep 0x3d, so they teach no desire lesson. openblack: `creature_learning::LearnContextDesireLesson` with the
context's `source` (`PlanSource` as it is remembered); before, it taught every context with the source driving most at
feedback time. Test `CreatureLearning.AContextsDesireLessonGoesByTheSourceItKept`.

**The lessons about things** ✅ [V] (`creature_learning::ThingLessons`, in `LearnFromFeedback` after the desire lesson
and before the opinion, and in the forgotten order; [the lessons in the original](#the-players-feedback)): one about
the thing the plan was for (`Context::aboutBelief`, the plan's own copy of what it knew of it), whenever it knew it, at
the feedback, in the goal tree; then one about the thing it was done to (`Context::belief`), in the act-on tree,
skipped only when that is the creature itself, and for Poo at the feedback held to ±0.5 (`k_PooActOnFeedback`). A
plan done to the thing it was for teaches both, since each belief is the plan's own copy. Each spreads to the
dependent desires (`Spread`). There is no lesson about the thing used (the original has none). The creature spawner's mind window has a closed
"Lessons about things" node: what each recent action's last feedback taught (`Context::taught`, debug only). Tests:
`CreatureLearning.FeedbackTeachesAboutWhatThePlanWasForThenWhatItWasDoneTo`, pinned to the oracle's numbers, and
`CreatureMindModel.APlanTeachesWhatItWasForToTheGoalTreeAndWhatItWasDoneToToTheActOnTree`.

The contexts finish only when carried out (`creature_learning::Finished`, seen by `LooksAt` on the game's camera), and
a new one takes the place of an unfinished newest one.

**The attention** ([The attention its god pays it](#the-attention-its-god-pays-it)): `CreatureMindSystem::ProcessTurn`
counts `CreatureMindState::turnsLookedAt` each turn the local player's creature is out of the hand and
`creature_attention::IsLookingAt` holds for `Locator::camera` (raffclar's `CreatureAttention`; `creature_learning::LooksAt`
forwards to it). The mind scroll reads `creature_attention::Share(turnsLookedAt, Needs::turns)` and
`HowMuch` at float precision (`game_math::x87`), and shows the attitude line only when the share is above 0.
`IsLookingAt` takes the looking test's steps in the original's order: the sums z first, the unit vectors by the
lengths' reciprocals, the distance as a float checked after, and the compare with the cosine in double (it stands for
the FPU's unrounded `fcos`; the floats on either side of it give the same answers). It is tested at the angle's
edge, at the range's last float and on two edge points where the plain glm order gives the other answer. The count is
the mind file's field before the attitude (`MindFileData::turnsLookedAt`), loaded with the mind and written back on
save. The creature debug window's Desires section shows "Looked at n of m turns, attention k of 4".

**Loneliness** (desire source 36): the same turn out of the hand counts `CreatureMindState::turnsNotLookedAt`, back to
none on a turn looked at (`creature_attention::NoteTurn`), and the source reads
`creature_attention::Loneliness(turnsNotLookedAt, MsPerTurn())`: the whole seconds (`WholeSeconds`, none where the
original's division would fail) times a sixtieth as a float, at most 1. It replaced the seconds since the last stroke
or slap, which the original's source does not read. The debug window's Desires section shows "Not looked at for n
turns, loneliness v". Only the local player's creature is ever looked at in openblack (see [Pending](#pending)).

**Lack of interaction** (desire source 37): the turn out of the hand also counts
`CreatureMindState::turnsSinceMadeToAct`, which `LeashSystem::ActOn` (the leash's act on a thing, openblack's
`ForceActOnObject`) sets back to none; the source reads `creature_attention::LackOfInteraction`, a hundred and
twentieth of the whole seconds as a float, at most 1. `LearnFromFeedback` sets it back to none too on the path of
the lessons (`FeedbackPath::Lessons`, the original's 0x4E0FC0), whether or not the desire can be taught; a stroke or
slap that ends before (too slight, eating what it holds, forgiven for running away, nothing to credit, too young)
leaves it, and nothing resets the turns not looked at. The debug
window shows "Sent to act n turns ago, lack of interaction v".

### The creature help in openblack

Ported from raffclar's creature help (unverified against v1.42). The good advisor tells the player about the local
player's creature. The rules are pure functions in `creature_help` (`src/Creature/CreatureHelp.h`):

- 42 kinds of message, each with a help level, a first text (the message's parameter is added to it), how it is said
  (pointing at the creature, text only, unsaid, or a stage's lesson script), and whether it needs the creature in
  view, waits when it can't be told, and keeps only one waiting;
- `Decide`: dropped inside the temple or for another player's creature; below stage 13 or with the help off, only the
  stage messages pass; while the action of its current plan, or of its last plan, is to die (row 9) or to sleep at home,
  by a thing or at a point (17, 78, 85), only forced ones (`SendCandidateHelpScript` 0x4C9FE0 reads the plan's action
  at 0x4CA09C..0x4CA0C0; `PlanHoldsBackHelp`, test `CreatureHelp.OnlyThePlansToDieAndToSleepHoldItBack`), so sleeping
  on the spot lets it speak; a faint or a knock-out forces the plan to die, which ours reads from the faint itself;
  held while a script holds the dialogue,
  the hand holds the creature, a message was told this turn, a script controls it or it is in a lesson script (a held
  message waits if its kind stacks); told again only after 60 s, 5 s for what it wants.
- **The lesson the feedback taught** ✅ v1.42 (2026-10-21): after the four lessons, fn_004E0FC0 (skipped whole when
  the context's desire row +0x38 is 0) sends help type 4 (`LessonIncreaseOpinion`) for f > 0 or 5 for f ≤ 0 (`fcomp 0;
  test ah, 0x41`, 0x4E1024..0x4E103D) with the context's desire (+0x10) when any lesson returned 1, else type 0 or 1
  (`LessonIncrease/DecreaseSource`) with the context's source (+0x58); then mind +0x18C54 = 0.
  `LearnParticularLessonFromFeedback` 0x4E11C0 returns 1 only for lessons 1 (what it was for) and 2 (what it was done
  to): fn_004E14C0 returns the leaf the belief reaches in the desire's own tree once the example is added and the tree
  grown (fn_004D4BD0 → fn_004D50F0), and the lesson returns 1 when that leaf's +0xC is set (0x4E144B..0x4E1456); +0xC
  is the node's parent (0 for the root, `fn_004D4D30` at 0x4D4DB1; a child's from its third argument, `fn_004D4DF0` at
  0x4D4E3D, called by the split fn_004D6A50 with the node split). So the opinion message is told when either thing
  taught sits below its tree's root. openblack: `creature_help::OpinionChanged` of the goal and act-on leaves
  (`creature_tree::LeafOf`, the root at place 0), each only when that lesson ran; `FeedbackLesson`.

`CreatureHelpSystem` (`Locator::creatureHelpSystem`) keeps each creature's memory as a `CreatureHelpMemory`
component, not saved. Once a turn, after the creatures (`Game::GameLogicLoop`), it raises the first waiting message
again, tells of a body problem at most every 120 s (the species' thresholds in `GCreatureInfo`), what the creature
wants once the hand has hovered over it long enough, and one of 12 prompts on how to look after it every 120 s. A
message is said by starting the challenge script's `HelpForCreaturePointAtCreature` or `HelpForCreatureJustText`
with the text's number pushed, without stopping other help scripts.

The stage messages (12 to 25) start their lesson scripts (the tell functions 0x4CAC40..0x4CAE73), each setting the
in-lesson flag Creature +0x10C0; the first stage's (12, 0x4CAC30) does nothing. The last, fully grown (0x4CAE80),
starts "TheStorm" and sets the flag only on the first land (`g_game+0x205A08` = 1); on any other land it pushes
4095.0f (0x457FF000) twice and starts "HelpForCreatureMoveToNewDevelopmentPhase" (0x9DD1EC), leaving the flag
alone. openblack: `creature_help::StageScript`, `StagePushed` and `StageStartsLesson`.

The kinds that need the creature in view have the table's condition (row +0x18) set to 0x4775D0, the same looking
test as the mind scroll's attention: `creature_help::LooksAt` is `creature_attention::IsLookingAt`.

The 12 prompts' conditions [V] are the member functions of the prompts' table (16 bytes a row from 0xC82854, the
function at +0 and +4..+0xC zero), filled at start-up by 0x4C9AC0 (0x4C9AD0..0x4C9C21), each called on the creature
and nonzero when the prompt applies: Leash 0x508EC0 (`mov eax, 1`), Run 0x508ED0 (stage +0x1268 ≥ 3), HandOver
0x508EE0 (1), Unleash 0x508EF0 (0), MoreRocks and DropRocksAtHome 0x508F00 (`FindDominantDesire(40)` 0x4DC5B0 on mind
+8 == 12, BuildHome), PickUp 0x508F20 (1), DropAtFeet and StrokeToEat 0x508F30 (Creature +0x160's +0x28 nonzero, what
it carries), SlapOrStroke 0x508EE0 (1, HandOver's), Drink 0x508F50 (dominant == 14, Water) and Poo 0x508F70
(dominant == 7, Poo). openblack: `creature_help::TutorialApplies`; tests `CreatureHelp.PromptConditions`,
`CreatureHelp.HandOverPickUpAndRewardOrPunishAlwaysApply`, `CreatureHelp.PooAppliesWhenWhatItMostWantsIsToPoo`.

The hand-over reading (Creature +0x1270 = over (fn_004777A0) × 0.1 + itself × 0.9, `ProcessState` 0x473B0E..0x473B38)
is taken every turn outside the script-controlled block 0x4735C7..0x473633 that holds the help's own turn (the waiting
message 0x4CA670 at 0x473621, `UpdateHelp` 0x4C9C90 at 0x473633): no jump of 0x473380..0x473B48 leaves past it.
openblack follows it (`FollowHandOver`) also for a creature a script controls or with no desires yet.

Telling what the creature wants (CurrentDesire, 41) and something interesting off screen (36) share the tell 0x4CAA80:
it takes the local player's creature's newest action context (mind +0x2AD8 → 0x4F25C0, the newest of the five) and sets
its +0x3C, "seen by the player", to 1 before it starts `HelpForCreatureJustText` with 624 + the parameter; then, out of
multiplayer, mind +0x1C2C = 1 (unnamed, not ported). A context is made with +0x3C = 0 (`CreatureContext`'s constructor,
0x4E1C3C) and its finish (fn_00475450, 0x4756DD..0x4756FE) only ever sets it, when the camera looks at the creature.
openblack: `creature_learning::ShownToPlayer` from the help's tell, and `Finished` keeps a seen context seen (since
2026-10-18; before, the tell marked nothing and the finish overwrote the mark).
A third mark comes as a step of the agenda ends (`ProcessSubAction`, bw1-decomp `CreatureSubAction.cpp:326`): with the
camera looking at the creature, the action counts as seen, with its turn, once it is seen far enough
(`IsActionSufficientlyCompletedToBePerceived`, `CreatureMentalAgenda.cpp:80`: the step at or past the agenda's main
one, which a builder names with `AddMainSubAction`, else its last, or the agenda's `PlayerHasBeenTold`). That flag is
set only as the creature, held, shows its desire (`GetAnimOfBestContextToLearnFrom`, `Creature.cpp:2116`), cleared
with the agenda, and kept across the feedback's stop (`RespondToPlayerFeedback`, `CreatureMentalLearn.cpp:154-156`).
`CreatureLearning::GetContextToLearnFrom`, which also reads the test, has no caller in the exe (xref): the feedback
credits the context `GetBestContextToLearnFrom` picks by its learning priority, as openblack's `BestContext` does.
openblack (2026-12-02): `creature_mind::SeenEnoughToTeach` on `Step::main`, `creature_learning::SeenAtAStepsEnd` after
each turn's `Think`, `creature_learning::ToldWhileDoing` from `CreatureMindSystem::ShowDesireOnHold`; tests
`CreatureIdleMind.AnActionIsSeenEnoughToTeachFromItsMainStepOrOnceThePlayerIsTold`,
`CreatureLearning.ToldAndSeenAtAStepsEndMarkOnlyTheActionUnderWay`. Builders that mark no main step of their own
take their last, the original's default.

Raised by: a skill or miracle seen (`SeeSkill`; `WatchMiracle`, so also a miracle seen cast in play), the creature
fainting (`Fainting`, before the faint is cleared), and the hand offering it something it can't pick up (MiscellaneousStacked
7, "too big to handle", text 4322; `HandSystem` giving, as `InterfaceValidToGiveObject`'s refusal in
[picking.md](../hand/picking.md)). The creature help option and SET_CREATURE_HELP switch it.

Kept as the original has them (vanilla, not deviations): the "very" body texts are only heard on fainting (the plain
one is tested first and always holds too); the mental problems are made but unsaid; "knocked out" is never heard (it
is raised only once the creature lies dying, which holds it back); "can't learn it yet" is never heard.

### The player's attention in openblack

Raffclar's creature attention actions work (his PR #513, with the pieces of #354, #420, #432, #505 and #511 it stands
on), unverified against v1.42. Eleven actions with the player are plan actions (`creature_plan_actions::Build::GoToHand`
to `BeSillyWithPlayer`); their rules and the per-turn steps are pure, in `creature_player_attention`
(`CreaturePlayerAttention.h`), and their agendas in `CreaturePlayerAgendas.h`:

- **How interesting the player is** (`creature_desire_sources::PlayerInterest`): each turn the local player's left hand
  adds the distance it moved (its squares added z, y, x, as `Creature::ComputeCurrentPlayerInterestingness`
  0x4C828E..0x4C82C2 in the v1.42 exe; refitted from raffclar's 7465e0e0d on 2026-11-14, test
  `CreatureDesireSources.TheHandsMovementAddsItsSquaresFromZToX`), up to 60, fading by 0.98 a turn, and what the hand holds adds its radius across the land
  over 30; more interest is taken at once, less halves the way to it each turn. Off the land the hand counts where it
  last was. No desire reads the value yet.
- **The hand's speed** (`creature_player_attention::HandSpeed`): each turn's movement of the hand, made a speed, is
  followed by six tenths. The hand moves while the speed is above 0, which lasts long after it stops: the original
  (`GInterfaceStatus::Process` → fn_005DBC60, 0x5DBD4E..0x5DBED6) takes the length with the FPU's own `fsqrt` over the
  sum of squares, whose range never lets a square go to 0, and stores it to +0x100, which `IsHandMoving` 0x4D2D20
  compares with 0; so the hand moves while any part of the speed is not 0, the smallest float included. Run in the
  oracle (moved (1,0,0) at 100 ms a turn, then still) the speed is 6.0, 0x40199999, ..., the bits 1 on the 115th
  still turn and 0 on the 116th. openblack compares the speed with 0 itself.
- **The rules** (`Possible`): looking at the hand while the hand moves (no camera needed); going to the hand when the
  hand is further along the ground than an eighth of the camera's view width at the focus (tan 0.875 × the focus
  distance / 8; `creature_player_attention::ViewWidthAtFocus`, since 2026-11-14 in the original's steps, refitted from
  raffclar's 1ad9da30d: `Creature::GetScreenWidthInWorldMetres` 0x47AEE0 adds the distance's squares z, y, x
  (0x47AF40..0x47AF62) and multiplies it by `fptan` of the double 0.875 ([0x8CF008]) unrounded (0x47AF98..0x47AFA3);
  its two `Get3DPointFromScreen` calls write points nothing reads. Run through the oracle on 3000 cases, the width
  matches; the earlier double steps gave an eighth of it a step or more away in 314 of them. Test
  `CreaturePlayerAttention.TheViewWidthAtTheFocusIsTheOriginals`); being cross with an attitude to the player below −0.1; following the player and showing the player a
  thing when the camera does not look at the creature (`creature_attention::IsLookingAt`); going to the middle of the
  screen when it does (vanilla bug kept, see
  [creature vanilla bugs](../project/progress/vanilla_bugs/creature.md)). The situation they read is filled by
  `SituatePlayer` (CreatureMindLearning.cpp) after `SeeCamera`, for the local player's creature only.
- **Looking at the hand** (`creature_mind::LookAtHand`, `Step::Kind::WatchHand`): one watch, curious, the head on the
  nearest hand, for whole seconds above those of 15 turns, five at most; it turns to the hand more than a quarter turn
  away, and its end asks only that it is not on its way somewhere (`LH3DCreature::IsMoving`, MoveState 1, 0x502CE1),
  so it may end while the creature still turns. The turn is asked for every turn (0x502E70 calls `StopMoving` then
  `StartTurningAction`), which refuses while a body action is under way (MoveState not 0, a turn included), so a turn
  once started plays to its end. Ours marks that request `Movement::whenFree`, as the camera watches' and the watch of
  the player's: started only while the creature is neither on its way nor turning. Before 2026-10-30 ours began the
  turn afresh every turn, from the heading it had, so a creature with the hand behind it never turned and never ended
  the watch; Land 5's curse forces it (row 8) and waits for it to be played, and stalled there after its first night
  (`CreatureActionAgendas.WatchingTheHandLastsItsTurnsUpToFiveSeconds`,
  `CreatureMindSystemTest.WatchingTheHandBehindItATurnUnderWayIsNotBegunAfresh`). It replaced our turn to the camera with the look-at-me clip. Each turn, once
  the creature has a player, it takes one `GameRand(30)` (ours, from the exe, 2026-10-18): the sub-state
  `LookAtHand` (0x12 in the sub-state table 0xBE0B98, run at 0x502C70) passes `GameRand(30) + 10` seconds and a range
  of 40 to the shared turn-to-face helper 0x502E70 (no turn within 0.1 on the ground; a turn when more than pi/2 off,
  0x502F38) and ignores what the helper returns; its own end test follows (not moving, whole seconds above
  min(whole seconds of +0x58, 5.0), 0x502CE6..0x502D53).
  The order (2026-10-19): the stage first asks for the player (vt+0x1C, 0x502C79; none: done, 0x502C81, no draw),
  then reads the nearest hand's status (0x47D740, 0x502C8D) with no test for a missing one and copies its last point
  (+0xC8..+0xD0), then draws (0x502CBB), all before its own tests. Ours draws first under `Senses::hasPlayer` and ends
  the watch at once without a player. The point (ours, from the exe, 2026-10-19): the status's +0xC8..+0xD0 is the
  hand's last reported place. `SetToZero` 0x5DBA00 clears it with +0xA4 (0x5DBA42..0x5DBA5A); the hand's packet
  0x15, sent by fn_005D2250 with the hand's `CHand` +0x78 (0x5D2350), is stored at +0xA4 by fn_005DBFB0 (0x5DBFB7);
  every `GInterfaceStatus::Process` 0x5DC4E0 runs fn_005DBC60 first, which copies +0xA4 into +0xC8 with no test
  (0x5DBF1F..0x5DBF2C); `Load` 0x5DCDC0 reads both. No other `GInterfaceStatus` function writes it, so it keeps
  the hand's last place while no new one comes, and is (0, 0, 0) before the first. `GetNearestHandInterfaceStatus`
  0x47D740 picks the player's status nearest the creature by that same point (0x47D7A9..0x47D7BD). Ours keeps
  `CreatureMindState::lastHandPoint` (`creature_player_attention::LastHandPoint`, from `k_HandPointBeforeAny` =
  (0, 0, 0)), updated every turn from the hand nearest the creature, so a creature with a player keeps watching where
  the hand last was while the hand has no place on the land (the land's corner before it was ever placed). Until
  then a turn with a player but no hand point ended the watch.
- **Following the hand** (`Step::Kind::FollowHand`, `FollowHandTurn`): thirty seconds of turns from the turn after its
  start; standing, it walks to the hand until within its radius and 4; while its body is busy it walks again
  only when the hand is not ahead, by the game's straight angle difference (`IsDirectionClose`, vanilla bug kept). A
  hand off the map gives the agenda up.
- **Following the camera** (`Step::Kind::FollowCamera`, `creature_emote::FollowCameraTurn`): thirty seconds of turns,
  arriving within twice one more than its height, walking to two short of that; moving, it sets off again only when the
  focus is not within a sixth of a turn of the body's way (`creature_look::k_BodyViewParts`) nor in its own cell. The
  height is set for the four actions that follow the camera as their agenda is made (`FollowsTheCamera`).
- **A busy body** in both follows is the original's `LH3DCreature::IsPerformingBodyAction` 0x4842D0 (the 3D state
  +0x4994 not 0: walking, state 1, or any action), read by the hand's handler 0x505FA0 at 0x50602F and the camera's
  0x503C60 at 0x503D0E: while it is busy only the direction is weighed, and the distance ends the follow only once the
  body is free. openblack passes the mind's `Senses::bodyBusy` to both, the same test as the computer players'
  (`creature_body::IsPerformingAction`): walking or turning, playing an action, playing the animations on a thing (a
  pick-up, knock-down, throw, kick or point, `CreatureObjectActionSystemInterface::GetProgress`) or catching; a fighter's
  states never reach the mind, which leaves a fighter alone. The original's starts refuse while the body is busy (bw1-decomp
  `Creature3D.cpp`: `StartBlendedAction`, `StartTurningAction`, `StartFighting`, `ThrowAtPointGivenTime`,
  `StartPickUpFromHandAction`) and the blended pick-up or knock-down (state 0xE, 0x10), the throw (0xD), the kick (0x12)
  and the point (8, 9) keep the state until their clip ends (`StateSwitch`). Test
  `CreatureMindSystemTest.ANextStepWaitsWhileTheHandsStillActOnAThing`.
  The watch of the player (`Step::Kind::WatchPlayer`, `WatchPlayerTurn`) reads the same test: its sub-state 0x7C's
  turn handler is 0x508250 (the row written into the sub-state table at 0x4FE106); after its two "still waiting for
  orders" tests (+0x10E8, vt+0x1C; done, 2, when either fails) it calls `IsPerformingBodyAction` on the 3D creature
  (physical +0x160 → +0x58) at 0x50827A and, while that is true, only waits (returns 0 at 0x5084B9) before it weighs
  the hand or the camera. openblack passes `Senses::bodyBusy` there too. The watch is reached only while the creature waits for orders, which
  openblack has not yet (see Pending), so this changes nothing in play today.
- **The camera's follow off the map**: 0x503C60 makes the focus (the camera status +0xBC) a `MapCoords` (0x603160) and
  returns 1, the fail path (0x4FF18E → 0x475730), when it is not `InBounds` (0x6042C0, 0x503CB4), before it looks at
  the body; its reach is weighed with `GUtils::GetDistance` 0x74CCB0 → `ConvertWholeDistanceToMeters` 0x74DCC0 from
  the creature's map point (+0x14), as the hand's follow. openblack: `FollowCameraAction::Fail` gives the agenda up
  as the hand's follow does, and the distance is `game_math::GetDistanceInMetres`. The origin test (the focus's map x, z and altitude all 0) is still taken on the float point.
- **Being silly**: four rounds of a turn to the camera and talk with fluttering eyelids (`Step::flutterEyelids`, a
  1250 ms blink until the next plan), the playful clip three times in four, a laugh and talk one time in two, and one
  of the ten faces for five seconds (`Step::Kind::Face`).
- **The thing thrown or shown**: throwing at the camera and showing the player a thing first take up a thing it may pick
  up (`Executor::use = Target::Pickable`, his #419's way of choosing it, see [the kind
  actions](plans-and-needs.md#the-kind-actions-in-openblack)), or the thing a script names. With its hand full it uses
  what it holds.
### A lost thing in openblack

`CreatureMindSystem::LoseGoneThings`, each turn just before the creature is free to choose (raffclar's PR #508, unverified
against v1.42): the things of its plan (while a step of the plan is still to come) and of its steps from the current
one (`creature_lost_thing`); one of them gone (no longer in the registry), the creature gives up its plan and agenda
and decides again, a frightened creature wants to flee least of all, and the advisor tells the player that it lost the
object it was looking for (FailureExplanation with `creature_help::k_LostThing`, 8, as the game's type 0x28 with 8).
What it is eating does not count: it goes as the meal ends. Testbed `mind.lost_thing`.

From raffclar's creature help 2 (unverified against v1.42):
- **Held by the hand.** Taking hold of the creature (`CreatureHandSystem::Grab` → `HandTookHold`) turns it to the
  player's eye. ✅ v1.42 (2026-10-21): `GoIntoStateOfFinishingAction` 0x477B20 (from
  `NetworkFriendlyStartLockedSelect`) takes the way from its drawn body (+0x78) to the nearest camera interface's
  point (+0xB0), each a float subtraction; when |dx| and |dz| are both 0.02 or less (a double, 0x477B99 / 0x477BAC)
  the heading is 0, else `heading_from_direction_vector` 0x7FAA50 stored as a float; then the look point (+0x48C0, `LookPoint`)
  is cleared and `EndAnyActionsThenTurnToHeading` 0x48F7B0 runs: with no body action (+0x4994 0) it is
  `StartTurningAction` at once, else `EndAnyActions(1, 1)` and the turn kept for after it (+0x523C = 1, the heading
  at +0x5240). openblack: `creature_locomotion::HeldTurnHeading` (from the drawn pose, `creature_pose::BetweenTurns`,
  else the Transform, to the camera's origin; `affine::GetYAngle`, our heading its minus) and
  `CreatureLocomotionSystemInterface::TurnToHeading` (stop, then a turn on the spot with no near-facing snap; a body
  playing an action ends its loop and the turn waits in `CreatureLocomotion::turnAfterAction`). Pinned to the
  oracle's 0x7FAA50 results: `CreatureLocomotion.AHeldCreatureTurnsTowardsTheEyeAsTheOriginal`. The vt+0x1C both
  tests call (0x477B28, 0x477B38) is `Creature::GetPlayer` 0x473F20 (the Creature vtable 0x8CC810 + 0x1C; it answers
  +0x1070, the creature's player): a creature of no player is neither turned nor marked (+0x3CC stays 0), and the
  second test, the same call, cannot fail after the first, so its heading-0 branch (0x477BCC) is never taken. Ours is
  the same: the hand takes hold of no creature that belongs to nobody (`creature_hand::MayHold`, before `Grab` calls
  `HandTookHold`). What the body ends first: `EndAnyActions(1, 1)` 0x48F710 calls `EndDanceAction` 0x4848F0,
  `EndFighting` 0x4845F0, `EndStaticAction` 0x4848C0 and `StopPointing` 0x484AE0 (state 8, pointing, to 9, its end),
  then `StopMoving` 0x484260. Ours: `TurnToHeading` ends a dance (`creature_layers::EndDance`: the moves stop and the
  finish plays) and a static action's loop (`EndLoop`: its end plays), and `HandTookHold` first calls
  `CreatureObjectActionSystemInterface::StopPointing` (a pointing that plays ends its hold; one still turning to its
  point goes on, as state 8 is not reached yet); the stop is the locomotion's. Tests:
  `CreatureLocomotionSystemTest.TurnToHeadingEndsADanceFirstAndTurnsOnceItIsOver`,
  `CreatureObjectActionSystemTest.StopPointingEndsAPointingThatPlaysAndLeavesOneUnderWay`.
  **A fighting creature.** None of the creature's own hold checks looks at a fight: `ValidForLockedSelectProcess`
  0x476E10 (vt+0x6CC) refuses species row +0x1F4 = 13, a creature under a script (+0x25 & 4), one in the first
  sub-actions (+0xFB4 ≤ 2) of the faint's forced plan (mind +0xF60 = 9), one of no player and one under spell 0;
  `IsCannotBePickedUp` 0x401A10 is the flag 0x2000 (scripts, files, puzzles), and fn_005DA950 tests
  `IsInteractable` (vt+0x190) and Flags & 0x10. So the hand takes hold of a fighting creature whenever the interface
  is not in its fight state (`ResetActionState` 0x5D29C0 sets state 0x10 only with a `CameraModeNew3` that `HasFight`
  (+0x44), g_game +0x250538 set, its player's creature `IsFighting` and an empty hand; see [Pending](#pending)).
  `EndFighting` 0x4845F0 then always clears the body's opponent (+0x528C = 0), and only in fight states 0x16, 0x17,
  0x18, 0x1A, 0x1B, 0x1D, 0x20, 0x21, 0x22 (start, stance, action, block start, block, block end, cast start, cast,
  cast end) tells a `CameraModeNew3` `EndFightSoon(1)`, takes (1 − fight health +0x4AA8) × `FightLifeLossScale`
  (0x8CF080, 0.25) off its life (vt+0x11C, vt+0x5B0) and asks for the finish (+0x5238 = 1); its opponent is not
  touched. openblack: `CreatureFightSystemInterface::EndOwnFight` (an empty default; `CallOff` ends both sides), in a
  duel and only in those states (`creature_fight::CameraLingersOnEnd`): the camera told, the life loss, its move
  finished; `CreatureFightTurnsTest.EndOwnFightEndsOnlyItsSideAndOnlyInTheMidstOfTheFight`. The cleared opponent
  outside those states has no counterpart in ours (our duel keeps its two sides). While held its mind stands still each turn after the turn's clocks; once its body is free (not
  waiting for the turn to end: ours, from the exe, see below) it plays the show action of the desire behind what it did lately that feedback would be credited
  to, else its active plan's (`creature_help::DesireShownOnHold`), and the help is told CurrentDesire, forced. The
  dominance cheat's step is skipped with the rest of the mind. Holds made by the testbed's commands do not call it.
- **Feedback lessons.** Too young to learn (or an action the tables don't know): Miscellaneous 4 stroked, 5 slapped.
  On the lessons path: the opinion lesson by desire when the lesson split what it knows of such things (what it was
  for reaches a leaf below the root of its goal tree, or what it was done to of its act-on tree, each when taught;
  `creature_help::OpinionChanged` of `creature_tree::LeafOf`, ours from the exe, see "The lesson the feedback taught"
  above), else the source lesson by the context's source (`creature_learning::PlanSource`, kept in
  `Context::source`). The too-young messages and the lesson messages are checked against v1.42 (2026-10-21).
- **Spells and fumbles.** A spell taking hold or wearing off (by its place in the game's spell table); a fumbled
  miracle (MessedUpAction 1).

### The things it has come across in openblack

- **What is kept:** only whether a thing is new to the creature, by the thing's kind, with the original's pool sizes
  (`creature_object_beliefs::Store`, `k_Capacity`, the oldest-place marker that a full kind's newest belief replaces,
  vb#25 kept). What it thinks of a thing is still read from the world when needed (`BeliefOf`), so the store has no
  attributes and no place, and no second belief system comes in. Ported from raffclar PR #359 (396845baa), unverified
  against v1.42; the beliefs359 plan's B1, brought in with raffclar's creature reactions.
- **The sweep:** each turn, after the exploration's visit, `CreatureMindSystem::SweepEyes` takes the next cells of the
  square about the creature (`creature_look::SweepCells`, a ninth a turn, at most nine, ring after ring from its own
  cell; compared 2026-11-20 with the original's scan fn_004D07A0 0x4D07A0 under `Creature::Look`: the same
  `min(cells / 9, 9)` a turn, the same ring walk and the same restart when the count runs out, so a villager in view is
  swept once in each pass of cells / 9 turns, 25 turns at size 1, as the original's; `creature_beliefs::NextCells`), passes over those it can't see (`creature_perceived_desires::CanSeePos` towards the cell's corner at the least
  x and z), and comes across every thing in the rest, then the thing it holds. It runs under a script's control too, as
  `Creature::Look` 0x4D0700 does, and while the hand holds the creature (his tree skips that; the original's guard is
  only the perception flag).
- **A new thing** leads it on to what it belongs to (`BelongsTo`: a villager's, abode's, field's or totem statue's town, an
  animal's flock, a temple part's temple; the totem statue's since 2026-11-14, as `AddBeliefAboutAssociatedObject`
  0x4D8BB0's totem case with `TotemStatue::GetTown` 0x738480, the town of the centre it stands on, test
  `CreatureMindSystemTest.ComingAcrossATotemStatueLeadsOnToItsTownAndMakesItOneOfItsParts`). As 0x4D8BB0, a villager's,
  an abode's or a totem's town and an animal's flock that are unavailable (about to be deleted) are none, while a
  field's town and a temple part's temple are taken as they are; a fish farm, believed in as a field, is its town's
  since 2026-11-14 too, as the field case's `GetTown` is `FishFarm::GetTown` 0x52C450 for one (tests
  `CreatureMindSystemTest.AFishFarmBelongsToItsTownAsAFieldDoes`,
  `CreatureMindSystemTest.AFootballPitchBelongsToNothing`: the pitch, a feature belief, falls to the case of no
  association, though it is an abode of its town,
  `CreatureMindSystemTest.AThingOfATownOrFlockAboutToBeDeletedBelongsToNothingButAFieldOrATemplePart`; openblack's
  deletion is not yet deferred, so nothing is marked unavailable in play); a tree is believed in as part of its forest, or else of the closest forest within the belief's reach (since 2026-11-23, 8b8ed7fede).
- **The kinds** (`mind_detail::BeliefKindOf`) are the original's by class ([the kind of belief each class
  gives](#the-kind-of-belief-each-class-gives)): a big forest, a street lantern, a shield, a script's highlight and the
  singing stone's base are of no kind of their own (21), a spell icon its own (17); a static that can be moved is a rock
  (12) when it is of the rock class (`object_physics::IsRock`: a rock, a bonfire, a fragment), else a mobile
  object (19), as a dead tree, a magic teleport and a vortex are; a loose thing of the mobile objects' class (a mobile
  object, a ball, a one-shot globe, a reward chest, the whale) by its row's kind
  (`creature_object_beliefs::MobileObjectBeliefKind`): magic food 14, poo 13, any other 19. Since 2026-10-21; before
  that the lanterns, shields, highlights and spell icons were kept no belief about, a big forest was a forest and a
  rock, poo or magic food a mobile object.
- **Who reads it:** the reactions to another creature keep the turn it last looked the other over (`Belief::inspected`).
- **The last moving thing seen** ([the original](#the-last-moving-thing-seen)): `ComeAcross` keeps it first, before the
  thing's kind is asked, in `CreatureMindState::movingSeen` (`creature_object_beliefs::MovingSeen`,
  `KeepsMovingThing`): its place on the map's grid, `ecs::object::GetHeight`, the turn and the weight 0.5. The walk's
  second look (`creature_mind::LookWhileGoing`, `MovingSeenRecently`) takes it, at the ground there plus its height,
  and forgets it (weight 0) when it is two seconds old. What moves: a creature on its way or turning (its locomotion),
  a villager or an animal not where its turn started (`villager_teleport::IsMoving`), the whale not where its turn
  started (`Shark::turnStart`), never a town, a flock, a forest, a spell or mist, and any other thing when it is not
  where it was last put (`components::PlacedAt`, `ecs::MovedSincePlaced`): the registry puts every thing where its
  position is first given (the constructor's write), and SET_POSITION's move of an object and the end of a flight
  (`DynamicsSystem::EndPhysicsAsObject`, and the dead tree a falling tree becomes) put it again (`ecs::PlaceWhereItIs`).
  Since 2026-10-21.
- **A thing seen again** stirs desire sources, as the common `CreatureBelief::UpdateAttributes` 0x4D7E80 does after it
  refreshes the attributes. The known path of `CreatureBeliefList::AddBeliefAboutObject` 0x4D7CE0 calls the belief's
  vt +0x28 (a new belief does not); every belief class reaches 0x4D7E80 (the small, flock, context, citadel, forest
  and mobile-object beliefs through the vtable, the town 0x4D7FD4, villager 0x4D8084 and creature 0x4D8241 beliefs by a
  call) but the abode's 0x4D7F80, which keeps its first sight and stirs nothing. Then, in order:
  - a thing whose vt +0x1DC `IsSuitableForCreatureActivity` answers true (Town 0x739260, Forest 0x539AA0, Citadel
    0x462A90, Flock 0x52F8C0 and Creature 0x473FD0 return 1; the base 0x401AD0 returns 0), that is not the creature
    itself (belief +0x30 against the creature argument), when the game turn (`g_game` +0x205A40) less belief +0x3C is
    above 200 (`cmp ecx, 0xc8; jbe`, unsigned): +0x3C takes the turn and `CreatureMental::UpdateSourcesFromBelief`
    0x4DE800 adds 0.5 to each source of the three at 0xBDF554 (1, 3, 7: impress, compassion and anger from seeing
    things), whose desire (the source table, stride 0xA4, +0x10) finds the thing more than 0.1 useful
    (`GetActivityObjectUsefulness` 0x4E9900, `fcomp [0x8CFFBC]` = 0.1, `test ah, 0x41`);
  - the stir of source 1 lasts only until the next turn's `UpdateSources`, whose getter for it writes the wish to
    impress villagers over it (see [Who reports a sighting](#who-reports-a-sighting)), so it never drives the desire;
    ours the same, through the source reader;
  - a thing whose vt +0x3B4 `IsToy` answers true (a ball 0x4363B0; a static 0x609020 of a model 399 to 403) stirs
    source 12 (to play from watching the player) by 0.5, at every sighting;
  - a thing whose vt +0x394 answers true (can be stolen) stirs source 60 by 0.3 (not in ours yet: it comes with
    the stealing).
  - ✅ then a town's belief (`CreatureBeliefAboutTown::UpdateAttributes` 0x4D7FC0), unless the creature is controlled
    by a script (+0x25 bit 4, 0x4D7FD9), stirs source 3 (compassion from seeing things which deserve it) by
    1 / `ftol((1000 / msPerTurn) × 20.0)` (0x4D7FF7..0x4D8035) when the town's `GetMostSignificantRawDesire(0.0)`
    0x745EA0 is not -1, at every sighting. Ours: the same step at the end of `StirSourcesOnSighting`
    (`creature_object_beliefs::TownSightingStirs`, `TownSightingAmount`), refitted from raffclar's 08eea7939.
  - ✅ then another creature's belief (`CreatureBeliefAboutCreature::UpdateAttributes` 0x4D8230), unless the creature
    is controlled by a script and when the thing is not the creature itself: the other creature's
    `IsBeliefCurrentlyUsedInAgenda` 0x4D7D90 is asked about its own belief about this creature (`GetBeliefAboutObject`,
    null when it does not know it); with a valid plan and agenda, it compares the pointer with the plan's activity
    object, object to act on and object to use, then each sub-action's belief from the current one. A match raises this
    creature's `HowMuchAttentionPaidToMe` for the other by 0.02 (`UpdateHowMuchAttentionPaidToMeByCreature` 0x4C4F60,
    clamped to 0..1; the attitude is made when missing). A null belief matches any null part: a plan of a desire that is
    not social has no activity object, most plans no object to use, and a sub-action has no belief unless its argument
    names one (`ClearSubActionAgenda` nulls them all). An order's sub-action takes the told sub-action's belief
    (`AddOrder` 0x4FF420; the partner is `OrderTarget`); the partner's obeyed plan (`SubStatePerformOrderCreature` 0x5062F0)
    is (its belief about the asker, the same, null) and its first sub-action keeps the asker's belief pointer, which is
    never one of the partner's. Ours: `CreatureMindSystem::NoteAttentionOf`, called by `ComeAcross` for a creature it
    knows, with `creature_mind::AgendaUseOf` (the plan's parts by `creature_learning::PlanActivity`, a plan naming
    nothing acting on the creature itself; a step's things from its object, hands, movement, cast and gaze) and
    `creature_friendship::AgendaUses`. Ours counts an agenda run with no plan of the planner as no agenda, and a step
    naming two things as naming both.
  The belief constructor 0x4D7810 sets +0x3C to 0.
  Ours: `CreatureMindSystem::StirSourcesOnSighting`, called by `ComeAcross` for a thing it knows, with the pure rules in
  `creature_object_beliefs` (`SeeingAgainStirs`, `InListOfWholeThings`, `SightingStirsSources`, `UsefulEnoughToStir`,
  `Belief::sourcesTurn`) and `creature_desires::DesireOfSource`. The turn is `game_clock::Turn()`. The usefulness is
  `ActivityUsefulness`: the goal tree after the original's tests of 0x4E9900, as [the goal tree's
  tests](#the-mind-and-its-file) have it (`mind_detail::GoalUsefulnessOf`). The desire of a source is the first
  desire that grows from it (raffclar's `DesireOfSource`), as the source table's +0x10 is filled at run time (0 in the
  file image) and our info layout of it is 0x94 bytes, not 0xA4. Ported from raffclar PR #518 (5fc9122a8), behaviour from the exe; the beliefs359 plan's B2.
- The creature mind panel has a Beliefs readout (counts per kind, the sweep's ring and cells left, and the sources that
  sightings stir).

### Reactions to another creature, a flying thing and the hand in openblack

Ported from raffclar PR #432 (692fdd9cd) with the slice of his #417 (9bb3a2a64) creature reaction setups for the three
kinds, unverified against v1.42. His reaction system is not taken: the rules are in our `creature_reaction_rules`
(his `creature_reaction`) and run by our handler (`CreatureReactions.cpp`).

- **Who is free to react** (`IsAvailableForReaction`, the original `Creature::IsAvailableForReaction` 0x4F2820, xref
  note #495): available, reactions on (+0x1060, `CreatureReactionsOff`, set by `CREATURE_REACTION` 281), not under a
  script's control (+0x24 bit 0x400), not planning to fight nor its opponent (mind +0xF60 == 0x15, for itself and for
  +0x1BE8), not fighting, not out cold, a mimic only above priority 150, and not carrying out an order (mind +0x1C14,
  the agenda's obeying flag, `CreatureMindState::commanded`) unless the leash controls it (+0x380, `CreatureLeash::control`
  not Idle). raffclar's #633 gates on a "forced plan" mark of his own, which every forced plan but a few sets; the exe
  reads the obeying flag, which only the callers that set it after their forced plan set
  ([the mind's obeying flag](leash.md#tying-the-leash-with-the-hand)), so ours is kept (2026-11-03,
  `Availability::orderedByPlayer`).
  Modelled since: +0x24 bit 0x10 (the locked select), +0x384, +0x10AC, +0x10B0, mind +0x1C10 and +0x10F4
  (`creature_reaction_rules::Availability`); bit 0x80 is never set on a creature and the dance editor is not in play
  ([mimicry](mimicry.md)). The other creature whose fight plan counts is its joint action's partner (mind +0x1BE8,
  `components::CreaturePartner`), which the fight agenda's partner request (REQUEST_PARTNER 2, `FightCreature`) makes
  before the fight starts, as the original (`Availability::partnerPlansFight`; test
  `CreatureReactionHandlerTest.OneWhosePartnerPlansAFightTakesNothingUp`; until 2026-11-21 openblack read the fight
  system's opponent, which is only set once the duel starts). The same
  test gates the catch (vt+0x984 from 0x47C98E), so a scripted creature no longer catches either, unless a desire is
  made dominant ([the catch](hits-and-catch.md#the-catch)).
- **Another creature (6):** urgency 255 once due a look over: not its own reaction, the other is a creature and still
  there, it has no opponent, no partner in a joint action (mind +0x1BE8, 0x4F2C1B) and its plan does not act on that creature already, and it never looked it over or not for
  more than `GCreatureInfo::inspectCreatureSeconds` (+0x2CC) of turns. Weighing a new reaction notes the turn as it
  weighs it, as his does; the reaction it already follows is weighed again without. Taken up, it plans
  `InspectCreature` (go near at four heights, face 0.1 s, watch 5 s plus up to 10 s, curious) when the other is of some
  use to act on for curiosity (`ObjectToActOnUsefulness`: what it has learnt of acting on such things times
  `DistancePriority` times the desire's `ActOnFactor`, nothing outside its kept area but a temple part for hanging
  around at home; see [plans-and-needs.md](plans-and-needs.md#the-plans-priority)). Every creature makes this
  reaction as it is made (`CreatureArchetype::Create`, through `effects::reactions::CreateReactionBeforeFiling`: its
  player's, not started, spread over 55 m from where it stands before it is filed in its cell, so it does not reach
  itself), 2026-10-20.
- **A flying thing (9):** the table's urgency when its player is human, it is past 899 turns after the last flying
  thing it took up (`CreatureReaction::sawFlying`), not catching, the thing was thrown from a hand and is still really
  in the air (`ecs::ActuallyInTheAir`, shared with the villagers), and it sees it; another player's only on a draw of 0
  to 2 of 100, unless that player is allied to the creature's (`ReactToFlyingObjectPriority` 0x4F34DA,
  `creature_reaction_rules::IsOthersPlayer`), when no draw is made. Taken up, it notes the turn; still up, it points at it 2 s half the time, amazed, then watches it while
  it flies, two seconds and a draw of up to two more each turn; one already down is not kept.
- **The hand picking something up (16):** three times the table's urgency, cut to a byte, for its own player's hand
  holding something; taken up, it watches the hand (LookAtHand) for a minute and up to another, at most five seconds
  once still. Our hand makes no such reaction yet, so it is not reached.
- **The hand using a totem (17) and putting things in a storage pit (22):** the table's urgency for a creature whose
  player the computer does not play (none for the neutral player's), the totem's only when it sees the totem; taken up
  it comes across the thing, the totem's makes it look at the totem (ExamineByLooking), and it watches the totem's or the
  storage pit's skill (`WatchSkill`). Our hand makes both reactions (`VillageTotemSystem::FriendlyStartLockedSelect`,
  `take_resource::StoragePit`). Since 2026-10-29.
- **LookAtHand (8)** is the original's single watch (`ConstructSubActionsForLookAtHand` 0x49BA10), from
  raffclar's PR #513.
- Testbed: `creature.inspect_creature` (shows nothing until the creature reaction is made) and
  `creature.look_at_flying`. The creature mind panel has a Reactions node with a "Reactions off" switch.

### Beliefs about other creatures and buildings in openblack

Ported from raffclar's creature beliefs rest work, unverified against v1.42. `mind_detail::BeliefOf` gives another
creature the miracles it knows (`creature_tree::SpellKnowledgeValue`), the object type of the thing it carries
(`CarryingValue`, 29 for nothing; [above](#the-attributes-a-belief-reads)) and the desire shown by the action it carries out now
(`DominantDesireValue` on the action table's `shownDesire`, memory 0xC4 above): the original reads the mind's current
action (+0xF60, 0x4D3C11), its plan's while one runs, the idle activity's own row during an idle activity, and 0 once a
plan has ended (`StopWhatIAmDoing` → `CreatureAgenda::Clear` 0x475A86). Ours: `mind_detail::HeldPlan`'s action, none
giving 0; it no longer falls back to the last plan's action. A villager or a building is alive above a fifth of its life (`LifeValue`), and a building
says whether it is built (`BeingBuiltValue`). The caps (40, 42, 44) are his reading. As an action completes, the
creature's attitude to the creature the plan acted on moves by `creatureNicenessChange`, to itself for an action on no
thing (the completion in `CreatureMindLearning.cpp`, through `mind.leash.attitudes`).

Not taken from his work: choosing the thing to use from the beliefs, newest first, and testing the kept area against
where the creature believes a thing is (our beliefs keep no place); his inspector queries.
- **The hand during a creature's fight** (since 2026-10-29): While its player watches its creature's fight (the
  interface's fight state 0x10, see "Held by the hand" above) an empty hand's presses go to the fight (sub_5D4AC0), so
  it cannot take hold of the creature; openblack's hand has that state since
  ([the player's presses](fights.md#the-players-presses)).

### Test hooks

- The testbed's `mind.go_to_hand`, `mind.point_at_hand`, `mind.follow_player`, `mind.go_to_middle_of_screen`,
  `mind.be_cross`, `mind.show_how_nice`, `mind.pray_to_player`, `mind.be_silly` and `mind.throw_at_camera` give the
  actions through a script's CREATURE_DO_ACTION (the last with a toy ball); showing the player a thing is never run in
  the original and has no scene (2026-11-08).
- The debug spawner reports sightings to `SeeSkill` and `SeeMiracle`, the only path for a skill today.
- Debug > Consciences > Creature help (closed by default): the switch, the last 16 messages told, the player's
  creature's waiting messages and hand-over reading, and a button that raises any kind of message.
- Testbed `advisors.creature_help`: a grown-up tiger shown the fireball every six seconds, 38 times (nearly learnt at
  the 21st, learnt at the 27th, told again a minute later).
- `CreatureFrightening.OnlyFearListsRunningAwayFromAnObject` (skips without the game's data).

### Matched, moved from Pending

- **The other players' cameras** ([The attention its god pays it](#the-attention-its-god-pays-it)): a computer
  player's creature is looked at by its own god's camera (`ecs::god_camera::Of`: where its interface reports it, towards
  the focus its citadel set, kept after the citadel goes), and learning's "seen" asks the same camera, as the original. (done: a3117dfef4)
- **The thing a creature holds is at the creature's place** (read 2026-11-14, v1.42 0x472F42..0x472F62, bw1-decomp
  `Creature.cpp:205`): `Creature::ProcessState` copies the creature's `Pos` (12 bytes, the altitude too) into
  `physical->ObjectCarried`'s `Pos` every turn, before `Creature::Look` (0x4733A9) and before the body's move
  (`UpdateTime` 0x473939); while held, nothing else writes the held thing's `Pos` (the hand's position is written only
  as it lets go, bw1-decomp `Creature3D.cpp:5851` and `:6036`; drawing follows the hand through the
  linked 3D object; `Villager::InHand` does nothing). So at `Look` a held thing's `IsMoving` compares the creature's
  place this turn with its `coords`: for a living (still processed by `Living::ProcessLiving`, which writes `coords`
  each turn) the held `Pos` before this turn's copy, so the creature's place last turn, or the living's own place on
  its first held turn, whatever the order of the two in the livings' list; for any other object the place it was last
  put (it has no writer while held). The order is settled. openblack (2026-11-29, raffclar's held-place fix refitted):
  as each creature's turn starts, before its leash and its mind, the thing it holds takes the creature's place, its
  own turn kept (`CreatureObjectActionSystem::StartCreatureTurn` / `FollowHolder`); taken or caught, it stays where it
  was until then and is only drawn in the palm (`PhysicsDrawPose`); a put-down, toss or throw gives it the palm's
  place as it lets go (tests `CreatureObjectActionSystemTest.WhatIsHeldTakesTheCreaturesPlaceAsEachOfItsTurnsStartsAndKeepsItsOwnTurn`,
  `...TakenHoldOfAndLetGoOfThingsAreDrawnAtOnceWhereTheyAre`). A held villager's own place before it was taken is kept as the look's `coords` on its first held turn (read
  2026-12-09): it stays in the livings' list, whose start of its turn (`BeginLivingTurn`, `DrawPosition::turnStart`) is
  written at its place in the list before or after its holder's, as `Living::ProcessLiving` writes `coords`, and
  `villager_teleport::IsMoving` compares the place with it. A creature held by a creature is placed at the grasp point by
  the holder's turn pose, as the original's `UpdateTime` places it after the copy ([pose-and-animation.md](pose-and-animation.md#which-pose-each-reader-takes)). (done: ecc8e7ecaa)

## Pending

- **Creature help, the prompts' flags** [V]: the 12 prompts known are creature +0x198 + 4·i in the order of
  `creature_help::Prompt` (the told turns at +0x1C8 + 4·i): `Creature::UpdateHelp` walks them from 0x4C9EF8 with the
  condition table at 0xC82858 (16 bytes a row) and sends help type 0x1C (Tutorial) with the prompt's index. The leash's
  thing order (`Creature::ForceActOnObject`) sets +0x1C0, Drink, before it forces Hunger's action 0x9B (0x4C6134..0x4C615B;
  raffclar's vanilla bug 94: a fishing order marks the drink prompt, not a fishing one). The ground order
  (`ForceActOnMapCoord`) sets +0x19C Run (0x4C6FDB), +0x1B4 DropAtFeet (0x4C6C01) and +0x1C0 Drink (0x4C6DDC) on its
  paths. openblack's point order marks Run (sent again so that it runs) and Drink (sent to drink from the sea)
  through `CreatureHelpSystemInterface::PromptKnown` ([the leash](leash.md#openblack)); the thing order's drink mark
  at a fish farm and the select prompt's are not marked; porting those two marks settles it.
- **Creature help**: the stage messages are raised as the original raises them when a mind is loaded into a creature
  (a mind swap, a creature made from a mind file); the first stage's raise on a network packet is not ported (online); the leash's ground and thing orders tell what it wants (`CurrentDesire`, beyond 40 of the point) and why it can't
  get there (`FailureExplanation`, `k_Inaccessible`; `LeashSystem::ActOnPoint`), but mark no prompt known (above); `Decide` does not read each kind's help level (as in raffclar's port); where the original
  runs the help's turn is not settled (the creature help's source in the decompilation is empty, and only its
  constructors are known).
- **A lost thing**: the per-desire plans
  are not zeroed (ours drops a kept plan whose thing is gone when it next plans).
- **Sent to act** ([The attention its god pays it](#the-attention-its-god-pays-it)): the counter is zeroed wherever
  openblack's leash acts (`ActOn`), whose own tests are still `ForceActOnObject`'s queued fix
  ([the leash's Pending](leash.md#pending)); sent to a point of the land (`ForceActOnMapCoord`, 0x4C6B11) it is
  zeroed on the walk and, through `ActOn`, on a field; the orders with something held (the put-down and the throw)
  zero nothing, as the original's; the sea's and sleep's orders are ported (`PointOrder::DrinkFromSea`, `PointOrder::Sleep`); whether they zero it is not compared ([Sent to a point of the land](leash.md#sent-to-a-point-of-the-land)).
- **The attention counters across a land change**: the original's `CreatureAttitudeToPlayer` constructor 0x4C8130
  (from the `CreatureMental` constructor, 0x4D23BE) zeroes +0x18C48..+0x18C54; whether a land change makes the mind
  again or keeps it is not read here. openblack keeps them with `CreatureMindState`.
- **Saving a mind**: the `ScriptCreatureCurse` record (`Init`, `ResolveLoad` 0x6F61E0) is not ported; its port
  settles it (the cursed size's multiply by 0x3D888889, 0x4E8F00, is ported: `creature_morph::k_SizePerHeight`, d4de0628c2).
- **Learning by watching**:
  - the turn: the original compares the game's turn (`g_game`+0x205A40); openblack times the miracle sightings by it
    since 2026-11-14 (`game_clock::Turn()`), the skill sightings still by the mind's own (`mind.turn`), and their
    whole seconds as a float quotient where the original divides `(turn − first)` by `1000 div` the ms per turn;
  - the meter (`fn_0047CDA0`): queued as a fix;
  - the sightings from the game (the six callers of `ConsiderLearningAction`, read): the miracle reactions, a deed
    done with a miracle, the hand's totem and storage pit reactions and a villager seen again report theirs (see
    above); a given one-shot globe reports its miracle when the creature casts it, only once the cast is a valid plan
    (`CreaturePlan::IsValid` 0x4F12E0 at 0x50A4D6 before `ConsiderLearningAction` at 0x50A4EC;
    `CreatureMindSystem::UseGift`, `creature_giving::GlobeCastIsPlan`);
  - the species' multiplier is a 17-row table equal to `info.dat`'s column (checked), not read from the info;
  - the mind file's known list: that it is `ActionsKnownAbout` is 🔍 inferred (`SaveMind` 0x4E7820's list writer not
    read);
  - the scroll's text id: which magic rows have text id 0 is not read; openblack's scroll lists every known-about row
    from 1.
- **What a creature looks at**:
  - the look point: ground altitude at the quantised x, z plus `GetHeight` vt+0x42C for every kind (`fn_004D1BB0`,
    0x4D05F1); queued as a fix; which object stands for "the temple" there is not read;
  - the candidates: every object in the scanned cells, Fixed 0.25 (the loose statics, MobileStatic 0.4 and toys 0.9, are
    offered since 2026-11-19), behind
    fn_004774F0(pos, 6), linked into the cells (fn_004D0A20) and not UNAVAILABLE (+0xA & 1); queued as a fix. Whether a
    held object stays linked into its cell is not traced;
  - the look class of CitadelDove (18) and CitadelBat (19): no class or vtable exists in the symbols; they are never
    made, so openblack's 0.7 is reached by nothing.
- **What frightens a creature**:
  - `IsObjectSuitableForDesire`'s failed-belief gate (`fn_004D8E10`) and kept-area gate (`fn_0047CD20`): queued as
    fixes;
  - a spell as a Fear candidate: every caller of 0x4E3730 takes a belief, so a spell needs one; which of the 129
    `AddBeliefAboutObject` 0x4D7BD0 sites gives a spell is still open: by name the candidates are
    ShowFriendDestructiveSpell (0x4A70FC, 0x4A7181), ShowFriendCreationSpell (0x4A77C4, 0x4A7C9C), StealSpell
    (0x4B90A1), `MimicPlayer` 0x4E0E36, `CastSpellOnObject` 0x4F7B5D and `ForceActionCastSpellOnObject` 0x4F8883; the
    object type at each is not read;
  - CitadelBat (19): no class is known, so whether it frightens is unknown; it is never made;
  - slot 22 of `CreateAttributeArray` built with the dominant-desire vtable (see the OnFire belief above).
- **The player's feedback**: the kept slot's other writers (the needs sign, the leash, a one-off spell seed, the cast in waiting)
  and its clearing when its belief is deleted; the tooltip of a slight touch; the stroke repeat's creature flag
  +0x10E8, its associated-object belief and its `CanCreatureCurrentlyPerformAction`; the other ways a context is marked
  seen (a step's end).
- **The player's attention**: showing a thing puts it down plainly, not with the put-down clip; pointing at the hand
  points at the ground under it for the usual while (the point's height and time are not read); watching the player ends
  at once, as openblack has no fifteen-second wait for orders after a leash order to a place.
- **The innate personality and the previous actions**: drawn as the creature is made, as the original's (the nine innate values, then a number below 120 for each previous action; `creature_creation::Make`, since 41185892ef); their readers are not all ported (see
  [Random streams](../engine/random.md#random-streams)).
- **The plan's things met by the sweep** ([the original](#the-plans-things-met-by-the-sweep)): not ported. Since
  2026-11-19 a belief keeps where its thing was last seen (`creature_object_beliefs::Belief::place`), read only by
  the run from a thing, whose row has the flag off (file +0xB0 of row 16 is 0), so the correction never runs for it;
  every other reader takes the thing's own position, which is what the original's belief holds right after this
  correction, and not before. The four flags come with the other readers of the place.
- **The last moving thing seen**: the save loader (`GameOSFile::LoadInstance`, which builds things with the zeroing
  constructor and reads the saved coords; openblack puts a loaded thing where it is loaded) was not traced. A store to
  +0x2C through a register that the scan's patterns miss (no read of +0x14 beside it) would not have been found.
- **A held animal's place at the look**: which place a held animal's look compares on its first held turn (its turn start, as a held villager's) is not read; a read of the animal's turn in the livings' list settles it ([the thing a creature holds](#matched-moved-from-pending)).
- **The things it has come across**: only the sweep and the held thing come across things; the other "seen again"
  callers of `AddBeliefAboutObject` 0x4D7BD0 (agendas, reactions, catching, leash, mimicry) come with their ports; the
  perception flag (mind +0x20CEC) (`debug.IsLooking`) is ours since 2026-11-22 (`IdleMind::lookingOff`: off at a StopLooking step, on at a new agenda or the end of one, gating the eyes' sweep, as `StopWhatIAmDoing` and `Creature::Look`'s gate); a tree is believed in as part of its forest since 2026-11-23.
- **Reactions to another creature, a flying thing and the hand**: the hand's pick-up reaction
  (`GInterface::PlaceObjectInMagicHand` 0x5DA7DD) is not made, so the last is not reached (every creature's own
  reaction at its making, `Creature::Initialise` 0x47448F, radius 55, is made); for a creature taking kind 6, which turns the
  original uses (ours: the creature's own of the table) is not determined; the watch of another creature does not yet
  drop to act on a desire it finds (his TODO).
  On its way: a flying thing's reaction leaves out only a creature of a computer player (player type 2), as the
  original; ours accepts only a human player's (type 1, `CreatureReactions.cpp`). They differ only for a player of
  the third type, whether such a player exists to be checked first.
- **The plays with a held thing**: on its way: the plays counted by object type as a creature holds a thing up to its
  player are kept in the learning's count that the mind file saves and loads (ours count them apart, in memory only),
  with the hold's own agenda ([plans and needs](plans-and-needs.md#pending)).
