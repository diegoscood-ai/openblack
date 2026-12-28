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

#include <atomic>

#include "ECS/Systems/ShadowMakingInterface.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::ecs::systems
{
class ShadowMaking final: public ShadowMakingInterface
{
public:
	[[nodiscard]] uint64_t Next() noexcept override { return _next.fetch_add(1, std::memory_order_relaxed) + 1; }

private:
	std::atomic<uint64_t> _next {0};
};
} // namespace openblack::ecs::systems
