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

namespace openblack::ecs::member_lists
{

/// The lists kept of the things that belong to another (member_lists): each with its own change count in the registry
enum class List : uint8_t
{
	TownPeople,        ///< the villagers, by their town
	TownAbodes,        ///< the abodes, by their town's number
	TownFields,        ///< the fields, by their town's number
	ForestTrees,       ///< the trees, by their forest's number
	ReactionFollowers, ///< the villagers' reaction slots, by their reaction
	Count
};
inline constexpr size_t k_ListCount = static_cast<size_t>(List::Count);

} // namespace openblack::ecs::member_lists
