/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <string>

#include "Window.h"

namespace openblack::debug::gui
{

/// What went on with each mod (docs/wiki/sdk/mods.md#the-mods-debug-window): its state and why, every line the loader
/// and its scripts wrote for it, its settings, what it registered and its scripts' cost; the same text copied to the
/// clipboard or written to the run's mods_report.txt. Debug mode only, and only with the mod loader
class ModsWindow final: public Window
{
public:
	ModsWindow() noexcept;

protected:
	void Draw() noexcept override;
	void Update() noexcept override {}
	void ProcessEventOpen(const SDL_Event&) noexcept override {}
	void ProcessEventAlways(const SDL_Event&) noexcept override {}

private:
	bool _errorsOnly {false};
	/// What the last Write said
	std::string _written;
};

} // namespace openblack::debug::gui
