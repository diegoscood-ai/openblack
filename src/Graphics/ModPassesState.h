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

#include <optional>
#include <vector>

#include <bgfx/bgfx.h>
#include <glm/vec3.hpp>

#include "Graphics/GrassField.h"
#include "Graphics/NatureSway.h"

namespace openblack::graphics
{

/// The mods' passes' state (docs/wiki/sdk/grass.md), owned by the Renderer (Renderer::_mods): what the grass keeps
/// between frames. Its GPU buffers are let go as it goes, which the Renderer makes happen before bgfx does
struct ModPassesState
{
	ModPassesState() = default;
	ModPassesState(const ModPassesState&) = delete;
	ModPassesState& operator=(const ModPassesState&) = delete;
	ModPassesState(ModPassesState&&) = delete;
	ModPassesState& operator=(ModPassesState&&) = delete;
	~ModPassesState();

	/// the mods' grass (graphics::grass_field): its tufts' cards and their triangles, made when it is first drawn, and its
	/// field's rows, made again when the field's size changes (grass_field::AcrossFor)
	bgfx::VertexBufferHandle grassCards {bgfx::kInvalidHandle};
	bgfx::IndexBufferHandle grassCardIndices {bgfx::kInvalidHandle};
	bgfx::VertexBufferHandle grassFieldRows {bgfx::kInvalidHandle};
	uint32_t grassFieldRowCount {0};
	/// the field's blocks, culled to the view each frame (grass_field::BlockedRowsOf, SeenRuns)
	std::vector<graphics::grass_field::Block> grassBlocks;
	int32_t grassAcross {0};
	float grassRowsRadius {0.0f};
	/// the game's wind as the grass sways with it, eased, and the hand's trail it bends by, with the hand's last place
	graphics::nature_sway::Wind grassWind;
	graphics::nature_sway::HandTrail grassTrail;
	std::optional<glm::vec3> grassHandLast;
};

} // namespace openblack::graphics
