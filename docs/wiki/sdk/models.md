# Models: a mod's model in place of one of the original's meshes

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

A mod replaces one mesh of `AllMeshes.g3d` with a `.glb` of its own: `sdk.define.replace_mesh(base, "assets/<name>",
collision)`, and from the Serapeum Library `serapeum_library.models.replace{...}` (to come). The model is checked
against the original before it is used. Each finding is a line in the mod's log, so it shows in the Mods tab's debug
panel and in `mods_report.txt`. An error refuses that one replacement, and the original goes on drawing. Status: the
checks and the physics part are built; the cache, the far-draw choice and the library's module are to come.

## The original

The original draws its meshes from `AllMeshes.g3d` only. A mesh's physics is its submeshes flagged as physics, or its
first level of detail when it has none.

## openblack

### Declaring a replacement

- `sdk.define.replace_mesh(base, "assets/<name>"[, collision])` in `data.lua`, with `base` the original mesh's name
  (the game's mesh names, `BuildingCelticHouse`). `collision` is either:
  - `"original"` (the default, taken on 2026-12-17 until the user decides): the mesh keeps
    the original's collision, so the replacement changes the look only and may be in an `online: client` mod;
  - `"own"`: the model's physics part (`BW_phys`) is its collision. That changes play, so the mod is a play mod: green,
    and in the online mod set every player must share. The user's own models will mostly be `"own"`, each with a
    collision mesh of its own.
- The model's parts follow the modders' rule: `BW_sNN_pMM` is part MM of the original's submesh NN, `BW_phys` (or
  `BW_sNN_phys`) the physics part, and `BW_sNN_bBBB` a joint for the original's bone BBB (`mod_model::PartNameOf`,
  `BoneOfJoint`). A physics part is flagged as the mesh's physics and is not drawn (`mod_model::ToL3D`).

### The checks (`mod_model::Check`, pure and tested)

Errors refuse the replacement:
- a part not named by the rule;
- a part of a submesh the original lacks;
- with `"own"`: no physics part, or a physics part with no triangles or not closed (an edge only one triangle has,
  its vertices taken by their positions, `OpenEdges`);
- a picture that is missing, or whose side is not a power of two from 64 to 4096.

Warnings only say it:
- more than 4 times the original's triangles;
- a joint that names no bone of the original's (its vertices go to the first bone, as before);
- more than twice the original's size along an axis.

The lines are `<mod>:assets/<name>: error: ...` and `... warning: ...` (`mod_log::SeverityOf`).

"A part of a submesh the original lacks" is a replacement's rule only. New buildings are not replacements: they will
come through the library's buildings module, not `models.replace`, and these checks do not apply to them.

### Own collision

With `collision = "own"`, the game's logic follows the model where it meets it: the physics strikes it by its
`BW_phys` part (`DynamicsSystem::ShapeMeshOf`), and the hand picks it by its own triangles and box (the hand's pick,
`HandPlacement`). Both go through one rule, `ecs::LogicMeshId` (`ModScriptsInterface::LogicMesh`): the model of the
last full replacement of the thing's mesh, when its collision is its own and it is in the mesh cache; the thing's own
mesh otherwise. The thing's Mesh component keeps the original's id, for its saves, its type and its info. Without mods,
or with only `"original"` replacements, every reader gets the mesh it had. This is a play change, so a mod with an
`"own"` replacement is a play mod.

The meshes' boxes need nothing: the boxes a thrown thing meets are made from each mesh's own triangles, and the only
other reader of a mesh's file boxes is the football pitch's own mesh.

### Far off, the original

At detail level 6 (the default), a replaced model past the high band is drawn as the original's mesh (the user's
choice of 2026-12-17): `mesh_detail::FarDrawnMesh` sets the row's drawn mesh in the distance bands
(`Renderer::BuildRowDetail`), and the instanced draw draws those rows in runs of their own with the original
(`mesh_detail::RowInRun`), the near ones with the replacement. It is drawing only: the logic reads what it read (the
original, or the model with its own collision). Below level 6, or with the bands switched off, the replacement is drawn
at every distance.

### The load step

Every mod mesh (a replacement, a variant's, a 3D plant's), and never an original mesh, is made lighter to draw as it
loads (`mod_model::Optimise`, pure and tested):
- its vertices equal in every field (position, texture coordinate, normal, joints and share, bit for bit) become one;
- its triangles are ordered for the vertex cache (a cache of 32, each vertex scored by its place in it and its
  triangles left), each keeping its corners' order, so its winding;
- its vertices are numbered in the order the triangles first use them.

The same model always gives the same mesh.

### Pending

- Later, with the user's first real model: a replacement's footprint, the ground picture printed into the land under
  a building. It stays the original's for now. It would come either from a picture node the model gives (`BW_print`)
  or from the original's picture fitted to the outline of the model's `BW_phys` part on the ground.

- The game's logic keeps the original mesh: its physics, the hand's picking, the footprints and the boxes read the
  thing's own mesh (its Mesh component), and only the drawing takes the mod's (`ModScripts::DrawnMesh`). So a
  replacement with the original's collision changes the look only, and `replace_mesh` is a look call: an
  `affects: look` mod may make it, and only `"own"` is refused there. `"own"` collision is declared and checked, but
  the physics does not yet take the model's `BW_phys` part. That is next (the bodies' shapes from the mod's mesh for a
  replacement with its own collision), a play change measured on its own.
- A cache on disk of the made meshes, by the glb's SHA-1. It is left out for now: the import's cost is the glb's
  reading and its pictures' decoding, which a cache of the mesh alone would not save, and the load step costs little
  beside them.
- (closed 2026-12-17) The vertex-fetch palette's batches of boned models plan with the replacement as every other way
  draws it (`mesh_detail::RangeMeshOf`), and draw a replaced model's far rows as the original; the animal variants were
  never touched by this (their ranges are their own model's).
- `serapeum_library.models` (`models.replace{ mesh, model, collision }`).
