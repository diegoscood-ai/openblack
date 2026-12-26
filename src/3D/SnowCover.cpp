/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "SnowCover.h"

#include <cmath>

#include <algorithm>

#include <glm/geometric.hpp>

namespace openblack::snow_cover
{

namespace
{
constexpr float k_InverseCell = 0.025f;
/// A turn's time, and how much of a storm's snow settles in it
constexpr float k_Turn = 0.1f;
constexpr float k_Settles = 0.03f;
/// The bands of the grid's rows that melt together, every so often, and by how much
constexpr int32_t k_Bands = 8;
constexpr float k_MeltEvery = 0.3f;
constexpr float k_MeltBy = 2.0f;
constexpr float k_ObjectLeast = 20.0f;

size_t Index(int32_t x, int32_t z, int32_t side)
{
	return (static_cast<size_t>(z) * static_cast<size_t>(side)) + static_cast<size_t>(x);
}
} // namespace

int32_t GridSideFor(uint32_t islandCellsPerSide)
{
	// 16 map cells to a land block, 4 snow cells to it
	return std::max(static_cast<int32_t>(islandCellsPerSide / 16U) * k_CellsPerBlock, k_GridSize);
}

int32_t GridSide(size_t cells)
{
	auto side = static_cast<int32_t>(std::sqrt(static_cast<double>(cells)));
	while (static_cast<size_t>(side) * static_cast<size_t>(side) > cells)
	{
		--side;
	}
	while (static_cast<size_t>(side + 1) * static_cast<size_t>(side + 1) <= cells)
	{
		++side;
	}
	return side;
}

BlockChanges BlockChanges::ForGrid(int32_t gridSide)
{
	BlockChanges changes;
	changes.blocksPerSide = (gridSide + k_CellsPerBlock - 1) / k_CellsPerBlock;
	changes.change.assign(static_cast<size_t>(changes.blocksPerSide) * static_cast<size_t>(changes.blocksPerSide), 0.0f);
	return changes;
}

float StormSnowPerTurn(int8_t snow, float rate, float fade)
{
	const auto whole = static_cast<int32_t>(static_cast<float>(snow) * rate * fade);
	return static_cast<float>(whole) * k_Turn * k_Settles;
}

void AddStorm(std::span<float> grid, glm::vec2 centre, float innerRadius, float outerRadius, float amount,
              BlockChanges* changes)
{
	AddStorm(grid, GridSide(grid.size()), centre, innerRadius, outerRadius, amount, changes);
}

void AddStorm(std::span<float> grid, int32_t side, glm::vec2 centre, float innerRadius, float outerRadius, float amount,
              BlockChanges* changes)
{
	const auto middle = centre * k_InverseCell;
	const float inner = innerRadius * k_InverseCell;
	float outer = outerRadius * k_InverseCell;
	if (outer <= inner)
	{
		outer = inner + 0.01f;
	}
	const auto x0 = static_cast<int32_t>(middle.x - outer);
	const auto z0 = static_cast<int32_t>(middle.y - outer);
	const auto x1 = std::min(static_cast<int32_t>(middle.x + outer + 2.0f), side);
	const auto z1 = std::min(static_cast<int32_t>(middle.y + outer + 2.0f), side);
	if (x0 >= side || z0 >= side || x1 <= 0 || z1 <= 0)
	{
		return;
	}
	const float inner2 = inner * inner;
	const float outer2 = outer * outer;
	for (int32_t z = std::max(z0, 0); z < z1; ++z)
	{
		const float dz = static_cast<float>(z) - middle.y;
		for (int32_t x = std::max(x0, 0); x < x1; ++x)
		{
			const float dx = static_cast<float>(x) - middle.x;
			const float distance2 = (dx * dx) + (dz * dz);
			if (distance2 >= outer2)
			{
				continue;
			}
			// Beyond the inner radius the snow thins with the square of the distance, and turns to melting before the edge
			const float laid = distance2 > inner2 ? ((outer2 - distance2) - inner2) * (amount / (outer2 - inner2)) : amount;
			auto& depth = grid[Index(x, z, side)];
			const float before = depth;
			depth = std::clamp(depth + laid, 0.0f, k_MaxDepth);
			if (changes != nullptr)
			{
				const float delta = depth - before;
				const int32_t blockSide = changes->blocksPerSide;
				const auto block = static_cast<size_t>((z >> 2) * blockSide + (x >> 2));
				changes->change.at(block) += delta;
				if ((x & 3) == 0 && x > 0)
				{
					changes->change.at(block - 1) += delta;
					if ((z & 3) == 0 && z > 1)
					{
						changes->change.at(block - blockSide - 1) += delta;
					}
				}
				else if ((z & 3) == 0 && z > 1)
				{
					changes->change.at(block - blockSide) += delta;
				}
			}
		}
	}
}

bool Melt(std::span<float> grid, Melting& melting, float seconds, BlockChanges* changes, std::vector<glm::ivec2>* marked)
{
	return Melt(grid, GridSide(grid.size()), melting, seconds, changes, marked);
}

bool Melt(std::span<float> grid, int32_t side, Melting& melting, float seconds, BlockChanges* changes,
          std::vector<glm::ivec2>* marked)
{
	bool melted = false;
	const int32_t blocks = (side + k_CellsPerBlock - 1) / k_CellsPerBlock;
	// a band's block rows, an eighth rounded up: 4 of the original's 32
	const int32_t blockRowsPerBand = (blocks + k_Bands - 1) / k_Bands;
	const int32_t bandRows = blockRowsPerBand * k_CellsPerBlock;
	melting.clock += seconds;
	while (melting.clock > k_MeltEvery)
	{
		melting.clock -= k_MeltEvery;
		melting.band = (melting.band + 1) % k_Bands;
		const int32_t lastRow = std::min((melting.band + 1) * bandRows, side);
		for (int32_t z = melting.band * bandRows; z < lastRow; ++z)
		{
			for (int32_t x = 0; x < side; ++x)
			{
				auto& depth = grid[Index(x, z, side)];
				auto* change = changes != nullptr
				                   ? &changes->change.at(static_cast<size_t>((z >> 2) * changes->blocksPerSide + (x >> 2)))
				                   : nullptr;
				if (depth > k_MeltBy)
				{
					depth -= k_MeltBy;
					melted = true;
					if (change != nullptr)
					{
						*change -= k_MeltBy;
					}
				}
				else if (depth > 0.0f)
				{
					if (change != nullptr)
					{
						*change -= depth;
					}
					depth = 0.0f;
					melted = true;
				}
			}
		}
		if (changes != nullptr && marked != nullptr)
		{
			const int32_t firstBlockRow = melting.band * blockRowsPerBand;
			const int32_t blockRows = std::min(blockRowsPerBand, changes->blocksPerSide - firstBlockRow);
			if (blockRows > 0 || firstBlockRow == 0)
			{
				MarkChangedBlocks(*changes, firstBlockRow, std::max(blockRows, 0), *marked);
			}
		}
	}
	return melted;
}

void MarkChangedBlocks(BlockChanges& changes, int32_t firstRow, int32_t rows, std::vector<glm::ivec2>& marked)
{
	constexpr float k_Least = 96.0f;
	const int32_t blockSide = changes.blocksPerSide;
	constexpr auto k_Listed = static_cast<int32_t>(BlockChanges::k_Listed);
	if (firstRow == 0)
	{
		for (int32_t i = 0; i < changes.count; ++i)
		{
			marked.push_back(changes.places.at(static_cast<size_t>(i)));
		}
		changes.listed.fill(0.0f);
		changes.count = 0;
	}
	for (int32_t z = firstRow; z < firstRow + rows; ++z)
	{
		for (int32_t x = 0; x < blockSide; ++x)
		{
			auto& change = changes.change.at(static_cast<size_t>(z * blockSide + x));
			const float by = std::abs(change);
			if (!(by > k_Least))
			{
				continue;
			}
			const auto beaten = std::ranges::find_if(changes.listed, [by](float listed) { return by > listed; });
			if (beaten == changes.listed.end())
			{
				continue;
			}
			const auto slot = static_cast<int32_t>(beaten - changes.listed.begin());
			if (changes.count == k_Listed)
			{
				marked.push_back(changes.places.at(static_cast<size_t>(slot)));
			}
			else
			{
				std::shift_right(changes.listed.begin() + slot, changes.listed.begin() + changes.count + 1, 1);
				std::shift_right(changes.places.begin() + slot, changes.places.begin() + changes.count + 1, 1);
				++changes.count;
			}
			changes.listed.at(static_cast<size_t>(slot)) = by;
			changes.places.at(static_cast<size_t>(slot)) = {x, z};
			change = 0.0f;
		}
	}
}

float DepthAt(std::span<const float> grid, glm::vec2 xz)
{
	return DepthAt(grid, GridSide(grid.size()), xz);
}

float DepthAt(std::span<const float> grid, int32_t side, glm::vec2 xz)
{
	const auto cell = xz * k_InverseCell;
	const auto last = static_cast<float>(side - 1);
	if (cell.x < 0.0f || cell.x >= last || cell.y < 0.0f || cell.y >= last)
	{
		return 0.0f;
	}
	const auto x = static_cast<int32_t>(cell.x);
	const auto z = static_cast<int32_t>(cell.y);
	const float wx = cell.x - static_cast<float>(x);
	const float wz = cell.y - static_cast<float>(z);
	const float d00 = grid[Index(x, z, side)];
	const float d10 = grid[Index(x + 1, z, side)];
	const float d01 = grid[Index(x, z + 1, side)];
	const float d11 = grid[Index(x + 1, z + 1, side)];
	const float near = d00 + ((d10 - d00) * wx);
	const float far = d01 + ((d11 - d01) * wx);
	return near + ((far - near) * wz);
}

int8_t GridByte(float depth)
{
	return static_cast<int8_t>(std::clamp(static_cast<int32_t>(depth * 0.5f), -128, 127));
}

int32_t ObjectLevel(float depth, int32_t rate, int32_t cap)
{
	const auto beyond = static_cast<int32_t>(std::max(depth - k_ObjectLeast, 0.0f));
	return std::min((beyond * rate) >> 8, cap);
}

int32_t BrokenModelLevel(float depth)
{
	// the depth cut towards zero first, then less 20
	return std::clamp(static_cast<int32_t>(depth) - static_cast<int32_t>(k_ObjectLeast), 0, 255);
}

glm::vec2 ObjectUv(glm::vec3 meshPosition, glm::vec3 meshNormal)
{
	// each step a float, the whole parts cut towards zero
	const auto whole = [](float value) { return static_cast<float>(static_cast<int32_t>(value)); };
	const float a = (meshPosition.y * 0.3f + meshPosition.z) + 20.0f;
	const float b = meshPosition.z * 0.1f + meshPosition.x;
	const float u = b - (whole(b) + 2.5f);
	const float v = a - (whole(a) + 2.5f);
	return {(u - whole(u)) * 0.2f + meshNormal.y, (v - whole(v)) * 0.2f + meshNormal.x};
}

glm::vec3 MorphingObjectNormal(const glm::mat3& axes, glm::vec3 meshNormal)
{
	return meshNormal.x * glm::normalize(axes[0]) + meshNormal.y * glm::normalize(axes[1]) +
	       meshNormal.z * glm::normalize(axes[2]);
}

int32_t ObjectThreshold(int32_t level)
{
	const auto clamped = std::clamp(level, 0, 255);
	return std::max(250 - clamped, 0);
}

int32_t LandLevel(float depth, uint8_t noise)
{
	const auto whole = static_cast<int32_t>(depth);
	return std::clamp((whole - static_cast<int32_t>(noise)) >> 3, 0, 16);
}

uint8_t LandWhite(uint8_t noise)
{
	return static_cast<uint8_t>((((noise >> 2) + (noise >> 1)) & 1) + 14);
}

} // namespace openblack::snow_cover
