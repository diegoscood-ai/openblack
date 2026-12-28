/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "GroundProbe.h"

#include <span>
#include <utility>
#include <vector>

#include <fmt/format.h>
#include <imgui.h>

#include "3D/LandIslandInterface.h"
#include "Camera/Camera.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "EngineConfig.h"
#include "Locator.h"
#include "ModLoaderStatus.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack;
namespace ground = openblack::mod_nature::ground;

namespace
{
template <typename Words>
std::string WordOf(int index, const Words& words)
{
	return index >= 0 && static_cast<size_t>(index) < words.size() ? std::string(words.at(static_cast<size_t>(index)).word)
	                                                               : std::string("-");
}
} // namespace

std::string debug::ground_probe::TextOf(const ground::GroundSample& sample, glm::vec2 point)
{
	auto text =
	    fmt::format("ground at ({:.2f}, {:.2f}){}\nheight {:.2f} m above the sea, slope {:.1f} deg, shore {:.2f}", point.x,
	                point.y, sample.onLand ? "" : ", no block", sample.height, sample.slopeDegrees, sample.shore);
	if (sample.count == 0)
	{
		return text + "\nno material drawn";
	}
	for (size_t i = 0; i < sample.count; ++i)
	{
		const auto& material = sample.materials.at(i);
		text += fmt::format("\nmaterial {} {:.1f}% {} {}", material.index, material.weight * 100.0f,
		                    WordOf(material.materialClass.biome, k_ModSdkBiomeWords),
		                    WordOf(material.materialClass.ground, k_ModSdkGroundWords));
	}
	return text + fmt::format("\nleft out {:.1f}%, clear {:.1f}%", sample.leftOut * 100.0f, sample.clear * 100.0f);
}

void debug::ground_probe::Draw()
{
	if (!Locator::config::value().showGroundProbe || !Locator::modLoader::has_value() || !Locator::terrainSystem::has_value() ||
	    !Locator::camera::has_value() || !ImGui::IsMousePosValid())
	{
		return;
	}
	const auto mouse = ImGui::GetIO().MousePos;
	const auto hit =
	    Locator::camera::value().RaycastScreenCoordToLand(glm::ivec2(static_cast<int>(mouse.x), static_cast<int>(mouse.y)));
	if (!hit.has_value())
	{
		return;
	}
	// each material's class, the mods' words for its texture as the land resolved them
	std::vector<ground::MaterialClass> classes;
	if (Locator::modScripts::has_value())
	{
		for (const auto& words : Locator::modScripts::value().MaterialWordsOfLand())
		{
			classes.push_back(
			    {.biome = static_cast<int8_t>(words.biomeWordIndex), .ground = static_cast<int8_t>(words.groundWordIndex)});
		}
	}
	// made again each frame the probe is on: it keeps nothing between frames
	const auto land = ground::GroundOfLand(Locator::terrainSystem::value(), std::move(classes));
	const glm::vec2 point(hit->x, hit->z);
	const auto text = TextOf(ground::SampleAt(land.Sources(), point), point);
	ImGui::BeginTooltip();
	ImGui::TextUnformatted(text.c_str());
	ImGui::EndTooltip();
}
