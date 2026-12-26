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
#include <span>
#include <vector>

#include <glm/vec3.hpp>

#include "3D/LandLight.h"
#include "3D/LandLightTable.h"
#include "Common/WorkerPool.h"
#include "ECS/Systems/RenderFrameSystemInterface.h"
#include "Graphics/Mists.h"
#include "Graphics/ModelLight.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::ecs::systems
{
/// What the renderer keeps from frame to frame, as the game starts it
class RenderFrameSystem final: public RenderFrameSystemInterface
{
public:
	[[nodiscard]] const land_light::Cells& GetLandCells() const noexcept override { return _cells; }
	void SetLandCells(land_light::Cells cells) override;
	void RestoreLandCells() override;
	[[nodiscard]] land_light::CellsWrite WriteLandCells() noexcept override
	{
		return {.cells = &_cells.cells, .undrawn = &_cells.undrawn, .written = &_written};
	}
	[[nodiscard]] std::span<const uint32_t> GetLandBlocksRestored() const noexcept override { return _restored.Marked(); }
	[[nodiscard]] std::span<const uint32_t> GetLandBlocksWritten() const noexcept override { return _written.Marked(); }
	[[nodiscard]] uint64_t GetLandCellsChanges() const noexcept override { return _cellsChanges; }
	void LandCellsChanged() noexcept override { ++_cellsChanges; }

	[[nodiscard]] const std::vector<land_light::Stamp>& GetLandStamps() const noexcept override { return _stamps; }
	void AddLandStamp(const land_light::Stamp& stamp) override;
	void ApplyLandStamps(std::span<const uint8_t> drawnBlocks, std::span<const uint16_t> drawnSlots) override;
	void ClearLandStamps() noexcept override;
	[[nodiscard]] uint32_t GetLandStampFrame() const noexcept override { return _stampFrame; }

	[[nodiscard]] const LandLightTable& GetLandLightTable() const noexcept override { return _landLightTable; }
	void SetLandLightTable(const LandLightTable& table) noexcept override { _landLightTable = table; }

	[[nodiscard]] glm::vec3 GetModelLight() const noexcept override { return _modelLight; }
	void SetModelLight(const glm::vec3& position) noexcept override { _modelLight = position; }
	[[nodiscard]] int GetModelAmbient() const noexcept override { return _modelAmbient; }
	void SetModelAmbient(int ambient) noexcept override { _modelAmbient = ambient; }

	void SubmitMist(const mists::MistDesc& mist) override;
	[[nodiscard]] std::vector<mists::MistDesc> TakeSubmittedMists() override;

private:
	land_light::Cells _cells;
	uint64_t _cellsChanges {0};
	/// the blocks written since the cells were last put back (the stamps' boxes, the night lights'), and the blocks put
	/// back this frame; every cell is put back after a new layout
	land_light::BlockMarks _written;
	land_light::BlockMarks _restored;
	bool _restoreWhole {true};
	std::vector<land_light::Stamp> _stamps;
	/// the frame's stamps that may write a cell, in their order, and the pool their bands are applied on
	/// (land_light::ApplyStampsInBands), made at the first frame with one
	std::vector<const land_light::Stamp*> _applied;
	std::unique_ptr<WorkerPool> _pool;
	/// the cells the frame's stamps may change (land_light::StampedCellsInto), its room kept between frames
	std::vector<uint8_t> _stamped;
	/// The blocks _stamped marks (land_light::StampedCellsKept), and whether it marks every cell
	std::vector<uint16_t> _stampedBlocks;
	bool _stampedWhole {true};
	uint32_t _stampFrame {0};
	LandLightTable _landLightTable {LandLightTable::Unset()};
	glm::vec3 _modelLight {model_light::k_DefaultSun};
	int _modelAmbient {model_light::k_DefaultAmbient};
	std::vector<mists::MistDesc> _submittedMists;
};
} // namespace openblack::ecs::systems
