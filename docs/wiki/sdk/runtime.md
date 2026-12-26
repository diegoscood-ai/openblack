# The Lua runtime and the binding

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

Lua 5.4 and sol2 come from the vcpkg ports already in our submodule and are built into `ModLoader.dll` only. The game
never links Lua: it hands the library one versioned table of plain C host functions, and the library binds them to
Lua. Without the library, or with no Lua mod switched on, the game holds no Lua state at all.

## The original

The original has no script language for mods. Its own scripts are the land scripts (read line by line,
[map script reader](../scripts/map-script-reader.md)) and the compiled challenge program run by the LHVM
([script commands](../scripts/script-commands.md)); both stay as they are.

## openblack

### Lua 5.4 from vcpkg

- **The ports.** Our vcpkg is the git submodule at `vcpkg/` (no baseline in `vcpkg.json`, so its ports are the
  versions): `ports/lua` is **5.4.8** (features `cpp` and `tools`) and `ports/sol2` is **3.5.0**; both are listed in
  `vcpkg/versions/baseline.json`. Adding `lua` (feature `cpp`) and `sol2` to `vcpkg.json` changes nothing in the
  `vcpkg/` folder and needs no overlay port. They were in the manifest before, with the first mod system that was taken
  out on 2026-10-06 ([the minimal mod loader](../project/mod-loader.md)).
- **Feature `cpp`** builds Lua as C++, so a Lua error unwinds as a C++ exception through sol2 instead of a `longjmp`
  past destructors.
- **Why 5.4 and not another:**
  - LuaJIT is Lua 5.1, its JIT compiles floating point differently on each platform (a risk for online play), and the
    port does not support Windows on ARM.
  - Luau (port 0.700) has a good sandbox but its own language and tools; modders of the two model games know plain
    Lua.
  - 5.4 has 64-bit integers next to floats, so counts, ids and turn numbers stay exact; it is the reference
    implementation and the one sol2 is tested against most.

### Where Lua lives

`ModLoader.dll` already holds everything about mods: the folder's version, the manifests, the switches, the data
mods' folders ([the minimal mod loader](../project/mod-loader.md#the-minimal-mod-loader)). Lua goes there too.

- **The exe carries no Lua.** "No mod, no change" then holds by construction: without the library there is no Lua code
  in the process, and with it but no Lua mod switched on, no Lua state is made.
- **One seam, one version.** The game passes the library a `ModSdkHost` table of C function pointers (the host
  functions), and the library gives back an opaque handle to the running scripts, which its functions
  `ModLoader_StartScripts`, `ModLoader_ScriptModCount`, `ModLoader_RunTurn` and `ModLoader_StopScripts` take. They are
  declared in `src/ModSdk/ModSdkScripts.h`, so the build's SDK version (the hash of `src/ModSdk/`, checked by
  `mod_sdk::Check` at start-up) covers them: a library built against another table is refused with one log line, as
  today.
- **The tables are plain C**: functions taking ids, numbers and UTF-8 strings, returning status codes; no C++ type,
  no `std::` container and no exception crosses the seam. A host function is a thin wrapper over a Locator interface
  call on the game's side.
- **On the game's side**, one service owns the seam: a `ModScriptsInterface` (`src/ECS/Systems/ModScriptsInterface.h`)
  with its implementation in `src/ECS/Systems/Implementations/ModScripts.cpp`, under `LOCATOR_IMPLEMENTATIONS`,
  reached through a `Locator::modScripts` slot. It is emplaced only when the loader is active and at least one
  switched-on mod has scripts. Every turn hook asks `has_value()` first, so without it the step costs one check and
  changes nothing.
- **Order.** The loader is read where it is today (`LoadModLoader` in `src/Game.cpp`, at start-up), and the scripts
  start there: every mod's `data.lua` runs, then every mod's `control.lua`, and what it defines is kept by the service until the system that uses
  it starts (the mesh cache, the tables), so a definition always comes before any land
  ([sandbox](sandbox-and-determinism.md#when-mod-code-runs)). The service is reset just before the loader's status, and
  before the registry, since no entity reaches it while it is destroyed.

### The binding

- **The minimal host uses the Lua C API** (`lua_*`, `luaL_*`) directly: its functions are few (the log, the random
  streams, the turn hook, the stage (a) definitions), each a short C function over the host table.
- **sol2 3.5.0 is in the manifest** for what comes next: usertypes for the few handle types (an object handle, a
  vector, a kind id), declared once, with type-checked arguments and protected calls. It is header only and MIT
  licensed; it is configured with `SOL_ALL_SAFETIES_ON` and `SOL_USING_CXX_LUA` (for the `cpp` build).
- Either way every call into a mod is a protected call, so a mod's error becomes a message, not a crash; and the seam
  is plain C, so the binding can change without touching the game.

### Our Lua build

The overlay port `vcpkg-overlay-ports/lua` (the submodule's `lua` 5.4.8 port, with our changes; nothing in `vcpkg/`
changes) builds Lua:

- **static**, so it is linked into `ModLoader.dll` and no Lua library sits next to the game;
- with one header of ours forced into every Lua source file, which fixes the string hash seed and the sort's pivot
  ([fixed inside Lua](sandbox-and-determinism.md#fixed-inside-lua)).

### The mod log

Each mod's messages (its `print`, its errors, the loader's refusals) go to one log of the library's, handed to the
game through the host table and written by the game's `spdlog` logger `mods` into the game's log, one line each,
prefixed with the mod's id. Nothing else of the game's logging changes.

## Pending

- Most of it; the rows are on [the SDK's foundation page](../project/progress/sdk/foundation.md).
