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

namespace openblack::ecs::systems
{
/// (draw only) The order the projected shadows' casters got their shadows in (Locator::shadowMaking): each caster's
/// moment takes the next stamp, and the shadow list puts the shadows made between two drawn frames in that order, the
/// newest at its head, as the original makes each one at its caster's moment. Nothing the game decides reads it, and
/// no save or state hash holds it
class ShadowMakingInterface
{
public:
	virtual ~ShadowMakingInterface() = default;
	/// A caster gets its shadow now: the next stamp, greater than every one given before
	[[nodiscard]] virtual uint64_t Next() noexcept = 0;
};
} // namespace openblack::ecs::systems
