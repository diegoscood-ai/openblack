# Testing and verifying a change

## Summary

A refactor or a port must not change what the game does, and a fix must change only what it says it changes. Every
change passes three kinds of check: the unit and integration tests, the **fidelity run** (two runs of the game under
fixed conditions with an identical per-turn state hash and random trace, on Land 1 and over a land cycle), and the
**visual checks** (screenshots that match pixel for pixel, and the scripted hand demos). A refactor must also not make
the game slower (a **performance** comparison). Logic that only real input can reach is first moved into a pure
function and covered by characterisation tests. To check one part of the game on its own, set up and compare a testbed
scenario: see [Testbed scenarios](scenarios.md#summary).

## The original

The checks on this page compare openblack with itself, before and after a change. What openblack must reproduce is the
frozen v1.42 `runblack.exe` (see [How to read the pages](reading-the-wiki.md#how-to-read-the-pages)): its numbers reach
the tests through the wiki's pages and the exe oracle ([Research tools](research-tools.md#openblack-tools)), and a test
that pins a number of the original names the page that holds it.

raffclar's tests that pin a table of the oracle's numbers read it through `test/oracle/OracleData.h`: the table's
folder is found when the test runs (`OPENBLACK_ORACLE_DATA`, else the first line of `oracle_data_folder.txt` in the
build folder of the tests, which CMake writes), never compiled in. Our own tests pin the numbers inline, so the
folder `test/oracle/data` has no files yet; `test_oracle_data_folder` checks the lookup.

## openblack

### Unit and integration tests

- Tests live in the top-level `test/` folder and are grouped into one gtest executable per area: `test_core`,
  `test_villagers`, `test_town`, `test_magic`, `test_audio`, `test_creature`, `test_ui_script`, `test_bgfx`,
  `test_game` (with the video tests) and `test_camera`, plus the standalone `test_mod_loader` and `test_gamesave`
  (the saved games' formats, `components/gamesave`). A new test file is
  added by hand to its area's group in `test/CMakeLists.txt`.
- Run them in all three ways, because they catch different problems:
  - each grouped `test_*.exe` whole, which catches state that leaks from one test to the next;
  - each test suite alone, in its own process;
  - at the full joints, every test alone in its own process, through `ctest` (which lists each test on its own).
- **Test services.** A gtest listener (`test/support/TestServices.cpp`) emplaces fresh state services before every
  test and resets them after it: the random streams and the clock, and the empty state of the game's systems (the
  particles, the weather and the rain, the physics objects, the players, the magic, the towns and the villagers, the
  worship, the audio, the world effects, the route planner, the input, the game statistics and the map script, among
  others). A service is added to that list only when all three of these hold:
  1. it replaces a global that always existed;
  2. it starts empty, as in the game;
  3. it has no behaviour a test should fake.
- **Trace switches.** Every test executable starts with the game's trace switches (`OPENBLACK_*TRACE*`) cleared, so a
  test that wants one sets it itself; the data paths and the other switches are kept.
- **Fakes and mocks.** Everything else is injected by the test itself, with fakes from `test/support` and
  `test/mock`. Tests never check a system through `Locator::X::value()`; the locator is only used to inject.
- **Game data.** Tests that need the original game's data are marked as integration tests and skip themselves when
  their own variable is not set: `OPENBLACK_GAME_PATH`, `OPENBLACK_TEST_GAME_PATH` or `OPENBLACK_TEST_BW_ROOT`,
  depending on the test ([Tests and test data](debugging.md#tests-and-test-data)), so a run that is to cover them all
  sets all three to the game folder. Where possible a synthetic twin with in-memory data covers the same logic.
- **World tests.** A test that plays whole turns of the game's own systems derives from
  `test::world::WorldHarness` (`test/support/WorldHarness.h`, in `test_bgfx`, since its models build bgfx buffers):
  the test's registry with the world's lists, the map's defaults, a flat dry land, the tables, the models, the files and a
  physics of its own with the game's class hooks; `Turn()` plays the physics with the world's own steps before and
  after it, then frees the dead list. Each test runs twice, on synthetic data (the rows and box models it fills in) and
  on the game's (`OPENBLACK_GAME_PATH`), and takes what it plays from the testbed scene it is the twin of, so the scene
  checks that nothing moved and the test checks each behaviour: `RockSplitWorld` for `physics.rock_split`,
  `ThrowWorld` for `physics.throw_one` and `physics.throw_many`, `BuildingBreakWorld` for `physics.building_breaks`.
  A synthetic building's walls are grids of small squares (`LoadMesh`'s cell), so that a blow can break part of them.
  `test::world::VillagerWorld` (`test/support/VillagerWorld.h`, in `test_villagers`) adds the game's villager services
  and makes villagers as the game does: `VillagerToolsWorld` checks the tools they hold at their work.
  `test::world::HandFrameHarness` (`test/support/HandFrameHarness.h`) adds the player's hand and plays it frame by frame
  in the game's order: the turns that are due (the turn's packets, the hand's turn, the physics, the hand's end of turn),
  the packets flushed, the frame clock, then the hand's state, the mouse ray and the land under the cursor, its point,
  its update with the buttons and its placement. The input is what the game's input step leaves: the cursor and the
  hand's buttons in the input state, and the mouse in the game's actions (`test/support/FakeGameActions.h`), over a
  window of its own (`test/support/FakeWindowing.h`); the clock runs on ticks the frames advance; the sounds played are
  recorded (`test/support/RecordingAudio.h`). On the game's data the hand has its model and its animations (hh.HBN);
  on synthetic data it has neither, so a test of its states skips its synthetic run and says why, and the packets
  the hand's presses send cover what needs no animation. `test::SlopedIsland` (`test/support/LandFakes.h`) is dry land
  rising along x, its cells, corners and normal agreeing.
- **Temporary files.** A test that writes files takes its paths from `test/TestTempFolder.h` (raffclar's):
  `UniqueTempPath(name)` puts the process number in the name, and `TestTempFolder` is an empty folder removed when the
  test ends. Two test runs at once, from two worktrees, then never share a file.
- Every commit builds and passes the tests on its own, so the history can be bisected.

### Behaviour is identical: the fidelity run

Run the game twice, once with the build before the change and once with the build after it, under the same conditions,
then compare.

#### Deterministic conditions

| Variable | Purpose |
|---|---|
| `OPENBLACK_FIXED_FRAME_MS=16` | Fixed time step, so the run does not depend on the frame rate (33 for the screenshots) |
| `OPENBLACK_MOUSE_AT=0.5,0.5` | The hand stays at the screen centre (0.02,0.02 for the land view shots; unset for the hand demos, whose cursor is the demo's) |
| `OPENBLACK_IGNORE_REAL_INPUT=1` | The real mouse (its motion, buttons and wheel) is ignored, so moving or clicking it cannot disturb the run. Keyboard events still reach the game: nobody should type in the game window during a run |
| `OPENBLACK_TEST_SKIP_ANSWER=3,<frame>` | Answers the start-up requester (the SkipBox) at that frame with answer 3: skip the tutorial and the creature training, and keep the old creature ([Skipping the tutorial](../scripts/land-change-and-saving.md#skipping-the-tutorial-skipbox-and-can_skip_tutorial)). The checks answer at frame 30 |
| `OPENBLACK_CAMERA_LOCK` / `OPENBLACK_CAMERA_FLY` | Fixed camera for screenshots |
| `OPENBLACK_CLOUD_SEED=1` | Fixed cloud seed |
| `OPENBLACK_TIME_OF_DAY=<hour>` | Fixed time of day, e.g. 22 for a night screenshot |
| `OPENBLACK_CLOCK_AT=<unix time>` | The date the game reads (`machine_clock::UnixTime`), moved on by the run's ticks, in place of the real clock's: the night's spooky voices (the real hours 23 to 5), the advisors' moon remark (the moon's phase) and the sounds' and atmos banks' seeds read it. Read once at start-up; a seeded run's pinned date (1 January 2001, 12:00 UTC) goes first. `run_openblack.sh` sets 2026-10-24 12:00 local by default. Without it a run between 23:00 and 06:00, or on a day near the full moon, takes other random draws |

Use an **empty `Mods` folder**: no check runs with a mod on. A check run reads a read-only copy of the game data; a run
that writes game data (a land change saves the creature) runs on a copy of its own, so it cannot change what the next
run reads. That copy holds the original's `Data\AllMeshes.g3d` from joint180 on; until then the checks read the
installation's modified mesh pack, now only a mod, whose bigger meshes stop 25 of Land 1's trees being created. Every
check and every reference runs at detail level 6, where openblack starts when no level is kept (🎯 chosen difference, user, 2026-10-21, narrowed
2026-11-25; a check run keeps none; the original starts at its kept level, 4 when none), from joint172 on.

#### What is compared

| Variable | Records |
|---|---|
| `OPENBLACK_STATE_HASH=<file>` | One line per turn, with a hash of each part of the world state (transforms, villagers, towns, alignment…). The `pools` part counts component storages and changes when a refactor adds a component type, so it is the only part allowed to differ. |
| `OPENBLACK_STATE_HASH_ENTITIES=all` | Beside the state hash (nothing without `OPENBLACK_STATE_HASH`), a per-entity file: each entity's parts hashed every turn (`all`, or a list of parts). A behaviour commit runs with it, so that the first entity and turn that moved can be named. |
| `OPENBLACK_TRACE_GAME_RAND=1` | Every random draw, with its stream and game turn. The traces must be identical line by line. |

Two tools read these files:

- `compare_run.py <ref> <run> [--ignore <parts>]`, one of the check scripts, compares the per-turn hash part by part
  (`pools` always ignored) and the random-draw lines of the log. "first differing part: none … identical" is a pass.
  Rerun on a run's own files, it is the authority for any batch verdict.
- `hashdiff.py <base>_hash_entities.txt <run>_hash_entities.txt [--part transform] [--max 20]` (`tools/re/hashdiff`
  in the repository, [hashdiff](research-tools.md#hashdiff-which-entity-moved-first)) names the first entity and turn
  that moved, and how.

When two hash files are compared by hand, remove the `pools=` field from every line; never drop whole lines.

#### Runs

- **Land 1** for 900 frames.
- **The land cycle:** Land 1 → Land 2 → Land 1. This catches state that should, or should not, survive a land load.
  Both can run in one launch; the first land is then split off as the fidelity run.
- **The story run:** Land 1 → the vortex → Land 2, the story's own way between the two lands (9000 frames, on a copy
  of the game data, since the land change writes it). A joint runs it when its commits can reach it.

### Visual checks

- **Land view.** Take a screenshot of the land view by day and by night, with the camera fixed, before and after the
  change, and compare the pixels: the result must be identical. For night shots, take one throw-away run first, because
  the first run after a build can differ (cold caches).
  The camera lock places the camera once a turn; between placements the world camera re-aims its focus every frame
  at the land under the screen centre. So a change that only moves that ray's last bits (the eye ray) moves
  the shot by about 1e5 pixels of ±1 noise (about 550 over 8 on foliage and edges, max about 206, the sky unchanged, no
  coherent shift): the same signature as moving the lock by one float step. Check against that control before reading
  such a difference as a real change. A new reference picture is taken only when a second run matches it.
- **Start menu.** A screenshot of the start menu is informational only: it is not stable between runs (the menu's 3D
  cursor spins from run to run).
- **Hand demos.** The hand demos (`OPENBLACK_TEST_HAND_DEMO`) and spell hooks (`OPENBLACK_TEST_SPELL`,
  `OPENBLACK_TEST_CAST`, `OPENBLACK_TEST_STORM_SHOT`) exercise input, gestures and spells. With
  `OPENBLACK_IGNORE_REAL_INPUT=1` they are deterministic, and their state hash and random trace must match too. The
  checks play six Land 1 demos (Gestures, shield, drag, MiracleCast, castfood and fireball) in one launch, each as a
  new game.
  The miracle demos were recorded at tutorial moments with a miracle seed already in the hand; played from the land's
  start, the hand holds no seed, so no miracle is cast in them. A change to miracles or to reactions to them needs a run
  that casts one, for example with `OPENBLACK_TEST_SPELL`.
  No hand check plays `Miracle.hnd` (the worship lesson's charge demo, Land 2); its click is checked only in the story
  run ([states.md](../hand/states.md#pending) "The worship lesson's hand demo").
- **Temple interior.** `OPENBLACK_AUDIO_TEST_CITADEL=120` enters the temple at hook turn 120 of a fixed-step Land 1 run
  (`OPENBLACK_FIXED_FRAME_MS=33`, cursor fixed); a screenshot at frame 700 must match the reference pixel for pixel, and
  the run, which ends inside the temple, must exit cleanly (also with `120,200`, in and out again).
- **Creature in its pen.** For a change to how the creature is drawn (its body, its shadow): a fixed-step Land 1
  run (`OPENBLACK_FIXED_FRAME_MS=33`, `OPENBLACK_TEST_SKIP_ANSWER=3,30`, cursor fixed) with
  `OPENBLACK_CAMERA_LOCK=1897,38,2510,1897,24,2526` and a screenshot at frame 150, while the creature still stands in
  the temple's pen (the script lets it go at turn 30; at frame 740 the pen is empty). Compare before and after; only
  the changed part may differ. The other shots don't show the creature.
- **Scenarios.** The testbed scenarios are compared the same way, run in batches of one launch each; their verdicts
  are in [Running one and comparing](scenarios.md#running-one-and-comparing). A scenario whose picture is known to
  differ between two runs of the same build is on a list of flaky shots, and is judged by its state hash only: its
  pixels may differ, its state must not.

### Logic only reached by input

Some code is only reached through real input, such as mouse button edges. Move the logic into a pure function without
changing it, write characterisation tests with fake events from a reading of the original code, then move the state
into its owner. The tests must pass before and after the move. No new test hook is added to the game for this.

### Performance

A refactor must not make the game slower. Compare the old and new exe in one sitting, base, tip, base, tip, on the
same land and camera path, without any tracing, without a fixed time step, and with no build or other game running; a
gain or a loss counts only beyond the spread between the two base runs. A performance change first counts its causes:
a per-frame probe attributes most of the slow frames' cost to named pieces of work, and the expected drop is written
down before the change is designed.

#### Profile window timers

(2026-12-18) `--frame-stats` also logs why each run of screen sprites in the blended queue ended (the textures alone,
the state, the alpha mode, a thing of the queue between, the queue's end), a frame on average, the last drain's.
`--frame-stats N --frame-stats-views` logs, every N frames, each render view's mean GPU time and (2026-12-18) its
worst frame (`GPU views worst frame (ms)`, a view's passes of one name summed in each frame); the perf trains run it
beside the profile window on Demon and the HD pack.
(2026-12-21) Each window's first line ends with which frame its max was, counted from the stats' start, and the
second-longest frame's time (`the max at frame F, the second S`), so a land's first frame is told as such and does
not stand for the window.
(2026-12-21, raffclar's spike line, refitted) `--frame-stats` also logs each frame whose work takes 10 ms or more
(`Frame spike: frame N took X ms; turn T[ played]; render submit S wait W; D draws; R new resources; stages (ms):
...`, the stages of 0.25 ms or more; the wait filled in a frame later, as the renderer reports it), and at the
end `Frame stats of the run` (avg, p95, p99, max and the count of frames of 10 ms or more). `played` marks a
frame that played a game turn.

With `OPENBLACK_PROFILE=<seconds>` the profile window writes one text block per interval to the game log: each
profiler stage's mean and worst frame, and these timed pieces of work and counts (debug only; they change nothing
the game computes or draws, and no check reads them; 2026-12-16 to 12-17):
- the collide data released as things leave the map cells, with their handlers' time (`Collide data released`);
- the magic turn's steps (`Magic turn: fire`, `reactions`, `spells`, `fireballs`) through one helper,
  `Profiler::TimedSection`; inside the fire step, its debug hooks, the fire graphics' turn, the crackles' distances,
  the list's fires and the sounds' slots with the freeing (`Magic fire: ...`), and a line of the fires' turns: fires
  processed, made, cells walked and objects given, a turn on average and the busiest turn;
- the turn's start (`Turn start`) and its steps: the weather, the influence rings, the players' turn start, each
  player's temple, towns, stones, computer mind and the rest, the statistics, the game's end, the dances and the
  worship (`Turn start: ...`), and inside each computer mind's turn its sweeps, start, scan round its hand, world's
  scores and weighing (`Player mind: ...`), the weighing's scores summed (`Player mind: scoring`) and the eight
  score kinds of the worst frames (`Player mind: score kind N`, computer_player::ScoreKind's number), and the
  scaffolds' planned buildings' place tests and wonder power (`Scaffolds: ...`); the forests'
  growth (`Forest growth`);
- the living list's villagers' reactions and states, animals and creatures (`Living: ...`), and the villagers' state
  turns by the state each starts in, the eight of the worst frames named with their runs, time, worst frame and
  longest single turn (`Living: villager state NAME (n)`), and the animals' turns the same way by the top state
  each starts in (`Living: animal state n`, 255 for an animal's first turn);
- inside `Models: Rows`, its setup, the blended models' keys, the physics objects' split, the hearts and water
  rings, the ground blobs, and the far villagers with the nets (`Rows: ...`);
- inside `Pre: Land Stamps`, the stamped cells' marks and the stamps applied (`Land Stamps: Marks`, `Apply`), and a
  line of the blocks drawn, the stamps applied and skipped and the blocks re-marked, a frame on average.
- the draw rebuilds by the object of their first layout change (`Draw rebuilds by the object ...`): a thing destroyed
  before the rebuild that named it is shown with its first change's caller, `(gone; first change WHERE WHAT:LINE)`.
- the particle collects' work (`Particles: collect work (ordered|showers, N calls)`): the drawn effects a collect walks and
  the sum of their atoms, a call on average and the most, which the collects' pool is gated by.
- (2026-12-18) a line of the entity rows each write of the draw lists writes, how many changed from the same row's
  last bytes (the movers', with a DrawPosition, apart), and which 16-byte columns changed (the matrix's four and the
  colours'), with the bytes that changed: what an upload of the changed rows alone, or of a movers' stream, would send.
  Inside `Draw Uniforms` and `Draw Descs`' write, the rows' three parts' wall times: `Draw Rows: Plan` (the first
  pass: classes, ranges, places), `Draw Rows: Write` (the bodies, on the walk's pool) and `Draw Rows: Tail` (the
  sinks merged, the entries); `OPENBLACK_ROW_TIMING=1` splits the rows' own time further, sampled.
- (2026-12-18) the draw rows' own counts (the changed rows' line above, the estimate of a write of the changed rows
  alone, the frame's inputs and the rows' reads) only with `OPENBLACK_PROFILE_ROWS=1` as well, their cost in their own
  stage, `Draw Rows: Counting`: without it the summary's stages are what the game pays. Before, every run with
  `OPENBLACK_PROFILE` paid them inside `Entities` and `Draw Uniforms` (both sides of an A/B alike); runs with
  `--frame-stats` alone never did.
- (2026-12-18) inside `Land Textures`, each kind of the queue's steps summed over the frame: the strips painted, the
  prints baked, the finished blocks' texels sent to the land's texture, their tiles written again, and the low-res
  pages sent (`Textures: Strips`, `Prints`, `Upload`, `Tile`, `Low Res`); inside `Land LOD`, the blocks made again
  (their triangles and vertices, on the worker pool, timed whole: `Land LOD: Vertices`) and their buffers written
  (`Upload`). The prints bake's three per-texel passes (`Prints: Pack`, `Unpack`, `Apply`) have a line of their own,
  each one's worst frame and mean whatever their size ("prints' texel passes"), as the stage lines leave out what is
  under their floor. They show in the
  frame stats' stage lines too, a stage's worst being its worst frame's sum.
- (2026-12-19) the walks over every land block each frame, each timed whole: the object draw list's inputs collected
  (`Draw List: Blocks`), its blocks' states (`States`), the drawn blocks and the seams (`Seams`), the visible ones
  sorted (`Sort`), and the projected shadows' block states (`Shadows: Blocks`), to measure them before the shared
  block visibility grid.
- (2026-12-19) the mods' host work in stages of its own: `Mods' Grass` (the grass mod's draw) and `Turn: Mod Scripts`
  (the mods' step of the turn: their events and turn hooks, within Game Logic); none runs without a mod. The plants'
  and critters' stages went with them on 2026-12-23. A building's mod look, found for each abode in the rows' walk on the
  worker threads, has no stage: a mods-on run against a plain one gives it.

### Which checks a change runs

A change runs the fewest checks that show it: only those its list of changed files can reach. A joint runs the build,
the test groups its commits can reach, the fidelity run and the cycle, and only the hand demos, the story run and the
scenarios its commits can reach (the 4 to 6 most relevant to each area they touch); a docs-only joint runs no game.
Every joint with code that runs without mods also runs the six hand demos. The regression guard list (the scenarios
and recorded inputs of behaviour once reported broken and fixed) supplies the ids of the systems the commits touch,
never the whole list. A game check starts from a saved game whenever
one reaches the situation, rather than from a land's start. Every scenario and every test alone (a full joint)
run only when the user asks: not at a new base, and not for a change that moves every reference either, which runs in
a joint of its own with the scenarios its files reach (about 30), its stale references promoted later as they come up.
A new reference is taken only when a second pass agrees with the first.

| The change touches only | Runs |
|---|---|
| documentation | nothing (the joint rebuilds the wiki) |
| test files of some groups, or an extraction identical by construction | a build of those test groups, and their tests; no game |
| testbed files | the full build, the tests and its scenarios (one batch launch) |
| debug interface only | the full build, the tests and the day screenshots |
| mod data only (`examples/mods`, no C++ and no shader) | the tests and the look with mods on; no game without mods |
| code that runs only with the mod loader and a mod on | the build, its test groups, the fidelity run and the view shots; no hand demos |
| other game code | the full build, its test groups and the fidelity run (with `OPENBLACK_STATE_HASH_ENTITIES=all`); the cycle only for land changes; the six hand demos; the 4 to 6 scenarios most relevant to each area the change touches |

A series of commits is measured once, at its tip, with `OPENBLACK_STATE_HASH_ENTITIES=all`; `hashdiff.py` and the
diffs attribute each move to a commit, and a single commit is built and measured on its own only when a move stays
unexplained. A commit measured identical is not measured again on a newer base unless that base renewed what it
reaches.

### Test hooks

The variables above are the hooks the checks use; the cross-page list is in
[Debug environment variables](debugging.md#debug-environment-variables). Each fix or feature reachable in play also
gets a debug control, off by default so the checks stay identical.

## Pending

- Nothing open in the method itself. The scenario runner's limits are in [Limits](scenarios.md#limits).
