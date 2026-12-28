# Mods online: each mod's role and the mod set check at join (D28)

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

**Status: design approved by the coordinator (2026-12-11), with online play open (CLAUDE.md Part 4). Built (sdk-online-roles):
the manifest key and its defaults, the refusals, the role on the Mods page and the example mods' roles; the set hash
over the `required` mods follows, on the online pure rules' SHA-256.** This page decides:

- each mod's **online role** in its manifest: `required`, `client` or `offline`, for code mods and data mods alike;
- the **mod set check** the engine makes when a player joins a game: what must match, what may differ, and what the
  player is told;
- later, the **download of a host's mods** on join, in the manner of Project Zomboid's servers (the user's plan).

(The coordinator named this D19; D19 is already the world queries' decision, so this page takes the next free number,
D28.)

## The original

The original's network game compares its version and its land's data across the players, and has no mods
([online](../online/README.md)).

## openblack

### The roles

A mod gives `online: required` (or `client`, `offline`), a line of its `mod.txt`, the one manifest of code mods and
data mods alike.

| Role | Meaning |
|---|---|
| `required` | Changes the game. Every player of an online game must run it, at the same version, with the same files, in the same load order and with the same `play` settings. |
| `client` | Only this machine's look, sound or interface. The other players need not have it; it is in no hash, unless a `required` mod requires it (then it is shared with that mod). |
| `offline` | Works in a game of one player only (a cheat, a test, a tool). Switched off for an online game. |

**The default is `required`, and `client` is only for what is proven not to touch play.**

- A code mod (a `settings.lua`, a `data.lua` or a `control.lua`) is `required` unless it says `client` or `offline`.
  It may say `client` only with `affects: look`; `client` with `affects: play`, or with no `affects` line (which is
  `play`), refuses the mod, with one line: `it says online client, but it changes play (affects: play, or no affects
  line)` (`mod_loader::RoleRefusal`).
- A data mod (only `replace/`) is `required` by default. **A replaced mesh is not visual only:**
  the user's AllMeshesHD pack stops 25 of Land 1's trees being created, its bigger meshes failing their placement
  (CLAUDE.md Part 2), and any game data (`info.dat`, the lands, the scripts, the meshes) can change play the same way. A
  mod, a code mod too, may say `client` only when every file under its `replace/` is of the kinds that cannot touch
  play, by its extension (case ignored): pictures (`.png`, `.bmp`, `.tga`, `.jpg`, `.jpeg`, `.dds`) and sounds
  (`.wav`, `.mp3`, `.ogg`, `.sad`), and a land's painted habitat (`.habitat`), which only the grass, a presentation
  mod, reads: if any game-state system ever reads `.habitat`, it stops being look-only (`mod_loader::CannotTouchPlay`). The loader checks it: a `client` mod replacing any
  other file is refused, with one log line naming the first such file.
- **No run-time gate** (the user's, 2026-12-15): what is checked is the manifest and the `replace/` files; a `client`
  mod's scripts get every SDK call ([what is built when](#what-is-built-when)).
- The example mods: `serapeum_library` and `template` say `client` (code mods with `affects: look`); the examples that make
  things are `required`; `example_building_upgrade` (a replaced mesh) is `required`.

### The mod set hash, by role

The mod set hash ([sandbox](sandbox-and-determinism.md#the-mod-set-hash)) counts only the `required` mods: the SDK
version, the API level, then each `required` mod in load order (its id, its version, each of its files), then its
`play` settings' values. A `client` mod is left out, so adding grass never makes a game "another mod set"; but a
`client` mod that a `required` mod requires (and those it requires) is counted with it, since the `required` mod reads
it (a placing mod that reads the habitat, `sdk.habitat.at`, makes the habitat shared). The saves'
side file keeps the whole list of mods running, all roles (as now), and the load's question keeps comparing all of
them, since a save is one player's.

### The check at join

When a player joins, the host sends its required set: for each `required` mod in load order, its id, its version, the
hash of its files and its `play` settings, and the set's hash. The joining player's engine compares:

1. **Equal hashes:** the player joins. Its `client` mods stay on; its `offline` mods are switched off for this game.
2. **A difference:** the engine names each one, mod by mod: missing here, at another version (`animals 1.0
   here, 1.1 at the host`), with other files (the same version, other content), in another order, a `play` setting
   with another value, or a `required` mod here that the host does not run.
   - With the download (below) built, the player is offered it.
   - Until then, the fallback: the join is refused with a panel listing the differences. When they are only mods the
     player has but has off, or has on but the host does not run, the panel offers to start again with the host's set
     (the mods start before any land, so the switch takes a restart of the mods' scripts, as a start does); otherwise
     only Cancel.

The host makes the same check of each player before the game starts, so a lobby shows who differs. The per-turn
mods' state hash (D25) then finds a desync in play.

### Later: the host's mods downloaded on join

The user's plan, in the manner of Project Zomboid's servers.

- **What:** the `required` mods the player lacks or has at another version or with other files. Nothing else: never a
  `client` or `offline` mod, never the host's settings files.
- **Where:** a cache of its own per server, keyed by the files' hashes: `Mods/_servers/<server>/<mod>@<hash>/`. It never
  writes over the player's own `Mods` folder, and the player's own copy of a mod stays as it is.
- **Used:** for that game, the host's version of each `required` mod, from the cache, in the host's load order; the
  player's own `client` mods with it. Back in a game of one player, the player's own mods again.
- **Safe:** mod content only, under the same rules as the player's own mods: scripts run in the sandboxed Lua, and no
  executable or library (`.exe`, `.dll`, `.so`, `.dylib`) is taken, nor any file outside a mod's folder layout
  ([D14](mods.md#a-mods-folder-d14)); a
  limit on each mod's size and on the whole download; every file checked against the hash the host sent.
- **Asked first:** before any download, the player is shown the mods, their sizes and the server's name, and chooses
  to download or cancel.
- The cache is cleared per server from the Mods page; a mod whose hash is in the cache is not downloaded again.

### What is built when

- Now (one car): the manifest key in `mod.txt` and its defaults; the refusals (`client` with `affects: play`, a
  `client` mod replacing other than pictures, sounds and painted habitats); the Mods page showing each
  mod's role; the role given to the example mods; and the set hash over the `required` mods only, with its tests.
- With online play: the `offline` switch, the join check and its fallback panel.
  **No sandbox gate for the `client` role (the user's, 2026-12-15):** the manifest is checked (`affects`, the
  `replace/` files), but a `client` mod's scripts get every SDK call, and no run-time refusal of writing calls is planned.
  When servers come, the host controls it by its settings (an allowlist of client mods, or the server's mods only).
  The `online:` role stays the only declaration; no other manifest key is added for it.
- The Mods tab's panel says a mod's role as a line of its own, only when its mod.txt has an `online` line (the
  user's, 2026-12-17; the earlier coloured marks are gone: [the Mods tab](mods.md#the-mods-tab)).
- Then: the download into the per-server cache.

## Pending

- The "now" part, as one car; the online parts with network play.
