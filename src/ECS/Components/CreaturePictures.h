/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <vector>

#include "Creature/CreatureWebPage.h"

namespace openblack::ecs::components
{

/// The pictures a creature keeps for its web page (creature_web_page). The creature keeps them only while it lives on
/// the land: they are not saved, so a creature a land or a save makes starts with none.
struct CreaturePictures
{
	/// The pictures kept, at most five, in the order they came
	std::vector<creature_web_page::Picture> pictures;
	/// The game turn of the last thought of a picture, 0 at first
	uint32_t lastTurn {0};
};

} // namespace openblack::ecs::components
