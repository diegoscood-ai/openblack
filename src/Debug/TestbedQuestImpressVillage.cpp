/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// Land 2's gold scroll Impress Village as a quest run, played after Worship Site's timeline in the same run
// (docs/wiki/project/scenarios.md, "Playing a timeline on a land"). Once the worship lesson is done it starts the
// gestures lesson and the influence watcher on the Indian village by the store, as the land's control script and its
// expansion watcher start them, then drives the quest as a player would: the scroll is pressed on with the hand, the
// miracle selection is opened and the food miracle asked for with the hand's gestures, and food is poured on the
// village's store. The village then takes belief in the player, as a gift gives it, standing in for the impressing
// that wins it: the town's own belief fold hands it to the player, which lets the influence lesson start. A town merely
// handed over without belief goes back to the neutral player at its next fold. Three more runs take the branches one
// run can't: the village won first with the practice run out, Khazar gone, and the village wiped out (its buildings
// and its people: a village whose people survive rebuilds). A fifth wins the village by the hand alone, with food
// poured at the edge of the player's influence nearest the village until its belief in the player is the strongest.
// The points are map coordinates, taken from the places the challenge scripts and the land's script name; none of them
// has yet been seen in a running game.

#include <cstddef>
#include <cstdint>

#include <array>
#include <numeric>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
using Kind = Command::Kind;
using testbed_land_timeline::Compare;
using testbed_land_timeline::ScriptArgument;
using testbed_land_timeline::TaskWait;
using testbed_land_timeline::ThingNear;

/// The Action (right) button
constexpr size_t k_ActionButton = 3;
/// Where the camera is put for a scroll or a building: this far above the land and back from it
constexpr float k_EyeAbove = 25.0f;
constexpr float k_EyeBack = 30.0f;
/// How near the hand's press looks for the scroll it presses on
constexpr float k_ScrollPickRadius = 15.0f;

/// The Indian village the quest is about, where the land's script makes it
constexpr glm::vec2 k_Village {2862.58f, 3448.27f};
constexpr float k_VillagePickRadius = 20.0f;
constexpr ThingNear k_VillageThing {.type = script::ObjectType::Town, .point = k_Village, .radius = k_VillagePickRadius};
/// The village's store, where the quest looks for it, which the food is poured on
constexpr glm::vec2 k_Store {2978.64f, 3433.42f};
/// The gold scroll, where Khazar's hand lays it
constexpr glm::vec2 k_Scroll {3127.059f, 3316.982f};
/// The player's village centre, inside the player's influence: the camera looks at it while the gestures are drawn
constexpr glm::vec2 k_VillageCentre {3233.325f, 3398.706f};
/// A gesture takes a second or two to draw; the next one waits for it and the hand's rest after it
constexpr float k_DrawSeconds = 3.0f;
/// How many food miracles are poured on the store, and for how long each: the quest waits for more than 2,800 food in
/// it. The first seed given finds the hand still holding the food seed the S gesture asked for (the hand takes a seed
/// only when empty), so the first pour pours that one; the villagers eat from the store as it fills, and five pours
/// gave 2,816 in one run and 2,728 in another: six leave room for that
constexpr int k_FoodMiracles = 6;
constexpr float k_PourSeconds = 6.0f;
/// The belief in the player the village takes to be won: more than its belief in the neutral player (0.5) and than the
/// most the land's script lets it hold in Khazar (0.75), so its next fold makes it the player's
constexpr float k_WinningBelief = 2.0f;

/// The village won by the hand alone. Every miracle the player has on the land (food, wood and water, and the one-off
/// seeds) impresses villagers the same way, so they all tire the town alike, and a thing thrown impresses only the
/// villagers near the hand; the village lies beyond the player's influence, so the food is poured at the point of the
/// influence nearest its houses, about 52 from the door of the nearest one. First a rest of three minutes, long enough
/// for the town to get over a miracle that tired it wholly (the store's food and Khazar's wood), then a short pour
/// every ten seconds, the time the town takes to get over the tiring of a pour that three villagers see
constexpr glm::vec2 k_EdgeOfInfluence {2949.0f, 3412.0f};
constexpr float k_ByHandRestSeconds = 180.0f;
constexpr int k_ByHandPours = 45;
constexpr float k_ByHandPourSeconds = 2.0f;
constexpr float k_ByHandPourGap = 6.0f;
/// How often the run logs the quest's globals while the hand pours, so that the turn the village becomes the player's
/// is bracketed in the log as well as in the state hash's trace
constexpr size_t k_ByHandLogPeriod = 30;

/// The globals and scripts the quest's end is read by
constexpr std::string_view k_ImpressGlobals = "LearnGesturesCompleted KhazarGone DidLearnGesturesBeforeOwningTown "
                                              "TriggeredGestures KhazarInScript";
constexpr std::string_view k_ImpressScripts = "LearnGestures PlayMiracleHandDemo InfluenceCheck LearnInfluence "
                                              "Land2FinalScroll";

/// The wait for a task of a script: running, by default, or none running after one was
Command WaitTask(std::string_view script, TaskWait wait = TaskWait::Running)
{
	return {.kind = Kind::WaitTask, .waitUntilFree = true, .value = static_cast<size_t>(wait), .script = script};
}

/// A script started as a new task with the village as its one value, as its caller starts it
Command StartOnVillage(std::string_view script)
{
	return {.kind = Kind::StartScript,
	        .script = script,
	        .scriptArguments = {ScriptArgument {.kind = ScriptArgument::Kind::Thing,
	                                            .thingType = static_cast<uint8_t>(script::ObjectType::Town),
	                                            .thingPoint = k_Village,
	                                            .thingRadius = k_VillagePickRadius}}};
}

Command WaitText(uint32_t text)
{
	return {.kind = Kind::WaitText, .waitUntilFree = true, .value = text, .read = true};
}

Command WaitGlobal(std::string_view global, float value)
{
	return {.kind = Kind::WaitGlobal, .waitUntilFree = true, .amount = value, .global = global, .compare = Compare::Equal};
}

Command SetGlobal(std::string_view global, float value)
{
	return {.kind = Kind::SetGlobal, .amount = value, .global = global};
}

/// Logs the globals and scripts named, some seconds after the command before it, and again every period if given
Command LogGlobals(std::string_view globals, std::string_view scripts, float delay = 0.0f, size_t period = 0)
{
	return {.kind = Kind::LogGlobals, .delaySeconds = delay, .value = period, .global = globals, .script = scripts};
}

/// The camera put back from a point and above it, looking at it; both heights are above the land there, as the
/// timeline's camera takes them
Command CameraOn(glm::vec2 point)
{
	return {.kind = Kind::CameraTo,
	        .delaySeconds = 1.0f,
	        .eye = {point.x, k_EyeAbove, point.y - k_EyeBack},
	        .look = {point.x, 0.0f, point.y}};
}

/// A gesture drawn with the empty hand across the middle of the screen; a command to the hand waits for the one before
Command Draw(GestureType gesture)
{
	return {.kind = Kind::DrawGesture, .delaySeconds = k_DrawSeconds, .value = static_cast<size_t>(gesture)};
}

/// A gold scroll pressed on with the hand: the pointer on the drawn scroll, then the Action button pressed once the
/// hand is over it and let go, as a player clicks it
void PressScroll(std::vector<Command>& commands, glm::vec2 scroll)
{
	commands.push_back({.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = scroll, .value = 1});
	commands.push_back(
	    {.kind = Kind::PointerPress,
	     .delaySeconds = 0.5f,
	     .waitUntilFree = true,
	     .value = k_ActionButton,
	     .thing = ThingNear {.type = script::ObjectType::Highlight, .point = scroll, .radius = k_ScrollPickRadius}});
	commands.push_back({.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = k_ActionButton});
}

/// A food miracle in the hand, some seconds after the command before it, poured over a point for some seconds, with the
/// Action button held
void PourFood(std::vector<Command>& commands, glm::vec2 point, float pourSeconds = k_PourSeconds, float delay = 1.0f)
{
	commands.push_back({.kind = Kind::HoldSeed, .delaySeconds = delay, .value = static_cast<size_t>(SpellSeedType::Food)});
	commands.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = point});
	commands.push_back({.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = k_ActionButton});
	commands.push_back({.kind = Kind::PointerRelease, .delaySeconds = pourSeconds, .value = k_ActionButton});
	commands.push_back({.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1});
}

/// The village takes more belief in the player than in anyone else, as a gift gives it; its next fold hands it over
Command WinVillage()
{
	return {.kind = Kind::TownGainsBelief,
	        .player = PlayerNames::PLAYER_ONE,
	        .delaySeconds = 2.0f,
	        .amount = k_WinningBelief,
	        .thing = k_VillageThing};
}

/// Which of the quest's branches a run takes; each run takes some that the others can't
enum class Branch : uint8_t
{
	/// The practice done, Khazar alive, the store filled before the village is won
	Main,
	/// The village won before the scroll is pressed on, and the practice left to run out with only the selection
	/// opened, so that a gesture count matches again once and Khazar's line is said twice
	WonFirstTimedOut,
	/// Khazar gone before the scroll is laid: his lessons are skipped, and the influence lesson is only its info sign
	KhazarGone,
	/// The village wiped out, its buildings and its people, while the store waits for its food
	VillageDestroyed,
	/// As Main, but the village is won by the hand's food alone, with no belief given to it
	ByHand,
};

std::vector<Command> ImpressCommands(Branch branch)
{
	// Once the worship lesson is done, the land's control script starts the influence watcher on the village, and the
	// expansion watcher, once its 20 minutes are over with the home village still the player's, starts the gestures
	// lesson on it and marks that it did; the run starts both at once
	std::vector<Command> impress {
	    {.kind = Kind::ClickTexts, .value = 1},
	    WaitGlobal("LearnWorshipCompleted", 1.0f),
	};
	if (branch == Branch::KhazarGone)
	{
		// set before the lesson starts, so that the scroll's wait ends as soon as it is laid
		impress.push_back(SetGlobal("KhazarGone", 1.0f));
	}
	impress.push_back(StartOnVillage("InfluenceCheck"));
	impress.push_back(StartOnVillage("LearnGestures"));
	impress.push_back(SetGlobal("TriggeredGestures", 1.0f));
	if (branch == Branch::KhazarGone)
	{
		// the lesson marks itself done at once; once the village is the player's the influence lesson shows its sign
		impress.push_back(WaitGlobal("LearnGesturesCompleted", 1.0f));
		impress.push_back(WinVillage());
		impress.push_back(WaitTask("LearnInfluence"));
		impress.push_back(WaitTask("LearnInfluence", TaskWait::Finished));
		impress.push_back(LogGlobals(k_ImpressGlobals, k_ImpressScripts, 2.0f));
		return impress;
	}
	if (branch == Branch::WonFirstTimedOut)
	{
		impress.push_back(WinVillage());
	}
	// Khazar's hand flies to the scroll's spot while the lesson has him; the scroll is laid before it lets him go
	impress.push_back(WaitGlobal("KhazarInScript", 1.0f));
	impress.push_back(WaitGlobal("KhazarInScript", 0.0f));
	impress.push_back(CameraOn(k_Scroll));
	PressScroll(impress, k_Scroll);
	// Khazar's film and the gestures hand demo, which ends on his line asking the player to try it; the practice then
	// waits for the miracle selection to be opened and a miracle asked for: the spiral, then the food miracle's S. Left
	// at the spiral, it runs out after its 5 minutes
	impress.push_back(WaitText(6076));
	impress.push_back(CameraOn(k_VillageCentre));
	impress.push_back({.kind = Kind::PointerTo, .delaySeconds = 0.5f, .point = {0.5f, 0.5f}});
	impress.push_back(Draw(GestureType::Spiral));
	if (branch != Branch::WonFirstTimedOut)
	{
		impress.push_back(Draw(GestureType::SShape));
	}
	// the second film, at the village, ends on Khazar's line about the store
	impress.push_back(WaitText(6926));
	impress.push_back(CameraOn(k_Store));
	if (branch == Branch::VillageDestroyed)
	{
		// the store's wait ends with the village gone, and the lesson marks itself done
		impress.push_back({.kind = Kind::KnockDownTown, .delaySeconds = 2.0f, .thing = k_VillageThing});
		impress.push_back(WaitGlobal("LearnGesturesCompleted", 1.0f));
		impress.push_back(LogGlobals(k_ImpressGlobals, k_ImpressScripts, 10.0f));
		return impress;
	}
	for (int i = 0; i < k_FoodMiracles; ++i)
	{
		PourFood(impress, k_Store);
	}
	if (branch == Branch::WonFirstTimedOut)
	{
		// with the village the player's already, the store's film has only Khazar's first line
		impress.push_back(WaitText(6081));
	}
	else if (branch == Branch::ByHand)
	{
		// the store's film ends on Khazar's second line while the village is not yet the player's; the hand then wins
		// it: the rest, then the pours at the edge of the influence, the globals logged all the while
		impress.push_back(WaitText(6082));
		impress.push_back(LogGlobals(k_ImpressGlobals, k_ImpressScripts, 0.0f, k_ByHandLogPeriod));
		impress.push_back(CameraOn(k_EdgeOfInfluence));
		impress.push_back(LogGlobals(k_ImpressGlobals, k_ImpressScripts, k_ByHandRestSeconds));
		for (int i = 0; i < k_ByHandPours; ++i)
		{
			PourFood(impress, k_EdgeOfInfluence, k_ByHandPourSeconds, k_ByHandPourGap);
		}
	}
	else
	{
		// the store's film ends on Khazar's second line while the village is not yet the player's; the village is
		// then won
		impress.push_back(WaitText(6082));
		impress.push_back(WinVillage());
	}
	// the influence lesson plays to its last line
	impress.push_back(WaitGlobal("LearnGesturesCompleted", 1.0f));
	impress.push_back(WaitTask("LearnInfluence"));
	impress.push_back(WaitText(6090));
	impress.push_back(WaitTask("LearnInfluence", TaskWait::Finished));
	impress.push_back(LogGlobals(k_ImpressGlobals, k_ImpressScripts, 2.0f));
	return impress;
}
} // namespace

void testbed_scenarios::AddImpressVillageQuest(std::vector<Scenario>& all)
{
	all.push_back({
	    .id = "quest.impress_village",
	    .name = "Land 2 quest run: Impress Village",
	    .facet = Facet::Story,
	    .description = "Played after quest.worship_site in the same run (quest=SetupLand2/EnterLand2 on Land2.txt, "
	                   "timeline=quest.worship_site/quest.impress_village). The texts that wait for a click are clicked "
	                   "on. Once the worship lesson is done it starts the influence watcher and the gestures lesson on "
	                   "the Indian village by the store, as the land's control script and its expansion watcher do, "
	                   "presses on Khazar's scroll with the hand, draws the spiral and the food miracle's S after the "
	                   "gestures hand demo, pours six food miracles on the village's store after the second film, gives "
	                   "the village belief in the player after the store's film, so that it becomes the player's, and "
	                   "waits for the influence lesson to end.",
	    .expected = "Khazar's hand lays the scroll; his film, the gestures hand demo and the log at 0; the selection "
	                "and the request end the practice with his praise; the store is emptied, the second film and the "
	                "log at 0.5; with more than 2,800 food in the store his film with both lines, the log at 1, and once "
	                "the village is the player's the influence lesson (its camera path, the Influence hand demo, the "
	                "info sign); the end check logs LearnGesturesCompleted=1 and DidLearnGesturesBeforeOwningTown=1. "
	                "Unverified: that the gestures work under the lesson's interface limit, that the store is inside "
	                "the player's influence for the hand to pour on it, and that six pours give 2,800 food.",
	    .commands = ImpressCommands(Branch::Main),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.impress_village_won_first",
	    .name = "Land 2 quest run: Impress Village, the village won first and the practice run out",
	    .facet = Facet::Story,
	    .description = "Played after quest.worship_site in the same run (quest=SetupLand2/EnterLand2 on Land2.txt, "
	                   "timeline=quest.worship_site/quest.impress_village_won_first). As quest.impress_village, but the "
	                   "village is given belief in the player before the scroll is laid, so that it is the player's "
	                   "first, and only the spiral is drawn after the gestures hand demo, so that the practice runs "
	                   "out.",
	    .expected = "After 5 minutes Khazar's line that it doesn't matter, twice (the selection's count matches again "
	                "once), and no praise; the store must still be filled; with more than 2,800 food only his first "
	                "line, as a one-line dialogue; the influence lesson without the camera path; the end check logs "
	                "LearnGesturesCompleted=1 and DidLearnGesturesBeforeOwningTown=0.",
	    .commands = ImpressCommands(Branch::WonFirstTimedOut),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.impress_village_khazar_gone",
	    .name = "Land 2 quest run: Impress Village with Khazar gone",
	    .facet = Facet::Story,
	    .description = "Played after quest.worship_site in the same run (quest=SetupLand2/EnterLand2 on Land2.txt, "
	                   "timeline=quest.worship_site/quest.impress_village_khazar_gone). KhazarGone is set to 1 before "
	                   "the gestures lesson and the influence watcher start, standing in for Khazar's death; once the "
	                   "lesson is done the village is given belief in the player, and the run waits for the influence "
	                   "lesson to end.",
	    .expected = "The scroll is laid and its wait ends at once; no film, demo or store step; the lesson marks itself "
	                "done; once the village is the player's the influence lesson shows only its info sign.",
	    .commands = ImpressCommands(Branch::KhazarGone),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.impress_village_destroyed",
	    .name = "Land 2 quest run: Impress Village with the village knocked down",
	    .facet = Facet::Story,
	    .description = "Played after quest.worship_site in the same run (quest=SetupLand2/EnterLand2 on Land2.txt, "
	                   "timeline=quest.worship_site/quest.impress_village_destroyed). As quest.impress_village up to the "
	                   "second film; then the village's buildings and villagers are deleted while the store waits for "
	                   "food.",
	    .expected = "The store step ends without its film, the log at 1, and the lesson marks itself done; the end "
	                "check logs whether the influence lesson started.",
	    .commands = ImpressCommands(Branch::VillageDestroyed),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.impress_village_by_hand",
	    .name = "Land 2 quest run: Impress Village, the village won by the hand's food alone",
	    .facet = Facet::Story,
	    .description = "Played after quest.worship_site in the same run (quest=SetupLand2/EnterLand2 on Land2.txt, "
	                   "timeline=quest.worship_site/quest.impress_village_by_hand). As quest.impress_village up to the "
	                   "end of the store's film, but no belief is given to the village. After Khazar's second line the "
	                   "quest's globals are logged every 30 seconds, the camera looks at the edge of the player's "
	                   "influence nearest the village, and after a rest of three minutes the hand pours food there for "
	                   "two seconds every ten seconds, 45 times, through the pointer and the Action button; the run then "
	                   "waits for the influence lesson to end.",
	    .expected = "Every miracle the player has on the land (food, wood, water and the one-off seeds) impresses through "
	                "the same reaction, looking at a nice miracle, so there is no other kind of miracle to turn to; the "
	                "rest lets that reaction's tiring, which the store's food and Khazar's wood may have used up, come "
	                "back (+0.00056 a turn, 1786 turns from 0 to 1). The village's houses lie beyond the influence: from "
	                "its edge a pour reaches only the three villagers of the nearest house (52.4 from its door, within "
	                "the reaction's reach of 60), at a distance share of 0.7356. Each villager impressed adds its share "
	                "of the town (30.001 / 36.001 = 0.83334) x the food's worth (2 x 0.0033) x 0.7356 x the tiring (1, "
	                "0.98333, 0.96667 for the three) = 0.011935 a pour, and tires the town by 0.05 a pour, which ten "
	                "seconds give back. 42 pours pass the neutral player's 0.5 (0.50112; 41 give 0.48919): with the "
	                "three villagers at home at every pour, the village becomes the player's at the fold after the 42nd "
	                "pour, about 600 seconds (6,000 turns) after Khazar's second line, when the script's check of the "
	                "town's player returns 1 and LearnGesturesCompleted turns 1; villagers who come by the store add "
	                "to it and make it sooner. The town's belief in each player shows each turn in the state hash's "
	                "town belief part. Unverified: where the villagers are while the hand pours, that the point is "
	                "inside the influence for the hand to pour there, how many times a short pour impresses a "
	                "villager, how much Khazar's wood took and gave him, and that pours left over after the win don't "
	                "disturb the influence lesson. Run on joint294 (2026-10-30): the village was the player's at turn "
	                "7483, about 30 seconds after the rest, after two pours at the edge (every other seed is refused, "
	                "the hand still holding the last one), so the six pours on the store gave most of its belief.",
	    .commands = ImpressCommands(Branch::ByHand),
	    .onLand = true,
	});

	// A rival god's town attacked by the player's belief: Lethys's Celtic town at the sea, which holds his shields, given
	// some belief in the player four times, too little to win it, so his mind finds its belief under attack
	{
		constexpr glm::vec2 k_LethysShieldTown {1333.36f, 3379.90f};
		const ThingNear town {.type = script::ObjectType::Town, .point = k_LethysShieldTown, .radius = k_VillagePickRadius};
		std::vector<Command> attack {{.kind = Kind::ClickTexts, .value = 1}};
		for (size_t gift = 0; gift < 4; ++gift)
		{
			// [shortcut] belief in the player, as the player's miracles and gifts there would give it
			attack.push_back({.kind = Kind::TownGainsBelief,
			                  .player = PlayerNames::PLAYER_ONE,
			                  .delaySeconds = gift == 0 ? 60.0f : 20.0f,
			                  .amount = 0.15f,
			                  .thing = town});
		}
		attack.push_back(LogGlobals("KhazarGone", "LethysStartAI", 180.0f));
		all.push_back({
		    .id = "quest.gods_belief_attack_lethys",
		    .name = "Land 2 quest run: Lethys's shield town given belief in the player",
		    .facet = Facet::Story,
		    .description = "Played on a quest run's start of the land (quest=SetupLand2/EnterLand2 on Land2.txt), with the "
		                   "computer minds traced (OPENBLACK_COMPUTER_MIND_TRACE=1). A minute in, Lethys's Celtic town by "
		                   "the sea, whose people hold his Shield and Physical Shield, gains 0.15 belief in the player four "
		                   "times 20 seconds apart (a shortcut of the player's miracles and gifts there); then three "
		                   "minutes are watched.",
		    .expected = "Lethys's mind finds the town's belief attacked (CheckTownsForBeliefAttack) and casts a shield "
		                "over it (CastSpellToDefendAgainstBelief). Unverified: that his worship site has dancers to charge "
		                "the shield.",
		    .commands = std::move(attack),
		    .onLand = true,
		});
	}

	// A rival god's temple struck: Lethys's, whose worship site holds his Physical Shield, marked as hit by a thing that
	// breaks buildings, so his mind reacts to things thrown at it
	all.push_back({
	    .id = "quest.gods_temple_hit_lethys",
	    .name = "Land 2 quest run: Lethys's temple struck",
	    .facet = Facet::Story,
	    .description = "Played on a quest run's start of the land (quest=SetupLand2/EnterLand2 on Land2.txt), with the "
	                   "computer minds traced (OPENBLACK_COMPUTER_MIND_TRACE=1). A minute in, Lethys's temple is marked "
	                   "as struck by a thing that breaks buildings (a shortcut of a rock thrown at its heart); then three "
	                   "minutes are watched.",
	    .expected = "20 turns after the blow Lethys's mind reacts to things thrown (ReactToPlayerThrowingStuff, the "
	                "heart its object) and casts the Physical Shield over his temple (CastPhysicalShieldToProtect), or "
	                "sends his creature as a diversion (UseCreatureAsDiverseionAgainstPlayer) when it has one. "
	                "Unverified: that his worship site has dancers to charge the shield.",
	    .commands =
	        {
	            {.kind = Kind::ClickTexts, .value = 1},
	            // [shortcut] the temple struck, as a rock thrown at its heart marks it
	            {.kind = Kind::TempleHit, .player = PlayerNames::PLAYER_THREE, .delaySeconds = 60.0f},
	            LogGlobals("KhazarGone", "LethysStartAI", 180.0f),
	        },
	    .onLand = true,
	});
	// The rival gods' own creatures hurt, played from the land2_start library save, where the gods' worship sites have
	// dancers and their creatures stand by the home the save gives them; brought to 0.15 of its health, below the 0.2
	// at which a god looks after its creature, its god's mind looks after it
	{
		constexpr glm::vec2 k_KhazarCreatureMade {2506.998f, 1802.291f};
		constexpr glm::vec2 k_LethysCreatureMade {1020.522f, 3659.586f};
		constexpr float k_CreaturePick = 150.0f;
		all.push_back({
		    .id = "quest.gods_creatures_hurt",
		    .name = "Land 2 quest run: Khazar's and Lethys's creatures hurt",
		    .facet = Facet::Story,
		    .description = "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt), with the "
		                   "computer minds traced (OPENBLACK_COMPUTER_MIND_TRACE=1). A minute in, each god's creature, "
		                   "picked within 150 of the home the save gives it, is brought to 0.15 of its health by a script's "
		                   "SET_PROPERTY (a shortcut of a fight's blows); then four minutes are watched.",
		    .expected = "Each god's mind looks after its hurt creature: it restores its health (RestoreMyCreatureHealth, "
		                "under RestoreCreatureHealth or the damaged emergency). Unverified: that the creatures are still "
		                "within 150 of the home the save gives them when the health is set.",
		    .commands =
		        {
		            {.kind = Kind::ClickTexts, .value = 1},
		            // [shortcut] each creature hurt, as a fight's blows would leave it
		            {.kind = Kind::ScriptSetHealth,
		             .delaySeconds = 60.0f,
		             .amount = 0.15f,
		             .thing = ThingNear {.type = script::ObjectType::Creature,
		                                 .point = k_KhazarCreatureMade,
		                                 .radius = k_CreaturePick}},
		            {.kind = Kind::ScriptSetHealth,
		             .delaySeconds = 1.0f,
		             .amount = 0.15f,
		             .thing = ThingNear {.type = script::ObjectType::Creature,
		                                 .point = k_LethysCreatureMade,
		                                 .radius = k_CreaturePick}},
		            LogGlobals("KhazarGone", "LethysStartAI", 240.0f),
		        },
		    .onLand = true,
		});
	}

	// A rival god's creature left something to learn, played from the land2_start library save, where both rival creatures
	// know every ordinary action and miracle they could be taught, so their gods never teach them
	{
		constexpr glm::vec2 k_LethysCreatureHome {1020.522f, 3659.586f};
		constexpr float k_PickRadius = 150.0f;
		// the game's six ordinary actions a creature can be taught, the one taught at a totem, and the miracle kind of the
		// knows command
		constexpr size_t k_OrdinaryActions = 6;
		constexpr size_t k_TotemAction = 2;
		constexpr uint32_t k_SkillKind = 0;
		constexpr uint32_t k_MiracleKind = 1;
		constexpr float k_ReleaseSeconds = 25.0f;
		constexpr float k_WatchSeconds = 480.0f;
		const auto creatureAt = [&](glm::vec2 point) {
			return ThingNear {.type = script::ObjectType::Creature, .point = point, .radius = k_PickRadius};
		};
		// the creature, picked by its home, stood at `standAt` first when given, then released and made to forget
		const auto forgetting = [&](std::span<const size_t> actions, bool forgetsHeal, std::optional<glm::vec2> standAt) {
			std::vector<Command> commands {{.kind = Kind::ClickTexts, .value = 1}};
			if (standAt.has_value())
			{
				// [setup] his creature stood by a totem of his town, where the lesson that needs one is given
				commands.push_back({.kind = Kind::MoveThing,
				                    .delaySeconds = k_ReleaseSeconds - 0.5f,
				                    .point = *standAt,
				                    .thing = creatureAt(k_LethysCreatureHome)});
			}
			const auto creature = creatureAt(standAt.value_or(k_LethysCreatureHome));
			// [shortcut] his creature given back to its own mind by a script's release, as the land's scripts hold it
			// after the load
			commands.push_back({.kind = Kind::ScriptRelease,
			                    .delaySeconds = standAt.has_value() ? 0.5f : k_ReleaseSeconds,
			                    .thing = creature});
			// [setup] the actions (and the heal) taken away by a script's CREATURE_SET_KNOWS_ACTION, so the creature has
			// lessons left; what its god then teaches, and when, is its own mind's
			const size_t firstForgotten = commands.size();
			for (const auto action : actions)
			{
				commands.push_back({.kind = Kind::ScriptSetKnowsAction,
				                    .delaySeconds = commands.size() == firstForgotten ? 5.0f : 0.1f,
				                    .value = action,
				                    .amount = 0.0f,
				                    .subtype = k_SkillKind,
				                    .thing = creature});
			}
			if (forgetsHeal)
			{
				commands.push_back({.kind = Kind::ScriptSetKnowsAction,
				                    .delaySeconds = 0.1f,
				                    .value = static_cast<size_t>(MagicType::Heal),
				                    .amount = 0.0f,
				                    .subtype = k_MiracleKind,
				                    .thing = creature});
			}
			commands.push_back(LogGlobals("KhazarGone", "LethysStartAI", k_WatchSeconds));
			return commands;
		};
		constexpr auto k_AllActions = [] {
			std::array<size_t, k_OrdinaryActions> actions {};
			std::ranges::iota(actions, size_t {0});
			return actions;
		}();
		constexpr std::array<size_t, 1> k_OnlyTheTotem {k_TotemAction};
		all.push_back({
		    .id = "quest.gods_creature_forgets_lethys",
		    .name = "Land 2 quest run: Lethys's creature with lessons left",
		    .facet = Facet::Story,
		    .description = "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt), with the "
		                   "computer minds traced (OPENBLACK_COMPUTER_MIND_TRACE=nodes). Lethys's creature, picked within 150 "
		                   "of the home the save gives it, is given back to its own mind by a script's release, then made to "
		                   "forget the six ordinary actions and the heal by a script's CREATURE_SET_KNOWS_ACTION; then eight "
		                   "minutes are watched.",
		    .expected = "Lethys's mind weighs teaching his creature (TeachCreature): the ordinary lesson at 0.3 "
		                "(TeachCreatureNormalAction), led on the leash to a totem; and after his creature helps a town, a "
		                "compassionate miracle cast in front of it. Unverified: whether the teaching wins his mind's turn.",
		    .commands = forgetting(k_AllActions, true, std::nullopt),
		    .onLand = true,
		});
		// the totem of his town nearest his creature's home, and a place beside it
		constexpr glm::vec2 k_BesideTheTotem {1310.0f, 3400.0f};
		all.push_back({
		    .id = "quest.gods_creature_forgets_totem_lethys",
		    .name = "Land 2 quest run: Lethys's creature with the totem's lesson left",
		    .facet = Facet::Story,
		    .description = "As quest.gods_creature_forgets_lethys, but Lethys's creature is first stood beside his town's "
		                   "totem at (1330.6, 3381.9) by a script's SET_POSITION, and forgets only the ordinary action taught "
		                   "at a totem; then eight minutes are watched.",
		    .expected = "Lethys's mind teaches his creature the totem's lesson (TeachCreatureNormalAction done): the hand "
		                "goes over the creature, the creature is made to look at the totem, and the god raises the totem.",
		    .commands = forgetting(k_OnlyTheTotem, false, k_BesideTheTotem),
		    .onLand = true,
		});
	}

	// A rival god's creature starving, played from the land2_start library save: Lethys's creature, picked by the home the
	// save gives it, left with almost no energy, below its kind's low-energy mark, so his mind meets its emergency
	{
		constexpr ThingNear k_LethysCreature {
		    .type = script::ObjectType::Creature, .point = {1020.522f, 3659.586f}, .radius = 150.0f};
		all.push_back({
		    .id = "quest.gods_creature_starving_lethys",
		    .name = "Land 2 quest run: Lethys's creature starving",
		    .facet = Facet::Story,
		    .description = "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt), with the "
		                   "computer minds traced (OPENBLACK_COMPUTER_MIND_TRACE=1). A minute in, Lethys's creature, "
		                   "picked within 150 of the home the save gives it, is given back to its own mind by a script's "
		                   "release, then has its energy set to 0.02 by a script's SET_PROPERTY three times 40 seconds apart "
		                   "(a shortcut of a long hungry day); then four minutes are watched in all.",
		    .expected = "Lethys's mind meets his creature's starving emergency (ReacttoCreatureStarvingEmergency): food "
		                "fetched from another town for it, or a food miracle cast for it. Unverified: that the creature "
		                "is by its home a minute in, and which his mind picks.",
		    .commands =
		        {
		            {.kind = Kind::ClickTexts, .value = 1},
		            // [shortcut] his creature given back to its own mind by a script's release, as the land's scripts
		            // hold it after the load: held, its desires stand still and it is not its god's to look after
		            {.kind = Kind::ScriptRelease, .delaySeconds = 25.0f, .thing = k_LethysCreature},
		            // [shortcut] the creature's energy run down, as a long hungry day would leave it, and kept down
		            // twice more, as the day goes on, so its hunger keeps rising
		            {.kind = Kind::ScriptSetEnergy, .delaySeconds = 35.0f, .amount = 0.02f, .thing = k_LethysCreature},
		            {.kind = Kind::ScriptSetEnergy, .delaySeconds = 40.0f, .amount = 0.02f, .thing = k_LethysCreature},
		            {.kind = Kind::ScriptSetEnergy, .delaySeconds = 40.0f, .amount = 0.02f, .thing = k_LethysCreature},
		            LogGlobals("KhazarGone", "LethysStartAI", 160.0f),
		        },
		    .onLand = true,
		});
	}

	// The rival gods' own creatures in want, played from the land2_start library save, where each stands where the
	// save keeps it: made hungry, or keen to be near its home, as testbed setup, so its god's mind looks after it
	{
		constexpr glm::vec2 k_KhazarCreatureLoaded {2506.998f, 1802.291f};
		constexpr glm::vec2 k_LethysCreatureLoaded {1020.522f, 3659.586f};
		constexpr float k_LoadedPick = 150.0f;
		constexpr size_t k_Hunger = 4;
		constexpr size_t k_StayNearHome = 28;
		const auto want = [&](std::string_view id, std::string_view name, size_t desire, std::string_view what,
		                      std::string_view expected) {
			all.push_back({
			    .id = id,
			    .name = name,
			    .facet = Facet::Story,
			    .description = what,
			    .expected = expected,
			    .commands =
			        {
			            {.kind = Kind::ClickTexts, .value = 1},
			            // [shortcut] the desire set as testbed setup, as the creature's own life would raise it
			            {.kind = Kind::SetDesire,
			             .delaySeconds = 60.0f,
			             .value = desire,
			             .amount = 1.0f,
			             .thing = ThingNear {.type = script::ObjectType::Creature,
			                                 .point = k_KhazarCreatureLoaded,
			                                 .radius = k_LoadedPick}},
			            {.kind = Kind::SetDesire,
			             .delaySeconds = 1.0f,
			             .value = desire,
			             .amount = 1.0f,
			             .thing = ThingNear {.type = script::ObjectType::Creature,
			                                 .point = k_LethysCreatureLoaded,
			                                 .radius = k_LoadedPick}},
			            LogGlobals("KhazarGone", "LethysStartAI", 240.0f),
			        },
			    .onLand = true,
			});
		};
		want("quest.gods_creatures_hungry", "Land 2 quest run: Khazar's and Lethys's creatures hungry", k_Hunger,
		     "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt), with the computer minds "
		     "traced (OPENBLACK_COMPUTER_MIND_TRACE=1). A minute in, each god's creature, picked within 150 of the home the "
		     "save gives it, is made as hungry as it can be (its hunger desire at its maximum, testbed setup); then four "
		     "minutes are watched.",
		     "Each god's mind feeds its hungry creature: food given (GiveCreatureFood), a food miracle cast for it "
		     "(CastFoodForMyCreature), or, starving, the emergency's (ReacttoCreatureStarvingEmergency). Unverified: that "
		     "the creatures are still within 150 of the home the save gives them, and that their minds keep the desire until "
		     "the "
		     "god's mind weighs it.");
		want("quest.gods_creatures_far_from_home", "Land 2 quest run: Khazar's and Lethys's creatures wanting home",
		     k_StayNearHome,
		     "Played as quest.gods_creatures_hungry, with each creature's desire to stay near its home at its maximum in "
		     "place of its hunger.",
		     "Each god's mind sends its creature home (SendCreatureHome). Unverified: as quest.gods_creatures_hungry.");
	}

	// A rival god's town short of food: Lethys's sea town's store, in the land2_start library save, emptied of most of
	// its food as its people's eating would, and kept low, so his mind's wish to feed the town may send his creature to
	// help it, and a creature sent while it knows no kind miracle owes a lesson of them
	{
		constexpr ThingNear k_LethysSeaStore {
		    .type = script::ObjectType::Abode, .point = {1279.99f, 3358.53f}, .radius = 10.0f};
		std::vector<Command> hungry {{.kind = Kind::ClickTexts, .value = 1}};
		for (size_t i = 0; i < 5; ++i)
		{
			// [shortcut] the store's food taken by a script's REMOVE_RESOURCE, as the town's eating would
			hungry.push_back({.kind = Kind::ScriptRemoveResource,
			                  .delaySeconds = i == 0 ? 60.0f : 120.0f,
			                  .value = 0,
			                  .amount = 12000.0f,
			                  .thing = k_LethysSeaStore});
		}
		hungry.push_back(LogGlobals("KhazarGone", "LethysStartAI", 120.0f));
		all.push_back({
		    .id = "quest.gods_town_short_of_food_lethys",
		    .name = "Land 2 quest run: Lethys's sea town short of food",
		    .facet = Facet::Story,
		    .description = "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt), with the "
		                   "computer minds traced (OPENBLACK_COMPUTER_MIND_TRACE=1). A minute in, and every two minutes "
		                   "after it four times, 12,000 food is taken from the store of Lethys's sea town by a script's "
		                   "REMOVE_RESOURCE (a shortcut of its people's eating); then two minutes more are watched.",
		    .expected = "Lethys's mind finds the town wanting food (TownWithHighestFoodDesire) and feeds it: from another "
		                "town, a food miracle, or his creature sent to help on the kind leash (GetCreaturetoHelp); with his "
		                "creature sent while it knows no kind miracle, a later kind lesson "
		                "(TeachCreatureCompassionateMagic). Unverified: which of the town's helps his mind picks.",
		    .commands = std::move(hungry),
		    .onLand = true,
		});
	}

	// A rival god's town short of food or wood, from the land2_start library save, its store kept low by a script's
	// removal: Khazar's Norse town, which has fish farms, short of food; Lethys's sea town short of wood
	{
		const auto shortOf = [&](std::string_view id, std::string_view name, glm::vec2 store, size_t resource,
		                         std::string_view what, std::string_view expected) {
			std::vector<Command> commands {{.kind = Kind::ClickTexts, .value = 1}};
			for (size_t i = 0; i < 5; ++i)
			{
				// [shortcut] the store's stock taken by a script's REMOVE_RESOURCE, as the town's use of it would
				commands.push_back({.kind = Kind::ScriptRemoveResource,
				                    .delaySeconds = i == 0 ? 60.0f : 120.0f,
				                    .value = resource,
				                    .amount = 12000.0f,
				                    .thing = ThingNear {.type = script::ObjectType::Abode, .point = store, .radius = 10.0f}});
			}
			commands.push_back(LogGlobals("KhazarGone", "LethysStartAI", 120.0f));
			all.push_back({
			    .id = id,
			    .name = name,
			    .facet = Facet::Story,
			    .description = what,
			    .expected = expected,
			    .commands = std::move(commands),
			    .onLand = true,
			});
		};
		shortOf("quest.gods_town_short_of_food_khazar", "Land 2 quest run: Khazar's Norse town short of food",
		        {2761.43f, 1980.72f}, 0,
		        "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt), with the computer "
		        "minds traced. A minute in, and every two minutes after it four times, 12,000 food is taken from the "
		        "store of Khazar's Norse town (his town 1, which has three fish farms) by a script's REMOVE_RESOURCE; "
		        "then two minutes more are watched.",
		        "Khazar's mind feeds the town (TownWithHighestFoodDesire): from a fish farm (GetFoodFromFishFarm), a "
		        "field, another town, a food miracle, a disciple (CreateDiscipleToFulfillTownDesire) or his creature. "
		        "Unverified: which his mind picks.");
		shortOf("quest.gods_town_short_of_wood_lethys", "Land 2 quest run: Lethys's sea town short of wood",
		        {1279.99f, 3358.53f}, 1,
		        "Played as quest.gods_town_short_of_food_lethys, with the store's wood taken in place of its food.",
		        "Lethys's mind supplies the town with wood (TownWithHighestWoodDesire): from a forest, another town, a "
		        "wood miracle, a disciple or his creature sent to help (GetCreaturetoHelp). Unverified: which his mind "
		        "picks.");
	}

	// More of the gods' ways with their creatures from the land2_start library save: Lethys's town struck with his
	// creature walked near it, and Khazar's creature starving or hungry, picked as his wherever it stands
	{
		constexpr ThingNear k_LethysCreatureHome {
		    .type = script::ObjectType::Creature, .point = {1020.522f, 3659.586f}, .radius = 150.0f};
		// Khazar is the land's second player: his creature, wherever it has walked
		const ThingNear k_KhazarCreature {.type = script::ObjectType::Creature, .creatureOfPlayer = 1};
		constexpr ThingNear k_LethysSeaHome {.type = script::ObjectType::Abode, .point = {1333.36f, 3379.90f}, .radius = 60.0f};
		constexpr ThingNear k_RockNear {.type = script::ObjectType::Rock, .point = {1333.36f, 3379.90f}, .radius = 400.0f};
		// where the sea town's foresters stand, by its homes
		constexpr glm::vec2 k_BySeaTownHomes {1345.18f, 3361.75f};
		// [shortcut] his creature given back to its own mind by a script's release, as the land's scripts hold it after
		// the load: held, it keeps its desires as they are and refuses a move
		std::vector<Command> near {{.kind = Kind::ClickTexts, .value = 1},
		                           {.kind = Kind::ScriptRelease, .delaySeconds = 25.0f, .thing = k_LethysCreatureHome}};
		// [shortcut] Lethys's creature walked to his sea town by a script's move, as his own mind could send it; the land's
		// scripts hold it for a while after the load, and a move while they do is refused, so it is sent again every
		// quarter of a minute
		for (size_t i = 0; i < 4; ++i)
		{
			near.push_back({.kind = Kind::ScriptMove,
			                .delaySeconds = i == 0 ? 5.0f : 15.0f,
			                .point = k_BySeaTownHomes,
			                .radius = 20.0f,
			                .thing = k_LethysCreatureHome});
		}
		// picked from then on by the town it was sent to: a script's move leaves it held by the script, and a held
		// creature is not his mind's to use, so once it has had a minute to walk there it is given back to his mind
		constexpr ThingNear k_LethysCreatureByTown {
		    .type = script::ObjectType::Creature, .point = k_BySeaTownHomes, .radius = 400.0f};
		near.push_back({.kind = Kind::ScriptRelease, .delaySeconds = 60.0f, .thing = k_LethysCreatureByTown});
		// [shortcut] the blow of a rock the player throws at one of the town's homes, through the game's own effect: one,
		// which his mind answers with a shield, then three more half a minute apart once the shield is up: a miracle
		// already cast at the town is not weighed again, so a fresh blow, as heavy, is answered by his creature, if it is
		// near and free, with a worth above the plan his hand is carrying out
		for (size_t i = 0; i < 4; ++i)
		{
			near.push_back({.kind = Kind::EffectHit,
			                .player = PlayerNames::PLAYER_ONE,
			                .delaySeconds = i == 0 ? 1.0f : 30.0f,
			                .amount = 0.2f,
			                .thing = k_LethysSeaHome,
			                .other = k_RockNear});
		}
		near.push_back(LogGlobals("KhazarGone", "LethysStartAI", 240.0f));
		all.push_back({
		    .id = "quest.gods_town_struck_creature_near_lethys",
		    .name = "Land 2 quest run: Lethys's sea town struck by the player, his creature near it",
		    .facet = Facet::Story,
		    .description =
		        "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt), with the "
		        "computer minds traced. Half a minute in, Lethys's creature, picked by its home, is sent by a "
		        "script's move to where his sea town's foresters stand, again every quarter of a minute, as the land's "
		        "scripts hold it after the load; a minute after the last move, given back to his mind, and then, as "
		        "quest.gods_town_struck_lethys, a home of the town takes a hit on the player's account, then three more half "
		        "a minute apart once his shield may be up; then four minutes are watched.",
		    .expected = "Lethys's mind defends the town with his creature near and free (DefendTownWithCreature) or with "
		                "miracles (DefendtownWithSpells), his creature once the shield is cast. Unverified: which his mind "
		                "picks for the later blows.",
		    .commands = std::move(near),
		    .onLand = true,
		});
		// (readout) the creature's hunger as its mind holds it, the creature the command picks and the gods' creatures
		constexpr uint32_t k_HungerDesire = 4;
		constexpr size_t k_HungerReadouts = 8;
		// a want given again this many times, 40 seconds apart, so that it lasts
		constexpr float k_WantAgainSeconds = 40.0f;
		const auto khazarWants = [&](std::string_view id, std::string_view name, const Command& want, size_t times,
		                             std::string_view what, std::string_view expected, float againSeconds) {
			// [shortcut] his creature given back to its own mind by a script's release, as the land's scripts hold it
			// after the load and a creature under a script's control keeps its desires as they are
			std::vector<Command> commands {{.kind = Kind::ClickTexts, .value = 1},
			                               {.kind = Kind::ScriptRelease, .delaySeconds = 140.0f, .thing = k_KhazarCreature},
			                               {.kind = Kind::LogDesire, .value = k_HungerDesire, .thing = k_KhazarCreature},
			                               want};
			for (size_t i = 1; i < times; ++i)
			{
				Command again = want;
				again.delaySeconds = againSeconds;
				commands.push_back(again);
			}
			for (size_t i = 0; i < k_HungerReadouts; ++i)
			{
				commands.push_back(
				    {.kind = Kind::LogDesire, .delaySeconds = 15.0f, .value = k_HungerDesire, .thing = k_KhazarCreature});
			}
			commands.push_back(LogGlobals("KhazarGone", "LethysStartAI", 120.0f));
			all.push_back({
			    .id = id,
			    .name = name,
			    .facet = Facet::Story,
			    .description = what,
			    .expected = expected,
			    .commands = std::move(commands),
			    .onLand = true,
			});
		};
		// [shortcut] the creature's energy run down, as a long hungry day would leave it, and kept down twice more, as the
		// day goes on, so its hunger keeps rising while it would eat
		khazarWants("quest.gods_creature_starving_khazar", "Land 2 quest run: Khazar's creature starving",
		            {.kind = Kind::ScriptSetEnergy, .delaySeconds = 10.0f, .amount = 0.02f, .thing = k_KhazarCreature}, 3,
		            "As quest.gods_creature_starving_lethys, for Khazar's creature, picked as his two and a half "
		            "minutes in, wherever it has walked from where the save puts it; its energy set three times, 40 "
		            "seconds apart.",
		            "Khazar's mind meets the emergency: food from his town 1's fish farms, a field, another town or a food "
		            "miracle given to it (ReacttoCreatureStarvingEmergency). Unverified: which his mind picks.",
		            k_WantAgainSeconds);
		// [shortcut] the desire set as testbed setup, as the creature's own life would raise it
		khazarWants("quest.gods_creature_hungry_khazar", "Land 2 quest run: Khazar's creature hungry",
		            {.kind = Kind::SetDesire, .delaySeconds = 10.0f, .value = 4, .amount = 1.0f, .thing = k_KhazarCreature}, 1,
		            "As quest.gods_creatures_hungry, for Khazar's creature alone, picked as his two and a half minutes "
		            "in.",
		            "Khazar's mind feeds its creature (GiveCreatureFood): from a fish farm or a field, given to it, or a food "
		            "miracle cast on it. Unverified: which his mind picks.",
		            k_WantAgainSeconds);
		// [setup] the creature's energy run down and held down every 15 seconds for four minutes, so that it stays hungry
		// while its god's care can rise: left alone it feeds itself within two minutes, before its god's GiveCreatureFood
		// weighs anything; what his mind does about the hunger is its own
		constexpr size_t k_HeldHungryTimes = 16;
		constexpr float k_HeldHungrySeconds = 15.0f;
		khazarWants("quest.gods_creature_kept_hungry_khazar", "Land 2 quest run: Khazar's creature kept hungry",
		            {.kind = Kind::ScriptSetEnergy, .delaySeconds = 10.0f, .amount = 0.02f, .thing = k_KhazarCreature},
		            k_HeldHungryTimes,
		            "As quest.gods_creature_starving_khazar, but the creature's energy is set to 0.02 every 15 seconds for "
		            "four minutes, as it feeds itself back to full within two minutes otherwise; then its hunger is read "
		            "and the run watched.",
		            "Khazar's mind looks after his hungry creature (GiveCreatureFood, or the starving emergency): food from "
		            "a field (his creature's field leaf scores near 1 on Land 2), a fish farm or another town given to it, or "
		            "a food miracle cast on it. Unverified: which his mind picks.",
		            k_HeldHungrySeconds);
	}

	// Lethys's sea town fireballed by the player again and again, each fireball flung by the pointer from inside the
	// player's influence as the player flings one, so that his mind meets a long attack: the attacks are the setup, his
	// mind's answers (defending the town by miracles or his creature, attacking back) are the run's
	{
		constexpr ThingNear k_LethysCreatureHome {
		    .type = script::ObjectType::Creature, .point = {1020.522f, 3659.586f}, .radius = 150.0f};
		// the sea town's homes, the flings' target
		constexpr glm::vec2 k_SeaTownHomes {1345.18f, 3361.75f};
		// how far inside the player's influence's edge nearest the town each fling is pressed
		constexpr float k_FlingInside = 40.0f;
		// Lethys's town nearest the sea town, about 590 m from it: a fireball flung from the player's influence round
		// the village (1500 m and more away) comes down about 620 m from the hand, short of every town of his, so this
		// town is won first and the flings are pressed from its influence
		constexpr glm::vec2 k_LethysNearTown {1800.44f, 3024.32f};
		// the belief a town of Lethys's takes to be won: above the most the land lets it hold in him
		constexpr float k_WinningBelief = 2.0f;
		// the camera over the won town, between it and the sea town, where the hand presses, so the pointer is over it
		constexpr glm::vec2 k_FlingFrom {1700.0f, 3110.0f};
		constexpr size_t k_Flings = 16;
		constexpr float k_FlingGapSeconds = 30.0f;
		// the won town's belief folds into its owner within half a minute, and its influence grows from there
		constexpr float k_WonBySeconds = 40.0f;
		// [shortcut] his creature given back to its own mind by a script's release, as the land's scripts hold it after
		// the load
		std::vector<Command> attack {
		    {.kind = Kind::ClickTexts, .value = 1},
		    {.kind = Kind::ScriptRelease, .delaySeconds = 25.0f, .thing = k_LethysCreatureHome},
		    // [setup] the town won by belief, as the player's miracles and impressing would win it
		    {.kind = Kind::TownGainsBelief,
		     .player = PlayerNames::PLAYER_ONE,
		     .delaySeconds = 1.0f,
		     .amount = k_WinningBelief,
		     .thing = ThingNear {.type = script::ObjectType::Town, .point = k_LethysNearTown, .radius = 10.0f}},
		    CameraOn(k_FlingFrom)};
		for (size_t i = 0; i < k_Flings; ++i)
		{
			// [shortcut] a fireball given to the hand, as if from a bubble; [real] the hand inside the influence's edge
			// nearest the town, the Action button pressed, the pointer moved towards the town and the button let go
			attack.push_back({.kind = Kind::HoldSeed,
			                  .delaySeconds = i == 0 ? k_WonBySeconds : k_FlingGapSeconds,
			                  .value = static_cast<size_t>(SpellSeedType::Fire)});
			attack.push_back(
			    {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_SeaTownHomes, .value = 2, .radius = k_FlingInside});
			attack.push_back({.kind = Kind::HandThrowAt, .delaySeconds = 1.0f, .point = k_SeaTownHomes});
			attack.push_back({.kind = Kind::HandOver, .delaySeconds = 3.0f, .value = 1});
		}
		attack.push_back(LogGlobals("KhazarGone", "LethysStartAI", 300.0f));
		all.push_back({
		    .id = "quest.gods_sea_town_fireballed_lethys",
		    .name = "Land 2 quest run: Lethys's sea town fireballed by the player's hand, sixteen times",
		    .facet = Facet::Story,
		    .description =
		        "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt), with the computer "
		        "minds traced. Lethys's creature is released by a script 25 seconds in and his town nearest the sea "
		        "town, about 590 m from it, is won by belief [setup], as a fireball flung from the village's influence "
		        "comes down about 620 m from the hand; then sixteen fireballs, half a minute apart, are each given to the "
		        "hand and flung by the pointer from 40 inside the won town's influence's edge nearest the sea town at its "
		        "homes; then five minutes are watched.",
		    .expected = "His mind answers the attack: shields and other miracles over the town (DefendtownWithSpells), "
		                "his creature sent to defend it once his prayer power is spent (DefendTownWithCreature), or an "
		                "attack back on the player's town. Unverified: which, and whether the flings reach the town.",
		    .commands = std::move(attack),
		    .onLand = true,
		});
	}

	// The same, denser and longer, with his creature given back to its own mind first, so that it is free to be sent as
	// the diversion (UseCreatureAsDiverseionAgainstPlayer), which his reaction to things thrown chose over the shield
	// in the six-blow run without his whole mind taking it
	{
		constexpr ThingNear k_LethysCreatureHome {
		    .type = script::ObjectType::Creature, .point = {1020.522f, 3659.586f}, .radius = 150.0f};
		// [shortcut] his creature given back to its own mind by a script's release, as the land's scripts hold it after
		// the load
		std::vector<Command> blows {{.kind = Kind::ClickTexts, .value = 1},
		                            {.kind = Kind::ScriptRelease, .delaySeconds = 25.0f, .thing = k_LethysCreatureHome}};
		for (size_t i = 0; i < 12; ++i)
		{
			// [shortcut] the temple struck, as a rock thrown at its heart marks it
			blows.push_back(
			    {.kind = Kind::TempleHit, .player = PlayerNames::PLAYER_THREE, .delaySeconds = i == 0 ? 35.0f : 30.0f});
		}
		blows.push_back(LogGlobals("KhazarGone", "LethysStartAI", 90.0f));
		all.push_back({
		    .id = "quest.gods_temple_struck_long_lethys",
		    .name = "Land 2 quest run: Lethys's temple struck twelve times, his creature free",
		    .facet = Facet::Story,
		    .description = "As quest.gods_temple_struck_often_lethys, with Lethys's creature released by a script 25 "
		                   "seconds in and twelve blows half a minute apart from a minute in; then a minute and a half "
		                   "is watched.",
		    .expected = "His physical shield over the temple (CastPhysicalShieldToProtect) and, with the shield's row "
		                "suppressed, his creature sent as a diversion (UseCreatureAsDiverseionAgainstPlayer, which does "
		                "nothing and fails, as the original's). Unverified: that the diversion is chosen.",
		    .commands = std::move(blows),
		    .onLand = true,
		});
	}

	// A rival god's temple struck again and again, from the land2_start library save: once his physical shield has been
	// cast and its row's suppression has dropped, the other leaf of his reaction to things thrown, his creature as a
	// diversion, may be chosen
	{
		std::vector<Command> blows {{.kind = Kind::ClickTexts, .value = 1}};
		for (size_t i = 0; i < 6; ++i)
		{
			// [shortcut] the temple struck, as a rock thrown at its heart marks it
			blows.push_back(
			    {.kind = Kind::TempleHit, .player = PlayerNames::PLAYER_THREE, .delaySeconds = i == 0 ? 60.0f : 40.0f});
		}
		blows.push_back(LogGlobals("KhazarGone", "LethysStartAI", 120.0f));
		all.push_back({
		    .id = "quest.gods_temple_struck_often_lethys",
		    .name = "Land 2 quest run: Lethys's temple struck six times",
		    .facet = Facet::Story,
		    .description = "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt), with the "
		                   "computer minds traced. A minute in, and five times more 40 seconds apart, Lethys's temple is "
		                   "marked as struck by a thing that breaks buildings (a shortcut of rocks thrown at its heart); then "
		                   "two minutes more are watched.",
		    .expected = "Lethys's mind reacts to things thrown (ReactToPlayerThrowingStuff): the physical shield "
		                "(CastPhysicalShieldToProtect), and with the shield's row held back after its cast, his creature as a "
		                "diversion (UseCreatureAsDiverseionAgainstPlayer, which does nothing and fails, as the original's). "
		                "Unverified: that the diversion wins a weighing.",
		    .commands = std::move(blows),
		    .onLand = true,
		});
	}

	// A rival god's town struck by the player, and the player's creature in a god's land, both from the land2_start
	// library save: what the player's harm and the player's creature make the god's mind do
	{
		// a home by the town's centre, and a rock of the land near it that answers for the blow as a thrown rock does
		constexpr ThingNear k_LethysSeaHome {.type = script::ObjectType::Abode, .point = {1333.36f, 3379.90f}, .radius = 60.0f};
		constexpr ThingNear k_RockNear {.type = script::ObjectType::Rock, .point = {1333.36f, 3379.90f}, .radius = 400.0f};
		std::vector<Command> struck {{.kind = Kind::ClickTexts, .value = 1}};
		for (size_t i = 0; i < 3; ++i)
		{
			// [shortcut] the blow of a rock the player throws at one of the town's homes, through the game's own effect
			struck.push_back({.kind = Kind::EffectHit,
			                  .player = PlayerNames::PLAYER_ONE,
			                  .delaySeconds = i == 0 ? 60.0f : 10.0f,
			                  .amount = 0.2f,
			                  .thing = k_LethysSeaHome,
			                  .other = k_RockNear});
		}
		struck.push_back(LogGlobals("KhazarGone", "LethysStartAI", 240.0f));
		all.push_back({
		    .id = "quest.gods_town_struck_lethys",
		    .name = "Land 2 quest run: Lethys's sea town struck by the player",
		    .facet = Facet::Story,
		    .description =
		        "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt), with the "
		        "computer minds traced (OPENBLACK_COMPUTER_MIND_TRACE=1). A minute in, and twice more 10 seconds "
		        "apart, a home of Lethys's sea town within 60 of its centre takes an effect's hit of 0.2 put down to "
		        "the player and struck by a rock of the land (a shortcut of a rock the player throws), so the town "
		        "holds aggression against the player; then four minutes are watched.",
		    .expected = "Lethys's mind defends the town (DefendTown): a shield over it against the blows "
		                "(DefendtownWithSpells, a physical shield for a hit), or his creature sent as a diversion "
		                "(DefendTownWithCreature). Unverified: which his mind picks.",
		    .commands = std::move(struck),
		    .onLand = true,
		});
		// The same town set alight in place of struck: a burn, which his mind answers with the shield or with water, as a
		// blow is answered with the physical shield
		std::vector<Command> burnt {{.kind = Kind::ClickTexts, .value = 1}};
		for (size_t i = 0; i < 3; ++i)
		{
			// [shortcut] a home of the town set alight by a script's SET_ON_FIRE, as a fire the player starts there
			burnt.push_back({.kind = Kind::ScriptSetOnFire,
			                 .delaySeconds = i == 0 ? 60.0f : 20.0f,
			                 .value = 1,
			                 .amount = 1.0f,
			                 .thing = k_LethysSeaHome});
		}
		burnt.push_back(LogGlobals("KhazarGone", "LethysStartAI", 240.0f));
		all.push_back({
		    .id = "quest.gods_town_burnt_lethys",
		    .name = "Land 2 quest run: Lethys's sea town set alight",
		    .facet = Facet::Story,
		    .description =
		        "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt), with the "
		        "computer minds traced (OPENBLACK_COMPUTER_MIND_TRACE=nodes). A minute in, and twice more 20 seconds "
		        "apart, a home of Lethys's sea town within 60 of its centre is set alight by a script's SET_ON_FIRE (a "
		        "shortcut of a fire the player starts there); then four minutes are watched.",
		    .expected = "Lethys's mind answers the burn: a shield over the town (DefendtownWithSpells with his shield, "
		                "a burn being more than a crush or a hit), or water on the fire (CastWaterSpell), both of which he "
		                "holds on Land 2. Unverified: which his mind picks, and whether the fire is put down to the player.",
		    .commands = std::move(burnt),
		    .onLand = true,
		});
		// Khazar's home town struck as Lethys's is: a blow, which his mind may answer with his physical shield, the one
		// shield he holds on Land 2
		constexpr glm::vec2 k_KhazarTown {2761.43f, 1980.72f};
		constexpr ThingNear k_KhazarHome {.type = script::ObjectType::Abode, .point = k_KhazarTown, .radius = 60.0f};
		constexpr ThingNear k_RockNearKhazar {.type = script::ObjectType::Rock, .point = k_KhazarTown, .radius = 400.0f};
		std::vector<Command> khazarStruck {{.kind = Kind::ClickTexts, .value = 1}};
		// [shortcut] his creature given back to its own mind by a script's release, as the land's scripts hold it after the
		// load: held, it is not free, and his mind's help with a damaged home (GetCreaturetoHelp) is worth nothing
		khazarStruck.push_back({.kind = Kind::ScriptRelease,
		                        .delaySeconds = 25.0f,
		                        .thing = ThingNear {.type = script::ObjectType::Creature, .creatureOfPlayer = 1}});
		for (size_t i = 0; i < 3; ++i)
		{
			// [shortcut] the blow of a rock the player throws at one of the town's homes, through the game's own effect
			khazarStruck.push_back({.kind = Kind::EffectHit,
			                        .player = PlayerNames::PLAYER_ONE,
			                        .delaySeconds = i == 0 ? 35.0f : 10.0f,
			                        .amount = 0.2f,
			                        .thing = k_KhazarHome,
			                        .other = k_RockNearKhazar});
		}
		khazarStruck.push_back(LogGlobals("KhazarGone", "LethysStartAI", 240.0f));
		all.push_back({
		    .id = "quest.gods_town_struck_khazar",
		    .name = "Land 2 quest run: Khazar's home town struck by the player",
		    .facet = Facet::Story,
		    .description =
		        "As quest.gods_town_struck_lethys, for a home within 60 of the centre of Khazar's home town: his creature "
		        "is given back to its own mind by a script's release 25 seconds in, then a minute in, and twice more 10 "
		        "seconds apart, the home takes an effect's hit of 0.2 put down to the player and struck by a rock of the "
		        "land (a shortcut of a rock the player throws); then four minutes are watched.",
		    .expected = "Khazar's mind defends the town (DefendTown): his physical shield over it against the blows "
		                "(DefendtownWithSpells), the one shield he holds on Land 2, his creature sent "
		                "(DefendTownWithCreature), or his creature sent to help with the damaged home "
		                "(GetCreaturetoHelp, about 300 m away as the save keeps it). Unverified: which his mind picks.",
		    .commands = std::move(khazarStruck),
		    .onLand = true,
		});
		// The same, longer: the player's creature walked back into his land every minute for twelve minutes, so that once
		// his attack with miracles has been done and its row's suppression has dropped, the other leaf of his attack, a
		// rock thrown at it (ThrowrockatCreature), may be chosen
		{
			std::vector<Command> longIntruder {{.kind = Kind::ClickTexts, .value = 1}};
			for (size_t i = 0; i < 12; ++i)
			{
				// [shortcut] the player's creature walked into Lethys's land, as a player leads it with the leash
				longIntruder.push_back({.kind = Kind::ScriptMove,
				                        .delaySeconds = i == 0 ? 30.0f : 60.0f,
				                        .point = {1030.0f, 3640.0f},
				                        .radius = 20.0f});
			}
			longIntruder.push_back(LogGlobals("KhazarGone", "LethysStartAI", 60.0f));
			all.push_back({
			    .id = "quest.gods_creature_intrudes_long_lethys",
			    .name = "Land 2 quest run: the player's creature in Lethys's land for twelve minutes",
			    .facet = Facet::Story,
			    .description = "As quest.gods_creature_intrudes_lethys, with the player's creature sent back to the same "
			                   "point by a script's move every minute for twelve minutes; then a minute is watched. Run "
			                   "with 60000 frames.",
			    .expected = "Lethys attacks it with miracles (AttackCreatureWithSpells) and, once that row's suppression "
			                "has dropped, may throw a rock at it (ThrowrockatCreature). Unverified: that the rock is chosen.",
			    .commands = std::move(longIntruder),
			    .onLand = true,
			});
		}
		// [shortcut] the player's creature walked into Lethys's land, as a player leads it with the leash
		std::vector<Command> intruder {{.kind = Kind::ClickTexts, .value = 1}};
		intruder.push_back({.kind = Kind::ScriptMove, .delaySeconds = 30.0f, .point = {1030.0f, 3640.0f}, .radius = 20.0f});
		intruder.push_back({.kind = Kind::ScriptMove, .delaySeconds = 60.0f, .point = {1030.0f, 3640.0f}, .radius = 20.0f});
		intruder.push_back(LogGlobals("KhazarGone", "LethysStartAI", 300.0f));
		all.push_back({
		    .id = "quest.gods_creature_intrudes_lethys",
		    .name = "Land 2 quest run: the player's creature in Lethys's land",
		    .facet = Facet::Story,
		    .description =
		        "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt), with the "
		        "computer minds traced (OPENBLACK_COMPUTER_MIND_TRACE=1). Half a minute in, and again a minute "
		        "later, the player's creature is sent by a script's move to (1030, 3640), by the home of Lethys's creature, "
		        "where a player would lead it with the leash; then five minutes are watched.",
		    .expected = "Lethys's mind reacts to a creature in his influence (ReactToAggressiveCreature): his creature "
		                "sent at it (AttackCreatureWithCreature), a rock thrown at it (ThrowrockatCreature) or an angry "
		                "miracle (AttackCreatureWithSpells). Unverified: that the creature arrives, and which his mind "
		                "picks.",
		    .commands = std::move(intruder),
		    .onLand = true,
		});
	}

	// A missionary of the player's town sent to the Indian village: a villager of the player's home town held over the
	// village's centre, which offers a missionary's work to a villager of another player's town, then let go there
	{
		// the villagers of the home town about the point where one stood in the save: they walk off within the 25 seconds
		// before the take, so the take looks 40 m round it
		constexpr ThingNear k_HomeVillager {
		    .type = script::ObjectType::Villager, .point = {3238.64f, 3398.45f}, .radius = 40.0f, .aliveOnly = true};
		constexpr float k_VillageInfluenceRadius = 150.0f;
		constexpr float k_HeldOverSeconds = 5.0f;
		std::vector<Command> missionary {
		    {.kind = Kind::ClickTexts, .value = 1},
		    // [setup] the player's influence round the village, as owning a town near it gives, so the hand may reach it
		    {.kind = Kind::ScriptInfluence, .delaySeconds = 25.0f, .point = k_Village, .radius = k_VillageInfluenceRadius},
		    // [shortcut] a villager of the player's home town taken into the hand, in place of the player's grab
		    {.kind = Kind::HandTake, .delaySeconds = 1.0f, .thing = k_HomeVillager},
		    CameraOn(k_Village),
		    // held over the village's centre, the work it offers is the villager's own choice; then let go there
		    {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_Village},
		    {.kind = Kind::HandDrop, .delaySeconds = k_HeldOverSeconds},
		    {.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1},
		    LogGlobals(k_ImpressGlobals, k_ImpressScripts, 60.0f),
		    LogGlobals(k_ImpressGlobals, k_ImpressScripts, 60.0f),
		};
		all.push_back({
		    .id = "quest.missionary_to_village",
		    .name = "Land 2 quest run: a missionary of the player's town sent to the Indian village",
		    .facet = Facet::Story,
		    .description = "Played from the land2_start library save (NAT_TIMELINE, nat_load.sh on Land2.txt). The player's "
		                   "influence is put round the Indian village, a villager of the player's home town taken into the "
		                   "hand, held over the village's centre and let go there; then two minutes are watched.",
		    .expected = "Held over another player's town centre the villager takes up a missionary's work; let go, it goes "
		                "to the nearest abode of the village, moves in and changes there, and the village keeps it in its "
		                "list of missionaries, which a saved game writes. Unverified: which abode it moves into.",
		    .commands = std::move(missionary),
		    .onLand = true,
		});
	}
}
