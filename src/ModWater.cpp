/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModWater.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <deque>
#include <utility>

using namespace openblack;

void mod_water::MarkRiverBeds(std::span<Cell> cells, int side, std::span<const glm::vec2> triangles, float cellSize)
{
	if (side <= 0 || !(cellSize > 0.0f) || cells.size() < static_cast<size_t>(side) * static_cast<size_t>(side))
	{
		return;
	}
	const auto cross = [](glm::vec2 a, glm::vec2 b, glm::vec2 p) {
		return ((b.x - a.x) * (p.y - a.y)) - ((b.y - a.y) * (p.x - a.x));
	};
	const auto inside = [&cross](glm::vec2 a, glm::vec2 b, glm::vec2 c, glm::vec2 p) {
		const float ab = cross(a, b, p);
		const float bc = cross(b, c, p);
		const float ca = cross(c, a, p);
		return (ab >= 0.0f && bc >= 0.0f && ca >= 0.0f) || (ab <= 0.0f && bc <= 0.0f && ca <= 0.0f);
	};
	constexpr std::array<glm::vec2, 5> k_Samples = {
	    {{0.5f, 0.5f}, {0.25f, 0.25f}, {0.75f, 0.25f}, {0.25f, 0.75f}, {0.75f, 0.75f}}};
	for (size_t t = 0; t + 2 < triangles.size(); t += 3)
	{
		const auto a = triangles[t];
		const auto b = triangles[t + 1];
		const auto c = triangles[t + 2];
		const int x0 = std::max(0, static_cast<int>(std::floor(std::min({a.x, b.x, c.x}) / cellSize)));
		const int x1 = std::min(side - 1, static_cast<int>(std::floor(std::max({a.x, b.x, c.x}) / cellSize)));
		const int z0 = std::max(0, static_cast<int>(std::floor(std::min({a.y, b.y, c.y}) / cellSize)));
		const int z1 = std::min(side - 1, static_cast<int>(std::floor(std::max({a.y, b.y, c.y}) / cellSize)));
		for (int x = x0; x <= x1; ++x)
		{
			for (int z = z0; z <= z1; ++z)
			{
				const bool over = std::ranges::any_of(k_Samples, [&](glm::vec2 sample) {
					return inside(a, b, c,
					              glm::vec2(static_cast<float>(x) + sample.x, static_cast<float>(z) + sample.y) * cellSize);
				});
				if (over)
				{
					cells[(static_cast<size_t>(x) * static_cast<size_t>(side)) + static_cast<size_t>(z)].riverBed = true;
				}
			}
		}
	}
}

std::vector<bool> mod_water::FreshWaterOf(std::span<const Cell> cells, int side, const Rules& rules)
{
	const auto count = static_cast<size_t>(side) * static_cast<size_t>(side);
	std::vector<bool> fresh(count, false);
	if (side <= 0 || cells.size() < count)
	{
		return fresh;
	}
	const auto at = [side](int x, int z) {
		return (static_cast<size_t>(x) * static_cast<size_t>(side)) + static_cast<size_t>(z);
	};
	const auto inside = [side](int x, int z) { return x >= 0 && z >= 0 && x < side && z < side; };
	const auto isLow = [&](int x, int z) { return inside(x, z) && cells[at(x, z)].onLand && cells[at(x, z)].low; };
	const auto isHigh = [&](int x, int z) { return inside(x, z) && cells[at(x, z)].onLand && !cells[at(x, z)].low; };
	constexpr std::array<std::array<int, 2>, 4> k_Sides = {{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
	// the low cells joined by their sides, each the sea's or fresh by the nearer of the two, counted in steps through
	// low cells: the sea (a low cell beside a cell off the land or the map's edge) and the fresh-water ambient types'
	// cells, the land's own mark of its lakes and streams (a marked low cell at no step, a marked cell above the water
	// at one step from each low cell beside it, so a lake marked only on its bank is fresh too); a cell as near to both
	// is the sea's, so salt water stays out (a lake joined to the sea by a channel is fresh about its marks, the
	// channel's far half the sea's); a body that reaches neither, cut off from the sea, is fresh. One fill, first in
	// first out: the sea's cells, then the marked low ones, each in the map's order; once those are taken, the low cells
	// beside the marks above the water, in the map's order, after the cells one step from the sea; every cell takes the
	// side of the first to reach it
	enum class Side : uint8_t
	{
		None,
		Sea,
		Fresh,
	};
	std::vector<Side> sides(count, Side::None);
	std::deque<size_t> queue;
	const auto opensOnTheSea = [&](int x, int z) {
		return std::ranges::any_of(k_Sides, [&](const auto& step) {
			const int nx = x + step[0];
			const int nz = z + step[1];
			return !inside(nx, nz) || !cells[at(nx, nz)].onLand;
		});
	};
	for (const auto [source, bySea] : {std::pair {Side::Sea, true}, std::pair {Side::Fresh, false}})
	{
		for (int x = 0; x < side; ++x)
		{
			for (int z = 0; z < side; ++z)
			{
				const auto index = at(x, z);
				if (!isLow(x, z) || sides[index] != Side::None)
				{
					continue;
				}
				if (bySea ? opensOnTheSea(x, z) : cells[index].freshAmbient)
				{
					sides[index] = source;
					queue.push_back(index);
				}
			}
		}
	}
	// the cells at no step: once they are taken, the next in the queue are one step on
	size_t atNoStep = queue.size();
	const auto seedFromTheBanks = [&]() {
		for (int x = 0; x < side; ++x)
		{
			for (int z = 0; z < side; ++z)
			{
				if (!cells[at(x, z)].onLand || cells[at(x, z)].low || !cells[at(x, z)].freshAmbient)
				{
					continue;
				}
				for (const auto& [dx, dz] : k_Sides)
				{
					if (isLow(x + dx, z + dz) && sides[at(x + dx, z + dz)] == Side::None)
					{
						sides[at(x + dx, z + dz)] = Side::Fresh;
						queue.push_back(at(x + dx, z + dz));
					}
				}
			}
		}
	};
	if (atNoStep == 0)
	{
		seedFromTheBanks();
	}
	while (!queue.empty())
	{
		const size_t index = queue.front();
		queue.pop_front();
		const int cx = static_cast<int>(index / static_cast<size_t>(side));
		const int cz = static_cast<int>(index % static_cast<size_t>(side));
		for (const auto& [dx, dz] : k_Sides)
		{
			const int nx = cx + dx;
			const int nz = cz + dz;
			if (isLow(nx, nz) && sides[at(nx, nz)] == Side::None)
			{
				sides[at(nx, nz)] = sides[index];
				queue.push_back(at(nx, nz));
			}
		}
		if (atNoStep > 0 && --atNoStep == 0)
		{
			seedFromTheBanks();
		}
	}
	for (int x = 0; x < side; ++x)
	{
		for (int z = 0; z < side; ++z)
		{
			fresh[at(x, z)] = isLow(x, z) && sides[at(x, z)] != Side::Sea;
		}
	}
	std::vector<int> stack;
	std::vector<int> body;
	std::vector<bool> seen(count, false);
	// the channels: low cells with higher land within the width on both sides along an axis or a diagonal
	constexpr std::array<std::array<int, 2>, 4> k_Across = {{{1, 0}, {0, 1}, {1, 1}, {1, -1}}};
	const auto landWithin = [&](int x, int z, int dx, int dz) {
		for (int i = 1; i <= rules.width; ++i)
		{
			if (isHigh(x + (dx * i), z + (dz * i)))
			{
				return true;
			}
		}
		return false;
	};
	std::vector<bool> channel(count, false);
	for (int x = 0; x < side; ++x)
	{
		for (int z = 0; z < side; ++z)
		{
			if (isLow(x, z))
			{
				channel[at(x, z)] = std::ranges::any_of(k_Across, [&](const auto& across) {
					return landWithin(x, z, across[0], across[1]) && landWithin(x, z, -across[0], -across[1]);
				});
			}
		}
	}
	// joined eight ways, a run long and narrow enough is a river
	std::ranges::fill(seen, false);
	for (int x = 0; x < side; ++x)
	{
		for (int z = 0; z < side; ++z)
		{
			if (!channel[at(x, z)] || seen[at(x, z)])
			{
				continue;
			}
			body.clear();
			stack.assign(1, static_cast<int>(at(x, z)));
			seen[at(x, z)] = true;
			std::array<int, 2> least = {x, z};
			std::array<int, 2> most = {x, z};
			while (!stack.empty())
			{
				const int index = stack.back();
				stack.pop_back();
				body.push_back(index);
				const int cx = index / side;
				const int cz = index % side;
				least[0] = std::min(least[0], cx);
				least[1] = std::min(least[1], cz);
				most[0] = std::max(most[0], cx);
				most[1] = std::max(most[1], cz);
				for (int dx = -1; dx <= 1; ++dx)
				{
					for (int dz = -1; dz <= 1; ++dz)
					{
						const int nx = cx + dx;
						const int nz = cz + dz;
						if (inside(nx, nz) && channel[at(nx, nz)] && !seen[at(nx, nz)])
						{
							seen[at(nx, nz)] = true;
							stack.push_back(static_cast<int>(at(nx, nz)));
						}
					}
				}
			}
			const int extent = std::max(most[0] - least[0], most[1] - least[1]) + 1;
			const float width = static_cast<float>(body.size()) / static_cast<float>(extent);
			if (extent >= rules.length && static_cast<float>(extent) >= rules.lengthToWidth * width)
			{
				for (const int index : body)
				{
					fresh[static_cast<size_t>(index)] = true;
				}
			}
		}
	}
	// and the cells of the river beds (a fresh-water ambient type's cell above the water is no water itself: it marks the
	// low cells beside it, above)
	for (size_t i = 0; i < count; ++i)
	{
		if (cells[i].onLand && cells[i].riverBed)
		{
			fresh[i] = true;
		}
	}
	return fresh;
}
