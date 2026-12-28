/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <utility>
#include <vector>

#include "3D/SnowCover.h"
#include "ECS/Systems/SnowSystemInterface.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "ECS System implementations should only be included in Locator.cpp"
#endif

namespace openblack::ecs::systems
{

class SnowSystem final: public SnowSystemInterface
{
public:
	SnowSystem();

	void Reset() override;
	void AddStorm(glm::vec2 centre, float innerRadius, float outerRadius, float amount) override;
	void Melt(float seconds) override;
	void Restore(std::span<const float> depths, std::span<const float> blockChanges, float meltClock,
	             int32_t meltBand) override;

	[[nodiscard]] SavedSnow Saved() const override;
	[[nodiscard]] std::span<const float> GetDepths() const override { return _depths; }
	[[nodiscard]] float GetDepth(glm::vec2 xz) const override { return snow_cover::DepthAt(_depths, _side, xz); }
	[[nodiscard]] bool HasSnow() const override { return _hasSnow; }
	[[nodiscard]] uint32_t GetRevision() const override { return _revision; }
	[[nodiscard]] std::vector<glm::ivec2> TakeMarkedBlocks() override { return std::exchange(_marked, {}); }

private:
	/// After the snow has changed: a new revision, and whether any is left
	void Changed();
	/// The grid made anew, empty, when the island there now is of another size than it (snow_cover::GridSideFor): the
	/// original's 128 cells a side on its lands, so never there. Whether it was
	bool FitTheIsland();

	std::vector<float> _depths;
	/// The grid's cells a side, kept with it (snow_cover::GridSideFor)
	int32_t _side {snow_cover::k_GridSize};
	snow_cover::Melting _melting;
	/// The snow's changes by land block and the blocks they asked to be painted again, not taken yet
	snow_cover::BlockChanges _changes;
	std::vector<glm::ivec2> _marked;
	bool _hasSnow {false};
	uint32_t _revision {0};
};

} // namespace openblack::ecs::systems
