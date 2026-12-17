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

#include <functional>
#include <string>
#include <string_view>

namespace openblack::ecs::systems
{

/// When a mod's load step runs, behind the game's loading screen (docs/wiki/sdk/api.md#load-steps)
enum class ModLoadPhase : uint8_t
{
	/// once, at the program's start, once the tips screen shows (after the pre-intro)
	Start,
	/// at every land load (a new game, Load Island, a saved game), once the land and its scripts' things are made
	Land,
	/// at every land load too, once the camera is placed (the start camera, a saved game's): at the start of the
	/// land's first frame, before its first turn and its first draw, the loading screen's last picture still shown
	Camera,
};

/// How far a step is, for the loading screen's line ("17 of 50"); a total of 0 shows no count. `frame` draws the
/// loading screen again with the step's line (when its clock says so) and keeps the window answering: a step that
/// works a long time in one call calls it between its pieces
struct ModLoadProgress
{
	uint32_t done {0};
	uint32_t total {0};
	std::function<void()> frame;
};

/// A mod's work behind the loading screen: `run` is called again and again until it gives true (done); each call should
/// take no more than a few tens of ms, or share its work on workers and come back (a call over 200 ms that drew no
/// frame logs one warning)
struct ModLoadStep
{
	/// the mod's id, and its name as the loading screen shows it (translated)
	std::string mod;
	std::u16string name;
	/// what it does, in the mod's words; may be empty
	std::u16string label;
	ModLoadPhase phase {ModLoadPhase::Land};
	std::function<bool(ModLoadProgress&)> run;
	/// dropped once done (a Start step, or a step for one land only); else it runs again at every land load
	bool once {false};
};

/// The mods' load steps (Locator::modLoadSteps): there only with the mods' scripts, so without mods no step runs, no
/// frame is drawn and the loading screen shows no line
class ModLoadStepsInterface
{
public:
	virtual ~ModLoadStepsInterface() = default;
	/// A step, run after those added before it of the same phase (the mods' load order, then the order of the calls)
	virtual void Add(ModLoadStep step) = 0;
	/// Runs the phase's steps in order, each until done; after each call `frame` is given the loading screen's line
	/// ("<mod>: <label>, <done> of <total>"). A step that throws is dropped with one log line
	virtual void Run(ModLoadPhase phase, const std::function<void(std::u16string_view line)>& frame) = 0;
	/// Whether the phase has a step to run
	[[nodiscard]] virtual bool Has(ModLoadPhase phase) const = 0;
};

} // namespace openblack::ecs::systems
