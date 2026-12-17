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

// The mods' critters' pass (docs/wiki/sdk/critters.md): Renderer's members for it, in a file of their own

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <ranges>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <LNDFile.h>
#include <SDL_video.h>
#include <bgfx/platform.h>
#include <bimg/bimg.h>
#include <bx/file.h>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/transform.hpp>
#include <spdlog/spdlog.h>

#include "3D/AffineMatrix.h"
#include "3D/Billboard.h"
#include "3D/Clouds.h"
#include "3D/DayNightClock.h"
#include "3D/FrameAnim.h"
#include "3D/L3DAnim.h"
#include "3D/L3DMesh.h"
#include "3D/L3DSubMesh.h"
#include "3D/LandBlock.h"
#include "3D/LandIslandInterface.h"
#include "3D/LandLight.h"
#include "3D/LandLightTable.h"
#include "3D/LandMorph.h"
#include "3D/NightLightsState.h"
#include "3D/ObjectMatrix.h"
#include "3D/OceanInterface.h"
#include "3D/PlayerSymbolSheet.h"
#include "3D/Rain.h"
#include "3D/SkyDome.h"
#include "3D/SkyFrame.h"
#include "3D/SkyType.h"
#include "3D/SkyWeather.h"
#include "3D/SnowCover.h"
#include "3D/Snowfall.h"
#include "Audio/Services/SpookyVoices.h"
#include "Camera/Camera.h"
#include "Camera/FieldOfView.h"
#include "Camera/ScreenPoint.h"
#include "Common/CrashHandler.h"
#include "Common/CrashReport.h"
#include "Common/ProcessLogOnce.h"
#include "Common/TruncateToInt.h"
#include "Creature/CreatureFizzLook.h"
#include "Creature/CreatureFrozenSheen.h"
#include "Debug/DebugEnv.h"
#include "Debug/TraceLog.h"
#include "ECS/Animations.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/CameraBookmark.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/Disciple.h"
#include "ECS/Components/FishFarm.h"
#include "ECS/Components/Hand.h"
#include "ECS/Components/HandDrawPose.h"
#include "ECS/Components/MagicShield.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/ModDrawnDepth.h"
#include "ECS/Components/OneOffSpellSeed.h"
#include "ECS/Components/Physics.h"
#include "ECS/Components/SkeletalAnimation.h"
#include "ECS/Components/Sky.h"
#include "ECS/Components/Sprite.h"
#include "ECS/Components/Stream.h"
#include "ECS/Components/StreetLantern.h"
#include "ECS/Components/Temple.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Components/Villager.h"
#include "ECS/CreaturePose.h"
#include "ECS/DrawList/FrameInputs.h"
#include "ECS/DrawList/TextureDetail.h"
#include "ECS/Fire/FireEffect.h"
#include "ECS/FireFlies.h"
#include "ECS/FloatingNumber.h"
#include "ECS/LandPrints.h"
#include "ECS/Life.h"
#include "ECS/Map.h"
#include "ECS/MobileDrawing.h"
#include "ECS/OtherPlayerSparkles.h"
#include "ECS/Registry.h"
#include "ECS/ScriptHighlight.h"
#include "ECS/SunDraw.h"
#include "ECS/Systems/BuildingDamageSystemInterface.h"
#include "ECS/Systems/CameraZoneSystemInterface.h"
#include "ECS/Systems/CloudSystemInterface.h"
#include "ECS/Systems/CreatureFightSystemInterface.h"
#include "ECS/Systems/DayNightClockSystemInterface.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "ECS/Systems/DynamicsSystemInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "ECS/Systems/ObjectDrawListSystemInterface.h"
#include "ECS/Systems/ParticleSystemInterface.h"
#include "ECS/Systems/PickingSystemInterface.h"
#include "ECS/Systems/RenderFrameSystemInterface.h"
#include "ECS/Systems/RenderingSystemInterface.h"
#include "ECS/Systems/SkySystemInterface.h"
#include "ECS/Systems/SnowSystemInterface.h"
#include "ECS/Systems/VillageLightSystemInterface.h"
#include "ECS/Systems/WaterRingSystemInterface.h"
#include "ECS/TerrainMaterial.h"
#include "ECS/Weather/Weather.h"
#include "EngineConfig.h"
#include "FileSystem/FileSystemInterface.h"
#include "Fire/FireGraphic.h"
#include "Game.h"
#include "GameClock.h"
#include "Graphics/ArgbColour.h"
#include "Graphics/AtmosGlowTargets.h"
#include "Graphics/BoneBudget.h"
#include "Graphics/BonePalette.h"
#include "Graphics/DebugLines.h"
#include "Graphics/FrameBuffer.h"
#include "Graphics/GameFont.h"
#include "Graphics/GraphicsHandleBgfx.h"
#include "Graphics/GroundBlobs.h"
#include "Graphics/IndexBuffer.h"
#include "Graphics/InputPromptFrame.h"
#include "Graphics/InstanceRuns.h"
#include "Graphics/KeyOrMouseLayout.h"
#include "Graphics/MaterialStages.h"
#include "Graphics/MeshStatus.h"
#include "Graphics/Mists.h"
#include "Graphics/ModelLight.h"
#include "Graphics/Moon.h"
#include "Graphics/ObjectListFrame.h"
#include "Graphics/ObjectOrder.h"
#include "Graphics/OverlayFrame.h"
#include "Graphics/PartialBuildCap.h"
#include "Graphics/Primitive.h"
#include "Graphics/RegionOnScreen.h"
#include "Graphics/ResetFlags.h"
#include "Graphics/ScreenshotCapture.h"
#include "Graphics/SeaPass.h"
#include "Graphics/SeaReflection.h"
#include "Graphics/ShaderManager.h"
#include "Graphics/ShadowList.h"
#include "Graphics/SharedPrimitiveState.h"
#include "Graphics/ShieldDomes.h"
#include "Graphics/SkyStage.h"
#include "Graphics/SpecialLight.h"
#include "Graphics/SpriteTextures.h"
#include "Graphics/SubMeshDraw.h"
#include "Graphics/Sun.h"
#include "Graphics/SuperVillagerFrame.h"
#include "Graphics/TribalPower.h"
#include "Graphics/VertexBuffer.h"
#include "Graphics/ViewFrustum.h"
#include "Graphics/VortexDraw.h"
#include "Graphics/WorldTriangles.h" // the exploded pieces
#include "Graphics/ZObject.h"
#include "Graphics/ZSort.h"
#include "Help/ClickCue.h"
#include "Help/HelpTextDisplay.h"
#include "Locator.h"
#include "Magic/TribalPowerSpin.h"
#include "ModBiomes.h"
#include "ModGround.h"
#include "ModPassesState.h"
#include "ModPlants.h"
#include "ModPlantsLand.h"
#include "Particles/Creators/Mist.h"
#include "Particles/ParticleManager.h"
#include "Particles/PlayerSparkles.h"
#include "Particles/Rules/ExplodeObject.h" // the exploded pieces
#include "Physics/DamageMesh.h"
#include "Physics/TurnRules.h"
#include "Profiler.h"
#include "Renderer.h"
#include "Resources/ResourceManager.h"
#include "Resources/ResourcesInterface.h"
#include "Resources/SharedAssets.h"
#include "Temple/HeartShell.h"
#include "Video/FallingSpellVideo.h"
#include "Video/VideoPlayer.h"
#include "Visual/DetailLevel.h"
#include "Visual/RenderModes.h"
#include "Windowing/WindowingInterface.h"
#include "Worship/CitadelLanterns.h"

using namespace openblack;
using namespace openblack::graphics;
using namespace openblack::ecs::systems;

graphics::mod_critters_pass::Land Renderer::ModCrittersLand() const
{
	const auto& island = Locator::terrainSystem::value();
	// (the land's own cells a side)
	const int side = island.GetCellsPerSide();
	// the land's words, for the kinds that live by them
	_mods->TakeLandWords(Locator::modScripts::value().MaterialWordsOfLand(),
	                     Locator::modScripts::value().MaterialWordsRevision());
	return {.heightAt = [&island](glm::vec2 place) -> std::optional<float> {
		        const auto height = island.GetHeightAt(place);
		        return height > 0.0f ? std::optional(height) : std::nullopt;
	        },
	        .materialAt = [side](glm::ivec2 cell) -> std::optional<uint32_t> {
		        if (cell.x < 0 || cell.y < 0 || cell.x >= side || cell.y >= side)
		        {
			        return std::nullopt;
		        }
		        const glm::u16vec2 at(static_cast<uint16_t>(cell.x), static_cast<uint16_t>(cell.y));
		        return ecs::terrain_material::HasLandBlock(at) ? std::optional(ecs::terrain_material::AtCell(at))
		                                                       : std::nullopt;
	        },
	        // a cell's words as the plants read them most: those of the material the land draws most there
	        .wordsAt = [this, side, &island](glm::ivec2 cell) -> mod_plants::MaterialWord {
		        if (cell.x < 0 || cell.y < 0 || cell.x >= side || cell.y >= side)
		        {
			        return {};
		        }
		        const glm::u16vec2 at(static_cast<uint16_t>(cell.x), static_cast<uint16_t>(cell.y));
		        if (!ecs::terrain_material::HasLandBlock(at))
		        {
			        return {};
		        }
		        const auto& landCell = island.GetCell(at);
		        const auto drawn =
		            mod_ground::DrawnOf(landCell,
		                                mod_ground::DrawnEntry(island.GetCellAltitude(landCell),
		                                                       Locator::terrainSystem::value().GetNoise(glm::u8vec2(at))),
		                                island.GetCountries(), island.GetMaterialInfo());
		        return mod_plants::WordsDrawnMost(drawn, _mods->plantWords);
	        },
	        // the plants' map of where the sea is near, made once a land (none without the plants: no crabs then)
	        .seaNear =
	            [this, side](glm::ivec2 cell) {
		            const auto index = (static_cast<size_t>(std::max(cell.x, 0)) * static_cast<size_t>(_mods->plantMapSide)) +
		                               static_cast<size_t>(std::max(cell.y, 0));
		            return cell.x >= 0 && cell.y >= 0 && cell.x < side && cell.y < side && index < _mods->plantSeaNear.size() &&
		                   _mods->plantSeaNear[index];
	            },
	        // the footprints the plants keep off, the banks' too (the crabs ask for the footprints only)
	        .onFootprint = [this](glm::vec2 place, bool banks) { return _mods->OnFootprint(place, banks); },
	        .cache = &_mods->critterSpots};
}

void Renderer::TellModCritterLands() const
{
	// a line once a land when the crabs have no sea to live by: the sea's map is the plants', so without the plants mod
	// there are none (no walk of the land: the crabs' and ants' cells are counted by nobody)
	for (const auto& kind : Locator::modScripts::value().Critters())
	{
		if (kind.kind == mod_critters::Kind::Crabs && _mods->crabsToldLand != _mods->plantLand)
		{
			if (_mods->plantSeaNear.empty())
			{
				SPDLOG_LOGGER_INFO(spdlog::get("graphics"),
				                   "Mods: critters: {}:{} has no sea map on this land: the crabs need the plants mod", kind.mod,
				                   kind.name);
			}
			_mods->crabsToldLand = _mods->plantLand;
		}
	}
}

bool Renderer::PrepareModCritters() const
{
	if (Locator::modScripts::has_value() && Locator::terrainSystem::has_value() && Locator::resources::has_value() &&
	    !Locator::modScripts::value().Critters().empty())
	{
		TellModCritterLands();
	}
	return true;
}

void Renderer::DrawModCritters(graphics::RenderPass viewId, const Camera& camera, uint32_t frameGameMs) const
{
	if (!Locator::modScripts::has_value() || !Locator::terrainSystem::has_value() || !Locator::resources::has_value())
	{
		return;
	}
	const auto kinds = Locator::modScripts::value().Critters();
	if (kinds.empty())
	{
		return;
	}
	// the spots on the ground kept by their cell for the land and the kinds (their densities, sizes and kinds): made as
	// a cell comes within reach, only animated each frame
	{
		const auto bits = [](float value) { return static_cast<uint64_t>(std::bit_cast<uint32_t>(value)); };
		uint64_t token = _mods->plantLand;
		for (const auto& kind : kinds)
		{
			token = (token * 0x100000001B3ULL) ^ bits(kind.density) ^ (bits(kind.sizeLeast) << 20U) ^
			        (bits(kind.sizeMost) << 40U) ^ static_cast<uint64_t>(kind.kind);
		}
		_mods->critterSpots.Begin(token);
		// those far behind the camera let go as they grow many (twice the farthest reach of a kind)
		const auto eye = camera.GetOrigin();
		_mods->critterSpots.Trim(
		    {eye.x, eye.z}, 2.0f * graphics::mod_plants_pass::k_KeptReach * Locator::modScripts::value().PlantsView().first,
		    20000);
	}
	const auto* program = _shaderManager->LoadOnDemand("Critter");
	if (program == nullptr)
	{
		return;
	}
	MakeModPlantsCache();
	constexpr double k_Milli = 0.001;
	_mods->critterSeconds += static_cast<double>(frameGameMs) * k_Milli;
	const auto& island = Locator::terrainSystem::value();
	// the sky's stage: 0 by day, 1 at dusk, 2 at night; the day's critters fade out over the dusk and the night's in
	const float sky = Locator::dayNightClock::has_value() ? Locator::dayNightClock::value().Clock().SkyType() : 0.0f;
	// where the game drew a firefly this frame: each firefly's sprite the object draw list showed (its alpha above 0,
	// ecs::DrawFireFly), at its sprite's place; none where the game drew none
	auto& fireflies = _mods->critterFrame.fireflies;
	fireflies.clear();
	if (Locator::entitiesRegistry::has_value())
	{
		const auto& registry = Locator::entitiesRegistry::value();
		for (const auto& [sprite, object] : ecs::FireFlySprites())
		{
			if (!registry.Valid(sprite))
			{
				continue;
			}
			const auto* shown = registry.TryGet<const ecs::components::Sprite>(sprite);
			const auto* place = registry.TryGet<const ecs::components::Transform>(sprite);
			if (shown != nullptr && place != nullptr && shown->tint.a > 0.0f)
			{
				fireflies.push_back(place->position);
			}
		}
	}
	// the feet of the 3D flowers the plants drew this frame (a mesh kind named for a flower), where the bees gather
	auto& flowers = _mods->critterFrame.flowers;
	flowers.clear();
	const auto plantKinds = Locator::modScripts::value().Plants();
	for (size_t p = 0; p < plantKinds.size() && p < _mods->plantMeshRows.size(); ++p)
	{
		if (plantKinds[p].mesh.empty() || plantKinds[p].id.find("flower") == std::string::npos)
		{
			continue;
		}
		for (const auto& plantRow : _mods->plantMeshRows[p])
		{
			flowers.emplace_back(plantRow[3]);
		}
	}
	// the street lanterns' flames, where the moths gather at night (a lantern's flame taken 3.5 m over its foot),
	// gathered again only for another land or another number of lanterns: they never move
	auto& lights = _mods->lanternFlames;
	if (Locator::entitiesRegistry::has_value())
	{
		auto& registry = Locator::entitiesRegistry::value();
		const size_t lanterns = registry.Size<ecs::components::StreetLantern>();
		if (lanterns != _mods->lanternsCount || _mods->plantLand != _mods->lanternsLand)
		{
			constexpr float k_FlameHeight = 3.5f;
			lights.clear();
			registry.Each<const ecs::components::StreetLantern, const ecs::components::Transform>(
			    [&lights](entt::entity, const auto&, const ecs::components::Transform& transform) {
				    lights.push_back(transform.position + glm::vec3(0.0f, k_FlameHeight, 0.0f));
			    });
			_mods->lanternsCount = lanterns;
			_mods->lanternsLand = _mods->plantLand;
		}
	}
	else
	{
		lights.clear();
	}
	// the Serapeum Library's one draw distance, which every critter's reach is a share of (the plants' own)
	const float drawDistance = Locator::modScripts::value().PlantsView().first;
	const graphics::mod_critters_pass::Inputs inputs {.eye = camera.GetOrigin(),
	                                                  .drawDistance = drawDistance,
	                                                  .thin = _mods->plantsAuto.share,
	                                                  .seconds = static_cast<float>(_mods->critterSeconds),
	                                                  .dayShare = std::clamp(1.0f - sky, 0.0f, 1.0f),
	                                                  .nightShare = std::clamp(sky - 1.0f, 0.0f, 1.0f),
	                                                  .fireflies = fireflies,
	                                                  .flowers = flowers,
	                                                  .lights = lights};
	const auto land = ModCrittersLand();
	// the camera's right and up, which a quad facing it lies across
	const auto right = glm::normalize(camera.GetRight());
	const auto up = glm::normalize(glm::cross(camera.GetForward(), right));
	const glm::vec4 u_critterRight(right, 0.0f);
	const glm::vec4 u_critterUp(up.y < 0.0f ? -up : up, 0.0f);
	const glm::vec4 u_critterView(camera.GetOrigin(), 0.0f);
	const auto cellMapSize = glm::vec2(island.GetCellMap().GetResolution());
	const glm::vec4 u_cellMap = {island.GetExtent().minimum, cellMapSize};
	// cut out at half alpha, no ground's tint, their own saturation, not in the shallows (fs_plant.sc)
	const glm::vec4 u_plantCutout = {0.5f, 0.0f, 1.0f, 1.0f};
	const glm::vec4 u_plantShape {0.0f};
	auto& textures = Locator::resources::value().GetTextures();
	constexpr auto k_RowStride = static_cast<uint16_t>(sizeof(graphics::mod_critters_pass::Row));
	// what makes a grasshopper jump: the hands, the villagers, the animals and the creatures near the camera, read only
	auto& near = _mods->critterFrame.near;
	near.clear();
	if (std::ranges::any_of(kinds,
	                        [](const auto& kind) {
		                        return kind.kind == mod_critters::Kind::Grasshopper ||
		                               kind.kind == mod_critters::Kind::Butterflies || kind.kind == mod_critters::Kind::Crabs ||
		                               kind.movement.routine != mod_critters::Routine::Own;
	                        }) &&
	    Locator::entitiesRegistry::has_value())
	{
		const auto& registry = Locator::entitiesRegistry::value();
		const auto eye = camera.GetOrigin();
		const float nearReach = drawDistance + graphics::mod_critters_pass::k_FleeTrigger;
		const auto keep = [&near, eye, nearReach](const ecs::components::Transform& transform) {
			if (glm::distance(glm::vec2(transform.position.x, transform.position.z), glm::vec2(eye.x, eye.z)) < nearReach)
			{
				near.push_back(transform.position);
			}
		};
		// the hands, then the villagers, the animals and the creatures the map files in the cells within reach of the
		// camera (never the whole land), each once, in the order of their entities
		registry.Each<const ecs::components::Hand, const ecs::components::Transform>(
		    [&keep](entt::entity, const auto&, const ecs::components::Transform& transform) { keep(transform); });
		auto& things = _mods->critterFrame.nearThings;
		things.clear();
		if (Locator::entitiesMap::has_value())
		{
			const auto& map = Locator::entitiesMap::value();
			// a cell more each way: the map files the things at the turn's start, and they walk on between turns
			const float cellReach = nearReach + graphics::mod_critters_pass::k_CellSize;
			const auto low = ecs::MapInterface::GetGridCell(glm::vec2(eye.x - cellReach, eye.z - cellReach));
			const auto high = ecs::MapInterface::GetGridCell(glm::vec2(eye.x + cellReach, eye.z + cellReach));
			const auto lowX = static_cast<int>(eye.x - cellReach < 0.0f ? 0 : low.x);
			const auto lowZ = static_cast<int>(eye.z - cellReach < 0.0f ? 0 : low.y);
			const int highX = std::min<int>(high.x, ecs::MapInterface::k_GridSize.x - 1);
			const int highZ = std::min<int>(high.y, ecs::MapInterface::k_GridSize.y - 1);
			for (int x = lowX; x <= highX; ++x)
			{
				for (int z = lowZ; z <= highZ; ++z)
				{
					const auto cell = ecs::MapInterface::CellId(static_cast<uint16_t>(x), static_cast<uint16_t>(z));
					for (const auto entity : map.GetMobileInGridCell(cell))
					{
						if (registry.AnyOf<ecs::components::Villager, ecs::components::Animal, ecs::components::Creature>(
						        entity))
						{
							things.push_back(entity);
						}
					}
				}
			}
			std::ranges::sort(things);
			const auto [first, last] = std::ranges::unique(things);
			things.erase(first, last);
		}
		for (const auto entity : things)
		{
			if (const auto* transform = registry.TryGet<const ecs::components::Transform>(entity); transform != nullptr)
			{
				keep(*transform);
			}
		}
	}
	_mods->critterFrame.nearGrid.File(near);
	const auto& nearGrid = _mods->critterFrame.nearGrid;
	const glm::vec2 groundRight =
	    glm::length(glm::vec2(right.x, right.z)) > 0.0f ? glm::normalize(glm::vec2(right.x, right.z)) : glm::vec2(1.0f, 0.0f);
	// (the states kept in place from frame to frame, stamped with the frame, and those not drawn in it let go at its end)
	const uint64_t frameNumber = ++_mods->critterFrameNumber;
	// the crabs' and the ants' lines of this land, once (made ready behind the loading screen, PrepareModCritters)
	TellModCritterLands();
	for (size_t k = 0; k < kinds.size(); ++k)
	{
		const auto& kind = kinds[k];
		const auto textureId = entt::hashed_string(kind.frames.texture.c_str()).value();
		if (!textures.Contains(textureId))
		{
			continue;
		}
		auto& spots = _mods->critterFrame.spots;
		graphics::mod_critters_pass::SpotsOf(kind, static_cast<uint32_t>(k), inputs, land, spots);
		// a firefly's insect heads the way its firefly moves, from where it was drawn the last frame
		if (kind.kind == mod_critters::Kind::Firefly)
		{
			for (auto& spot : spots)
			{
				if (const auto* last = _mods->fireflyHeadings.Find(spot.key); last != nullptr)
				{
					const glm::vec2 going(spot.place.x - last->place.x, spot.place.z - last->place.z);
					spot.turn = glm::length(going) > 0.0f ? std::atan2(-going.x, going.y) / glm::two_pi<float>() : last->turn;
				}
				_mods->fireflyHeadings.Of(spot.key, frameNumber) = {.place = spot.place, .turn = spot.turn};
			}
		}
		// each butterfly flies its routine between its flowers and flees from what comes near, its flight kept by its spot
		// from frame to frame (StepButterfly)
		if (kind.kind == mod_critters::Kind::Butterflies)
		{
			const float step = static_cast<float>(frameGameMs) * 0.001f;
			for (auto& spot : spots)
			{
				const uint64_t key = spot.key ^ (static_cast<uint64_t>(k) << 58U);
				graphics::mod_critters_pass::StepButterfly(_mods->butterflies.Of(key, frameNumber), spot, step, nearGrid,
				                                           static_cast<uint32_t>(k),
				                                           graphics::mod_critters_pass::ButterflyNumbersOf(kind.movement));
			}
		}
		// each critter of a kind that swims: its point wanders about its place, it weaves towards it as a fish does and
		// flees what comes near, kept by its spot from frame to frame (StepSwimmer)
		if (kind.movement.routine == mod_critters::Routine::Swim)
		{
			const float step = static_cast<float>(frameGameMs) * 0.001f;
			for (auto& spot : spots)
			{
				const uint64_t key = spot.key ^ (static_cast<uint64_t>(k) << 58U);
				graphics::mod_critters_pass::StepSwimmer(
				    _mods->movers.Of(key, frameNumber), kind, spot, step, nearGrid,
				    graphics::mod_critters_pass::StreamKeyOf(kind, _mods->plantLand, spot.key, static_cast<uint32_t>(k)));
			}
		}
		// each critter of a kind that walks: a pause, then a short walk where its ground lets it go, running off from what
		// comes near (a crab then buries itself and comes up nearby), kept by its spot from frame to frame (StepWalker)
		if (kind.movement.routine == mod_critters::Routine::Walk)
		{
			const float step = static_cast<float>(frameGameMs) * 0.001f;
			// where it may walk: on its own ground (a crab's by the sea too), off the footprints
			const auto allowed = [&land, &kind](glm::vec2 place) {
				const glm::ivec2 cell(static_cast<int>(std::floor(place.x / 10.0f)),
				                      static_cast<int>(std::floor(place.y / 10.0f)));
				const auto material = land.materialAt ? land.materialAt(cell) : std::nullopt;
				const auto words = kind.ByWords() && land.wordsAt ? land.wordsAt(cell) : mod_plants::MaterialWord {};
				if (!graphics::mod_critters_pass::LivesOnCell(kind, material, words))
				{
					return false;
				}
				if (kind.kind == mod_critters::Kind::Crabs && (!land.seaNear || !land.seaNear(cell)))
				{
					return false;
				}
				return !land.onFootprint || !land.onFootprint(place, kind.kind != mod_critters::Kind::Crabs);
			};
			for (auto& spot : spots)
			{
				const uint64_t key = spot.key ^ (static_cast<uint64_t>(k) << 58U);
				graphics::mod_critters_pass::StepWalker(
				    _mods->movers.Of(key, frameNumber), kind, spot, step, nearGrid, groundRight, land.heightAt, allowed,
				    graphics::mod_critters_pass::StreamKeyOf(kind, _mods->plantLand, spot.key, static_cast<uint32_t>(k)));
			}
		}
		const auto count = static_cast<uint32_t>(spots.size());
		if (count == 0 || bgfx::getAvailInstanceDataBuffer(count, k_RowStride) < count)
		{
			continue;
		}
		bgfx::InstanceDataBuffer rows;
		bgfx::allocInstanceDataBuffer(&rows, count, k_RowStride);
		auto* row = reinterpret_cast<graphics::mod_critters_pass::Row*>(rows.data);
		for (const auto& spot : spots)
		{
			*row++ = graphics::mod_critters_pass::RowOf(kind, spot, inputs);
		}
		program->SetTextureSampler("s_diffuse", 0, *textures.Handle(textureId));
		program->SetTextureSampler("s_tint", 1, *textures.Handle(textureId));
		program->SetTextureSampler("s_landLightTable", 2, fromBgfx(_landLightTexture.Get())); // vs
		if (_landCellsTexture.IsValid() && glm::vec2(_landCellsSize) == cellMapSize)
		{
			program->SetTextureSampler("s_landCells", 3, fromBgfx(_landCellsTexture.Get())); // vs
		}
		else
		{
			program->SetTextureSampler("s_landCells", 3, island.GetCellMap()); // vs
		}
		program->SetUniformValue("u_cellMap", &u_cellMap);
		program->SetUniformValue("u_critterRight", &u_critterRight);
		program->SetUniformValue("u_critterUp", &u_critterUp);
		program->SetUniformValue("u_critterView", &u_critterView);
		program->SetUniformValue("u_plantCutout", &u_plantCutout);
		// the critters keep their own colours at night (no ground under them)
		const glm::vec4 u_plantNight {0.0f};
		program->SetUniformValue("u_plantNight", &u_plantNight);
		program->SetUniformValue("u_plantShape", &u_plantShape);
		program->SetUniformValue("u_haze", &_hazeUniforms[0]);
		program->SetUniformValue("u_hazeColour", &_hazeUniforms[1]);
		// a butterfly and a firefly's insect on their body and hinged wings, the others on the quad
		const bool wings = graphics::mod_critters_pass::FacingOf(kind.kind) == graphics::mod_critters_pass::Facing::Wings;
		bgfx::setVertexBuffer(0, wings ? _mods->critterWings : _mods->plantQuad);
		bgfx::setIndexBuffer(wings ? _mods->critterWingIndices : _mods->plantQuadIndices);
		bgfx::setInstanceDataBuffer(&rows);
		bgfx::setState(graphics::mod_plants_pass::k_SpriteState);
		program->Submit(static_cast<bgfx::ViewId>(viewId));
	}
	_mods->fireflyHeadings.DropUnseen(frameNumber);
	_mods->butterflies.DropUnseen(frameNumber);
	_mods->movers.DropUnseen(frameNumber);
}
