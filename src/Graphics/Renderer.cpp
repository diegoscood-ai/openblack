/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <memory>
#define LOCATOR_IMPLEMENTATIONS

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
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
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
#include "Common/WorkerPool.h"
#include "Common/WorkerPools.h"
#include "Creature/CreatureFizzLook.h"
#include "Creature/CreatureFrozenSheen.h"
#include "Debug/DebugEnv.h"
#include "Debug/HitchTrace.h"
#include "Debug/TraceLog.h"
#include "ECS/Animations.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/CameraBookmark.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/DetailMesh.h"
#include "ECS/Components/Disciple.h"
#include "ECS/Components/DrawImportance.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/FishFarm.h"
#include "ECS/Components/Flowers.h"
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
#include "ECS/SuperVillager.h"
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
#include "ECS/Systems/VegetationInterface.h"
#include "ECS/Systems/VillageLightSystemInterface.h"
#include "ECS/Systems/WaterRingSystemInterface.h"
#include "ECS/TerrainMaterial.h"
#include "ECS/Weather/Weather.h"
#include "EngineConfig.h"
#include "FarThinning.h"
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
#include "Graphics/ListOrderRuns.h"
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
#include "MeshDetail.h"
#include "ModBiomes.h"
#include "ModGround.h"
#include "ModPassesState.h"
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

namespace openblack
{
// clang-format off
constexpr auto k_BgfxDefaultStateInvertedZ = 0 \
                                     | BGFX_STATE_WRITE_RGB \
                                     | BGFX_STATE_WRITE_A \
                                     | BGFX_STATE_WRITE_Z \
                                     | BGFX_STATE_CULL_CW \
                                     | BGFX_STATE_DEPTH_TEST_GREATER \
                                     | BGFX_STATE_MSAA;
// clang-format on

struct BgfxCallback: public bgfx::CallbackI
{
	constexpr static std::array<std::string_view, bgfx::Fatal::Count> k_CodeLookup = {
	    "DebugCheck",            //
	    "InvalidShader",         //
	    "UnableToInitialize",    //
	    "UnableToCreateTexture", //
	    "DeviceLost",            //
	};

	~BgfxCallback() override = default;

	void fatal(const char* filePath, uint16_t line, bgfx::Fatal::Enum code, const char* str) override
	{
		const auto* codeStr = k_CodeLookup.at(code).data();
		SPDLOG_LOGGER_CRITICAL(spdlog::get("graphics"), "bgfx: {}:{}: FATAL ({}): {}", filePath, line, codeStr, str);

#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_CRITICAL
		spdlog::get("graphics")
		    ->log(spdlog::source_loc {filePath, line, SPDLOG_FUNCTION}, spdlog::level::critical, "FATAL ({}): {}", codeStr,
		          str);
#endif

		// This can come from bgfx's render thread, where nothing would catch the exception: it is reported here
		if (crash_handler::IsInstalled())
		{
			crash_handler::ReportFatal(crash_report::CrashKind::GraphicsFatal, str, filePath, line,
			                           std::string("bgfx ") + codeStr);
		}

		// Must terminate, continuing will cause crash anyway.
		throw std::runtime_error(std::string("bgfx: ") + filePath + ":" + std::to_string(line) + ": FATAL (" + codeStr +
		                         "): " + str);
	}

	void traceVargs([[maybe_unused]] const char* filePath, [[maybe_unused]] uint16_t line, const char* format,
	                va_list argList) override
	{
		std::array<char, 0x2000> temp;
		char* out = temp.data();
		int32_t len = vsnprintf(out, temp.size(), format, argList);
		if (static_cast<int32_t>(temp.size()) < len)
		{
			out = reinterpret_cast<char*>(alloca(len + 1));
			len = vsnprintf(out, len, format, argList);
		}
		if (len > 0)
		{
			out[len] = '\0';
			if (len > 0 && out[len - 1] == '\n')
			{
				out[len - 1] = '\0';
			}
			// bgfx only says so in its notes when it had no screen to read for a picture, which is then never written
			if (const auto uncaptured = graphics::UncapturedScreenshotPath(out); uncaptured.has_value())
			{
				failures.Record(std::string(*uncaptured),
				                "the renderer had no screen to read (a Vulkan window has none while it is minimised)");
			}
// TODO(bwrsandman): change level to trace
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_DEBUG
			spdlog::get("graphics")->log(spdlog::source_loc {filePath, line, SPDLOG_FUNCTION}, spdlog::level::debug, out);
#endif
		}
		else
		{
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_ERROR
			spdlog::get("graphics")
			    ->log(spdlog::source_loc {filePath, line, SPDLOG_FUNCTION}, spdlog::level::err,
			          "bgfx: failed to format message: {}", format);
#endif
		}
	}
	void profilerBegin([[maybe_unused]] const char* name, [[maybe_unused]] uint32_t abgr, [[maybe_unused]] const char* filePath,
	                   [[maybe_unused]] uint16_t line) override
	{
	}
	void profilerBeginLiteral([[maybe_unused]] const char* name, [[maybe_unused]] uint32_t abgr,
	                          [[maybe_unused]] const char* filePath, [[maybe_unused]] uint16_t line) override
	{
	}
	void profilerEnd() override {}
	// Reading and writing to shader cache
	uint32_t cacheReadSize([[maybe_unused]] uint64_t id) override { return 0; }
	bool cacheRead([[maybe_unused]] uint64_t id, [[maybe_unused]] void* data, [[maybe_unused]] uint32_t size) override
	{
		return false;
	}
	void cacheWrite([[maybe_unused]] uint64_t id, [[maybe_unused]] const void* data, [[maybe_unused]] uint32_t size) override {}
	// Saving a screenshot
	void screenShot(const char* filePath, uint32_t width, uint32_t height, uint32_t pitch, const void* data, uint32_t size,
	                bool yflip) override
	{
		if (graphics::ScreenPictures::InMemory(filePath))
		{
			// Make the picture now from the pixels of bgfx, and do not copy the full frame
			pictures.Make(filePath, {.width = width,
			                         .height = height,
			                         .pitch = pitch,
			                         .yflip = yflip,
			                         .bgra = std::span(static_cast<const uint8_t*>(data), size)});
			return;
		}
		SPDLOG_LOGGER_INFO(spdlog::get("graphics"), "Taking a screenshot...");

		const auto path = std::filesystem::path(filePath);
		if (path.extension() != ".png")
		{
			SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "Not Implemented: {} screenshot ({}x{}) requested at {}",
			                   path.extension().string(), width, height, filePath);
			failures.Record(filePath, "only .png pictures can be written");
			return;
		}
		const auto pixels = std::span(static_cast<const uint8_t*>(data), size);
		if (const auto why = graphics::WriteScreenshotPng(path, width, height, pitch, pixels, yflip); !why.empty())
		{
			SPDLOG_LOGGER_ERROR(spdlog::get("graphics"), "Failed to save Screenshot ({}x{}) at {}: {}", width, height, filePath,
			                    why);
			failures.Record(filePath, "couldn't be written: " + why);
			return;
		}
		SPDLOG_LOGGER_INFO(spdlog::get("graphics"), "Screenshot ({}x{}) saved at {}", width, height, filePath);
	}
	// Saving a video
	void captureBegin(uint32_t width, uint32_t height, [[maybe_unused]] uint32_t pitch,
	                  [[maybe_unused]] bgfx::TextureFormat::Enum format, [[maybe_unused]] bool yflip) override
	{
		SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "Not Implemented: Video Capture Begin ({}x{}) requested", width, height);
	}
	void captureEnd() override { SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "Not Implemented: Video Capture End requested"); }
	void captureFrame([[maybe_unused]] const void* data, [[maybe_unused]] uint32_t size) override
	{
		SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "Not Implemented: Video Capture Frame requested");
	}

	/// The pictures bgfx gave up or couldn't write, told from its render thread
	graphics::ScreenshotFailures failures;
	/// The pictures that the game asked for in memory
	graphics::ScreenPictures pictures;
};

/// The ground blobs' lists, kept from one frame to the next so their room is reused: the frame's quads' vertices and
/// the buffers BlobBones fills, kept from one blob owner to the next (no GPU handle)
struct graphics::GroundBlobScratch
{
	struct Vertex
	{
		float x, y, z, u, v;
		uint32_t abgr;
	};
	std::vector<Vertex> vertices;
	std::vector<affine::AffineMatrix> locals;
	std::vector<uint8_t> taken;
	std::vector<affine::AffineMatrix> skinned;
};

} // namespace openblack

std::unique_ptr<RendererInterface> RendererInterface::Create(GraphicsBackend backend, bool vsync) noexcept
{
	bgfx::Init init {};
	switch (backend)
	{
	case GraphicsBackend::Noop:
		init.type = bgfx::RendererType::Noop;
		break;
	case GraphicsBackend::Direct3D12:
		init.type = bgfx::RendererType::Direct3D12;
		break;
	case GraphicsBackend::Metal:
		init.type = bgfx::RendererType::Metal;
		break;
	case GraphicsBackend::Vulkan:
		init.type = bgfx::RendererType::Vulkan;
		break;
	default:
		SPDLOG_LOGGER_CRITICAL(spdlog::get("graphics"), "Got impossible graphics backend.");
		return nullptr;
	}

	// Get render area size
	glm::uvec2 drawableSize;
	if (backend != GraphicsBackend::Noop)
	{
		const auto& window = Locator::windowing::value();

		drawableSize = static_cast<glm::uvec2>(window.GetSize());
		init.resolution.width = static_cast<uint32_t>(drawableSize.x);
		init.resolution.height = static_cast<uint32_t>(drawableSize.y);

		// Get Native Handles from SDL window
		const auto handles = window.GetNativeHandles();
		init.platformData.nwh = handles.nativeWindow;
		init.platformData.ndt = handles.nativeDisplay;
	}

	const uint32_t bgfxReset = graphics::ResetFlagsWithVsync(BGFX_RESET_NONE, vsync);
	auto bgfxCallback = std::make_unique<BgfxCallback>();
	init.resolution.reset = bgfxReset;
	init.callback = dynamic_cast<bgfx::CallbackI*>(bgfxCallback.get());
	// (openblack guard) the exploded pieces' triangles go up in the
	// frame's transient vertex buffer (world_triangles), a tree is about 0.5 MB of them, and the land blocks past the
	// kept buffers' cap are copied there each frame; bgfx's defaults are 6 MB and 2 MB
	init.limits.transientVbSize = 64 << 20;
	init.limits.transientIbSize = 8 << 20;

	if (!bgfx::init(init))
	{
		SPDLOG_LOGGER_CRITICAL(spdlog::get("graphics"), "Failed to initialize bgfx.");
		return nullptr;
	}

	const bgfx::Caps* caps = bgfx::getCaps();
	if ((caps->supported & BGFX_CAPS_TEXTURE_2D_ARRAY) == 0 || caps->limits.maxTextureLayers < 9)
	{
		SPDLOG_LOGGER_CRITICAL(spdlog::get("graphics"), "Graphics device must support texture layers.");
		return nullptr;
	}

	const glm::u16vec2 backBufferSize(init.resolution.width, init.resolution.height);
	return std::make_unique<Renderer>(bgfxReset, backBufferSize, std::move(bgfxCallback));
}

Renderer::Renderer(uint32_t bgfxReset, glm::u16vec2 backBufferSize, std::unique_ptr<BgfxCallback>&& bgfxCallback) noexcept
    : _shaderManager(std::make_unique<ShaderManager>())
    , _shadows(std::make_unique<shadow_list::List>())
    , _bgfxCallback(std::move(bgfxCallback))
    , _bgfxReset(bgfxReset)
    , _backBufferSize(backBufferSize)
    , _offscreenShots(std::make_unique<OffscreenScreenshots>())
    , _shownTargets(std::make_unique<ShownFrameTargets>())
    , _atmosGlowTargets(std::make_unique<AtmosGlowTargets>())
{
	// the mods' passes' state, kept between frames (ModPassesState.h)
	_mods = std::make_unique<ModPassesState>();
	_groundBlobs = std::make_unique<GroundBlobScratch>();
	_shaderManager->LoadShaders();
	_plane = Primitive::CreatePlane();
	// the land blocks kept in buffers of their own follow the dynamic vertex buffers this bgfx was built with
	static_assert(LandLodBufferCap(4096) == 512 && LandLodBufferCap(16384) == 2048 && LandLodBufferCap(65535) == 2048);
	_landLodBufferCap = LandLodBufferCap(bgfx::getCaps()->limits.maxDynamicVertexBuffers);

	bgfx::setViewMode(static_cast<bgfx::ViewId>(graphics::RenderPass::Main), bgfx::ViewMode::Sequential);
	bgfx::setViewMode(static_cast<bgfx::ViewId>(graphics::RenderPass::MainBlended), bgfx::ViewMode::Sequential);
	bgfx::setViewMode(static_cast<bgfx::ViewId>(graphics::RenderPass::FinishFrame3D), bgfx::ViewMode::Sequential);
	bgfx::setViewMode(static_cast<bgfx::ViewId>(graphics::RenderPass::FinishFrameIcons), bgfx::ViewMode::Sequential);
	bgfx::setViewMode(static_cast<bgfx::ViewId>(graphics::RenderPass::FinishFrameQueue), bgfx::ViewMode::Sequential);
	bgfx::setViewMode(static_cast<bgfx::ViewId>(graphics::RenderPass::CinemaBars), bgfx::ViewMode::Sequential);
	bgfx::setViewMode(static_cast<bgfx::ViewId>(graphics::RenderPass::ScreenOverlay), bgfx::ViewMode::Sequential);
	// what is under the sea is painted in order too: the sky, the moon's
	// reflection, the mirrored land, the parts under the water, the hand glow
	bgfx::setViewMode(static_cast<bgfx::ViewId>(graphics::RenderPass::Reflection), bgfx::ViewMode::Sequential);

	// give debug names to views
	// TODO (#749) use std::views::enumerate
	for (bgfx::ViewId i = 0; const auto& name : k_RenderPassNames)
	{
		bgfx::setViewName(i, name.data());
		++i;
	}
}

Renderer::~Renderer() noexcept
{
	// the mods' passes' state and its buffers, before bgfx goes
	_mods.reset();
	_offscreenShots.reset();
	_shownTargets.reset();
	_atmosGlowTargets.reset();
	for (auto& font : _fonts)
	{
		font.reset(); // its texture before bgfx::shutdown
	}
	_shadows.reset(); // its textures before bgfx::shutdown
	// the handles before bgfx::shutdown too: the members themselves only go after it
	_landLightTexture.Reset();
	_landCellsTexture.Reset();
	_videoTexture.Reset();
	_videoAlphaTexture.Reset();
	_fishPlotInstances.Reset();
	_spiritInstances.Reset();
	_templeMapTexture.reset();
	// made on the first draw that needs it, such as the temple's: its texture before bgfx::shutdown as well
	_revolvedSurfaceWhite.reset();
	// the glowing shells' buffers too
	_glowShells.clear();
	_snowDepth.reset();
	_bonePalette.reset();
	DestroySpriteArrays();
	// the creatures' painted skins and the morph streams' layouts, before bgfx::shutdown too
	_creatureSkins.Clear();
	_creatureStatic.clear();
	for (auto& layout : _morphStreamLayouts)
	{
		layout.Reset();
	}
	_plane.reset();
	// the glare's questions to the drawing too
	for (auto& query : _glareQueries)
	{
		if (bgfx::isValid(query))
		{
			bgfx::destroy(query);
			query = BGFX_INVALID_HANDLE;
		}
	}
	// the land's kept lower-detail blocks' buffers, while bgfx still runs (each is a UniqueHandle in the map)
	_frameLandLod.clear();
	_landLodKept.clear();
	_landLodBuffers = 0;
	_shaderManager.reset();
	bgfx::frame();
	bgfx::shutdown();
}

void Renderer::ConfigureView(graphics::RenderPass viewId, glm::u16vec2 resolution, uint32_t clearColor) const noexcept
{
	bgfx::setViewClear(static_cast<bgfx::ViewId>(viewId), BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, clearColor, 0.0f, 0);
	bgfx::setViewRect(static_cast<bgfx::ViewId>(viewId), 0, 0, resolution.x, resolution.y);
	_shaderManager->SetViewSize(viewId, glm::vec2(resolution));
	if (viewId == graphics::RenderPass::Main)
	{
		_shaderManager->SetViewSize(graphics::RenderPass::MainBlended, glm::vec2(resolution));
		const auto blended = static_cast<bgfx::ViewId>(graphics::RenderPass::MainBlended);
		bgfx::setViewClear(blended, BGFX_CLEAR_NONE);
		bgfx::setViewRect(blended, 0, 0, resolution.x, resolution.y);
		// the end of the frame: the Z reset quad (pre-transformed, z = 1 over the whole screen, ZFUNC ALWAYS)
		// before the "after" callbacks: their 3D view starts with the depth at the far value of the main clear
		const auto finishFrame3D = static_cast<bgfx::ViewId>(graphics::RenderPass::FinishFrame3D);
		bgfx::setViewClear(finishFrame3D, BGFX_CLEAR_DEPTH, 0, 0.0f, 0);
		bgfx::setViewRect(finishFrame3D, 0, 0, resolution.x, resolution.y);
		const auto overlay = static_cast<bgfx::ViewId>(graphics::RenderPass::ScreenOverlay);
		bgfx::setViewClear(overlay, BGFX_CLEAR_NONE);
		bgfx::setViewRect(overlay, 0, 0, resolution.x, resolution.y);
		// the cinema bars, set up as ScreenOverlay, before the "after" callbacks' 3D view
		const auto cinemaBars = static_cast<bgfx::ViewId>(graphics::RenderPass::CinemaBars);
		bgfx::setViewClear(cinemaBars, BGFX_CLEAR_NONE);
		bgfx::setViewRect(cinemaBars, 0, 0, resolution.x, resolution.y);
		// the input prompt icons' pass 0, set up as ScreenOverlay (no clear, the whole screen; identity transforms at submit)
		const auto icons = static_cast<bgfx::ViewId>(graphics::RenderPass::FinishFrameIcons);
		bgfx::setViewClear(icons, BGFX_CLEAR_NONE);
		bgfx::setViewRect(icons, 0, 0, resolution.x, resolution.y);
		// the falling film's end of frame queue: no clear, over the depth the main views left
		const auto queue = static_cast<bgfx::ViewId>(graphics::RenderPass::FinishFrameQueue);
		bgfx::setViewClear(queue, BGFX_CLEAR_NONE);
		bgfx::setViewRect(queue, 0, 0, resolution.x, resolution.y);
		_resolution = resolution;
	}
}

void Renderer::Reset(glm::u16vec2 resolution) const noexcept
{
	_backBufferSize = resolution;
	bgfx::reset(resolution.x, resolution.y, _bgfxReset);
}

void Renderer::SetVsync(bool vsync) noexcept
{
	_bgfxReset = graphics::ResetFlagsWithVsync(_bgfxReset, vsync);
	// the back buffer keeps the size it was last given, even while the window is minimised: only the wait for the
	// screen's refresh changes
	bgfx::reset(_backBufferSize.x, _backBufferSize.y, _bgfxReset);
}

void Renderer::SetMultisampling(bool multisampling) noexcept
{
	_bgfxReset = graphics::ResetFlagsWithMultisampling(_bgfxReset, multisampling);
	bgfx::reset(_backBufferSize.x, _backBufferSize.y, _bgfxReset);
}

void Renderer::ResetForScenarioEntry() noexcept
{
	// the frozen ice's wiggle, unturned, as a new program's: the original keeps its angles for the whole process, so a
	// player's restart carries them on, but a scenario list's next entry is measured as its own single run
	_frozenWiggle = glm::vec3(0.0f);
	_frozenWiggleRows = creature_frozen_sheen::WiggleTurn(_frozenWiggle);
	// the atmosphere's screen glow's cells too, at a new program's 0: the original also keeps them for the whole process
	_atmosGlowTargets->ResetCells();
}

void Renderer::ResetForNewGame() noexcept
{
	// the main view's size, until the next game configures its views
	_resolution = {0, 0};
	// the hand glow's readout starts again
	_handGlowOutcome.reset();
	// the sea's scroll and frame count
	_seaDrift = {};
	_seaFrame = 0;
	// the smoothed sun glare, sky alignment and cloud colour, and the clouds' alpha and shadow image
	_sunGlare = 0.0f;
	_skyAlignment = {};
	_cloudMilliseconds = 0.0f;
	_cloudRgb = glm::vec3(1.0f);
	_cloudAlpha.clear();
	_cloudShadowImage.clear();
	// the land light's table, palette and texture, made again on the first frame as a new renderer makes them
	_landLight.reset();
	_landLightPalette.reset();
	_landLightTexture.Reset();
	_landLightBuilt.reset();
	_landCellsTexture.Reset();
	_landCellsSize = {0, 0};
	// the painted skins are keyed by entity and revision, which a new game gives out again from the start
	_creatureSkins.Clear();
	_creatureStatic.clear();
	// the projected shadows and the objects under them
	_shadowReceivers.clear();
	_shadows = std::make_unique<shadow_list::List>();
	// the snow's depths, uploaded again from the next game's snow
	_snowDepth.reset();
	_snowRevision.reset();
	// the influence border's scroll
	_influenceScrollMs = 0;
	_preInfluenceScroll.reset();
	// the input prompts' place, time and side
	_keyOrMouseHand.reset();
	_keyOrMouseView = graphics::RenderPass::ScreenOverlay;
	_keyOrMouseTicks = 0;
	_keyOrMouseSide = 0;
	// the temple's map, sent again on the next visit
	_templeMapTexture.reset();
	_templeMapVisit.reset();
	// the film's last frame, uploaded again
	_videoSerial.reset();
	// the instances made on first use
	_fishPlotInstances.Reset();
	_fishPlotCapacity = 0;
	_spiritInstances.Reset();
	// the models' levels: the next game numbers its own models from the start, so a kept id may name another model
	_meshLevels.Clear();
}

graphics::ShaderManager& Renderer::GetShaderManager() const noexcept
{
	return *_shaderManager;
}

const Texture2D* Renderer::SnowDepthTexture() const
{
	if (!Locator::snowSystem::has_value())
	{
		return nullptr;
	}
	const auto& snow = Locator::snowSystem::value();
	// the grid's side: the original's 128, or a bigger land's own; made anew when it changes
	const auto side = static_cast<uint16_t>(snow_cover::GridSide(snow.GetDepths().size()));
	if (!_snowDepth || _snowDepth->GetResolution().x != side)
	{
		_snowDepth = std::make_unique<Texture2D>("SnowDepth");
		_snowDepth->Create(side, side, 1, TextureFormat::R32F, Wrapping::ClampEdge, Filter::Nearest, nullptr);
		_snowRevision.reset();
	}
	if (_snowRevision != snow.GetRevision())
	{
		const auto depths = snow.GetDepths();
		_snowDepth->Update(depths.data(), static_cast<uint32_t>(depths.size_bytes()));
		_snowRevision = snow.GetRevision();
	}
	return _snowDepth.get();
}

Renderer::MeshDrawValues Renderer::GetMeshDrawValues() const
{
	const auto& island = Locator::terrainSystem::value();
	const auto extent = island.GetExtent();
	const auto& cellMap = island.GetCellMap();
	const auto cellMapSize = glm::vec2(cellMap.GetResolution());
	const auto& textures = Locator::resources::value().GetTextures();
	const auto texture = [&textures](entt::id_type id) -> const Texture2D* {
		return textures.Contains(id) ? &*textures.Handle(id) : nullptr;
	};
	const auto* snowDepth = SnowDepthTexture();
	return {
	    .heightMap = island.GetHeightMap(),
	    .cellMap = cellMap,
	    .islandExtent = glm::vec4(extent.minimum, extent.maximum),
	    .cellMapInfo = {extent.minimum, cellMapSize},
	    .cellsSide = land_light::CellsSideUniform(land_light::BlocksASideOf(island)),
	    .modelLight = model_light::Uniform(),
	    .lit = IsLandLit(),
	    .frameCells = _landCellsTexture.IsValid() && glm::vec2(_landCellsSize) == cellMapSize,
	    .snowDepth = snowDepth,
	    .snowTexture = texture(snow_cover::k_TextureId.value()),
	    .snowAlpha = texture(snow_cover::k_AlphaTextureId.value()),
	    .snow = snowDepth != nullptr && Locator::snowSystem::value().HasSnow(),
	    .treeLeans = _frameLeanUniform,
	};
}

const mesh_uniforms::Handles& Renderer::MeshUniformsOf(const ShaderProgram& program) const
{
	const auto [found, inserted] = _meshUniforms.try_emplace(&program);
	if (inserted)
	{
		found->second = mesh_uniforms::Resolve([&program](std::string_view name) { return program.FindUniform(name); });
	}
	return found->second;
}

void Renderer::DrawSubMesh(const graphics::L3DMesh& mesh, const graphics::L3DSubMesh& subMesh, const L3DMeshSubmitDesc& desc,
                           bool preserveState, std::optional<MeshDrawValues>& values,
                           std::optional<uint32_t>& transformCache) const
{
	assert(&subMesh.GetMesh());
	// each sub-mesh by its own bones flag: a rigid one uses the variant of the program with a single model matrix, a
	// skinned one of a mesh with up to bone_budget::k_Few bones the one with that many (see vs_object.sc). A mesh
	// without the bones flag is given no bone matrices, so its sub-meshes stay rigid.
	const bool skinned = subMesh.GetFlags().hasBones && mesh.IsBoned();
	const auto budget = bone_budget::ForSubMesh(skinned, mesh.GetBoneMatrices().size());
	// a rigid sub-mesh of a boned mesh is drawn with the object's matrix alone, which its instance carries, not with the
	// bone matrices its mesh's draw was given
	const bool rigidInBonedMesh = !skinned && mesh.IsBoned();
	// the posed instances of a mesh drawn together: a skinned sub-mesh reads every instance's bones from the frame's bone
	// palette, with the bone index clamped as the budget's own program clamps it (vs_object.sc, USE_BONE_PALETTE)
	const bool fromPalette = desc.bonePalette != nullptr && skinned;
	const auto* chosen = fromPalette                             ? PaletteVariant()
	                     : budget == bone_budget::Budget::Single ? StaticVariant(desc.program)
	                     : budget == bone_budget::Budget::Few    ? FewBonesVariant(desc.program)
	                                                             : desc.program;
	// a rigid sub-mesh of a model drawn with the environment map takes it on a second texture stage
	const auto* program = desc.environment != nullptr && chosen == _shaderManager->GetShader("ObjectStaticInstanced")
	                          ? _shaderManager->GetShader("ObjectEnvironmentStaticInstanced")
	                          : chosen;
	// We don't draw physics meshes, and modern GPUs can handle high lod. The common draw takes the status 0 submeshes; the
	// parts an object's status adds (a graveyard's graves) are drawn over it with statusParts (graphics::mesh_status).
	// Window submeshes have no LOD bits: the original draws them only at night, without the LOD test (the abode's
	// draw); vs_object hides them on the instances whose windows are not lit.
	const bool window = subMesh.GetFlags().isWindow && desc.instanceDesc != nullptr;
	if (!desc.drawAll && !graphics::submesh_draw::Drawn(
	                         subMesh.IsPhysics(), graphics::mesh_status::Drawn(subMesh.GetFlags().status, desc.statusParts),
	                         subMesh.GetFlags().lodMask, window, desc.levelBit))
	{
		return;
	}
	// A damage mesh's triangles: the main view gets them lit and drawn on the CPU (damage::Mesh::AppendDraw, in DrawPass); its
	// sub-meshes stay for the other views. Also out of the projected shadows over the object (DrawShadowsOnObject, the
	// same view): the fragments are not drawn as an object, so the objects' shadow loop never runs over them (inferred:
	// that damage mesh receives none)
	if (subMesh.IsCpuDrawn() && (desc.viewId == RenderPass::Main || desc.viewId == RenderPass::MainBlended))
	{
		return;
	}

	if (!values.has_value())
	{
		values.emplace(GetMeshDrawValues());
	}
	const auto& drawValues = *values;

	// The program's uniforms by handle, looked up once per program when the draw first sets one. One the program doesn't
	// have is set by name, which warns of it once.
	using mesh_uniforms::Uniform;
	const mesh_uniforms::Handles* uniforms = nullptr;
	const auto handleOf = [this, &uniforms, program](Uniform uniform) -> const std::optional<UniformHandle>& {
		if (uniforms == nullptr)
		{
			uniforms = &MeshUniformsOf(*program);
		}
		return uniforms->at(static_cast<size_t>(uniform));
	};
	const auto setUniform = [&handleOf, program](Uniform uniform, const void* value) {
		if (const auto& handle = handleOf(uniform))
		{
			program->SetUniformValue(*handle, value);
		}
		else
		{
			program->SetUniformValue(mesh_uniforms::NameOf(uniform).data(), value);
		}
	};
	// flags: none, or the sampler flags of a Texture2D
	const auto setSampler = [&handleOf, program](Uniform sampler, uint8_t stage, const auto& texture, auto... flags) {
		if (const auto& handle = handleOf(sampler))
		{
			program->SetTextureSampler(*handle, stage, texture, flags...);
		}
		else
		{
			program->SetTextureSampler(mesh_uniforms::NameOf(sampler).data(), stage, texture, flags...);
		}
	};

	bool lastPreserveState = false;
	// the pass of the opaque models: the normal table and every primitive in its own mode
	const bool modelPass = desc.table == render_modes::Table::Normal && !desc.mode.has_value();
	const auto& primitives = subMesh.GetPrimitives();
	for (auto it = primitives.begin(); it != primitives.end(); ++it)
	{
		const auto& prim = *it;

		const bool hasNext = std::next(it) != primitives.end();

		// a creature's painted skins in place of its mesh's (RendererCreature.cpp); the mesh's own for everything else
		const Texture2D* texture =
		    desc.textureOverride != nullptr ? desc.textureOverride : SkinTexture(mesh, prim.skinID, desc.paintedSkins);
		const Texture2D* nextTexture = !hasNext ? nullptr
		                               : desc.textureOverride != nullptr
		                                   ? desc.textureOverride
		                                   : SkinTexture(mesh, std::next(it)->skinID, desc.paintedSkins);

		// Material blending of the original (L3D material type): AlphaTextured & co. blend with the texture alpha, e.g.
		// the fading wrist of the hand and the soft edges of buildings. Chroma materials stay alpha tested.
		const bool blended = prim.blend != L3DSubMesh::Primitive::BlendMode::Disabled && !prim.thresholdAlpha;
		// Setting the material: the mode of the primitive's material through the current table, or the mode
		// every primitive is drawn in
		const auto drawn =
		    render_modes::Select(desc.mode.value_or(static_cast<render_modes::Mode>(prim.materialType)), desc.table);
		// the next primitive keeps this one's state only if it would set the same (its culling included)
		const bool primitivePreserveState = texture != nullptr && texture == nextTexture &&
		                                    shared_primitive_state::SharesState(prim, *std::next(it)) &&
		                                    (preserveState || hasNext);
		// the main pass draws the opaque primitives; the blended ones go through the back-to-front list (Z-sorter)
		if ((desc.blendFilter == 1 && blended) || (desc.blendFilter == 2 && !blended))
		{
			continue;
		}

		uint32_t skip = Mesh::k_SkipNone;
		if (!lastPreserveState)
		{
			if (rigidInBonedMesh)
			{
				static const glm::mat4 k_ObjectOnly(1.0f);
				bgfx::setTransform(&k_ObjectOnly);
			}
			else if (desc.modelMatrices != nullptr && desc.matrixCount > 0)
			{
				// the matrices are copied into the frame's matrix cache once per mesh draw; every later primitive
				// reuses that copy, which holds the same matrices
				if (transformCache.has_value())
				{
					bgfx::setTransform(*transformCache, desc.matrixCount);
				}
				else
				{
					transformCache = bgfx::setTransform(desc.modelMatrices, desc.matrixCount);
				}
			}
			if (texture != nullptr)
			{
				// Materials without the tiling bit are clamped (the original's tiling flag is only set for particle
				// meshes)
				const uint32_t samplerFlags =
				    prim.wrap ? UINT32_MAX
				              : (texture->GetSamplerFlags() & ~(BGFX_SAMPLER_U_MASK | BGFX_SAMPLER_V_MASK)) |
				                    BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
				setSampler(Uniform::Diffuse, 0, *texture, samplerFlags);
			}
			if (desc.morphWithTerrain)
			{
				setSampler(Uniform::Heightmap, 1, desc.heightMap != nullptr ? *desc.heightMap : drawValues.heightMap); // vs
				setUniform(Uniform::IslandExtent, &drawValues.islandExtent); // vs
				// where a moved model is melted (zero axes: where it stands)
				const auto melt = desc.meltPlace.value_or(land_morph::MeltPlace {});
				setUniform(Uniform::MeltAxes, &melt.axes);     // vs
				setUniform(Uniform::MeltOrigin, &melt.origin); // vs
			}
			if (desc.isSky)
			{
				// vs_object reads u_objectClip in both its branches (sea_plane.sh) and bgfx keeps the last value of a
				// uniform: the sky is never a sea draw, so it must not inherit the last net's or shark's unmirror
				setUniform(Uniform::ObjectClip, &sea_pass::k_NoClip); // vs
			}
			if (!desc.isSky)
			{
				const bool lit = drawValues.lit;
				// x, by desc.sea.light (sea_pass::SeaLight): 0 white, 1 lit like the original (Normal), 2 B's constant
				// colour (Constant: z = the object colour's r 65536 + g 256 + b), 3 the land colour only (LastDraw), 4 C,
				// DrawCutByPlane (Cut: y = the colour's alpha, z = its rgb, w = the object specular's rgb)
				// y: the colour boost, w: the draw's land light (land_light::DrawLightField), modes 1 and 3
				constexpr uint32_t k_Rgb = 0x00FFFFFFu;
				glm::vec4 u_objectLight = {
				    lit ? 1.0f : 0.0f, desc.lightBoost, -1.0f,
				    land_light::DrawLightField(desc.noHaze || subMesh.IsLandLightNoHaze(),
				                               {static_cast<land_light::ObjectMode>(desc.landLightMode), desc.landLightHaze})};
				switch (desc.sea.light)
				{
				case sea_pass::SeaLight::Normal:
					break;
				case sea_pass::SeaLight::Constant:
					// the object's colour and specular, both read per vertex. The colour's alpha (the hand's 0x65) only
					// reaches what the stage's alpha takes from the diffuse: no alternate mode table here (the
					// under-water draw only uses it for objects with the global alpha flag; (inferred) the hand's object
					// never gets it, see Renderer::DrawUnderWater) and the hand's AlphaTextured takes the texture's alpha, so
					// it is left out
					u_objectLight = {2.0f, desc.lightBoost, static_cast<float>(desc.sea.argb & k_Rgb),
					                 static_cast<float>(desc.sea.specular & k_Rgb)};
					break;
				case sea_pass::SeaLight::LastDraw:
					u_objectLight.x = lit ? 3.0f : 0.0f;
					break;
				case sea_pass::SeaLight::Cut:
					// z = -1: each instance's own colour and specular (sea_pass::CutAtoms, the PSys mesh atoms)
					u_objectLight = {4.0f, static_cast<float>(desc.sea.argb >> 24) / 255.0f,
					                 desc.sea.perInstanceColour ? -1.0f : static_cast<float>(desc.sea.argb & k_Rgb),
					                 static_cast<float>(desc.sea.specular & k_Rgb)};
					break;
				}
				// x: the plane kept (fs), y: 1 = mirrored back in y = 0 (vs) (sea_plane.sh)
				const auto u_objectClip = sea_pass::PackClip(desc.sea);
				setUniform(Uniform::ObjectClip, &u_objectClip);                            // vs, fs
				setSampler(Uniform::LandLightTable, 3, fromBgfx(_landLightTexture.Get())); // vs
				// this frame's cells (land_light), or the loaded ones (the same layout) before the first frame's
				if (drawValues.frameCells)
				{
					setSampler(Uniform::LandCells, 4, fromBgfx(_landCellsTexture.Get())); // vs
				}
				else
				{
					setSampler(Uniform::LandCells, 4, drawValues.cellMap); // vs
				}
				setUniform(Uniform::CellMap, &drawValues.cellMapInfo);     // vs
				setUniform(Uniform::LandCellsSide, &drawValues.cellsSide); // vs
				setUniform(Uniform::ObjectLight, &u_objectLight);      // vs
				// where its land light, haze and snow are taken from: set on every draw, as bgfx keeps a uniform's last
				// value, so that a draw that doesn't name one takes its rows' own places (w 0)
				setUniform(Uniform::LandLightOrigin, &desc.landLightOrigin); // vs
				// the wind's leans of the trees whose rows the shader sways (tree_sway), where the program has them
				if (const auto& leans = handleOf(Uniform::TreeLean))
				{
					program->SetUniformValue(*leans, drawValues.treeLeans.data(),
					                         static_cast<uint16_t>(drawValues.treeLeans.size()));
				}
				setUniform(Uniform::Haze, &_hazeUniforms[0]);          // vs
				setUniform(Uniform::HazeColour, &_hazeUniforms[1]);    // vs
				// xyz: the engine's one light, w: the ambient (model_light.sh)
				setUniform(Uniform::ModelLight, &drawValues.modelLight); // vs
				// x: a window sub-mesh, y: 1 for the cap of a partly built building (L3DSubMesh::Primitive::partialBuildCap),
				// z: 1 + the flow's cell for the glow over a hand holding a miracle, -1 for the posed models' light
				// (graphics::HandGlowWindowZ), w: 1 if the primitive takes the object's texture offset
				// (L3DSubMesh::Primitive::uvOffset)
				// An environment-mapped model's texture never slides: the game's draw of it reads the vertices' own points
				const bool slides = prim.uvOffset && desc.environment == nullptr;
				const glm::vec4 u_window = {subMesh.GetFlags().isWindow ? 1.0f : 0.0f, prim.partialBuildCap ? 1.0f : 0.0f,
				                            HandGlowWindowZ(desc.handGlowCell, desc.posedLight), slides ? 1.0f : 0.0f};
				setUniform(Uniform::Window, &u_window); // vs
				if (desc.environment != nullptr && handleOf(Uniform::Environment).has_value())
				{
					setSampler(Uniform::Environment, 14, *desc.environment); // fs
					const glm::vec4 u_environmentStage {
					    static_cast<float>(material_stages::EnvironmentStageOf(prim.materialFlags)), 0.0f, 0.0f, 0.0f};
					setUniform(Uniform::EnvironmentStage, &u_environmentStage); // fs
				}
				// A special light's primitive (graphics::special_light): x 1 + its colour's rgb (0 for any other
				// primitive), y the bone it is solid on, zw the cosine and sine of its texture's turn
				glm::vec4 u_specialLight {0.0f};
				if (mesh.IsSpecialLight() && subMesh.GetFlags().hasBones && prim.solidBone.has_value() &&
				    drawn == render_modes::Mode::AlphaTexturedAlphaAdditiveNoZWrite)
				{
					const float turn = special_light::TextureTurn(game_clock::EngineMs());
					u_specialLight = {1.0f + static_cast<float>(special_light::k_Colour & k_Rgb),
					                  static_cast<float>(*prim.solidBone), std::cos(turn), std::sin(turn)};
				}
				setUniform(Uniform::SpecialLight, &u_specialLight); // vs
				const glm::vec4 u_materialColour = {glm::vec3(prim.colour), texture == nullptr ? 1.0f : 0.0f};
				setUniform(Uniform::MaterialColour, &u_materialColour); // fs
				// OPENBLACK_HAND_GLOW_SUBMIT_TRACE: with the glow's submit line, the uniforms its shaders get: the object light
				// (x the light branch, y the boost, w the draw's land light), the window (z 1 + the cell), the material colour
				// and, from its instance row, the fade and the colour field
				static const bool k_GlowUniformTrace = std::getenv("OPENBLACK_HAND_GLOW_SUBMIT_TRACE") != nullptr;
				static uint32_t glowUniformDraws = 0;
				if (k_GlowUniformTrace && desc.handGlowCell.has_value() && (glowUniformDraws++ % 60) == 0)
				{
					SPDLOG_LOGGER_INFO(
					    spdlog::get("graphics"),
					    "Hand glow uniforms: objectLight ({:.3f}, {:.3f}, {:.3f}, {:.3f}), window ({:.1f}, {:.1f}, {:.1f}, "
					    "{:.1f}), materialColour ({:.3f}, {:.3f}, {:.3f}, {:.1f}), light boost {:.2f}, posed light {}",
					    u_objectLight.x, u_objectLight.y, u_objectLight.z, u_objectLight.w, u_window.x, u_window.y, u_window.z,
					    u_window.w, u_materialColour.x, u_materialColour.y, u_materialColour.z, u_materialColour.w,
					    desc.lightBoost, desc.posedLight);
				}
				// x: 1 where snow lies and shows on this primitive, as the game draws it over the object where its depth is
				// written (snow.sh); its textures are bound whenever they exist, so that nothing is read unbound
				if (drawValues.snowDepth != nullptr)
				{
					setSampler(Uniform::SnowDepth, 11, *drawValues.snowDepth); // vs
				}
				const bool snowTextured = drawValues.snowTexture != nullptr && drawValues.snowAlpha != nullptr;
				if (snowTextured)
				{
					setSampler(Uniform::SnowTexture, 12, *drawValues.snowTexture);
					setSampler(Uniform::SnowAlpha, 13, *drawValues.snowAlpha);
				}
				const bool takesSnow = partial_build_cap::TakesSnow(desc.snow, prim.depthWrite, prim.partialBuild) &&
				                       drawValues.snow && snowTextured;
				// y, z: the snow grid's cells a side and its inverse (the original's 128, or a bigger land's own)
				const float snowSide = drawValues.snowDepth != nullptr
				                           ? static_cast<float>(drawValues.snowDepth->GetResolution().x)
				                           : static_cast<float>(snow_cover::k_GridSize);
				const glm::vec4 u_snow {takesSnow ? 1.0f : 0.0f, snowSide, 1.0f / snowSide, 0.0f};
				setUniform(Uniform::Snow, &u_snow); // vs
				// The advisors' pupils, on the program that moves them; its smaller bone budgets' variants have none
				if (desc.advisorPupils.has_value())
				{
					for (size_t i = 0; i < desc.advisorPupils->size(); ++i)
					{
						const auto uniform = static_cast<Uniform>(static_cast<size_t>(Uniform::AdvisorPupil0) + i);
						if (const auto& handle = handleOf(uniform))
						{
							program->SetUniformValue(*handle, &desc.advisorPupils->at(i)); // vs
						}
					}
				}
				if (desc.dynamicShadow.has_value())
				{
					setSampler(Uniform::DynamicShadow, 5, *desc.dynamicShadow);
					setUniform(Uniform::DynamicShadowBox, &desc.dynamicShadowBox);
					setUniform(Uniform::DynamicShadowCull, &desc.dynamicShadowCull);
				}
			}
			if (!desc.isSky)
			{
				// y: the drawn mode's ALPHAREF / 255 (-1 without alpha test), w: its stage 0 alpha
				const auto alpha = render_modes::PrimitiveAlpha(
				    drawn, desc.table, static_cast<uint8_t>(std::lround(prim.alphaCutoutThreshold * 255.0f)), desc.globalAlpha,
				    desc.forcedAlphaRef);
				const glm::vec4 u_skyAlphaThreshold = {
				    0.0f, // x: unused (fs_object reads only y, z, w)
				    alpha.ref,
				    0.0f, // z: unused
				    static_cast<float>(alpha.source),
				};
				setUniform(Uniform::SkyAlphaThreshold, &u_skyAlphaThreshold);
			}
			if (fromPalette)
			{
				const glm::vec4 u_bonePalette {static_cast<float>(bone_budget::Bones(budget)), 0.0f, 0.0f, 0.0f};
				setUniform(Uniform::BonePaletteBones, &u_bonePalette);  // vs
				setSampler(Uniform::BonePalette, 2, *desc.bonePalette); // vs
			}
			if (desc.morphTargets != nullptr)
			{
				// how far a creature's body is pulled towards each of its meshes (vs_object_morph_instanced)
				const glm::vec4 u_morphWeights {desc.morphTargets->weights, 0.0f};
				setUniform(Uniform::MorphWeights, &u_morphWeights); // vs
				BindBlendSources(mesh, subMesh, *desc.morphTargets, *program, desc.seamsBlended);
			}
			if (desc.fizz.has_value())
			{
				// A creature fizzing out of sight (creature_draw::FizzPasses). Its depth: x, y how far the static has slid,
				// z 1, w the alpha the static must reach; its body: z 2, w its alpha
				setUniform(Uniform::CreatureSpellLook, &desc.fizz->spellLook); // fs
				if (desc.fizz->staticAlpha != nullptr)
				{
					setSampler(Uniform::StaticAlpha, 15, *desc.fizz->staticAlpha); // fs, wrapped as the texture is
				}
				// The ice over a frozen mesh: its map, unwrapped as the ice's material is, the wiggle's two rows and its colour
				if (desc.fizz->ice != nullptr && desc.fizz->iceAlpha != nullptr)
				{
					const auto clamped = [](const Texture2D& ice) {
						return (ice.GetSamplerFlags() & ~(BGFX_SAMPLER_U_MASK | BGFX_SAMPLER_V_MASK)) | BGFX_SAMPLER_U_CLAMP |
						       BGFX_SAMPLER_V_CLAMP;
					};
					setSampler(Uniform::IceEnvironment, 10, *desc.fizz->ice, clamped(*desc.fizz->ice));               // fs
					setSampler(Uniform::IceEnvironmentAlpha, 5, *desc.fizz->iceAlpha, clamped(*desc.fizz->iceAlpha)); // fs
					setUniform(Uniform::FrozenAxisX, &desc.fizz->iceAxes[0]);                                         // fs
					setUniform(Uniform::FrozenAxisY, &desc.fizz->iceAxes[1]);                                         // fs
					setUniform(Uniform::FrozenSheenColour, &desc.fizz->iceColour);                                    // fs
				}
			}
		}
		else
		{
			skip |= Mesh::k_SkipRenderState;
			skip |= Mesh::k_SkipVertexBuffer;
		}

		{
			if (desc.transientInstance != nullptr && (skip & Mesh::k_SkipInstanceBuffer) == 0)
			{
				bgfx::setInstanceDataBuffer(desc.transientInstance);
			}
			else if (desc.instanceDesc != nullptr && (skip & Mesh::k_SkipInstanceBuffer) == 0)
			{
				bgfx::setInstanceDataBuffer(toBgfx(desc.instanceDesc->GetRawHandle()), desc.instanceDesc->GetStart(),
				                            desc.instanceDesc->GetCount());
			}
			// (openblack guard) a mesh whose buffers bgfx could not create (out of handles) is not drawn
			if (!subMesh.GetMesh().GetVertexBuffer().IsValid() ||
			    (subMesh.GetMesh().IsIndexed() && !subMesh.GetMesh().GetIndexBuffer().IsValid()))
			{
				_shaderManager->DiscardBindings();
				bgfx::discard(BGFX_DISCARD_ALL);
				lastPreserveState = false;
				continue;
			}
			if (subMesh.GetMesh().IsIndexed() && (skip & Mesh::k_SkipIndexBuffer) == 0)
			{
				subMesh.GetMesh().GetIndexBuffer().Bind(prim.indicesCount, prim.indicesOffset);
			}
			if ((skip & Mesh::k_SkipVertexBuffer) == 0)
			{
				subMesh.GetMesh().GetVertexBuffer().Bind();
				if (desc.morphTargets != nullptr)
				{
					BindMorphTargets(mesh, subMesh, *desc.morphTargets);
				}
			}
			auto viewId = desc.viewId;
			// Setting the material: the culling from the material's two-sided bit (D3DCULL_CCW; the mirrored reflection camera
			// flips it, and a mesh mirrored back in the sea flips it back: sea_pass::SeaPassState::FaceCull)
			auto options = desc.options;
			if (!desc.isSky && options.cull == render_modes::Cull::None)
			{
				options.cull = sea_pass::ForPass(viewId).FaceCull(sea_pass::Surface::Model, prim.twoSided, desc.sea.unmirror);
			}
			options.cull = render_modes::TurnedRound(options.cull, desc.trianglesTurnedRound);
			// Blended: drawn after every opaque model (MainBlended) so what lies behind is already in the target
			if (blended && modelPass && viewId == RenderPass::Main)
			{
				viewId = RenderPass::MainBlended;
			}
			const auto state = render_modes::PrimitiveState(drawn, options, blended);
			if ((skip & Mesh::k_SkipRenderState) == 0)
			{
				bgfx::setState(state, desc.rgba);
			}
			// OPENBLACK_HAND_GLOW_SUBMIT_TRACE=1 (openblack only, log lines only): every 60th primitive the hand's glow
			// submits, the view it goes to, its state bits and mode, its texture and what of its state it kept
			static const bool k_GlowSubmitTrace = std::getenv("OPENBLACK_HAND_GLOW_SUBMIT_TRACE") != nullptr;
			static uint32_t glowSubmits = 0;
			if (k_GlowSubmitTrace && desc.handGlowCell.has_value() && (glowSubmits++ % 60) == 0)
			{
				SPDLOG_LOGGER_INFO(spdlog::get("graphics"),
				                   "Hand glow submit: view {}, state {:#018x}, mode {}, blended {}, texture {} {} {}x{}, valid "
				                   "{}, skip {:#x}, "
				                   "matrices {}, transient instance {}, cell {}",
				                   static_cast<int>(viewId), state, static_cast<int>(drawn), blended, texture != nullptr,
				                   texture != nullptr ? texture->GetName() : std::string(),
				                   texture != nullptr ? texture->GetResolution().x : 0,
				                   texture != nullptr ? texture->GetResolution().y : 0,
				                   texture != nullptr && texture->IsValid(), skip, desc.matrixCount,
				                   desc.transientInstance != nullptr, static_cast<int>(*desc.handGlowCell));
			}

			if (viewId == RenderPass::InterfaceCreatures)
			{
				++_interfaceCreatureSubmits;
				_interfaceCreatureState = state;
			}
			program->Submit(static_cast<bgfx::ViewId>(viewId), 0,
			                primitivePreserveState ? BGFX_DISCARD_NONE : BGFX_DISCARD_ALL);
		}
		lastPreserveState = primitivePreserveState;
	}
}

namespace
{
/// Whether every primitive of the mesh, drawn as DrawSubMesh draws it with this description, leaves the same pixels in
/// whatever order its instances are drawn (bone_palette::DrawsInAnyOrder)
bool DrawnInAnyOrder(const L3DMesh& mesh, const RendererInterface::L3DMeshSubmitDesc& desc)
{
	return std::ranges::all_of(mesh.GetSubMeshes(), [&desc](const auto& subMesh) {
		return std::ranges::all_of(subMesh->GetPrimitives(), [&desc](const L3DSubMesh::Primitive& prim) {
			const bool blended = prim.blend != L3DSubMesh::Primitive::BlendMode::Disabled && !prim.thresholdAlpha;
			const auto drawn =
			    render_modes::Select(desc.mode.value_or(static_cast<render_modes::Mode>(prim.materialType)), desc.table);
			return bone_palette::DrawsInAnyOrder(render_modes::PrimitiveState(drawn, desc.options, blended));
		});
	});
}

/// The first environment map for a mesh whose every entity is drawn with it (RenderContext::environmentMappedMeshes), in
/// the world's views; none otherwise. The game's draw of such a model returns before the snow, so it takes none.
void ApplyEnvironmentMap(const RenderContext& context, entt::id_type meshId, graphics::RenderPass viewId,
                         RendererInterface::L3DMeshSubmitDesc& desc)
{
	desc.environment = nullptr;
	if (!context.environmentMappedMeshes.contains(meshId) || viewId == graphics::RenderPass::Reflection)
	{
		return;
	}
	static constexpr auto k_EnvironmentMap = entt::hashed_string("raw/envmap").value();
	auto& textures = Locator::resources::value().GetTextures();
	if (textures.Contains(k_EnvironmentMap))
	{
		desc.environment = &*textures.Handle(k_EnvironmentMap);
		desc.snow = false;
	}
}
} // namespace

namespace
{
/// The on-screen region tests, shared (Graphics/RegionOnScreen.h)
using openblack::graphics::region_on_screen::BoxInView;
using openblack::graphics::region_on_screen::BoxOnScreen;
using openblack::graphics::region_on_screen::SphereInView;

/// OPENBLACK_ZSORTER_TRACE's frame count, in the debug hooks' store
/// (Locator::debugHooks)
struct RendererDebugHooksState
{
	uint32_t zsorterTraceFrame {0};
};

RendererDebugHooksState& RendererDebugHooksData()
{
	if (!Locator::debugHooks::has_value())
	{
		std::fputs("renderer: no debug hooks in the locator (Locator::debugHooks)\n", stderr);
		std::abort();
	}
	return Locator::debugHooks::value().Get<RendererDebugHooksState>();
}

/// An object program and its variants for smaller bone budgets (bone_budget::Budget)
struct BoneBudgetVariants
{
	const char* program;
	const char* single;
	const char* few;
};
constexpr std::array k_BoneBudgetVariants {
    BoneBudgetVariants {"ObjectInstanced", "ObjectStaticInstanced", "ObjectFewBonesInstanced"},
    BoneBudgetVariants {"ObjectHeightMapInstanced", "ObjectHeightMapStaticInstanced", "ObjectHeightMapFewBonesInstanced"},
    BoneBudgetVariants {"ObjectShadowInstanced", "ObjectShadowInstancedStatic", "ObjectShadowInstancedB32"},
    BoneBudgetVariants {"ObjectHeightMapShadowInstanced", "ObjectHeightMapShadowInstancedStatic",
                        "ObjectHeightMapShadowInstancedB32"},
    BoneBudgetVariants {"ObjectInstancedSpellLook", "ObjectStaticInstancedSpellLook", "ObjectFewBonesInstancedSpellLook"},
    // The advisors' bodies: their rigid and few-bone parts draw as any object's, without the pupils
    BoneBudgetVariants {"ObjectAdvisorInstanced", "ObjectStaticInstanced", "ObjectFewBonesInstanced"},
};
} // namespace

const graphics::ShaderProgram* Renderer::FewBonesVariant(const graphics::ShaderProgram* program) const
{
	if (_fewBonesVariants.empty())
	{
		for (const auto& variants : k_BoneBudgetVariants)
		{
			_fewBonesVariants.emplace(_shaderManager->GetShader(variants.program), _shaderManager->GetShader(variants.few));
		}
	}
	const auto found = _fewBonesVariants.find(program);
	return found != _fewBonesVariants.end() ? found->second : program;
}

const graphics::ShaderProgram* Renderer::PaletteVariant() const
{
	if (_paletteVariant == nullptr)
	{
		_paletteVariant = _shaderManager->GetShader("ObjectPaletteInstanced");
	}
	return _paletteVariant;
}

const graphics::ShaderProgram* Renderer::StaticVariant(const graphics::ShaderProgram* program) const
{
	if (_staticVariants.empty())
	{
		for (const auto& variants : k_BoneBudgetVariants)
		{
			_staticVariants.emplace(_shaderManager->GetShader(variants.program), _shaderManager->GetShader(variants.single));
		}
	}
	const auto found = _staticVariants.find(program);
	return found != _staticVariants.end() ? found->second : program;
}

const Texture2D* Renderer::MeltedHeightMap(uint32_t row) const
{
	const auto& renderCtx = Locator::rendereringSystem::value().GetContext();
	if (row >= renderCtx.rowHeightMapVersion.size() || !Locator::terrainSystem::has_value())
	{
		return nullptr;
	}
	const auto version = renderCtx.rowHeightMapVersion[row];
	return version == RenderContext::k_CurrentHeightMap ? nullptr : &Locator::terrainSystem::value().GetHeightMapAt(version);
}

std::optional<land_morph::MeltPlace> Renderer::MeltPlaceOfRow(uint32_t row) const
{
	const auto& renderCtx = Locator::rendereringSystem::value().GetContext();
	return row < renderCtx.rowMeltPlace.size() ? renderCtx.rowMeltPlace[row] : std::nullopt;
}

void Renderer::DrawMesh(const graphics::L3DMesh& mesh, const L3DMeshSubmitDesc& desc, uint8_t subMeshIndex) const noexcept
{
	// Some of the game's meshes hold no geometry at all, like the singing stones' centre: there is nothing to draw
	if (mesh.GetNumSubMeshes() == 0)
	{
		return;
	}

	const auto& subMeshes = mesh.GetSubMeshes();
	// worked out once for every sub-mesh and primitive of this draw: nothing they read changes during it
	std::optional<MeshDrawValues> values;
	std::optional<uint32_t> transformCache;

	if (subMeshIndex != std::numeric_limits<uint8_t>::max())
	{
		if (subMeshIndex >= mesh.GetNumSubMeshes())
		{
			SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "tried to draw submesh out of range ({}/{})", subMeshIndex,
			                   mesh.GetNumSubMeshes());
		}

		DrawSubMesh(mesh, *subMeshes[subMeshIndex], desc, false, values, transformCache);
		return;
	}

	for (auto it = subMeshes.begin(); it != subMeshes.end(); ++it)
	{
		const L3DSubMesh& subMesh = **it;
		DrawSubMesh(mesh, subMesh, desc, std::next(it) != subMeshes.end(), values, transformCache);
	}
}

void Renderer::UpdateLandLight() const
{
	if (!_landLight)
	{
		_landLight = std::make_unique<LandLightTable>();
		try
		{
			auto& fileSystem = Locator::filesystem::value();
			const auto path = fileSystem.GetPath<filesystem::Path::WeatherSystem>() / "palette.raw";
			auto& palettes = Locator::resources::value().GetLandLightPalettes();
			if (!palettes.Contains(LandLightPalette::k_Id.value()))
			{
				palettes.Load(LandLightPalette::k_Id.value(), resources::LandLightPaletteLoader::FromDiskTag {},
				              fileSystem.FindPath(path));
			}
			_landLightPalette = palettes.Handle(LandLightPalette::k_Id.value()).handle();
		}
		catch (const std::exception& e)
		{
			SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "No landscape light table (palette.raw): {}", e.what());
		}
		_landLightTexture.Reset(bgfx::createTexture2D(LandLightTable::k_Size, 1, false, 1, bgfx::TextureFormat::RGBA8,
		                                              BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP));
		bgfx::setName(_landLightTexture.Get(), "LandLightTable");
		_landLightBuilt.reset();
	}
	if (!IsLandLit())
	{
		return;
	}
	// The overcast at the camera caps the base colour (Clouds::WeatherOvercastAtCamera); the lightning flash at the
	// camera lerps the table to white (sky_weather::LightningFlash -> weather::LightningFlashAtCamera) with this frame's
	// sky type: the table is built right after the sky type is updated, so its sky type is sky_type::Frame(), the value
	// the haze reads.
	// The inputs are read every frame (the overcast's lookup refreshes the weather cells it reads, which the others do not
	// read). The table is a function of them and of the palette, which never changes once loaded, and the texture keeps
	// what was last uploaded: with the same inputs as the last build, the table, the copy of it the game reads
	// (RenderFrameSystemInterface::GetLandLightTable) and the texture already hold what a new build would give
	const float skyType = sky_type::Frame();
	const float alignment = _skyAlignment.Get();
	const float overcast = Clouds::WeatherOvercastAtCamera();
	const uint8_t flash = sky_weather::LightningFlash();
	const LandLightInputs inputs {
	    .skyType = std::bit_cast<uint32_t>(skyType),
	    .alignment = std::bit_cast<uint32_t>(alignment),
	    .overcast = std::bit_cast<uint32_t>(overcast),
	    .flash = flash,
	};
	if (_landLightBuilt == inputs)
	{
		return;
	}
	_landLightBuilt = inputs;
	_landLight->Build(*_landLightPalette, skyType, alignment, overcast, flash);
	// the game's copy, read when something is coloured by the land's light outside the renderer
	Locator::renderFrameSystem::value().SetLandLightTable(*_landLight);
	const auto& texels = _landLight->GetTexels();
	bgfx::updateTexture2D(_landLightTexture.Get(), 0, 0, 0, 0, LandLightTable::k_Size, 1,
	                      bgfx::copy(texels.data(), static_cast<uint32_t>(texels.size() * sizeof(texels[0]))));
}

void Renderer::UpdateSkyTint() const
{
	_skyTint = {};
	_overcast = 0.0f;
	_skyFog = Locator::config::has_value() && detail_level::Fog(Locator::config::value().detailLevel);
	if (!IsLandLit() || !_landLightBuilt)
	{
		return;
	}
	// The light table's inputs of this frame. Its alignment is the sky's of the frame before, as the sky moves it later
	// in the frame (UpdateClouds), and the darkness follows that one too
	const auto& inputs = *_landLightBuilt;
	// the darkness the screen glow takes too
	_atmosDarkness = sky_dome::Darkness(1.0f - std::bit_cast<float>(inputs.alignment));
	const auto overcast = std::bit_cast<float>(inputs.overcast);
	// The table's build holds an overcast above 0 to 1 at most, for everything drawn after it
	_overcast = overcast > 0.0f ? std::min(overcast, 1.0f) : overcast;
	const bool weather = Locator::config::has_value() && detail_level::Weather(Locator::config::value().detailLevel);
	// At the two lowest detail levels the dome is the day pictures unblended, starting from the land's colour tinted
	// by the frame's sky type; elsewhere from white
	const bool noBlend = Locator::config::has_value() && detail_level::SkyNoBlend(Locator::config::value().detailLevel);
	_skyTint = sky_dome::TintOf({
	    .colour = noBlend ? sky_dome::NoBlendColour(_landLight->GetLandColour(), sky_type::Frame()) : glm::u8vec3 {255},
	    .hazeColour = _landLight->GetHaze().colour,
	    .overcast = _overcast,
	    .flash = inputs.flash,
	    .darkness = _atmosDarkness,
	    .fog = _skyFog,
	    .weather = weather,
	});
}

void Renderer::SetSkyUniforms(const ShaderProgram& skyShader) const
{
	// The sky's alignment as the game keeps it, 0 good to 2 evil. The dome texture's layers run the other way, from evil
	// to good
	const auto alignments = sky_dome::AlignmentPair(1.0f - _skyAlignment.Get());
	const glm::vec4 u_skyAlignment {2.0f - static_cast<float>(alignments.lower), 2.0f - static_cast<float>(alignments.upper),
	                                static_cast<float>(alignments.weight), 0.0f};
	const glm::vec4 u_skyModulate {glm::vec3(_skyTint.modulate) / 255.0f, 1.0f};
	const glm::vec4 u_skyAdd {glm::vec3(_skyTint.add) / 255.0f, 0.0f};
	skyShader.SetTextureSampler("s_diffuse", 0, Locator::skySystem::value().GetTexture());
	skyShader.SetUniformValue("u_skyAlignment", &u_skyAlignment);
	skyShader.SetUniformValue("u_skyModulate", &u_skyModulate);
	skyShader.SetUniformValue("u_skyAdd", &u_skyAdd);
}

void Renderer::DrawCelestialMesh(graphics::RenderPass viewId, const L3DMesh& mesh, const glm::mat4& model,
                                 const Texture2D& texture, const glm::vec4& colour, uint64_t state, const glm::vec4& celestial,
                                 const Texture2D* alpha) const
{
	const auto* program = _shaderManager->GetShader("Celestial");
	for (const auto& subMesh : mesh.GetSubMeshes())
	{
		for (const auto& prim : subMesh->GetPrimitives())
		{
			bgfx::setTransform(&model);
			program->SetTextureSampler("s_diffuse", 0, texture);
			program->SetUniformValue("u_colour", &colour);
			program->SetUniformValue("u_celestial", &celestial);
			program->SetTextureSampler("s_alpha", 1, alpha != nullptr ? *alpha : texture);
			if (subMesh->GetMesh().IsIndexed())
			{
				subMesh->GetMesh().GetIndexBuffer().Bind(prim.indicesCount, prim.indicesOffset);
			}
			subMesh->GetMesh().GetVertexBuffer().Bind();
			bgfx::setState(state);
			program->Submit(static_cast<bgfx::ViewId>(viewId));
		}
	}
}

void Renderer::DrawSun(graphics::RenderPass viewId, const Camera& camera, bool glare, uint32_t frameGameMs) const
{
	const auto& sky = Locator::skySystem::value();
	const auto& textures = Locator::resources::value().GetTextures();
	const auto& registry = Locator::entitiesRegistry::value();
	const auto* body = registry.TryGet<const ecs::components::CelestialBody>(sky.GetSun());
	if (body == nullptr || !textures.Contains(body->textureId))
	{
		return;
	}
	// A script that hides the sun hides its glare too, and the glare's easing waits until it shows again; the height by
	// game hour, alpha fading in 3..6 h and out 18..21 h (sun::Drawn, sun::Place)
	const auto placement = sun::Drawn(ecs::sun_draw::IsHidden(registry, sky.GetSun()), sky.GetTime());
	if (!placement)
	{
		return;
	}
	const float alpha = placement->alpha;
	// A vertical quad at (-30000, y, -30000) turned by 3*pi/4 about Y, i.e. facing the island (sun::Model)
	const glm::vec3 position = placement->position;
	// (inferred) the turn (+3 pi / 4 in the original's sense = glm's -3 pi / 4) is not read
	const auto model = sun::Model(position);
	const auto& texture = *textures.Handle(body->textureId);
	// mode 13: additive SRCALPHA / ONE, colour and alpha = texture x diffuse, no Z write, cull none (sun::State); the
	// glare with ZFUNC ALWAYS (sun::GlareState)
	if (!glare)
	{
		// It shows less through an overcast
		const float shown = sky_dome::ThroughOvercast(alpha, _overcast, _skyFog);
		DrawCelestialMesh(viewId, sky.GetSunMesh(), model, texture, sun::Colour(shown), sun::State());
		return;
	}

	// Glare: 5 points around the sun, each hidden when the land's ray cast from the camera meets the land or the sea
	// near the camera, or else, when it is on the screen, when what is drawn at its pixel is nearer the camera than
	// the depth the original's depth buffer counts as hidden. The original reads that frame's depth buffer; bgfx has
	// no read back of it within the frame, so the drawing is asked with an occlusion query, answered a frame or two
	// later. The visibility eases toward (1 - 0.2 * hidden) * 255 by 1 % per ms
	const auto origin = camera.GetOrigin();
	const float nearClip = camera.GetDrawnNearClip(Locator::config::value().cameraNearClip);
	const auto points = sun::GlareSamplePoints(position, origin, nearClip);
	const bool asksDrawing =
	    detail_level::GlareDepthTest(ecs::draw_list::DetailIndexOf(Locator::config::value().detailLevel)) &&
	    (bgfx::getCaps()->supported & BGFX_CAPS_OCCLUSION_QUERY) != 0;
	const auto toClip = camera.GetViewProjectionMatrix();
	const int hidden = sun::HiddenSamples(points, [&](size_t i, const glm::vec3& point) {
		bool isHidden = Locator::pickingSystem::value().LandOrSeaAlong(origin, point, origin).has_value();
		const auto pixel = sun::SamplePixel(toClip * glm::vec4(point, 1.0f), nearClip, glm::vec2(_resolution));
		if (asksDrawing && pixel.has_value())
		{
			// The answer to the question asked of this sample's pixel the frames before, while it was on the screen. A
			// question not asked the frame before may still hold an answer from long ago, so it is made afresh: until
			// its first answer, only the land hides the sample
			auto& query = _glareQueries.at(i);
			auto& askedFrame = _glareAskedFrame.at(i);
			if (bgfx::isValid(query) && askedFrame + 1 != _framesDrawn)
			{
				bgfx::destroy(query);
				query = BGFX_INVALID_HANDLE;
			}
			if (!isHidden && bgfx::isValid(query) && bgfx::getResult(query) == bgfx::OcclusionQueryResult::Invisible)
			{
				isHidden = true;
			}
			if (!bgfx::isValid(query))
			{
				query = bgfx::createOcclusionQuery();
			}
			if (bgfx::isValid(query))
			{
				AskGlareSampleDrawn(viewId, camera, query, *pixel, sun::GlareHidingDepth(nearClip));
				askedFrame = _framesDrawn;
			}
		}
		return isHidden;
	});
	// (target - glare) x (frame game ms x 0.01) + glare, clamped to 0..255, with the frame's game ms (DrawClock); the
	// glare stays put in pause (0 ms)
	_sunGlare = sun::EaseGlare(_sunGlare, hidden, frameGameMs);
	if (_sunGlare <= 0.0f)
	{
		return;
	}
	// Cut to a whole number and weakened through an overcast, as the sun is
	const int shown = sun::GlareAlpha(_sunGlare, alpha, _overcast, _skyFog);
	// drawn in the end of the frame, after its "before" callbacks (the camera's helper icons by the hand among them) and
	// before its Z reset and "after" callbacks (the overlay spirits, the bars): the FinishFrameQueue view, with the camera
	constexpr auto k_GlareView = graphics::RenderPass::FinishFrameQueue;
	_shaderManager->SetCamera(k_GlareView, camera);
	DrawCelestialMesh(k_GlareView, sky.GetSunMesh(), sun::GlareModel(model), texture, sun::GlareColour(shown),
	                  sun::GlareState());
}

void Renderer::AskGlareSampleDrawn(graphics::RenderPass viewId, const Camera& camera, bgfx::OcclusionQueryHandle query,
                                   glm::ivec2 pixel, float depth) const
{
	// A square over the pixel at that depth from the camera, drawn after the scene against its depth and writing
	// nothing: none of it passes where the scene there is nearer
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
	    .end();
	constexpr uint32_t k_Corners = 6;
	if (bgfx::getAvailTransientVertexBuffer(k_Corners, layout) < k_Corners)
	{
		return;
	}
	// Each corner on the line from the eye through it, as far along the view's axis as the depth
	const glm::vec2 screen(_resolution);
	const auto axis = camera.RayFromEye({0.5f, 0.5f}).direction;
	const auto at = [&](glm::vec2 corner) {
		const auto [eye, direction] = camera.RayFromEye(corner / screen);
		const auto point = eye + direction * (depth / glm::dot(direction, axis));
		return ScreenRectVertex {point.x, point.y, point.z, 0xFFFFFFFFu};
	};
	const glm::vec2 topLeft(pixel);
	const auto a = at(topLeft);
	const auto b = at(topLeft + glm::vec2(1.0f, 0.0f));
	const auto c = at(topLeft + glm::vec2(1.0f, 1.0f));
	const auto d = at(topLeft + glm::vec2(0.0f, 1.0f));
	const std::array<ScreenRectVertex, k_Corners> corners {a, b, c, a, c, d};
	bgfx::TransientVertexBuffer buffer;
	bgfx::allocTransientVertexBuffer(&buffer, k_Corners, layout);
	std::memcpy(buffer.data, corners.data(), sizeof(corners));
	bgfx::setVertexBuffer(0, &buffer);
	bgfx::setState(BGFX_STATE_DEPTH_TEST_GREATER | BGFX_STATE_MSAA);
	const auto* program = _shaderManager->GetShader("DebugLine");
	bgfx::submit(static_cast<bgfx::ViewId>(viewId), toBgfx(program->GetRawHandle()), query);
}

void Renderer::DrawMoon(graphics::RenderPass viewId, const Camera& camera) const
{
	const auto pass = sea_pass::ForPass(viewId);
	const bool mirrored = pass.mirrored;
	auto& sky = Locator::skySystem::value();
	const auto& textures = Locator::resources::value().GetTextures();
	const auto& registry = Locator::entitiesRegistry::value();
	const auto moonEntity = sky.GetMoon();
	const auto* body = registry.TryGet<const ecs::components::CelestialBody>(moonEntity);
	const auto* glowTextures = registry.TryGet<const ecs::components::CelestialGlow>(moonEntity);
	// (the moon's shown phase, which this draw writes as the original's does)
	auto* shown = Locator::entitiesRegistry::value().TryGet<ecs::components::Moon>(moonEntity);
	if (body == nullptr || glowTextures == nullptr || shown == nullptr)
	{
		return;
	}
	if (!textures.Contains(body->textureId) || !textures.Contains(body->alphaTextureId) ||
	    !textures.Contains(glowTextures->textureId) || !textures.Contains(glowTextures->alphaTextureId))
	{
		return;
	}
	// Position relative to the camera, by game hour; alpha m = min(200, 0.5 y - 110), so it shows about +-4.7 h
	// around midnight (moon::Place)
	const auto placement = moon::Place(sky.GetTime());
	if (!placement)
	{
		return;
	}
	// It shows less through an overcast, the glow too, and not at all once that leaves nothing
	const float m = sky_dome::ThroughOvercast(placement->alpha, _overcast, _skyFog);
	if (m <= 0.0f)
	{
		return;
	}
	// Only a moon that shows takes up the phase of the date, which follows the real clock (moon::Phase, whole days),
	// read at most once every two seconds; otherwise it keeps the phase it last showed with, which scripts are told of
	sky_frame::TakeMoonPhase(*shown, audio::spooky::UnixTime(), game_clock::TickCount());
	// (the reflection camera has the main camera's origin)
	const auto centre = camera.GetOrigin() + placement->offset;
	const auto frame = billboard::CameraFrame::From(camera);
	// The moon is drawn twice for the reflection, the second time at (x, -y, z) under water. That second call only
	// draws its glow (it skips the moon object): drawn here with the mirrored camera at (x, y, z), it is that glow,
	// built from the mirrored view (moon::Basis). The moon in the reflection is the first call's
	// DrawUnderWater, its matrix mirrored in y = 0: drawn with the mirrored camera, that is the main camera's moon
	// matrix itself (the mirrored view x mirror(y) is the main view, ReflectionXZCamera::GetViewMatrix), so the mesh
	// comes out flipped and its winding with it.
	const auto colour = IsLandLit() ? LandLightTable::ToColour(_landLight->GetMoonColour()) : glm::vec3(1.0f);

	// Glow: a 4000 x 4000 quad on the moon's basis (moon::MakeGlow), atmos.raw UV
	// 0.25..0.49375, additive (mode 13), colour (R/6, G/5, B/4, m)
	const auto drawGlow = [&]() {
		struct Vertex
		{
			float x, y, z, u, v;
		};
		bgfx::VertexLayout layout;
		layout.begin()
		    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
		    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
		    .end();
		if (bgfx::getAvailTransientVertexBuffer(6, layout) == 6)
		{
			bgfx::TransientVertexBuffer buffer;
			bgfx::allocTransientVertexBuffer(&buffer, 6, layout);
			auto* vertices = reinterpret_cast<Vertex*>(buffer.data);
			const auto glow = moon::MakeGlow(moon::Basis(frame.view, frame.inverseView, centre), centre);
			for (size_t i = 0; i < moon::k_GlowIndices.size(); ++i)
			{
				const auto k = static_cast<size_t>(moon::k_GlowIndices.at(i));
				const auto& p = glow.corners.at(k);
				vertices[i] = {p.x, p.y, p.z, glow.uvs.at(k).x, glow.uvs.at(k).y};
			}
			const auto* program = _shaderManager->GetShader("Celestial");
			const glm::mat4 identity(1.0f);
			const glm::vec4 glowColour = moon::GlowTint(colour, m);
			const glm::vec4 celestial(0.0f, 0.0f, 0.0f, 1.0f);
			bgfx::setTransform(&identity);
			program->SetTextureSampler("s_diffuse", 0, *textures.Handle(glowTextures->textureId));
			program->SetTextureSampler("s_alpha", 1, *textures.Handle(glowTextures->alphaTextureId));
			program->SetUniformValue("u_colour", &glowColour);
			program->SetUniformValue("u_celestial", &celestial);
			bgfx::setVertexBuffer(0, &buffer);
			bgfx::setState(moon::GlowState());
			program->Submit(static_cast<bgfx::ViewId>(viewId));
		}
	};

	// The moon (mode 4: SRCALPHA / INVSRCALPHA): the moon's basis x4, its tilt, RotateY(phase + pi), x0.65
	// (moon::Model), by the phase it shows with
	const auto drawMoon = [&]() {
		const auto phase = shown->phase;
		const auto mainView = mirrored ? sea_pass::UnmirrorView(frame.view) : frame.view;
		const auto mainInverseView = mirrored ? glm::inverse(mainView) : frame.inverseView;
		const auto model = moon::Model(moon::Basis(mainView, mainInverseView, centre), centre, phase);
		const glm::vec4 moonColour = moon::Tint(colour, m);
		const glm::vec4 celestial = moon::FaceInputs(phase);
		// The moon object is flagged to use the alternate mode table before its Draw and its DrawUnderWater, so both draw
		// mode 4 as 5 (the same blend, the Z written, ALPHAOP MODULATE(TEXTURE, DIFFUSE)), with the depth test less or
		// equal set before the sun and the moon. fs_celestial always modulates the alpha by u_colour, so the state of
		// mode 4 here already draws as mode 5, in both passes
		DrawCelestialMesh(viewId, sky.GetMoonMesh(), model, *textures.Handle(body->textureId), moonColour,
		                  moon::State(pass.FaceCull(sea_pass::Surface::Model, false, false)), celestial,
		                  &*textures.Handle(body->alphaTextureId));
	};

	// In the sky the glow is drawn first and the moon over it. Under the sea the moon's reflection, the first call's
	// DrawUnderWater, comes before the second call's glow, so there the mirrored moon is drawn first and its glow over it
	if (mirrored)
	{
		drawMoon();
		drawGlow();
	}
	else
	{
		drawGlow();
		drawMoon();
	}
}

namespace
{
/// The sky's clouds (Locator::cloudSystem)
ecs::systems::CloudSystemInterface& SkyClouds()
{
	if (!Locator::cloudSystem::has_value())
	{
		std::fputs("renderer: no cloud system in the locator (Locator::cloudSystem)\n", stderr);
		std::abort();
	}
	return Locator::cloudSystem::value();
}

/// The night lights (Locator::villageLightSystem)
ecs::systems::VillageLightSystemInterface& VillageLights()
{
	if (!Locator::villageLightSystem::has_value())
	{
		std::fputs("renderer: no village light system in the locator (Locator::villageLightSystem)\n", stderr);
		std::abort();
	}
	return Locator::villageLightSystem::value();
}
} // namespace

void Renderer::UpdateClouds() const
{
	const auto& detail = detail_level::Get(Locator::config::value().detailLevel);
	auto& cloudSystem = SkyClouds();
	// the layout of the last land opened (Clouds::OnLandscapeOpened): a frame makes none, and none before a land
	auto* clouds = cloudSystem.GetLayout();
	if (_cloudShadowImage.empty())
	{
		// the file system resolves the path when it reads: a missing file is reported by LoadOptionalBlob, not thrown
		_cloudShadowImage = resources::LoadOptionalBlob(
		    Locator::resources::value().GetBlobs(),
		    Locator::filesystem::value().GetPath<filesystem::Path::Textures>() / "sclouds.raw", "cloud shadows");
	}
	// game_clock::FrameGameMs: the game ms of this frame, whole, 0 while paused, faster or slower with the game speed.
	// The clouds and their animation stop while the game is paused. Its readers here: the sky's alignment, the clouds,
	// and for the night lights the jitter and the flames
	const auto milliseconds = static_cast<float>(game_clock::FrameGameMs());
	const bool running = Locator::time::has_value() && !game_clock::IsPaused();
	if (running)
	{
		cloudSystem.Update(std::chrono::duration<float, std::milli>(milliseconds));
	}
	// CollectClouds advances the animation counters of the clouds it queues by this step
	_cloudMilliseconds = running ? milliseconds : 0.0f;
	// the sky's alignment moves towards the most influential player's
	_skyAlignment.Update(Clouds::InfluentialPlayerAlignment(), running ? milliseconds : 0.0f);

	// the colour and the alpha byte from the sky's alignment and light table[255]
	const uint32_t table255 = IsLandLit() ? land_light::FullLight(*_landLight) : 0xFFFFFFFFu;
	const uint32_t colour = Clouds::Colour(_skyAlignment.Get(), table255);
	_cloudRgb = argb_colour::ToVec3(colour);
	const auto alignAlpha = static_cast<int>(colour >> 24);
	_cloudAlpha.resize(clouds != nullptr ? clouds->GetClouds().size() : 0);
	for (size_t i = 0; i < _cloudAlpha.size(); ++i)
	{
		// alpha = edge * A / 255 in integers, drawn only when it is not 0
		_cloudAlpha[i] =
		    detail.clouds ? static_cast<float>(Clouds::EdgeAlpha(clouds->GetClouds()[i]) * alignAlpha / 255) : 0.0f;
	}

	// This frame's land cells (land_light, the cell map's layout): the loaded ones back, then the map clouds' stamps
	// ("CloudShadows"), every stamp of this frame in the stamp list (PSys light maps, the storms, the flashes, the
	// fires), then the hand's and the village lights
	if (!Locator::terrainSystem::has_value())
	{
		land_light::ClearStamps();
		return;
	}
	const auto& island = Locator::terrainSystem::value();
	const auto size = island.GetCellMap().GetResolution();
	// the blocks' own copies of their 17 x 17 cells side by side (land_light::Texels), whatever the cell map's size, as
	// many a side as the land's blocks (544 on the original's maps); _landCellsSize is the cell map the frame's cells
	// were made for
	const auto k_CopiesSide = static_cast<uint16_t>(land_light::CopiesSide(land_light::BlocksASideOf(island)));
	if (!_landCellsTexture.IsValid() || _landCellsCopiesSide != k_CopiesSide)
	{
		_landCellsCopiesSide = k_CopiesSide;
		_landCellsTexture.Reset(bgfx::createTexture2D(k_CopiesSide, k_CopiesSide, false, 1, bgfx::TextureFormat::RGBA8,
		                                              BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP));
		// (a new texture holds nothing yet: every texel is written and sent)
		_landCellTexels.clear();
	}
	_landCellsSize = size;
	// (timing only) the cells put back, the stamps and the village lights, each a stage of its own
	auto& profiler = Locator::profiler::value();
	{
		auto restore = profiler.BeginScoped(Profiler::Stage::PreLandRestore);
		land_light::BeginFrame(island, Clouds::GetLandscapeGeneration());
	}
	{
		auto stamps = profiler.BeginScoped(Profiler::Stage::PreLandStamps);
		if (detail.clouds && clouds != nullptr)
		{
			clouds->StampShadows(_cloudShadowImage, _cloudAlpha);
		}
		// only into the blocks this frame's cull drew (the object draw list ran before this, in the frame's logic)
		if (Locator::objectDrawListSystem::has_value())
		{
			const auto& drawList = Locator::objectDrawListSystem::value();
			land_light::ApplyStamps(drawList.DrawnBlocks(), drawList.DrawnSlots());
		}
		else
		{
			land_light::ApplyStamps();
		}
		land_light::ClearStamps();
	}
	// Night lights: the hand light and the village lights into this frame's luminosities, after the stamps
	// (Locator::villageLightSystem, over the table UpdateLandLight built this frame)
	if (IsLandLit() && Locator::time::has_value() && Locator::dayNightClock::has_value())
	{
		auto lights = profiler.BeginScoped(Profiler::Stage::PreVillageLights);
		VillageLights().Update(std::chrono::duration<float, std::milli>(game_clock::IsPaused() ? 0.0f : milliseconds));
	}
	// (debug, OPENBLACK_LAND_LIGHT_TRACE=1) once a turn, how many edge cells have a drawn and an undrawn copy apart
	static const bool k_LandLightTrace = [] {
		const char* trace = std::getenv("OPENBLACK_LAND_LIGHT_TRACE");
		return trace != nullptr && trace[0] == '1';
	}();
	if (k_LandLightTrace && game_clock::Turn() != _landLightTracedTurn)
	{
		_landLightTracedTurn = game_clock::Turn();
		if (const auto log = spdlog::get("graphics"); log != nullptr)
		{
			log->info("Land light: turn {}, edge cells whose drawn and undrawn copies differ: {}", _landLightTracedTurn,
			          land_light::SplitCells(land_light::GetCells()));
		}
	}
	// written over the last frame's texels (land_light::WriteTexelBlocks, the same bytes as Texels), only the blocks
	// whose cells were put back or written this frame or whose kind changed, then the changed ones sent
	const auto& texels = _landCellTexels;
	const auto& cells = land_light::GetCells();
	bool changed = false;
	if (_landCellBlocks == nullptr)
	{
		_landCellBlocks = std::make_unique<land_light::TexelBlocksWritten>();
	}
	{
		auto write = profiler.BeginScoped(Profiler::Stage::PreLandCellsWrite);
		// (the blocks on the renderer's pool when there are many, its threads shared with the systems' pools: WorkerPools)
		if (_landCellsPool == nullptr)
		{
			_landCellsPool = MakeWorkerPool();
		}
		const auto& frame = Locator::renderFrameSystem::value();
		changed = land_light::WriteTexelBlocks(cells, frame.GetLandBlocksRestored(), frame.GetLandBlocksWritten(),
		                                       _landCellTexels, _landCellKinds, *_landCellBlocks, _landCellsPool.get()) &&
		          texels.size() == static_cast<size_t>(k_CopiesSide) * k_CopiesSide * 4;
	}
	// (debug, OPENBLACK_LAND_LIGHT_VERIFY=1) the texels written block by block against the whole land's
	static const bool k_LandLightVerify = [] {
		const char* value = std::getenv("OPENBLACK_LAND_LIGHT_VERIFY");
		return value != nullptr && value[0] == '1';
	}();
	if (k_LandLightVerify)
	{
		if (const auto block = land_light::FirstDifferingBlock(texels, land_light::TexelsOf(cells), cells.blocksASide))
		{
			SPDLOG_LOGGER_ERROR(spdlog::get("graphics"),
			                    "Land light verify: the texels written by blocks differ from the whole land's at block {}, {}",
			                    block->x, block->y);
		}
	}
	if (changed)
	{
		auto upload = profiler.BeginScoped(Profiler::Stage::PreLandCellsUpload);
		if (_landCellBlocks->whole)
		{
			bgfx::updateTexture2D(_landCellsTexture.Get(), 0, 0, 0, 0, k_CopiesSide, k_CopiesSide,
			                      bgfx::copy(texels.data(), static_cast<uint32_t>(texels.size())));
		}
		else
		{
			// each run of changed blocks along x in a row of blocks, one rectangle
			for (const auto& run : land_light::TexelRuns(_landCellBlocks->changed, cells.blocksASide))
			{
				const auto* memory = bgfx::alloc(static_cast<uint32_t>(run.width * run.height * 4));
				land_light::CopyTexelRect(texels, k_CopiesSide, run, std::span(memory->data, memory->size));
				bgfx::updateTexture2D(_landCellsTexture.Get(), 0, 0, static_cast<uint16_t>(run.x), static_cast<uint16_t>(run.y),
				                      static_cast<uint16_t>(run.width), static_cast<uint16_t>(run.height), memory);
			}
		}
		// (the texels are every block's copies of the cells, all four bytes, as the land light samplers read them: the
		// rows that read the cells read them again)
		Locator::renderFrameSystem::value().LandCellsChanged();
	}
}

std::vector<std::pair<float, uint32_t>> Renderer::CollectClouds(const Camera& camera) const
{
	std::vector<std::pair<float, uint32_t>> order;
	auto* clouds = SkyClouds().GetLayout();
	if (clouds == nullptr || !detail_level::Clouds(Locator::config::value().detailLevel))
	{
		return order;
	}
	const auto& mesh = Locator::skySystem::value().GetCloudMesh();
	if (mesh.GetNumSubMeshes() == 0)
	{
		return order;
	}
	const auto origin = camera.GetOrigin();
	// as for the mists: only a cloud whose sphere
	// (the mesh's bounding-box half diagonal x size x 0.55) touches the screen is queued and advances its counter
	const float meshRadius = glm::length(mesh.GetBoundingBox().Size()) * 0.5f;
	// the game's region test on the camera the clouds are drawn with (mists::OnScreen)
	const std::optional<field_of_view::View> view =
	    Locator::windowing::has_value()
	        ? std::optional(field_of_view::ViewOf(billboard::CameraFrame::From(camera), camera.GetHorizontalFieldOfView(),
	                                              Locator::windowing::value().GetSize()))
	        : std::nullopt;
	const float milliseconds = _cloudMilliseconds;
	_cloudMilliseconds = 0.0f;
	// mist.l3d is loaded without skins; the mist draw uses the smoke material instead
	const auto& textures = Locator::resources::value().GetTextures();
	constexpr entt::id_type k_Smoke = entt::hashed_string("raw/smoke").value();
	constexpr entt::id_type k_SmokeAlpha = entt::hashed_string("raw/smokea").value();
	if (!textures.Contains(k_Smoke) || !textures.Contains(k_SmokeAlpha))
	{
		return order;
	}
	order.reserve(clouds->GetClouds().size());
	for (size_t index = 0; index < clouds->GetClouds().size(); ++index)
	{
		const auto& cloud = clouds->GetClouds()[index];
		const auto position = Clouds::WorldPosition(cloud);
		if (_cloudAlpha[index] / 255.0f <= 0.0f ||
		    (view.has_value() && !mists::OnScreen(*view, position, meshRadius * cloud.size * 0.55f)))
		{
			continue;
		}
		// the frame's whole game milliseconds, held in a float
		clouds->AdvanceAnimation(index, static_cast<uint32_t>(milliseconds));
		// the Z-sorter key: |position - camera|^2, (x^2 + y^2) + z^2
		order.emplace_back(zsort::Key(position, origin), static_cast<uint32_t>(index));
	}
	return order;
}

void Renderer::DrawCloud(graphics::RenderPass viewId, const Camera& camera, uint32_t index) const
{
	const auto* clouds = SkyClouds().GetLayout();
	if (clouds == nullptr || index >= clouds->GetClouds().size())
	{
		return;
	}
	const auto rgb = _cloudRgb;
	const auto& mesh = Locator::skySystem::value().GetCloudMesh();
	const auto origin = camera.GetOrigin();
	// the same billboard as the map mists (Renderer::DrawMist): the inverse camera rotation, in glm
	// mat3(right, -forward, up): local X = screen right, local Y (the dome's axis) towards the camera, local Z =
	// screen up (billboard::MistBasis)
	const auto cameraFrame = billboard::CameraFrame::From(camera);
	const auto& rotation = billboard::MistBasis(cameraFrame);
	// The clouds are mists too (with a size and a shrink), so their draw is the effect branch of the same mist draw:
	// no specular (it is never written) and the temporary light straight above.
	const glm::vec4 u_cloudSpecular(0.0f);
	const auto* program = _shaderManager->GetShader("Cloud");
	const auto& textures = Locator::resources::value().GetTextures();
	constexpr entt::id_type k_Smoke = entt::hashed_string("raw/smoke").value();
	constexpr entt::id_type k_SmokeAlpha = entt::hashed_string("raw/smokea").value();
	const auto& smoke = *textures.Handle(k_Smoke);
	const auto& smokeAlpha = *textures.Handle(k_SmokeAlpha);
	const auto& cloud = clouds->GetClouds()[index];
	const auto position = Clouds::WorldPosition(cloud);
	// row 0 (local X, the screen width) is scaled by the size and rows 1-2 (local Y = depth, local Z = screen
	// height) by the shrunk one, so a cloud is round only straight overhead and near the horizon it is about k (2.5
	// to 5, set when the clouds open) times wider than tall (billboard::MistShrunkSize)
	const float shrunk = billboard::MistShrunkSize(cloud.size, cloud.k, position - origin);
	const auto model = glm::translate(position) * glm::mat4(rotation) * glm::scale(glm::vec3(cloud.size, shrunk, shrunk));
	const glm::vec4 u_cloudColour(rgb, _cloudAlpha[index] / 255.0f);
	// one whole atlas cell, rows 2-3 (the frame after this frame's step;
	// frame_anim::MistCellUv of the effect branch)
	const auto cell = frame_anim::MistCellUv(Clouds::GetFrame(cloud), true);
	// the mist draw saves the engine light and moves it straight above while it draws the clouds, with the ambient at
	// 210; both go back afterwards. model_light::LightInMeshSpace brings the light into the mesh's own space, normalised
	const model_light::ScopedLight cloudLight(glm::vec3(0.0f, 500000.0f, 0.0f));
	const model_light::ScopedAmbient cloudAmbient(model_light::k_MistAmbient);
	const glm::vec4 u_cloud(cell.x, cell.y, static_cast<float>(model_light::Ambient()) / 256.0f, 0.0f);
	const glm::vec4 u_cloudLight(model_light::LightInMeshSpace(model), 0.0f);
	for (const auto& subMesh : mesh.GetSubMeshes())
	{
		for (const auto& prim : subMesh->GetPrimitives())
		{
			bgfx::setTransform(&model);
			program->SetTextureSampler("s_diffuse", 0, smoke);
			program->SetTextureSampler("s_alpha", 1, smokeAlpha);
			program->SetUniformValue("u_cloud", &u_cloud);
			program->SetUniformValue("u_cloudColour", &u_cloudColour);
			program->SetUniformValue("u_cloudLight", &u_cloudLight);
			program->SetUniformValue("u_cloudSpecular", &u_cloudSpecular);
			if (subMesh->GetMesh().IsIndexed())
			{
				subMesh->GetMesh().GetIndexBuffer().Bind(prim.indicesCount, prim.indicesOffset);
			}
			subMesh->GetMesh().GetVertexBuffer().Bind();
			// the smoke material: mode 6, two-sided
			bgfx::setState(render_modes::State(render_modes::materials::k_Smoke));
			program->Submit(static_cast<bgfx::ViewId>(viewId));
		}
	}
}

namespace
{
/// Where the player's hand takes its land light: its first bone as the hand was last posed and blended, the matrix the
/// original draws the hand's object with; none before the hand's first pose
std::optional<glm::vec3> HandFirstBonePlace()
{
	if (!Locator::handSystem::has_value())
	{
		return std::nullopt;
	}
	const auto* bones = Locator::handSystem::value().GetWorldBoneMatrices();
	return bones != nullptr && !bones->empty() ? std::optional(glm::vec3(bones->front()[3])) : std::nullopt;
}
} // namespace

void Renderer::DrawObjectReflections(graphics::RenderPass viewId, bool handReflected) const
{
	if (!Locator::handSystem::has_value())
	{
		return;
	}
	const auto& renderCtx = Locator::rendereringSystem::value().GetContext();
	const auto& meshes = Locator::resources::value().GetMeshes();
	const auto& registry = Locator::entitiesRegistry::value();
	const auto& hand = Locator::handSystem::value();
	// DrawUnderWater of the held object (by the hand, after the hand, in its own colour) and of the physics objects
	// (while not wholly under water: y > -r, r = the farthest vertex). "Own colour" is the object colour and specular
	// as the last Draw left them: the land light and cell specular of the physics objects' draw.
	// The physics objects are the awake entries of the physics list (the asleep ones are skipped: no resting proxy, so
	// no broken house); r is the body's radius (the farthest vertex). (pending) a fragment's own 3D object is a rock in
	// the default colour (white, no specular): the original mirrors that rock, openblack the piece. The hand's thrown
	// objects that are not in the physics keep the bounding box radius.
	struct Reflected
	{
		entt::entity entity;
		float radius; ///< < 0: always drawn (the held object); 0: from the bounding box
		float centreY;
	};
	std::vector<Reflected> objects;
	// the render hand's object, held from the press: it casts no dynamic shadow while held, restored when the hand
	// throws it. It is mirrored only with the hand, so not while the hand is hidden
	if (const auto held = hand.GetRenderHandObject();
	    held.has_value() && sea_reflection::ReflectsVillager({.inHand = true, .handReflected = handReflected}))
	{
		objects.push_back({*held, -1.0f, 0.0f});
	}
	Locator::dynamicsSystem::value().ForEachEntry([&objects](const ecs::PhysicsEntry& po) {
		if (po.entity != entt::null && !po.body.resting)
		{
			objects.push_back({po.entity, po.body.Radius(), po.body.Centre().y});
		}
	});
	for (const auto entity : hand.GetThrownObjects())
	{
		if (Locator::dynamicsSystem::value().Find(entity) == nullptr)
		{
			objects.push_back({entity, 0.0f, 0.0f});
		}
	}
	for (const auto& [entity, bodyRadius, centreY] : objects)
	{
		const auto instance = renderCtx.entityInstances.find(entity);
		if (!registry.Valid(entity) || instance == renderCtx.entityInstances.end() || !meshes.Contains(instance->second.meshId))
		{
			continue;
		}
		if (bodyRadius >= 0.0f)
		{
			const auto mesh = meshes.Handle(instance->second.meshId);
			const auto& transform = registry.Get<ecs::components::Transform>(entity);
			// the scale it is drawn at (a creature is drawn smaller in its pen)
			const float radius = bodyRadius > 0.0f ? bodyRadius
			                                       : 0.5f * glm::length(mesh->GetBoundingBox().Size()) *
			                                             ecs::creature_pose::DrawnScale(registry, entity).x;
			if ((bodyRadius > 0.0f ? centreY : transform.position.y) <= -radius)
			{
				continue;
			}
		}
		// DrawUnderWater in the colour the last Draw left (the held object, the physics objects); a burning tree narrowed
		// by its own draw at its whole width, as its draw puts its matrix back after
		auto sea = sea_pass::UnderWaterLastDraw();
		if (registry.AllOf<ecs::components::Tree>(entity) && ecs::fire::Find(entity) != nullptr &&
		    ecs::fire::graphic::TreeDrawColour(entity).has_value())
		{
			sea.widthBack = sea_pass::WidthBack(ecs::fire::graphic::BurntTreeWidth(ecs::life::LifeOf(entity)));
		}
		DrawUnderWater(viewId, entity, sea);
	}
}

void Renderer::DrawFishShoals(graphics::RenderPass viewId) const
{
	const auto& textures = Locator::resources::value().GetTextures();
	constexpr entt::id_type k_Texture = entt::hashed_string("raw/misc0").value();
	constexpr entt::id_type k_Alpha = entt::hashed_string("raw/misc0a").value();
	if (!textures.Contains(k_Texture) || !textures.Contains(k_Alpha))
	{
		return;
	}
	struct Vertex
	{
		float x, y, z, u, v;
		uint32_t abgr;
	};
	std::vector<Vertex> vertices;
	std::as_const(Locator::entitiesRegistry::value())
	    .Each<const ecs::components::FishFarm>(
	        [&vertices](const ecs::components::FishFarm& farm) {
		        if (!farm.shoal.has_value() || !farm.shoal->visible)
		        {
			        return;
		        }
		        const uint32_t colour = (static_cast<uint32_t>(farm.shoal->alpha) << 24) | 0x00FFFFFFu;
		        for (size_t i = 0; i < std::min(farm.shoal->shown, farm.shoal->fish.size()); ++i)
		        {
			        const auto& fish = farm.shoal->fish[i];
			        // a flat sprite: a quad turned about Y, its local x along the heading (billboard::Horizontal); cells 8..23
			        // of the 8 x 8 sheet
			        billboard::Sprite sprite {
			            // drawn before the sea without a mirror: mirrored back in the reflection target (see
			            // DrawPass; on the CPU, vs_blob is shared by 6 programs)
			            .position = sea_pass::Unmirror(fish.position),
			            .size = fish.halfSize,
			            .angle = fish.heading,
			            .cell = fish.cell, // taken before the frame's wrap (frame_anim::FishFrame)
			            .horizontal = true,
			        };
			        const auto quad = billboard::Horizontal(sprite);
			        for (const int k : billboard::k_SpriteTriangles)
			        {
				        const auto& p = quad.corners.at(static_cast<size_t>(k));
				        const auto& uv = quad.uv.at(static_cast<size_t>(k));
				        vertices.push_back({p.x, p.y, p.z, uv.x, uv.y, colour});
			        }
		        }
	        },
	        entt::exclude<ecs::components::Unavailable>);
	if (vertices.empty())
	{
		return;
	}
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
	    .end();
	const auto count = static_cast<uint32_t>(vertices.size());
	if (bgfx::getAvailTransientVertexBuffer(count, layout) < count)
	{
		return;
	}
	bgfx::TransientVertexBuffer buffer;
	bgfx::allocTransientVertexBuffer(&buffer, count, layout);
	std::memcpy(buffer.data, vertices.data(), vertices.size() * sizeof(Vertex));
	const auto* program = _shaderManager->GetShader("WorldTextured");
	program->SetTextureSampler("s_diffuse", 0, *textures.Handle(k_Texture));
	program->SetTextureSampler("s_alpha", 1, *textures.Handle(k_Alpha));
	bgfx::setVertexBuffer(0, &buffer);
	// the misc0 material (inferred), mode 6: SRCALPHA / INVSRCALPHA, no Z write; two-sided. ZFUNC ALWAYS (approximate:
	// the original keeps LESSEQUAL; equivalent because the mirrored land under them wrote no Z)
	bgfx::setState(render_modes::State(render_modes::materials::k_Misc0, {.zFunc = render_modes::ZFunc::Always}));
	program->Submit(static_cast<bgfx::ViewId>(viewId));
}

void Renderer::PreloadForLand() const noexcept
{
	// the land before's kept lower-detail blocks are let go (their buffers freed while bgfx runs)
	_frameLandLod.clear();
	_landLodKept.clear();
	_landLodBuffers = 0;
	// (openblack engine) what the draw would load lazily, loaded with the land: the chimney smoke's alpha texture and the
	// flow's sheet of the hand's glow, which the original makes on the first frame the glow is drawn
	LoadChimneySmokeAlpha();
	LoadHandFlow();
	// the help text's three fonts, which the original loads when it makes its help text, not on the first text drawn
	for (const auto font : {help::TextFont::J0, help::TextFont::F1, help::TextFont::F3})
	{
		[[maybe_unused]] const auto* loaded = GameFontAt(font);
	}
	// Textures and meshes no longer call bgfx::frame() when they are made: two frames here hand everything the land
	// made to the render thread and wait for its upload, so the upload stays in the load and not in the first frames
	bgfx::frame();
	bgfx::frame();
	// then what the mods' grass's first frame would make (only with a mod's grass), after the land's upload: a
	// program's making hands its own frame to the render thread, which before it would carry the land's upload too
	PrepareModGrass();
}

void Renderer::DrawWaterRings(graphics::RenderPass viewId) const
{
	const auto rings = Locator::waterRingSystem::value().GetRings();
	const auto& textures = Locator::resources::value().GetTextures();
	constexpr entt::id_type k_Texture = water_rings::k_TextureId.value();
	constexpr entt::id_type k_Alpha = water_rings::k_AlphaTextureId.value();
	if (rings.empty() || !textures.Contains(k_Texture) || !textures.Contains(k_Alpha))
	{
		return;
	}
	struct Vertex
	{
		float x, y, z, u, v;
		uint32_t abgr;
	};
	std::vector<Vertex> vertices;
	vertices.reserve(rings.size() * 6);
	for (const auto& ring : rings)
	{
		// half size max(age * growth / 700, 0.0001), the z half size x aspect; alpha (255 - 0.364286 age) * A >> 8
		const float half = std::max(static_cast<float>(ring.age) * ring.growth * 0.00142857f, 0.0001f);
		const auto alpha = static_cast<uint32_t>(static_cast<int>((255.0f - static_cast<float>(ring.age % 700) * 0.364286f) *
		                                                          static_cast<float>(ring.argb >> 24)) >>
		                                         8) &
		                   0xFFu;
		// the colour as the creator left it (the light colour was fixed when it was added)
		const uint32_t abgr = argb_colour::ToAbgr(ring.argb, alpha);
		// a flat sprite: a quad turned about Y (billboard::Horizontal), the z half size x the aspect
		billboard::Sprite sprite {
		    .position = ring.position,
		    .size = half,
		    .height = ring.aspect,
		    .angle = ring.angle,
		    .cell = frame_anim::SpriteCell(ring.cell), // fixed at creation
		    .horizontal = true,
		};
		const auto quad = billboard::Horizontal(sprite);
		for (const int k : billboard::k_SpriteTriangles)
		{
			const auto& p = quad.corners.at(static_cast<size_t>(k));
			const auto& uv = quad.uv.at(static_cast<size_t>(k));
			vertices.push_back({p.x, p.y, p.z, uv.x, uv.y, abgr});
		}
	}
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
	    .end();
	const auto count = static_cast<uint32_t>(vertices.size());
	if (bgfx::getAvailTransientVertexBuffer(count, layout) < count)
	{
		return;
	}
	bgfx::TransientVertexBuffer buffer;
	bgfx::allocTransientVertexBuffer(&buffer, count, layout);
	std::memcpy(buffer.data, vertices.data(), vertices.size() * sizeof(Vertex));
	const auto* program = _shaderManager->GetShader("WorldTextured");
	program->SetTextureSampler("s_diffuse", 0, *textures.Handle(k_Texture));
	program->SetTextureSampler("s_alpha", 1, *textures.Handle(k_Alpha));
	bgfx::setVertexBuffer(0, &buffer);
	// smoke.raw in mode 13 (inferred): SRCALPHA / ONE, no Z write
	bgfx::setState(render_modes::State(render_modes::materials::k_SmokeAdditive));
	program->Submit(static_cast<bgfx::ViewId>(viewId));
}

namespace
{
/// A shadow blob's point: the local point `local` of bone `bone` of the drawn pose, through the drawn model matrix
/// (the blobs read the frame's skinned bone buffer). Shared by the villagers' feet and the animals' EBone points.
/// (approximate) The glm chain: the original's, BlobBones + BlobPointExact below, needs the frame's locals
glm::vec3 BlobPointApprox(const glm::mat4& model, const glm::mat4& bone, const glm::vec3& local)
{
	return glm::vec3(model * bone * glm::vec4(local, 1.0f));
}

/// The frame's skinned bone buffer, in clipping space: SkinBones of the frame's locals
/// (SkeletalAnimation::locals, SampleLocal's) under the root BoneRootToClip(object matrix, W); (approximate)
/// the object matrix is FromModel(DrawnModel), openblack's cells. Without a clip, the mesh's rest locals, as the
/// original skins them without an animation. (approximate) a clip of another skeleton also falls back to the rest
/// locals: the original skins any clip. Empty only for a mesh without bones
const std::vector<affine::AffineMatrix>& BlobBones(const glm::mat4& model, const ecs::components::SkeletalAnimation* animation,
                                                   const L3DMesh& mesh, const affine::CameraMatrices& lh,
                                                   std::span<const size_t> wanted, GroundBlobScratch& buffers)
{
	auto& skinned = buffers.skinned;
	skinned.clear();
	const auto& parents = mesh.GetBoneParents();
	const bool clip =
	    animation != nullptr && !ecs::LocalsOf(*animation).empty() && ecs::LocalsOf(*animation).size() == parents.size();
	const auto& source = clip ? ecs::LocalsOf(*animation) : mesh.GetBoneLocals();
	if (source.empty() || source.size() != parents.size())
	{
		return skinned;
	}
	// only the bones the blobs read and those they hang from (affine::SkinNeededBones), the same products as all of them;
	// the others are left at their defaults
	auto& locals = buffers.locals;
	auto& taken = buffers.taken;
	// (SkinNeededBones reads the locals of the taken bones alone, each written below before it is read, so the others
	// keep what they held)
	locals.resize(source.size());
	taken.assign(source.size(), 0);
	for (auto bone : wanted)
	{
		while (bone < source.size() && taken[bone] == 0)
		{
			taken[bone] = 1;
			locals[bone] = affine::FromModel(source[bone]);
			if (bone >= parents.size() || parents[bone] == UINT32_MAX || parents[bone] >= bone)
			{
				break;
			}
			bone = parents[bone];
		}
	}
	const auto root = affine::BoneRootToClip(affine::FromModel(model), lh.worldToClipping);
	affine::SkinNeededBones(locals, parents, root, taken, skinned);
	return skinned;
}

/// A blob's point of a skinned bone: M = Mul(bone, clippingToWorld) (the feet and the EBone points), for an EBone
/// point then MultiplyReversed(M, E), whose translation reads only E's position; the point is the translation row (its y then
/// goes onto the ground)
glm::vec3 BlobPointExact(const affine::AffineMatrix& bone, const affine::AffineMatrix& clippingToWorld,
                         const std::optional<glm::vec3>& eBone)
{
	auto m = affine::Mul(bone, clippingToWorld);
	if (eBone.has_value())
	{
		affine::AffineMatrix e;
		e.m[9] = eBone->x;
		e.m[10] = eBone->y;
		e.m[11] = eBone->z;
		m = affine::MultiplyReversed(m, e);
	}
	return {m.m[9], m.m[10], m.m[11]};
}
} // namespace

void Renderer::DrawGroundBlobs(graphics::RenderPass viewId, const graphics::SuperVillagerFrame& superVillagers,
                               const graphics::ObjectListFrame& objectList, const affine::CameraMatrices& lh) const
{
	const auto& textures = Locator::resources::value().GetTextures();
	constexpr entt::id_type k_Texture = entt::hashed_string("raw/human_shadow").value();
	if (!textures.Contains(k_Texture) || !Locator::terrainSystem::has_value())
	{
		return;
	}
	const auto& island = Locator::terrainSystem::value();
	// each point on the ground + the blob lift (land_morph, algorithm D)
	const auto ground = land_morph::Altitude(island);
	const auto& meshes = Locator::resources::value().GetMeshes();
	using Vertex = GroundBlobScratch::Vertex;
	auto& vertices = _groundBlobs->vertices;
	vertices.clear();
	// the blobs' quads (ground_blobs): opaque at the feet, white
	const auto addQuad = [&vertices](const ground_blobs::Quad& quad) {
		for (const auto i : ground_blobs::k_Indices)
		{
			const auto& p = quad.corners.at(i);
			const auto& uv = ground_blobs::k_Uvs.at(i);
			const auto alpha = static_cast<uint32_t>(ground_blobs::k_Opacity.at(i) * 255.0f);
			vertices.push_back({p.x, p.y, p.z, uv.x, uv.y, alpha << 24u | 0x00FFFFFFu});
		}
	};
	const auto& registry = Locator::entitiesRegistry::value();
	auto& blobBuffers = *_groundBlobs;
	// how far off the distance bands thinned a thing this frame (Renderer::BuildRowDetail): 2 not drawn as a mesh
	const auto thinningOf = [this](entt::entity entity) -> uint8_t {
		const auto index = static_cast<size_t>(entt::to_entity(entity));
		return index < _entityThinning.size() ? _entityThinning[index] : uint8_t {0};
	};
	registry.Each<const ecs::components::Villager, const ecs::components::Transform, const ecs::components::Mesh>(
	    [&](entt::entity entity, const ecs::components::Villager& villager, const ecs::components::Transform& transform,
	        const ecs::components::Mesh& mesh) {
		    // none for villagers in the water (y <= 0.2), nor for one no longer shadowed (a dead one), nor for a
		    // SuperVillager (its temporary shadow turns the human shadow off), nor for one the object draw list leaves out
		    // (the villager's own Draw draws the blobs)
		    if (transform.position.y <= ground_blobs::k_LowestHeight || !villager.humanShadowed || !meshes.Contains(mesh.id) ||
		        std::ranges::find(superVillagers.notHumanShadowed, entity) != superVillagers.notHumanShadowed.end() ||
		        objectList.LeftOut(entity))
		    {
			    return;
		    }
		    // one too far away to be drawn as a mesh: its far blob, both feet at its place on land taken as flat, wider
		    if (thinningOf(entity) == 2)
		    {
			    auto foot = glm::vec3(ecs::DrawnModel(registry, entity, true, ecs::PoseOf::Drawing)[3]);
			    foot.y = land_morph::OnGround(ground, glm::vec2(foot.x, foot.z), ground_blobs::k_FarLift);
			    for (const auto& quad : ground_blobs::Far(foot, transform.scale.x))
			    {
				    addQuad(quad);
			    }
			    return;
		    }
		    const auto l3d = meshes.Handle(mesh.id);
		    // the feet of the drawn pose (ecs/Animations.h) where the villager is drawn (ecs/MobileDrawing.h)
		    const auto* animation = registry.TryGet<const ecs::components::SkeletalAnimation>(entity);
		    const auto bones = ground_blobs::FootBones(
		        animation != nullptr ? std::span<const glm::mat4>(ecs::PoseBones(*animation)) : std::span<const glm::mat4> {},
		        l3d->GetBoneMatrices());
		    if (bones.size() <= ground_blobs::k_FootBones[0])
		    {
			    return;
		    }
		    // the two feet: bone matrix slots 21 and 18 (ends of the leg chains), on the ground + 0.2, of the drawn matrix
		    // (ecs::DrawnModel: in the physics the drawn pose between its last two turns) WITH the slope shear: the villager's
		    // draw applies MultiplyReversed(object matrix, S) with S = identity + the shear cells m1 / m7 before the 3D draw:
		    // the skin's root, and so the feet, are sheared
		    const auto model = ecs::DrawnModel(registry, entity, true, ecs::PoseOf::Drawing);
		    // BlobPointExact on the skinned bones (the clip's locals, or the rest ones without a clip); BlobPointApprox, the
		    // glm chain (approximate), only for a mesh without bones
		    const auto& skinned = BlobBones(model, animation, *l3d, lh, ground_blobs::k_FootBones, blobBuffers);
		    const auto foot = [&](size_t bone) {
			    auto p = skinned.empty() ? BlobPointApprox(model, bones[bone], glm::vec3(0.0f))
			                             : BlobPointExact(skinned[bone], lh.clippingToWorld, std::nullopt);
			    p.y = land_morph::OnGround(ground, glm::vec2(p.x, p.z), ground_blobs::k_Lift);
			    return p;
		    };
		    const auto a = foot(ground_blobs::k_FootBones[0]);
		    const auto b = foot(ground_blobs::k_FootBones[1]);
		    // the light offset projected onto the land's plane, n = the land normal there
		    const auto n = island.GetNormalAt(glm::vec2(transform.position.x, transform.position.z));
		    const auto feet = ground_blobs::Feet(a, b, ground_blobs::Fall(n, transform.scale.x));
		    addQuad(feet[0]);
		    addQuad(feet[1]);
	    },
	    entt::exclude<ecs::components::Unavailable>);
	// Animals (with the human shadow flag): the points of their mesh's EBone block, 2 or 4 quads. The original passes
	// the first quad of each pair V = D (it builds D + (P1 - P0) / 2 but hands over &D); the second gets D + (P0 - P1) / 2.
	registry.Each<const ecs::components::Animal, const ecs::components::Transform, const ecs::components::Mesh>(
	    [&](entt::entity entity, const ecs::components::Animal& animal, const ecs::components::Transform& transform,
	        const ecs::components::Mesh& mesh) {
		    // the animal's Draw draws them, so none for one the object draw list leaves out, nor for a mod's variant drawn
		    // under the ground (sdk.world.set_drawn_depth)
		    if (!animal.humanShadowed || transform.position.y <= ground_blobs::k_LowestHeight || !meshes.Contains(mesh.id) ||
		        objectList.LeftOut(entity) || registry.AllOf<ecs::components::ModDrawnDepth>(entity) || thinningOf(entity) == 2)
		    {
			    return;
		    }
		    const auto l3d = meshes.Handle(mesh.id);
		    const auto& points = l3d->GetBlobPoints();
		    // the blobs read the bone buffer filled with the frame's skinning: the animated pose, as the villagers above;
		    // the bind pose only without a matching SkeletalAnimation
		    const auto* animation = registry.TryGet<const ecs::components::SkeletalAnimation>(entity);
		    const auto& bones = animation != nullptr && ecs::PoseBones(*animation).size() == l3d->GetBoneMatrices().size()
		                            ? ecs::PoseBones(*animation)
		                            : l3d->GetBoneMatrices();
		    if (points.empty())
		    {
			    return;
		    }
		    // the matrix the mesh is drawn with this frame (the root bone x object matrix x world-to-clip):
		    // ecs::DrawnModel (HandDrawPose in the render hand, then PhysicsDrawPose, DrawPosition, Transform) WITH the slope
		    // shear: the animal's draw applies MultiplyReversed(object matrix, S), which shears the matrix the skin's root and
		    // so the blobs come from
		    const auto model = ecs::DrawnModel(registry, entity, true, ecs::PoseOf::Drawing);
		    // the land normal at the drawn matrix's translation x, z
		    const auto n = island.GetNormalAt(glm::vec2(model[3].x, model[3].z));
		    const auto d = ground_blobs::Fall(n, transform.scale.x);
		    // BlobPointExact on the skinned bones (the clip's locals, or the rest ones without a clip); BlobPointApprox, the
		    // glm chain (approximate), only for a point whose bone the mesh does not have
		    std::array<size_t, 4> blobBones {};
		    for (size_t k = 0; k < points.size() && k < blobBones.size(); ++k)
		    {
			    blobBones.at(k) = points[k].first;
		    }
		    const auto& skinned =
		        BlobBones(model, animation, *l3d, lh,
		                  std::span<const size_t>(blobBones).first(std::min<size_t>(points.size(), 4)), blobBuffers);
		    std::array<glm::vec3, 4> p {};
		    for (size_t k = 0; k < points.size(); ++k)
		    {
			    const auto& [bone, position] = points[k];
			    const auto boneMatrix = bone < bones.size() ? bones[bone] : glm::mat4(1.0f);
			    p[k] = bone < skinned.size() ? BlobPointExact(skinned[bone], lh.clippingToWorld, position)
			                                 : BlobPointApprox(model, boneMatrix, position);
			    p[k].y = land_morph::OnGround(ground, glm::vec2(p[k].x, p[k].z), ground_blobs::k_Lift);
		    }
		    for (size_t k = 0; k + 1 < points.size(); k += 2)
		    {
			    addQuad(ground_blobs::MakeQuad(p[k], d));
			    addQuad(ground_blobs::MakeQuad(p[k + 1], d + (p[k] - p[k + 1]) * 0.5f));
		    }
	    },
	    entt::exclude<ecs::components::Unavailable>);
	if (vertices.empty())
	{
		return;
	}
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
	    .end();
	const auto count = static_cast<uint32_t>(vertices.size());
	if (bgfx::getAvailTransientVertexBuffer(count, layout) < count)
	{
		return;
	}
	bgfx::TransientVertexBuffer buffer;
	bgfx::allocTransientVertexBuffer(&buffer, count, layout);
	std::memcpy(buffer.data, vertices.data(), vertices.size() * sizeof(Vertex));
	const auto* program = _shaderManager->GetShader("Blob");
	program->SetTextureSampler("s_diffuse", 0, *textures.Handle(k_Texture));
	bgfx::setVertexBuffer(0, &buffer);
	// mode 6, no Z write, cull none
	bgfx::setState(render_modes::State(render_modes::Mode::AlphaTexturedAlphaNoZWrite));
	program->Submit(static_cast<bgfx::ViewId>(viewId));
}

void Renderer::DrawFarVillagers(graphics::RenderPass viewId, const Camera& camera) const
{
	const auto& textures = Locator::resources::value().GetTextures();
	constexpr entt::id_type k_Smoke = entt::hashed_string("raw/smoke").value();
	constexpr entt::id_type k_SmokeAlpha = entt::hashed_string("raw/smokea").value();
	if (_farVillagers.empty() || !_farSmudgeSize.has_value() || !textures.Contains(k_Smoke) || !textures.Contains(k_SmokeAlpha))
	{
		return;
	}
	struct Vertex
	{
		float x, y, z, u, v;
		uint32_t abgr;
	};
	// each a sprite facing the view (mode A) of the smoke's first frame, black at the smudge's alpha
	const auto frame = billboard::CameraFrame::From(camera);
	const uint32_t abgr = argb_colour::ToAbgr(static_cast<uint32_t>(ground_blobs::k_SmudgeAlpha) << 24u);
	std::vector<Vertex> vertices;
	vertices.reserve(_farVillagers.size() * billboard::k_SpriteTriangles.size());
	for (const auto& far : _farVillagers)
	{
		const billboard::Sprite sprite {
		    .position = far.position + glm::vec3(0.0f, ground_blobs::k_SmudgeRise * far.scale, 0.0f),
		    .size = *_farSmudgeSize,
		    .height = ground_blobs::k_SmudgeTallness,
		    .argb = static_cast<uint32_t>(ground_blobs::k_SmudgeAlpha) << 24u,
		};
		const auto quad = billboard::SpriteQuad(sprite, frame);
		if (!quad.has_value())
		{
			continue;
		}
		for (const auto corner : billboard::k_SpriteTriangles)
		{
			const auto& p = quad->corners.at(static_cast<size_t>(corner));
			const auto& uv = quad->uv.at(static_cast<size_t>(corner));
			vertices.push_back({p.x, p.y, p.z, uv.x, uv.y, abgr});
		}
	}
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
	    .end();
	const auto count = static_cast<uint32_t>(vertices.size());
	if (count == 0 || bgfx::getAvailTransientVertexBuffer(count, layout) < count)
	{
		return;
	}
	bgfx::TransientVertexBuffer buffer;
	bgfx::allocTransientVertexBuffer(&buffer, count, layout);
	std::memcpy(buffer.data, vertices.data(), vertices.size() * sizeof(Vertex));
	const auto* program = _shaderManager->GetShader("WorldTextured");
	program->SetTextureSampler("s_diffuse", 0, *textures.Handle(k_Smoke));
	program->SetTextureSampler("s_alpha", 1, *textures.Handle(k_SmokeAlpha));
	bgfx::setVertexBuffer(0, &buffer);
	// the smoke material: SRCALPHA / INVSRCALPHA, no Z write, both faces
	bgfx::setState(render_modes::State(render_modes::materials::k_Smoke));
	program->Submit(static_cast<bgfx::ViewId>(viewId));
}

void Renderer::BuildObjectListRows(const DrawSceneDesc& drawDesc) const
{
	_objectListRows.clear();
	const auto& frame = drawDesc.objectList;
	if (frame.ran && frame.applied && Locator::rendereringSystem::has_value())
	{
		const auto& renderCtx = Locator::rendereringSystem::value().GetContext();
		// the left-out objects by entity index, read at once for each row (ObjectListFrame::LeftOut's answer); its own
		// search where two of them share an index or one is past the table
		constexpr uint32_t k_DenseIndices = 1u << 18u;
		_objectListHidden.clear();
		bool dense = true;
		for (const auto object : frame.hidden)
		{
			const auto index = entt::to_entity(object);
			if (object == entt::null || index >= k_DenseIndices)
			{
				dense = false;
				break;
			}
			if (index >= _objectListHidden.size())
			{
				_objectListHidden.resize(static_cast<size_t>(index) + 1, entt::null);
			}
			if (_objectListHidden[index] != entt::null && _objectListHidden[index] != object)
			{
				dense = false;
				break;
			}
			_objectListHidden[index] = object;
		}
		const auto leftOut = [&frame, dense, this](entt::entity object) {
			if (!dense)
			{
				return frame.LeftOut(object);
			}
			const auto index = entt::to_entity(object);
			return index < _objectListHidden.size() && _objectListHidden[index] == object;
		};
		for (const auto& row : renderCtx.entityRows)
		{
			// a held object's row is never left out: the hand draws it, outside the list
			if (!leftOut(row.entity) || renderCtx.sortedInstances.contains(row.index))
			{
				continue;
			}
			if (_objectListRows.empty())
			{
				_objectListRows.assign(renderCtx.instanceUniforms.size(), 1);
			}
			if (row.index < _objectListRows.size())
			{
				_objectListRows[row.index] = 0;
			}
		}
	}
}

void Renderer::BuildRowDetail(const DrawSceneDesc& drawDesc) const
{
	_rowDetail.clear();
	_rowDetailCounts = {};
	_rowThinCounts = {};
	_entityThinning.clear();
	_farVillagers.clear();
	_meshBoxes.clear();
	_rowDepths.clear();
	const auto level = Locator::config::has_value() ? Locator::config::value().detailLevel : detail_level::k_Default;
	// (debug) OPENBLACK_DRAW_BY_DISTANCE=0 in debug mode: the switch starts off, every model drawn whole as the patched
	// original draws it at any distance (its level-of-detail distances 100000), so a shot of the original's own frame
	// compares the same meshes; the Land Island window's switch shows it and turns it on again
	static const bool k_StartWhole = []() {
		const char* value = std::getenv("OPENBLACK_DRAW_BY_DISTANCE"); // NOLINT(concurrency-mt-unsafe)
		return value != nullptr && std::string_view(value) == "0";
	}();
	static bool startTaken = false;
	if (!startTaken && Locator::config::has_value())
	{
		startTaken = true;
		if (k_StartWhole && Locator::config::value().debugMode)
		{
			Locator::config::value().drawByDistance = false;
		}
	}
	const bool switchOn = !Locator::config::has_value() || Locator::config::value().drawByDistance;
	if (!detail_level::DrawsByDistance(level, switchOn) || drawDesc.camera == nullptr ||
	    !Locator::rendereringSystem::has_value() || !Locator::entitiesRegistry::has_value() || !Locator::resources::has_value())
	{
		return;
	}
	const auto& renderCtx = Locator::rendereringSystem::value().GetContext();
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	const auto& meshes = Locator::resources::value().GetMeshes();
	const auto rows = renderCtx.instanceUniforms.size();
	_rowEntities.assign(rows, entt::null);
	for (const auto& row : renderCtx.entityRows)
	{
		if (row.index < rows)
		{
			_rowEntities[row.index] = row.entity;
		}
	}
	const auto eye = drawDesc.camera->GetOrigin();
	const auto forward = drawDesc.camera->GetForward();
	_paperTurn = mesh_detail::PaperTurn(eye, drawDesc.camera->GetFocus());
	const float modelDetail = detail_level::ModelDetail(level);
	// the components read for every row, each storage looked up once a frame (a row's reads then ask the storage alone,
	// the same answers as the registry's)
	namespace components = ecs::components;
	const auto* transforms = registry.StorageIfAny<components::Transform>();
	const auto* meshComponents = registry.StorageIfAny<components::Mesh>();
	const auto* detailMeshes = registry.StorageIfAny<components::DetailMesh>();
	const auto* superVillagers = registry.StorageIfAny<components::SuperVillager>();
	const auto* importances = registry.StorageIfAny<components::DrawImportance>();
	const auto* trees = registry.StorageIfAny<components::Tree>();
	const auto* inPhysics = registry.StorageIfAny<components::InPhysics>();
	const auto* villagers = registry.StorageIfAny<components::Villager>();
	const auto* animals = registry.StorageIfAny<components::Animal>();
	const auto* flowers = registry.StorageIfAny<components::Flowers>();
	const auto* fields = registry.StorageIfAny<components::Field>();
	const auto has = [](const entt::sparse_set* storage, entt::entity entity) {
		return storage != nullptr && storage->contains(entity);
	};
	// each model's parts' levels together, once a model
	const auto levelsOf = [this, &meshes](entt::id_type meshId) {
		const bool loaded = meshes.Contains(meshId);
		// (debug) a model asked for before it is loaded, once a model a game: its levels are worked out once it is
		if (!loaded && Locator::config::value().debugMode && _meshLevels.NoteUnloaded(meshId))
		{
			SPDLOG_LOGGER_INFO(spdlog::get("graphics"),
			                   "Model levels: model {:#x} drawn before it is loaded ({} so far this game), its levels worked "
			                   "out once it is",
			                   meshId, _meshLevels.UnloadedCount());
		}
		return _meshLevels.Of(meshId, loaded, [&meshes, meshId]() {
			uint8_t levels = 0;
			for (const auto& subMesh : meshes.Handle(meshId)->GetSubMeshes())
			{
				if (!subMesh->IsPhysics())
				{
					levels = static_cast<uint8_t>(levels | (subMesh->GetFlags().lodMask & mesh_detail::k_EveryLevel));
				}
			}
			return levels;
		});
	};
	// each model's box, looked up once a frame (none for a model the cache does not hold)
	const auto boxOf = [this, &meshes](entt::id_type meshId) -> const std::optional<std::pair<glm::vec3, glm::vec3>>& {
		const auto [found, inserted] = _meshBoxes.try_emplace(meshId);
		if (inserted && meshes.Contains(meshId))
		{
			const auto box = meshes.Handle(meshId)->GetBoundingBox();
			found->second = std::pair(box.minima, box.maxima);
		}
		return found->second;
	};
	// a row's view depth of its model's box's centre, worked out once a frame for that model (both passes below read it)
	const auto depthOf = [&](uint32_t row, entt::id_type boxMesh, const std::pair<glm::vec3, glm::vec3>& box) {
		if (_rowDepths.empty())
		{
			_rowDepths.assign(rows, std::nullopt);
		}
		auto& kept = _rowDepths[row];
		if (!kept.has_value() || kept->first != boxMesh)
		{
			const auto& model = renderCtx.instanceUniforms[row];
			const auto centre = glm::vec3(model * glm::vec4((box.first + box.second) * 0.5f, 1.0f));
			kept = std::pair(boxMesh, mesh_detail::ViewDepth(centre, eye, forward));
		}
		return kept->second;
	};
	// a model whose band changes how it is drawn: one with a high, std and low mesh (a villager, an animal, a bird), or one
	// whose parts are drawn at some levels only (a tree's far card). A model with three meshes takes the most reach (the
	// user's choice of 2026-10-15, mesh_detail::k_ThreeMeshReach); every other its own
	const auto bandOf = [&](uint32_t row, entt::id_type boxMesh, bool threeMeshes) -> std::optional<mesh_detail::Mesh> {
		const auto entity = row < _rowEntities.size() ? _rowEntities[row] : entt::entity(entt::null);
		if (entity == entt::null || !registry.Valid(entity) || renderCtx.sortedInstances.contains(row))
		{
			return std::nullopt;
		}
		const auto& box = boxOf(boxMesh);
		const auto* transform = box.has_value() ? ecs::Registry::TryGetIn<components::Transform>(transforms, entity) : nullptr;
		if (transform == nullptr)
		{
			return std::nullopt;
		}
		float reach = mesh_detail::k_ThreeMeshReach;
		if (!threeMeshes)
		{
			const auto* importance = ecs::Registry::TryGetIn<components::DrawImportance>(importances, entity);
			reach = mesh_detail::Reach(importance != nullptr ? importance->importance : 0.0f,
			                           mesh_detail::ScaledRadius(box->second - box->first, transform->scale.x), modelDetail);
		}
		return mesh_detail::Choose(depthOf(row, boxMesh, *box), reach, false).mesh;
	};
	for (const auto& [meshId, placers] : renderCtx.instancedDrawDescs)
	{
		const uint8_t levels = levelsOf(meshId);
		const bool partsDiffer = mesh_detail::PartsDifferByLevel(levels);
		// a range of a high mesh (every row of a range is of one model, so its first row's entity tells)
		const auto first = placers.offset < rows ? _rowEntities[placers.offset] : entt::entity(entt::null);
		const auto* firstDetail = first != entt::null && registry.Valid(first)
		                              ? ecs::Registry::TryGetIn<components::DetailMesh>(detailMeshes, first)
		                              : nullptr;
		const bool highRange = firstDetail != nullptr && firstDetail->high == meshId;
		// a mod's model drawn in place of the range's mesh (a replacement): its rows past the high band draw the original
		// (no mods, none: one lookup in the mods' index, ModScriptsInterface::DrawnMesh)
		const bool modReplaced = Locator::modScripts::has_value() && Locator::modScripts::value().DrawnMesh(meshId).has_value();
		if (!highRange && !partsDiffer && !modReplaced)
		{
			continue;
		}
		for (uint32_t i = 0; i < placers.count; ++i)
		{
			const auto row = placers.offset + i;
			if (row >= rows)
			{
				break;
			}
			const auto entity = _rowEntities[row];
			const auto* detail = highRange && entity != entt::null && registry.Valid(entity)
			                         ? ecs::Registry::TryGetIn<components::DetailMesh>(detailMeshes, entity)
			                         : nullptr;
			// a model with three meshes is drawn as its high one only while its range is of its high one (a SuperVillager's
			// HD body keeps its own)
			const bool threeMeshes = detail != nullptr && detail->high == meshId && !has(superVillagers, entity);
			if (!threeMeshes && !partsDiffer && !modReplaced)
			{
				continue;
			}
			// the bands of a model with three meshes are its std mesh's box, as its bounds and its pick are
			const auto* own = threeMeshes ? ecs::Registry::TryGetIn<components::Mesh>(meshComponents, entity) : nullptr;
			const auto band = bandOf(row, own != nullptr ? own->id : meshId, threeMeshes);
			if (!band.has_value() || *band == mesh_detail::Mesh::High)
			{
				continue;
			}
			if (_rowDetail.empty())
			{
				_rowDetail.assign(rows, RowDetail {});
			}
			auto& out = _rowDetail[row];
			if (threeMeshes)
			{
				const auto drawn = *band == mesh_detail::Mesh::Low && detail->low != 0 && meshes.Contains(detail->low)
				                       ? detail->low
				                       : (own != nullptr ? own->id : meshId);
				out.mesh = drawn;
				++_rowDetailCounts[drawn == detail->low ? 1 : 0];
				continue;
			}
			// past the high band a replaced model is drawn as the original's, its levels' parts as the original's are
			out.mesh = mesh_detail::FarDrawnMesh(modReplaced, *band, meshId);
			out.farOriginal = out.mesh != 0;
			const auto held = mesh_detail::HeldChoice(*band, levels);
			out.levelBit = mesh_detail::LevelBit(held);
			// a tree's far card is drawn upright, turned to the camera, while it stands in the map
			// (one burning with its own ALPHAREF keeps its own matrix)
			out.paper = held == mesh_detail::Mesh::Low && has(trees, entity) && !has(inPhysics, entity) &&
			            !renderCtx.forcedAlphaRefs.contains(row);
			++_rowDetailCounts[out.paper ? 2 : (held == mesh_detail::Mesh::Low ? 1 : 0)];
		}
	}
	// The thinned things far off (the user's choice of 2026-12-17): villagers, animals and birds, bushes, flowers and a
	// field's crop fade out over the far end of the bands at the most reach, and past it are not drawn as a mesh; a
	// villager then shows as its far blob and smudge. Buildings, the temple, creatures, miracles and everything else
	// are always drawn
	const auto thinned = [&](entt::entity entity) {
		if (has(villagers, entity) || has(animals, entity) || has(flowers, entity) || has(fields, entity))
		{
			return true;
		}
		const auto* tree = ecs::Registry::TryGetIn<components::Tree>(trees, entity);
		return tree != nullptr && far_thinning::ThinnedTree(tree->type);
	};
	for (const auto& entityRow : renderCtx.entityRows)
	{
		const auto row = entityRow.index;
		const auto entity = entityRow.entity;
		// (the cheap tests first; every test is pure, so the same rows pass)
		if (row >= rows || (row < _objectListRows.size() && _objectListRows[row] == 0) || !registry.Valid(entity) ||
		    !thinned(entity) || renderCtx.sortedInstances.contains(row))
		{
			continue;
		}
		const auto* own = ecs::Registry::TryGetIn<components::Mesh>(meshComponents, entity);
		const auto* box = own != nullptr ? &boxOf(own->id) : nullptr;
		if (box == nullptr || !box->has_value())
		{
			continue;
		}
		const auto& model = renderCtx.instanceUniforms[row];
		const auto band = mesh_detail::Choose(depthOf(row, own->id, **box), far_thinning::k_Reach, true);
		const auto thinning = far_thinning::Of(band);
		if (thinning == far_thinning::Thinning::Whole)
		{
			continue;
		}
		if (_rowDetail.empty())
		{
			_rowDetail.assign(rows, RowDetail {});
		}
		if (_objectListRows.empty())
		{
			_objectListRows.assign(rows, 1);
		}
		const auto index = static_cast<size_t>(entt::to_entity(entity));
		if (index >= _entityThinning.size())
		{
			_entityThinning.resize(index + 1, 0);
		}
		// out of every draw of its rows; a fading one is drawn on its own after its range (DrawPass)
		_objectListRows[row] = 0;
		if (thinning == far_thinning::Thinning::Fading)
		{
			_rowDetail[row].fade = band.alpha;
			_entityThinning[index] = 1;
			++_rowThinCounts[0];
			continue;
		}
		_entityThinning[index] = 2;
		++_rowThinCounts[1];
		if (has(villagers, entity))
		{
			const auto* transform = ecs::Registry::TryGetIn<components::Transform>(transforms, entity);
			const float scale = transform != nullptr ? transform->scale.x : 1.0f;
			_farVillagers.push_back({.position = glm::vec3(model[3]), .scale = scale});
			if (!_farSmudgeSize.has_value())
			{
				_farSmudgeSize = ground_blobs::k_SmudgeHalfWidth * scale;
			}
		}
	}
}

void Renderer::DrawPaperRows(const L3DMesh& mesh, L3DMeshSubmitDesc& submitDesc, uint32_t offset, uint32_t count,
                             const std::function<bool(uint32_t)>& drawn) const
{
	const auto& renderCtx = Locator::rendereringSystem::value().GetContext();
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	std::vector<uint32_t> rows;
	for (uint32_t row = offset; row < offset + count; ++row)
	{
		if (row < _rowDetail.size() && _rowDetail[row].paper && drawn(row))
		{
			rows.push_back(row);
		}
	}
	constexpr uint16_t k_Stride = sizeof(glm::mat4) + sizeof(glm::vec4);
	const auto paperCount = static_cast<uint32_t>(rows.size());
	if (paperCount == 0 || bgfx::getAvailInstanceDataBuffer(paperCount, k_Stride) < paperCount)
	{
		return;
	}
	bgfx::InstanceDataBuffer instances;
	bgfx::allocInstanceDataBuffer(&instances, paperCount, k_Stride);
	for (uint32_t i = 0; i < paperCount; ++i)
	{
		const auto row = rows[i];
		const auto& own = renderCtx.instanceUniforms[row];
		const auto entity = row < _rowEntities.size() ? _rowEntities[row] : entt::entity(entt::null);
		const auto* transform = entity != entt::null ? registry.TryGet<const ecs::components::Transform>(entity) : nullptr;
		auto model = mesh_detail::PaperMatrix(glm::vec3(own[3]), transform != nullptr ? transform->scale.x : 1.0f, _paperTurn);
		// the row's own values the shader reads from its matrix's fourth components (its fade, its texture's steps), but
		// no sway: the card stands as the camera turns it
		model[0].w = own[0].w;
		model[1].w = own[1].w;
		model[2].w = 0.0f;
		std::memcpy(instances.data + (i * k_Stride), &model, sizeof(glm::mat4));
		std::memcpy(instances.data + (i * k_Stride) + sizeof(glm::mat4), &renderCtx.instanceColours[row], sizeof(glm::vec4));
	}
	submitDesc.levelBit = mesh_detail::LevelBit(mesh_detail::Mesh::Low);
	submitDesc.transientInstance = &instances;
	DrawMesh(mesh, submitDesc, std::numeric_limits<uint8_t>::max());
	submitDesc.transientInstance = nullptr;
}

void Renderer::PreDraw(const DrawSceneDesc& drawDesc) const noexcept
{
	auto& profiler = Locator::profiler::value();
	// the wind's leans of the trees the shader sways, those the rows were last written with (RenderContext::treeLeans)
	_frameLeans = Locator::rendereringSystem::has_value() ? Locator::rendereringSystem::value().GetContext().treeLeans
	                                                      : tree_sway::Leans {};
	_frameLeanUniform = tree_sway::UniformOf(_frameLeans);
	// the object rows the draw list leaves out of this frame, which the object draw skips
	{
		auto rows = profiler.BeginScoped(Profiler::Stage::PreObjectRows);
		BuildObjectListRows(drawDesc);
		BuildRowDetail(drawDesc);
	}
	std::optional<Profiler::Stage> part;
	// each part of the preparation timed on its own (frame stats), one after the other
	const auto timePart = [&profiler, &part](std::optional<Profiler::Stage> next) {
		if (part.has_value())
		{
			profiler.End(*part);
		}
		part = next;
		if (part.has_value())
		{
			profiler.Begin(*part);
		}
	};
	// (openblack engine) what DrawScene wrote before it drew, in the same order: the sky type of the frame, the dome,
	// the land light table, the frame's light, the dynamic shadows and the clouds. Kept on the logic side so that the
	// draw only reads (docs/wiki/engine/loop.md#threads-plan). Not with the full screen film (DrawScene's first test), as
	// before
	if (video::Get().CoversScreen() || video::GetFallingSpell().HidesWorld())
	{
		// no PSys list of an earlier frame (its pointers into the effects) survives a frame
		// without PreDraw
		_particleFrame.Clear();
		return;
	}
	// The sky, once a frame from the landscape draw: it samples the sky type of the visual time, then rebuilds the land
	// light table (UpdateLandLight below) and advances the dome. Here once per DrawScene, so the reflection pass does not
	// advance the dome a second time. The dome moves on with every scene drawn, whether or not the sky is drawn.
	timePart(Profiler::Stage::PreSkyAndLight);
	if (Locator::skySystem::has_value())
	{
		auto sky = profiler.BeginScoped(Profiler::Stage::PreSky);
		Locator::skySystem::value().UpdateFrame(true);
		// A frame drawn inside the temple shows the sun again, whatever a script had set
		if (InTemple() && Locator::entitiesRegistry::has_value())
		{
			ecs::sun_draw::ShowAgain(Locator::entitiesRegistry::value(), Locator::skySystem::value().GetSun());
		}
	}
	UpdateLandLight();
	UpdateSkyTint();
	// Before the models, the landscape draw sets the engine's one light for this frame. The focus is the player hand's
	// model position, used even while the hand is hidden, and not the point under the cursor of GetPlayerHandPositions.
	// Known difference: with the cursor off the land the original still moves the hand along the mouse ray at its
	// distance from view (it keeps |camera - position| when the ray misses), while HandSystem::Place leaves the hand
	// where it was last placed, so at night the light stays there.
	bool placed = false;
	// Inside the temple the hand carries no light, and the light stays the default sun
	if (!InTemple() && Locator::dayNightClock::has_value() && Locator::handSystem::has_value() &&
	    Locator::entitiesRegistry::has_value() && drawDesc.camera != nullptr)
	{
		const auto hand = Locator::handSystem::value().GetPlayerHands()[0];
		const auto& registry = Locator::entitiesRegistry::value();
		if (registry.Valid(hand))
		{
			// the sky type of the visual time computed there, not the frame's sample (the same value: the sky samples the
			// same visual time right after)
			model_light::UpdateFrameLight(registry.Get<const ecs::components::Transform>(hand).position,
			                              drawDesc.camera->GetOrigin(),
			                              sky_type::At(Locator::dayNightClock::value().Clock().GetVisualTime()));
			placed = true;
		}
	}
	if (!placed)
	{
		// The original sets the light every frame; with no hand or camera to place it here, the light falls back to
		// its day branch, the default sun, instead of keeping an old frame's (inferred)
		model_light::SetLight(model_light::k_DefaultSun);
	}
	timePart(Profiler::Stage::PreShadows);
	// the frame's poses by instance, made once for the shadow list and every draw pass (FramePoses)
	_framePoses.reset();
	if (Locator::rendereringSystem::has_value() && Locator::entitiesRegistry::has_value())
	{
		_framePoses = ecs::PosesByInstance(Locator::rendereringSystem::value().GetContext());
	}
	UpdateShadows(drawDesc);
	timePart(Profiler::Stage::PreCloudsAndMists);
	if (drawDesc.drawIsland)
	{
		auto cloudsLandLight = profiler.BeginScoped(Profiler::Stage::PreCloudsLandLight);
		UpdateClouds();
	}
	// Distance haze of this frame (graphics::haze::Frame and the "Fog" detail key), from the
	// land light table just built: the same for the reflection and the main pass
	_haze = IsLandLit() ? haze::Frame() : haze::Params {};
	_hazeUniforms = haze::Uniforms(_haze);
	// the clouds the main view draws (each is queued with the blended things); only the
	// main pass with the sky collects them (the reflection does not)
	_preClouds.clear();
	if (drawDesc.drawSky)
	{
		_preClouds = CollectClouds(*drawDesc.camera);
	}
	// the temples' lanterns, every frame of the world view whatever is on screen, after the night lights' stamps and
	// before the objects: made with their lights' draws on the temple's first lit frame, then drawn while it is lit
	if (!InTemple() && Locator::entitiesRegistry::has_value())
	{
		auto* lights = Locator::villageLightSystem::has_value() ? &Locator::villageLightSystem::value() : nullptr;
		worship::citadel_lanterns::DrawAll(Locator::entitiesRegistry::value(), lights);
	}
	// The main pass's writes that the logic shares, in the order and under the tests the main pass made them (the
	// reflection pass makes none of them): with the entities, the creators of the surfaces of revolution that are
	// gone, then the mists (with the sky, with or without the entities: Mist.counter, mists::Submit's list), the
	// chimney smoke (with the sprites: after the clouds' and the night lights' CRT draws, as before), the rain
	// (RainSystemInterface::TakeTiles) and the influence border's alpha
	if (drawDesc.drawEntities)
	{
		particles::surf_revol::PruneCreators();
	}
	_preMists.clear();
	_preMapMists = 0;
	if (drawDesc.drawSky)
	{
		auto mists = profiler.BeginScoped(Profiler::Stage::PreMists);
		_preMists = CollectMists(*drawDesc.camera);
	}
	timePart(Profiler::Stage::PreSmoke);
	_preSmoke.clear();
	if (drawDesc.drawEntities && drawDesc.drawSprites)
	{
		_preSmoke = CollectChimneySmoke(*drawDesc.camera);
	}
	timePart(Profiler::Stage::PreRainAndSnow);
	_preRain.clear();
	_preSnow.clear();
	_preInfluenceScroll.reset();
	if (rain::FrameTakesTiles(drawDesc.drawEntities, InTemple()))
	{
		_preRain = CollectRain(*drawDesc.camera);
	}
	if (snowfall::FrameTakesTiles(drawDesc.drawEntities, InTemple()))
	{
		_preSnow = CollectSnow(*drawDesc.camera);
	}
	timePart(Profiler::Stage::PreInfluenceCurtain);
	if (drawDesc.drawEntities)
	{
		UpdateInfluenceCurtain(*drawDesc.camera);
	}
	// the temples' leash posts, every frame of the world view (the landscape draw moves their spin on, whatever is on
	// screen); not inside the temple, where the world is not drawn
	timePart(Profiler::Stage::PreLights);
	_frameLeashPosts.clear();
	_frameLightColumns.clear();
	_frameLightbulbs.clear();
	if (!InTemple())
	{
		CollectLeashPosts();
		CollectLightColumns(drawDesc);
		// the creatures' light bulbs, as the frame aged them (RendererLightbulbs.cpp)
		CollectLightbulbs(drawDesc);
	}
	// the golden showers the effects' atoms draw over their objects join the sparkles' queue, from the world's effects
	// drawn in the main view with the entities, as CollectFrameParticles collects them
	timePart(Profiler::Stage::PreParticles);
	{
		const auto showers = profiler.BeginSummedScoped(Profiler::Stage::PreParticlesShowers);
		if (drawDesc.viewId == graphics::RenderPass::Main && drawDesc.camera != nullptr && drawDesc.drawEntities)
		{
			auto inputs = particles::manager::LiveInputs();
			inputs.turnFraction = drawDesc.clock.turnFraction;
			particles::manager::QueueShowers(inputs);
		}
		// the gold scrolls' sparkles the object draw list queued: they step when the blended things are drawn, at the
		// frame's end, after everything else of the frame's logic; then only they are collected
		ecs::script_highlight::DrainSparkles(drawDesc.clock.frameGameMs);
	}
	// the main pass's PSys collects, made here once with what the draw used to pass them (the desc's turn fraction,
	// camera origin and hand) and under the same tests (the main view; the Sorted pieces with
	// the entities). After PruneCreators above, as the draw's surf_revol::Collect was
	CollectFrameParticles(drawDesc);
	// the camera's force field, after the weather's and before the villagers' names, as the game's world draw does
	{
		const auto forceField = profiler.BeginSummedScoped(Profiler::Stage::PreParticlesForceField);
		BuildForceField(drawDesc);
	}
	// the poses the draw reads, made now on this thread (ecs::MakeDrawnPoses): the posed entities with a drawn row
	timePart(Profiler::Stage::PrePoses);
	if (Locator::entitiesRegistry::has_value() && Locator::rendereringSystem::has_value())
	{
		ecs::MakeDrawnPoses(Locator::rendereringSystem::value().GetContext(), _objectListRows);
	}
	timePart(std::nullopt);
}

void Renderer::BuildForceField(const DrawSceneDesc& drawDesc) const
{
	_forceField.reset();
	if (InTemple() || !Locator::cameraZoneSystem::has_value())
	{
		return;
	}
	auto& zones = Locator::cameraZoneSystem::value();
	zones.UpdateForceField(static_cast<float>(drawDesc.clock.frameGameMs) * 0.001f);
	auto* sheet = zones.GetForceField();
	if (sheet == nullptr)
	{
		return;
	}
	std::vector<particles::LightSheet::Vertex> vertices;
	std::vector<uint32_t> triangles;
	sheet->Build(vertices, triangles);
	_forceField =
	    particles::draw::LightSheetSurface(vertices, triangles, particles::draw::k_ForceFieldTexture, sheet->Middle());
}

namespace
{
/// The particle service (Locator::particleSystem), which keeps the sheets of light
ecs::systems::ParticleSystemInterface& ParticleService()
{
	if (!Locator::particleSystem::has_value())
	{
		std::fputs("renderer: no particle service in the locator (Locator::particleSystem)\n", stderr);
		std::abort();
	}
	return Locator::particleSystem::value();
}
} // namespace

void Renderer::CollectFrameParticles(const DrawSceneDesc& drawDesc) const
{
	auto& frame = _particleFrame;
	frame.Clear();
	// the draw collected them in the main view and with the entities only (DrawPass's `if (desc.drawEntities)`)
	if (drawDesc.viewId != graphics::RenderPass::Main || drawDesc.camera == nullptr || !drawDesc.drawEntities)
	{
		return;
	}
	// the effects, the surfaces, the exploded pieces and the sheets of light (drawn from their own Z objects in the main
	// view only, never in the reflection), at the frame's share of the turn, by the particle service
	// the world's: the temple's rooms draw no particles of the world's frame (their pass never reads it), and no effect is
	// one of theirs yet
	ParticleService().CollectDrawFrame(drawDesc.clock.turnFraction, frame, false);
	// the landscape vortices' effects: the ground ones' surfaces drawn before the land, none while a vortex does not show
	// (RendererVortex.cpp)
	SplitVortexParticles();
}

const ecs::PoseMap& Renderer::FramePoses(std::optional<ecs::PoseMap>& own) const
{
	if (!_framePoses.has_value())
	{
		return own.emplace(ecs::PosesByInstance(Locator::rendereringSystem::value().GetContext()));
	}
	// (debug, OPENBLACK_INSTANCE_VERIFY=1) the poses PreDraw made are the ones made now: the same instances, each with
	// the same bones or animation
	static const bool k_Verify = [] {
		const char* value = std::getenv("OPENBLACK_INSTANCE_VERIFY");
		return value != nullptr && std::string_view(value) == "1";
	}();
	if (k_Verify)
	{
		const auto now = ecs::PosesByInstance(Locator::rendereringSystem::value().GetContext());
		const bool same = now.size() == _framePoses->size() && std::ranges::all_of(now, [this](const auto& entry) {
			                  const auto kept = _framePoses->find(entry.first);
			                  return kept != _framePoses->end() && kept->second.bones == entry.second.bones &&
			                         kept->second.animation == entry.second.animation;
		                  });
		if (auto logger = spdlog::get("graphics"); !same && logger)
		{
			SPDLOG_LOGGER_WARN(logger, "Instance verify: the frame's poses by instance differ from those made now");
		}
	}
	return *_framePoses;
}

void Renderer::DrawScene(const DrawSceneDesc& drawDesc) const noexcept
{
	// the poses PreDraw made are this frame's only: dropped as the scene ends, however it ends
	struct DropFramePoses
	{
		std::optional<ecs::PoseMap>& poses;
		~DropFramePoses() { poses.reset(); }
	} dropFramePoses {_framePoses};
	// the land's level-of-detail meshes are this scene's own, built by its first land pass
	_frameLandLod.clear();
	_frameLandLodReady = false;
	// The wiggle of the frozen ice moves on at the start of every frame drawn, by the frame's game time
	_frozenWiggle = creature_frozen_sheen::StepWiggle(_frozenWiggle, static_cast<int32_t>(drawDesc.clock.frameGameMs));
	_frozenWiggleRows = creature_frozen_sheen::WiggleTurn(_frozenWiggle);
	// What the atmosphere's screen glow does in this frame: the world's view steps it, the land drawn adds it
	const bool fallingSpell = video::GetFallingSpell().HidesWorld();
	_atmosGlowUse = atmos_glow::ForFrame({
	    .weather = Locator::config::has_value() && detail_level::Weather(Locator::config::value().detailLevel),
	    .darkness = _atmosDarkness,
	    .temple = InTemple(),
	    .fallingSpell = fallingSpell,
	    .worldDrawn = !video::Get().CoversScreen() && !fallingSpell && !InTemple(),
	});
	// With the full screen film, alpha == 1.0 and not the falling spell's film, the 3D world is not drawn; the film, the
	// script fade and the help system's bars still are, in the end of frame's order: bars, film, fade
	// (DrawFinishFrameOverlays). (approximate) the main view is cleared to openblack's colour as always (the original
	// does not clear: the film covers the screen).
	// In mode 2 (the falling spell, Video/FallingSpellVideo.h) no land is drawn either: the falling spell draws the film
	// with base alpha 0x50 first, then the copy of the creature over it, before the end of the frame (not ported: the
	// liquid particles). (inferred) what lies under that 31 % film in the original (no clear read): here openblack's
	// clear colour
	if (video::Get().CoversScreen() || video::GetFallingSpell().HidesWorld())
	{
		bgfx::touch(static_cast<bgfx::ViewId>(graphics::RenderPass::Main));
		if (video::GetFallingSpell().HidesWorld())
		{
			DrawVideoOverlay(graphics::RenderPass::Main);
			if (drawDesc.camera != nullptr)
			{
				DrawFallingCreature(*drawDesc.camera);
			}
		}
		DrawFinishFrameOverlays(drawDesc.overlay, drawDesc.camera, drawDesc.interfaceLayers);
		return;
	}
	// the creatures drawn this frame, their shapes and their painted skins; none on a land without one
	CollectCreatures();
	// (Renderer::PreDraw: the sky type, the dome, the land light, the frame's light, the shadows and the clouds of this
	// frame were made just before this, in this order, then the haze, the clouds, the foliage, the surfaces' creators,
	// the mists, the chimney smoke, the rain and the influence border of the main view)
	// The temple's map's texture, once a visit; nothing outside the temple
	UpdateTempleMapTexture();
	// Reflection Pass
	{
		auto section = Locator::profiler::value().BeginScoped(Profiler::Stage::ReflectionPass);
		if (drawDesc.drawWater)
		{
			UpdateReflectionTarget();
			DrawSceneDesc drawPassDesc = drawDesc;
			// the mirrored land is drawn without the small bump map (sea_pass::SeaPassState::smallBump)
			if (!sea_pass::ForPass(graphics::RenderPass::Reflection).smallBump)
			{
				drawPassDesc.smallBumpMapStrength = 0.0f;
			}

			const auto& frameBuffer = Locator::oceanSystem::value().GetReflectionFramebuffer();
			auto reflectionCamera = drawDesc.camera->Reflect();

			drawPassDesc.viewId = graphics::RenderPass::Reflection;
			drawPassDesc.camera = reflectionCamera.get();
			drawPassDesc.frameBuffer = &frameBuffer;
			drawPassDesc.drawWater = false;
			drawPassDesc.drawBoundingBoxes = false;
			// "LandRef" detail key: without it only the sky is mirrored
			drawPassDesc.drawIsland = detail_level::Get(Locator::config::value().detailLevel).landReflection;
			// "LandRef": the mirrored scene under the sea is only the sky and the land; models and sprites are not
			// reflected
			drawPassDesc.drawEntities = false;
			drawPassDesc.drawSprites = false;
			// (the culling of the mirrored camera comes from sea_pass::ForPass(Reflection))

			DrawPass(drawPassDesc);
		}
		else if (InTemple())
		{
			// The temple has no sea: the reflection is its main room's, under its floor
			DrawTempleReflection(drawDesc);
		}
	}

	// Main Draw Pass
	{
		auto section = Locator::profiler::value().BeginScoped(Profiler::Stage::MainPass);
		DrawPass(drawDesc);
	}
	// The end of the frame: the "before" callbacks after the Z-sorter's flush, the spirits' trails (priority 100); the
	// help system's 3D draw: the spirits in the world (its did-you-know bubble went into the Z-sorter, drained with
	// the main pass); then the overlay spirits (priority 100) after the Z reset, before
	// the 2D rectangles (10000) and the texts (20000)
	DrawSpiritTrails(*drawDesc.camera, drawDesc.overlay);
	DrawSpirits(*drawDesc.camera, drawDesc.overlay, false);
	DrawSpirits(*drawDesc.camera, drawDesc.overlay, true);
	DrawFinishFrameOverlays(drawDesc.overlay, drawDesc.camera, drawDesc.interfaceLayers);
}

void Renderer::DrawFinishFrameOverlays(const OverlayFrame& overlay, const Camera* camera, const InterfaceLayers& layers) const
{
	// The interface's panels, drawn by HelpText's callback too: the fight's after the dialogue's texts, the creature's
	// after the input prompt icons' second draw
	const auto fightPanel = [&layers]() {
		if (layers.fightPanel)
		{
			layers.fightPanel();
		}
	};
	const auto creaturePanel = [&layers]() {
		if (layers.creaturePanel)
		{
			layers.creaturePanel();
		}
	};
	// the scripts' words, right after the fight's panel in HelpText's callback
	const auto scriptTexts = [&layers]() {
		if (layers.scriptTexts)
		{
			layers.scriptTexts();
		}
	};
	// The end of the frame, all in the Sequential ScreenOverlay view: the bars, then the last callbacks, among them the
	// video player's draw, so the film is drawn over the bars and fits between them at 100 % (FullScreenRect's letterbox
	// is barH at pct 1); the fade last, over the film
	// The control pictures over the temple's scroll seen close up, drawn by the room's draw, before the help system's
	DrawTempleScrollIcons(overlay);
	// The input prompt icons' first draw, the end of the help system's 3D draw: in the 3D frame, before the end of the frame,
	// so under the bars and the overlay spirits: its own view FinishFrameIcons (before FinishFrame3D and ScreenOverlay)
	DrawInputPrompts(overlay, 0);
	if (video::GetFallingSpell().HidesWorld())
	{
		// mode 2: the falling spell drew the film itself (clearing the player's pending flag so its end-of-frame callback
		// draws nothing) and its creature, before the end of the frame (DrawScene): then the Z-sorter (its sparks), its
		// callback (its bursts), the bars and the fade
		DrawFallingSpellOverlay(camera);
		DrawHandTricons(overlay, graphics::RenderPass::CinemaBars);
		DrawScreenOverlay(overlay, false);
		DrawHelpText(overlay); // HelpText's callback, as in the other branch
		DrawSpeedIndicator(overlay, camera);
		fightPanel();
		scriptTexts();
		DrawInputPrompts(overlay, 1); // the input prompt icons' second draw, at the end of HelpText's
		creaturePanel();
		DrawScreenOverlay(overlay, true);
		return;
	}
	// the floating numbers, which the world's draw sends to the transparent queue: drawn when it is flushed at the start
	// of the end of the frame, so over the icons' first draw and under the bars
	DrawFloatingNumbers(overlay);
	// the camera's helper icons by the hand: a "before" finish-frame callback (priority 1000) after the Z-sorter's flush
	// (the floating numbers) and the spirits drawn in the frame, before the sun's glare (FinishFrameQueue), the overlay
	// spirits and the bars
	DrawHandTricons(overlay, graphics::RenderPass::FinishFrameIcons);
	DrawScreenOverlay(overlay, false);
	// HelpText's callback (priority 20000) runs after the bars and before the film (one of the last callbacks)
	DrawHelpText(overlay);
	// the game speed's words, the end of HelpText's draw
	DrawSpeedIndicator(overlay, camera);
	fightPanel();
	scriptTexts();
	// the input prompt icons' second draw, the end of HelpText's (also on its early exit): every InputPromptIcon again
	DrawInputPrompts(overlay, 1);
	creaturePanel();
	DrawVideoOverlay();
	// the atmosphere's screen glow, after the film's callback and before the fade
	DrawAtmosGlow();
	DrawScreenOverlay(overlay, true);
}

void Renderer::DrawVideoOverlay(graphics::RenderPass pass) const
{
	const auto frame = video::Get().GetFrame();
	if (!frame || frame->width == 0 || frame->height == 0 || _resolution.x == 0 || _resolution.y == 0)
	{
		return;
	}
	const glm::u16vec2 size(static_cast<uint16_t>(frame->width), static_cast<uint16_t>(frame->height));
	if (!_videoTexture.IsValid() || _videoTextureSize != size)
	{
		_videoTexture.Reset(); // the old one before the new one is made
		// the tiles are clamped: the material's tiling bit is cleared.
		// (inferred) the driver's bilinear filter
		_videoTexture.Reset(bgfx::createTexture2D(size.x, size.y, false, 1, bgfx::TextureFormat::RGBA8,
		                                          BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP));
		bgfx::setName(_videoTexture.Get(), "Video");
		_videoTextureSize = size;
		_videoSerial.reset();
	}
	if (_videoSerial != frame->serial)
	{
		// uploaded after each picture decoded
		bgfx::updateTexture2D(_videoTexture.Get(), 0, 0, 0, 0, size.x, size.y,
		                      bgfx::copy(frame->rgba.data(), static_cast<uint32_t>(frame->rgba.size())));
		_videoSerial = frame->serial;
	}
	if (!_videoAlphaTexture.IsValid())
	{
		const uint8_t white = 0xFF;
		_videoAlphaTexture.Reset(bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::R8,
		                                               BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, bgfx::copy(&white, 1)));
	}

	// the film's tiles over the letterboxed screen, half a texel inside each tile's edges (video::OverlayVertices), with
	// the diffuse of the four vertices
	const auto vertices =
	    video::OverlayVertices(frame->width, frame->height, _resolution.x, _resolution.y, argb_colour::ToAbgr(frame->colour));
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
	    .end();
	const auto count = static_cast<uint32_t>(vertices.size());
	if (bgfx::getAvailTransientVertexBuffer(count, layout) < count)
	{
		return;
	}
	bgfx::TransientVertexBuffer buffer;
	bgfx::allocTransientVertexBuffer(&buffer, count, layout);
	std::memcpy(buffer.data, vertices.data(), vertices.size() * sizeof(video::OverlayVertex));
	const auto viewId = static_cast<bgfx::ViewId>(pass);
	const glm::mat4 identity(1.0f);
	bgfx::setViewTransform(viewId, glm::value_ptr(identity), glm::value_ptr(identity));
	// mode 6 (MODULATE colour and alpha): colour = texture x diffuse, alpha = texture alpha (1) x diffuse alpha
	const auto* program = _shaderManager->GetShader("WorldTextured");
	program->SetTextureSampler("s_diffuse", 0, fromBgfx(_videoTexture.Get()));
	program->SetTextureSampler("s_alpha", 1, fromBgfx(_videoAlphaTexture.Get()));
	bgfx::setVertexBuffer(0, &buffer);
	// a mode 6 material, two-sided, over everything with no Z write (video::OverlayState)
	bgfx::setState(video::OverlayState());
	program->Submit(viewId);
}

namespace
{
// atmos.raw / atmosa.raw (the atmosphere's) and mousehelp.raw / mousehelpa.raw (the mouse picture's), loaded by
// Game.cpp as raw/<file stem>
constexpr entt::id_type k_KeyOrMouseAtmos = entt::hashed_string("raw/ATMOS").value();
constexpr entt::id_type k_KeyOrMouseAtmosAlpha = entt::hashed_string("raw/ATMOSA").value();
constexpr entt::id_type k_KeyOrMouseMouse = entt::hashed_string("raw/mousehelp").value();
constexpr entt::id_type k_KeyOrMouseMouseAlpha = entt::hashed_string("raw/mousehelpa").value();

/// A text colour (argb) as GameFont's rgba
glm::vec4 TextRgba(uint32_t argb)
{
	return glm::vec4(static_cast<float>((argb >> 16) & 0xFFu), static_cast<float>((argb >> 8) & 0xFFu),
	                 static_cast<float>(argb & 0xFFu), static_cast<float>(argb >> 24)) /
	       255.0f;
}
} // namespace

void Renderer::DrawInputPrompts(const OverlayFrame& overlay, size_t pass) const
{
	// The input prompt icons' draw half, twice a frame as the original: pass 0 from the help system's 3D draw, pass 1 from
	// HelpText's end-of-frame callback, each icon with the alpha its own update left (input_prompt::Frame twice with the same
	// dt). Only the frame's copy is read (OverlayFrame::inputPrompts, newest first as the original's list); the hand's point
	// and the tick count are the copy's too. Under an active box the copy is empty (input_prompt::Snapshot)
	const auto& frame = overlay.inputPrompts;
	_keyOrMouseView = pass == 0 ? graphics::RenderPass::FinishFrameIcons : graphics::RenderPass::ScreenOverlay;
	_keyOrMouseHand = frame.hand;
	_keyOrMouseTicks = frame.tickCount;
	for (const auto& icon : frame.icons)
	{
		// c1.a = c2.a = int(a x 255); the panels at int(alpha8 x a)
		const float alpha = icon.alpha.at(pass);
		const auto byte = static_cast<uint32_t>(TruncateToInt(alpha * 255.0f)) & 0xFFu;
		const uint32_t c1 = (icon.c1 & 0x00FFFFFFu) | (byte << 24);
		const uint32_t c2 = (icon.c2 & 0x00FFFFFFu) | (byte << 24);
		// the row: a key's name for a key with no codes (animType -1, clickType 0), an int otherwise
		const KeyOrMouseRow row = icon.animType == -1 && icon.clickType == 0 ? KeyOrMouseRow(std::u16string_view(icon.keyName))
		                                                                     : KeyOrMouseRow(icon.row);
		DrawKeyOrMouse(icon.animType, icon.clickType, row, std::u16string_view(icon.text), icon.x, icon.y, icon.size,
		               icon.align, &c1, &c2, TruncateToInt(static_cast<float>(icon.alpha8) * alpha));
	}
}

void Renderer::AddScreenQuad(std::vector<SpiritQuadVertex>& out, float x0, float y0, float x1, float y1, float u0, float v0,
                             float u1, float v1, uint32_t argb) const
{
	// a pre-transformed textured rectangle in pixels, here straight to clip space with the original's pixel centres
	// (screen_point::PretransformedToClip). (approximate) the original box draw's clip (+-0xA000) is left out; its
	// inv_w 100.0 is only the vertices' 1 / w
	const uint32_t abgr = argb_colour::ToAbgr(argb);
	const auto topLeft = OverlayToClip(x0, y0);
	const auto bottomRight = OverlayToClip(x1, y1);
	const float l = topLeft.x;
	const float r = bottomRight.x;
	const float t = topLeft.y;
	const float b = bottomRight.y;
	const SpiritQuadVertex a {l, t, 0.5f, u0, v0, abgr};
	const SpiritQuadVertex bq {r, t, 0.5f, u1, v0, abgr};
	const SpiritQuadVertex c {r, b, 0.5f, u1, v1, abgr};
	const SpiritQuadVertex d {l, b, 0.5f, u0, v1, abgr};
	for (const auto& vertex : {a, bq, c, a, c, d})
	{
		out.push_back(vertex);
	}
}

glm::vec2 Renderer::OverlayToClip(float x, float y) const
{
	const float width = _resolution.x;
	const float height = _resolution.y;
	if (Locator::config::has_value() && !Locator::config::value().overlayHalfPixel)
	{
		return {2.0f * x / width - 1.0f, 1.0f - 2.0f * y / height};
	}
	return screen_point::PretransformedToClip(x, y, width, height);
}

void Renderer::AddBoxDrawQuad(std::vector<SpiritQuadVertex>& out, float x0, float y0, float x1, float y1, float u0, float v0,
                              float u1, float v1, uint32_t argb) const
{
	if (Locator::config::has_value() && !Locator::config::value().overlayHalfPixel)
	{
		AddScreenQuad(out, x0, y0, x1, y1, u0, v0, u1, v1, argb);
		return;
	}
	AddScreenQuad(out, screen_point::BoxDrawCorner(x0), screen_point::BoxDrawCorner(y0), screen_point::BoxDrawCorner(x1),
	              screen_point::BoxDrawCorner(y1), u0, v0, u1, v1, argb);
}

void Renderer::AddKeyOrMousePanel(std::vector<SpiritQuadVertex>& out, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                                  uint32_t argb) const
{
	// the 9-slice of the soft blob (graphics::key_or_mouse::PanelSlices), the draw alpha = argb >> 24 and the rgb of
	// argb
	for (const auto& slice : graphics::key_or_mouse::PanelSlices(x0, y0, x1, y1))
	{
		AddBoxDrawQuad(out, slice.x0, slice.y0, slice.x1, slice.y1, slice.u0, slice.v0, slice.u1, slice.v1, argb);
	}
}

void Renderer::DrawKeyOrMouseIn(graphics::RenderPass view, const InputPromptFrame& frame, int32_t animType, int32_t clickType,
                                KeyOrMouseRow row, std::optional<std::u16string_view> text, int32_t x, int32_t y, int32_t s,
                                uint32_t align, const uint32_t* c1, const uint32_t* c2, int32_t alpha8) const
{
	const auto savedView = _keyOrMouseView;
	const auto savedHand = _keyOrMouseHand;
	const auto savedTicks = _keyOrMouseTicks;
	_keyOrMouseView = view;
	_keyOrMouseHand = frame.hand;
	_keyOrMouseTicks = frame.tickCount;
	DrawKeyOrMouse(animType, clickType, row, text, x, y, s, align, c1, c2, alpha8);
	_keyOrMouseView = savedView;
	_keyOrMouseHand = savedHand;
	_keyOrMouseTicks = savedTicks;
}

void Renderer::DrawKeyOrMouse(int32_t animType, int32_t clickType, KeyOrMouseRow row, std::optional<std::u16string_view> text,
                              int32_t x, int32_t y, int32_t s, uint32_t align, const uint32_t* c1In, const uint32_t* c2In,
                              int32_t alpha8) const
{
	// A key or mouse button icon with its text, panels and arrows
	const GameFont* font = GameFontAt(help::TextFont::J0);
	// (openblack) no font or no view yet: nothing
	if (font == nullptr || _resolution.x == 0 || _resolution.y == 0)
	{
		return;
	}
	const int32_t width = _resolution.x;
	const int32_t height = _resolution.y;
	int32_t boxX = x;
	int32_t boxY = y;
	if ((align & 6) == 6)
	{
		// the hand's point (projected, the frame's copy) plus (x, y); Y clamped to [0, H - S], then X to [0, W - S]
		if (!_keyOrMouseHand)
		{
			return;
		}
		const auto box = key_or_mouse::BoxAtTheHand(*_keyOrMouseHand, x, y, s, width, height);
		boxX = box.x;
		boxY = box.y;
		// (openblack, a readout at debug) where the box at the hand goes, each time it or the hand's point moves
		if (const auto logger = spdlog::get("graphics"); logger != nullptr && logger->should_log(spdlog::level::debug))
		{
			const std::array<int32_t, 5> now {box.x, box.y, s, static_cast<int32_t>(_keyOrMouseHand->x),
			                                  static_cast<int32_t>(_keyOrMouseHand->y)};
			if (now != _keyOrMouseBoxLogged)
			{
				_keyOrMouseBoxLogged = now;
				logger->debug("Input prompt at the hand: its box at ({}, {}), size {}, the hand's point ({}, {}), the screen "
				              "{} x {}",
				              box.x, box.y, s, now[3], now[4], width, height);
			}
		}
	}
	else
	{
		boxY = y - s / 2; // y is the box's vertical centre
	}

	// a null c1 is white, a null c2 is c1; nothing when both alphas are under 4
	const uint32_t c1 = c1In != nullptr ? *c1In : 0xFFFFFFFFu;
	const uint32_t c2 = c2In != nullptr ? *c2In : c1;
	if ((c1 >> 24) < 4 && (c2 >> 24) < 4)
	{
		return;
	}

	// the icon's width. A key (animType -1): its text is the row's string when clickType is 0; with key codes the key
	// names (GetKeyNameText-style, inferred), "%s + %s" of the row's and clickType's when the row is not 0. Its width is
	// max(1.0, GetStringWidth(text, 0.4 S) + int(2S / 3))
	std::u16string keyText;
	float iconWidth = 0.0f;
	if (animType == -1)
	{
		if (clickType == 0)
		{
			if (const auto* name = std::get_if<std::u16string_view>(&row); name != nullptr)
			{
				keyText = *name;
			}
		}
		// (not ported) the key codes' names: no caller of openblack passes codes (input_prompt::ResolveAction
		// gives a name)
		iconWidth = std::max(1.0f, font->GetStringWidth(keyText, static_cast<float>(s) * 0.4f) + static_cast<float>(2 * s / 3));
	}
	else
	{
		// a mouse button: S wide, none for the row 3
		const auto* mouseRow = std::get_if<int32_t>(&row);
		iconWidth = (mouseRow != nullptr && *mouseRow == 3) ? 0.0f : static_cast<float>(s);
	}
	// keyW': + S / 2 for each stub 0x400 / 0x800
	float keyWidth = iconWidth;
	if ((align & 0x400) != 0)
	{
		keyWidth += static_cast<float>(s / 2);
	}
	if ((align & 0x800) != 0)
	{
		keyWidth += static_cast<float>(s / 2);
	}
	// textSize int(2S / 3); (pending) int(4S / 5) for languages that need bigger text: openblack has no language
	const float textSize = static_cast<float>(2 * s / 3);
	// total = textW + keyW' + 2.0; a null text gives textW 0 and total keyW'
	const std::u16string textString = text ? std::u16string(*text) : std::u16string();
	const float textWidth = text ? font->GetStringWidth(textString, textSize) : 0.0f;
	const float total = text ? textWidth + keyWidth + 2.0f : keyWidth;

	// the horizontal layout. align & 1 right-aligns; align & 2 picks the side, with the hysteresis _keyOrMouseSide: 1
	// past 2W / 3, 0 below W / 3; side 1 ends S / 2 right of X, side 0 starts S / 2 left of it
	const auto horizontal = key_or_mouse::Layout(boxX, total, s, align, width, _keyOrMouseSide);
	boxX = horizontal.x;
	const bool rightAligned = horizontal.rightAligned;
	// the order: align & 0x10 puts the text first; with 0x20, the side / right-align flag instead
	bool textFirst = (align & 0x10) != 0;
	if ((align & 0x20) != 0)
	{
		textFirst = rightAligned;
	}
	int32_t iconX = textFirst ? TruncateToInt(static_cast<float>(boxX) + textWidth + 2.0f) : boxX;
	const int32_t textX = textFirst ? boxX : TruncateToInt(static_cast<float>(boxX) + keyWidth + 2.0f);
	if ((align & 0x400) != 0)
	{
		iconX += s / 2;
	}

	// every part is its own submit in the pass's Sequential view (FinishFrameIcons / ScreenOverlay), in the original's
	// order
	const auto viewId = _keyOrMouseView;
	// in the world (a $m of the did-you-know bubble) the view keeps its camera and the pieces are placed in the world
	const auto& inWorld = _keyOrMouseInWorld;
	if (!inWorld.has_value())
	{
		const glm::mat4 identity(1.0f);
		bgfx::setViewTransform(static_cast<bgfx::ViewId>(viewId), glm::value_ptr(identity), glm::value_ptr(identity));
	}
	// the box draw has no depth test (ZFUNC ALWAYS), the Atmos materials have no Z write (modes 6 and 13)
	const uint64_t atmosState = render_modes::State(render_modes::materials::k_Atmos, {.zFunc = render_modes::ZFunc::Always});
	const uint64_t additiveState =
	    render_modes::State(render_modes::materials::k_AtmosAdditive, {.zFunc = render_modes::ZFunc::Always});

	// the panels, only with alpha8 != 0: AddKeyOrMousePanel in the additive material
	if (alpha8 != 0)
	{
		std::vector<SpiritQuadVertex> panels;
		// behind the icon, when its width is not 0: c2's rgb at alpha8
		if (iconWidth != 0.0f)
		{
			AddKeyOrMousePanel(panels, iconX, boxY, TruncateToInt(static_cast<float>(iconX) + iconWidth), boxY + s,
			                   (c2 & 0x00FFFFFFu) | (static_cast<uint32_t>(alpha8) << 24));
		}
		// the rest in c1's rgb at alpha8 / 3
		const uint32_t dim = (c1 & 0x00FFFFFFu) | (static_cast<uint32_t>(alpha8 / 3) << 24);
		// behind the text, when it is not empty: o = (S - textSize) * 0.5
		if (!textString.empty())
		{
			const float o = (static_cast<float>(s) - textSize) * 0.5f;
			AddKeyOrMousePanel(panels, textX, TruncateToInt(static_cast<float>(boxY) + o),
			                   TruncateToInt(static_cast<float>(textX) + textWidth),
			                   TruncateToInt(static_cast<float>(boxY + s) - o), dim);
		}
		// the arrow stubs: 0x400 left, 0x800 right, 0x100 up, 0x200 down
		if ((align & 0x400) != 0)
		{
			AddKeyOrMousePanel(panels, iconX - s / 2, boxY + s / 4, iconX, boxY + 3 * s / 4, dim);
		}
		if ((align & 0x800) != 0)
		{
			AddKeyOrMousePanel(panels, TruncateToInt(static_cast<float>(iconX) + iconWidth), boxY + s / 4,
			                   TruncateToInt(static_cast<float>(s / 2) + static_cast<float>(iconX) + iconWidth),
			                   boxY + 3 * s / 4, dim);
		}
		if ((align & 0x100) != 0)
		{
			AddKeyOrMousePanel(panels, iconX + s / 4, boxY - s / 2, iconX + 3 * s / 4, boxY, dim);
		}
		if ((align & 0x200) != 0)
		{
			AddKeyOrMousePanel(panels, iconX + s / 4, boxY + s, iconX + 3 * s / 4, boxY + s / 2 + s, dim);
		}
		SubmitSpiritQuads(viewId, PlaceInWorld(std::move(panels), inWorld), k_KeyOrMouseAtmos, k_KeyOrMouseAtmosAlpha,
		                  additiveState);
	}

	if (animType == -1)
	{
		// the key cap from iconX to int(iconX + iconW), Y to Y + S: a 3-slice in the atmos material, b = (y1 - y0) / 4
		// wide ends, white with the draw alpha = c2.a, v 0.001953125..0.248046875, u 0.501953125 / 0.564453125 /
		// 0.685546875 / 0.748046875
		const int32_t x0 = iconX;
		const int32_t y0 = boxY;
		const int32_t x1 = TruncateToInt(static_cast<float>(iconX) + iconWidth);
		const int32_t y1 = boxY + s;
		const int32_t b = (y1 - y0) / 4;
		const uint32_t capAlpha = c2 >> 24;
		const uint32_t white = 0x00FFFFFFu | (capAlpha << 24);
		constexpr float k_V0 = 0.001953125f;
		constexpr float k_V1 = 0.248046875f;
		std::vector<SpiritQuadVertex> cap;
		AddBoxDrawQuad(cap, static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x0 + b), static_cast<float>(y1),
		               0.501953125f, k_V0, 0.564453125f, k_V1, white);
		AddBoxDrawQuad(cap, static_cast<float>(x0 + b), static_cast<float>(y0), static_cast<float>(x1 - b),
		               static_cast<float>(y1), 0.564453125f, k_V0, 0.685546875f, k_V1, white);
		AddBoxDrawQuad(cap, static_cast<float>(x1 - b), static_cast<float>(y0), static_cast<float>(x1), static_cast<float>(y1),
		               0.685546875f, k_V0, 0.748046875f, k_V1, white);
		SubmitSpiritQuads(viewId, PlaceInWorld(std::move(cap), inWorld), k_KeyOrMouseAtmos, k_KeyOrMouseAtmosAlpha, atmosState);
		// its text at (x0 + h / 5, y0 + h / 7), h = y1 - y0, size h x 1.0 x 0.4, black with the cap's alpha. (inferred,
		// static) checked on the original's code, not at run time
		std::vector<GameFont::Vertex> glyphs;
		const int32_t h = y1 - y0;
		font->AddText(glyphs, keyText, static_cast<float>(x0 + h / 5), static_cast<float>(y0 + h / 7),
		              static_cast<float>(h) * 1.0f * 0.4f, TextRgba(capAlpha << 24));
		SubmitScreenText(*font, glyphs, _keyOrMouseView, inWorld);
	}
	else if (const auto* mouseRow = std::get_if<int32_t>(&row); mouseRow != nullptr && *mouseRow != 3)
	{
		DrawKeyOrMouseMouse(clickType, *mouseRow, animType, iconX, boxY, s, c2);
	}

	// the arrows: the atmos material, colour c2 with the draw alpha = c2.a, grown by g = S x 0.1111111 (S / 9) on
	// each side
	if ((align & 0xF00) != 0)
	{
		const float g = static_cast<float>(s) * 0.1111111f;
		const float fx = static_cast<float>(iconX);
		const float fy = static_cast<float>(boxY);
		std::vector<SpiritQuadVertex> arrows;
		const auto addArrow = [&](float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1) {
			AddBoxDrawQuad(arrows, static_cast<float>(TruncateToInt(x0)), static_cast<float>(TruncateToInt(y0)),
			               static_cast<float>(TruncateToInt(x1)), static_cast<float>(TruncateToInt(y1)), u0, v0, u1, v1, c2);
		};
		const float quarter = static_cast<float>(s / 4);
		const float threeQuarters = static_cast<float>(3 * s / 4);
		const float half = static_cast<float>(s / 2);
		if ((align & 0x400) != 0)
		{
			// left
			addArrow(fx - half - g, fy + quarter - g, fx + g, fy + threeQuarters + g, 0.75390625f, 0.12890625f, 0.87109375f,
			         0.24609375f);
		}
		if ((align & 0x800) != 0)
		{
			// right
			addArrow(fx - g + iconWidth, fy + quarter - g, fx + g + half + iconWidth, fy + threeQuarters + g, 0.87890625f,
			         0.00390625f, 0.99609375f, 0.12109375f);
		}
		if ((align & 0x100) != 0)
		{
			// up
			addArrow(fx + quarter - g, fy - half - g, fx + threeQuarters + g, fy + g, 0.75390625f, 0.00390625f, 0.87109375f,
			         0.12109375f);
		}
		if ((align & 0x200) != 0)
		{
			// down
			addArrow(fx + quarter - g, fy + static_cast<float>(s) - g, fx + threeQuarters + g,
			         fy + half + static_cast<float>(s) + g, 0.87890625f, 0.12890625f, 0.99609375f, 0.24609375f);
		}
		SubmitSpiritQuads(viewId, PlaceInWorld(std::move(arrows), inWorld), k_KeyOrMouseAtmos, k_KeyOrMouseAtmosAlpha,
		                  atmosState);
	}

	// the text, only when not null: drawn three times with j0 at textSize, y = Y + o with o a float (not floored);
	// black (c1's alpha) at (textX - 1, Y + o - 1) and (textX + 1, Y + o + 1), then c1 at (textX, Y + o). (not ported)
	// the text draw's fifth argument, 1.1 x the near plane
	if (text)
	{
		const float o = (static_cast<float>(s) - textSize) * 0.5f;
		const float textY = static_cast<float>(boxY) + o;
		const auto shadow = TextRgba(c1 & 0xFF000000u);
		std::vector<GameFont::Vertex> glyphs;
		font->AddText(glyphs, textString, static_cast<float>(textX - 1), textY - 1.0f, textSize, shadow);
		font->AddText(glyphs, textString, static_cast<float>(textX + 1), textY + 1.0f, textSize, shadow);
		font->AddText(glyphs, textString, static_cast<float>(textX), textY, textSize, TextRgba(c1));
		SubmitScreenText(*font, glyphs, _keyOrMouseView, inWorld);
	}
}

void Renderer::DrawKeyOrMouseMouse(int32_t clickType, int32_t row, int32_t animType, int32_t x, int32_t y, int32_t s,
                                   uint32_t argb) const
{
	// An S x S quad of mousehelp.raw (256 x 256, 4 x 4 cells of 64 px) with mousehelpa.raw, material mode 5 (made on
	// the first draw)
	if (row == 3)
	{
		return;
	}
	// the lit state from the tick count: animType 1 (T / 100) % 5 < 2; any other always (the game asks for no other
	// blink). The frame's game_clock::TickCount, read before the draw: both passes
	// use the same one (the original's two calls read it twice, the same but on a tick boundary)
	const uint32_t ticks = _keyOrMouseTicks;
	const int32_t d = static_cast<int32_t>((ticks / 100) % 5);
	bool lit = true;
	if (animType == 1)
	{
		lit = help::click_cue::ButtonLit(ticks);
	}
	// the cell by clickType, r the row; 1 and anything else
	// is the right button's cell mirrored, the left button
	const auto [cell, mirrored] = key_or_mouse::MousePictureCell(clickType, row, lit, d);
	// nothing for a negative cell or a colour of 0
	if (cell < 0 || argb == 0)
	{
		return;
	}
	// u = (c & 3) x 0.25, v = (c >> 2) x 0.25, mirrored: u + 0.25 to u; the vertices (x, y), (x + S, y), (x + S, y + S),
	// (x, y + S)
	const float u0 = static_cast<float>(cell & 3) * 0.25f + (mirrored ? 0.25f : 0.0f);
	const float u1 = u0 + (mirrored ? -0.25f : 0.25f);
	const float v0 = static_cast<float>(cell / 4) * 0.25f;
	const float v1 = v0 + 0.25f;
	std::vector<SpiritQuadVertex> quad;
	AddScreenQuad(quad, static_cast<float>(x), static_cast<float>(y), static_cast<float>(x + s), static_cast<float>(y + s), u0,
	              v0, u1, v1, argb);
	// mode 5, tiling off, ZFUNC ALWAYS and ZWRITEENABLE 0 around the 2D draw
	constexpr render_modes::Material k_MouseHelp {render_modes::Mode::AlphaTexturedAlpha, 0};
	SubmitSpiritQuads(_keyOrMouseView, PlaceInWorld(std::move(quad), _keyOrMouseInWorld), k_KeyOrMouseMouse,
	                  k_KeyOrMouseMouseAlpha,
	                  render_modes::State(k_MouseHelp, {.zFunc = render_modes::ZFunc::Always, .zWrite = false}));
}

const GameFont* Renderer::GameFontAt(help::TextFont font) const
{
	// as HelpText loads them: j0, f1 if loaded, else j0, f3 if loaded, else j0
	const auto index = static_cast<size_t>(font);
	if (!_fontLoadTried.at(index))
	{
		_fontLoadTried.at(index) = true;
		static constexpr std::array<std::string_view, 3> k_Names {"j0.met", "f1.met", "f3.met"};
		auto base = Locator::filesystem::value().GetPath<filesystem::Path::Data>() / k_Names.at(index);
		_fonts.at(index) = resources::LoadGameFont(Locator::resources::value().GetFonts(), base.replace_extension());
	}
	if (_fonts.at(index))
	{
		return _fonts.at(index).get();
	}
	return font == help::TextFont::J0 ? nullptr : GameFontAt(help::TextFont::J0);
}

float Renderer::MeasureText(help::TextFont font, std::u16string_view text, float size) const noexcept
{
	// The string width in the font HelpText would draw it with. Logic side, read-only, no bgfx calls; GameFontAt's
	// first-use font load must move before the game or through gpu::Submit (pending)
	const GameFont* gameFont = GameFontAt(font);
	return gameFont != nullptr ? gameFont->GetStringWidth(text, size) : 0.0f;
}

void Renderer::SubmitScreenText(const GameFont& font, const std::vector<GameFont::Vertex>& glyphs, graphics::RenderPass view,
                                const std::optional<ScreenInWorld>& inWorld) const
{
	if (glyphs.empty() || _resolution.x == 0 || _resolution.y == 0)
	{
		return;
	}
	const float width = _resolution.x;
	const float height = _resolution.y;
	// the glyphs' pixel positions are the original's pre-transformed ones, whose pixel centres are at whole coordinates
	const auto toClip = [width, height](float px, float py) {
		return screen_point::PretransformedToClip(px, py, width, height);
	};
	const auto viewId = static_cast<bgfx::ViewId>(view);
	// in a world view the view keeps its camera, the glyphs placed in the world
	if (!inWorld.has_value())
	{
		const glm::mat4 identity(1.0f);
		bgfx::setViewTransform(viewId, glm::value_ptr(identity), glm::value_ptr(identity));
	}
	struct TextVertex
	{
		float x, y, z, u, v;
		uint32_t abgr;
	};
	std::vector<TextVertex> vertices;
	vertices.reserve(glyphs.size());
	for (const auto& g : glyphs)
	{
		const auto p = toClip(g.x, g.y);
		if (inWorld.has_value())
		{
			const auto world = screen_point::WorldAtDepth(*inWorld->toWorld, p, inWorld->depth);
			vertices.push_back({world.x, world.y, world.z, g.u, g.v, g.abgr});
			continue;
		}
		vertices.push_back({p.x, p.y, 0.5f, g.u, g.v, g.abgr});
	}
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
	    .end();
	const auto count = static_cast<uint32_t>(vertices.size());
	if (bgfx::getAvailTransientVertexBuffer(count, layout) < count)
	{
		return;
	}
	bgfx::TransientVertexBuffer buffer;
	bgfx::allocTransientVertexBuffer(&buffer, count, layout);
	std::memcpy(buffer.data, vertices.data(), vertices.size() * sizeof(TextVertex));
	const auto* program = _shaderManager->GetShader("Text");
	program->SetTextureSampler("s_diffuse", 0, font.GetTexture());
	bgfx::setVertexBuffer(0, &buffer);
	// mode 16 (the font pages' material): SRCALPHA / INVSRCALPHA, no Z write, ZFUNC ALWAYS (no depth test) or, in the
	// world, the given one; its alpha test is fs_text's
	bgfx::setState(render_modes::State(render_modes::Mode::TexturedChromaAlphaNoZWrite,
	                                   {.zFunc = inWorld.has_value() ? inWorld->zFunc : render_modes::ZFunc::Always}));
	program->Submit(viewId);
}

void Renderer::DrawScreenOverlay(const OverlayFrame& overlay, bool drawFade) const
{
	if (_resolution.x == 0 || _resolution.y == 0)
	{
		return;
	}
	// ScriptFade's colour and its bar (CinemaBars::BarHeight), read before the draw (FillOverlayFrame)
	const uint32_t colour = overlay.fade.colour;
	const int width = _resolution.x;
	const int height = _resolution.y;
	const int bar = overlay.fade.barPixels;
	if (drawFade ? (colour >> 24) == 0 : bar == 0)
	{
		return;
	}
	std::vector<ScreenRectVertex> vertices;
	const auto addRect = [this, &vertices](int x0, int y0, int x1, int y1, uint32_t argb) {
		AddScreenRect(vertices, x0, y0, x1, y1, argb);
	};
	// the bars, 0xFF000000, at the top and the bottom
	const auto addBars = [&]() {
		if (bar > 0)
		{
			addRect(0, 0, width, bar, 0xFF000000u);
			addRect(0, height - bar, width, height, 0xFF000000u);
		}
	};
	if (drawFade)
	{
		// the fade: x 0..W-1, y h'..H-1-h' with h' = h ? h - 1 : 0, then the bars again so the fade never tints them
		const int inset = bar > 0 ? bar - 1 : 0;
		addRect(0, inset, width - 1, height - 1 - inset, colour);
	}
	addBars();
	// The bars alone come before the end of frame's "after" callbacks, so the advisors near the screen are drawn over
	// them; the fade and the bars again come last of all
	SubmitScreenRects(vertices, drawFade ? graphics::RenderPass::ScreenOverlay : graphics::RenderPass::CinemaBars);
}

void Renderer::SubmitScreenRects(const std::vector<ScreenRectVertex>& vertices, graphics::RenderPass view) const
{
	if (vertices.empty())
	{
		return;
	}
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
	    .end();
	const auto count = static_cast<uint32_t>(vertices.size());
	if (bgfx::getAvailTransientVertexBuffer(count, layout) < count)
	{
		return;
	}
	bgfx::TransientVertexBuffer buffer;
	bgfx::allocTransientVertexBuffer(&buffer, count, layout);
	std::memcpy(buffer.data, vertices.data(), vertices.size() * sizeof(ScreenRectVertex));
	const auto viewId = static_cast<bgfx::ViewId>(view);
	const glm::mat4 identity(1.0f);
	bgfx::setViewTransform(viewId, glm::value_ptr(identity), glm::value_ptr(identity));
	bgfx::setVertexBuffer(0, &buffer);
	// mode 1 (untextured, SRCALPHA / INVSRCALPHA), ZFUNC ALWAYS and ZWRITEENABLE 0 by hand (the 2D rectangle queue the
	// same)
	bgfx::setState(
	    render_modes::State(render_modes::Mode::SmoothAlpha, {.zFunc = render_modes::ZFunc::Always, .zWrite = false}));
	_shaderManager->GetShader("DebugLine")->Submit(viewId);
}

void Renderer::AddScreenRect(std::vector<ScreenRectVertex>& out, int x0, int y0, int x1, int y1, uint32_t argb) const
{
	// pre-transformed rectangles in pixels (rhw 1), here straight to clip space with the original's pixel centres
	const uint32_t abgr = argb_colour::ToAbgr(argb);
	const auto topLeft = OverlayToClip(static_cast<float>(x0), static_cast<float>(y0));
	const auto bottomRight = OverlayToClip(static_cast<float>(x1), static_cast<float>(y1));
	const float l = topLeft.x;
	const float r = bottomRight.x;
	const float t = topLeft.y;
	const float b = bottomRight.y;
	for (const auto& [x, y] : {std::pair {l, t}, {r, t}, {r, b}, {l, t}, {r, b}, {l, b}})
	{
		out.push_back({x, y, 0.5f, abgr});
	}
}

std::vector<SpiritQuadVertex> Renderer::PlaceInWorld(std::vector<SpiritQuadVertex> vertices,
                                                     const std::optional<ScreenInWorld>& inWorld)
{
	if (inWorld.has_value())
	{
		for (auto& v : vertices)
		{
			const auto world = screen_point::WorldAtDepth(*inWorld->toWorld, {v.x, v.y}, inWorld->depth);
			v.x = world.x;
			v.y = world.y;
			v.z = world.z;
		}
	}
	return vertices;
}

void Renderer::DrawDidYouKnowBubble(graphics::RenderPass view, const Camera& camera, const OverlayFrame& overlay) const
{
	if (!overlay.didYouKnow.active || _resolution.x == 0 || _resolution.y == 0)
	{
		return;
	}
	const auto& bubble = overlay.didYouKnow;
	// the pixels go back into the world through the camera the view draws with, so that they land where they were laid
	// out, at their depth along the view
	const auto toWorld =
	    screen_point::ClipToWorldOf(camera.GetViewMatrix(Camera::Interpolation::Current), camera.GetProjectionMatrix());
	const auto toClip = [this](float x, float y) { return OverlayToClip(x, y); };
	// pixel vertices whose z is their depth along the view
	const auto placed = [&toWorld, &toClip](std::vector<SpiritQuadVertex> vertices) {
		for (auto& v : vertices)
		{
			const auto world = screen_point::WorldAtDepth(toWorld, toClip(v.x, v.y), v.z);
			v.x = world.x;
			v.y = world.y;
			v.z = world.z;
		}
		return vertices;
	};
	// gatheringtext.raw in a mode 6 material, with its alpha gatheringtexta.raw: no Z write, tested against the world's
	// depth as the frame's
	constexpr entt::id_type k_Texture = entt::hashed_string("raw/gatheringtext").value();
	constexpr entt::id_type k_Alpha = entt::hashed_string("raw/gatheringtexta").value();
	const uint64_t tested = render_modes::State(render_modes::Mode::AlphaTexturedAlphaNoZWrite, {.writeAlpha = true});
	SubmitSpiritQuads(view, placed(bubble.shape), k_Texture, k_Alpha, tested);
	// the scroll arrows: boxes in the atmos material, yellow at the draw alpha, with no depth test (the box draw's)
	std::vector<SpiritQuadVertex> arrows;
	for (const auto& arrow : bubble.arrows)
	{
		AddBoxDrawQuad(arrows, arrow.x0, arrow.y0, arrow.x1, arrow.y1, arrow.u0, arrow.v0, arrow.u1, arrow.v1,
		               (static_cast<uint32_t>(bubble.arrowAlpha) << 24) | 0x00FFFF00u);
	}
	const ScreenInWorld atBubble {.toWorld = &toWorld, .depth = bubble.depth, .zFunc = render_modes::ZFunc::Always};
	const uint64_t untested = render_modes::State(render_modes::Mode::AlphaTexturedAlphaNoZWrite,
	                                              {.zFunc = render_modes::ZFunc::Always, .writeAlpha = true});
	constexpr entt::id_type k_Atmos = entt::hashed_string("raw/ATMOS").value();
	constexpr entt::id_type k_AtmosAlpha = entt::hashed_string("raw/ATMOSA").value();
	SubmitSpiritQuads(view, PlaceInWorld(std::move(arrows), atBubble), k_Atmos, k_AtmosAlpha, untested);
	// the $g gestures: a mode 6 material of S_Gesture<page>.raw with its alpha, tested against the world's depth
	constexpr std::array<std::pair<entt::id_type, entt::id_type>, 2> k_Gestures = {{
	    {entt::hashed_string("raw/S_Gesture0").value(), entt::hashed_string("raw/S_Gesture0a").value()},
	    {entt::hashed_string("raw/S_Gesture1").value(), entt::hashed_string("raw/S_Gesture1a").value()},
	}};
	for (size_t page = 0; page < k_Gestures.size(); ++page)
	{
		SubmitSpiritQuads(view, placed(bubble.gestures.at(page)), k_Gestures.at(page).first, k_Gestures.at(page).second,
		                  tested);
	}
	// the $m icons: DrawKeyOrMouse through DrawKeyOrMouseIn (the frame's hand and ticks), its 2D draws with no depth
	// test, at the bubble's depth in the world view
	_keyOrMouseInWorld = atBubble;
	for (const auto& icon : bubble.keyIcons)
	{
		const uint32_t c1 = (static_cast<uint32_t>(icon.alpha) << 24) | 0x00FFFFFFu;
		const KeyOrMouseRow row = icon.animType == -1 && icon.clickType == 0 ? KeyOrMouseRow(std::u16string_view(icon.keyName))
		                                                                     : KeyOrMouseRow(icon.row);
		DrawKeyOrMouseIn(view, overlay.inputPrompts, icon.animType, icon.clickType, row, std::nullopt, icon.x, icon.y,
		                 icon.size, 1, &c1, nullptr, icon.alpha);
	}
	_keyOrMouseInWorld.reset();
	// the lines (their shadow and text), each at its depth and tested against the world's, in their order
	if (const GameFont* font = GameFontAt(help::TextFont::J0); font != nullptr)
	{
		for (const auto& line : bubble.lines)
		{
			const auto& run = line.run;
			std::vector<GameFont::Vertex> glyphs;
			font->AddText(glyphs, run.text, run.x, run.y, run.size, glm::vec4(run.r, run.g, run.b, run.a) / 255.0f, run.clipTop,
			              run.clipBottom);
			// the text draw's two colours: the alpha from the line's top edge to its bottom edge
			for (auto& glyph : glyphs)
			{
				const float t = std::clamp((glyph.y - run.y) / run.size, 0.0f, 1.0f);
				const auto alphaByte = static_cast<uint32_t>(
				    static_cast<float>(run.a) + (static_cast<float>(line.alphaBottom) - static_cast<float>(run.a)) * t);
				glyph.abgr = (glyph.abgr & 0x00FFFFFFu) | (std::min(alphaByte, 255u) << 24);
			}
			SubmitScreenText(*font, glyphs, view,
			                 ScreenInWorld {.toWorld = &toWorld, .depth = line.depth, .zFunc = render_modes::ZFunc::LessEqual});
		}
	}
}

void Renderer::DrawVillagerName(graphics::RenderPass view, const Camera& camera, const VillagerNameOverlay& name) const
{
	if (_resolution.x == 0 || _resolution.y == 0)
	{
		return;
	}
	// the pixels go back into the world through the camera the view draws with, at the name's depth along the view
	const auto toWorld =
	    screen_point::ClipToWorldOf(camera.GetViewMatrix(Camera::Interpolation::Current), camera.GetProjectionMatrix());
	const ScreenInWorld atName {.toWorld = &toWorld, .depth = name.depth, .zFunc = render_modes::ZFunc::LessEqual};
	// the box and the pointer in the bubble texture's mode 6 material, tested against the world's depth, no Z write
	constexpr entt::id_type k_Texture = entt::hashed_string("raw/gatheringtext").value();
	constexpr entt::id_type k_Alpha = entt::hashed_string("raw/gatheringtexta").value();
	const uint64_t tested = render_modes::State(render_modes::Mode::AlphaTexturedAlphaNoZWrite, {.writeAlpha = true});
	const auto toClip = [this](float x, float y) { return OverlayToClip(x, y); };
	std::vector<SpiritQuadVertex> box = name.box;
	for (auto& v : box)
	{
		const auto world = screen_point::WorldAtDepth(toWorld, toClip(v.x, v.y), v.z);
		v.x = world.x;
		v.y = world.y;
		v.z = world.z;
	}
	SubmitSpiritQuads(view, box, k_Texture, k_Alpha, tested);
	std::vector<SpiritQuadVertex> pointer;
	for (const auto& piece : name.pointer)
	{
		AddScreenQuad(pointer, piece.x0, piece.y0, piece.x1, piece.y1, piece.u0, piece.v0, piece.u1, piece.v1,
		              static_cast<uint32_t>(name.pointerAlpha) << 24);
	}
	SubmitSpiritQuads(view, PlaceInWorld(std::move(pointer), atName), k_Texture, k_Alpha, tested);
	// the words, line by line, at the same depth and tested against the world's
	if (const GameFont* font = GameFontAt(help::TextFont::J0); font != nullptr)
	{
		const glm::vec4 rgba =
		    glm::vec4(static_cast<float>(name.wordsAbgr & 0xFFu), static_cast<float>((name.wordsAbgr >> 8) & 0xFFu),
		              static_cast<float>((name.wordsAbgr >> 16) & 0xFFu), static_cast<float>(name.wordsAbgr >> 24)) /
		    255.0f;
		std::vector<GameFont::Vertex> glyphs;
		for (const auto& line : name.lines)
		{
			font->AddText(glyphs, line.text, line.x, line.y, name.lineHeight, rgba);
		}
		SubmitScreenText(*font, glyphs, view, atName);
	}
}

void Renderer::DrawHandTricons(const OverlayFrame& overlay, graphics::RenderPass viewId) const
{
	if (_resolution.x == 0 || _resolution.y == 0)
	{
		return;
	}
	std::vector<SpiritQuadVertex> quads;
	for (const auto& sprite : overlay.handTricons)
	{
		if (!sprite.has_value())
		{
			continue;
		}
		// white at the icon's alpha; the corners in pixels from the top left, to clip space
		const uint32_t argb = static_cast<uint32_t>(std::lround(sprite->alpha * 255.0f)) << 24 | 0xFFFFFFu;
		const uint32_t abgr = argb_colour::ToAbgr(argb);
		std::array<SpiritQuadVertex, 4> corners {};
		for (size_t i = 0; i < corners.size(); ++i)
		{
			const auto& at = sprite->corners.at(i);
			const auto& uv = sprite->uvs.at(i);
			const auto clip = OverlayToClip(at.x, at.y);
			corners.at(i) = {clip.x, clip.y, 0.5f, uv.x, uv.y, abgr};
		}
		for (const size_t i : {0, 1, 2, 0, 2, 3})
		{
			quads.push_back(corners.at(i));
		}
	}
	if (quads.empty())
	{
		DrawHandDemoMouse(overlay);
		return;
	}
	const glm::mat4 identity(1.0f);
	bgfx::setViewTransform(static_cast<bgfx::ViewId>(viewId), glm::value_ptr(identity), glm::value_ptr(identity));
	SubmitSpiritQuads(viewId, quads, k_KeyOrMouseAtmos, k_KeyOrMouseAtmosAlpha,
	                  render_modes::State(render_modes::materials::k_Atmos, {.zFunc = render_modes::ZFunc::Always}));
	DrawHandDemoMouse(overlay);
}

void Renderer::DrawTempleScrollIcons(const OverlayFrame& overlay) const
{
	// The game's key and mouse draw with an empty text, aligned as its first kind, white at full alpha and no panels
	constexpr uint32_t k_White = 0xFFFFFFFFu;
	for (const auto& icon : overlay.templeScrollIcons)
	{
		const KeyOrMouseRow row = icon.animType == -1 && icon.clickType == 0 ? KeyOrMouseRow(std::u16string_view(icon.keyName))
		                                                                     : KeyOrMouseRow(icon.row);
		DrawKeyOrMouseIn(graphics::RenderPass::FinishFrameIcons, overlay.inputPrompts, icon.animType, icon.clickType, row,
		                 std::u16string_view(u""), icon.x, icon.y, icon.size, 1, &k_White, nullptr, 0);
	}
}

void Renderer::DrawHandDemoMouse(const OverlayFrame& overlay) const
{
	if (!overlay.handDemoMouse.has_value())
	{
		return;
	}
	// the mouse and the word in red, its glow white, at full alpha
	constexpr uint32_t k_Red = 0xFFFF0000u;
	constexpr uint32_t k_White = 0xFFFFFFFFu;
	const auto& mouse = *overlay.handDemoMouse;
	// under the cinema bars, which come next in the same view
	DrawKeyOrMouseIn(graphics::RenderPass::CinemaBars, overlay.inputPrompts, mouse.animType, mouse.clickType, mouse.row,
	                 std::u16string_view(mouse.text), mouse.at.x, mouse.at.y, hand_tricons::k_DemoMouseSize, mouse.align,
	                 &k_Red, &k_White, 0xFF);
}

void Renderer::DrawFloatingNumbers(const OverlayFrame& overlay) const
{
	const GameFont* font = GameFontAt(help::TextFont::J0);
	if (font == nullptr || (overlay.floatingNumbers.empty() && _frameLightbulbs.empty()))
	{
		return;
	}
	// the text draw's height clip: from the top of the screen down to 4096
	constexpr float k_ClipTop = 0.0f;
	constexpr float k_ClipBottom = 4096.0f;
	constexpr float k_Size = ecs::floating_number::k_TextSize;
	constexpr float k_Shadow = ecs::floating_number::k_ShadowOffset;
	std::vector<GameFont::Vertex> glyphs;
	// the creatures' light bulbs' texts first: the land's objects draw them before the Z-sorter draws the numbers
	// ((inferred) the text queue keeps the order they were drawn in)
	AddLightbulbTexts(*font, k_ClipTop, k_ClipBottom, glyphs);
	for (const auto& number : overlay.floatingNumbers)
	{
		const auto at = ecs::floating_number::TextPlace(number.screen, font->GetStringWidth(number.text, k_Size));
		const float alpha = static_cast<float>(number.alpha) / 255.0f;
		font->AddText(glyphs, number.text, at.x - k_Shadow, at.y + k_Shadow, k_Size, glm::vec4(0.0f, 0.0f, 0.0f, alpha),
		              k_ClipTop, k_ClipBottom);
		const glm::vec4 colour {static_cast<float>((number.colour >> 16u) & 0xFFu) / 255.0f,
		                        static_cast<float>((number.colour >> 8u) & 0xFFu) / 255.0f,
		                        static_cast<float>(number.colour & 0xFFu) / 255.0f, alpha};
		font->AddText(glyphs, number.text, at.x, at.y, k_Size, colour, k_ClipTop, k_ClipBottom);
	}
	SubmitScreenText(*font, glyphs, graphics::RenderPass::FinishFrameIcons);
}

void Renderer::DrawHelpText(const OverlayFrame& overlay) const
{
	// HelpText's draw (not while a film is open: FillOverlayFrame's gate) with HelpTextDisplay::Layout's frame, laid out before
	// the draw at the same resolution (FillOverlayFrame in Game.cpp)
	const auto& helpText = overlay.helpText;
	if (!helpText.active || _resolution.x == 0 || _resolution.y == 0)
	{
		return;
	}
	const auto& frame = helpText.text;

	// the box, {b, g, r of the box colour, a 0x80} in the 2D rectangle queue (flushed before this callback runs)
	if (frame.boxShown)
	{
		std::vector<ScreenRectVertex> box;
		AddScreenRect(box, frame.box.left, frame.box.top, frame.box.right, frame.box.bottom,
		              static_cast<uint32_t>(frame.boxAlpha) << 24);
		SubmitScreenRects(box, graphics::RenderPass::ScreenOverlay);
	}
	// the dialogue texts: one text draw per word, here one submit per font for the words between two boxes
	const auto drawRuns = [this, &frame](size_t first, size_t last) {
		for (const auto font : {help::TextFont::J0, help::TextFont::F1, help::TextFont::F3})
		{
			const GameFont* gameFont = GameFontAt(font);
			if (gameFont == nullptr)
			{
				continue;
			}
			std::vector<GameFont::Vertex> glyphs;
			for (size_t i = first; i < last; ++i)
			{
				const auto& run = frame.runs[i];
				if (run.font == font)
				{
					gameFont->AddText(glyphs, run.text, run.x, run.y, run.size, glm::vec4(run.r, run.g, run.b, run.a) / 255.0f,
					                  run.clipTop, run.clipBottom);
				}
			}
			SubmitScreenText(*gameFont, glyphs);
		}
	};
	// the song's box (in the word's colour at half its alpha), the help's glow panel, right before the sung word: the words
	// before it are under it, the sung word and those after over it
	const auto sung = std::ranges::find(frame.runs, true, &help::TextRun::sung);
	if (!helpText.songBox.has_value() || sung == frame.runs.end())
	{
		drawRuns(0, frame.runs.size());
		return;
	}
	const auto at = static_cast<size_t>(sung - frame.runs.begin());
	drawRuns(0, at);
	const auto& box = *helpText.songBox;
	const uint32_t argb = static_cast<uint32_t>(box.rgba[3]) << 24 | static_cast<uint32_t>(box.rgba[0]) << 16 |
	                      static_cast<uint32_t>(box.rgba[1]) << 8 | static_cast<uint32_t>(box.rgba[2]);
	std::vector<SpiritQuadVertex> panel;
	AddKeyOrMousePanel(panel, box.left, box.top, box.right, box.bottom, argb);
	SubmitSpiritQuads(graphics::RenderPass::ScreenOverlay, panel, k_KeyOrMouseAtmos, k_KeyOrMouseAtmosAlpha,
	                  render_modes::State(render_modes::materials::k_AtmosAdditive, {.zFunc = render_modes::ZFunc::Always}));
	drawRuns(at, frame.runs.size());
}

namespace
{
// The renderer draws the PSys effects by their draw path (manager::CollectSorted / CollectQueued / HandEffects and
// RenderContext::particleAtoms): with k_DrawByPath false the mesh atoms would be drawn by the old loops as well
static_assert(particles::manager::k_DrawByPath, "Renderer::DrawPass draws the PSys effects by path");
} // namespace

void Renderer::DrawScreenSprite(const billboard::CameraFrame& frame, const ecs::components::Sprite& sprite,
                                TextureHandle texture, TextureHandle alpha, const ecs::components::Transform& transform,
                                RenderPass viewId, bool premultipliedAdditive, std::optional<uint8_t> solidAlphaRef) const
{
	if (!billboard::InFrontOfNear(transform.position, frame))
	{
		return;
	}
	const glm::mat4 modelMatrix = billboard::ScreenSpriteModel(transform.position, glm::vec2(transform.scale), sprite.angle);

	glm::vec4 u_sampleRect(sprite.uvExtent, sprite.uvMin);

	// a texture of colours with its alpha file (the fireflies'), or a single channel of alpha
	// z: the alpha a solid sprite's texel must reach to be drawn (a drop's), 0 for a blended one
	const glm::vec4 u_spriteAlpha(sprite.alpha.has_value() ? 1.0f : 0.0f, sprite.additive ? 1.0f : 0.0f,
	                              solidAlphaRef ? static_cast<float>(*solidAlphaRef) / 255.0f : 0.0f, 0.0f);

	// mode 13, or mode 6 with the tint premultiplied (fs_sprite) (inferred: the materials of the sprites' owners)
	auto state = render_modes::State(render_modes::SpriteMode(sprite.additive), {.writeAlpha = true, .premultiplied = true});
	// an added sprite whose tint is premultiplied (a mote on its white sheet) is added as it is: the colour times
	// its alpha and the sheet's alpha once, as mode 13 adds it. render_modes::State is left as it is: its additive
	// blend ignores `premultiplied` (it always adds by the source alpha), and the other additive sprites go
	// through it, so this override belongs to the dust alone
	if (sprite.additive && premultipliedAdditive)
	{
		state = (state & ~BGFX_STATE_BLEND_MASK) | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE);
	}
	// a solid sprite (a drop): mode 9, opaque with the depth written where the alpha passes
	if (solidAlphaRef)
	{
		state = render_modes::State(render_modes::Mode::TexturedChroma, {.writeAlpha = true});
	}
	SpriteDraw draw {.model = modelMatrix,
	                 .sampleRect = u_sampleRect,
	                 .tint = sprite.tint,
	                 .spriteAlpha = u_spriteAlpha,
	                 .texture = texture,
	                 .alpha = alpha,
	                 .state = state,
	                 .viewId = viewId};
	QueueSprite(draw);
}

void Renderer::QueueSprite(const SpriteDraw& draw) const
{
	if (!_spriteBatching)
	{
		SubmitSprite(draw);
		return;
	}
	// a run goes on while the sprites share what one draw sets for all of them: their textures too, unless both are
	// layers of the same arrays (SpriteLayersOf)
	if (!_spriteBatch.empty())
	{
		const auto& last = _spriteBatch.back();
		bool texturesDiffer = last.texture.id != draw.texture.id || last.alpha.id != draw.alpha.id;
		if (texturesDiffer)
		{
			const auto lastLayers = SpriteLayersOf(last);
			const auto drawLayers = SpriteLayersOf(draw);
			texturesDiffer = !lastLayers.has_value() || !drawLayers.has_value() || lastLayers->colour != drawLayers->colour;
		}
		if (texturesDiffer || last.state != draw.state || last.spriteAlpha != draw.spriteAlpha || last.viewId != draw.viewId)
		{
			// (frame stats) why: the textures alone, the state, else the alpha mode or the view
			const size_t why = last.state != draw.state                                             ? 1
			                   : last.spriteAlpha != draw.spriteAlpha || last.viewId != draw.viewId ? 2
			                                                                                        : 0;
			++_spriteBreaks.at(why);
			FlushSprites();
		}
	}
	_spriteBatch.push_back(draw);
}

void Renderer::SubmitSprite(const SpriteDraw& draw) const
{
	const auto* spriteShader = _shaderManager->GetShader("Sprite");
	bgfx::setTransform(glm::value_ptr(draw.model));
	spriteShader->SetUniformValue("u_sampleRect", glm::value_ptr(draw.sampleRect));
	spriteShader->SetUniformValue("u_tint", glm::value_ptr(draw.tint));
	spriteShader->SetTextureSampler("s_diffuse", 0, draw.texture);
	spriteShader->SetUniformValue("u_spriteAlpha", glm::value_ptr(draw.spriteAlpha));
	spriteShader->SetTextureSampler("s_alpha", 1, draw.alpha);

	_plane->GetVertexBuffer().Bind();

	bgfx::setState(draw.state);

	spriteShader->Submit(static_cast<bgfx::ViewId>(draw.viewId));
}

void Renderer::FlushSprites() const
{
	if (_spriteBatch.empty())
	{
		return;
	}
	// the instance: the matrix's first three columns' xyz with its fourth column's x, y and z in their w (its last row is
	// 0 0 0 1), the sample rectangle and the tint, all in full floats as the uniforms give them
	constexpr uint16_t k_SpriteInstanceStride = 5 * sizeof(glm::vec4);
	const auto count = static_cast<uint32_t>(_spriteBatch.size());
	// OPENBLACK_SPRITES_ONE_BY_ONE=1 draws them each on its own for a whole run, as before they were drawn several at once;
	// the same picture either way (a check comparing the two on one exe)
	static const bool k_OneByOneRun = [] {
		const char* oneByOne = std::getenv("OPENBLACK_SPRITES_ONE_BY_ONE");
		return oneByOne != nullptr && oneByOne[0] == '1';
	}();
	const bool oneByOne = k_OneByOneRun;
	bool drawnOneByOne = false;
	// a run of sprites of more than one sheet: drawn through the arrays (QueueSprite joined them only so)
	const bool layered = std::ranges::any_of(_spriteBatch, [&first = _spriteBatch.front()](const SpriteDraw& draw) {
		return draw.texture.id != first.texture.id || draw.alpha.id != first.alpha.id;
	});
	if (count == 1 || oneByOne || bgfx::getAvailInstanceDataBuffer(count, k_SpriteInstanceStride) < count)
	{
		drawnOneByOne = true;
		for (const auto& draw : _spriteBatch)
		{
			SubmitSprite(draw);
		}
	}
	else
	{
		bgfx::InstanceDataBuffer instances;
		bgfx::allocInstanceDataBuffer(&instances, count, k_SpriteInstanceStride);
		auto* out = reinterpret_cast<glm::vec4*>(instances.data);
		for (const auto& draw : _spriteBatch)
		{
			*out++ = glm::vec4(glm::vec3(draw.model[0]), draw.model[3].x);
			*out++ = glm::vec4(glm::vec3(draw.model[1]), draw.model[3].y);
			if (layered)
			{
				// the third column is never read (the plane has no z): its x and y carry the layers
				const auto layers = SpriteLayersOf(draw);
				assert(layers.has_value());
				*out++ =
				    glm::vec4(static_cast<float>(layers->diffuse), static_cast<float>(layers->alpha), 0.0f, draw.model[3].z);
			}
			else
			{
				*out++ = glm::vec4(glm::vec3(draw.model[2]), draw.model[3].z);
			}
			*out++ = draw.sampleRect;
			*out++ = draw.tint;
		}
		const auto& first = _spriteBatch.front();
		const auto* program = _shaderManager->GetShader(layered ? "SpriteInstancedArray" : "SpriteInstanced");
		if (layered)
		{
			const auto firstLayers = SpriteLayersOf(first);
			program->SetTextureSampler("s_diffuse", 0,
			                           fromBgfx(firstLayers->colour ? _spriteArrays.colour : _spriteArrays.single));
			program->SetTextureSampler("s_alpha", 1, fromBgfx(_spriteArrays.single));
		}
		else
		{
			program->SetTextureSampler("s_diffuse", 0, first.texture);
			program->SetTextureSampler("s_alpha", 1, first.alpha);
		}
		program->SetUniformValue("u_spriteAlpha", glm::value_ptr(first.spriteAlpha));
		_plane->GetVertexBuffer().Bind();
		bgfx::setInstanceDataBuffer(&instances);
		bgfx::setState(first.state);
		program->Submit(static_cast<bgfx::ViewId>(first.viewId));
	}
	_spriteBatchCounts[0] += count;
	_spriteBatchCounts[1] += drawnOneByOne ? count : 1;
	_spriteBatch.clear();
}

namespace
{
/// The sheets the sprites' arrays hold (the cache's ids): the single-channel ones (alphas used as brightness, and the
/// colour sheets' alphas), then the colour ones. A drop's (blobs) stays out: it is drawn solid, its own way
constexpr std::array<std::string_view, 5> k_SpriteSingleSheets {"raw/smokea", "raw/blobsa", "raw/S_Firea", "raw/ATMOSA",
                                                                "raw/leasha"};
constexpr std::array<std::string_view, 3> k_SpriteColourSheets {"raw/smoke", "raw/ATMOS", "raw/leash"};
/// The side of every sheet the arrays hold
constexpr uint16_t k_SpriteSheetSide = 256;
} // namespace

void Renderer::DestroySpriteArrays() const
{
	auto& arrays = _spriteArrays;
	for (auto* handle : {&arrays.single, &arrays.colour})
	{
		if (bgfx::isValid(*handle))
		{
			bgfx::destroy(*handle);
			*handle = BGFX_INVALID_HANDLE;
		}
	}
	arrays.singleLayers.clear();
	arrays.colourLayers.clear();
	arrays.sources.clear();
	arrays.made = false;
}

void Renderer::KeepSpriteArrays(RenderPass viewId) const
{
	if ((bgfx::getCaps()->supported & BGFX_CAPS_TEXTURE_BLIT) == 0 || !Locator::resources::has_value())
	{
		return;
	}
	// the arrays carry the layers in the instances' third column, which only a sprite plane with no z leaves unread
	if (_plane->GetVertexBuffer().GetStrideBytes() != sizeof(glm::vec2))
	{
		static bool s_logged = false;
		if (!std::exchange(s_logged, true))
		{
			SPDLOG_LOGGER_ERROR(spdlog::get("graphics"),
			                    "Sprite arrays: the sprite plane has a z ({} bytes a vertex): the arrays are not used",
			                    _plane->GetVertexBuffer().GetStrideBytes());
		}
		assert(false && "the sprite plane must stay 2D: its instances' third column carries the sprites' layers");
		return;
	}
	auto& textures = Locator::resources::value().GetTextures();
	// each sheet's texture by its generation, which never comes back (a destroyed texture's handle id does)
	std::vector<uint64_t> sources;
	sources.reserve(k_SpriteSingleSheets.size() + k_SpriteColourSheets.size());
	for (const auto& sheets :
	     {std::span<const std::string_view>(k_SpriteSingleSheets), std::span<const std::string_view>(k_SpriteColourSheets)})
	{
		for (const auto sheet : sheets)
		{
			const auto id = entt::hashed_string(sheet.data(), sheet.size()).value();
			sources.push_back(textures.Contains(id) ? textures.Handle(id)->GetGeneration() : uint64_t {0});
		}
	}
	if (_spriteArrays.made && sources == _spriteArrays.sources)
	{
		return;
	}
	DestroySpriteArrays();
	auto& arrays = _spriteArrays;
	arrays.sources = sources;
	arrays.made = true;
	arrays.madeFrame = _framesDrawn;
	// one array of the sheets of one format, every one 256 x 256 with one layer and the first's sampling
	const auto make = [&](std::span<const std::string_view> sheets, TextureFormat format, bgfx::TextureHandle& array,
	                      std::unordered_map<uint32_t, uint16_t>& layers) {
		std::vector<const Texture2D*> found;
		for (const auto sheet : sheets)
		{
			const auto id = entt::hashed_string(sheet.data(), sheet.size()).value();
			if (!textures.Contains(id))
			{
				continue;
			}
			const auto* texture = &*textures.Handle(id);
			// (one with mips, a data mod's, keeps its own chain on the old path)
			if (texture->GetResolution() == glm::u16vec2(k_SpriteSheetSide) && texture->GetLayerCount() == 1 &&
			    !texture->HasMips() && texture->GetFormat() == format &&
			    (found.empty() || texture->GetSamplerFlags() == found.front()->GetSamplerFlags()))
			{
				found.push_back(texture);
			}
		}
		if (found.size() < 2)
		{
			return;
		}
		array = bgfx::createTexture2D(k_SpriteSheetSide, k_SpriteSheetSide, false, static_cast<uint16_t>(found.size()),
		                              toBgfx(format), found.front()->GetSamplerFlags() | BGFX_TEXTURE_BLIT_DST, nullptr);
		bgfx::setName(array, "SpriteSheetArray");
		for (size_t layer = 0; layer < found.size(); ++layer)
		{
			bgfx::blit(static_cast<bgfx::ViewId>(viewId), array, 0, 0, 0, static_cast<uint16_t>(layer),
			           toBgfx(found[layer]->GetNativeHandle()), 0, 0, 0, 0, k_SpriteSheetSide, k_SpriteSheetSide, 1);
			layers.emplace(found[layer]->GetNativeHandle().id, static_cast<uint16_t>(layer));
		}
	};
	make(k_SpriteSingleSheets, TextureFormat::R8, arrays.single, arrays.singleLayers);
	make(k_SpriteColourSheets, TextureFormat::RGB8, arrays.colour, arrays.colourLayers);
}

std::optional<Renderer::SpriteLayers> Renderer::SpriteLayersOf(const SpriteDraw& draw) const
{
	const auto& arrays = _spriteArrays;
	// (their blits are made in the frame they were made in)
	if (!arrays.made || arrays.madeFrame == _framesDrawn || !bgfx::isValid(arrays.single) || draw.spriteAlpha.z > 0.0f)
	{
		return std::nullopt;
	}
	const auto alpha = arrays.singleLayers.find(draw.alpha.id);
	if (alpha == arrays.singleLayers.end())
	{
		return std::nullopt;
	}
	// a single-channel sprite's diffuse is in the single array, a colour one's in the colour array
	const bool colour = draw.spriteAlpha.x > 0.5f;
	const auto& diffuses = colour ? arrays.colourLayers : arrays.singleLayers;
	const auto diffuse = diffuses.find(draw.texture.id);
	if (diffuse == diffuses.end() || (colour && !bgfx::isValid(arrays.colour)))
	{
		return std::nullopt;
	}
	return SpriteLayers {.diffuse = diffuse->second, .alpha = alpha->second, .colour = colour};
}

void Renderer::DrawDustPuff(const billboard::CameraFrame& frame, const ecs::physics::DustParticleDraw& puff,
                            RenderPass viewId) const
{
	// the puff keeps its own texture's handle, which is also its alpha
	ecs::components::Sprite sprite {
	    .uvMin = puff.uvMin, .uvExtent = puff.uvExtent, .tint = puff.tint, .additive = puff.additive};
	const ecs::components::Transform transform {puff.position, glm::mat3(1.0f), glm::vec3(puff.halfSize)};
	// a drop: its sheet's colours over the alpha, solid
	if (puff.solidAlpha)
	{
		sprite.alpha = entt::id_type {0};
		DrawScreenSprite(frame, sprite, puff.texture, *puff.solidAlpha, transform, viewId, true,
		                 openblack::physics::turn::k_DropAlphaRef);
		return;
	}
	DrawScreenSprite(frame, sprite, puff.texture, puff.texture, transform, viewId, true);
}

void Renderer::DrawPass(const DrawSceneDesc& desc) const
{
	// Inside the temple the pass draws the temple in place of the world (RendererTemple.cpp)
	if (InTemple())
	{
		DrawTemplePass(desc);
		return;
	}
	const auto& meshManager = Locator::resources::value().GetMeshes();
	auto& profiler = Locator::profiler::value();

	if (desc.frameBuffer != nullptr)
	{
		desc.frameBuffer->Bind(desc.viewId);
	}
	// This dummy draw call is here to make sure that view is cleared if no
	// other draw calls are submitted to view
	bgfx::touch(static_cast<bgfx::ViewId>(desc.viewId));

	_shaderManager->SetCamera(desc.viewId, *desc.camera);

	const auto* skyShader = _shaderManager->GetShader("Sky");
	const auto* terrainShader = _shaderManager->GetShader("Terrain");
	const auto* debugShader = _shaderManager->GetShader("DebugLine");
	const auto* debugShaderInstanced = _shaderManager->GetShader("DebugLineInstanced");
	const auto* objectShaderInstanced = _shaderManager->GetShader("ObjectInstanced");

	// Distance haze of this frame (PreDraw)
	const glm::vec4 u_haze = _hazeUniforms[0];
	const glm::vec4 u_hazeColour = _hazeUniforms[1];

	// the frame's single queue of everything blended, begun at the start of the frame, filled while the main view is
	// drawn and drained once, far to near, after all of it (at the end of the frame)
	zsort::Queue<ZObject> sorted;
	sorted.Begin();
	// The depth-sorted models of the frame's object draw, held until the models are all drawn, then queued in the order
	// the game's draw reaches them (object_order::ArrivalOrder): the depth sort keeps equal depths in that order
	struct ModelArrival
	{
		ZObject object;
		float key;
		uint32_t row;
		bool hand;
		bool held;
		/// The place it reaches the depth sort at, for one queued by an object's draw that is not a model row (a
		/// firefly's sprite, a disciple's glow); none: its row's (object_order::QueueKey)
		std::optional<object_order::Key> place {};
	};
	std::vector<ModelArrival> modelArrivals;

	{
		auto section = profiler.BeginScoped(desc.viewId == RenderPass::Reflection ? Profiler::Stage::ReflectionDrawSky
		                                                                          : Profiler::Stage::MainPassDrawSky);
		if (desc.drawSky)
		{
			// The main pass: the dome, after it the sun and then the moon, as the original draws its sky, then the clouds.
			// The reflection: the dome and the moon (its halo and DrawUnderWater; mirrored: sea_pass::ForPass), not the
			// sun (it is drawn once). sky_stage::Parts
			for (const auto part : sky_stage::Parts(desc.viewId))
			{
				switch (part)
				{
				case sky_stage::Part::Dome:
				{
					// round the middle of the map, five times the mesh's size (sky_dome::Placement)
					const auto modelMatrix = sky_dome::Placement();
					// the sky type is blended into the dome textures by SkySystem::UpdateDome (sky_type::DomeBlend)
					SetSkyUniforms(*skyShader);

					L3DMeshSubmitDesc submitDesc = {};
					submitDesc.viewId = desc.viewId;
					submitDesc.program = skyShader;
					// (inferred) the sky meshes' own modes, culled as a whole (flipped by the mirrored camera)
					submitDesc.options = {.cull = sea_pass::ForPass(desc.viewId).FaceCull(sea_pass::Surface::Sky, false, false),
					                      .writeAlpha = true,
					                      .msaa = true};
					submitDesc.modelMatrices = &modelMatrix;
					submitDesc.matrixCount = 1;
					submitDesc.isSky = true;

					DrawMesh(Locator::skySystem::value().GetMesh(), submitDesc, 0);
					break;
				}
				case sky_stage::Part::Sun:
					DrawSun(desc.viewId, *desc.camera, false, desc.clock.frameGameMs);
					break;
				case sky_stage::Part::Moon:
					DrawMoon(desc.viewId, *desc.camera);
					break;
				case sky_stage::Part::Clouds:
					// each cloud is queued with the blended things of the frame (it used to be sorted on its own and drawn
					// after all of them)
					for (const auto& [key, index] : _preClouds) // collected by PreDraw
					{
						sorted.Submit({.cloud = static_cast<int>(index)}, key);
					}
					break;
				}
			}
		}
	}

	{
		auto section = profiler.BeginScoped(desc.viewId == RenderPass::Reflection ? Profiler::Stage::ReflectionDrawWater
		                                                                          : Profiler::Stage::MainPassDrawWater);
		if (desc.drawWater)
		{
			// RendererSea.cpp
			DrawSea(desc);
		}
	}

	// the landscape vortices, each one's depth box then its ground effect's surfaces, before the land of the main view
	// (RendererVortex.cpp)
	if (desc.drawIsland && desc.viewId == graphics::RenderPass::Main)
	{
		DrawVortexBoxesAndGroundEffects(desc.viewId, desc.drawEntities);
	}

	{
		auto section = profiler.BeginScoped(desc.viewId == RenderPass::Reflection ? Profiler::Stage::ReflectionDrawIsland
		                                                                          : Profiler::Stage::MainPassDrawIsland);
		if (desc.drawIsland)
		{
			auto& island = Locator::terrainSystem::value();
			auto islandExtent = glm::vec4(island.GetExtent().minimum, island.GetExtent().maximum);
			// a retexture mod's ground detail: the Serapeum Library's program in the base's place, with its textures; the
			// base's own without the mod's pictures or tiling, or without the Serapeum Library's build of it
			const auto* detail = island.GetDetail();
			if (const auto* detailShader = detail != nullptr ? _shaderManager->LoadOnDemand("TerrainDetail") : nullptr;
			    detailShader != nullptr)
			{
				terrainShader = detailShader;
			}
			else
			{
				detail = nullptr;
			}

			// Small bump fade line: the plane perpendicular to the camera forward, 50 units ahead, meets
			// the horizontal plane y = min(camera y, 0.67 * 165); the detail is full up to 20 units before that line and
			// gone 20 units past it.
			const auto cameraOrigin = desc.camera->GetOrigin();
			const auto cameraForward = desc.camera->GetForward();
			const glm::vec2 forwardXZ(cameraForward.x, cameraForward.z);
			const float forwardLength = std::max(glm::length(forwardXZ), 1e-4f);
			const float lineDistance =
			    (50.0f + cameraForward.y * std::max(0.0f, cameraOrigin.y - 0.67f * 165.0f)) / forwardLength;
			const glm::vec4 u_smallBumpLine = {cameraOrigin.x, cameraOrigin.z, forwardXZ / forwardLength};
			// x unused: the sky type reaches the land through the land light table and the haze (vs_terrain)
			const glm::vec4 u_skyAndBump = {0.0f, desc.bumpMapStrength, desc.smallBumpMapStrength, lineDistance};

			terrainShader->SetTextureSampler("s0_materials", 0, island.GetAlbedoArray());
			terrainShader->SetTextureSampler("s1_bump", 1, island.GetBump());
			terrainShader->SetTextureSampler("s2_smallBump", 2, island.GetSmallBump());
			terrainShader->SetTextureSampler("s_landLightTable", 4, fromBgfx(_landLightTexture.Get())); // vs
			const auto cellMapSize = glm::vec2(island.GetCellMap().GetResolution());
			if (_landCellsTexture.IsValid() && glm::vec2(_landCellsSize) == cellMapSize)
			{
				terrainShader->SetTextureSampler("s_landCells", 6, fromBgfx(_landCellsTexture.Get())); // vs
			}
			else
			{
				terrainShader->SetTextureSampler("s_landCells", 6, island.GetCellMap()); // vs
			}
			const glm::vec4 u_cellMap = {island.GetExtent().minimum, cellMapSize};
			terrainShader->SetUniformValue("u_cellMap", &u_cellMap); // vs
			const auto u_landCellsSide = land_light::CellsSideUniform(land_light::BlocksASideOf(island));
			terrainShader->SetUniformValue("u_landCellsSide", &u_landCellsSide); // vs
			// x: 1 = the colour comes from the block texture (the original's, BlockTexture.h); 0 = the per-vertex materials
			// (an island without a block texture)
			glm::vec4 u_blockTexture {0.0f};
			if (const auto* blockTexture = island.GetBlockTexture(); blockTexture != nullptr)
			{
				terrainShader->SetTextureSampler("s10_blockTexture", 10, *blockTexture);
				u_blockTexture.x = 1.0f;
				u_blockTexture.y = 1.0f; // its alpha is the coast alpha
			}
			terrainShader->SetUniformValue("u_blockTexture", &u_blockTexture);
			if (detail != nullptr)
			{
				terrainShader->SetTextureSampler("s11_detailHigh", 11, *detail->high);
				terrainShader->SetTextureSampler("s12_detailLow", 12, *detail->low);
				terrainShader->SetTextureSampler("s13_detailTable", 13, *detail->table);
				terrainShader->SetTextureSampler("s14_detailCells", 14, *detail->cells);
				terrainShader->SetTextureSampler("s15_detailNoise", 15, *detail->noise);
				terrainShader->SetUniformValue("u_detail", &detail->sizes);
			}
			// The texture detail line (the draw list's, rebuilt this frame): beyond it a block shows its low-resolution
			// tile, in its band its texture with the tile over it by the vertices' alpha
			const auto* lowResTexture = island.GetLowResTexture();
			const auto textureLine = Locator::objectDrawListSystem::has_value()
			                             ? Locator::objectDrawListSystem::value().TextureLine()
			                             : ecs::draw_list::k_StartTextureLine;
			if (lowResTexture != nullptr)
			{
				terrainShader->SetTextureSampler("s9_lowResPages", 9, *lowResTexture);
			}
			const glm::vec4 u_textureLine = {textureLine.point.x, textureLine.point.z, textureLine.along.x,
			                                 textureLine.along.z};
			terrainShader->SetUniformValue("u_textureLine", &u_textureLine); // vs
			const glm::vec4 u_textureLineBand = {textureLine.halfWidth, ecs::draw_list::TileAlphaScale(textureLine), 0.0f,
			                                     0.0f};
			terrainShader->SetUniformValue("u_textureLineBand", &u_textureLineBand); // vs
			terrainShader->SetUniformValue("u_skyAndBump", &u_skyAndBump);
			terrainShader->SetUniformValue("u_smallBumpLine", &u_smallBumpLine);
			terrainShader->SetUniformValue("u_haze", &u_haze);
			terrainShader->SetUniformValue("u_hazeColour", &u_hazeColour);
			// Static shadows darken the block texture by up to x0.5 (x0.75 with 128 px textures)
			const float staticShadowStrength =
			    detail_level::Get(Locator::config::value().detailLevel).useHighTexture ? 0.5f : 0.25f;
			// x: the light table >> 1 of the mirrored land (sea_pass::SeaPassState::landLightScale)
			const glm::vec4 u_terrainPass = {sea_pass::ForPass(desc.viewId).landLightScale, 0.0f, staticShadowStrength, 0.0f};
			terrainShader->SetUniformValue("u_terrainPass", &u_terrainPass);
			terrainShader->SetUniformValue("u_islandExtent", &islandExtent);

			// clang-format off
			// fs_terrain writes the land and small bump passes premultiplied (the coast alpha does not fade the small
			// bump, as in the original); Z is written even where the land is transparent (render mode 14)
			// (the land blocks' material: the function of mode 5)
			const auto defaultState = render_modes::State(render_modes::Mode::Landscape,
				{.writeAlpha = true, .msaa = true, .premultiplied = true});

			constexpr auto discard = 0u
				| BGFX_DISCARD_INSTANCE_DATA
				| BGFX_DISCARD_INDEX_BUFFER
				| BGFX_DISCARD_TRANSFORM
				| BGFX_DISCARD_VERTEX_STREAMS
				| BGFX_DISCARD_STATE
			;
			// clang-format on

			// The mirrored land writes Z as the land does: the original turns the Z writes off before it, but each
			// block's material turns them on again before its triangles, so a mirrored hill hides what is drawn
			// after it under the sea behind it (the hand's, the objects' and the boats' reflections, the fish)
			const auto seaPass = sea_pass::ForPass(desc.viewId);
			const auto state = seaPass.LandState(defaultState);
			// openblack's blocks wind the other way round from the models (sea_pass::Surface::Land)
			const uint64_t landCull = seaPass.FaceCull(sea_pass::Surface::Land, false, false) == render_modes::Cull::Ccw
			                              ? BGFX_STATE_CULL_CCW
			                              : BGFX_STATE_CULL_CW;
			// the vortices' decals on their blocks, in the land and the mirrored land alike, as the original draws every
			// block the same way in both (RendererVortex.cpp): such a block is drawn with an equal depth test over its
			// decal's depth mask
			const auto vortexDecals =
			    vortex_draw::DecalsDrawnIn(desc.viewId) ? CollectVortexDecals() : std::vector<VortexDecalDraw> {};
			const auto decalState = (state & ~BGFX_STATE_DEPTH_TEST_MASK) | BGFX_STATE_DEPTH_TEST_EQUAL;

			// Block order of both land passes: the list the island builds before drawing, ascending by the distance from the
			// camera to the block centre (x + 80, 0, z + 80) with LandRef on: nearest first.
			const auto& blocks = island.GetBlocks();
			// the blocks at a coarser level of detail or with seams, as the original emits their triangles: built once a
			// scene, by its first land pass (the mirrored land's when it is drawn, else the main land's), for both
			if ((desc.viewId == graphics::RenderPass::Reflection || desc.viewId == graphics::RenderPass::Main) &&
			    !_frameLandLodReady)
			{
				auto landLod = profiler.BeginScoped(Profiler::Stage::LandLod);
				PrepareLandLod(island);
				_frameLandLodReady = true;
			}
			const auto& viewOrigin = desc.camera->GetOrigin();
			std::vector<std::pair<float, size_t>> blockOrder;
			blockOrder.reserve(blocks.size());
			// The land and the mirrored land draw the visible blocks alone, nearest first, as the object draw list culled
			// and sorted them this frame (the original's two land passes take the island's one list of visible blocks); a
			// land the draw list has not taken up yet draws every block
			const auto* drawList =
			    Locator::objectDrawListSystem::has_value() ? &Locator::objectDrawListSystem::value() : nullptr;
			if ((desc.viewId == graphics::RenderPass::Main || desc.viewId == graphics::RenderPass::Reflection) &&
			    drawList != nullptr && drawList->BlockStates().size() == blocks.size())
			{
				for (const auto index : drawList->VisibleBlocks())
				{
					blockOrder.emplace_back(drawList->BlockStates()[index].distance, static_cast<size_t>(index));
				}
			}
			else
			{
				for (size_t i = 0; i < blocks.size(); ++i)
				{
					const glm::vec2 centre = blocks[i].GetMapPosition() + glm::vec2(80.0f);
					blockOrder.emplace_back(
					    glm::length(glm::vec3(centre.x - viewOrigin.x, viewOrigin.y, centre.y - viewOrigin.z)), i);
				}
				std::stable_sort(blockOrder.begin(), blockOrder.end(),
				                 [](const auto& a, const auto& b) { return a.first < b.first; });
			}

			// the block's haze class from its box (graphics::haze::BlockClassOf), with the LandRef detail (inferred)
			const auto view = desc.camera->GetViewMatrix(Camera::Interpolation::Current);
			const bool landRef = detail_level::Get(Locator::config::value().detailLevel).landReflection;
			const bool alwaysLowLand = detail_level::AlwaysLowLandTexture(Locator::config::value().detailLevel);
			for (const auto& [distance, blockIndex] : blockOrder)
			{
				const auto& block = blocks[blockIndex];
				// pack uniforms
				const glm::vec4 mapPositionAndSize = glm::vec4(block.GetMapPosition(), 160.0f, 160.0f);
				terrainShader->SetUniformValue("u_blockPositionAndSize", &mapPositionAndSize);
				// yz: the block's place in the island's block index, whose own copies of the cells its land reads
				const glm::vec4 u_hazeBlock = {static_cast<float>(haze::BlockClassOf(_haze, view, block, landRef)),
				                               static_cast<float>(block.GetBlockPosition().x),
				                               static_cast<float>(block.GetBlockPosition().y), 0.0f};
				terrainShader->SetUniformValue("u_hazeBlock", &u_hazeBlock);
				// x: what the block shows (draw_list::TextureLevel: 0 its texture, 1 its tile only, 2 both), y: its tile's
				// page, zw: the tile's first texel plus 1/255 (a page UV), as the original moves it in by one texel
				glm::vec4 u_blockTile {0.0f};
				if (const auto tile = island.GetBlockTile(blockIndex); tile.has_value() && lowResTexture != nullptr)
				{
					// at level 0 every block takes its tile, the small bump still drawn over it near the camera
					const auto level =
					    island.TilesOnly() || island.AwaitsFirstPaint(blockIndex) ? ecs::draw_list::TextureLevel::TileOnly
					    : alwaysLowLand ? ecs::draw_list::TextureLevel::TileWithSmallBump
					                    : ecs::draw_list::BlockTextureLevel(block.GetMapPosition(), textureLine, false);
					constexpr float k_OneTexel = 1.0f / 255.0f;
					u_blockTile = {static_cast<float>(level), static_cast<float>(tile->layer), tile->origin.x + k_OneTexel,
					               tile->origin.y + k_OneTexel};
				}
				terrainShader->SetUniformValue("u_blockTile", &u_blockTile);
				const glm::vec4 u_blockTileDebug {island.ShowTextureLevels() ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f};
				terrainShader->SetUniformValue("u_blockTileDebug", &u_blockTileDebug);

				const auto decal = std::ranges::find(vortexDecals, block.GetBlockPosition(), &VortexDecalDraw::block);
				const bool decalHere = decal != vortexDecals.end();
				if (decalHere)
				{
					DrawVortexDecalMask(desc.viewId, *decal, block, landCull, u_landCellsSide);
				}

				BindLandBlock(desc.viewId, block);

				bgfx::setState((decalHere ? decalState : state) | landCull, 0);
				terrainShader->Submit(static_cast<bgfx::ViewId>(desc.viewId), 0, discard);
				if (decalHere)
				{
					DrawVortexDecalRing(desc.viewId, *decal, block, landCull, u_landCellsSide);
				}
				// the shadows over the block just drawn, only in the main land (the mirrored one draws none)
				if (desc.viewId == graphics::RenderPass::Main && desc.drawEntities)
				{
					DrawLandShadows(desc.viewId, block, landCull);
				}
			}
			_shaderManager->DiscardBindings();
			// then the creatures' walking prints over the land and its shadows, only in the main land, before the
			// citadel hearts
			if (desc.viewId == graphics::RenderPass::Main && desc.drawEntities)
			{
				DrawCreatureFootprints(desc.viewId);
				// the mods' grass over the land, as its opaque things are (nothing without a mod's grass)
				DrawModGrass(desc.viewId, *desc.camera, desc.clock.frameGameMs);
			}
		}
	}

	bool mistsSorted = false; ///< the mists went through the back-to-front list of the blended models
	{
		auto section = profiler.BeginScoped(desc.viewId == RenderPass::Reflection ? Profiler::Stage::ReflectionDrawModels
		                                                                          : Profiler::Stage::MainPassDrawModels);
		profiler.Begin(Profiler::Stage::ModelsSpriteSetup);
		// The original's "underwater" stage: the hand mirrored in the sea, unlit in colour 0x65A0A0A0 with no specular, only
		// its part above the water (the hand's DrawUnderWater with its own bones; sea_pass::UnderWater). Around it one of
		// the hand object's flags is cleared and put back afterwards: (not ported) what that flag does in this draw is not
		// identified (the under-water draw has no test of it)
		if (!desc.drawEntities && desc.viewId == graphics::RenderPass::Reflection)
		{
			// the missionaries' boat first, as its own draw mirrors its hull before the land draws anything under the sea
			DrawBoatReflection(desc.viewId);
			const auto& renderCtx = Locator::rendereringSystem::value().GetContext();
			const auto handDesc = renderCtx.instancedDrawDescs.find(ecs::components::Hand::k_MeshId);
			// the hand's bones in the world: its rows go up with the identity (RenderingSystemCommon::UploadInstances)
			const auto* bones =
			    Locator::handSystem::has_value() ? Locator::handSystem::value().GetWorldBoneMatrices() : nullptr;
			// A hidden hand is not drawn, so it has no instances
			bool handReflected = false;
			if (handDesc != renderCtx.instancedDrawDescs.end() && bones != nullptr)
			{
				const auto mesh = meshManager.Handle(ecs::components::Hand::k_MeshId);
				if (mesh->GetBoneMatrices().size() == bones->size())
				{
					DrawUnderWater(desc.viewId, *mesh,
					               std::make_unique<graphics::InstanceDesc>(renderCtx.instanceUniformBuffer,
					                                                        handDesc->second.offset, handDesc->second.count),
					               bones->data(), static_cast<uint8_t>(bones->size()), false,
					               sea_pass::UnderWater(sea_pass::k_HandColour, sea_pass::k_HandSpecular),
					               handDesc->second.count > 0 &&
					                   glm::determinant(glm::mat3(renderCtx.instanceUniforms[handDesc->second.offset])) < 0.0f);
					handReflected = handDesc->second.count > 0;
				}
			}
			DrawObjectReflections(desc.viewId, handReflected);
			// then the local player's creature
			if (Locator::config::value().drawCreatureReflection)
			{
				DrawCreatureReflection(desc.viewId);
			}
		}
		if (desc.viewId == graphics::RenderPass::Reflection)
		{
			// The parts under the water go into the frame before the sea, over the mirrored
			// land. Here that frame is the reflection target, drawn with the mirrored camera, so they are mirrored too.
			// the sharks (and whatever else is cut by the plane), then the fish (4d-4e)
			// the sharks
			DrawCutBelowWater(desc.viewId);
			// each shoal of a bait, then its net under the net's own plane (sea_pass::k_NetPlane, put back afterwards)
			DrawFishShoals(desc.viewId);
			DrawFishPlots(desc.viewId, sea_pass::Kept(sea_pass::Mechanism::CutByPlane, sea_pass::k_NetPlane));
			// the swimming SuperVillagers, after the fish and the nets and before the hand's glow: each SuperVillager whose
			// animation is "M_P_Swim2" (the frame's SuperVillagerFrame::swimmers, filled before the draw), after its own draw
			// and shadow: the plane sea_pass::k_SwimPlane, colour k_SwimmerColour / k_SwimmerSpecular, DrawCutByPlane, then the
			// default plane again. The swim rings every 1000 ms are made by ecs::super_villager::Update (the water ring system)
			for (const auto swimmer : desc.superVillagers.swimmers)
			{
				DrawCutByPlane(desc.viewId, swimmer, sea_pass::Kept(sea_pass::Mechanism::CutByPlane, sea_pass::k_SwimPlane),
				               sea_pass::k_SwimmerColour, sea_pass::k_SwimmerSpecular);
			}
			// the hand's glow on the water, the last thing before the sea
			DrawHandWaterGlow(desc.viewId);
		}
		// The screen-facing sprite (billboard::Screen) on the GPU: vs_sprite adds u_invView x (model x (x, y, 0,
		// 0)) to the model's translation on the plane -1..1 with v = 0 at the top, so the half width / half height are
		// the Transform's scale x / y, scaled and then turned by components::Sprite::angle. A sprite has no origin (every
		// user, NightLights, FireFlies, Dust, HandEffects, Glow, CameraBookmark, the leash target marker, HandDebugHooks,
		// gives an identity rotation; all but the marker's footprint leave the angle at 0), so it is Screen with ox = oy =
		// 0. The sprite's near test is made here on the CPU
		const auto spriteFrame = billboard::CameraFrame::From(*desc.camera);
		const auto drawSpriteWith = [this, &spriteFrame](const ecs::components::Sprite& sprite, TextureHandle texture,
		                                                 TextureHandle alpha, const ecs::components::Transform& transform,
		                                                 RenderPass viewId, bool premultipliedAdditive,
		                                                 std::optional<uint8_t> solidAlphaRef = std::nullopt) {
			DrawScreenSprite(spriteFrame, sprite, texture, alpha, transform, viewId, premultipliedAdditive, solidAlphaRef);
		};
		// The sprites name their textures by their ids in the cache; one the cache does not have is not drawn
		const auto& spriteTextures = Locator::resources::value().GetTextures();
		const auto& markRegistry = Locator::entitiesRegistry::value();
		const auto drawSprite = [&drawSpriteWith, &spriteTextures,
		                         &markRegistry](entt::entity entity, const ecs::components::Sprite& sprite,
		                                        const ecs::components::Transform& transform, RenderPass viewId) {
			const auto alphaId = sprite_textures::AlphaId(sprite);
			if (!spriteTextures.Contains(sprite.texture) || !spriteTextures.Contains(alphaId))
			{
				return;
			}
			// a disciple's mark at its villager's drawing pose (smooth between turns); its Transform keeps the game's
			auto drawn = transform;
			if (const auto* mark = markRegistry.TryGet<const ecs::components::DiscipleMark>(entity);
			    mark != nullptr && mark->drawPosition.has_value())
			{
				drawn.position = *mark->drawPosition;
			}
			drawSpriteWith(sprite, spriteTextures.Handle(sprite.texture)->GetNativeHandle(),
			               spriteTextures.Handle(alphaId)->GetNativeHandle(), drawn, viewId, false);
		};
		// the physics' dust puffs: a list taken from the game (DynamicsSystemInterface::SnapshotDust), each drawn as the
		// components::Sprite + Transform it was (identity rotation, the half size in x / y, normal blending; a creature's
		// motes added). A drop's frame is picked anew on the C runtime's rand each time the list is taken, so it is taken
		// in the pass that draws sprites only: once a frame, as the original draws its liquid particles once (the
		// reflection draws no sprites)
		if (desc.drawSprites)
		{
			const auto drops = Locator::dynamicsSystem::value().SnapshotDust(_frameDust);
			// (the profile) the C runtime's draws the drops took this frame
			profiler.CountDropDraws(drops);
		}
		else
		{
			_frameDust.clear();
		}
		// the creature fight's sparkles of the player's presses, drawn as puffs of one frame, added to what is behind
		if (Locator::creatureFightSystem::has_value())
		{
			for (const auto& sparkle : Locator::creatureFightSystem::value().Sparkles())
			{
				if (auto draw = Locator::dynamicsSystem::value().AddedSprite(sparkle.position, sparkle.halfSize, sparkle.argb,
				                                                             sparkle.frame))
				{
					_frameDust.push_back(*draw);
				}
			}
		}
		const auto drawDust = [this, &spriteFrame](const ecs::physics::DustParticleDraw& puff, RenderPass viewId) {
			DrawDustPuff(spriteFrame, puff, viewId);
		};
		// the other gods' sparkles (ecs::other_player_sparkles): each god's pool drawn in one piece, its puffs as the dust,
		// then its symbol while it shows one, a black sprite of the symbol sheet turned by the turn all the symbols share,
		// which each symbol drawn outside the reflection moves on by the frame's game time
		if (desc.drawSprites)
		{
			profiler.CountDropDraws(Locator::dynamicsSystem::value().SnapshotPlayerDust(_framePlayerDust));
		}
		else
		{
			_framePlayerDust.clear();
		}
		const auto drawPlayerDust = [this, &drawDust, &drawSpriteWith,
		                             &spriteTextures](const ecs::physics::PlayerDustDraw& pool, RenderPass viewId) {
			for (const auto& puff : pool.puffs)
			{
				drawDust(puff, viewId);
			}
			// the players' symbol sheet (3D/PlayerSymbolSheet.h): its texels are its colour and its alpha alike
			constexpr auto k_Sheet = player_symbol_sheet::k_TextureId;
			if (!ecs::other_player_sparkles::SymbolShown(pool.player) || !spriteTextures.Contains(k_Sheet))
			{
				return;
			}
			if (viewId != RenderPass::Reflection)
			{
				_playerSymbolTurn = player_sparkles::TurnSymbol(_playerSymbolTurn, game_clock::FrameGameMs());
			}
			const auto colour = argb_colour::ToVec4(player_sparkles::k_SymbolArgb);
			const auto cell = player_sparkles::SymbolCell(static_cast<uint32_t>(pool.player));
			const ecs::components::Sprite sprite {
			    .texture = k_Sheet,
			    .uvMin = frame_anim::SpriteCellUv(cell, player_sparkles::k_SymbolCellsPerRow)[0],
			    .uvExtent = glm::vec2(1.0f / static_cast<float>(player_sparkles::k_SymbolCellsPerRow)),
			    .tint = glm::vec4(glm::vec3(colour) * colour.a, colour.a),
			    .additive = false,
			    .alpha = k_Sheet,
			    .angle = _playerSymbolTurn,
			};
			const ecs::components::Transform transform {pool.point, glm::mat3(1.0f),
			                                            glm::vec3(player_sparkles::k_SymbolHalfSize)};
			const auto& sheet = spriteTextures.Handle(k_Sheet)->GetNativeHandle();
			drawSpriteWith(sprite, sheet, sheet, transform, viewId, false);
		};
		// the marker over where the leash sent the local player's creature, made for this frame: its ring, then its
		// footprint, drawn as the sprites are
		const auto leashMarker = desc.drawSprites ? LeashMarkerSprites() : std::nullopt;
		const auto drawLeashMarker = [&drawSpriteWith, &spriteTextures, &leashMarker](RenderPass viewId) {
			if (!leashMarker.has_value())
			{
				return;
			}
			for (const auto& [sprite, transform] : *leashMarker)
			{
				const auto alphaId = sprite_textures::AlphaId(sprite);
				if (!spriteTextures.Contains(sprite.texture) || !spriteTextures.Contains(alphaId))
				{
					continue;
				}
				drawSpriteWith(sprite, spriteTextures.Handle(sprite.texture)->GetNativeHandle(),
				               spriteTextures.Handle(alphaId)->GetNativeHandle(), transform, viewId, false);
			}
		};
		// the sprites also go to the Z-sorter: in the main pass they are sorted with the blended models
		const bool spritesSorted = desc.drawEntities && desc.drawSprites && desc.viewId == graphics::RenderPass::Main;
		// every mist on screen goes to the same Z-sorter (key |pos - camera|^2)
		mistsSorted = desc.drawEntities && desc.drawSky && desc.viewId == graphics::RenderPass::Main;
		profiler.End(Profiler::Stage::ModelsSpriteSetup);

		if (desc.drawEntities)
		{
			// (timing only) the models' setup, rows, blended things and sprites' setup, each a stage of its own
			profiler.Begin(Profiler::Stage::ModelsSetup);
			// the trees' leans this frame, for the culls that read a swaying row's drawn axes (tree_sway::RowMatrix)
			const auto& frameLeans = _frameLeans;
			if (desc.viewId == graphics::RenderPass::Main)
			{
				_shaderManager->SetCamera(graphics::RenderPass::MainBlended, *desc.camera);
			}
			L3DMeshSubmitDesc submitDesc = {};
			submitDesc.viewId = desc.viewId;
			submitDesc.program = objectShaderInstanced;
			submitDesc.options = render_modes::k_ObjectPass;
			const auto& renderCtx = Locator::rendereringSystem::value().GetContext();
			// the objects under a shadow that falls on objects: each one gets it right after its own draw
			// (RendererShadows.cpp: the tail loop of the objects' Draw)
			{
				auto receivers = profiler.BeginScoped(Profiler::Stage::ModelsShadowReceivers);
				CollectShadowReceivers(desc.viewId == graphics::RenderPass::Main);
			}
			// the knocked town's read-out: each building's row is drawn at once at the end of the building's own draw,
			// whether the building is drawn at once or queued (OverlayFrame::knockRows), by the instance it is drawn with;
			// the main view only
			std::unordered_map<uint32_t, size_t> knockRowOfInstance;
			const bool knockRows = desc.viewId == graphics::RenderPass::Main;
			std::vector<bool> knockRowDrawn(knockRows ? desc.overlay.knockRows.size() : 0, false);
			if (knockRows)
			{
				for (size_t k = 0; k < desc.overlay.knockRows.size(); ++k)
				{
					const auto found = renderCtx.entityInstances.find(desc.overlay.knockRows[k].building);
					if (found != renderCtx.entityInstances.end())
					{
						knockRowOfInstance.emplace(found->second.index, k);
					}
				}
			}
			const auto drawKnockRowAt = [&](size_t k) {
				if (knockRowDrawn[k])
				{
					return;
				}
				knockRowDrawn[k] = true;
				const auto& row = desc.overlay.knockRows[k];
				DrawKnockRow(desc.viewId, std::span(desc.overlay.knockReadout).subspan(row.first, row.count));
			};
			// the shells over the citadel hearts being destroyed, by their hearts' instances; the main view only
			_frameHeartShells.clear();
			if (desc.viewId == graphics::RenderPass::Main)
			{
				CollectHeartShells(desc);
			}
			const auto drawKnockRow = [&](uint32_t instance) {
				if (const auto found = knockRowOfInstance.find(instance); found != knockRowOfInstance.end())
				{
					drawKnockRowAt(found->second);
				}
			};

			const auto setMatrices = [&submitDesc](entt::id_type meshId, const L3DMesh& mesh) {
				const auto* handBones =
				    meshId == ecs::components::Hand::k_MeshId ? Locator::handSystem::value().GetWorldBoneMatrices() : nullptr;
				if (mesh.IsBoned() && handBones != nullptr && handBones->size() == mesh.GetBoneMatrices().size())
				{
					// Player hand: animated pose from hh.HBN, finished in the world (its rows go up with the identity)
					submitDesc.modelMatrices = handBones->data();
					submitDesc.matrixCount = static_cast<uint8_t>(handBones->size());
				}
				else if (mesh.IsBoned())
				{
					submitDesc.modelMatrices = mesh.GetBoneMatrices().data();
					submitDesc.matrixCount = static_cast<uint8_t>(mesh.GetBoneMatrices().size());
					// TODO(bwrsandman): Get animation frame instead of default
				}
				else
				{
					const static auto identity = glm::mat4(1.0f);
					submitDesc.modelMatrices = &identity;
					submitDesc.matrixCount = 1;
				}
			};
			// An object (static, animated or morphing) is queued only by its Z-sort flag: the whole object goes to the
			// Z-sorter, else it is drawn at once, blended primitives and all. The flag comes from the mesh's flag 0x200
			// (L3DMesh::IsZSorted); the one-shot orb forces it. The global alpha's flag is not looked at here (only one other
			// object class queues by it), so a fading object whose mesh lacks 0x200 is drawn at once through the alternate
			// mode table. (inferred) that every model instance is drawn this way and none is of that other class; in the main
			// view only, the queue's (the reflection draws everything at once)
			const bool sortBlended = desc.viewId == graphics::RenderPass::Main;
			const auto cameraOrigin = desc.camera->GetOrigin();
			const auto opaqueOptions = submitDesc.options;

			// the poses of the animated boned meshes (ecs/Animations.h), by instance; the PSys mesh atoms' too
			profiler.End(Profiler::Stage::ModelsSetup);
			profiler.Begin(Profiler::Stage::ModelsPoses);
			std::optional<ecs::PoseMap> ownPoses;
			const auto& poses = FramePoses(ownPoses);
			profiler.End(Profiler::Stage::ModelsPoses);
			profiler.Begin(Profiler::Stage::ModelsRows);
			profiler.Begin(Profiler::Stage::ModelsRowsSetup);
			// each object's band and place in this frame's draw, found once for every key below (object_order::Places)
			std::optional<object_order::Places> framePlaces;
			const auto placesOf = [&framePlaces, &desc]() -> const object_order::Places& {
				if (!framePlaces.has_value())
				{
					framePlaces.emplace(object_order::FrameOrder {
					    .visited = desc.objectList.visited, .tail = desc.objectList.tail, .physics = desc.objectList.physics});
				}
				return *framePlaces;
			};
			// every row's key in this frame's draw (object_order::Places::RowKeys), found once for what reads them: the
			// opaque draw's cut at the blended models drawn at once, and the main view's ranges drawn in the list's order
			std::optional<std::vector<object_order::Key>> frameKeys;
			const auto keysOf = [&frameKeys, &placesOf, &renderCtx]() -> const std::vector<object_order::Key>& {
				if (!frameKeys.has_value())
				{
					std::vector<object_order::Row> rows;
					rows.reserve(renderCtx.entityRows.size());
					for (const auto& row : renderCtx.entityRows)
					{
						rows.push_back({.index = row.index, .object = row.drawnBy, .step = row.step});
					}
					frameKeys.emplace(placesOf().RowKeys(rows, renderCtx.instanceUniforms.size()));
				}
				return *frameKeys;
			};
			// the sharks (components::CutByPlane::ownerDraws): their owner draws them cut by the water instead
			const auto cutAbove =
			    desc.viewId == graphics::RenderPass::Main ? CutAboveInstances() : std::unordered_set<uint32_t>();
			// of those, the ones whose part above the water is drawn this frame (a shark walking a path)
			const auto cutDrawn =
			    desc.viewId == graphics::RenderPass::Main ? CutAboveInstances(true) : std::unordered_set<uint32_t>();

			// The rows the object draw list leaves out of this frame are skipped (BuildObjectListRows): 0 in the mask, and
			// every row past its end drawn. While the opaque draw is cut into segments (object_order, below), a segment's
			std::span<const uint8_t> rowMask {_objectListRows};
			const auto rowDrawn = [&rowMask](uint32_t row) { return row >= rowMask.size() || rowMask[row] != 0; };
			// while a segment of the cut opaque draw is drawn: the segment each row the far-draw thinning fades falls in,
			// and the one drawn now, so that each such row is drawn in its own segment alone (a row past them: the last)
			const std::vector<uint32_t>* fadedSegments = nullptr;
			uint32_t segmentNow = 0;
			uint32_t lastSegment = 0;
			// the rows of what a creature holds, whose draw is read out every 60th draw of the main view and of the other
			// views: which draw takes it, with which matrices, and where they put it in the world
			std::unordered_set<uint32_t> heldDrawRows;
			if (auto& heldDraws = _heldDrawReadouts.at(desc.viewId == graphics::RenderPass::Main ? 0 : 1);
			    (heldDraws++ % 60) == 0 && Locator::entitiesRegistry::has_value())
			{
				std::as_const(Locator::entitiesRegistry::value())
				    .Each<const ecs::components::HeldByCreature>([&](entt::entity held, const auto&) {
					    if (const auto found = renderCtx.entityInstances.find(held); found != renderCtx.entityInstances.end())
					    {
						    heldDrawRows.insert(found->second.index);
					    }
				    });
			}
			// the readout of what a creature holds, every 60th main draw: its row, whether the list draws it, whether it is
			// in view, the set of rows it is drawn from, and its pose
			if (desc.viewId == graphics::RenderPass::Main && (_heldReadouts++ % 60) == 0)
			{
				const auto& lookup = std::as_const(Locator::entitiesRegistry::value());
				const auto logHeld = [&](entt::entity held) {
					// which of the frame's physics lists holds it: the physics objects' own draw, or wholly under the water
					// (the main view draws a sunk one in neither draw)
					SPDLOG_LOGGER_INFO(spdlog::get("graphics"), "Held: {} in the frame's physics list {}, sunk {}",
					                   entt::to_integral(held),
					                   std::ranges::find(desc.objectList.physics, held) != desc.objectList.physics.end(),
					                   std::ranges::find(desc.objectList.sunk, held) != desc.objectList.sunk.end());
					const auto found = renderCtx.entityInstances.find(held);
					if (found == renderCtx.entityInstances.end())
					{
						SPDLOG_LOGGER_INFO(spdlog::get("graphics"), "Held: {} has no row", entt::to_integral(held));
						return;
					}
					const auto meshId = found->second.meshId;
					const auto row = found->second.index;
					const auto& model = renderCtx.instanceUniforms[row];
					const bool inView =
					    meshManager.Contains(meshId) &&
					    BoxInView(desc.camera->GetViewProjectionMatrix(), meshManager.Handle(meshId)->GetBoundingBox(), model);
					const auto pose = poses.find(row);
					const std::vector<glm::mat4>* bones = pose != poses.end() ? &pose->second.Bones() : nullptr;
					const auto bone = pose != poses.end() && !bones->empty() ? glm::vec3((*bones)[0][3]) : glm::vec3(0.0f);
					// every bone of the pose: the one placed farthest from the model's origin, and the mesh's own rest bones'
					// farthest
					std::string farthest = "none";
					if (pose != poses.end() && !bones->empty())
					{
						size_t far = 0;
						for (size_t b = 0; b < bones->size(); ++b)
						{
							if (glm::length(glm::vec3((*bones)[b][3])) > glm::length(glm::vec3((*bones)[far][3])))
							{
								far = b;
							}
						}
						const glm::vec3 at((*bones)[far][3]);
						farthest = fmt::format("bone {} at ({:.1f}, {:.1f}, {:.1f})", far, at.x, at.y, at.z);
					}
					if (meshManager.Contains(meshId))
					{
						const auto& rest = meshManager.Handle(meshId)->GetBoneMatrices();
						float restFar = 0.0f;
						for (const auto& matrix : rest)
						{
							restFar = std::max(restFar, glm::length(glm::vec3(matrix[3])));
						}
						farthest += fmt::format(", the rest bones' farthest {:.1f} of {}", restFar, rest.size());
					}
					SPDLOG_LOGGER_INFO(spdlog::get("graphics"), "Held: {} pose's farthest {}", entt::to_integral(held),
					                   farthest);
					const auto range = renderCtx.instancedDrawDescs.find(meshId);
					const bool inRange = range != renderCtx.instancedDrawDescs.end() && row >= range->second.offset &&
					                     row < range->second.offset + range->second.count;
					const bool boned = meshManager.Contains(meshId) && meshManager.Handle(meshId)->IsBoned();
					const bool zSorted = meshManager.Contains(meshId) && meshManager.Handle(meshId)->IsZSorted();
					SPDLOG_LOGGER_INFO(spdlog::get("graphics"),
					                   "Held: {} mesh {} row {} at ({:.1f}, {:.1f}, {:.1f}), axes {:.3f} {:.3f} "
					                   "{:.3f}, w {:.3f} "
					                   "{:.3f} {:.3f}, drawn by the list {}, in view {}, sorted {}, in its mesh's range {}, "
					                   "boned {}, z-sorted {}, "
					                   "palette {}, translucent {}, pose {} bones, its first at ({:.1f}, {:.1f}, {:.1f}), "
					                   "colour ({:.3f}, {:.3f}, "
					                   "{:.3f}, {:.3f})",
					                   entt::to_integral(held), meshId, row, model[3].x, model[3].y, model[3].z,
					                   glm::length(glm::vec3(model[0])), glm::length(glm::vec3(model[1])),
					                   glm::length(glm::vec3(model[2])), model[0].w, model[1].w, model[2].w, rowDrawn(row),
					                   inView, renderCtx.sortedInstances.contains(row), inRange, boned, zSorted,
					                   _paletteDraws.contains(meshId), renderCtx.translucentDrawDescs.contains(meshId),
					                   pose != poses.end() ? bones->size() : 0, bone.x, bone.y, bone.z,
					                   renderCtx.instanceColours[row].x, renderCtx.instanceColours[row].y,
					                   renderCtx.instanceColours[row].z, renderCtx.instanceColours[row].w);
				};
				lookup.Each<const ecs::components::HeldByCreature>([&](entt::entity held, const auto&) { logHeld(held); });
				lookup.Each<const ecs::components::HandDrawPose>([&](entt::entity held, const auto&) { logHeld(held); });
			}
			// The citadel hearts are drawn in a pass of their own, before the water rings and the models (below): each
			// heart with a shell shown over it or a row the object draw list draws. Their rows leave the models' draw
			struct FrameHeart
			{
				const HeartShellDraw* shell {nullptr};
				std::optional<uint32_t> row;
			};
			std::vector<FrameHeart> frameHearts;
			std::vector<heart_shell::PassHeart> passHearts;
			std::vector<uint8_t> withoutHearts;
			if (desc.viewId == graphics::RenderPass::Main && Locator::entitiesRegistry::has_value())
			{
				std::as_const(Locator::entitiesRegistry::value())
				    .Each<const ecs::components::Temple>([&](entt::entity heart, const ecs::components::Temple& temple) {
					    FrameHeart frameHeart;
					    if (const auto shell = std::ranges::find(_frameHeartShells, heart, &HeartShellDraw::heart);
					        shell != _frameHeartShells.end())
					    {
						    frameHeart.shell = &*shell;
					    }
					    if (const auto placed = renderCtx.entityInstances.find(heart);
					        placed != renderCtx.entityInstances.end() &&
					        placed->second.index < renderCtx.instanceUniforms.size() && rowDrawn(placed->second.index))
					    {
						    frameHeart.row = placed->second.index;
					    }
					    if (frameHeart.shell == nullptr && !frameHeart.row.has_value())
					    {
						    return;
					    }
					    frameHearts.push_back(frameHeart);
					    passHearts.push_back({.creationStamp = temple.creationStamp,
					                          .shell = frameHeart.shell != nullptr,
					                          .model = frameHeart.row.has_value()});
				    });
				if (std::ranges::any_of(frameHearts, [](const FrameHeart& heart) { return heart.row.has_value(); }))
				{
					withoutHearts.resize(renderCtx.instanceUniforms.size());
					for (uint32_t row = 0; row < withoutHearts.size(); ++row)
					{
						withoutHearts[row] = rowDrawn(row) ? 1 : 0;
					}
					for (const auto& heart : frameHearts)
					{
						if (heart.row.has_value())
						{
							withoutHearts[*heart.row] = 0;
						}
					}
					rowMask = withoutHearts;
				}
			}
			profiler.End(Profiler::Stage::ModelsRowsSetup);
			// a row's culling box: its own (std) mesh's where a finer one is drawn (components::DetailMesh), as the
			// original culls by the object's own mesh
			const auto ownBox = [&renderCtx, &meshManager](uint32_t row, entt::id_type drawn,
			                                               const AxisAlignedBoundingBox& box) {
				const auto own = row < renderCtx.rowOwnMesh.size() ? renderCtx.rowOwnMesh[row] : entt::id_type {0};
				return own == 0 || own == drawn || !meshManager.Contains(own) ? box : meshManager.Handle(own)->GetBoundingBox();
			};

			// The posed villagers and animals of a mesh are drawn in one instanced draw, each instance's bones read from the
			// frame's bone palette (graphics::bone_palette), wherever that leaves the same pixels as drawing them one by
			// one below: a mesh drawn at once (not queued), neither the hand nor a creature, not morphing with the land,
			// every primitive of which draws in any order (bone_palette::DrawsInAnyOrder: tested against and writing the
			// depth, not blended), and none of whose instances in view gets a shadow over it or a read-out row, which go
			// right after their object's own draw. They are the same instances, culled the same way, with the same bones
			// (their pose, else the mesh's), and the same rows but for the first bone in a w no shader reads otherwise.
			// The main view only, the one view that draws the objects: the palette is uploaded once a frame. A mesh with
			// fewer than two instances in view is drawn as before, and everything is without RGBA32F vertex fetch.
			constexpr uint16_t k_PaletteStride = sizeof(glm::mat4) + sizeof(glm::vec4);
			const auto paletteDrawn = [&]() {
				static const bool s_vertexFetch =
				    (bgfx::getCaps()->formats[bgfx::TextureFormat::RGBA32F] & BGFX_CAPS_FORMAT_TEXTURE_VERTEX) != 0;
				return s_vertexFetch && desc.viewId == graphics::RenderPass::Main;
			};
			// one mesh's palette draw of the rows `drawnRow` keeps, into `draws`, its bones appended to the palette's texels
			const auto planPaletteOf = [&](entt::id_type meshId, const RenderContext::InstancedDrawDesc& placers,
			                               const auto& drawnRow, auto& draws) {
				constexpr uint16_t k_Stride = k_PaletteStride;
				const auto viewProjection = desc.camera->GetViewProjectionMatrix();
				std::vector<uint32_t> rows;
				if (meshId == ecs::components::Hand::k_MeshId || placers.morphWithTerrain || !meshManager.Contains(meshId))
				{
					return;
				}
				// a mod's model drawn in place of the range's mesh, as the other ways draw it (no mods, the range's own)
				const auto replacement =
				    Locator::modScripts::has_value() ? Locator::modScripts::value().DrawnMesh(meshId) : std::nullopt;
				const auto mesh = meshManager.Handle(mesh_detail::RangeMeshOf(
				    meshId, replacement, replacement.has_value() && meshManager.Contains(*replacement)));
				if (!mesh->IsBoned() || (sortBlended && mesh->IsZSorted()) ||
				    !ecs::HasPose(poses, placers.offset, placers.count) || HasCreature(placers.offset, placers.count) ||
				    !DrawnInAnyOrder(*mesh, submitDesc))
				{
					return;
				}
				const auto box = mesh->GetBoundingBox();
				rows.clear();
				bool oneByOne = false;
				for (uint32_t i = 0; i < placers.count && !oneByOne; ++i)
				{
					const auto row = placers.offset + i;
					if (cutAbove.contains(row) || !drawnRow(row) ||
					    !BoxInView(viewProjection, ownBox(row, meshId, box), renderCtx.instanceUniforms[row]))
					{
						continue;
					}
					oneByOne = _shadowReceivers.contains(row) || knockRowOfInstance.contains(row);
					rows.push_back(row);
				}
				const auto count = static_cast<uint32_t>(rows.size());
				if (oneByOne || count < 2 || bgfx::getAvailInstanceDataBuffer(count, k_Stride) < count)
				{
					return;
				}
				// the rows by the mesh each is drawn as (the distance bands' std or low mesh, else the range's), in the order
				// of their first rows; with no bands, one draw of the range's mesh
				std::vector<std::pair<entt::id_type, std::vector<uint32_t>>> byMesh;
				for (const auto row : rows)
				{
					// 0 for the range's own (or its replacement)
					const auto drawnId =
					    row < _rowDetail.size() && _rowDetail[row].mesh != 0 && meshManager.Contains(_rowDetail[row].mesh)
					        ? _rowDetail[row].mesh
					        : entt::id_type {0};
					auto group = std::ranges::find(byMesh, drawnId, &decltype(byMesh)::value_type::first);
					if (group == byMesh.end())
					{
						group = byMesh.insert(byMesh.end(), {drawnId, {}});
					}
					group->second.push_back(row);
				}
				auto& meshDraws = draws[meshId];
				for (const auto& [drawnId, groupRows] : byMesh)
				{
					const auto drawnMesh = drawnId == 0 ? mesh : meshManager.Handle(drawnId);
					const auto groupCount = static_cast<uint32_t>(groupRows.size());
					bgfx::InstanceDataBuffer instances;
					bgfx::allocInstanceDataBuffer(&instances, groupCount, k_Stride);
					for (uint32_t i = 0; i < groupCount; ++i)
					{
						const auto row = groupRows[i];
						const glm::mat4* bones = drawnMesh->GetBoneMatrices().data();
						auto boneCount = static_cast<uint8_t>(drawnMesh->GetBoneMatrices().size());
						ecs::UsePose(poses, row, *drawnMesh, bones, boneCount);
						auto model = renderCtx.instanceUniforms[row];
						bone_palette::SetFirstBone(model, bone_palette::Append(_paletteTexels, std::span(bones, boneCount)));
						std::memcpy(instances.data + (i * k_Stride), &model, sizeof(glm::mat4));
						std::memcpy(instances.data + (i * k_Stride) + sizeof(glm::mat4), &renderCtx.instanceColours[row],
						            sizeof(glm::vec4));
					}
					meshDraws.emplace_back(drawnId, instances);
				}
			};
			// the palette's texels into its texture, grown as needed: false when it cannot hold them
			const auto uploadPalette = [&]() {
				// a texture as tall as the bones need, grown by doubling; every mesh drawn one by one if it can't be
				const auto rowsNeeded = bone_palette::RowsFor(_paletteTexels.size());
				const uint32_t maxRows = bgfx::getCaps()->limits.maxTextureSize;
				if (rowsNeeded > maxRows)
				{
					return false;
				}
				if (!_bonePalette || _bonePalette->GetResolution().y < rowsNeeded)
				{
					uint32_t height = 1;
					while (height < rowsNeeded)
					{
						height *= 2;
					}
					_bonePalette = std::make_unique<Texture2D>("BonePalette");
					_bonePalette->Create(bone_palette::k_Width, static_cast<uint16_t>(std::min(height, maxRows)), 1,
					                     TextureFormat::RGBA32F, Wrapping::ClampEdge, Filter::Nearest, nullptr);
				}
				_paletteTexels.resize(static_cast<size_t>(rowsNeeded) * bone_palette::k_Width, glm::vec4(0.0f));
				_bonePalette->UpdateRegion({0, 0}, {bone_palette::k_Width, rowsNeeded}, _paletteTexels.data(),
				                           static_cast<uint32_t>(_paletteTexels.size() * sizeof(glm::vec4)));
				return true;
			};
			const auto planPaletteDraws = [&]() {
				_paletteDraws.clear();
				_paletteTexels.clear();
				if (!paletteDrawn())
				{
					return;
				}
				for (const auto& [meshId, placers] : renderCtx.instancedDrawDescs)
				{
					planPaletteOf(meshId, placers, rowDrawn, _paletteDraws);
				}
				if (!_paletteDraws.empty() && !uploadPalette())
				{
					_paletteDraws.clear();
				}
			};

			// Instance meshes, one range of a mesh at a time: forceQueued for the held objects' (sortedOpaqueDrawDescs)
			// The main view's ranges drawn in the list's order: a range's drawn rows put in the order the object draw list
			// draws their objects (list_order_runs) and copied in that order for the draw, where the range's own order is
			// not that one; one batch for them all (a burning tree's forced ALPHAREF a batch of its own). False: drawn
			// as the range's runs (already in that order, or no room for the copy)
			const bool listOrdered = desc.viewId == graphics::RenderPass::Main;
			const auto drawInListOrder = [&](const std::vector<graphics::instance_runs::Run>& runs, const auto& runMesh) {
				const auto start = std::chrono::steady_clock::now();
				auto& rows = _listOrderRows;
				graphics::list_order_runs::InDrawOrder(runs, keysOf(), rows);
				if (graphics::list_order_runs::InRowOrder(rows))
				{
					return false;
				}
				constexpr uint16_t k_Stride = sizeof(glm::mat4) + sizeof(glm::vec4);
				const auto total = static_cast<uint32_t>(rows.size());
				if (bgfx::getAvailInstanceDataBuffer(total, k_Stride) < total)
				{
					profiler.CountListOrdered(0, 0, 0, true);
					return false;
				}
				const auto groups = graphics::list_order_runs::Groups(rows, renderCtx.forcedAlphaRefs);
				auto& copies = _listOrderCopies;
				copies.resize(groups.size());
				for (size_t g = 0; g < groups.size(); ++g)
				{
					bgfx::allocInstanceDataBuffer(&copies[g], groups[g].count, k_Stride);
					for (uint32_t i = 0; i < groups[g].count; ++i)
					{
						const auto row = rows[groups[g].first + i];
						std::memcpy(copies[g].data + (i * k_Stride), &renderCtx.instanceUniforms[row], sizeof(glm::mat4));
						std::memcpy(copies[g].data + (i * k_Stride) + sizeof(glm::mat4), &renderCtx.instanceColours[row],
						            sizeof(glm::vec4));
					}
				}
				const auto nanos =
				    std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start);
				for (size_t g = 0; g < groups.size(); ++g)
				{
					submitDesc.transientInstance = &copies[g];
					submitDesc.forcedAlphaRef = groups[g].forcedAlphaRef;
					DrawMesh(runMesh, submitDesc, std::numeric_limits<uint8_t>::max());
				}
				submitDesc.transientInstance = nullptr;
				submitDesc.forcedAlphaRef = std::nullopt;
				profiler.CountListOrdered(total, groups.size(), static_cast<uint64_t>(nanos.count()), false);
				return true;
			};
			const auto drawRangeOnOneMap = [&](entt::id_type meshId, const auto& placers, bool forceQueued) {
				if (!meshManager.Contains(meshId)) // (openblack guard) a mesh that did not load; never in the original
				{
					return;
				}
				// a mod's model drawn in place of the base mesh, the game logic keeping the base's (no mods, none)
				const auto replacement =
				    Locator::modScripts::has_value() ? Locator::modScripts::value().DrawnMesh(meshId) : std::nullopt;
				auto mesh = meshManager.Handle(mesh_detail::RangeMeshOf(
				    meshId, replacement, replacement.has_value() && meshManager.Contains(*replacement)));
				// a SuperVillager's HD body and its eyes are drawn with the light at the default sun
				// (SuperVillagerFrame::litByDefaultSun), not the frame's light
				std::optional<model_light::ScopedLight> superVillagerSun;
				if (desc.superVillagers.litByDefaultSun.contains(meshId))
				{
					superVillagerSun.emplace(model_light::k_DefaultSun);
				}

				submitDesc.instanceDesc =
				    std::make_unique<graphics::InstanceDesc>(renderCtx.instanceUniformBuffer, placers.offset, placers.count);
				setMatrices(meshId, *mesh);
				submitDesc.isSky = false;
				submitDesc.lightBoost = graphics::submesh_draw::LightBoost(meshId, ecs::components::Hand::k_MeshId);
				submitDesc.posedLight = graphics::submesh_draw::PosedLight(meshId, ecs::components::Hand::k_MeshId) &&
				                        (!Locator::config::has_value() || Locator::config::value().handTakesPosedLight);
				submitDesc.noHaze = meshId == ecs::components::Hand::k_MeshId;
				// the hand takes its land light at its own place, which its rows on the GPU no longer carry: where its first
				// bone is drawn, as the original's hand object is drawn with the matrix of the posed hand's first bone
				const bool isHand = meshId == ecs::components::Hand::k_MeshId;
				const auto handBonePlace = isHand ? HandFirstBonePlace() : std::nullopt;
				submitDesc.landLightOrigin =
				    land_light::LandLightOrigin(renderCtx.instanceUniforms[placers.offset], isHand, handBonePlace);
				// (readout) OPENBLACK_HAND_TRACE: once a second, the land light the hand takes at its place, before its x1.5
				if (meshId == ecs::components::Hand::k_MeshId && debug_env::HandTrace() &&
				    desc.viewId == graphics::RenderPass::Main)
				{
					static uint32_t handLightTraces = 0;
					if (handLightTraces++ % 60 == 0)
					{
						const glm::vec3 at(submitDesc.landLightOrigin);
						const auto sample = land_light::At(land_light::CurrentTable(), glm::vec2(at.x, at.z));
						// the fifth column: tint, colour, specular and window fields as argb_colour packs them (specular: y)
						const glm::vec4 row = placers.offset < renderCtx.instanceColours.size()
						                          ? renderCtx.instanceColours[placers.offset]
						                          : glm::vec4(-1.0f);
						SPDLOG_LOGGER_INFO(
						    spdlog::get("graphics"),
						    "Hand light: at ({:.2f}, {:.2f}, {:.2f}) the land light {:#010x}, its specular {:#010x}, "
						    "the boost {:.2f}, the land light mode {}, no haze {}, its row's colour fields ({:.0f}, {:.0f}, "
						    "{:.0f}, {:.0f})",
						    at.x, at.y, at.z, sample.diffuse, sample.specular, submitDesc.lightBoost,
						    static_cast<int>(submitDesc.landLightMode), submitDesc.noHaze, row.x, row.y, row.z, row.w);
					}
				}
				// the mirrored hand keeps its own faces towards the camera, as the original's turned triangles do
				submitDesc.trianglesTurnedRound = graphics::submesh_draw::TrianglesTurnedRound(
				    meshId, ecs::components::Hand::k_MeshId,
				    glm::determinant(glm::mat3(renderCtx.instanceUniforms[placers.offset])));
				// the snow lying under the world's objects shows on them in the main view, not on the hand
				submitDesc.snow = desc.viewId == graphics::RenderPass::Main && meshId != ecs::components::Hand::k_MeshId;
				ApplyEnvironmentMap(renderCtx, meshId, desc.viewId, submitDesc);
				submitDesc.morphWithTerrain = placers.morphWithTerrain;
				submitDesc.program = land_morph::ObjectProgram(*_shaderManager, submitDesc.morphWithTerrain);
				submitDesc.blendFilter = 0;

				// the hand always queues the whole hand (no test); any other model whole by its mesh's flag 0x200. In the main
				// view a queued one is drawn only from the queue, opaque primitives included; the others at once with their
				// blended primitives
				const bool hand = meshId == ecs::components::Hand::k_MeshId;
				// and a held object by its Z-sort flag (components::NeedsSorting, the range drawn with forceQueued)
				const bool queued = sortBlended && (forceQueued || hand || mesh->IsZSorted());
				// TODO(bwrsandman): choose the correct LOD
				// a creature too, posed or not: its body is drawn with its own shape and skins
				const auto palette = forceQueued ? _paletteDraws.end() : _paletteDraws.find(meshId);
				for (const auto row : heldDrawRows)
				{
					if (row >= placers.offset && row < placers.offset + placers.count)
					{
						const bool posed = mesh->IsBoned() && (ecs::HasPose(poses, placers.offset, placers.count) ||
						                                       HasCreature(placers.offset, placers.count));
						SPDLOG_LOGGER_INFO(
						    spdlog::get("graphics"),
						    "Held draw: view {} row {} of mesh {} (rows {} to {}), queued {}, by the palette {}, "
						    "one by one {}",
						    static_cast<int>(desc.viewId), row, meshId, placers.offset, placers.offset + placers.count - 1,
						    queued, palette != _paletteDraws.end(), !queued && palette == _paletteDraws.end() && posed);
					}
				}
				if (!queued && palette != _paletteDraws.end())
				{
					// the posed instances in view all at once, each with its own bones from the bone palette: the same
					// pixels as one draw each (planPaletteDraws)
					static const auto k_Identity = glm::mat4(1.0f);
					submitDesc.modelMatrices = &k_Identity;
					submitDesc.matrixCount = 1;
					submitDesc.bonePalette = _bonePalette.get();
					// each mesh the rows are drawn as, the range's own first (0: its own, or the mod's model in its place; the
					// distance bands' std and low meshes, and a replaced model's original far off, after)
					for (const auto& [drawnId, instances] : palette->second)
					{
						submitDesc.transientInstance = &instances;
						DrawMesh(drawnId == 0 ? *mesh : *meshManager.Handle(drawnId), submitDesc,
						         std::numeric_limits<uint8_t>::max());
					}
					submitDesc.transientInstance = nullptr;
					submitDesc.bonePalette = nullptr;
				}
				else if (!queued && mesh->IsBoned() &&
				         (ecs::HasPose(poses, placers.offset, placers.count) || HasCreature(placers.offset, placers.count)))
				{
					// animated (ecs/Animations.h): each instance on its own, with its pose. Only the ones in the view: every
					// draw copies the bones into the backend's per-frame uniform buffer (see vs_object.sc)
					const auto viewProjection = desc.camera->GetViewProjectionMatrix();
					const auto box = mesh->GetBoundingBox();
					for (uint32_t i = 0; i < placers.count; ++i)
					{
						const auto& model = renderCtx.instanceUniforms[placers.offset + i];
						if (cutAbove.contains(placers.offset + i) || !rowDrawn(placers.offset + i))
						{
							continue;
						}
						if (!BoxInView(viewProjection, ownBox(placers.offset + i, meshId, box), model))
						{
							continue;
						}
						submitDesc.instanceDesc =
						    std::make_unique<graphics::InstanceDesc>(renderCtx.instanceUniformBuffer, placers.offset + i, 1);
						// the mesh its distance band draws it as: its std or low mesh further off, else the range's
						const auto bandMesh = placers.offset + i < _rowDetail.size() ? _rowDetail[placers.offset + i].mesh : 0;
						const auto drawnMesh =
						    bandMesh != 0 && meshManager.Contains(bandMesh) ? meshManager.Handle(bandMesh) : mesh;
						setMatrices(meshId, *drawnMesh);
						ecs::UsePose(poses, placers.offset + i, *drawnMesh, submitDesc.modelMatrices, submitDesc.matrixCount);
						if (heldDrawRows.contains(placers.offset + i))
						{
							// the first matrix as the vertex shader reads it, and where the instance's own matrix puts it
							const auto& instance = renderCtx.instanceUniforms[placers.offset + i];
							const glm::vec3 local =
							    submitDesc.matrixCount > 0 ? glm::vec3(submitDesc.modelMatrices[0][3]) : glm::vec3(0.0f);
							const glm::vec3 world = glm::vec3(instance * glm::vec4(local, 1.0f));
							SPDLOG_LOGGER_INFO(spdlog::get("graphics"),
							                   "Held draw: view {} row {} drawn one by one as a creature's body {}, {} "
							                   "matrices, the first's own place ({:.1f}, {:.1f}, {:.1f}), in the world "
							                   "({:.1f}, {:.1f}, {:.1f}), the instance at ({:.1f}, {:.1f}, {:.1f})",
							                   static_cast<int>(desc.viewId), placers.offset + i,
							                   creature_draw::Find(_frameCreatures, placers.offset + i) != nullptr,
							                   submitDesc.matrixCount, local.x, local.y, local.z, world.x, world.y, world.z,
							                   instance[3].x, instance[3].y, instance[3].z);
						}
						const auto* creature = creature_draw::Find(_frameCreatures, placers.offset + i);
						const auto* bodyProgram = submitDesc.program;
						if (creature != nullptr)
						{
							UseCreatureBody(*creature, submitDesc);
							// as its fizz leaves it: through the static while it fizzes out of sight or back in
							DrawCreatureBody(*mesh, submitDesc, *creature, desc.clock.frameGameMs);
						}
						else
						{
							DrawMesh(*drawnMesh, submitDesc, std::numeric_limits<uint8_t>::max());
						}
						if (creature != nullptr)
						{
							submitDesc.program = bodyProgram;
							submitDesc.morphTargets = nullptr;
							submitDesc.paintedSkins = entt::null;
						}
						// drawn at once: the shadows over it right after, the tail of its Draw; a queued one gets them in its
						// Z object
						DrawShadowsOnObject(desc.viewId, placers.offset + i, submitDesc.modelMatrices, submitDesc.matrixCount);
						if (creature != nullptr)
						{
							DrawCreatureParts(desc.viewId, *desc.camera, renderCtx, *creature);
						}
						drawKnockRow(placers.offset + i);
					}
				}
				else if (!queued)
				{
					// one batch per run of the rows the object draw list draws; a whole range is drawn with the instance
					// rows set above
					const auto drawRuns = [&](const std::vector<graphics::instance_runs::Run>& runs,
					                          const decltype(mesh)& runMesh) {
						// the main view draws the rows in the order the object draw list draws their objects, as the
						// original draws each in its turn: overlapping trees blend their leaves' edges in that order
						if (listOrdered && meshId != ecs::components::Hand::k_MeshId && drawInListOrder(runs, *runMesh))
						{
							return;
						}
						for (const auto& run : runs)
						{
							// a burning tree's own ALPHAREF (RenderContext::forcedAlphaRefs) is drawn on its own
							for (const auto& part : graphics::instance_runs::Split(run, renderCtx.forcedAlphaRefs))
							{
								if (part.offset != placers.offset || part.count != placers.count)
								{
									submitDesc.instanceDesc = std::make_unique<graphics::InstanceDesc>(
									    renderCtx.instanceUniformBuffer, part.offset, part.count);
								}
								submitDesc.forcedAlphaRef = part.forcedAlphaRef;
								DrawMesh(*runMesh, submitDesc, std::numeric_limits<uint8_t>::max());
							}
							submitDesc.forcedAlphaRef = std::nullopt;
						}
					};
					const auto detailOf = [this](uint32_t row) {
						return row < _rowDetail.size() ? _rowDetail[row] : RowDetail {};
					};
					// one look over the rows: whether any is banded, and the levels and the paper the bands give its rows
					// (a level no row of the range has makes no run, a range with no paper row draws no card)
					bool banded = false;
					uint8_t rowLevels = 0;
					bool anyPaper = false;
					if (!_rowDetail.empty())
					{
						for (uint32_t row = placers.offset; row < placers.offset + placers.count; ++row)
						{
							const auto detail = detailOf(row);
							banded = banded || detail.levelBit != 1 || detail.farOriginal;
							rowLevels = static_cast<uint8_t>(rowLevels | detail.levelBit);
							anyPaper = anyPaper || detail.paper;
						}
					}
					if (!banded)
					{
						drawRuns(graphics::instance_runs::Runs(rowMask, placers.offset, placers.count), mesh);
					}
					else
					{
						// the distance bands: the rows of each level of detail with that level's parts, then the paper ones
						for (const uint8_t levelBit : {mesh_detail::LevelBit(mesh_detail::Mesh::High),
						                               mesh_detail::LevelBit(mesh_detail::Mesh::Standard),
						                               mesh_detail::LevelBit(mesh_detail::Mesh::Low)})
						{
							submitDesc.levelBit = levelBit;
							submitDesc.instanceDesc = std::make_unique<graphics::InstanceDesc>(renderCtx.instanceUniformBuffer,
							                                                                   placers.offset, placers.count);
							if ((rowLevels & levelBit) == 0)
							{
								continue;
							}
							drawRuns(graphics::instance_runs::RunsOf(
							             placers.offset, placers.count,
							             [&](uint32_t row) {
								             const auto detail = detailOf(row);
								             return rowDrawn(row) &&
								                    mesh_detail::RowInRun(detail.levelBit, detail.paper,
								                                          detail.farOriginal ? detail.mesh : 0, levelBit, 0);
							             }),
							         mesh);
						}
						// the rows drawn as another mesh than the range's (a replaced model's original far off), each such
						// mesh's runs of each level in turn, in the rows' order
						std::vector<entt::id_type> others;
						for (uint32_t row = placers.offset; row < placers.offset + placers.count; ++row)
						{
							if (const auto other = detailOf(row).farOriginal ? detailOf(row).mesh : 0;
							    other != 0 && std::ranges::find(others, other) == others.end() && meshManager.Contains(other))
							{
								others.push_back(other);
							}
						}
						for (const auto other : others)
						{
							const auto otherMesh = meshManager.Handle(other);
							for (const uint8_t levelBit : {mesh_detail::LevelBit(mesh_detail::Mesh::High),
							                               mesh_detail::LevelBit(mesh_detail::Mesh::Standard),
							                               mesh_detail::LevelBit(mesh_detail::Mesh::Low)})
							{
								submitDesc.levelBit = levelBit;
								submitDesc.instanceDesc = std::make_unique<graphics::InstanceDesc>(
								    renderCtx.instanceUniformBuffer, placers.offset, placers.count);
								drawRuns(graphics::instance_runs::RunsOf(placers.offset, placers.count,
								                                         [&](uint32_t row) {
									                                         const auto detail = detailOf(row);
									                                         return rowDrawn(row) &&
									                                                mesh_detail::RowInRun(
									                                                    detail.levelBit, detail.paper,
									                                                    detail.farOriginal ? detail.mesh : 0,
									                                                    levelBit, other);
								                                         }),
								         otherMesh);
							}
						}
						if (anyPaper)
						{
							DrawPaperRows(*mesh, submitDesc, placers.offset, placers.count, rowDrawn);
						}
						submitDesc.levelBit = mesh_detail::LevelBit(mesh_detail::Mesh::High);
						submitDesc.instanceDesc = std::make_unique<graphics::InstanceDesc>(renderCtx.instanceUniformBuffer,
						                                                                   placers.offset, placers.count);
					}
					// the shadows over an object are the tail of its Draw: none over one the list leaves out
					for (uint32_t i = 0; i < placers.count; ++i)
					{
						if (!rowDrawn(placers.offset + i))
						{
							continue;
						}
						// the parts of its model its status adds (a graveyard's graves), drawn as part of its own draw
						if (const auto status = renderCtx.objectStatuses.find(placers.offset + i);
						    status != renderCtx.objectStatuses.end() && Locator::config::value().drawGraves)
						{
							submitDesc.instanceDesc = std::make_unique<graphics::InstanceDesc>(renderCtx.instanceUniformBuffer,
							                                                                   placers.offset + i, 1);
							submitDesc.statusParts = status->second;
							DrawMesh(*mesh, submitDesc, std::numeric_limits<uint8_t>::max());
							submitDesc.statusParts.reset();
						}
						// a frozen look's ice over it (the freeze phial's), drawn right after it as part of its own draw
						if (const auto frozen = renderCtx.frozenLooks.find(placers.offset + i);
						    frozen != renderCtx.frozenLooks.end())
						{
							submitDesc.instanceDesc = std::make_unique<graphics::InstanceDesc>(renderCtx.instanceUniformBuffer,
							                                                                   placers.offset + i, 1);
							DrawFrozenSheen(*mesh, submitDesc, frozen->second.amount, frozen->second.colour);
						}
						DrawShadowsOnObject(desc.viewId, placers.offset + i, submitDesc.modelMatrices, submitDesc.matrixCount);
						// then the end of its Draw: the read-out's row over it
						drawKnockRow(placers.offset + i);
					}
				}
				if (queued)
				{
					// a model takes its Z object only after the game's region test of its mesh's box, as its AddDrawing
					// returns first for one off the screen, so it spends no slot of the queue's cap; without a window the
					// planes' sphere test. The hand's own draw has no such test
					const auto viewProjection = desc.camera->GetViewProjectionMatrix();
					const auto modelView = Locator::windowing::has_value()
					                           ? std::optional(field_of_view::ViewOf(billboard::CameraFrame::From(*desc.camera),
					                                                                 desc.camera->GetHorizontalFieldOfView(),
					                                                                 Locator::windowing::value().GetSize()))
					                           : std::nullopt;
					const auto box = mesh->GetBoundingBox();
					for (uint32_t i = 0; i < placers.count; ++i)
					{
						if (cutAbove.contains(placers.offset + i) || !rowDrawn(placers.offset + i))
						{
							continue;
						}
						if (const auto model = tree_sway::RowMatrix(renderCtx.instanceUniforms[placers.offset + i], frameLeans);
						    !hand && (modelView.has_value()
						                  ? !BoxOnScreen(*modelView, ownBox(placers.offset + i, meshId, box), model)
						                  : !BoxInView(viewProjection, ownBox(placers.offset + i, meshId, box), model)))
						{
							continue;
						}
						// the object's key (its origin, (x^2 + z^2) + y^2) or, for the hand, the origin of the hand's 3D
						// object, (x^2 + y^2) + z^2. (inferred) that the hand instance's translation is that object's origin
						const auto origin = glm::vec3(renderCtx.instanceUniforms[placers.offset + i][3]);
						const auto order = hand ? zsort::SumOrder::XYZ : zsort::SumOrder::XZY;
						modelArrivals.push_back({.object = {.meshId = meshId,
						                                    .index = placers.offset + i,
						                                    .morphWithTerrain = placers.morphWithTerrain},
						                         .key = zsort::Key(origin, cameraOrigin, order),
						                         .row = placers.offset + i,
						                         .hand = hand,
						                         .held = forceQueued});
						// its Draw goes on at once after it queues the object: the read-out's row over it is not queued
						drawKnockRow(placers.offset + i);
					}
				}
				// the rows the distance bands fade out far off, each on its own with its band's alpha, the global-alpha way
				if (!queued && !_rowDetail.empty())
				{
					const auto ownOptions = submitDesc.options;
					const auto ownTable = submitDesc.table;
					const auto ownAlpha = submitDesc.globalAlpha;
					for (uint32_t i = 0; i < placers.count; ++i)
					{
						const auto row = placers.offset + i;
						if (row >= _rowDetail.size() || !_rowDetail[row].fade.has_value() || cutAbove.contains(row))
						{
							continue;
						}
						if (fadedSegments != nullptr &&
						    (row < fadedSegments->size() ? (*fadedSegments)[row] : lastSegment) != segmentNow)
						{
							continue;
						}
						const auto& band = _rowDetail[row];
						const auto drawn =
						    band.mesh != 0 && meshManager.Contains(band.mesh) ? meshManager.Handle(band.mesh) : mesh;
						setMatrices(meshId, *drawn);
						ecs::UsePose(poses, row, *drawn, submitDesc.modelMatrices, submitDesc.matrixCount);
						submitDesc.options = render_modes::StateOptions {.msaa = true};
						submitDesc.table = render_modes::Table::GlobalAlpha;
						submitDesc.globalAlpha = *band.fade;
						submitDesc.levelBit = band.levelBit;
						if (band.paper)
						{
							DrawPaperRows(*drawn, submitDesc, row, 1, [](uint32_t) { return true; });
						}
						else
						{
							submitDesc.instanceDesc =
							    std::make_unique<graphics::InstanceDesc>(renderCtx.instanceUniformBuffer, row, 1);
							DrawMesh(*drawn, submitDesc, std::numeric_limits<uint8_t>::max());
						}
					}
					submitDesc.options = ownOptions;
					submitDesc.table = ownTable;
					submitDesc.globalAlpha = ownAlpha;
					submitDesc.levelBit = mesh_detail::LevelBit(mesh_detail::Mesh::High);
					submitDesc.instanceDesc = std::make_unique<graphics::InstanceDesc>(renderCtx.instanceUniformBuffer,
					                                                                   placers.offset, placers.count);
				}
				submitDesc.environment = nullptr;
			};
			// A range of morphable rows is drawn a run of rows at a time when its rows melt on different height maps (a
			// snapshot morphable made before a land change keeps the land as it was then), each run on its own map; a
			// range all on the current map is drawn at once, as before
			const auto drawRange = [&](entt::id_type meshId, const auto& placers, bool forceQueued) {
				const auto versionOf = [&renderCtx](uint32_t row) {
					return row < renderCtx.rowHeightMapVersion.size() ? renderCtx.rowHeightMapVersion[row]
					                                                  : RenderContext::k_CurrentHeightMap;
				};
				// a row melted at the place its model was moved off is drawn on its own, with that place
				const auto movedOf = [this](uint32_t row) { return MeltPlaceOfRow(row).has_value(); };
				const bool oneMap = [&]() {
					for (uint32_t i = 0; i < placers.count; ++i)
					{
						if (versionOf(placers.offset + i) != RenderContext::k_CurrentHeightMap || movedOf(placers.offset + i))
						{
							return false;
						}
					}
					return true;
				}();
				if (!placers.morphWithTerrain || oneMap)
				{
					submitDesc.meltPlace = std::nullopt;
					drawRangeOnOneMap(meshId, placers, forceQueued);
					return;
				}
				uint32_t start = 0;
				while (start < placers.count)
				{
					const auto version = versionOf(placers.offset + start);
					uint32_t end = start + 1;
					while (!movedOf(placers.offset + start) && end < placers.count &&
					       versionOf(placers.offset + end) == version && !movedOf(placers.offset + end))
					{
						++end;
					}
					auto run = placers;
					run.offset = placers.offset + start;
					run.count = end - start;
					submitDesc.heightMap = MeltedHeightMap(run.offset);
					submitDesc.meltPlace = MeltPlaceOfRow(run.offset);
					drawRangeOnOneMap(meshId, run, forceQueued);
					start = end;
				}
				submitDesc.heightMap = nullptr;
				submitDesc.meltPlace = std::nullopt;
			};
			// One model instance drawn on its own: from the queue, or a fading one at once (in the main view). The alternate
			// mode table with its alpha byte for a fading object (components::Alpha, in the object colour's alpha), every
			// primitive in its own mode for the others
			const auto drawInstance = [&](const ZObject& instance, RenderPass viewId) {
				auto mesh = meshManager.Handle(instance.meshId);
				// the SuperVillager's default sun, as in the instance loop above
				std::optional<model_light::ScopedLight> superVillagerSun;
				if (desc.superVillagers.litByDefaultSun.contains(instance.meshId))
				{
					superVillagerSun.emplace(model_light::k_DefaultSun);
				}
				submitDesc.viewId = viewId;
				submitDesc.instanceDesc =
				    std::make_unique<graphics::InstanceDesc>(renderCtx.instanceUniformBuffer, instance.index, 1);
				setMatrices(instance.meshId, *mesh);
				ecs::UsePose(poses, instance.index, *mesh, submitDesc.modelMatrices, submitDesc.matrixCount);
				submitDesc.isSky = false;
				submitDesc.lightBoost = graphics::submesh_draw::LightBoost(instance.meshId, ecs::components::Hand::k_MeshId);
				submitDesc.posedLight = graphics::submesh_draw::PosedLight(instance.meshId, ecs::components::Hand::k_MeshId) &&
				                        (!Locator::config::has_value() || Locator::config::value().handTakesPosedLight);
				submitDesc.noHaze = instance.meshId == ecs::components::Hand::k_MeshId;
				// the hand takes its land light at its own place, which its rows on the GPU no longer carry; the one-shot orb
				// at its sort point, where its draw moves it to queue it and to take its land light and haze
				const auto lightPoint = renderCtx.sortPoints.find(instance.index);
				// (readout) OPENBLACK_ORB_TRACE: once a second, the place a drawn instance with a sort point of its own (the
				// one-shot orb) takes its land light and haze from
				static const bool k_OrbLightTrace = std::getenv("OPENBLACK_ORB_TRACE") != nullptr;
				if (k_OrbLightTrace && lightPoint != renderCtx.sortPoints.end())
				{
					static uint32_t orbLightTraces = 0;
					if (orbLightTraces++ % 60 == 0)
					{
						const glm::vec3 placed(renderCtx.instanceUniforms[instance.index][3]);
						SPDLOG_LOGGER_INFO(
						    spdlog::get("graphics"),
						    "Orb light: instance {} takes its land light at its sort point ({:.2f}, {:.2f}, {:.2f}), "
						    "its row at ({:.2f}, {:.2f}, {:.2f})",
						    instance.index, lightPoint->second.x, lightPoint->second.y, lightPoint->second.z, placed.x,
						    placed.y, placed.z);
					}
				}
				submitDesc.landLightOrigin = land_light::LandLightOrigin(
				    renderCtx.instanceUniforms[instance.index], instance.meshId == ecs::components::Hand::k_MeshId,
				    lightPoint != renderCtx.sortPoints.end()             ? std::optional(lightPoint->second)
				    : instance.meshId == ecs::components::Hand::k_MeshId ? HandFirstBonePlace()
				                                                         : std::nullopt);
				// the mirrored hand keeps its own faces towards the camera, as the original's turned triangles do
				submitDesc.trianglesTurnedRound = graphics::submesh_draw::TrianglesTurnedRound(
				    instance.meshId, ecs::components::Hand::k_MeshId,
				    glm::determinant(glm::mat3(renderCtx.instanceUniforms[instance.index])));
				submitDesc.snow =
				    desc.viewId == graphics::RenderPass::Main && instance.meshId != ecs::components::Hand::k_MeshId;
				ApplyEnvironmentMap(renderCtx, instance.meshId, desc.viewId, submitDesc);
				submitDesc.morphWithTerrain = instance.morphWithTerrain;
				submitDesc.heightMap = instance.morphWithTerrain ? MeltedHeightMap(instance.index) : nullptr;
				submitDesc.meltPlace = instance.morphWithTerrain ? MeltPlaceOfRow(instance.index) : std::nullopt;
				submitDesc.program = land_morph::ObjectProgram(*_shaderManager, instance.morphWithTerrain);
				// the whole object (its Draw; the hand's own draw)
				submitDesc.blendFilter = 0;
				submitDesc.options = instance.fading ? render_modes::StateOptions {.msaa = true} : opaqueOptions;
				submitDesc.table = instance.fading ? render_modes::Table::GlobalAlpha : render_modes::Table::Normal;
				submitDesc.globalAlpha = render_modes::AlphaByte(1.0f - renderCtx.instanceUniforms[instance.index][0][3]);
				submitDesc.mode = std::nullopt;
				submitDesc.sea = {};
				// a creature's body, with its own shape and skins, then its hair and eyes
				const auto* creature = creature_draw::Find(_frameCreatures, instance.index);
				if (creature != nullptr)
				{
					UseCreatureBody(*creature, submitDesc);
					DrawCreatureBody(*mesh, submitDesc, *creature, desc.clock.frameGameMs);
				}
				else
				{
					DrawMesh(*mesh, submitDesc, std::numeric_limits<uint8_t>::max());
				}
				// a frozen look's ice over it (the freeze phial's), as part of its own draw
				if (const auto frozen = renderCtx.frozenLooks.find(instance.index); frozen != renderCtx.frozenLooks.end())
				{
					DrawFrozenSheen(*mesh, submitDesc, frozen->second.amount, frozen->second.colour);
				}
				// the tail loop of its Draw: the shadows over it right after it, inside its Z object for a queued one, in the
				// main view for a fading one drawn at once. (inferred) that the hand's mesh draw runs that tail too, so its
				// shadows come before the held object and its effects
				DrawShadowsOnObject(viewId, instance.index, submitDesc.modelMatrices, submitDesc.matrixCount);
				// the glow over a hand holding a miracle after those shadows, inside the hand's own Z object, in the world
				// view only. (inferred) where the original draws it in the frame is not traced
				if (desc.viewId == graphics::RenderPass::Main && instance.meshId == ecs::components::Hand::k_MeshId)
				{
					DrawHandGlow(*mesh, submitDesc, renderCtx, instance.index);
				}
				// a creature's hair and eyes after those shadows, as when it is drawn at once. (approximate) the original
				// draws a queued creature's eyes at once, outside its Z object; a creature's body is never queued today
				if (creature != nullptr)
				{
					submitDesc.morphTargets = nullptr;
					submitDesc.paintedSkins = entt::null;
					DrawCreatureParts(viewId, *desc.camera, renderCtx, *creature);
				}
				submitDesc.environment = nullptr;
				submitDesc.options = opaqueOptions;
				submitDesc.table = render_modes::Table::Normal;
				submitDesc.globalAlpha = 255;
				submitDesc.viewId = desc.viewId;
			};
			// One PSys mesh atom (RenderContext::particleAtoms): the callback of a Sorted atom's Z object and the draw of a
			// Queued / Immediate one inside its effect: drawn as is, or cut by the default plane with DrawCutByPlane
			// (sea_pass::CutAtoms). A translucent one (global alpha or additive) through the alternate mode table, an
			// additive one in mode 13 (UseAdditiveAlpha, Creators/Mesh.h); an opaque one in its materials' own modes
			const auto drawAtom = [&](const RenderContext::ParticleInstance& atom, RenderPass viewId) {
				// fully faded out (alpha 0, kept in [0][3] as 1 - alpha): not drawn, it would still write depth
				if (atom.translucent && renderCtx.instanceUniforms[atom.index][0][3] >= 1.0f)
				{
					return;
				}
				auto mesh = meshManager.Handle(atom.meshId);
				submitDesc.viewId = viewId;
				submitDesc.instanceDesc =
				    std::make_unique<graphics::InstanceDesc>(renderCtx.instanceUniformBuffer, atom.index, 1);
				setMatrices(atom.meshId, *mesh);
				// a ParticleAnimCreator atom has its own pose
				ecs::UsePose(poses, atom.index, *mesh, submitDesc.modelMatrices, submitDesc.matrixCount);
				// an atom's own faces: never the turned triangles a mirrored hand drawn before it left (an object's ghost
				// sits by the hand, and drew with its front faces culled)
				submitDesc.trianglesTurnedRound = graphics::submesh_draw::TrianglesTurnedRound(
				    atom.meshId, ecs::components::Hand::k_MeshId,
				    glm::determinant(glm::mat3(renderCtx.instanceUniforms[atom.index])));
				submitDesc.isSky = false;
				submitDesc.lightBoost = 1.0f;
				submitDesc.posedLight = false;
				submitDesc.noHaze = false;
				// the land's light at its own place, or at another point (the apple barrel's worm at the barrel's)
				submitDesc.landLightOrigin = atom.lightPoint.has_value() ? glm::vec4(*atom.lightPoint, 1.0f) : glm::vec4(0.0f);
				submitDesc.snow = false;
				submitDesc.environment = nullptr;
				submitDesc.morphWithTerrain = false;
				submitDesc.program = land_morph::ObjectProgram(*_shaderManager, false);
				submitDesc.blendFilter = 0;
				submitDesc.options = atom.translucent ? render_modes::StateOptions {.msaa = true} : opaqueOptions;
				submitDesc.table = atom.translucent ? render_modes::Table::GlobalAlpha : render_modes::Table::Normal;
				submitDesc.globalAlpha = render_modes::AlphaByte(1.0f - renderCtx.instanceUniforms[atom.index][0][3]);
				// a mode of its own (an object's ghost, the second draw) for every material, else mode 13 for an additive
				// atom, else the materials' own
				submitDesc.mode = atom.mode ? atom.mode
				                  : atom.translucent && atom.additive
				                      ? std::optional(render_modes::Mode::AlphaTexturedAlphaAdditiveNoZWrite)
				                      : std::nullopt;
				submitDesc.sea = atom.cut ? sea_pass::CutAtoms(viewId) : sea_pass::SeaDraw {};
				// an object's ghost: its passes' own ALPHAREF, depth test and mask texture
				submitDesc.forcedAlphaRef = atom.forcedAlphaRef;
				if (atom.depthEqual)
				{
					submitDesc.options.zFunc = render_modes::ZFunc::Equal;
				}
				const auto& textures = Locator::resources::value().GetTextures();
				submitDesc.textureOverride = atom.texture.has_value() && textures.Contains(*atom.texture)
				                                 ? textures.Handle(*atom.texture).operator->()
				                                 : nullptr;
				DrawMesh(*mesh, submitDesc, std::numeric_limits<uint8_t>::max());
				submitDesc.sea = {};
				submitDesc.options = opaqueOptions;
				submitDesc.table = render_modes::Table::Normal;
				submitDesc.globalAlpha = 255;
				submitDesc.mode = std::nullopt;
				submitDesc.forcedAlphaRef = std::nullopt;
				submitDesc.textureOverride = nullptr;
				submitDesc.viewId = desc.viewId;
			};
			// The blended models drawn at once (neither their mesh nor their object depth sorted) are drawn among the opaque
			// ones as the object list visits them: each after the opaque models the list draws before it and before those
			// it draws after it, which its depth then hides behind it (graphics::object_order). The opaque models are cut
			// into one segment of their ranges per blended model; with none on screen, one segment, the draw as it was.
			// A fizzing creature breaks the draw the same way: its depth pass and blended body are drawn at its place in
			// the list, so a solid thing after it there is hidden where its static wrote its depth, and only one before it
			// shows through its specks. It is drawn on its own at its break, in the opaque draw's way (fizzingRows)
			std::vector<std::pair<object_order::Key, ZObject>> atOnce;
			std::vector<object_order::Key> keys;
			std::vector<uint32_t> fizzingRows;
			profiler.Begin(Profiler::Stage::ModelsRowsBlendedKeys);
			if (sortBlended)
			{
				for (const auto& [meshId, placers] : renderCtx.translucentDrawDescs)
				{
					if (!meshManager.Contains(meshId))
					{
						continue;
					}
					const bool zSorted = meshManager.Handle(meshId)->IsZSorted();
					for (uint32_t i = 0; i < placers.count; ++i)
					{
						const auto row = placers.offset + i;
						// fully faded out (alpha 0, kept in [0][3] as 1 - alpha) or left out by the list: not drawn
						if (renderCtx.instanceUniforms[row][0][3] >= 1.0f || !rowDrawn(row) ||
						    !object_order::DrawnAtOnce(zSorted, renderCtx.sortPoints.contains(row),
						                               renderCtx.sortedInstances.contains(row)))
						{
							continue;
						}
						atOnce.push_back({{},
						                  ZObject {.meshId = meshId,
						                           .index = row,
						                           .morphWithTerrain = placers.morphWithTerrain,
						                           .fading = true}});
					}
				}
				if (!Locator::config::has_value() || Locator::config::value().fizzingCreatureKeepsListOrder)
				{
					for (const auto& body : _frameCreatures)
					{
						if (creature_fizz_look::Fizzing(body.fizz) && body.instance < renderCtx.instanceUniforms.size() &&
						    rowDrawn(body.instance))
						{
							fizzingRows.push_back(body.instance);
							atOnce.push_back({{}, ZObject {.meshId = body.mesh, .index = body.instance}});
						}
					}
				}
				if (!atOnce.empty())
				{
					keys = keysOf();
					for (auto& [key, instance] : atOnce)
					{
						key = keys[instance.index];
					}
					std::ranges::stable_sort(atOnce, {}, &std::pair<object_order::Key, ZObject>::first);
				}
			}
			profiler.End(Profiler::Stage::ModelsRowsBlendedKeys);
			// The physics objects are drawn after the leashes, as the original's physics list is (object_order::Band::
			// AfterLeashes): their rows leave the opaque draw here, for their own pass below. Their depth-sorted blended
			// models stay in the queue (a thrown one-shot orb's bubble), as their draw queues them
			object_order::PhysicsSplit physicsSplit;
			const auto& physicsRows = physicsSplit.physics;
			std::span<const uint8_t> queuedMask;
			profiler.Begin(Profiler::Stage::ModelsRowsPhysics);
			if (desc.viewId == graphics::RenderPass::Main &&
			    (!desc.objectList.physics.empty() || !desc.objectList.sunk.empty()))
			{
				std::vector<object_order::Row> rows;
				rows.reserve(renderCtx.entityRows.size());
				for (const auto& row : renderCtx.entityRows)
				{
					rows.push_back({.index = row.index, .object = row.drawnBy, .step = row.step});
				}
				physicsSplit = object_order::SplitPhysics(rows, rowMask, renderCtx.instanceUniforms.size(),
				                                          desc.objectList.physics, desc.objectList.sunk);
				rowMask = physicsSplit.list;
				// (debug) the View menu's switch off: left out of the queue too, as before
				if (!Locator::config::has_value() || Locator::config::value().queuePhysicsBlended)
				{
					queuedMask = physicsSplit.queued;
				}
			}
			profiler.End(Profiler::Stage::ModelsRowsPhysics);
			// a depth-sorted blended model's row: drawn by the list or by the physics objects' draw
			const auto queuedDrawn = [&rowDrawn, &queuedMask](uint32_t row) {
				return queuedMask.empty() ? rowDrawn(row) : row >= queuedMask.size() || queuedMask[row] != 0;
			};
			const auto drawOpaque = [&]() {
				for (const auto& [meshId, placers] : renderCtx.instancedDrawDescs)
				{
					drawRange(meshId, placers, false);
				}
				for (const auto& [meshId, placers] : renderCtx.sortedOpaqueDrawDescs)
				{
					drawRange(meshId, placers, true);
				}
			};
			// One heart's model in the hearts' pass, drawn as the models' draw would draw it: in its range's way, with the
			// shadows over it and its read-out row after it; a fading one through the alternate mode table, or queued
			const auto drawHeartModel = [&](uint32_t row) {
				const auto within = [row](const auto& descs) {
					return std::ranges::find_if(descs, [row](const auto& range) {
						return row >= range.second.offset && row < range.second.offset + range.second.count;
					});
				};
				if (const auto opaque = within(renderCtx.instancedDrawDescs); opaque != renderCtx.instancedDrawDescs.end())
				{
					drawRange(opaque->first, RenderContext::InstancedDrawDesc(row, 1, opaque->second.morphWithTerrain), false);
					return;
				}
				if (const auto held = within(renderCtx.sortedOpaqueDrawDescs); held != renderCtx.sortedOpaqueDrawDescs.end())
				{
					drawRange(held->first, RenderContext::InstancedDrawDesc(row, 1, held->second.morphWithTerrain), true);
					return;
				}
				const auto fading = within(renderCtx.translucentDrawDescs);
				// fully faded out (alpha 0, kept in [0][3] as 1 - alpha): not drawn, as among the models
				if (fading == renderCtx.translucentDrawDescs.end() || !meshManager.Contains(fading->first) ||
				    renderCtx.instanceUniforms[row][0][3] >= 1.0f)
				{
					return;
				}
				const ZObject instance {
				    .meshId = fading->first, .index = row, .morphWithTerrain = fading->second.morphWithTerrain, .fading = true};
				if (object_order::DrawnAtOnce(meshManager.Handle(fading->first)->IsZSorted(),
				                              renderCtx.sortPoints.contains(row), renderCtx.sortedInstances.contains(row)))
				{
					const auto forced = renderCtx.forcedAlphaRefs.find(row);
					submitDesc.forcedAlphaRef =
					    forced != renderCtx.forcedAlphaRefs.end() ? std::optional<uint8_t>(forced->second) : std::nullopt;
					drawInstance(instance, desc.viewId);
					submitDesc.forcedAlphaRef = std::nullopt;
				}
				else
				{
					const auto point = renderCtx.sortPoints.find(row);
					const auto origin =
					    point != renderCtx.sortPoints.end() ? point->second : glm::vec3(renderCtx.instanceUniforms[row][3]);
					sorted.Submit(instance, zsort::Key(origin, cameraOrigin, zsort::SumOrder::XZY));
				}
				drawKnockRow(row);
			};
			if (desc.viewId == graphics::RenderPass::Main)
			{
				// the citadel hearts' own pass comes before the water rings and the models: the hearts newest first, each
				// one's shell over it as it is destroyed (whether the object draw list reaches the heart, it is off the
				// screen or faded out; RendererParticles.cpp), then its model, so each heart right after its own shell
				// (heart_shell::Pass). The models' own draw leaves the hearts out (withoutHearts, above)
				profiler.Begin(Profiler::Stage::ModelsRowsHeartsAndRings);
				const auto withoutHeartsMask = rowMask;
				rowMask = std::span<const uint8_t> {_objectListRows};
				// (the palette's draws are planned below, for the models' draw; a heart's model is never posed)
				_paletteDraws.clear();
				_paletteTexels.clear();
				for (const auto& draw : heart_shell::Pass(passHearts))
				{
					const auto& heart = frameHearts[draw.heart];
					if (draw.step == heart_shell::PassStep::Shell)
					{
						DrawHeartShell(desc.viewId, *desc.camera, *heart.shell, desc.clock.frameGameMs);
					}
					else
					{
						drawHeartModel(*heart.row);
					}
				}
				rowMask = withoutHeartsMask;
				DrawWaterRings(desc.viewId);
				profiler.End(Profiler::Stage::ModelsRowsHeartsAndRings);
				profiler.Begin(Profiler::Stage::ModelsRowsGroundBlobs);
				DrawGroundBlobs(desc.viewId, desc.superVillagers, desc.objectList,
				                billboard::CameraFrame::From(*desc.camera).clipMatrices);
				profiler.End(Profiler::Stage::ModelsRowsGroundBlobs);
				profiler.Begin(Profiler::Stage::ModelsRowsFarAndNets);
				DrawFarVillagers(desc.viewId, *desc.camera);
				// the nets' part over the water, with the default plane
				DrawFishPlots(desc.viewId, sea_pass::Kept(sea_pass::Mechanism::CutByPlane, sea_pass::k_DefaultPlane));
				profiler.End(Profiler::Stage::ModelsRowsFarAndNets);
			}
			profiler.End(Profiler::Stage::ModelsRows);
			profiler.Begin(Profiler::Stage::ModelsOpaque);
			if (atOnce.empty())
			{
				{
					auto palette = profiler.BeginScoped(Profiler::Stage::ModelsPalette);
					planPaletteDraws();
				}
				drawOpaque();
			}
			else
			{
				// cut into segments, each segment has its own palette draws of the posed instances in it, planned for every
				// segment before any is drawn (the shadows' receivers are read as they are drawn) and uploaded once
				_paletteDraws.clear();
				_paletteTexels.clear();
				std::vector<object_order::Key> blendedKeys;
				blendedKeys.reserve(atOnce.size());
				for (const auto& [key, instance] : atOnce)
				{
					blendedKeys.push_back(key);
				}
				const std::vector<uint8_t> listMask(rowMask.begin(), rowMask.end());
				// Each segment's rows, found in one pass, and the ranges of the opaque draw that hold any of them, in its
				// order: a segment draws only those ranges, as a range with none of its rows draws nothing. A crowd of
				// fading models (a burnt town's dying villagers) makes as many segments, each of which drew every range
				// before. The ranges with a held object's row keep their readout in every segment, and the last segment
				// draws every range, so the draw's state after it is as it was
				const auto rowsBySegment = object_order::RowsBySegment(keys, blendedKeys, listMask, fizzingRows);
				struct OpaqueRange
				{
					entt::id_type meshId;
					const RenderContext::InstancedDrawDesc* placers;
					bool forceQueued;
				};
				std::vector<OpaqueRange> opaqueRanges;
				for (const auto& [meshId, placers] : renderCtx.instancedDrawDescs)
				{
					opaqueRanges.push_back({meshId, &placers, false});
				}
				for (const auto& [meshId, placers] : renderCtx.sortedOpaqueDrawDescs)
				{
					opaqueRanges.push_back({meshId, &placers, true});
				}
				constexpr uint32_t k_NoSegment = std::numeric_limits<uint32_t>::max();
				std::vector<uint32_t> segmentOfRow(keys.size(), k_NoSegment);
				for (size_t segment = 0; segment < rowsBySegment.size(); ++segment)
				{
					for (const auto row : rowsBySegment[segment])
					{
						segmentOfRow[row] = static_cast<uint32_t>(segment);
					}
				}
				// the segment of each row the far-draw thinning fades (its place in the list, as its whole self's); the
				// others' are not looked for
				std::vector<uint32_t> fadedSegmentOfRow(keys.size(), k_NoSegment);
				for (uint32_t row = 0; row < keys.size() && row < _rowDetail.size(); ++row)
				{
					if (_rowDetail[row].fade.has_value())
					{
						fadedSegmentOfRow[row] = static_cast<uint32_t>(object_order::SegmentOf(keys[row], blendedKeys));
					}
				}
				lastSegment = static_cast<uint32_t>(atOnce.size());
				std::vector<std::vector<uint32_t>> rangesOfSegment(rowsBySegment.size());
				std::vector<uint32_t> everySegment;
				for (uint32_t r = 0; r < opaqueRanges.size(); ++r)
				{
					const auto& placers = *opaqueRanges[r].placers;
					const bool held = std::ranges::any_of(heldDrawRows, [&placers](uint32_t row) {
						return row >= placers.offset && row < placers.offset + placers.count;
					});
					// a range past the keys' rows is drawn whole in every segment, as their mask leaves it
					if (held || static_cast<uint64_t>(placers.offset) + placers.count > keys.size())
					{
						everySegment.push_back(r);
						continue;
					}
					for (uint32_t row = placers.offset; row < placers.offset + placers.count; ++row)
					{
						// (a faded row draws its range in its own segment)
						const auto segment = fadedSegmentOfRow[row] != k_NoSegment ? fadedSegmentOfRow[row] : segmentOfRow[row];
						if (segment != k_NoSegment &&
						    (rangesOfSegment[segment].empty() || rangesOfSegment[segment].back() != r))
						{
							rangesOfSegment[segment].push_back(r);
						}
					}
				}
				std::vector<uint8_t> segmentMask(keys.size());
				std::vector<uint32_t> ranges;
				// a segment's ranges, in the opaque draw's order: the last segment every one, the others theirs and the ones
				// of every segment
				const auto rangesOf = [&](size_t segment) {
					ranges.clear();
					if (segment == atOnce.size())
					{
						for (uint32_t r = 0; r < opaqueRanges.size(); ++r)
						{
							ranges.push_back(r);
						}
					}
					else
					{
						std::ranges::merge(rangesOfSegment[segment], everySegment, std::back_inserter(ranges));
					}
				};
				const auto segmentDrawn = [&segmentMask](uint32_t row) {
					return row >= segmentMask.size() || segmentMask[row] != 0;
				};
				std::vector<std::decay_t<decltype(_paletteDraws)>> segmentPalettes(rowsBySegment.size());
				if (paletteDrawn())
				{
					bool anyPalette = false;
					for (size_t segment = 0; segment < rowsBySegment.size(); ++segment)
					{
						for (const auto row : rowsBySegment[segment])
						{
							segmentMask[row] = 1;
						}
						rangesOf(segment);
						for (const auto r : ranges)
						{
							// the palette draws only ranges drawn at once (a held object's range is queued)
							if (!opaqueRanges[r].forceQueued)
							{
								planPaletteOf(opaqueRanges[r].meshId, *opaqueRanges[r].placers, segmentDrawn,
								              segmentPalettes[segment]);
							}
						}
						anyPalette = anyPalette || !segmentPalettes[segment].empty();
						for (const auto row : rowsBySegment[segment])
						{
							segmentMask[row] = 0;
						}
					}
					if (anyPalette && !uploadPalette())
					{
						for (auto& palette : segmentPalettes)
						{
							palette.clear();
						}
					}
				}
				for (size_t segment = 0; segment <= atOnce.size(); ++segment)
				{
					for (const auto row : rowsBySegment[segment])
					{
						segmentMask[row] = 1;
					}
					const auto before = rowMask;
					rowMask = segmentMask;
					_paletteDraws.swap(segmentPalettes[segment]);
					rangesOf(segment);
					fadedSegments = &fadedSegmentOfRow;
					segmentNow = static_cast<uint32_t>(segment);
					for (const auto r : ranges)
					{
						drawRange(opaqueRanges[r].meshId, *opaqueRanges[r].placers, opaqueRanges[r].forceQueued);
					}
					fadedSegments = nullptr;
					_paletteDraws.clear();
					rowMask = before;
					for (const auto row : rowsBySegment[segment])
					{
						segmentMask[row] = 0;
					}
					// the sharks' parts above the water that fall in this segment, each with the shadows over it, as the
					// original's walkers are drawn at their place in the list's tail
					if (desc.viewId == graphics::RenderPass::Main && !cutDrawn.empty())
					{
						std::unordered_set<uint32_t> cutHere;
						for (const auto row : cutDrawn)
						{
							if (row < keys.size() && object_order::SegmentOf(keys[row], blendedKeys) == segment)
							{
								cutHere.insert(row);
							}
						}
						if (!cutHere.empty())
						{
							DrawCutAboveWater(desc.viewId, cutHere);
							DrawShadowsOnCutObjects(desc.viewId, cutHere);
						}
					}
					if (segment < atOnce.size() &&
					    std::ranges::find(fizzingRows, atOnce[segment].second.index) != fizzingRows.end())
					{
						// a fizzing creature, alone, as the opaque draw draws it
						std::vector<uint8_t> ownMask(renderCtx.instanceUniforms.size());
						ownMask[atOnce[segment].second.index] = 1;
						const auto fizzBefore = rowMask;
						rowMask = ownMask;
						drawOpaque();
						rowMask = fizzBefore;
					}
					else if (segment < atOnce.size())
					{
						// through the alternate mode table, then the end of its draw: the read-out's row over it
						// a burning tree with its forced ALPHAREF, which only a draw at once sees (a queued one is drawn after
						// the tree has put the override back)
						const auto forced = renderCtx.forcedAlphaRefs.find(atOnce[segment].second.index);
						submitDesc.forcedAlphaRef =
						    forced != renderCtx.forcedAlphaRefs.end() ? std::optional<uint8_t>(forced->second) : std::nullopt;
						drawInstance(atOnce[segment].second, desc.viewId);
						submitDesc.forcedAlphaRef = std::nullopt;
						drawKnockRow(atOnce[segment].second.index);
					}
				}
			}
			profiler.End(Profiler::Stage::ModelsOpaque);
			if (listOrdered)
			{
				profiler.CountListOrderedFrame();
			}
			profiler.Begin(Profiler::Stage::ModelsBlended);
			// the sharks' parts above the water, in the normal object list, and the shadows over them (RendererShadows.cpp):
			// with no blended model drawn at once, after the opaque ones; otherwise in their segment, above
			if (desc.viewId == graphics::RenderPass::Main && atOnce.empty())
			{
				DrawCutAboveWater(desc.viewId);
				DrawShadowsOnCutObjects(desc.viewId, cutDrawn);
			}
			// The physical shields' domes that go to the queue are drawn by their spells, which the original queues after
			// the particle effects (and the fireflies), the mists and the chimney smoke of the frame, not with the models:
			// they are kept here and submitted after them (below), so that a dome and an effect at the same key keep the
			// original's order, the effect first
			// (each row with its shield's serial: the spells draw the shields from their list's head, the newest first)
			std::unordered_map<uint32_t, uint32_t> domeRows;
			shield_domes::HeldDomes<ZObject> queuedDomes;
			// every physical shield's serial and effect, for the spells' draw of the shields (below)
			std::vector<std::pair<uint32_t, uint32_t>> physicalShields;
			if (sortBlended)
			{
				std::as_const(Locator::entitiesRegistry::value())
				    .Each<const ecs::components::MagicShield>([&domeRows, &renderCtx,
				                                               &physicalShields](entt::entity entity,
				                                                                 const ecs::components::MagicShield& shield) {
					    if (shield.kind != ecs::components::MagicShield::Kind::Physical)
					    {
						    return;
					    }
					    physicalShields.emplace_back(shield.serial, shield.fx);
					    if (const auto found = renderCtx.entityInstances.find(entity); found != renderCtx.entityInstances.end())
					    {
						    domeRows.insert_or_assign(found->second.index, shield.serial);
					    }
				    });
			}
			if (sortBlended)
			{
				// a fading model takes its Z object only after the game's region test of its mesh's box too, as the queued
				// models above: its AddDrawing returns first for one off the screen. The hand's own draw has no such test
				const auto fadingViewProjection = desc.camera->GetViewProjectionMatrix();
				const auto fadingView = Locator::windowing::has_value()
				                            ? std::optional(field_of_view::ViewOf(billboard::CameraFrame::From(*desc.camera),
				                                                                  desc.camera->GetHorizontalFieldOfView(),
				                                                                  Locator::windowing::value().GetSize()))
				                            : std::nullopt;
				for (const auto& [meshId, placers] : renderCtx.translucentDrawDescs)
				{
					if (!meshManager.Contains(meshId)) // (openblack guard) a mesh that did not load; never in the original
					{
						continue;
					}
					const bool zSorted = meshManager.Handle(meshId)->IsZSorted();
					const bool fadingHand = meshId == ecs::components::Hand::k_MeshId;
					const auto fadingBox = meshManager.Handle(meshId)->GetBoundingBox();
					for (uint32_t i = 0; i < placers.count; ++i)
					{
						// fully faded out (alpha 0, kept in [0][3] as 1 - alpha): not drawn, it would still write depth. Nor
						// one the object draw list leaves out (a flying physics object's is drawn: queued by its own draw)
						if (renderCtx.instanceUniforms[placers.offset + i][0][3] >= 1.0f || !queuedDrawn(placers.offset + i))
						{
							continue;
						}
						if (const auto model = tree_sway::RowMatrix(renderCtx.instanceUniforms[placers.offset + i], frameLeans);
						    !fadingHand &&
						    (fadingView.has_value()
						         ? !BoxOnScreen(*fadingView, ownBox(placers.offset + i, meshId, fadingBox), model)
						         : !BoxInView(fadingViewProjection, ownBox(placers.offset + i, meshId, fadingBox), model)))
						{
							continue;
						}
						const ZObject instance {.meshId = meshId,
						                        .index = placers.offset + i,
						                        .morphWithTerrain = placers.morphWithTerrain,
						                        .fading = true};
						// the sort point of the one-shot orb: only the orbs have one, and their object is always queued
						const auto point = renderCtx.sortPoints.find(placers.offset + i);
						// a fading held object too (components::NeedsSorting, the Z-sort flag)
						if (!zSorted && point == renderCtx.sortPoints.end() &&
						    !renderCtx.sortedInstances.contains(placers.offset + i))
						{
							// without the Z-sort flag: drawn at once, among the opaque models above. The physical shield too
							// when its mesh lacks 0x200 (it sets its global alpha, then is drawn as any object)
							continue;
						}
						// the object's key ((x^2 + z^2) + y^2) at the orb's sort point or the translation
						const auto origin = point != renderCtx.sortPoints.end()
						                        ? point->second
						                        : glm::vec3(renderCtx.instanceUniforms[placers.offset + i][3]);
						// a physical shield's dome: queued with the spells, after the particle effects
						if (const auto dome = domeRows.find(placers.offset + i); dome != domeRows.end())
						{
							queuedDomes.Hold(instance, origin, cameraOrigin, dome->second);
							continue;
						}
						modelArrivals.push_back(
						    {.object = instance,
						     .key = zsort::Key(origin, cameraOrigin, zsort::SumOrder::XZY),
						     .row = placers.offset + i,
						     .hand = fadingHand,
						     .held = !fadingHand && renderCtx.sortedInstances.contains(placers.offset + i)});
						drawKnockRow(placers.offset + i);
					}
				}
			}
			// The held models reach the queue in the order of the game's draw: the object list's and its tail's now, the
			// physics objects' and the hand's after the object pass's other queued draws and the physics objects' draw below
			std::vector<object_order::Key> rowKeys;
			const auto queueArrivals = [&](bool all) {
				if (modelArrivals.empty())
				{
					return;
				}
				if (rowKeys.empty())
				{
					std::vector<object_order::Row> rows;
					rows.reserve(renderCtx.entityRows.size());
					for (const auto& row : renderCtx.entityRows)
					{
						rows.push_back({.index = row.index, .object = row.drawnBy, .step = row.step});
					}
					rowKeys = placesOf().RowKeys(rows, renderCtx.instanceUniforms.size());
				}
				std::vector<object_order::Key> keys;
				keys.reserve(modelArrivals.size());
				for (const auto& arrival : modelArrivals)
				{
					keys.push_back(arrival.place.has_value()
					                   ? *arrival.place
					                   : object_order::QueueKey(rowKeys, arrival.row, arrival.hand, arrival.held));
				}
				std::vector<ModelArrival> later;
				for (const auto i : object_order::ArrivalOrder(keys))
				{
					if (all || keys[i].band < object_order::Band::AfterLeashes)
					{
						sorted.Submit(modelArrivals[i].object, modelArrivals[i].key);
					}
					else
					{
						later.push_back(modelArrivals[i]);
					}
				}
				modelArrivals = std::move(later);
			};
			// the columns of light of one part (RendererLightColumns.cpp, made by PreDraw with those on screen), one Z object
			// each at the point it stands on, (inferred) keyed as a model's ((x^2 + z^2) + y^2). The world view only; the
			// Citadel debug window's switch hides them
			const auto submitLightColumns = [&](graphics::light_column::Part part) {
				if (!sortBlended || desc.viewId != RenderPass::Main ||
				    (Locator::config::has_value() && !Locator::config::value().drawLightColumns))
				{
					return;
				}
				for (size_t i = 0; i < _frameLightColumns.size(); ++i)
				{
					if (_frameLightColumns[i].part == part)
					{
						sorted.Submit(
						    {.lightColumn = static_cast<int>(i)},
						    zsort::Key(glm::vec3(_frameLightColumns[i].model[3]), cameraOrigin, zsort::SumOrder::XZY));
					}
				}
			};
			// Each temple's heart is drawn before the land's objects, the hearts' list from its head (the newest heart
			// first: heart_shell::DrawOrder), and its draw queues its leash posts, then its column of light, heart by heart.
			// The temples' leash posts (RendererLeashPosts.cpp, made by PreDraw), each post two Z objects when on screen: its
			// smoke at its point ((x^2 + y^2) + z^2, a sprite's), then its collar at the collar's origin ((x^2 + z^2) + y^2, a
			// model's). (inferred) the smoke's screen test, its sphere of its half width. The Citadel debug window's switch
			// hides them
			{
				const bool postsShown =
				    sortBlended && (!Locator::config::has_value() || Locator::config::value().drawLeashPosts);
				// the columns as submitLightColumns shows them
				const bool columnsShown = sortBlended && desc.viewId == RenderPass::Main &&
				                          (!Locator::config::has_value() || Locator::config::value().drawLightColumns);
				// the hearts the posts and the temples' columns belong to, in the order their draws run
				std::vector<entt::entity> hearts;
				const auto addHeart = [&hearts](entt::entity heart) {
					if (std::ranges::find(hearts, heart) == hearts.end())
					{
						hearts.push_back(heart);
					}
				};
				for (const auto& post : _frameLeashPosts)
				{
					addHeart(post.heart);
				}
				for (const auto& column : _frameLightColumns)
				{
					if (column.part == graphics::light_column::Part::Temple)
					{
						addHeart(column.owner);
					}
				}
				std::vector<uint32_t> stamps;
				stamps.reserve(hearts.size());
				const auto& lookup = std::as_const(Locator::entitiesRegistry::value());
				for (const auto heart : hearts)
				{
					const auto* temple = lookup.Valid(heart) ? lookup.TryGet<const ecs::components::Temple>(heart) : nullptr;
					stamps.push_back(temple != nullptr ? temple->creationStamp : 0u);
				}
				const auto viewProjection = desc.camera->GetViewProjectionMatrix();
				constexpr auto k_CollarMesh = resources::shared_assets::k_LeashCollarMesh.value();
				for (const auto place : heart_shell::DrawOrder(stamps))
				{
					const auto heart = hearts[place];
					for (size_t i = 0; postsShown && i < _frameLeashPosts.size(); ++i)
					{
						const auto& post = _frameLeashPosts[i];
						if (post.heart != heart)
						{
							continue;
						}
						if (spritesSorted && SphereInView(viewProjection, post.smoke.position, post.smoke.size))
						{
							sorted.Submit({.leashSmoke = static_cast<int>(i)}, zsort::Key(post.smoke.position, cameraOrigin));
						}
						if (meshManager.Contains(k_CollarMesh) &&
						    BoxInView(viewProjection, meshManager.Handle(k_CollarMesh)->GetBoundingBox(), post.collar))
						{
							sorted.Submit({.leashCollar = static_cast<int>(i)},
							              zsort::Key(glm::vec3(post.collar[3]), cameraOrigin, zsort::SumOrder::XZY));
						}
					}
					for (size_t i = 0; columnsShown && i < _frameLightColumns.size(); ++i)
					{
						const auto& column = _frameLightColumns[i];
						if (column.part == graphics::light_column::Part::Temple && column.owner == heart)
						{
							sorted.Submit({.lightColumn = static_cast<int>(i)},
							              zsort::Key(glm::vec3(column.model[3]), cameraOrigin, zsort::SumOrder::XZY));
						}
					}
				}
			}
			// the sprites an object's draw in the object draw list queues, at their object's place among the list's
			// models: each firefly's (its Draw, the objects' own draw), and each disciple's glow and the sign over the
			// disciple in or under the hand (its model's draw queues both); the other sprites below leave them out
			std::unordered_set<entt::entity> placedSprites;
			if (spritesSorted && sortBlended)
			{
				const auto& registry = Locator::entitiesRegistry::value();
				const auto place = [&](entt::entity sprite, entt::entity object, uint8_t step) {
					if (!registry.Valid(sprite) ||
					    !registry.AllOf<ecs::components::Sprite, ecs::components::Transform>(sprite) ||
					    registry.AnyOf<ecs::components::Unavailable>(sprite))
					{
						return;
					}
					const auto& transform = registry.Get<const ecs::components::Transform>(sprite);
					modelArrivals.push_back({.object = {.sprite = sprite},
					                         .key = zsort::Key(transform.position, cameraOrigin),
					                         .row = 0,
					                         .hand = false,
					                         .held = false,
					                         .place = placesOf().KeyOf(object, step)});
					placedSprites.insert(sprite);
				};
				for (const auto& [sprite, object] : ecs::FireFlySprites())
				{
					place(sprite, object, object_order::k_OwnStep);
				}
				// the glow, then the sign of the disciple in or under the hand, from the same call of its model's draw
				registry.Each<const ecs::components::DiscipleMark>(
				    [&place](entt::entity sprite, const ecs::components::DiscipleMark& mark) {
					    place(sprite, mark.villager,
					          mark.symbol ? static_cast<uint8_t>(object_order::k_OwnStep + 1) : object_order::k_OwnStep);
				    });
			}
			// each abode's chimney smoke, one Z object at its chimney (collected by PreDraw): the abode's draw queues it
			// after its building, so at the abode's place among the list's models, one abode at a time
			if (spritesSorted)
			{
				for (const auto& [key, index] : _preSmoke)
				{
					const auto abode = index < _frameSmokeAbodes.size() ? _frameSmokeAbodes[index] : entt::entity {entt::null};
					modelArrivals.push_back(
					    {.object = {.smoke = static_cast<int>(index)},
					     .key = key,
					     .row = 0,
					     .hand = false,
					     .held = false,
					     .place = placesOf().KeyOf(abode, static_cast<uint8_t>(object_order::k_OwnStep + 1))});
				}
			}
			queueArrivals(false);
			// the started scrolls' glows, drawn by their objects in the object draw list (after its models here)
			submitLightColumns(graphics::light_column::Part::ScrollGlow);
			// the creatures' creed glows (RendererParticles.cpp), one Z object each at the glow's point, keyed as a glowing
			// shell's ((x^2 + y^2) + z^2): a creed draws its glow from its own draw, an object's of the object draw list, so
			// with the land's objects (after its models here). The world view only: (inferred) not in the water's reflection
			if (sortBlended && desc.viewId == RenderPass::Main)
			{
				CollectCreedGlows(*desc.camera);
				for (size_t i = 0; i < _frameCreedGlows.size(); ++i)
				{
					sorted.Submit({.creedGlow = static_cast<int>(i)},
					              zsort::Key(glm::vec3(_frameCreedGlows[i].model[3]), cameraOrigin, zsort::SumOrder::XYZ));
				}
			}
			// each shown landscape vortex's effect over the land (its stars): one Z object at the vortex's place, its
			// surfaces all drawn from it (RendererVortex.cpp). The vortex queues it from its own draw, an object's: with the
			// land's objects, before the physics objects and the particle effects
			if (sortBlended)
			{
				for (size_t i = 0; i < _particleFrame.vortexOver.size(); ++i)
				{
					sorted.Submit({.vortexOver = static_cast<int>(i)},
					              zsort::Key(_particleFrame.vortexOver[i].position, cameraOrigin));
				}
			}
			// the camera bookmarks' markers, one Z object each at the marker's point ((x^2 + y^2) + z^2), by their number:
			// the land's object pass draws them after the objects and before the chimney smoke
			if (spritesSorted)
			{
				std::vector<std::pair<uint8_t, entt::entity>> bookmarks;
				Locator::entitiesRegistry::value()
				    .Each<const ecs::components::CameraBookmark, const ecs::components::Sprite,
				          const ecs::components::Transform>(
				        [&bookmarks](entt::entity entity, const ecs::components::CameraBookmark& bookmark, const auto&,
				                     const auto&) { bookmarks.emplace_back(bookmark.number, entity); },
				        entt::exclude<ecs::components::Unavailable>);
				std::ranges::stable_sort(bookmarks, {}, &std::pair<uint8_t, entt::entity>::first);
				for (const auto& bookmark : bookmarks)
				{
					const auto& transform = std::as_const(Locator::entitiesRegistry::value())
					                            .Get<const ecs::components::Transform>(bookmark.second);
					sorted.Submit({.sprite = bookmark.second}, zsort::Key(transform.position, cameraOrigin));
				}
			}
			// The rest of the landscape's objects' queued draws, in the order the original's object pass queues them, before
			// its hand, its particle effects and its spells (the chimney smoke went with its abodes, above): the reward
			// chests' dust, the vanishing puffs and the boat's wake (CollectBoatSprites keeps that order), then the hand's
			// ripples on the influence border, then the map's mists the night lights' sprites (two flames, then the glow, of
			// each light), queued by the land's object pass after the boat's wake and before the creatures' light bulbs, the
			// newest light first as the game lists them; the other sprites below leave them out
			std::vector<entt::entity> nightLightSprites;
			std::unordered_set<entt::entity> nightLightSet;
			if (spritesSorted && Locator::villageLightSystem::has_value())
			{
				const auto& registry = Locator::entitiesRegistry::value();
				const auto& lights = Locator::villageLightSystem::value().GetState().lights;
				for (const auto& light : std::views::reverse(lights))
				{
					for (const auto sprite : light.sprites)
					{
						if (registry.Valid(sprite) &&
						    registry.AllOf<ecs::components::Sprite, ecs::components::Transform>(sprite) &&
						    !registry.AnyOf<ecs::components::Unavailable>(sprite))
						{
							nightLightSprites.push_back(sprite);
							nightLightSet.insert(sprite);
						}
					}
				}
			}
			// the intro light, one Z object, keyed at its head ((x^2 + y^2) + z^2); RendererIntroLight.cpp. The land's object
			// pass draws it after the vanishing puffs and before the boat's wake
			const auto submitIntroLight = [&]() {
				if (desc.overlay.introLight.active)
				{
					const auto& introLight = desc.overlay.introLight;
					sorted.Submit({.introLight = 0}, zsort::Key(introLight.keyPoint, desc.camera->GetOrigin()));
				}
			};
			if (sortBlended)
			{
				// the boat's sprites, each one on its own; they used to be one batch after the queue. The object pass draws the
				// intro light between the vanishing puffs and the boat's wake, and the creatures' light bulbs last
				const auto boatSprites = CollectBoatSprites(*desc.camera);
				for (size_t i = 0; i < boatSprites.size(); ++i)
				{
					if (i == _frameBoatWakeStart)
					{
						submitIntroLight();
					}
					sorted.Submit({.boat = static_cast<int>(boatSprites[i].second)}, boatSprites[i].first);
				}
				if (_frameBoatWakeStart >= boatSprites.size())
				{
					submitIntroLight();
				}
				// the creatures' light bulbs' glows (RendererLightbulbs.cpp, made by PreDraw), one Z object each at the
				// glow's point, a sprite's ((x^2 + y^2) + z^2), the last of the object pass's draws. (inferred) the screen
				// test, its sphere of its half width, as the leash posts' smoke
				if (spritesSorted)
				{
					// the night lights' flames and glows first (nightLightSprites), then the bulbs
					for (const auto entity : nightLightSprites)
					{
						const auto& transform =
						    std::as_const(Locator::entitiesRegistry::value()).Get<const ecs::components::Transform>(entity);
						sorted.Submit({.sprite = entity}, zsort::Key(transform.position, cameraOrigin));
					}
					const auto viewProjection = desc.camera->GetViewProjectionMatrix();
					for (size_t i = 0; i < _frameLightbulbs.size(); ++i)
					{
						const auto& glow = _frameLightbulbs[i].glow;
						if (SphereInView(viewProjection, glow.position, glow.size))
						{
							sorted.Submit({.lightbulbGlow = static_cast<int>(i)}, zsort::Key(glow.position, cameraOrigin));
						}
					}
				}
				// the hand's ripples on the influence border, one Z object each (RendererInfluence.cpp)
				for (const auto& [key, index] : CollectInfluenceRipples(*desc.camera))
				{
					sorted.Submit({.ripple = static_cast<int>(index)}, key);
				}
			}
			if (mistsSorted)
			{
				for (const auto& [key, index] : std::span(_preMists).first(_preMapMists)) // collected by PreDraw
				{
					sorted.Submit({.mist = static_cast<int>(index)}, key);
				}
			}

			// The broken buildings and their fragments (damage mesh): lit per face on the CPU and drawn at once in the object
			// loop, no Z object. (approximate) here after every model instead of in the loop's order
			if (desc.viewId == graphics::RenderPass::Main && desc.drawEntities && desc.camera != nullptr)
			{
				_frameDamageMeshes.Clear();
				openblack::physics::damage::Mesh::FrameLight frameLight {
				    .lit = IsLandLit(),
				    .light = model_light::Light(),
				    .ambient = model_light::Ambient(),
				    .haze = _haze,
				    .view = desc.camera->GetViewMatrix(Camera::Interpolation::Current),
				};
				// the fire glow's clock: the frame's turn and its fraction (DrawClock)
				const float turnTime = static_cast<float>(desc.clock.turn) + desc.clock.turnFraction;
				Locator::buildingDamageSystem::value().AppendDamageMeshes(_frameDamageMeshes, frameLight, turnTime);
				// (approximate) every primitive, blended ones too, goes in Main
				// (docs/wiki/rendering/model-lighting.md#model-lighting)
				world_triangles::Submit(graphics::RenderPass::Main, _frameDamageMeshes, *_shaderManager);
			}
			// the rows of the buildings drawn here with their damage mesh, or not drawn as an instance at all: after
			// their draw too
			for (size_t k = 0; k < knockRowDrawn.size(); ++k)
			{
				drawKnockRowAt(k);
			}
			// The leashes, drawn at once right after the land and its models, as the original does: before the exploded
			// pieces, the hand and the particle effects drawn at once
			if (sortBlended)
			{
				DrawLeashes(desc.viewId, *desc.camera);
				// the creatures' light bulbs, drawn at once at the end of the land's objects (RendererLightbulbs.cpp)
				DrawLightbulbs(desc.viewId);
			}
			// then the physics objects, by mesh as the opaque draw (the same pixels as the physics list's order but where two
			// are at the same depth); the palette's one draw of a mesh's instances is for the opaque draw above
			if (!physicsRows.empty())
			{
				_paletteDraws.clear();
				_paletteTexels.clear();
				rowMask = physicsRows;
				drawOpaque();
				rowMask = _objectListRows;
			}
			queueArrivals(true);
			// the game's liquid particles, queued after the hand and before the particle effects, one Z object a pool at
			// the pool's point ((x^2 + y^2) + z^2), its puffs drawn together, the pools' list from its head: the gods'
			// pools (each interface makes its own as its player is set up; their order among themselves not read, kept by
			// the god's number), then the shared pool the game makes at its start, at (0, 0, 0): the physics' dust and the
			// creature fight's sparkles. (openblack) a god's pool holding no puff takes no Z object here
			if (spritesSorted)
			{
				for (size_t i = 0; i < _framePlayerDust.size(); ++i)
				{
					sorted.Submit({.playerDust = static_cast<int>(i)}, zsort::Key(_framePlayerDust[i].point, cameraOrigin));
				}
				sorted.Submit({.dustPool = true}, zsort::Key(glm::vec3(0.0f), cameraOrigin));
			}
			// ---- the exploded pieces ----
			// The exploded pieces are drawn at once, no Z object (they ignore the queue flag), after the models drawn at once
			// and before the queue's drain (at the end of the frame); drawn below with the Sorted surfaces, in the walk's order
			// (SortedFrame::atOnce); built by PreDraw
			// ---- end of the exploded pieces ----
			// The particle effects by their draw path (particles::DrawPath)
			// collected by PreDraw (CollectFrameParticles); the other views draw none of them, as before
			static const particles::draw::Frame k_NoParticles {};
			const auto& frameParticles = sortBlended ? _particleFrame : k_NoParticles;
			const auto& particleSorted = frameParticles.sorted;
			const auto& particleQueued = frameParticles.queued;
			const auto& particleHand = frameParticles.hand;
			const auto& particleSurfaces = frameParticles.surfaces;
			std::unordered_map<const particles::Atom*, size_t> surfaceOf;
			for (size_t i = 0; i < particleSurfaces.size(); ++i)
			{
				surfaceOf.insert_or_assign(particleSurfaces[i].atom, i);
			}
			// The glowing shells (an artefact's aura): a Sorted effect's each take their own place, the others' are drawn
			// with their effect, found by their atom
			const auto& particleShells = frameParticles.shells;
			std::unordered_map<const particles::Atom*, size_t> shellOf;
			for (size_t i = 0; i < particleShells.size(); ++i)
			{
				if (particleShells[i].path != particles::DrawPath::Sorted && particleShells[i].atom != nullptr)
				{
					shellOf.insert_or_assign(particleShells[i].atom, i);
				}
			}
			// The pieces (Kind::MeshPiece) of the Queued and Immediate effects, built once for the frame and tagged with their
			// atom: each is drawn by drawOrderedEffect at its atom's place (world_triangles::Submit's `only`)
			const auto& orderedPieces = frameParticles.orderedPieces; // built by PreDraw (CollectFrameParticles)
			// A Queued or Immediate effect drawn all at once (the queue flag off): its items in the effect's order
			// (manager::OrderedEffect). Sprites through DrawParticleSprites, meshes through drawAtom, mists through
			// DrawEffectMist, surfaces through DrawParticleSurface, pieces through DrawParticleFragment, chains
			// through DrawParticleChain; the other kinds draw nothing here
			const auto drawOrderedEffect = [&](const particles::manager::OrderedEffect& effect, RenderPass viewId) {
				std::vector<particles::Effect::DrawAtom> sprites;
				const auto flushSprites = [&]() {
					if (!sprites.empty())
					{
						DrawParticleSprites(sprites, *desc.camera, viewId);
						sprites.clear();
					}
				};
				for (const auto& item : effect.items)
				{
					const auto* creator = item.atom.creator;
					if (item.chain < 0 && item.atom.objectGlow.has_value())
					{
						// a glowing shell over an object's model, whatever its atom's creator
						flushSprites();
						if (const auto found = shellOf.find(item.atom.atom); found != shellOf.end())
						{
							DrawParticleShell(viewId, *desc.camera, particleShells[found->second]);
						}
						continue;
					}
					if (item.chain < 0 && creator != nullptr && creator->kind == particles::Creator::Kind::Sprite)
					{
						sprites.push_back(item.atom);
						continue;
					}
					flushSprites();
					if (item.chain >= 0)
					{
						if (static_cast<size_t>(item.chain) < effect.chains.size())
						{
							DrawParticleChain(viewId, *desc.camera, effect.chains[static_cast<size_t>(item.chain)]);
						}
						continue;
					}
					if (creator == nullptr)
					{
						continue;
					}
					if (creator->kind == particles::Creator::Kind::MeshPiece)
					{
						// a piece atom: its world triangles at once, at the atom's place in the effect's order (it ignores the
						// queue flag). No data uses it today: the pieces' effect, EXPLODE_OBJECT, is drawn Sorted (the block
						// above, in Main)
						DrawParticleFragment(viewId, orderedPieces, item.atom.atom);
						continue;
					}
					if (creator->kind == particles::Creator::Kind::Mesh)
					{
						const auto found = renderCtx.particleAtomIndex.find(item.atom.atom);
						if (found != renderCtx.particleAtomIndex.end())
						{
							drawAtom(renderCtx.particleAtoms[found->second], viewId);
						}
						continue;
					}
					if (dynamic_cast<const particles::MistCreator*>(creator) != nullptr)
					{
						mists::MistDesc mist {};
						if (particles::mist_atoms::Describe(item.atom, mist))
						{
							DrawEffectMist(viewId, *desc.camera, mist);
						}
						continue;
					}
					if (creator->className == "ZR_SurfRevol")
					{
						const auto found = surfaceOf.find(item.atom.atom);
						if (found != surfaceOf.end())
						{
							DrawParticleSurface(viewId, particleSurfaces[found->second]);
						}
					}
				}
				flushSprites();
			};
			// The elements and the Queued effects of the effects a spell's draw draws (manager::SetDrawnBySpell): the game
			// draws them in its spells' draw, after the other effects, the sheets of light, the leash target marker and the
			// shields' domes, so they are queued below, after the domes
			// an element of a Sorted effect's walk queued as it comes: an item of the effect, or one of its mists
			struct SortedEntry
			{
				particles::draw::Item item {};
				int mist {-1};
				float mistKey {0.0f};
			};
			const auto submitSortedEntry = [&sorted, &cameraOrigin](const auto& entry) {
				if (entry.mist >= 0)
				{
					sorted.Submit({.mist = entry.mist}, entry.mistKey);
				}
				else
				{
					sorted.Submit({.particleItem = entry.item}, zsort::Key(entry.item.sortPoint, cameraOrigin));
				}
			};
			std::vector<std::pair<uint32_t, SortedEntry>> spellSorted; // the element's effect, the element
			// the frame's mists a Sorted effect's walk queued (above), which the effects' and storms' mists below leave out
			std::unordered_set<uint32_t> walkedMists;
			std::vector<int> spellQueued;
			if (sortBlended)
			{
				// A Sorted effect (the spells and the other Sorted sites): the effect has no Z object, each element goes into
				// the queue with its own key, (x^2 + y^2) + z^2 (zsort::SumOrder::XYZ). Its MeshPiece pieces (the exploded
				// pieces above) and SurfRevol surfaces ignore the queue flag: drawn at once, here after the models, in the
				// walk's order, effect by effect (RendererRevolvedSurface.cpp)
				if (desc.drawEntities)
				{
					for (const auto* atom : particleSorted.atOnce)
					{
						if (const auto found = surfaceOf.find(atom); found != surfaceOf.end())
						{
							if (particleSurfaces[found->second].path == particles::DrawPath::Sorted)
							{
								DrawParticleSurface(desc.viewId, particleSurfaces[found->second]);
							}
							continue;
						}
						// one Submit per piece (its own transient buffer): the same draws, but the (openblack) guard of a full
						// transient buffer now drops whole later pieces instead of cutting the last one
						DrawParticleFragment(graphics::RenderPass::Main, _particleFrame.sortedPieces, atom);
					}
				}
				// The Sorted effects' Z objects in the order of their walk (manager::SortedAtom::walk), effect by effect
				// and each effect's elements as it meets them, whatever their kind: each sprite keyed at the sprite's
				// position, each mesh atom at the object's origin, each chain at its joint n / 2 and each glowing shell where
				// its object stands. A mesh atom no Sorted list names (none today) comes after them
				// each entry's order: its place in the walk, and past every other effect's when its effect is drawn by its
				// spell
				const auto walkOrder = [](uint32_t walk, bool bySpell) {
					return (static_cast<uint64_t>(bySpell ? 1u : 0u) << 32u) | walk;
				};
				std::vector<std::pair<uint64_t, SortedEntry>> sortedWalk;
				const auto addItem = [&sortedWalk](uint64_t order, const particles::draw::Item& item) {
					sortedWalk.emplace_back(order, SortedEntry {.item = item});
				};
				for (size_t i = 0; i < particleSorted.sprites.size(); ++i)
				{
					addItem(walkOrder(particleSorted.sprites[i].walk, particleSorted.sprites[i].bySpell),
					        particles::draw::Item {.kind = particles::draw::ItemKind::Sprite,
					                               .index = static_cast<uint32_t>(i),
					                               .sortPoint = particleSorted.sprites[i].key});
				}
				std::unordered_map<const particles::Atom*, uint64_t> meshWalk;
				for (const auto& mesh : particleSorted.meshes)
				{
					if (mesh.atom.atom != nullptr)
					{
						meshWalk.insert_or_assign(mesh.atom.atom, walkOrder(mesh.walk, mesh.bySpell));
					}
				}
				// each mesh atom, opaque ones too, after the game's region test of its mesh's box on the drawing camera (as
				// the original's atom does before it makes its Z object), keyed at the object's origin; without a window
				// the planes' sphere test
				const auto viewProjection = desc.camera->GetViewProjectionMatrix();
				const auto atomView = Locator::windowing::has_value()
				                          ? std::optional(field_of_view::ViewOf(billboard::CameraFrame::From(*desc.camera),
				                                                                desc.camera->GetHorizontalFieldOfView(),
				                                                                Locator::windowing::value().GetSize()))
				                          : std::nullopt;
				for (size_t i = 0; i < renderCtx.particleAtoms.size(); ++i)
				{
					const auto& atom = renderCtx.particleAtoms[i];
					if (atom.path != particles::DrawPath::Sorted)
					{
						continue;
					}
					const auto& model = renderCtx.instanceUniforms[atom.index];
					const auto& atomBox = meshManager.Handle(atom.meshId)->GetBoundingBox();
					if (atomView.has_value() ? !BoxOnScreen(*atomView, atomBox, model)
					                         : !BoxInView(viewProjection, atomBox, model))
					{
						continue;
					}
					const auto walk = meshWalk.find(atom.atom);
					addItem(walk != meshWalk.end() ? walk->second : walkOrder(std::numeric_limits<uint32_t>::max(), false),
					        particles::draw::Item {.kind = particles::draw::ItemKind::Mesh,
					                               .index = static_cast<uint32_t>(i),
					                               .sortPoint = atom.key});
				}
				// each mist, its own Z object at the mist's position: they come through mists::Submit
				// (mist_atoms::SubmitFrame) and CollectMists (PreDraw), and take their place in the walk below.
				// each chain, keyed at the joint n / 2
				for (size_t i = 0; i < particleSorted.chains.size(); ++i)
				{
					addItem(walkOrder(particleSorted.chains[i].walk, particleSorted.chains[i].bySpell),
					        particles::draw::Item {.kind = particles::draw::ItemKind::Chain,
					                               .index = static_cast<uint32_t>(i),
					                               .sortPoint = particleSorted.chains[i].key});
				}
				// each glowing shell of a Sorted effect: the first of the frame's shells, as the Sorted list holds them
				// (draw::AddShells)
				for (size_t i = 0; i < particleShells.size() && i < particleSorted.shells.size(); ++i)
				{
					if (particleShells[i].path != particles::DrawPath::Sorted)
					{
						continue;
					}
					addItem(walkOrder(particleSorted.shells[i].walk, particleSorted.shells[i].bySpell),
					        particles::draw::Item {.kind = particles::draw::ItemKind::Shell,
					                               .index = static_cast<uint32_t>(i),
					                               .sortPoint = particleShells[i].sortPoint});
				}
				// each of its mists, its own Z object at the mist's position (mists::Submit, collected by PreDraw), at its
				// place in the walk (the mist's draw queues it as the walk meets its atom)
				std::unordered_map<const void*, const particles::manager::SortedAtom*> mistAtoms;
				for (const auto& mist : particleSorted.mists)
				{
					if (mist.atom.atom != nullptr)
					{
						mistAtoms.insert_or_assign(mist.atom.atom, &mist);
					}
				}
				if (mistsSorted)
				{
					for (const auto& [key, index] : std::span(_preMists).subspan(_preMapMists))
					{
						const auto* source = index < _frameMists.size() ? _frameMists[index].source : nullptr;
						const auto found = source != nullptr ? mistAtoms.find(source) : mistAtoms.end();
						if (found == mistAtoms.end())
						{
							continue;
						}
						sortedWalk.emplace_back(walkOrder(found->second->walk, found->second->bySpell),
						                        SortedEntry {.mist = static_cast<int>(index), .mistKey = key});
						walkedMists.insert(index);
					}
				}
				std::ranges::stable_sort(sortedWalk, {}, &std::pair<uint64_t, SortedEntry>::first);
				for (const auto& [order, entry] : sortedWalk)
				{
					const auto& item = entry.item;
					if ((order >> 32u) != 0)
					{
						// its effect, by the list it was taken from (a mist's by its atom)
						uint32_t effect = 0;
						if (entry.mist >= 0)
						{
							effect = mistAtoms.at(_frameMists[static_cast<size_t>(entry.mist)].source)->effect;
						}
						else
						{
							switch (item.kind)
							{
							case particles::draw::ItemKind::Sprite:
								effect = particleSorted.sprites[item.index].effect;
								break;
							case particles::draw::ItemKind::Mesh:
								effect = renderCtx.particleAtoms[item.index].effect;
								break;
							case particles::draw::ItemKind::Chain:
								effect = particleSorted.chains[item.index].effect;
								break;
							case particles::draw::ItemKind::Shell:
								effect = particleSorted.shells[item.index].effect;
								break;
							default:
								break;
							}
						}
						spellSorted.emplace_back(effect, entry);
						continue;
					}
					submitSortedEntry(entry);
				}
				// the Queued effects (the seed graphic on a ball or an icon, the containers; the fire's graphic likewise):
				// one Z object per effect at its origin, drawn all at once from the drain
				for (size_t i = 0; i < particleQueued.size(); ++i)
				{
					if (particleQueued[i].bySpell)
					{
						spellQueued.push_back(static_cast<int>(i));
						continue;
					}
					sorted.Submit({.queuedEffect = static_cast<int>(i)}, zsort::Key(particleQueued[i].origin, cameraOrigin));
				}
				// each sheet of light, one Z object at its origin (its middle before this frame's build), the newest first
				// as CollectFrameParticles lists them, so that equal keys keep the game's order; the key's squares are
				// summed x, then y, then z, as the game sums them for the sheet
				const auto& lightSheets = frameParticles.lightSheets;
				for (size_t i = 0; i < lightSheets.size(); ++i)
				{
					const particles::draw::Item item {.kind = particles::draw::ItemKind::Surface,
					                                  .index = static_cast<uint32_t>(i),
					                                  .sortPoint = lightSheets[i].origin};
					sorted.Submit({.particleItem = item}, zsort::Key(item.sortPoint, cameraOrigin, zsort::SumOrder::XYZ));
				}
			}
			if (spritesSorted)
			{
				// the other sprites: the bookmarks' markers and the night lights' went with the land's objects, above
				std::as_const(Locator::entitiesRegistry::value())
				    .Each<const ecs::components::Sprite, const ecs::components::Transform>(
				        [&sorted, &cameraOrigin, &nightLightSet, &placedSprites](entt::entity entity, const auto&,
				                                                                 const ecs::components::Transform& transform) {
					        if (nightLightSet.contains(entity) || placedSprites.contains(entity))
					        {
						        return;
					        }
					        // the sprite's position, (x^2 + y^2) + z^2
					        sorted.Submit({.sprite = entity}, zsort::Key(transform.position, cameraOrigin));
				        },
				        entt::exclude<ecs::components::Unavailable, ecs::components::CameraBookmark>);
			}
			// the mists of the effects and the storms (mists::Submit) no Sorted effect's walk took (above), queued with the
			// particle effects; the map's went with the landscape's objects, above
			if (mistsSorted)
			{
				for (const auto& [key, index] : std::span(_preMists).subspan(_preMapMists)) // collected by PreDraw
				{
					if (!walkedMists.contains(index))
					{
						sorted.Submit({.mist = static_cast<int>(index)}, key);
					}
				}
			}
			// the leash target marker, one Z object at its point ((x^2 + y^2) + z^2): the game queues it at the end of the
			// particle effects' draw, before the spells
			if (spritesSorted && leashMarker.has_value())
			{
				sorted.Submit({.leashMarker = 0}, zsort::Key(leashMarker->front().transform.position, cameraOrigin));
			}
			// the spells' draws: the physical shields' domes kept from the models above, the newest shield first, then the
			// domes the shield service hands out (none today: the domes are map objects). After the mists and the chimney
			// smoke (above) too: the game queues those with the landscape's objects and its effects, before its spells
			// The View menu's readout counts the world view's held domes
			if (desc.viewId == graphics::RenderPass::Main && Locator::debugHooks::has_value())
			{
				Locator::debugHooks::value().Get<shield_domes::HeldDomesReadout>().lastFrame = queuedDomes.Size();
			}
			if (sortBlended)
			{
				// the effects the spells' draws draw, in the order of the effects' walk (above): those of one effect, or
				// all of them but the shields' effects
				const auto submitSpellEffects = [&](std::optional<uint32_t> only) {
					const auto isShieldEffect = [&physicalShields](uint32_t effect) {
						return effect != 0 &&
						       std::ranges::contains(physicalShields, effect, &std::pair<uint32_t, uint32_t>::second);
					};
					const auto taken = [&](uint32_t effect) {
						return only.has_value() ? effect == *only : !isShieldEffect(effect);
					};
					for (const auto& [effect, entry] : spellSorted)
					{
						if (taken(effect))
						{
							submitSortedEntry(entry);
						}
					}
					for (const int index : spellQueued)
					{
						const auto& group = particleQueued[static_cast<size_t>(index)];
						if (taken(group.effect))
						{
							sorted.Submit({.queuedEffect = index}, zsort::Key(group.origin, cameraOrigin));
						}
					}
				};
				// The spells' draw first draws the physical shields, the newest first, each its dome and then its effect;
				// then the domes the shield service hands out, then each spell's draw
				std::ranges::stable_sort(physicalShields, std::ranges::greater {}, &std::pair<uint32_t, uint32_t>::first);
				for (size_t i = 0; i < physicalShields.size(); ++i)
				{
					const auto& [serial, effect] = physicalShields[i];
					// (openblack guard) a serial two shields share queues its domes once
					if (i == 0 || physicalShields[i - 1].first != serial)
					{
						queuedDomes.SubmitShield(sorted, serial);
					}
					if (effect != 0)
					{
						submitSpellEffects(effect);
					}
				}
				DrawShieldDomes(desc, sorted);
				submitSpellEffects(std::nullopt);
			}
			// the columns of light over the village centres (RendererLightColumns.cpp, made by PreDraw with those on
			// screen), one Z object each at the point it stands on, (inferred) keyed as a model's ((x^2 + z^2) + y^2);
			// those of the temples and the scrolls' glows went with the land's objects, above
			submitLightColumns(graphics::light_column::Part::VillageCentre);
			if (sortBlended)
			{
				// one Z object per raining tile; they used to be drawn as one group after the queue
				for (const auto& [key, index] : _preRain) // collected by PreDraw
				{
					sorted.Submit({.rain = static_cast<int>(index)}, key);
				}
				// and one per snowing tile, in the same queue
				for (const auto& [key, index] : _preSnow) // collected by PreDraw
				{
					sorted.Submit({.snow = static_cast<int>(index)}, key);
				}
				// the gesture icons, one Z object each at key 0, so after everything farther, in the list's order
				// (RendererGestureIcons.cpp). The world view only
				if (desc.viewId == RenderPass::Main)
				{
					for (size_t i = 0; i < desc.overlay.gestureIcons.size(); ++i)
					{
						sorted.Submit({.gestureIcon = static_cast<int>(i)}, 0.0f);
					}
				}
				// the villagers' names, one Z object each keyed at the point over the head ((x^2 + y^2) + z^2), queued
				// from left to right after the weather and before the help system's 3D draw. The world view only: the
				// water's reflection does not draw the villagers
				if (desc.viewId == RenderPass::Main)
				{
					for (size_t i = 0; i < desc.overlay.villagerNames.size(); ++i)
					{
						sorted.Submit({.villagerName = static_cast<int>(i)},
						              zsort::Key(desc.overlay.villagerNames[i].keyPoint, desc.camera->GetOrigin()));
					}
				}
				// the did-you-know bubble, one Z object of the help system's 3D draw, keyed at the point over its sign
				// ((x^2 + y^2) + z^2), so that the dialogue texts are drawn over it
				if (desc.overlay.didYouKnow.active)
				{
					sorted.Submit({.didYouKnow = 0}, zsort::Key(desc.overlay.didYouKnow.keyPoint, desc.camera->GetOrigin()));
				}
			}
			// The tribes' names: each ring or column is a Z object of its own, keyed at its centre ((x^2 + y^2) + z^2),
			// queued before the influence circles as the original does. None in the vanilla game
			const auto tribalPower = sortBlended ? tribal_power::Submit(tribal_power::Source(), sorted, cameraOrigin,
			                                                            [](int i) { return ZObject {.tribalPower = i}; })
			                                     : std::vector<const magic::tribal_spin::Runner*> {};
			// the one-shot globes' draws, after the tribes' names (none today: the globes are entities, queued with the models
			// above)
			if (sortBlended)
			{
				DrawGlobes(desc, sorted);
			}

			// OPENBLACK_ZSORTER_TRACE=1: once a second, what the frame's queue holds
			// (docs/wiki/project/debugging.md#debug-environment-variables)
			static const bool k_ZSorterTrace = std::getenv("OPENBLACK_ZSORTER_TRACE") != nullptr;
			if (k_ZSorterTrace && sortBlended && ++RendererDebugHooksData().zsorterTraceFrame % 60 == 0)
			{
				std::array<int, 14> counts {};
				const auto ordered = sorted.Ordered();
				for (const auto& entry : ordered)
				{
					const auto& z = *entry.item;
					const auto particleKind = [&z](particles::draw::ItemKind kind) {
						return z.particleItem.has_value() && z.particleItem->kind == kind;
					};
					const size_t kind = z.cloud >= 0                                                                       ? 1
					                    : z.rain >= 0 || z.snow >= 0                                                       ? 2
					                    : z.boat >= 0                                                                      ? 3
					                    : particleKind(particles::draw::ItemKind::Sprite)                                  ? 4
					                    : particleKind(particles::draw::ItemKind::Mesh)                                    ? 5
					                    : particleKind(particles::draw::ItemKind::Chain)                                   ? 6
					                    : z.queuedEffect >= 0                                                              ? 7
					                    : z.mist >= 0                                                                      ? 8
					                    : z.smoke >= 0                                                                     ? 9
					                    : z.sprite != entt::null || z.dust >= 0 || z.playerDust >= 0 || z.leashMarker >= 0 ? 10
					                    : z.meshId == ecs::components::Hand::k_MeshId && !z.fading                         ? 11
					                    : z.fading                                                                         ? 12
					                    : z.IsModel()                                                                      ? 0
					                                                                                                       : 13;
					++counts.at(kind);
				}
				if (auto logger = spdlog::get("graphics"); logger != nullptr)
				{
					SPDLOG_LOGGER_INFO(
					    logger,
					    "ZSorter trace: {} entries ({} dropped): models {}, fading {}, clouds {}, rain tiles {}, "
					    "boat sprites {}, PSys sprites {}, PSys meshes {}, PSys chains {}, queued effects {}, "
					    "mists {}, smoke {}, sprites {}, hand {}; farthest key {:.1f}, nearest {:.1f}",
					    ordered.size(), sorted.Dropped(), counts[0], counts[12], counts[1], counts[2], counts[3], counts[4],
					    counts[5], counts[6], counts[7], counts[8], counts[9], counts[10], counts[11],
					    ordered.empty() ? 0.0f : ordered.front().key, ordered.empty() ? 0.0f : ordered.back().key);
				}
			}

			// OPENBLACK_ORB_TRACE=1: one line a drawn frame per one-shot orb
			// (docs/wiki/project/debugging.md#debug-environment-variables), to follow the bubble across the 15 -> 0 wrap of its
			// 4 x 4 sheet
			static const bool k_OrbTrace = std::getenv("OPENBLACK_ORB_TRACE") != nullptr;
			if (debug_env::TraceLogs(k_OrbTrace, "graphics") && sortBlended && Locator::entitiesRegistry::has_value())
			{
				const auto viewProjection = desc.camera->GetViewProjectionMatrix();
				// the queue in draw order; the key printed is the distance (the root of the queue's key) as before
				const auto ordered = sorted.Ordered();
				// the SurfRevol discs: a Sorted effect's at once, before the whole queue (so before every bubble); a
				// Queued one's inside its effect's entry
				for (const auto& surface : particleSurfaces)
				{
					int at = -1;
					for (size_t k = 0; k < ordered.size() && surface.path != particles::DrawPath::Sorted; ++k)
					{
						const int effect = ordered[k].item->queuedEffect;
						if (effect >= 0 && particleQueued[static_cast<size_t>(effect)].effect == surface.effect)
						{
							at = static_cast<int>(k);
							break;
						}
					}
					SPDLOG_LOGGER_INFO(spdlog::get("graphics"),
					                   "Orb trace: surface ({}) path {} sorted {}/{} origin ({:.1f}, {:.1f}, {:.1f})",
					                   surface.texture, static_cast<int>(surface.path), at, static_cast<int>(ordered.size()),
					                   surface.origin.x, surface.origin.y, surface.origin.z);
				}
				std::as_const(Locator::entitiesRegistry::value())
				    .Each<const ecs::components::OneOffSpellSeed,
				          const ecs::components::Mesh>([&](entt::entity entity, const ecs::components::OneOffSpellSeed& orb,
				                                           const ecs::components::Mesh& mesh) {
					    const auto found = renderCtx.entityInstances.find(entity);
					    if (found == renderCtx.entityInstances.end())
					    {
						    SPDLOG_LOGGER_INFO(spdlog::get("graphics"), "Orb trace: orb {} has no instance this frame",
						                       static_cast<uint32_t>(entity));
						    return;
					    }
					    const auto index = found->second.index;
					    const auto& model = renderCtx.instanceUniforms[index];
					    int at = -1;
					    float key = -1.0f;
					    for (size_t k = 0; k < ordered.size(); ++k)
					    {
						    if (ordered[k].item->fading && ordered[k].item->index == index &&
						        ordered[k].item->meshId == mesh.id)
						    {
							    at = static_cast<int>(k);
							    key = std::sqrt(ordered[k].key);
							    break;
						    }
					    }
					    // the gate of the sorted list: a fully faded instance ([0][3] >= 1) is left out; nothing culls the
					    // translucent instances by frustum, so SphereInView is only reported
					    const float alpha = 1.0f - model[0][3];
					    auto l3d = meshManager.Handle(mesh.id);
					    const auto box = l3d->GetBoundingBox();
					    const float radius = glm::length(box.Size()) * 0.5f;
					    const bool inView =
					        SphereInView(viewProjection, glm::vec3(model * glm::vec4(box.Center(), 1.0f)), radius);
					    SPDLOG_LOGGER_INFO(
					        spdlog::get("graphics"),
					        "Orb trace: orb {} phase {:.4f} frame {} packed[1][3] {:.6f} uv ({:.3f}, {:.3f}) alpha {:.3f} "
					        "sorted {}/{} key {:.2f} sortPoint ({:.1f}, {:.1f}, {:.1f}) inView {}",
					        static_cast<uint32_t>(entity), orb.phase, static_cast<int>(orb.phase), model[1][3],
					        static_cast<float>(static_cast<int>(orb.phase) % 4) * 0.25f,
					        static_cast<float>(static_cast<int>(orb.phase) / 4) * 0.25f, alpha, at,
					        static_cast<int>(ordered.size()), key, orb.sortPoint.x, orb.sortPoint.y, orb.sortPoint.z, inView);
				    });
			}

			// The influence circles: after the power spins, so after everything drawn at once, and before the drain at the
			// end of the frame, every frame of the world view. (inferred) not in the reflection: they are drawn once, after
			// the whole world draw (RendererInfluence.cpp; docs/wiki/rendering/frame.md#draw-stages-in-order)
			if (sortBlended)
			{
				// the camera's force field, drawn at once after the weather (built in PreDraw)
				if (_forceField.has_value())
				{
					DrawParticleSurface(desc.viewId, *_forceField);
				}
				DrawInfluenceCircles(desc.viewId); // its camera gate, scroll and alpha: PreDraw
			}

			// The drain, far to near (a full queue dropped the entries over 2048), in
			// its own view right after the main pass (same target and camera, no clear), so that nothing drawn at once in
			// the main pass is drawn over them
			profiler.End(Profiler::Stage::ModelsBlended);
			profiler.Begin(Profiler::Stage::ModelsQueue);
			if (!sorted.Empty())
			{
				constexpr auto k_Blended = graphics::RenderPass::MainBlended;
				auto& spriteRegistry = Locator::entitiesRegistry::value();
				const auto drained = sorted.Drain();
				// the screen sprites' sheets as layers of the sprites' arrays, made or made again here (Renderer::
				// QueueSprite joins the runs of sprites whose textures alone differ through them)
				KeepSpriteArrays(k_Blended);
				bool handEffectsDrawn = false;
				std::vector<particles::Effect::DrawAtom> sprites;
				// (frame stats) each Z object's draws counted by its kind (graphics::QueueKindOf), as it leaves the loop
				_queueDraws.fill(0);
				_spriteBatchCounts.fill(0);
				_spriteBreaks.fill(0);
				_mistBatchCounts.fill(0);
				struct QueueTally
				{
					std::array<uint32_t, 10>& draws;
					const Profiler& counter;
					size_t kind;
					uint64_t before;
					~QueueTally() { draws.at(kind) += static_cast<uint32_t>(counter.DrawsCounted() - before); }
				};
				// The screen sprites that follow each other are drawn together (FlushSprites), in their order; anything
				// else first draws the sprites kept before it. Those draws are the sprites'
				const auto flushSprites = [this, &profiler](bool atTheEnd = false) {
					// (frame stats) a run ended by what comes next in the queue, or by its end
					if (!_spriteBatch.empty())
					{
						++_spriteBreaks.at(atTheEnd ? 4 : 3);
					}
					const auto before = profiler.DrawsCounted();
					FlushSprites();
					_queueDraws.at(static_cast<size_t>(graphics::QueueKind::Sprites)) +=
					    static_cast<uint32_t>(profiler.DrawsCounted() - before);
				};
				// the mists that follow each other likewise (FlushMists)
				const auto flushMists = [this, &profiler]() {
					const auto before = profiler.DrawsCounted();
					FlushMists();
					_queueDraws.at(static_cast<size_t>(graphics::QueueKind::Mists)) +=
					    static_cast<uint32_t>(profiler.DrawsCounted() - before);
				};
				for (size_t e = 0; e < drained.size(); ++e)
				{
					const auto& instance = *drained[e].item;
					_spriteBatching = instance.sprite != entt::null || instance.leashMarker >= 0 || instance.dust >= 0 ||
					                  instance.playerDust >= 0 || instance.dustPool || instance.smoke >= 0;
					if (!_spriteBatching)
					{
						flushSprites();
					}
					_mistBatching = instance.mist >= 0;
					if (!_mistBatching)
					{
						flushMists();
					}
					const QueueTally tally {.draws = _queueDraws,
					                        .counter = profiler,
					                        .kind = static_cast<size_t>(graphics::QueueKindOf(instance)),
					                        .before = profiler.DrawsCounted()};
					if (instance.cloud >= 0)
					{
						DrawCloud(k_Blended, *desc.camera, static_cast<uint32_t>(instance.cloud));
						continue;
					}
					if (instance.rain >= 0)
					{
						DrawRainTile(k_Blended, static_cast<uint32_t>(instance.rain));
						continue;
					}
					if (instance.snow >= 0)
					{
						DrawSnowTile(k_Blended, static_cast<uint32_t>(instance.snow));
						continue;
					}
					if (instance.boat >= 0)
					{
						DrawBoatSprite(k_Blended, static_cast<uint32_t>(instance.boat));
						continue;
					}
					if (instance.ripple >= 0)
					{
						DrawInfluenceRipple(k_Blended, static_cast<uint32_t>(instance.ripple), desc.clock.frameGameMs);
						continue;
					}
					if (instance.introLight >= 0)
					{
						DrawIntroLight(k_Blended, *desc.camera, desc.overlay.introLight);
						continue;
					}
					if (instance.gestureIcon >= 0)
					{
						DrawGestureIcon(k_Blended, *desc.camera,
						                desc.overlay.gestureIcons[static_cast<size_t>(instance.gestureIcon)]);
						continue;
					}
					if (instance.didYouKnow >= 0)
					{
						DrawDidYouKnowBubble(k_Blended, *desc.camera, desc.overlay);
						continue;
					}
					if (instance.villagerName >= 0)
					{
						DrawVillagerName(k_Blended, *desc.camera,
						                 desc.overlay.villagerNames[static_cast<size_t>(instance.villagerName)]);
						continue;
					}
					if (instance.tribalPower >= 0)
					{
						DrawTribalPower(k_Blended, *tribalPower[static_cast<size_t>(instance.tribalPower)]);
						continue;
					}
					if (instance.vortexOver >= 0)
					{
						// a vortex's Z object: its effect over the land, every surface of it
						for (const auto& surface : frameParticles.vortexOver[static_cast<size_t>(instance.vortexOver)].surfaces)
						{
							DrawParticleSurface(k_Blended, surface);
						}
						continue;
					}
					if (instance.globe >= 0)
					{
						// a globe's draw from DrawGlobes: none is queued today, and its draw comes with the list's first feed
						continue;
					}
					if (instance.particleItem.has_value())
					{
						const auto& item = *instance.particleItem;
						switch (item.kind)
						{
						case particles::draw::ItemKind::Sprite:
						{
							// a Sorted effect's sprite, drawn from its Z object; the next entries that are sprites too go in
							// the same call (DrawParticleSprites keeps their order and batches only equal materials)
							sprites.clear();
							sprites.push_back(particleSorted.sprites[item.index].atom);
							while (e + 1 < drained.size())
							{
								const auto& next = drained[e + 1].item->particleItem;
								if (!next.has_value() || next->kind != particles::draw::ItemKind::Sprite)
								{
									break;
								}
								++e;
								sprites.push_back(particleSorted.sprites[next->index].atom);
							}
							DrawParticleSprites(sprites, *desc.camera, k_Blended);
							break;
						}
						case particles::draw::ItemKind::Mesh:
							drawAtom(renderCtx.particleAtoms[item.index], k_Blended);
							break;
						case particles::draw::ItemKind::Chain:
							// the chain's Z object callback
							DrawParticleChain(k_Blended, *desc.camera, particleSorted.chains[item.index].chain);
							break;
						case particles::draw::ItemKind::Surface:
							// a sheet of light's Z object, the only surface queued on its own
							DrawParticleSurface(k_Blended, frameParticles.lightSheets[item.index]);
							break;
						case particles::draw::ItemKind::Shell:
							// a glowing shell's Z object, over its object as it is drawn this frame
							DrawParticleShell(k_Blended, *desc.camera, particleShells[item.index]);
							break;
						case particles::draw::ItemKind::Mist:
						case particles::draw::ItemKind::Fragment:
							// not queued on their own: the mists come through mists::Submit, the pieces are drawn at once
							// (DrawParticleFragment), as the effects' surfaces are (DrawParticleSurface)
							break;
						}
						continue;
					}
					if (instance.queuedEffect >= 0)
					{
						// the Queued effect's Z object callback
						drawOrderedEffect(particleQueued[static_cast<size_t>(instance.queuedEffect)], k_Blended);
						continue;
					}
					if (instance.mist >= 0)
					{
						DrawMist(k_Blended, *desc.camera, static_cast<uint32_t>(instance.mist));
						continue;
					}
					if (instance.smoke >= 0)
					{
						DrawChimneySmoke(k_Blended, *desc.camera, static_cast<uint32_t>(instance.smoke));
						continue;
					}
					if (instance.leashSmoke >= 0)
					{
						DrawLeashPostSmoke(k_Blended, *desc.camera, static_cast<uint32_t>(instance.leashSmoke));
						continue;
					}
					if (instance.leashCollar >= 0)
					{
						DrawLeashPostCollar(k_Blended, static_cast<uint32_t>(instance.leashCollar));
						continue;
					}
					if (instance.lightColumn >= 0)
					{
						DrawLightColumn(k_Blended, static_cast<uint32_t>(instance.lightColumn));
						continue;
					}
					if (instance.lightbulbGlow >= 0)
					{
						DrawLightbulbGlow(k_Blended, *desc.camera, static_cast<uint32_t>(instance.lightbulbGlow));
						continue;
					}
					if (instance.creedGlow >= 0)
					{
						DrawCreedGlow(k_Blended, *desc.camera, static_cast<uint32_t>(instance.creedGlow));
						continue;
					}
					if (instance.sprite != entt::null)
					{
						const auto& [sprite, transform] =
						    spriteRegistry.Get<const ecs::components::Sprite, const ecs::components::Transform>(
						        instance.sprite);
						drawSprite(instance.sprite, sprite, transform, k_Blended);
						continue;
					}
					if (instance.leashMarker >= 0)
					{
						drawLeashMarker(k_Blended);
						continue;
					}
					if (instance.dust >= 0)
					{
						drawDust(_frameDust[static_cast<size_t>(instance.dust)], k_Blended);
						continue;
					}
					if (instance.playerDust >= 0)
					{
						drawPlayerDust(_framePlayerDust[static_cast<size_t>(instance.playerDust)], k_Blended);
						continue;
					}
					if (instance.dustPool)
					{
						for (const auto& puff : _frameDust)
						{
							drawDust(puff, k_Blended);
						}
						continue;
					}
					if (!instance.IsModel())
					{
						continue;
					}
					drawInstance(instance, k_Blended);
					// the hand's draw: after the hand's mesh and the held object, the spell in the hand draws the hand's
					// effects at once, in their own order (manager::HandEffects, DrawPath::Immediate). The held object is not
					// drawn from the hand's entry here (inferred: no visible difference, it is opaque and drawn before)
					if (instance.meshId == ecs::components::Hand::k_MeshId && !instance.fading && !handEffectsDrawn)
					{
						handEffectsDrawn = true;
						for (const auto& effect : particleHand)
						{
							drawOrderedEffect(effect, k_Blended);
						}
					}
				}
				flushSprites(true);
				_spriteBatching = false;
				flushMists();
				_mistBatching = false;
			}
			profiler.End(Profiler::Stage::ModelsQueue);
			// The effects' ribbons and surfaces, the rain tiles, the boat's sprites and the
			// clouds are no longer groups of their own: they all went at once or through the queue above. The shadows on the
			// objects went with their objects: right after each one drawn at once, inside the Z object of each queued one
			// (RendererShadows.cpp). A receiver not drawn this frame (out of view, faded out, past the queue's 2048) gets none,
			// as the tail of a Draw that did not run
			ClearShadowReceivers();

			// Debug
			if (desc.viewId == graphics::RenderPass::Main)
			{
				if (renderCtx.boundingBox)
				{
					const auto boundBoxOffset = static_cast<uint32_t>(renderCtx.instanceUniforms.size() / 2);
					const auto boundBoxCount = static_cast<uint32_t>(renderCtx.instanceUniforms.size() / 2);
					renderCtx.boundingBox->GetVertexBuffer().Bind();
					bgfx::setInstanceDataBuffer(toBgfx(renderCtx.instanceUniformBuffer), boundBoxOffset, boundBoxCount);
					bgfx::setState(k_BgfxDefaultStateInvertedZ | BGFX_STATE_PT_LINES);
					debugShaderInstanced->Submit(static_cast<bgfx::ViewId>(desc.viewId));
				}
				if (renderCtx.footpaths)
				{
					renderCtx.footpaths->GetVertexBuffer().Bind();
					bgfx::setState(k_BgfxDefaultStateInvertedZ | BGFX_STATE_PT_LINES);
					debugShader->Submit(static_cast<bgfx::ViewId>(desc.viewId));
				}
				if (renderCtx.streams)
				{
					renderCtx.streams->GetVertexBuffer().Bind();
					bgfx::setState(k_BgfxDefaultStateInvertedZ | BGFX_STATE_PT_LINES);
					debugShader->Submit(static_cast<bgfx::ViewId>(desc.viewId));
				}
			}
		}

		{
			auto subSection =
			    profiler.BeginScoped(desc.viewId == RenderPass::Reflection ? Profiler::Stage::ReflectionDrawSprites
			                                                               : Profiler::Stage::MainPassDrawSprites);

			// In the main pass the sprites went through the back-to-front list with the blended models
			if (desc.drawSprites && !spritesSorted)
			{
				using namespace ecs::components;

				const auto& registry = Locator::entitiesRegistry::value();
				registry.Each<const Sprite, const Transform>(
				    [&drawSprite, &desc](entt::entity entity, const Sprite& sprite, const Transform& transform) {
					    drawSprite(entity, sprite, transform, desc.viewId);
				    },
				    entt::exclude<ecs::components::Unavailable>);
				for (const auto& puff : _frameDust)
				{
					drawDust(puff, desc.viewId);
				}
				for (const auto& pool : _framePlayerDust)
				{
					drawPlayerDust(pool, desc.viewId);
				}
				drawLeashMarker(desc.viewId);
			}
		}
	}

	if (desc.drawSky && desc.viewId == graphics::RenderPass::Main)
	{
		if (!mistsSorted)
		{
			// without the entities the models' section did not drain the queue: the mists join the clouds in it here and
			// it is drained; nothing else can be in it
			for (const auto& [key, index] : _preMists) // collected by PreDraw
			{
				sorted.Submit({.mist = static_cast<int>(index)}, key);
			}
			for (const auto& entry : sorted.Drain())
			{
				if (entry.item->cloud >= 0)
				{
					DrawCloud(graphics::RenderPass::MainBlended, *desc.camera, static_cast<uint32_t>(entry.item->cloud));
				}
				else if (entry.item->mist >= 0)
				{
					DrawMist(graphics::RenderPass::MainBlended, *desc.camera, static_cast<uint32_t>(entry.item->mist));
				}
			}
		}
		DrawSun(graphics::RenderPass::MainBlended, *desc.camera, true, desc.clock.frameGameMs);
	}

	// Enable stats or debug text.
	auto debugMode = BGFX_DEBUG_NONE;
	if (_bgfxDebug)
	{
		debugMode |= BGFX_DEBUG_STATS;
	}
	if (desc.wireframe)
	{
		debugMode |= BGFX_DEBUG_WIREFRAME;
	}
	if (_bgfxProfile)
	{
		debugMode |= BGFX_DEBUG_PROFILER;
	}
	bgfx::setDebug(debugMode);
}

void Renderer::Frame() noexcept
{
	// (debug, OPENBLACK_HITCH_TRACE=1) a slow renderer frame told with its parts' times and what bgfx made or let go in
	// it (Debug/HitchTrace.h)
	static const bool k_HitchTrace = [] {
		const char* value = std::getenv("OPENBLACK_HITCH_TRACE");
		return value != nullptr && value[0] == '1';
	}();
	using HitchClock = std::chrono::steady_clock;
	auto partEnd = k_HitchTrace ? HitchClock::now() : HitchClock::time_point {};
	debug::hitch_trace::Parts parts;
	// each part's time since the last part ended, only with the trace on
	const auto timePart = [&partEnd](double& part) {
		const auto now = HitchClock::now();
		part = std::chrono::duration<double, std::milli>(now - partEnd).count();
		partEnd = now;
	};
	SubmitOpaqueAlpha();
	if (k_HitchTrace)
	{
		timePart(parts.opaqueAlpha);
	}
	// The frame kept aside: its passes' target set and its copy to the window submitted before bgfx takes the frame (the
	// views run in their order, the copy before the debug windows and the alpha pass), and the read-backs asked of the
	// frame on the screen. After the game's draw, so a screenshot drawn aside this frame is known
	SubmitShownFrame();
	if (k_HitchTrace)
	{
		timePart(parts.shownFrame);
	}
	// Advance to next frame. Process submitted rendering primitives.
	const auto frame = bgfx::frame();
	++_framesDrawn;
	if (k_HitchTrace)
	{
		timePart(parts.bgfxFrame);
	}
	_shaderManager->FrameEnded();
	_offscreenShots->FrameEnded(frame, _bgfxCallback->failures, _bgfxCallback->pictures);
	_shownTargets->FrameEnded(frame, _bgfxCallback->pictures);
	_atmosGlowTargets->FrameEnded();
	if (k_HitchTrace)
	{
		timePart(parts.frameEnded);
		if (!_hitchFirstFrame.has_value())
		{
			_hitchFirstFrame = partEnd;
		}
		const auto* stats = bgfx::getStats();
		const debug::hitch_trace::Counts now {
		    .shaders = stats->numShaders,
		    .programs = stats->numPrograms,
		    .textures = stats->numTextures,
		    .vertexBuffers = stats->numVertexBuffers,
		    .indexBuffers = stats->numIndexBuffers,
		    .dynamicVertexBuffers = stats->numDynamicVertexBuffers,
		    .dynamicIndexBuffers = stats->numDynamicIndexBuffers,
		    .frameBuffers = stats->numFrameBuffers,
		    .uniforms = stats->numUniforms,
		    .vertexLayouts = stats->numVertexLayouts,
		    .textureMemory = stats->textureMemoryUsed,
		    .targetMemory = stats->rtMemoryUsed,
		    .draws = stats->numDraw,
		    .transientVertices = stats->transientVbUsed,
		    .transientIndices = stats->transientIbUsed,
		};
		if (debug::hitch_trace::Total(parts) > debug::hitch_trace::k_HitchMs)
		{
			const double waitMs = static_cast<double>(stats->waitRender) * 1000.0 / static_cast<double>(stats->cpuTimerFreq);
			const double since = std::chrono::duration<double>(partEnd - *_hitchFirstFrame).count();
			SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "{}",
			                   debug::hitch_trace::Line(_framesDrawn, since, bgfx::getRendererName(bgfx::getRendererType()),
			                                            parts, waitMs, _hitchLast, now));
		}
		_hitchLast = now;
	}
}

void Renderer::SubmitShownFrame()
{
	// The pictures asked of the frame on the screen: its target is read back as this frame begins, before this frame
	// draws into the other one
	for (auto& readBack : _shownFrames.TakeReadBacks())
	{
		if (_shownTargets->Made())
		{
			_shownTargets->ReadBack(readBack.target, std::move(readBack.name));
		}
		else
		{
			_bgfxCallback->failures.Record(readBack.name, "the frame on the screen is no longer kept");
		}
	}
	const bool asked = std::exchange(_keepShownFrame, false);
	// Why a frame asked for can't be kept, if it can't
	const auto refusal = [this]() -> const char* {
		if ((_bgfxReset & BGFX_RESET_MSAA_MASK) != 0)
		{
			return "the window is multisampled";
		}
		if (_offscreenShots->Redirected())
		{
			return "the frame is drawn aside for a screenshot";
		}
		if (_backBufferSize.x == 0 || _backBufferSize.y == 0)
		{
			return "the window has no size";
		}
		if (!ShownFrameTargets::Supported())
		{
			return "this renderer can't blit and read back textures, or draw into BGRA8 and D24S8 targets";
		}
		return nullptr;
	};
	// Not asked: nothing more is done or asked of bgfx than before the frames could be kept
	const char* refused = asked ? refusal() : nullptr;
	// (debug) why a frame asked for is not kept, once a reason
	if (refused != nullptr && log_once::First(std::string("shown-frame-refused: ") + refused))
	{
		spdlog::get("graphics")->debug("Shown frames: frame {} not kept: {}", _framesDrawn, refused);
	}
	const bool keep = asked && refused == nullptr;
	if (!keep)
	{
		// The frame is drawn to the window as before; the targets go once no read-back needs them
		if (!_shownTargets->Reading())
		{
			_shownTargets->Release();
			_shownFrames.Forget();
		}
		SubmitAtmosGlowStep(std::nullopt);
		return;
	}
	if (_shownTargets->Make(_backBufferSize))
	{
		spdlog::get("graphics")
		    ->debug("Shown frames: kept from frame {}, targets made at {}x{}", _framesDrawn, _backBufferSize.x,
		            _backBufferSize.y);
		_shownFrames.Forget();
	}
	const auto target = _shownFrames.Drawn(_framesDrawn);
	_shownTargets->Redirect(target);
	SubmitShownFrameCopy(_shownTargets->Colour(target));
	SubmitAtmosGlowStep(_shownTargets->Colour(target));
}

void Renderer::SubmitShownFrameCopy(TextureHandle colour)
{
	// The target to the window, each pixel its own texel: the same size, no filtering, no blending, white vertices, so
	// every channel's 8 bits come out as they went in
	const auto viewId = static_cast<bgfx::ViewId>(graphics::RenderPass::ShownFrameCopy);
	bgfx::setViewFrameBuffer(viewId, BGFX_INVALID_HANDLE);
	bgfx::setViewClear(viewId, BGFX_CLEAR_NONE);
	bgfx::setViewRect(viewId, 0, 0, _backBufferSize.x, _backBufferSize.y);
	const glm::mat4 identity(1.0f);
	bgfx::setViewTransform(viewId, glm::value_ptr(identity), glm::value_ptr(identity));
	struct CopyVertex
	{
		float x;
		float y;
		float u;
		float v;
		uint32_t colour;
	};
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
	    .end();
	// The target's first row is the top of the screen, or its bottom where textures start at the bottom
	const bool bottomUp = bgfx::getCaps()->originBottomLeft;
	const float top = bottomUp ? 1.0f : 0.0f;
	const float bottom = 1.0f - top;
	constexpr uint32_t k_White = 0xFFFFFFFFu;
	const std::array<CopyVertex, 6> quad {{{-1.0f, 1.0f, 0.0f, top, k_White},
	                                       {1.0f, 1.0f, 1.0f, top, k_White},
	                                       {1.0f, -1.0f, 1.0f, bottom, k_White},
	                                       {-1.0f, 1.0f, 0.0f, top, k_White},
	                                       {1.0f, -1.0f, 1.0f, bottom, k_White},
	                                       {-1.0f, -1.0f, 0.0f, bottom, k_White}}};
	const auto count = static_cast<uint32_t>(quad.size());
	if (bgfx::getAvailTransientVertexBuffer(count, layout) < count)
	{
		return;
	}
	bgfx::TransientVertexBuffer buffer;
	bgfx::allocTransientVertexBuffer(&buffer, count, layout);
	std::memcpy(buffer.data, quad.data(), sizeof(quad));
	bgfx::setVertexBuffer(0, &buffer);
	bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
	const auto* program = _shaderManager->GetShader("Interface");
	// The target's colour texture samples its texels as they are (point sampling, clamped)
	program->SetTextureSampler("s_texture", 0, colour);
	program->Submit(viewId);
}

void Renderer::SubmitOpaqueAlpha() const
{
	if (_resolution.x == 0 || _resolution.y == 0)
	{
		return;
	}
	// (openblack engine) every view before this one may leave the backbuffer's alpha below 1 (the blended models,
	// sprites, ImGui), and bgfx's Vulkan swapchain is composited with it when the driver offers it
	// (VK_COMPOSITE_ALPHA_INHERIT / PRE_MULTIPLIED, renderer_vk.cpp:7305): the desktop then shows through. A full-screen
	// quad writing only the alpha (no RGB, no depth test or write, no blending) makes it 1 without changing the image
	const auto viewId = static_cast<bgfx::ViewId>(graphics::RenderPass::OpaqueAlpha);
	bgfx::setViewClear(viewId, BGFX_CLEAR_NONE);
	bgfx::setViewRect(viewId, 0, 0, _resolution.x, _resolution.y);
	const glm::mat4 identity(1.0f);
	bgfx::setViewTransform(viewId, glm::value_ptr(identity), glm::value_ptr(identity));
	constexpr uint32_t k_OpaqueWhite = 0xFFFFFFFFu;
	const std::array<ScreenRectVertex, 6> quad {{{-1.0f, 1.0f, 0.5f, k_OpaqueWhite},
	                                             {1.0f, 1.0f, 0.5f, k_OpaqueWhite},
	                                             {1.0f, -1.0f, 0.5f, k_OpaqueWhite},
	                                             {-1.0f, 1.0f, 0.5f, k_OpaqueWhite},
	                                             {1.0f, -1.0f, 0.5f, k_OpaqueWhite},
	                                             {-1.0f, -1.0f, 0.5f, k_OpaqueWhite}}};
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
	    .end();
	const auto count = static_cast<uint32_t>(quad.size());
	if (bgfx::getAvailTransientVertexBuffer(count, layout) < count)
	{
		return;
	}
	bgfx::TransientVertexBuffer buffer;
	bgfx::allocTransientVertexBuffer(&buffer, count, layout);
	std::memcpy(buffer.data, quad.data(), sizeof(quad));
	bgfx::setVertexBuffer(0, &buffer);
	bgfx::setState(BGFX_STATE_WRITE_A);
	_shaderManager->GetShader("DebugLine")->Submit(viewId);
}

void Renderer::RequestScreenshot(const std::filesystem::path& filepath) noexcept
{
	const bool minimised = Locator::windowing::has_value() && Locator::windowing::value().IsMinimised();
	const auto size = Locator::windowing::has_value() ? glm::u16vec2(Locator::windowing::value().GetSize()) : glm::u16vec2(0);
	constexpr uint64_t k_ReadBackCaps = BGFX_CAPS_TEXTURE_READ_BACK | BGFX_CAPS_TEXTURE_BLIT;
	const bool canReadBack = (bgfx::getCaps()->supported & k_ReadBackCaps) == k_ReadBackCaps;
	// Vulkan lets go of the window's buffers while it is minimised, where the other renderers keep drawing into them
	const bool screenDropped = bgfx::getRendererType() == bgfx::RendererType::Vulkan;
	switch (const auto plan = PlanScreenshot(screenDropped, minimised, canReadBack, size); plan.route)
	{
	case ScreenshotRoute::Screen:
	{
		const bgfx::FrameBufferHandle mainBackbuffer = BGFX_INVALID_HANDLE;
		bgfx::requestScreenShot(mainBackbuffer, filepath.string().c_str());
		break;
	}
	case ScreenshotRoute::Offscreen:
		SPDLOG_LOGGER_INFO(spdlog::get("graphics"), "The window is minimised: drawing the frame aside for {}",
		                   filepath.string());
		_offscreenShots->Begin(filepath, size);
		break;
	case ScreenshotRoute::Refused:
		SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "No screenshot at {}: {}", filepath.string(), plan.why);
		_bgfxCallback->failures.Record(filepath.string(), plan.why);
		break;
	}
}

std::optional<std::string> Renderer::TakeScreenshotFailure(const std::filesystem::path& filepath) noexcept
{
	auto failure = _bgfxCallback->failures.Take(filepath.string());
	if (failure.has_value())
	{
		_bgfxCallback->pictures.Forget(filepath.string());
	}
	return failure;
}

void Renderer::RequestScreenPicture(const std::string& name, graphics::ScreenPicturer picturer) noexcept
{
	_bgfxCallback->pictures.Ask(name, std::move(picturer));
	RequestScreenshot(name);
}

std::optional<std::vector<uint8_t>> Renderer::TakeScreenPicture(const std::string& name) noexcept
{
	return _bgfxCallback->pictures.Take(name);
}

std::optional<std::string> Renderer::AskShownFramePicture(graphics::ScreenPicturer picturer) noexcept
{
	auto asked = _shownFrames.Ask(_framesDrawn);
	if (!asked.has_value())
	{
		return std::nullopt;
	}
	// The first picture asked of the frame reads it back as the next frame begins; the others share it
	if (asked->first)
	{
		_bgfxCallback->pictures.Ask(asked->name, std::move(picturer));
	}
	return std::move(asked->name);
}

bool Renderer::PresentOverShownFrame(const std::function<void()>& draw) noexcept
{
	const auto onScreen = ShownFrames::OnScreen(_framesDrawn);
	const auto target = onScreen.has_value() ? _shownFrames.Holding(*onScreen) : std::nullopt;
	if (!target.has_value() || !_shownTargets->Made())
	{
		return false;
	}
	// Only the copy and draw's views are submitted: the game's passes draw nothing, so the kept frame stays as it was for
	// the pictures asked of it. The frames drawn are not counted, as the game's last frame is still the one kept on the
	// screen. Draw's views must come after the copy's (RenderPass::Cursor)
	SubmitShownFrameCopy(_shownTargets->Colour(*target));
	draw();
	SubmitOpaqueAlpha();
	static_cast<void>(bgfx::frame());
	return true;
}

bool Renderer::ShownFrameKept() const noexcept
{
	const auto frame = ShownFrames::OnScreen(_framesDrawn);
	return frame.has_value() && _shownFrames.Holding(*frame).has_value();
}
