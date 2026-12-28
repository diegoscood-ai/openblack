# Mod shaders: the Serapeum Library's shaders

> **Being rebuilt, not current.** The SDK is being rebuilt in stages (user, 2026-12-22); this page describes it
> before the rebuild. The status is on [the SDK's page](README.md).

## Summary

Every mod's shaders live in the Serapeum Library, `serapeum_library`, in its `shaders/` folder. The game embeds none of them, and a mod never edits a
base shader; a mod that draws something of its own adds its shader there (the user's rule, 2026-12-16). Without
mods nothing changes: the game never made these programs before a mod asked, and it doesn't now.

## The original

The original has no mods and no shaders of this kind (Direct3D 7 fixed function).

## openblack

### Where they live

- The sources are in `examples/mods/serapeum_library/shaders/*.sc` (the grass, `vs_grass` and
  `fs_grass`, and the retextured land's `fs_terrain_detail`, with `nature_sway.sh` and `nature_distance.sh`, which only
  they use; the plants' and critters' shaders were taken out on 2026-12-23). They include the base shaders' headers
  (`haze.sh`, `land_light.sh`, `model_light.sh`, `land_altitude.sh`, `argb_colour.sh`, `snow.sh`, `sea_plane.sh`)
  from `assets/shaders` by the include path, read only: no copies, so the mods are lit exactly as the land and the
  models are. The grass reads the habitat map through the habitat mod's own include, `habitat_at.sh`
  (`examples/mods/habitat/shaders`, also on the include path: [habitat](habitat.md#for-shaders)); an edit to any
  file they include, the base's or the habitat's, rebuilds them.
- The game's build (`src/CMakeLists.txt`, target `serapeum_library_shaders`) compiles them with the base's varyings for every
  backend the base shaders are built for, into `<build>/mods/serapeum_library/shaders/<profile>/<name>.sc.bin`. The
  profiles are `glsl`, `essl`, `spirv`, `dx10` and `dx11` on Windows. Next to them it writes `version.txt`, the
  version they were built for (the version rule, below). A base header's change rebuilds them.

### Installing it

- The build writes only the compiled shaders, into `<build>/mods/serapeum_library/shaders/`: one folder per profile and
  `version.txt`.
- The mod's other files (`mod.txt`, `settings.lua`, `scripts/`, `README.md`, `text/`, `preview.png`) come from
  `examples/mods/serapeum_library`.
- To install, copy `examples/mods/serapeum_library` to `Mods/serapeum_library`, then copy the build's `mods/serapeum_library/shaders/` over its
  `shaders/`. The `.sc` sources may stay; the game reads only `<profile>/*.sc.bin` and `version.txt`. `shaders/` is a
  known name at a mod's root ([a mod's folder](mods.md#a-mods-folder-d14)).
- Install it from the same build as the exe. The game reads the folder of the running Serapeum Library
  (`Mods/<its folder>/shaders`), once per run.

### Adding a shader

A new shader is drawn by a pass in the engine's mod code: Lua scripts don't submit draws. So a new shader comes with a
game change:

1. Put the sources in `examples/mods/serapeum_library/shaders/`, named `vs_<name>.sc` and `fs_<name>.sc`. The build picks up
   every `vs_*.sc` and `fs_*.sc` there at its next configure. Shared code goes in a `.sh` beside them. The base's
   headers are included read only: never copy or edit one.
2. Use only the varyings in the base's `assets/shaders/varying.def.sc`. A new varying is a change to the base's files,
   made as a game change of its own, never by a mod.
3. Add the program to `k_OnDemandShaders` (`src/Graphics/ShaderManager.cpp`), after the existing ones. Add its entry to
   `k_ModSdkShaderPrograms` (`src/ModSdk/ModSdkShaders.h`): its shaders, the uniforms the game sets, the samplers by
   stage, and its vertex and instance inputs.
4. The pass asks for it with `ShaderManager::LoadOnDemand("<Name>")`, and draws nothing when that returns null. If the
   pass draws in play, make it with the land too (`Renderer::PrepareModGrass` does so for the grass), so
   its first frame reads no file.

### The version rule

- The SDK version is the hash of the SDK-facing headers in `src/ModSdk` (`CMakeModules/GenerateModSdkVersion.cmake`).
  `ModSdkShaders.h` is one of them, so any change to what the game gives a mod shader changes it.
- `version.txt` holds the mods' shaders' version: a hash of the SDK version
  and of every base shader file the mods' shaders reach through their includes, followed from header to header, plus
  the varyings (`assets/shaders/varying.def.sc`). Today that is `argb_colour.sh`, `haze.sh`, `land_altitude.sh`,
  `land_light.sh`, `model_light.sh`, `sea_plane.sh`, `snow.sh`, `vs_object.sc` and the varyings. bgfx's own headers
  aren't followed.
- The game compiles the same value (`k_ModShadersVersion`, written by the same script). So a Serapeum Library's shaders built
  against other base headers, as well as one of another SDK, is refused until it is installed again from the new
  build. A base header no mod shader includes changes nothing.
- The script's test (`test/cmake/TestModShadersVersion.cmake`, a ctest of its own) checks it on made-up files.

### How they load

- The mods' passes ask for their program by name (`ShaderManager::LoadOnDemand("Grass")`, `"TerrainDetail"`).
- The first ask reads the shaders from the Serapeum Library's builds for the running backend (`mod_shaders::ProfileOf`), and
  the samplers from their Vulkan build, as the embedded shaders' are read. The base's `fs_object` stays embedded.
- **Refusals:** each gives one log line, and the pass draws nothing (it returns on a missing program); it never
  crashes.
  - the Serapeum Library isn't running;
  - its `version.txt` names another version: another SDK, or other base shader headers
    (`mod_shaders::VersionMatches`);
  - a file is missing.
- The mods that draw with them (`grass`, the retexture mod) require `serapeum_library`, the library the Mods tab lists them under.

### Identical without mods

- The four programs were made only on demand before (`k_OnDemandShaders`, after every base program), so taking their
  shaders out of the exe moves no base program's bgfx handle.
- The embedded table only creates a shader when a program asks for it. Removing six of its entries therefore changes
  nothing the game makes without mods.

### What the game gives them

`src/ModSdk/ModSdkShaders.h` lists each program with its shaders, the uniforms the game sets, the samplers it binds
and the vertex and instance inputs. It is an SDK-facing header, so its hash is part of the SDK version: a change to
what the game gives a mod shader changes the version, and the Serapeum Library's shaders built against another one do not
activate.

## Pending

- Installing the Serapeum Library's shaders stays manual on purpose: the deploy never writes the user's `bin\Mods`, so the
  build's `mods/serapeum_library/shaders/` is copied there by hand at each landing (Installing it, above).
