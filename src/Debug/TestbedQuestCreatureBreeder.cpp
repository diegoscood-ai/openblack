/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// Land 1's silver scroll The Creature Breeder as a land timeline on the game's own Land 1 with the SkipBox answered 3
// (docs/wiki/project/scenarios.md, "Playing a timeline on a land"): the land's control script starts the breeder as it
// runs the skip branch. The timeline presses the scroll over the kennels with the hand, lets the breeder's show of his
// creatures play, leaves the offer alone until it runs out, then presses the scroll again when it comes back. The points
// are map coordinates, taken from the places the quest's script names; none has yet been seen in a running game.

#include <cstddef>
#include <cstdint>

#include <string_view>
#include <utility>
#include <vector>

#include "TestbedLandTimeline.h"
#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
using Kind = Command::Kind;
using testbed_land_timeline::Compare;
using testbed_land_timeline::ThingNear;

/// The wait for a task of a script: running
constexpr size_t k_Running = 0;
/// The Action (right) button
constexpr size_t k_ActionButton = 3;
/// The kennels, where the scroll is put up 5 above the house
constexpr glm::vec2 k_Kennels {1899.27f, 3411.21f};
/// The scroll comes 10 seconds after the breeder starts, and 10 seconds after each offer closes
constexpr float k_ScrollSeconds = 12.0f;

/// The globals and scripts the quest is read by
constexpr std::string_view k_Globals = "BreederRunning GlobalCurrentCreature GlobalOldCreature NrOfChoosenCreature";
constexpr std::string_view k_Scripts = "CreatureBreeder SpecialStored SwapCreaturesAtBreeder ChallengeHighlightNotify";

Command Log(float delay, size_t period = 0)
{
	return {.kind = Kind::LogGlobals, .delaySeconds = delay, .value = period, .global = k_Globals, .script = k_Scripts};
}

Command WaitGlobal(std::string_view global, float value)
{
	return {.kind = Kind::WaitGlobal, .waitUntilFree = true, .amount = value, .global = global, .compare = Compare::Equal};
}

/// The camera 30 south of the kennels and 20 up, looking at them, once the scroll has come
Command CameraOnTheKennels()
{
	return {.kind = Kind::CameraTo,
	        .delaySeconds = k_ScrollSeconds,
	        .eye = {k_Kennels.x, 20.0f, k_Kennels.y - 30.0f},
	        .look = {k_Kennels.x, 5.0f, k_Kennels.y}};
}

/// The scroll over the kennels pressed on with the hand: the pointer on the drawn scroll, the Action button pressed once
/// the hand is over it and let go, as a player clicks it
void PressTheScroll(std::vector<Command>& commands)
{
	commands.push_back({.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = k_Kennels, .value = 1});
	commands.push_back({.kind = Kind::PointerPress,
	                    .delaySeconds = 0.5f,
	                    .waitUntilFree = true,
	                    .value = k_ActionButton,
	                    .thing = ThingNear {.type = script::ObjectType::Highlight, .point = k_Kennels, .radius = 15.0f}});
	commands.push_back({.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = k_ActionButton});
}

std::vector<Command> TwoVisits()
{
	std::vector<Command> commands {
	    {.kind = Kind::ClickTexts, .value = 1},
	    {.kind = Kind::WaitTask, .waitUntilFree = true, .value = k_Running, .script = "CreatureBreeder"},
	    Log(0.0f, 20),
	    // [camera] the kennels, once the scroll is up
	    CameraOnTheKennels(),
	};
	// [real] the scroll pressed on: the show of the creatures, then their offer
	PressTheScroll(commands);
	commands.push_back(WaitGlobal("BreederRunning", 1.0f));
	// the offer is left alone until its time runs out
	commands.push_back(WaitGlobal("BreederRunning", 0.0f));
	commands.push_back(Log(1.0f));
	// [camera] the kennels again; [real] the scroll pressed on when it is back: the show again
	commands.push_back(CameraOnTheKennels());
	PressTheScroll(commands);
	commands.push_back(WaitGlobal("BreederRunning", 1.0f));
	commands.push_back(Log(10.0f));
	return commands;
}
/// Land 4's kennels, the first creature the breeder shows (his row starts at the creature place), and a point beside it
/// for the player's creature, within the 50 of it the swap asks for
constexpr glm::vec2 k_KennelsL4 {3760.273f, 3412.651f};
constexpr glm::vec2 k_FirstShownL4 {3767.373f, 3417.875f};
constexpr glm::vec2 k_BesideTheFirstL4 {3787.0f, 3420.0f};

/// The camera south of Land 4's kennels and above them, looking at them and the row of creatures
Command CameraOnTheKennelsL4(float delay)
{
	return {.kind = Kind::CameraTo,
	        .delaySeconds = delay,
	        .eye = {k_KennelsL4.x + 5.0f, 72.0f, k_KennelsL4.y - 30.0f},
	        .look = {k_KennelsL4.x + 5.0f, 52.0f, k_KennelsL4.y + 3.0f}};
}

/// A highlight near a point pressed on with the hand, as a player clicks it
void PressHighlight(std::vector<Command>& commands, glm::vec2 at, float radius)
{
	commands.push_back({.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = at, .value = 1});
	commands.push_back({.kind = Kind::PointerPress,
	                    .delaySeconds = 0.5f,
	                    .waitUntilFree = true,
	                    .value = k_ActionButton,
	                    .thing = ThingNear {.type = script::ObjectType::Highlight, .point = at, .radius = radius}});
	commands.push_back({.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = k_ActionButton});
}

std::vector<Command> SwapOnLand4()
{
	std::vector<Command> commands {
	    {.kind = Kind::ClickTexts, .value = 1},
	    {.kind = Kind::WaitTask, .waitUntilFree = true, .value = k_Running, .script = "CreatureBreeder"},
	    Log(0.0f, 20),
	    // [camera] the kennels, once the scroll is up
	    CameraOnTheKennelsL4(k_ScrollSeconds),
	};
	// [real] the scroll pressed on: the show of the creatures, then their offer
	PressHighlight(commands, k_KennelsL4, 15.0f);
	commands.push_back(WaitGlobal("BreederRunning", 1.0f));
	// [shortcut] the player's creature beside the row, as the leash would lead it there
	commands.push_back({.kind = Kind::MoveThing, .delaySeconds = 2.0f, .point = k_BesideTheFirstL4});
	// [real] the first creature's scroll pressed on: the two creatures walk to their spots and face each other; then
	// the scroll pressed on again confirms the swap, as on Land 1 (a press aimed at the shown creature lands on the next
	// creature's scroll beside it, which offers that one instead)
	PressHighlight(commands, k_FirstShownL4, 6.0f);
	commands.push_back(Log(12.0f));
	// the creature itself pressed on, at its head: the script's confirm takes a press on the shown creature, and after
	// the first press its own scroll is no longer drawn, so a scroll press lands on the next creature's
	const ThingNear shown {.type = script::ObjectType::Creature,
	                       .point = k_FirstShownL4,
	                       .radius = 40.0f,
	                       .aimShare = 0.85f,
	                       .notPlayersCreature = true};
	// the pointer put on the shown creature and kept there, then the press on it
	commands.push_back({.kind = Kind::PointerTo, .delaySeconds = 30.0f, .thing = shown});
	commands.push_back({.kind = Kind::PointerPress, .delaySeconds = 0.5f, .value = k_ActionButton, .thing = shown});
	commands.push_back({.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = k_ActionButton});
	// the walks, the beam and the new creature's first plans after its release
	commands.push_back(Log(60.0f));
	return commands;
}

/// Land 1's second creature in the breeder's row, the one the user swapped for in a game of 2026-12-01, and a point 12
/// east of it for the player's creature, within the 50 of it the swap asks for
constexpr glm::vec2 k_SecondShown {1888.321f, 3407.292f};
constexpr glm::vec2 k_BesideTheSecond {1900.0f, 3407.0f};
/// How long the swap's walks, its beam and the new creature's first plans after its release are watched
constexpr float k_AfterTheSwapSeconds = 60.0f;

std::vector<Command> SwapOnLand1()
{
	std::vector<Command> commands {
	    {.kind = Kind::ClickTexts, .value = 1},
	    {.kind = Kind::WaitTask, .waitUntilFree = true, .value = k_Running, .script = "CreatureBreeder"},
	    Log(0.0f, 20),
	    // [camera] the kennels, once the scroll is up
	    CameraOnTheKennels(),
	};
	// [real] the scroll pressed on: the show of the creatures, then their offer
	PressTheScroll(commands);
	commands.push_back(WaitGlobal("BreederRunning", 1.0f));
	// [shortcut] the player's creature beside the row, as the leash would lead it there
	commands.push_back({.kind = Kind::MoveThing, .delaySeconds = 2.0f, .point = k_BesideTheSecond});
	// [real] the second creature's scroll pressed on: the two creatures walk to their spots and face each other; then
	// the scroll pressed on again confirms the swap, as the script takes a press on the scroll or the creature
	PressHighlight(commands, k_SecondShown, 3.0f);
	commands.push_back(Log(12.0f));
	PressHighlight(commands, k_SecondShown, 30.0f);
	commands.push_back(Log(k_AfterTheSwapSeconds));
	return commands;
}
} // namespace

void testbed_scenarios::AddQuestCreatureBreederScenarios(std::vector<Scenario>& all)
{
	all.push_back({
	    .id = "story.q_creature_breeder",
	    .name = "Land 1: The Creature Breeder, two visits",
	    .facet = Facet::Story,
	    .description = "On Land 1 with the SkipBox answered 3, where the land's control script starts the breeder: the "
	                   "texts that wait for a click are clicked on. Once the scroll over the kennels is up it is pressed "
	                   "on with the hand; the breeder's show is let play and his offer left alone until it runs out; the "
	                   "scroll is pressed on again when it comes back.",
	    .expected = "The breeder is made at his start, unhurtable and not to be picked up; 10 seconds on the scroll stands "
	                "5 above the kennels. The press brings the cut scene: the breeder at his soap box, the camera on the "
	                "kennels, every special creature but the player's own species made in a row with a sparkle, the "
	                "two-subject camera and text 5097; each creature gets its swap scroll (BreederRunning=1). Once the "
	                "offer runs out (BreederRunning=0) the scroll comes back 10 seconds later and the second press shows "
	                "the creatures again.",
	    .commands = TwoVisits(),
	    .onLand = true,
	});
	{
		// [shortcut] the species the breeder last swapped away the ape, as an ape swapped away and got back another way
		// leaves it: the breeder's second cut scene's condition (the previous and the current species both the ape)
		auto commands = TwoVisits();
		commands.insert(std::next(commands.begin()),
		                Command {.kind = Kind::SetGlobal, .delaySeconds = 1.0f, .amount = 0.0f, .global = "GlobalOldCreature"});
		all.push_back({
		    .id = "story.q_creature_breeder_ape_again",
		    .name = "Land 1: The Creature Breeder, an ape got back after an ape was swapped away",
		    .facet = Facet::Story,
		    .description = "As story.q_creature_breeder, with GlobalOldCreature set to 0 at the start (a shortcut for an "
		                   "ape swapped away at the breeder and an ape had again another way); the player's creature is "
		                   "the ape.",
		    .expected = "The press brings the show and then the second cut scene: the advisors out, the camera to its "
		                "second spot, texts 5098 to 5102 in turn, the advisors home. Unverified: that the player's creature "
		                "here is the ape (GlobalCurrentCreature 0).",
		    .commands = std::move(commands),
		    .onLand = true,
		});
	}
	all.push_back({
	    .id = "story.q_creature_breeder_swap",
	    .name = "Land 1: The Creature Breeder, a swap for his second creature",
	    .facet = Facet::Story,
	    .description = "On Land 1 with the SkipBox answered 3, as story.q_creature_breeder: the texts that wait for a click "
	                   "are clicked on. Once the scroll over the kennels is up it is pressed on with the hand; when the "
	                   "creatures are offered the player's creature is put 12 east of the second (the timeline's act), "
	                   "the second creature's scroll is pressed on and, 12 seconds later, pressed on again to confirm; "
	                   "the swap and the new creature's first minute are logged. For the creature's walk after the swap, "
	                   "with OPENBLACK_CREATURE_STEP_TRACE and OPENBLACK_CREATURE_ROUTE_TRACE.",
	    .expected = "The two creatures walk to Land 1's swap spots, (1907.51, 3503.68) and (1902.49, 3514.50); the "
	                "confirm swaps them (GlobalOldCreature, GlobalCurrentCreature); released, the new creature walks "
	                "where its plans take it.",
	    .commands = SwapOnLand1(),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.the_creature_breeder_swap_land4",
	    .name = "Land 4: The Creature Breeder, a swap at the kennels",
	    .facet = Facet::Story,
	    .description =
	        "Played after a quest run's start on Land 4 (quest=SetupLand4/BeginLand4(1)/RunCreatureBreederLand(4) on "
	        "Land4.txt): the texts that wait for a click are clicked on. Once the scroll over the kennels is up "
	        "it is pressed on with the hand; when the creatures are offered the player's creature is put beside "
	        "the row (the timeline's act), the first creature's scroll is pressed on and, once the two face "
	        "each other, the shown creature is pressed on at its head to confirm.",
	    .expected = "The press brings the show and the offer (BreederRunning=1). Pressing the first creature walks the "
	                "player's creature and it to Land 4's two swap spots, (3809.05, 3426.56) and (3791.98, 3427.96); the "
	                "confirm swaps them, and the swap reads both species (GlobalOldCreature, GlobalCurrentCreature).",
	    .commands = SwapOnLand4(),
	    .onLand = true,
	});
}
