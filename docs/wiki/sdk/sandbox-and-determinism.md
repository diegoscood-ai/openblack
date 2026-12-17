# Sandbox and determinism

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
| **Land loaded** | after a land's script has run and before its first turn, and after a saved game is loaded | place things, read the land |
| **Turn** | each game turn, at one new step after the game's own code (`ModScripts`, after `PlaygroundRestart`, before the turn's sounds, autosave and statistics: `src/GameTurnOrder.h`) | read the world; act through the API's commands |
| **Draw** (visual mods) | each drawn frame, for the decoration layers of a mod ([vegetation](api.md#b-vegetation-and-grass)) | read only; the local random stream only |

- The definitions settle at load, before any land, so a land, a save and a replay all see one fixed table.
- The turn step is one step: the game's turn order (`k_Turn`) does not move. It is a step with no stage of the
  original (as `DebugHooks` is) and does nothing without `Locator::modScripts`.
- Within a phase, mods run in load order, and each mod's hooks in the order it registered them.
- A hook's error stops that hook for the rest of the game, with one log line; the other mods carry on. In an online
  game the same error happens on every machine, since the code and its inputs are the same.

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

### The mod set hash

- **What:** SHA-256 over the SDK version, the API level, then each loaded mod in load order: its id, its version and
  each of its files (path in byte order, then content). One number says "these mods, in this order, with these files".
- **Where:** the library computes it at start-up and reports it; the Mods page and the game log show it; with no mod
  loaded it is the empty set's hash and nothing records it.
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
