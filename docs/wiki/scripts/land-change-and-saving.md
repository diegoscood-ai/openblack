# Land changes, skipping the tutorial and saving

## Summary

Three moments when the scripts touch the whole land. At a new game the original always asks, in a requester (the
SkipBox), how much of the tutorial to skip, and the challenge script reads the answer. When a land is finished the
script calls `LOAD_MAP`: the old land is cleared (the player's creature saved to its file first), the scripts and
their variables are kept, and the new land's script runs inside the same call. And the original can write any object
back as the land-script line that makes it again: the vortex carries what it swallowed to the next land that way,
and the land editor saves with the same writers. A saved game does not use them: its world file is a binary stream
that each class writes with its own binary save ([Saved games](../engine/saved-games.md)).

openblack shows the SkipBox and sets the same answer bits, changes land inside the script's call as the original
does, and has the line writer and the writers of the physics classes, the dead tree, the one-shot spell seed, the
piece knocked off a building (as a rock) and the scaffold, which the vortex uses to write `vortex.txt` and the next
land's way in reads back. The reward chest's and the ball's writers (undefined in the original) are not ported. The vortex's own round trip of `vortex.txt` is on
[Vortexes](../world/vortex.md#the-land-script-round-trip-of-vortextxt).

## The original

**Faithful**, read in the v1.42 `runblack.exe` (the 1.20 symbols, and the patch's own bytes where it changed code),
except what is marked.

<a id="skipping-the-tutorial-skipbox-and-can_skip_tutorial"></a>
### Skipping the tutorial (SkipBox and CAN_SKIP_TUTORIAL)

#### The requester

- `GGame::OnNewGame` 0x553900: if there is a script and it is Land 1 it starts `LandControlAll` and, always, calls
  `DoYesNoSkipTutorialRequestersIfNecessary` 0x54CBD0 (0x55395B). This clears bits 23, 24 and 25 of g_game +0x14
  (0x54CBD5 / 0x54CBE1 / 0x54CBED); the v1.42 patch nulls out the test that came before showing the box with 25 NOPs
  (0x54CBF4..0x54CC0C), so it **always** does `PauseGame(1)` and `SkipBox::Show` (vt +0x0C,
  `DialogBoxBase::Show` 0x5135F0) on the SkipBox made by `FrontEnd::Init` (0x53B844, the pointer at 0xCD0634, the
  callback 0x544480 set at 0x53BB9D).
- `SkipBox::Init` 0x5441C0: a title, a button (id 0xB, text 0xA24 from `HelpTextDatabase`) and four checkboxes (ids
  0x3C..0x3F) with the texts 5..8 of the text table at 0xD17CA0 (not read); the selected one is at +0x20, 0 by default
  (0x544206; also set to 0 at 0x5442C2). `SkipBox::CanESCOut` 0x53BD60 returns 0: it does not close with Esc.
- The callback 0x544480: when button 0xB is pressed, by the checkbox (jump table 0x5445A0): 0 clears 23, 24 and 25;
  1 sets 23 and clears 24 and 25; 2 sets 23 and 24 and clears 25; 3 sets all three. Then `PauseGame(0)` and
  `DialogBoxBase::Hide`.
- The scripts read it with `CAN_SKIP_TUTORIAL` (460, `GScript::CanSkipTutorial` 0x6FFEF0, bit 23),
  `CAN_SKIP_CREATURE_TRAINING` (461, 0x6FFF10, bit 24) and `IS_KEEPING_OLD_CREATURE` (462, 0x6FFF30, bit 25), which
  push the bit as a boolean (VMType 6). Nothing else writes those bits (no `or` / `and` with 0x800000, 0x1000000 or
  0x2000000 in the whole `.text`).

#### What the script does with the answer

Read in the decompiled listing of `challenge.chl` (pseudo-assembly: the natives appear as `CALL <n>`; extents:
`SetupLand1` 25357-25622, `LandControl1` 74956-75239, `LandControlAll` 171106-171139, `CreaturesInGlade`
43862-46096, `CreatureDevSeeHome` 6932-7814, `FollowUs` 49528-53196):

- Only `SetupLand1` calls them (25398-25455): `CAN_SKIP_TUTORIAL` → the global `IsSkippingToCreatureSelect` = 1;
  `CAN_SKIP_CREATURE_TRAINING` → `IsSkippingCreatureGuide` = 1; `IsKeepingOldCreature` =
  `IS_KEEPING_OLD_CREATURE and CURRENT_PROFILE_HAS_CREATURE` (25432-25435) and, when it is set, it **forces** the other
  two to 1 (25440-25447). Neither `SetupLand1` nor `LandControlAll` has music, camera, dialogue or fade before
  `LandControl1` (the `SET_FADE_IN(3.0)` at listing line 171120, ip 155496, comes after
  `LOAD_MAP("scripts/land3.txt")`: it is the change to Land 3, not Land 2).
- `LandControl1`: with `IsSkippingToCreatureSelect` neither `FollowUs` (74982, the intro), `CitadelGuide` (74983) nor
  `ChooseYourCreature` (75037) runs. Instead it does `BUILD_BUILDING((1915.05, 0, 2508.89), 1.0)`, takes the created
  object (the citadel, 🔍 inferred from the type) with `CALL_NEAR(18, 5000, that point, 5)` and sets its
  `BUILT_PERCENTAGE` (`SET_PROPERTY(22, citadel, 1.0)`, 74988-75017), and deletes the three gate stones `GateKey1`,
  `GateKey2` and `QuarryRock` (75042-75083), which `ChooseYourCreature` would have made.
- `CreaturesInGlade` (75088), which takes the camera to choose a creature (and, when skipping, skips the guardian and
  does a 2 s `SET_FADE_IN` after 2 s), is skipped only with `IsKeepingOldCreature`: then the block 75093-75125 runs
  (`SET_GAME_TIME(15.4)`, `GAME_TIME_ON_OFF(1)`, `SET_CAMERA_ZONE(3436)`, `SET_OPEN_CLOSE` of the creature gates,
  `ChooseYourCreatureFinished` = 1, `LOAD_MY_CREATURE(1850, 1300)`).
- With `IsSkippingCreatureGuide` none of `MoveTheGuideAround`, `CreatureDevLearnToEat`, `CreatureDevPunishment`,
  `CreatureDevLeashIntro`, `CreatureDevLeashAttachToHouse`, `MeetTheGuide`, `GuideAsksToMeetYourCreature`,
  `GuideImpressTown*`, `CreatureDevGuideTeachesFight` or `TheStorm` runs (it waits for `LeaveLandNow`).
- **`CreatureDevSeeHome` (75141) always runs**, with every answer. Before anything, unconditionally,
  `SET_GAME_TIME(4.59)` + `GAME_TIME_ON_OFF(1)` (7000-7003): dawn breaks. With `IsSkippingCreatureGuide` it takes the
  branch 7056-7085: `loop { START_CAMERA_CONTROL }`, `loop { START_DIALOGUE }`, `START_GAME_SPEED`,
  `SET_WIDESCREEN(1)`, `SET_CAMERA_POSITION(1891.039, 31.693, 2520.674)`, `SET_CAMERA_FOCUS(1899.053, 30.312,
  2518.680)`, `SET_WIDESCREEN(0)`, `END_GAME_SPEED`, `END_CAMERA_CONTROL`, `END_DIALOGUE`, `SET_FADE_IN(2.0)`, with no
  `SLEEP` between, so the lock lasts one turn and the camera **snaps** (does not glide) onto the village.
- **The player's creature on the skip path** (challenge.chl instruction pointers, read in the bytecode): `LandControl1`
  loads it at ip 68025 (`LOAD_MY_CREATURE(1850, 0, 1300)`, turn 7) and runs `CreatureDevSeeHome` at ip 68037. There,
  after the dawn and an asynchronous did-you-know, `MyCreature = CALL_PLAYER_CREATURE(1)`; the skip jumps over
  `SET_CREATURE_DEV_STAGE(0)` (ip 6043) to the camera block (6053-6080, above), then `SET_POSITION(MyCreature,
  HomePos)`, `SET_CREATURE_HOME(MyCreature, HomePos)` and `SET_FOCUS(MyCreature, GET_CAMERA_POSITION)` (turn 8), then
  `SET_FADE_IN(2)` and a looped `SLEEP 2` until the script ends. HomePos is the script's local marker made at ip 5951
  at (1896.5, 29.48, 2520.06). At turn 30, `LandControl1` ip 68047-68063: `MyCreature = CALL_PLAYER_CREATURE(1)`,
  `SET_CREATURE_DEV_STAGE(MyCreature, 13)`, `DEV_FUNCTION(2)` (the rope leash), `DEV_FUNCTION(3)` (the other leashes),
  `CREATURE_IN_DEV_SCRIPT(false, MyCreature)`, `RELEASE_FROM_SCRIPT(MyCreature)`. What each native does:
  [The player's creature](../creature/players-creature.md#the-players-creature).
- `CreaturesInGlade` (answers 2 and 3, not 4) holds the start: `START_CAMERA_CONTROL` 44028, `START_DIALOGUE` 44031,
  `SET_WIDESCREEN(1)` 44035, `SET_FADE(0,0,0,2.0)` 44295 (the skip branch), `SET_FADE_IN(2.0)` 44326,
  `SET_CAMERA_POSITION/FOCUS` 44303/44310 (1753.3, 49.5, 2811.1), `MOVE_CAMERA_*` 44339-44403, `HAS_CAMERA_ARRIVED`
  44404/44415/44422, `START_MUSIC(63)` 44419, `RUN_CAMERA_PATH(13)` 44421, and it lets go only at 44684-44691.
- `START_MUSIC(54)`, the intro music, appears **only once in the whole challenge.chl**: line 50114, inside
  `FollowUs`. With any skip answer it never plays. The others in Land 1: 67 in `ChooseYourCreature` (42493) and in
  `CreatureDevSeeHome` without skipping (7117), 63 and 65 in `CreaturesInGlade` (44419, 45644/45813/45985), 67 and 69
  in `TheStorm`. `SET_AVI_SEQUENCE` (51024), `CAMERA_PROPERTIES` (50444), `SET_FOCUS_AND_POSITION_FOLLOW` (50439) and
  `SET_INTERFACE_INTERACTION` of Land 1 are all inside `FollowUs`: with the skip they never run.
- The 13 background scripts (`SingingStoneCircle`, `ThrowingStones`, `TheLostFlock`, `TheMissionaries`,
  `MagicMushroom`, `HermitMain`, `CreatureSavingPeople`, `PiedPiper`, `CreatureGuardian`, `LeaveThroughVortexL1`…)
  wait on a `ChallengeHighlightNotify` / `QuestHighlightNotify` / `SingingStonesNotify` before touching the camera, so
  none gets in the way at the start. With `IsSkippingCreatureGuide`, `LeaveThroughVortexL1` opens the exit vortex
  from the start (53845-53876).
- There is no other way in the original to skip the intro: `FollowUs` does not call `KEY_DOWN` or check Esc; the
  click only moves the texts on.

<a id="the-programs-start"></a>
### The program's start (a new game and each land)

Read in the v1.42 `runblack.exe` and in the bytecode of `challenge.chl` (2026-10-26):

- **The program read.** `GScript::LoadBinary` 0x6EB610: `GScript::Reset(0)` (0x6EB618), the path made with `sprintf`
  (0x6EB63C), then `ScriptDLL::LoadBinary` 0x6F6920 (0x6EB64F), which only calls the script library's own load
  through its table (+0x5C, 0x6F6929). Only when that returns 0 it sets [0xD95C0C] = 1 (0x6EB65E, a program is loaded)
  and calls `ScriptDLL::AutoStart` 0x6F68C0 (0x6EB668; the library's +0x40, 0x6F68C4), which starts the program's
  auto-start list. `AutoStart`'s only other caller is the land script's script-load command (`fn_006EB220`,
  0x6EB295). In `challenge.chl` the list holds one script, `CreatureDevelopmentAutoRun` (`lhvmtool read -a`).
- **A new game.** `GGame::OnNewGame` 0x5538E0 starts `LandControlAll` (the string at 0xBEC8F0, pushed at 0x55394B;
  `GScript::StartScript` at 0x553950) only with a script (g_game +0x250090, 0x553929), a program loaded ([0xD95C0C],
  0x553938) and on Land 1 (g_game +0x205A08 == 1, 0x553942). `GScript::StartScript` 0x6EB710 starts a script by name
  through `ScriptDLL::StartScript` 0x6F6880 with the kinds 0x7F in a single-player game (0x6EB737) and 0x60 in a
  multiplayer one (0x6EB746). openblack: `Game::Run` starts it only when the read succeeded and the land's number is
  1 (`new_game_choice::StartsTheStory`, 2026-10-26; test `NewGameChoice.TheStoryStartsOnlyWithItsProgramReadAndOnLand1`).
- **Each land, in the bytecode.** `LandControlAll` yields once, then runs `LandControl1` and waits on it. After each
  land it calls `STOP_ALL_SCRIPTS_IN_FILES_EXCLUDING("LandControlAll.txt")`, `LOAD_MAP("scripts/landK.txt")` and runs
  `LandControlK`, for K = 2 to 5 (its data strings at offsets 10637 to 10785; before Land 3 also `SET_FADE_IN(3.0)`),
  and after Land 5 the same stop, and ends. Each land's set-up script writes the global `LandNumber` = K: `SetupLand1`
  at ip 22696, `SetupLand2` 68226, `SetupLand3` 103085, `SetupLand4` 113260, `SetupLand5` 140892.
- **The order the scripts start in, in the original's own run** (2026-10-26: crashcatch on a new game into Land 1,
  a breakpoint inside the script library's task start, `ScriptLibraryR.dll` + 0x62EB, its StartTask 0x10005F80 at
  the library's preferred base; the capture and its command are in `_gamedata/original_captures/land1_script_starts/`).
  96 tasks in 120 s, first `CreatureDevelopmentAutoRun` (11.48 s), `LandControlAll` (11.85 s), then at 39.3 s
  `LandControl1`, `SetupLand1`, `PlaceInitialLand1DYKS`, eleven `DidYouKnow`, `SetAztecTownBeliefToZero`,
  `SingingStoneCircle`, then `ThrowingStones`, `TheLostFlock`, `RunCreatureBreederLand`, `TheMissionaries`,
  `CreatureDevSeeHome`, `KeepStonesAlive`, `CheckStonePositionsAndPlayNotes`, `CheckSingingCircleClicked`,
  `CheckFormed`, `CheckFilled` and on. openblack's machine, with every native answering zero, starts the first eight
  and the singing stones' checks in the same order; where the natives' answers lead the original elsewhere (the
  quests it offers) the zero world goes its own way, so only those are pinned. `LandNumber` is 1 and
  `IsSkippingToCreatureSelect` 0. Lands 2 to 5, each from its control script with the old land's tasks stopped, and
  each running family on its own: no error and only written natives, in the tests. Tests
  `ChallengeVmWorld.ANewGameStartsTheStoryAndLand1sFirstScriptsInTheOriginalsOrder`,
  `ChallengeVmWorld.EachLaterLandsControlScriptRunsWithNoErrorAndWritesTheLandsNumber` and
  `ChallengeVmWorld.EveryRunningFamilyRunsReachingOnlyWrittenNativesWithNoError` (`test/test_challenge_vm_world.cpp`).
- **A new task's first step comes on the next turn** (2026-12-01: crashcatch on a new game into Land 1, the script
  library's task start `ScriptLibraryR.dll` + 0x62EB, `GGame::ProcessTurn` 0x54E5C0 as the turn's mark, and
  `GScript::GetThingBeliefForPlayer` 0x6FCE60, the first native `SetAztecTownBeliefToZero` calls; the capture and its
  command are in `_gamedata/original_captures/task_first_step/`). `SetupLand1` starts `SetAztecTownBeliefToZero` with
  `run background script` in one turn; the task's first native comes in the next turn, after `LandControl1` has gone
  on and started seven more tasks in that turn. So a task started during a turn runs its first step on the next turn,
  after the tasks already running, as openblack's machine does (the beach temple's heal, started with no wait, casts
  first the turn after the man's walk in both). The script machine is the library's, not the exe's: bw1-decomp and
  the exe's cross-reference index do not reach its code.

<a id="the-map-script-of-a-new-game"></a>
#### The map script of a new game

✅ Read in the v1.42 `runblack.exe` (xref, Ghidra; 2026-10-30) and the shipped data.

- **When.** `GGame::Init` 0x54F3B0 chooses by the start-up mode (g_game +0x25017C, table 0x54FF60): a new campaign
  (1) calls `GSetup::LoadMapScript` 0x715080 at 0x54F7AB, without `ClearMap`
  ([the seeds](../engine/random.md#the-seeds)). It is the map script's only caller.
- **What.** `LoadMapScript` reads `.\Scripts\Map.txt` (the string 0xC22004) with `LHScriptX<char>::Load`, the map
  command table `GSetup::MapCommands` and `GSetup::MapCommandProcess` 0x714D10, the same line reader as a land script.
  The table's entry 6 is `LOAD_FEATURE_SCRIPT` (its name 0xC21F70 at `MapCommands` + 0x60); case 6 calls
  `GSetup::LoadMapFeatures` 0x7180B0 with the text, which takes g_game +0x250170 instead when it is set (and clears
  it), keeps the name, resets the script's map state, `GLandBalance::Init`, loads the file with the land command table,
  then `Town::AsssignTownFeature`, `GGame::Birthday`, `GPlayer::PostLoadCleanup` and `GStream::CreateAll`: the land's
  load, as `GGame::LoadMap` does for every later land. Its other cases: 2 `SET_DATE`, 3 `SET_TIME`, 4
  `SET_TURNS_PER_YEAR` (writes the elapsed days), 5 `SET_GAME_TICK_TIME` (the ms per turn), 7 `PAUSE_GAME`, 8
  `CREATE_CREATURE`, 9 to 13 debug logs, 16 `LOAD_LANDSCAPE`, 17 `LOAD_GAME_SCRIPT`, 18 `LOAD_RAW_GAME_SCRIPT`.
- **The shipped data.** `Scripts\map.txt` is one line, `LOAD_FEATURE_SCRIPT(".\scripts\land1.txt")`; no other
  shipped script uses the command (`demo2.txt` and the playgrounds are land scripts). So a new campaign starts on
  Land 1 because the map script names it.
- **openblack** (2026-10-30, refitted from raffclar's #820): with no `--start-level` asked for, each game's first land
  (`Game::LoadStartLand`, a launch and a new game alike) is the first land the map script names
  (`lhscriptx::map_script::FeatureScripts`, read line by line and word by word as a land script, the rest of a line
  after REM passed over, a missing argument stopping it), found in the Scripts folder under its file's own name
  (`InScriptsFolder`, `MatchingName`), so the shipped data gives `Scripts/Land1.txt` as before. The game reads only
  that command of the map script, the one the shipped data has; the other commands are not run. A missing map script,
  or one naming no land in the Scripts folder, logs why and starts on `Land1.txt` (openblack guard). A land run or
  `--start-level` starts where it says. Tests `MapScript.*` (`test/test_map_script.cpp`).

<a id="changing-land-load_map"></a>
### Changing land (LOAD_MAP)

- **The command.** `LOAD_MAP` (native 152, `GScript::LoadMap` 0x6FB320) pops the path, sets [0xBF3BAC] = 1,
  [0xD318C8] = 0 and `LoadingFrameEnabled` = 2, draws the loading frame (`RenderLoadingFrame(1)` 0x5F4E40) and calls
  `GGame::LoadMap(path)` 0x552F40 (the call at 0x6FB36A) inside the command: `ClearMap` 0x552BB0 (0x552F4F), the
  landscape and island released, g_game +0x205A50 = 0, `GSetup::LoadMapFeatures(path)` 0x7180B0 (0x552F6E) and
  `Town::AsssignTownFeature` (0x552F76). The calling script goes on in the same step, on the new land. The other
  callers of `GGame::LoadMap`: 0x54C990, `GGame::StartPlaygroundGame` 0x555990 (at 0x5559A7, the skirmish start from
  `ResetAndStartPlaygroundGame`) and 0x641752. The seeds this resets:
  [The seeds](../engine/random.md#the-seeds).
- **What `ClearMap` keeps, saves and resets**, in its order:
  - it **saves** the local player's creature (0x552C3A..0x552D54,
    [A land change](../creature/players-creature.md#a-land-change-the-creature-saved-and-made-again));
  - the camera exclusions, the physics objects, the hand, the music and the audio;
  - `ValidateScriptVariables` 0x6EB6F0 (0x552DA9; its first part, `fn_006EB680` 0x6EB683..0x6EB6A6, clears the
    script's `HitObject` (+0x70) and `ObjectWhichHit` (+0x74), the last hit's record, when their thing is no longer
    available, `IsAvailable` vt+0x2C, `GameThing::IsAvailable` 0x401810; bw1-decomp `Script.h`) [V], then `GlobalGameLists::ClearMap` 0x591520 (0x552DBF), which first
    deletes every creature (the creature list g_game +0x205BBC, `ToBeDeleted(0)` at 0x59154E): the creature's
    destructor `fn_00475170` clears its player's creature (+0xA4C, 0x475279), so after a land change **the player has
    no creature** and the next land's `LOAD_MY_CREATURE` makes it again from the file just saved;
  - the players are kept (`GPlayer::OnEndOfClearMap` 0x64CD00, from 0x552DE1: nine float pairs at +0x68 / +0xB8 back
    to 1.0), and so are their alignment and the scripts, which are not restarted (`ValidateScriptVariables` again at
    0x552E0E);
  - `GGame::ResetState` 0x5557A0 (0x552E62; `GData::Reset` 0x510750: the turns, both seeds and four more counters, below) and
    `GameStats::ClearAll`.
- **Land 1's way out.** `LandControl1` runs `LeaveThroughVortexL1` at ip 68105 and, on the skip path, waits on
  `LeaveLandNow` (68114-68117). With `IsSkippingCreatureGuide` the script (ip 48110-48809) jumps to 48701:
  `VortexOpen = 1`, the vortex (`CREATE` 23 at 48713) and its highlight (`CREATE_HIGHLIGHT` 48721, property 24 = 20),
  then `RUN QuestHighlightNotify(highlight, vortex, 2, 3401, 3, 4460, 30 × 60)` (48745). **That script loops until the
  player clicks the highlight or the vortex** (`GAME_THING_CLICKED` of either, its exception handler at ip 1989-1994),
  giving a reminder every 1800 s of script time (ip 1936-1988). Only then the cinematic: the camera taken, a 6 s move
  above the vortex and `HAS_CAMERA_ARRIVED` (48771-48777), an 8 s dive (48781) with `SLEEP 5` (48783),
  `SET_FADE(0, 0, 0, 2)` and `SLEEP 2` (48789-48791), `HAS_CAMERA_ARRIVED` (48793),
  `STOP_SCRIPTS_IN_FILES("CreatureGuide.txt")` and `LeaveLandNow = 1` (48796-48800). `LandControlAll`
  (155483-155513) then calls `STOP_ALL_SCRIPTS_IN_FILES_EXCLUDING("LandControlAll.txt")`,
  `LOAD_MAP("scripts/land2.txt")` and `RUN LandControl2`; the later lands the same (only before Land 3 a
  `SET_FADE_IN(3.0)`). No hand or creature has to go into the vortex and no film plays, but the click is needed: the
  land changes at the earliest about 14 s (140 turns) after it.
- **STOP_ALL_SCRIPTS_IN_FILES_EXCLUDING** (154, `GScript::StopScriptsExcludingFiles` 0x6F0C00) keeps the list at GScript +0x2C and stops every task whose
  source file is not in it (`StopScripts` with the filter 0x6F0A60): the names are split with `strtok` on space, comma
  and tab (0xC0C710) and compared with `_stricmp`.
- **STOP_ALL_SCRIPTS_EXCLUDING** (153, `GScript::StopScriptsExcluding` 0x6F0B10, v1.42 exe, 2026-10-26) pops the list,
  keeps it at GScript +0x2C ("Jonty - Invalid ptr" when it is null, 0x6F0B4E, but it goes on) and calls
  `ScriptDLL::StopScripts` 0x6F6B10 with the filter sub_6F09C0, which stops a task when sub_6F0880 does not find its
  name (the filter's first argument; the files' filter compares the second) in the list: the list is copied to
  0xD95D38 and split with `strtok` on space, comma and tab (0xC0C710), and each word is compared with the name byte by
  byte, case and all (0x6F08D8..0x6F0905). openblack's native matches the list with `script::name_lists::HoldsScript`, the
  same rule (2026-10-26). Tests `LandChangeScripts.StoppingAllScriptsButTheNamedOnesKeepsOnlyThoseNamedExactly`,
  `LandChangeScripts.StoppingAllScriptsButTheNamedOnesSplitsTheListOnSpacesCommasAndTabs`.
- **STOP_SCRIPT** (155, `GScript::StopScript` 0x6F0AA0, v1.42 exe, 2026-10-27) pops the list, keeps it at GScript +0x2C
  ("Jonty - Invalid ptr" when it is null, 0x6F0ADE, but it goes on) and calls fn_006F0A80, which calls `StopScripts`
  with sub_6F0880 itself as the filter: a task stops when its name is one of the list's words, split and compared as
  above. So a list of several names stops each of them: Lethys's taunt and the rival's confrontation together
  (refs/chl/lethysvortex.txt:84129), and the two-name lists of the missionaries (refs/chl/TheMissionaries.txt:62149),
  the spiritual healer (refs/chl/spiritualhealer.txt:92354) and Land 4's meteorites (refs/chl/land4meteorites.txt:117566).
  The room cameras call fn_006F0A80 too, for their scroll helps. openblack's native matches the list with
  `script::name_lists::HoldsScript` (2026-10-27; it compared the whole text before). Test
  `LandChangeScripts.StoppingScriptsByNameStopsEachOneTheListNames`.
- **STOP_SCRIPTS_IN_FILES** (172, `GScript::StopScriptsInFiles` 0x6F0C60, v1.42 exe, 2026-11-03) pops the list, keeps
  it at GScript +0x2C ("Jonty - Invalid ptr" when it is null, but it goes on) and calls `StopScripts` with sub_6F0930
  itself as the filter: a task stops when its source file is one of the list's words, split on space, comma and tab
  and compared with `_stricmp`, as STOP_ALL_SCRIPTS_IN_FILES_EXCLUDING's. The one shipped call is the Land 1 vortex's
  `stop scripts in files "CreatureGuide.txt"` (refs/chl/leavethroughvortexl1.txt:146).
- **STOP_SCRIPTS_IN_FILES_EXCLUDING** (352, `GScript::StopScriptsInFilesExcluding` 0x6F0B70, v1.42 exe, 2026-11-03)
  pops the scripts' list into +0x2C, then the files' list into +0x30 (the error when either is null), and calls
  `StopScripts` with sub_6F09E0: a task whose name sub_6F0880 finds in the scripts' list (case and all) is kept;
  otherwise +0x2C is pointed at the files' list for sub_6F0930 (without case) and put back, and the task stops when
  its source file is found. The one shipped call is the missionaries' `stop scripts in files "TheMissionaries.txt"
  excluding "CheckSailors"` (refs/chl/TheMissionaries.txt:136).

<a id="load-map-inside-the-temple"></a>
#### A LOAD_MAP while the player is inside the temple

- **The scripts while inside.** Going in pauses the game (`GoInsideCitadel` 0x553F83, `PauseGame(1)` when not
  multiplayer); while paused no game turn is due (`LocalTimerSaysDoATurn` 0x54C528), so `GGame::ProcessTurn`'s
  `GScript::Process` (0x54E693, `LookIn(0x7F)`) does not run. In sequence mode 1 `ProcessNetworkPackets` runs
  `Temple::ProcessGameTurn` 0x794A30 every 100 ms of the tick count instead (0x54CC88..0x54CCFF), whose `LookIn` takes
  only the run-while-paused types (the temple help and temple special scripts, 0x794A4F) (confirmed: xref, 2026-10-31).
- **The only LOAD_MAPs** are `LandControlAll`'s four (refs/chl/LandControlAll.txt:155488..155505), a plain script, so
  none of them runs while the player is inside.
- **The entry's own turn.** The tap on the entrance is applied in a game turn (packet 0x20 → `InterfaceTap`;
  `CitadelEntrance::InterfaceTap` calls `GoInsideCitadel` at 0x468F3B), and `PauseGame(1)` does not end that turn:
  `GScript::Process` (0x6EB6B0, which tests only GameFlags & 0x8000) still runs later in it. So a `LOAD_MAP` reached in
  that same turn runs with the player inside. Each land's control script ends inside or right after a cinema
  (`LeaveThroughVortexL1` 48797, `L3` 105758, `L2` 83668 after its `end cinema`; `L4` 124782..124786, a one second
  fade in after its `end cinema`), so it needs the entry tapped in the very turn the land's control script ends.
  `GScript::LoadMap` and `GGame::LoadMap` 0x552F40 then leave nothing: none of `LeaveInsideCitadel`'s nine callers is
  on that path, and the sequence mode and the pause are kept (only `GGame::Init`, the falling spell and the citadel's
  own entry and exit write +0x205A28, [the game clock](../engine/game-clock.md#pause)).
- **When that turn can happen** (read 2026-10-31 in refs/chl): a turn's taps and keys are applied before its scripts,
  and both the entrance's tap and the temple room keys are refused while a cinema holds the wide screen, so the entry
  must be applied in a turn after the last `end cinema` and be the turn `LOAD_MAP` runs. Land 1 sets `LeaveLandNow`
  inside its last cinema (48797) and `LandControl1` waits for it (68114) in its own run, and Land 3 sets
  `FinishedLand3` (105758) for `LandControl3`'s wait (113247), so their load can come a turn after the cinema's end;
  Land 4 fades in for a second after it (124782..124784); Land 2 leaves its control loop after `LeaveThroughVortexL2`
  (103019), whose last lines follow its `end cinema` (83659..83668), so the loop's next test decides it. A room key or
  the tap pressed in exactly that turn reaches it; a press a turn earlier pauses the game, and the scripts and the
  load then wait for the player to come out. The tutorial box's own load (sub_54C930) leaves the citadel first
  (0x54C96B), `LOAD_MAP` does not.
- **What the original does then** (read 2026-11-02, v1.42 exe): **the player stays inside the temple, the world paused,
  and comes out onto the new land.** The view mode +0x205A28 stays 1: its only writers are `GGame::Init` (0x54FCA4),
  the falling spell's film (0x5539D5 / 0x553A1C), `GoInsideCitadel` (0x554004) and `LeaveInsideCitadel` (0x553B1F),
  none on `LOAD_MAP`'s path; `ClearMap` (bw1-decomp `Game.cpp:1304`) and `GGame::LoadMap` (`Game.cpp:556`) neither
  write it nor call `PauseGame` (its 21 callers: none there; the map command 7, `PAUSE_GAME` at 0x714E21, is in no
  shipped map script), so the pause and the kept pause +0x2502C4 stay. With a temple, `ClearMap` only clears the
  challenge room's list (`ChallengeRoom::ChallengeClear`). The rooms' updates leave only on the temple's leave flag
  (`CreatureRoom::Update` 0x787120 tests `Temple::LeaveCitadel`), so the player stays until they leave themselves. The
  calling script goes on in that turn on the new land (`RUN LandControl2`), then no plain script runs until the player
  comes out. `LeaveInsideCitadel` 0x553A70 gives back the pause kept on the way in and reinitialises the island's
  camera mode as it is: the island camera is the one the new land's load placed (`START_CAMERA_POS`), as the temple
  draws through its own camera. The world room's map stays the one built on entry (`MiniMap::Init` from
  `WorldRoom::InitEngine`, [the map in the pool](../interface/temple-interior.md#the-map-in-the-pool)); its markers are
  drawn from the game's lists each frame, so they show the new land's temples and no creature.
- openblack (2026-11-02): `Game::ChangeLand` loads with `land_load::Resets::keepsTemple`, and
  `land_load::TempleBeforeLoad` / `TempleAfterLoad` (`src/LandLoadTemple.h`) keep the player inside:
  `TempleInterior::BeginLandChange` lets go of the creature's copy, the cave's smoke and a challenge chosen to replay,
  and gives the island's camera back for the load; `EndLandChange` makes the rooms again in the new registry, takes the
  island's camera as the load left it for the way out, puts the temple's camera back and pauses the world again (the
  clock's start for the land runs it). Every other load (a new game, a playground's start, a saved game, the debug
  menu's Load Island without the creature) still takes the player out first. Tests `TempleLandChange.*`. Not checked
  in a run of the original (it needs the entry tapped in the turn a land's control script ends); the creature room's
  copy and the cave's smoke after the load are unread (the copy is gone with the creature, which comes back only with
  the new land's `LOAD_MY_CREATURE` once the player is out).

<a id="what-a-land-change-keeps"></a>
#### What a land change keeps (and what only a script restart resets)

Read in the exe (2026-10-22, issue #206). `LOAD_MAP` resets only what `ClearMap` resets: it never restarts the scripts.

- **Who restarts the scripts.** `GScript::Reset` 0x6EB2D0 is called by `GGame::Init` (0x54F53A, a new game, before the
  map script), `GGame::StartPlaygroundGame` 0x555990 (0x55599B, then `GGame::LoadMap`), `GameOSFile::LoadAllGame`
  (0x558A62, a saved game), `GGame::Close` (0x54ECEE), `GScript::LoadBinary` (0x6EB618, the program read), the script
  library's creation (`fn_006EB2B0` 0x6EB2BC), the land script's script-load command (`fn_006EB220` 0x6EB242),
  `Config::ProcessOneGameTurn` (0x46B4AD) and `sub_641570` (0x6415F5). It calls `CleanGameForScriptReboot` 0x6EBBC0
  (0x6EB330, with a help system) and `HelpSystem::Reset` 0x5C5580 (0x6EB340), then sends both spirits home
  (`SpiritHome` 0x5C6670 with 2 and 1, 0x6EB354 / 0x6EB367).
- **The script-reboot key.** `CleanGameForScriptReboot`'s other caller is `GGame::ProcessTurn` (0x54E8D3), when
  `ScriptRebootRequested` [0xD019A9] is set: `DeleteAllScriptCreatedGameThings`, `StopAllTasks`, the clean, `StartScript
  ("KeepRunningControl")`, `TutorialState` = 0 and `SetInterfaceInteraction(0)` (0x54E8FA); the flag back to 0 at
  0x54E902. Only `GGame::ProcessKey` sets it (0x63F089): Escape (key 1) with g_game +0x205A10 == 0 (otherwise a
  requester), in a single-player game, in the game state +0x205A08 == 6, unless the help system's +0x45E8 and +0x45EC
  are both set, with `fn_006EBB50` true and [0xFA51DB] clear; after `SetupScreenFadeBackToNormal(0)`, only while
  `TutorialState` [0xD019A4] is not 0 (otherwise a text and `PauseGame(1)`). `InitStaticsValues` clears it
  (0x54A80D). +0x205A08 is the land number, so this is the Gods' Playground's Escape (land 6), and +0x205A10 the game
  over (its requester). The branch sets the key's "used" flag (ebx = 1 at 0x63F032) before the wide-screen test, so on
  the island Escape never reaches the bindable keys and the escape menu (0x63F2A4), whatever the gates after it say;
  `fn_006EBB50` is `IsFadeFinished` (the fade's step 0) and [0xFA51DB] the drawn fade colour's alpha byte (read
  2026-11-02 in the v1.42 exe). `TutorialState`'s writers are only `DEV_FUNCTION` 5 (1, 0x6FC280: each of
  `LandControlT`'s lessons runs it as it starts), F2's yes (1, 0x54C9A7, after the island's land loads and before
  `LandControlT` starts), the leaving question's yes `sub_54C9F0` (0, 0x54CA23) and the reboot (0, 0x54E8F0); its only
  reader is 0x63F077. `KeepRunningControl` is `LandControlT`'s free play (refs/chl/LandControlT.txt:1541): it starts the
  six `KeepRunning*` scripts, which make the Keeper and the scrolls again and wait for the player to pick a lesson.
  `DeleteAllScriptCreatedGameThings` 0x70D360 walks every slot in use (a thing, or references): a thing still
  available (vt +0x2C) is warned about when it is not in a script (vt +0x448); one the script created is deleted
  (`PuzzleGame::FullDelete(0)` for a puzzle game (vt +0x498), its `ToBeDeleted(0)` (vt +0xC) otherwise); any other is
  released when controlled (`ReleaseControlFromScript(thing, slot, 0)`), then out of the script (vt +0x43C with 0),
  with "Thing should be released! PANIC-GEt ME!" if still controlled; then `ScriptManage::ClearThingOnly` 0x70D810
  empties the slot's thing and created flag (+0x4, +0x8, +0xC) and keeps its references.
  **openblack** (2026-11-02): `input::playground_escape::OnEscape` (`src/Input/PlaygroundEscape.h`) with
  `Game::PlaygroundEscape`, before the temple's and the menu's Escape, while the menu is closed: on land 6 in a game
  that is not over the key is taken; nothing with a script's wide screen or a fade moving or drawn; otherwise the fade
  back to none at once (`FadeBackToNormal(0)`), and with a lesson marked (`ecs::events::PlaygroundLessonStarted`,
  from `DEV_FUNCTION` 5 and F2's yes) the restart at the end of the turn (`Game::RestartPlaygroundScripts`:
  `ScriptObjectsSystemInterface::DeleteAllScriptThings`, every task stopped, the clean, `KeepRunningControl` started,
  the mark cleared, the interface interaction 0). The clean is the part of the scripts' restart openblack ports that
  the reboot shares (`Game::CleanScriptsForRestart`: the hand demo, the intro, the interface interaction, the sun, the
  confirmation), with the close clipping off, the camera zone cleared, the dialogue-only sound 0, the alignment music 1
  and the bookmarks on; the rest of `CleanGameForScriptReboot` is as the scripts' restart has it in openblack (the
  dialogue control and the game speed kept, the camera stack, the hand's action, the SuperVillagers, the challenge
  room's records and the bars' fraction not written; the help system's frame writes the bars' fraction again from
  its own timer the next frame). A variable that names a thing the script only found still names it after the
  restart, where the original's slot is empty; `LandControlT`'s variables hold only things it made (its one finder,
  `get total event`, gives a count).
- **F2's yes, read to its end** (`sub_54C930`, the setup box's answer 0x2712, 0x54C946..0x54C9C1, 2026-11-18):
  `PauseGame(0)`, the set-active-box step (`fn_005136B0`), `SetupBox::WantKey` = 0, `LeaveInsideCitadel` when inside
  the temple, `SaveGameRoom::InstantSaveGame(20)`, `ScriptDLL::StopAllTasks`, `GGame::LoadMap(".\scripts\landT.txt")`,
  `sub_5530A0(1)` (GameFlags bit 0x2000, the creature-desires flag), `TutorialState` = 1 (0x54C9A7) and
  `GScript::StartScript("LandControlT")`. Nothing else: the yes sets no interface interaction, and `LandControlT` sets
  one only in `StopAllLand0Scripts` (refs/chl/LandControlT.txt 15245) and in its lessons. The no (0x2713) is
  `PauseGame(0)`, the set-active-box step and `WantKey` = 0.
- **The leaving question.** With no lesson marked, the island's Escape opens the game's question box
  (`GGame::DoAreYoSureLeaveLand0Requestor` 0x54CB90: the requester's callback `sub_54C9F0`, `MessageBoxA(text, 3, 0)`,
  the yes/no style F2's question uses) with help text 6907 (0x1AFB, read at 0x63F0BF in the v1.42 exe; bw1-decomp's
  1.20 names it `HELP_TEXT_NEWEST_GET_CREATURE_30`), then `PauseGame(1)`. Its no (0x2713) is `PauseGame(0)` and the
  box closed; its yes (0x2712) is `SetInterfaceInteraction(0)`, the creature-desires game flag cleared
  (`sub_5530A0(0)`, GameFlags bit 0x2000, which F2's yes set), `fn_00793380(20)` (the slot opener the save game room's
  load uses: `LoadGameFilename` and game mode 4 only when `20.sav` exists, so the game starts again from it once the
  loop ends, else nothing) and `TutorialState` = 0; the yes does not unpause, so with no file in slot 20 the game stays
  paused. **openblack** (2026-11-14): `Game::PlaygroundEscape`'s `AskToLeave` shows help text 6907 in the game's
  question box (`GameInterface::ShowGameQuestion`, asker `LeavePlayground`) and pauses;
  `input::playground_escape::AnswerLeave` (`src/Input/PlaygroundEscape.h`): no unpauses; yes sets the interface
  interaction 0, asks for slot 20's load at the next frame's start (`Game::LoadSavedGame`, as the save game room's
  load) and clears the lesson mark; tests `PlaygroundEscape.Leaving*`. The creature-desires flag (2026-11-18): F2's yes turns it on after the land change and the leaving yes turns it off before the load (`SetGatheringFlag`, `influence::SetInfluenceEverywhere`), so on the island every creature desire counts as activated and every player has influence everywhere, as the original (tests `PlaygroundKey.YesSavesStopsTheScriptsLoadsTheIslandAndStartsItsScript`, `PlaygroundEscape.LeavingYesLoadsTheGameSavedBeforeTheTripAndLeavesThePauseOn`; [mimicry](../creature/mimicry.md)).
- **Neither is reached from `LOAD_MAP`**: `GScript::LoadMap` 0x6FB320 calls only `RenderLoadingFrame` and
  `GGame::LoadMap` 0x552F40, which calls `ClearMap` 0x552BB0, releases the landscape and the island, puts the interact
  desire to 0 and reads the map script. What the script restart resets, and what a land change does with it:

| State | The script restart | A land change (`ClearMap`) |
|---|---|---|
| The help system: its texts, the message sets' sent turns and counts, the category turns, the banter count, the wide screen (the cinema bars), the icons, the text history, the help switch +0x45F8 and the speaker override | `HelpSystem::Reset` 0x5C5580 (callers: `HelpSystem::SetToZero` 0x5C54D5 and `GScript::Reset` 0x6EB340 only) | **kept** |
| The bars' fraction [0xEB9950] | 0 (0x6EBBCF), and `HelpSystem::Reset` then snaps the bars (`fn_005C6C40` at 0x5C55DD: the slide's timer −FLT_MAX after its `SetWideScreen(0, 0)`), so the help system's next frame (`fn_005C6BB0`, from its timer +0x45F0 through `GetWideScreenPercentage` 0x5C6B60, at 0x5C6C00) writes 0 again: the bars go at once, no slide ([screen fade and cinema bars](../interface/screen-and-readouts.md#screen-fade-and-cinema-bars)) | not written; the help system's frame writes it again from its own timer every frame, so it follows the help system's wide screen, which a land change keeps |
| The advisors (both spirits) | sent home right after `HelpSystem::Reset`, inside the same help-system test: `SpiritHome(2, 0)` (0x6EB354, the evil one first), then `SpiritHome(1, 0)` (0x6EB367); arg 0, so each flies off (`fn_005C3590`), as a non-Help script's release does | **kept** where they are: `SpiritHome` 0x5C6670's callers are `ClearDialogueControl`, `SaveTextOnTempleEntry`, `ResetFOV`, `GScript::Reset` and the spirit natives (`SPIRIT_HOME`, `SPIRIT_DISAPPEAR`, `START_` / `END_SPIRIT_CONTROL`); none is reached from `ClearMap` or `GGame::LoadMap` |
| The script fade: its step GScript +0xB0, its alpha +0xB4 and its colour +0xB8..+0xBB (the alpha byte at +0xBB), which `ProcessFade` 0x6EB9D0 copies to the drawn colour [0xFA51D8] every call | all 0: the colour's four bytes at 0x6EB3D2..0x6EB3E4, the step and the alpha at 0x6EB433 / 0x6EB439, at the end of `GScript::Reset`, after the help system's reset and the spirits | **kept**: `SetupScreenFadeTo` 0x6EBA90 is called only by `OnNewGame` (0x55397F) and `SET_FADE` (0x6FCDF6), `SetupScreenFadeBackToNormal` 0x6EBB00 only by `GGame::ProcessKey` (0x63F072), `PSysGlobal::StartAVISequence` (0x68F471, 0x68F4E9) and `SET_FADE_IN` (0x6FCE2B); none from `ClearMap` or `GGame::LoadMap` |
| The close clipping [0xD1A2F8] | 0 (0x6EBBEF) | **kept** (its only other writer is `SET_GRAPHICS_CLIPPING`, 0x708C77) |
| The camera's modes (a script mode, a dual mode) | `ClearCameraStack` 0x442FE0 (0x6EBCD8) | **reset** the same way: `ClearCameraStack` at 0x552C12 deletes every mode and makes a new `CameraModeNew3` |
| The camera's field of view (GCamera +0x1A8) | not written | **kept**: `SetCameraFov` 0x443680 is called only by the GCamera constructor (0x441A83, 70 degrees at once), `START_CAMERA_CONTROL` (0x6ECE48), `SET_CAMERA_LENS`, `RESET_CAMERA_LENS`, `SET_CAMERA_POS_FOC_LENS` and `MOVE_CAMERA_POS_FOC_LENS`; a land change keeps the camera (only `GGame::Init`'s new game deletes it and makes it again) |
| The interface interaction: the level GScript +0xA4, the interface's limit bits (GInterface +0x28), the hand's reach (CHand +0x4838), the ControlMap switches (+0x652C / +0x6530) | `SetInterfaceInteraction(0)` 0x70B220 (0x6EBD10), and the same fields written before it (0x6EBC77 .. 0x6EBCFE) | **kept**: `SetInterfaceInteraction`'s callers are only the native, the reboot, `GScript::Load` and a requester's answer (`sub_54C9F0` 0x54CA04); `CHand::OnClearMap` 0x46E8C0 does not write the reach |
| The camera features and the auto-pitch (`CameraHelp`) | `EnableCameraFeatures(0x1BF, -1)` (0x6EBCAE), then the level's | **reset** by `ClearMap` itself: `EnabledFeatures` = 0x1BF (0x552E74), `AutoPitchParam2` = 75.0 (0x552E7E), `AutoPitchParam1` = 0x3F060A92, 0.5235988 (0x552E88) |
| The script's switches: draw the leashes +0x78 (1), +0x7C (0), draw the highlights +0x80 (1), the creatures' sounds +0x84 (1), the dialogue-only sound +0x90 (0), the alignment music +0x94 (1), the music line +0x98 (0), the beats +0x9C (0), the citadel interface +0xA0 (1) | `GScript::Reset`'s own writes (0x6EB2F4 .. 0x6EB318, 0x6EB403 / 0x6EB409); +0x90 / +0x94 also in the clean (0x6EBD29 / 0x6EBD2F) | **kept** (the GScript is not made again) |
| A hand demo playing | `GInterface::EndPlayBack` 0x5DB3F0 (0x6EBCA2) | **kept** (`EndPlayBack`'s other callers: `StartPlayBack`, the demo's end `fn_005DAEE0` and the task-stop callback) |
| The intro's light, hand and debug camera | `Intro::ReleaseAll` 0x5DFC40 (0x6EBBFB) and g_camera_mode [0xEA9EC8] = 0 (0x6EBC0C) | **kept** (`Intro::ReleaseAll`'s other caller is `PLAY_JC_SPECIAL`'s `ThingJCSpecial` 0x70910E) |
| A sun a script hid (SET_SUN_DRAW, [0xFA2760]) | 0 (0x6EBBF5) | **kept** |
| The bookmarks' keys (`Bookmark::ShowBookmarks` [0x9CD384]) | 1 (0x6EBD04) | **reset** to 1 too: `InitStaticsValues` 0x54A81E, from `ClearMap` (0x552F18) |
| The SuperVillagers | all released (0x6EBBE0) | **reset** the same way (`ClearMap`'s own loop) |
| The challenge room's records | `ChallengeRoom::ChallengeClear` 0x784DE0 (0x6EBC00) | **reset** too, with a temple (0x552DD2) |
| The sound confirmation (START_ANGLE_SOUND / CHL 348) | `GConfirmation::Stop` 0x71A640 (0x6EBD18) | **kept** (`Stop`'s other callers are the two natives) |
| The game speed a script set | `ActualEndGameSpeed` 0x6FAA60 (0x6EBD0A) | kept with its owner (as openblack keeps it) |
| The dialogue control | `HelpSystem::ClearDialogueControl` 0x5C67E0 (0x6EBC27) | kept (as openblack keeps it) |
| The day / night clock: the visual time, its target and step, the scale (`GAME_TIME_ON_OFF`), the cycle and a `MOVE_GAME_TIME` going on | not written: `GLandAlignement::Open` 0x5E1D10, at the new game's `LOAD_LANDSCAPE`, sets noon and the default cycle once per game ([day and night](../world/day-and-night.md#clock)) | **kept**: `Open` does nothing until `GGame::Close`'s `GLandscape::Close` clears its flag [0xD1A264]; `GGame::LoadMap` only releases the landscape (`LH3DLandscape::Release`) |
| The hand's packets: the session's list and the send buffer (g_game +0x5318) | not written | the session's list **emptied** (`GGame::ResetState` 0x5557A0 → `LHSession::EmptyEventQ` 0x5557B9); the buffer **kept** (only the GGame constructor's `ClearVariables` 0x54BF20 and the flush write it) ([the packets](../hand/states.md#the-hands-state-and-packets-in-openblack)) |
| The interface status: the synced hand, its turn motion, the last-sent sync values and countdown, the status's throw | not written (`GInterfaceStatus::SetToZero` 0x5DBA00 runs only from `GGame::Init`'s players' set-up) | **kept**; only `CHand::OnClearMap` 0x46E8C0 (the last released object and its countdown, the held object) and `GInterface::Validate`'s conditional end of the action run ([clearing on a new land](../hand/states.md#clearing-on-a-new-land)) |
| The particles: every running effect and container, the town belief sprites, the explode queues, the fireball and lightning counts, the draw-offset decay | not written | **reset** the same way: `PSysGlobal::OnClearMap` 0x68F820 (0x552DFE) → `fn_0068F870` (0x68F843) → `fn_00672250` on the PSys manager [0xD4E0E8] (ten list clears), `fn_0069B720` (the belief sprites' count 0xD4ED08), `fn_006811D0` / `fn_00681200` (the explode queues), `fn_00692F30` / `fn_00693770` (the fireball and lightning counts), `fn_006A8460` (sprites), `fn_0068F660` (0xD4EBF8 / 0xD4EBFC 0); the ten inner list clears were not compared one by one |
| The magic: the players' magic types held (GPlayer +0x970, 42 dwords), the nine tribal powers +0x68 and the wonders' sums +0xB8, the spells, fires, shields, storms and influence circles | not written | **reset** the same way: `GPlayer::OnEndOfClearMap` 0x64CD00 for each player (0x552DE1: `ClearMagicTypesEnabled` 0x64C200, the floats back to 1.0 at 0x64CD19..0x64CD30), `InfluenceCircle::Reset` 0x826C50 (0x552C21), and the things themselves deleted by `GlobalGameLists::ClearMap` 0x591520 (its thing lists, `LH3DStorm::ReallyKillAll`, `GMap::Clean`); compared in kind, not field by field |
| The script-created things | `DeleteAllScriptCreatedGameThings` 0x70D360 (0x6EB381), then the slots emptied (`fn_0070CEB0`, 0x6EB396) | the things **deleted** (`GlobalGameLists::ClearMap` at 0x591929 calls `DeleteAllScriptCreatedGameThings`), the slots and the variables **kept** ([a variable holding a thing of the land before](#a-variable-holding-a-thing-of-the-land-before)) |
| A film playing | not written | **kept**: `DeleteVideo` 0x54A940 has no caller in `ClearMap` or `GGame::LoadMap` (its callers: the video's own poll and draw, `PlayFullScreenMovie`, `GGame::ToBeDeleted`); a film pauses the game, so no script reaches `LOAD_MAP` during one |
| The sequence mode (g_game +0x205A28: 1 inside the citadel, 2 the falling spell) | not written | **kept**: its only writers are `GGame::Init`, the falling spell's start and end and the citadel's entry and exit ([the game clock](../engine/game-clock.md#pause)) |
| The tooltip's icon (HelpSystem +0x2C) | deleted (`HelpSystem::Reset` → `ResetIcons` 0x5C5610) | **kept** drawn: `InitStaticsValues` puts only the tooltip's globals back; the new land's first tooltip turn (fn_005C9D00) deletes it, or keeps it when the same text comes back ([tooltips](../interface/tooltips.md#resets-and-a-new-land)) |

#### The scripts' restart's other writes

The rest of `GScript::Reset` 0x6EB2D0 and `CleanGameForScriptReboot` 0x6EBBC0 (read 2026-10-22, #206; the GScript
fields by bw1-decomp `Script.h`, after an 8-byte `Base`). None is written by a land change.

| Write | What it is | openblack |
|---|---|---|
| +0x08 = 0 (0x6EB2EB), +0x10 = 0 (0x6EB3EB) | the countdown timer's on (`CountDownTimerEnabled`, which `COUNTDOWN_TIMER_EXISTS` reads) and shown (`CountDownTimerVisible`); its turns left +0x0C stay | ported: `script_countdown::OnScriptsRestart` from `Game::ResetScripts` |
| +0x88 = 0 (0x6EB3FD) | a hand demo's pending trigger: set by the playback (fn_005DAEE0), read and cleared by `HAND_DEMO_TRIGGER` (`ScriptIsHandDemoTrigger`), cleared by `PLAY_HAND_DEMO` | ported: `hand_demo::ConsumeTrigger` from `ResetScripts` (`hand_demo::End` keeps it, as `EndPlayBack` does) |
| the local player's creature +0x10C0 = 0 (0x6EB3A5..0x6EB3CC: player +0xA4C, its creature, when it has one) | `CREATURE_IN_DEV_SCRIPT`'s flag, which `CreatureMental::SaveMind` writes to the mind file; `StartPlaygroundGame` restarts the scripts (0x55599B) before `GGame::LoadMap`'s map clear saves the creature (0x552CE9) | ported: `player_creature::EndMyCreaturesDevScript` in `Game::ChangeLand`, before the save, when the load restarts the scripts |
| [0xD95C04] = 1 (0x6EB2EE) | where `FindFreeScriptGameThingSlot` 0x70CEE0 starts looking for a free slot (its only other writer) | none: openblack's script objects have no slot numbers to search (`ScriptObjectsSystem::Register`) |
| [0xD95C0C] = 0 (0x6EB2DF) | the program-loaded flag (`Dat_00D95C0C`, `Reset` / `LoadBinary`) | goes with the program's reload |
| +0x3C, +0x4C, +0x50, +0x6C = 0 | per-native loop state: +0x3C the native's take-control flag, set before every native from the function table (sub_6EC750, registered by fn_006EB1D0), read by `GetScriptGameThing` and `LoopFnCheck`; +0x4C / +0x50 `ATTACH_TO_ID`'s and `CreateDance`'s; +0x6C the loop callback the `*Loop` natives set and `LoopFnCheck` calls | none needed: written again before each use (openblack's `ScriptObjects::EnterNative` for +0x3C) |
| +0x2C, +0x30 = 0 | the stop natives' file lists (`STOP_SCRIPT`, `STOP_SCRIPTS_IN_FILES`, `STOP_ALL_SCRIPTS_EXCLUDING`, ...: sub_6F09E0 and its callers) | none needed: `script::name_lists::HoldsFile` keeps no list |
| `CreditTextItem::ResetClip(0)` 0x50B040 and `Reset(0)` 0x50AC50 of each item of the list [0xCADB68] | the script texts of `GAME_DRAW_TEXT`, `GAME_DRAW_TEMP_TEXT` (which add to the list) and `FADE_ALL_DRAW_TEXT`: each faded out at once (+0x814..+0x81C 0); and the clipping window's | ported: `CinematicDirectorSystem::OnScriptsRestart` (`Game::ResetScripts`) fades the texts and the clipping window at once, [the texts](../interface/screen-and-readouts.md#the-scripts-screen-texts), [the window](../interface/screen-and-readouts.md#the-scripts-clipping-window) |
| `fn_006F69A0` on `g_scriptDLL` (0x6EB37C), then `DeleteAllScriptCreatedGameThings` 0x70D360 (0x6EB381); with the argument not 0 and a game, last of all `GScript::LoadBinary("Challenge.chl")` (0x6EB448..0x6EB459) | ScriptDLL +0x24..+0x30 = 0 and its `Reboot` (+0x6C) with the transport (+0xC): the script library's `Reboot` (ScriptLibraryR.dll export 0x10002570, body 0x10007D60) empties every list, tasks, variables, scripts and code; then the things the scripts made go; then the program is read again (`Reset(0)` once more, the read, the loaded flag and `AutoStart`, [the program's start](#the-programs-start)). The argument is 1 from `GGame::Init`, `StartPlaygroundGame` (0x555999), `GGame::Close`, `LoadAllGame` (ebp = 1 from 0x5587D6), `Config::ProcessOneGameTurn` and the library's creation; 0 from `LoadBinary` and the land script's script-load command (read 2026-11-08) | ported: `Game::RestartScriptProgram`, last of the restart (`land_load::Resets::program`, from `LandSystem::PrepareNewLand`): `LHVM::Reboot`, `ScriptObjectsSystemInterface::DeleteAllScriptThings`, then `LHVM::Restart` of the program the game read at its start; only once the game has read it (the first land reads it after its map script). A skirmish's start reads it too and starts its auto-start list, as `StartPlaygroundGame`'s `Reset(1)` does, with no story script (`new_game_choice::RunsTheStory`, 2026-11-08) |
| `CleanGameForScriptReboot`: `g_b_we_are_inside_citadel@LH3DSky` [0xFA2760] = 0 (0x6EBBF5) | the same global `SET_SUN_DRAW` writes, despite its name (the row "A sun a script hid" above) | ported (`ecs::sun_draw::ShowAgain`) |
| `CleanGameForScriptReboot`: `CameraExclusion::ResetExclusionFile` 0x455320 (0x6EBCB4) | the camera zone back to none: `RemoveByID`, `UseExclusions` 1, the force field off and its points 0, the two max flags 0, both limits 500.0 | the same as the map's clear, which calls it too (0x552D5F, after `RemoveAll` 0x552D59): openblack clears them in both, `CameraZoneSystemInterface::ClearForScriptsRestart` in `Game::ResetScripts` and `ClearMap` at the map's clear ([player camera](../camera/player-camera.md#openblack)) |

#### A variable holding a thing of the land before

The original keeps the challenge and its variables: `GScript::LoadMap` 0x6FB320 calls only `RenderLoadingFrame` and
`GGame::LoadMap`, and the script things' table (0xD967F8, 511 slots of 0x14 bytes from slot 1) is emptied only by
`fn_0070CEB0`, whose one caller is `GScript::Reset` 0x6EB2D0 (the call at 0x6EB396), not reached from `LOAD_MAP`. A variable holds a
slot number; the slot keeps the thing as a `BaseInfo` {+4 the unique id, +8 the heap offset} (`BaseInfo::Set`
0x436BB0 → `Base::SetInfo` 0x436B20). The unique id comes from the object heap's counter
(`UniqueKeyHeap::UseUniqueId` 0x7E1900: +0xBC, then +1), a deleted object's key is set to 0
(`UniqueKeyHeap::Delete` 0x7E18B0), and `BaseInfo::GetBase` 0x436B80 gives the object only while the id at its
address is the same (`IsUniqueIdAtAddressTheSame` 0x7E19F0). So once the land's things are deleted
(`GlobalGameLists::ClearMap`) the variable's slot gives no thing (`GetScriptGameThing` 0x70D220 warns and returns 0),
and never a new land's thing, even one made at the same address. A slot is handed out again only when it has no
reference and an empty `BaseInfo` (`FindFreeScriptGameThingSlot` 0x70CEE0: +0x10, +4 and +8 all 0), so a slot a
variable still holds is never given to a new thing; the slots without references are freed by `fn_0070D480` at
`ClearMap`'s `ValidateScriptVariables`. The heap's counter goes back to 1 only in
`UniqueKeyHeap::SetToZero` 0x7E1780, called through the heap's table at 0x553358 (`sub_5532F0`, which has no caller), never on a land change.
The slots themselves: [The script's things](script-commands.md#the-scripts-things-scriptmanage-slots).

### The writers

The original can write an object back as the land-script line that makes it again. Each class has its own
`SaveObject` (vt +0x82C). The vortex uses it to carry what an In vortex swallows to the next land (`vortex.txt`,
[The vortex](../world/vortex.md)); the land editor's save uses the same writers. These are their only users: a saved
game's world file is written by each class's binary `Save` (vt +0xEC) and read by its `Load` (vt +0xE8), in the
layout of [Saved games](../engine/saved-games.md#the-world-file). The line format is in
[The line format](../formats/land-and-script-files.md#the-line-format); the reading side is
[The map script reader](map-script-reader.md#the-map-script-reader-lhscriptx).

#### The command text

- `GSetup::GetCommandAsText` 0x715130 → `LHScriptCommandX::GetCommandAsText` 0x7E7FB0 gives the printf format of a
  command: the name and "(" (`strcpy`, `strcat`, 0x7E7FBE..0x7E7FD5), then per type letter (the 12 letters,
  letter − 'A' through the byte table 0x7E8078 and the jump table 0x7E8064, 0x7E7FE1..0x7E802A) A `"%s, "` (0xC34DDC),
  L `"\"%s\", "` (0xC34DE4), N `"%d, "` (0xBE83AC), F `"%f, "` (0xC34DD4); the last ", " is cut when anything was added
  (0x7E8035 / 0x7E8042), then `")\n"` (0xC22098, 0x7E8047). The names come from the table 0xC20F00 (16 bytes per
  SCRIPT_FEATURE_COMMANDS entry, the name first).
- `MapCoords::ConvertToText` 0x602880: `sprintf "\"%0.2f,%0.2f\""` (0xBF4198, the quotes in the literal) of x, then z,
  each (double)(fixed × 10.0f × 2^-16) on the x87 (`fild`, `fmul [0x930050]`, `fmul [0x8AC41C]`; with the FPU at 24
  bits, as `fn_007DEE00` sets it (`and cw, 0xFCFF` at 0x7DEE0D), the first product is rounded to a float and the
  second is exact).
- The exe's CRT `sprintf` 0x7C57D2 rounds the digits of `%0.Nf` **half up** (0.625 → "0.63", 2^-7 → "0.007813"), where
  the UCRT and glibc round half to even.

#### Every writer

- Every writer first calls `CheckAndSetSaved` 0x56FEF0: an object whose GameThing +0xC already equals
  GlobalSaveCount [0xD99710] has been saved in this pass and is skipped. The count goes up (`inc word`) in
  `SaveAllMap` 0x7183AE, `fn_00718C10` (at 0x718C93, and near 0x719154) and the VortexSave constructor 0x76F84E.
- The position written is `MapCoords − at` when an `at` is given (the vortex's In, `MapCoords::operator-` 0x6055C0).
- A writer that returns 0 (`xor eax, eax`) does not save the object (VortexSave's write fails for it); one that
  returns 1 without writing leaves it to its parent, or nothing is needed.

#### The physics classes

| Writer | Used by | Skips when | Line |
|---|---|---|---|
| MobileStatic 0x6088E0 | MobileStatic, Rock, Fragment | +0x7C set | `CREATE_MOBILE_STATIC(pos, info, altitude, x, y, z, scale)` |
| MobileObject 0x607270 | MobileObject, Ball | +0x58 set | `CREATE_MOBILEOBJECT(pos, info, ftol(y × 1000), ftol(scale × 1000))` |
| Pot 0x66D550 | Pot, the piles | it is part of a structure (a storage pit's or a workshop's pile, 0x66DA00) | `CREATE_POT(pos, info, resource type, amount)` |

- MobileStatic and MobileObject then mark every identical object (the same class, info and MapCoords: x, z and the
  altitude) as saved, so a stack is written once: MobileStatic 0x608A20..0x608A9E, MobileObject 0x607366..0x6073E6
  (`FindType(MapCoords, OBJECT_TYPE)` 0x6045C0 over the cell). MobileObject's pass goes through `FindTypeOnMap`
  (0x601668) filtered on the info's object type (+0x10): MOBILE_OBJECT 20 only, so a Ball (type 15) never marks its
  twins.
- **MobileStatic** `SaveObject` 0x6088E0: `CheckAndSetSaved` at 0x6088F1; the position 0x6088FE..0x608929; +0x7C (an
  Object*: what it belongs to) checked at 0x60892D; `GetScale` (vt +0x120), `GetZAngle` (+0x50C), `GetYAngle`
  (+0x508), `GetXAngle` (+0x504), each as a double (0x608947..0x608977): the stored angles as they are. The info's
  index = (+0x28 − 0xD3A6D8) / 0x12C and the altitude +8 as the vertical offset (0x60897D..0x6089A5). An
  `IsTownArtifact` (vt +0x800) object writes `TownArtifact::SaveObject` 0x4269C0's own line instead
  (0x6089F2..0x608A1B).
- **MobileObject** `SaveObject` 0x607270: `CheckAndSetSaved` at 0x60727B; the position 0x60728C..0x6072BB; +0x58 (what
  holds it) checked at 0x6072BF; `ftol(GetYAngle × 1000.0f [0x8AB228])`, `ftol(GetScale × 1000.0f)`, the info's index
  (+0x28 − 0xD38448) / 0x114 (0x6072CF..0x607301).
- **Pot** `SaveObject` 0x66D550: `CheckAndSetSaved` at 0x66D55A; the position 0x66D569..0x66D59B; `IsPartOfStructure`
  (vt +0x860) at 0x66D59F → nothing (0x66D632). A plain Pot's (0x55D4B0) is 0; a PotStructure's (0x66DA00) is its
  +0x78 structure when that `IsAvailable` (vt +0x2C); 0x66DA00 also clears +0x78 when its owner is not available. The
  info's index (+0x28 − 0xD4C660) / 0x144, `GetResourceType` (vt +0x690), the amount +0x70 (0x66D5AD..0x66D5D7).
- **A fragment is written as a rock**: its constructor gives every fragment GMobileStaticInfo row 2 (0xD3A930), Rock
  (`Fragment::Fragment`, 0x76E9E4). It comes back on the next land as a plain rock.

#### Other writers

- **DeadTree** `SaveObject` 0x511430 (`DeadTree::SaveObject`): `CREATE_DEAD_TREE` (43, "ALNFFFF"). `CheckAndSetSaved` at 0x511439; the position
  0x511446..0x511478; the player `GetPlayer` (vt +0x1C), else the neutral player (g_game +0x205A5B, `NeutralPlayerIndex`,
  the byte `GameThing::GetPlayer` 0x570130 reads; 0x51148C..0x5114A6), its name from the
  table 0xBFF094 (`GetPlayerNumber` 0x64A790) (0x51147C..0x5114BB); `GetZAngle`, `GetYAngle`, `GetXAngle`, `GetLife`
  (vt +0x11C), each a double (0x5114C4..0x5114F4); the tree info's index (+0x94 − 0xDA3AD8) / 0x140
  (0x5114FA..0x511512).
- **OneOffSpellSeed** `SaveObject` 0x72AB80 (`OneOffSpellSeed::SaveObject`): `CREATE_ONE_SHOT_SPELL_PU` (84, "AL"; not 83). `CheckAndSetSaved` at
  0x72AB8A; the position 0x72AB99..0x72ABCA. The name (0x72ABCE..0x72ABDA) is `GetMagicInfo` 0x72A610 (the seed's info,
  `GetMagicInfoFromPULevel` 0x72AFE0 at its power-up level +0x78: the base one when that level has no magic type) →
  `GetMagicInfoText` 0x5FB3F0 = `GetMagicEffectInfo` 0x5FB680 of that GMagicInfo's magicType (+0x10, the table
  0xD37D10) + 0x34 (debugString), as `GetInfoFromText` reads it.
- **Scaffold** `SaveObject` 0x6EAF30: `CREATE_SCAFFOLD` (44, "NANNN"). `CheckAndSetSaved` at 0x6EAF3A; the position
  0x6EAF49..0x6EAF77; +0x58 (what holds it, as MobileObject's) set → nothing (0x6EAF7B, returns 0); the town's number
  (`GetTown` vt +0x48 = +0x8C, then its +0x5B4; −1 without a town, 0x6EAF8C..0x6EAFA2); `ftol(GetYAngle × 1000.0f)` and
  `ftol(GetScale × 1000.0f)`; the info's index (+0x28 − 0xD959D0) / 0x128 (0x6EAFDC..0x6EAFF3). The line is (town,
  position, row, angle, size). openblack writes it for the vortex (`vortex_save_lines`, `ScaffoldLine`).
- Bonfire (0x4398A0), Villager (0x751AF0), Abode, Tree, Feature, Creature and some forty other classes have their own
  writers.

#### The footpath file

The footpaths are also saved in their own file (`.fot`): `GFootpath::Save` 0x535E00 writes the nodes, then +0x20;
`GFootpathNode::Save` 0x538D70 writes its MapCoords +0x18, then the byte +0x14 (the flags); a node is 0x30 bytes
(constructor 0x534CF0(coords, a, b)). `GFootpath::LoadAll`
makes a `new GFootpath` per saved footpath (the constructor 0x534EB0 pushes it at the list's head), and
`GFootpathLink::LoadAll` (0x536D9E) resolves each link save as it is read (0x536FA0): to the MultiMapFixed or the
planned abode at its point, else deleted.

#### The map's clear, step by step, against openblack

`GGame::LoadMap` 0x552F40 runs `GGame::ClearMap` 0x552BB0, releases the landscape and the island, sets the interact
desire to 0, reads the next land's set-up file (`GSetup::LoadMapFeatures`) and assigns the towns' features
(`Town::AsssignTownFeature`). The clear's calls, in their order (`xref.py callees 0x552BB0`; bw1-decomp Game.cpp:1326),
beside openblack's (`Game::ChangeLand`, `LandSystem::PrepareNewLand`, `LandSystem::ResetRegistryForNewLand`). Read
2026-12-02. Match: openblack does the same at its map clear. Unchecked: not yet compared. Not in openblack: a state
openblack does not have.

| The original's clear | openblack | |
|---|---|---|
| `LHResetFPU` (first and last) | none: the FPU's precision mode, which openblack does not switch | not in openblack |
| the clearing-map flag set, the villager name and info flags off, the game over cleared | `GameEndSystem::Reset`; the villagers' names and details were kept across the clear: now turned off (`land_load::TurnsVillagerLabelsOff`, car labels-off-at-clear) | different, fixed |
| every `SuperVillager` released | `super_villager::ReleaseAll` | match |
| `GCamera::ClearCameraStack` | `camera_checks::ClearStack` (every mode, then a new player's mode) | match |
| `MPFEData::Reset` | none: the multiplayer front end's data (online parked) | not in openblack |
| `InfluenceCircle::Reset` | the influence rings are entities, gone with the registry | match |
| the start camera's coordinates at 0 (set by the set-up file's `START_CAMERA_POS`, read at a new game's start: zero means the citadel) | `RegistryContext::startCameraPlace`, which `START_CAMERA_POS` sets; `Registry::Reset` makes the context again, the place at 0 (read 2026-12-05) | match |
| the local creature's mind and physique saved (`SaveMind`, `Save3D`) | `player_creature::SaveMyCreatureAsTheMapClears` | match |
| `CameraExclusion::RemoveAll`, `ResetExclusionFile` | `CameraZoneSystem::ClearMap` | match |
| `ResetCameraModeNew3` (the camera's places to keep out of again, the red cross no longer held back, the player mode's statics at 0) | `CameraZoneSystem::ClearMap`, `RestartHandIcons`, the player's mode made again (`camera_checks::ClearStack`) | match |
| `PhysicsObject::DeleteAll` (twice) | the physics objects go with the registry | match |
| `CHand::OnClearMap` | `HandSystem::ResetTurnState`, `ProcessStatusAtClearMap` (a held thing leaves the hand) | match |
| `GAudio::ReleaseAllThingMusicInfo`, `GAudio::Reset` (twice) | `audio::ClearMap` | match |
| `GScript::ValidateScriptVariables` (twice) | the scripts' objects let go of the land's things (`RemoveReference`) | match |
| `GlobalGameLists::ClearMap` | the lists are the registry's, emptied | match |
| `ChallengeRoom::ChallengeClear` (with a temple) | the challenge records let go of their things and go | match |
| `GPlayer::OnEndOfClearMap` per player (the computer player's, the magic types enabled cleared, the tribal powers at 1) | `PlayerSystem::KeepForNextLand`, `ComputerPlayerSystem::KeepForNextLand`; the magic types enabled and the tribal powers: `magic::players::Reset` puts every player's magic back to `PlayerSystem::MagicAtStart` (no holder of any magic type, each tribal power and most tribal power 1), keeping only the miracles ever had (`everEnabled`, not touched by the original's clear either); the original keeps the "all magic" flag (`AllMagicEnabled`), which only its developer cheats set, where openblack's goes (read 2026-12-05) | match |
| `Bookmark::ClearAll` | `CameraBookmarkSystem::Initialize` (every bookmark again, unset) | match |
| `ScriptHighlight::OnClearMap` | `script_highlight::OnClearMap` | match |
| `FireFly::OnClearMap` | `ClearFireFlies` | match |
| `PSysGlobal::OnClearMap` | `ParticleSystem::Reset` | match since 2026-12-03 (the towns' belief-sprite queue, fn_0069B720, was not emptied before: `ecs::town_belief::ClearBeliefSprites`) |
| `GInterface::Validate` 0x5D05F0 (`InterfaceActionValidateObjectsForStates`, then each interface status's pass) | `HandSystem::ValidateAtClearMap` and `ProcessStatusAtClearMap` ([the hand's states](../hand/states.md), read there 2026-10-22; checked against it 2026-12-05) | match |
| `GBaseOnly::ReleaseAll`, every dance deleted, `GameThing::ProcessDeadList` (twice) | the registry's reset | match |
| `GGame::ResetState` | the turns, the seeds and the packets' session (`SetTurn`, `game_random`, `game_packets::ClearSession`) | match |
| `GameStats::ClearAll` | `game_stats::ClearAll` | match |
| the camera help's features (0x1BF), its pitch height 75 and angle 30 degrees | `camera_help::Reset` | match |
| `HelpProfile::AccumulatedTime` at 0 | `help_profile::OnClearMap` | match |
| the landscape's draw list emptied, a rebuild asked | the draw-list rebuild asked before and after the objects go | match |
| `ResetBlockersForClearMap` (the wall hug's cache of landscape blockers deleted) | none: openblack keeps no such cache (none found in its source) | not in openblack |
| the climate pointer at none | the climates are entities, gone with the registry | match |
| `GSoundMap::Reset` | `audio::ClearMap` (the SoundTags) | match |
| `GTerrainMap::Clear` 0x735540 (a count of each atmosphere type per 16 by 16 cell block, filled by `GTerrainMap::Init` at a land's open) | none: the counts' only reader, sub_7356E0, is never called (no call or reference), and the Ghidra export's only other access to the map is `GGame`'s destructor (read 2026-12-05) | not in openblack |
| every `PowerSpinRunner` deleted (the tribe's name round the hand and every column still rising) | `hand_fx::OnClearMap` deletes the ring and the columns; they were kept across the clear until 2026-12-05 | different, fixed |
| `Forest::OnClearMap` | `ClearForests` | match |
| `Creature::OnClearMap` 0x47D830 (the help invalidation's turn [0xC82850], the forced action [0xC64148], the leash's override of the scripts [0xC64150], the impressive spells' turns [0xC64154..0xC64164]) | the help's last told turn: kept across the clear until 2026-12-05, now 0 (`CreatureHelpSystem::OnClearMap` from `LandSystem::PrepareNewLand` on a map clear; read by `SendCandidateHelpScript` 0x4CA0F4, so a message raised on the new land's turn 0 waits); the impressive miracles' cast turns are in `RegistryContext::impressiveMiracleCastTurn`, made again with the registry; the leash's override is never set but here, and openblack takes it as 0; the forced action's flag is not in openblack (its readers, the answers to another creature's requests to play, to be friends and to learn from it, `RespondToRequestToPlay` 0x4F635A and the two after it, are not ported) | different, fixed (the help's turn); match (the impressive turns, the leash); not in openblack (the forced action) |
| `GSpecialVillagerInfo::OnClearMap` | the special villagers go (the land change's readout) | match |
| the clearing-map flag cleared, `GLandBalance::Init` | `land_balance::Reset` | match |
| `ClearAllStuff` (the street lights and the roots piles released) | entities, gone with the registry; `night_lights::Clear` | match |
| `InitStaticsValues` 0x54A780 (bw1-decomp Game.cpp:405, the same fields as the frozen exe's), `GameBlock::Clean` 0x5DDED0 | `GameBlock::Clean`: `ObjectDrawListSystem::OnClearMap` ([the object draw list](../rendering/object-draw-list.md)). `InitStaticsValues`, read 2026-12-05: the bookmarks (`CameraBookmarkSystem::Initialize`, `land_load::TurnsBookmarksOn`), the weather's and climates' switches and counts (`weather::OnLoadMap`), the storms, the atmosphere map and ambient, the snow (`ECS/Weather`), the lanterns (`audio::ClearMap`), the tooltips (`help::tooltips::Reset`; the five fields only this function writes are constants openblack does not keep), the reactions' walk (the reaction system's clear), the temple's room (`ForgetKeptRoom`), the fade and the script's reboot all match; the last autosave's turn was kept across the clear and the creature in the temple too (both fixed 2026-12-05: `land_load::AutoSaveTurnBeforeLandScript`, `CreatureInTempleBeforeLandScript`); the mouse move switch is worked out again every frame from the buttons (a load in the middle of a drag lets the cursor go one frame later than the original); not in openblack: the program's start time and memory state (the low-memory quick save), the multiplayer gathering box, an unread puzzle field and the MP3 player's music mood (the add-ons) | match, different (two, fixed) |

Of the 39 steps, 31 match, 4 are not in openblack and 4 were different, all fixed (the villagers' labels; the tribes' names round the hand and rising; the creature help's last told turn; the last autosave's turn and the creature in the temple). All 39 are checked (2026-12-05).

#### The last land's scripts after a land change

`LandControlAll` stops every script but its own before each `load map` (`stop all scripts excluding files "LandControlAll.txt"`, refs/chl/LandControlAll.txt 155486..155508), so no task of the last land runs on the next one. openblack does the same: in a story run from Land 1 into Land 2 (runs/realinput/p_l2f.log, joint837, 2026-12-02) `STOP_ALL_SCRIPTS_IN_FILES_EXCLUDING` comes before `LOAD_MAP`, and the whole of Land 2 logs one native on a thing no longer there. The testbed's own land change (`Kind::ChangeLand`) stops nothing, so a testbed timeline that changes land leaves the last land's tasks running (`Alert`, `PointOutScroll`, `ThrowingStonesChallengeHighlightNotify`: their natives on Land 1's things log as no longer valid, refs/story/evidence/vortex_crossing_j819/p19_vxc.log); those are the testbed's, not the game's.

### Sources

- runblack.exe (v1.42, with the 1.20 symbols): `GSetup::GetCommandAsText` 0x715130 / 0x7E7FB0,
  `MapCoords::ConvertToText` 0x602880, the `SaveObject` writers above, `GGame::OnNewGame`, the SkipBox and
  `GScript::LoadMap`; the decompiled listing and the bytecode of `challenge.chl`.

## openblack

### In openblack

- **The program's start**: `LHVM::LoadBinary` starts the auto-start list as it reads the program, and `Game.cpp`
  then starts `LandControlAll` by name, with every kind ([above](#the-programs-start)). A skirmish's start reads the
  program too and starts only its auto-start list, `CreatureDevelopmentAutoRun` (2026-11-08,
  `new_game_choice::RunsTheStory`), as the original's `Reset(1)` from `StartPlaygroundGame`. The shipped program's own starts
  and the natives they reach are run, with fake natives, by `test/test_challenge_vm_world.cpp`.
- **The SkipBox**: `Game::Run`, after starting `LandControlAll`, clears the three bits (the start-of-game answer's
  service, `Locator::tutorialSkipSystem`), pauses the game and shows the SkipBox (`Gui/SkipBox`, with the texts of the
  patch database, the question entry 4 and the four checkbox labels entries 5..8, and entry 0xA24 for the button;
  [its layout](land1-intro.md#the-tutorial-requesters-layout)). Its answer sets the bits (0 none, 1 bit 23, 2 bits 23 and 24, 3 the
  three) and unpauses the game. `CURRENT_PROFILE_HAS_CREATURE` (CHL 463, through
  `Locator::playerProfileSystem`) answers whether the profile's creature file exists, as the original answers for
  the profile's: the kept profile's own file (`player_profiles::Profile::creatureFile`, 4fd33481c), or, when no
  profile is kept (as in a check run), the `--creature-file` setting (`player_creature::ProfileCreatureFile`,
  [The player's creature](../creature/players-creature.md#the-players-creature)). **Which way a check run goes** (2026-10-25): the checks answer 3 and play with the default creature
  file `C4ba71b36.erc`, which the game data's `Scripts\CreatureMind` holds, so `IsKeepingOldCreature` is set:
  `CreaturesInGlade` is skipped, the old creature is loaded and every Land 1 challenge script starts at once (about
  1.5 s after the answer, their scrolls are made: TheMissionaries, ThrowingStones, TheLostFlock, CreatureSavingPeople,
  PiedPiper, LeaveThroughVortexL1, SingingCircleIntro, HermitMain, CreatureBreeder). The original goes the same way
  for its profile: the test copy's profile file is `C551091b1.erc` (the `file` value of its profile under the registry's `LHMultiplayer\Profiles`),
  which did not exist in the copy's `Scripts\CreatureMind` until a game played on it wrote it, so the runs before
  went to the glade's creature choice with only the did-you-know signs and ThrowingStones made. Both cases are
  pinned by `ProfileCreatureTest.TheProfileHasACreatureWhenItsFileExists` and `AMissingFileIsNoCreature`; a
  comparison with the original needs the same state on both sides. Before the script camera was ported, `MOVE_CAMERA_*` and `HAS_CAMERA_ARRIVED` were stubs and
  `CreaturesInGlade` **stuck there for ever with the camera, the dialogue and the widescreen held**.
- **LOAD_MAP** publishes `events::LandChangeRequested` with the path; its handler, `Game::ChangeLand`, loads the land
  at once through `Game::LoadMap` (the game folder and the path), inside the script's call as the original does:
  nothing iterates the registry above the VM's step, and `LoadMap` does not touch the VM. The calling script and the
  rest of the turn go on on the new land. **⚠️ approximate** The turn number the state hash is given at that turn's end
  is the old land's.
  - Before the load, `ChangeLand` saves the local player's creature to the profile's mind file and its physique
    beside it (`ecs::player_creature::SaveMyCreature`,
    [A land change](../creature/players-creature.md#a-land-change-the-creature-saved-and-made-again)), as `ClearMap`
    does first; then the registry's reset takes the creature with the land, and the next land's `LOAD_MY_CREATURE`
    makes it again from the file. The map-cycle test hook saves nothing; the debug menu saves only with "Take your
    creature along" (below).
  - Then `ChangeLand` releases the script things no variable holds (`ecs::script_held::Process`, the original's
    `fn_0070D480`), on the old land and before the seeds go back, as `ValidateScriptVariables` does before
    `GlobalGameLists::ClearMap` and `ResetState`. Its second call (0x552E0E) has nothing left to release here: the
    registry's reset takes every `ScriptHeld` with its entity. The scripts' variables are not cleared, in neither
    game. The map-cycle test hook is a separate path into `Game::LoadMap`, unchanged.
  - The map's clear (`Game::PrepareNewLand`) puts the turns back to 0 with both seeds, as `GData::Reset` 0x510750
    does from `ResetState` (0x552E62), before the land's map script runs (`land_load::TurnBeforeLandScript`; test
    `LandLoadTurns.TheMapsClearPutsTheTurnsBackToZeroBeforeTheLandsScript`): what the script makes is made at turn 0,
    so a building of the script gets no footpath from its storage pit (`abodes::MakeFunctional`, a turn after the
    first only). Before, the old land's turn stayed until `Game::StartNewLand` after the script. The campaign's first
    land, with no clear, and the testbed are unchanged.
    - **What `GData::Reset` zeroes** (Ghidra C, 0x1B bytes, its one caller `GGame::ResetState` 0x5557A0 from
      `ClearMap` 0x552BB0 at 0x552E62): `RandSeed`, `InitialRandSeed`, `GameTurn`, `RealGameTurn`, `NumCreatedObjects`,
      `FrameCount`, `InteractDesire` and `WorldPopulation`, nothing else (the last autosave's turn is kept). openblack's
      counterparts in the same clear: the seeds `game_random::Reset`, the turns `land_load::TurnBeforeLandScript`, the
      created-object counter `ecs::object_index::OnLoadMap` and the interact desire
      `ecs::components::ResetForLandLoad`; the world population is counted from the registry, which the land change
      empties, and the frame counter `game_clock::SetFrameCount(0)` (below).
    - **The frame counter** (`FrameCount`, g_game +0x205A4C) is read by nothing in play. `GGame::Loop` 0x54CF20 adds
      one to it on every pass of the main loop (0x54D296, bw1-decomp Game.cpp:1869, before the render and whether or
      not the game is paused), `GData::Reset` zeroes it, and the save and the load copy it with the rest of `GData`
      (`GameOSFile::WriteSafe(GData&)` / `ReadSafe`, bw1-decomp GameOSFile.cpp:1773 / 1793); no other function of
      the exe touches it (the Ghidra export's only other access is that increment; `xref.py field GData 0x1c` gives
      only the reset). It counts frames, not turns, so its value depends on the machine's frame rate (the checks run
      at a fixed step). openblack keeps it the same way (the commit "Saves: the game keeps the original's frame
      counter"): `game_clock::CountFrame` once a pass of the game's loop, before its turns and paused or not
      (`Game::Update`'s turns step), 0 at the map's clear (`Game::PrepareNewLand`), written as the sixth word of the
      game's data by `saved_game_save::HeadOf` and put back by `saved_game_load::Apply` (test
      `GameClock.TheFrameCountCountsTheLoopsPassesPausedOrNot`). Before, its save wrote the loaded record's value (0
      in a new game) there.
    - **What it moves in Land 2:** the things Land 2's script makes, and that grow, are now made at turn 0 with the
      seeds at 0, so from turn 1 the land's synced seed, its pools and the scale of its grown things differ from
      before (the cycle check, Land 1 to Land 2).
  - **The scripts' hit record** ✅ (ours, from the exe; 2026-10-18). `ValidateScriptVariables`' first part,
    `fn_006EB680` 0x6EB680, tests the script's `HitObject` (+0x70) and then `ObjectWhichHit` (+0x74): each one that
    is not null and whose `IsAvailable` (vt +0x2C: `GameThing::IsAvailable` 0x401810, the unavailable flag;
    `Villager::IsAvailable` 0x751D50 also says no to a villager whose vt +0xB04 state is 0xE, the dying state
    openblack's `villager::IsAvailable` tests) is false is set to 0
    (0x6EB693 / 0x6EB6A6); the other is kept. It is not in `GScript::LoadMap` 0x6FB320 itself (which only pops the
    path, draws the loading frame and calls `GGame::LoadMap`): it runs in `ClearMap` at 0x552DA9 (after the physics
    objects, the hand and the audio, before `GlobalGameLists::ClearMap`) and again at 0x552E0E (after
    `GlobalGameLists::ClearMap`, the challenge clear, the players, bookmarks, highlights, fireflies and particles,
    before the dead list is drained). The second call finds every thing of the land marked unavailable, so the pair
    leaves `ClearMap` empty. The same function also runs at the start of every script turn, `GScript::Process`
    0x6EB6B0 (0x6EB6B3, before the countdown and `LookIn`; `GGame::ProcessTurn` calls it at 0x54E693, after
    `PhysicsObject::GameTurnUpdate` writes the pair at 0x6463E2), in `GScript::Reset` 0x6EB2D0 (0x6EB391) and in
    `GScript::Load` (0x6EC289). In both of those the check decides nothing for the pair:
    - `GScript::Reset` writes 0 to +0x70 and +0x74 itself at its start (0x6EB2D9 / 0x6EB2DC), before
      `ValidateScriptVariables` (which runs only with the script library loaded, after
      `DeleteAllScriptCreatedGameThings`), so the restart empties the pair whatever is still available. Its callers
      are the script library's creation (`fn_006EB2B0` from `GScript::Create`), `GScript::LoadBinary` 0x6EB610 (the
      program read), `GGame::Init`, `GGame::Close`, `GGame::StartPlaygroundGame`, `GameOSFile::LoadAllGame`, the land
      script's script-load command (`fn_006EB220` from `GSetup::MapCommandProcess`, single player only) and
      `Config::ProcessOneGameTurn`. openblack: `DynamicsSystemInterface::ForgetHits` empties both, where the game
      reads its program (`Game::LoadStartLand`, where no turn has run, so the pair is already empty) and where the
      editor's Scripts panel reads one or the game's again (`LetGoOfTheOldProgram`, with the script objects' reset).
      Test: `PhysicsHitRecord.TheScriptsRestartEmptiesTheRecordEvenOfWhatIsStillAvailable`.
    - `GScript::Load` checks first (0x6EC289) and then reads the pair from the saved game (`ReadPtr` into +0x70 and
      +0x74, 0x6EC576..0x6EC587), so the loaded pair is the saved one. openblack's saved-game load
      (`Game::LoadSavedGame`, from the debug bar only) does not read the pair yet: the map's clear it starts with
      leaves the pair empty.

    The pair is read by `GET_HIT_OBJECT` 0x6FBD80, `GET_OBJECT_WHICH_HIT` 0x6FBDC0 and
    `GAME_THING_HIT` 0x6FBE20 ([the hit record](../physics/physics.md)). openblack: the pair is the physics'
    (`DynamicsSystemInterface::GetHitObject` / `GetObjectWhichHit`), and `ForgetUnavailableHits` (the pure
    `physics::turn::ForgetUnavailable`) forgets each one that is gone or marked unavailable. `Game::LoadMap` calls it
    right after the registry's reset, where entt's new versions make every old entity invalid (the second call's
    result; the first one's changes nothing a script can read in between), and the scripts' turn calls it before the
    countdown and `LookIn`. Test: `PhysicsHitRecord.*` in `test/test_physics_end_of_turn.cpp`. The Physics debug
    window shows the pair. The test of each thing is `physics::turn::IsAvailableToHitRecord`, with the villager's own
    rule (not dying), as `RecordHit`'s ([which classes override `IsAvailable`](../physics/physics.md)).
  - **A variable holding a thing of the land before**: a variable holds the entity's number (index and version).
    `Registry::Reset` empties the registry with entt's `clear`, which gives every entity a new version as it goes; a
    new land's entity may take an old index but not the old number, so `Registry::Valid` refuses the old one and the
    natives say the thing is gone, as the original's. Pinned by `LandLoadThings` in `test_land_load_globals`.
    **⚠️ approximate** entt's version has 12 bits: after 4095 deletions of entities at the same index the number comes
    back, and a variable still holding the first would find the latest; the original's 32-bit id does not wrap in a
    game.
  - `STOP_ALL_SCRIPTS_IN_FILES_EXCLUDING`: `script::name_lists::HoldsFile` (`ScriptHeaders/ScriptNameLists`), the same
    split and compare ✅ (v1.42 exe, 2026-11-03: the filter 0x6F0A60 stops a task when sub_6F0930 does not find its
    source file, the callback's second argument, among the list's `strtok` words on " ,\t" compared with `_stricmp`).
  - `STOP_SCRIPTS_IN_FILES` and `STOP_SCRIPTS_IN_FILES_EXCLUDING`: `script::name_lists::HoldsFile` for the files and
    `HoldsScript` for the kept scripts' names, the original's split and compares (2026-11-03; before, the lists were
    split on spaces only and the files compared with their case). Tests
    `LandChangeScripts.StoppingScriptsInFilesStopsThoseOfEachFileTheListNamesWhateverItsCase`,
    `LandChangeScripts.StoppingScriptsInFilesButTheNamedOnesKeepsThoseNamedExactly`.
- **What a land change keeps** ✅ ([the original](#what-a-land-change-keeps), 2026-10-22, #206). `Game::LoadMap` asks
  `land_load::ResetsFor(firstLand, inPlaygrounds)` (`src/LandLoad.h`): the game's first land (a new game) and a
  land of the Playgrounds folder (a playground's start, as `StartPlaygroundGame`, which only `GGame::Init` calls, at
  0x54F759: a new game of its own) restart the scripts and make the camera again, and so does the testbed (a game of
  its own); any other load is a land change. `Game::PrepareNewLand` does the map's clear at every
  load and `Game::ResetScripts`, the scripts' restart, only when they restart:
  - last of the restart, the whole script program starts again (`Game::RestartScriptProgram`, 2026-11-08, [the
    restart's writes](#the-scripts-restarts-other-writes)): every task stopped and the machine emptied, the things the
    scripts made deleted, then the program read at the game's start read again and its auto-start list started
    (`LHVM::Restart`), a skirmish's start too. A land change keeps the running program; the testbed's loads do not
    read it again (no script
    runs there). Before, only the game's start read the program, so a playground's start kept the old tasks' globals.
    The scripts debug window's Restart scripts button restarts the scripts as a new game does, without a land;
  - the help system's reset (`HelpSystem::Reset`: the texts, the message sets, the category turns, the cinema bars,
    which it snaps out at once (`Hooks::snapWideScreen`, 2026-10-22; before, they slid out over the wide screen time),
    the icons, the history, the help switch, the speaker override) is in `ResetScripts`: a land change keeps the bars a
    script still holds, and the help system's state. Before, every land load reset it.
  - the close clipping (`CinematicDirectorSystem::OnScriptsRestart`, with the fade below) is in `ResetScripts`: a land
    change keeps a script's `SET_GRAPHICS_CLIPPING`. Before, every land load cleared it. Test:
    `CinematicDirector.TheScriptsRestartClearsTheCloseClippingAndTheFade`.
  - both advisors go home (`HelpSystem::ResetForScriptsRestart`: the help system's reset, then `SpiritHome(2, 0)` and
    `SpiritHome(1, 0)`, flying off) only in `ResetScripts`: a land change leaves them where they are. Before, no load
    sent them home. Test: `HelpSystem.TheScriptsRestartResetsItThenSendsBothAdvisorsHome`.
  - the script fade (`CinematicDirectorSystem::OnScriptsRestart`: no fade going on, the colour and its alpha 0) is in
    `ResetScripts`, after the help system's reset: a land change keeps a `SET_FADE` the script made (Land 1's way out
    fades to black before its `LOAD_MAP`). Before, no load cleared it (a playground's start kept the last game's
    fade). Test: `ScriptFade.TheScriptsRestartStopsTheFadeAndClearsThePicture`.
  - the camera: every load ends the camera's modes (`script_camera::ClearModes`: no script mode, dual mode, path or
    follow, as `ClearCameraStack`); only a new game (`land_load::Resets::newGame`: the first land, a playground's start
    and the testbed, as `GGame::Init` makes the camera again, `GCamera`'s constructor at 0x54F6A4, before its start
    modes' jump at 0x54F6E9) also puts the lens back to 70 degrees (`script_camera::Reset`). A land change keeps the
    lens a script set. Before, every land load put it back; from the first commits of #206 to 2026-10-22 a playground's
    start kept it too.
  - the interface interaction (`interface_interaction::Set(0)`: the level, the interface's limit bits, the hand's
    reach and the control map switches) is in `ResetScripts`: a land change keeps a tutorial's level. The camera
    features and the self-tilt's angle and height go back at every load (`camera_help::Reset`, after the statistics'
    clear, as `ClearMap` writes them). Before, every land load set the level back to normal, and the self-tilt's angle
    and height were never put back.
  - the scripts' audio switches (`ScriptAudioState::Reset`: the creatures' sounds, the dialogue-only sound, the
    alignment music, the music line and beats) are in `ResetScripts`: a land change keeps them. Before, every land
    load reset them. The Music window shows them.
  - the camera control's switches (`CameraControl::Reset`: the leashes and the highlights drawn, +0x7C) are in
    `ResetScripts`: a land change keeps a script's `SET_DRAW_LEASH` / `SET_DRAW_HIGHLIGHT`. Before, every land load
    put them back on.
  - the citadel interface (`worship::citadel::ResetInterfaceCitadel`, `SET_INTERFACE_CITADEL`'s value back to 1) is in
    `ResetScripts`: a land change keeps a script's 0, and the entrance stays closed until a script opens it. Before,
    every land load put it back to 1.
  - a hand demo still playing ends (`hand_demo::End`) only in `ResetScripts`: a land change lets it play on. Before,
    every land load ended it.
  - the intro's things (`IntroSystem::ReleaseAll`: the intro light, the intro hand, the debug camera mode) are
    released only in `ResetScripts`: a land change keeps them. **⚠️ approximate** openblack's intro hand is an entity,
    which goes with the registry at a land change, where the original's stays drawn; no script changes land while the
    intro plays (it is Land 1's opening). Before, every land load released them.
  - a sun a script hid (`SET_SUN_DRAW`) shows again only in `ResetScripts`; a land change keeps it hidden: the sky
    keeps the sun's component while the registry is emptied, as it keeps the moon's. Before, every land load showed
    it (and the sun's new entity forgot the switch anyway).
  - the sound confirmation (`audio::confirmation::Stop`, a `START_ANGLE_SOUND` 285 / 348 still on) stops only in
    `ResetScripts`: a land change lets it go on. Before, every land load stopped it.
  - the bookmarks' keys go back on at every load (`CameraBookmarkSystem::SetEnabled(true)` in `PrepareNewLand`), as
    `ClearMap`'s `InitStaticsValues` does; that was already so.
  - the interface status (the synced hand, its turn motion, the last-sent values, the status's throw) is made again
    only at a new game (`HandSystem::ResetTurnState(newGame)`); every load clears the last released object, its
    countdown and the drawn hand's object, then runs the original's check of the action
    (`HandSystem::ValidateAtClearMap`, `ecs::hand_validate`), which ends it only when it has an object or needs one,
    or the interface is inactive, and switches an active interface off under a script's bars
    ([clearing on a new land](../hand/states.md#clearing-on-a-new-land)). Before, every load ended the locked select
    and the apply gate, and earlier cleared it all.
  - the particles (`ParticleSystem::Reset`, `particles::manager::Clear`) and the magic (`MagicSystem::Reset`,
    `magic::OnLoadMap`) are reset at every load, as the map's clear resets them (rows above; checked 2026-10-22).
    Of the hand's magic (compared 2026-10-22): the gestures' state and the last seed type the R repeats are kept by a
    land change and reset only at a new game (`magic::OnNewGame`, [gestures](../magic/gestures.md#a-land-change));
    before, every load reset them. The utility effects (`particles::utility::Reset`) are particles, which the map's clear
    stops (`PSysGlobal::OnClearMap`); the fireflies' weights (`fire_fly::Reset`) are `FireFly::OnClearMap` 0x52A1E0's;
    the gesture system's queued events, the icon provider's registration and the test hooks are openblack's own; the
    list of forests that lost a magic tree (`magic_tree::Clear`) goes with the forests, whose numbers start again at
    the map's clear (`Forest::OnClearMap` 0x53B2F0: [0xCD04C8] 0, [0xBEA238] 1). The hand's miracle effects: the
    original's map clear deletes only the effect in the hand (`CHand::OnClearMap` → fn_0046E780: the object +0x494C
    deleted, +0x4950 0) and keeps the hand's `PHandFX` (CHand +0x4948, made by the CHand constructor at a new game;
    none of its users is a callee of `ClearMap`); its bracelets and tribe's ring follow a held seed out of the hand
    through the map clear's status pass (`SetPULevel(0, 0)`, `StopTribalPowerRing`). openblack: the land
    load's `hand_casting::OnLoadMap` calls `MiracleFxSystem::OnClearMap` (`hand_fx::OnClearMap`: the in-hand effect
    released, and the tribes' ring and columns deleted, as the clear deletes every `PowerSpinRunner` 0x552ED5, the
    ring and the rising columns alike; until 2026-12-05 openblack kept them) and only a new game resets the rest
    (`hand_fx::Reset` from `magic::OnNewGame`: the bracelets, the bands, the glow, the charge); the bands a land change keeps get their mesh entity
    again once the new registry is made (`hand_fx::OnNewLand`, after the hand's `Initialize` in
    `ResetRegistryForNewLand`), since every entity of the last land goes with its registry. Before, every load reset
    them all. Test: `MiracleFxSystemTest.AMapClearKeepsTheBraceletsAndDeletesTheEffectInTheHandTheRingAndTheColumns`.
    The Land Island window's "Kept by a land change" shows the hand's bracelets and tribes' names.
  - the map clear's status pass (`GInterface::Validate` → fn_005CEBB0 → `GInterfaceStatus::Process`, after
    `GlobalGameLists::ClearMap` and before `ProcessDeadList`) runs in `Game::PrepareNewLand` when the load clears the
    map (`land_load::Resets::mapClear`: every load but the campaign's first land), before the registry is emptied
    (`HandSystem::ProcessStatusAtClearMap`, 2026-10-22): the hand's movement steps once more, the virtual influence
    takes one more turn with the land's rings, towns and citadel deleted (out of influence and unshielded: its strength
    wanes; a new game's starts afresh; 2026-10-22), the guidance's heart beat takes one more step with no town and no
    citadel left (no sample; 2026-10-22), the locked select is let
    go, and a held object leaves the hand with its out-of-hand calls (a seed: the last seed type the R repeats, its
    icon's charge, the in-hand effect, the bracelets and the tribe's ring). A new game first empties the hands, as its
    new interface status has none. Before, a held object was dropped on the next turn, after its entity was gone,
    with none of those calls, the virtual influence took no turn at the clear and a new game kept the last game's
    ([clearing on a new land](../hand/states.md#clearing-on-a-new-land)).
  - the guidance (the advisors' remarks and the villagers' reactions) starts again only at a new game
    (`audio::guidance::StartLand`, from `Game::StartNewLand` with `Resets::newGame`; the testbed is a new game): a land
    change keeps each remark type's last play, the last samples, the heart beat, the one-offs and whether it is
    enabled, and draws none of the start's random numbers, as the original, whose `GGuidance::Init` runs only at a new
    game or a saved game's load. The remembered things stay in the list, each marked as from an older land, so that
    none matches a new land's thing; in the original a new thing given a freed thing's address matches it, which
    depends on its allocator and cannot be reproduced
    ([voices](../audio/voices.md#the-guidance-across-a-land-change), 2026-10-22). Before, every land started it again.
  - the day / night clock (`DayNightClock::Reset`: noon, the default cycle, running) starts again only at a new game
    (`Resets::newGame`); a land change keeps its time, cycle, switch and a time move going on. Before, every land
    load put it at noon.
  - a film still playing (`video::Get().Stop()`) stops only at a new game (`Resets::newGame`, a playground's start
    too: the old game's end, `GGame::ToBeDeleted`, deletes the film before any `GGame::Init`); a land change leaves it,
    as no `DeleteVideo` caller is reached from `LOAD_MAP`. A film pauses the game, so only the
    debug menu can change land during one. Before, every land load stopped it.
  - the tooltip's icon stays drawn through a load (`help::tooltips::Reset` puts only the fields back, 2026-10-22); the new land's first tooltip turn deletes it or, for the same text, keeps it with no new fade-in. Before, every load deleted it. The temple's exit still deletes it.
  - the sequence mode goes back to none only at a new game (`Resets::newGame`, 2026-10-22); a land change keeps the falling spell's (the temple's exit leaves the citadel's first, as before). Before, every load put it to none.
  - the scripts' restart's other writes ([above](#the-scripts-restarts-other-writes), 2026-10-22): the countdown timer goes off and hidden with its turns kept (`script_countdown::OnScriptsRestart`) and a hand demo's pending trigger is forgotten (`hand_demo::ConsumeTrigger`), in `ResetScripts`; a playground's start takes the local creature out of a lesson script before it is saved (`Game::ChangeLand`). A land change keeps all three. Before, no load wrote them. Test: `TimersEventsTest.TheScriptsRestartTurnsTheCountdownOffAndHidesItKeepingItsTurns`.
  - the readout: the Land Island window's "Kept by a land change". Tests:
    `LandLoadScripts.OnlyANewGameOrAPlaygroundsStartRestartsTheScripts` and
    `LandLoadScripts.OnlyANewGameMakesTheCameraAgain` (`test/test_land_load_globals.cpp`).
- **The debug menu's Load Island.** Without "Take your creature along" it only loads the island (`Game::LoadMap`).
  With it, it goes through `Game::ChangeLand` and does what the game does at that point:
  - a story land (`Land1.txt` … `Land5.txt`): every script task is stopped first, as `LandControlAll`'s
    `STOP_ALL_SCRIPTS_IN_FILES_EXCLUDING` does, and `LandControlAll` too (it waits on the old land's control script and
    would load the next land on top). After the load `LandControlK` is started; for Land 1 `LandControlAll`, as at a
    new game's start. The land's own script then brings the creature back where its story does (Land 2 in
    `Land2VortexEntry`, Land 3 in `SetupLand3`, Lands 4 and 5 in `VortexEntry`; Land 1 only with
    `IsKeepingOldCreature`);
  - a playground (a script in `Playgrounds`): every task is stopped, as `GScript::Reset(1)` reboots the scripts at the
    skirmish start; after the load the profile's creature is made at the first player's temple pen point, knows the
    evil, rope and good leashes and is set to development stage 13, as the skirmish start's packet does
    (`Citadel::GetCreatureHomePos`, then `Creature::Load`, the four leash ints at 1 and `MoveToDevelopmentPhase(13)`,
    [The leashes a creature knows](../creature/leash.md#the-leashes-a-creature-knows)). Without a built temple, or when the creature cannot be made, one log line says
    so and no creature is made;
  - any other script: only `ChangeLand`.
  - Limits: the globals the skipped lands would have set (`ArkSailed`, `LethysKilled`) stay 0, so the story goes on as
    if those events never happened; no `LandControlAll` runs after a story land K ≥ 2, so leaving it loads nothing;
    Land 2's creature comes only after its arrival cinematic and its camera and dialogue waits. On a playground the
    four creature flags the skirmish start's packet sets to 1 (`Creature` +0x1108..+0x1114) are not set. The load's
    scripts' restart starts the whole program again, as `GScript::Reset(1)` does (2026-11-08,
    `Game::RestartScriptProgram`: every task and global from its start, the auto-start scripts started). If the
    load fails after the tasks are stopped, the old land stays with its scripts stopped and one log line says so.
    Automated runs never use the menu.
- **Our runs.** With the start-up answer 3 the vortex opens at about turn 31, but no run clicks the highlight
  (`OPENBLACK_IGNORE_REAL_INPUT=1`, a fixed mouse), so `LOAD_MAP` is never reached in fidelity's 140 turns or the
  cycle's Land 1 segment; even with a click at once it would come at about turn 172.
- **The writers**: `lhscriptx::WriteCommand(name, {values})` (`LHScriptX/ScriptWriter`): the command table copied from
  the exe, the format of 0x7E7FB0 (`lhscriptx::CommandAsText`), `ConvertToText`'s position text (`PositionText`) and
  the half-up rounding (`FixedHalfUp`: the exact decimal expansion of the double, then rounded half away from zero).
  It gives nothing for an unknown command, a wrong number of values or a value of the wrong type for its letter. A
  test checks that every command it can write has a reader with the same parameters.
- `ecs::land_script_save` (`ECS/LandScriptSave`): the save pass (`BeginSavePass` raises the save count), a writer per
  class registered by its owner, and the physics, dead tree and one-shot seed writers above (`SaveMobileStatic`,
  `SaveMobileObject`, `SavePot`, `SaveDeadTree`, `SaveOneOffSpellSeed`). A pot is skipped when it is a storage pit's
  pile (`StoragePitStore::OwnerOf`) or a workshop's (`workshops::WorkshopOfPile`). The static's own altitude is written,
  without openblack's ground drop of statics.
  - The vortex's writers (`vortex_save_lines`) write the angles the thing keeps (`placed_turn::AnglesOf`), as the
    exe writes its stored angles as they are.
  - **⚠️ approximate** the `land_script_save` writers (no game caller yet: the land editor's save, their caller in the
    original besides the vortex, is not ported; a saved game does not use them) still take
    the MobileStatic, MobileObject and dead-tree angles from the rotation (`GetYXZ` 0x7FAB30), equal to the stored
    ones to rounding but wrapped (4 rad comes out −2.28).
  - **⚠️ approximate** the identical-object pass walks the cell in openblack's own order, not the exe's `FindType`
    chain; the result (all of them marked) is the same.
  - Every openblack MobileObject is of type 20; a ball (type 15) is its own class (`components::Ball`, made by
    `BallArchetype`, ab4c1baab), with no `MobileObject`, so the MobileObject writer never takes it.
  - The MobileObject's +0x58 (what holds it): a scaffold's is its workshop (`Workshop` setting it as it takes the
    scaffold, cleared by `Scaffold::RemoveFromWorkshop` 0x6E9200), so a scaffold a workshop holds is not written, as
    openblack's `components::Scaffold::owner` leaves it out (2026-11-18, test
    `VortexSaveLines.AScaffoldAWorkshopHoldsIsNotWritten`); a field's crops (`FieldCrop::FieldCrop` 0x607DEF, their
    field) are no entities of openblack's, so none is written either; the mushroom puzzle's mushrooms (0x6DC2D0) are a
    force-feedback device's. The MobileStatic's +0x7C (its owner) needs no counterpart: no maker in play sets it (read 2026-11-19, the makers
    listed in [not in the original](../project/not-in-the-original.md#storyportals)), so the check at 0x60892D never
    skips a static. An artefact of a player is
    written as its static's line followed by `MAKE_LAST_OBJECT_ARTIFACT` (town, player, worth)
    ([Vortexes](../world/vortex.md#the-land-script-round-trip-of-vortextxt)).
  - The DeadTree's player is `DeadTree::owner`, as the exe's +0x90 (`Rock::GetPlayer`, never NULL, so the fallback
    is never taken): the player its CREATE_DEAD_TREE line named for a land script's, the neutral player for a
    challenge script's, a dropped log or a felled one, the thrower's for a thrown tree that landed dead.
- **Footpaths**: `FotFile::Load` (`src/Serializer/FotFile.cpp`) makes one footpath per saved one
  (`ecs::footpaths::Create`), its nodes from their saved MapCoords and flags, `active` from the saved +0x20, and
  resolves the links as it reads them.

### Test hooks

- `OPENBLACK_TEST_SKIP_ANSWER=<answer>,<frame>`: answers the SkipBox at that frame, as its OK would.

## Pending

- **Changing land**:
  - ⚠️ approximate a variable's dead thing can come back as another after entt's 12-bit version wraps (4095 deletions
    at the same index, [above](#changing-land-load_map)); the original's 32-bit id does not;
  - the loading frame and its tip image are drawn (`Game::LoadMap`'s `BeginLoadingScreen`, `src/Gui/LoadingScreen`)
    but not checked against `RenderLoadingFrame`; the tribute and prayer power are not ported or not checked (the day and
    night clock is kept by a land change, as the original); `vortex.txt` is written and read back, but a whole
    crossing in play is not checked against the original.
- **A LOAD_MAP in the turn the player enters the temple** ([above](#load-map-inside-the-temple)): both keep the
  player inside, paused, and come out onto the new land (read in the exe, ported 2026-11-02); 🧪 not compared in a run
  of the original, which needs the entry tapped in the turn a land's control script ends. What the creature room
  shows by its fire after such a load is unread.
- **What a land change keeps**, not yet compared with openblack (2026-10-22):
  - cannot be reproduced: a remembered thing of the guidance matching a new land's thing at a freed thing's address
    ([voices, Pending](../audio/voices.md#approximate-and--inferred-guidance-and-night-voices)).
- The writers of the other classes (each class's owner): the full list of `SaveObject` writers and the commands they
  write is in the old land-script writers report, to be merged by each class's page.
- Saved games are not line writers: their files and their port are on [Saved games](../engine/saved-games.md#pending).
- A building site's pile is linked through +0x74: whether its +0x78 is set too is not read. 0x66DA00 also clears
  +0x78 when its owner is not available (not ported, minor).
- The MobileStatic writer's +0x7C test and the MobileObject writer's +0x58 test are not ported (the dead tree's
  player is: `DeadTree::owner`, above; an artefact's line is written after its static's, above).
- The `land_script_save` writers take their angles from the rotation, not from the angles the thing keeps (the
  vortex's writers keep them).
