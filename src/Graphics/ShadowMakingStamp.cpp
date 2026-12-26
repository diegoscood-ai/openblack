/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ShadowMakingStamp.h"

#include "ECS/Systems/ShadowMakingInterface.h"
#include "Locator.h"

uint64_t openblack::graphics::shadow_making::Stamp() noexcept
{
	return Locator::shadowMaking::has_value() ? Locator::shadowMaking::value().Next() : 0;
}
