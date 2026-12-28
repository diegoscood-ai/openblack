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

#include <cmath>
#include <cstring>

#include <algorithm>
#include <array>
#include <chrono>
#include <optional>
#include <vector>

#include <bgfx/bgfx.h>
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>
#include <spdlog/spdlog.h>

#include "3D/LandIslandInterface.h"
#include "3D/LandLight.h"
#include "Camera/Camera.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureDrawPose.h"
#include "ECS/Components/DrawPosition.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Villager.h"
#include "ECS/Registry.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "ECS/Weather/Weather.h"
#include "EngineConfig.h"
#include "Graphics/GraphicsHandleBgfx.h"
#include "Graphics/GrassBend.h"
#include "Graphics/GrassField.h"
#include "Graphics/ModPassesState.h"
#include "Graphics/NatureSway.h"
#include "Graphics/Renderer.h"
#include "Graphics/ShaderManager.h"
#include "Graphics/ShaderProgram.h"
#include "Graphics/Texture2D.h"
#include "Locator.h"
#include "ModGrass.h"
#include "ModHabitatLand.h"
#include "ModLoaderStatus.h"
#include "Profiler.h"
#include "Resources/ResourceManager.h"
#include "Resources/ResourcesInterface.h"

using namespace openblack;
using namespace openblack::graphics;

namespace
{
/// The liked rows' picture arrays' samplers in the grass's fragment shader (fs_grass.sc), slots 8 to 10
constexpr std::array<const char*, 3> k_LikedSamplers {"s_grassRow1", "s_grassRow2", "s_grassRow3"};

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

/// The bend pass's quad (vs_grass_bend.sc): its corners in the target's clip space, a texture coordinate and a colour
struct BendVertex
{
	float x;
	float y;
	float u;
	float v;
	uint32_t colour;
};

/// Whether this renderer can draw the walkers' bend: a half-float target its vertex shaders can read
bool BendSupported()
{
	const auto* caps = bgfx::getCaps();
	constexpr uint16_t k_Needs = BGFX_CAPS_FORMAT_TEXTURE_FRAMEBUFFER | BGFX_CAPS_FORMAT_TEXTURE_VERTEX;
	return (caps->formats[bgfx::TextureFormat::RGBA16F] & k_Needs) == k_Needs;
}

/// The villagers, animals and creatures on the ground, as the bend takes them: where they are drawn this frame (a
/// villager's or animal's DrawPosition, a creature's CreatureDrawPose; their Transform before their first draw), read,
/// never written; their radius by kind (a creature's its body's on the ground) and their speed between frames. One whose drawn
/// feet are k_HighestBender or more over the drawn ground (carried, thrown) bends nothing
std::vector<grass_bend::Bender> GroundBenders(grass_bend::Tracks& tracks, float seconds, const LandIslandInterface& island)
{
	std::vector<grass_bend::Bender> benders;
	if (!Locator::entitiesRegistry::has_value())
	{
		return benders;
	}
	const auto& registry = Locator::entitiesRegistry::value();
	const auto take = [&](entt::entity entity, glm::vec3 drawn, float radius) {
		const glm::vec2 at(drawn.x, drawn.z);
		if (drawn.y - island.GetDrawnHeightAt(at) >= grass_bend::k_HighestBender)
		{
			return;
		}
		benders.push_back({.at = at, .radius = radius, .velocity = tracks.Step(entt::to_integral(entity), at, seconds)});
	};
	const auto living = [&](entt::entity entity, const ecs::components::Transform& transform, grass_bend::Kind kind) {
		const auto* drawn = registry.TryGet<const ecs::components::DrawPosition>(entity);
		take(entity, drawn != nullptr && drawn->started ? drawn->position : transform.position,
		     grass_bend::RadiusOf(kind, transform.scale.x));
	};
	registry.Each<const ecs::components::Villager, const ecs::components::Transform>(
	    [&](entt::entity entity, const ecs::components::Villager& /*villager*/, const ecs::components::Transform& transform) {
		    living(entity, transform, grass_bend::Kind::Villager);
	    });
	registry.Each<const ecs::components::Animal, const ecs::components::Transform>(
	    [&](entt::entity entity, const ecs::components::Animal& /*animal*/, const ecs::components::Transform& transform) {
		    living(entity, transform, grass_bend::Kind::Animal);
	    });
	registry.Each<const ecs::components::Creature, const ecs::components::Transform>(
	    [&](entt::entity entity, const ecs::components::Creature& /*creature*/, const ecs::components::Transform& transform) {
		    const auto* pose = registry.TryGet<const ecs::components::CreatureDrawPose>(entity);
		    const auto drawn = pose != nullptr && pose->scale.has_value() ? pose->position : transform.position;
		    // its radius on the ground as its body is drawn, else by its scale (grass_bend::CreatureRadiusOf)
		    take(entity, drawn, grass_bend::CreatureRadiusOf(pose != nullptr ? pose->radius : std::nullopt, transform.scale.x));
	    });
	tracks.Forget();
	return benders;
}

/// The bend texture the grass reads this frame, and its u_grassBend
struct BendRead
{
	glm::vec4 uniform {0.0f};
	bgfx::TextureHandle texture {bgfx::kInvalidHandle};
};

/// One frame's step of the walkers' bend (graphics::grass_bend): the grass reads the target the last frame wrote; this
/// frame's step, in its own view after every other (k_ModGrassBendPass), writes the other from it and the benders near
/// the camera, so the grass bends a frame behind its walkers. None before a step was written
std::optional<BendRead> StepBend(ModPassesState& mods, const ShaderProgram& program, const LandIslandInterface& island,
                                 glm::vec2 cameraGround, glm::vec2 focusGround, float seconds, float strength)
{
	auto& targets = mods.grassBendTargets;
	for (auto& target : targets)
	{
		if (!bgfx::isValid(target))
		{
			constexpr uint64_t k_Flags = BGFX_TEXTURE_RT | BGFX_SAMPLER_UVW_CLAMP;
			constexpr auto k_Side = static_cast<uint16_t>(grass_bend::k_Texels);
			auto texture = bgfx::createTexture2D(k_Side, k_Side, false, 1, bgfx::TextureFormat::RGBA16F, k_Flags);
			bgfx::setName(texture, "Mods Grass Bend");
			target = bgfx::createFrameBuffer(1, &texture, true);
			mods.grassBendWritten = false;
		}
	}
	std::optional<BendRead> read;
	const auto lastTexture = bgfx::getTexture(targets.at(mods.grassBendLast));
	if (mods.grassBendWritten)
	{
		read = BendRead {.uniform = {mods.grassBendCorner, 1.0f / grass_bend::k_SideMetres, 1.0f}, .texture = lastTexture};
	}
	// the step: the square about the camera's focus (within reach of the camera), the benders in it nearest the camera,
	// the last frame's push faded and moved with the corner
	const auto corner = grass_bend::CornerFor(grass_bend::CentreFor(cameraGround, focusGround));
	const auto all = GroundBenders(mods.grassBendTracks, seconds, island);
	const auto benders = grass_bend::NearestIn(all, corner, cameraGround);
	std::array<glm::vec4, grass_bend::k_MostBenders * 2> rows {};
	for (size_t i = 0; i < benders.size(); ++i)
	{
		rows.at(i * 2) = {benders[i].at, benders[i].radius, 0.0f};
		rows.at((i * 2) + 1) = {benders[i].velocity, 0.0f, 0.0f};
	}
	const glm::vec4 area {corner, grass_bend::k_TexelMetres, static_cast<float>(benders.size())};
	const glm::vec2 moved =
	    mods.grassBendWritten ? (corner - mods.grassBendCorner) / grass_bend::k_TexelMetres : glm::vec2(0.0f);
	const glm::vec4 frame {mods.grassBendWritten ? grass_bend::FadeOver(seconds) : 0.0f, strength, moved};
	const auto viewId = static_cast<bgfx::ViewId>(k_ModGrassBendPass);
	const auto next = 1 - mods.grassBendLast;
	bgfx::setViewFrameBuffer(viewId, targets.at(next));
	bgfx::setViewClear(viewId, BGFX_CLEAR_NONE);
	bgfx::setViewRect(viewId, 0, 0, static_cast<uint16_t>(grass_bend::k_Texels), static_cast<uint16_t>(grass_bend::k_Texels));
	const glm::mat4 identity(1.0f);
	bgfx::setViewTransform(viewId, glm::value_ptr(identity), glm::value_ptr(identity));
	static const bgfx::VertexLayout k_Layout = [] {
		bgfx::VertexLayout layout;
		layout.begin()
		    .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
		    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
		    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
		    .end();
		return layout;
	}();
	constexpr uint32_t k_White = 0xFFFFFFFFu;
	const std::array<BendVertex, 6> quad {{{-1.0f, 1.0f, 0.0f, 0.0f, k_White},
	                                       {1.0f, 1.0f, 1.0f, 0.0f, k_White},
	                                       {1.0f, -1.0f, 1.0f, 1.0f, k_White},
	                                       {-1.0f, 1.0f, 0.0f, 0.0f, k_White},
	                                       {1.0f, -1.0f, 1.0f, 1.0f, k_White},
	                                       {-1.0f, -1.0f, 0.0f, 1.0f, k_White}}};
	const auto count = static_cast<uint32_t>(quad.size());
	if (bgfx::getAvailTransientVertexBuffer(count, k_Layout) < count)
	{
		return read;
	}
	bgfx::TransientVertexBuffer buffer;
	bgfx::allocTransientVertexBuffer(&buffer, count, k_Layout);
	std::memcpy(buffer.data, quad.data(), sizeof(quad));
	bgfx::setVertexBuffer(0, &buffer);
	program.SetTextureSampler("s_grassBendLast", 0, fromBgfx(lastTexture));
	program.SetUniformValue("u_grassBendArea", &area);
	program.SetUniformValue("u_grassBendFrame", &frame);
	program.SetUniformValue("u_grassBenders", rows.data(), static_cast<uint16_t>(rows.size()));
	bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
	program.Submit(viewId);
	mods.grassBendLast = next;
	mods.grassBendCorner = corner;
	mods.grassBendWritten = true;
	return read;
}
} // namespace

graphics::ModPassesState::ModPassesState() = default;

graphics::ModPassesState::~ModPassesState()
{
	for (auto* buffer : {&grassCards, &grassFieldRows, &grassOverRows})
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
	for (auto& target : grassBendTargets)
	{
		if (bgfx::isValid(target))
		{
			bgfx::destroy(target);
		}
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
	// the grid at the densest row's density; each row kept by its density over it
	float densest = grass->row.density;
	float tallestRow = grass->row.mostHeight;
	for (const auto& liked : grass->liked)
	{
		densest = std::max(densest, liked.row.density);
		tallestRow = std::max(tallestRow, liked.row.mostHeight);
	}
	const float spacing = field::FieldSpacingOf(densest * grass->densityScale);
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
	const auto makeRows = [](bgfx::VertexBufferHandle& buffer, uint32_t& count, std::vector<field::Block>& blocks,
	                         int32_t& madeAcross, float& madeRadius, int32_t wantedAcross, float wantedRadius,
	                         const char* what) {
		if (bgfx::isValid(buffer) && madeAcross == wantedAcross && madeRadius == wantedRadius)
		{
			return;
		}
		if (bgfx::isValid(buffer))
		{
			bgfx::destroy(buffer);
		}
		const auto rowsStart = std::chrono::steady_clock::now();
		auto blocked = field::BlockedRowsOf(wantedAcross, wantedRadius);
		buffer = bgfx::createVertexBuffer(
		    bgfx::copy(blocked.rows.data(), static_cast<uint32_t>(blocked.rows.size() * sizeof(field::Row))), GrassRowLayout());
		count = static_cast<uint32_t>(blocked.rows.size());
		blocks = std::move(blocked.blocks);
		SPDLOG_LOGGER_INFO(spdlog::get("graphics"),
		                   "Mods' grass: its {}'s rows made again, {} rows ({:.1f} MB) in {} blocks, in {:.0f} ms", what, count,
		                   static_cast<double>(count) * sizeof(field::Row) / (1024.0 * 1024.0), blocks.size(),
		                   std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - rowsStart).count());
		madeAcross = wantedAcross;
		madeRadius = wantedRadius;
	};
	makeRows(_mods->grassFieldRows, _mods->grassFieldRowCount, _mods->grassBlocks, _mods->grassAcross, _mods->grassRowsRadius,
	         across, radius, "field");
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
	// the walkers near the camera bend it too, through the bend texture (graphics::grass_bend; the debug Mods menu's
	// switch, and only where the renderer can draw it)
	std::optional<BendRead> bend;
	if (Locator::config::value().modGrassBend && BendSupported())
	{
		if (const auto* bendProgram = _shaderManager->LoadOnDemand("GrassBend"); bendProgram != nullptr)
		{
			const auto focus = camera.GetFocus();
			bend = StepBend(*_mods, *bendProgram, island, {origin.x, origin.z}, {focus.x, focus.z}, seconds, bendStrength);
		}
	}
	const glm::vec4 u_grassBend = bend.has_value() ? bend->uniform : glm::vec4(0.0f);
	// each row's pictures (three a row, the catch-all's first) and its heights, pictures and density; each liked row's
	// likes (an open end past any value)
	constexpr size_t k_Rows = mod_habitat::k_MostShaderRows + 1;
	std::array<glm::vec4, mod_grass::k_MostPictures * k_Rows> u_grassPictures {};
	std::array<glm::vec4, k_Rows> u_grassRows {};
	std::array<glm::vec4, mod_habitat::k_MostShaderRows * 3> u_grassLikes {};
	bool waterLiked = false;
	const auto setRow = [&](size_t r, const mod_grass::Row& row, const std::vector<graphics::plant_layers::Placed>& pictures,
	                        float densestOf) {
		for (size_t i = 0; i < mod_grass::k_MostPictures; ++i)
		{
			const auto& placed = pictures.at(std::min(i, pictures.size() - 1));
			u_grassPictures.at((r * mod_grass::k_MostPictures) + i) = {static_cast<float>(placed.layer), placed.topV,
			                                                           placed.uRight, placed.aspect};
		}
		u_grassRows.at(r) = {row.leastHeight * grass->sizeScale, row.mostHeight * grass->sizeScale,
		                     static_cast<float>(pictures.size()), row.density / densestOf};
	};
	setRow(0, grass->row, grass->pictures, densest);
	constexpr float k_Far = 1.0e9f;
	const auto end = [](float value) { return std::isinf(value) ? std::copysign(k_Far, value) : value; };
	// a row with likes in place r + 1: its likes, its array's layer height and its array (past 16 when it grows on sand)
	const auto setLiked = [&](size_t i, const mod_grass::Grass::Liked& liked, float densestOf) {
		setRow(i + 1, liked.row, liked.pictures, densestOf);
		const auto& likes = liked.row.likes;
		u_grassLikes.at(i * 3) = {end(likes.fresh.least), end(likes.fresh.most), end(likes.sea.least), end(likes.sea.most)};
		u_grassLikes.at((i * 3) + 1) = {end(likes.sand.least), end(likes.sand.most), end(likes.slope.least),
		                                end(likes.slope.most)};
		u_grassLikes.at((i * 3) + 2) = {end(likes.fertility.least), end(likes.fertility.most),
		                                static_cast<float>(liked.layerHeight),
		                                static_cast<float>(liked.array) + (liked.row.onSand ? 16.0f : 0.0f)};
		return likes.OfWater();
	};
	for (size_t i = 0; i < grass->liked.size() && i < mod_habitat::k_MostLikedRows; ++i)
	{
		waterLiked = setLiked(i, grass->liked[i], densest) || waterLiked;
	}
	const auto likedRows = static_cast<float>(std::min(grass->liked.size(), mod_habitat::k_MostLikedRows));
	// the tufts' size in the patches' gaps and the most of the way a tuft is drawn into its tussock
	const glm::vec4 u_grassPatches = {grass->leastPatchSize, grass->pull, 0.0f, 0.0f};
	// the draw distance (metres along the ground); how many pictures there are; the scale of the tufts' size by their
	// patch
	// (y: 1 with paths over the land, set with the habitat below)
	glm::vec4 u_grassKind = {grass->drawDistance, 0.0f, static_cast<float>(grass->layerHeight), grass->patchSizeScale};
	// the camera's square of the grid
	const auto square = field::SquareOf({origin.x, origin.z}, spacing);
	// only the field's blocks the view may see: each block's box padded by the most a tuft reaches from its square (its
	// tussock's pull, and twice its tallest height for its lean, the wind's sway and the hand's bend) and from the sea
	// to the highest a land can stand, so no tuft that could show is left out (the grass's cost is its vertices', and
	// about four fifths of the disc lies outside the view)
	const float tallest = tallestRow * grass->sizeScale * (2.0f - grass->leastPatchSize) * grass->patchSizeScale;
	const float pad = 2.0f * field::k_ClusterCell + 2.0f * tallest + 2.0f;
	const float highest = LandIslandInterface::k_HeightUnit * static_cast<float>((1U << island.GetAltitudeBits()) - 1U);
	const auto runs = field::SeenRuns(_mods->grassBlocks, camera.GetViewProjectionMatrix(Camera::Interpolation::Current),
	                                  square, spacing, 0.0f, highest, pad);
	if (runs.empty())
	{
		return;
	}
	// the camera's square of the grid and its spacing; the tufts' height range and lean
	glm::vec4 u_grassField = {static_cast<float>(square.x), static_cast<float>(square.y), spacing, grass->clumping};
	const glm::vec4 u_grassRanges = {0.0f, 0.0f, field::k_LeastLean, field::k_MostLean};
	// the land's light at each tuft's foot, read as the land pass reads it (this frame's cells, or the loaded ones)
	const auto cellMapSize = glm::vec2(island.GetCellMap().GetResolution());
	const glm::vec4 u_cellMap = {island.GetExtent().minimum, cellMapSize};
	const auto extent = island.GetExtent();
	const glm::vec4 u_islandExtent = {extent.minimum, extent.maximum};
	const auto* blockTexture = island.GetBlockTexture();
	const glm::vec4 u_plantGround = blockTexture != nullptr ? u_islandExtent : glm::vec4(0.0f);
	const auto u_landCellsSide = land_light::CellsSideUniform(land_light::BlocksASideOf(island));
	// the habitat map, only while the habitat mod is on (docs/wiki/sdk/habitat.md; the grass requires it, so it is on
	// whenever the grass draws): made with the land, then the rectangles whose blocks moved; sent to the GPU as it is made
	const bool habitatOn = Locator::modLoader::has_value() && mod_habitat::HabitatModOn(Locator::modLoader::value().mods);
	// (the mods' scripts own it and update it at each turn's start; the drawing takes what was remade since)
	auto* habitat = habitatOn ? Locator::modScripts::value().Habitat() : nullptr;
	const mod_habitat::Map noMap;
	const auto made = habitat != nullptr ? habitat->TakeMade() : std::vector<mod_habitat::LandHabitat::Made> {};
	const auto& habitatMap = habitat != nullptr ? habitat->GetMap() : noMap;
	if (habitat != nullptr && habitat->Ready() && habitatMap.side > 0)
	{
		const auto side = static_cast<uint16_t>(habitatMap.side);
		if (_mods->grassHabitatTexture == nullptr || _mods->grassHabitatSide != habitatMap.side)
		{
			_mods->grassHabitatTexture = std::make_unique<graphics::Texture2D>("ModsGrassHabitat");
			_mods->grassHabitatTexture->Create(side, side, 1, graphics::TextureFormat::RGBA8, graphics::Wrapping::ClampEdge,
			                                   graphics::Filter::Linear, nullptr);
			_mods->grassHabitatTexture->Update(habitatMap.ground.data(), static_cast<uint32_t>(habitatMap.ground.size()));
			// the water, made once a land
			_mods->grassWaterTexture = std::make_unique<graphics::Texture2D>("ModsGrassWater");
			_mods->grassWaterTexture->Create(side, side, 1, graphics::TextureFormat::RG8, graphics::Wrapping::ClampEdge,
			                                 graphics::Filter::Linear, nullptr);
			_mods->grassWaterTexture->Update(habitatMap.water.data(), static_cast<uint32_t>(habitatMap.water.size()));
			_mods->grassPathsTexture = std::make_unique<graphics::Texture2D>("ModsGrassPaths");
			_mods->grassPathsTexture->Create(side, side, 1, graphics::TextureFormat::RGBA8, graphics::Wrapping::ClampEdge,
			                                 graphics::Filter::Linear, nullptr);
			_mods->grassPathsTexture->Update(habitatMap.paths.data(), static_cast<uint32_t>(habitatMap.paths.size()));
			_mods->grassHabitatSide = habitatMap.side;
		}
		else
		{
			for (const auto& rect : made)
			{
				// the rectangle's rows (one each x), its texels along z
				const int rows = rect.most.x - rect.least.x + 1;
				const int columns = rect.most.y - rect.least.y + 1;
				std::vector<uint8_t> texels(static_cast<size_t>(rows) * static_cast<size_t>(columns) * 4);
				for (int x = 0; x < rows; ++x)
				{
					const auto from = ((static_cast<size_t>(rect.least.x + x) * static_cast<size_t>(habitatMap.side)) +
					                   static_cast<size_t>(rect.least.y)) *
					                  4;
					std::copy_n(habitatMap.ground.begin() + static_cast<std::ptrdiff_t>(from), static_cast<size_t>(columns) * 4,
					            texels.begin() +
					                static_cast<std::ptrdiff_t>(static_cast<size_t>(x) * static_cast<size_t>(columns) * 4));
				}
				_mods->grassHabitatTexture->UpdateRegion(
				    glm::u16vec2(static_cast<uint16_t>(rect.least.y), static_cast<uint16_t>(rect.least.x)),
				    glm::u16vec2(static_cast<uint16_t>(columns), static_cast<uint16_t>(rows)), texels.data(),
				    static_cast<uint32_t>(texels.size()));
				// and its masks: its paths and painted vegetation, four bytes a texel
				std::vector<uint8_t> paths(static_cast<size_t>(rows) * static_cast<size_t>(columns) * 4);
				for (int x = 0; x < rows; ++x)
				{
					const auto from = ((static_cast<size_t>(rect.least.x + x) * static_cast<size_t>(habitatMap.side)) +
					                   static_cast<size_t>(rect.least.y)) *
					                  4;
					std::copy_n(habitatMap.paths.begin() + static_cast<std::ptrdiff_t>(from), static_cast<size_t>(columns) * 4,
					            paths.begin() +
					                static_cast<std::ptrdiff_t>(static_cast<size_t>(x) * static_cast<size_t>(columns) * 4));
				}
				_mods->grassPathsTexture->UpdateRegion(
				    glm::u16vec2(static_cast<uint16_t>(rect.least.y), static_cast<uint16_t>(rect.least.x)),
				    glm::u16vec2(static_cast<uint16_t>(columns), static_cast<uint16_t>(rows)), paths.data(),
				    static_cast<uint32_t>(paths.size()));
			}
		}
	}
	if (_mods->grassHabitatNone == nullptr)
	{
		constexpr std::array<uint8_t, 4> k_Nothing {255, 0, 0, 0};
		_mods->grassHabitatNone = std::make_unique<graphics::Texture2D>("ModsGrassHabitatNone");
		_mods->grassHabitatNone->Create(1, 1, 1, graphics::TextureFormat::RGBA8, graphics::Wrapping::ClampEdge,
		                                graphics::Filter::Nearest, nullptr);
		_mods->grassHabitatNone->Update(k_Nothing.data(), static_cast<uint32_t>(k_Nothing.size()));
	}
	const bool withHabitat = habitat != nullptr && _mods->grassHabitatTexture != nullptr && _mods->grassHabitatSide > 0;
	// the slope setting's falloff: where it starts (degrees) and how much it has taken at 60
	const auto falloff = mod_habitat::SlopeFalloffOf(grass->slopeStrength);
	glm::vec4 u_grassSlope = {falloff.start, falloff.taken, 0.0f, 0.0f};
	glm::vec4 u_grassHabitat = {
	    withHabitat ? 1.0f / (static_cast<float>(_mods->grassHabitatSide) * mod_habitat::k_TexelMetres) : 0.0f,
	    withHabitat ? 1.0f : 0.0f, withHabitat ? likedRows : 0.0f, withHabitat && waterLiked ? 1.0f : 0.0f};
	const auto& habitatTexture = withHabitat ? *_mods->grassHabitatTexture : *_mods->grassHabitatNone;
	const auto& waterTexture = withHabitat ? *_mods->grassWaterTexture : *_mods->grassHabitatNone;
	const auto& pathsTexture = withHabitat ? *_mods->grassPathsTexture : *_mods->grassHabitatNone;
	const bool withPaths = withHabitat && habitat->HasPaths();
	u_grassKind.y = withPaths ? 1.0f : 0.0f;
	// every run is a draw of its own, its textures and uniforms set again for it
	const auto bind = [&]() {
		program->SetTextureSampler("s_diffuse", 0, array);
		// the other classes' arrays (the catch-all's where there is none)
		for (size_t r = 0; r < k_LikedSamplers.size(); ++r)
		{
			const auto rowId = entt::hashed_string(mod_grass::ArrayNameOf(r + 1).c_str()).value();
			const bool own = r + 1 < grass->arrays && textures.Contains(rowId);
			program->SetTextureSampler(k_LikedSamplers.at(r), static_cast<uint8_t>(8 + r),
			                           own ? *textures.Handle(rowId) : array);
		}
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
		program->SetUniformValue("u_grassRows", u_grassRows.data(), static_cast<uint16_t>(u_grassRows.size()));
		program->SetUniformValue("u_grassLikes", u_grassLikes.data(), static_cast<uint16_t>(u_grassLikes.size()));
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
		program->SetTextureSampler("s_habitat", 5, habitatTexture);    // vs
		program->SetTextureSampler("s_habitatWater", 6, waterTexture); // vs
		program->SetTextureSampler("s_habitatPaths", 7, pathsTexture); // vs
		program->SetUniformValue("u_grassHabitat", &u_grassHabitat);
		program->SetUniformValue("u_grassSlope", &u_grassSlope);
		program->SetUniformValue("u_grassBend", &u_grassBend);
		// the walkers' bend, or a texel of nothing with u_grassBend's w at 0 (unread)
		if (bend.has_value())
		{
			program->SetTextureSampler("s_grassBend", 11, fromBgfx(bend->texture)); // vs
		}
		else
		{
			program->SetTextureSampler("s_grassBend", 11, *_mods->grassHabitatNone); // vs
		}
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
	// the over rows (flowers, bushes): a sparse draw of their own over the others, which stay, at the densest over row's
	// density, the same shader with their rows in the rows' places and u_grassSlope.z 1 (a tuft they leave goes)
	if (grass->over.empty() || !withHabitat)
	{
		return;
	}
	float overDensest = 0.0f;
	float overTallest = 0.0f;
	for (const auto& over : grass->over)
	{
		overDensest = std::max(overDensest, over.row.density);
		overTallest = std::max(overTallest, over.row.mostHeight);
	}
	const float overSpacing = field::FieldSpacingOf(overDensest * grass->densityScale);
	const auto overAcross = field::AcrossFor(grass->drawDistance, overSpacing);
	if (overAcross <= 0)
	{
		return;
	}
	makeRows(_mods->grassOverRows, _mods->grassOverRowCount, _mods->grassOverBlocks, _mods->grassOverAcross,
	         _mods->grassOverRowsRadius, overAcross, field::RowsRadiusFor(grass->drawDistance, overSpacing), "over rows");
	const auto overSquare = field::SquareOf({origin.x, origin.z}, overSpacing);
	const float overTall = overTallest * grass->sizeScale * (2.0f - grass->leastPatchSize) * grass->patchSizeScale;
	const auto overRuns =
	    field::SeenRuns(_mods->grassOverBlocks, camera.GetViewProjectionMatrix(Camera::Interpolation::Current), overSquare,
	                    overSpacing, 0.0f, highest, 2.0f * field::k_ClusterCell + 2.0f * overTall + 2.0f);
	bool overWater = false;
	for (size_t i = 0; i < grass->over.size() && i < mod_grass::k_MostOverRows; ++i)
	{
		overWater = setLiked(i, grass->over[i], overDensest) || overWater;
	}
	u_grassHabitat.z = static_cast<float>(std::min(grass->over.size(), mod_grass::k_MostOverRows));
	u_grassHabitat.w = overWater ? 1.0f : 0.0f;
	u_grassField = {static_cast<float>(overSquare.x), static_cast<float>(overSquare.y), overSpacing, grass->clumping};
	u_grassSlope.z = 1.0f;
	for (const auto& run : overRuns)
	{
		bind();
		bgfx::setVertexBuffer(0, _mods->grassCards);
		bgfx::setIndexBuffer(_mods->grassCardIndices);
		bgfx::setInstanceDataBuffer(_mods->grassOverRows, run.first, run.count);
		bgfx::setState(nature_sway::k_SpriteState);
		program->Submit(static_cast<bgfx::ViewId>(viewId));
	}
}
