# SDK: meshes and textures

Stage (a) of the Lua SDK: a mod adds meshes, textures and animations of its own and replaces the original ones, as a
visual mod or one that changes play. The SDK's own features, not behaviours of the original, and are counted in the SDK's own part of the dashboard, in no score of the original game's; the design is
[game data](../../../sdk/game-data.md) and [the API's stage (a)](../../../sdk/api.md#a-meshes-and-textures).

**Progress: 0/16 done, 0 chosen, 0 partial, 0 inferred — 0%**

## New assets

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod's meshes load into the mesh cache under ids of its own, named by their path in the mod | pending | [the resource caches and ids](../../../sdk/game-data.md#the-resource-caches-and-ids); `L3DLoader` |
| A mod's textures load into the texture cache under ids of its own, keeping their colour depth and size | pending | [the resource caches and ids](../../../sdk/game-data.md#the-resource-caches-and-ids); the 2026-10-20 chosen difference |
| A mod's animations load into the animation cache for its variants | pending | [the resource caches and ids](../../../sdk/game-data.md#the-resource-caches-and-ids); `AnimationManager` |
| With no mod, the caches read the same files in the same order | pending | [no mod, no change](../../../sdk/testing.md#no-mod-no-change) |

## Replacing the original's

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod replaces one mesh of the mesh pack by its name, every user of it drawing the mod's | pending | [replaced meshes](../../../sdk/game-data.md#replaced-meshes-visual-or-in-play); `MeshId` names of `src/3D/AllMeshes.h` |
| A mod replaces one texture of the mesh pack | pending | [the resource caches and ids](../../../sdk/game-data.md#the-resource-caches-and-ids) |
| A visual replacement leaves the object sizes the game logic reads at the original mesh's box | pending | [replaced meshes](../../../sdk/game-data.md#replaced-meshes-visual-or-in-play); `MeshBoxProviderInterface` |
| A replacement that changes play gives the logic its own box, as the mesh pack does today | pending | [replaced meshes](../../../sdk/game-data.md#replaced-meshes-visual-or-in-play) |
| A whole mesh pack replaced as a data mod can be declared visual only | pending | [replaced meshes](../../../sdk/game-data.md#replaced-meshes-visual-or-in-play); the user's 49 MB pack |

## The import and modular models

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod's `.glb` model is imported into the game's mesh form, drawn, picked and boxed by the game's own code | pending | [D15](../../../sdk/api.md#a-meshes-and-textures); cgltf, in the mod loader library; the import into the caches is on sdk/main ([the import](../../../sdk/game-data.md#the-import-as-it-is-sdk-import)), the drawing comes next |
| A mod's `.png` texture is imported at its own size and 32-bit colour | pending | [D15](../../../sdk/api.md#a-meshes-and-textures); stb_image |
| A skinned `.glb` binds to the original skeleton by bone name and plays the original clips; a missing bone refuses it, naming the bone | pending | [D15](../../../sdk/api.md#a-meshes-and-textures) |
| A modular model shows one variant per slot, chosen by a mod in the turn and saved with its state | pending | [D16](../../../sdk/api.md#a-meshes-and-textures); `components::ModelSlots` |
| A modular model's object shows the material a mod chose from its catalog's list | pending | [D16](../../../sdk/api.md#a-meshes-and-textures); `modular_catalog.json` |
| A replacement model maps onto the original mesh's submeshes by index, keeping its states, levels of detail and points | pending | [stage (a)](../../../sdk/api.md#a-meshes-and-textures) |
| A modular model's box and level of detail come from the whole model, unless a slot is declared in play | pending | [D16](../../../sdk/api.md#a-meshes-and-textures) |
