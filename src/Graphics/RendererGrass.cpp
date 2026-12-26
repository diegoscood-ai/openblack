/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The renderer is one of the locator's implementations
#define LOCATOR_IMPLEMENTATIONS

// The mods' grass (docs/wiki/sdk/grass.md): the field of tufts round the camera in one instanced draw, lit as the
// game's trees are, swayed by the game's wind and bent by the hand. Renderer's members for it, in a file of their own

#include <algorithm>
#include <array>
#include <chrono>
#include <optional>
#include <vector>

#include <bgfx/bgfx.h>
#include <glm/vec4.hpp>
#include <spdlog/spdlog.h>

#include "3D/LandIslandInterface.h"
#include "3D/LandLight.h"
#include "Camera/Camera.h"
#include "ECS/Components/Transform.h"
#include "ECS/Registry.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "ECS/Weather/Weather.h"
#include "Graphics/GraphicsHandleBgfx.h"
#include "Graphics/GrassField.h"
#include "Graphics/ModPassesState.h"
#include "Graphics/NatureSway.h"
#include "Graphics/Renderer.h"
#include "Graphics/ShaderManager.h"
#include "Graphics/ShaderProgram.h"
#include "Graphics/Texture2D.h"
#include "Locator.h"
#include "ModGrass.h"
#include "Profiler.h"
#include "Resources/ResourceManager.h"
#include "Resources/ResourcesInterface.h"

using namespace openblack;
using namespace openblack::graphics;

namespace
{
/// A field's row as vs_grass.sc reads it: i_data0
const bgfx::VertexLayout& GrassRowLayout()
{
	static const bgfx::VertexLayout k_Layout = [] {
		bgfx::VertexLayout layout;
		layout.begin()
		    .add(bgfx::Attrib::TexCoord7, 4, bgfx::AttribType::Float)
		    .end();
		return layout;
	}();
	return k_Layout;
}
} // namespace

graphics::ModPassesState::~ModPassesState()
{
	for (auto* buffer : {&grassCards, &grassFieldRows})
	{
		if (bgfx::isValid(*buffer))
		{
			bgfx::destroy(*buffer);
		}
	}
	if (bgfx::isValid(grassCardIndices))
	{
		bgfx::destroy(grassCardIndices);
	}
}

void Renderer::PrepareModGrass() const
{
	// the grass's program, which its first frame would otherwise make; nothing without a mod's grass
	if (Locator::modScripts::has_value() && Locator::modScripts::value().GrassOfMods() != nullptr)
	{
		[[maybe_unused]] const auto* grass = _shaderManager->LoadOnDemand("Grass");
	}
}

void Renderer::DrawModGrass(graphics::RenderPass viewId, const Camera& camera, uint32_t frameGameMs) const
{
	namespace field = graphics::grass_field;
	if (!Locator::modScripts::has_value() || !Locator::config::value().drawModGrass || !Locator::terrainSystem::has_value())
	{
		return;
	}
	const auto* grass = Locator::modScripts::value().GrassOfMods();
	if (grass == nullptr || grass->pictures.empty())
	{
		return;
	}
	auto section = Locator::profiler::value().BeginScoped(Profiler::Stage::ModGrassDraw);
	const auto* program = _shaderManager->LoadOnDemand("Grass");
	auto& textures = Locator::resources::value().GetTextures();
	const auto arrayId = entt::hashed_string(std::string(mod_grass::k_ArrayName).c_str()).value();
	if (program == nullptr || !textures.Contains(arrayId))
	{
		return;
	}
	const auto& array = *textures.Handle(arrayId);
	const auto& island = Locator::terrainSystem::value();
	const auto origin = camera.GetOrigin();
	// the field's ring reaches the player's draw distance about the camera, along the ground
	// no grass at a density of 0
	if (!(grass->densityScale > 0.0f))
	{
		return;
	}
	const float spacing = field::FieldSpacingOf(grass->row.density * grass->densityScale);
	const auto across = field::AcrossFor(grass->drawDistance, spacing);
	if (across <= 0)
	{
		return;
	}
	// the tufts' cards, made once
	if (!bgfx::isValid(_mods->grassCards))
	{
		static const auto k_Corners = field::CardCorners();
		static const auto k_Triangles = field::CardTriangles();
		bgfx::VertexLayout layout;
		layout.begin().add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float).end();
		_mods->grassCards = bgfx::createVertexBuffer(bgfx::makeRef(k_Corners.data(), sizeof(k_Corners)), layout);
		_mods->grassCardIndices = bgfx::createIndexBuffer(bgfx::makeRef(k_Triangles.data(), sizeof(k_Triangles)));
	}
	// the field's rows, its squares' offsets from the camera's square within the draw distance (a disc: a square's
	// corners past it draw nothing), made again only when its size or its radius changes
	const float radius = field::RowsRadiusFor(grass->drawDistance, spacing);
	if (!bgfx::isValid(_mods->grassFieldRows) || _mods->grassAcross != across || _mods->grassRowsRadius != radius)
	{
		if (bgfx::isValid(_mods->grassFieldRows))
		{
			bgfx::destroy(_mods->grassFieldRows);
		}
		const auto rowsStart = std::chrono::steady_clock::now();
		auto blocked = field::BlockedRowsOf(across, radius);
		_mods->grassFieldRows = bgfx::createVertexBuffer(
		    bgfx::copy(blocked.rows.data(), static_cast<uint32_t>(blocked.rows.size() * sizeof(field::Row))), GrassRowLayout());
		_mods->grassFieldRowCount = static_cast<uint32_t>(blocked.rows.size());
		_mods->grassBlocks = std::move(blocked.blocks);
		SPDLOG_LOGGER_INFO(
		    spdlog::get("graphics"), "Mods' grass: its field's rows made again, {} rows ({:.1f} MB) in {} blocks, in {:.0f} ms",
		    _mods->grassFieldRowCount, static_cast<double>(_mods->grassFieldRowCount) * sizeof(field::Row) / (1024.0 * 1024.0),
		    _mods->grassBlocks.size(),
		    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - rowsStart).count());
		_mods->grassAcross = across;
		_mods->grassRowsRadius = radius;
	}
	// the game's step since the last drawn frame (none while paused), for the wind and the hand's bending: the frame
	// step the game gives the draw, never the real clock; drawing only, never saved or hashed
	const float seconds = nature_sway::StepSeconds(frameGameMs);
	// the game's wind where the camera is, read without changing the weather, eased on the frames' steps
	const auto gameWind = weather::PeekWindAt({origin.x, 0.0f, origin.z});
	_mods->grassWind = nature_sway::NextWind(_mods->grassWind, {gameWind.x, gameWind.z}, seconds);
	const glm::vec4 u_plantWind = {_mods->grassWind.velocity.x, _mods->grassWind.velocity.y, _mods->grassWind.phase,
	                               Locator::modScripts::value().NatureWind()};
	// the hand's trail the tufts near it bend away from and along: its last samples, each weighed by its age
	{
		std::optional<nature_sway::HandSample> now;
		std::optional<glm::vec3> hand;
		if (Locator::handSystem::has_value() && Locator::entitiesRegistry::has_value() && !InTemple())
		{
			const auto entity = Locator::handSystem::value().GetPlayerHands()[0];
			const auto& registry = Locator::entitiesRegistry::value();
			if (registry.Valid(entity))
			{
				hand = registry.Get<const ecs::components::Transform>(entity).position;
			}
		}
		if (hand.has_value())
		{
			now.emplace();
			now->point = {hand->x, hand->z};
			now->above = hand->y - island.GetDrawnHeightAt(now->point);
			if (_mods->grassHandLast.has_value() && seconds > 0.0f)
			{
				now->velocity = glm::vec2(hand->x - _mods->grassHandLast->x, hand->z - _mods->grassHandLast->z) / seconds;
			}
		}
		_mods->grassHandLast = hand;
		// a paused frame keeps the trail as it was
		if (seconds > 0.0f || !hand.has_value())
		{
			_mods->grassTrail = nature_sway::NextHandTrail(_mods->grassTrail, now, seconds);
		}
	}
	const auto [bendRadius, bendStrength] = Locator::modScripts::value().NatureBend();
	std::array<glm::vec4, nature_sway::k_HandTrail> u_plantHand {};
	std::array<glm::vec4, nature_sway::k_HandTrail> u_plantHandMove {};
	for (size_t i = 0; i < _mods->grassTrail.count; ++i)
	{
		const auto& sample = _mods->grassTrail.samples.at(i);
		u_plantHand.at(i) = {sample.point, sample.above, nature_sway::TrailWeight(sample.age)};
		u_plantHandMove.at(i) = {sample.velocity, 0.0f, 0.0f};
	}
	const glm::vec4 u_plantHandBend = {bendRadius, bendStrength, static_cast<float>(_mods->grassTrail.count), 0.0f};
	// each picture's layer and place in it
	std::array<glm::vec4, mod_grass::k_MostPictures> u_grassPictures {};
	for (size_t i = 0; i < u_grassPictures.size(); ++i)
	{
		const auto& placed = grass->pictures.at(std::min(i, grass->pictures.size() - 1));
		u_grassPictures.at(i) = {static_cast<float>(placed.layer), placed.topV, placed.uRight, placed.aspect};
	}
	// the tufts' size in the patches' gaps and the most of the way a tuft is drawn into its tussock
	const glm::vec4 u_grassPatches = {grass->leastPatchSize, grass->pull, 0.0f, 0.0f};
	// the draw distance (metres along the ground); how many pictures there are; the scale of the tufts' size by their
	// patch
	const glm::vec4 u_grassKind = {grass->drawDistance, static_cast<float>(grass->pictures.size()),
	                               static_cast<float>(grass->layerHeight), grass->patchSizeScale};
	// the camera's square of the grid
	const auto square = field::SquareOf({origin.x, origin.z}, spacing);
	// only the field's blocks the view may see: each block's box padded by the most a tuft reaches from its square (its
	// tussock's pull, and twice its tallest height for its lean, the wind's sway and the hand's bend) and from the sea
	// to the highest a land can stand, so no tuft that could show is left out (the grass's cost is its vertices', and
	// about four fifths of the disc lies outside the view)
	const float tallest = grass->row.mostHeight * grass->sizeScale * (2.0f - grass->leastPatchSize) * grass->patchSizeScale;
	const float pad = 2.0f * field::k_ClusterCell + 2.0f * tallest + 2.0f;
	const float highest = LandIslandInterface::k_HeightUnit * static_cast<float>((1U << island.GetAltitudeBits()) - 1U);
	const auto runs = field::SeenRuns(_mods->grassBlocks, camera.GetViewProjectionMatrix(Camera::Interpolation::Current),
	                                  square, spacing, 0.0f, highest, pad);
	if (runs.empty())
	{
		return;
	}
	// the camera's square of the grid and its spacing; the tufts' height range and lean
	const glm::vec4 u_grassField = {static_cast<float>(square.x), static_cast<float>(square.y), spacing, grass->clumping};
	const glm::vec4 u_grassRanges = {grass->row.leastHeight * grass->sizeScale, grass->row.mostHeight * grass->sizeScale,
	                                 field::k_LeastLean, field::k_MostLean};
	// the land's light at each tuft's foot, read as the land pass reads it (this frame's cells, or the loaded ones)
	const auto cellMapSize = glm::vec2(island.GetCellMap().GetResolution());
	const glm::vec4 u_cellMap = {island.GetExtent().minimum, cellMapSize};
	const auto extent = island.GetExtent();
	const glm::vec4 u_islandExtent = {extent.minimum, extent.maximum};
	const auto* blockTexture = island.GetBlockTexture();
	const glm::vec4 u_plantGround = blockTexture != nullptr ? u_islandExtent : glm::vec4(0.0f);
	const auto u_landCellsSide = land_light::CellsSideUniform(land_light::BlocksASideOf(island));
	// every run is a draw of its own, its textures and uniforms set again for it
	const auto bind = [&]() {
		program->SetTextureSampler("s_diffuse", 0, array);
		program->SetTextureSampler("s_heightmap", 1, island.GetHeightMap());                  // vs
		program->SetTextureSampler("s_landLightTable", 2, fromBgfx(_landLightTexture.Get())); // vs
		if (_landCellsTexture.IsValid() && glm::vec2(_landCellsSize) == cellMapSize)
		{
			program->SetTextureSampler("s_landCells", 3, fromBgfx(_landCellsTexture.Get())); // vs
		}
		else
		{
			program->SetTextureSampler("s_landCells", 3, island.GetCellMap()); // vs
		}
		program->SetTextureSampler("s_plantGround", 4, blockTexture != nullptr ? *blockTexture : array); // vs
		program->SetUniformValue("u_cellMap", &u_cellMap);
		program->SetUniformValue("u_landCellsSide", &u_landCellsSide);
		program->SetUniformValue("u_islandExtent", &u_islandExtent);
		program->SetUniformValue("u_plantGround", &u_plantGround);
		program->SetUniformValue("u_grassPictures", u_grassPictures.data(), static_cast<uint16_t>(u_grassPictures.size()));
		program->SetUniformValue("u_grassPatches", &u_grassPatches);
		program->SetUniformValue("u_grassKind", &u_grassKind);
		program->SetUniformValue("u_grassField", &u_grassField);
		program->SetUniformValue("u_grassRanges", &u_grassRanges);
		program->SetUniformValue("u_plantWind", &u_plantWind);
		program->SetUniformValue("u_plantHand", u_plantHand.data(), static_cast<uint16_t>(u_plantHand.size()));
		program->SetUniformValue("u_plantHandMove", u_plantHandMove.data(), static_cast<uint16_t>(u_plantHandMove.size()));
		program->SetUniformValue("u_plantHandBend", &u_plantHandBend);
		program->SetUniformValue("u_haze", &_hazeUniforms[0]);
		program->SetUniformValue("u_hazeColour", &_hazeUniforms[1]);
	};
	for (const auto& run : runs)
	{
		bind();
		bgfx::setVertexBuffer(0, _mods->grassCards);
		bgfx::setIndexBuffer(_mods->grassCardIndices);
		bgfx::setInstanceDataBuffer(_mods->grassFieldRows, run.first, run.count);
		// cut out and written in depth, both faces of each card
		bgfx::setState(nature_sway::k_SpriteState);
		program->Submit(static_cast<bgfx::ViewId>(viewId));
	}
}
