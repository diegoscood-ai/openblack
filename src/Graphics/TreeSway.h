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

#include <array>
#include <optional>

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

/// The trees' sway in the wind, worked out on the GPU (docs/wiki/world/trees.md, bit for bit the CPU's): an
/// upright tree's row keeps its up axis unswayed, (0, scale y, 0), and names its wind slot in the third column's w (its
/// "lane": the slot + 1, 0 for none); the object shader leans it, x 0 and z scale y x the slot's lean, as the CPU did.
/// A CPU reader of such a row that needs its drawn axes takes them through RowMatrix
namespace openblack::graphics::tree_sway
{

/// The wind's slots (VegetationInterface::GetLean)
inline constexpr size_t k_Slots = 16;
using Leans = std::array<float, k_Slots>;

/// The lane a swaying row's third column's w carries for its slot
[[nodiscard]] constexpr float LaneOf(uint8_t slot) noexcept
{
	return static_cast<float>(slot % k_Slots) + 1.0f;
}

/// The slot a row's lane names; none for a row the GPU does not sway
[[nodiscard]] constexpr std::optional<uint8_t> SlotOf(const glm::mat4& row) noexcept
{
	const float lane = row[2][3];
	if (!(lane > 0.5f))
	{
		return std::nullopt;
	}
	return static_cast<uint8_t>(static_cast<size_t>(lane - 0.5f) % k_Slots);
}

/// The row as it is drawn: a swaying row's up axis leant as the shader leans it (x 0, z its scale y x the slot's lean),
/// every other row as it is
[[nodiscard]] constexpr glm::mat4 RowMatrix(glm::mat4 row, const Leans& leans) noexcept
{
	if (const auto slot = SlotOf(row); slot.has_value())
	{
		row[1][0] = 0.0f;
		row[1][2] = row[1][1] * leans.at(*slot);
	}
	return row;
}

/// Each slot's lean, from `leanOf(slot)` (VegetationInterface::GetLean)
template <typename LeanOf>
[[nodiscard]] Leans LeansOf(LeanOf&& leanOf)
{
	Leans leans {};
	for (size_t slot = 0; slot < k_Slots; ++slot)
	{
		leans.at(slot) = leanOf(static_cast<uint8_t>(slot));
	}
	return leans;
}

/// The leans as the shader's u_treeLean[4] takes them, four slots a vector
[[nodiscard]] constexpr std::array<glm::vec4, k_Slots / 4> UniformOf(const Leans& leans) noexcept
{
	std::array<glm::vec4, k_Slots / 4> packed {};
	for (size_t slot = 0; slot < k_Slots; ++slot)
	{
		packed.at(slot / 4)[static_cast<glm::length_t>(slot % 4)] = leans.at(slot);
	}
	return packed;
}

} // namespace openblack::graphics::tree_sway
