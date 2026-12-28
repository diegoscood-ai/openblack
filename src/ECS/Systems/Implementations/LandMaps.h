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

#include "ECS/Systems/LandMapsInterface.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::ecs::systems
{

class LandMaps final: public LandMapsInterface
{
public:
	void Build() override;
	bool Ensure(const mod_water::Rules& rules, uint64_t riversToken) override;
	[[nodiscard]] const mod_nature_land::LandMaps& Maps() const override { return *_maps; }

private:
	void BuildWith(const mod_water::Rules& rules);

	/// made again whole at each build, never changed in place, so a reader holding the last keeps it as it was
	std::shared_ptr<const mod_nature_land::LandMaps> _maps {std::make_shared<const mod_nature_land::LandMaps>()};
	mod_water::Rules _rules;
	uint64_t _riversToken {0};
	uint64_t _builds {0};
};

} // namespace openblack::ecs::systems
