# The Lua SDK

> **Under construction.** The SDK is being rebuilt in stages (user, 2026-12-22). This page is its status; the other
> pages of this section describe the SDK before the rebuild and are not current. The full SDK docs and an API
> reference come with the rebuild.

## Summary

openblack's mods are going to run code, in the manner of Project Zomboid's and RimWorld's mods: a mod is a folder with
a manifest, its data files and Lua scripts, and in time a mod can change anything in the game (user, 2026-12-10,
[decisions](../project/decisions.md), CLAUDE.md Part 5). With no mod switched on, or without `ModLoader.dll`, the
game is identical, and the trains measure it.

## The original

Black & White has no mod system. Players changed its data packs, `info.dat` and the land scripts by hand ([media files
and data packs](../formats/media-files.md#the-installations-pack)). Everything in this section is openblack's own
addition, under CLAUDE.md Part 5.

## openblack

### Solid today

- **The loader and its version check:** `ModLoader.dll` (`src/ModLoader`) reads `<modsFolder>/version.txt`; a
  missing or different version reads no mod and logs one line ([the minimal mod loader](../project/mod-loader.md)).
  The game has one call site and starts the same without the library.
- **The Mods tab:** in the in-game Escape menu, only with the library loaded: each mod's picture, name, version and
  author, with a saved switch per mod.
- **Data mods:** a switched-on mod's file replaces the game's file of the same path.
- **The sandboxed Lua base:** Lua 5.4 from vcpkg in a state per mod, with only the base, string, table, utf8,
  coroutine and math libraries, and no `dofile`, `loadfile` or `load`: no file access, no clock; random numbers come
  from the game's streams ([sandbox and determinism](sandbox-and-determinism.md), not current).

### The rebuild, in stages

The user's plan of 2026-12-22. Its scope is the Serapeum Library (`serapeum_library`) and the mods below only;
removing the `animals` mod and the example mods (`examples/mods/`) is planned, not decided. Each stage closes only on
the user's word.

0. **Inventory:** what exists today.
1. **The base and the Mods UI:** the mods' loading work done in the game's own loading screen, nothing heavy in the
   middle of a game; the Mods tab made easy to use, checked with screenshots and the user's approval.
2. **The library's core:** the draw distance the grass fades by, the land's reads (ground, biome, water), the
   drawing.
3. **Flat vegetation:** the grass.
4. **3D plants.**
5. **Critters.**
6. **Terrain:** texture change and texture repetition.

Mods may break between stages; there is no compatibility code for older mods (CLAUDE.md Part 5).

## Pending

- Everything in the stages above; the SDK's rows are in [the SDK's progress pages](../project/progress/sdk/foundation.md),
  counted in their own part of the dashboard, in no score of the original game's. Each stage closes when its rows do.
