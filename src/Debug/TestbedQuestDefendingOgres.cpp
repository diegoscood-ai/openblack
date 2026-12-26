/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The fourth land's "The Defending Ogres" as a quest run on the game's own Land 4 (docs/wiki/project/scenarios.md,
// "Playing a timeline on a land"): the land entry's quest= starts the land's setup and its arrival with the arrival's
// film (which also brings the player's creature through the vortex and starts the three curses), then, in the order
// the land's control script starts them, the advice on building up the village, Sleg in his lair, the watcher that
// keeps an unleashed creature away from him, and the frightened man's story, which logs the scroll. The timeline drives
// it as a player would: the arrival has played by the time it starts, the camera is turned away from the man's spot by
// the temple and the five minutes before he comes are let pass without exploring, his gold scroll is pressed on with
// the hand and his story is let play; then the creature is put on the leash and on its side of the fighting ground before
// Sleg's lair, Sleg's challenge is let play, the creature fights him by itself, and the stone's breaking is let play. The
// points are map coordinates, taken from the places the quest names; none has yet been seen in a running game.

#include <cstddef>
#include <cstdint>

#include <string_view>
#include <utility>
#include <vector>

#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
using Kind = Command::Kind;
using testbed_land_timeline::TaskWait;
using testbed_land_timeline::ThingNear;

/// The Action (right) button
constexpr size_t k_ActionButton = 3;
/// How near the hand's press looks for the scroll it presses on
constexpr float k_ScrollPickRadius = 15.0f;

/// The gates by the home village: the camera looks north over them while the man is awaited, which keeps his spot by
/// the temple (to the south-east) out of view, and keeps the camera far from the Japanese village and from Sleg's lair,
/// the two places whose nearness counts as exploring too early
constexpr glm::vec2 k_Gates {2164.2515f, 2889.9802f};
/// The Japanese village's town, as the land's setup makes it: a camera within 150 of it counts as exploring too early
constexpr glm::vec2 k_JapaneseTown {2627.18f, 3212.97f};
/// Where the camera over the gates looks for the real-input run: 500 from it, a quarter turn to the right of the
/// Japanese village, so that the move-left keys take the camera straight towards the village
constexpr glm::vec2 k_QuarterRightOfTheVillage {2467.43f, 2462.37f};
/// The man's gold scroll, beside his spot by the temple, drawn at the land's height
constexpr glm::vec2 k_Scroll {2390.8188f, 2572.488f};
/// The creature's side of the fighting ground before Sleg's lair, where Sleg's challenge puts it: well within the
/// reach of the fighting ground that wakes Sleg
constexpr glm::vec2 k_CreatureFightSide {1535.906f, 2624.728f};
/// A spot 133 from Sleg's lair and 201 from where he speaks: inside the 150 round the lair that counts as the creature
/// straying too near, outside the 150 round his speaking place that would start his challenge (the spot of raffclar's
/// story.l4_ogre_fence)
constexpr glm::vec2 k_TooNearSleg {1798.0f, 2695.0f};
/// A spot by the neutral Norse village, about 1,500 from where Sleg speaks: farther than he and the creature close in
/// his 45 seconds (from the gates, 600 away, they met 39 seconds into them)
constexpr glm::vec2 k_FarFromSleg {2900.0f, 3600.0f};

/// Sleg's fight health (a script property) set to none this many times in the fight, this far apart
constexpr size_t k_FightHealthDrops = 5;
constexpr float k_FirstDropSeconds = 20.0f;
constexpr float k_SecondsBetweenDrops = 15.0f;
constexpr size_t k_FightHealthProperty = 33;

/// The globals and scripts the chapter is read by
constexpr std::string_view k_Globals = "IntroFlybyFinished IllegalExplore CreatureVenturedTooFar "
                                       "ManHasExplainedAboutNemesis OgreInFightSequence OgreDefeated "
                                       "LighteningMeteorBroken FireMeteorWaveActive ForceMeteorWaveActive "
                                       "LaunchGremlins VortexOpen LethysKilled";
constexpr std::string_view k_Scripts = "BeginLand4 VortexEntry BuildUpTown Land4Ogre KeepCreatureAwayFromOgre "
                                       "ManExplainsAboutNemesis StopPlayerExploring ChallengeHighlightNotify "
                                       "OgreFamilyControl FightEndCinema Land4MeteoritesControl";

/// The wait for a task of a script: running, by default, or none running after one was
Command WaitTask(std::string_view script, TaskWait wait = TaskWait::Running)
{
	return {.kind = Kind::WaitTask, .waitUntilFree = true, .value = static_cast<size_t>(wait), .script = script};
}

/// The wait for a text to have been shown and read
Command WaitText(uint32_t text)
{
	return {.kind = Kind::WaitText, .waitUntilFree = true, .value = text, .read = true};
}

/// Logs the globals and scripts named, some seconds after the command before it, and again every period if given
Command LogGlobals(std::string_view globals, std::string_view scripts, float delay = 0.0f, size_t period = 0)
{
	return {.kind = Kind::LogGlobals, .delaySeconds = delay, .value = period, .global = globals, .script = scripts};
}

Command ClickTexts()
{
	return {.kind = Kind::ClickTexts, .value = 1};
}

/// The camera put back from a point (to its south) and above it, looking at it; both heights are above the land there,
/// as the timeline's camera takes them
Command CameraOn(glm::vec2 point, float eyeHeight, float back, float lookHeight)
{
	return {.kind = Kind::CameraTo,
	        .delaySeconds = 1.0f,
	        .eye = {point.x, eyeHeight, point.y - back},
	        .look = {point.x, lookHeight, point.y}};
}

/// The player's creature put at a point of the land, as a script's set position puts it
Command PutCreature(glm::vec2 point)
{
	return {.kind = Kind::MoveThing, .delaySeconds = 1.0f, .point = point};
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
/// The quest run's start, the man's story and Sleg's first challenge, up to its last line and the leash switched off
std::vector<Command> UpToTheFirstChallenge()
{
	std::vector<Command> commands {
	    // the lines said with a click to go on are clicked on
	    ClickTexts(),
	    // the quest run's start has played the arrival's film to its end before this timeline starts (the land's
	    // control script waits for the arrival before it starts the rest), so the arrival is over here and the man's
	    // five minutes have begun
	    LogGlobals(k_Globals, k_Scripts, 0.0f, 30),
	    // [camera] over the gates, looking north: the man's spot by the temple is behind the camera, and the camera is
	    // far from the Japanese village and from Sleg's lair, so the player is not exploring too early
	    CameraOn(k_Gates, 40.0f, 30.0f, 5.0f),
	    // half a minute into the land the advisors talk about building up the village
	    WaitText(5293),
	    // five minutes after the arrival, once his spot is out of view, the man appears by the temple, kneels to pray
	    // and his gold scroll is put up beside him, with its notifier
	    WaitTask("ChallengeHighlightNotify"),
	    LogGlobals(k_Globals, k_Scripts),
	    // [camera] the man's scroll by the temple
	    CameraOn(k_Scroll, 25.0f, 30.0f, 3.0f),
	};
	// [real] the scroll pressed on
	PressScroll(commands, k_Scroll);
	// the man's story, with the fireballs forced on: his plea and his village, the land as it was and the tree blown
	// up, the curses over the land, the road and the mountains, the three Guardian Stones (the scroll is logged at 0
	// over Sleg's lair), and his last lines; then he stands, the scene ends, he sets off home and the gremlins are made
	commands.push_back(WaitText(5347));
	commands.push_back(WaitText(5352));
	commands.push_back(WaitText(5358));
	commands.push_back(WaitText(5363));
	commands.push_back(WaitText(5366));
	commands.push_back(WaitText(5370));
	commands.push_back(WaitText(5372));
	commands.push_back(WaitText(5375));
	commands.push_back(WaitTask("ManExplainsAboutNemesis", TaskWait::Finished));
	commands.push_back(LogGlobals(k_Globals, k_Scripts, 1.0f));
	// [shortcut] the creature put on the leash, as the player would to lead it to Sleg
	commands.push_back({.kind = Kind::PutOnLeash, .delaySeconds = 1.0f, .leash = LeashType::Rope});
	// [shortcut] the creature put on its side of the fighting ground before Sleg's lair, where the player would lead
	// it on the leash
	commands.push_back(PutCreature(k_CreatureFightSide));
	// MISSING: the creature led on the leash along the road to the fighting ground (the hand holding the leash and
	// pulling the creature towards a point of the land), so that its arrival is the player's
	// Sleg's challenge: the leash is taken off, the camera swings to the fighting ground, Sleg walks out to his side
	// and, the first time, gives his name, his stone and his challenge in his own voice; then the leash is switched
	// off and he starts the fight
	commands.push_back(WaitText(5424));
	commands.push_back(WaitText(5427));
	commands.push_back(LogGlobals(k_Globals, k_Scripts, 2.0f));
	return commands;
}

/// The fight left to the creature, Sleg's fight health set to none so that it wins, and the stone's breaking to the
/// quest's end
void FightToTheStone(std::vector<Command>& commands)
{
	// [real] the player leaves the fight to the creature, which fights by itself once no order has come for a while
	// [shortcut] Sleg's fight health set to none five times, 15 seconds apart, from 20 seconds after his challenge, as
	// a script's SET_PROPERTY does, so that the creature's next blow knocks him out: left to itself the creature, about
	// three quarters of his strength, loses (a creature gap, docs/wiki/creature/fights.md)
	for (size_t drop = 0; drop < k_FightHealthDrops; ++drop)
	{
		commands.push_back({.kind = Kind::ScriptOpponentProperty,
		                    .delaySeconds = drop == 0 ? k_FirstDropSeconds : k_SecondsBetweenDrops,
		                    .value = k_FightHealthProperty,
		                    .amount = 0.0f});
	}
	// Sleg beaten: the log at 1, the evil advisor's taunt, the stone shown, risen and burst, the lightning ending and
	// both advisors' lines; then the camera is given back and the smoke over the lair is removed
	commands.push_back(WaitText(5429));
	commands.push_back(WaitText(5430));
	commands.push_back(WaitText(5432));
	commands.push_back(WaitTask("Land4Ogre", TaskWait::Finished));
	commands.push_back(LogGlobals(k_Globals, k_Scripts, 2.0f));
}
/// The Heartbroken Man's scroll, Keiko where her walk begins, her kind and how near the pick takes her
constexpr glm::vec2 k_NomadScroll {2930.707f, 2875.43f};
constexpr glm::vec2 k_KeikoStart {3346.66f, 3094.67f};
constexpr uint32_t k_KeikoSubtype = 14;
constexpr float k_KeikoPickRadius = 3.0f;
/// The man's line half a minute into the land, which has long been said by the time the Heartbroken Man is over
constexpr uint32_t k_BuildingAdviceText = 5293;

/// The Heartbroken Man played to his end first, Keiko killed as her walk begins, so that his script, with Sleg still
/// unbeaten, puts the second gold scroll up over Sleg's lair
std::vector<Command> HeartbrokenManEnded()
{
	std::vector<Command> commands {
	    ClickTexts(),
	    WaitTask("Land4Nomad"),
	    WaitTask("ChallengeHighlightNotify"),
	    CameraOn(k_NomadScroll, 40.0f, 30.0f, 0.0f),
	};
	// [real] his scroll pressed on
	PressScroll(commands, k_NomadScroll);
	commands.push_back(WaitTask("WomanWalkingAroundTown"));
	// [shortcut] Keiko killed as the player's blows would kill her: her health brought to nothing
	commands.push_back({.kind = Kind::ScriptSetHealth,
	                    .delaySeconds = 1.0f,
	                    .amount = 0.0f,
	                    .thing = ThingNear {.type = script::ObjectType::Villager,
	                                        .subtype = k_KeikoSubtype,
	                                        .point = k_KeikoStart,
	                                        .radius = k_KeikoPickRadius}});
	commands.push_back(WaitTask("Land4Nomad", TaskWait::Finished));
	commands.push_back(LogGlobals("OgreDefeated OgreHighlight", "Land4Nomad Land4Ogre", 1.0f));
	return commands;
}
} // namespace

void testbed_scenarios::AddQuestDefendingOgresScenarios(std::vector<Scenario>& all)
{
	auto commands = UpToTheFirstChallenge();
	FightToTheStone(commands);

	all.push_back({
	    .id = "quest.the_defending_ogres",
	    .name = "Land 4 quest run: The Defending Ogres",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start (quest=SetupLand4/BeginLand4(1)/BuildUpTown&/Land4Ogre&/"
	                   "KeepCreatureAwayFromOgre&/ManExplainsAboutNemesis on Land4.txt). The texts that wait for a "
	                   "click are clicked on. The quest run's start has played the arrival's film to its end; the "
	                   "timeline turns the camera north over the gates "
	                   "and waits there, without exploring, for the frightened man to come to the temple; presses on "
	                   "his gold scroll with the hand and lets his story play; then puts the creature on the leash and "
	                   "on its side of the fighting ground before Sleg's lair, lets Sleg's challenge play, leaves the "
	                   "fight to the creature, sets Sleg's fight health to none five times in it, and lets the stone's "
	                   "breaking play. The fight starts about ten minutes in.",
	    .expected = "The setup opens the gates and lowers the home village's needs; the arrival opens the vortex, "
	                "loads the creature beside it, starts the five storms, the darkened sky and the five fireball "
	                "throwers, builds the temple, town centre, workshop and two houses part way and half builds the "
	                "shield dispenser, and plays the film with the advisors' lines in order. Sleg is made in his lair "
	                "with his stone and its smoke from the start. Half a minute in, the building advice; about five "
	                "minutes after the arrival the man appears by the temple, praying, with his scroll; pressed, it "
	                "starts his story with every line in order, the scroll logged at 0, and the man let go home; the "
	                "four gremlins are made by the lair. On the fighting ground the leash comes off, Sleg's four lines "
	                "are said, the leash is switched off and the fight starts; beaten, the log goes to 1, the stone "
	                "rises and bursts, the storms end and Land4Ogre finishes with OgreDefeated=1 and "
	                "LighteningMeteorBroken=1. Unverified: that the creature wanders nowhere near Sleg in the first "
	                "five minutes (which would skip the scroll), that the scroll is drawn where the hand's press "
	                "looks for it, and that Sleg is made at a size the fight works with (his size comes from a global "
	                "the challenge code never sets).",
	    .commands = std::move(commands),
	    .onLand = true,
	});

	// The fight lost: left to itself the creature, about three quarters of Sleg's strength, loses, so Land4Ogre's own
	// force of the Die action knocks it out; its end scene, the fall and the getting up are watched
	auto lost = UpToTheFirstChallenge();
	lost.push_back(WaitTask("FightEndCinema"));
	lost.push_back(WaitTask("FightEndCinema", TaskWait::Finished));
	lost.push_back(LogGlobals(k_Globals, k_Scripts, 60.0f));
	all.push_back({
	    .id = "quest.the_defending_ogres_lost",
	    .name = "Land 4 quest run: The Defending Ogres, the fight lost",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start as quest.the_defending_ogres. As that timeline up to Sleg's first "
	                   "challenge; then the fight is left to the creature with no change to either's fight health, and "
	                   "the end scene and the minute after it are watched.",
	    .expected = "Sleg wins: Land4Ogre sets the creature's health to none and forces its Die action, the creature "
	                "faints, is carried home and gets up; the end scene plays and Sleg heals over time; OgreDefeated stays "
	                "0. For a save round trip of the faint (tools/checks/save/fight_round_trip.sh). Unverified: that "
	                "the creature loses every time.",
	    .commands = std::move(lost),
	    .onLand = true,
	});

	// The first challenge left without a decision, then Sleg's challenge again: after the first challenge the creature is
	// put far from the fighting ground, so the fight never starts before Sleg's 45 seconds run out and the end scene
	// plays without a death; then the creature is put back on its side, Sleg gives his short challenge of the later
	// times, and the fight is won as in quest.the_defending_ogres
	auto twice = UpToTheFirstChallenge();
	// [shortcut] the creature put by the neutral Norse village, far from Sleg, as the player would lead it away on the
	// leash
	twice.push_back(PutCreature(k_FarFromSleg));
	// no fight within the 45 seconds: the end scene of a challenge left without a decision
	twice.push_back(WaitTask("FightEndCinema"));
	twice.push_back(WaitTask("FightEndCinema", TaskWait::Finished));
	twice.push_back(LogGlobals(k_Globals, k_Scripts, 2.0f));
	// [shortcut] the creature put on its side of the fighting ground again, as the player would lead it back
	twice.push_back(PutCreature(k_CreatureFightSide));
	// the later times' challenge: three seconds after the creature is placed, Sleg's single line
	twice.push_back(WaitText(5428));
	twice.push_back(LogGlobals(k_Globals, k_Scripts, 2.0f));
	FightToTheStone(twice);
	{
		// The Heartbroken Man ended first, then the Defending Ogres to Sleg's defeat: the second scroll his script put up
		// over the lair is removed as Sleg is beaten
		auto commands = HeartbrokenManEnded();
		auto ogres = UpToTheFirstChallenge();
		std::erase_if(ogres, [](const Command& command) {
			return command.kind == Kind::WaitText && command.value == k_BuildingAdviceText;
		});
		commands.insert(commands.end(), ogres.begin(), ogres.end());
		FightToTheStone(commands);
		commands.push_back(LogGlobals("OgreDefeated OgreHighlight", "Land4Nomad Land4Ogre", 1.0f));
		all.push_back({
		    .id = "quest.the_defending_ogres_second_scroll",
		    .name = "Land 4 quest run: the Heartbroken Man ended, then Sleg beaten, his lair's second scroll removed",
		    .facet = Facet::Story,
		    .description = "Played after a quest run's start (quest=SetupLand4/BeginLand4(1)/BuildUpTown&/Land4Ogre&/"
		                   "KeepCreatureAwayFromOgre&/StartLand4Nomad=1/Land4Nomad&/ManExplainsAboutNemesis on Land4.txt). "
		                   "The Heartbroken Man's scroll is pressed and Keiko killed as her walk begins (a shortcut for the "
		                   "player's blows), so his quest ends; then as quest.the_defending_ogres from the man's scroll to "
		                   "Sleg's defeat and the stone's breaking.",
		    .expected = "His quest's end, with Sleg unbeaten, puts a gold scroll up over Sleg's lair (CREATE_HIGHLIGHT(3, "
		                "1682.35, ..., 2841.49) in Land4Nomad, OgreHighlight set); nothing waits for its click. Once Sleg is "
		                "beaten Land4Ogre deletes it before its last scene, and OgreHighlight no longer exists.",
		    .commands = std::move(commands),
		    .onLand = true,
		});
	}
	all.push_back({
	    .id = "quest.the_defending_ogres_twice",
	    .name = "Land 4 quest run: The Defending Ogres, the first challenge left undecided, then Sleg again",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start as quest.the_defending_ogres. As that timeline up to Sleg's first "
	                   "challenge's last line; then puts the creature by the neutral Norse village, far from the fighting "
	                   "ground, waits for "
	                   "the end scene of a challenge left without a decision, puts the creature back on its side, lets "
	                   "Sleg's later challenge play and wins the fight as that timeline does.",
	    .expected = "With no fight in its 45 seconds the end scene plays without a death (Sleg laughs, the creature is "
	                "put by the temple); placed again, the creature hears Sleg's single line 'My name is Sleg and I am "
	                "undefeated.' (5428) three seconds after, the camera set above the ground; then the fight and the "
	                "stone's breaking as in quest.the_defending_ogres. Unverified: that neither Sleg nor the creature "
	                "closes the distance within the 45 seconds.",
	    .commands = std::move(twice),
	    .onLand = true,
	});

	// The creature straying too near Sleg before the man's story: the camera kept over the gates, far from the Japanese
	// village and from the lair, and the creature put within 150 of the lair but not near his speaking place, so the
	// watch on the creature raises its flag and the creature is sent back to the road by the village
	std::vector<Command> strays {
	    ClickTexts(),
	    LogGlobals(k_Globals, k_Scripts, 0.0f, 30),
	    // [camera] over the gates, looking north, as quest.the_defending_ogres
	    CameraOn(k_Gates, 40.0f, 30.0f, 5.0f),
	    WaitText(5293),
	    // [shortcut] the creature put near the lair, as a player would let it wander there
	    PutCreature(k_TooNearSleg),
	    LogGlobals(k_Globals, k_Scripts, 20.0f),
	};
	all.push_back({
	    .id = "quest.the_defending_ogres_creature_strays",
	    .name = "Land 4 quest run: The Defending Ogres, the creature straying near Sleg before the story",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start as quest.the_defending_ogres. The texts that wait for a click are "
	                   "clicked on; the camera is kept over the gates; once the building advice is said, the creature is "
	                   "put 133 from Sleg's lair, 201 from his speaking place, and the land is logged 20 seconds later.",
	    .expected = "The watch on the creature takes it as straying too near Sleg and the exploring watch sends it to the "
	                "road by the home village (within 50 of the retreat spot). Unverified: that the man's story has not "
	                "begun by then, which would end the watch.",
	    .commands = std::move(strays),
	    .onLand = true,
	});

	// The same start through the real input path (tools/checks/realinput/defending_ogres_explore.txt, replayed through
	// tools/checks/real_input_tap.sh): the timeline only clicks the texts, puts the camera over the gates looking a
	// quarter turn right of the Japanese village, far outside the 150 of it that counts as exploring, and logs the
	// chapter; the replayed keys alone fly the camera to the village before the man has come
	all.push_back({
	    .id = "realinput.the_defending_ogres_explore",
	    .name = "Land 4 real input: The Defending Ogres, the player exploring too early",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start, as quest.the_defending_ogres. The texts that wait for a click "
	                   "are clicked on. The camera is put over the gates, looking a quarter turn right of the "
	                   "Japanese village; the camera's flight to the village is the replayed keys'. The timeline "
	                   "then waits for the man's story to end.",
	    .expected = "Once the camera comes within 150 of the Japanese village the player has explored too early: no "
	                "scroll is put up, and the man's story starts at once with a fade to black, the man praying once "
	                "more before he stands, and every line of his story in order.",
	    .commands =
	        {
	            ClickTexts(),
	            LogGlobals(k_Globals, k_Scripts, 0.0f, 5),
	            // [camera] over the gates, looking a quarter turn right of the Japanese village
	            {.kind = Kind::CameraTo,
	             .delaySeconds = 1.0f,
	             .eye = {k_Gates.x, 40.0f, k_Gates.y - 30.0f},
	             .look = {k_QuarterRightOfTheVillage.x, 5.0f, k_QuarterRightOfTheVillage.y}},
	            WaitTask("ManExplainsAboutNemesis", TaskWait::Finished),
	            LogGlobals(k_Globals, k_Scripts, 1.0f),
	        },
	    .onLand = true,
	});
}
