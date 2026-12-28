/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "Gui.h"

#include <cinttypes>
#include <cmath>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>

#include <bgfx/embedded_shader.h>
// BGFX has support for WSL to use windows d3d. We disable it here from the BGFX_EMBEDDED_SHADER macro.
#if BX_PLATFORM_LINUX
#undef BGFX_EMBEDDED_SHADER_DXBC
#define BGFX_EMBEDDED_SHADER_DXBC(...)
#endif
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
#include <bx/math.h>
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif
#include <LHVM.h>
#include <SDL.h>
#include <SaveSlots.h>
#include <WorldReader.h>
#include <bx/timer.h>
#include <glm/common.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/compatibility.hpp>
#include <imgui.h>
#include <imgui_impl_sdl2.h>
#include <imgui_internal.h>
#include <imgui_stdlib.h>
#include <imgui_user.h>
#include <spdlog/spdlog.h>

#include "3D/Billboard.h"
#include "3D/DayNightClock.h"
#include "3D/FlatLand.h"
#include "3D/LandLight.h"
#include "3D/SkyType.h"
#include "3D/TempleInteriorInterface.h"
#include "Advisors.h"
#include "Animals.h"
#include "Artefacts.h"
#include "Audio.h"
#include "Audio/Audio.h"
#include "AudioBanks.h"
#include "CHLApi.h"
#include "Camera.h"
#include "Camera/Camera.h"
#include "Camera/ScreenPoint.h"
#include "Camera/ScriptCamera.h"
#include "Common/FramePace.h"
#include "ComputerHands.h"
#include "Consciences.h"
#include "Console.h"
#include "CreatureSpawner.h"
#include "Disciples.h"
#include "ECS/AnimalAnimations.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/CreaturePictures.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/LionMaze.h"
#include "ECS/Components/LivingAction.h"
#include "ECS/Components/PuzzleGame.h"
#include "ECS/Components/SkeletalAnimation.h"
#include "ECS/Components/TattooMenuCreature.h"
#include "ECS/Components/TotemPuzzle.h"
#include "ECS/Components/Town.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/TreePuzzle.h"
#include "ECS/Components/Villager.h"
#include "ECS/Components/VillagerLabel.h"
#include "ECS/CreatureWebPageWriter.h"
#include "ECS/Effects/Reactions.h"
#include "ECS/MissionaryBoat.h"
#include "ECS/PlayerCreature.h"
#include "ECS/Registry.h"
#include "ECS/SaveTriggers.h"
#include "ECS/SavedSlot.h"
#include "ECS/Systems/DayNightClockSystemInterface.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/LeashSystemInterface.h"
#include "ECS/Systems/LivingActionSystemInterface.h"
#include "ECS/Systems/MapScriptSystemInterface.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "ECS/Systems/PlayerProfileSystemInterface.h"
#include "ECS/Systems/PlayerSystemInterface.h"
#include "ECS/Systems/RenderingSystemInterface.h"
#include "ECS/Systems/SaveGameSystemInterface.h"
#include "ECS/Systems/ScreenshotRequestSystemInterface.h"
#include "ECS/Systems/ScriptControlSystemInterface.h"
#include "ECS/Systems/SkySystemInterface.h"
#include "ECS/Systems/TattooEditorSystemInterface.h"
#include "ECS/Town/AbodeQueries.h"
#include "ECS/Town/TownBelief.h"
#include "ECS/Town/Wonders.h"
#include "ECS/TownDesire.h"
#include "ECS/TreePuzzleRules.h"
#include "ECS/VillagerAge.h"
#include "Editor/EditorWindow.h"
#include "EngineConfig.h"
#include "FileDialogWindow.h"
#include "FileSystem/FileSystemInterface.h"
#include "FrameCounter.h"
#include "Game.h"
#include "GameHost.h"
#include "Gestures.h"
#include "Graphics/GraphicsHandleBgfx.h"
#include "Graphics/KeyOrMouseLayout.h"
#include "Graphics/RendererInterface.h"
#include "Graphics/ShieldDomes.h"
#include "GroundProbe.h"
#include "Gui/CreatureCaveScreen.h"
#include "Gui/GameInterface.h"
#include "Gui/TextDatabase.h"
#include "HabitatView.h"
#include "Help/HelpSystem.h"
#include "Help/SpeedIndicator.h"
#include "Help/ToolTips.h"
#include "ImGuiUtils.h"
#include "InfoConstants.h"
#include "Input/InputReplay.h"
#include "IslandLoad.h"
#include "KeyBindingsWindow.h"
#include "LHVMViewer.h"
#include "LandIsland.h"
#include "Locator.h"
#include "Magic.h"
#include "MeshViewer.h"
#include "ModGroundOverlay.h"
#include "ModLoaderStatus.h"
#include "ModsWindow.h"
#include "Moon.h"
#include "Music.h"
#include "PathFinding.h"
#include "Physics.h"
#include "Profiler.h"
#include "Resources/ResourcesInterface.h"
#include "Scripts.h"
#include "Temple.h"
#include "TestbedScenarios.h"
#include "TextureViewer.h"
#include "Visual/DetailLevel.h"
#ifdef OPENBLACK_BINK_DECODER
#include "VideoViewer.h"
#include "Villagers.h"
#endif
#include "VillagerOverlayColour.h"
#include "Vortices.h"
#include "Weather.h"
#include "Windowing/WindowingInterface.h"
#include "Worship/TownCentreSpellIcon.h"

// Turn off formatting because it adds spaces which break the stringifying
// clang-format off
// NOLINTNEXTLINE(bugprone-macro-parentheses)
#define IMGUI_SHADER_DIR imgui/
// clang-format on
#define SHADER_NAME vs_imgui_image
#define SHADER_DIR IMGUI_SHADER_DIR
#include "Graphics/ShaderIncluder.h"
#define SHADER_DIR IMGUI_SHADER_DIR
#define SHADER_NAME fs_imgui_image
#include "Graphics/ShaderIncluder.h"

#define SHADER_NAME vs_ocornut_imgui
#define SHADER_DIR IMGUI_SHADER_DIR
#include "Graphics/ShaderIncluder.h"
#define SHADER_NAME fs_ocornut_imgui
#define SHADER_DIR IMGUI_SHADER_DIR
#include "Graphics/ShaderIncluder.h"

using namespace openblack;
using namespace openblack::debug::gui;

namespace
{
const std::array<bgfx::EmbeddedShader, 5> k_EmbeddedShaders = {{
    BGFX_EMBEDDED_SHADER(vs_ocornut_imgui),
    BGFX_EMBEDDED_SHADER(fs_ocornut_imgui),
    BGFX_EMBEDDED_SHADER(vs_imgui_image),
    BGFX_EMBEDDED_SHADER(fs_imgui_image),

    BGFX_EMBEDDED_SHADER_END(),
}};

/// What "Lands & Saves" reaches of the game: its land loads, the script machine, and the first player's creature
class IslandLoadOfGame
{
public:
	explicit IslandLoadOfGame(GameHost& game)
	    : _game(game)
	{
	}

	bool LoadMap(const std::filesystem::path& path) { return _game.LoadMap(path); }
	bool ChangeLand(const std::filesystem::path& path) { return _game.ChangeLand(path); }
	void StopAllTasks()
	{
		if (Locator::vm::has_value())
		{
			Locator::vm::value().StopAllTasks();
		}
	}
	void StartScript(const std::string& name)
	{
		if (Locator::vm::has_value())
		{
			Locator::vm::value().StartScript(name, lhvm::ScriptType::All);
		}
	}
	bool StartScriptAtRunOf(const std::string& name, const std::string& callee)
	{
		if (!Locator::vm::has_value())
		{
			return false;
		}
		auto& vm = Locator::vm::value();
		const auto step = vm.FindRunOfScript(name, callee);
		return step.has_value() && vm.StartScriptAt(name, lhvm::ScriptType::All, *step) != 0;
	}
	[[nodiscard]] std::optional<glm::vec3> TempleCreatureHome() const
	{
		return ecs::player_creature::TemplePenOf(PlayerNames::PLAYER_ONE);
	}
	std::optional<entt::entity> LoadMyCreature(glm::vec3 home)
	{
		const auto creature = ecs::player_creature::LoadMyCreature(glm::vec2(home.x, home.z));
		return creature != entt::null ? std::optional(creature) : std::nullopt;
	}
	void KnowAllLeashes(entt::entity creature)
	{
		if (Locator::leashSystem::has_value())
		{
			auto& leash = Locator::leashSystem::value();
			leash.SetKnown(creature, LeashType::Evil, true);
			leash.SetKnown(creature, LeashType::Rope, true);
			leash.SetKnown(creature, LeashType::Good, true);
		}
	}
	void SetCreatureStage(entt::entity creature, int32_t stage)
	{
		ecs::player_creature::SetDevelopmentStage(Locator::entitiesRegistry::value(), creature, stage);
	}
	void Log(const std::string& line) { SPDLOG_LOGGER_INFO(spdlog::get("game"), "{}", line); }

private:
	GameHost& _game;
};

/// The debug bar's Windows menu, by the game's systems; a window no group names is listed under the last one
constexpr std::array<std::string_view, 8> k_WindowGroups {"World",   "Living", "Magic", "Audio and Video",
                                                          "Scripts", "Assets", "Tools", "Other"};

/// The group of the Windows menu a debug window is listed in, by its name
[[nodiscard]] std::string_view WindowGroupOf(std::string_view window) noexcept
{
	struct Entry
	{
		std::string_view window;
		std::string_view group;
	};
	constexpr std::array k_Entries {
	    Entry {.window = "Land Island", .group = "World"},
	    Entry {.window = "Path Finding", .group = "World"},
	    Entry {.window = "Editor", .group = "World"},
	    Entry {.window = "Physics", .group = "World"},
	    Entry {.window = "Weather", .group = "World"},
	    Entry {.window = "Moon", .group = "World"},
	    Entry {.window = "Camera", .group = "World"},
	    Entry {.window = "Villagers", .group = "Living"},
	    Entry {.window = "Animals", .group = "Living"},
	    Entry {.window = "Disciples", .group = "Living"},
	    Entry {.window = "Creature Spawner", .group = "Living"},
	    Entry {.window = "Consciences", .group = "Living"},
	    Entry {.window = "Advisors", .group = "Living"},
	    Entry {.window = "Computer hands", .group = "Living"},
	    Entry {.window = "Magic", .group = "Magic"},
	    Entry {.window = "Vortices", .group = "Magic"},
	    Entry {.window = "Artefacts", .group = "Magic"},
	    Entry {.window = "Gestures", .group = "Magic"},
	    Entry {.window = "Citadel", .group = "Magic"},
	    Entry {.window = "Audio Player", .group = "Audio and Video"},
	    Entry {.window = "Music", .group = "Audio and Video"},
	    Entry {.window = "Audio banks", .group = "Audio and Video"},
	    Entry {.window = "Video", .group = "Audio and Video"},
	    Entry {.window = "LHVM Viewer", .group = "Scripts"},
	    Entry {.window = "Scripts", .group = "Scripts"},
	    Entry {.window = "MeshPack Viewer", .group = "Assets"},
	    Entry {.window = "Texture Viewer", .group = "Assets"},
	    Entry {.window = "Profiler", .group = "Tools"},
	    Entry {.window = "Console", .group = "Tools"},
	    Entry {.window = "Mods", .group = "Tools"},
	    Entry {.window = k_TestbedScenariosWindow, .group = "Tools"},
	    Entry {.window = "Key Bindings", .group = "Tools"},
	    Entry {.window = "File Dialog", .group = "Tools"},
	};
	const auto found = std::ranges::find(k_Entries, window, &Entry::window);
	return found != k_Entries.end() ? found->group : k_WindowGroups.back();
}

} // namespace

/// The click feedback of a setup dialog (the options, save, keyboard and multiplayer boxes): when a control tells the
/// box's control callback that it was clicked (the mouse released over the control it was pressed on, or the keyboard),
/// the original plays G_MenuButton (InGame 159) 2D with mode 3 and starts a mouse force feedback effect (not ported:
/// openblack has no force feedback). openblack's own dialogs are these ImGui menus, so each of their controls plays it
/// when it reports a click. The sample's user parameter is 0, so GAudio drops it inside the citadel.
/// Returns what it was given, to wrap the `if (ImGui::MenuItem(...))` of the menus.
bool openblack::debug::gui::MenuClick(bool activated) noexcept
{
	if (activated)
	{
		audio::PlaySoundEffect(audio::Owner::None(), 159, 3, 0, false, false, audio::SfxBank::InGame);
	}
	return activated;
}
std::unique_ptr<DebugGuiInterface> DebugGuiInterface::Create(graphics::RenderPass viewId) noexcept
{
	IMGUI_CHECKVERSION();
	auto* imgui = ImGui::CreateContext();
	ImGui::GetIO().BackendRendererName = "imgui_impl_bgfx";

	std::vector<std::unique_ptr<Window>> debugWindows;
	debugWindows.emplace_back(std::make_unique<Profiler>());
	debugWindows.emplace_back(std::make_unique<MeshViewer>());
	debugWindows.emplace_back(std::make_unique<ModsWindow>());
	debugWindows.emplace_back(std::make_unique<TextureViewer>());
	debugWindows.emplace_back(std::make_unique<Console>());
	debugWindows.emplace_back(std::make_unique<LandIsland>());
	debugWindows.emplace_back(std::make_unique<LHVMViewer>());
	debugWindows.emplace_back(std::make_unique<PathFinding>());
	debugWindows.emplace_back(std::make_unique<Audio>());
	debugWindows.emplace_back(std::make_unique<Music>());
	debugWindows.emplace_back(std::make_unique<AudioBanks>());
	debugWindows.emplace_back(std::make_unique<TempleInterior>());
	debugWindows.emplace_back(std::make_unique<Vortices>());
	debugWindows.emplace_back(std::make_unique<Artefacts>());
	debugWindows.emplace_back(std::make_unique<Disciples>());
	debugWindows.emplace_back(std::make_unique<Animals>());
	debugWindows.emplace_back(std::make_unique<Villagers>());
	debugWindows.emplace_back(std::make_unique<ComputerHands>());
	auto spawner = std::make_unique<CreatureSpawner>();
	auto& spawnerWindow = *spawner;
	debugWindows.emplace_back(std::move(spawner));
	// Closed until the testbed is loaded; it runs nothing until the game gives it its host
	auto scenarios = std::make_unique<TestbedScenarios>(spawnerWindow);
	auto& scenariosWindow = *scenarios;
	debugWindows.emplace_back(std::move(scenarios));
	// The editor owns the one Scripts panel, which the Scripts window draws while the editor is closed
	auto editorOwner = std::make_unique<editor::EditorWindow>(scenariosWindow);
	auto& editorWindow = *editorOwner;
	debugWindows.emplace_back(std::make_unique<Consciences>());
	debugWindows.emplace_back(std::make_unique<Scripts>(editorWindow));
	debugWindows.emplace_back(std::make_unique<gui::Camera>());
	debugWindows.emplace_back(std::make_unique<Weather>());
	debugWindows.emplace_back(std::make_unique<Gestures>());
	debugWindows.emplace_back(std::make_unique<KeyBindingsWindow>());
	debugWindows.emplace_back(std::make_unique<FileDialogWindow>());
	debugWindows.emplace_back(std::make_unique<Magic>());
	debugWindows.emplace_back(std::move(editorOwner));
	debugWindows.emplace_back(std::make_unique<Advisors>());
	debugWindows.emplace_back(std::make_unique<Physics>());
	debugWindows.emplace_back(std::make_unique<Moon>());
#ifdef OPENBLACK_BINK_DECODER
	debugWindows.emplace_back(std::make_unique<VideoViewer>());
#endif

	std::unique_ptr<DebugGuiInterface> gui = std::make_unique<Gui>(imgui, static_cast<bgfx::ViewId>(viewId),
	                                                               std::move(debugWindows), !Locator::windowing::has_value());

	if (Locator::windowing::has_value())
	{
		auto* handle = Locator::windowing::value().GetHandle();
		if (handle != nullptr)
		{
			if (!ImGui_ImplSDL2_InitForSDLRenderer(static_cast<SDL_Window*>(handle), nullptr))
			{
				return nullptr;
			}
		}
	}
	// The system's cursor stays hidden: the game shows the hand, and its menu its own pointer
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;

	return gui;
}

Gui::Gui(ImGuiContext* imgui, uint16_t viewId, std::vector<std::unique_ptr<Window>>&& debugWindows, bool headless) noexcept
    : _imgui(imgui)
    , _headless(headless)
    , _program(BGFX_INVALID_HANDLE)
    , _imageProgram(BGFX_INVALID_HANDLE)
    , _texture(BGFX_INVALID_HANDLE)
    , _s_tex(BGFX_INVALID_HANDLE)
    , _u_imageLodEnabled(BGFX_INVALID_HANDLE)
    , _viewId(viewId)
    , _debugWindows(std::move(debugWindows))
{
	CreateDeviceObjectsBgfx();
}

Gui::~Gui() noexcept
{
	if (!_headless)
	{
		ImGui_ImplSDL2_Shutdown();
	}
	ImGui::DestroyContext(_imgui);

	if (bgfx::isValid(toBgfx(_u_imageLodEnabled)))
	{
		bgfx::destroy(toBgfx(_u_imageLodEnabled));
	}
	if (bgfx::isValid(toBgfx(_s_tex)))
	{
		bgfx::destroy(toBgfx(_s_tex));
	}
	if (bgfx::isValid(toBgfx(_texture)))
	{
		bgfx::destroy(toBgfx(_texture));
	}
	if (bgfx::isValid(toBgfx(_imageProgram)))
	{
		bgfx::destroy(toBgfx(_imageProgram));
	}
	if (bgfx::isValid(toBgfx(_program)))
	{
		bgfx::destroy(toBgfx(_program));
	}
}

bool Gui::StealsFocus() const noexcept
{
	return _stealsFocus;
}

bool Gui::IsMouseOverWindow() const noexcept
{
	return ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantCaptureMouse;
}

void Gui::SetScale(float scale) noexcept
{
	ImGui::GetStyle().ScaleAllSizes(scale);
	ImGui::GetIO().FontGlobalScale = scale;
}

bool Gui::ProcessEvents(const SDL_Event& event) noexcept
{
	ImGui::SetCurrentContext(_imgui);

	auto takenByWindow = false;
	for (auto& window : _debugWindows)
	{
		takenByWindow = window->WindowProcessEvent(event) || takenByWindow;
	}

	ImGui_ImplSDL2_ProcessEvent(&event);
	// while a recording plays, the window's own mouse is held back, so a motion here is the recording's
	if (event.type == SDL_MOUSEMOTION && input::replay::IsPlaying())
	{
		_replayedMouse = ImVec2(static_cast<float>(event.motion.x), static_cast<float>(event.motion.y));
	}

	const auto& io = ImGui::GetIO();
	_stealsFocus = io.WantCaptureMouse || takenByWindow;
	switch (event.type)
	{
	default:
		break;
	case SDL_QUIT:
		_stealsFocus = false;
		break;
	case SDL_TEXTINPUT:
		_stealsFocus = io.WantTextInput;
		break;
	case SDL_KEYDOWN:
	case SDL_KEYUP:
		// A window's own keys, as the editor's tools, and typing in a field are kept from the game's keys
		_stealsFocus = io.WantCaptureKeyboard || takenByWindow;
		break;
	case SDL_WINDOWEVENT:
		// the window's size, and its minimising and restoring, which hold and release the game loop, always reach the game
		if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED || event.window.event == SDL_WINDOWEVENT_MINIMIZED ||
		    event.window.event == SDL_WINDOWEVENT_RESTORED)
		{
			_stealsFocus = false;
		}
		break;
	}
	return _stealsFocus;
}

bool Gui::CreateFontsTextureBgfx() noexcept
{
	// Build texture atlas
	const auto& io = ImGui::GetIO();
	unsigned char* pixels;
	int width;
	int height;
	// Load as RGBA 32-bits (75% of the memory is wasted, but
	// default font is so small) because it is more likely to
	// be compatible with user's existing shaders. If your
	// ImTextureId represent a higher-level concept than just
	// a GL texture id, consider calling GetTexDataAsAlpha8()
	// instead to save on GPU memory.
	io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);

	_texture = graphics::fromBgfx(bgfx::createTexture2D(static_cast<uint16_t>(width), static_cast<uint16_t>(height), false, 1,
	                                                    bgfx::TextureFormat::BGRA8, 0, bgfx::copy(pixels, width * height * 4)));

	return true;
}

bool Gui::CreateDeviceObjectsBgfx() noexcept
{
	// Create shaders
	const auto type = bgfx::getRendererType();
	_program = graphics::fromBgfx(
	    bgfx::createProgram(bgfx::createEmbeddedShader(k_EmbeddedShaders.data(), type, "vs_ocornut_imgui"),
	                        bgfx::createEmbeddedShader(k_EmbeddedShaders.data(), type, "fs_ocornut_imgui"), true));
	_imageProgram = graphics::fromBgfx(
	    bgfx::createProgram(bgfx::createEmbeddedShader(k_EmbeddedShaders.data(), type, "vs_imgui_image"),
	                        bgfx::createEmbeddedShader(k_EmbeddedShaders.data(), type, "fs_imgui_image"), true));

	// Create buffers
	_u_imageLodEnabled = graphics::fromBgfx(bgfx::createUniform("u_imageLodEnabled", bgfx::UniformType::Vec4));

	_s_tex = graphics::fromBgfx(bgfx::createUniform("s_tex", bgfx::UniformType::Sampler));

	CreateFontsTextureBgfx();

	return true;
}

void Gui::NewFrame() noexcept
{
	ImGui::SetCurrentContext(_imgui);
	ImGuiIO& io = ImGui::GetIO();
	// headless (no window, Noop): the SDL backend was never set up (its data is null); a fixed size instead of ImGui's
	// -1 so the layout's clamps keep a valid range
	if (_headless)
	{
		io.DisplaySize = ImVec2(1024.0f, 768.0f);
	}
	else
	{
		ImGui_ImplSDL2_NewFrame();
	}
	// (test runs) the SDL backend reads the real pointer's place every frame the window has the focus, over the
	// motions a playing recording gives: the recording's last place is given again after it, so the debug bar follows
	// the recording
	if (input::replay::IsPlaying() && _replayedMouse.has_value())
	{
		io.AddMousePosEvent(_replayedMouse->x, _replayedMouse->y);
	}
	else if (!input::replay::IsPlaying())
	{
		_replayedMouse.reset();
	}
	io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
	ImGui::NewFrame();
}

void Gui::OpenWindow(std::string_view name) noexcept
{
	for (auto& window : _debugWindows)
	{
		if (window->GetName() == name)
		{
			window->Open();
		}
	}
}

void Gui::SetGameHost(GameHost* host) noexcept
{
	_gameHost = host;
	for (auto& window : _debugWindows)
	{
		if (auto* scenarios = dynamic_cast<TestbedScenarios*>(window.get()); scenarios != nullptr)
		{
			scenarios->SetHost(host);
		}
		if (auto* land = dynamic_cast<LandIsland*>(window.get()); land != nullptr)
		{
			land->SetHost(host);
		}
	}
}

std::string Gui::ReadStartSettings() const noexcept
{
	const char* path = _imgui->IO.IniFilename;
	if (path == nullptr)
	{
		return {};
	}
	// read as ImGui's first frame reads it
	size_t size = 0;
	auto* data = static_cast<char*>(ImFileLoadToMemory(path, "rb", &size));
	if (data == nullptr)
	{
		return {};
	}
	std::string settings(data, size);
	IM_FREE(data);
	return settings;
}

void Gui::StartFromSettings(const std::string& settings) noexcept
{
	ImGui::SetCurrentContext(_imgui);
	ImGui::GetIO().IniFilename = nullptr;
	ImGui::LoadIniSettingsFromMemory(settings.c_str(), settings.size());
}

bool Gui::Loop() noexcept
{
	for (auto& window : _debugWindows)
	{
		window->WindowUpdate();
	}
	NewFrame();
	// Without debug mode the game plays as the original: no debug bar, menus, windows or readouts
	const bool debugGui = debug::frame_counter::ShowsDebugGui(Locator::config::value().debugMode);
	const bool menuBar = _menuBarVisible && debugGui;
	if (!menuBar)
	{
		// a hidden bar takes no room: the villager-name boxes no longer keep out of its way
		_menuBarSize = ImVec2(0.0f, 0.0f);
	}
	if (menuBar && ShowMenu())
	{
		// Exit option selected
		return true;
	}
	if (debugGui)
	{
		for (auto& window : _debugWindows)
		{
			window->WindowDraw();
		}
		ShowVillagerNames();
		ShowCameraPositionOverlay();
		debug::mod_ground_overlay::Draw();
		debug::ground_probe::Draw();
		if (Locator::config::value().modHabitat != 0)
		{
			if (_grassHabitat == nullptr)
			{
				_grassHabitat = std::make_unique<habitat_view::View>();
			}
			_grassHabitat->Draw();
		}
	}
	ShowFrameCounter();
	ShowModInfo();
	// The Creature Cave's facts and lessons screen, drawn with the debug windows' ImGui only when the Creature menu asks for it
	if (debugGui && Locator::config::value().showCreatureCaveScreen)
	{
		openblack::gui::DrawCreatureCaveScreen();
	}

	ImGui::Render();

	return false;
}

/// Returns true if both internal transient index and vertex buffer have
/// enough space.
///
/// @param[in] numVertices Number of vertices.
/// @param[in] layout Vertex layout.
/// @param[in] numIndices Number of indices.
///
inline bool checkAvailTransientBuffers(uint32_t numVertices, const bgfx::VertexLayout& layout, uint32_t numIndices) noexcept
{
	return numVertices == bgfx::getAvailTransientVertexBuffer(numVertices, layout) &&
	       (0 == numIndices || numIndices == bgfx::getAvailTransientIndexBuffer(numIndices));
}

void Gui::RenderDrawDataBgfx(ImDrawData* drawData) noexcept
{
	// Avoid rendering when minimized, scale coordinates for retina displays (screen coordinates != framebuffer coordinates)
	const int fbWidth = static_cast<int>(drawData->DisplaySize.x * drawData->FramebufferScale.x);
	const int fbHeight = static_cast<int>(drawData->DisplaySize.y * drawData->FramebufferScale.y);
	if (fbWidth <= 0 || fbHeight <= 0)
	{
		return;
	}

	bgfx::setViewMode(_viewId, bgfx::ViewMode::Sequential);

	const bgfx::Caps* caps = bgfx::getCaps();
	{
		glm::mat4 ortho;
		const float x = drawData->DisplayPos.x;
		const float y = drawData->DisplayPos.y;
		const float width = drawData->DisplaySize.x;
		const float height = drawData->DisplaySize.y;

		bx::mtxOrtho(glm::value_ptr(ortho), x, x + width, y + height, y, 0.0f, 1000.0f, 0.0f, caps->homogeneousDepth);
		bgfx::setViewTransform(_viewId, nullptr, glm::value_ptr(ortho));
		bgfx::setViewRect(_viewId, 0, 0, static_cast<uint16_t>(width), static_cast<uint16_t>(height));
	}

	const ImVec2 clipPos = drawData->DisplayPos;         // (0,0) unless using multi-viewports
	const ImVec2 clipScale = drawData->FramebufferScale; // (1,1) unless using retina display which are often (2,2)

	// Render command lists
	for (int32_t ii = 0, num = drawData->CmdListsCount; ii < num; ++ii)
	{
		bgfx::TransientVertexBuffer tvb;
		bgfx::TransientIndexBuffer tib;

		const ImDrawList* drawList = drawData->CmdLists[ii];
		const auto numVertices = static_cast<uint32_t>(drawList->VtxBuffer.size());
		const auto numIndices = static_cast<uint32_t>(drawList->IdxBuffer.size());

		bgfx::VertexLayout layout;
		layout.begin()
		    .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
		    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
		    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
		    .end();

		if (!checkAvailTransientBuffers(numVertices, layout, numIndices))
		{
			// not enough space in transient buffer just quit drawing the rest...
			break;
		}

		bgfx::allocTransientVertexBuffer(&tvb, numVertices, layout);
		bgfx::allocTransientIndexBuffer(&tib, numIndices, sizeof(ImDrawIdx) == 4);

		auto* verts = reinterpret_cast<ImDrawVert*>(tvb.data);
		bx::memCopy(verts, drawList->VtxBuffer.begin(), numVertices * sizeof(ImDrawVert));

		auto* indices = reinterpret_cast<ImDrawIdx*>(tib.data);
		bx::memCopy(indices, drawList->IdxBuffer.begin(), numIndices * sizeof(ImDrawIdx));

		bgfx::Encoder* encoder = bgfx::begin();

		for (const ImDrawCmd *cmd = drawList->CmdBuffer.begin(), *cmdEnd = drawList->CmdBuffer.end(); cmd != cmdEnd; ++cmd)
		{
			if (cmd->UserCallback != nullptr)
			{
				cmd->UserCallback(drawList, cmd);
			}
			else if (0 != cmd->ElemCount)
			{
				uint64_t state = 0                      //
				                 | BGFX_STATE_WRITE_RGB //
				                 | BGFX_STATE_WRITE_A   //
				                 | BGFX_STATE_MSAA      //
				    ;

				bgfx::TextureHandle th = toBgfx(_texture);
				bgfx::ProgramHandle program = toBgfx(_program);

				if (cmd->GetTexID() != 0)
				{
					const union
					{
						ImTextureID ptr;
						struct
						{
							bgfx::TextureHandle handle;
							uint8_t flags;
							uint8_t mip;
						} s;
					} texture = {cmd->GetTexID()};
					state |= 0 != (IMGUI_FLAGS_ALPHA_BLEND & texture.s.flags)
					             ? BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA)
					             : BGFX_STATE_NONE;
					th = texture.s.handle;
					if (0 != texture.s.mip)
					{
						const glm::vec4 lodEnabled = {static_cast<float>(texture.s.mip), 1.0f, 0.0f, 0.0f};
						bgfx::setUniform(toBgfx(_u_imageLodEnabled), glm::value_ptr(lodEnabled));
						program = toBgfx(_imageProgram);
					}
				}
				else
				{
					state |= BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA);
				}

				// Project scissor/clipping rectangles into framebuffer space
				ImVec4 clipRect;
				clipRect.x = (cmd->ClipRect.x - clipPos.x) * clipScale.x;
				clipRect.y = (cmd->ClipRect.y - clipPos.y) * clipScale.y;
				clipRect.z = (cmd->ClipRect.z - clipPos.x) * clipScale.x;
				clipRect.w = (cmd->ClipRect.w - clipPos.y) * clipScale.y;

				if (clipRect.x < fbWidth && clipRect.y < fbHeight && clipRect.z >= 0.0f && clipRect.w >= 0.0f)
				{
					const auto xx = static_cast<uint16_t>(bx::max(clipRect.x, 0.0f));
					const auto yy = static_cast<uint16_t>(bx::max(clipRect.y, 0.0f));
					encoder->setScissor(xx, yy, static_cast<uint16_t>(bx::min(clipRect.z, 65535.0f) - xx),
					                    static_cast<uint16_t>(bx::min(clipRect.w, 65535.0f) - yy));

					encoder->setState(state);
					encoder->setTexture(0, toBgfx(_s_tex), th);
					encoder->setVertexBuffer(0, &tvb, cmd->VtxOffset, numVertices);
					encoder->setIndexBuffer(&tib, cmd->IdxOffset, cmd->ElemCount);
					encoder->submit(_viewId, program);
				}
			}
		}

		bgfx::end(encoder);
	}
}

void Gui::Draw() noexcept
{
	ImGui::SetCurrentContext(_imgui);

	RenderDrawDataBgfx(ImGui::GetDrawData());
}

bool Gui::ShowMenu() noexcept
{
	if (ImGui::BeginMainMenuBar())
	{
		if (ImGui::BeginMenu("Lands & Saves"))
		{
			auto& resources = Locator::resources::value();
			auto& levelsManager = resources.GetLevels();
			auto campaigns = std::vector<const Level*>();
			auto playgrounds = std::vector<const Level*>();
			levelsManager.Each([&campaigns, &playgrounds](entt::id_type /*id*/, const Level& level) {
				if (level.GetType() == Level::LandType::Campaign)
				{
					campaigns.emplace_back(&level);
				}
				else
				{
					playgrounds.emplace_back(&level);
				}
			});

			std::sort(campaigns.begin(), campaigns.end(),
			          [](const Level* level1, const Level* level2) { return level1->GetName() < level2->GetName(); });
			std::sort(playgrounds.begin(), playgrounds.end(),
			          [](const Level* level1, const Level* level2) { return level1->GetName() < level2->GetName(); });

			auto menuItem = [this](const auto& label, const std::filesystem::path& path, const std::string description,
			                       bool validLevel) {
				if (MenuClick(ImGui::MenuItem(label.data(), nullptr, false, validLevel && _gameHost != nullptr)))
				{
					IslandLoadOfGame islandLoad(*_gameHost);
					LoadIsland(islandLoad, path, _islandTakesCreature);
				}
				if (!description.empty() && ImGui::IsItemHovered())
				{
					ImGui::SetTooltip("%s", description.c_str());
				}
			};

			ImGui::MenuItem("Take your creature along", nullptr, &_islandTakesCreature);
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip(
				    "As the game's land change does: the creature is saved to the profile, the old land's scripts "
				    "are stopped and a story land's control script is started, which brings the creature when "
				    "its story does (the story's lands before it are skipped, and leaving this land loads no "
				    "next one). A playground makes the creature at your temple, fully grown. Off: only the "
				    "island is loaded");
			}
			if (ImGui::BeginMenu("Story Islands"))
			{
				for (auto& level : campaigns)
				{
					menuItem(level->GetName(), level->GetScriptPath(), level->GetDescription(), level->IsValid());
				}
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Playground Islands"))
			{
				for (auto& level : playgrounds)
				{
					menuItem(level->GetName(), level->GetScriptPath(), level->GetDescription(), level->IsValid());
				}
				ImGui::EndMenu();
			}
			// The current profile's saved games: a slot whose world file is there and can be loaded (not refused after
			// two loads that did not end). Only the land, the scripts and the game's clock come back so far
			if (Locator::saveGame::has_value() && ImGui::BeginMenu("Saved Games"))
			{
				const auto& saves = Locator::saveGame::value();
				const auto land =
				    Locator::mapScriptSystem::has_value()
				        ? static_cast<uint32_t>(std::max(0, Locator::mapScriptSystem::value().Globals().landNumber))
				        : 0u;
				bool any = false;
				for (uint32_t slot = 0; slot < gamesave::k_SlotCount; ++slot)
				{
					const auto summary = saves.Summary(slot, land);
					if (!summary.hasWorld)
					{
						continue;
					}
					any = true;
					const auto name = summary.info.has_value() ? openblack::gui::ToUtf8(summary.info->name) : std::string();
					const auto label = fmt::format("{}: {}", slot, name);
					if (MenuClick(ImGui::MenuItem(label.c_str(), nullptr, false, summary.loadable && _gameHost != nullptr)))
					{
						_gameHost->LoadSavedGame(slot);
					}
					if (ImGui::IsItemHovered())
					{
						ImGui::SetTooltip("Loads the land, the scripts' state, the turn, the seeds and the time of day of the "
						                  "saved game, and of its objects the forests, the big forests and the trees");
					}
				}
				if (!any)
				{
					ImGui::MenuItem("No saved games", nullptr, false, false);
				}
				// The saves in play, by hand (off until clicked): the autosave forced, the quick save as its key sends
				// it, and a save into a slot, the player's slots as the save game room saves them and the others as the
				// game's instant save does. With no profile kept nothing can be saved
				const bool canSave = saves.SlotFolder(0, land).has_value();
				if (ImGui::BeginMenu("Save", canSave))
				{
					if (MenuClick(ImGui::MenuItem("Autosave now")))
					{
						ecs::save_triggers::AutoSave(true);
					}
					if (MenuClick(ImGui::MenuItem("Quick save")))
					{
						ecs::save_triggers::QuickSaveKey();
					}
					// The "Saving..." banner alone, at the next frame's start, as a save into a player's slot shows it
					// (the saves asked here show none, as they write while the debug bar draws)
					if (_gameHost != nullptr && MenuClick(ImGui::MenuItem("Show the saving banner")))
					{
						_gameHost->AskForSavingBanner();
					}
					ImGui::Separator();
					for (uint32_t slot = 0; slot < gamesave::k_SlotCount; ++slot)
					{
						const auto label = fmt::format("Into slot {}", slot);
						if (MenuClick(ImGui::MenuItem(label.c_str())))
						{
							// logged, and told on screen when it fails
							ecs::save_triggers::SaveAsked(slot, u"Debug bar");
						}
					}
					ImGui::EndMenu();
				}
				// The repairs of saves openblack made before it wrote or read some of a save's parts right (each off by
				// default)
				if (_gameHost != nullptr && ImGui::BeginMenu("Repairs on load"))
				{
					// The repair of a save openblack made before its loads stopped making the buildings' signs again (off
					// by default): while on, each load deletes the repeated copies, and the next save is written without them
					if (_gameHost != nullptr)
					{
						bool repair = _gameHost->RepairsRepeatedSigns();
						if (MenuClick(ImGui::MenuItem("Repair repeated building signs on load", nullptr, &repair)))
						{
							_gameHost->SetRepairRepeatedSigns(repair);
						}
					}
					// The repair of a save of a game openblack started before its new games took the original's script
					// values (off by default): while on, each load reads them as a new game has them, and the next save
					// writes them so
					if (_gameHost != nullptr)
					{
						bool repair = _gameHost->RepairsScriptSwitches();
						if (MenuClick(ImGui::MenuItem("Repair the script's switches on load", nullptr, &repair)))
						{
							_gameHost->SetRepairScriptSwitches(repair);
						}
					}
					// The repair of a save openblack wrote before its saves wrote the land balance (off by default): while
					// on, a load of a save holding it as all 0 reads it as the land's script sets it, and the next save
					// writes it so
					if (_gameHost != nullptr)
					{
						bool repair = _gameHost->RepairsLandBalance();
						if (MenuClick(ImGui::MenuItem("Repair the land's balance on load", nullptr, &repair)))
						{
							_gameHost->SetRepairLandBalance(repair);
						}
					}
					// The repair of a save openblack wrote before its saves wrote the camera help (off by default): while on,
					// a load of a save holding its three words as 0 reads them as a game starts with them
					if (_gameHost != nullptr)
					{
						bool repair = _gameHost->RepairsCameraHelp();
						if (MenuClick(ImGui::MenuItem("Repair the camera help on load", nullptr, &repair)))
						{
							_gameHost->SetRepairCameraHelp(repair);
						}
					}
					// The repair of a save openblack wrote before a loaded town wrote its spell icons (off by default): while
					// on, a load gives a town whose list is empty its centre's icons
					if (_gameHost != nullptr)
					{
						bool repair = _gameHost->RepairsTownSpellIcons();
						if (MenuClick(ImGui::MenuItem("Repair the towns' spell icons on load", nullptr, &repair)))
						{
							_gameHost->SetRepairTownSpellIcons(repair);
						}
					}
					ImGui::EndMenu();
				}
				// The quick load key's last outcome (Ctrl+L): refused and why, asked for, loaded, or a slot that
				// could not load
				if (_gameHost != nullptr && !_gameHost->GetQuickLoadReadout().empty())
				{
					const auto readout = fmt::format("Quick load: {}", _gameHost->GetQuickLoadReadout());
					ImGui::MenuItem(readout.c_str(), nullptr, false, false);
				}
				// Why a save made now would not be written: every refusal in one pass, grouped by class and reason,
				// into the game's log (off until clicked; the saves themselves still stop at the first)
				if (MenuClick(ImGui::MenuItem("List save refusals")))
				{
					const auto lines = ecs::saved_slot::RefusalLines();
					if (const auto log = spdlog::get("game"); log != nullptr)
					{
						SPDLOG_LOGGER_INFO(log, "Save refusals: {} line(s)", lines.size());
						for (const auto& line : lines)
						{
							SPDLOG_LOGGER_INFO(log, "Save refusal: {}", line);
						}
					}
				}
				// The last load's census: of every class of the save, how many records it held and how many became
				// objects of the game
				if (_gameHost != nullptr && !_gameHost->GetSavedGameCensus().empty() && ImGui::BeginMenu("Last Load"))
				{
					for (const auto& line : _gameHost->GetSavedGameCensus())
					{
						ImGui::Text("%s: %u of %u made", gamesave::TypeName(line.type).c_str(), line.made, line.saved);
					}
					ImGui::EndMenu();
				}
				// What the last load put back into the hand: the object it holds and the last seed type
				if (_gameHost != nullptr && !_gameHost->GetHandLoadReadout().empty())
				{
					const auto readout = fmt::format("Last load's hand: {}", _gameHost->GetHandLoadReadout());
					ImGui::MenuItem(readout.c_str(), nullptr, false, false);
				}
				ImGui::EndMenu();
			}
			ImGui::Separator();
			if (MenuClick(ImGui::MenuItem("Creature Testbed", nullptr, false, _gameHost != nullptr)))
			{
				_gameHost->LoadTestbed(flat_land::k_Altitude);
			}
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("A flat plane over the whole map with a lake north of the middle, for trying out how "
				                  "creatures move, are animated, drink and wade, and what the water reflects");
			}
			ImGui::EndMenu();
		}

		auto& config = Locator::config::value();

		if (ImGui::BeginMenu("Game"))
		{
			// the fixes of the original's game-logic bugs that imported pieces bring, all behind this one switch (off: the
			// original's behaviour)
			MenuClick(ImGui::Checkbox("Fix Vanilla Bugs", &config.fixVanillaBugs));
			// football is on, as with the Soccer Add-On (a chosen difference); this switch turns it off, as the original
			// without the add-on: no town wants a pitch, scaffolds join up to seven and a town's pitch takes no second turn
			{
				bool footballOff = !config.footballEnabled;
				if (ImGui::Checkbox("Football off (no Soccer Add-On)", &footballOff))
				{
					config.footballEnabled = !footballOff;
				}
				if (ImGui::IsItemHovered())
				{
					ImGui::SetTooltip("Off: the game as the original without the Soccer Add-On. On by default: towns may "
					                  "build a football pitch from eight scaffolds");
				}
			}

			if (ImGui::BeginMenu("Game Speed"))
			{
				float multiplier = game_clock::TurnMultiplier();
				ImGui::Text("Scaled game duration: %.3fms (%.3f Hz)", multiplier * Game::k_TurnDuration.count(),
				            1000.0f / (multiplier * Game::k_TurnDuration.count()));
				if (MenuClick(ImGui::MenuItem("Slow")))
				{
					game_clock::SetTurnMultiplier(Game::k_TurnDurationMultiplierSlow);
				}
				if (MenuClick(ImGui::MenuItem("Normal")))
				{
					game_clock::SetTurnMultiplier(Game::k_TurnDurationMultiplierNormal);
				}
				if (MenuClick(ImGui::MenuItem("Fast")))
				{
					game_clock::SetTurnMultiplier(Game::k_TurnDurationMultiplierFast);
				}
				if (ImGui::SliderFloat("Multiplier", &multiplier, 1.0f / 10.0f, 10.0f, "%.3f", ImGuiSliderFlags_Logarithmic))
				{
					game_clock::SetTurnMultiplier(multiplier);
				}
				// A pause given in the next turn, as a script gives one, to set beside the pause key's, given from the frame
				if (MenuClick(ImGui::MenuItem("Pause at the end of this turn")))
				{
					config.pauseInNextTurn = true;
				}
				// The game speed's words near the top of the screen, as the help text draws them: read only
				if (const auto* helpSystem = help::Get(); helpSystem != nullptr && ImGui::TreeNode("Indicator"))
				{
					static constexpr std::array<const char*, 4> k_States {"none", "paused", "slow", "fast"};
					const auto name = [](help::SpeedIndicatorState state) {
						return k_States.at(static_cast<size_t>(static_cast<int>(state) + 1));
					};
					const auto& indicator = helpSystem->GetSpeedIndicator();
					const float t = help::EasedFade(indicator.Fade());
					ImGui::Text("State: %s", name(help::StateOf(game_clock::IsPaused(), game_clock::Speed())));
					ImGui::Text("Shown: %s", name(indicator.Shown()));
					ImGui::Text("Fade: %.3f (eased %.3f)", indicator.Fade(), t);
					ImGui::Text("Depth: %.2f", (t + 1.0f) * 15.0f);
					ImGui::Text("Phase: %.3f rad", indicator.Phase());
					// task 0 is no task: it may set the speed only while no script has it
					const bool scriptOwns =
					    Locator::scriptControlSystem::has_value() && !Locator::scriptControlSystem::value().MaySetGameSpeed(0);
					ImGui::Text("A script owns the speed: %s", scriptOwns ? "yes" : "no");
					ImGui::TreePop();
				}

				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("Villagers"))
			{
				// the game's names display (the Show Villager Names key) and its size, then the debug overlay
				MenuClick(ImGui::Checkbox("Names Display (N)", &config.showVillagerNames));
				MenuClick(ImGui::Checkbox("Every Villager's Details (S)", &config.showVillagerDetails));
				MenuClick(ImGui::Checkbox("Overlay", &config.showVillagerOverlay));
				MenuClick(ImGui::Checkbox("Show States", &config.debugVillagerStates));
				MenuClick(ImGui::Checkbox("Edit villagers", &config.debugVillagerNames));

				ImGui::EndMenu();
			}

			// The player profiles: the one played, whether they are kept and where (read only)
			if (Locator::playerProfileSystem::has_value() && ImGui::BeginMenu("Players"))
			{
				const auto& profiles = Locator::playerProfileSystem::value();
				const auto current = profiles.GetCurrentProfile();
				ImGui::Text("Playing as: %s", current.has_value() ? current->name.c_str() : "(none)");
				ImGui::Text("Creature file: %s", ecs::player_creature::ProfileCreatureFile().c_str());
				ImGui::Text("Profiles: %zu", profiles.GetProfileCount());
				ImGui::Text("Kept: %s", profiles.IsKept() ? "yes" : "no (a run of the checks: nothing is read or written)");
				if (const auto folder = profiles.ProfilesFolder(); folder.has_value())
				{
					ImGui::Text("Folder: %s", folder->generic_string().c_str());
				}
				if (const auto folder = profiles.CurrentPlayerFolder(); folder.has_value())
				{
					ImGui::Text("Player's folder: %s", folder->generic_string().c_str());
				}
				// The new player's box over the game, as the Players page's Create New Player brings it up
				if (MenuClick(ImGui::MenuItem("Show the new player's box", nullptr, false, _gameHost != nullptr)))
				{
					_gameHost->AskForAnotherPlayer(true);
				}
				// A trigger, nothing until clicked: the local player's creature's web page written now into the player's
				// folder, as the game writes it after each save of its mind (none without a player's folder)
				const auto mine =
				    Locator::playerSystem::has_value()
				        ? Locator::playerSystem::value().GetPrimaryCreature(Locator::playerSystem::value().GetLocalPlayer())
				        : std::nullopt;
				if (MenuClick(ImGui::MenuItem("Write the creature's web page now", nullptr, false,
				                              mine.has_value() && profiles.CurrentPlayerFolder().has_value())))
				{
					ecs::creature_web_page_writer::Write(*mine);
				}
				// A readout: how many pictures the creature keeps for its page, and the turn it last thought of one
				if (const auto* kept = mine.has_value() && Locator::entitiesRegistry::has_value()
				                           ? Locator::entitiesRegistry::value().TryGet<ecs::components::CreaturePictures>(*mine)
				                           : nullptr)
				{
					ImGui::Text("Creature pictures kept: %zu (last thought at turn %u)", kept->pictures.size(), kept->lastTurn);
				}
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("Start-up and Loading"))
			{
				// starts as the command line left it (--skip-loading-screens unchecks it); the next land load reads it
				MenuClick(ImGui::Checkbox("Loading screens", &config.drawLoadingScreens));
				if (ImGui::IsItemHovered())
				{
					ImGui::SetTooltip("The tips screen and the please-wait banner. Off, the land loads the same, only nothing "
					                  "is drawn; from the next load on.");
				}
				// the logos play only when the game starts, and nothing keeps this switch for the next start: it shows how
				// this game started
				ImGui::BeginDisabled();
				bool logos = config.startupLogos;
				ImGui::Checkbox("Logos at start-up", &logos);
				ImGui::EndDisabled();
				if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
				{
					ImGui::SetTooltip("Whether this game played the logo pictures at start-up. They play only then: start "
					                  "with --skip-logos to leave them out (no settings file keeps this switch yet).");
				}
				// the logo of the game loop's first pass plays once, as the loop starts: this shows whether this game
				// played it (--skip-logos and --skip-in-loop-logo leave it out)
				ImGui::BeginDisabled();
				bool inLoopLogo = config.inLoopLogo && config.startupLogos;
				ImGui::Checkbox("In-loop logo", &inLoopLogo);
				ImGui::EndDisabled();
				if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
				{
					ImGui::SetTooltip("Whether this game played the Lionhead logo of stars as its loop started (once, until a "
					                  "key or a click). Start with --skip-in-loop-logo (or --skip-logos) to leave it out.");
				}
				// A trigger, nothing until clicked: the logo again, at the next frame's start (its stars draw from the
				// runtime's random stream, as when the game starts)
				if (MenuClick(ImGui::MenuItem("Play the in-loop logo now", nullptr, false, _gameHost != nullptr)))
				{
					_gameHost->AskForInLoopLogo();
				}
				// A trigger, nothing until clicked: the file the game's VERSION switch writes as it starts, written now
				if (MenuClick(ImGui::MenuItem("Write mpver.txt now (VERSION)", nullptr, false, _gameHost != nullptr)))
				{
					_gameHost->WriteVersionFile();
				}

				ImGui::EndMenu();
			}
			// each town's owner and the player the scripts read for it, by the town's number, with its beliefs and the
			// take-town cheat
			if (ImGui::CollapsingHeader("Towns"))
			{
				std::vector<std::pair<uint32_t, entt::entity>> towns;
				Locator::entitiesRegistry::value().Each<const ecs::components::Town>(
				    [&towns](entt::entity entity, const ecs::components::Town& town) { towns.emplace_back(town.id, entity); });
				std::ranges::sort(towns);
				for (const auto& [id, entity] : towns)
				{
					const auto owner = Locator::entitiesRegistry::value().Get<const ecs::components::Town>(entity).owner;
					const auto script = chlapi::ThingPlayerProperty(entity);
					if (owner == PlayerNames::NEUTRAL)
					{
						ImGui::Text("town %u: owner Neutral, script player %.0f", id, script);
					}
					else
					{
						ImGui::Text("town %u: owner Player %u, script player %.0f", id, static_cast<uint32_t>(owner) + 1,
						            script);
					}
					// its belief in player one and in the neutral player, and the take-town cheat for the local player
					// (the town changes hands at its next fold, with the take-over's sound and fireworks)
					auto& town = Locator::entitiesRegistry::value().Get<ecs::components::Town>(entity);
					ImGui::PushID(static_cast<int>(entt::to_integral(entity)));
					ImGui::Text("  belief in player one %.3f, in the neutral player %.3f",
					            ecs::town_belief::GetBeliefInPlayer(town.belief, PlayerNames::PLAYER_ONE),
					            ecs::town_belief::GetBeliefInPlayer(town.belief, PlayerNames::NEUTRAL));
					ImGui::SameLine();
					// a town with no centre: its villagers watch it as it is taken over
					if (town.centre == entt::null)
					{
						ImGui::TextUnformatted("(no centre)");
						ImGui::SameLine();
					}
					else
					{
						// where its villagers arrive at the centre and the centre's own door, in map units
						const auto arrive = ecs::abode_queries::GetArrivePos(town.centre);
						const auto door = ecs::abode_queries::GetDoorPos(town.centre);
						ImGui::TextUnformatted(
						    fmt::format("(centre arrive {}, {} door {}, {})", arrive.x, arrive.y, door.x, door.y).c_str());
						ImGui::SameLine();
					}
					if (ImGui::SmallButton("Take for the local player"))
					{
						constexpr std::array k_AllSlots {PlayerNames::PLAYER_ONE,   PlayerNames::PLAYER_TWO,
						                                 PlayerNames::PLAYER_THREE, PlayerNames::PLAYER_FOUR,
						                                 PlayerNames::PLAYER_FIVE,  PlayerNames::PLAYER_SIX,
						                                 PlayerNames::PLAYER_SEVEN, PlayerNames::NEUTRAL};
						ecs::town_belief::PlayerTakeTownCheat(town.belief, PlayerNames::PLAYER_ONE, 1.0f, k_AllSlots);
					}
					ImGui::PopID();
					// how many turns each desire has stood above the level at which it moves the owner's alignment
					std::string alignmentTurns;
					for (size_t d = 0; d < town.desire.alignmentTurns.size(); ++d)
					{
						if (const auto turns = town.desire.alignmentTurns.at(d); turns != 0)
						{
							alignmentTurns += fmt::format(" {} {}", ecs::town_desire::Table().at(d).name, turns);
						}
					}
					if (!alignmentTurns.empty())
					{
						ImGui::Text("  desires moving the owner's alignment, turns:%s", alignmentTurns.c_str());
					}
					// the player its town centre's spell icons are drawn for: they change hands with the town
					if (town.centre != entt::null)
					{
						std::string drawnFor;
						for (const auto player : worship::town_centre::GraphicPlayers(town.centre))
						{
							drawnFor += player == PlayerNames::NEUTRAL
							                ? std::string(" Neutral")
							                : fmt::format(" Player {}", static_cast<uint32_t>(player) + 1);
						}
						if (!drawnFor.empty())
						{
							ImGui::Text("  centre spell icons drawn for:%s", drawnFor.c_str());
						}
					}
					// its wonders: each one's power, and the most tribal power of the player it goes to
					for (const auto& wonder : ecs::wonders::WondersOf(entity))
					{
						ImGui::Text("  wonder %u: power %.3f, %s, tribe %d; player %u's most tribal power %.3f",
						            entt::to_integral(wonder.wonder), wonder.power, wonder.built ? "built" : "not built",
						            wonder.tribe, static_cast<uint32_t>(wonder.player) + 1, wonder.playersPower);
					}
				}
			}
			// the missionaries' boat of Land 1 (PLAY_JC_SPECIAL 6): launch it or set it sailing, and the colour its deck
			// copies from the hull
			if (ImGui::CollapsingHeader("Missionaries' boat"))
			{
				if (ImGui::SmallButton("Launch it"))
				{
					ecs::missionary_boat::Create(0);
				}
				ImGui::SameLine();
				if (ImGui::SmallButton("Set it sailing"))
				{
					ecs::missionary_boat::Create(1);
				}
				const auto hull = ecs::missionary_boat::GetHull();
				if (hull != entt::null && Locator::entitiesRegistry::value().AllOf<ecs::components::Transform>(hull))
				{
					const auto& at = Locator::entitiesRegistry::value().Get<const ecs::components::Transform>(hull).position;
					const auto deck = ecs::missionary_boat::PeopleColoursAt(land_light::GetCells(), land_light::CurrentTable(),
					                                                        ecs::missionary_boat::PeopleLight {at, false});
					ImGui::Text("hull at (%.1f, %.1f, %.1f), the deck's colour 0x%08X", at.x, at.y, at.z, deck.colour);
				}
				else
				{
					ImGui::Text("no boat");
				}
			}

			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("View"))
		{
			if (ImGui::BeginMenu("Passes"))
			{
				MenuClick(ImGui::Checkbox("Sky", &config.drawSky));
				MenuClick(ImGui::Checkbox("Water", &config.drawWater));
				MenuClick(ImGui::Checkbox("Island", &config.drawIsland));
				MenuClick(ImGui::Checkbox("Entities", &config.drawEntities));
				MenuClick(ImGui::Checkbox("Sprites", &config.drawSprites));
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Detail"))
			{
				{
					int detail = config.detailLevel;
					if (ImGui::SliderInt("Detail level (original)", &detail, 0, 6))
					{
						config.detailLevel = static_cast<uint8_t>(detail);
						// the villagers', animals' and birds' drawn mesh follows it (their high one at the top level)
						if (Locator::rendereringSystem::has_value())
						{
							Locator::rendereringSystem::value().SetLayoutDirty();
						}
					}
				}
				MenuClick(ImGui::Checkbox("Draw by distance (detail level 6)", &config.drawByDistance));
				if (ImGui::IsItemHovered())
				{
					ImGui::SetTooltip("Models drawn finer near and coarser further off, by the original's distance bands");
				}
				if (Locator::rendererInterface::has_value())
				{
					const auto counts = Locator::rendererInterface::value().GetRowDetailCounts();
					ImGui::Text("Drawn by distance: %u std, %u low, %u as cards", counts[0], counts[1], counts[2]);
					const auto thin = Locator::rendererInterface::value().GetRowThinCounts();
					ImGui::Text("Thinned far off: %u fading, %u not drawn", thin[0], thin[1]);
				}
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Drawing"))
			{
				MenuClick(ImGui::Checkbox("Smooth drawing of animals, birds and other gods' hands (not as the original)",
				                          &config.smoothDrawing));
				MenuClick(ImGui::Checkbox("Creature Reflection", &config.drawCreatureReflection));
				MenuClick(ImGui::Checkbox("Temple Worshippers", &config.drawTemplePeople));
				MenuClick(ImGui::Checkbox("Wireframe", &config.wireframe));
				// a readout: the physical shields' domes queued after the particle effects in the last world frame
				if (Locator::debugHooks::has_value())
				{
					ImGui::Text("Shield domes after the particles: %zu",
					            Locator::debugHooks::value().Get<graphics::shield_domes::HeldDomesReadout>().lastFrame);
				}
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Overlays"))
			{
				MenuClick(ImGui::Checkbox("Bounding Boxes", &config.drawBoundingBoxes));
				MenuClick(ImGui::Checkbox("Footpaths", &config.drawFootpaths));
				MenuClick(ImGui::Checkbox("Streams", &config.drawStreams));
				// never drawn in a run of the checks, whatever the switch says
				ImGui::BeginDisabled(config.checkRun);
				MenuClick(ImGui::Checkbox("Frame counter", &config.showFrameCounter));
				ImGui::EndDisabled();
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Renderer"))
			{
				// starts as the command line left it (--no-vsync unchecks it)
				if (MenuClick(ImGui::Checkbox("VSync", &config.vsync)))
				{
					Locator::rendererInterface::value().SetVsync(config.vsync);
				}
				// off, as the original draws: no multisampling of the back buffer
				if (MenuClick(ImGui::Checkbox("Multisampling (MSAA x4)", &config.multisampling)))
				{
					Locator::rendererInterface::value().SetMultisampling(config.multisampling);
				}
				// the renderer's own statistics and text overlay, also on F11
				if (bool rendererDebug = Locator::rendererInterface::value().GetDebug();
				    MenuClick(ImGui::Checkbox("Renderer Debug (F11)", &rendererDebug)))
				{
					Locator::rendererInterface::value().SetDebug(rendererDebug);
				}
				// the frame cap of normal play, here too (off; never in a run of the checks), and whether it held
				ImGui::BeginDisabled(config.checkRun);
				MenuClick(ImGui::Checkbox("Frame cap (60, as normal play)", &config.frameCapInDebug));
				ImGui::EndDisabled();
				if (Locator::debugHooks::has_value())
				{
					const auto& pace = Locator::debugHooks::value().Get<frame_pace::Readout>();
					ImGui::Text("Frame cap: %s, waited %.1f ms a frame", pace.capping ? "on" : "off", pace.waitedMs);
				}
				ImGui::EndMenu();
			}

			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Fidelity A/B"))
		{
			// the switches that compare a part with the original: the defaults are what every check measures
			ImGui::TextDisabled("Drawing and Logic: on as the original, off for comparison");
			if (ImGui::BeginMenu("Drawing"))
			{
				MenuClick(ImGui::Checkbox("Broken Building Snow", &config.drawBrokenModelSnow));
				MenuClick(ImGui::Checkbox("Flying Blended Objects", &config.queuePhysicsBlended));
				MenuClick(ImGui::Checkbox("Graves", &config.drawGraves));
				MenuClick(ImGui::Checkbox("Totem Copy Takes Solid Light", &config.totemCopyTakesSolidLight));
				MenuClick(ImGui::Checkbox("Freeze Phial's Frozen Look", &config.freezePhialFrozenLook));
				MenuClick(ImGui::Checkbox("Hand Lit As A Posed Model", &config.handTakesPosedLight));
				MenuClick(ImGui::Checkbox("Creature Lit As A Posed Model", &config.creatureTakesPosedLight));
				MenuClick(ImGui::Checkbox("Fizzing Creature In List Order", &config.fizzingCreatureKeepsListOrder));
				MenuClick(ImGui::Checkbox("2D half pixel", &config.overlayHalfPixel));
				MenuClick(ImGui::Checkbox("3D half pixel", &config.worldHalfPixel));
				MenuClick(ImGui::Checkbox("Falling Creature", &config.drawFallingCreature));
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Logic"))
			{
				// a villager put down by the temple's heart or by any fixed thing can be its builder, as the original's
				MenuClick(
				    ImGui::Checkbox("Builders For The Temple And Every Fixed Thing", &config.disciplesBuildAnyFixedThing));
				// what a creature puts down or tosses aside leaves its hand turning about the vertical, as the original's
				MenuClick(ImGui::Checkbox("Creature's Let-Go Spins", &config.creatureLetGoSpins));
				MenuClick(ImGui::Checkbox("Heart's Passed-On Blows On The Surface", &config.heartBlowAtSurfacePoint));
				MenuClick(ImGui::Checkbox("Spell Wolves' Own Clips", &config.spellWolfOwnClips));
				ImGui::EndMenu();
			}
			// on, not as the original: a debug look, then the looks from before a fix, kept for comparison
			if (ImGui::BeginMenu("Not as the original when on"))
			{
				MenuClick(ImGui::Checkbox("Fires Move On Out Of Sight (not as the original)", &config.stepUndrawnFires));
				ImGui::Separator();
				MenuClick(ImGui::Checkbox("Object Tail Unplaced", &config.objectTailUnplaced));
				MenuClick(ImGui::Checkbox("Sunk Physics Objects", &config.drawSunkPhysicsObjects));
				MenuClick(ImGui::Checkbox("Flying Boned Things Unturned", &config.physicsBonedThingsDrawnUnturned));
				MenuClick(ImGui::Checkbox("Effects Stepped Every Frame", &config.effectsSteppedEveryFrame));
				ImGui::EndMenu();
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Camera"))
		{
			// the camera's origin, focus and rotation, and its mode, at the bottom right
			MenuClick(ImGui::Checkbox("Camera readout", &config.viewDetailOverlay));
			if (ImGui::BeginMenu("Field of View"))
			{
				auto& camera = Locator::camera::value();
				float fieldOfView = glm::degrees(camera.GetHorizontalFieldOfView());
				auto aspect = Locator::windowing::has_value() ? Locator::windowing::value().GetAspectRatio() : 1.0f;
				ImGui::Text("Aspect Ratio %.3f", aspect);
				if (MenuClick(ImGui::MenuItem("Reset")))
				{
					camera.SetProjectionMatrixPerspective(config.cameraXFov, aspect, config.cameraNearClip,
					                                      config.cameraFarClip);
				}

				if (ImGui::SliderFloat("Field of View", &fieldOfView, 30.0f, 179.0f, "%.1f"))
				{
					camera.SetProjectionMatrixPerspective(fieldOfView, aspect, config.cameraNearClip, config.cameraFarClip);
				}

				ImGui::EndMenu();
			}
			// the camera's zones, paths, help and bookmarks (the debug Camera window)
			if (MenuClick(ImGui::MenuItem("Camera window")))
			{
				OpenWindow("Camera");
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Time & Sky"))
		{
			// the sky's time, set as a script sets the game's time
			float timeOfDay = Locator::skySystem::value().GetTime();
			if (ImGui::SliderFloat("Time of Day", &timeOfDay, 0.0f, 24.0f, "%.3f"))
			{
				Game::SetTime(fmodf(timeOfDay, 24.0f));
			}
			ImGui::Text("Visual time %.3f", Locator::dayNightClock::value().Clock().GetVisualTime());

			// The frame's sky type (2 night, 1 dusk, 0 day) and the sky type the dome is built with
			ImGui::Text("Sky type %.3f (dome %.3f)", sky_type::Frame(), sky_type::Dome().Built());
			// at the detail levels 0 and 1 the dome is the day pictures at half size, tinted by the time of day
			ImGui::Text("Sky dome: %s", graphics::detail_level::SkyNoBlend(config.detailLevel)
			                                ? "day pictures, 128 x 128, tinted by the sky type"
			                                : "day / dusk / night blended, 256 x 256");
			// what the creature may choose to look at in the sky: the sun only by day, the moon only at night
			ImGui::Text("Creature may look at the %s",
			            Locator::dayNightClock::value().Clock().IsVisualNight() ? "moon (night)" : "sun (not night)");
			ImGui::SliderFloat("Sky alignment override (0: the game's)", &config.skyAlignment, -1.0f, 1.0f, "%.3f");
			// the sun's and the moon's readouts, the script's hour and the clock (the debug Moon window)
			if (MenuClick(ImGui::MenuItem("Moon window")))
			{
				OpenWindow("Moon");
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Weather"))
		{
			MenuClick(ImGui::Checkbox("Atmosphere By Real Time In The Citadel And The Falling Film",
			                          &config.atmosRealTimeOutsideWorld));
			// the storms, the climates and the lying snow (the debug Weather window)
			if (MenuClick(ImGui::MenuItem("Weather window")))
			{
				OpenWindow("Weather");
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Creature"))
		{
			// The tattoo editor on the player's creature, as clicking it in the Creature Cave opens it
			if (MenuClick(ImGui::MenuItem("Tattoo Editor")))
			{
				openblack::gui::OpenTattooEditorOnCreature();
			}
			MenuClick(ImGui::Checkbox("Creature Cave Screen", &config.showCreatureCaveScreen));
			// the creatures' spawning, minds, leashes and fights (the debug Creature Spawner window)
			if (MenuClick(ImGui::MenuItem("Creature Spawner window")))
			{
				OpenWindow("Creature Spawner");
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Hand"))
		{
			MenuClick(ImGui::Checkbox("Right Handed", &config.rightHandedHand));
			MenuClick(ImGui::Checkbox("Held Miracle's Glow", &config.drawHandGlow));
			MenuClick(ImGui::Checkbox("Held Miracle's Glow Ignores Depth", &config.handGlowDepthAlways));
			// A trigger, nothing until clicked: every grown field keeps one unit of food at most, so a press on one
			// can't scoop from it and the hand takes a handful straight from it instead
			if (Locator::entitiesRegistry::has_value() && MenuClick(ImGui::MenuItem("Fields down to one unit of food")))
			{
				auto& registry = Locator::entitiesRegistry::value();
				registry.Each<ecs::components::Field>([](entt::entity, ecs::components::Field& field) {
					if (field.growth > 0.0f)
					{
						field.food = std::min(field.food, 1.0f);
					}
				});
				registry.SetDirty();
			}
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Leaves every grown field one unit of food or less. The hand can't scoop from such a "
				                  "field: held on it, the press takes a handful of the field's hand amount straight up.");
			}

			ImGui::EndMenu();
		}

		// only when the mod loader library was loaded: its version and what it said about the mods folder
		if (Locator::modLoader::has_value() && ImGui::BeginMenu("Mods"))
		{
			const auto& status = Locator::modLoader::value();
			auto& modConfig = Locator::config::value();
			// the SDK probe: what the mods, the SDK and the native side hold, logged 240 frames after each land loaded
			MenuClick(ImGui::Checkbox("SDK probe (logged after each land)", &modConfig.modSdkProbe));
			// every mod's state, lines, settings, things and cost (the debug Mods window)
			if (MenuClick(ImGui::MenuItem("Mods window")))
			{
				OpenWindow("Mods");
			}
			MenuClick(ImGui::Checkbox("Mods' Grass", &config.drawModGrass));
			MenuClick(ImGui::Checkbox("Mods' grass bends round walkers", &config.modGrassBend));
			// a readout: the mods' grass as its row declared it (docs/wiki/sdk/grass.md)
			if (Locator::modScripts::has_value())
			{
				if (const auto* grass = Locator::modScripts::value().GrassOfMods(); grass != nullptr)
				{
					ImGui::Text("Grass: %s (%s), %u pictures, tufts %.0f to %.0f cm, %.0f per 100 m2", grass->row.name.c_str(),
					            grass->row.mod.c_str(), static_cast<unsigned>(grass->pictures.size()),
					            static_cast<double>(grass->row.leastHeight * 100.0f),
					            static_cast<double>(grass->row.mostHeight * 100.0f),
					            static_cast<double>(grass->row.density * 100.0f));
				}
				else
				{
					ImGui::TextUnformatted("Grass: none");
				}
			}
			if (ImGui::BeginMenu("Ground"))
			{
				// the plant mods' ground-type overlay: each cell's ground around the camera's focus, as the plants read it
				MenuClick(ImGui::Checkbox("Ground types", &modConfig.showModGround));
				ImGui::SameLine();
				MenuClick(ImGui::Checkbox("Their names", &modConfig.showModGroundNames));
				// the ground under the cursor as the mods' nature reads it: materials, height, slope, shore
				MenuClick(ImGui::Checkbox("Ground probe", &modConfig.showGroundProbe));
				// the land words the plants grow by, cell by cell around the focus, with a legend
				constexpr std::array<const char*, 4> k_WordsViews = {"Off", "Biome", "Ground", "Both"};
				ImGui::SetNextItemWidth(120.0f);
				MenuClick(ImGui::Combo("Land words", &modConfig.modLandWords, k_WordsViews.data(),
				                       static_cast<int>(k_WordsViews.size())));
				ImGui::SameLine();
				MenuClick(ImGui::Checkbox("Whole view", &modConfig.modLandWordsWide));
				// the grass's habitat map: the rows' outcome or one of its values, with contours and the waterlines
				constexpr std::array<const char*, 8> k_HabitatViews = {"Off",       "Outcome", "Fresh water", "Sea",
				                                                       "Fertility", "Slope",   "Buildings",   "Coast fade"};
				ImGui::SetNextItemWidth(120.0f);
				MenuClick(ImGui::Combo("Habitat", &modConfig.modHabitat, k_HabitatViews.data(),
				                       static_cast<int>(k_HabitatViews.size())));
				ImGui::EndMenu();
			}
			// the game's and the mods' memory, with its peaks since the land loaded (mod_memory::Rows)
			if (status.memory.lastSeconds >= 0.0)
			{
				for (const auto& row : mod_memory::Rows(status.memory.last, status.memory.peak, status.memory.mods))
				{
					ImGui::TextUnformatted(row.c_str());
				}
			}
			ImGui::Text("Mod loader version %d", status.version);
			ImGui::TextUnformatted(status.result.c_str());
			for (const auto& mod : status.mods)
			{
				ImGui::Text("%s %s (%s), %s", mod.name.c_str(), mod.version.c_str(), mod.folder.c_str(),
				            mod.enabled ? "on" : "off");
				if (!mod.refused.empty())
				{
					ImGui::TextDisabled("  refused: %s", mod.refused.c_str());
				}
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Windows"))
		{
			// the debug windows by the game's systems (WindowGroupOf), each group in the windows' own order
			for (const auto group : k_WindowGroups)
			{
				const auto inGroup = [group](const auto& window) { return WindowGroupOf(window->GetName()) == group; };
				if (std::ranges::none_of(_debugWindows, inGroup) || !ImGui::BeginMenu(group.data()))
				{
					continue;
				}
				for (auto& window : _debugWindows)
				{
					if (inGroup(window) && MenuClick(ImGui::MenuItem(window->GetName().c_str())))
					{
						window->Open();
					}
				}
				ImGui::EndMenu();
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Tools"))
		{
			// (test runs) the raw input recorded to, or played from, a file in the working folder (Input/InputReplay.h);
			// nothing records or plays until started here or by --record-input / --replay-input / --resume-input
			if (ImGui::BeginMenu("Input Recording"))
			{
				constexpr const char* k_File = "input_recording.obin";
				const uint32_t frame =
				    Locator::screenshotRequest::has_value() ? Locator::screenshotRequest::value().Frame() : 0;
				const auto status = input::replay::CurrentStatus();
				ImGui::Text("Frame %u", frame);
				if (status.playing)
				{
					ImGui::Text("Playing %s: event %zu of %zu", status.file.generic_string().c_str(), status.played,
					            status.total);
				}
				// --resume-input: the hand-over to the player's own input, where it happened
				if (status.resuming)
				{
					ImGui::TextUnformatted("Resuming: the player takes over at its end");
				}
				if (status.handOver.has_value())
				{
					ImGui::Text("Handed over to live play at frame %u (the recording's frame %u, %zu events)",
					            status.handOver->gameFrame, status.handOver->recordingFrame, status.handOver->events);
				}
				if (status.recording)
				{
					ImGui::Text("Recording: %zu events, %zu in the file", status.recorded, status.flushed);
				}
				if (!status.recording && ImGui::MenuItem("Record to input_recording.obin"))
				{
					const auto window = Locator::windowing::has_value() ? Locator::windowing::value().GetSize() : glm::ivec2(0);
					input::replay::StartRecording(k_File, frame, window.x, window.y);
				}
				if (status.recording && ImGui::MenuItem("Stop recording and write the rest"))
				{
					input::replay::FinishRecording();
				}
				if (!status.playing && ImGui::MenuItem("Play input_recording.obin"))
				{
					input::replay::StartPlayback(k_File, frame + 1);
				}
				if (status.playing && ImGui::MenuItem("Stop playing"))
				{
					input::replay::StopPlayback();
				}
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Capture"))
			{
				if (MenuClick(ImGui::Button("Capture")))
				{
					Locator::screenshotRequest::value().Request(_screenshotFilename);
				}
				ImGui::SameLine();
				ImGui::InputText("Screenshot", &_screenshotFilename);
				ImGui::EndMenu();
			}
			// The native trace: every native the scripts call logged with its values, the turn and the task's script
			// (OPENBLACK_SCRIPT_NATIVES=1 at start-up); off, nothing is logged
			if (Locator::chlapi::has_value() && ImGui::BeginMenu("Scripts"))
			{
				auto& chlapi = Locator::chlapi::value();
				bool nativeTrace = chlapi.GetNativeTrace();
				if (MenuClick(ImGui::Checkbox("Trace natives", &nativeTrace)))
				{
					chlapi.SetNativeTrace(nativeTrace);
				}
				ImGui::EndMenu();
			}
			// the registry's own count, a debug tool: the original's statistic counts every game object it allocates
			if (Locator::entitiesRegistry::has_value())
			{
				ImGui::Text("Entities made since the land started: %u", Locator::entitiesRegistry::value().GetEntitiesMade());
			}
			ImGui::EndMenu();
		}

		if (MenuClick(ImGui::MenuItem("Quit", "Esc")))
		{
			return true;
		}

		ImGui::SameLine(ImGui::GetWindowWidth() - 154.0f);
		ImGui::Text("%.2f FPS (%.2f ms)", ImGui::GetIO().Framerate, 1000.0f / ImGui::GetIO().Framerate);

		_menuBarSize = ImGui::GetWindowSize();

		ImGui::EndMainMenuBar();
	}
	return false;
}

void Gui::RenderArrow(const std::string& name, const ImVec2& pos, const ImVec2& size) const noexcept
{
	// clang-format off
	constexpr auto k_BoxOverlayFlags =
		0u
		| ImGuiWindowFlags_NoMove
		| ImGuiWindowFlags_AlwaysAutoResize
		| ImGuiWindowFlags_NoSavedSettings
		| ImGuiWindowFlags_NoFocusOnAppearing
		| ImGuiWindowFlags_NoDecoration
		| ImGuiWindowFlags_NoInputs
	;
	// clang-format on
	ImGui::SetNextWindowPos(ImVec2(pos.x + size.x / 2, pos.y + size.y), ImGuiCond_Always, ImVec2(1.0f, 1.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	ImGui::SetNextWindowBgAlpha(0.0f);
	ImGui::SetNextWindowSize(size);
	if (ImGui::Begin((name + " Frame").c_str(), nullptr, k_BoxOverlayFlags))
	{
		const auto strId = name + " Arrow";
		ImGuiWindow* window = ImGui::GetCurrentWindow();
		if (!window->SkipItems)
		{
			const ImGuiID id = window->GetID(strId.c_str());
			const ImRect bb(window->DC.CursorPos, ImVec2(window->DC.CursorPos.x + size.x, window->DC.CursorPos.y + size.y));
			if (ImGui::ItemAdd(bb, id))
			{
				// Render
				const ImU32 color = ImGui::GetColorU32(ImGuiCol_WindowBg, 0.35f);
				const ImVec2 tipDimensions(size.x / 2.0f, size.x / 3.0f * 2.0f);
				const float shaftCenterX = window->DC.CursorPos.x + size.x / 2.0f;
				const ImVec2 shaftSize(size.x / 5.0f, bb.Max.y - bb.Min.y - tipDimensions.y);
				const ImRect shaft(shaftCenterX - shaftSize.x, bb.Min.y, shaftCenterX + shaftSize.x, bb.Min.y + shaftSize.y);
				ImGui::RenderRectFilledRangeH(window->DrawList, shaft, color, 0.0f, 1.0f, 0.0f);
				ImGui::RenderArrowPointingAt(window->DrawList, ImVec2(bb.Max.x - size.x / 2.0f, bb.Max.y), tipDimensions,
				                             ImGuiDir_Down, color);
			}
		}
	}
	ImGui::End();
	ImGui::PopStyleVar(); // ImGuiStyleVar_WindowBorderSize
	ImGui::PopStyleVar(); // ImGuiStyleVar_WindowRounding
	ImGui::PopStyleVar(); // ImGuiStyleVar_WindowPadding
}

bool boxIntersect(const glm::vec4& box1, const glm::vec4& box2)
{
	// where z is width and y is height
	return box1.x - box2.x < box2.z && //
	       box2.x - box1.x < box1.z && //
	       box1.y - box2.y < box2.w && //
	       box2.y - box1.y < box1.w;
}

bool fitBox(float minY, const std::vector<glm::vec4>& coveredAreas, glm::vec4& box)
{
	// Where z is width and y is height
	bool restart = true;
	while (restart)
	{
		restart = false;
		for (const auto area : coveredAreas)
		{
			// If there is an overlap, try moving it up
			while (boxIntersect(area, box))
			{
				restart = true; // Restart because we now might intersect with earlier boxes
				box.y = area.y - 1.0f - box.w;
				if (box.y - box.w < minY)
				{
					return false;
				}
			}
			if (restart)
			{
				break;
			}
		}
	}
	return true;
}

std::optional<glm::uvec4> Gui::RenderVillagerName(const std::vector<glm::vec4>& coveredAreas, const std::string& name,
                                                  const std::string& text, const glm::vec4& color, const ImVec2& pos,
                                                  float arrowLength, std::function<void(void)> debugCallback) const noexcept
{
	// clang-format off
	const auto boxOverlayFlags =
		0u
		| ImGuiWindowFlags_NoMove
		| ImGuiWindowFlags_AlwaysAutoResize
		| ImGuiWindowFlags_NoSavedSettings
		| ImGuiWindowFlags_NoFocusOnAppearing
		| ImGuiWindowFlags_NoTitleBar
		| ImGuiWindowFlags_NoResize
		| (debugCallback ? ImGuiWindowFlags_AlwaysVerticalScrollbar : ImGuiWindowFlags_NoScrollbar)
		| ImGuiWindowFlags_NoCollapse
		| (debugCallback ? 0 : ImGuiWindowFlags_NoInputs)
	;
	// clang-format on

	const auto& style = ImGui::GetStyle();

	ImVec4 textColor;
	{
		glm::vec4 adjustedColor = color;
		if (adjustedColor.r < 0.04f && adjustedColor.g < 0.04f && adjustedColor.b < 0.04f)
		{
			adjustedColor = glm::vec4(1.0f, 1.0f, 1.0f, adjustedColor.a);
		}
		adjustedColor = glm::vec4((glm::vec3(adjustedColor) + glm::vec3(1.0f)) / 2.0f, 1.0f);
		textColor = ImVec4(adjustedColor.r, adjustedColor.g, adjustedColor.b, adjustedColor.a);
	}

	const std::string fullText = name + "\n" + text;

	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	glm::vec4 boxExtent;
	{
		const auto textSize = ImGui::CalcTextSize(fullText.c_str());
		ImVec2 boxSize(textSize.x + 2 * style.WindowPadding.x, textSize.y + 2 * style.WindowPadding.y);
		if (debugCallback)
		{
			boxSize.x += style.ScrollbarSize;
			boxSize.y += ImGui::CalcTextSize("Debug").y + 2 * style.FramePadding.y + style.ItemSpacing.y;
		}
		const float halfWidth = boxSize.x / 2.0f;
		const auto clampedX = std::clamp(pos.x, halfWidth, ImGui::GetIO().DisplaySize.x - halfWidth);
		const ImVec2 boxPos(clampedX + halfWidth, std::max(pos.y - arrowLength, .0f));
		boxExtent = glm::uvec4(boxPos.x, boxPos.y, boxSize.x, boxSize.y);
	}

	const float originalY = boxExtent.y;
	const bool fits = fitBox(_menuBarSize.y, coveredAreas, boxExtent);

	if (fits)
	{
		ImGui::SetNextWindowPos(ImVec2(boxExtent.x, boxExtent.y), ImGuiCond_Always, ImVec2(1.0f, 1.0f));
		if (!debugCallback)
		{
			ImGui::SetNextWindowSize(ImVec2(boxExtent.z, boxExtent.w));
		}
		ImGui::SetNextWindowBgAlpha(0.35f);

		if (ImGui::Begin(("Villager overlay #" + name).c_str(), nullptr, boxOverlayFlags))
		{
			ImGui::TextColored(textColor, "%s", fullText.c_str());
			if (debugCallback)
			{
				if (ImGui::CollapsingHeader("Debug"))
				{
					debugCallback();
				}
			}
		}
		ImGui::End();
	}
	ImGui::PopStyleVar();

	if (!fits)
	{
		return std::nullopt;
	}

	if (originalY == boxExtent.y)
	{
		RenderArrow("Villager overlay arrow #" + name, ImVec2(pos.x, pos.y - arrowLength), ImVec2(15, arrowLength));
	}

	return std::make_optional<glm::uvec4>(boxExtent);
}

void Gui::ShowVillagerNames() noexcept
{
	using namespace ecs::components;
	using namespace ecs::systems;

	const auto& config = Locator::config::value();
	if (!config.showVillagerOverlay)
	{
		return;
	}

	const auto& displaySize = ImGui::GetIO().DisplaySize;

	uint32_t i = 0;
	const auto& camera = Locator::camera::value();
	const glm::vec4 viewport =
	    glm::vec4(ImGui::GetStyle().WindowPadding.x, 0, displaySize.x - ImGui::GetStyle().WindowPadding.x, displaySize.y);
	std::vector<glm::vec4> coveredAreas;
	coveredAreas.reserve(Locator::entitiesRegistry::value().Size<Villager>());
	const uint32_t turn = Locator::time::has_value() ? game_clock::Turn() : 0;
	const int32_t landNumber =
	    Locator::mapScriptSystem::has_value() ? Locator::mapScriptSystem::value().Globals().landNumber : 0;
	Locator::entitiesRegistry::value().Each<const Transform, Villager, LivingAction>(
	    [this, &i, &coveredAreas, &camera, config, viewport, turn, landNumber] //
	    (const Transform& transform, Villager& villager, LivingAction& action) {
		    ++i;
		    const float height = 2.0f * transform.scale.y; // TODO(bwrsandman): get from bounding box max y
		    glm::vec3 screenPoint;
		    if (!camera.ProjectWorldToScreen(transform.position + glm::vec3(0.0f, height, 0.0f), viewport, screenPoint))
		    {
			    return;
		    }

		    // 3.5 was measured in vanilla but it is possible that it is configurable
		    float const maxDistance = 3.5f;
		    const glm::vec3 relativePosition = (camera.GetOrigin() - transform.position) / 100.0f;
		    if (glm::dot(relativePosition, relativePosition) > maxDistance * maxDistance)
		    {
			    return;
		    }

		    // in its town's owner's colour
		    const auto& registry = Locator::entitiesRegistry::value();
		    std::optional<PlayerNames> owner;
		    if (villager.town != entt::null && registry.Valid(villager.town))
		    {
			    if (const auto* town = registry.TryGet<const Town>(villager.town); town != nullptr)
			    {
				    owner = town->owner;
			    }
		    }
		    const auto color = villager_overlay::Colour(owner, villager.sex == Villager::Sex::FEMALE, landNumber);

		    // a named villager shows its name from the table
		    std::string name = "Villager #" + std::to_string(i);
		    if (const auto* named = registry.TryGet<const NamedVillager>(registry.ToEntity(villager)))
		    {
			    const auto& row = Locator::infoConstants::value().specialVillager.at(named->row);
			    name = std::string(row.name.begin(), std::ranges::find(row.name, '\0'));
		    }
		    const auto& actionSystem = Locator::livingActionSystem::value();
		    // what the villager is doing: its top state's name
		    const auto topState =
		        k_VillagerStateStrings.at(static_cast<size_t>(actionSystem.VillagerGetState(action, LivingAction::Index::Top)));
		    std::string details =
		        fmt::format("{}\nA:{} L:{:.0f}%, F:{:.2f}", topState, ecs::villager_age::AgeOf(turn, villager.birthTurn),
		                    villager.life * 100.0f, villager.food);
		    if (config.debugVillagerStates)
		    {
			    details +=
			        fmt::format("\n"
			                    "Top State:      {}\n"
			                    "Final State:    {}\n"
			                    "Previous State: {}\n"
			                    "Turns until next state change: {}\n"
			                    "Turns since last state change: {}",
			                    k_VillagerStateStrings.at(
			                        static_cast<size_t>(actionSystem.VillagerGetState(action, LivingAction::Index::Top))),
			                    k_VillagerStateStrings.at(
			                        static_cast<size_t>(actionSystem.VillagerGetState(action, LivingAction::Index::Final))),
			                    k_VillagerStateStrings.at(
			                        static_cast<size_t>(actionSystem.VillagerGetState(action, LivingAction::Index::Previous))),
			                    action.turnsUntilStateChange, action.turnsSinceStateChange);
		    }

		    std::function<void(void)> debugCallback;
		    if (config.debugVillagerNames)
		    {
			    debugCallback = [&villager, &action, &actionSystem, turn] {
				    if (villager.abode == entt::null)
				    {
					    ImGui::Text("Homeless");
				    }
				    ImGui::SliderFloat("Life", &villager.life, 0.0f, 1.0f);
				    if (auto age = static_cast<int>(ecs::villager_age::AgeOf(turn, villager.birthTurn));
				        ImGui::InputInt("Age", &age))
				    {
					    ecs::villager_age::SetBirthTurnForAge(villager, static_cast<uint32_t>(std::max(age, 0)));
				    }
				    ImGui::Text("Born on turn %u", villager.birthTurn);
				    ImGui::InputFloat("Food", &villager.food);
				    ImGui::Text("Flags: 0x%04X, last check turn %u", villager.flags, villager.lastCheckTurn);
				    ImGui::Combo("Life Stage", &villager.lifeStage, Villager::k_LifeStageStrs);
				    ImGui::Combo("Sex", &villager.sex, Villager::k_SexStrs);
				    ImGui::Combo("Tribe", &villager.tribe, k_TribeStrs);
				    ImGui::Combo("Villager Number", &villager.number, k_VillagerRoleStrs);
				    ImGui::Combo("Task", &villager.task, Villager::k_TaskStrs);

				    size_t index = 0;
				    for (const auto& str : LivingAction::k_IndexStrings)
				    {
					    if (ImGui::BeginCombo(str.data(), k_VillagerStateStrings
					                                          .at(static_cast<size_t>(actionSystem.VillagerGetState(
					                                              action, static_cast<LivingAction::Index>(index))))
					                                          .data()))
					    {
						    size_t n = 0;
						    for (const auto& stateStr : k_VillagerStateStrings)
						    {
							    const bool isSelected = static_cast<size_t>(actionSystem.VillagerGetState(
							                                action, static_cast<LivingAction::Index>(index))) == n;
							    if (ImGui::Selectable(stateStr.data(), isSelected))
							    {
								    actionSystem.VillagerSetState(action, static_cast<LivingAction::Index>(index),
								                                  static_cast<VillagerStates>(n), true);
							    }

							    // Set the initial focus when opening the combo (scrolling + keyboard navigation focus)
							    if (isSelected)
							    {
								    ImGui::SetItemDefaultFocus();
							    }
							    ++n;
						    }
						    ImGui::EndCombo();
					    }
					    ++index;
				    }
			    };
		    }

		    const auto area = RenderVillagerName(coveredAreas, name, details, color, ImVec2(screenPoint.x, screenPoint.y),
		                                         100.0f, debugCallback);
		    if (area.has_value())
		    {
			    coveredAreas.emplace_back(area.value());
		    }
	    });
}

void Gui::ShowModInfo() noexcept
{
	if (!Locator::modScripts::has_value() || !Locator::handSystem::has_value() || Locator::config::value().checkRun)
	{
		return;
	}
	const auto pointed = Locator::handSystem::value().GetCursorObject();
	if (!pointed.has_value())
	{
		return;
	}
	const auto info = Locator::modScripts::value().InfoOf(*pointed);
	if (info.empty())
	{
		return;
	}
	// clang-format off
	constexpr auto k_InfoFlags =
		0u
		| ImGuiWindowFlags_NoMove
		| ImGuiWindowFlags_NoDecoration
		| ImGuiWindowFlags_AlwaysAutoResize
		| ImGuiWindowFlags_NoSavedSettings
		| ImGuiWindowFlags_NoFocusOnAppearing
		| ImGuiWindowFlags_NoNav
		| ImGuiWindowFlags_NoInputs
		;
	// clang-format on
	// beside the pointer, below and to its right, on a dark backing
	constexpr float k_Offset = 24.0f;
	const auto mouse = ImGui::GetIO().MousePos;
	ImGui::SetNextWindowPos(ImVec2(mouse.x + k_Offset, mouse.y + k_Offset), ImGuiCond_Always);
	ImGui::SetNextWindowBgAlpha(0.6f);
	if (ImGui::Begin("Mod information", nullptr, k_InfoFlags))
	{
		for (size_t i = 0; i < info.size(); ++i)
		{
			if (i > 0)
			{
				ImGui::Separator();
			}
			ImGui::TextUnformatted(info[i].second.c_str());
		}
	}
	ImGui::End();
}

void Gui::ShowFrameCounter() noexcept
{
	const auto& config = Locator::config::value();
	const auto modChoice =
	    Locator::modScripts::has_value() ? Locator::modScripts::value().DisplayOptions().frameCounter : std::nullopt;
	if (!debug::frame_counter::IsVisible(config.showFrameCounter, config.checkRun, config.debugMode, modChoice))
	{
		return;
	}
	// clang-format off
	constexpr auto k_FrameCounterFlags =
		0u
		| ImGuiWindowFlags_NoMove
		| ImGuiWindowFlags_NoDecoration
		| ImGuiWindowFlags_AlwaysAutoResize
		| ImGuiWindowFlags_NoSavedSettings
		| ImGuiWindowFlags_NoFocusOnAppearing
		| ImGuiWindowFlags_NoNav
		| ImGuiWindowFlags_NoInputs
		;
	// clang-format on
	constexpr float k_Margin = 8.0f;

	// below the debug bar when it shows, on a dark backing so that it reads on bright land
	const auto& displaySize = ImGui::GetIO().DisplaySize;
	ImGui::SetNextWindowPos(ImVec2(displaySize.x - k_Margin, _menuBarSize.y + k_Margin), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
	ImGui::SetNextWindowBgAlpha(0.5f);
	if (ImGui::Begin("Frame Counter", nullptr, k_FrameCounterFlags))
	{
		const float framerate = ImGui::GetIO().Framerate;
		ImGui::Text("%.0f FPS  %.2f ms", framerate, framerate > 0.0f ? 1000.0f / framerate : 0.0f);
	}
	ImGui::End();
}

void Gui::ShowCameraPositionOverlay() noexcept
{
	// clang-format off
	constexpr auto k_CameraPositionOverlayFlags =
		0u
		| ImGuiWindowFlags_NoMove
		| ImGuiWindowFlags_NoDecoration
		| ImGuiWindowFlags_AlwaysAutoResize
		| ImGuiWindowFlags_NoSavedSettings
		| ImGuiWindowFlags_NoFocusOnAppearing
		| ImGuiWindowFlags_NoNav
		;
	// clang-format on

	const auto& displaySize = ImGui::GetIO().DisplaySize;
	ImGui::SetNextWindowPos(ImVec2(displaySize.x - 8.0f, displaySize.y - 8.0f), ImGuiCond_Always, ImVec2(1.0f, 1.0f));
	ImGui::SetNextWindowBgAlpha(0.35f);

	if (Locator::config::value().viewDetailOverlay)
	{
		if (ImGui::Begin("Game Details Overlay", nullptr, k_CameraPositionOverlayFlags))
		{
			const auto& camera = Locator::camera::value();
			const auto camOrigin = camera.GetOrigin();
			const auto camFocus = camera.GetFocus();
			const auto camRot = glm::degrees(camera.GetRotation());
			ImGui::Text("Camera Origin: (%.1f,%.1f,%.1f)", camOrigin.x, camOrigin.y, camOrigin.z);
			ImGui::Text("Camera Focus: (%.1f,%.1f,%.1f)", camFocus.x, camFocus.y, camFocus.z);
			ImGui::Text("Camera Rotation: (%.1f,%.1f,%.1f)", camRot.x, camRot.y, camRot.z);
			// how long the current camera mode has had the camera, which a new mode starts again
			if (Locator::scriptState::has_value())
			{
				ImGui::Text("Camera Mode Seconds: %.2f", static_cast<double>(script_camera::Get().modeSeconds));
			}

			if (ImGui::IsMousePosValid())
			{
				const auto& mousePos = ImGui::GetIO().MousePos;
				ImGui::Text("Mouse Position: (%.1f,%.1f)", mousePos.x, mousePos.y);
			}
			else
			{
				ImGui::Text("Mouse Position: <invalid>");
			}

			const auto positions = Locator::handSystem::value().GetPlayerHandPositions();
			if (positions[static_cast<size_t>(ecs::systems::HandSystemInterface::Side::Left)] ||
			    positions[static_cast<size_t>(ecs::systems::HandSystemInterface::Side::Right)])
			{
				const auto position = positions[static_cast<size_t>(ecs::systems::HandSystemInterface::Side::Left)].value_or(
				    positions[static_cast<size_t>(ecs::systems::HandSystemInterface::Side::Right)].value_or(
				        glm::zero<glm::vec3>()));
				ImGui::Text("Hand Position: (%.1f,%.1f,%.1f)", position.x, position.y, position.z);
			}
			// whose the thing the hand last took was (a pile's, a field's or a fish farm's player)
			if (const auto source = Locator::handSystem::value().GetSourceOwner())
			{
				ImGui::Text("Hand Took From: player %d", static_cast<int>(*source));
			}
			else
			{
				ImGui::Text("Hand Took From: no player");
			}
			// the interface's hand state of the last turn and the tooltip it shows
			if (const auto shown = help::tooltips::ShownText())
			{
				ImGui::Text("Hand State: %d, Tooltip: %#x%s", Locator::handSystem::value().GetInterfaceHandState(), *shown,
				            help::tooltips::IsShownForced() ? " (forced)" : "");
			}
			else
			{
				ImGui::Text("Hand State: %d, Tooltip: none", Locator::handSystem::value().GetInterfaceHandState());
			}
			// what the hand's shadow carries (none after a load until the next pick-up)
			if (const auto carried = Locator::handSystem::value().GetShadowCarriedObject())
			{
				ImGui::Text("Hand's Shadow Carries: %u", static_cast<uint32_t>(entt::to_integral(*carried)));
			}
			else
			{
				ImGui::Text("Hand's Shadow Carries: nothing");
			}
			// an animal in the hand: where its clip is, and whether the hand holds it still
			if (const auto held = Locator::handSystem::value().GetRenderHandObject())
			{
				const auto& registry = std::as_const(Locator::entitiesRegistry::value());
				const auto* animal = registry.TryGet<const ecs::components::Animal>(*held);
				const auto* clip = registry.TryGet<const ecs::components::SkeletalAnimation>(*held);
				if (animal != nullptr && clip != nullptr)
				{
					ImGui::Text("Held Animal's Clip: %d at %.0f ms%s", static_cast<int>(clip->clipIndex),
					            static_cast<double>(clip->time),
					            ecs::AnimalClipHeldStill(animal->type, true) ? " (held still)" : "");
				}
			}
			// where the cursor's image is pinned while the hand holds a totem (no cursor image is drawn over the hand)
			if (const auto pin = Locator::handSystem::value().GetCursorPin())
			{
				ImGui::Text("Cursor Image Pinned: (%d,%d)", pin->x, pin->y);
			}
			else
			{
				ImGui::Text("Cursor Image Pinned: no");
			}
			// whether the hand's draw preparation stopped after its state change (hidden, a box with the mouse, the
			// interface inactive): the hand keeps its last pose and place
			ImGui::Text("Hand Preparation: %s", Locator::handSystem::value().IsDrawPreparationStopped() ? "stopped" : "runs");
			// the hand's clip and the times its bones were filled at: the clip's, and each lean range's from the lag
			{
				const auto& hand = Locator::handSystem::value();
				const auto times = hand.GetClipTimes();
				ImGui::Text("Hand Clip: %s at %d ms, lean sideways %d ms, back and forth %d ms",
				            hand.GetCurrentAnimation().c_str(), times.clipMs, times.sidewaysMs.value_or(-1),
				            times.forwardsMs.value_or(-1));
			}
			// each tree puzzle's spots, the state each shows (its count of changes, mod the puzzle's states), and whether a
			// tree has been taken from it
			if (Locator::entitiesRegistry::has_value())
			{
				Locator::entitiesRegistry::value().Each<const ecs::components::PuzzleGame, const ecs::components::TreePuzzle>(
				    [](const ecs::components::PuzzleGame& game, const ecs::components::TreePuzzle& grid) {
					    std::string states;
					    for (const auto count : grid.counts)
					    {
						    states += std::to_string(ecs::tree_puzzle::ShownState(game.type, count));
					    }
					    ImGui::Text("Tree Puzzle %d: states %s, %s", static_cast<int>(game.type), states.c_str(),
					                grid.started ? "begun" : "not begun");
				    });
				// the totem puzzle's kept height of each totem, 0 to 4, and whether a totem has been moved
				Locator::entitiesRegistry::value().Each<const ecs::components::TotemPuzzle>(
				    [](const ecs::components::TotemPuzzle& arc) {
					    std::string heights;
					    for (const auto height : arc.heights)
					    {
						    heights += std::to_string(height);
					    }
					    ImGui::Text("Totem Puzzle: heights %s, %s", heights.c_str(), arc.started ? "begun" : "not begun");
				    });
				// the lion maze's wolf and sheep squares, the wolf's walk (0 turning, 1 walking, 2 there) and whether a bell
				// rang
				Locator::entitiesRegistry::value().Each<const ecs::components::LionMaze>(
				    [](const ecs::components::LionMaze& maze) {
					    ImGui::Text("Lion Maze: wolf %d,%d sheep %d,%d walk %d, %s", maze.wolfSquare.x, maze.wolfSquare.y,
					                maze.sheepSquare.x, maze.sheepSquare.y, static_cast<int>(maze.walk),
					                maze.started ? "begun" : "not begun");
					    // a Theseus maze's villager, his square and his walk
					    if (maze.villager != entt::null)
					    {
						    ImGui::Text("Theseus Maze: villager %d,%d walk %d", maze.villagerSquare.x, maze.villagerSquare.y,
						                static_cast<int>(maze.villagerWalk));
					    }
				    });
			}
			// what the cursor's pick took and its view depth (the screen pick of the drawn objects)
			if (const auto picked = Locator::handSystem::value().GetPickReadout(); picked.has_value())
			{
				ImGui::Text("Picked: entity %u at view depth %.3f", entt::to_integral(picked->object),
				            static_cast<double>(picked->viewDepth));
			}
			else
			{
				ImGui::TextUnformatted("Picked: nothing");
			}
			// the hand's last pick-up reaction, and whether it is still offered
			if (const auto reaction = Locator::handSystem::value().GetPickUpReaction(); reaction != 0)
			{
				ImGui::Text("Pick-up reaction: %u, %s", reaction,
				            ecs::effects::reactions::Find(reaction) != nullptr ? "offered" : "ended");
			}
			else
			{
				ImGui::TextUnformatted("Pick-up reaction: none yet");
			}
			ImGui::Text("Hidden hand's pointer: %s", Locator::handSystem::value().ShowsHiddenHandPointer() ? "drawn" : "none");
			// the words' box at the hand: the hand's point projected without clipping, and the box kept on the screen
			if (const auto hands = Locator::handSystem::value().GetPlayerHands();
			    Locator::camera::has_value() && Locator::windowing::has_value() && !hands.empty() &&
			    Locator::entitiesRegistry::value().Valid(hands[0]))
			{
				const auto& handCamera = Locator::camera::value();
				const auto size = Locator::windowing::value().GetSize();
				const auto handAt = Locator::entitiesRegistry::value().Get<ecs::components::Transform>(hands[0]).position;
				const auto projected =
				    screen_point::Project(graphics::billboard::CameraFrame::From(handCamera),
				                          screen_point::LensOf(size.x, size.y, handCamera.GetHorizontalFieldOfView()), handAt);
				if (projected.has_value())
				{
					const auto box = graphics::key_or_mouse::BoxAtTheHand(
					    glm::vec2(std::trunc(projected->pixel.x), std::trunc(projected->pixel.y)), 0, 0,
					    help::tooltips::IconSize(size.y), size.x, size.y);
					ImGui::Text("Words' anchor: (%.1f, %.1f), box at (%d, %d)", static_cast<double>(projected->pixel.x),
					            static_cast<double>(projected->pixel.y), box.x, box.y);
				}
				else
				{
					ImGui::TextUnformatted("Words' anchor: none (the hand at or behind the eye)");
				}
			}
			// the hand's distance from the eye along the mouse ray, which stays put while the preparation is stopped
			// and whether the land point under it stopped short by the hand's own size
			ImGui::Text("Hand Distance: %.2f, on the creature %.2f, in the temple %.2f, hand size subtracted: %s",
			            static_cast<double>(Locator::handSystem::value().GetHandDistance()),
			            static_cast<double>(Locator::handSystem::value().GetCreatureHandDistance()),
			            static_cast<double>(Locator::handSystem::value().GetCitadelHandDistance()),
			            Locator::handSystem::value().SubtractsHandSize() ? "yes" : "no");
			// while a creature is offered what the hand holds, the distance its scale is taken from
			if (const auto take = Locator::handSystem::value().GetTakePointDistance())
			{
				ImGui::Text("Hand scale from the creature's take point, %.2f away", static_cast<double>(*take));
			}
			// the creature state's palm, the up the hand on a creature is turned by
			const auto palm = Locator::handSystem::value().GetCreaturePalm();
			ImGui::Text("Creature Palm: (%.3f, %.3f, %.3f)", static_cast<double>(palm.x), static_cast<double>(palm.y),
			            static_cast<double>(palm.z));
			// the empty hand's up: over a felt face (a creature's skin too) it leans back towards the eye
			const auto up = Locator::handSystem::value().GetNormalUp();
			ImGui::Text("Hand Up: (%.3f, %.3f, %.3f)", static_cast<double>(up.x), static_cast<double>(up.y),
			            static_cast<double>(up.z));
			// the mouse ray's direction the hand was last placed along
			const auto ray = Locator::handSystem::value().GetMouseRayDirection();
			ImGui::Text("Mouse Ray: (%.7f, %.7f, %.7f)", static_cast<double>(ray.x), static_cast<double>(ray.y),
			            static_cast<double>(ray.z));
			// where the cursor met the temple's room as it was last drawn, which the temple's hand goes by
			if (Locator::temple::has_value())
			{
				const auto point = Locator::temple::value().GetRoomCursorPoint();
				ImGui::Text("Temple Room Cursor Point: (%.2f, %.2f, %.2f)", static_cast<double>(point.x),
				            static_cast<double>(point.y), static_cast<double>(point.z));
			}
			// the strengths of the camera's helper icons by the hand
			if (_gameHost != nullptr)
			{
				const auto& tricons = _gameHost->GetHandTriconFades();
				ImGui::Text("Camera Icons: pitch %.2f rotate %.2f zoom %.2f cross %.2f", static_cast<double>(tricons[0]),
				            static_cast<double>(tricons[1]), static_cast<double>(tricons[2]), static_cast<double>(tricons[3]));
			}
			// the menu's page shown and the one fading out under it
			if (auto* gameInterface = _gameHost != nullptr ? _gameHost->GetInterface() : nullptr; gameInterface != nullptr)
			{
				const auto& fades = gameInterface->GetMenu().GetFades();
				const auto shown = fades.Shown();
				const auto leaving = fades.Leaving();
				ImGui::Text("Menu Pages: shown %d at %.2f, leaving %d at %.2f", shown ? static_cast<int>(shown->first) : -1,
				            static_cast<double>(shown ? shown->second : 0.0f), leaving ? static_cast<int>(leaving->first) : -1,
				            static_cast<double>(leaving ? leaving->second : 0.0f));
				ImGui::Text("Temple Boxes: tattoo editor at %.2f, story history at %.2f",
				            static_cast<double>(gameInterface->GetTattooEditor().GetAlpha()),
				            static_cast<double>(gameInterface->GetStoryHistoryBox().GetAlpha()));
			}
			// the body the Players page's tattoo editor shows, while it is open
			if (Locator::tattooEditorSystem::has_value() && Locator::entitiesRegistry::has_value())
			{
				const auto menuBody = Locator::tattooEditorSystem::value().GetShown();
				const auto* shown = menuBody.has_value() ? std::as_const(Locator::entitiesRegistry::value())
				                                               .TryGet<const ecs::components::TattooMenuCreature>(*menuBody)
				                                         : nullptr;
				if (shown != nullptr)
				{
					ImGui::Text("Menu Tattoo Editor: %s", tattoo_menu::Readout(shown->shown, shown->life).c_str());
				}
			}

			const auto* stats = bgfx::getStats();
			const auto* caps = bgfx::getCaps();
			ImGui::Text("Num Vertex Buffers: %u/%u", stats->numVertexBuffers, caps->limits.maxVertexBuffers);
			ImGui::Text("Num Textures: %u/%u", stats->numTextures, caps->limits.maxTextures);
			// the meshes made for this game's entities (partly built, damaged, fragments), which its end takes away
			if (Locator::resources::has_value())
			{
				ImGui::Text("Generated Meshes: %zu", Locator::resources::value().CountGeneratedMeshes());
			}

			if (_gameHost != nullptr)
			{
				ImGui::Text("Game Turn: %u (%.3f ms)%s", game_clock::Turn(), _gameHost->GetDeltaTime().count(),
				            game_clock::IsPaused() ? " - paused" : "");
			}
		}
		ImGui::End();
	}
}
