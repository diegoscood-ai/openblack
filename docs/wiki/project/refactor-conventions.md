# Refactor conventions

## Summary

How openblack's code base is organised after the refactor, and how to add code that fits the project's conventions:
the goals, where each kind of state lives (components, Locator services, events, resource caches), the coding
conventions, the general rules for following raffclar's tree, and the exceptions that remain. The per-system decisions
taken while porting his code are on the six port-decision pages linked from
[Following raffclar's tree](#following-raffclars-tree). How much of the code base already follows these rules is in
[Progress counts](#progress-counts); the checks every change passes are in
[Testing and verifying a change](testing.md#summary), and how to write and run a testbed scenario is in
[Testbed scenarios](scenarios.md#summary). The debug windows, what each controls and where a new debug control goes,
are in [Debugging](debugging.md#windows).

## The original

These are openblack's conventions, not the original's. The one rule they take from the original is fidelity: the
behaviour and the visuals of the frozen v1.42 `runblack.exe` are reproduced exactly, with modern C++23 and a modern
BGFX renderer, and its design patterns are not copied ([How to read the pages](reading-the-wiki.md#how-to-read-the-pages)).
The addresses and decompiled names that explain a piece of code live in this wiki, never in the code
([Coding conventions](#coding-conventions-summary)).

## openblack

### Goals

- Reproduce Black & White's behaviour and visuals faithfully, with modern C++23 and a modern BGFX renderer. The design
  patterns of the original game are not copied.
- Keep game state out of globals and singletons, so that logic can be unit tested with fakes.
- Load every asset once, through the resource caches.

### Where state lives

| Kind of state | Where it goes | Example |
|---|---|---|
| Data that belongs to one entity | A component, i.e. a plain struct in `src/ECS/Components` | a villager's fire state, a town centre's belief symbols |
| World or game state shared by many systems | A Locator service | the map cells, the spell list, the weather |
| Anything loaded from a file | A resource cache entry, through a loader in `src/Resources/Loaders.cpp` | fonts, meshes, gesture templates, `info.dat` |
| Pure logic | A free function with no state | distance formulas, a meal's hunger |
| Debug and test-hook state | `Locator::debugHooks` | trace throttles, scripted shot lists |
| What the debug windows need of the `Game` object | Its host, `debug::gui::GameHost` (`src/Debug/GameHost.h`, a `TestbedHost` with more), which `Game` hands the debug GUI as it connects to the engine; there is no `Game` singleton | Load Island, the new player's box, the turn's wall clock readout |
| What only changes how a thing is drawn | Its draw-pose component, never its `Transform` (the state hash covers `Transform`) | `CreatureDrawPose::scale`, a creature drawn smaller in its temple's pen |
| A value the original reads from the player's profile | The profile system (`Locator::playerProfileSystem`); a run of the checks plays a profile made from the command line, so every check is the same | the profile's creature file (`--creature-file` in a check), its settings |
| Any other value the original keeps in its own settings | `EngineConfig` through `Locator::config`, set by a command-line option with a fixed default, so every run is the same | `--detail-level` |
| Work spread over worker threads | A pool of the system's own from `MakeWorkerPool()` (`src/Common/WorkerPools.h`, raffclar's `Locator::workerPools`), kept by the system; every pool the service makes shares its one set of threads, so the systems together never run more than the thread rule (`WorkerPool::DefaultThreadCount`, `OPENBLACK_WALK_THREADS`); a job writes only its own part, merged in the parts' order, so any count gives the same bytes; with no service (a test's own locator) a pool is the calling thread alone | the entity walk's second pass, the land light's texel rows |

- **A system's member that is really one entity's data** moves into a component on that entity, made when the state is
  first written and read through the const registry, so lands without such an entity get no new storage (the leash's
  last refusal `PlayerLeashRefusal` on the player's entity). The local player comes from `PlayerSystemInterface::GetLocalPlayer()`, not from the audio queries.

#### Services

A service has:

1. an interface in `src/ECS/Systems/<Name>Interface.h`, with `[[nodiscard]]` on the methods that return a value;
2. an implementation in `src/ECS/Systems/Implementations/<Name>.{h,cpp}`, included only under
   `LOCATOR_IMPLEMENTATIONS` (that is, by `Locator.cpp` and by tests that build their own locator);
3. a `using` line in `src/Locator.h`, and its emplace and reset in `src/Locator.cpp`.

Most interfaces (131 of the 161 slots') are in `src/ECS/Systems`; the others sit with their area, as upstream's do
(`3D/LandIslandInterface.h`, `Audio/AudioManagerInterface.h`, `Magic/MagicWorldInterface.h`). An implementation split
over several files (the hand's `Hand*.cpp`, the creature mind's `CreatureMind*.cpp`, the renderer's `Renderer*.cpp`)
defines `LOCATOR_IMPLEMENTATIONS` in each file to include its own system's header, and so does a system's world adapter
(`GameDynamicsWorld`, `GameBuildingDamageWorld`). The free-function modules his tree keeps in `Implementations/`
(`VillagerAnimate`, `VillagerReactions`, `VillagerPhysics` and the other `Villager*` helpers, `HandGrain`,
`HandSystemDetail`, `ObjectMeasures`) are not implementations of a slot: they have no guard and game code includes
them. Two slots are views onto another service rather than an implementation of their own: `gestureEvents` onto the
gesture system and `handGrabSystem` onto the hand system, where his tree has `GestureEventQueue` and `HandGrabSystem`.

Lifetime rules:

- **Order.** Services are emplaced in the order of today's initialisation and reset in the order of today's teardown.
  A service that entities use while they are destroyed is reset after the entity registry. The one exception, chosen
  on 2026-10-23, is raffclar's split of the start-up into four functions (raffclar/openblack#881: the simulation's
  core, the engine, the simulation and the client), which may move services to fit that order; each move is its own
  measured commit ([The start-up takes his split](#following-raffclars-tree)).
- **Keep what tests set up.** Services that replace a former global keep a fake that a test set up before the game was
  created (`if (!has_value())`).
- **Out of the script state.** A store that leaves the script state's per-module structs for a service of its own
  (the camera help, the camera zones, the camera's stack of modes `cameraStack`) is emplaced right after `scriptState`
  and reset beside it, so it is made and gone with the state it lived in, and `EmplaceTestServices` puts it in
  empty beside the script state.
- **Fail clearly.** Release builds have no `ENTT_ASSERT`, so code that reaches a missing service fails with a clear
  message instead of a null dereference.
- **Free functions.** Many existing free functions now forward to their service, so call sites did not have to change.
  New code may call the service directly.
- **A facade owns its state.** Where his tree has one service in front of a whole area, the state its free functions
  need belongs to that service, and there is no public slot per store. The free functions reach their store through
  the facade (`Locator::magicSystem::value().SpellStore()`), with the same clear message when it is missing. A test
  that puts in a fake of the facade gets real stores with it (`test::InertMagicSystem` owns them).
- **A player's state that outlives the land.** Data that belongs to a player is a component on the player's entity,
  even when it lasts the whole game, but a land's clear takes the entity with the registry. The player system keeps a
  copy while no entity carries it: his `PlayerSystemInterface::KeepForNextLand`, at the start of the land's clear
  (`Game::PrepareNewLand`), moves the component off the entity into that copy, and his `TakeUpKept`, which
  `PlayerArchetype` calls as it makes the next land's entity, gives it back, so there is only ever one copy.
  The entity's component is looked up through the const registry, so a land without that entity gets no new storage.
  The local player's `InterfaceAlignment` and `InfluenceCrossing` work this way
  (`magic::players::LocalInterfaceAlignment`, `LocalInfluenceCrossing`).

#### Events

One-way notifications that used to be setter hooks are plain structs in `src/ECS/Events`, published through
`Locator::events`, for example a villager's death, help text or decision steps. The event manager calls handlers at
once, so the order inside a turn is unchanged. A handler must not publish an event of the same type it is handling.
The folder is ours: eleven event headers and `Publish.h`. His tree has no `src/ECS/Events`; its one queue of events
is the gestures' (`GestureEventQueue`, behind `GestureEventsInterface`).

#### Resources

- Use `Locator::resources` and an `entt::hashed_string` id, and pass `.value()` to `Contains`.
- Files whose owners parse them themselves go to the **byte cache**. The owner parses from memory, through a span stream
  where needed.
- Do not read files with `std::ifstream` or `fopen` in game code. The only exceptions are user files (settings, saves,
  screenshots), crash logs and streaming audio or video.
- **Writing a file** the game later reads goes through the file system service too (`resources::WriteFile` in
  `src/Resources/CreatureFileWriter.h`, which opens it with `Stream::Mode::Write`), and the writer drops the cache's
  entry for that file, so that the next load through the cache reads what was written (`resources::SaveCreatureMind`,
  used when a land change saves the player's creature).
- A file that his tree reads into a **typed cache** gets that cache, with his manager, getter and id names, even where
  ours parses it out of the byte cache: the parse moves into his loader's `FromBufferTag`, unchanged, and the bytes
  still come through the byte cache. The physics materials are the first: `PhysicsMaterialsManager`,
  `GetPhysicsMaterials()`, `physics::k_MaterialsId`, with our reading of the file (`physics::ParseMaterials`).
  The hand demos follow (`HandDemoManager`, `GetHandDemos()`, by the name's hash), with our records
  (`hand_demo::ParseRecords`) rather than his `components/hnd` file.
  The clips' sounds too (`ClipSoundsManager`, `GetClipSounds()`, `audio::clip_sounds::k_TableId`), with our
  reading of SmallSounds.SAS (`audio::clip_sounds::Parse`) rather than his `components/sas`.
- **Camera zones:** his `camera_zones::CrossFence` (`Camera/CameraZones`) replaces our `InsideInclusion`, shown to
  give the same answers, bit for bit, on made-up fences (`CameraZones.TheCrossingIsTheOneItReplaced`). His other zone
  rules (the push back inside the fence, the height limits, the flights, the influence) come with the fence's
  behaviour row, once settled against the original.
  The zone files go into his `CameraZoneManager` (`GetCameraZones()`, by "camera/zones/<name>") with our reader
  (`player_camera::ReadZoneFile`) rather than his `components/exc`: his drops a file cut short, ours keeps what was read
  before the cut, closer to the original, which checks no read.
  The zones a script sets live in his `cameraZoneSystem` slot (`CameraZoneSystemInterface`: `SetZones`, `GetZones`,
  `GetFileName`, `ClearMap`, `ClearForScriptsRestart`), made once with the script state they lived in and cleared as
  the original clears them: with the last map (`ClearMap`, his `Reset`) and when the scripts restart. His fence's `FenceHit`, `GetForceField` and `GetFenceHits` come with its
  behaviour.

### Coding conventions (summary)

- **Comments:** plain English that describes behaviour. Never mention decompiled function names, Mac symbols, exe
  addresses or assembly; that detail belongs in this wiki.
- **Modern C++:**
  - `std::unique_ptr`, `std::shared_ptr` and value types; never raw `new`/`delete`;
  - a C library's handles held as `std::unique_ptr`s with deleters, declared in the order they are made so that
    they go in reverse (the OpenAL device, context and sources: `audio::device::DeviceHandles`, as his
    `AudioPlayer`);
  - `std::optional`, `std::span`, `std::array` and `enum class`;
  - `constexpr` constants named `k_PascalCase`;
  - designated initialisers.
- **Naming:** inclusive language (main/replica, allowlist/denylist).
- **Iteration order:** never walk a `std::unordered_map` or `std::unordered_set` where the order reaches game state
  (removals, events, random draws, entity creation, saves, the state hash, first-found choices): its order is the C++
  library's and differs across libraries and platforms. Use the original's own order where it is known, else an
  ordered container (`std::map`, a vector in a known order) or a sort by a total key. Lookups, counts and sums over
  a hash container are fine ([map cells](../engine/object-size-and-map-cells.md#the-cell-lists)).
- **Drawn poses:** what moves once a turn is drawn between turns from a draw-only component (`DrawPosition`,
  `PhysicsDrawPose`, `CreatureDrawPose`); the logic and the state hash read the Transform, except where the original's
  logic reads the matrix a villager's, an animal's or a creature's draw wrote: there the logic reads the one the last drawn
  frame left (`components::LastDrawnMatrix`, [Matrices and the Zoomer](../engine/matrices-and-zoomer.md#the-objects-own-placement-in-openblack)). An object's attached
  parts (eyes, hair, footprints, what it holds, the hand's touch) take the one matrix its body is drawn with
  (`ecs::DrawnModel` / `DrawnBodyModel`, which decides the drawn pose per row with const lookups and makes no storage),
  never a placement of their own from the Transform; what is sized apart from that matrix is scaled by the share the
  body is drawn at (`creature_pose::DrawnSizeShare`).
- **Rays from the screen:** the game's rays (the hand, the camera models, the gestures) start at the eye and are built
  from the camera's axes, field of view and aspect (`Camera::RayFromEye`), as the original's; `DeprojectScreenToWorld`
  starts about two near clips ahead and stays for the debug tools ([the mouse ray](../hand/animation-and-placement.md#the-mouse-ray)).

### Following raffclar's tree

raffclar's tree (`raffclar/openblack`, read through the local copy `repos\openblack-upstream`,
`refs/remotes/raffclar/master`) is the architecture base. Where both trees have the same thing, ours takes his layout
and names.

The goal (user, 2026-10-20) is to recreate the original game as fast as possible, behaving 1:1 apart from the
differences the user chooses, on his architecture. The two trees are not merged, and his tree is not imported as a
whole: only a piece of his that closes one of our open rows or systems, saves us work on one, or
fixes a fidelity difference is taken, by cherry-pick with his authorship (`-x`) or as his files refitted onto
our systems, and it is measured against the exe like any of our commits. This replaces the fixed target of 2026-10-11
(his `master` at `0222f9f5`, the [port audit](port-audit.md)) and the import of his newer master of 2026-10-17, which
are kept as history. The work stays on our tree, so that every step can be verified bit for bit:

- **Where both trees do the same job,** his version is taken only once it is shown to behave correctly, bit for
  bit, against ours (the same checks, or a test that pins the original's numbers). If it is not,
  ours stays, moved behind his names and interfaces.
- **Where only we have something,** ours is ported onto his architecture: his directory layout, names, Locator slot
  names, `<X>SystemInterface` / `Implementations/<X>System` pairs, and his test layout.
- **A system with a view** (his `LandSystemInterface` and `LandViewInterface`): the world's part of a job is the
  system, in its Locator slot (`landSystem`); the parts that belong to the game in front of the player are a view
  interface the game implements, handed to the system with `SetView`, and a `No<X>View` that does nothing stands in
  when there is none. Ours keeps his names with our members: the land change's three steps (`PrepareNewLand`,
  `ResetRegistryForNewLand`, `StartNewLand`, 2026-11-04), whose view gives the hand's camera icons, the scripts'
  restart and the game loop's turn clock.
- **Where only he has something,** it stays as he wrote it.
- **His pure modules into our draw** (2026-12-17, his `graphics::mesh_detail`): a module of pure functions of his is
  taken whole (trimmed of what we don't use), with his tests, and our own code calls it where our tree does the job
  (`Renderer::BuildRowDetail` chooses each row's band at draw time, where his `RenderingSystem` chooses it in its rows).
- A move or rename keeps behaviour identical, and is parked rather than forced if it cannot. A deliberate change of
  behaviour (taking his version of something, or a fix) is its own commit, measured and described.
- Ported systems are wired into the game as soon as they can be, at the point and with the trigger the original uses
  (user, 2026-10-14).

The general rules:

- **`Game::Run` takes his split:** `StartRun` (the first land and the start of the loop), `RunFrame` (one frame) and
  `EndRun`, with the loop's state in `Game::FrameLoop`; our restart for another profile and the `--scenarios` list play
  each run through them (`PlayRun`).
- **The start-up takes his split** (his #881, `1f95ba53d3`), refitted onto our services: `InitializeSimulationCore`,
  `InitializeEngine`, `InitializeSimulation` and `InitializeClient` (declared in `src/Locator.h`; `src/Locator.cpp`
  and, as his, `src/LocatorClient.cpp` for the window, the engine, the client and the game), with `InitializeGame` the
  last two. The game calls them one after another at its launch and at a new game
  (`Game::Initialize`, `Game::StartNewGame`); each takes our `StartKind`, so that a new game keeps what a process makes
  once. The services are made in today's order, but for those moved into the function his split gives them, each move
  its own measured commit whose message shows why it is safe. Where they are made now:
  - the core: the warnings logged once, the profiler, the events, the files and the random numbers (the random
    number manager and the game's own streams);
  - the engine: the renderer, the debug GUI and the audio, and the services made among them: the particles, the
    script state, the world's effects and weather, the physics, the atmosphere's start-up and the wave device;
  - the simulation: the script machine (the scripts' native functions and the VM), then the systems of the world;
  - the client: the input's action map (his `InitializePlayerInput`), the drawing of the world, then the editor and
    the films (his `InitializeOnlineAndTools`, without the online services).

  Our clock and the game's own state (`InitializeClock`, `InitializeGameState`) stay apart, made by the `Game` before
  any of the four, and so does the window (`InitializeWindow`, before the core); the player profiles
  (`InitializePlayerProfiles`) are made between the engine and the simulation, once the game path is known. His
  dedicated server's parts of the commit (the `noAudio` switch and its quiet audio) are not taken, nor his online
  services, which our tree does not have. The test is `test_start_up` (`SimulationCore`, `Client`).
- **Names follow his code where they say what they do, comments stay plain English.** Identifiers take his names,
  except the ones taken from the original game or unclear, which his own rules ask to be clear: those are renamed
  (2026-11-03: `gutils` to `game_math`, the `GUtils*` files and tests to `GameAngle`, `GameDistance` and
  `X87Precision`, `LHArcTan` to `AngleFromDelta`, the Scawen conversions to `GameAngleToPhysicsRadians` /
  `PhysicsRadiansToGameAngle` and `k_PhysicsAngleOffset`, `JustMapXZ` to `CellStep`, `ToFixedGUtils` to
  `MetresToFixedExact`; the table is in [Internals](internals.md#back-to-clear-names-2026-11-03)). The comment rule
  above is unchanged.

- **Where shared code lives:**
  - map coordinates in `src/3D/MapCoords.h` (`openblack::map_coords`);
  - angle and distance utilities in `src/Common/GameAngle.h` and `GameDistance.h` (`openblack::game_math`);
  - the particle effects in `src/Particles` (`openblack::particles`, the effect in `ParticleEffect.h`), and their
    random draws in `game_random::particles`; the particle-file component keeps `openblack::psys`, as his does;
  - the transparency sort in `src/Graphics/ZSort.h` (`graphics::zsort`);
  - the player's alignment in `components::Alignment`;
  - the influence components in `src/ECS/Components/Influence.h`.

- **Test files and suites take his names, the bodies stay ours** where they pin our functions:
  `test_alignment` (`Alignment`); the angle and distance tests are `test_game_angle` (`GameAngle`) and
  `test_game_distance` (`GameDistance`).
  `test_game_angles` stays ours: it pins `affine::ArcTanOctant`, `GetYAngle` and `WrapAngle`, which he has no
  test of. His `test/pack/test_pack_bank_info` is in the audio group, without his headers-only read case, which needs
  his `ReadFile` with unread blocks and `GetUnreadBlock`; ours does that with `ReadAudioHeaders`.

- **A field only the original has goes in its own component beside his.** His component stays as he wrote it; ours
  sits next to it on the same entity and is named for what it holds. The player's creature, the one the original keeps
  for each player, is `components::PlayerCreatureSlot` beside his `PlayerCreatures` list. A player without an entity
  has the same value kept by the service, as `PlayerMagic` is (`MagicWithoutEntity`).

- **A Locator slot takes his name together with his interface,** never alone. A slot renamed while it still holds our
  interface would let code ported from his tree compile against the wrong type.
  Today ours has 161 slots and his 157: 121 have the same name and the same interface in both, 40 are ours only (the
  `villager*` queries, `debugHooks`, `logOnce`, `modLoader` and others) and 36 his only (his online services, the
  workshop, the music mood and others). One slot is named differently: ours `saveGame`, his `saveGameSystem`. Both
  hold a `SaveGameSystemInterface`, but the two interfaces share only the name (ours: the slot folders, the world
  file and the save turns; his: save, load, the slots and the pictures), so by this rule ours keeps its slot name
  until his interface comes in ([Known gaps](#known-gaps)).

- **Debug windows** are `debug::gui::Window` classes listed under Debug > Windows, one file pair each, with their logic
  in a `<Window>Model.{h,cpp}` of pure functions that a test covers. A window that acts on the land overrides
  `TakesEvent`, so the game doesn't also get the click. A switch that must hold with the window closed is kept in
  `UpdateAlways`, and gives back what it changed when it is turned off. Closed with every switch off, a window reads and
  writes nothing. A window that shows a module's private state reads a copy of it, a `View` struct returned by a
  getter of that module (`atmos_banks::GetView`, for his Atmos tab on our banks), never the state itself, and the
  getter asks nothing that has a side effect. The copy itself is a template over the state
  (`atmos_banks::MakeView`), so a test checks every field on a fake state, without the module's data.

- **The conformance pass** brings each area to his shape after the renames: his interface in front of our code, state
  holders turned into behaviour behind their interface, per-entity data into components. Every step keeps the output
  identical. A step that cannot (an unordered walk that no ordered structure reproduces, entities where we have none)
  is parked, and the user decides whether to take his behaviour.

- **His pure value types run by our module where we lack his system:** when his feature sits in a system we don't
  have yet, his pure part comes in unchanged with its test (`Magic/TribalPowerSpin`, `test_tribal_power_spin`; at
  most an accessor our call sites need, said in the commit) and the module that already owns the job in our tree runs
  it, with the original's call sites. When his system's slot comes, the module goes behind it (the tribal power
  column: `magic::hand_fx` behind `miracleFxSystem`, below).

- **A reader comes before its use.** A file format's fields are taken from his tree first, with the tests that pin the
  bytes, while the code that reads them stays ours; the change of behaviour is its own commit later. The fields reach
  the game only through the resource loaders, so nothing of the running game changes until that commit.

- **Renames are scripted** (`git mv` plus a list of replacements), so that they can be re-run on a new tip instead of
  rebased.

- **A pure rule of his is taken as his text, and its call site is fitted to ours.** `creature_spells::ValuesToSave`
  (what a creature is saved as while miracles are on it) is his function unchanged; `CreatureMindSystem::SaveMind` calls
  it on our components, with our `creature::LocalPlayer()` in place of a hard-coded first player and our
  `creature_morph::k_HeightAtSizeOne` in place of a second copy of the height of a creature of size one. The rule over a
  land script's globals is a pure function (`mind_detail::CurseValuesToSave`, over "does this script run" and "this
  global's value"), tested with fakes; only the file-local adapter reads the script machine, named apart from the
  system's names so that an unqualified call cannot find something else. `ValuesToSave` came in with R09, ahead of the
  rest of R03: the R03 port leaves out its `ValuesToSave` and `SavedBody` hunks.

- **A field of the game's tables keeps his name and his reading when the original agrees.** The miracle table's
  `knownAtStart` (field +0x54, [Learning by watching](../creature/mind.md#learning-by-watching)) is the computer players'
  teaching filter: it makes nothing known, and a creature starts knowing no miracle (R02).

- **A pure module of his is taken with the original's edges.** `Creature/PerceivedDesires` keeps his names and
  functions; the add follows the original's compare order (a NaN becomes 0, which `std::clamp` would keep), the index is
  signed as the original's, and the look (`LookYaw`) is added; the 30-value rings wait for the mind save. The writers reach the mind
  through `CreatureMindSystemInterface::EmpathiseWithPlayer` / `EmpathiseWithTownDesire` (the original's two player
  functions), not through his `MagicSystem::Empathise`; the villagers' town needs keep our event, passed on by
  `creature_mimic::AddMimicEventHandlers` beside the deeds (R07a).

- **Pure rules ported ahead of their callers.** A port of his takes the pure code first (free functions in
  `src/<Area>/`, with their tests), and the system that calls it later. Until then the new kinds his step machines gain
  (a creature's cast and gesture steps, its sub-moves) are built by nothing, the new interface methods are virtuals with
  a default that does nothing, and the new component fields keep the value the game already behaves by, each with a
  comment saying so. The game's behaviour is unchanged because no agenda, system or script sets them: the proof is the
  code path, not a measurement. The switch over a step or movement kind still handles every new kind, so the build stays
  warning-free and the new kinds cannot be silently dropped once they are built. A fault his text has in a path nothing
  reaches yet is carried as he wrote it and written into the area's Pending, naming the commit it belongs to, rather
  than fixed inside the port: a change of behaviour is its own commit, and the original is read before it is made. What
  a port leaves out of a row of the plan (the fight interface's additions, when only the mind's are wanted) is said in
  the commit message and in the area's page, so the row that takes it can be found.

- **Model inverse square root:** our table-and-Newton inverse square root (the old `affine::InverseSquareRoot`) is his
  `game_math::ModelInverseSquareRoot` in `Common/ModelInverseSquareRoot`, his file as he wrote it, since the arithmetic is
  the same (the table with entry 0x40 = 0xFF, the exponent and mask, the order of the Newton step's products); it only
  reads the table with `at` where ours used `[]` on the same masked index. `affine::NormaliseRows` and the other
  callers take it from there. `game_math::InvSqrt`, the distance one, stays separate. He has no test of it; ours, with its
  golden values, stays in `test_damage_mesh_light`.

- **Pure rule files taken whole, ours applies them.** Where his tree has the rules of a mechanism as pure functions
  over a small value type and ours has the same rules over a component, his file is taken as it is and ours keeps its
  own functions as thin adapters: they copy the component's fields into his value type, call his rule, and write back
  what it changed. The call sites and the component stay as they are. First case: the prayer power of a running
  miracle (`Magic/SpellChants`, applied by `Magic/Core/Chants` to the Spell component, the creator behind a
  `SpellCasterInterface` made from the chant context) and of a worship site (`Magic/WorshipBattery`, applied by the
  end of the turn of `Worship/WorshipSite`). The two were shown to be the same rules by reading them side by side,
  and the tests that pinned our numbers now run through his functions. A call site in a file of another area
  changes only by the hunk agreed with that area's owner; the rest of his file stays unused (reached by his tests only)
  until its callers are ported or the owner agrees, and the commit says so. Where his rule differs from ours in a case
  the game does not reach yet, the adapter keeps ours (the spell point of a turn paid without a creator).

- **New-game choice:** his `Story/NewGameChoice.h` (the four answers, `TutorialSkip`, `SkipFor`, `AsksAtNewGame`,
  `ClampChoice` and the developers' `NewGameStart`) is taken as he wrote it, with his tests in
  `test/gui/test_new_game_choice.cpp`. His file is `test/gui/test_skip_box.cpp`, which also holds his SkipBox tests;
  those stay out, as our SkipBox is ours, so our file is named for what it covers and has its own CMake line.

- **Start-up screens:** his launch options `--pre-intro` and `--skip-logos`, as he wrote them, and his
  `Gui/StartupRules` and `Gui/LoadingScreenRules` with his tests. His `startup::Zoomer` is not taken: the logo still's
  fades run on our shared `Zoomer`, the port of the original's. His `Game::PlayStartupScreens` and the
  `Gui/LoadingScreen` it draws with are his names and layout over our parts: the films are read with our own decoder
  (`video::VideoFile`, `video::ReadStill` in `Video/StillPicture`, not his YUV planes and video overlay) through the
  full-screen player's 16-bit copy, and drawn in the player's 256-texel tiles (`video::PictureTiles`) on the
  interface canvas. Only the keys and mouse buttons are taken from the window's queue while they show; every other
  event, a close of the window included, is left for the game.
  His 16-bit copy and widening in `LoadingScreenRules` (`Rgb16`, `ToSixteenBit`, `ToRgba8`) are not kept: the
  blur reads the full-screen player's copy (`graphics::rgb16`), and his test of them is dropped. The loading screen's
  fonts, texts and button atlas come through the resource caches, as the interface's. His `Game::LoadMap(path, look)`
  is taken: a script's land change shows the "please wait" banner, every other load the tips screen.
  Ours (2026-10-15): `--skip-loading-screens` and the debug bar's Debug > Start-up and Loading > Loading screens
  switch (`EngineConfig::drawLoadingScreens`) draw no loading screen: the tip is still picked and the loading time
  still counts, so the lands load the same; the check runs pass it. Beside it, "Logos at start-up" shows whether this
  game played the logos (`--skip-logos`); it is not a switch, as they play only at start-up and no settings file keeps
  it.

#### The interfaces' shapes (the conformance pass)

The Locator slots with a counterpart in his tree take his names, with his interfaces and implementations (`time`,
`particleSystem`, `villageLightSystem`, `objectDrawListSystem`). Where a Locator slot holds an interface both trees
have, its methods take his shape, so that his code calls ours unchanged when it comes in:

- a method of ours that does the same job as one of his under another name takes his name;
- a method of the same name whose signature differs takes his, when our behaviour stays identical with it;
- his methods that we have no counterpart for stay out: they come with his behaviour, as his pull requests do;
- ours that he has no counterpart for keep their names;
- the bodies stay ours: only the names and the types move, each commit measured as identical;
- when the evidence that two methods do the same job is not conclusive, ours keeps its name; nothing is renamed for
  looking alike.

The creature's interfaces and the object draw list's slot are left for their own passes. What has taken his shape:

| Interface | Ours was | His, now ours | His pending pull requests touching the interface |
|---|---|---|---|
| `TimeSystemInterface` | `IsTurnScheduled` | `IsTurnDue` | 9 |
| `TimeSystemInterface` | `ResetLocalTimer` | `ResetTimerToTurn` | |
| `TimeSystemInterface` | `Start(bool)` | `StartGameClock(bool)` | |
| `TimeSystemInterface` | `UpdateRealClock` | `StartDraw` | |
| `TimeSystemInterface` | `uint32_t FrameRealMs()` | `std::chrono::milliseconds GetFrameRealTime()` | |
| `TimeSystemInterface` | `Set/GetFixedFrameTime` in milliseconds | in microseconds | |
| `LandIslandInterface` | `RebuildAltitudes` | `CommitAltitudeChanges` | 5 |
| `AudioManagerInterface` | `SoundExists()` | `IsInstalled() const` | 16 |
| `MagicWorldInterface` | `CanBeDestroyedBySpell(object)` | `CanBeDestroyedBySpell(object, spell)` | 8 |
| `DynamicsSystemInterface` | `IsFlying`, `ForEachEntry` | the same, `const` | 15 |
| `DynamicsSystemInterface` | `PushObject(object, pusher)` | `PushObject(object)` | |
| `LivingActionSystemInterface` | `uint32_t VillagerSetCurrentAndDestinationState` (1 when it went) | `bool`, whether it went | 11 |

Where both trees have the method under the same job but adopting his shape would change ours, ours stays, and an
import of his code that calls it has to be adapted:

| Interface | Ours, kept | His | Why ours stays |
|---|---|---|---|
| `LivingActionSystemInterface` | `uint32_t VillagerCallEntryState(action, row, final, next)` | `bool VillagerCallEntryState(action, index, src, dst)` | the entry's three answers are used: went, refused, and 0x23 (went, the entry set the states itself), which his `bool` loses; and the row entered is not in the villager's states yet, which his index cannot name |
| `LivingActionSystemInterface` | `uint32_t VillagerCallExitState(action, row, next)` | `bool VillagerCallExitState(action, index, next)` | his `true` means the exit refuses, ours `1` that it allows; and the exit is also asked of the final state, which is not always at an index |
| `LandIslandInterface` | `SetCellAltitude(cell, uint16_t)` | `SetCellAltitude(cell, uint8_t)` | the extended maps keep altitudes above 255 (the land editor's), which his byte would cut |
| `LandIslandInterface` | `GetCellMap()`, one texture | `GetCellColourMap()` and `GetLuminosityMap()` | ours keeps the colour and the luminosity in one texture the shaders read; his are two |
| `LandIslandInterface` | `GetBlockTexture()`, one island-wide texture or none | `GetBlockTextures()`, an array, one layer a block | another layout of the painted blocks |
| `LandIslandInterface` | `GetMaterialInfo()` | `GetMaterialTypes()` | ours carries each material's colour and its averaged texels besides its type |

The pairing of the 40 interfaces his pending pull requests touch most, with the evidence for each pair, is in the
local knowledge base (the conformance pass's notes); the pairs left for later are the ones whose callers are the
creature's, the ones the particles' rename from `psys` to `particles` brings by itself, and the ones whose signature
change moves a value (the physics' world-axis spin, a shake's seconds cut to milliseconds).

The decisions taken for each system are on the port-decision pages:

- [Engine and world](port-decisions-engine-world.md#summary): the renderer, physics, particles, the sky, the land and the weather.
- [Villagers, towns and animals](port-decisions-beings.md#summary).
- [The creature](port-decisions-creature.md#summary).
- [Magic](port-decisions-magic.md#summary).
- [Hand, camera and interface](port-decisions-hand-camera-interface.md#summary).
- [Audio, video and scripts](port-decisions-audio-video-scripts.md#summary).

### Member lists

A query that would walk every entity of a component to find those that belong to one thing (a town's villagers,
abodes and fields, a forest's trees, a reaction's villager followers) reads a member list instead
(`ecs::member_lists`, `src/ECS/MemberLists.{h,cpp}`): the same walk, filtered by the number a member is listed by,
kept in the walk's order and made again whenever that list's own change count in the registry moves
(`Registry::MemberChanges(list)`). The count moves on the component's construct, update and destroy signals, at a
registry reset, and at every write in place of the number a member is listed by, where the writer calls
`Registry::MembersChanged(list)` (each list's write sites are on its subject's page). A read then gives exactly what
the walk would, order included. Each list has its own count, so a change to one list leaves the others kept.
`OPENBLACK_MEMBER_LISTS_VERIFY=1` compares every read list with a fresh walk and logs a difference. Lists are read
on the logic thread only.

### What stays on purpose

Some state stays where it is, each with a comment that says why:

- a lazily read environment variable that never changes, kept as a `static const` local;
- a `std::once_flag` for a warning that is logged once (the game clock's); the other warnings logged once per process
  are kept by one service, `Locator::logOnce` (`LogOnceInterface`), through `log_once::First` and a fixed key;
- the physics bodies, which stay an ordered list owned by `DynamicsSystem`, because components would change the
  iteration order the simulation depends on;
- **a signal handler's state** (`Common/CrashHandler`: the handler's buffers, the crashing flag, the thread's own
  in-handler flag and, off Windows, the signal stack): technical exception, awaiting the user's approval (2026-11-03).
  The operating system and the C runtime call the crash hooks with no way to pass them anything, and they must work
  without the heap, a lock or any service, which may be what crashed;
- **a thread's own state, set by an RAII guard around its work** (`Graphics/UploadPacer`'s pacer of a loading thread,
  `Engine/GpuCommands`'s phase of the frame, both `thread_local`). A slot of the locator is the same for every
  thread, so no service can hold what each thread has its own of, and the texture uploads and GPU calls that read
  them are reached through many callers that do not carry an owner (reviewed 2026-11-03);
- **the particles' exit guard** (`Particles/ParticleExitGuard`): set by the destructor of a function-scope static,
  so that the carriers' and the clouds' destructors leave the registry and the storms' list alone while the program's
  statics are destroyed. It is read after every service has gone, so no service can hold it (reviewed 2026-11-03);
- **the file system's own reads** (`DefaultFileSystem`, `FileStream`, with `std::ifstream` and `fopen`): technical
  exception, awaiting the user's approval (2026-11-03). They are the layer the resource caches load through, so they
  cannot read through the caches themselves;
- **the file dialog's operating-system calls** (`Common/FileDialog`, `Debug/FileBrowser`, raffclar's code taken as it
  is, M23): technical exception, awaiting the user's approval (2026-11-03). The player picks a file outside the game's
  data at runtime, from a debug tool, so there is no asset id to cache it under: on Linux it finds zenity or kdialog
  with `std::system` (`command -v`) and runs them with `popen`, on macOS it runs `osascript` with `popen`, on Windows
  it shows the shell's own dialog through COM (`IFileOpenDialog`, `IFileSaveDialog`); the debug browser lists folders
  with `std::filesystem::directory_iterator`. `RememberPath` and `RememberedPath` keep the Scripts panel's last
  program folder in `remembered_paths.txt`, in SDL's per-user preferences folder, with `std::ifstream` /
  `std::ofstream`. The dialog is reached only from explicit buttons in debug windows (the **File Dialog** window and
  the Scripts panel's **Open program...**, both closed by default); nothing calls it at start-up or in the
  verification runs.

- **the original's values the game reads as data** (no production table keeps the original's addresses otherwise; they
  are in the wiki): the gesture templates' table pointer value, read as bytes by the overflow the gesture matching
  reproduces, and the villager state table's function ids (`VillagerStateFunctions.h`, `k_StateFunctionIds`), which
  the game reads to tell when two states share a function. No log text names an address.

### Efficiency work parked

From the efficiency audit of the temple interior and the debug windows (2026-10-08). Each would keep the output
identical, but carries a risk or touches shared code for a small gain:

- the temple's light glows: one transient mesh and one draw call per sprite; batching them by texture and blend state
  changes what is dropped if the frame's transient buffer runs out;
- `L3DMeshSubmitDesc::instanceDesc` owns its `InstanceDesc`, so every temple draw allocates one; a non-owning pointer
  is an API change in shared code;
- the temple map's mesh is rebuilt every frame: its cell callback could be a template instead of a `std::function`
  (safe), and rebuilding it only when the land changes needs a land change counter (parked);
- the scroll read in front is written and laid out every frame; caching it needs a key with every fact it shows;
- the uniforms that stay the same for a submesh's primitives are set for each primitive; setting them once relies on
  bgfx keeping uniform values between submits;
- the debug windows, only while open: the Consciences message-set table draws all its rows without a list clipper,
  and the outliner formats every entity's label every 30 frames.

### Progress counts

How far the code base has moved towards the conventions in this page. The counts come from text searches
over `src` (excluding the tests where noted), so treat them as close, not exact; the percentages are derived from the
two counts on each row.

Measured at the commit this branch was published from. "Before" is the commit the refactor started from.

The mutable globals and statics are counted from the compiled code, not by a text search, so that the count can be
repeated exactly: `dumpbin /symbols` on every Release object file of `openblack_lib` and `openblack` (MSVC), keeping
the symbols in the `.data`, `.bss` and `.tls$` sections, then leaving out what is `const`, EnTT's own statics (the
locator's slots, `type_id` and `type_index`) and third-party code (stb, ImGui and its memory editor); a symbol that
several object files share (an inline variable) counts once. Code built only off Windows is read by hand (the crash
handler's signal stack). What is left after that is listed under [What stays on purpose](#what-stays-on-purpose).
The C arrays, the `new` / `delete` expressions and the direct file reads are counted from the sources with their comments and literals
taken out, by `python -I docs/tools/cpp_counts.py <repository>`: a declaration that names one or more bounds, and the
keywords but not `operator new` or a deleted function. A parameter written as an array is a pointer, and none is.
The count is `python -I docs/tools/mutable_data.py --sources src <dumpbin.exe>
<build>/src/CMakeFiles/openblack_lib.dir/Release <build>/src/CMakeFiles/openblack.dir/Release`, which lists each one
and prints the number last; `--sources` leaves out the objects a build keeps of source files deleted since.
The Locator services are the `entt::locator` slots declared in `src/Locator.h`.

| What | Before | Now | Done | What is left |
|---|---:|---:|---:|---|
| Mutable globals and file- or function-scope statics in game code | 185 | 8 | 100% | Required by a signal handler, a thread's own scope or the program's exit, all left on purpose: the crash handler's three (a technical exception, awaiting the user's approval, 2026-11-03), the per-thread upload pacer and GPU-call phase, the particles' exit guard (two) and the game clock's log-once flag ([What stays on purpose](#what-stays-on-purpose)); the pacer, the phase and the guard were reviewed on 2026-11-03 and no service or owned object can hold them with the same behaviour. The count of 2026-11-16 found 11: the three added since, the land light trace's last logged turn (now a member of the renderer) and the key names' source and real-input query (now the `Locator::keyNames` service), were moved, so the 8 are all that is left. "Before" was a text search; "Now" is counted from the objects (29 before this count's clean-up) |
| `Game::Instance()` call sites | 89 | 0 | 100% | The singleton is gone: the debug windows reach the game through its host (`debug::gui::GameHost`), the game speed through `game_clock` |
| Locator services | 29 | 161 | — | New services replaced the globals; the number grows as state moves |
| Plain `enum` declarations | 14 files | 0 files | 100% | Ours became `enum class`, and the bit-flag enums `constexpr` constants with the same type and values. The last five, in raffclar's files (`3D/Light.cpp`, `3D/LandLightTable.cpp`, `Editor/Panels/ScriptsPanel.cpp`, `Fire/FireModel.h`, `Help/ScriptSpirits.cpp`), became `enum class` on 2026-11-03 with the same underlying types and values, read through `std::to_underlying` where they are used as numbers |
| `new` / `delete` in game code | 43 | 0 | 100% | The last ones, for private constructors, are `std::make_unique` with a key only the class makes (the passkey idiom) |
| C arrays | 44 | 0 | 100% | The MPEG audio decoder's tables and the script parameter's union member are `std::array`s; `main` takes `char** argv`, the type a `char* argv[]` parameter has |
| Direct file reads (`std::ifstream`, `fopen`) | 20 | 8 | ~60% | Required by what the file system cannot serve: the file system itself (`DefaultFileSystem`, `FileStream`), the crash handler (it may not reach a service), the file dialog (files the player picks outside the game, a debug tool) and the mod loader library (a C library of its own, outside the game's services). The saves, the banks, the input replay, the gesture hook and the height dump read through the file system |
| Comments naming the original binary (`fn_…`) | 5354 | 0 | 100% | Across `src`, `components` and the shaders. The detail lives in this wiki |
| Comments quoting the original's addresses | — | 0 | 100% | The hexadecimal values of six digits or more left in comments (95 lines) are data: colours, masks, flags, float bit patterns, file-format offsets |
| Identifiers named after the original binary or unclear | 333 to rename | 329 renamed | 100% | Required by the conventions, what is left stays on purpose: 2 behave differently from the shared helper (`map_coords::FtoL`, `TownDesire`'s `Ftol`) and 2 are upstream's (`field0x50` / `field0x60`). The 13 names raffclar kept from the original or left unclear (`gutils`, the `GUtils*` files and tests, `LHArcTan`, the Scawen conversions and offset, `JustMapXZ`, `ToFixedGUtils`) were renamed on 2026-11-03 ([Internals](internals.md#back-to-clear-names-2026-11-03)). The names of unknown meaning were researched in the original: those it explains are renamed, and its never-read music options removed; the rest keep their names with a note, as the fidelity rules ask: raffclar's camera-track fields (`EDTWay::unknown2` / `unknown8`, `EDTTrack::unknown0`), the script opcode's own name (`ThingJcSpecial`), upstream's `field0xb0`, and three fields the original never reads (`CameraControl::field7C`, `Climate::unknown0x70`, `StormDescriptor::unknown0x44`). The search of 2026-11-16 found three more whose meaning is known, renamed: the spell seed's fight-miracle flag (`GSpellSeedInfo::fightMiracle`) and the dance file's two editor values (`DanceFile::editorValue0` / `editorValue1`); and 23 more of unknown meaning, kept by their offset with a note as upstream names the rest of its tables: the creature table's fields between its named ones that upstream kept as one block (`GCreatureInfo::field0x1e8` to `field0x36c`, 17, four of them the last four innate personality values, which the original reads but whose traits are not known, and two the balance row is copied over), the spell seed's five no reader reads (`GSpellSeedInfo::unknown0x10C` to `unknown0x178`) and a super villager's eye timer no reader reads (`eyes::Timers::field28`). Besides the 333, the `psys` family, the villager state table and six address-named fields are renamed; 161 names from upstream openblack are left alone |
| Files that fail the CI's clang-format 17 check | ~700 | 0 | 100% | One formatting commit, then every later change formatted on the files it touched |
| Test files | 151 | 1165 | — | 15820 test cases in 1165 files under `test/`, built into 12 executables; 46 tests gained a synthetic twin. Counted from the sources by `docs/tools/progress_stats.py`; how many pass is in each test run's log |

### Known gaps

- Land 3 to Land 5 and multiplayer have no per-turn behaviour check yet; only Land 1, a Land 1 → Land 2 → Land 1
  cycle and the story run from Land 1 through the vortex to Land 2 are compared (see
  [Testing and verifying a change](testing.md#runs)); the quest runs, which play one quest of Lands 1 to 4 against its
  spec, are in [Testbed scenarios](scenarios.md). Since the player's creature is loaded
  into Land 1, the Land 1 runs cover it too: its own part of the state hash, its mind's random draws and the hand
  resting on it.
- The rest of his #881 after the start-up split: the steps of the turn out of `Game` (`e4908614e0`, which needs #802's
  step table) and the `openblack_sim` library (`0ae35c952d`). The services his tree makes in the simulation and ours
  still makes among the engine's (the particles, the weather, the script state and the others listed in [The start-up
  takes his split](#following-raffclars-tree)) can move there the same way, each measured; the atmosphere's start-up
  keeps its place among the C runtime's draws.
- Code mods come once the game is rebuilt, through a script language rather than one library per mod
  ([The minimal mod loader](mod-loader.md#summary)).
- **Where the layout still differs from his.** Some files still have his file name in another folder: of the
  villagers' modules in `src/ECS/Villager`, `VillagerAge` and `VillagerScript` share their names with other files of
  ours that already sit where his are (`src/ECS/VillagerAge`, `src/ECS/Systems/Implementations/VillagerScript`), and
  `VillagerDeath.h` holds the death's functions where his is a component; eleven pairs (the breeding, build, farmer,
  fisherman, flock, food, football, forester, home, mourning and move-to-object states) moved to
  `src/ECS/Systems/Implementations` on 2026-11-03, and `src/ECS/Town/BuildingSites` to `src/ECS/BuildingSites`; the
  decoders and `Sound.h` in `src/Audio/Device` (6) that he keeps in `src/Audio`; and single moves such as
  `Input/HandDemo` (his `Hand/`), `Camera/CameraShake` (his `Blast/`), `Help/ScriptControl` (his `Inspector/`)
  and `ECS/Weather/StormClouds` (his `3D/`). Of the shared folders, 110 of our
  180 components, 31 of our 37 archetypes, 93 of our 135 system interfaces and 111 of our 162 implementation headers
  have his file name. Sixteen test files sit in a folder where his are at the top of `test/`: `test/creature`, a
  folder of ours, holds 14 of them, with `test/graphics/test_light_column.cpp` and `test/temple/test_temple_help.cpp`.
  Each move to his place is its own identical commit.
- **The save slot's name.** `saveGame` takes his `saveGameSystem` together with his interface, once his saving comes in
  ([A Locator slot takes his name](#following-raffclars-tree)).
- **Services made outside `Locator.cpp`.** The temple interior makes the renderer's world-drawing service anew as it
  goes in and out (`3D/Implementations/TempleInterior.cpp`, as upstream's and his), and `Game` makes the mod loader's
  status, the settings, the camera and the info constants itself (`Game.cpp`).
- **Tests that read a system back through the locator.** About twenty tests check what a system holds through
  `Locator::<slot>::value()` after the code under test ran (the dynamics', the reactions', the town states', the
  living actions', the day and night clock's, the saves' and the magic's), where the rule wants a fake or the system
  passed in.

### Test hooks

None of its own: the conventions for debug controls and test hooks are in
[Logic only reached by input](testing.md#logic-only-reached-by-input) and [Debugging](debugging.md#where-new-controls-go).

## Pending

The [known gaps](#known-gaps) above.
