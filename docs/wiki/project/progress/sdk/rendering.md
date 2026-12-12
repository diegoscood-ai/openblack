# SDK: rendering assets

The Lua SDK's rendering assets beyond the original's (D20): terrain textures, larger and scaled ones, and material
maps. The SDK's own features, not behaviours of the original, and are counted in the SDK's own part of the dashboard, in no score of the original game's; the design is
[rendering assets](../../../sdk/game-data.md#rendering-assets-beyond-the-originals-d20). The engine work is the SDK's only, off and
absent without a mod.

These capabilities are the framework mod `render_plus` (and `terrain_plus` for the land's texture set): a content mod
requires them, and without them the exe takes the original's paths only ([framework mods](../../../sdk/mods.md#framework-mods-d21)).

**Progress: 0/10 done, 0 chosen, 0 partial, 0 inferred — 0%**

## Under the framework mods render_plus and terrain_plus

| Behaviour | Status | Where / notes |
|-----------|--------|---------------|
| Switching `render_plus` or `terrain_plus` on writes one log line naming it, and the capabilities are unreachable before | pending | [framework mods](../../../sdk/mods.md#framework-mods-d21) |
| A mod replaces the land's texture set | pending | [D20](../../../sdk/game-data.md#rendering-assets-beyond-the-originals-d20) |
| A mod's terrain textures may be larger than the original's, of any size | pending | [D20](../../../sdk/game-data.md#rendering-assets-beyond-the-originals-d20) |
| A mod may bring the original terrain textures scaled by 2 or 4 | pending | [D20](../../../sdk/game-data.md#rendering-assets-beyond-the-originals-d20) |
| A mod's normal maps light its meshes and the terrain | pending | [D20](../../../sdk/game-data.md#rendering-assets-beyond-the-originals-d20); a shader variant made only with a map |
| A mod's specular maps give its meshes and the terrain their shine | pending | [D20](../../../sdk/game-data.md#rendering-assets-beyond-the-originals-d20) |
| A mod's height maps give parallax or displacement in the drawing only | pending | [D20](../../../sdk/game-data.md#rendering-assets-beyond-the-originals-d20) |
| A mod that changes the land's real altitude does it through the land's data, as a mod that changes play | pending | [D20](../../../sdk/game-data.md#rendering-assets-beyond-the-originals-d20) |
| The maps are read from PNG files | pending | [D15](../../../sdk/game-data.md#models-on-an-original-skeleton-or-with-their-own-d15); DDS or BC later |
| With no mod, the original's shaders and passes run unchanged, every shot pixel for pixel the same | pending | [no mod, no change](../../../sdk/testing.md#no-mod-no-change) |
