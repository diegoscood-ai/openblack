/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModPlantsPass.h"

#include <cmath>

#include <algorithm>
#include <tuple>

#include <glm/geometric.hpp>

using namespace openblack::graphics;
using namespace openblack::graphics::mod_plants_pass;

namespace
{
constexpr float k_CellSize = 10.0f;
constexpr int k_Cells = 512;

constexpr uint32_t NumberOf(glm::u16vec2 cell)
{
	return (static_cast<uint32_t>(cell.x) * k_Cells) + cell.y;
}
} // namespace

std::vector<glm::u16vec2> mod_plants_pass::CellsWithin(glm::vec2 point, float distance)
{
	std::vector<std::pair<float, glm::u16vec2>> found;
	if (!(distance > 0.0f))
	{
		return {};
	}
	const int reach = static_cast<int>(std::ceil(distance / k_CellSize)) + 1;
	const int centreX = static_cast<int>(std::floor(point.x / k_CellSize));
	const int centreZ = static_cast<int>(std::floor(point.y / k_CellSize));
	for (int z = std::max(0, centreZ - reach); z <= std::min(k_Cells - 1, centreZ + reach); ++z)
	{
		for (int x = std::max(0, centreX - reach); x <= std::min(k_Cells - 1, centreX + reach); ++x)
		{
			const glm::vec2 middle((static_cast<float>(x) + 0.5f) * k_CellSize, (static_cast<float>(z) + 0.5f) * k_CellSize);
			const float d = glm::distance(middle, point);
			if (d <= distance)
			{
				found.emplace_back(d, glm::u16vec2(static_cast<uint16_t>(x), static_cast<uint16_t>(z)));
			}
		}
	}
	std::ranges::stable_sort(found, {}, [](const auto& entry) { return entry.first; });
	std::vector<glm::u16vec2> cells;
	cells.reserve(found.size());
	for (const auto& [d, cell] : found)
	{
		cells.push_back(cell);
	}
	return cells;
}

std::array<glm::vec4, 5> mod_plants_pass::MeshRowOf(const PlacedPlant& plant, float meshHeight)
{
	constexpr float k_Turn = 6.28318530718f;
	const float scale = meshHeight > 0.0f ? plant.foot.w / meshHeight : 1.0f;
	const float angle = plant.turn * k_Turn;
	const float c = std::cos(angle) * scale;
	const float s = std::sin(angle) * scale;
	// the bend shears the upright: the top, meshHeight up, moves by the bend
	const float shearX = meshHeight > 0.0f ? plant.look.z / meshHeight : 0.0f;
	const float shearZ = meshHeight > 0.0f ? plant.look.w / meshHeight : 0.0f;
	return {
	    glm::vec4(c, 0.0f, -s, 0.0f),
	    glm::vec4(shearX, scale, shearZ, 0.0f),
	    glm::vec4(s, 0.0f, c, 0.0f),
	    glm::vec4(plant.foot.x, plant.foot.y, plant.foot.z, 0.0f),
	    glm::vec4(0.0f),
	};
}

glm::vec4 mod_plants_pass::LyingOf(float turn, glm::vec2 heightsAlongX, glm::vec2 heightsAlongZ)
{
	constexpr float k_Turn = 6.28318530718f;
	const float angle = turn * k_Turn;
	return {std::cos(angle), std::sin(angle), heightsAlongX.y - heightsAlongX.x, heightsAlongZ.y - heightsAlongZ.x};
}

bool PlantCache::Update(glm::vec2 point, View view, uint64_t token, size_t mostNew,
                        const std::function<std::vector<PlacedPlant>(glm::u16vec2)>& grow)
{
	bool changed = false;
	if (token != _token || view.density != _density)
	{
		changed = !_cells.empty();
		_cells.clear();
		_token = token;
		_density = view.density;
	}
	const auto within = CellsWithin(point, view.distance);
	// the cells gone out of reach
	std::vector<uint32_t> keep;
	keep.reserve(within.size());
	for (const auto cell : within)
	{
		keep.push_back(NumberOf(cell));
	}
	std::ranges::sort(keep);
	for (auto cell = _cells.begin(); cell != _cells.end();)
	{
		if (!std::ranges::binary_search(keep, cell->first))
		{
			cell = _cells.erase(cell);
			changed = true;
		}
		else
		{
			++cell;
		}
	}
	// the cells come within it, the nearest first, a few a frame
	size_t made = 0;
	for (const auto cell : within)
	{
		if (made >= mostNew)
		{
			break;
		}
		if (_cells.contains(NumberOf(cell)))
		{
			continue;
		}
		_cells.emplace(NumberOf(cell), grow(cell));
		++made;
		changed = true;
	}
	return changed;
}

glm::vec2 mod_plants_pass::HandBend(glm::vec2 foot, float height, const HandPush& push)
{
	const glm::vec2 away = foot - push.point;
	const float distance = glm::length(away);
	if (!(push.radius > 0.0f) || !(push.strength > 0.0f) || distance >= push.radius || push.above >= k_HandBendHeight)
	{
		return glm::vec2(0.0f);
	}
	const float nearness = (1.0f - (distance / push.radius)) * (1.0f - (std::max(push.above, 0.0f) / k_HandBendHeight));
	const glm::vec2 from = distance > 1e-4f ? away / distance : glm::vec2(0.0f);
	const float speed = glm::length(push.velocity);
	const glm::vec2 along = speed > 1e-4f ? (push.velocity / speed) * std::min(speed / k_HandFullSpeed, 1.0f) : glm::vec2(0.0f);
	glm::vec2 bend = (from + along) * (nearness * push.strength * height * k_MostBend);
	const float most = height * k_MostBend;
	if (const float length = glm::length(bend); length > most)
	{
		bend *= most / length;
	}
	return bend;
}

glm::vec2 mod_plants_pass::SpringBend(glm::vec2 current, glm::vec2 target, float seconds)
{
	// a push takes a plant in a few hundredths of a second, and it stands up again in about a second
	constexpr float k_PushRate = 25.0f;
	constexpr float k_SpringRate = 4.0f;
	const float rate = glm::length(target) >= glm::length(current) ? k_PushRate : k_SpringRate;
	const glm::vec2 next = current + ((target - current) * (1.0f - std::exp(-rate * std::max(seconds, 0.0f))));
	return glm::length(next - target) < 1e-3f ? target : next;
}

void PlantCache::Bend(const HandPush& push, float seconds)
{
	std::set<uint32_t> cells = _bent;
	if (push.radius > 0.0f && push.above < k_HandBendHeight)
	{
		for (const auto cell : CellsWithin(push.point, push.radius + k_CellSize))
		{
			cells.insert(NumberOf(cell));
		}
	}
	_bent.clear();
	for (const auto number : cells)
	{
		const auto found = _cells.find(number);
		if (found == _cells.end())
		{
			continue;
		}
		bool bent = false;
		for (auto& plant : found->second)
		{
			const auto target = HandBend({plant.foot.x, plant.foot.z}, plant.foot.w, push);
			const auto next = SpringBend({plant.look.z, plant.look.w}, target, seconds);
			plant.look.z = next.x;
			plant.look.w = next.y;
			bent = bent || next != glm::vec2(0.0f);
		}
		if (bent)
		{
			_bent.insert(number);
		}
	}
}

void PlantCache::Clear()
{
	_bent.clear();
	_cells.clear();
	_token = 0;
	_density = -1.0f;
}
