/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <limits>
#include <span>
#include <vector>

#include <glm/common.hpp>
#include <glm/vec2.hpp>

/// (openblack engine) The land's blocks near a point without a walk over every block: the blocks filed once a land by
/// the 160 m square their map position falls in, and a reach looked up in the squares around the point only. Pure
namespace openblack::blocks_in_reach
{
/// A land block's side in metres
inline constexpr float k_BlockSize = 160.0f;

class Grid
{
public:
	/// Files the blocks by their map positions (their order: the land's blocks' order)
	void Build(std::span<const glm::vec2> positions)
	{
		_cells.clear();
		_count = positions.size();
		if (positions.empty())
		{
			return;
		}
		glm::ivec2 low {std::numeric_limits<int32_t>::max()};
		glm::ivec2 high {std::numeric_limits<int32_t>::min()};
		for (const auto& position : positions)
		{
			const auto square = SquareOf(position);
			low = glm::min(low, square);
			high = glm::max(high, square);
		}
		_low = low;
		_side = high - low + glm::ivec2(1);
		_cells.assign(static_cast<size_t>(_side.x) * static_cast<size_t>(_side.y), {});
		for (size_t i = 0; i < positions.size(); ++i)
		{
			const auto square = SquareOf(positions[i]) - _low;
			_cells[static_cast<size_t>(square.x) * static_cast<size_t>(_side.y) + static_cast<size_t>(square.y)].push_back(
			    static_cast<uint32_t>(i));
		}
	}

	/// The indices of the blocks whose centre (their map position plus half a block) may be closer than `reach` to
	/// `eye`, in the blocks' own order: every block whose centre is that close is among them, so a caller that keeps
	/// its own distance test over them takes the same blocks, in the same order, as a walk over every block. A point
	/// that is not a number takes every block
	void Candidates(glm::vec2 eye, float reach, std::vector<size_t>& out) const
	{
		out.clear();
		if (_count == 0)
		{
			return;
		}
		if (!std::isfinite(eye.x) || !std::isfinite(eye.y) || !std::isfinite(reach))
		{
			for (size_t i = 0; i < _count; ++i)
			{
				out.push_back(i);
			}
			return;
		}
		// a centre within `reach` on each axis has its block's position within (eye - reach - 80, eye + reach - 80):
		// one more square either side covers the roundings
		const auto first = glm::max(SquareOf(eye - glm::vec2(reach + k_BlockSize)) - _low, glm::ivec2(0));
		const auto last = glm::min(SquareOf(eye + glm::vec2(reach + k_BlockSize)) - _low, _side - glm::ivec2(1));
		for (int32_t x = first.x; x <= last.x; ++x)
		{
			for (int32_t z = first.y; z <= last.y; ++z)
			{
				const auto& cell = _cells[static_cast<size_t>(x) * static_cast<size_t>(_side.y) + static_cast<size_t>(z)];
				out.insert(out.end(), cell.begin(), cell.end());
			}
		}
		std::ranges::sort(out);
	}

	/// How many blocks were filed (Build's)
	[[nodiscard]] size_t Count() const { return _count; }

private:
	[[nodiscard]] static glm::ivec2 SquareOf(glm::vec2 position)
	{
		// (a position that is not a number is filed in square 0: casting it to an integer would be undefined)
		const auto clamp = [](float value) {
			return std::isfinite(value) ? static_cast<int32_t>(std::clamp(std::floor(value / k_BlockSize), -1.0e6f, 1.0e6f))
			                            : 0;
		};
		return {clamp(position.x), clamp(position.y)};
	}

	glm::ivec2 _low {0};
	glm::ivec2 _side {0};
	std::vector<std::vector<uint32_t>> _cells;
	size_t _count {0};
};
} // namespace openblack::blocks_in_reach
