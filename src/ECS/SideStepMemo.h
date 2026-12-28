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
#include <bit>

#include "Common/X87Precision.h"

namespace openblack::ecs::route_plan_world
{

/// The FPU's own sine and cosine of the angles the route plans' circles of things are laid along, kept by each angle's
/// exact bits: a fixed table, each angle in one slot by its bits, a new angle taking the slot over. The sine and cosine
/// depend on the angle alone, so a kept pair is the pair worked out now. A cache only: not saved, nothing reads it
/// but the circles' steps
class SideStepMemo
{
public:
	static constexpr size_t k_Slots = 1024;

	/// The sine and cosine of `angle`, as game_math::x87::SinCos gives them
	[[nodiscard]] const game_math::x87::SineCosine& Of(float angle)
	{
		const auto bits = std::bit_cast<uint32_t>(angle);
		auto& slot = _slots[static_cast<size_t>((bits * 2654435761u) >> 22u) % k_Slots];
		if (!slot.filled || slot.bits != bits)
		{
			slot = {.bits = bits, .filled = true, .value = game_math::x87::SinCos(static_cast<double>(angle))};
		}
		return slot.value;
	}

private:
	struct Slot
	{
		uint32_t bits {0};
		bool filled {false};
		game_math::x87::SineCosine value {};
	};
	std::array<Slot, k_Slots> _slots {};
};

} // namespace openblack::ecs::route_plan_world
