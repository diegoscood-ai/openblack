# Conflicts with raffclar's tree

## Summary

Where raffclar's tree and ours do the same job differently, or a piece of his is taken in part, the choice made and
why ("Taking pieces from raffclar": the version that matches the original wins, ours when that cannot be told). His
deliberate deviations that are taken are listed on [Deliberate deviations](../project/deviations.md).

## Choices

| Area | His | Ours | Why |
|---|---|---|---|
| Particles: the effects a thing's draw steps (2026-11-20) | They step at most 60 times a second, each step taking all the game time since the last (`Common/FramePace`, through `particles::drawn_steps::StepTime`, `StepSeconds` and `TurnStepSeconds`), as the original's frames were held to the screen's refresh | His `DrawOrder` and `LeftOut` are taken (`src/Particles/DrawnEffectSteps.h`); the effects step in every frame that draws their thing, by that frame's game time | The original steps them in every drawn frame (its draws call the step with the frame's game time); his pace is a deliberate deviation, not taken |
| Temple: the miracles being cast on the pool's map (2026-11-21) | `TempleMapSpells` (`src/3D/TempleMapSpells.h`, his ac5bb2962 and 25ecfa578): every frame the miracle-activity button is on, each spell with a seed is shown, a new one unturned; with the button off the seeds and their holder effects are cleared, so they start again unturned when it comes back on; the seeds turn by `magic::visuals::TurnSeed`, and the holder effects play in the temple through his particle rules | `TempleInterior::CreateMapSpells` / `UpdateMapSpells`: the graphics are made once on entry, as `WorldRoom::InitEngine` does with `CreateWorldMapSpells`, the button only gates the draw (`DrawAdditional`), so a seed keeps its turn while hidden; each draw is the gesture icons' draw-now step (`magic::gestures::StepIconSeed`, pinned to the oracle) at a tenth of the size, through the map position's land-height round trip; no holder effects yet (our temple pass draws no particle effects) | Ours matches the original's lifecycle and rounding (bw1-decomp `WorldRoom.cpp`, `CreateWorldMapSpells`, `DrawWorldMapSpells`); his holder-effect part (`TempleMapSpells::Effects`) is the piece to take once the temple pass draws particle effects ([pending](../interface/temple-interior.md#pending)) |
| Temple: the challenge pictures' files (2026-11-24) | d0751948c (PR #901): his `ChallengePictureStore` in `SaveGameSystem`, written on the save writer's thread, his room (`TempleChallengeRoom`) drawn from the store's cells, the save's copy as a step of his own, and his `DedicatedServer` wiring | his `ChallengePictureFiles` component and tests taken whole; the store kept in our `SaveGameSystem`, written at once through its file system; our `TempleChallengePictures` kept, the record's pictures set from the files' decoded cells as the picture is taken and after a load (`challenge_pictures::ShowFromFiles`, `Refresh`); our save's existing copy of the Current files kept; the server part left out | ours is what the other pieces of our tree use (the room, the save steps); what the files hold and when is his, the original's (read 2026-11-24: `fn_00784690`, `SaveTextureCitadel`, `CopyChallengeFiles`); online is parked |
| Creature mind: a god's order, commanded (2026-11-27) | His god's order, refitted into ours (08615bdd97): the plan it forces is commanded and marked as forced by its player's action, so carried out to its end it still counts for its desire | Commanded only, not marked: the plan counts for no desire | The original's completion counts a plan unless it is commanded and not forced by its player's action (`Creature::UpdateOnCompletion` 0x475D30), but nothing in the frozen exe ever sets that flag: every access, by name and at its offset (mind +0x1C18), clears it (`Creature::Initialise`, `FinishActionUnsuccessfully`, `StopWhatIAmDoing`, `CreatureAgenda::Clear`, `ConsiderDecision`). Ours matches the original ([plans-and-needs.md](../creature/plans-and-needs.md), "Which completed plans count", with the commanded-completion change) |
| Creature fights: what a creature stops as a fight starts (2026-12-05) | `StopWhatItDoes` (his CreatureFightSystem.cpp): the walk slows to a stand, a loop of the body goes to its end and an action it plays goes on, the hands' plan stops and it keeps what it holds | Before, `StopForTheFight` stood the walk, cleared the body's action and dropped what was held at once; since 2026-12-05 the walk brakes, the hands' action is cancelled keeping hold, a point stops, a dance or static action goes to its finish and an action played once plays on | His matches the original's: the fight plan forced on it (`ForceActivityAndForceAction` → `FinishActionUnsuccessfully` → `StopWhatIAmDoing`, bw1-decomp Creature.cpp:1243) keeps the carried thing (it only forgets it when the hand no longer holds it), and `LH3DCreature::EndAnyActions(1, 1)` (Creature3D.cpp:6853) ends a dance, a fight, a static action and a point and calls `StopMoving`, the individual action left to play; the fight plan's steps lay no drop (`ConstructSubActionsForFight`, CreatureAction.cpp:669). Ours refitted to the same, his code not taken |
| Common: the worker pools (2026-12-16) | `WorkerPools` (`src/Common/WorkerPools.h`, `Locator::workerPools`): on the desktop each pool `Make()` gives has threads of its own (`SharedThreadCount` none), the pools share one set only in the browser; a pool's threads `DefaultThreadCount` = the cores less two, at most 6; with no service a desktop pool has threads of its own; his workers run at the game thread's priority (`ThreadPriority`) | His `WorkerPool`, `WorkerThreads` and `WorkerPools` taken as his files refitted (his 04b43cfbf): every pool shares the one set of threads on every platform, so the walk's and the renderer's pools together never run more than the rule; the thread rule is ours (`OPENBLACK_WALK_THREADS`, else the cores less two, at most 8, the calling thread counted); with no service a pool is the calling thread alone; no thread priority (his `ThreadPriority` is not in our tree) | No oversubscription with more than one pool on the desktop; ours was the walk's rule already measured; a test's own locator stays single-threaded and so the same every run. His browser budget (`WebThreadBudget`) is left out with the browser build |
| Rendering: the far villager's stand-in (2026-12-17) | His far blob and smudge (019389e21): `ground_blobs::Far`, the smudge's 0.3 / 3 / 0.8 / 150, its size from the first villager seen that far, drawn from his RenderingSystem's far villagers list | His far blob and smudge's numbers taken (each read in the exe: 0x8C2C50, TRANS_TO_ADD, 0xC37ECC..0xC37ED4, 0x8C4A04, 0xC37E9C); the smudge drawn as our billboard sprite (mode A, `billboard::SpriteQuad`) with the smoke material, from the renderer's own far list (`Renderer::BuildRowDetail`) | The sprite is the original's LH3DSprite; our sprite path is the faithful one |
| Rendering: the distance bands (2026-12-17) | `graphics::mesh_detail` (his MeshDetail, a8b324720) with his RenderingSystem rows choosing each instance's mesh, at every detail level, his "maximum detail" option and the whole land fading by its size | His module taken whole for the bands' rule (the same order of products as the exe's (importance + 1) × r × detail, the exe's 5 and band factors); our renderer chooses each row's mesh or level at draw time at level 6 only, with no row or layout change (`Renderer::BuildRowDetail`); his "maximum detail" option and whole-land fading not taken; his part-level rule for parts naming no level unmarked (1c27f8134) not taken until read in the exe; the view depth is along the camera's forward where the exe takes the clipping matrix's z | The user's choice of 2026-12-17 is a level 6 graded far drawing on top of the patched exe; drawing only, so the logic stays the exe's |
| Animals: a prey in the hand (2026-12-13) | His AnimalSystem takes nothing in the hand as reachable prey, whatever it is (`InHand` in the prey's reachable test) | `Reachable` (`src/ECS/AnimalPredators.cpp`): only a villager in the hand is out of reach; a living animal in the hand stays a hunter's prey | The original's: an animal's `IsReachable` (vtable +0x530) is `Object::IsReachable` 0x402560, which only asks `GameThing::IsAvailable` 0x401810 (not being deleted); only `Villager::IsReachable` 0x756460 and `Creature::IsReachable` 0x473F50 add more. Ours wins if his animal code is taken. See [hunting](../beings/animals.md) |
| Physics: a broken building's piece's time (2026-12-21) | His BuildingDamageSystem::ProcessTurn counts a piece's turns left down only while above 0 and removes it at 0, so a piece a saved game left at 0 goes at once and one below 0 never goes | `components::CountDownFragment` (`src/ECS/Components/Fragment.h`): one off every turn, wrapping, and the piece goes only on coming to exactly 0, so a saved 0 or below is kept | The original's: `Fragment::ProcessTimer` `dec dword [esi+0x98]` at 0x76EB0C then `jne` at 0x76EB12 (bw1-decomp ViscousLiquid.cpp, `--TimeToLive == 0`); the two agree in play, every piece starting at 100 turns a triangle or more. Ours wins if his pieces are taken. See [impacts](../physics/physics-impacts.md) |
| Creature mind: the source a lesson teaches the desire by (2026-12-21) | His LearnFromFeedback teaches every context's desire, by the source driving it most at feedback time (`DominantSource`) | `creature_learning::LearnContextDesireLesson` with the context's own `source` (the one that drove the desire as the plan was taken up); a context with none that says why teaches the desire nothing | The original's: `UpdateDesireFromLesson` 0x4E15A0 returns for a context source of 0x3D or more and otherwise moves that source's threshold; `CopyPlanToPreviousContext` 0x4F1600 keeps the dominant source of the time. Ours wins if his mind is taken. See [the mind](../creature/mind.md) |

## The whole thing a repeated or copied plan is about (2026-11-24)

raffclar's `CreatureMindSystem::WholeOfForcedPlan` (his CreatureMindFromHand.cpp, from his 664cbcc08: the whole thing a
shown thing is part of through `WholeOfShownThing`, else the nearest town when `DesireRules::aboutSomething`) and
openblack's rule for the stroke repeat and the copy of a deed (`CreatureMindSystem::BelongsTo`, else the nearest town
when `DesireRules::social`) do the same job; openblack's is kept, as it matches the original where they differ:

- the flag: his `aboutSomething` is the desire record's +0x20 (his `CreatureInitialDesireInfo` puts `sources` there
  first), which openblack reads as `searchesForGoal`; the original's repeat (`Creature::RepeatLastAction` 0x50A1F0, the
  read at 0x50A2E7 of `g_CreatureInitialDesireInfos` +0x30, 0x1C0 a desire) and its copy (bw1-decomp
  `CreatureMimic.cpp:231`, `GetInfo()[desire].Social`) test the +0x30 Social flag;
- a creature: his `WholeOfShownThing` gives a creature no whole thing (then the nearest town), where the original's
  `Creature::AddBeliefAboutAssociatedObject` 0x4D8BB0 returns the creature's own belief (bw1-decomp
  `CreatureMentalBelief.cpp`, `CREATURE_BELIEF_TYPE_CREATURE: return belief`).

His other callers of `WholeOfForcedPlan` (the leash's and the hand's forced plans) are not compared here.

## The test each desire asks of a thing it may act on (2026-11-24)

raffclar's `creature_activity::ThingSuits` (his `src/Creature/CreatureActivity.cpp`) is taken, with his `ThingFacts`
and his tests; the kind of a thing and its facts are read by openblack's own helpers (`mind_detail::DesireMayActOn`).
Where it differs from the original, the original wins:

- a totem: the original's `Totem` class (a town's totem building, `Abode::Create`'s `ABODE_TYPE_TOTEM` case, and
  `PuzzleTotem`) answers yes to `CanBeImpressedByCreature` 0x561500 and `CanBePlayedWithByCreature` 0x561510; his kinds
  have no totem, so it is a building there (impress no, play by its row). openblack adds `Thing::Totem`;
- a rock: the original's `Rock::CanBeAttackedByCreature` and `CanBePlayedWithByCreature` (through `MobileStatic`) hold
  for its subclasses `Bonfire`, `Fragment`, `DeadTree` and `FelledTree`; his kinds put a fragment with the statics.
  openblack counts a fragment a rock (`object_physics::IsRock`).

The tests are the desire table's +0x14 slot (0xC87864, read by `CreatureMental::IsObjectSuitableForDesire` 0x4E3730,
which lets anything for a desire with no test): desire 0 `CanBeImpressedByCreature`, 1 `CanBeHelpedByCreature`, 2
`CanBeAttackedByCreature`, 3 `CanBePlayedWithByCreature`, 5 `CanBeFrighteningToCreature`, 6 `CanBeInspectedByCreature`,
7 `CanBePoodUponByCreature`, 8 and 23 `CanBeSleptNextToByCreature`, 13 `CanBePickedUpByCreature`, 16, 31, 32 and 37
`CanBeBefriendedByCreature`, 34 `IsMushroom`.

## The double click's box (2026-12-05)

raffclar's `input::mouse_clicks::Clicks` pairs the window's presses itself and takes a second press as a double click
when |dx| < box / 2 and |dy| < box / 2 (1 pixel either way for Windows' 4 by 4 box, ReactOS's rule). Real clicks sent
through the system's input to a window of the double-click class show Windows' own box reaches from 2 pixels before
the first press to 1 pixel after it (`refs/story/evidence/double_click_box_1205`): a press 2 pixels left or up is a
double click there and not in his. Ours is kept: SDL's count and time, with the press kept in the row only inside that
box (`input::double_click::InsideBox`, [states.md](../hand/states.md#how-the-buttons-reach-the-interface)).

## The creature's pictures (2026-12-09)

raffclar's pictures for the creature's web page (his 0657310ff) were checked against bw1-decomp and the exe. His
rules are taken as they are: his score multiplies the age share by the plan's priority first, as the exe does
(bw1-decomp's C writes the action's worth first, which differs in the last bit). Two points differ from the original
and ours follows the original when it is wired: his five captions start empty where the original's start as help text 6498 once the temple's
creature room is made, and only his player's primary creature takes pictures where the original asks every
creature (only a creature looked at by its own player's camera passes, so in a game on one computer the two
agree while the player has one creature). See [the player's creature](../creature/players-creature.md#the-creatures-files).

- **The winning conditions' type** (2026-12-13): raffclar's `game_end::Condition` (his `GameEndRules.h`) and ours, `ecs::win_conditions::Type` (`src/ECS/WinConditions.h`), list the same fifteen conditions in the same order, the original's `WIN_CONDITION_TYPE` (bw1-decomp `src/Black/WinCondition.h`, WC_KILL_NUM_VILLAGERS 0 to WC_GROW_TREES 14; our template names are the exe's WC_ names in that order). Both match, so ours is kept (in the tree and tested) and his counting (`AddToCondition` and its feeders, his 20774dc48 and after) is taken onto it, his names mapped to ours (VillagersKilled to KillVillagers, TownsTakenOver to TakeOverTowns, BuildingsSmashedByPlayer/ByCreature to BuildingsPlayerSmashed/BuildingsCreatureSmashed, NewTownsBuilt to BuildCompleteNewTown, TreesGrown to GrowTrees, the others as named); his enum is not taken.
