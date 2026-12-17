/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/
// The player's own temple struck by a lightning bolt, then the game quick saved and loaded again, as a land timeline on
// the game's own Land 1 with the SkipBox answered 3 (docs/wiki/project/scenarios.md, "Playing a timeline on a land").
// A struck heart starts its beam's source, a spot visual kept for good, which the save names by its container and the
// load gives back to the heart.
#include <cstddef>

#include <vector>

#include <glm/vec2.hpp>

#include "Enums.h"
#include "Input/BindableActions.h"
#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
using Kind = Command::Kind;

/// The Action (right) button
constexpr size_t k_ActionButton = 3;
/// The player's temple's heart on Land 1
constexpr glm::vec2 k_Heart {1915.1f, 2508.9f};
/// Where the bolt is poured: 25 south of the heart, so that the temple stands ahead of the hand within the bolt's
/// search radius and along the camera's line
constexpr glm::vec2 k_PourBelow {k_Heart.x, k_Heart.y - 25.0f};
/// Seconds from the land's start to past its opening scene
constexpr float k_AfterTheOpening = 25.0f;
/// How long the Action button pours the bolt
constexpr float k_PourSeconds = 3.5f;

Command PressKey(input::BindableActionMap action, float delay)
{
	return {.kind = Kind::PressKey, .delaySeconds = delay, .value = static_cast<size_t>(action)};
}

std::vector<Command> TempleStruck()
{
	std::vector<Command> all {{.kind = Kind::ClickTexts, .value = 1}};
	// [shortcut] the seed given to the hand as a bubble's would be, once the land's opening scene of the creatures in their
	// glade has given the camera back (it holds the wide screen, which refuses the quick save, for about 18 seconds)
	all.push_back({.kind = Kind::HoldSeed,
	               .delaySeconds = k_AfterTheOpening,
	               .value = static_cast<size_t>(SpellSeedType::LightningBolt)});
	all.push_back({.kind = Kind::CameraTo,
	               .delaySeconds = 1.0f,
	               .eye = {k_PourBelow.x, 45.0f, k_PourBelow.y - 70.0f},
	               .look = {k_PourBelow.x, 5.0f, k_PourBelow.y}});
	// [real] the bolt poured with the temple straight ahead along the camera's line
	all.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_PourBelow});
	all.push_back({.kind = Kind::PointerPress, .delaySeconds = 1.0f, .waitUntilFree = true, .value = k_ActionButton});
	all.push_back({.kind = Kind::PointerRelease, .delaySeconds = k_PourSeconds, .value = k_ActionButton});
	all.push_back({.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1});
	all.push_back({.kind = Kind::HandDrop, .delaySeconds = 0.5f});
	all.push_back({.kind = Kind::WaitHandEmpty, .waitUntilFree = true});
	// [real] quick saved once the bolt has struck, then loaded again, as their keys ask for them
	all.push_back(PressKey(input::BindableActionMap::QUICK_SAVE, 5.0f));
	all.push_back(PressKey(input::BindableActionMap::QUICK_LOAD, 5.0f));
	return all;
}
} // namespace

void testbed_scenarios::AddLandTempleStruckScenarios(std::vector<Scenario>& all)
{
	all.push_back({
	    .id = "story.temple_struck_saved_land1",
	    .name = "Land 1: the player's temple struck by a lightning bolt, then quick saved and loaded",
	    .facet = Facet::Story,
	    .description = "Played on Land 1 with the SkipBox answered 3, as land:Land1.txt:<frames>:skip=3/30:"
	                   "timeline=story.temple_struck_saved_land1, in a run that keeps the player's profile. A lightning "
	                   "bolt is given to the hand and poured 25 south of the player's temple with the camera looking "
	                   "north along the line to it; once it has struck, the game is quick saved and then loaded.",
	    .expected = "The bolt strikes the temple and its heart starts its beam's source; the quick save is written into "
	                "slot 19 with no refusal, and the load reads it back.",
	    .commands = TempleStruck(),
	    .onLand = true,
	});
}
