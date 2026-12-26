/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModSdkProbe.h"

#include <algorithm>
#include <format>
#include <iterator>

std::vector<std::string> openblack::mod_sdk_probe::LogLines(std::string_view when, const ecs::systems::SdkProbe& probe,
                                                            const NativeCounts& native)
{
	std::vector<std::string> lines;
	lines.push_back(
	    std::format("Mods: probe ({}): host: events queued {}, unbuilt watched {}, things' info {}, variants {} "
	                "({} animals), ambiences {}; marks: sent {}, attached {}, owned {} ({} indexed), components {}, "
	                "variants {}, model slots {}, drawn deeper {}; handles of things gone asked {}",
	                when, probe.queuedEvents, probe.unbuilt, probe.thingInfo, probe.variants, probe.variantAnimals,
	                probe.ambiences, probe.sent, probe.attached, probe.owned, probe.ownedIndexed, probe.states,
	                probe.variantThings, probe.modelSlots, probe.drawnDeeper, probe.deadThingAsks));
	lines.push_back(std::format("Mods: probe ({}): native: meshes {}, textures {}, sounds {}; bgfx: textures {}, vertex "
	                            "buffers {} (dynamic {}), index buffers {} (dynamic {}), programs {}, uniforms {}",
	                            when, native.meshes, native.textures, native.sounds, native.bgfxTextures,
	                            native.bgfxVertexBuffers, native.bgfxDynamicVertexBuffers, native.bgfxIndexBuffers,
	                            native.bgfxDynamicIndexBuffers, native.bgfxPrograms, native.bgfxUniforms));
	for (const auto& [mod, held] : probe.mods)
	{
		lines.push_back(std::format("Mods: probe ({}): {}: Lua {:.1f} KiB, registry {}, turn hooks {} ({} every nth), "
		                            "event handlers {}, load steps {}, record keys {}, turn instructions {} (peak {})",
		                            when, mod, held.luaKiB, held.registryEntries, held.turnHooks, held.nthTurnHooks,
		                            held.eventHooks, held.loadSteps, held.recordKeys, held.lastTurnInstructions,
		                            held.peakTurnInstructions));
	}
	return lines;
}

openblack::mod_sdk_probe::MeshChanges openblack::mod_sdk_probe::ChangedMeshes(std::span<const uint32_t> before,
                                                                              std::span<const uint32_t> now)
{
	MeshChanges changes;
	std::ranges::set_difference(now, before, std::back_inserter(changes.added));
	std::ranges::set_difference(before, now, std::back_inserter(changes.gone));
	return changes;
}

std::string openblack::mod_sdk_probe::MeshesLine(std::string_view when, std::span<const std::string> addedNames, size_t gone)
{
	auto line = std::format("Mods: probe meshes ({}): new since the last probe {}", when, addedNames.size());
	const auto shown = std::min(addedNames.size(), k_MeshNamesShown);
	for (size_t i = 0; i < shown; ++i)
	{
		line += std::format("{}{}", i == 0 ? ": " : ", ", addedNames[i]);
	}
	if (addedNames.size() > shown)
	{
		line += std::format(" and {} more", addedNames.size() - shown);
	}
	line += std::format("; gone {}", gone);
	return line;
}
