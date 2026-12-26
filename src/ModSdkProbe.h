/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ECS/Systems/ModScriptsInterface.h"

/// (debug, --mod-sdk-probe) What the mods, the SDK's host and the native side hold some frames after each land loaded,
/// logged so that a run over many lands shows what grows from one to the next (docs/wiki/sdk/sandbox-and-determinism.md)
namespace openblack::mod_sdk_probe
{

/// The frames after a land loaded the probe is logged at: the land's first frames' work is done by then, and a check
/// that changes land every 300 frames still reaches it
inline constexpr uint64_t k_ProbeFrame = 240;

/// What Lua's collector cannot see: the resource caches' entries (the mods' meshes and textures among them), bgfx's
/// live handles, and the mods' grass's state in the renderer
struct NativeCounts
{
	size_t meshes {0};
	size_t textures {0};
	size_t sounds {0};
	uint32_t bgfxTextures {0};
	uint32_t bgfxVertexBuffers {0};
	uint32_t bgfxDynamicVertexBuffers {0};
	uint32_t bgfxIndexBuffers {0};
	uint32_t bgfxDynamicIndexBuffers {0};
	uint32_t bgfxPrograms {0};
	uint32_t bgfxUniforms {0};
};

/// The probe's log lines, each starting "Mods: probe (<when>)": the host's, the native side's, then one a mod
[[nodiscard]] std::vector<std::string> LogLines(std::string_view when, const ecs::systems::SdkProbe& probe,
                                                const NativeCounts& native);

/// The mesh cache's ids one probe found against the last probe's, so that a count that grows from one load to the next
/// names what it keeps
struct MeshChanges
{
	std::vector<uint32_t> added;
	std::vector<uint32_t> gone;
};

/// The ids in `now` and not in `before`, and the other way round; both lists sorted
[[nodiscard]] MeshChanges ChangedMeshes(std::span<const uint32_t> before, std::span<const uint32_t> now);

/// The names one line shows of the meshes a probe found new; the rest are counted
inline constexpr size_t k_MeshNamesShown = 24;

/// "Mods: probe meshes (<when>): new since the last probe <n>: <names>; gone <m>", the names in the order given, at
/// most k_MeshNamesShown of them and "and <k> more" after
[[nodiscard]] std::string MeshesLine(std::string_view when, std::span<const std::string> addedNames, size_t gone);

} // namespace openblack::mod_sdk_probe
