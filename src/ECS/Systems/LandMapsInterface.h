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

#include <memory>

#include "ModNatureLand.h"

namespace openblack::ecs::systems
{

/// The land's maps the mods read (mod_nature_land::LandMaps: its fresh water, its river beds and their index, where the sea
/// is near, whether it is a desert or a volcanic land), made once a land's load and a saved game's, behind the loading
/// screen, from the land's own data alone (its cells and its streams), never from what is drawn, so the mods' logic
/// may read them. There only with the mods' scripts; the plants and the SDK's ground reads only peek at them
class LandMapsInterface
{
public:
	virtual ~LandMapsInterface() = default;

	/// The maps made again for the land as it is now: its island's cells and its streams (land_prints'), with the mods'
	/// river rules
	virtual void Build() = 0;
	/// The maps made again if they were made for other streams (land_prints::RiverBedsToken) or other river rules than
	/// these; true when it made them. Only at a sync point, where the game's logic runs and the draw, which copies the
	/// maps, does not (the mods' turn's start): logic and draw run in sequence on one thread, and a call in the draw's
	/// phase is told. Only a load makes or changes the streams, so as the game runs it makes nothing
	virtual bool Ensure(const mod_water::Rules& rules, uint64_t riversToken) = 0;
	/// The maps as last made (empty, side 0, before the first)
	[[nodiscard]] virtual const mod_nature_land::LandMaps& Maps() const = 0;
};

/// Whether maps made for `builtRules` and `builtToken` (none made yet: `built` false) are stale for these
[[nodiscard]] inline bool LandMapsStale(bool built, const mod_water::Rules& builtRules, uint64_t builtToken,
                                        const mod_water::Rules& rules, uint64_t riversToken)
{
	return !built || !(builtRules == rules) || builtToken != riversToken;
}

} // namespace openblack::ecs::systems
