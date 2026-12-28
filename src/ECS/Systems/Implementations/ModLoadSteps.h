/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

#include <cstdint>

#include <functional>
#include <string>
#include <vector>

#include "ECS/Systems/ModLoadStepsInterface.h"

namespace openblack::ecs::systems
{

/// The steps in their order; `nowMicros` is the clock the over-long call's warning reads (the steady clock by default)
class ModLoadSteps final: public ModLoadStepsInterface
{
public:
	explicit ModLoadSteps(std::function<uint64_t()> nowMicros = {});
	void Add(ModLoadStep step) override;
	void Run(ModLoadPhase phase, const std::function<void(std::u16string_view line)>& frame) override;
	[[nodiscard]] bool Has(ModLoadPhase phase) const override;

	/// A call that drew no frame for longer than this logs one warning
	static constexpr uint64_t k_LongCallMicros = 200'000;
	/// The loading screen's line of a step
	[[nodiscard]] static std::u16string LineOf(const ModLoadStep& step, const ModLoadProgress& progress);

private:
	std::vector<ModLoadStep> _steps;
	std::function<uint64_t()> _nowMicros;
};

} // namespace openblack::ecs::systems
