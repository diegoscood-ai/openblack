/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <array>
#include <memory>
#include <optional>
#include <vector>

#include <bgfx/bgfx.h>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Graphics/GrassBend.h"
#include "Graphics/GrassField.h"
#include "Graphics/NatureSway.h"

namespace openblack::graphics
{
class Texture2D;
}
namespace openblack::mod_habitat
{
class LandHabitat;
}

namespace openblack::graphics
{

/// The mods' passes' state (docs/wiki/sdk/grass.md), owned by the Renderer (Renderer::_mods): what the grass keeps
/// between frames. Its GPU buffers are let go as it goes, which the Renderer makes happen before bgfx does
struct ModPassesState
{
	ModPassesState();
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
	/// the over rows' own field (mod_grass::Grass::over), at the densest over row's density, the same way
	bgfx::VertexBufferHandle grassOverRows {bgfx::kInvalidHandle};
	uint32_t grassOverRowCount {0};
	std::vector<graphics::grass_field::Block> grassOverBlocks;
	int32_t grassOverAcross {0};
	float grassOverRowsRadius {0.0f};
	/// the game's wind as the grass sways with it, eased, and the hand's trail it bends by, with the hand's last place
	graphics::nature_sway::Wind grassWind;
	graphics::nature_sway::HandTrail grassTrail;
	std::optional<glm::vec3> grassHandLast;
	/// the grass's habitat map for the loaded land, on the GPU (u along z, v along x: a row each x of the map), made
	/// with the land and updated a rectangle at a time; a texel of nothing for the draws before it is made
	std::unique_ptr<graphics::Texture2D> grassHabitatTexture;
	std::unique_ptr<graphics::Texture2D> grassHabitatNone;
	std::unique_ptr<graphics::Texture2D> grassWaterTexture;
	std::unique_ptr<graphics::Texture2D> grassPathsTexture;
	int grassHabitatSide {0};
	/// the walkers' bend about the camera (graphics::grass_bend): its two targets in turn, the one the last frame wrote
	/// (the grass reads it) and the one this frame writes, the corner the last one was written for, whether one was, and
	/// the benders' speeds
	std::array<bgfx::FrameBufferHandle, 2> grassBendTargets {{{bgfx::kInvalidHandle}, {bgfx::kInvalidHandle}}};
	size_t grassBendLast {0};
	bool grassBendWritten {false};
	glm::vec2 grassBendCorner {0.0f};
	graphics::grass_bend::Tracks grassBendTracks;
};

} // namespace openblack::graphics
