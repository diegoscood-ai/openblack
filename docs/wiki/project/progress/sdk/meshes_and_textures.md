# SDK: meshes and textures

Stage (a) of the Lua SDK: a mod adds meshes, textures and animations of its own and replaces the original ones, as a
visual mod or one that changes play. The SDK's own features, not behaviours of the original, and are counted in the SDK's own part of the dashboard, in no score of the original game's; the design is
[game data](../../../sdk/game-data.md) and [the API's stage (a)](../../../sdk/api.md#a-meshes-and-textures).

**Progress: 5/16 done, 0 chosen, 0 partial, 0 inferred — 31%**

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
| A visual replacement leaves the object sizes the game logic reads at the original mesh's box | done | [replaced meshes](../../../sdk/game-data.md#replaced-meshes-visual-or-in-play); `MeshBoxProviderInterface`; the logic (its physics and the hand's pick) reads a replacement only when it brings its own collision and is loaded, else the thing's own mesh (`ecs::LogicMeshOf`, `ModScripts::LogicMesh`); tests `LogicMesh.TheLogicReadsTheModelOnlyWithItsOwnCollisionAndLoaded` and `ModScriptsService.AMeshNotImportedIsDrawnAsItsBase` (a replacement without its own collision has no logic mesh), passing in refs/story/evidence/sdk_rows_1222/test_core_20261222_004321.log ([ PASSED ] 3407 tests), a lock turn of 2026-12-22 00:43 on 8afbb3eb4f |
| A replacement that changes play gives the logic its own box, as the mesh pack does today | done | [replaced meshes](../../../sdk/game-data.md#replaced-meshes-visual-or-in-play); a full replacement with its own collision (`"own"`) is the mesh the logic reads once loaded; tests `LogicMesh.TheLogicReadsTheModelOnlyWithItsOwnCollisionAndLoaded`, `ModScriptsService.AMeshNotImportedIsDrawnAsItsBase` and `ModScriptsService.TheReplacementsAreIndexedByTheirBaseMesh` (the last full one wins and says whether the logic reads it), passing in refs/story/evidence/sdk_rows_1222/test_core_20261222_004321.log ([ PASSED ] 3407 tests), a lock turn of 2026-12-22 00:43 on 8afbb3eb4f |
| A whole mesh pack replaced as a data mod can be declared visual only | pending | [replaced meshes](../../../sdk/game-data.md#replaced-meshes-visual-or-in-play); the user's 49 MB pack |

## The import and modular models

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| A mod's `.glb` model is imported into the game's mesh form, drawn, picked and boxed by the game's own code | pending | [D15](../../../sdk/api.md#a-meshes-and-textures); cgltf, in the mod loader library; the import into the caches is on sdk/main ([the import](../../../sdk/game-data.md#the-import-as-it-is-sdk-import)), the drawing comes next |
| A mod's `.png` texture is imported at its own size and 32-bit colour | done | [D15](../../../sdk/api.md#a-meshes-and-textures); stb_image: `ModLoader_ImportImage` gives the picture's own width and height as RGBA, 8 bits a channel (the chosen difference of 2026-10-20); tests `ModImportTest.AModsSpriteIsItsPngDecoded`, `ModManifest.APngsSizeIsReadFromItsHeader`, passed in a recorded run: refs/story/evidence/sdk_rows_1222/test_core_20261222_004321.log ([ PASSED ] 3407 tests) and refs/story/evidence/sdk_rows_1222/test_mod_loader_20261222_004332.log (199 tests), a lock turn of 2026-12-22 00:43 on 8afbb3eb4f |
| A skinned `.glb` binds to the original skeleton by bone name and plays the original clips; a missing bone refuses it, naming the bone | pending | [D15](../../../sdk/api.md#a-meshes-and-textures) |
| A modular model shows one variant per slot, chosen by a mod in the turn and saved with its state | done | [D16](../../../sdk/api.md#a-meshes-and-textures); `components::ModelSlots`; `sdk.model.set_slot` in the turn, through the game (test `ModScriptsTest.AThingsChoicesOfItsModularModelAreMadeInTheTurnThroughTheGame`, passing in refs/story/evidence/sdk_rows_1222/test_mod_loader_20261222_004332.log ([ PASSED ] 199 tests)); a slot is a node whose children are its choices, and the choices make the model (tests `ModModelSlots.ASlotIsANodeWithChildrenAndItsChildrenAreItsChoices`, `ModModelSlots.TheChoicesMakeTheirModel`); the choices saved by the thing's number (test `ModStateFile.AThingsChoicesOfItsModelAreKeptByItsNumber`), passing in refs/story/evidence/sdk_rows_1222/test_core_20261222_004321.log ([ PASSED ] 3407 tests), a lock turn of 2026-12-22 00:43 on 8afbb3eb4f |
| A modular model's object shows the material a mod chose from its catalog's list | done | [D16](../../../sdk/api.md#a-meshes-and-textures); `modular_catalog.json`; `sdk.model.set_material` in the turn, a material off its catalog's list refused (test `ModScriptsTest.AThingsChoicesOfItsModularModelAreMadeInTheTurnThroughTheGame`: Roof_Celtic taken, Gold refused) and the catalog's objects and materials read (test `ModImportTest.AModularPacksCatalogGivesItsObjectsMaterialsAndTheirImages`), passing in refs/story/evidence/sdk_rows_1222/test_mod_loader_20261222_004332.log ([ PASSED ] 199 tests); an object takes the materials its catalog gives it (test `ModModelSlots.AnObjectTakesTheMaterialsItsCatalogGivesIt`), passing in refs/story/evidence/sdk_rows_1222/test_core_20261222_004321.log ([ PASSED ] 3407 tests), a lock turn of 2026-12-22 00:43 on 8afbb3eb4f |
| A replacement model maps onto the original mesh's submeshes by index, keeping its states, levels of detail and points | pending | [stage (a)](../../../sdk/api.md#a-meshes-and-textures) |
| A modular model's box and level of detail come from the whole model, unless a slot is declared in play | pending | [D16](../../../sdk/api.md#a-meshes-and-textures) |
