/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <glm/fwd.hpp>
#include <imgui.h>

#include "DebugGuiInterface.h"
#include "Graphics/GraphicsHandle.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::debug::habitat_view
{
class View;
}

namespace openblack::debug::gui
{

class Window;

class Gui final: public DebugGuiInterface
{
public:
	Gui(ImGuiContext* imgui, uint16_t viewId, std::vector<std::unique_ptr<Window>>&& debugWindows, bool headless) noexcept;
	~Gui() noexcept override;

	[[nodiscard]] bool StealsFocus() const noexcept override;
	[[nodiscard]] bool IsMouseOverWindow() const noexcept override;
	void SetScale(float scale) noexcept override;
	void SetMenuBarVisible(bool visible) noexcept override { _menuBarVisible = visible; }
	bool ProcessEvents(const SDL_Event& event) noexcept override;
	bool Loop() noexcept override;
	void OpenWindow(std::string_view name) noexcept override;
	void SetGameHost(GameHost* host) noexcept override;
	void Draw() noexcept override;
	[[nodiscard]] std::string ReadStartSettings() const noexcept override;
	void StartFromSettings(const std::string& settings) noexcept override;

private:
	bool CreateFontsTextureBgfx() noexcept;
	bool CreateDeviceObjectsBgfx() noexcept;
	void NewFrame() noexcept;
	void RenderDrawDataBgfx(ImDrawData* drawData) noexcept;

	void RenderArrow(const std::string& name, const ImVec2& pos, const ImVec2& size) const noexcept;
	std::optional<glm::uvec4> RenderVillagerName(const std::vector<glm::vec4>& coveredAreas, const std::string& name,
	                                             const std::string& text, const glm::vec4& color, const ImVec2& pos,
	                                             float arrowLength, std::function<void(void)> debugCallback) const noexcept;
	bool ShowMenu() noexcept;
	void ShowVillagerNames() noexcept;
	/// The frames per second and the time of a frame in the top-right corner, while playing (Debug/FrameCounter.h)
	void ShowFrameCounter() noexcept;
	/// With mods, the mods' lines of information on the thing the hand points at (sdk.ui.thing_info), beside the
	/// pointer; none in a check run, without mods, or for a thing without any. Drawing only
	void ShowModInfo() noexcept;
	void ShowCameraPositionOverlay() noexcept;

	ImGuiContext* _imgui;
	const bool _headless;
	ImVec2 _menuBarSize;
	uint64_t _time {0};
	graphics::ProgramHandle _program;
	graphics::ProgramHandle _imageProgram;
	graphics::TextureHandle _texture;
	graphics::UniformHandle _s_tex;
	graphics::UniformHandle _u_imageLodEnabled;
	const uint16_t _viewId;
	std::vector<std::unique_ptr<Window>> _debugWindows;
	/// The grass habitat view, made the first time it is switched on
	std::unique_ptr<habitat_view::View> _grassHabitat;
	std::string _screenshotFilename = "screenshot.png";
	bool _stealsFocus = false;
	/// (test runs) The mouse position the input replay last gave, which the debug bar takes over the real pointer's
	std::optional<ImVec2> _replayedMouse;
	bool _menuBarVisible = true;
	/// The game the menus load islands and the testbed in and read the last frame of, once it is given
	GameHost* _gameHost {nullptr};
	/// "Load Island" takes the player's creature along, as the game's land change does; a tester can switch it off
	bool _islandTakesCreature = true;
};
} // namespace openblack::debug::gui
