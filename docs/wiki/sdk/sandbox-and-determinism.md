# Sandbox and determinism

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

A mod's Lua runs in a state of its own, in a sandbox with no files, no clock, no operating system and no debug
library, and with every source of machine-dependent behaviour taken out: Lua's string hash seed and its sort's pivot
are fixed, table traversal is sorted, addresses never show, and the mathematical functions whose results can differ
between C runtimes are left out. Each mod has a memory cap and each call an instruction budget. Mod code runs only at
fixed points: once at load to define things, and then at one step of each game turn, after the game's own code. It
draws random numbers only from the game's streams. The switched-on mods have one hash, which saved games carry and
which every player of an online game must share.

## The original

The original's game logic is deterministic so that its network games can run in lockstep, a turn per superpacket
([the engine loop](../engine/loop.md)), drawing from the **synchronised** random stream, while sounds, help and
drawing use the **local** stream that may differ between machines ([random numbers](../engine/random.md)). The SDK
follows the same split.

## openblack

### When mod code runs

| Phase | When | What a mod may do there |
|---|---|---|
| **Settings stage** | at start-up, every mod's `settings.lua` in load order, each right before its data stage | return the list of its settings; read its `assets/` files' names; `require` modules; no definitions, no hooks ([settings](mods.md#settings-d22)) |
| **Data stage** | at start-up, every mod's `data.lua` in load order | build and edit the `data` table, make definitions (`sdk.define.*`: kinds, components, mesh replacements, roles); no hooks, no random numbers ([architecture](architecture.md#the-data-stage)) |
| **Control stage** | then, every mod's `control.lua` in load order | register its handlers, hooks and load steps; `require` modules, its own and those of the mods it requires |
| **Land loaded** | after a land's script has run and before its first turn, and after a saved game is loaded: `sdk.on.land(fn)` at the mods' next step, before any made event of the land's things | forget what it kept of the land before; place things, read the land |
| **Turn** | each game turn, at one new step after the game's own code (`ModScripts`, after `PlaygroundRestart`, before the turn's sounds, autosave and statistics: `src/GameTurnOrder.h`) | read the world; act through the API's commands |
| **Draw** (visual mods) | each drawn frame, for the decoration layers of a mod ([vegetation](api.md#b-vegetation-and-grass)) | read only; the local random stream only |

- The definitions settle at load, before any land, so a land, a save and a replay all see one fixed table.
- The turn step is one step: the game's turn order (`k_Turn`) does not move. It is a step with no stage of the
  original (as `DebugHooks` is) and does nothing without `Locator::modScripts`.
- Within a phase, mods run in load order, and each mod's hooks in the order it registered them.
- A hook's error stops that hook for the rest of the game, with one log line; the other mods carry on. In an online
  game the same error happens on every machine, since the code and its inputs are the same.
- The turn step's cost (2026-12-20, debug): with the frame stats on, "Frame stats #N mods' turn (us, mean a turn)"
  gives, over each report, the mods' turns and each part's mean a turn by the host's own clock (never given to Lua):
  the land's maps, the sent walks, the variants' traits (with the fearful things and the villagers they were looked
  at against, and the worst frame), the built check (with the variant buildings), the attached things, the events
  (with their count) and the turn hooks (with the worst frame). It ends with each mod's own scripts' mean and most a
  turn over the library's last turns (`ModTurnTimes`, `ModScriptStats`). It measures the whole walks of the
  scale list's item 9: the traits grow with the villagers, and the herds' scan of a land's first turns shows in the
  animals mod's time.

### Limits: instructions and memory

- **Instructions.** Each call into a mod (its `data.lua`, its `control.lua`, each hook) has a budget of Lua instructions, counted by a
  count hook (`lua_sethook` with `LUA_MASKCOUNT`), which is deterministic: the same code on the same inputs counts the
  same. A call that runs out fails as an error.
- **Memory.** Each mod has its own Lua state, made with an allocator of the library's (`lua_Alloc`) that counts the
  state's bytes: what it allocates less what it frees. An allocation that would take the state past its mod's cap is
  refused, so Lua raises its out-of-memory error: during a hook, the hook fails as an error, the same way as on the
  instruction budget; during `data.lua` or `control.lua`, the mod is refused. The count follows the sizes Lua asks for, never the
  system's, so the same code reaches the cap at the same point on every machine. Those sizes are those of the Lua
  build's own objects, so the count is exact only between the same builds; every player has the same build anyway,
  since the SDK's version (the hash of its headers) and the mod set's hash must match.
- **A spent budget cannot be caught.** Once a call's budget is spent, every instruction raises the error until the
  call returns, so a `pcall` or a coroutine that catches it cannot run on; the hook is then stopped for the rest of
  the game.
- **The library's C functions** run without an instruction count, so their work in one call is capped: a
  `string.rep` result of at most 4 MB, a text of at most 64 KB and a pattern of at most 128 bytes for `string.find`,
  `match`, `gmatch` and `gsub`, and at most 100 000 items for `table.sort`; past a cap the call fails with a plain
  message.

### What Lua keeps

The base library's `assert`, `error`, `ipairs`, `select`, `tonumber`, `type`, `pcall`, `xpcall`, `getmetatable`,
`rawequal`, `rawget`, `rawset`, `rawlen`, and `setmetatable`, `pairs`, `next`, `tostring` and `print` in the forms
below; `string` (without `dump`, with `format` below), `table`, `utf8`, `coroutine`, and from `math` only what is exact
under IEEE arithmetic (below).

### What Lua loses

| Taken out | Why |
|---|---|
| `io`, `os`, `package`, `load`, `loadfile`, `dofile`, `string.dump` | no file access and no clock (`os.time`, `os.clock`); a mod's modules come through the SDK's own `require`, which reads only `.lua` files of its own `scripts/` folder, or of the `scripts/` folder of a mod it requires, as text, first while the mod loads |
| `debug` | it breaks the sandbox (upvalues, metatables of strings, hooks) |
| `collectgarbage`, the `__gc` metamethod, weak tables (`__mode`) | finalizers and weak entries are left out; `setmetatable` refuses a metatable that has `__gc` or `__mode` |
| `math.random`, `math.randomseed` | replaced by the game's streams (below) |
| `math.sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `exp`, `log` and the `^` operator | their results come from the C runtime, which may round differently on another machine (below) |
| Lua's own `pairs` and `next` | the order of a table's keys depends on addresses; replaced by a sorted traversal: numbers in order, then strings in byte order, and an error for any other key type (a table's own `__pairs` is still honoured) |
| addresses in `tostring`, `print` and `string.format` | `tostring` of a table, function, thread or userdata gives its type only (or its `__tostring` / `__name`), and so does `string.format`'s `%s`; `%p` is refused |

### Fixed inside Lua

Two things Lua decides from the time and from addresses, inside its own code, are fixed when our Lua is built
(the overlay port `vcpkg-overlay-ports/lua`, which forces one header of ours into every Lua source file):

- **The string hash seed** (`luai_makeseed`): Lua 5.4 makes it from the time and the state's address; ours is one
  constant, so a table's layout never depends on when or where the state was made.
- **The sort's pivot** (`l_randomizePivot`): `table.sort` picks the pivot of a large array from `clock()` and
  `time()`; ours is fixed, so the order it leaves equal elements in is the same everywhere.

### Mathematics

The choice (the coordinator's review, 2026-12-10): the functions that can differ by C runtime or machine are **left out of
the API**, rather than routed through a fixed implementation of ours.

- Out: `math.sin`, `math.cos`, `math.tan`, `math.asin`, `math.acos`, `math.atan`, `math.exp`, `math.log`. A mod
  script that uses the `^` operator is refused at load, naming the line: Lua computes it with the C runtime's `pow`
  (only its square is a multiplication), and it cannot be taken out of the language, so the loader reads each script's
  text, strings and comments skipped, for the operator (`mod_loader::FirstPowerOperator`, a pure function).
- Kept, because IEEE arithmetic gives them one exact result: `+ - * /`, `//` and `%` (Lua's float `%` is the C
  `fmod`, whose result is exact), `math.fmod`, `math.sqrt` (correctly rounded), `math.floor`, `math.ceil`,
  `math.abs`, `math.max`, `math.min`, `math.modf`, `math.tointeger`, `math.type`, `math.ult`, `math.huge`,
  `math.maxinteger`, `math.mininteger` and `math.pi`.
- When a stage needs angles or distances, the API gives them from the game's own functions (the same ones the game's
  logic uses), so a mod gets the game's numbers, not the C runtime's.

### Random numbers

- `sdk.random.game(n)` draws `GameRand(n)` on the synchronised stream (`GameRandomInterface` in
  `src/Common/GameRandom.h`). Only the turn and land phases may call it. In the random trace each draw shows the
  host's call site; naming the mod and its script's line there comes with the trace's next change.
- `sdk.random.local_stream(n)` draws on the game's local stream (`local` is a word of Lua's own, so it cannot name
  the function); a mod that says `affects: look` may not use it, as its draws would move what the game itself shows.
- `sdk.random.hash(key, ...)`, for anything only shown: a number from 0 to 1 that depends only on the mod, the land
  and the keys (whole numbers or texts), the same on every machine at every call (splitmix64's finaliser over the
  keys' FNV-1a, 53 bits), drawing on no stream of the game's.
- **Look only is enforced:** a mod whose `mod.txt` says `affects: look` has every call that changes play refuse,
  with one log line each (`sdk.random.game`, `sdk.random.local_stream`, `sdk.on.decide`, `sdk.on.modify`,
  `sdk.define.component`, `sdk.define.replace_mesh`, `sdk.state.set` and `remove`, the `sdk.world` commands that make,
  move, give or take things, and its `data.*` tables), so a presentation mod is presentation only, not by its word.
- A mod's draws move the game's sequence, as any change to the game would; on every machine the same mods draw the
  same numbers, so lockstep holds.

### Cost limits (2026-12-18)

A mod's work is bounded by counts, never by a clock, so a stop falls at the same instruction on every machine:
- **A turn**: a mod's calls from the end of one of its turns to the end of the next (its handlers of the turn's events,
  the game's decisions and modifiers asking it, its turn hooks) run at most `mod_loader::k_TurnBudget` instructions
  together; each call's budget is the lesser of a call's (below) and what the turn has left. A game saved part way
  through a turn (a script's save, after the game's decisions or modifiers asked a mod) keeps what each mod's turn has
  left in its side file (`turn_left <mod> <instructions>`), and every load first makes each mod's budget whole and then
  takes the file's, so a loaded game stops a mod on the same turn as the game played on (2026-12-19). A save between
  turns writes none. A load's own events (its land's beginning and its things made or gone, why `"load"`), which the
  game played on never has, are not charged to the turn; a call's own budget still bounds each.
- **The game's natives** cost instructions too, which no count sees: each class of native is charged a fixed number as
  it is called, and each item of a list a native gives (`k_NativeCosts`, `k_ListItemCost`, and by name
  `k_NativeClasses`, in `src/ModLoader/NativeCosts.h`, measured once, never changed in play). Each native's class is found as the game is
  built: a native the turn reaches with no class listed does not build. A draw on the game's random stream is charged
  as a read, and a flock made (`sdk.world.make_flock`) a thing made for each of its things (2026-12-19). A call's count is the mod's one: no call into a mod runs inside one of its own (the game's
  decisions and modifiers refuse a running mod), and a debug build asserts it at each call.
- **In play**, a call that spends a call's or the turn's budget, or runs out of memory, stops the whole mod for the rest
  of the game (below); in a stage (settings, data, control) the same refuses the mod, as any error there does.
- **The numbers** (measured 2026-12-19, the SDK bench of 15 land and save loads with every example mod on, and three
  runs of the instructions-a-millisecond test, whose median is 63 366): the turn's budget is 506 930 instructions, the
  smaller of 8 ms of that work and 20 times the heaviest turn any mod ran (the animals' herds placing a land's herds,
  217 000, so 2.3 times it); a native is charged, by its class, 1 for a read, 2 for a write, 120 for a thing made,
  2 for a reading of the land and 171 for a change to a town's stores, and 3 for each item of a list it gives (each
  class's median time a call over the loads, rounded up; the stores' over Land 5's three loads, where the bench town's change
  is steady at 2.47 to 2.84 µs a call against 0.02 µs elsewhere: most likely its emptied pile made again by each one
  added and taken away by each one removed, which a store's change may do; not traced). A class's slow loads are one-off work of its first call on a land (the land's maps made again at the
  first ground read, up to 5 µs a call averaged over the bench's 2 000), which a charge on every call would make each
  call pay again. Measured on one machine and fixed, so every machine stops a mod at the same instruction.
- **A reading of the land that asks for its fresh water** (`sdk.world.read(x, z, metres)`, 2026-12-19) is charged by
  what its search looked at, which the reading counts (`ModSdkReading::waterSquares`, `waterPieces`):
  `mod_loader::FreshWaterReadCharge` = 33 + (squares x 12 + pieces x 107) / 100, rounded up once, in place of the
  land read's 2. The numbers were fitted by least squares on the SDK bench of 2026-12-19, 15 land and save loads, the read with a 100 m search timed at its dry, lake's-edge, whole-window, bank and river-bed places on each
  land (71 rows): t = 0.508 + 0.00189 squares + 0.0169 pieces us, each place's median within 15 % of the line (the
  river bed of 208 squares and 815 pieces, 14.67 us against 14.64 fitted), at the 63.4 instructions a microsecond the
  other charges take. A read that does not ask searches only the biome's 20 m and keeps the land read's 2 (pending: the
  bench's plain row reads at points that may lie off the land, 0.021 us against the dry place's 0.465 us, so the 2 is
  to be measured again on the land's own places; since 2026-12-20 the bench's plain row reads at the first 64 of its
  scan's points that lie on the land, so its next run gives that number).

### A stopped mod, and the host's reads of a mod (2026-12-18)

- **A call** (a stage, a hook, a handler, a decision, a modifier, a load step) runs at most
  `mod_loader::k_InstructionBudget` Lua instructions, counted every 1 000 by a count hook. Past it the call is dead:
  every instruction raises again, so neither `pcall` nor a coroutine can go on. In play it stops the mod (above).
- **Memory**: a mod's Lua holds at most `mod_loader::k_MemoryCap` (64 MB); a growth past it is refused.
- **A hook that fails on its own** (an error of its own, no budget spent and no memory refused) stops alone, logged as
  a warning: the Mods tab's ⚠️, its line the reason. The mod's other hooks run on.
- **A stopped mod** (`ModLoader_StopMod`, `ModLoader_EachModStop`): none of its hooks, handlers or steps runs again,
  one log line says why (an error: the Mods tab's ⛔), what it changed before stays (nothing is rolled back), and play
  goes on as without it; its record and the marks it left stay, its saved switch is the player's to change. The stop's
  mod, reason and turn are in the state hash (but for a mod that affects only the look, which one player may run alone)
  and in the saved game's side file: a load lets every stop go first, each hook as it was before it, then takes the
  file's, so a game loaded from before a stop runs the mod and one saved after it keeps it stopped and says so. A mod
  that affects only the look has its looks let go as it stops (its plants, critters, ambiences and meshes' looks), and
  back as a load lets its stop go.
- **The host's own reads and writes of a mod's state** (its record at a save and a load) run in a protected call with
  the mod's memory cap lifted: they are the game's work, the same whoever saves, so they never stop a mod, no key of a
  record is lost to the cap, and a Lua error left there (a full stack) is logged and never ends the game. A turn hook's
  failure is graded by Lua's own status: its own error, no budget spent, a warning (⚠️, the hook stopped alone); Lua's
  out-of-memory error or a budget spent, an error (⛔). No stop has the host's work as its reason (the former "memory
  at save" one is gone).

### Order (2026-12-18)

What a mod is given never depends on the order the registry's storages were filled in, nor on the things' handles
(both differ between a game played on and the same game saved and loaded: a load hands the handles out in its own
order): the towns come by their own numbers (`sdk.world.towns`); the sent things whose walks broke (the "lost"
events), the variants' fleeing animals and the villagers they flee from (`animal_traits::FleePairs`, whose flights
may draw on the game's stream), the built abodes, the owned things, a house's residents and workers and the attached
things come in the order of their creation (`object_index::CreationKey`: the original's creation index, which a save
keeps and a load gives back, then the handle for a thing without one). Nothing a mod is given comes from the
renderer, the real clock, the frame rate or the thread count.

### Reads make no storage (2026-12-18)

The mods' reads and the critters' drawing read the registry through its const face, which never makes a component's
storage a read asks for (the non-const face makes one, which the state hash's pools would show, so a mod that only
draws could set two players' hashes apart): the street lanterns' count, `sdk.state.get`, `sdk.world.building_of`,
`sdk.world.owner_of`, `sdk.world.owned_by`, and the side file's owners when a game is saved.

### The SDK probe (2026-12-18, debug)

`--mod-sdk-probe` with `--debug`, or the debug Mods menu's SDK probe switch (off by default; it does not exist in
normal mode), logs what the mods and the SDK hold 240 frames after each land loaded (`mod_sdk_probe::k_ProbeFrame`),
so that a run over many lands (a map cycle and save loads) shows what grows from one land to the next. Reads only:
nothing of a mod's Lua runs for it.
- **Each mod** (`ModLoader_EachModProbe`): its Lua memory after two full collections (the live heap, so a slow leak
  shows to about 1 %; no mod code runs in them, as no table may have a finalizer), its Lua registry's entries (the functions the SDK keeps
  for it among them), its turn hooks (and those of every nth turn), its event handlers, its load steps, its
  record's keys, and the instructions its calls of one game turn ran together (the last turn's and the peak), counted
  in the count hook's strides of 1 000.
- **The host** (`ModScriptsInterface::Probe`): the events waiting for the mods' next step, the buildings watched until
  built, the things' info kept, the variants and their animals, the ambiences, the things the mods marked (sent,
  attached, owned (and how many the owners' index keeps), given components, made as variants, given modular models,
  drawn deeper, read through the const registry), and how many times since the land loaded the mods asked about a handle of a thing gone: an old land's
  thing has an old version, so a mod that keeps one is seen there.
- **What Lua's collector cannot see**: the resource caches' entries (meshes, textures, sounds), bgfx's live handles
  (textures, vertex and index buffers, programs, uniforms), and the mods' plants' chunks, jobs, footprint blocks and
  the critters' cells kept.
- **The meshes made and gone** (each probe after the first): one more line, "Mods: probe meshes (...)", names the
  meshes the mesh cache holds that the last probe's did not (the first 24, the rest counted) and counts the ones gone,
  so a count that grows from one load to the next says what it keeps.
- **The waterline's search at five poses** (with the natives' timings): the land read again at five places found on
  the land's own maps every 40 m (one whose search for the waterline looks up no square, the fewest, the most, the
  most pieces off the river beds, and one on a river bed), each row naming the shore's squares looked up and the pieces
  and river beds' triangles measured there (`mod_nature_land::WaterlineSearch`, which each reading returns in
  `ModSdkReading::waterSquares` and `waterPieces`), which the charge above was fitted on. Last, a send of the bench's villager
  to a goal 10 m off and to one past the farthest tree within 600 m, to show whether a send's cost (a write's) grows
  with its goal's distance.
- **The natives' timings** (`--mod-native-bench` with the probe, a measurement run only): each class of native (a
  read, a reading of the land, a write and its undoing, a thing made and let go, a list's item) timed 2 000 times
  against the land as it is, its mean microseconds a call logged ("Mods: bench"), for the cost limits' charges; it
  makes and lets go things and moves a town's stores and back, so it is never part of a check's reference. The Lua
  instructions a millisecond runs are measured by hand by the disabled test
  `ModScriptsTest.DISABLED_TheInstructionsAMillisecondOfTypicalWorkRuns`, which counts what each mod ran in its last
  turn (the probe's `lastTurnInstructions`, not the turn's budget it stops at), divides by its milliseconds and says
  which budget stopped it.

### The mod set hash

- **What:** 64-bit FNV-1a (`mod_set::Hash`) over the SDK version and the API level, then each mod every player must
  share (online role `required`) in its id's byte order: its id, its version and each of its files (path in byte order,
  then the content's hash). The load order follows from that set (the order rules, never the enabled list's order), so
  one number says "these mods, so in this order, with these files, on this SDK". With no mod to share (none, or only
  look and offline ones) it is one fixed value whatever the SDK, as games without mods are alike.
- **Where:** the game computes it at start-up and logs it; the debug Mods window and `mods_report.txt` show it.
- **Saved games:** a save made with mods loaded writes the mod set (ids, versions, the hash) and the namespaced ids of
  what the mods added into a side file next to the save, `<save>.mods`; the save itself stays the original's format.
  Loading a save whose side file names other mods is never refused: a warning panel names each mod now missing,
  off or at another version, and the load goes on ([other mods](mods.md#loading-a-save-made-with-other-mods)); loading it
  without them gives back the base kinds ([variants](game-data.md#new-kinds-are-variants)). A save made with no mod
  writes no side file, so it is byte for byte what it is today.
- **Online (later):** the lobby compares every player's mod set hash before the game starts and refuses a player whose
  hash differs, naming the mods that differ. The per-turn state hash the checks already compute
  (`OPENBLACK_STATE_HASH`) is the natural desync test then.

## Pending

- Most of it; the rows are on [the SDK's foundation page](../project/progress/sdk/foundation.md#sandbox-and-determinism).
