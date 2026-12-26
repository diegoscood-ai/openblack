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

#include <span>
#include <vector>

#include <glm/vec3.hpp>

namespace openblack
{
class LandLightTable;
} // namespace openblack

namespace openblack::land_light
{
struct Cells;
struct CellsWrite;
struct Stamp;
} // namespace openblack::land_light

namespace openblack::mists
{
struct MistDesc;
} // namespace openblack::mists

namespace openblack::ecs::systems
{
/// What the renderer keeps from one frame to the next for the rest of the game: the land light's cells and stamps, the
/// land light table last built, the model light and the mists submitted this frame (Locator::renderFrameSystem)
class RenderFrameSystemInterface
{
public:
	virtual ~RenderFrameSystemInterface() = default;

	/// The land light's cells, which the land light is sampled from and the shaders are given
	[[nodiscard]] virtual const land_light::Cells& GetLandCells() const noexcept = 0;
	virtual void SetLandCells(land_light::Cells cells) = 0;
	/// This frame's cells start again from the loaded ones: the blocks written since the last time put back alone, every
	/// cell after a new layout (SetLandCells)
	virtual void RestoreLandCells() = 0;
	/// This frame's cells to write in place (the night lights), with the marks of the blocks written
	[[nodiscard]] virtual land_light::CellsWrite WriteLandCells() noexcept = 0;
	/// The blocks whose cells RestoreLandCells put back this frame, and those written since (the stamps' and the night
	/// lights'): with the blocks whose kind changed, the only ones whose texels may differ from the last frame's
	[[nodiscard]] virtual std::span<const uint32_t> GetLandBlocksRestored() const noexcept = 0;
	[[nodiscard]] virtual std::span<const uint32_t> GetLandBlocksWritten() const noexcept = 0;
	/// How many times the cells the land light is read from changed: a new layout of the cells (SetLandCells), or a
	/// frame whose cells, as each block's copies hold them, differ from the frame's before (LandCellsChanged)
	[[nodiscard]] virtual uint64_t GetLandCellsChanges() const noexcept = 0;
	/// This frame's cells, as each block's copies hold them, differ from the last frame's (the renderer's cell texels)
	virtual void LandCellsChanged() noexcept = 0;

	/// The light and shadow stamps of this frame, in the order they were added
	[[nodiscard]] virtual const std::vector<land_light::Stamp>& GetLandStamps() const noexcept = 0;
	virtual void AddLandStamp(const land_light::Stamp& stamp) = 0;
	/// Every stamp into this frame's cells, in the order they were added, into the blocks drawn this frame
	/// (land_light::ApplyStamps' `drawnBlocks`; empty, every block)
	/// `drawnSlots`: the same blocks' entries in entry order (ObjectDrawListSystemInterface::DrawnSlots), or none to
	/// find them in `drawnBlocks`
	virtual void ApplyLandStamps(std::span<const uint8_t> drawnBlocks, std::span<const uint16_t> drawnSlots) = 0;
	/// Empties the stamps and counts one more frame of them
	virtual void ClearLandStamps() noexcept = 0;
	/// How many times the stamps were cleared
	[[nodiscard]] virtual uint32_t GetLandStampFrame() const noexcept = 0;

	/// The land light table the renderer built last, which the game reads when it colours something by the land's
	/// light; LandLightTable::Unset() before the first one
	[[nodiscard]] virtual const LandLightTable& GetLandLightTable() const noexcept = 0;
	virtual void SetLandLightTable(const LandLightTable& table) noexcept = 0;

	/// The engine's one point light for the models: the default sun until it is moved
	[[nodiscard]] virtual glm::vec3 GetModelLight() const noexcept = 0;
	virtual void SetModelLight(const glm::vec3& position) noexcept = 0;
	[[nodiscard]] virtual int GetModelAmbient() const noexcept = 0;
	virtual void SetModelAmbient(int ambient) noexcept = 0;

	/// A mist to draw this frame besides the mist entities
	virtual void SubmitMist(const mists::MistDesc& mist) = 0;
	/// The mists submitted since the last call, which leaves none
	[[nodiscard]] virtual std::vector<mists::MistDesc> TakeSubmittedMists() = 0;
};
} // namespace openblack::ecs::systems
