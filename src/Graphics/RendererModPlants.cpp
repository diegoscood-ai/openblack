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

// The mods' plants' pass (docs/wiki/sdk/plants.md): Renderer's members for it, in a file of their own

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

namespace
{
/// The land's last footprint block along x and z: its cells a side, 16 a block
int LastPrintBlock()
{
	constexpr int k_CellsPerBlock = 16;
	const int side = Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetCellsPerSide()
	                                                     : graphics::mod_plants_pass::k_LandCells;
	return std::max(((side + k_CellsPerBlock - 1) / k_CellsPerBlock) - 1, 0);
}
} // namespace

ModPassesState::~ModPassesState()
{
	// the plants' kept cells' buffers
	plantCellRows.clear();
	plantChunks.clear();
	plantMeshKinds.clear();
	plantSpriteKinds.clear();
	// the mods' plants' quad and the critters' wings, made only when one was drawn
	if (bgfx::isValid(plantQuad))
	{
		bgfx::destroy(plantQuad);
	}
	if (bgfx::isValid(plantQuadIndices))
	{
		bgfx::destroy(plantQuadIndices);
	}
	if (bgfx::isValid(critterWings))
	{
		bgfx::destroy(critterWings);
	}
	if (bgfx::isValid(critterWingIndices))
	{
		bgfx::destroy(critterWingIndices);
	}
}

ModPlantsStats Renderer::GetModPlantsStats() const noexcept
{
	return _mods->plantStats;
}

bool Renderer::PrepareModPlants(const Camera& camera) const
{
	_mods->plantsCellsMissing = 0;
	// the footprints' and banks' blocks within the plants' reach read first, so none is read for the first time in the
	// land's first frames
	if (Locator::modScripts::has_value() && !Locator::modScripts::value().Plants().empty())
	{
		constexpr float k_BlockSize = 160.0f;
		const float margin = std::max(Locator::modScripts::value().PlantsFootprintMargin(), 0.5f);
		_mods->PollPrintBlocks(margin);
		const float reach = (Locator::modScripts::value().PlantsView().first * graphics::mod_plants_pass::k_KeptReach) + margin;
		const glm::vec2 eye(camera.GetOrigin().x, camera.GetOrigin().z);
		const auto first = glm::max(glm::ivec2(glm::floor((eye - reach) / k_BlockSize)), 0);
		const auto last = glm::min(glm::ivec2(glm::floor((eye + reach) / k_BlockSize)), LastPrintBlock());
		_mods->ReadPrintBlocks(first, last);
	}
	DrawModPlants(graphics::RenderPass::Main, camera, 0, true);
	return _mods->plantsCellsMissing == 0;
}

namespace
{
/// The plants a cell's making places between looks at the clock
constexpr size_t k_PartPlants = 32;
/// The candidates of a kind a cell's making makes between looks at the clock
constexpr uint32_t k_PartCandidates = 256;
/// How wide the patches the noise leads are (user, 2026-12-16), metres (mod_plants::PatchMetres)
constexpr float k_PatchMetres = 16.0f;
} // namespace

float ModPassesState::PlantPrintShare(const graphics::mod_plants_pass::PlacedPlant& plant,
                                      std::span<const mod_plants::Kind> kinds, float margin,
                                      std::span<const mod_plants::PrintTriangle> prints,
                                      std::span<const mod_plants::PrintTriangle> banks)
{
	const bool byBanks = !plant.mesh && kinds[plant.kind].nearFreshWater > 0.0f;
	return mod_plants::FootprintDistanceShare(glm::vec2(plant.foot.x, plant.foot.z), byBanks ? banks : prints, margin);
}

std::optional<size_t> ModPassesState::MakePlantCellPart(const PlantMakingInputs& in, glm::u16vec2 cell, size_t from,
                                                        std::vector<graphics::mod_plants_pass::PlacedPlant>& placed,
                                                        std::optional<std::chrono::steady_clock::time_point> until)
{
	// as the cell's making begins: the cell's ground and its eight neighbours', and how near fresh water they are
	// (mod_plants::AroundOf), and its plants from the hash, kept for its later parts
	// (a making begun again from its start, or another cell's, is made anew; one still making its plants from the
	// hash goes on with them)
	const bool goesOn = plantMaking.has_value() && plantMaking->cell == cell && plantMaking->token == in.token &&
	                    plantMaking->density == in.density && (from > 0 || plantMaking->nextKind < in.kinds.size());
	const auto msSince = [](std::chrono::steady_clock::time_point from) {
		return std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - from).count();
	};
	if (!goesOn)
	{
		const auto beginFrom = std::chrono::steady_clock::now();
		from = 0;
		placed.clear();
		plantMaking = PlantMaking {.cell = cell,
		                           .around = mod_plants::AroundOf(cell, in.landReads, in.freshWaterReach),
		                           .token = in.token,
		                           .density = in.density};
		const auto printsFrom = std::chrono::steady_clock::now();
		PrintsNear(cell, in.printMargin, plantMaking->prints, plantMaking->banks);
		in.printsInCellsMs += std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - printsFrom).count();
		in.makingMs.at(2) += msSince(beginFrom);
		// its beginning alone this frame when the time has come (its footprints' blocks read for the first time can
		// take long), its plants on the next
		if (until.has_value() && std::chrono::steady_clock::now() >= *until)
		{
			return 0;
		}
	}
	// its plants from the hash a kind at a time, the clock looked at between kinds (the same plants, in the same
	// order, as all kinds at once)
	while (plantMaking->nextKind < in.kinds.size())
	{
		// (a kind's candidates a few hundred at a time, the clock looked at between them)
		const auto kindFrom = std::chrono::steady_clock::now();
		const bool whole = mod_plants::PlantsOf(
		    cell, in.kinds, plantMaking->around, in.density,
		    [this](glm::vec2 place) { return mod_plants::DistanceToRiverBed(plantBedIndex, place); }, plantMaking->plants,
		    k_PatchMetres, plantMaking->nextKind, &plantMaking->nextCandidate, k_PartCandidates);
		if (whole)
		{
			++plantMaking->nextKind;
		}
		in.makingMs.at(3) += msSince(kindFrom);
		if ((!whole || plantMaking->nextKind < in.kinds.size()) && until.has_value() &&
		    std::chrono::steady_clock::now() >= *until)
		{
			return 0;
		}
	}
	const auto& around = plantMaking->around;
	const auto& plants = plantMaking->plants;
	const auto placeFrom = std::chrono::steady_clock::now();
	for (size_t i = from; i < plants.size(); ++i)
	{
		// the time looked at every few plants: once it has come, the rest on the next frame
		if (i > from && (i - from) % k_PartPlants == 0 && until.has_value() && std::chrono::steady_clock::now() >= *until)
		{
			in.makingMs.at(4) += msSince(placeFrom);
			return i;
		}
		const auto& plant = plants[i];
		// (their own footprints' shares keep them off the footprints as they are drawn); off a figure painted in a
		// material, the sea's surface, ground too steep and a biome not its kind's (mod_plants::KeptPlantFoot)
		if (plantFrame.sprites[plant.kind] == nullptr && plantFrame.models[plant.kind] == nullptr)
		{
			continue;
		}
		const auto foot = mod_plants::KeptPlantFoot(in.kinds[plant.kind], plant, cell, around, in.landReads, plantFigures);
		if (foot.why != mod_plants::PlantDrop::Kept)
		{
			continue;
		}
		const float ground = foot.height;
		// a plane turned and leant by its plant, whatever the camera; a billboard faces the camera (zeros); a flat
		// sprite lies on the land's slope under it, turned by its turn
		glm::vec4 lying =
		    in.kinds[plant.kind].billboard ? glm::vec4(0.0f) : graphics::mod_plants_pass::PlaneOf(plant.turn, plant.lean);
		if (in.kinds[plant.kind].flat)
		{
			const auto p = plant.position;
			lying = graphics::mod_plants_pass::LyingOf(
			    plant.turn, {in.island.GetHeightAt({p.x - 0.5f, p.y}), in.island.GetHeightAt({p.x + 0.5f, p.y})},
			    {in.island.GetHeightAt({p.x, p.y - 0.5f}), in.island.GetHeightAt({p.x, p.y + 0.5f})});
		}
		placed.push_back(
		    {.kind = plant.kind,
		     .foot = {plant.position.x, ground, plant.position.y, plant.height},
		     .look = {plant.height * plantFrame.aspects[plant.kind], static_cast<float>(plant.shade) / 255.0f, 0.0f, 0.0f},
		     .turn = plant.turn,
		     .lying = lying,
		     .pick = plant.pick,
		     .planes = plantFrame.models[plant.kind] == nullptr && !in.kinds[plant.kind].billboard && !in.kinds[plant.kind].flat
		                   ? in.kinds[plant.kind].planes
		                   : static_cast<uint8_t>(1),
		     .mesh = plantFrame.models[plant.kind] != nullptr});
		// its footprints' share at its foot, the same before (no fade for a plant made)
		if (!plantMaking->prints.empty() || !plantMaking->banks.empty())
		{
			const auto printsFrom = std::chrono::steady_clock::now();
			const float share =
			    PlantPrintShare(placed.back(), in.kinds, in.printMargin, plantMaking->prints, plantMaking->banks);
			placed.back().print = {share, share, graphics::mod_plants_pass::k_PrintLongAgo};
			in.printsInCellsMs +=
			    std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - printsFrom).count();
		}
	}
	in.makingMs.at(4) += msSince(placeFrom);
	plantMaking.reset();
	return std::nullopt;
}

namespace
{
/// A sprite plant's instance rows as the shader reads them, i_data0 to i_data3 (mod_plants_pass::AppendSpriteRows)
const bgfx::VertexLayout& PlantSpriteRowLayout()
{
	static const bgfx::VertexLayout k_Layout = [] {
		bgfx::VertexLayout layout;
		layout.begin()
		    .add(bgfx::Attrib::TexCoord7, 4, bgfx::AttribType::Float)
		    .add(bgfx::Attrib::TexCoord6, 4, bgfx::AttribType::Float)
		    .add(bgfx::Attrib::TexCoord5, 4, bgfx::AttribType::Float)
		    .add(bgfx::Attrib::TexCoord4, 4, bgfx::AttribType::Float)
		    .end();
		return layout;
	}();
	return k_Layout;
}
} // namespace

void Renderer::DrawModPlants(graphics::RenderPass viewId, const Camera& camera, uint32_t frameGameMs, bool prepare) const
{
	_mods->plantStats = {};
	if (!Locator::modScripts::has_value() || !Locator::config::value().drawModPlants || !Locator::terrainSystem::has_value())
	{
		return;
	}
	auto section = Locator::profiler::value().BeginScoped(Profiler::Stage::ModPlantsDraw);
	// each part's time for the frame stats (debug readouts only: the real clock times the pass, it decides nothing drawn)
	auto partFrom = std::chrono::steady_clock::now();
	const auto endPart = [this, &partFrom](size_t part) {
		const auto now = std::chrono::steady_clock::now();
		_mods->plantStats.partsMs.at(part) = std::chrono::duration<float, std::milli>(now - partFrom).count();
		partFrom = now;
	};
	const auto kinds = Locator::modScripts::value().Plants();
	if (kinds.empty())
	{
		return;
	}
	// the setup's own steps, logged when it is slow (debug readouts only, as the parts)
	std::array<float, 4> setupMs {};
	auto stepFrom = partFrom;
	const auto setupStep = [&stepFrom, &setupMs](size_t step) {
		const auto now = std::chrono::steady_clock::now();
		setupMs.at(step) = std::chrono::duration<float, std::milli>(now - stepFrom).count();
		stepFrom = now;
	};
	const auto* program = _shaderManager->LoadOnDemand("Plant");
	if (program == nullptr)
	{
		return;
	}
	MakeModPlantsCache();
	setupStep(0);
	auto& textures = Locator::resources::value().GetTextures();
	const auto& meshes = Locator::resources::value().GetMeshes();
	// each kind's sprite and its width for its height, or its mesh and its height
	// (the frame's lists kept between frames, their room reused)
	auto& sprites = _mods->plantFrame.sprites;
	sprites.assign(kinds.size(), nullptr);
	auto& aspects = _mods->plantFrame.aspects;
	aspects.assign(kinds.size(), 1.0f);
	// a tinted kind's tint picture (mod_plants::TintOf)
	auto& tints = _mods->plantFrame.tints;
	tints.assign(kinds.size(), nullptr);
	auto& models = _mods->plantFrame.models;
	models.assign(kinds.size(), nullptr);
	auto& modelHeights = _mods->plantFrame.modelHeights;
	modelHeights.assign(kinds.size(), 1.0f);
	for (size_t k = 0; k < kinds.size(); ++k)
	{
		if (!kinds[k].mesh.empty())
		{
			const auto id = entt::hashed_string((kinds[k].mod + ":" + kinds[k].mesh).c_str()).value();
			if (meshes.Contains(id))
			{
				models[k] = &*meshes.Handle(id);
				modelHeights[k] = models[k]->GetBoundingBox().Size().y;
			}
			continue;
		}
		if (kinds[k].texture.empty())
		{
			continue;
		}
		const auto id = entt::hashed_string((kinds[k].mod + ":" + kinds[k].texture).c_str()).value();
		if (textures.Contains(id))
		{
			sprites[k] = &*textures.Handle(id);
			const auto size = sprites[k]->GetResolution();
			aspects[k] = size.y > 0 ? static_cast<float>(size.x) / static_cast<float>(size.y) : 1.0f;
		}
		const auto tintId =
		    entt::hashed_string((kinds[k].mod + ":" + kinds[k].texture + std::string(mod_plants::k_TintSuffix)).c_str())
		        .value();
		if (kinds[k].tinted && sprites[k] != nullptr && textures.Contains(tintId))
		{
			tints[k] = &*textures.Handle(tintId);
		}
	}
	setupStep(1);
	const auto& island = Locator::terrainSystem::value();
	const auto [distance, density] = Locator::modScripts::value().PlantsView();
	// the land and the kinds: either changing makes every cell again
	auto token = (_mods->plantLand << 32U) ^ (static_cast<uint64_t>(kinds.size()) << 16U) ^
	             static_cast<uint64_t>(reinterpret_cast<uintptr_t>(kinds.data()) & 0xFFFFU);
	// and what makes a cell's plants (the groups' settings change them): their densities, heights, slopes and shapes,
	// whose rows a cell keeps
	token = (token * 0x100000001B3ULL) ^ mod_plants::CellsToken(kinds);
	// and the land's materials' words, which the kinds of words grow by: taken again only when they are resolved again
	_mods->TakeLandWords(Locator::modScripts::value().MaterialWordsOfLand(),
	                     Locator::modScripts::value().MaterialWordsRevision());
	token = (token * 0x100000001B3ULL) ^ static_cast<uint64_t>(_mods->plantWordsRevision.value_or(0));
	const auto origin = camera.GetOrigin();
	// the cells around a cell read for the kinds that grow only near fresh water, a cell 10 m across
	float farthestFromFreshWater = 0.0f;
	for (const auto& kind : kinds)
	{
		farthestFromFreshWater = std::max(farthestFromFreshWater, kind.nearFreshWater);
	}
	// (and the shore's reach, for the biomes' beaches by fresh water, when a kind grows by its biomes)
	const bool anyBiomes = std::ranges::any_of(kinds, [](const mod_plants::Kind& kind) { return kind.biomes.any(); });
	if (anyBiomes)
	{
		farthestFromFreshWater = std::max(farthestFromFreshWater, mod_biomes::k_ShoreDistance);
	}
	const int freshWaterReach = static_cast<int>(std::ceil(farthestFromFreshWater / 10.0f));
	// each material's figure boxes (a drawing painted in its own texture), found once a land, with its load
	FindPlantFigures();
	setupStep(2);
	// the game's step since the last drawn frame (at most a quarter of a second; none while paused), for the wind, the
	// hand's bending and the footprints' fade: the frame step the game gives the draw, never the real clock, so the same
	// frames draw the same plants; drawing only, never saved or hashed
	const float seconds = graphics::mod_plants_pass::StepSeconds(frameGameMs);
	// the plants' clock the footprints' shares fade by, on the same steps
	_mods->plantClock += seconds;
	// the game's wind where the camera is, read without changing the weather (no climate made, no cell recomputed), eased
	// on the frames' steps: drawing only
	const auto gameWind = weather::PeekWindAt({origin.x, 0.0f, origin.z});
	_mods->plantWind = graphics::mod_plants_pass::NextWind(_mods->plantWind, {gameWind.x, gameWind.z}, seconds);
	const float windStrength = Locator::modScripts::value().PlantsWind();
	// a few cells made a frame, so a camera's jump or pan costs no frame much (16: a 20 m/s pan's growing peaked near
	// 1.7 ms a frame at 32)
	// the frame rate held (user, 2026-12-13: FPS first): fewer plants while the frames run over the target, and fewer
	// cells made a frame, so a moving camera's remakes spread over more frames
	{
		const auto target = Locator::modScripts::value().PlantsFrameTarget();
		const auto now = std::chrono::steady_clock::now();
		// (no frame of its own behind the loading screen: the next drawn frame counts from itself)
		if (prepare)
		{
			_mods->plantsLastFrame.reset();
		}
		else if (target == 0)
		{
			_mods->plantsAuto = {};
		}
		else if (_mods->plantsLastFrame.has_value())
		{
			const float frameMs = std::chrono::duration<float, std::milli>(now - *_mods->plantsLastFrame).count();
			_mods->plantsAuto =
			    graphics::mod_plants_pass::StepAutoShare(_mods->plantsAuto, frameMs, 1000.0f / static_cast<float>(target));
		}
		if (!prepare)
		{
			_mods->plantsLastFrame = now;
		}
	}
	constexpr size_t k_MostNewCellsWhole = 16;
	constexpr size_t k_LeastNewCells = 2;
	// (all of them, behind the loading screen, as a land's camera is made ready)
	const size_t mostNewCells =
	    prepare ? std::numeric_limits<size_t>::max()
	            : std::max(k_LeastNewCells,
	                       static_cast<size_t>(std::lround(static_cast<float>(k_MostNewCellsWhole) * _mods->plantsAuto.share)));
	// what the plants read of the land, as plain reads (mod_plants::LandReads, the same a tool reads from a land's file)
	mod_plants::LandReads landReads {
	    .material = [](glm::u16vec2 at) { return ecs::terrain_material::AtCell(at); },
	    .cell = [&island](glm::u16vec2 at) -> const lnd::LNDCell* {
		    return ecs::terrain_material::HasLandBlock(at) ? &island.GetCell(at) : nullptr;
	    },
	    .altitude = [&island](const lnd::LNDCell& landCell) { return island.GetCellAltitude(landCell); },
	    .noise = [](glm::u16vec2 at) { return Locator::terrainSystem::value().GetNoise(glm::u8vec2(at)); },
	    .heightAt = [&island](glm::vec2 place) { return island.GetHeightAt(place); },
	    // the climates' temperature, read without changing the weather (no climate made, no storm in it): drawing only
	    .temperatureAt = [](glm::vec3 place) { return weather::PeekClimateTemperatureAt(place); },
	    // the land's fresh water: its bodies cut off from the sea, its rivers and its fresh-water ambient types
	    .freshWater =
	        [this](glm::u16vec2 at) {
		        const auto index = (static_cast<size_t>(at.x) * static_cast<size_t>(_mods->plantMapSide)) + at.y;
		        return index < _mods->plantFresh.size() && _mods->plantFresh[index];
	        },
	    // the cells the river beds lie over, whose waterline is read from the beds' own triangles
	    .riverBed =
	        [this](glm::u16vec2 at) {
		        const auto index = (static_cast<size_t>(at.x) * static_cast<size_t>(_mods->plantMapSide)) + at.y;
		        return index < _mods->plantBeds.size() && _mods->plantBeds[index];
	        },
	    .countries = island.GetCountries(),
	    .materials = island.GetMaterialInfo(),
	    // (the land's own cells a side, the maps' too)
	    .side = island.GetCellsPerSide(),
	};
	setupStep(3);
	endPart(0);
	if (_mods->plantStats.partsMs[0] >= 50.0f)
	{
		SPDLOG_LOGGER_INFO(spdlog::get("graphics"),
		                   "Mods: plants: slow setup (ms): programs and cache {:.2f}, kinds' pictures and meshes {:.2f}, "
		                   "figures {:.2f}, the rest {:.2f}",
		                   setupMs[0], setupMs[1], setupMs[2], setupMs[3]);
	}
	// the land's fresh water, made once a land and for the Serapeum Library's river rules (mod_plants::FreshWaterMapOf)
	// and the land's river beds, which its script makes after the land's load (made again as they change); after the
	// land's first, its maps made again a step a frame (LandMapsJob), those in use kept and drawn until all are made
	// the reads' own steps before the cache, logged when they are slow (debug readouts only, as the parts)
	std::array<float, 7> beforeMs {};
	auto beforeFrom = partFrom;
	const auto beforeStep = [&beforeFrom, &beforeMs](size_t step) {
		const auto now = std::chrono::steady_clock::now();
		beforeMs.at(step) += std::chrono::duration<float, std::milli>(now - beforeFrom).count();
		beforeFrom = now;
	};
	const auto rules = Locator::modScripts::value().FreshWaterRules();
	const auto rivers = ecs::land_prints::RiverBedsToken();
	beforeStep(0);
	const bool landsFirst = _mods->plantFreshLand != _mods->plantLand || _mods->plantFresh.empty();
	if (!landsFirst && (!(_mods->plantFreshRules == rules) || _mods->plantFreshRivers != rivers))
	{
		auto& job = _mods->landMapsJob;
		if (!job.has_value() || !(job->rules == rules) || job->rivers != rivers)
		{
			job = ModPassesState::LandMapsJob {.rules = rules, .rivers = rivers};
		}
		// (the job's own fresh water and sea's nearness read by its later steps)
		auto jobReads = landReads;
		const auto side = static_cast<size_t>(landReads.side);
		jobReads.freshWater = [&job, side](glm::u16vec2 at) {
			const auto index = (static_cast<size_t>(at.x) * side) + at.y;
			return index < job->fresh.size() && job->fresh[index];
		};
		jobReads.seaNear = [&job, side](glm::u16vec2 at) {
			const auto index = (static_cast<size_t>(at.x) * side) + at.y;
			return index < job->seaNear.size() && job->seaNear[index];
		};
		switch (job->step++)
		{
		case 0:
			job->riverBeds = ecs::land_prints::RiverBedTriangles();
			job->fresh = mod_plants::FreshWaterMapOf(landReads, rules, job->riverBeds);
			beforeStep(1);
			break;
		case 1:
			job->beds = mod_plants::RiverBedMapOf(job->riverBeds, landReads.side);
			job->bedIndex = mod_plants::RiverBedIndexOf(ecs::land_prints::RiverChannelTriangles());
			beforeStep(2);
			break;
		case 2:
			job->seaNear = mod_plants::SeaNearMapOf(jobReads);
			beforeStep(3);
			break;
		default:
			// all made: swapped in at once
			_mods->plantDesertLand = mod_plants::DesertLandOf(jobReads);
			beforeStep(4);
			_mods->plantFresh = std::move(job->fresh);
			_mods->plantBeds = std::move(job->beds);
			_mods->plantBedIndex = std::move(job->bedIndex);
			_mods->plantSeaNear = std::move(job->seaNear);
			_mods->plantMapSide = landReads.side;
			_mods->plantFreshRules = rules;
			_mods->plantFreshRivers = rivers;
			job.reset();
			break;
		}
	}
	if (landsFirst)
	{
		_mods->landMapsJob.reset();
		// (the maps made at the land's own side, which their reads below index them by)
		_mods->plantMapSide = landReads.side;
		const auto riverBeds = ecs::land_prints::RiverBedTriangles();
		_mods->plantFresh = mod_plants::FreshWaterMapOf(landReads, rules, riverBeds);
		beforeStep(1);
		_mods->plantBeds = mod_plants::RiverBedMapOf(riverBeds, landReads.side);
		// the waterline of a stream: the edge of its channel, its water, narrower than the bed's strip
		_mods->plantBedIndex = mod_plants::RiverBedIndexOf(ecs::land_prints::RiverChannelTriangles());
		beforeStep(2);
		_mods->plantFreshLand = _mods->plantLand;
		_mods->plantFreshRules = rules;
		_mods->plantFreshRivers = rivers;
		// and where the sea is near, by that fresh water (mod_plants::SeaNearMapOf), and whether the land is a desert
		// land (mod_plants::DesertLandOf), by both
		_mods->plantSeaNear = mod_plants::SeaNearMapOf(landReads);
		beforeStep(3);
		landReads.seaNear = [this](glm::u16vec2 at) {
			const auto index = (static_cast<size_t>(at.x) * static_cast<size_t>(_mods->plantMapSide)) + at.y;
			return index < _mods->plantSeaNear.size() && _mods->plantSeaNear[index];
		};
		_mods->plantDesertLand = mod_plants::DesertLandOf(landReads);
		beforeStep(4);
	}
	landReads.seaNear = [this](glm::u16vec2 at) {
		const auto index = (static_cast<size_t>(at.x) * static_cast<size_t>(_mods->plantMapSide)) + at.y;
		return index < _mods->plantSeaNear.size() && _mods->plantSeaNear[index];
	};
	landReads.desertLand = _mods->plantDesertLand;
	landReads.words = _mods->plantWords;
	// whether the land is volcanic (its generic ground volcanic too), read once a land
	if (_mods->plantVolcanicLandOf != _mods->plantLand)
	{
		_mods->plantVolcanicLand = mod_plants::VolcanicLandOf(landReads);
		_mods->plantVolcanicLandOf = _mods->plantLand;
	}
	beforeStep(5);
	landReads.volcanicLand = _mods->plantVolcanicLand;
	const auto madeBefore = _mods->plantCache->Made();
	// the footprints (buildings, fields, the land's prints) and the banks' (the river beds left out, their channels in)
	// whose triangles come within the margin of a cell: each block's read once, again only when the land marks it
	// changed (below), and a plant's share of them reckoned at its foot as its cell is made (PlacedPlant::print)
	const float printMargin = std::max(Locator::modScripts::value().PlantsFootprintMargin(), 0.5f);
	_mods->PollPrintBlocks(printMargin);
	// (the blocks kept beyond the plants' reach let go as they grow many: a land of 64 by 64 blocks keeps none far)
	_mods->TrimPrintBlocks({origin.x, origin.z},
	                       (distance * graphics::mod_plants_pass::k_KeptReach) + printMargin + (2.0f * 160.0f));
	beforeStep(6);
	const auto printsNear = [this, printMargin](glm::u16vec2 cell, std::vector<mod_plants::PrintTriangle>& prints,
	                                            std::vector<mod_plants::PrintTriangle>& banks) {
		_mods->PrintsNear(cell, printMargin, prints, banks);
	};
	// a plant's share: of the banks for a sprite kind by fresh water, of the footprints for the others
	const auto printShareOf = [&kinds, printMargin](const graphics::mod_plants_pass::PlacedPlant& plant,
	                                                std::span<const mod_plants::PrintTriangle> prints,
	                                                std::span<const mod_plants::PrintTriangle> banks) {
		return ModPassesState::PlantPrintShare(plant, kinds, printMargin, prints, banks);
	};
	float printsInCellsMs = 0.0f;
	// the cells made this frame, the nearest first, until 2 ms have gone into them (at least a few plants): a moving
	// camera's remakes spread over frames instead of making the frame slow, a cell's making going on over the next
	// frames when its time runs out (its plants placed in the same order, so the cell is the one a single making gives);
	// the real clock decides only when a cell comes, never what it grows
	// (50 ms a call behind the loading screen, the screen drawn between calls)
	const auto k_MakingTime = std::chrono::microseconds(prepare ? 50000 : 2000);
	const auto makingUntil = std::chrono::steady_clock::now() + k_MakingTime;
	// (the land's reads before the cache, timed from the part's start)
	std::array<float, 5> makingMs {};
	makingMs.at(0) = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - partFrom).count();
	if (makingMs.at(0) >= 4.0f)
	{
		SPDLOG_LOGGER_INFO(spdlog::get("graphics"),
		                   "Mods: plants: slow reads before the cache (ms): rules {:.2f}, fresh water {:.2f}, river beds "
		                   "{:.2f}, sea near {:.2f}, desert {:.2f}, volcanic and the rest {:.2f}, footprint blocks {:.2f}",
		                   beforeMs[0], beforeMs[1], beforeMs[2], beforeMs[3], beforeMs[4], beforeMs[5], beforeMs[6]);
	}
	const ModPassesState::PlantMakingInputs making {.kinds = kinds,
	                                                .landReads = landReads,
	                                                .island = island,
	                                                .token = token,
	                                                .density = density,
	                                                .freshWaterReach = freshWaterReach,
	                                                .printMargin = printMargin,
	                                                .printsInCellsMs = printsInCellsMs,
	                                                .makingMs = makingMs};
	const auto cacheFrom = std::chrono::steady_clock::now();
	_mods->plantCache->UpdateInParts(
	    {origin.x, origin.z}, {.distance = distance, .density = density, .side = landReads.side}, token, mostNewCells,
	    [&](glm::u16vec2 cell, size_t from, std::vector<graphics::mod_plants_pass::PlacedPlant>& placed,
	        std::optional<std::chrono::steady_clock::time_point> until) {
		    return _mods->MakePlantCellPart(making, cell, from, placed, until);
	    },
	    makingUntil);
	// (the cache's own walk: the cache's time less its cells' parts)
	makingMs.at(1) =
	    std::max(0.0f, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - cacheFrom).count() -
	                       makingMs.at(2) - makingMs.at(3) - makingMs.at(4));
	_mods->plantStats.makingMs = makingMs;
	// the frame stats' cells: those kept and those this frame made (debug readouts only)
	_mods->plantStats.cellsKept = static_cast<uint32_t>(_mods->plantCache->Cells().size());
	_mods->plantStats.cellsMade = static_cast<uint32_t>(_mods->plantCache->Made() - madeBefore);
	endPart(1);
	// (the footprints' part of the cells made, timed within it)
	_mods->plantStats.partsMs.at(2) = printsInCellsMs;
	// made ready only: nothing drawn, the cells left counted
	if (prepare)
	{
		// and their rows, made behind the loading screen, so the land's first frame does not make every cell's at once
		_mods->KeepPlantCellRows(modelHeights);
		_mods->plantsCellsMissing = _mods->plantCache->Missing() + (_mods->plantCache->Making() ? 1U : 0U);
		return;
	}
	// the plants near the player's hand bent away from it and along its movement, then springing back, by the hand's
	// trail (its last samples, each weighed by its age), on the GPU for the sprites: drawing only, on the game's frame
	// steps, never saved or hashed
	const auto [bendRadius, bendStrength] = Locator::modScripts::value().PlantsBend();
	{
		std::optional<graphics::mod_plants_pass::HandSample> now;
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
			now->above = hand->y - island.GetHeightAt(now->point);
			if (_mods->plantHandLast.has_value() && seconds > 0.0f)
			{
				now->velocity = glm::vec2(hand->x - _mods->plantHandLast->x, hand->z - _mods->plantHandLast->z) / seconds;
			}
		}
		_mods->plantHandLast = hand;
		// a paused frame keeps the trail as it was
		if (seconds > 0.0f || !hand.has_value())
		{
			_mods->plantTrail = graphics::mod_plants_pass::NextHandTrail(_mods->plantTrail, now, seconds);
		}
	}
	// the trail for the sprites' shader (vs_plant.sc's TrailBend): each sample's point, height and weight, its speed,
	// and the grass mod's radius and strength with the samples' count
	std::array<glm::vec4, graphics::mod_plants_pass::k_HandTrail> u_plantHand {};
	std::array<glm::vec4, graphics::mod_plants_pass::k_HandTrail> u_plantHandMove {};
	for (size_t i = 0; i < _mods->plantTrail.count; ++i)
	{
		const auto& sample = _mods->plantTrail.samples.at(i);
		u_plantHand.at(i) = {sample.point, sample.above, graphics::mod_plants_pass::TrailWeight(sample.age)};
		u_plantHandMove.at(i) = {sample.velocity, 0.0f, 0.0f};
	}
	const glm::vec4 u_plantHandBend = {bendRadius, bendStrength, static_cast<float>(_mods->plantTrail.count), 0.0f};
	endPart(3);
	// a footprint come or gone: the blocks the land marks changed read again, and only the kept cells within the margin
	// of their triangles, before or after, given their plants' shares again, faded from what they showed over a second
	// (PrintChanged); another margin gives every kept cell's plants theirs again
	{
		const auto reshare = [&](glm::vec2 low, glm::vec2 high) {
			_mods->plantCache->ChangeCellsIn(
			    low, high, [&](glm::u16vec2 cell, std::vector<graphics::mod_plants_pass::PlacedPlant>& plants) {
				    std::vector<mod_plants::PrintTriangle> prints;
				    std::vector<mod_plants::PrintTriangle> banks;
				    printsNear(cell, prints, banks);
				    // a cell whose plants all keep their shares, their fades over, is left as it is: it draws the same
				    // pixels, and its rows are not made and sent again
				    auto& shares = _mods->plantFrame.reshares;
				    shares.clear();
				    bool settled = true;
				    for (const auto& plant : plants)
				    {
					    shares.push_back(printShareOf(plant, prints, banks));
					    settled =
					        settled && graphics::mod_plants_pass::PrintSettledAt(plant.print, shares.back(), _mods->plantClock);
				    }
				    if (settled)
				    {
					    return false;
				    }
				    for (size_t i = 0; i < plants.size(); ++i)
				    {
					    plants[i].print =
					        graphics::mod_plants_pass::PrintChanged(plants[i].print, shares[i], _mods->plantClock);
				    }
				    return true;
			    });
		};
		if (printMargin != _mods->plantPrintsMargin)
		{
			if (_mods->plantPrintsMargin >= 0.0f)
			{
				reshare(glm::vec2(-1.0e9f), glm::vec2(1.0e9f));
			}
			_mods->plantPrintsMargin = printMargin;
		}
		// the blocks changed (PollPrintBlocks), oldest first, in 2 ms a frame (50 behind the loading screen) and at least
		// one box a frame: a burst of changes (a town flattened, a land's first frames) spreads over frames, a cell not
		// reached yet showing its shares as they were for a frame or two
		const auto reshareUntil = std::chrono::steady_clock::now() + std::chrono::microseconds(prepare ? 50000 : 2000);
		graphics::mod_plants_pass::DrainInTime(
		    _mods->printChanged, [&reshare](const auto& box) { reshare(box.first, box.second); },
		    [reshareUntil]() { return std::chrono::steady_clock::now() >= reshareUntil; });
	}
	// for the shaders, the plants' clock the shares fade by, and whether the debug switch leaves the footprints out
	const bool noFootprints = Locator::config::value().modPlantsNoFootprints;
	const glm::vec4 u_plantPrints = {_mods->plantClock, graphics::mod_plants_pass::k_PrintFadeSeconds,
	                                 noFootprints ? -1.0f : 1.0f, 0.0f};
	// the camera's right along the ground, which the quads face across
	const auto right = camera.GetRight();
	const glm::vec2 across(right.x, right.z);
	const float length = glm::length(across);
	const glm::vec4 u_plantRight =
	    length > 0.0f ? glm::vec4(across.x / length, 0.0f, across.y / length, 0.0f) : glm::vec4(1.0f, 0.0f, 0.0f, 0.0f);
	// the land's light at each plant's foot, and its block texture's colour for the tinted kinds, read as the land pass
	// reads them (this frame's cells, or the loaded ones before the first frame's)
	const auto cellMapSize = glm::vec2(island.GetCellMap().GetResolution());
	const glm::vec4 u_cellMap = {island.GetExtent().minimum, cellMapSize};
	const auto* blockTexture = island.GetBlockTexture();
	const glm::vec4 u_plantGround =
	    blockTexture != nullptr ? glm::vec4(island.GetExtent().minimum, island.GetExtent().maximum) : glm::vec4(0.0f);
	const glm::vec4 u_haze = _hazeUniforms[0];
	const glm::vec4 u_hazeColour = _hazeUniforms[1];
	// how far a sprite's colour is pulled towards its ground's at its foot: none by day, rising over the dusk to
	// three quarters at night (the sky's stage: 0 day, 1 dusk, 2 night)
	constexpr float k_MostNightPull = 0.75f;
	const float skyStage = Locator::dayNightClock::has_value() ? Locator::dayNightClock::value().Clock().SkyType() : 0.0f;
	const glm::vec4 u_plantNight {std::clamp(skyStage * 0.5f, 0.0f, 1.0f) * k_MostNightPull, 0.0f, 0.0f, 0.0f};
	// the camera's place and the drawing distance, for the tilt towards a camera above and the fade at the distance
	const glm::vec4 u_plantView = {origin.x, origin.y, origin.z, distance};
	endPart(4);
	// the kept cells' rows: each cell's sprites in a static buffer of its own, made once as the cell is made and dropped
	// with it, its plants sorted by kind and pick (SortForPrefix), so a kind drawn at a share is its first rows; what each
	// cell holds summed for the budget (WeightOf)
	constexpr uint16_t k_Stride = sizeof(glm::vec4) * graphics::mod_plants_pass::k_SpriteRowVectors;
	const auto& cells = _mods->plantCache->Cells();
	_mods->KeepPlantCellRows(modelHeights);
	endPart(5);
	// fewer plants farther off (DistanceShare, in the shader for the sprites), and no more than the grass mod's budget a
	// frame, thinned evenly by each plant's own pick (BudgetShare): what would be drawn reckoned by cell, from its plants
	// summed and the distance to their mean place
	const glm::vec3 eye(origin);
	// the cells the view sees first: a cell outside it draws nothing, nor one kept beyond the reach for a camera coming
	// back; the budget is then of those alone, the most drawn a frame, none of it going to the cells behind the camera
	const auto frustum = graphics::view_frustum::FromViewProjection(camera.GetViewProjectionMatrix());
	auto& seenWeights = _mods->plantFrame.seenWeights;
	seenWeights.clear();
	for (auto& [cell, kept] : _mods->plantCellRows)
	{
		kept.seen = _mods->plantCache->InReach(cell) &&
		            (Locator::config::value().modPlantsNoCulling ||
		             graphics::view_frustum::SeesSphere(frustum, kept.weight.boundsCentre, kept.weight.boundsRadius));
		if (kept.seen)
		{
			seenWeights.push_back(kept.weight);
		}
	}
	const double wanted = graphics::mod_plants_pass::WantedOf(seenWeights, eye, distance);
	// eased from the last frame's (none behind the loading screen), so the plants at the cut grow in or shrink away
	// over frames as the share moves (the shaders' soft cut, mod_plants_pass::ThinScale)
	const float frameShare =
	    graphics::mod_plants_pass::BudgetShare(wanted, Locator::modScripts::value().PlantsBudget()) * _mods->plantsAuto.share;
	_mods->plantsDrawnShare =
	    prepare ? frameShare : graphics::mod_plants_pass::EaseShare(_mods->plantsDrawnShare, frameShare, seconds);
	const float budgetShare = _mods->plantsDrawnShare;
	_mods->plantStats.budgetLimited = budgetShare < 1.0f;
	_mods->plantStats.budgetShare = budgetShare;
	_mods->plantStats.wanted = wanted;
	// the sprites' thinning as the shader does it: their pick below the distance's share times the budget's
	const glm::vec4 u_plantThin = {budgetShare, graphics::mod_plants_pass::k_ThinFrom,
	                               graphics::mod_plants_pass::k_FarSpriteShare, graphics::mod_plants_pass::k_ThinBand};
	// the meshes' rows each frame, copied from their cells' kept rows: only a kind's plants below the budget's share, the
	// first of its sorted ones (its shader thins them with the distance and the footprints, and the wind and the hand's
	// trail shear them)
	// (each kind's rows gathered again only when what it takes changed: the cells seen, each cell's making and how many
	// of each range it draws; the same as the last frame's, the kind's kept rows are drawn as they are)
	_mods->plantMeshRows.resize(kinds.size());
	auto& meshTakes = _mods->plantFrame.meshTakes;
	meshTakes.resize(kinds.size());
	for (auto& takes : meshTakes)
	{
		takes.clear();
	}
	auto& meshSignatures = _mods->plantFrame.meshSignatures;
	meshSignatures.assign(kinds.size(), 0xCBF29CE484222325ULL);
	for (auto& [cell, kept] : _mods->plantCellRows)
	{
		if (!kept.seen)
		{
			continue;
		}
		const auto& plants = cells.at(cell);
		for (const auto& range : kept.ranges)
		{
			if (!range.mesh || models[range.kind] == nullptr)
			{
				continue;
			}
			const auto drawn = graphics::mod_plants_pass::DrawnPrefix(
			    plants, range, budgetShare * graphics::mod_plants_pass::CellShare(kept.weight, eye, distance, range.mesh));
			if (drawn == 0)
			{
				continue;
			}
			meshTakes[range.kind].emplace_back(kept.meshRows.data() + range.firstMeshRow, static_cast<uint32_t>(drawn));
			auto& signature = meshSignatures[range.kind];
			for (const uint64_t part : {static_cast<uint64_t>(cell), kept.madeAt, static_cast<uint64_t>(range.firstMeshRow),
			                            static_cast<uint64_t>(drawn)})
			{
				signature = (signature ^ part) * 0x100000001B3ULL;
			}
		}
	}
	auto& meshKinds = _mods->plantMeshKinds[static_cast<uint8_t>(viewId)];
	meshKinds.resize(kinds.size());
	for (size_t k = 0; k < kinds.size(); ++k)
	{
		meshKinds[k].changed = meshSignatures[k] != meshKinds[k].signature || !meshKinds[k].rows.IsValid();
		if (!meshKinds[k].changed)
		{
			continue;
		}
		meshKinds[k].signature = meshSignatures[k];
		_mods->plantMeshRows[k].clear();
		for (const auto& [first, drawn] : meshTakes[k])
		{
			_mods->plantMeshRows[k].insert(_mods->plantMeshRows[k].end(), first, first + drawn);
		}
	}
	_mods->plantStats.cells = static_cast<uint32_t>(cells.size());
	_mods->plantStats.tokenChanges = _mods->plantCache->TokenChanges();
	_mods->plantStats.densityChanges = _mods->plantCache->DensityChanges();
	_mods->plantStats.dropped = _mods->plantCache->Dropped();
	_mods->plantStats.remade = _mods->plantCache->Remade();
	_mods->plantStats.landToken = _mods->plantLand;
	_mods->plantStats.kindsAddress = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(kinds.data())) ^ kinds.size();
	_mods->plantStats.kindsToken = mod_plants::CellsToken(kinds);
	_mods->plantStats.eye = origin;
	const bool readouts = Locator::config::value().debugMode;
	// this call kept with the three before it, for the readouts
	std::shift_left(_mods->plantEyes.begin(), _mods->plantEyes.end(), 1);
	_mods->plantEyes.back() = {.call = ++_mods->plantCalls,
	                           .view = static_cast<uint8_t>(viewId),
	                           .eye = origin,
	                           .ownEye = camera.GetOriginZoomer().GetCurrentValue(),
	                           .viewEye = readouts
	                                          ? glm::vec3(glm::inverse(camera.GetViewMatrix(Camera::Interpolation::Current))[3])
	                                          : glm::vec3(0.0f),
	                           .drawnOrigin = camera.GetDrawnOrigin(),
	                           .drawnView = camera.HasDrawnView()};
	_mods->plantStats.eyes = _mods->plantEyes;
	_mods->plantStats.calls = _mods->plantCalls;
	_mods->plantStats.wind = glm::length(_mods->plantWind.velocity);
	// the readout's nearest plant: the nearest of the plants of the kept cell nearest the camera along the ground (only
	// in debug mode, where the Mods menu shows it)
	if (readouts)
	{
		const graphics::mod_plants_pass::PlacedPlant* nearest = nullptr;
		float nearestAway = std::numeric_limits<float>::max();
		const ModPassesState::PlantCellRows* nearestCell = nullptr;
		uint32_t nearestNumber = 0;
		for (const auto& [cell, kept] : _mods->plantCellRows)
		{
			const float away = glm::distance(glm::vec2(eye.x, eye.z), glm::vec2(kept.weight.centre.x, kept.weight.centre.z));
			if (nearestCell == nullptr || away < nearestAway)
			{
				nearestCell = &kept;
				nearestNumber = cell;
				nearestAway = away;
			}
		}
		if (nearestCell != nullptr)
		{
			nearestAway = std::numeric_limits<float>::max();
			for (const auto& plant : cells.at(nearestNumber))
			{
				const float away = glm::distance(eye, glm::vec3(plant.foot));
				if (away < nearestAway)
				{
					nearest = &plant;
					nearestAway = away;
				}
			}
		}
		if (nearest != nullptr)
		{
			_mods->plantStats.nearestFoot = nearest->foot;
			_mods->plantStats.nearestLand = island.GetHeightAt({nearest->foot.x, nearest->foot.z});
			_mods->plantStats.nearestPrintShare = graphics::mod_plants_pass::PrintShareNow(nearest->print, _mods->plantClock);
		}
	}
	// the wind for the sprites' sway (vs_plant.sc's WindSway): its velocity, its gusts' place and the setting's strength
	const glm::vec4 u_plantWind = {_mods->plantWind.velocity.x, _mods->plantWind.velocity.y, _mods->plantWind.phase,
	                               windStrength};
	// a kind's sprite, its textures and uniforms, then one instanced draw of its rows: cut out, written in depth, drawn
	// after the land as an opaque object, so no sort
	// a kind's sprite, its textures, uniforms, quad and state bound once, then one instanced draw for each of its cells'
	// ranges, each keeping the bindings and changing only its rows (the last letting them all go): cut out, written in
	// depth, drawn after the land as an opaque object, so no sort
	const auto bindKind = [&](size_t k) {
		program->SetTextureSampler("s_diffuse", 0, *sprites[k]);
		// the tint picture, or the sprite itself where it is not read
		program->SetTextureSampler("s_tint", 1, tints[k] != nullptr ? *tints[k] : *sprites[k]);
		program->SetTextureSampler("s_landLightTable", 2, fromBgfx(_landLightTexture.Get())); // vs
		if (_landCellsTexture.IsValid() && glm::vec2(_landCellsSize) == cellMapSize)
		{
			program->SetTextureSampler("s_landCells", 3, fromBgfx(_landCellsTexture.Get())); // vs
		}
		else
		{
			program->SetTextureSampler("s_landCells", 3, island.GetCellMap()); // vs
		}
		program->SetTextureSampler("s_plantGround", 4, blockTexture != nullptr ? *blockTexture : *sprites[k]); // vs
		program->SetUniformValue("u_cellMap", &u_cellMap);
		program->SetUniformValue("u_plantGround", &u_plantGround);
		const glm::vec4 u_plantCutout = {0.5f, tints[k] != nullptr ? 1.0f : 0.0f, kinds[k].tintGain, kinds[k].saturation};
		// 0 a billboard, 1 a plane, 2 a flat sprite
		const bool shallows = kinds[k].inShallows > 0.0f;
		const glm::vec4 u_plantShape = {kinds[k].flat ? 2.0f : (kinds[k].billboard ? 0.0f : 1.0f),
		                                kinds[k].darkGround ? 1.0f : 0.0f, shallows ? 1.0f : 0.0f, 0.0f};
		program->SetUniformValue("u_plantShape", &u_plantShape);
		program->SetUniformValue("u_plantRight", &u_plantRight);
		// drawn to its section's share of the draw distance (its group's `<group>_distance`)
		const glm::vec4 u_plantViewOfKind(glm::vec3(u_plantView), u_plantView.w * kinds[k].distanceShare);
		program->SetUniformValue("u_plantView", &u_plantViewOfKind);
		program->SetUniformValue("u_plantWind", &u_plantWind);
		program->SetUniformValue("u_plantThin", &u_plantThin);
		program->SetUniformValue("u_plantHand", u_plantHand.data(), static_cast<uint16_t>(u_plantHand.size()));
		program->SetUniformValue("u_plantHandMove", u_plantHandMove.data(), static_cast<uint16_t>(u_plantHandMove.size()));
		program->SetUniformValue("u_plantHandBend", &u_plantHandBend);
		program->SetUniformValue("u_plantPrints", &u_plantPrints);
		program->SetUniformValue("u_plantCutout", &u_plantCutout);
		program->SetUniformValue("u_plantNight", &u_plantNight);
		program->SetUniformValue("u_haze", &u_haze);
		program->SetUniformValue("u_hazeColour", &u_hazeColour);
		bgfx::setVertexBuffer(0, _mods->plantQuad);
		bgfx::setIndexBuffer(_mods->plantQuadIndices);
		// a kind in the shallows blended over the sea by the land's coast alpha at its plants' feet, as the land is
		bgfx::setState(shallows ? graphics::mod_plants_pass::k_ShallowsSpriteState : graphics::mod_plants_pass::k_SpriteState);
	};
	// a kind's draws: each kept cell's range of its static rows (the hand's bend is the shader's)
	// each kind's plants drawn, with the frame stats on only
	if (Locator::config::value().frameStatsInterval > 0)
	{
		_mods->plantStats.drawnByKind.assign(kinds.size(), 0U);
	}
	using SpriteDraw = ModPassesState::PlantSpriteDraw;
	for (const auto& [cell, kept] : _mods->plantCellRows)
	{
		_mods->plantStats.cellsWithoutBuffer += kept.seen && !kept.slot.has_value() && !kept.spriteRows.empty() ? 1U : 0U;
	}
	_mods->plantStats.sharedBuffers =
	    static_cast<uint32_t>(std::ranges::count_if(_mods->plantChunks, [](const auto& chunk) { return chunk.IsValid(); }));
	// each kind's draws, gathered in one pass over the kept cells (not one pass a kind): each kept cell's range of its
	// static rows, its first plants below the budget's share (a cell's plants are thinned with the distance by the
	// shader; only those its nearest point keeps are sent)
	auto& drawsOf = _mods->plantFrame.drawsOf;
	drawsOf.resize(kinds.size());
	for (auto& draws : drawsOf)
	{
		draws.clear();
	}
	// (each kind's signature of what it draws: the cells, their making and each range's first row and count, as the
	// meshes')
	auto& spriteSignatures = _mods->plantFrame.spriteSignatures;
	spriteSignatures.assign(kinds.size(), 0xCBF29CE484222325ULL);
	for (const auto& [cell, kept] : _mods->plantCellRows)
	{
		if (!kept.seen || kept.spriteRows.empty())
		{
			continue;
		}
		const auto& plantsOfCell = cells.at(cell);
		const float share = budgetShare * graphics::mod_plants_pass::CellShare(kept.weight, eye, distance, false);
		for (const auto& range : kept.ranges)
		{
			if (range.mesh || range.kind >= kinds.size() || sprites[range.kind] == nullptr)
			{
				continue;
			}
			const auto count = graphics::mod_plants_pass::DrawnPrefix(plantsOfCell, range, share) * range.planes;
			if (count == 0)
			{
				continue;
			}
			auto& draws = drawsOf[range.kind];
			auto& signature = spriteSignatures[range.kind];
			for (const uint64_t part : {static_cast<uint64_t>(cell), kept.madeAt, static_cast<uint64_t>(range.firstRow),
			                            static_cast<uint64_t>(count)})
			{
				signature = (signature ^ part) * 0x100000001B3ULL;
			}
			if (kept.slot.has_value())
			{
				draws.push_back({.rows = _mods->plantChunks[kept.slot->chunk].Get(),
				                 .first = kept.slot->first + range.firstRow,
				                 .count = count,
				                 .rowsFirst = range.firstRow,
				                 .sent = &kept.spriteRows});
			}
			else
			{
				draws.push_back(
				    {.first = range.firstRow, .count = count, .rowsFirst = range.firstRow, .sent = &kept.spriteRows});
			}
		}
	}
	constexpr auto k_SpriteStride = static_cast<uint16_t>(k_Stride);
	// what the frame's transient rows keep free for the rest of the frame when a kind's cells go as one draw
	constexpr uint32_t k_KeptFreeRows = 16384;
	// a kind of more rows than this goes a draw a cell from the shared buffers, which hold them already: copying them
	// all each frame would cost more than its draws
	constexpr uint32_t k_MostBatchedRows = 16384;
	auto& spriteKinds = _mods->plantSpriteKinds[static_cast<uint8_t>(viewId)];
	spriteKinds.resize(kinds.size());
	for (size_t k = 0; k < kinds.size(); ++k)
	{
		const auto& draws = drawsOf[k];
		if (draws.empty())
		{
			continue;
		}
		uint32_t total = 0;
		for (const auto& draw : draws)
		{
			total += draw.count;
		}
		bindKind(k);
		_mods->plantStats.instances += total;
		if (k < _mods->plantStats.drawnByKind.size())
		{
			_mods->plantStats.drawnByKind[k] += total;
		}
		// all its cells' rows in one draw, copied from the cells' own rows into the kind's buffer for the view, written
		// again only when what it draws changed (the same rows, in the same order, as the frame's rows held them)
		if (total <= k_MostBatchedRows)
		{
			auto& batch = spriteKinds[k];
			const bool changed = spriteSignatures[k] != batch.signature || !batch.rows.IsValid();
			if (changed && (!batch.rows.IsValid() || batch.capacity < total))
			{
				batch.capacity = std::max(total * 2U, 256U);
				batch.rows.Reset(bgfx::createDynamicVertexBuffer(batch.capacity, PlantSpriteRowLayout()));
			}
			if (batch.rows.IsValid())
			{
				if (changed)
				{
					const auto* memory = bgfx::alloc(total * static_cast<uint32_t>(k_SpriteStride));
					auto* to = memory->data;
					for (const auto& draw : draws)
					{
						const auto bytes = static_cast<size_t>(draw.count) * k_SpriteStride;
						std::memcpy(to,
						            draw.sent->data() +
						                (static_cast<size_t>(draw.rowsFirst) * graphics::mod_plants_pass::k_SpriteRowVectors),
						            bytes);
						to += bytes;
					}
					bgfx::update(batch.rows.Get(), 0, memory);
					batch.signature = spriteSignatures[k];
					_mods->plantStats.uploadBytes += static_cast<uint64_t>(total) * k_SpriteStride;
					_mods->plantStats.uploadBySource.at(2) += static_cast<uint64_t>(total) * k_SpriteStride;
				}
				bgfx::setInstanceDataBuffer(batch.rows.Get(), 0, total);
				++_mods->plantStats.draws;
				program->Submit(static_cast<bgfx::ViewId>(viewId), 0, ShaderProgram::k_DiscardAll);
				continue;
			}
			batch.signature = 0;
		}
		// (no buffer of its own: the frame's rows when they have room, else a draw a cell, from the cells' static
		// buffers)
		if (total <= k_MostBatchedRows &&
		    bgfx::getAvailInstanceDataBuffer(total + k_KeptFreeRows, k_SpriteStride) >= total + k_KeptFreeRows)
		{
			bgfx::InstanceDataBuffer sent;
			bgfx::allocInstanceDataBuffer(&sent, total, k_SpriteStride);
			auto* to = sent.data;
			for (const auto& draw : draws)
			{
				const auto bytes = static_cast<size_t>(draw.count) * k_SpriteStride;
				std::memcpy(to,
				            draw.sent->data() +
				                (static_cast<size_t>(draw.rowsFirst) * graphics::mod_plants_pass::k_SpriteRowVectors),
				            bytes);
				to += bytes;
			}
			bgfx::setInstanceDataBuffer(&sent);
			_mods->plantStats.uploadBytes += static_cast<uint64_t>(total) * k_SpriteStride;
			_mods->plantStats.uploadBySource.at(2) += static_cast<uint64_t>(total) * k_SpriteStride;
			++_mods->plantStats.draws;
			program->Submit(static_cast<bgfx::ViewId>(viewId), 0, ShaderProgram::k_DiscardAll);
			continue;
		}
		for (size_t i = 0; i < draws.size(); ++i)
		{
			const auto& draw = draws[i];
			const bool last = i + 1 == draws.size();
			if (draw.rows.idx != bgfx::kInvalidHandle)
			{
				bgfx::setInstanceDataBuffer(draw.rows, draw.first, draw.count);
			}
			else
			{
				// a cell without its static buffer: its rows of the kind sent this frame, if the frame has room
				if (bgfx::getAvailInstanceDataBuffer(draw.count, k_SpriteStride) < draw.count)
				{
					++_mods->plantStats.kindsWithoutRoom;
					// the kind's bindings let go when its last draw is the one left out
					if (last)
					{
						_shaderManager->DiscardBindings();
						bgfx::discard(BGFX_DISCARD_ALL);
					}
					continue;
				}
				bgfx::InstanceDataBuffer sent;
				bgfx::allocInstanceDataBuffer(&sent, draw.count, k_SpriteStride);
				std::memcpy(sent.data,
				            draw.sent->data() +
				                (static_cast<size_t>(draw.rowsFirst) * graphics::mod_plants_pass::k_SpriteRowVectors),
				            static_cast<size_t>(draw.count) * k_SpriteStride);
				bgfx::setInstanceDataBuffer(&sent);
				_mods->plantStats.uploadBytes += static_cast<uint64_t>(draw.count) * k_SpriteStride;
				_mods->plantStats.uploadBySource.at(2) += static_cast<uint64_t>(draw.count) * k_SpriteStride;
			}
			++_mods->plantStats.draws;
			// the kind's bindings kept for its next draw, all let go after its last
			program->Submit(static_cast<bgfx::ViewId>(viewId), 0,
			                last ? ShaderProgram::k_DiscardAll : static_cast<uint8_t>(BGFX_DISCARD_INSTANCE_DATA));
		}
	}
	// each mesh kind's plants as one instanced draw of its model, through the models' program in its plants' variant
	// (vs_plant_mesh.sc), lit and hazed as an object on the land is; its shader thins them with the distance and the
	// footprints, as the sprites', and the wind and the hand's trail shear them
	constexpr auto k_RowStride = static_cast<uint16_t>(sizeof(std::array<glm::vec4, 5>));
	// a mesh plant's row (mod_plants_pass::MeshCellRowOf) as the models' instanced draw reads it, i_data0 to i_data4
	static const bgfx::VertexLayout k_MeshRowLayout = [] {
		bgfx::VertexLayout layout;
		layout.begin()
		    .add(bgfx::Attrib::TexCoord7, 4, bgfx::AttribType::Float)
		    .add(bgfx::Attrib::TexCoord6, 4, bgfx::AttribType::Float)
		    .add(bgfx::Attrib::TexCoord5, 4, bgfx::AttribType::Float)
		    .add(bgfx::Attrib::TexCoord4, 4, bgfx::AttribType::Float)
		    .add(bgfx::Attrib::TexCoord3, 4, bgfx::AttribType::Float)
		    .end();
		return layout;
	}();
	const auto* objects = _shaderManager->LoadOnDemand("PlantMesh");
	const glm::vec4 u_plantMeshThin = {budgetShare, graphics::mod_plants_pass::k_ThinFrom,
	                                   graphics::mod_plants_pass::k_FarMeshShare, graphics::mod_plants_pass::k_ThinBand};
	for (size_t k = 0; k < kinds.size() && objects != nullptr; ++k)
	{
		const auto count = static_cast<uint32_t>(_mods->plantMeshRows[k].size());
		if (models[k] == nullptr || count == 0)
		{
			continue;
		}
		// the kind's rows kept in a buffer of its own for the view, written again only when they changed (grown to
		// twice what it needs when they outgrow it)
		auto& kept = meshKinds[k];
		if (kept.changed || !kept.rows.IsValid())
		{
			if (!kept.rows.IsValid() || kept.capacity < count)
			{
				kept.capacity = std::max(count * 2U, 256U);
				kept.rows.Reset(bgfx::createDynamicVertexBuffer(kept.capacity, k_MeshRowLayout));
			}
			if (!kept.rows.IsValid())
			{
				++_mods->plantStats.kindsWithoutRoom;
				continue;
			}
			bgfx::update(kept.rows.Get(), 0, bgfx::copy(_mods->plantMeshRows[k].data(), count * k_RowStride));
			_mods->plantStats.uploadBytes += static_cast<uint64_t>(count) * k_RowStride;
			_mods->plantStats.uploadBySource.at(3) += static_cast<uint64_t>(count) * k_RowStride;
		}
		// the plants drawn: with the frame stats on, only the rows the shader keeps, reckoned as it does (the readouts
		// only); else every row sent
		const auto drawnOfKind =
		    Locator::config::value().frameStatsInterval > 0
		        ? graphics::mod_plants_pass::KeptMeshRows(_mods->plantMeshRows[k], glm::vec3(origin), distance, budgetShare,
		                                                  _mods->plantClock, !noFootprints)
		        : count;
		_mods->plantStats.instances += drawnOfKind;
		if (k < _mods->plantStats.drawnByKind.size())
		{
			_mods->plantStats.drawnByKind[k] += drawnOfKind;
		}
		++_mods->plantStats.draws;
		const glm::vec4 u_plantMesh = {modelHeights[k], 0.0f, 0.0f, 0.0f};
		// drawn to its section's share of the draw distance (its group's `<group>_distance`)
		const glm::vec4 u_plantViewOfKind(glm::vec3(u_plantView), u_plantView.w * kinds[k].distanceShare);
		objects->SetUniformValue("u_plantView", &u_plantViewOfKind);
		objects->SetUniformValue("u_plantThin", &u_plantMeshThin);
		objects->SetUniformValue("u_plantMesh", &u_plantMesh);
		objects->SetUniformValue("u_plantPrints", &u_plantPrints);
		objects->SetUniformValue("u_plantWind", &u_plantWind);
		objects->SetUniformValue("u_plantHand", u_plantHand.data(), static_cast<uint16_t>(u_plantHand.size()));
		objects->SetUniformValue("u_plantHandMove", u_plantHandMove.data(), static_cast<uint16_t>(u_plantHandMove.size()));
		objects->SetUniformValue("u_plantHandBend", &u_plantHandBend);
		static const auto k_Identity = glm::mat4(1.0f);
		L3DMeshSubmitDesc submit {};
		submit.viewId = viewId;
		submit.program = objects;
		submit.options = render_modes::k_ObjectPass;
		submit.modelMatrices = &k_Identity;
		submit.matrixCount = 1;
		submit.instanceDesc = std::make_unique<graphics::InstanceDesc>(fromBgfx(kept.rows.Get()), 0, count);
		DrawMesh(*models[k], submit, std::numeric_limits<uint8_t>::max());
	}
	endPart(6);
}

void Renderer::DrawModPlantMeshPreview(RenderPass view, std::string_view mesh, std::span<const glm::vec4> feet,
                                       std::span<const glm::vec2> turns, glm::vec3 eye) const
{
	const auto& meshes = Locator::resources::value().GetMeshes();
	const auto id = entt::hashed_string(std::string(mesh).c_str()).value();
	const auto* objects = _shaderManager->LoadOnDemand("PlantMesh");
	constexpr auto k_RowStride = static_cast<uint16_t>(sizeof(std::array<glm::vec4, 5>));
	const auto count = static_cast<uint32_t>(feet.size());
	// one line each time the preview shows another model: what it found to draw
	const bool told = _mods->plantPreviewTold == mesh;
	_mods->plantPreviewTold = std::string(mesh);
	if (objects == nullptr || !meshes.Contains(id) || count == 0 ||
	    bgfx::getAvailInstanceDataBuffer(count, k_RowStride) < count)
	{
		if (!told)
		{
			SPDLOG_LOGGER_INFO(spdlog::get("graphics"), "Mods' plant preview of {}: not drawn ({})", mesh,
			                   objects == nullptr     ? "no program"
			                   : !meshes.Contains(id) ? "its model is not in the mesh cache"
			                   : count == 0           ? "no plants"
			                                          : "no room for its rows");
		}
		return;
	}
	const auto& model = *meshes.Handle(id);
	const float modelHeight = model.GetBoundingBox().Size().y;
	const auto previewRows = graphics::mod_plants_pass::PreviewMeshRows(feet, turns, modelHeight);
	if (!told)
	{
		// where the first plant stands, its scale on the model and the eye, to tell a misplaced draw from a hidden one
		const auto& first = previewRows.front();
		SPDLOG_LOGGER_INFO(spdlog::get("graphics"),
		                   "Mods' plant preview of {}: {} plants of a model {:.2f} m tall, {} parts; the first at ({:.2f}, "
		                   "{:.2f}, {:.2f}) scaled {:.3f}, the eye at ({:.2f}, {:.2f}, {:.2f})",
		                   mesh, count, modelHeight, model.GetSubMeshes().size(), first[3].x, first[3].y, first[3].z,
		                   first[1].y, eye.x, eye.y, eye.z);
	}
	bgfx::InstanceDataBuffer rows;
	bgfx::allocInstanceDataBuffer(&rows, count, k_RowStride);
	std::memcpy(rows.data, previewRows.data(), static_cast<size_t>(count) * k_RowStride);
	// every plant kept (a share of 1 near the camera: the drawing distance far beyond the patch), none off a footprint
	// (the field's corner far from the patch), under the land's plants' wind now, with no hand near
	const glm::vec4 u_plantView = {eye.x, eye.y, eye.z, 10000.0f};
	const glm::vec4 u_plantThin = {1.0f, 0.5f, 1.0f, 0.0f};
	const glm::vec4 u_plantMesh = {modelHeight, 0.0f, 0.0f, 0.0f};
	const glm::vec4 u_plantPrints = {0.0f, 1.0f, -1.0f, 0.0f};
	const glm::vec4 u_plantWind = {_mods->plantWind.velocity.x, _mods->plantWind.velocity.y, _mods->plantWind.phase,
	                               Locator::modScripts::has_value() ? Locator::modScripts::value().PlantsWind() : 0.0f};
	const std::array<glm::vec4, graphics::mod_plants_pass::k_HandTrail> u_plantHand {};
	const glm::vec4 u_plantHandBend {0.0f};
	objects->SetUniformValue("u_plantView", &u_plantView);
	objects->SetUniformValue("u_plantThin", &u_plantThin);
	objects->SetUniformValue("u_plantMesh", &u_plantMesh);
	objects->SetUniformValue("u_plantPrints", &u_plantPrints);
	objects->SetUniformValue("u_plantWind", &u_plantWind);
	objects->SetUniformValue("u_plantHand", u_plantHand.data(), static_cast<uint16_t>(u_plantHand.size()));
	objects->SetUniformValue("u_plantHandMove", u_plantHand.data(), static_cast<uint16_t>(u_plantHand.size()));
	objects->SetUniformValue("u_plantHandBend", &u_plantHandBend);
	static const auto k_Identity = glm::mat4(1.0f);
	L3DMeshSubmitDesc submit {};
	submit.viewId = view;
	submit.program = objects;
	submit.options = render_modes::k_ObjectPass;
	submit.modelMatrices = &k_Identity;
	submit.matrixCount = 1;
	submit.transientInstance = &rows;
	DrawMesh(model, submit, std::numeric_limits<uint8_t>::max());
}

const ModPassesState::PlantPrintBlock& ModPassesState::PrintBlockAt(glm::ivec2 block)
{
	const auto number = (static_cast<uint32_t>(block.x) << 16U) | static_cast<uint32_t>(block.y);
	auto found = plantPrintBlocks.find(number);
	if (found == plantPrintBlocks.end())
	{
		const std::array blocks {glm::uvec2(block)};
		ecs::land_prints::RefreshPrintSources(printSources);
		auto [prints, banks] = std::move(ecs::land_prints::PrintsAndBanksOver(blocks, printSources).front());
		found = plantPrintBlocks
		            .emplace(number, PlantPrintBlock {.revision = Locator::terrainSystem::value().BlockRevision(block),
		                                              .prints = std::move(prints),
		                                              .banks = std::move(banks)})
		            .first;
	}
	return found->second;
}

void ModPassesState::ReadPrintBlocks(glm::ivec2 first, glm::ivec2 last)
{
	// those not read yet, read together (the land's prints and streams read once for them)
	std::vector<glm::uvec2> missing;
	for (int z = first.y; z <= last.y; ++z)
	{
		for (int x = first.x; x <= last.x; ++x)
		{
			const auto number = (static_cast<uint32_t>(x) << 16U) | static_cast<uint32_t>(z);
			if (!plantPrintBlocks.contains(number))
			{
				missing.emplace_back(x, z);
			}
		}
	}
	if (missing.empty())
	{
		return;
	}
	ecs::land_prints::RefreshPrintSources(printSources);
	auto reads = ecs::land_prints::PrintsAndBanksOver(missing, printSources);
	const auto& island = Locator::terrainSystem::value();
	for (size_t i = 0; i < missing.size(); ++i)
	{
		const glm::ivec2 at(missing[i]);
		plantPrintBlocks.emplace((missing[i].x << 16U) | missing[i].y, PlantPrintBlock {.revision = island.BlockRevision(at),
		                                                                                .prints = std::move(reads[i].prints),
		                                                                                .banks = std::move(reads[i].banks)});
	}
}

void ModPassesState::PrintsNear(glm::u16vec2 cell, float margin, std::vector<mod_plants::PrintTriangle>& prints,
                                std::vector<mod_plants::PrintTriangle>& banks)
{
	constexpr float k_BlockSize = 160.0f;
	constexpr float k_CellSize = 10.0f;
	const glm::vec2 low = (glm::vec2(cell) * k_CellSize) - margin;
	const glm::vec2 high = (glm::vec2(cell) * k_CellSize) + k_CellSize + margin;
	const auto first = glm::max(glm::ivec2(glm::floor(low / k_BlockSize)), 0);
	const auto last = glm::min(glm::ivec2(glm::floor(high / k_BlockSize)), LastPrintBlock());
	for (int z = first.y; z <= last.y; ++z)
	{
		for (int x = first.x; x <= last.x; ++x)
		{
			const auto& block = PrintBlockAt({x, z});
			mod_plants::TrianglesNear(block.prints, low, high, prints);
			mod_plants::TrianglesNear(block.banks, low, high, banks);
		}
	}
}

void ModPassesState::KeepPlantCellRows(std::span<const float> modelHeights)
{
	const auto& cells = plantCache->Cells();
	for (auto kept = plantCellRows.begin(); kept != plantCellRows.end();)
	{
		if (cells.contains(kept->first) && plantCache->InKept(kept->first))
		{
			kept = std::next(kept);
			continue;
		}
		// a cell dropped, or kept beyond the kept reach (its plants kept for a camera coming back), gives its range back
		if (kept->second.slot.has_value())
		{
			plantArena.Give(*kept->second.slot);
		}
		kept = plantCellRows.erase(kept);
	}
	// a few ranges written a frame, as the cells are made, so neither a new land nor a cut sends hundreds at once (a
	// moving camera's new cells come a few a frame, the cell's making boxed in time)
	constexpr size_t k_MostNewBuffers = 64;
	size_t newBuffers = 0;
	for (const auto& [cell, plants] : cells)
	{
		// (a cell beyond the kept reach has no rows: made again from its plants as it comes back)
		if (!plantCache->InKept(cell))
		{
			continue;
		}
		auto& kept = plantCellRows[cell];
		const auto madeAt = plantCache->MadeAt(cell);
		if (kept.madeAt != madeAt)
		{
			// a cell changed in place (its footprints' shares) keeps its range when its rows still fit it, written again
			// at once
			const auto before = kept.slot;
			kept = {};
			kept.madeAt = madeAt;
			kept.ranges = graphics::mod_plants_pass::RangesOf(plants);
			kept.weight = graphics::mod_plants_pass::WeightOf(plants);
			for (const auto& plant : plants)
			{
				if (!plant.mesh)
				{
					graphics::mod_plants_pass::AppendSpriteRows(plant, kept.spriteRows);
				}
				else
				{
					kept.meshRows.push_back(graphics::mod_plants_pass::MeshCellRowOf(plant, modelHeights[plant.kind]));
				}
			}
			const auto rows = static_cast<uint32_t>(kept.spriteRows.size() / graphics::mod_plants_pass::k_SpriteRowVectors);
			if (before.has_value() && before->rows == rows && rows > 0 && before->chunk < plantChunks.size() &&
			    plantChunks[before->chunk].IsValid())
			{
				const auto bytes = static_cast<uint32_t>(kept.spriteRows.size() * sizeof(glm::vec4));
				bgfx::update(plantChunks[before->chunk].Get(), before->first, bgfx::copy(kept.spriteRows.data(), bytes));
				kept.slot = before;
				plantStats.uploadBytes += bytes;
				plantStats.uploadBySource.at(1) += bytes;
			}
			else if (before.has_value())
			{
				plantArena.Give(*before);
			}
		}
		// its range of the shared buffers while it is kept (a cell beyond the reach keeps it for a camera coming back,
		// until the cell is dropped); a chunk's buffer bgfx cannot make is asked for again on a later frame, the cell's
		// rows sent each frame meanwhile
		if (!plantCache->InReach(cell))
		{
			continue;
		}
		if (!kept.slot.has_value() && !kept.spriteRows.empty() && newBuffers < k_MostNewBuffers)
		{
			++newBuffers;
			const auto rows = static_cast<uint32_t>(kept.spriteRows.size() / graphics::mod_plants_pass::k_SpriteRowVectors);
			if (const auto slot = plantArena.Take(rows); slot.has_value())
			{
				if (plantChunks.size() <= slot->chunk)
				{
					plantChunks.resize(slot->chunk + 1);
				}
				auto& chunk = plantChunks[slot->chunk];
				if (!chunk.IsValid())
				{
					chunk.Reset(bgfx::createDynamicVertexBuffer(plantArena.ChunkRows(), PlantSpriteRowLayout()));
				}
				if (chunk.IsValid())
				{
					const auto bytes = static_cast<uint32_t>(kept.spriteRows.size() * sizeof(glm::vec4));
					bgfx::update(chunk.Get(), slot->first, bgfx::copy(kept.spriteRows.data(), bytes));
					kept.slot = slot;
					plantStats.uploadBytes += bytes;
					plantStats.uploadBySource.at(0) += bytes;
				}
				else
				{
					plantArena.Give(*slot);
				}
			}
		}
	}
}

void ModPassesState::PollPrintBlocks(float margin)
{
	// another land: every block read again as it is needed
	auto& island = Locator::terrainSystem::value();
	if (printBlocksLand != plantLand || printBlocksMargin != margin)
	{
		plantPrintBlocks.clear();
		printCellsNear.clear();
		printChanged.clear();
		printBlocksLand = plantLand;
		printBlocksMargin = margin;
		printSources = {};
		printBlocksMarked = island.BlocksMarkedCount();
		// the land keeps the places it marks for this reader from now on (the game keeps none without it)
		island.KeepMarkedBlocks(true);
	}
	// no block marked changed since the last poll: nothing to walk (it is called for every critter's footprint test)
	const auto marked = island.BlocksMarkedCount();
	if (marked == printBlocksMarked)
	{
		return;
	}
	printBlocksMarked = marked;
	// the blocks the land marked changed, read again together (the land's prints and streams read once for them): only
	// those it marked since the last poll, in the order of their numbers, or every block held when it marked too many
	std::vector<std::pair<PlantPrintBlock*, uint32_t>> changed;
	std::vector<glm::uvec2> changedAt;
	const auto look = [&](uint32_t number, PlantPrintBlock& block) {
		const glm::ivec2 at(static_cast<int>(number >> 16U), static_cast<int>(number & 0xFFFFU));
		const auto revision = island.BlockRevision(at);
		if (revision != block.revision)
		{
			changed.emplace_back(&block, revision);
			changedAt.emplace_back(at);
		}
	};
	auto taken = island.TakeMarkedBlocks();
	if (taken.overflowed)
	{
		for (auto& [number, block] : plantPrintBlocks)
		{
			look(number, block);
		}
	}
	else
	{
		std::vector<uint32_t> numbers;
		numbers.reserve(taken.places.size());
		for (const auto& place : taken.places)
		{
			if (place.x >= 0 && place.y >= 0 && place.x <= 0xFFFF && place.y <= 0xFFFF)
			{
				numbers.push_back((static_cast<uint32_t>(place.x) << 16U) | static_cast<uint32_t>(place.y));
			}
		}
		std::ranges::sort(numbers);
		const auto [first, last] = std::ranges::unique(numbers);
		numbers.erase(first, last);
		for (const auto number : numbers)
		{
			if (const auto found = plantPrintBlocks.find(number); found != plantPrintBlocks.end())
			{
				look(number, found->second);
			}
		}
	}
	if (changed.empty())
	{
		return;
	}
	ecs::land_prints::RefreshPrintSources(printSources);
	auto reads = ecs::land_prints::PrintsAndBanksOver(changedAt, printSources);
	for (size_t i = 0; i < changed.size(); ++i)
	{
		auto& block = *changed[i].first;
		// the box of its triangles before and after, grown by the margin
		glm::vec2 low(1.0e9f);
		glm::vec2 high(-1.0e9f);
		const auto grow = [&low, &high](const std::vector<glm::vec2>& corners) {
			for (const auto& corner : corners)
			{
				low = glm::min(low, corner);
				high = glm::max(high, corner);
			}
		};
		grow(block.prints);
		grow(block.banks);
		block = {.revision = changed[i].second, .prints = std::move(reads[i].prints), .banks = std::move(reads[i].banks)};
		grow(block.prints);
		grow(block.banks);
		if (!(low.x <= high.x))
		{
			continue;
		}
		low -= margin;
		high += margin;
		// for the plants' kept cells (their pass), and the critters' cells' triangles there read again
		printChanged.emplace_back(low, high);
		critterSpots.DropIn(low, high);
		const auto side = static_cast<uint32_t>(island.GetCellsPerSide());
		std::erase_if(printCellsNear, [low, high, side](const auto& entry) {
			const glm::vec2 corner(static_cast<float>(entry.first / side) * 10.0f,
			                       static_cast<float>(entry.first % side) * 10.0f);
			return corner.x <= high.x && corner.x + 10.0f >= low.x && corner.y <= high.y && corner.y + 10.0f >= low.y;
		});
	}
}

void ModPassesState::TrimPrintBlocks(glm::vec2 eye, float reach)
{
	constexpr size_t k_MostPrintBlocks = 512;
	constexpr float k_BlockSize = 160.0f;
	if (plantPrintBlocks.size() <= k_MostPrintBlocks)
	{
		return;
	}
	// a block's box against the reach (its nearest point to the eye)
	std::erase_if(plantPrintBlocks, [eye, reach](const auto& entry) {
		const glm::vec2 low(static_cast<float>(entry.first >> 16U) * k_BlockSize,
		                    static_cast<float>(entry.first & 0xFFFFU) * k_BlockSize);
		const glm::vec2 nearest = glm::clamp(eye, low, low + k_BlockSize);
		return glm::distance(nearest, eye) > reach;
	});
}

bool ModPassesState::OnFootprint(glm::vec2 place, bool banks)
{
	if (!Locator::modScripts::has_value())
	{
		return false;
	}
	const float margin = std::max(Locator::modScripts::value().PlantsFootprintMargin(), 0.5f);
	PollPrintBlocks(margin);
	// (numbered by the land's own side, as the cells near the blocks changed are let go by it)
	const int side = Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetCellsPerSide()
	                                                     : graphics::mod_plants_pass::k_LandCells;
	const auto lastCell = static_cast<float>(std::max(side - 1, 0));
	const glm::u16vec2 cell(static_cast<uint16_t>(std::clamp(place.x / 10.0f, 0.0f, lastCell)),
	                        static_cast<uint16_t>(std::clamp(place.y / 10.0f, 0.0f, lastCell)));
	const auto number = (static_cast<uint32_t>(cell.x) * static_cast<uint32_t>(side)) + cell.y;
	// the triangles near a cell kept while the camera is about, the lot let go as they grow many
	constexpr size_t k_MostCells = 16384;
	if (printCellsNear.size() >= k_MostCells && !printCellsNear.contains(number))
	{
		printCellsNear.clear();
	}
	auto found = printCellsNear.find(number);
	if (found == printCellsNear.end())
	{
		PrintsNearCell near;
		PrintsNear(cell, margin, near.prints, near.banks);
		found = printCellsNear.emplace(number, std::move(near)).first;
	}
	// on one: no distance from it at all
	return mod_plants::FootprintDistanceShare(place, found->second.prints, 0.0f) <= 0.0f ||
	       (banks && mod_plants::FootprintDistanceShare(place, found->second.banks, 0.0f) <= 0.0f);
}

void Renderer::MakeModPlantsCache() const
{
	if (_mods->plantCache != nullptr)
	{
		return;
	}
	_mods->plantCache = std::make_unique<graphics::mod_plants_pass::PlantCache>();
	// the quad every plant is drawn on: x -1 to 1 across, y 0 to 1 up
	bgfx::VertexLayout layout;
	layout.begin().add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float).end();
	static constexpr std::array<float, 12> k_Corners = {-1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
	                                                    -1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f};
	static constexpr std::array<uint16_t, 6> k_Triangles = {0, 1, 2, 2, 1, 3};
	_mods->plantQuad = bgfx::createVertexBuffer(bgfx::makeRef(k_Corners.data(), sizeof(k_Corners)), layout);
	_mods->plantQuadIndices = bgfx::createIndexBuffer(bgfx::makeRef(k_Triangles.data(), sizeof(k_Triangles)));
	// a winged critter's body and its two wings, hinged at the body's edges along y: x -1 to the body's left edge, the
	// body, and its right edge to 1; z -1 and 1 mark the body's edges, put at the row's body width (vs_critter.sc), 6
	// triangles
	static constexpr std::array<float, 24> k_WingCorners = {-1.0f, 0.0f,  0.0f, 0.0f, 0.0f,  -1.0f, 0.0f, 0.0f,
	                                                        1.0f,  1.0f,  0.0f, 0.0f, -1.0f, 1.0f,  0.0f, 0.0f,
	                                                        1.0f,  -1.0f, 0.0f, 1.0f, 1.0f,  1.0f,  1.0f, 0.0f};
	static constexpr std::array<uint16_t, 18> k_WingTriangles = {0, 1, 4, 4, 1, 5, 1, 2, 5, 5, 2, 6, 2, 3, 6, 6, 3, 7};
	_mods->critterWings = bgfx::createVertexBuffer(bgfx::makeRef(k_WingCorners.data(), sizeof(k_WingCorners)), layout);
	_mods->critterWingIndices = bgfx::createIndexBuffer(bgfx::makeRef(k_WingTriangles.data(), sizeof(k_WingTriangles)));
}

void Renderer::FindPlantFigures() const
{
	// each material's figure boxes (a drawing painted in its own texture, mod_ground::FigureBoxesOf), once a land
	const auto& materials = Locator::terrainSystem::value().GetMaterialInfo();
	if (_mods->plantFiguresLand != _mods->plantLand || _mods->plantFigures.size() != materials.size())
	{
		_mods->plantFigures.clear();
		for (const auto& material : materials)
		{
			_mods->plantFigures.push_back(mod_ground::FigureBoxesOf(material.small));
		}
		_mods->plantFiguresLand = _mods->plantLand;
	}
}

void Renderer::PrepareModPlants() const
{
	// a mod's critter kinds' program, which their first frame would otherwise make
	if (Locator::modScripts::has_value() && !Locator::modScripts::value().Critters().empty())
	{
		[[maybe_unused]] const auto* critters = _shaderManager->LoadOnDemand("Critter");
	}
	// only with a mod's plant kind: the game without one makes nothing here
	if (!Locator::modScripts::has_value() || Locator::modScripts::value().Plants().empty() ||
	    !Locator::terrainSystem::has_value())
	{
		return;
	}
	// what the plants' first frame would make, made with the land behind its loading screen: their programs, their
	// cache and quad, and the land's figures; each part's time logged (the real clock times the log line only)
	const auto start = std::chrono::steady_clock::now();
	[[maybe_unused]] const auto* sprites = _shaderManager->LoadOnDemand("Plant");
	[[maybe_unused]] const auto* meshes = _shaderManager->LoadOnDemand("PlantMesh");
	const auto programs = std::chrono::steady_clock::now();
	MakeModPlantsCache();
	FindPlantFigures();
	const auto done = std::chrono::steady_clock::now();
	SPDLOG_LOGGER_INFO(spdlog::get("graphics"), "Mods: plants: made with the land: programs {:.2f} ms, figures {:.2f} ms",
	                   std::chrono::duration<double, std::milli>(programs - start).count(),
	                   std::chrono::duration<double, std::milli>(done - programs).count());
}
