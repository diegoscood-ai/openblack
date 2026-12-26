/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// Land 1's last gold scroll, Leave Through the Vortex, as a land timeline: played on the game's own Land 1 through a
// land entry's timeline= (docs/wiki/project/scenarios.md, "Playing a timeline on a land"), after the quest run has
// started the quest's script with the globals the storm would have set. It brings the camera to the vortex's place,
// lets both cut-scenes play, drops something into the vortex, presses on the scroll and waits for the land to be told
// to end. The points are map coordinates, taken from the places the challenge script names; none is yet seen in a
// running game.

#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <array>
#include <iterator>
#include <string_view>
#include <vector>

#include "Input/BindableActions.h"
#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
using Kind = Command::Kind;
using testbed_land_timeline::Compare;
using testbed_land_timeline::ThingNear;

Command WaitTask(std::string_view script)
{
	return {.kind = Kind::WaitTask, .waitUntilFree = true, .script = script};
}

Command WaitText(uint32_t text, bool read)
{
	return {.kind = Kind::WaitText, .waitUntilFree = true, .value = text, .read = read};
}

/// Where the vortex opens and its scroll stands (the quest's own marker, at its height of 11.4 above the sea)
constexpr glm::vec2 k_Vortex {1700.2275f, 2520.1829f};
/// The camera put south of the vortex looking at it: well within the 200 the quest's first wait asks for, and the 150
/// and the view its second wait asks for
constexpr glm::vec3 k_VortexEye {k_Vortex.x, 40.0f, k_Vortex.y - 60.0f};
constexpr glm::vec3 k_VortexLook {k_Vortex.x, 11.0f, k_Vortex.y};
/// The scroll, made over the vortex once the second cut-scene's lines are said
constexpr ThingNear k_VortexScroll {.type = script::ObjectType::Highlight, .point = k_Vortex, .radius = 15.0f};
/// What the player picks up and lets go of, which brings the shepherd back: a cow of the herd the land makes just south
/// of the vortex, at its flock's middle. A testbed choice: the quest takes anything that is in the hand, and its letting
/// go anywhere
constexpr glm::vec2 k_Herd {1687.09f, 2489.71f};
constexpr ThingNear k_TestCow {
    .type = script::ObjectType::Animal, .subtype = 8, .point = k_Herd, .radius = 30.0f, .aliveOnly = true};
/// The camera put south of the herd looking at it, so that the pointer can be put on a cow
constexpr glm::vec3 k_HerdEye {k_Herd.x, 40.0f, k_Herd.y - 60.0f};
constexpr glm::vec3 k_HerdLook {k_Herd.x, 2.0f, k_Herd.y};
/// How long the Action button is held on the cow to pick it up, past the hand's grab wait
constexpr float k_GrabHoldSeconds = 0.6f;
/// The shepherd the opening cut-scene makes by the vortex, a villager of his kind there
constexpr ThingNear k_Shepherd {
    .type = script::ObjectType::Villager, .subtype = 53, .point = {1692.64f, 2543.364f}, .radius = 20.0f};
/// The globals and scripts the quest's end is read by
constexpr std::string_view k_VortexGlobals = "IsSkippingCreatureGuide OpenVortexL1 VortexOpen PlayerCreatureType LeaveLandNow";
constexpr std::string_view k_VortexScripts = "LeaveThroughVortexL1 QuestHighlightNotify";
} // namespace

void openblack::testbed_scenarios::AddQuestVortexLand1Scenarios(std::vector<Scenario>& all)
{
	// The quest started after the glade's choice, as the land's control script starts it in the background after the
	// guide's lessons (a land entry's quest=SetupLand1/ProtectGateKeysFlag=1/ProtectGateKeys/ChooseYourCreature with
	// timeline=quest.choose_your_creature/quest.the_lost_brother/quest.the_sculptor_and_glade/
	// quest.leave_through_the_vortex_land_1): the guide kept, the storm's go-ahead given, the advisor's line, the camera
	// brought near, the opening cut-scene, a villager dropped into the vortex, the shepherd's return, the scroll pressed on
	all.push_back({
	    .id = "quest.leave_through_the_vortex_land_1",
	    .name = "Land 1 quest run: Leave Through the Vortex, from the golden light to the dive",
	    .facet = Facet::Story,
	    .description = "Played after the glade's choice in the same quest run (quest.the_sculptor_and_glade), so that the "
	                   "player has a creature. It starts LeaveThroughVortexL1 with the guide not skipped and the storm's "
	                   "go-ahead set, lets the advisor's line about the golden light be read, puts the camera near the "
	                   "spot, lets the vortex's opening cut-scene play, picks up a cow of the herd by the vortex with the "
	                   "hand and lets go of it over the vortex, lets the shepherd's return play, then presses on the gold "
	                   "scroll over the vortex.",
	    .expected = "The camera near the spot starts the cut-scene (the vortex made, the shepherd and the advisors' lines "
	                "1531 to 1536); the drop ends the test and the shepherd is flung back (6102); the scroll appears 20 "
	                "above the vortex (1538), the reminder 4460 is said, and the press starts the dive: the fade, the guide "
	                "story's scripts stopped and LeaveLandNow becomes 1. A quest run has no land control script, so the "
	                "land does not change. Unverified: that the camera may be put there under the glade's camera zones.",
	    .commands =
	        {
	            {.kind = Kind::ClickTexts, .value = 1},
	            // the quest started once the creature is chosen, with the guide not skipped, as the land's control script
	            // starts it after the guide's lessons; the vortex opens at once, as the guide's storm opens it
	            {.kind = Kind::SetGlobal, .amount = 0.0f, .global = "IsSkippingCreatureGuide"},
	            {.kind = Kind::StartScript, .script = "LeaveThroughVortexL1"},
	            {.kind = Kind::SetGlobal, .amount = 1.0f, .global = "OpenVortexL1"},
	            WaitTask("LeaveThroughVortexL1"),
	            // the good advisor's line about the golden light, then the evil one's point; the dialogue ends with it
	            WaitText(6100, true),
	            // [camera] the player brings the camera to the spot: the quest waits for it within 200
	            {.kind = Kind::CameraTo, .delaySeconds = 1.0f, .eye = k_VortexEye, .look = k_VortexLook},
	            // the opening cut-scene, to its last line ("I bet you anything ...")
	            WaitText(1536, true),
	            // [camera] once the cinema has given the camera back (the advisors go home about 3 seconds after the
	            // line is read), the player looks at the herd by the vortex; [real] the Action button held on a cow
	            // there, past the grab's wait, picks it up, and let go of, the cow is kept in the hand
	            {.kind = Kind::CameraTo, .delaySeconds = 5.0f, .eye = k_HerdEye, .look = k_HerdLook},
	            {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .thing = k_TestCow},
	            {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = 3, .thing = k_TestCow},
	            {.kind = Kind::PointerRelease, .delaySeconds = k_GrabHoldSeconds, .value = 3},
	            // [camera] back at the vortex; [real] the cow let go of over it, which ends the test
	            {.kind = Kind::CameraTo, .delaySeconds = 1.0f, .eye = k_VortexEye, .look = k_VortexLook},
	            {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_Vortex},
	            {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = 3},
	            {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	            {.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1},
	            // the shepherd's return and the advisors' talk, to the evil advisor's last line before the scroll
	            WaitText(1540, true),
	            // [real] the Action button pressed on the scroll over the vortex
	            {.kind = Kind::CameraTo, .delaySeconds = 4.0f, .eye = k_VortexEye, .look = {k_Vortex.x, 25.0f, k_Vortex.y}},
	            {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = k_Vortex, .value = 1},
	            {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = 3, .thing = k_VortexScroll},
	            {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	            // the dive into the vortex and the fade; the land is then told to end
	            {.kind = Kind::WaitGlobal,
	             .waitUntilFree = true,
	             .amount = 1.0f,
	             .global = "LeaveLandNow",
	             .compare = Compare::Equal},
	            {.kind = Kind::LogGlobals, .delaySeconds = 2.0f, .global = k_VortexGlobals, .script = k_VortexScripts},
	        },
	    .logHandGrab = true,
	    .logHandLock = true,
	    .onLand = true,
	});
	{
		// The same chapter with five more loose things taken in: a rock, a barrel, a scaffold, a one-shot miracle globe
		// and a rock made the player's artefact, each made by a script's CREATE 40 south of the vortex (testbed setup;
		// the artefact by a script's MAKE_LAST_OBJECT_ARTIFACT too), then picked up by the hand through the pointer and
		// the Action button, carried over the vortex and let go of there, before the shepherd's return
		auto things = all.back();
		things.id = "quest.leave_through_the_vortex_land_1_things";
		things.name = "Land 1 quest run: Leave Through the Vortex, five loose things let go of in it";
		things.description = "As quest.leave_through_the_vortex_land_1, with a rock, a barrel, a scaffold, a one-shot "
		                     "miracle globe and a rock made the player's artefact, each made 40 south of the vortex, then "
		                     "taken by the hand and let go of over it before the shepherd's return.";
		things.expected = "Each thing let go of over the vortex is taken in and written to the crossing file as its own "
		                  "kind (the VortexSave lines), with the cow and the shepherd.";
		struct Loose
		{
			script::ObjectType type;
			uint32_t subtype;
			bool artefact = false;
		};
		// The rocks last: in a run the hand took no hold of a rock just made, and the things after it were missed
		constexpr std::array<Loose, 5> k_Loose {{
		    {.type = script::ObjectType::MobileObject, .subtype = 0},
		    {.type = script::ObjectType::Scaffold, .subtype = 0},
		    {.type = script::ObjectType::OneShotSpell, .subtype = 2},
		    {.type = script::ObjectType::Rock, .subtype = 2},
		    {.type = script::ObjectType::Rock, .subtype = 2, .artefact = true},
		}};
		// The artefact's worth: above 1, so it glows as it goes in
		constexpr float k_ArtefactWorth = 3.0f;
		constexpr glm::vec2 k_LooseSpot {k_Vortex.x, k_Vortex.y - 40.0f};
		constexpr float k_SettleSeconds = 3.0f;
		std::vector<Command> throws;
		for (const auto& loose : k_Loose)
		{
			const ThingNear thing {.type = loose.type, .subtype = loose.subtype, .point = k_LooseSpot, .radius = 6.0f};
			throws.push_back({.kind = Kind::ScriptCreate,
			                  .delaySeconds = 1.0f,
			                  .point = k_LooseSpot,
			                  .value = static_cast<size_t>(loose.type),
			                  .subtype = loose.subtype});
			if (loose.artefact)
			{
				throws.push_back(
				    {.kind = Kind::ScriptMakeArtefact, .delaySeconds = 0.5f, .amount = k_ArtefactWorth, .thing = thing});
			}
			throws.push_back({.kind = Kind::CameraTo,
			                  .delaySeconds = 1.0f,
			                  .eye = {k_LooseSpot.x, 40.0f, k_LooseSpot.y - 60.0f},
			                  .look = {k_LooseSpot.x, 2.0f, k_LooseSpot.y}});
			// the pointer put on the thing once it has come to rest, so that the hand is over it before the press: a
			// second after its making the pointer found nothing, the press aimed at it in its own frame and took the land
			throws.push_back({.kind = Kind::PointerTo, .delaySeconds = k_SettleSeconds, .thing = thing});
			throws.push_back(
			    {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = 3, .thing = thing});
			throws.push_back({.kind = Kind::PointerRelease, .delaySeconds = k_GrabHoldSeconds, .value = 3});
			// the camera stays on the spot, the vortex in sight 40 further north: with the camera moved to the vortex
			// meanwhile, the hand let go of the thing short of it
			throws.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_Vortex});
			throws.push_back({.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = 3});
			throws.push_back({.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3});
			throws.push_back({.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1});
		}
		const auto shepherd = std::ranges::find_if(
		    things.commands, [](const Command& command) { return command.kind == Kind::WaitText && command.value == 1540; });
		things.commands.insert(shepherd, throws.begin(), throws.end());
		all.push_back(std::move(things));
	}

	{
		// Two rocks for the real input, from the library save with the vortex open: a rock made 40 south of the vortex
		// with the camera on it, then, half a minute on, a second one there made the player's artefact (testbed setup,
		// by a script's CREATE and MAKE_LAST_OBJECT_ARTIFACT). No pointer command: the presses that take each rock
		// and let it go over the vortex are the window's own events, as under the testbed's pinned pointer the hand
		// took no hold of a rock just made. Half a minute after the second, the camera goes to the Norse village's
		// storage pit, for the hand to take food from it, and then back on the vortex, for the pot to be let go over it
		constexpr glm::vec2 k_RockSpot {k_Vortex.x, k_Vortex.y - 40.0f};
		constexpr auto k_Rock = script::ObjectType::Rock;
		constexpr uint32_t k_RockRow = 2;
		constexpr float k_AfterTheLoadSeconds = 8.0f;
		constexpr float k_SecondRockSeconds = 30.0f;
		constexpr float k_ArtefactWorth = 3.0f;
		// the Norse village's storage pit, as Land 1's script builds it
		constexpr glm::vec2 k_NorseStore {1826.79f, 2641.36f};
		constexpr float k_StoreSeconds = 30.0f;
		constexpr float k_CarrySeconds = 8.0f;
		const ThingNear rock {.type = k_Rock, .subtype = k_RockRow, .point = k_RockSpot, .radius = 6.0f};
		std::vector<Command> commands {
		    {.kind = Kind::ClickTexts, .value = 1},
		    // after the library save is loaded: the timeline starts with the land, before the load at frame 300
		    {.kind = Kind::ScriptCreate,
		     .delaySeconds = k_AfterTheLoadSeconds,
		     .point = k_RockSpot,
		     .value = static_cast<size_t>(k_Rock),
		     .subtype = k_RockRow},
		    {.kind = Kind::CameraTo,
		     .delaySeconds = 1.0f,
		     .eye = {k_RockSpot.x, 40.0f, k_RockSpot.y - 60.0f},
		     .look = {k_RockSpot.x, 2.0f, k_RockSpot.y}},
		    {.kind = Kind::ScriptCreate,
		     .delaySeconds = k_SecondRockSeconds,
		     .point = k_RockSpot,
		     .value = static_cast<size_t>(k_Rock),
		     .subtype = k_RockRow},
		    {.kind = Kind::ScriptMakeArtefact, .delaySeconds = 0.5f, .amount = k_ArtefactWorth, .thing = rock},
		    {.kind = Kind::CameraTo,
		     .delaySeconds = k_StoreSeconds,
		     .eye = {k_NorseStore.x, 40.0f, k_NorseStore.y - 60.0f},
		     .look = {k_NorseStore.x, 2.0f, k_NorseStore.y}},
		    {.kind = Kind::CameraTo, .delaySeconds = k_CarrySeconds, .eye = k_VortexEye, .look = k_VortexLook},
		};
		all.push_back({
		    .id = "realinput.land1_vortex_rocks",
		    .name = "Land 1 vortex: two rocks and a pot of food for the real input to let go of in it",
		    .facet = Facet::Story,
		    .description = "Played from the library save land1_exit_vortex_open (tools/checks/realinput/nat_load.sh). The "
		                   "texts that wait for a click are clicked on. A rock is made 40 south of the open vortex with the "
		                   "camera on it, and 30 seconds later a second rock there, made the player's artefact; 30 "
		                   "seconds on the camera is put on the Norse village's storage pit, and 8 seconds later on the "
		                   "vortex. The presses that take each rock and the food and let them go over the vortex are the "
		                   "real input's.",
		    .expected = "Each rock let go of over the vortex is taken in and written to the crossing file as a mobile "
		                "static, the second followed by its artefact line, and the food as a pot.",
		    .commands = std::move(commands),
		    .onLand = true,
		});
	}

	{
		// The whole crossing for the real input, from the library save with the vortex open: a barrel, a scaffold, a
		// one-shot miracle globe, a rock and a second rock made the player's artefact, each made 40 south of the vortex
		// half a minute after the one before (testbed setup, by a script's CREATE, the artefact by MAKE_LAST_OBJECT_ARTIFACT
		// too), the camera on the spot; then the camera on the Norse village's storage pit and back on the vortex, for
		// food. The presses that take each and let it go over the vortex are the window's own events. Then the land
		// changes to Land 2 and its control script starts, so the arrival reads the crossing file back
		struct Loose
		{
			script::ObjectType type;
			uint32_t subtype;
			bool artefact = false;
		};
		constexpr std::array<Loose, 5> k_Loose {{
		    {.type = script::ObjectType::MobileObject, .subtype = 0},
		    {.type = script::ObjectType::Scaffold, .subtype = 0},
		    {.type = script::ObjectType::OneShotSpell, .subtype = 2},
		    {.type = script::ObjectType::Rock, .subtype = 2},
		    {.type = script::ObjectType::Rock, .subtype = 2, .artefact = true},
		}};
		constexpr glm::vec2 k_ThingSpot {k_Vortex.x, k_Vortex.y - 40.0f};
		constexpr float k_AfterTheLoadSeconds = 8.0f;
		constexpr float k_ThingSeconds = 30.0f;
		constexpr float k_ArtefactWorth = 3.0f;
		constexpr glm::vec2 k_NorseStore {1826.79f, 2641.36f};
		constexpr float k_CarrySeconds = 8.0f;
		constexpr float k_LeaveSeconds = 24.0f;
		std::vector<Command> commands {{.kind = Kind::ClickTexts, .value = 1}};
		for (size_t i = 0; i < k_Loose.size(); ++i)
		{
			const auto& loose = k_Loose.at(i);
			// the first after the library save is loaded: the timeline starts with the land, before the load
			commands.push_back({.kind = Kind::ScriptCreate,
			                    .delaySeconds = i == 0 ? k_AfterTheLoadSeconds : k_ThingSeconds,
			                    .point = k_ThingSpot,
			                    .value = static_cast<size_t>(loose.type),
			                    .subtype = loose.subtype});
			if (i == 0)
			{
				commands.push_back({.kind = Kind::CameraTo,
				                    .delaySeconds = 1.0f,
				                    .eye = {k_ThingSpot.x, 40.0f, k_ThingSpot.y - 60.0f},
				                    .look = {k_ThingSpot.x, 2.0f, k_ThingSpot.y}});
			}
			if (loose.artefact)
			{
				commands.push_back(
				    {.kind = Kind::ScriptMakeArtefact,
				     .delaySeconds = 0.5f,
				     .amount = k_ArtefactWorth,
				     .thing = ThingNear {.type = loose.type, .subtype = loose.subtype, .point = k_ThingSpot, .radius = 6.0f}});
			}
		}
		commands.push_back({.kind = Kind::CameraTo,
		                    .delaySeconds = k_ThingSeconds,
		                    .eye = {k_NorseStore.x, 40.0f, k_NorseStore.y - 60.0f},
		                    .look = {k_NorseStore.x, 2.0f, k_NorseStore.y}});
		commands.push_back({.kind = Kind::CameraTo, .delaySeconds = k_CarrySeconds, .eye = k_VortexEye, .look = k_VortexLook});
		commands.push_back({.kind = Kind::ChangeLand, .delaySeconds = k_LeaveSeconds, .landScript = "Land2.txt"});
		commands.push_back({.kind = Kind::StartScript, .delaySeconds = 1.0f, .script = "LandControl2"});
		all.push_back({
		    .id = "realinput.land1_vortex_crossing",
		    .name = "Land 1 vortex: a barrel, a scaffold, a globe, two rocks and a pot for the real input, then Land 2",
		    .facet = Facet::Story,
		    .description = "Played from the library save land1_exit_vortex_open (tools/checks/realinput/nat_load.sh). The "
		                   "texts that wait for a click are clicked on. A barrel, a scaffold, a one-shot miracle globe, a "
		                   "rock and a second rock made the player's artefact are made 40 south of the open vortex, half a "
		                   "minute apart, with the camera on the spot; then the camera is put on the Norse village's storage "
		                   "pit and 8 seconds later on the vortex. The presses that take each and let it go over the vortex "
		                   "are the real input's. Then the land changes to Land 2 and its control script starts.",
		    .expected = "Each thing let go of over the vortex is written to the crossing file as its own kind (a mobile "
		                "object, a scaffold, a one-shot miracle, mobile statics, the second with its artefact line, a pot), "
		                "and Land 2's arrival reads each line back and makes it again.",
		    .commands = std::move(commands),
		    .onLand = true,
		});
	}

	// The same quest left alone once it has opened: the shepherd killed and the vortex ignored, to show that nothing in
	// it fails
	all.push_back({
	    .id = "quest.leave_through_the_vortex_land_1_ignored",
	    .name = "Land 1 quest run: Leave Through the Vortex, the shepherd killed and the vortex ignored",
	    .facet = Facet::Story,
	    .description = "As quest.leave_through_the_vortex_land_1 up to the shepherd's return and its talk; then kills the "
	                   "shepherd by the vortex by a script's SET_PROPERTY of his health (a shortcut of the player's "
	                   "blows) and leaves the vortex alone for four minutes, logging the quest every 30 seconds.",
	    .expected = "Nothing in the quest fails: LeaveThroughVortexL1 still runs, waiting for the test drop, the vortex "
	                "stays open and LeaveLandNow stays 0.",
	    .commands =
	        {
	            {.kind = Kind::ClickTexts, .value = 1},
	            {.kind = Kind::SetGlobal, .amount = 0.0f, .global = "IsSkippingCreatureGuide"},
	            {.kind = Kind::StartScript, .script = "LeaveThroughVortexL1"},
	            {.kind = Kind::SetGlobal, .amount = 1.0f, .global = "OpenVortexL1"},
	            WaitTask("LeaveThroughVortexL1"),
	            WaitText(6100, true),
	            {.kind = Kind::CameraTo, .delaySeconds = 1.0f, .eye = k_VortexEye, .look = k_VortexLook},
	            WaitText(1536, true),
	            // the shepherd goes into the vortex after the scene and is flung back out by it a minute later
	            // (6102), with the advisors' talk after: he is killed once he is back
	            WaitText(6104, true),
	            // [shortcut] the shepherd killed, where the player's blows would kill him
	            {.kind = Kind::ScriptSetHealth, .delaySeconds = 5.0f, .amount = 0.0f, .thing = k_Shepherd},
	            {.kind = Kind::LogGlobals,
	             .delaySeconds = 2.0f,
	             .value = 30,
	             .global = k_VortexGlobals,
	             .script = k_VortexScripts},
	            {.kind = Kind::LogGlobals, .delaySeconds = 240.0f, .global = k_VortexGlobals, .script = k_VortexScripts},
	        },
	    .onLand = true,
	});

	// The same quest through the real input path (tools/checks/realinput/vortex_land_1.txt, replayed through
	// tools/checks/real_input_tap.sh): the timeline only clicks the texts and logs where the quest's task stands, so
	// the replayed keys, wheel and mouse alone bring the camera to the spot and back to the vortex, and take something
	// into the hand
	all.push_back({
	    .id = "realinput.vortex_land_1",
	    .name = "Land 1 real input: Leave Through the Vortex, the camera brought by the player",
	    .facet = Facet::Story,
	    .description = "Played in a quest run that starts LeaveThroughVortexL1 with the guide not skipped and the "
	                   "storm's go-ahead set (quest=IsSkippingCreatureGuide=0/OpenVortexL1=1/LeaveThroughVortexL1). The "
	                   "timeline only clicks the texts and logs the quest's globals and task every 5 seconds: the "
	                   "camera's moves and the hand's take are the replayed input's.",
	    .expected = "The quest waits until the player's camera comes within 200 of the spot, then plays the opening "
	                "cut-scene (1531 to 1536); after the 60-second timer or the hand's take and let-go it waits until "
	                "the player's camera has the vortex in view within 150, then the shepherd comes back (6102).",
	    .commands =
	        {
	            {.kind = Kind::ClickTexts, .value = 1},
	            {.kind = Kind::LogGlobals,
	             .delaySeconds = 1.0f,
	             .value = 5,
	             .global = k_VortexGlobals,
	             .script = k_VortexScripts},
	        },
	    .logHandGrab = true,
	    .onLand = true,
	});

	// The land change after the dive, for a quest run: the land's control script, which a quest run does not start,
	// would change the land once the quest sets LeaveLandNow; the timeline asks for the same land change instead, so
	// that what the vortex took in is written for Land 2 and its arrival reads it back
	all.push_back({
	    .id = "quest.leave_through_the_vortex_land_1_change",
	    .name = "Land 1 quest run: Leave Through the Vortex, the land changed after the dive",
	    .facet = Facet::Story,
	    .description = "Played after quest.leave_through_the_vortex_land_1 in the same quest run. Once the dive sets "
	                   "LeaveLandNow, the game changes to Land 2 through its own land change and Land 2's control script "
	                   "is started, as the land's control script would.",
	    .expected = "What the vortex took in (a cow, the shepherd) is written to the crossing file as Land 1 ends and read "
	                "back in Land 2 (the VortexSave lines), the shepherd coming out as a Norse shepherd.",
	    .commands =
	        {
	            {.kind = Kind::WaitGlobal,
	             .waitUntilFree = true,
	             .amount = 1.0f,
	             .global = "LeaveLandNow",
	             .compare = Compare::Equal},
	            // [shortcut] the land change the land's control script makes once LeaveLandNow is set, then the next land's
	            // control script, which the same script starts right after its land change
	            {.kind = Kind::ChangeLand, .delaySeconds = 1.0f, .landScript = "Land2.txt"},
	            {.kind = Kind::StartScript, .delaySeconds = 1.0f, .script = "LandControl2"},
	        },
	    .onLand = true,
	});
	{
		// The same chapter to the scroll over the vortex, which is then left unclicked: the game quick saved and loaded
		// with the vortex open, then 31 minutes with the scroll waiting, for the reminder's repeat
		const auto chapter = std::ranges::find(all, std::string_view("quest.leave_through_the_vortex_land_1"), &Scenario::id);
		auto ignored = *chapter;
		ignored.id = "quest.leave_through_the_vortex_land_1_scroll_waits";
		ignored.name = "Land 1 quest run: Leave Through the Vortex, the scroll left unclicked across a save";
		ignored.description = "As quest.leave_through_the_vortex_land_1 up to the scroll over the vortex; then quick saves "
		                      "and loads the game by their keys with the vortex open, and leaves the scroll unclicked for "
		                      "31 minutes, logging the quest every 5 minutes.";
		ignored.expected = "The reminder 4460 is said as the scroll appears; the save is written with the vortex open and "
		                   "the load reads it back; the reminder is said again 30 minutes later; LeaveLandNow stays 0.";
		const auto scroll = std::ranges::find_if(
		    ignored.commands, [](const Command& command) { return command.kind == Kind::WaitText && command.value == 1540; });
		ignored.commands.erase(std::next(scroll), ignored.commands.end());
		const auto key = [](input::BindableActionMap action, float delay) {
			return Command {.kind = Kind::PressKey, .delaySeconds = delay, .value = static_cast<size_t>(action)};
		};
		ignored.commands.push_back(key(input::BindableActionMap::QUICK_SAVE, 10.0f));
		ignored.commands.push_back(key(input::BindableActionMap::QUICK_LOAD, 5.0f));
		ignored.commands.push_back({.kind = Kind::LogGlobals,
		                            .delaySeconds = 2.0f,
		                            .value = 300,
		                            .global = k_VortexGlobals,
		                            .script = k_VortexScripts});
		ignored.commands.push_back(
		    {.kind = Kind::LogGlobals, .delaySeconds = 1860.0f, .global = k_VortexGlobals, .script = k_VortexScripts});
		all.push_back(std::move(ignored));
	}
}
