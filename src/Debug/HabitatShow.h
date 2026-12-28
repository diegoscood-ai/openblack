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
#include <string_view>

/// What the grass habitat view shows (Debug/HabitatView.h), by itself so the command line reads its names without
/// the land's headers
namespace openblack::debug::habitat_view
{

/// What the view shows (EngineConfig::modHabitat)
enum class Show : uint8_t
{
	Off,
	/// the rows' outcome: the meadow's colour, the reeds' by their share, white where nothing grows
	Outcome,
	/// metres to fresh water, to the sea; the fertility; the slope (each with contour lines)
	Fresh,
	Sea,
	Fertility,
	Slope,
	/// the building mask (the land's banks: every footprint but the river beds)
	Buildings,
	/// the coast fade the grass keeps off the water by, and in it the reeds' band (within 4 m of fresh water) it thins
	Coast,
};
inline constexpr std::array<std::string_view, 8> k_ShowNames = {"off",       "outcome", "fresh",     "sea",
                                                                "fertility", "slope",   "buildings", "coast"};
/// The view a name gives (--habitat-view's), none for an unknown name
[[nodiscard]] constexpr std::optional<Show> ShowNamed(std::string_view name)
{
	for (size_t i = 0; i < k_ShowNames.size(); ++i)
	{
		if (k_ShowNames.at(i) == name)
		{
			return static_cast<Show>(i);
		}
	}
	return std::nullopt;
}

} // namespace openblack::debug::habitat_view
