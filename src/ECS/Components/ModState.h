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

#include <map>
#include <vector>

namespace openblack::ecs::components
{

/// The mods' components on a thing (docs/wiki/sdk/api.md#foundation-mod-state-and-mod-components): each by its index
/// among every mod's declared components, with its fields' whole numbers. Only the mods' scripts put it on a thing, so
/// no thing has it without mods; it goes with its thing, and a saved game keeps it in its side file
struct ModState
{
	std::map<uint32_t, std::vector<int64_t>> components;
};

} // namespace openblack::ecs::components
