# The player's creature

## Summary

The creature a profile brings to a land. A land's script loads it with `LOAD_MY_CREATURE` from the profile's mind file
in `Scripts\CreatureMind`; it lives in one slot per player, its home follows the temple's pen, and it is drawn smaller
inside the pen. At a land change the original saves its mind and physique over the profile's files, deletes it with
the land, and the next land's `LOAD_MY_CREATURE` makes it again from them. Land 2's rival creatures are made by the
challenge script with `LOAD_CREATURE`, named, scaled, taught and befriended by other natives.

openblack loads the profile's creature (a setting, `--creature-file`), keeps the slot on the player, follows the
temple's pen, draws it at the pen size, saves it at a land change and makes it again, and runs Land 2's natives. Its
creation draws are its own mind's, and some readers of the drawn size still differ.

## The original

The creature classes have only headers in bw1-decomp; the functions below were read in the exe.

### The player's creature

#### Loading the profile's creature

- **`LOAD_MY_CREATURE`** (native 250, `GScript::LoadMyCreature` 0x6FD260) pops z, y and x, drops y, and calls
  `GGame::LoadMyCreatureIntoNewMap(cell x, cell z)` 0x552AC0 (the Mac's name; `fn_00552AC0` in the exe's symbols) with
  the high words of `ftol(metres × 6553.6)`. It is that function's only caller; the lands' scripts reach it with their
  own `LOAD_MY_CREATURE` (Land 1 ip 68025, Land 2 ip 84316, Land 3 ip 113848, VortexEntry ip 128).
  1. If the local player has a creature (`GPlayer` +0xA4C), nothing.
  2. The file is the local `LHPlayer`'s +4 string (interface +0x1BC), or "Dummy": the profile's registry value
     `HKCU\Software\Lionhead Studios Ltd\Black & White\LHMultiplayer\Profiles\<profile>\file`, read with
     `LHNetGetCurrentProfileString("file")` (0x66BF5B). It is a `C<8 hex>.erc` name the profile keeps; it is not a
     CRC32 of the profile's name.
  3. `Creature::Load(name, MapCoords(cells), player, NULL)` 0x4E7FF0 → `LoadFullyQualified(".\scripts\CreatureMind\" +
     name)` 0x4E8040: the version into 0xCAB174, then the species row (< 17), `Creature::CreateCreature(coords,
     &CreatureInfo[row] (0xC60460 + row × 0x394), player)` 0x474B50, +0x1058 = (start data and not 1), the path to
     +0x1228, `CheckValidation` from version 0x15, then the mind (`fn_004E84A0`, which builds the body through
     `Update3DCreatureFromAttributes` at 0x4E8A05). A missing or empty file or a bad row: no creature, no message.
  4. `SetFizz(1.0, 0, false)` then `SetFizz(0.0, 3.0, false)` (0x47AB90): sound tag sfx 0x27 at the creature and the
     fizz at 1, then a fade to 0 at -1/3 per second (+0x12AC lock, +0x12B0 current, +0x12B4 target, +0x12B8 rate). No
     `rand()`.
  `MapCoords(cell, cell)` 0x602FC0 puts the point in the middle of the cell (low words 0x8000), altitude 0.
- **`CURRENT_PROFILE_HAS_CREATURE`** (463, `GGame::CurrentProfileHasACreature` 0x555A30): whether
  `.\Scripts\CreatureMind\<that file>` exists.
- **`CreateCreature`** 0x474B50 returns NULL when the player already has a creature; otherwise `Creature::Create`
  0x474A20 (memory zeroed by `Base::new` 0x4366F0, so the development phase +0x1268 starts at 0). The home +0x1200 is
  the player's +0xA48+0x30 object's position (the citadel's), else the creation point; the creation point is also
  copied to +0x1214. The size is the species' +0x1FC. Its draws are all on the synchronised stream, in the order and
  counts given under [Random streams](../engine/random.md#random-streams): the Living constructor's age (`GameRand(11)` at 0x5EBF89, the
  start age being 23), strength and fatness ± 0.1 (`GameFloatRand(0.2)` at 0x4EF3FA and 0x4EF426: (r + the species'
  strength) − 0.1 and (r + 0.5) − 0.1), each desire's decay and increase time (0x4DC14E, 0x4DC346: 80), two per desire
  source (0x4DE1B2, 0x4DE21B: 116), 18 to 36 for the personality in `fn_004E2E70` (0x4E2E93..0x4E33F6) and 328
  `GameRand(120)` in `fn_004F1FF0` (0x4F201F): 545 to 563. All but the first three are gated by [0xD00DEC], which is
  1; `SpreadReaction` (0x6E3F18) draws nothing then, and a range of 0 draws nothing. Loading from a file adds 2 per
  saved source (0x4E870D).

#### The Living block: age and strength

A creature's `Living` fields +0x9C (strength) and +0xA0 (birth turn) are write-only state [V, a static scan]:

- `Living::Living` 0x5EBEC0 writes +0x9C = ftol(info+0x12C) (0x5EBF62), then +0xA0 = 0 and calls `Living::SetAge`
  0x5ED2C0 directly with age = startAge − startAge/4 + GameRand(startAge/2) (0x5EBFA7 / 0x5EBFAD; one GameRand,
  "Living.cpp" line 0x40, the draws 0x5EBF54..0x5EBFAD). It is called from 0x473B9F, the Creature(MapCoords, info)
  constructor, whose symbol is mislabelled `SetupLandscapeBox::ControlCallback` at 0x473B90 and which sets the vtable
  0x8CC810 at 0x473D50; the rest of that constructor (0x220 bytes) does not touch +0x9C or +0xA0.
- `Living::SetAge` writes +0xA0 (0x5ED2D8); for a creature its only caller is that constructor (its other direct
  callers: `Animal::SetAge` at 0x4179D9 and `Villager::SetAge` at 0x752A75). `Living::SetToZero` 0x5EC030 writes
  +0x9C = 0 (0x5EC045), from the Living constructor at 0x5EBF4F and inlined in the Creature default constructor (used
  by load) at 0x4746D3.
- `Living::Save` 0x5EE630 writes both as 4 raw bytes each (0x5EE6BD / 0x5EE6F6), adding each value's low byte plus 4
  to GameOSFile+0x214, a running sum that looks like a save checksum; `Creature::Save` calls it at 0x4E4EB2.
  `Living::Load` 0x5EE960 reads them back the same way (0x5EE9EB / 0x5EEA2A), from `Creature::Load` at 0x4E6002.
- `Living::GetAge` 0x5ECAF0, the only reader of +0xA0 for game logic, has no direct caller, and a creature's vtable
  (0x8CC810 against Living's 0x8CD394) sends slot 0x8D0 to `Creature::GetAge` 0x47B1A0 (`[[this+0x160]+8]`, the
  physical block's age) and slot 0x8D4 to `Creature::SetAge` 0x47B1B0 (the same field; never +0xA0). Their virtual
  users: `GameStats::GetCreatureAge` 0x565340 (`jmp [vt+0x8D0]` at 0x565351), and `GScript::GetProperty`'s age getter
  (0x70E01C, after `dynamic_cast<Living>`) and setter (0x70EB95, `ftol` then 0x8D4). No vtable slot holds a getter for
  Living +0x9C; the only strength functions are `CreaturePhysical::SetStrength` 0x4F0100 and `ModifyStrength`
  0x4F0170, on another field.
- Not these fields, though at the same offsets: `Creature::ProcessState` 0x473805 / 0x473823 (an object at
  [ebp+0x482C]); `Update3DCreatureFromAttributes` 0x4772FC, `ApplyEffect` 0x478E7E and `ReduceLife` 0x47DD85 (the
  LH3DCreature); `CreatureDesires::Initialise` 0x4DC12A; `FleeFromSpellPriority` 0x4F2AD6 and
  `Living::LookAtNiceSpellPriority` 0x5F16C5 (Spell+0xA0); `SetupReactToNice/NastyMagic` 0x4F3120 / 0x4F32F0;
  `SubStatePerformAddVillagersToDance` 0x501D94 / 0x501DE1; the decision tree arrays fn_004D7290 and its neighbours.
  The age divisor [0xD01A04] is read only by fn_004179F0 (Animal), `Living::GetAge`, `Living::SetAge` and
  `Villager::CheckChildGrownUp` 0x7510DD; none of the 54 `dynamic_cast<Living>` and 128 `dynamic_cast<Creature>`
  sites (RTTI 0x9C8DE8 / 0x9C8060) reads +0x9C or +0xA0.

So the one effect beyond the stored bytes is the constructor's GameRand draw; a byte-exact save would also need the two
values in the Living block. The scan covered named class functions and the ranges 0x470000–0x510000 and
0x5EB000–0x5F4000 in full; other code only by the [0xD01A04] and cast scans.

#### The slot

The player's creature (`GPlayer` +0xA4C) 📼 1.20 only is one slot per player, the neutral one included (`GGame::GetPlayer`
0x5509B0 answers players 0..7). Its writers: `GPlayer::GPlayer` (0x648E05) and `GPlayer::SetToZero` (0x64937E) put
0; `GPlayer::SetCreature` 0x64B4F0 puts the creature (0x64B4F4), then `ReflectCreatureInTowns` 0x64B510
(`TownCentre::SetPlayersCreature` 0x743BD0 for each town of the player); the creature's destructor fn_00475170 puts
0 in the slot of its own player (+0x1070) **without checking the slot holds it** (0x47526F..0x475279, and without the
towns' call); `GScript::CreatureSetPlayer` 0x6F41C0 writes the local player's (0x6F423B). `SetCreature` is called by
`Creature::Initialise` whenever the creature has a player (0x47439D..0x4743A2), by `SwapMinds` (0x47C317, 0x47C323)
and by `LOAD_CREATURE`'s fn_0065BA40 (0x65BB5F), so the newest creature made for a player is theirs, whichever they
had. `Creature::CreateCreature` 0x474B50 makes nothing for a player whose slot is full (0x474B58..0x474B60); the
feature script's `CREATE_CREATURE` (0x716F03..0x716F4A), the map script's `CREATE_CREATURE`
(`GSetup::MapCommandProcess`, 0x714E30..0x714E7F), `Creature::LoadFullyQualified` (0x4E8257) and the packets
(0x63C581, 0x63C70C, 0x63C754, 0x63D9DD) go through it. `Creature::Create` 0x474A20 does not look at the slot:
`Config::ProcessOneGameTurn` tests the local player's slot first (0x46B42B..0x46B436), fn_004F6610 picks a player
whose slot is empty (0x4F6624), and `LOAD_CREATURE` and `CREATE_CREATURE_FROM_FILE` (fn_0065BA40, `Create` at
0x65BB51) do not test it, so their creature takes the slot. The neutral player's slot names the last neutral creature
made: the playgrounds `0- SandBox Creature Training`, `Kapa's Land1 Playground` and `The Ultimate Sandbox Map` make
several, none refused.

The land scripts' two `CREATE_CREATURE`s go through `CreateCreature`, which also sets the global +0x2D2BC to 1 when
the gathering flag (g_game +0x14 bit 0x2000) is on (0x474B79..0x474B87):
- the feature script's (0x716F03): the point (`GetScriptPos` on the text, 0x716F39), the type (the first number, the
  row of `CreatureInfo`, not range checked) and the player (`GGame::GetPlayer` of the second number, 0x716F10: none
  past 7). What it makes, or NULL, becomes the last created object [0xD99384] (0x716F4A);
- the map script's (0x714E30): `MapCoords(cell x, cell z)` 0x602FC0 of the first two numbers as 16-bit cells (each
  `cell << 16 | 0x8000`, the cell's middle, altitude 0), the type (the third) and `GetPlayer` of the fourth (0x714E41).
  Nothing keeps its result.

Neither moves a development phase or gives a leash. Of the shipped scripts only `Scripts\comp.txt` (a development land
on `DEVDATA\Landscape\old.led`) calls the feature one, `CREATE_CREATURE("596.74,1435.19", 1, 1)`; no map script calls
the map one.

The removal: the destructor runs after `Creature::ToBeDeleted` 0x474F00, which has no write to +0xA4C. In the
original `GInterface::UpdateAllLeashes` (0x5D9185..0x5D919A) and `DrawAllLeashes` (0x5D93F3) go through the player's
+0xA4C, so with the slot at 0 the leash is neither updated nor drawn; neither clears the leash status
(`GLeashStatus` +0x14) there.

#### The creature's files

- **`Physique<file>`** in the same folder is written by `Creature::Save3D` 0x4E70C0 (every 600 ticks for the local
  creature when interface +0x1FC and +0x1058 are 0, on `ToBeDeleted` and on `ClearMap`) and read only by the front
  end's tattoo editor (0x4E7310, from 0x54284A); never by `LOAD_MY_CREATURE`. Layout: int species; floats size
  (LH3D +0x90), strength (physical +0xC), fat (physical +0x14) and alignment; then two counted dword lists (skin marks,
  LH3D +0x5184). `PhysiqueC4ba71b36.erc`: Mandrill, size 2.0, strength 0.84212, fat 0.4, alignment 0.118912, 0 and 3
  entries.
- **The save as it is deleted** (`Creature::ToBeDeleted` 0x474F00, the save at 0x474FBA; bw1-decomp Creature.cpp:986):
  a creature whose player has a leader interface status with a session player, and not a remote one, saves its mind
  and its physique to the profile's files as `ClearMap` does. The map's clear reaches it too (`GameLists::ClearMap`'s
  `LivingList.ToBeDeletedAvailable`), right after its own save of the same creature, so the files end the same.
  openblack: `player_creature::SaveCreatureAsItIsDeleted`, from `ecs::ToBeDeleted`, with a kept profile played (a run of the checks writes nothing), for a creature the local player
  owns (a script's delete, a swap); the map's clear resets the registry whole, so only its own save writes there.
- **What goes with a deleted creature** (2026-11-23): after its mind is saved and before its reactions go, in the original's order, the villagers it called to its dance (in the hand, worshipping it or under its control) leave the dance and decide afresh, and its list of them empties; its leash comes off every interface of its player (the desire the leash made dominant let go, the confinement cleared); the miracle it holds is deleted; its two casting beams, its last swap's beam, its gesture's glowing chain and its leash's mark go at once with their effects, not faded; then its dance is deleted. openblack: `villager_creature_dance::ReleaseCreaturesDependents`, `LeashSystem::TakeOff` and `ecs::DeleteCreaturesOwnThings`. Still not ported: its own effects and visuals and its bookmark's graphic (openblack draws the leash's bookmark from the creature's state each frame, so nothing of it is left).
- **The creature's web page** ✅, `<profile folder>\html\<creature name>.html`, is written by `fn_0047B440`, whose
  only call is `Creature::ProcessState` 0x473A8B, right after `SaveMind` (0x473A48) and `Save3D` (0x473A84) in the
  600-tick save: physical +0x70 (the turns lived) above 0 and a multiple of 600 (0x473957..0x473973), the creature's
  player (vt +0x1C) the local one (g_game+0x205A59), that player's leader interface status `MyInterfaceStatus`
  (0x4739C3), the local `LHPlayer`'s +0x1FC 0 (0x4739E4; 0 in the campaign: the frozen copy keeps such pages, e.g.
  `Profiles\_s_i_s_i\html\sisi.html` for a creature named sisi) and creature +0x1058 0. It is unconditional there,
  whatever the two saves did.
  - **The values** (0x47B47F..0x47B93B): a list (`fn_00578500`) of nodes of 500 bytes, the key at +0 and the value at
    +0xFA, each pushed at the head (`fn_00578060`); `fn_00577ED0` looks a key up from the head with an exact compare,
    so the last value given of a key wins. In order: `name` (creature +0xE0 through `WCHAR2CHAR` 0x53B4A0:
    `WideCharToMultiByte(CP_ACP, 0, name, -1, [0xCD06F8], 0x3FF, NULL, NULL)` (0x53B4A4..0x53B4B9), so the machine's
    code page with Windows' best fit and its default character, then a zero at the returned count (0x53B4BF): a name
    of 0x3FF bytes or more fails and gives the empty text), `health` (vt +0x11C, `Object::GetLife`), `alignment` ([+0x168]+8), `age`
    (physical +0x8, "%d"), `energy` (physical +0x1C), `strength` (+0xC), `fatness` (+0x14), `exhaustion` (+0x30),
    `dehydration` (+0x34), `itchiness` (+0x20), `amount-of-poo` (+0x2C), each "%.2f" of the float as a double; then
    "%d" of creature +0x16C..+0x184: `num-people-killed`, `num-animals-killed`, `num-creatures-killed`,
    `num-battles-fought`, `num-battles-won`, `num-poos`, `num-mushrooms`; `picture_dialog_0..4`, the five captions at
    0xDE1008 (500 bytes apart), which the `Temple`'s `CreatureRoom` constructor sets to help text 0x1962
    (0x786628..0x78665D) and `CreatureRoom::TakeScreenShot` 0x789A70 replaces (from fn_0047BC50, under fn_0047BA70,
    the call after the page at 0x473A92); `desire-<name>` for the 40 desires, the name the desire info's +0x100 (its
    row's third text in info.dat, "impress" for the first), the value "%.2f" of the level at mind +0x150 + 4 × the
    desire (0x47B792..0x47B803); `beliefs_<type>` "%ld" of `CreatureBeliefs::GetNumBeliefsAboutType` for the 24 types
    (0x47B805..0x47B849); `spell_received_<0x416 + slot>` = "1" for the first of the 16 `CreatureReceiveSpell` slots
    whose state ([+0x370]+8, 0x18 apart) is not 0 (0x47B84B..0x47B888); `how_nice_player_has_been`, "%ld" of
    `GetDiscreteAlignmentValue`(mind +0x18C58) + 0x46A; `how_much_attention_player_has_given_me`, "%ld" of 0x471 + the
    scroll's attention level ([The attention its god pays it](mind.md#the-attention-its-god-pays-it)). The "%.2f"
    is the C library's: on the oracle `__cfltcvt` 0x7CCD8B gives 0.125 "0.13", 0.875 "0.88", −0.0 "0.00", −0.001
    "-0.00", 99.995 "100.00" (`fixed_format::Fixed`).
  - **The page** (`fn_005780F0(".\scripts\creature_html.tmpl", "%s\html\%s.html")` 0x47B989, the user path of
    `PathCreator::GetCurrentUserPath` and the name): the template is opened "rt" first (missing: it returns 2, nothing
    made), then `<user path>\html` is made unless `GetFileAttributesA` says 0x10 or 0x80, and the page is opened
    "wt", so both read and write go through the text mode. Each `fgets` of 0x800 bytes (0x578228) is copied into a
    zeroed buffer of 0xFD0 bytes; "[$" starts a key, read up to a "$" or the line's end, and its value is copied (none:
    nothing, which leaves a zero byte that ends the line `fputs` writes); the "$" and the character after it are passed
    over unless the line ends there (0x578262..0x5782E2). The shipped template's keys are `name`, `age`, `alignment`,
    `strength`, `health`, `energy`, `num-people-killed` and `num-battles-won`; it and sisi.html differ only in them.
- **`Profiles\<name>\creature.lhp`** is written next by the same `fn_0047B440`: `GenerateCreatureHTML` `fn_00578330`
  (0x47BA41, path "%s\creature.lhp" 0x9D0450) writes the same values as an "LHNILD" archive with a "CREATURE" section
  and up to five `creatureshot_%d.jpg`, with the account's login name in it, every character but a letter, a digit
  or "-" changed to "_". Nothing reads it back. Its header (`fn_005776E0`) is the game's only `srand(time)` (0x577721),
  followed by a `LocalRand(0x8000)` (0x577731).
- **The pictures** (`Creature::ConsiderTakingSnapshot` 0x47BA70, every turn from `Creature::ProcessState`): while an interface status of the creature's player looks at it (`GetInterfaceStatusLookingAtCreature`, the same test as [the attention](mind.md#the-attention-its-god-pays-it)), more than 10 whole seconds after the last thought (game turns since `GameTurnOfLastSnapshot`, an unsigned division by 1000 / the turn's ms) and on a turn its 3D creature's telling-moment flag is up (+0x5268: cleared each 3D update, set as an individual or held-object action's animation passes its half, as a kiss passes its kiss time, and as a fight blow lands). An action it holds a picture of is left there, the turn not kept. Else the score is the age share (1 under 30, 0.9 under 100, else 0.8) times the plan's agenda priority, then times the action table's `SnapshotPriority` (+0xE8), each clamped 0..1: the exe multiplies in that order (0x47BBA6, 0x47BBAC), which bw1-decomp's C writes the other way round; the turn is kept. With five held (`MaxSnapshots`) the first of the lowest score below 1 (`GetWorstSnapshotIndex` 0x47BD90) goes if the new one scores higher, else nothing is taken; with all five at 1 the index is 5, no such node, and the game reads through a null node (ours keeps nothing there). The picture's number is the count held after that, so a replacement writes file and caption 4. The caption is " " + help text 624 + the plan's desire (`TakeSnapshot` 0x47BC50); the five start as help text 6498 (`HELP_TEXT_PAUSE_STATS_01`) as the temple's creature room is made. `CreatureRoom::TakeScreenShot` 0x789A70 asks `ScriptedScreenShot::Request` for a full 400×300 RGB capture of the screen as it is (`TakeFullScreen` 0x821370: steps of the size times 1/300 and 1/400, each pixel the mean of the one picked and the one picked before it in its row), and `CreatureRoom::ProcessScreenShot` 0x7899F0, from `GGame::Loop`, writes `<user path>\creatureshot_<n>.jpg` through libjpeg with `jpeg_set_defaults` (quality 75). The list is not saved. openblack: the rules are `creature_web_page::TakesPicture`, `Score`, `Keep`, `CaptionText`, `TakePicture` and `EncodeJpeg` (raffclar's, from his 0657310ff; tests `CreatureWebPage.*`). The moment is `CreatureAnimation::actionMoment`, set as a once-played action's turn step passes its middle (`creature_layers::PassesActionMiddle`, test `CreatureLayers.AnActionPlayedOnceGetsToItsMomentPastItsMiddle`) and as a blow lands (`CreatureFightSystem::TestHit`); ours has no kiss of the body yet, so the kiss's moment waits with it, and a step that passes both the middle and the end of a short action counts as the moment (the original's cyclic time may wrap there; not measured). The thought is `CreatureWebPageSystem::CreatureTurn`, in the local player's primary creature's turn right after its page, which uses up the moment (every other creature's moment is used up in its own turn); the picture is of the frame on the screen when it was kept (a profile is kept), else of the next frame drawn, and comes back into `<profile folder>/creatureshot_<n>.jpg`; the page's `picture_dialog_0..4` are the captions, help text 6498 until a picture is taken for one. The system lasts as long as the program, as the captions do. With no profile kept (every check) nothing is asked or written; the choice still runs. The debug bar's profile menu shows how many pictures the creature keeps.
- `GGame::GetNextPlayerWithNoCreature` 0x550A30 has no callers (it also ignores its argument).

#### The natives Land 1 reaches on it

| Native | Original | Pops, in order | Does |
|---|---|---|---|
| 197 `CALL_PLAYER_CREATURE` | 0x6F3D40 | player | `ftol`, `ConvertScriptPlayerToGamePlayer` 0x6EB9A0 (0: the neutral slot's player, n: n − 1), `GetPlayer` 0x5509B0; the game player's creature (+0xA4C, set by `GPlayer::SetCreature` 0x64B4F0) through `AddScriptGameThing(c, 0)`; none: "No creature of player %d" and 0. A game player of 8 or more has no `GPlayer` and +0xA4C is read through the null (a crash); the shipped scripts pass 1, 2 and 3 only (SetupComputerCreatures' PlayerNumber is 2 or 3) |
| 223 `SET_CREATURE_HOME` | 0x6F4A20 | z, y, x, the object | a creature: +0x1200 / +0x1204 = `ftol(x × 6553.6)` / `ftol(z × 6553.6)`, +0x1208 = 0 (y dropped) |
| 208 `SET_CREATURE_DEV_STAGE` | 0x6F4820 | the stage (an int), the object | a creature: `MoveToDevelopmentPhase(stage, 0)` |
| 205 `DEV_FUNCTION` | 0x6FC130 | the function (an int) | the table below |
| 282 `CREATURE_IN_DEV_SCRIPT` | 0x6F5680 | the object, the value | a creature: +0x10C0 = the value as popped |

The object natives print "Thing not found!" / "Thing not creature!" and do nothing for anything else.

`OPPOSING_CREATURE` 332 (`GScript::GetOpposingCreatureType` 0x6F5AC0; no shipped script calls it) pops the god (an
int) and pushes, as an int, dword `god` of row `type` of the info table `DETAIL_OPPOSING_PLAYERS_CREATURE`
(`GInfoArrays::ScriptOpposingCreatures`, base 0xD95E50, rows of 0x1C bytes, the three dwords at +0x10 read at
`[(type × 7 + god) × 4 + 0xD95E60]`), where `type` is the local player's creature's info type (`GPlayer` +0xA4C, its
`Object::info` +0x28, `GObjectInfo::type` +0x10: the giant ape 0, the cow 1 … the gorilla 16). Nothing is checked: no
creature reads through the null (a crash), and a god outside 0..2 reads the next row's base fields.

Who reads the two fields [V]. +0x10C0 (`CREATURE_IN_DEV_SCRIPT`) is read by `Creature::SendCandidateHelpScript`
(0x4CA113: while it is set, a help script is sent only with an object), by sub_4C58E0 (0x4C598A, which answers "free"
when it is 0; a table entry with no static caller), saved by `CreatureMental::SaveMind` (0x4E7EA5) and shown by
`Creature::DisplayStatistics` (0x4767EA). `SetToZero` (0x474249), `GScript::SetCreatureInDevScript` (0x6F56F3) and the
13 CreatureHelp starters sub_4CAC40..sub_4CAE80 (each starts its help script and sets it to 1) write it, and so does
`GScript::Reset` (0 for the local player's creature, 0x6EB3CC), which a playground's start runs before the map's clear
saves the creature ([the scripts' restart's other writes](../scripts/land-change-and-saving.md#the-scripts-restarts-other-writes);
openblack: `player_creature::EndMyCreaturesDevScript` in `Game::ChangeLand`). +0x1108 is
the first of the four leash-known ints (+0x110C..+0x1114 the evil, rope and good leashes): `GGame::DoAction` reads them
by leash type (0x63FE50, 0x63FEE0) and `SaveMind` saves them (from 0x4E7EB6); `SetToZero` (0x474311),
`GPacket::ProcessPacket` (0x63DA64) and fn_0065BA40 (0x65BBA3) write them.

**`DEV_FUNCTION`** (`SCRIPT_DEV_FUNCTION`, bw1-decomp `include/chlasm/ScriptEnums.h`; jump table 0x6FC4E4), on the
local player's creature:

| n | Name | Does |
|---|---|---|
| 1 | START_DEVELOPMENT_SCRIPTS | `MoveToDevelopmentPhase(0, 0)`, the home copied to +0x11A8, +0x11B4 = 12.0 (no null check) |
| 2 | ROPE_LEASH_ENABLED | +0x1110 = 1 |
| 3 | OTHER_LEASHES_ENABLED | +0x1114 = 1 (0x6FC233), +0x110C = 1 (0x6FC25C): the good and evil leashes known; no slot is written |
| 4 | LOAD_MY_CREATURE | `SetPacket(0x4E)` (0x6FC270) |
| 5 | RESET_ESCAPE_STATE | `TutorialState` = 1 |
| 6 | MY_CREATURE_POINT_OUT_HIGHLIGHT | a spiral search for a `ScriptHighlight` that is not a did-you-know, then a forced plan |
| 7 | CLEAR_INTERACTION_MAGNITUDE | mind +0x18C5C = 0 |
| 8, 9 | MY_CREATURE_CAN_DIE, CANNOT_DIE | +0x1158 = 1, 0 |
| 10 | CREATURE_HELP_ON | nothing (the jump table's entry is the function's end, 0x6FC4DB) |
| 11 | CREATURE_HELP_OFF | with a creature, `fn_004CA580`(n) on it for n = 0..41 (0x6FC47F..0x6FC4B2): each empties the creature's list of help messages of kind n (+0x220 + 8n, the count at +0x224 + 8n), the lists the help stacks its messages on (`fn_004CA340`) and reads when each was last told (`fn_004CA290`), deleting every entry |
| 12 | ENTER_SAVEGAMEROOM | `GoInsideCitadel(5, 0)` |

**Pointing out a highlight** (`DEV_FUNCTION` 6, bw1-decomp `ScriptFunctions.cpp:2409`): 81 cells of the game's spiral
from the creature's cell, and in each cell the first highlight that is not a did-you-know: a belief about it, the plan
(the desire to obey its player, action 321 PointOutHighlight, the highlight, 1.0) forced with
`ForceActivityAndForceAction(plan, 1, 1)` and the plan commanded; the spiral goes on, so the last cell's highlight
holds the plan. Its builder (`CreatureAgenda::ConstructSubActionsForPointOutHighlight` 0x4C28D0, bw1-decomp
`CreatureAction.cpp:6835`, read in v1.42 2026-11-15): the nearest camera's status; none, "no camera" and a failure.
With the camera more than 30 (0x4C2968) from the creature's point (`MapCoords::GetLHPoint`, the land's height plus its
altitude), through the air (`LHPoint::GetNorme`), the main look at the camera (0x42) of 1000 / ms a turn ticks, curious,
then the main individual action 0x45 (69); then the point at the highlight (0x51) of 1.0 s, amazed, looking at it, and
the main look at the camera of twice those ticks (`fadd st0, st0` at 0x4C2B16), curious. openblack:
`CreatureMindSystem::PointOutHighlight` (`creature_training::HighlightToPointOut`, the plan forced through
`ForceActivity` and commanded only when made), `creature_mind::PointOutHighlight`, `FarFromCameraToPointOut` (the
creature's place as it stands, the camera's own); test `CreatureScriptAgendas.PointingOutAHighlightLooksAtTheCameraFirstOnlyWhenFarFromIt`.
Each highlight the spiral meets is come across and forced in turn, the last one's plan staying
(`creature_training::HighlightsToPointOut`; test `CreatureTraining.EveryHighlightTheSpiralMeetsIsPointedOutInTurn`).
Still different: a plan that can't be made (no camera) is not commanded.

Packet 0x4E (handler 0x63D86B, jump table 0x63DDCC) makes or loads the sender's creature at its citadel's home
(`CLANCREATECREATURE<nn>` start data: `CreateCreature` and phases 0-12; otherwise `Creature::Load`, at 0x63DA4F),
then sets +0x1108, +0x110C, +0x1110 and +0x1114 to 1 and phase 13: multiplayer and skirmish only.

**`GET_INTERACTION_MAGNITUDE`** (270, `GScript::InteractionMagnitude` 0x6F50D0, read in the v1.42 exe 2026-10-24):
POP the object; no thing: "Thing not found!" and 0.0 pushed as a float; a thing that is not a creature (vt+0x34):
"Thing not creature!" and 0.0; a creature: its mind's (+0x164) +0x18C5C pushed as a float (0x6F5145..0x6F5162).
That field is `CreatureAttitudeToPlayer`'s last feedback (the attitude at mind +0x18C40, field +0x1C):
`UpdatePlayerFeedback` 0x4C81D0 writes it with the feedback `UpdateAttitudeToPlayerFromFeedback` 0x4E1080 is given
(its only caller; +0x20 = the game turn), and `DEV_FUNCTION` 7 clears it (0x6FC2CD). The only instructions of the exe
naming mind +0x18C5C itself are that clear and this native's read. openblack: `CreatureMindState::interactionMagnitude`, written in `CreatureMindSystem::UpdateAttitudeFromFeedback`;
test `ScriptHandNatives.TheInteractionMagnitudeIsHowStronglyTheCreatureWasLastRewardedOrPunished`.

#### A creature made from another

`CREATURE_CREATE_RELATIVE_TO_CREATURE` (069, `GScript::CreateCreatureFromCreature` 0x6F3790, read 2026-10-18): POP the
species (17 or more: "Invalid creature type", and it goes on), the place's z, y and x (x and z × 6553.6 to map
coordinates; y not used), the scale, then the creature: no thing gives "No creature for script" and 0; a thing that
is not a creature gives the same message and goes on. fn_004F6610 makes it:
- **Owner:** the first player, from `GGame::GetNextPlayer`(null) on, whose creature (+0xA4C) is none; **no player**
  when every one has one. `GetNextPlayer` 0x5508A0 walks the seven slots before the neutral one whatever their type,
  stopping early only at a slot of type 3 (the next player's +0x8E0, read in the v1.42 exe 2026-11-15), and
  `GGame::SetupPlayers` gives slots 1 to 6 type 0: on a land with one player who has a creature the copy goes to
  PLAYER_TWO, not to no player (raffclar's #621 gives it to no player; not taken).
- `Creature::Create`(coords, `CreatureInfo::Infos[species]`, owner), then Creature +0x1060 = 0 (**reactions off**:
  [mimicry.md](mimicry.md)) and +0x1064 = 0 (the feedback's look-at-the-camera and "Bring creature" step,
  [mind.md](mind.md); 1 for every other creature).
- **Size** (physical +0x6C) = the source's × the scale, given to the 3D body too (vt +8); **strength**
  `SetStrength`(the source's physical +0x0C × the scale).
- The 3D body's weak-strong target (+0xAC) = the source's, × the scale when 0 or more (÷ when below), kept from 0 to 1
  (then from −1 to 1); `Update3DCreatureFromAttributes` writes it again from the strength ([body.md](body.md)).
- Nothing made: "Creature not created!" and 0; else `AddScriptGameThing`(it, 1) is pushed.

openblack (`CreatureCreateRelativeToCreature`, `src/CHLApi.cpp`): owner, reactions off, size and strength as above
(ours, from the exe), and +0x1064 off as `components::CreatureLearningOff`: the player's strokes and slaps only stop
what it does ([The player's feedback in openblack](mind.md#the-players-feedback-in-openblack); the Creature spawner's
mind panel, Reactions, "Learns nothing from strokes and slaps"). The 3D weak-strong target written at the making: below. The original's `ProcessState` rewrites it from the strength
through `Update3DCreatureFromAttributes` (0x4737D2) every creature turn, and the morph reads it in
`LH3DCreature::UpdateTime`; whether a morph step can come between the making and the creature's first `ProcessState`
was read 2026-11-18: the making itself morphs nothing (fn_004F6610 calls only `GetNextPlayer`, `Creature::Create`,
the 3D body's `SetSize` and `CreaturePhysical::SetStrength`), and the first `ProcessState` writes the target again
(0x4737D2) before its `UpdateTime` morphs the body (0x473939 → 0x481FD8); but a script's set of the creature's
alignment morphs at once (`GScript::SetProperty` 0x70EF30 calls `Morphable::UpdateMorphing`), and four of the five
scripts that make a creature this way set it in the same turn (`18 of ‹it› = -1` in BlindWoman 126288,
CreatureGuardian 42457, Land4Ogre 122154; `= -18 of MyCreature` in CreatureMirrorFight 131210): so the made
weak-strong value is drawn for that turn, until the next `ProcessState` replaces it. openblack (2026-11-18): the
copy keeps the made target (`components::CreatureMadeWeakStrong`, `creature_morph::CopiedWeakStrong`: the source's
target times the scale, at most 1, a weak one 0, as fn_004F6610 writes it) for `creature_pose::TargetMorph` until
its next turn's morph (`CreatureAnimationSystem::PoseTurn` drops it first, as `ProcessState` writes the target again
before `UpdateTime`), so a script's alignment set in the same turn draws it; tests
`CreatureMorph.ACreatureMadeFromAnotherStartsWithItsWeakToStrongTargetScaled`,
`CreaturePropertyTest.ACreatureMadeFromAnotherIsDrawnWithItsMadeWeakToStrongTargetUntilItsTurn`. The players asked are the seven of `PlayerNames` before the neutral one, where the exe walks the game's
player list.

#### The development phases

`MoveToDevelopmentPhase` 0x4C59C0: when confined, unleashed and at phase 5 or more, +0x11B4 = 0; the phase to
+0x1268, +0x126C = 0; every desire unsuppressed and deactivated; then for each phase from 0 to the one asked, its "add"
list (10 slots) activated and its "remove" list (4 slots) deactivated (42 = empty); +0x194 = 0 and the agenda cleared.
No draw. The table is `CreatureDevelopmentPhaseEntry[14]` at 0xC84878 (stride 0x84) from `info.dat`'s
DETAIL_CREATURE_DEVELOPMENT (records of 0x74 bytes from 0x10B6C; the add list at +0x4C in memory, the remove list at
+0x7C). Adds by phase: 0: 5, 8, 9, 17, 18, 21, 24, 28, 35, 23; 1: 4, 6, 29, 38, 3; 2: 15, 19, 20, 36; 3: 14; 4: 33, 7;
5 and 6: 16, 37; 7: 31; 8: none; 9: 0, 10, 27, 13; 10: 2; 11: 1; 12: 0, 10, 27; 13: 1, 32, 34, 39, and 29 removed. At
phase 13, 33 desires are active; off are 11, 12, 22, 25, 26, 29 and 30.

**Phase 9, impressing a town** (read 2026-11-19; set by `GuideImpressTownNextLesson`, refs/chl/CreatureGuide.txt
line 851, whose script asks the creature for nothing else). What it changes is all in the tables: the four desires above;
the go-home distance (+0x40 of the entry, read by `Creature::GetGoHomeSource` 0x4DECA0) 999999, as phases 5 to 8;
the entry's +0x44 and +0x48 (120, 60) have no reader in the export. No reader of +0x1268 tests phase 9 itself (the
thresholds are 1, 2, 3, 4, 5, 6, 8 and 13). `CreatureMental::ConsiderLearningAction` 0x4E2380 gates a skill on its
least phase (`CreatureActionKnownAboutEntry` +0x50): of the six skills only `UseTotem` (row 2, 6 seconds) has 9;
no miracle (`CreatureMagicActionKnownAboutEntry` +0x50: 8 or 13) has. Its finished test
`HasFinishedDevelopmentStageLearnToImpressTown` (30 s) is reached only through the stage dispatcher that has no
caller. openblack: `CreatureMindSystem::MoveToStage` and `creature_watching::SeeSkill` from the same tables (test
`CreatureDevelopment.TheImpressATownStageBringsTheWishToImpressWanderlustSadnessAndBringingThingsHome`).

**A made creature's phase** (read 2026-10-18). `Creature::Create` 0x474A20 allocates through `Base::operator new`
0x4366F0, whose fn_00436870 zeroes the block (0x4368C4), and neither constructor's `SetToZero` 0x474130 nor
`Initialise` 0x474350 writes +0x1268 (`Initialise` writes only +0x126C, 0x474596): a made creature is at phase 0
with no phase list applied. Each desire's activation starts as bit 0x2000 of g_game +0x14 (`CreatureDesires::Initialise`
0x4DC100, through the getter `Creature::IsInGathering` 0x479440). That bit is set only at start-up, by `start_system`
0x6433B1, when the registry value `GatheringFlag` of `Software\Lionhead Studios Ltd\Black & White\BWSetup` is
non-zero (`RegistryRetrieveULong`, 0x643385); a normal install has none, so a made creature has every desire off.
Then by path:
`CREATE` type 12 (fn_006F11A0, 0x6F14B6; the tutorial's creatures) and the land script's creature (`GSetup::MapCommandProcess`
0x714E7F) move no phase; packet 0x4E's new creature goes through phases 0-12 then 13, its load to 13; the creature
made beside another (sub_474BA0, 0x474C3F) and the computer creatures go to 13; the creature packet at 0x63C581
goes to 13 in multiplayer, and in a single-player game, for the local player on land 1, to phase 0 with help script
12 (`SendCandidateHelpScript`, 0x63C608). `CREATURE_CREATE_RELATIVE_TO_CREATURE`'s maker fn_004F6610 (`Creature::Create`
at 0x4F665A) moves no phase either, and the unreferenced child maker sub_474BA0 goes to 13 (0x474C3F); the callers of
`MoveToDevelopmentPhase` are the thirteen listed by xref (re-read 2026-10-22). openblack: a creature the game makes
through `CREATE` (`player_creature::MakeForScript`), the land scripts' `CREATE_CREATURE` (`MakeForLandScript`) or
`CREATURE_CREATE_RELATIVE_TO_CREATURE` is put at phase 0 with every desire off and unsuppressed and counted as set for
the phase, so its first mind turn brings no list (`player_creature::StartAtFirstStage`, `creature_desires::SwitchOffAll`);
a loaded creature goes to 13 as above; the debug tools' and tests' creatures start at 13 (openblack only).

#### A script's focus

`SET_FOCUS` on a creature (`GScript::SetFocus` 0x6F90B0): a creature is first put under script control (vtable
+0x440, bit 0x400 of +0x24), then `Creature::SetFocus(LHPoint)` 0x4F6760 (vtable +0x510; other objects take
`Object::SetFocus` 0x6393A0, the yaw snap). It stores the point in the mind (+0x1D3F4 = +0x1D3F8 = 1, the point at
+0x1D400), `PrepareCreatureForScriptedAction(1)` 0x4F6A90 (script control, `FinishActionUnsuccessfully`, a scripted
plan of desire 0x18 and action 0x16 into mind +0xF48, the sub-action agenda at mind +0xFA8 reset), then queues
sub-action 7 "TurnToFacePos" with `LookAtPosition` 0x4D1460. Each turn its phase 0 (0x501660) is done when the point
is less than 0.1 away or within π/8 of the creature's heading; otherwise `StopMoving` and `StartTurningAction`;
phase 1 (0x501730) waits for the body action to end. No draw on this path (the agenda's `GameRand(7)` at 0x4FF086
needs a second function, which this sub-action has none of). Its release: `RELEASE_FROM_SCRIPT` 0x6FB380 →
`ReleaseControlFromScript` 0x70D540 → `ReleaseScriptThingIntoTheGame` 0x70F600, script type 12 → 0x4F7060: the focus
off, `FinishActionUnsuccessfully`.

#### The tutorial's creatures

`CreaturesInGlade`, answers 0-2: made by `CREATE` type 12 (`GScript::CreateThing` 0x6F1B20, case at 0x6F149C) with no
player, then `CREATURE_SET_PLAYER` 0x6F41C0 (+0xA4C, +0x1070, the name: with a leader interface, `wcscpy` of the session's user data for
the local player over the creature's name, +0xE0; that user data is `LHNetBase::UpdateUserData` 0x5EB970's copy of
the profile, `PlayerProfile::CreatureName` first; openblack `player_creature::GiveProfileName`, the profile played's creature name). Offered: the Cow (row 1), the Ape (row 0) and
the Tiger (row 2) by (2233, 3152) (ip 44076-44096).

The create switch (fn_006F11A0, shared by `CREATE`, `CREATE_WITH_ANGLE_AND_SCALE` and `POPULATE_CONTAINER`, called at
0x6F1BBC, 0x6F2EF0 and 0x6F20CE) makes a creature with `Creature::Create(coords, &CreatureInfo[sub_type], NULL)`
(0x6F14B6; the sub-type is not range checked, and with no player the bounds test does not refuse it), then +0x1060
(reactions on, [mimicry](mimicry.md)) = 0 (0x6F14BE). With no player `Creature::Create` gives it no slot, and its test
of the player at 0x474A84 jumps to 0x474B07, which copies the three dwords of the switch's MapCoords to the home
+0x1200..+0x1208 as they are: x and z on the fixed point as the switch made them once from the script's point
(0x6F11B4), not rounded again, and the altitude, which the switch zeroes for every type but 1 and 8
(0x6F1208..0x6F1212), so on the ground. `ProcessState` keeps it, as it rewrites the home only for a creature with a
player ([The home follows the temple](#the-home-follows-the-temple)). The switch's common step then draws it with its
own angle and scale (`GetYAngle` vtable +0x508, `Creature::GetScale` +0x120, 0x6F15F8..0x6F1610), not the script's. No
development phase is moved. In `challenge.chl`, `CREATE` of type 12 is called by `CreaturesInGlade` (rows 1, 0, 2),
`CreateGuideCreature` (11, 5, 9; run by the guide scripts `MeetTheGuide`, `MoveTheGuideAround`, `GuideImpressTown*`,
`CreatureDevGuideTeachesFight` and `TheStorm`), `CreatureBreeder` (6 calls, run by `RunCreatureBreederLand`),
`TheLostFlockGotAllSheep` (11), `LostTreasureMain` (8), `FishPuzzle` (7), `BlindWomanMain` (4), `LionPuzzle` (5),
`MissionariesReturned` (10), `VillageWavingSequence` (13), `SwapToApe` (12, 0), `SwapToCow` (1) and `SwapToBrownBear`
(9) (a scan of the bytecode for the call with the type pushed as 12).

#### The home follows the temple

`Creature::ProcessState` (0x472E1A..0x472EA5) rewrites the home +0x1200 / +0x1204 / +0x1208 on every step, with no
state test, whenever the player, `player+0xA44`, the citadel (`player+0xA48`) and its heart (`Citadel+0x30`, a
`CitadelHeart`) exist: the heart's `Game3dObject` (`Object+0x40`) special point #15 (vtable +0x1CC with edx = 15,
`Game3DObject::GetSpecialPos` 0x63B040) in world space, x and z × 6553.6 truncated, altitude 0. So `SET_CREATURE_HOME`
only lasts while there is no heart. On Land 1 point #15 of `b_first_temple.l3d` is the last of its 16 extra metrics,
local (-9.318, 0, -20.437); with the heart at (1915.05, 2508.89) turned 36.0 rad (`CREATE_PLANNED_CITADEL` angle
36000 × 0.001) it is (1895.97, 2520.75), 0.87 m from the script's HomePos.

#### Drawn smaller in the pen

`Creature::ShrinkDownIfNearCitadel` (its Mac name; `fn_004EFCE0` in the exe's symbols, called only from
`Creature::ProcessState` at 0x472F72) takes the real scale (`[+0x160]+0x6C`, read there directly at 0x4EFCEC;
`GetScale`, vtable +0x120 0x47B190 → `CreaturePhysical::GetUserSize` 0x4EF4F0, reads the drawn +0x90 instead) and,
when the owner's citadel heart is built (`CitadelPart::IsBuilt` 0x464AD0, vtable +0x890), the distance `d` from the
creature to its home +0x1200 is at most 16 m (`GUtils::GetDistanceInMetres` 0x74CD70) and the creature is between
the pen's walls, draws it at `0.22 + (real − 0.22) × (clamp(d, 14, 16) − 14) / 2` (constants 0x8D14C4, 0x8D14C8,
0x8D1520) through `LH3DCreature::SetSize` 0x480530; elsewhere at its real size. The walls: θ0 = the heart's
`GetYAngle` (+0x4C, radians as stored) + 3.83, θ1 = θ0 + 0.897598 (2π/7); with dx, dz the drawn creature (+0x78,
+0x80) minus the heart's point in metres, inside is `cos θ0·dz − sin θ0·dx ≥ 0` and `sin θ1·dx − cos θ1·dz ≥ 0`
(the heart's arms 0 and 1). The real size is never written, so it comes back as the creature walks out; no draw; no
state. In the Creature Cave (`CreatureRoom::InitEngine` 0x787BD8) the creature's copy takes the real size. On Land 1
the home is inside the pen (9.78 and 9.01; 0.87 m), so from turn 8 the creature is drawn at 0.22.

#### Everything SetSize derives

Because `ShrinkDownIfNearCitadel` calls `LH3DCreature::SetSize` 0x480530 every turn (all its paths end at
0x4EFE59..0x4EFE69), with the pen size in the pen and the real size `[physical+0x6C]` elsewhere, every value SetSize
sets is the pen's while the creature is there. With `arg` its argument and `s` = ClampScale(arg) (0.05..4):

| Address | Field (names from the sync log `fn_0048F830`'s strings) | Value |
|---|---|---|
| 0x480533..0x48054F | local rate | 1.6 − (arg × 0.5) × 0.85 = 1.6 − 0.425·arg |
| 0x480553..0x48055F | local f, stored as a float | (arg × 0.5) × 1.75 + 0.25 = 0.875·arg + 0.25, **arg unclamped** |
| 0x480599 | +0x90 UserSize | s |
| 0x4805A1..0x4805B1 | +0x94, the drawn scale | s × 15 / +0x8C |
| 0x4805B7..0x4805C1 | +0x4844 WalkSpeed | f × 8 |
| 0x4805C7..0x4805D1 | +0x4848 RunSpeed | f × 20 |
| 0x4805D7..0x4805F0 | +0x4838 CurrentSpeed | min(current, RunSpeed) |
| 0x480608 | +0x484C Acceleration | 12 |
| 0x4805FE..0x480612 | +0x4858 (head look) | rate × +0x485C |
| 0x480618..0x480622 | +0x4850 BodyTurnAccel | rate × π |
| 0x480628..0x48063C | +0x498C / +0x4990 breath | 5 / (1 / √s) = 5·√s |
| 0x480642..0x48064C | +0x5228 radius | +0x94 × +0x5224 ([The creature's radius](body.md#the-creatures-radius)) |
| 0x480652..0x4806A7 | leash lengths | `fn_005E6980` per untied leash |

The size at +0x90 is 0.05 when the size is not above 0.05 (`fcomp` [0x8AC3F4] 0.05f, `test ah, 0x41` at 0x48056F, so
also for a NaN), else the size when it is below 4 (`fcomp` [0x8AB418] 4.0f, `test ah, 1` at 0x480580), else 4.

The walk reads them so: the gait 0x48D940 (called from the walk step 0x49145E with the turn's distance) blends stand
and walk below WalkSpeed with weight speed / +0x4844, and walk and run above it with (speed − walk) / (+0x4848 −
walk); its stride is the animation's stride × **+0x94** × the weight (0x48D9BA..0x48D9C3, 0x48DA59..0x48DA63), and the
walk advances by walk duration × distance / stride. The step-or-walk choice divides the distance by +0x94
(`fn_00483AB0` 0x483CB7), and a step moves IntTimeInc × **+0x94** / duration × displacement a frame (0x490F79). So
in the pen the creature walks at the pen size's speeds with the small body's stride: at the same fraction of its top
speed its feet cycle in proportion to (0.875·s + 0.25) / s, 2.011 at 0.22 against 1.125 at size 1 and 1 at size 2.

The other readers of the size it is drawn at: the animations' playback rate (`UpdateTime` 0x481E45..0x481E66, 1.6 −
0.425 × +0x90, also the turning's and the object actions'; the frame's step is kept as an integer, AnimTimeInc
+0x48BC = ftol(ms × rate)); the breath period; the leash lengths (`fn_005E6980`, refreshed each turn);
`Creature::GetHeight` (0x477F50, +0x90 × 15) and `GetScale` (0x47B190 → `GetUserSize` 0x4EF4F0, +0x90); the hand's
holding and touch height (`ObtainRequiredHandPosition`, through GetHeight); the follow camera's height
(`CameraModeFollow::Update` 0x44C541, 0x44C6C8, 0x44C744); the sound size key (`fn_00483290` 0x483337..0x483360,
clamp(ftol((2 − +0x90) × 1.5 + 1), 1, 3)); the footprint's side (0x483582) and the hair's scale (0x4ED548). The duel's
too: `AttemptAttack` 0x489CE0 takes each blow's reach and height from a per-blow table times +0x94 (so in mesh units;
0x489F68, the height against the opponent's), the back (anim 0x8A) and forward (0x89) steps' strides × +0x94
(0x48A1E3, 0x48A20C), and lands a blow only between 0 and 7.5 × +0x90 deep (0x48A21A). The opponent's height there is
`fn_004867B0`, its head bone in the drawn bone buffer (`fn_004813B0`, bone +0x51B8) above the ground, so it follows
the pen size as well. The fight's action step 0x48A5E0 moves the body by the animation's displacement × rate ×
IntTimeInc × +0x94 / duration (0x48A651); its blow test casts rays 0.2 × 15 × +0x90 long, twice that for anim 0x82
(0x48A96B), from the blow's bone points against the opponent's drawn body (`fn_00483160`, `fn_008683C0`); the height
share a blow lands at is the table's height × +0x94 over `fn_004867B0` (0x48AD89); the damage factor is (+0xAC +
3)/(the opponent's +0xAC + 3) × +0x90 / the opponent's +0x90 × the blow's speed, within [0.04, 2], doubled for 0x82
(0x48B064..0x48B0CA).

#### A land change: the creature saved and made again

- **The save.** `GGame::ClearMap` 0x552BB0 (from `GGame::LoadMap` 0x552F40, which `LOAD_MAP` calls; see
  [Random numbers](../engine/random.md#the-seeds) for the name) begins by saving the local player's creature (the
  player at g_game+0x205A59, its creature +0xA4C; 0x552C3A..0x552D54): only when there is one, the player has a
  leader interface status, and creature +0x1058 is 0. The name is the local `LHPlayer`'s +4 string (interface
  +0x1BC), the profile's `file` value. Then:
  - `CreatureMental::SaveMind(".\Scripts\CreatureMind\" + name)` 0x4E7820 (0x552CE9, the format string 0x9CF968);
  - `Creature::Save3D(".\Scripts\CreatureMind\Physique" + name)` 0x4E70C0 (0x552D54, the format string 0x9CF944).
  So the file is the profile's own mind file, the same one `LOAD_MY_CREATURE` and `CURRENT_PROFILE_HAS_CREATURE`
  read, written over at each land change. The name is joined as it is, also when it is empty: both savers open their
  path with `LHOSFile::Open` 0x7BC730 mode 0 (`CreateFileA`, `GENERIC_READ|GENERIC_WRITE`, `CREATE_ALWAYS` or
  `TRUNCATE_EXISTING`), and on a failed open they only clear their "open" flag (SaveMind 0x4E78BC, Save3D 0x4E7149)
  and go on without writing, so the second saver is called whatever the first did. With an empty name the mind's path
  is `.\Scripts\CreatureMind\`, the folder, which `CreateFileA` cannot open: no mind file is written; the physique's
  is `.\Scripts\CreatureMind\Physique`, a file of that name, which is written.
- **+0x1058** is 0 for a creature of the campaign: `LoadFullyQualified` sets it to "start data given and its byte not
  1" (0x4E8271..0x4E8282; `LOAD_MY_CREATURE` gives none), the constructor's helper fn_00474130 to 0 (0x474136), and
  the multiplayer creature packet to 1 (0x63DA16). So only a multiplayer creature is not saved.
- **Every map clear saves it, a game's close too.** `ClearMap` is called by `GGame::LoadMap` (a land change),
  `GGame::Close` (its first call, 0x54EC86) and `GameOSFile::LoadAllGame` (a saved game's load). `pc_main` 0x641C60
  calls `Close` after every `StartGame` (0x641EFF), whatever the game's mode. So quitting the game, a restart or new
  game from the menu, and leaving a skirmish all save the creature. A skirmish's creature is saved too: packet 0x4E's
  `Creature::Load` gets the player's `StartGameData` (GPlayer +0xF4), which only the network lobby's fn_00625D30 makes,
  so outside one it is null and +0x1058 is 0 (0x63DA24, 0x4E8271). The +0x1058 = 1 write at 0x63DA16 is the lobby's
  `CLANCREATECREATURE` branch only.
- **The file is the one of the profile the game started as.** `ClearMap`, `LOAD_MY_CREATURE`
  (`GGame::LoadMyCreatureIntoNewMap` 0x552AC0) and the mind reader all name it by the session player's `UserFilename`
  (interface +0x1BC, +4). Only `LHSession::SetUserData` sets that, called by `LHNetBase::StartAGame` 0x5EBAF0 (once per
  game, before `StartGame`, from `UserFile`, which `UpdateUserData` 0x5EB970 reads from the current profile) and by the
  lobby's fn_00625D30. So a profile picked or made during a game keeps nothing of that game's creature: the game reads
  and writes the creature of the profile it was started as, until the next game starts.
- **The physique file** (`Save3D`): u32 the species row (`CreatureInfo` +0x1F4), f32 the 3D body's size (+0x90, the
  size it is drawn at, so the pen's smaller size when it is there), f32 strength (physical +0xC), f32 fatness (+0x14),
  f32 the alignment as saved (fn_004F5FA0: the value before a nice spell, else before a nasty one, else the
  creature's), then fn_00481040: a count and that many u32 from the 3D body's +0x5184 list (+8), and a second count
  and list (+0x1008). `PhysiqueC4ba71b36.erc` is 14, 2.0, 0.84212, 0.4, 0.118912, 0 and 3 entries.
- **The creature goes with the land.** `GlobalGameLists::ClearMap` 0x591520 (0x552DBF) first calls `ToBeDeleted(0)`
  on every creature (the list g_game+0x205BBC, next +0xA4; 0x591537..0x591555), and the creature's destructor
  fn_00475170 clears its player's +0xA4C (0x475279). So the next land's `LOAD_MY_CREATURE` finds no creature and
  loads it from the file just saved: Land 2 at ip 76347 (`Land2VortexEntry`), Land 3 at ip 103099 (`SetupLand3`), and
  `VortexEntry` at ip 106. This corrects the note that the creature goes with the player and the next
  `LOAD_MY_CREATURE` does nothing.
- **Skirmish.** The start mode 4 (`GGame::Init` 0x54F716) runs `ResetAndStartPlaygroundGame` 0x555990 and no CHL;
  `Creature::Load` 0x4E7FF0 is called only from fn_00552AC0 (`LOAD_MY_CREATURE`, 0x6FD2D7) and the creature packet 0x4E
  (0x63DA4F). None of the 19 scripts in `Scripts\Playgrounds` calls `LOAD_MY_CREATURE` or makes a creature for
  `PLAYER_ONE`; their creatures are the computer players' and neutral ones (`CREATE_CREATURE_FROM_FILE`). The packet
  is sent by `DEV_FUNCTION(4)` (0x6FC270), which `challenge.chl` never calls, and by `GGame::Init` itself (0x54FDD1):
  in a skirmish (g_game +0x205A0C) or a multiplayer game, when the local player has a citadel (+0xA48) and its leader
  interface status is the local one, at the cell of the citadel's creature home (0x54FD24..0x54FDD1). So the local
  player's profile creature is carried into a skirmish by the packet, made to know every leash and grown to phase 13
  ([The leashes a creature knows](leash.md#the-leashes-a-creature-knows)). This corrects the note that the original
  carries no profile creature into a skirmish.

#### Land 2's creatures

Khazar's and Lethys's creatures are not made by `Scripts\Land2.txt` (no creature command among its 39 kinds; it only
switches the two computer players on and builds their citadels at (2509.12, 1779.93) and (1006.36, 3677.02)). The
challenge script makes them: `LandControlAll` runs `LandControl1` (ip 155485) and **then** `LandControl2` (ip 155490),
which runs `EnterLand2` (ip 102763, the arrival scene), `EndEnterLand2` (ip 76137) and
`SetUpComputerPlayersAtStartOfLand2` (ip 75933, script id 268, address 74836):

| What | Khazar | Lethys |
|---|---|---|
| Marker (`CREATE` type 1, subtype 0) | (2540.93, 78.97, 1916.63), ip 74845 | (1050.88, 147.59, 3607.17), ip 74855 |
| `CREATURE_AUTOSCALE` factor | 1.2 | 1.5 |
| Script player | 2 (game PLAYER_TWO) | 3 (game PLAYER_THREE) |
| Runs (async) | `SetupKhazarCreature` (id 87, address 12414), ip 74890 | `SetupLethysCreature` (id 88, address 12779), ip 74894 |
| `LOAD_CREATURE` type | 7 = `CREATURE_TYPE_TORTOISE` | 4 = `CREATURE_TYPE_WOLF` |
| Mind file (data offset) | "KhazarCreature" (348) | "LethysCreature" (363) |
| `SET_CREATURE_NAME` text id | 5002 | 5001 |
| Alignment | = MyCreature's (ip 12768) | = -MyCreature's (`NEG`, ip 13133) |
| `CREATURE_FORCE_FRIENDS(1, it, MyCreature)` | yes (ip 12772) | no |

The species numbers are bw1-decomp `include/chlasm/CreatureEnum.h` (`CREATURE_TYPE`, Ape = 0). Both Setup scripts, in
order: `LOAD_CREATURE(type, file, player, GET_POSITION(marker))`; `It = CALL_PLAYER_CREATURE(player)`;
`SET_CREATURE_NAME`; `SET_CREATURE_DEV_STAGE(It, 13)`; `CREATURE_AUTOSCALE(1, It, factor)`; 45
`CREATURE_SET_KNOWS_ACTION(It, type, action, 1)` (type 0: actions 0-6; type 1: actions 1-6 and 10-41); STRENGTH (17)
and properties 26-33 set to 0.2; `RELEASE_FROM_SCRIPT(It)`; then a loop `while not THING_VALID(MyCreature):
MyCreature = CALL_PLAYER_CREATURE(1); SLEEP 5`; then the alignment (18) and, for Khazar, the friendship; and
`RELEASE_FROM_SCRIPT(It)`. `SetupLand5` runs Nemesis's twin, `SetupNemesisCreature` (ip 140952); `SetupLand3` runs
Lethys's again (ip 103147).

- **The mind files** `Scripts\CreatureMind\KhazarCreature`, `LethysCreature` and `NemesisCreature` are byte-identical
  (5268 bytes, version 25, species row 0, name "Matey"): the species comes from the script.
- **`LOAD_CREATURE`** (native 329, `GScript::LoadCreature` 0x6FD2F0) pops z, y (dropped) and x, and keeps the point as
  `MapCoords{ftol(x × 6553.6), ftol(z × 6553.6), altitude 0}`: the full fixed point, **not** the cell's middle that
  `LOAD_MY_CREATURE` uses. Then the player (`ftol`, `ConvertScriptPlayerToGamePlayer` 0x6EB9A0), the file name and the
  type (the raw integer). A player with a creature (+0xA4C) gets "Player has already his creature loaded, but I overwrite it" (0xC0D968) and the
  native **carries on**. A player without a computer-player object (+0x944) gets "Player has not a tocomputer player
  field" and nothing; `GPlayer::Init` 0x649190 makes that object for every player it sets up (0x6491C0..0x6491FD).
  Else `fn_0065BA40(type, &coords, name)` on that object.
- **`fn_0065BA40`** opens `".\Scripts\CreatureMind\%s"` (0x9CF968); a file it cannot open: nothing. Else
  `Creature::Create(coords, &CreatureInfo[type] (0xC60460 + type × 0x394), owner = the computer player's +0x28)`
  0x474A20 (the type is not range checked), `fn_0064B4F0` (the player's +0xA4C = it, then `fn_0064B510`), the file
  name to +0x1228, `CreatureMental::LoadMindIntoPreexistingCreature` 0x4E8440 (the version to 0xCAB174, the species
  dword read and **ignored**, `CheckValidation`, the mind `fn_004E84A0`, then `fn_004C9FE0(phase + 12, 0, 0, 0, 0)`),
  +0x1108 = +0x110C = +0x1110 = +0x1114 = 1, `MoveToDevelopmentPhase(13, 0)`, and the file closed.
- **One step for every creature from a file:** `fn_0065BA40` has three callers: `LOAD_CREATURE` (0x6FD422), the
  feature script's `CREATE_CREATURE_FROM_FILE` (0x716FA7) and `GComputerPlayer::InGameInit` (0x6571B9, the skirmish
  creature). The feature script's case (0x716F5C..0x716FA7) finds the owner with `GPlayer::GetPlayerFromText`
  0x64B5E0, which walks all eight player slots, the neutral one included (`GetNextPlayerAndNeutral` 0x550980: from
  g_game +0x18 by 0xA60 up to +0x5318, testing no player type, unlike `GetNextActivePlayerAndNeutral`; `_stricmp` with
  `PlayerNameText`) and gives the neutral player for a name none of them has (0x64B627..0x64B643); no player, or a
  player without its computer-player object (+0x944): nothing, and no message (0x716F67..0x716F75). Neither test
  fails in play: `GGame::SetupPlayers` 0x550410 sets up every slot, the neutral one (0x550490), the network's real
  players (`InitReal` 0x55064D) and every other as an unused "Player[n]" (0x55069F), each through `GPlayer::Init`
  0x649190, which makes the computer-player object when it has none (0x6491C0..0x6491FD); only the game's end
  (`Uninit`) and the start of a saved game's load, before the save's things are read, delete it. So a script can
  name any of the eight, whether the land uses that player or not. Else `fn_0065BA40(type, GetScriptPos(point),
  name)`: the same creature as `LOAD_CREATURE`'s, its body from the file, the four flags at +0x1108..+0x1114,
  stage 13, and the slot +0xA4C.
- **`Creature::Create`** 0x474A20 with a player and out of the land's bounds: NULL. With the owner's citadel (+0xA48)
  the home +0x1200 is its heart's (+0x30) special point 0 (vtable +0x1CC, edx = 0) in the fixed point, altitude 0; a
  citadel without a heart, or without the point: NULL (after construction). Without a citadel: the creation point.
  What a NULL does depends on the caller: `Creature::LoadFullyQualified` (`LOAD_MY_CREATURE`, through
  `CreateCreature` 0x4E8257) tests it (0x4E8261..0x4E8267) and makes no creature; `fn_0065BA40` (`LOAD_CREATURE`,
  `CREATE_CREATURE_FROM_FILE`) does not: it gives it to `GPlayer::SetCreature` (0x65BB5F) and copies the file name
  into it (+0x1228, 0x65BB7B..0x65BB8C), a write through the null pointer. The heart's meshes (`B_FIRST_TEMPLE`,
  `b_temple00`) have 16 extra metrics ([the temple's leash posts](temple-leash-posts.md)), so point 0 is always there with the game's data.
  `ProcessState` then rewrites the home to point 15 every step ([The home follows the temple](#the-home-follows-the-temple)).
  Every path that makes a creature goes through this `Create` (`LOAD_MY_CREATURE` by way of `CreateCreature`
  0x474B50, `fn_0065BA40` at 0x65BB51, the script `CREATE` at 0x6F14B6, the creature made beside another at 0x4F665A,
  the computer players at 0x555B1C and 0x46B446), and none of them writes the home after it: the only other writers
  of +0x1200 are `ProcessState` (0x472E8E), `SET_CREATURE_HOME` (0x6F4ACA), the two constructors (0x473CEE, 0x47480A, to
  zero) and the save's load. So a creature is never without a home: with its player's citadel it is the heart's point
  0 until its first step, else where it was made. The field before it, +0x11FC, is not that home's flag: it is
  written by `Initialise` (0x4745A8) and sub_5062C0 (0x5062D6), and read by `HasNoHome` and `IsHomeUnderConstruction`.
- **A new creature's facing** ✅: every creature `Creature::Create` makes faces angle 0, whatever made it, and
  nothing on the way gives it another.
  - `Creature::Initialise` passes the Living's game angle +0x5C (0) to `CreaturePhysical`'s constructor as a u16
    (0x474373), which keeps it at +0x24 (0x4EF451); that is not the drawn body's angle.
  - The drawn body is the `LH3DCreature` that constructor makes (0x4EF353; `LH3DCreature`'s constructor 0x47F770,
    then `LH3DCreature::Init` 0x47FC20, then `Morphable::MorphInit` 0x617310): its angle +0x84 is set to 0 at
    0x61739C, and the heading it turns towards, +0x4840, to 0 at 0x47FF80. `GetPositionMatrix` builds the body's
    matrix from +0x84 with rows (cos, 0, sin), (0, 1, 0), (−sin, 0, cos)
    ([The lean onto the slope](pose-and-animation.md#the-lean-onto-the-slope)): that is our `affine::AngleY` of the
    Transform's angle, so the original's 0 is our 0.
  - A scan of every write to `[reg + 0x84]` in the image finds, for a creature's body, only `MorphInit` and the motion
    steps of a turn (`StateSwitch` 0x485CDE, `StateAction`, `DoTheTurningBusiness`, `DoMovingAction`,
    `UpdateMotion`, `ProcessMoveStraight` and the fight actions), each turning it towards +0x4840 or by its
    animation. None is in `Creature::Create`, `fn_0065BA40` (`LOAD_CREATURE`, `CREATE_CREATURE_FROM_FILE`, the
    computer players), `Creature::Load` 0x4E7FF0 and `LoadFullyQualified` 0x4E8040 (`LOAD_MY_CREATURE`), or the
    mind's load `fn_004E84A0`: a mind file holds no facing.
  - Not read: whether the script `CREATE` of a creature (`fn_006F11A0`, its common step after `Creature::Create`)
    and `CREATURE_CREATE_RELATIVE_TO_CREATURE` (`fn_004F6610`) turn the new creature afterwards; neither is ported
    here.
- **`SET_CREATURE_NAME`** (native 343, `GScript::SetCreatureName` 0x6F5BE0) pops the text id, then the object
  (`GetScriptGameThing`: no thing, nothing more). Not a creature: "Thing not creature!" and nothing. A creature:
  `wcscpy` of the help text database's entry into `Creature::name` (+0xE0, 64 UTF-16 characters, not bounded by the
  copy); the entry is the id's when 0 < id < the database's count (unsigned compare), else entry 0. In the Spanish
  data text 5001 is `HELP_TEXT_LETHYS_CREATURE_NAME_01` "Laetes" and 5002 `HELP_TEXT_KHAZAR_CREATURE_NAME_01`
  "Khalen"; the name replaces the mind file's ("Matey"), which `LOAD_CREATURE` read just before. The native is not
  Land 2's only: in `challenge.chl` it is also called by `SetupNemesisCreature` (5000), `CreateGuideCreature` (5003,
  the Guide; run by `MeetTheGuide`, `MoveTheGuideAround`, `TheStorm`, `GuideImpressTownLesson`,
  `GuideImpressTownNextLesson` and `CreatureDevGuideTeachesFight`), `CreatureGuardian` (5005; run by `LandControl1`),
  `Land4Ogre` (5005), `BlindWomanMain` (5006, the old woman's gremlin) and `TheBigFightMain` (5007).
- **The name after a load** (read 2026-12-10, from a user report): `CreatureMental::SaveMind` writes `Creature::name` (bw1-decomp CreatureMentalSaveAndLoad.cpp:579-583), and `LoadMind` copies the file's name back only when no computer player owns the creature (:801-808). A new creature's name is the help text 5008 + (the creature count & 3): Rootle, Chugworth, Samson, Brinsley (Creature.cpp:776). So after a load a computer player's creature (Sleg, Khalen, Laetes) goes by that name again, in the original as in openblack. openblack saves the name the creature goes by (`creature_naming::NameOf`, test `CreatureMindSystemTest.ASavedMindKeepsTheNameTheCreatureGoesBy`); before 2026-12-10 it saved the mind's own, empty for such a creature.
- **`CREATURE_AUTOSCALE`** (native 452, `GScript::CreatureAutoscale` 0x6F6080) pops the size factor, the object
  (`GetScriptGameThing`) and the enable flag. No thing, or a thing that is not a creature (vtable +0x34, `IsCreature`):
  "Thing should be valid!". Any thing that is there, a creature or not (the second `IsCreature` call's result is not
  tested), then gets +0x115C = the enable flag (the raw dword) and +0x1160 = the factor. The fields are read only by
  `fn_0047DC50`, called from `Creature::ProcessState` at 0x472FB7, after the creature's spells (`ProcessSpells`,
  0x472EBB) and `ShrinkDownIfNearCitadel` (0x472F72) and only when the creature is not in a locked select (`Flags
  +0x24 & 0x10`, tested at 0x472F77: with it the turn goes another way and skips the step). It does nothing in a
  multiplayer game (`GGame::IsMultiplayerGame`), with +0x115C zero, or when the local player (`GGame+0x205A59`) has no
  creature (its player's +0xA4C). Else, in float: `v = (base · factor − own) · 0.5 + own`, where `own` is the
  creature's real scale (`[+0x160]+0x6C`) and `base` = `fn_004F5E60` on the local creature's `CreatureReceiveSpell`
  (+0x370): while a size spell is on it (`IsCreatureSubTypeSpellActive(0)`), its size before big (slot 2, +0x40) if
  big is on, else before small (slot 1, +0x28) if small is on; else its real scale. The result goes through
  `fn_004F5EA0` on the creature's own `CreatureReceiveSpell`: `v` if `v` compares below 2.0 or unordered (`fcom`
  against 0x8AB478, C0 tested: a NaN is kept), else 2.0; written to before big while big is on, else before small
  while small is on, else to the real scale. The growth comes after the step (0x473337). Land 2's scripts set it to
  1.2 (Khazar's creature) and 1.5 (Lethys's). Its other callers in `challenge.chl`: on Land 1
  `CreatureDevGuideTeachesFight` (the Guide on at 1.2, ip 25767, and off with 0, ip 26730) and
  `CreatureGuardianScale` (the Guardian at 1.2, ip 41638); then `SetupNemesisCreature` (its `CreatureSize` local, ip
  13168), `Land4Ogre` (1.1, ip 121180) and `TheBigFightMain` (1.0, ip 136614).
- **`CREATURE_SET_KNOWS_ACTION`** (native 71, `GScript::CreatureSetKnowsAction` 0x6F3960) pops whether it knows, the
  action, the kind (`CREATURE_ACTION_LEARNING_TYPE`: 0 a skill, 1 a miracle by its magic type), then the object
  (`GetScriptGameThing`). No thing: "No creature for script" and nothing. A thing that is not a creature (the dynamic
  cast to `Creature` fails): "No script for creature", and the call then goes on with a null creature (0x6F39F4),
  which the original does not guard. `Creature::ScriptSetKnowsAction` 0x4F7090 calls
  `CreatureActionsKnownAbout::SetKnowsAction` 0x4E27F0 on the mind's +0x1A9FC: knowing, `AddActionLearnt(creature,
  kind, action, notify 1)` 0x4E28C0, which appends the action to the kind's list (+8 + kind · 8, count at +0xC + kind ·
  8) unless it is in it, and, with a creature, shows the learning message (`fn_004C9FE0` code 6 for a skill, 7 for a
  miracle, the action as its index); not knowing, the action's node is unlinked from the list and freed (absent:
  nothing). The list takes any action number: no check against the tables. Then, knowing and kind 1 only, the mind's
  miracle sightings (+0x17D38 + action · 4) = `__ftol(NumTimesMagicActionMustBeSeenBeforeItIsLearnt(action))`
  (0x4F8CA0: `fild` of the row's times to see, `fmul` by the species' multiplier at `CreatureInfo + 0x37C`, 0 for an
  action of 42 or more; on the 24-bit x87 it is the float product, cut towards zero). The miracle's last-seen turn and
  a skill's watching are not touched; a miracle taken away keeps its sightings. Land 2's Setup scripts teach skills
  0-6 (the table has rows 0-5) and miracles 1-6 and 10-41.
- **`CREATURE_LEARN_EVERYTHING`** (native 70, `GScript::CreatureLearnEverything` 0x6F38F0, read in the v1.42 exe
  2026-10-28) pops the object (`GetScriptGameThing`). No thing: "No creature for script" and nothing. Not a creature
  (the dynamic cast fails): "No script for creature", and the call goes on with a null creature into
  `Creature::ScriptLearnEverything` 0x4F7080 (a jump to 0x4798C0), which reads the null creature's mind and would fault;
  openblack changes nothing then. For a creature: `AddActionLearnt(creature, 0, i, notify 0)` for the skills 0..5
  (0x4798F0), then `AddActionLearnt(creature, 1, i, notify 0)` for the miracle rows 0..41: every skill known, every
  miracle known about, with no learning message (show_help is pushed as 0 at 0x4798FC and 0x4798D1, so
  `AddActionLearnt` 0x4E28C0 never reaches `SendCandidateHelpScript`, and the native itself raises none) and, unlike
  CREATURE_SET_KNOWS_ACTION, no sightings set. The only
  caller is Land 5's `TheBigFightMain` on the new creature (refs/chl/thebigfight.txt:178). openblack:
  `CreatureMindSystem::LearnEverything` (the 48 edits as SetKnowsAction's, kept for a mind not yet set up, each miracle
  without its sightings: `ScriptKnows::countsSightings`, and none told to the player: `ScriptKnows::tell` false,
  where SetKnowsAction's edits are told); test
  `CreatureMindSystemTest.AScriptTeachingEverythingMakesEverySkillKnownAndEveryMiracleKnownAboutWithoutSightings`,
  `CreatureMindSystemTest.AScriptTeachingEverythingTellsNoLesson`.
- **`CREATURE_FORCE_FRIENDS`** (native 309, `GScript::CreatureForceFriends` 0x6F5770) pops one object (`a`, the last
  argument: `MyCreature` in `SetupKhazarCreature`), the other (`b`, `It`) and the enable flag, each object through
  `GetScriptGameThing`. Either missing: "Thing not found!" and nothing. Then "Thing not creature!" for `a` if it is not
  a creature (vtable +0x34, `IsCreature`), and again for `b`; either not a creature: nothing. Two creatures with the
  flag 0: nothing (no friend is taken away). Else `a`'s friend list (+0x3D0, a singly linked list of 8-byte nodes
  {next, creature}, its count at +0x3D4) is searched for `b`; absent, a new node is put at the list's **front** and the
  count goes up; then the same for `a` in `b`'s list. So each is in the other's list once, the newest friend first,
  and a creature made its own friend is in its list once. Readers (from the x86's references to +0x3D0, not followed
  further): `Creature::CanBeAttackedByCreature` 0x4E4280 answers 0 when either is in the other's list (after the same
  test on the list at +0x12A0); `CreatureMental::GetActivityObjectUsefulness` (0x4E9A26) gives a usefulness of 0 for
  an object in the list (the branch around it not read); `CreatureMental::RemoveBeliefsAboutDeletedObjects`
  (0x4D8898) unlinks a deleted friend (its `+0xA` bit 0) from its own creature's list. Its callers in `challenge.chl`:
  `SetupKhazarCreature` (ip 12772, after the alignment) and `OgreFamilyControl` (ip 122166 and 122170).

##### Creature properties from a script

`GET_PROPERTY` / `SET_PROPERTY` on a creature (natives 21 and 22). `GScript::GetProperty` 0x70DAE0 pops the object
(`GetScriptGameThing`), then the property; no thing: "Thing no longer valid" and a float 0; a script container
(vtable +0x3F8) with any property but PLAYER (21): a float 0 (PLAYER itself: [Properties and flags](../scripts/script-commands.md#properties-and-flags)); else `dynamic_cast<Creature>` and the jump table
0x70E78C on `property − 1`. `SET_PROPERTY` 0x70F380 pops the value, the object and the property; no thing: "Object no
longer valid"; a script container: the setter run on each of its members through the type's loop function; else
`fn_0070E820` (`CastCreature`, vtable +0xA4; jump table 0x70F2BC). The creature's body is `CreaturePhysical` at
+0x160, and every value is pushed as a float (VM type 2). The cases:

| Property | `GET` | `SET` |
|---|---|---|
| STRENGTH (17) | 0x70E081: physical +0x0C | 0x70EBA6: `CreaturePhysical::SetStrength` 0x4F0100 |
| ALIGNMENT (18) | 0x70E4F0: [+0x168]+0x08 | 0x70EF0C: [+0x168]+0x08, then `Update3DCreatureFromAttributes` 0x477210 and `UpdateMorphing` 0x618C40 on physical +0x58 |
| WARMTH (26) | 0x70E210: physical +0x10 | 0x70ED56: +0x10, kept to −1..1 |
| FATNESS (27) | 0x70E26C: +0x14 | 0x70EDBE: +0x14 |
| ENERGY (28) | 0x70E2C8: +0x1C | 0x70EDF5: +0x1C, kept to 0..1 |
| ITCHINESS (29) | 0x70E324: +0x20 | 0x70EE59: +0x20 |
| AMOUNT_OF_POO (30) | 0x70E380: +0x2C | 0x70EE7C: +0x2C |
| EXHAUSTION (31) | 0x70E3DC: +0x30 | 0x70EE9F: +0x30 |
| DEHYDRATION (32) | 0x70E438: +0x34 | 0x70EEC2: +0x34 |
| FIGHT_HEALTH (33) | 0x70E494: `GetCreature3D` 0x477850 +0x4AA8 | 0x70EEE5: `GetCreature3D` +0x4AA8 |
| SCALE (8) | 0x70DD4C: `GetScale` (vtable +0x120) = `Creature::GetScale` 0x47B190 → `CreaturePhysical::GetUserSize` 0x4EF4F0: the 3D body's +0x90 | 0x70EA76: `SetScale` (vtable +0x124) = `Creature::SetScale` 0x47B160: `LH3DCreature::SetSize` (vtable +8, 0x480530) with the value (0x47B173), then physical +0x6C = the value (0x47B180) |
| HEIGHT (19) | 0x70E567: a `PuzzleTotem` (`__RTDynamicCast`) gives its +0xE8, an int, as a float; a totem statue (vtable +0x1E4) its `GetWorshipSpeed` 0x738260; anything else `GetHeight` (vtable +0x42C) = `Creature::GetHeight` 0x477F50: the 3D body's +0x90 × 15 (0x8C2C40) | 0x70EA93: a `PuzzleTotem` fn_006DA6D0; a totem statue its town's `SetWorshipPercentage` 0x73C060 (the statue's own 0x738270 without a town), then +0x88 = `GetWorshipSpeed`; anything else `SetHeight` (vtable +0x144) = `Creature::SetHeight` 0x47DE80: s = value × [0x8C9D38] (0x3D888889, the float one fifteenth, multiplied) to physical +0x6C and to the 3D body's +0x90, within no limit |
| MAX_HEIGHT (20) | 0x70E604: `GetMaxHeight` (vtable +0x14C) on any thing: `GameThingWithPos::GetMaxHeight` 0x4019D0, a float 0, for every class but `PuzzleTotem` (0x5618A0, its +0xE4 as an int) | 0x70EB48: `SetMaxHeight` (vtable +0x148): the base 0x4019C0 does nothing; `PuzzleTotem` 0x6DA710 |

- **The clamps** are the only ones: the value is stored, then `fcomp` with the lower limit (C0, so a NaN too) puts
  the lower limit (−1, 0x8AB678; 0 with `ebx`), else a value above 1 (C0 and C3 clear, 0x8AA390) puts 1. Strength,
  alignment, fatness, the other needs and the fight health are stored as given.
- **Not a creature**, properties 26-33: "Object not a creature" (0xC20964; `SET` at 0x70F287), and `GET` pushes a
  float 0. STRENGTH on anything else: `GET` gives a one-off spell seed's +0x6C (vtable +0xAC), a spell seed's +0x88
  (vtable +0x4C4), a particle container's +0x34 (vtable +0x4AC) or a spell's +0xE4 (vtable +0x400), else
  "Script-Did you want the strength of this" and its life (vtable +0x11C); `SET` the same fields (the particle
  container through fn_0063E3E0), else "Cannot set strength of this". ALIGNMENT on anything else: `GET` gives its
  player's `GetAlignmentValue` 0x64D6A0 (vtable +0x1C), a float 0 without one; `SET` gives a reward (vtable +0x3F4)
  +0x78, else "UNEXPECTED Alignment change".
- **`SetStrength`** 0x4F0100: +0x0C = the value; then the body's weak-strong morph (physical +0x58, +0xAC) =
  `fn_004F02B0(value, [[+0x54]+0x28]+0x1F4)` = (`CreatureInfo` row's +0x12C (0xC6058C + row · 0x394) · 0.2 + value ·
  0.8) · 2 − 1, −1 at or below −1 (or NaN), 1 at or above 1.
- **The fight health** (+0x4AA8 of the `LH3DCreature`) is kept outside fights. `LH3DCreature::Init` sets it to 1
  (0x480227, `ebp` = 0x3F800000 at 0x47FDBC); a fight's start sets it to (life + 1) · 0.5 (0x49BD8E, 0x49BE45);
  `ReduceLife` 0x47DD00 and `IncreaseLife` 0x47DE20 change it only while the creature has an opponent (+0x528C);
  the function at 0x480380 takes its argument off it (its callers not read); fn_004845F0 takes a quarter of what is
  lost off the life at the fight's end and leaves it as it is. A mind file of version 30 or later carries it
  (`fn_004E84A0` at 0x4E8BE3); `Creature::Save` / `Load` keep it.
- **SCALE and HEIGHT.** Both `GET`s read the 3D body's size +0x90, which `LH3DCreature::SetSize` writes kept to
  0.05..4 (in the pen the pen size, 0.22), not the user size physical +0x6C. `SetSize` also writes the matrix factor
  +0x94 = size × 15 / [+0x8C] (0x4805A1..0x4805B1) and, from the size as given, +0x4838..+0x4858, +0x498C / +0x4990
  and +0x5228, then walks the player's interface statuses for the creature's leash (0x4805B7..0x4806A9; not traced
  further). `SetHeight` writes only +0x6C and +0x90: the matrix factor and the rest wait for the next `SetSize`,
  which `ShrinkDownIfNearCitadel` makes every turn (0x4EFE69). The `SET` of SCALE is the only one through
  `SetSize`.
- In `challenge.chl` (the `PUSHI property; object; CALL 21/22` pairs): on Land 1, `CreatureDevSeeHome`
  (EXHAUSTION), `CreatureDevLearnToEat` (ENERGY), `GuideStayTired` and `GuideImpressTownNextLesson` (EXHAUSTION),
  `CreateGuideCreature` (STRENGTH), `CreatureDevGuideTeachesFight` (EXHAUSTION, FIGHT_HEALTH); on Land 2 the Setup
  scripts above (all ten), and later `CreatureCurse` / `CreatureCurse2`, `MakeCreatureAlignment`,
  `ReturnCreatureBackToNormal`, `HealCombatants`, `FreezeRayStatue` and others.

#### A computer player's start on the land

Every player that `GPlayer::Init` (0x6491F4) sets up gets a computer mind (`GPlayer` +0x944). Its switch is +0x1B8:
the land script's `TOGGLE_COMPUTER_PLAYER` (`GPlayer::ToggleComputerPlayer` 0x64C400) writes the value there and, when it
is not 0, makes the player's type 2, a computer player's; the CHL native 311 `ENABLE_DISABLE_COMPUTER_PLAYER`
(`GScript::SetComputerPlayerOnOff` 0x6EECC0, table slot 0xC18A88) POPs the player, then the value, and only writes
+0x1B8. The second native of that name, 345 (`GScript::SetComputerPaused` 0x6EEBA0, slot 0xC19DA8), POPs the player and
the value and calls `GComputerPlayer::Pause` (0x658610): +0x1BC and +0x1C0 = the value, and the speed set again
(`SetSpeed` with +0x58). Each native with no such player (or no mind) prints its script error and changes nothing.

`GComputerPlayer::NewProcess` (0x657420), from each player's own turn (`GPlayer::Process` 0x6496E7: after the towns,
the teleports and the alignment, before the influence power; never for the neutral player), calls
`GComputerPlayer::InGameInit` (0x657060) once while its started flag (+0x64) is 0, and only while the mind is on
(+0x1B8 not 0), not paused (+0x1BC is 0) and not held by the wide screen: `fn_00658B70` holds it while the
help system's wide screen is up (`g_game` +0x25005C, +0x45E8, whoever set it), unless +0x54 or +0x1F8 is set (+0x1F8 is
set by the natives that move the computer player's hand, `SET_COMPUTER_PLAYER_POSITION` and
`MOVE_COMPUTER_PLAYER_POSITION`, and by `ForceComputerPlayerToMoveToPointAndPause`; +0x54 is 0 from the constructor,
its other writers not read). Held, the rest of its process (the start among it) waits. `InGameInit` sets that flag first,
then:
- **The creature, in a skirmish only:** with a temple (`GPlayer` +0xA48) whose heart at +0x30 exists, no creature
  (+0xA4C), the skirmish flag of the game (+0x205A0C) and no network game
  (`IsMultiplayerGame`), it draws `GameRand(17)` (0x6571AE) and makes a creature of that species row from
  `ComputerControlledCreature` (`fn_0065BA40`) at the heart's special point 15 (read 2026-11-14, 0x657107..0x657194: a
  first point, the heart's place +0x14 with 50 m added to x, is overwritten at once, as the heart is there: its 3D object's vtable +0x1CC with edx = 15, `Game3DObject::GetSpecialPos`, x and z × 6553.6 truncated, altitude 0; the same point as [The home follows the temple](#the-home-follows-the-temple)). Its temple's place is kept as the computer player's place (+0x34 +0x50), or (2150, 0, 2620) without a
  temple.
- **The size:** for a player other than the local one that has a creature, when its creature-like player (+0x1D0, a
  signed byte) is not negative and the local player has a creature, the size is the local creature's drawn size (its
  3D object's +0x90) times `GameFloatRand(0.3) + 0.9` (0x657242), given through the 3D object's size call and kept as
  the creature's own (+0x160 +0x6C).
- **The miracles:** when the player's type (+0x8E0) is 2, a computer player's, `BalanceKnowlegeForComputerPlayer`
  (0x47DEB0): with a temple, every magic type 1 to 41 that the player can cast, and heal, food, wood and water (10, 14,
  21, 22) always, is learnt (`AddActionLearnt` kind 1) and counted as seen as often as the species must see it
  (`NumTimesMagicActionMustBeSeenBeforeItIsLearnt`, truncated).

### Swapping minds

`SWAP_CREATURE` (`GScript::SwapCreature`, its call at 0x6F4964) and a multiplayer packet (0x63D66B) call
`Creature::SwapMinds(from, to)` 0x47BEE0..0x47C5F0. Only the minds cross over; **each body keeps its own name, its own
size and its own alignment** (runblack.exe v1.42, read 2026-10-18):

- 0x47BEF8..0x47BF44: for each creature that has a player (vtable +0x1C) and whose interface leash is on, the leash is
  taken off (`GLeashStatus::SetOn(creature, 0)`).
- 0x47BF49..0x47BF6C: both names (`Creature` +0xE0, `char16_t[0x40]`) are copied out (`wcscpy`) before anything moves.
- 0x47BF71..0x47BFAA: each body's own size (physical +0x6C, the user size) and alignment (`GAlignment` +0x168, +8) are
  kept, as they are now.
- 0x47BFAE..0x47BFE0: each body's size and alignment before any spell (0x4F5E60: the value before big, else small, else
  +0x6C; 0x4F5FA0: before nice, else nasty, else the alignment) are kept too.
- 0x47BFE4..0x47C1AB: each mind is saved to its own temporary file (`CreatureMental::SaveMind`) and loaded into the other
  body (`LoadMindIntoPreexistingCreature` on +0x164).
- 0x47C1B0..0x47C210: each body gets back the name it had (`wcscpy` into +0xE0 from the same two buffers, stack +0xF04
  and +0xD04 at both ends), then its own size (+0x6C) and its own alignment (`CrudeSet`).
- 0x47C215..0x47C24F: each mind is given the other body's size and alignment before spells (mind +0x1C94 the size,
  +0x1C98 the alignment), which it grows into; then both bodies are redrawn (`Update3DCreatureFromAttributes`,
  `UpdateMorphing`).
- 0x47C27F..0x47C2F7: each gets a forced plan (`CreaturePlan(24 ObeyPlayer, 187, none, a belief about the other, none,
  1.0)`, so its priorities are 1.0, `ForceActivityAndForceAction(plan, 1, 1)`), and mind +0x1C14 is set to 1 (not
  identified).
- 0x47C2FD..0x47C333: the first creature's player is given the second (`GPlayer::SetCreature`), the second's the first,
  and the two player fields (+0x1070) swap.
- 0x47C33D..0x47C3BA: the mind now in the second body has each miracle's sightings (1 to 41) scaled by the times the
  second body's species must see it over the times the first's must (`NumTimesMagicActionMustBeSeenBeforeItIsLearnt`,
  1 when the first's is 0 or less), truncated (`__ftol`). The mind now in the first body is not rescaled.
- 0x47C3BC..0x47C3CA: +0x1060 (reactions on, [mimicry](mimicry.md)) is set to 1 on the second, 0 on the first.

What the load carries, field by field (runblack.exe v1.42, read 2026-11-03: `LoadMindIntoPreexistingCreature`
0x4E8440, `CreatureMental::LoadMind` 0x4E84A0, `CreaturePhysical::LoadBody` 0x4E8FF0; what `SaveMind` writes is the
same list, read in bw1-decomp's `CreatureMentalSaveAndLoad.cpp`). Each body takes the other's value of every one, but
for the three put back above:

- the species row is read and dropped (0x4E845B), then `CheckValidation` 0x4E8330 (0x4E8467) (the profile's name, for the
  local player's creature only); after the mind, the stage message `SendCandidateHelpScript(12 + stage)` (0x4E848C),
  which the help hears only for the player's own creature, before the owners swap (see below);
- the name (0x4E84BA..0x4E84D0), copied in unless a computer player owns the body (+0x8E0 == 2), then put back;
- the seven counts (0x4E855C..0x4E85DB): people, animals and creatures killed, battles fought and won, poos, and
  the mushrooms eaten;
- the desires, their sources (two draws each) and levels, the decision trees, the action opinions, the desire
  feedback, the actions and miracles seen and when, the turns looked at, the attitude to the player, the desires it
  thinks the player and the towns have, and the actions known (0x4E85E7..0x4E8934);
- `AvoidOwnPlayersThingsWhenAngry` read, then set to 1 whatever the file says (read at 0x4E894B); `SaveMind` writes
  the live value, so 0 once mimicry cleared it ([mimicry.md](mimicry.md#the-stages-of-copying)); openblack's
  `SaveMind` writes `angerSparesOwnPlayer` (2026-11-16);
- the alignment through `SetAlignmentMentalLoaded` 0x4F5FE0 (0x4E8980): while nice (8), else nasty (9), is on, it
  becomes that spell's value to put back; else `CrudeSet`. The swap then sets each body's own alignment back;
- the development timer +0x126C and stage +0x1268 (0x4E89D4, 0x4E89E8);
- the body (`LoadBody`, 0x4E89FA): the turns lived, the age, the fatness and the fatness shown (+0x18), the energy, the
  itchiness, the poo, exhaustion and dehydration, three more numbers and the speeds, the environment mapping, then
  the size through `SetPhysicalHeightMentalLoaded` 0x4F5EA0 (0x4E90F8: while a size spell is on, big before small,
  its value to put back; else +0x6C, which the swap puts back) and the strength through
  `SetPhysicalStrengthMentalLoaded` 0x4F5F40 (0x4E910B: while a strength spell is on, strong before weak, its value
  to put back; else `SetStrength`). The 3D body is then sized to +0x6C as it is at that point (0x4E9119), and the
  cuts and bruises are read (`LH3DCreature::LoadDamage` 0x4810D0, at 0x4E9120: the cuts are the marks that go at age
  63, the bruises those that go at their kind's `BruiseHealTimes`, as `TimeWarpHeal` 0x481930 ages them; the count
  towards the next step of healing, 3D +0x5188, is not in the file and stays with the body);
- the shown fatness is brought a step towards the fatness by each `Update3DCreatureFromAttributes`: in `LoadBody`
  (0x4E9128), in `LoadMind` (0x4E8A05) and once more in the swap (0x47C257, 0x47C26C), three steps in all;
- the music mood database (0x4E8A49), read into the game's for the local player's creature only; `SaveMind` writes the
  game's one database for both, so the swap reads back what it wrote;
- the growing-up script flag +0x10C0 (0x4E8A6A), the leashes known +0x1108..+0x1117 (0x4E8A88), the eight tattoo
  slots +0x1170 and the tattoo picture (0x4E8AB5..0x4E8B19), redrawn for a creature with a player (`RebuildLocalTattoo`,
  0x4E8B6E), the held-object counts (0x4E8BA5..0x4E8BC4), the fight health 3D +0x4AA8 (0x4E8BEB), a lesson feedback
  value (0x4E8C02) and the confinement (`ConfinedToObject` and +0x129C, 0x4E8C1E, 0x4E8C32).

Nothing else of the bodies moves: their temple rooms, places and leash slots are their own, and the owners only as
the players' creature fields and +0x1070 above. Nor do the kinds of thing each has looked over (`ObjectsInspected`,
mind +0x1D420, written only by the observe step and the constructor; `SaveMind` 0x4E79D0 and `LoadMind` 0x4E84A0 never
touch it): each body keeps its own. openblack keeps `Learnt::lookedOverKinds` through `TakeUpFile` (2026-11-21; test
`CreatureMindSystemTest.EachBodyKeepsTheKindsOfThingItHasLookedOverThroughASwap`); the rest of what openblack's
`Learnt` holds outside the file is made afresh by the swap, not compared with what the original's body keeps.

In the story's swaps the stage message is always the first stage's, which tells nothing: the player's body takes up
the offered creature's mind, made by the script at the first stage, and the other body is not yet the player's.
openblack (2026-12-01, from the user's play): each body raises its stage message as its mind is taken up
(`CreatureMindSystem::SwapMinds`, inside its take-up, before the owners and the player's creature are exchanged), so
the help hears only the body that is the player's at that moment. Before, the messages were raised after the exchange:
a creature swapped at the breeder carried the player's grown mind into what was by then the player's creature, and its
stage message (the fight lesson's, stage 10) started that lesson again over the storm lesson that followed it (the
user's Land 1 game, player_runs/u_20261201_land1, a second CreatureDevGuideTeachesFight started at turn 46187). Test
`CreatureMindSystemTest.EachBodyTellsItsStageBeforeTheOwnersSwap`.

Before the swap's own sub-action, the forced plan's builder (`ConstructSubActionsForSwapMindWithOtherCreature`
0x4B08E0, row 187, read 2026-11-19) adds the sub-action 0x8B `WaitForSpellsToWearOff` (its stages 0 and 2 empty, its
stage 1 the perform 0x508C10, written at 0x4FEB58), then the main sub-action 0x66 (its stages `Initiate` 0x5076D0,
`Perform` 0x507760 and `Finish` 0x507A90, the last only done; written at 0x4FD26E..0x4FD284). Each turn the perform
brings the spells on the creature to their end (`TryFinishAllSpells`) and, when none is left and the plan's object is
a creature (`CastCreature`), those on that creature; it is done when neither has any, and never with no object or one
that is not a creature. A stage done ends the turn and the empty stage 2 is skipped on the next, so the swap's start
runs on the turn after the wait is done. The swap's sub-action puts down what the creature holds first (its
held-object rule `PUT_DOWN`), the wait ignores it. openblack: the swap's agenda is `Step::Kind::WaitForSpellsToWearOff`
then `Step::Kind::SwapMind` (`CreatureMindSwap.cpp`); the wait, whatever the body does, issues the turn's
`creature_spells::WearOffTurn` on both and is done the turn neither creature has a spell left, the swap starting on
the next; the put-down before the swap is the steps' put-down rule (`creature_mind::NeedsEmptyHands` takes the swap step, not its wait, since 2026-11-21), test `CreatureActionAgendas.TheSwapLetsGoOfWhatItHoldsFirstButItsWaitDoesNot`. Tests `CreatureSwap.TheSwapWaitsForTheSpellsToEnd`,
`CreatureSwap.TheSwapStartsTheTurnAfterTheSpellsAreGone`, `CreatureSwap.TheWaitEndsTheOtherCreaturesSpellsOnceItsOwnAreGone`.

The forced plan's two sub-actions (0x5076D0 and 0x507760, both in a gap of the symbols): the start plays action 109
(`StartIndividualAction(0x6D)`; it returns 0, and starts nothing, when that fails), closes the creature's previous
beam (+0x1088), and starts spot visual 41 (`MagicBeamCreatureSwap`) for 70 turns at the creature with magnitude 1, in
its player's colour, or the local player's when it has none. Then every turn: the size gap (mind +0x1C94 minus +0x6C,
kept on the FPU but rounded to a float, as the game runs it at 24 bits) and the alignment gap (stored as a float) are
taken (0x50776C..0x50778A); when both are under 0.01 (the float 0.01 widened, 0.009999999776) the step is done; else
each moves by 0.04 (the float, 0x8D1694) of its gap, the product and the sum each rounded to a float
(0x5077BE..0x5077DF), the alignment through `CrudeSet` (kept to -1..1), the body is redrawn, and every third game turn
(g_game +0x205A40 % 3, 0x50783C..0x507852), with the beam up (+0x1088, which `ProcessSpells` clears once its container
is no longer available, 0x4F8C74..0x4F8C87) and the plan's object a creature, the beam fires a `UR_PlasmaInf`
(0x507A6A, added by `AddTarget` 0x507A7B): `GameRand` of this body's bone count (`LH3DCreature` +0x47B8, 0x50787C),
that bone's place (`GetBonePos`), `GameRand` of the other's bone count (0x5078B1) and its bone's place; the line from
the first to the second, (0, 1, 0) when its length squared is under 1e-4 (0x8BF518), normalised by
`InverseSquareRoot`, is both tangents; its life 1.5 and speed 1.0 ([0xBE6530], [0xBE6534]) and its alpha 40 +
`GameRand(35)` ([0xBE6538] = 40, [0xBE653C] = 75, 0x5079D1).

#### The bonus creatures' unlock

The breeder offers a species only if IS_CREATURE_AVAILABLE says so. `GScript::CreatureAvailable` 0x6F5170 (table entry
written at 0x705104) pops the species; the types 3, 6, 14, 16 and 15 (leopard, horse, mandrill, gorilla, rhino) go
through the byte table 0x6F51F4 and the jump table 0x6F51DC to the indices 0, 1, 2, 3 and 4 (15 to 4, 16 to 3), which
`fn_005551D0` 0x5551D0 hands to the unlock test `fn_00711D90`; it pushes that answer's low byte (0x6F51BD). Every other
species pushes 1 (0x6F51CA). In the frozen v1.42 exe the unlock test is `B8 01 00 00 00 C3` (return 1) and 42 `NOP`s,
0x711D90..0x711DBF, so **every bonus creature is unlocked** and the native is true for every species [V, read
2026-10-19 from the exe's bytes; the community patch's "every secret creature unlocked", see
[Reading the wiki](../project/reading-the-wiki.md)]. Unpatched (the plain published v1.42, and 1.20 where bw1-decomp
gives the test 0x30 bytes) it checks a stored code and its checksum in the game's settings, as the breeder's tracker
page has it (not re-read here: that exe is not on the machine); that rule is a note only. ✅ `creature_swap::k_GameUnlocks`
(all five) is what `IsCreatureAvailable` passes, pinned by `CreatureSwap.TheGameHasEveryBonusCreatureUnlocked`.

## openblack

Done for Land 1 and the land change; Land 2's natives are ported but no run reaches them. Porting decisions:
[Port decisions: the creature](../project/port-decisions-creature.md).

#### What openblack does with the player's creature

- **The creature's web page** (`creature_web_page` in `Creature/CreatureWebPage`, written by
  `ecs::creature_web_page_writer`): at the end of the creatures' turn (`creature_loop::ProcessTurn`, after the
  alignment's step, where the original checks it after `GAlignment::Update`), when the local player's creature's turns
  lived (`creature_physiology::Needs::turns`) reach a multiple of 600, `html/<its name>.html` is written into the
  player's folder (`PlayerProfileSystemInterface::WritePlayerFile`, the html folder made first) from
  `Scripts/creature_html.tmpl` read through the byte cache. A run of the checks has no player's folder and writes
  nothing. The values and the filling are the original's above (tests `CreatureWebPage.*`; with the game's data
  `CreatureWebPage.TheShippedTemplateGivesTheOriginalsPage` gives sisi.html byte for byte); the beliefs are
  `creature_object_beliefs::Store::Count` of each type. The name is converted as `WCHAR2CHAR` converts it: on
  Windows `WideCharToMultiByte(CP_ACP, 0, ..., NULL, NULL)` into 0x3FF bytes, a longer name empty (tests
  `CreatureWebPage.AnAsciiNameStaysAsItIs`, `CreatureWebPage.TheNameIsConvertedAsTheGameConvertsIt`, the best fit
  checked on a Western code page machine); off Windows, which has no such conversion, the Western code page (1252) with
  each other character "?" and no best fit. Not the original's: `picture_dialog_0..4` are not given (no creature shots and no Temple caption in our tree), so a template naming
  them ends that line there. Right before the page, the same turn saves the creature's mind and its physique as the
  land change saves them, to the profile's file and `Physique` with its name (`player_creature::SaveCreatureAsItLives`,
  from `creature_web_page_writer::ProcessTurn`), as the original's `SaveMind` and `Save3D` there (bw1-decomp
  `Creature.cpp` 464-480: the local player's creature of a game with no clan, whatever lesson it is in, the page
  written whatever the saves did); test `ClosingSaveTest.TheLivingCreatureIsSavedEverySixHundredTurnsStillInItsLesson`; seen 2026-11-13 in
  `refs/realinput/creature_saves_as_it_lives.log` 765-766 (the mind saved, then the page, at 600 turns lived). Debug > Players > "Write the creature's web page now" writes it at once.
- **The profile's file is a setting:** `--creature-file <name>` (`EngineConfig::profileCreatureFile`), default
  `C4ba71b36.erc`, the game folder's first profile's creature, so every run loads the same one; empty for a profile
  without a creature. `CURRENT_PROFILE_HAS_CREATURE` answers whether that file exists.
- **`LOAD_MY_CREATURE`** (`ECS/PlayerCreature`): nothing when the player leads a creature already (the leash
  system's `PlayersCreature`); else the file through the mind cache, its species, size, alignment and strength
  (`CreatureMindFileBody`), and `CreatureArchetype::Create` at the middle of the point's cell on the ground. Right
  after it is made, `player_creature::RestoreBody` gives it the file's fatness, and the shown fatness the original's
  reader brings up to date twice from the previous fatness (`creature_mind_body::LoadedShownFatness`), the body's
  needs and age (`creature_mind_body::WithSavedNeeds`), and `RestoreLeashes` the leashes the file says it knows
  (the fatness is the body block's fourth value, after the turns lived, the age and a float the reader throws away:
  `CreaturePhysical::LoadBody` reads it into physical +0x14 at 0x4E901D, and the shown fatness +0x18 after it). A file
  of version 30 or later keeps the fight health, which the mind load reads into the 3D body's +0x4AA8 (0x4E8BEB, behind
  `version >= 0x1E` at 0x4E8BCF) for every creature made from a file; openblack's `RestoreBody` sets it from the plan
  (`LoadPlan::fightHealth`, test `PlayerCreatureNativesTest.ACreatureMadeFromAMindFileTakesTheFilesFightHealth`), and an
  older file leaves it as it was. The file's
  tattoos go on its skin with the rest (`RestoreBody`, `LoadPlan::tattoos`), as the original's mind reader
  (`fn_004E84A0`) reads the eight tattoo words into creature +0x1170 from version 0x1C on (the loop at 0x4E8ABA), then
  the tattoo image block into +0x1190, and, for a creature with a player, rebuilds the local tattoo (`PlayerSymbol::RebuildLocalTattoo`, 0x4E8B73);
  an older file (the rival gods' version 25 files) keeps none, and the skin stays as `SetToZero` leaves it (every slot
  empty). The same step serves `LOAD_CREATURE`, `CREATE_CREATURE_FROM_FILE` and a mind swap (`TakeUpBody`); test
  `PlayerCreatureNativesTest.ACreatureMadeFromAMindFileWearsTheFilesTattoos`, readout Debug > Tattoo Editor. The creature faces
  angle 0 (`CreatureArchetype::k_MadeYAngle`), as every creature the original makes
  ([Land 2's creatures](#land-2s-creatures), "A new creature's facing"); the Creature spawner's line for the
  player's creature reads "Facing" in degrees. Once made, it fizzes in as step 4 above (`player_creature::FizzInLoaded`
  through `CreatureFizzSystemInterface`: `SetFizz(1, 0, false)`, whose going right out of sight sounds sample 39 where
  it stands with the fizz system's own sound tag, then `SetFizz(0, 3, false)`; test
  `PlayerCreature.TheLoadedCreatureFizzesOutAtOnceThenBackInOverThreeSeconds`; readout: the Magic window's "Creatures'
  spells", fizzed). A load that makes no creature fizzes nothing, as the original's test of `Creature::Load`'s result
  (0x552B76). Our creation's draws are our mind's (the 40
  initial desires), not the original's list above.
- **The slot** is `components::PlayerCreatureSlot` on the player's entity, or the player service's copy for a player
  without one (the neutral player always), written by `PlayerSystemInterface::SetPrimaryCreature` and read by
  `GetPrimaryCreature`. Every creature made with a player takes it (`PlayerSystem::AddCreature`, from
  `CreatureArchetype::Create`, as `Creature::Initialise` sets it), the newest winning, the neutral player's included;
  a creature of no player (`_COUNT`) takes none, as `GetPlayer` gives no player past 7. For a player who leads
  creatures (`creature_leash::CanLead`: not the neutral one) the leash follows the slot: the new creature becomes the
  one they lead (`Creature::leashable`, `LeashSystemInterface::ClaimOnArrival`), and the one before stops being it
  and loses its leash. `LeashSystemInterface::PlayersCreature` answers only for such a player, so the leash, the
  shortcuts and Creature Mode never take a neutral creature. The leash coming off the creature that loses the slot is
  openblack's (the original's interface leash status, `GLeashStatus` +0x14, is not read there). `CreateCreature`'s
  refusal is `player_creature::LandScriptMakesFor`, used by the land scripts' `CREATE_CREATURE`s
  (`player_creature::MakeForLandScript`: `PlayerOfNumber`, none past 7; the type a species row; a new creature's
  draws and start size, on the ground, facing 0 as every newly made creature body does; the first stage of growing
  up, every desire off, `StartAtFirstStage`). The feature script's point goes through the fixed point and its creature is the last created object; the map
  script's is the cell's middle (`CellMiddle`). openblack reads no map script's commands (`MapScriptCommands`' table
  has no reader), so only the feature one can run. The gathering's global is not kept (no gathering in openblack).
  There is no `LoadFullyQualified` and no packet.
- **The removal:** `creature_removal::Remove` empties the slot as the destructor does: the owner of a creature that
  goes has no creature after, whichever one the slot held, the neutral player included, and no other creature of
  theirs takes its place (`WorldInterface::LosePlayersCreature`). It is the removal's last step, after
  `RemoveFromWorld`. Like the destructor's plain write it calls no `ReflectCreatureInTowns`, so the totems keep their
  icon until the next creature is set. When the slot held another creature of a player who leads creatures, that
  creature stops being the one they lead and its leash comes off: that is openblack's.
- **The land change and a saved game's load** (`ecs::player_creature::SaveMyCreature`, through
  `SaveMyCreatureAsTheMapClears`, called by `Game::ChangeLand` before the land is loaded and by `Game::LoadSavedGame`
  before its map's clear: the original's quick load and save game room's load end the play loop and start the game
  again with the load ([the loading box](../engine/saved-games.md#the-loading-box)), so the game's close clears the map
  and saves the creature first (`GGame::Close`'s `ClearMap`), then `GameOSFile::LoadAllGame` clears it again; the load
  restarts the scripts, so the creature first leaves its lesson script, as a playground's start does; test
  `ClosingSaveTest.TheMapsClearOfALoadTakesTheCreatureOutOfItsLessonAndSavesIt`):
  - the creature is the one the local player leads (`LeashSystemInterface::PlayersCreature`), the file the profile's
    (`--creature-file`) in `Scripts/CreatureMind`; nothing without a creature or a mind set up yet. Our creatures have
    no start data, so +0x1058 is always 0. The files are `player_creature::SaveTargetsOf`: with no profile file there
    is no mind file to write and the physique goes to `Physique`, as in the original, and the physique is written also
    when the mind could not be;
  - the mind file is `player_creature::ToMindFile`: what `CreatureMindSystem::SaveMind` gives (the desires, learning,
    opinions, sightings, known skills and miracles, stage, size, strength and alignment, as saved before any spell),
    with the live body over it (`creature_mind_body::ToMindFile`): the fatness, the shown fatness as the previous
    fatness, the turns lived, age, energy, itchiness, poo, exhaustion and dehydration, the fight health, whether it is
    in its growing-up scripts, the leashes it knows and the eight tattoo slots; the tattoos' bytes, the needs not yet
    identified, the skin lists and every section the mind does not model are kept from the file it was loaded from;
  - it is written through the file system service and the mind cache's entry is dropped
    (`resources::SaveCreatureMind`), so `LOAD_MY_CREATURE` reads it back from the disk;
  - the physique (`components/creaturemind` `PhysiqueFile`, `creature_mind_body::ToPhysique`): the species row, the
    size it is drawn at (`player_creature::PenSizeOf`, the value `ShrinkInPens` draws it with, from the creature's
    turn position, which has not moved since that turn's pen shrink; its own size outside a pen), strength, fatness and
    the alignment as saved, and the skin's two lists kept from the file it replaces (we do not model them). The size
    is the one the 3D body would keep: `creature_morph::ClampScale` (the one size clamp for the 3D body, also used on
    the drawn size before it is written) clamps as `SetSize` does, in the same order;
  - openblack keeps a one-time `<file>.bak` of the profile's mind file and of its physique file (when one exists)
    before it first writes over them, which the original does not (`resources::KeepBackupOnce`); if the backup cannot
    be made, that file is not written over;
  - the registry's reset then takes the creature, as the original's map clear does.
- **The game's close** (`ecs::player_creature::SaveMyCreatureAsTheGameCloses`, first in `Game::ShutDownGame`, which
  ends every game: quitting, a restart or new game, leaving a skirmish) saves the creature as the land change does. It
  saves only in a game played as a kept profile, so a run of the checks, which keeps none, writes nothing. The file
  and folder are those of the profile the game started as (`PlayerProfileSystemInterface::GameCreatureHome`, taken by
  `StartPlaying` once the first land is loaded, the current profile's before that). Every reader and writer of the
  profile's creature (`ProfileCreatureFile`, `CurrentMindFolder`) uses them, so a profile picked or made during a game
  takes over at the next game. A profile deleted during its own game gets its folder made again for the save, where
  the original writes the file into the one shared folder. Tests `ClosingSaveTest.*`,
  `PlayerProfileSystem.AGameKeepsItsCreatureForTheProfileItStartedAs` and
  `ProfileCreatureTest.TheCreatureFileStaysTheOneOfTheProfileTheGameStartedAs`.
- **Skirmish:** a skirmish started from the skirmish box brings the profile's creature in at its first turn
  (`player_creature::BringIntoSkirmish`, from `Game::PlayTurnStep`, as the start's packet): made at the first player's
  temple, knowing the evil, rope and good leashes, at stage 13; the game's close saves it back (above). Loading a
  Playgrounds land from the debug menu's map list is not a skirmish, as in the original ([skirmish](../interface/skirmish.md)).
- **`LOAD_CREATURE`** (`ECS/PlayerCreature`, `ScriptLoadCreature`): the pure `PlanScriptLoad` takes the species from
  the script's type as a row of the creature tables (`SpeciesFromRow`: 0 is the Giant Ape; a type out of 0-16 is
  refused, where the original indexes its table unchecked), the body from the file as `LOAD_MY_CREATURE` reads it but
  with the file's own species row ignored (`creature_mind_body::FromMindFile(file, species)`), and x and z through the
  fixed point (`map_coords::Quantise`), on the ground. A player who leads a creature already gets the original's error
  line and the load goes on. Every one of the eight players gets the creature, whether the land has made an entity
  for them or not (`LoadsCreaturesFor`), as the original sets up all eight with their computer-player object, so its
  "Player has not a tocomputer player field" cannot be reached in play; openblack keeps the line for a player out of
  the eight. The file comes through the mind cache; one that is missing or that our reader refuses
  makes no creature. The creature is made by the same step as `LOAD_MY_CREATURE`'s (`CreatureArchetype::Create`, the
  same draws, facing angle 0), then `SettleScriptLoaded`: `SetLeashable` (+0xA4C: it becomes the one its player leads,
  displacing any other, as every creature made for a player already is), `SetKnown` of the rope (+0x1110), evil and
  good (+0x1114) leashes, and stage 13. It is not held by the script (the native adds no script thing). The script
  player goes through `ScriptPlayerToGamePlayer`. Read against `GScript::LoadCreature` 0x6FD2F0 and `fn_0065BA40`
  (2026-10-28): the pops, the point, the player, the message and the settling are the original's; the file's tattoos
  come with the body as for `LOAD_MY_CREATURE` (the rival gods' version 25 files keep none); the stage message
  `fn_004C9FE0(phase + 12)` of `LoadMindIntoPreexistingCreature` is the creature help's, heard only for the player's
  own creature; ours is told as the mind takes the file up, before the stage the load sets (`fileTellsStage`; test
  `CreatureMindSystemTest.AFileTheCreatureFileLoadGaveTellsTheStageItHolds`). Left: the stage set before the mind takes its file up (see [Pending](#pending)), and what +0x1108 and
  +0x110C, which the original also sets to 1, are.
- **`CREATE_CREATURE_FROM_FILE` and a computer god's creature** (`ECS/PlayerCreature`, `MakeFromMindFile`): the step
  `LOAD_CREATURE` ends with, after its message, is the one step every creature from a file takes, as the original's
  three callers share one: the species row, the file's body, the point through the fixed point on the ground, then
  `SettleScriptLoaded`. `CREATE_CREATURE_FROM_FILE` names its owner ignoring case among the game's eight players,
  whether the land has made them or not (the original walks all eight slots), any other name giving the neutral
  player, and gives the script's species as its row. `ComputerPlayerSystem::MakeCreature` (the skirmish creature) gives
  the species it drew as its row. Before, both made a bare creature turned half round at the species' start size,
  without the file's body, the leashes or the last stage.
- **The script's `CREATE` of a creature** (`CHLApi` `CreateScriptObject`, `player_creature::MakeForScript`): the
  sub-type is the species row (`creature_mind_body::SpeciesFromRow`; one out of the tables is refused, where the
  original indexes its table unchecked), made by `CreatureArchetype::Create` with the draws of a new creature, at its
  species' start size, on the ground at the quantised point, for no player (`PlayerNames::_COUNT`: no slot, no leash,
  the town beliefs read 0), with `CreatureReactionsOff` given. It faces 0, as every newly made creature body does; the
  script's angle and scale are not applied, as in the original. Its home is the point it is made at (`HomeWhereMade`:
  the quantised point kept as it is, not rounded again as `HomeOnGround` does, on the ground), given by the creation
  as every new creature's (`GiveMadeHome`, below), once. It is put at the first stage of growing up with every desire
  off (`StartAtFirstStage`, [The development phases](#the-development-phases); tested in
  `ScriptLoadCreatureTest.AScriptsCreateMakesANewCreatureOfNobodyOutOfReactions`). Testbed `script.create_creatures`; the spawner's mind "Reactions off" box.
- **`SET_CREATURE_NAME`** (`ECS/PlayerCreature`, `SetName`): the help text of the id (`helptext::Get`, entry 0 out of
  range) becomes the mind's name (`Learnt::name`). Our mind takes up its file at its first turn, not as the creature is
  made, so a name given before then waits in `CreatureMindState::scriptName` and is put over the file's once the mind
  has taken it up (the original's order: the file first, then the name). No thing: nothing; anything else:
  "Thing not creature!". Read against v1.42's native (0x6F5BE0): the same pops, the same entry for an id of 0 or out
  of range (`helptext::Get`), the same message, and the text copied whole, as `wcscpy` does.
- **`CREATURE_AUTOSCALE`** (`ECS/PlayerCreature`, `SetAutoscale` and `Autoscale`; the pure step
  `creature_size::AutoscaleStep`): the native puts `components::CreatureAutoscale {enabled, factor}` on a creature; no
  thing, or anything but a creature: "Thing should be valid!" and nothing (the original writes the two fields into
  whatever thing it is; a non-creature has no such fields here). Each creature turn, right after the creatures' spells
  step and the pen's shrink (`spell_creature::ProcessTurn`, `ShrinkInPens`; the original's order: the spells, the
  shrink, then the step, and the growth after it), `Autoscale` steps every creature that has it on: the local
  player's creature (`creature::LocalPlayer`, the leash system's `PlayersCreature`) gives its size before any size
  spell (`creature_spells::SizeBeforeSpells`), the step starts from the creature's own size now, and the result goes
  through `creature_spells::SetSizeBeforeSpells` (the size big, else small, puts back as it ends, else
  `Creature::size`). A creature in the hand's locked select (`HandSystemInterface::IsInLockedSelect`: the object's own
  flag, set when the start packet that took it is applied and cleared when its end packet is, as Flags +0x24 & 0x10
  tested at 0x472F77) is skipped. Before, the creature the hand was held to (`CreatureHandSystemInterface::GetCreature`)
  stood in for it, which differs in the turns between the press or the release and its packet; test
  `PlayerCreatureNativesTest.NoAutoscaleWhenOffInALockedSelectOrWithoutTheLocalCreature`. openblack has no multiplayer
  game, so that test is always passed. The walk is on the const registry, so without the native no storage is made.
- **`CREATURE_SET_KNOWS_ACTION`** (`CreatureMindSystemInterface::SetKnowsAction`; the pure
  `creature_watching::SetKnows` and `TaughtSightings`): a skill or a miracle becomes known (`Knowledge::skillsKnown` /
  `miraclesKnown`), going to the end of the order learnt (`skillsLearnt` / `miraclesLearnt`, the order the save writes),
  or no longer known, leaving it; a miracle taught also gets its sightings set to the float product of its times
  to see and the species' multiplier (`TimesNeeded`, the same one a sighting is measured against), cut towards zero.
  Our mind sets itself up and takes up its file at its first turn; a teaching before then (or while a file waits)
  sets the mind up and takes up the waiting file itself, so it is applied over the file's at once, as the
  original's mind exists from the creature's making. A skill or a miracle it comes to know that it did not
  know before is raised to the creature help as the lesson learnt (`creature_help::Kind::LessonNormalAction` /
  `LessonMagicAction`, the action as the parameter; `TakeUpScriptKnows` gives them), as `AddActionLearnt`'s
  `SendCandidateHelpScript(6 or 7, action)` (0x4E2994 / 0x4E2975, show_help 1 from `SetKnowsAction` 0x4E27F0); one it
  knew already says nothing, as the original's list returns before the message. The help itself decides whether it is
  heard (the player's own creature only, `CreatureHelpSystemTest.OnlyThePlayersCreatureIsToldOf`). Every teaching is told of
  in the native's own turn. The computer player's
  teaching goes through the same native step (the original's `BalanceKnowlegeForComputerPlayer` also asks for the
  message, 0x47DF07); the debug tools' `KnowMiracle` teaches without it. Test
  `CreatureMindSystemTest.WhatAScriptTeachesItAnewTheAdvisorTellsOfAsALesson`; readout Debug > Consciences, "Creature help", told
  lately (`CreatureHelpSystemInterface::GetTold`). No thing: "No creature for script"; anything but a creature: "No script
  for creature" and nothing changed.
- **`CREATURE_FORCE_FRIENDS`** (`ECS/PlayerCreature`, `ForceFriends`; the pure `AddFriend`): the native's messages as
  the original's; two creatures with the flag on each get the other once in `components::CreatureFriends::friends`
  (made when first needed), at the front, `b` into `a`'s list first; off, nothing. Its one reader is the anger test
  (`AreFriends` in `CreatureMindLearning.cpp`, see [Pending](#pending)).
- **`GET_PROPERTY` / `SET_PROPERTY` on a creature** (`ECS/PlayerCreature`, `GetCreatureProperty` /
  `SetCreatureProperty`; the pure `ClampProperty`): strength, alignment and fatness are `Creature::strength`,
  `alignment` and `fatness`; warmth, energy, itchiness, amount of poo, exhaustion and dehydration are the body's needs
  (`creature_physiology::Needs`), read and written through `CreaturePhysiologySystemInterface::NeedsOf` / `SetNeeds`:
  before the body's first turn `NeedsOf` gives what the species starts it with, and `SetNeeds` marks the body started
  so that its first turn keeps a script's values (the original sets them as the creature is made). The fight health is
  the fighter's (`CreatureFighting::fighter.health`) in a fight, a script's set included, else
  `components::CreatureFightHealth` (made by a script's set outside a fight, or by `CreatureFightSystem::Leave` from
  the fighter's health as the creature leaves any fight, ended or not, as the original's one field stays), else 1.
  Warmth is kept to −1..1 and energy to 0..1 in the original's order (a NaN gives the lower limit); the rest as given.
  A new alignment is followed by the body in the native itself, as the original's `Update3DCreatureFromAttributes`
  and `UpdateMorphing` there: the shown fatness takes a turn's step (`creature_morph::EaseFatness`), then the shape
  is drawn anew from the targets (`creature_morph::RefreshDrawn` of `creature_pose::TargetMorph`, the animations
  redone when they are), so the shape a script gives shows the same turn and the shown fatness moves one step more
  that turn (test `CreaturePropertyTest.ANewAlignmentStepsTheShownFatnessAndRedrawsTheBodyAtOnce`). A new strength
  is shown from the body's next turn (`creature_morph::FromAttributes`, the same weighting as `SetStrength`), as the
  original's `SetStrength` writes only its target. No thing: "Object no longer valid" (`SET`) / "Thing no longer
  valid" (`GET`, 0); anything but a creature, 26-33: "Object not a creature" (and 0); STRENGTH and ALIGNMENT on
  anything else are not ported (logged once, `GET` gives 0). Every ALIGNMENT property in the shipped scripts (47
  uses, 2026-10-28) is a creature's (the player's, the computer gods', Nemesis's mirror, the guardian, the ogre and
  the creatures the scripts make), so ALIGNMENT on anything else is not in the game as played
  ([not in the original](../project/not-in-the-original.md)). Only the six
  needs go through the physiology service: a creature whose body has no needs (no service, or no `CreatureNeeds`)
  logs an error for them and `GET` gives 0, which the original, where every creature has its body, never does.
- **AGE on a creature** (2026-10-28): the body's age (`creature_physiology::Needs::age`, the original's physical
  +0x08 that `Creature::GetAge` 0x47B1A0 and `Creature::SetAge` 0x47B1B0 read and write), through the same physiology
  service: `GET` as a float, `SET` the value cut towards 0 (`map_coords::FtoL`, as the original's `ftol` before
  vt +0x8D4); a creature without a body logs an error and `GET` gives 0. Before this both logged "not implemented"
  (`GET` gave 0). No shipped script reads or sets a creature's age. Tested by
  `CreaturePropertyTest.ItsAgeIsItsBodysWholeNumber`.
- **SCALE and HEIGHT on a creature** (`CHLApi`; `player_creature::SetCreatureScale` / `SetCreatureHeight`, the pure
  `SizeForHeight`): `SET` SCALE draws the body (its `Transform`) at
  `CreatureArchetype::DrawnScale(species, creature_morph::ClampScale(v))` and then sets `Creature::size` = v, as
  given; `SET` HEIGHT sets `Creature::size` = h × `k_SizePerHeight` (the float one fifteenth, multiplied: 45 gives
  3.0000002, not 3) and the size the body is drawn at (`CreatureDrawPose::size`) the same, unclamped, as the
  original's `SetHeight` writes +0x90; it leaves the `Transform` and the pose's scale as they were (the original's
  drawn matrix waits for the next `SetSize`, ours for the next `ShrinkInPens`, which also clamps the size again). Its
  radius on the ground waits too: the original's +0x5228 is written only by `SetSize` 0x480530, so ours keeps the
  radius the body was last given (`CreatureDrawPose::radius`, written by `GiveBodySize` and at the body's making), and
  `ecs::object::Get2DRadius` and `GetNavRadius` (size / the drawn size as held, unclamped, × that radius: the old
  radius itself until the resize) keep theirs; test
  `PlayerCreatureNativesTest.AScriptsHeightKeepsTheRadiusUntilTheBodyIsGivenItsSize`.
  `GET` HEIGHT on a creature is `player_creature::CreatureHeightProperty`: `creature_pose::DrawnSize` (the body's
  +0x90) × `k_HeightPerSize` (15), so a height set by a script reads back as it was set until the resize. Before this
  it gave an integer 0, and Land 5's `LandControl5` and `SizeWarp` (which read the height and write it back), Land 3's
  camera heights and Land 4's `LookAfterTotems` took the creature for one of no height. Tested by
  `PlayerCreatureNativesTest.ACreaturesHeightIsFifteenTimesTheSizeItIsDrawnAt` and
  `...AScriptsHeightIsDrawnAtOnceUnclampedUntilTheBodyIsResized`. MAX_HEIGHT (20) is 0 on a creature and on anything
  but a puzzle totem (`GameThingWithPos::GetMaxHeight` 0x4019D0 is `fld 0.0`, `SetMaxHeight` 0x4019C0 a bare
  `ret 4`; only `PuzzleTotem` overrides them, 0x5618A0 its +0xE4 as an int, 0x6DA710), so openblack's `GET` gives a
  float 0 and its `SET` changes nothing, without a message; a puzzle totem's are its own
  ([the puzzle totem](../magic/puzzle-totem.md#the-scripts-properties)). `GET` SCALE on a creature is `ecs::object::GetScale`:
  the size it is drawn at (`creature_pose::DrawnSize`, the pen's in its temple's pen) kept to the sizes a body may take
  (`creature_morph::ClampScale`), tested by `ScriptQueryNatives.ACreaturesScaleIsTheSizeItsBodyIsDrawnAt`. SCALE on a
  villager or an animal stays the `Transform`'s scale; `SET` SCALE on
  anything else is not ported ("SetProperty (Scale)"), `SET` HEIGHT on anything but a creature falls to the generic
  "SetProperty" line, as before. The fidelity, cycle and hand-demo logs have neither a "SetProperty (Scale)" nor a
  generic "SetProperty" line, so no run reaches either `SET` on a creature (among the scripts that would,
  `CreateGuideCreature` and `CreatureDevGuideTeachesFight` set the Guide's SCALE on Land 1).
- **`SET_FOCUS` on a creature** is ported (`CHLApi` SetFocus → `FocusByScript`, a container's creature member the same
  way), and so is its release (openblack `ReleasedByScript` after the flag is cleared). Another object's yaw snap is
  ported too ([a villager's speed and scripts](../beings/villager-speed-and-scripts.md)).
- **`OPPOSING_CREATURE`** ([the original](#the-natives-land-1-reaches-on-it)) reads the same table row and column for
  the local player's primary creature (`script::property_rules::OpposingCreatureType`, test
  `ScriptProperties.TheOpposingCreatureIsTheTablesRowForThePlayersSpeciesAndColumnForTheGod`); where the original
  crashes (no creature) or reads past the row (a god outside 0..2) openblack logs it and gives 0.
- **The natives:** `CALL_PLAYER_CREATURE` gives the player's primary creature (`PlayerSystemInterface::GetPrimaryCreature`,
  the original's +0xA4C), registered as a found thing (`ScriptObjectsSystemInterface::Register(c, false)`, the
  original's `AddScriptGameThing(c, 0)`), or 0; a script player out of range gives 0 where the original crashes,
  which no shipped script reaches (checked 2026-10-28 against all 97 calls in `challenge.chl`); `SET_CREATURE_HOME` writes the leash's
  home (`LeashSystemInterface::SetHome`), x and z through the 16.16 fixed point, on the ground; `SET_CREATURE_DEV_STAGE`
  is `MoveToDevelopmentPhase` ([The development phases](#the-development-phases)) through `player_creature`'s stage
  move: `LeashSystemInterface::ReleaseFromHome` first (`creature_leash::ReleasedFromHome`: kept within a radius, no
  leash, phase 5 or more; only `confinementRadius` goes to 0, as +0x11B4, `returning` stays), then the phase, then
  `CreatureMindSystemInterface::MoveToStage`, which switches the desires at once (`creature_desires::ActivateForPhase`,
  every desire unsuppressed, even for the phase it is at; a mind with no desires yet gets `desiresPhase` reset and sets
  them on its first turn) and gives up the plan (`GiveUpPlan`: the agenda cleared and the idle plan none). The turns at
  the stage (+0x126C, `Learnt::developmentTimer`, which the mind file keeps: `CreatureMental::SaveMind` writes it just
  before the phase, 0x4E7E65 / 0x4E7E79, and the load reads it, 0x4E89CB) start again from 0, so a mind saved after a
  stage move saves 0, as the original's. A mind that has yet to take up its file (one waiting in
  `CreatureMindState::pendingFile`, or a creature made from a mind resource its mind has not looked at yet) keeps the
  stage in `CreatureMindState::scriptStage` and puts it over the file's once it has taken the file up, in the same turn
  (`CreatureMindSystem::TakeUpScriptStage`: the stage, its desires at once, the turns at it 0): the original reads the
  file as the creature is made (`fn_004E84A0`), so the stage a script or `LOAD_CREATURE` sets afterwards wins. A new
  file given meanwhile (a swap, the debug load) drops the waiting stage, as the file read later wins in the original.
  Tests `CreatureMindSystemTest.AStageGivenWhileItsMindFileWaitsIsPutOverTheFilesStage`,
  `CreatureMindSystemTest.AStageGivenBeforeTheMindLooksAtItsResourceWaitsForIt`; the creature spawner shows a waiting
  stage next to the stage. The help state's +0x194 that the original also zeroes has no reader: its only other write is
  `CreatureHelpState`'s constructor (0x4C9C4A; `xref.py field Creature 0x194` and `field CreatureHelpState 0xc`, and
  `gx.py grep` of every function's C for +0x194, find no reader), so it is not kept. Anything but a creature: "Thing not creature!" and nothing. A stage out of 0..13 is refused with a
  warning (the original reads past its table: a vanilla bug, guarded, in
  [creature.md](../project/progress/vanilla_bugs/creature.md)); `DEV_FUNCTION` 1 (0x6FC17F) is the same stage move
  to 0, then `ConfineToHome` 12 (`creature_leash::k_HomeConfinement`); with no player's creature nothing is done (the
  original has no check);
  `DEV_FUNCTION` 2 is `SetKnown(Rope)`, 3 is `SetKnown(Evil)`, `SetKnown(Good)` and `SetLeashable`, where the original
  writes no slot; openblack's `SetLeashable` on the creature its player already leads changes nothing; 8 and 9 set
  `Creature::canDie` (+0x1158) on, off (test `PlayerCreatureNativesTest.DevFunctionsEightAndNineLetThePlayersCreatureDieOrNot`;
  used by `lethysvortex.txt`, refs/chl/lethysvortex.txt:84362 and :84409); 10 does nothing and 11 empties the
  creature's help memory (`creature_help::ForgetMessages` on its `CreatureHelpMemory`: every kind's told and waiting
  messages; its body-problem and prompt times stay, as the original's lists are its only store of them; test
  `PlayerCreatureNativesTest.DevFunctionElevenForgetsTheHelpsMessagesAndTenDoesNothing`; used by FreeTheCreature,
  refs/chl/FreeTheCreature.txt:108948 and :109164); 5 marks one of the Gods' Playground's lessons as running (`ecs::events::PlaygroundLessonStarted`), which the island's Escape reads to restart its scripts on their free play ([the script-reboot key](../scripts/land-change-and-saving.md#what-a-land-change-keeps); `LandControlT`'s 11 calls); 12 (`GameOver`, refs/chl/GameOver.txt:22653: `g_temple_kept_room` = 5 around `GGame::GoInsideCitadel(5, 0)`, 0x6FC4BC..) takes the player into the temple straight to its save-game room and keeps them there, room 5 being `TempleRoom::SaveGame` (`temple::RoomKeptBy`; [the room the game over keeps the player in](../interface/temple-interior.md#which-rooms-are-open-in-openblack)); 4 (`SetPacket(0x4E)`, multiplayer only) is called by no shipped script and logs "not implemented" ([not in the original](../project/not-in-the-original.md#scriptschallenge_natives_game_flow)). Every number the shipped scripts call is a constant: 1, 2, 3, 5, 6, 7, 8, 9, 11 and 12 (`refs/chl`, 23 calls); 10 is called by none and does nothing in both. Function 1 read again in the v1.42 exe's bytes (2026-11-02): the jump table 0x6FC4E4 sends 1 to 0x6FC158, `MoveToDevelopmentPhase(0, 0)` on the local player's creature (0x6FC17F, no null test), its home +0x1200..+0x1208 copied to +0x11A8..+0x11B0 and +0x11B4 = 12.0 (0x6FC19B), as openblack's stage move and `ConfineToHome(12)` on the home; `CREATURE_IN_DEV_SCRIPT` sets `Creature::inDevScript`.
- **The home:** each creature turn starts with `FollowTemplePens` (`ECS/PlayerCreature`, called from
  `ECS/CreatureLoop`): while its player's temple is built, every creature's home is the temple mesh's pen point
  (`TemplePenPoint`, special point 15), through the fixed point and on the ground. `TempleCreatureHome` (where a
  knocked-out creature is carried) takes the same point; it took the mesh's first point before. `creature_home::HomeOf`'s
  pen, for a creature with no home yet, and the home `ConfineToHome` takes where the creature stands are put through the
  fixed point too (`map_coords::Quantise`), as every writer of HomePos (+0x1200) keeps x and z: `ftol(x × 6553.6)`
  (`ProcessState` 0x472E79, `Create` 0x474ACE) or `MapCoords::SetX` (`SET_CREATURE_HOME` 0x6F4A20); test
  `LeashSystemTest.AHomeTakenWhereItStandsIsInWholeMapUnits`.
- **A new creature's home:** `CreatureArchetype::Create` gives every creature a home as it is made
  (`player_creature::GiveMadeHome`, the pure `MadeHome`): its player's built temple's special point 0
  (`TemplePointOf` with `k_TempleMadeHomePoint`) through the fixed point (`HomeOnGround`), else the point it is made
  at kept as it is (`HomeWhereMade`: the scripts and the mind-file step have put it on the fixed point already, as
  the original's MapCoords), on the ground, given through `LeashSystemInterface::SetHome` (nothing without a leash
  service). So the profile's creature,
  `LOAD_CREATURE`'s, `CREATE_CREATURE_FROM_FILE`'s and the debug tools' creatures all have one from the start, and the
  pen point replaces it at the next creature turn. The "built" test is the one `FollowTemplePens` uses for the
  heart; a temple whose mesh marks no point 0 gives the creation point, where the original makes no creature (the
  refusal under Pending). The leash's fallbacks for a creature without a home (its temple's place, or where it
  stands, in `ConfineToHome`, `FreeOfHome` and `creature_home::HomeOf`) now only serve a creature made without a leash
  service. The Creature spawner shows the player's creature's home ("Home at", or "No home").
- **The pen:** `ShrinkInPens`, right after `FollowTemplePens`, writes the drawn scale to
  `components::CreatureDrawPose::scale` and the pen size to `CreatureDrawPose::size` (`BetweenPenWalls`, whose
  second wall is the first plus 2π/7 as the game's float, 0x3F65C8FA from 0x8C836C at 0x4EFDE3, not openblack's
  earlier 0.897598f, test `PlayerCreature.ThePensWallsAreTheGamesSeventhOfATurnApart`;
  `PenDrawnSize`), none outside a pen; `ecs::DrawnModel` draws a creature at it, its eyes, hair and footprints
  following ([Drawing between turns](drawing.md#drawing-between-turns)). `creature_pose::DrawnSize` is the one reader of the
  size it is drawn at (the pen size, else `Creature::size`). The locomotion takes its walk and run speeds from it and
  its stride, its step-or-walk choice and its steps' travel from the drawn scale (`creature_pose::DrawnScale`), as
  SetSize's +0x4844, +0x4848 and +0x94 ([Everything SetSize derives](#everything-setsize-derives)); `SpeedsFor` takes
  the size unclamped, as SetSize's f. The radius it keeps clear by stays its own size's. Also from `DrawnSize`, as the
  original reads +0x90: every animation's playback rate (`creature_layers::PlaybackRate`, 1.6 − 0.425 s: the body's
  layers in `PoseBody`, the turning, the object actions; ours keeps the float `ms × rate` where the original keeps an
  integer: `PoseBody`'s playback time and the object actions' `k_TurnMs × rate` a turn, so ours runs up to just under
  1 ms a frame ahead), the breath period (5·√s), the sound size key, the leash lengths, the creature's
  `object::GetScale` and `GetHeight` (s × 15) and through them every caller of those, the hand's touch (its capsules
  and its height), the follow camera's height, the hair's scale and the footprint's side. The duel too, as the
  original's attack choice and its fight action step read +0x90 and +0x94: its blows' reaches and heights are measured
  at the drawn scale, a step's length and an action's move take the drawn scale, a blow may land at most 7.5 of the
  attacker's drawn size deep, the opponent's height (which blows reach it, and how high on it one lands) is 15 of its
  drawn size (standing in for `fn_004867B0`), a blow lands within 0.2 × 15 of the attacker's drawn size of the
  opponent's body, drawn at its drawn scale, and the damage goes by the two drawn sizes (`DrawnSize` and `DrawnScale`
  in each). The head still looks from its own size's height (the original's look origin is not read).
  `Creature::size`, the Transform and the state hash's size keep the real size; their readers (the fight's arena, its
  places, the distance a fight is picked from, the faint's length, the leash's anger reach, the head's look height) do
  not see the pen size (the hand touches the drawn body, so it touches a smaller one there). The distance is taken from
  the creature's turn position, not its drawn one.
- **A computer player's start** (`ComputerPlayerSystem`, its rules in `ECS/ComputerPlayerStart`; from raffclar's
  #645, unverified against v1.42): `TOGGLE_COMPUTER_PLAYER` switches the mind on (the player type as before) and
  `SET_COMPUTER_PLAYER_CREATURE_LIKE` keeps the name. The CHL natives 311 and 345 `ENABLE_DISABLE_COMPUTER_PLAYER` switch the mind on or off
  (the type unchanged) and pause it (`ComputerPlayer::paused`); a paused mind does not start, and no mind starts while the wide screen is up (`CinematicDirectorSystem::IsWideScreenOn`; with no computer player's hand in ours, no script move lets it through). In the players' turn, after the alignment, each mind switched on
  starts once a land: the size, then the miracles through `SetKnowsAction`, as [above](#a-computer-players-start-on-the-land).
  A skirmish (from the skirmish box, `ecs::IsSkirmishGame`) is told to the mind's start (`computer_player::World::Skirmish`);
  its skirmish creature is not checked against the original in a skirmish played yet. Debug > Magic > Computer players shows each mind, and its "Load KhazarCreature" button
  loads that file for the player as a tortoise at the camera's focus through `ScriptLoadCreature`.
- **The "creature" part of the state hash:** each creature's owner, species, leashable, inDevScript, body, size,
  development phase, home and the leashes it knows (since the creature made from its mind file knows the file's
  leashes from the load at turn 7, which nothing else in the checks would show).
- **Swapping minds** ([Swapping minds](#swapping-minds); `SWAP_CREATURE`, `CreatureMindSystem::SwapMinds` in
  `CreatureMindSwap.cpp`, the pure `creature_swap` rules): each creature's whole mind file
  (`player_creature::ToMindFile`) is taken up by the other (`TakeUpFile`, then `player_creature::TakeUpBody`: strength,
  fatness, needs, tattoos, the growing-up script flag, the leashes known (`RestoreLeashes`) and the fight health, the shown fatness brought three steps as
  the original's; while a spell is on, the file's alignment, size or strength goes to that spell's value to put back,
  `creature_spells::SetAlignmentBeforeSpells`, `SetSizeBeforeSpells`, `SetStrengthBeforeSpells`), and each gets back
  its own name (`creature_naming::NameOf` before, `player_creature::SetName` after); the size and alignment are never
  taken from the file. The counts (`CreatureTallies`, and the fights and wins of `CreatureFightRecord`) and the wounds
  and blood (`CreatureMarks`, repainted) cross over too, each body keeping its healing count and how it leans in
  fights. Not ported, as openblack keeps no live state for them (the mind file they came in carries them on): the
  angry-avoidance flag, the lesson feedback value, the confinement, the three body numbers and the speeds, and the
  environment mapping; the stage message, which no part of openblack raises yet ([mind.md](mind.md), "Creature help" under Pending), tells
  nothing in the story's swaps. The 3D body is given the file's size (`GiveBodySize`, as the load's `SetSize`) until the turn's pen pass gives it its own again. Tests
  `CreatureMindSystemTest.SwappedMindsTakeTheirStageCountsAndFightHealthToTheOtherBody`,
  `PlayerCreatureNativesTest.ASwappedBodyUnderASpellLeavesTheFilesValuesForTheSpellToPutBack`,
  `PlayerCreatureNativesTest.ASwappedBodyTakesTheFilesShownFatnessStepsLessonFlagAndFightHealth`, `PlayerCreatureNativesTest.ASwappedBodyKnowsTheLeashesTheFileSays`,
  `CreatureSpells.AStrengthOrAlignmentBeforeSpellsGoesToTheSpellThatIsOn`. The other body's size and
  alignment before spells go into `components::CreatureSwap`, which the idle step `SwapMind` of the forced plan
  (`ForceActivity`, its score 1 as the original's) eases towards (4% a turn, settled once both gaps are under the float
  0.01 widened, as the original compares them). The gaps, the share and the sum are each a float, as the original's
  at 24 bits (`creature_swap::Ease`; before, the size gap and both sums were worked out in double and rounded once,
  which differs in the last bit for about one step in 75; test `CreatureSwap.EachStepOfTheEaseIsRoundedToAFloat`).
  Every third game turn of the easing, while its beam is up (`CreatureSwap::beam`, a spot visual still available;
  the beam of an earlier swap still up closes as the next starts) and the other is a creature, `FireSwapPlasma` draws
  the two bones and the alpha on the game's shared random numbers, in the original's order, and hands
  `creature_swap::SwapPlasma` to the beam (`ParticleSystemInterface::AddSpotVisualPlasma`; the particle system does
  not draw plasma yet, as for the temple heart's). A body not posed yet draws nothing, where the original's always
  has its bones. Tests `CreatureSwap.ThePlasmaFiresEveryThirdGameTurn`,
  `CreatureSwap.ThePlasmaRunsAlongTheLineBetweenTheTwoBones`, `CreatureSwap.ThePlasmaBetweenBonesTooNearGoesStraightUp`.
  The forced plan's flag the original sets on both minds after their forced plans (mind +0x1C14 = 1 on each, the
  second at 0x47C2F7) is openblack's `creature_planner::Plan::forced`, which `ForceActivity` sets on the plan it makes
  (the port decision in [port-decisions-creature.md](../project/port-decisions-creature.md)): nothing more to keep.
  The leashes known go with the minds (`CreatureLeash::known` swapped; the original loads each mind's flags with it,
  fn_004E84A0). "Has a player" is the original's `GetPlayer` (vt +0x1C): any owner but `PlayerNames::_COUNT`, the
  neutral player included (`creature_swap::HasPlayer`). It decides whose leash comes off first (0x47BEF8..0x47BF44),
  whose player is given the other creature (`GPlayer::SetCreature`, 0x47C30E..0x47C323, skipped for no player; the
  first creature's player first, then the second's, even when one player owns both, who is then left with the first:
  `PlayerSystemInterface::AddCreature` of the second, then of the first, whatever the owners; test
  `CreatureMindSystemTest.TwoCreaturesOfOnePlayerSwappedLeaveThatPlayerWithTheFirst`) and the
  beam's colour: its player's, else the local player's (`creature_swap::BeamPlayer`; the sub-action's start 0x5076D0,
  vt +0x1C then `PlayerIndex`). The shipped swaps all trade the player's creature for one a script's `CREATE` made
  for no player, so the old body is of no player after the swap and its beam takes the local player's colour; before,
  openblack took the neutral player for no player and gave that beam the number past the last player (test
  `CreatureSwap.TheBeamTakesItsPlayersColourOrTheLocalPlayersWithNone`). The second creature then takes notice of
  reactions and the first does not (`components::CreatureReactionsOff` removed from the second, given to the first):
  the creature a script made, with reactions off, becomes the player's and reacts again (test
  `CreatureMindSystemTest.SwappedMindsCrossOverWhileEachBodyKeepsItsNameSizeAndAlignment`).
- **The bonus creatures' unlock** ([The bonus creatures' unlock](#the-bonus-creatures-unlock)): `IsCreatureAvailable`
  pops the species and asks `creature_swap::IsAvailable` with `creature_swap::k_GameUnlocks`, all five unlocked, so it
  is true for every species, as the frozen exe.

### Test hooks

- Debug > Windows > Creature spawner (`Debug/CreatureSpawner*`, its pure parts in `CreatureSpawnerModel`): spawn, the
  creatures and the selected one's looks, audio, movement, hands, mind, learning, body, leash and fight; and at the
  top the player's creature (real and drawn size, phase, home and the radius it is kept within, whether a lesson
  script runs for it, leash, desires and plan, needs, alignment, the hand), with "bring to the hand", "set stage" (the
  `SET_CREATURE_DEV_STAGE` move), "start growing up" (`DEV_FUNCTION` 1) and the leashes. Its file dialogs, rope
  drawing, leash posts and editor
  hosting are not ported. Closed, it does nothing.
- `--creature-file <name>` picks the profile's creature.

## Pending
- **The leash refused after a swap at the breeder's** (the user's play 2026-11-06, item 8, parked 2026-11-13): in
  `refs/story/played/u_20261106_145548.log`, after `SWAP_CREATURE(obj:2798, obj:2975)` (turn 7047) every leash press
  on the new creature is refused, "the creature hasn't learnt the learning leash" (8 times), where the old creature
  was led many times before. The swap writes the old mind's leashes into its file (`ToMindFile`: evil, rope, good)
  and the new body takes them (`TakeUpBody` → `RestoreLeashes`), so the rope (the learning leash) should come across;
  where it is lost is not found by reading (the swap's `TakeUpFile` and the leash owner change are the next to trace).

- **A computer player's start:** the skirmish creature waits for a skirmish start; the computer player's place
  (its temple's, or 2150, 0, 2620) is not kept; the earlier gates of the computer mind's process before its start are
  not read.
- **The player's creature** ([The player's creature](#the-players-creature)):
  - The mind load (`fn_004E84A0`) sets the development phase: +0x126C then +0x1268 are read from the file at
    0x4E89CB..0x4E89E8.
  - The slot: what the player's interface leash status (`GLeashStatus` +0x14) keeps when the slot changes under it,
    and so whether a creature that takes the slot later comes up with the leash on, is still open: the 19 callers of
    `GLeashStatus::SetOn` 0x5E6F70 are listed (ToBeDeleted 0x47502F, Faint 0x476FEF, SwapMinds 0x47BF14 / 0x47BF44,
    the packets 0x63D404 / 0x63D478, DetachObjectLeash 0x6F46AE and others), but the slot change's path is not traced.
  - The Living block: what GameOSFile+0x214 is used for (a checksum checked on load?) was not traced; a `Living*` that
    reaches +0x9C by another path cannot be ruled out by the static scan; CreatureSpells and GLeashStatus were covered
    only by the range and cast scans.
  - A land change ([A land change](#a-land-change-the-creature-saved-and-made-again)): the creature is deleted and made
    again from its file, as the original does, and the file's fatness, needs, age and leashes are read back (above).
    The file's tattoos come back with it (above), so the save writes back the slots it read. The units of the needs, age and energy in
    our model are not checked against the file's. When the profile names no file the original saves to the profile's
    string as it is; ours saves nothing.
  - Skirmish: the skirmish start's packet 0x4E for the local player is `player_creature::BringIntoSkirmish`, at the
    first turn's player commands (the profile's creature at the temple's creature home, knowing the evil, rope and good
    leashes, stage 13); seen in play through the skirmish box (refs/realinput/skirmish_menu_path.log line 245, the
    player's creature taking up its mind file at stage 13). No unit test pins it yet.
  - The tutorial's own creatures (`CreaturesInGlade`), which the standard runs do not reach: they are made
    (`MakeForScript`), and the testbed's `story.c_glade_newborn` chapter (the Pied Piper's quest run) plays the
    glade's choice on the SkipBox's answer 2, so the player's creature is a newborn at the species' start size 0.22.
    `CREATURE_SET_PLAYER` and the chosen creature's mind against the original's are not compared.
  - **`GET_PROPERTY` / `SET_PROPERTY` on a creature** ([Land 2's creatures](#land-2s-creatures)): not ported are
    STRENGTH on spell seeds, spells and particle containers, ALIGNMENT of a thing's player and of a reward, the "Did
    you want the strength" life fallback, and a script container (the original gives `GET` 0 and runs `SET` on each
    member; ours treats it as a thing that is not a creature). The fight health a version 30+ mind file carries is not
    read (ours starts at 1; the profile's version 33 files have it); queued as a fix. Which species field
    `SetStrength` reads (the row from `[[+0x54]+0x28]+0x1F4`, the field at +0x12C of the in-memory row) is taken to be
    our `CreatureArchetype::SpeciesStrength`, from the matching formula, not by offset. The 3D body takes a new
    alignment or strength at its next morph refresh, the original in the native. None of our runs reaches them
    (`challenge.chl` and the run logs). Every creature-property `GET` in the scripts `LandControl1` and `SetupLand1`
    run is followed by its `SET`, but those in `CreatureDevLearnToEat`, `CreatureDevGuideTeachesFight`,
    `HealCombatants` and `CreatureGuardianFight`; the fidelity, cycle and hand-demo logs (taken before this port, when
    every creature property still fell to `SET_PROPERTY`'s default) have no "SetProperty" line, so none of the former
    runs. Of the latter, `LandControl1` runs the first two only while `IsSkippingCreatureGuide` is 0 (ip 68042,
    68102; `CreatureDevelopmentSet` and `CreatureGuideSet`, which also run them, are run by no script); our runs'
    start-up answer 3 makes `SetupLand1` set it to 1 (`CAN_SKIP_CREATURE_TRAINING`, ip 22718-22723), so
    `CreatureDevSeeHome` also jumps past its EXHAUSTION `GET` and `SET` (ip 6096). `HealCombatants` is run only by
    `CreatureDevGuideTeachesFight`; `CreatureGuardianFight` only by `CreatureGuardian` (ip 42908), after its ALIGNMENT
    `GET` and `SET` (ip 42461-42465), which wait for `CreatureDevelopment_Fight` = 1, set only by
    `CreatureDevGuideTeachesFight`. So the one "GetProperty" line, logged at turn 9 right after the first "SetFocus
    (object)" one, is the `GET` of some other property, not identified (it is logged once, so later ones are not seen
    either). It is not `CreatureDevSeeHome`'s YPOS `GET` (ip 6037): that reads the highlight just made, which logs
    nothing, and a `SET` that logs (ip 6040) would follow it otherwise. A game started with another answer reaches
    `CreatureDevSeeHome`'s EXHAUSTION first, then `CreatureDevLearnToEat`'s ENERGY and the Guide's; not measured.
  - **SCALE and HEIGHT on a creature**
    ([What openblack does with the player's creature](#what-openblack-does-with-the-players-creature)): `GET` SCALE on
    a creature reads the drawn size kept to 0.05..4 (`creature_morph::ClampScale`); the original's reads the 3D body's
    size (+0x90: kept to 0.05..4 by `SetSize`, the pen size in the pen, but written unclamped by `SetHeight`), so after
    a `SET` HEIGHT out of that range ours reads the clamped size until the resize (read from the code, not measured).
    After a `SET` HEIGHT the original draws the new size from the next turn's `SetSize`; ours from the next
    `ShrinkInPens`. In the pen a `SET` SCALE draws the original's
    body at the set size until that turn's pen shrink; ours keeps the turn's pen pose (`CreatureDrawPose::scale`).
    `SetSize`'s other fields (+0x4838..+0x4858, +0x498C / +0x4990, +0x5228 and the leash's interface statuses) are
    not traced to what reads them. Not ported either: HEIGHT on every other thing but a puzzle totem, a totem
    statue or a creature (the villagers', buildings', trees', animals' and other `GetHeight` overrides, vtable +0x42C) ([The village totem](../magic/village-totem.md#the-village-totem-the-grip-the-drag-and-the-let-go)), `GET` SCALE on
    anything but a villager, an animal or a creature, `SET` SCALE on anything but a villager, an animal or a creature.
  - **Land 2's creatures** ([Land 2's creatures](#land-2s-creatures)): the story run that leaves Land 2
    (refs/story/evidence/l2b_exit.log, 2026-10-30) makes both once the arrival scene ends: `LOAD_CREATURE(7, 348, 2,
    2540.93, 78.97, 1916.63)` and `LOAD_CREATURE(4, 363, 3, 1050.88, 147.59, 3607.17)` (lines 170959 and 171594), each
    named, grown to stage 13, scaled 1.2 and 1.5, taught its 45 actions, its body set to 0.2, released, its alignment
    set (Khazar's equal to the player's creature's, Lethys's the opposite) and released again, Khazar's made friends
    with it; Land 3's `SetupLand3` loads Lethys's wolf again for player 2 (line 714187). The player's creature is
    already there, so the 5-second wait's body never runs. The map cycle alone still never runs them: it loads
    `Land2.txt` while the challenge script stays in `LandControl1`. Checked with the quest check's specs
    `rival_creatures_land_2.txt`, `khazar_creature.txt`, `lethys_creature.txt` and `land_2_rival_gods.txt`.
    What the version 25 files give through `fn_004E84A0` (size, strength, alignment) is the
    same open point as `LOAD_MY_CREATURE`'s. A file the original opens but our reader refuses would still make a
    creature there (with whatever mind `CheckValidation` leaves); ours makes none. Nor does ours ever refuse to make
    the creature where `Creature::Create` gives NULL (out of the land's bounds with a player, the owner's citadel
    without a heart, or the heart without point 0): `CreatureArchetype::Create` always makes one, so in those cases
    ours has a creature where the original has none (queued as a fix; the heart without point 0 is not reachable with
    the game's meshes, and on the script's path the original writes through the null creature). The home: `Create` takes the heart's point 0
    and `ProcessState` point 15 at its first step, ours point 0 (or the creation point) as made and point 15 from the
    next creature turn; whether the original's first step comes in the turn the creature is made (so that point 0 is
    never seen at a turn's end) is not read. Who
    reads +0x1108; `fn_004C9FE0` after the mind load. The texts 5001 and 5002 were read in the Spanish data only. Ours
    takes up the mind file at the mind's first turn; the stage `LOAD_CREATURE` and the script set before then, and the
    name (`SET_CREATURE_NAME`), are kept and put over the file's once it is taken up, as the original moves to stage
    13 after reading the file (the natives' bullet above). The original writes the name
    into the creature at once, whatever its mind is doing; ours keeps a waiting name until the mind's turn, which only
    walks creatures that also have an animation and a transform, so a creature made without them (for instance the
    Guide or the Guardian, should our `CREATE` make them so) would keep the name waiting. A mind saved while the name
    waits is saved with it; a mind not set up yet is not saved at all.
  - `CREATURE_SET_KNOWS_ACTION`: (a) ours keeps what is known as one flag per action number, the list growing past the
    tables as the original's takes any number (Land 2's scripts teach skill 6, the skill table has rows 0-5; kept since
    2026-11-08, `creature_watching::MarkKnown`), and saved and taken up from the mind file the same way; a miracle
    past its table has no sightings set. A kind other than 0 and 1 is dropped (the original's list for it would lie
    past its two lists). A skill 6 is read by nothing in the original but the save (read in the v1.42 exe
    2026-11-21): skill 6 is `CREATURE_ACTION_KNOWN_ABOUT_NONE`, and every `KnowsAction` call with a variable skill
    first skips 6 (`CanCreatureCurrentlyPerformAction` 0x4F1BA1 / 0x4F1BC4, `FindBestActionFromGoal` 0x4F0DE6,
    `CreatureBeliefAboutVillager::UpdateAttributes` 0x4D8133, `Villager::IsDoingSomethingInteresting` 0x4E3B7E,
    `LearnActionFromReaction` 0x4F2930), the prerequisite table (0xBDFAE0, `ConsiderLearningAction` 0x4E23B9) names
    no skill 6, the other calls ask fixed skills 0, 1 and 4, and the list's load (0x4E8D1C) only drops a double;
    ours skips it the same way (`creature_mind_tables::KnowsWhatItNeeds`' `k_NoSkillNeeded`, the beliefs'
    `CreatureActionKnownAbout::None`) and saves it, so a taught skill 6 is the same. (b) The list is in the order
    learnt, as the original's (`AddActionLearnt` 0x4E28C0 adds to the end unless listed, `SetKnowsAction` unlinks one
    taken away, `Load` 0x4E8CA0 adds the file's in its order, dropping doubles, `Save` 0x4E8C50 writes the list as it
    is): `creature_watching::Knowledge::skillsLearnt` / `miraclesLearnt`, kept by `MarkKnown` for the scripts', the
    sightings' and the file's learning alike, and written by the save (since 2026-11-21; test
    `CreatureMindFile.WhatItKnowsIsWrittenInTheOrderItWasLearnt`). (c) The
    learning message is raised as the original's (above), for an action past the tables too: the shipped scripts teach the player's creature only skill 5 and the Guide miracle 11, both in the tables, and
    the help tells only of the player's creature. (d) For a thing that is not a creature the original goes on with a
    null creature only to fault: `Creature::ScriptSetKnowsAction` first reads the creature's mind (`mov ecx, [esi +
    0x164]`, 0x4F70A3, with `esi` null), so nothing it would do after can happen; ours says "No script for creature"
    as the original and changes nothing, as for `CREATURE_LEARN_EVERYTHING` (above).
    (e) The original's mind is made with the creature (`Creature::Initialise` makes the `CreatureMental`, its known
    lists among it) and `LOAD_CREATURE` reads a mind file into it at once, so a teaching is applied and told of in
    the native's own turn. Ours sets a mind not yet set up up as the native teaches it and takes up a mind file that
    waits, so each edit is applied and told of at once, in the turn the creature is made or its file loaded too, and
    a creature that no mind turn walks (no animation or no transform) is taught as well (since 2026-11-21,
    `CreatureMindSystem::ApplyScriptKnows`; tests `CreatureMindSystemTest.WhatAScriptTeachesItAnewTheAdvisorTellsOfAsALesson`,
    `CreatureMindSystemTest.WhatAScriptTeachesStaysOverTheMindFiles`,
    `CreatureMindSystemTest.ACreatureNoMindTurnWalksIsTaughtAtOnce`). Setting the mind up draws nothing: a creature's
    desires are drawn as it is made, and the file's take-up draws nothing.
  - `CREATURE_AUTOSCALE`: ours steps right after the spells, as the original does (`ProcessSpells` 0x472EBB, then
    0x472FB7), so a size spell's easing and its end meet the step in the original's order. Easing reads the spell's
    `before`, and the spell's end writes `size = before`, so the other order would change every value while big or
    small eases or ends on an autoscaled creature, not only the first. (a) and (b) are settled since 2026-11-23 (`creature_loop::ProcessCreature`; test `CreatureLoopTest.TheTurnTakesOneCreatureAtATimeNewestFirst`): each creature's whole turn runs before the next's, newest first, as the living list's walk, so a rival processed before the local creature reads the local creature's size before that creature's own spells of the turn; within it come its spells, its beams, its size in the pen and its autoscale step, then its leash, needs and growth, as the original's pen after the spells and before the step, and its growth after the step (0x473337; see [Growth, size and age as time passes](body.md#growth-size-and-age-as-time-passes)). Still open: (c) The drawn size: the original
    draws the creature at the size `ShrinkDownIfNearCitadel` gave it before the step, so a step may show a turn later
    there. Ours rewrites the transform's scale only when the physiology changes the size (`TakeShape`), so a step
    shows at the next turn's growth at the earliest; whether some other call in the original sets the drawn size in
    between is not read. (d) Ours takes the hand's grip on the creature for the locked select's flag (`Flags +0x24 &
    0x10`, tested at 0x472F77; set by packet 0x1B, cleared by 0x1C, with the action states 3..6 in between:
    [The locked select on a creature](../hand/states.md#the-locked-select-on-a-creature); ours takes hold at the
    start through the creature hand's `Grab`); that the flag is set and cleared exactly with that grip is not checked.
  - `CREATURE_FORCE_FRIENDS`: (a) one reader in ours: a creature's anger is never about a creature in its list or one
    that lists it (`AreFriends` in `CreatureMindLearning.cpp`, through the desire a creature most wants about another,
    which the friendliness test of two creatures reads); its readers in the original are ported: anger about a whole creature goes through `MayBeAngryWith` (a friend, a knocked-out creature and its info row refuse), as `CanBeAttackedByCreature`, and anger never acts on a friend (`creature_activity::ThingSuits`, as `GetActivityObjectUsefulness`, since 2026-11-24; test `CreatureActivity.ForAngerARockSuitsAndAFriendDoesNot`), and what the list
    at +0x12A0 that `CanBeAttackedByCreature` tests first holds is not read. (b) The original drops a deleted friend in
    `RemoveBeliefsAboutDeletedObjects`, each creature turn; ours too, in the turn's sweep of things gone
    (`CreatureMindSystem::ForgetGoneThings`, `creature_friendship::ForgetGoneFriends`). (c) Whether the list is saved with the game or the creature is not read; ours saves it nowhere.
- **The pen size's readers** ([Everything SetSize derives](#everything-setsize-derives)), the animation frame step is ported, a whole number from the size drawn (AnimTimeInc +0x48BC = ftol(ms × rate), `UpdateTime` 0x481E45; `creature_turn_pose::ClockOfTurn` with `creature_pose::DrawnSize` in `CreatureAnimationSystem`); each queued as a fix: the duel's
  reaches measured at every attempt (+0x94, 0x489CE0) (the back step's own stride, 0x48A1E3, and the 11 lines from
  each blow's point, 0x489E12, are ported since 2026-11-14: [fights.md](fights.md#pending), the guide's drill); the tied lengths on a tree (6 heights, at most 40, 0x5E6A0F) where ours branches on a mobile;
  the locomotion's stored target speed (0x47FA6E), unclamped run weight (0x48DA43), whole-ms times (0x48D9D1,
  0x48DA71), stride order (0x48D9BA..0x48DA6F), slope radius (+0x5228, 0x491273) and, since 2026-11-23, the current speed kept within the running speed as the size is set (+0x4838, 0x4805D7..0x4805F0; `Measure` in `CreatureLocomotionSystem`, test `CreatureLocomotionSystemTest.InItsPenItGoesNoFasterThanThePenSizesRunningSpeed`); and the head's look rate, 15π (+0x485C, 0x423C7EDD from `Init` 0x4801DD) times the size's rate (+0x4858, 0x4805FE..0x480612), which `UpdateLook` 0x482D90 gives `RotateSmoothly` for both its yaw and its pitch (`creature_layers::HeadLookAcceleration`, test `CreatureLayers.TheHeadLooksFasterTheSmallerTheBodyIsGiven`; before, a stand-in of 4); and the throw's nearest target, two thirds of the standing height of the size drawn (`ThrowAtPointGivenTime` 0x48122B: +0x90 × 15 × 0.66; `creature_throw::FarEnoughToThrow` by the clamped drawn size, test `CreatureObjectActionSystemTest.InItsPenItMayThrowAsNearAsThePenSizesHeightAllows`; before, the creature's own size). Still open: the press's band on
  the opponent (the hand's fight state is not read); the fighters' places, arrival, pick distance and faint length;
  whether the creature walks in its pen on Land 1's runs is not in the logs. Ported already, read 2026-11-23: the head
  and feet scales (0x4EC450..0x4EC510) are the young creature's bigger parts, `creature::GrowParts` at the drawn size
  ([drawing.md](drawing.md#the-eyes-and-the-bigger-parts-in-openblack)), and the knock's bones (`creature_knock`, its
  head and feet by the same scales); the body-point kicks (0x482584, in `UpdateTime`) are that knock through the
  destruction bones. Since 2026-11-23 the step's time: `GetStartState` 0x483E2A..0x483E47 sets a step off's length to
  `(long)(1000 × (+0x94 × the step's move a frame · the way it sets off / WalkSpeed × frames))`, the frames the first
  animation's less one (`CAnim`'s blend keeps its first's `FrameCount`), in place of the blend's own length
  (`creature_locomotion::StepPairDurationMs`, test `CreatureLocomotion.AStepOffLastsTheWalksTimeOverItsMoveAlongTheWayItSetsOff`).
