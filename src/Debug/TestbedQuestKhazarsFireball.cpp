/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// Khazar's Fireball Challenge as a quest run on the game's own Land 2 (docs/wiki/project/scenarios.md, "Playing a
// timeline on a land"): the land entry's quest= starts the land's setup and then the Miracle Challenge scroll Khazar
// leaves by the worship site once the worship lesson is over, at the spot the lesson gives it. The timeline drives it
// as a player would: the scroll is pressed on with the hand, the tour is let play, the scroll on the target huts is
// pressed on, the intro and the fireball hand demo are let play, and each of the three fireball globes is tapped into
// the hand and thrown at the middle hut. The points are map coordinates, taken from the places the
// challenge's, the worship lesson's and the hand demos' scripts name; none has yet been seen in a running game.

#include <cstddef>
#include <cstdint>

#include <array>
#include <string_view>
#include <utility>
#include <vector>

#include "TestbedLand2Quests.h"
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
/// How near a globe's own landing spot the tap looks for it: the three lie about 3.5 apart, and the nearest is taken
constexpr float k_GlobePickRadius = 3.0f;

/// The Miracle Challenge scroll's spot, where the worship lesson's end flies Khazar's hand and starts the scroll; the
/// challenge raises the scroll 6 above it
constexpr glm::vec2 k_MiracleScroll {3334.112f, 3165.987f};
constexpr float k_MiracleScrollHeight = 6.0f;
/// The middle target hut, where the fireball challenge's scroll is made
constexpr glm::vec2 k_HutScroll {3428.18f, 2975.42f};
/// The three fireball globes, by the spots the challenge watches them at once they have settled (the second and third
/// roll about 4 from where they are made, as the land's heights read them since 2026-12-05); each is a one-shot
/// spell on the land, which the testbed's pick finds as a mobile object
constexpr ThingNear k_Globe1 {
    .type = script::ObjectType::MobileObject, .point = {3246.5798f, 3165.6497f}, .radius = k_GlobePickRadius};
constexpr ThingNear k_Globe2 {
    .type = script::ObjectType::MobileObject, .point = {3241.2412f, 3160.327f}, .radius = k_GlobePickRadius};
constexpr ThingNear k_Globe3 {
    .type = script::ObjectType::MobileObject, .point = {3251.377f, 3170.4478f}, .radius = k_GlobePickRadius};
/// Each globe is thrown at the middle hut through the hand's own throw: its run-up's speed is worked out for a flight
/// under the physics' gravity, while a fireball flies by its own rules, so where it lands is unverified
constexpr glm::vec2 k_ThrowTarget = k_HutScroll;
/// Seconds left for each fireball to fly before the next globe is tapped
constexpr float k_FlightSeconds = 4.0f;
/// A spot about 28 from the globes, on the side away from the village, where globes thrown only to be used up land
constexpr glm::vec2 k_AwayTarget {3226.58f, 3185.65f};

/// The globals and scripts the chapter is read by
constexpr std::string_view k_Globals = "KhazarInScript KhazarGone LandNumber";
constexpr std::string_view k_Scripts = "MiracleChallenges FireBallChallenge PhysicalShieldChallenge "
                                       "CheckForKhazarChallengeHighlightNotify Fireball";

/// The wait for a task of a script: running, by default, or none running after one was
Command WaitTask(std::string_view script, TaskWait wait = TaskWait::Running)
{
	return {.kind = Kind::WaitTask, .waitUntilFree = true, .value = static_cast<size_t>(wait), .script = script};
}

/// The wait for a text to have been shown and read
/// A text shown and said to its end, as the scripts' own wait until read takes it: a press made while a tip is still
/// being said lands in its dialogue
Command WaitText(uint32_t text)
{
	return {.kind = Kind::WaitText, .waitUntilFree = true, .value = text, .read = true, .voice = true};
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

/// How long the Action button is held on a globe for a tap: a thing at rest is taken up by the hand once a short hold
/// ends (about 130 ms in), so only a button let go a frame or so after its press taps the globe into a seed
constexpr float k_TapSeconds = 0.02f;

/// A fireball globe tapped into the hand, then thrown: the pointer on the globe and the Action button clicked once the
/// hand is over it, which puts its fire seed in the hand; then, from where the globe was, the button held, the hand
/// moved towards the hut and the button let go as it moves, as the hand demo shows a fireball thrown
void TapAndThrow(std::vector<Command>& commands, const ThingNear& globe, float delay = 1.0f, glm::vec2 target = k_ThrowTarget)
{
	commands.push_back({.kind = Kind::PointerTo, .delaySeconds = delay, .thing = globe});
	commands.push_back(
	    {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = k_ActionButton, .thing = globe});
	commands.push_back({.kind = Kind::PointerRelease, .delaySeconds = k_TapSeconds, .value = k_ActionButton});
	commands.push_back({.kind = Kind::HandThrowAt, .delaySeconds = 1.0f, .point = target});
}

/// The huts are picked within this of where the challenge finds them: within 5 a run found no first hut (2026-12-04);
/// the huts are 16 or more apart
constexpr float k_HutPickRadius = 8.0f;
/// The three target huts, where the challenge finds them
constexpr std::array<ThingNear, 3> k_Huts {{
    {.type = script::ObjectType::Abode, .point = {3456.36f, 2957.6f}, .radius = k_HutPickRadius},
    {.type = script::ObjectType::Abode, .point = {3428.18f, 2975.42f}, .radius = k_HutPickRadius},
    {.type = script::ObjectType::Abode, .point = {3418.64f, 2962.4297f}, .radius = k_HutPickRadius},
}};
/// The challenge's number in the player's log
constexpr size_t k_Challenge = 69;
/// The log entry's reminder, the same at every stage of the challenge
constexpr uint32_t k_ReminderLine = 2502;
/// How long after the reward the huts are read again
constexpr float k_HutsWatchedSeconds = 240.0f;

/// The Miracle Challenge scroll pressed on and the tour let play to its end, the film over
void TourPlayed(std::vector<Command>& commands)
{
	commands.push_back(CameraOn(k_MiracleScroll, 25.0f, 30.0f, k_MiracleScrollHeight));
	PressScroll(commands, k_MiracleScroll);
	commands.push_back(WaitText(4488));
	commands.push_back(WaitTask("MiracleChallenges", TaskWait::NotRunning));
}

/// The hut's scroll pressed on and the intro let play to the good advisor's tap tip
void IntroPlayed(std::vector<Command>& commands)
{
	commands.push_back(CameraOn(k_HutScroll, 25.0f, 30.0f, 3.0f));
	PressScroll(commands, k_HutScroll);
	commands.push_back(WaitText(4531));
	commands.push_back(WaitText(4546));
	commands.push_back(WaitText(5126));
	commands.push_back(WaitText(4532));
	// Khazar is busy while the challenge runs
	commands.push_back(LogGlobals(k_Globals, k_Scripts, 1.0f));
}

/// A hut hurt by a script's health below its full, as a fireball's hit leaves it
Command HutHit(size_t hut, float delay = 1.0f)
{
	return {.kind = Kind::ScriptSetHealth, .delaySeconds = delay, .amount = 0.5f, .thing = k_Huts.at(hut)};
}

/// The three globes tapped and thrown, each given its flight
void ThrowTheGlobes(std::vector<Command>& commands, glm::vec2 target = k_ThrowTarget)
{
	TapAndThrow(commands, k_Globe1, 1.0f, target);
	commands.push_back(LogGlobals(k_Globals, k_Scripts, k_FlightSeconds));
	TapAndThrow(commands, k_Globe2, 1.0f, target);
	commands.push_back(LogGlobals(k_Globals, k_Scripts, k_FlightSeconds));
	TapAndThrow(commands, k_Globe3, 1.0f, target);
}

/// The round's result and the reward, then the log entry tapped in the temple's log, which says its reminder
void ResultAndReminder(std::vector<Command>& commands)
{
	commands.push_back(WaitText(4537));
	commands.push_back(WaitText(6921));
	// the challenge ends in the turn its last line is read, often before this wait first looks, so the wait is for it
	// not running rather than for its end being seen
	commands.push_back(WaitTask("FireBallChallenge", TaskWait::NotRunning));
	commands.push_back(LogGlobals(k_Globals, k_Scripts, 2.0f));
	// [shortcut] the challenge's entry tapped in the temple's challenge log, without going in and out of the temple
	commands.push_back({.kind = Kind::ReplayChallenge, .delaySeconds = 1.0f, .value = k_Challenge});
	commands.push_back(WaitText(2502));
	commands.push_back(LogGlobals(k_Globals, k_Scripts, 1.0f));
}

/// Khazar gone before the scroll is clicked: the quest run's start sets the death's flag (KhazarGone=1), and the
/// notifier gives up on the scroll at once
std::vector<Command> KhazarDeadBefore()
{
	// the scripts may be over within a turn, so the end check is made after fixed times rather than on a wait for them
	return {ClickTexts(), LogGlobals(k_Globals, k_Scripts, 5.0f), LogGlobals(k_Globals, k_Scripts, 10.0f)};
}

/// Khazar gone after the tour, before either hut's scroll is clicked
std::vector<Command> KhazarDeadAfterTour()
{
	std::vector<Command> commands {ClickTexts(), WaitTask("CheckForKhazarChallengeHighlightNotify")};
	TourPlayed(commands);
	// [shortcut] Khazar killed, as the death's script sets the flag
	commands.push_back({.kind = Kind::SetGlobal, .delaySeconds = 2.0f, .amount = 1.0f, .global = "KhazarGone"});
	commands.push_back(WaitTask("FireBallChallenge", TaskWait::NotRunning));
	commands.push_back(WaitTask("PhysicalShieldChallenge", TaskWait::NotRunning));
	commands.push_back(LogGlobals(k_Globals, k_Scripts, 2.0f));
	return commands;
}

/// Two huts hit and the globes thrown away from the village
std::vector<Command> TwoHits()
{
	std::vector<Command> commands {ClickTexts(), WaitTask("CheckForKhazarChallengeHighlightNotify")};
	TourPlayed(commands);
	IntroPlayed(commands);
	// a seed given to the hand as a bubble's is not the fire miracle the first wait looks for, so the
	// wait is ended by the globes' seeds being used up
	// [shortcut] two huts hit, as two fireballs' hits leave them: where a thrown fireball lands is unverified
	commands.push_back(HutHit(0));
	commands.push_back(HutHit(1, 0.5f));
	// [real] the globes tapped and thrown away from the huts, so the round counts the two hits only
	ThrowTheGlobes(commands, k_AwayTarget);
	commands.push_back(WaitText(4538));
	ResultAndReminder(commands);
	return commands;
}

/// One hut hit, the globes thrown
std::vector<Command> OneHit()
{
	std::vector<Command> commands {ClickTexts(), WaitTask("CheckForKhazarChallengeHighlightNotify")};
	TourPlayed(commands);
	IntroPlayed(commands);
	// [shortcut] one hut hit, as a fireball's hit leaves it
	commands.push_back(HutHit(2));
	ThrowTheGlobes(commands);
	commands.push_back(WaitText(4539));
	ResultAndReminder(commands);
	return commands;
}

/// All three huts hit: the round ends at once
std::vector<Command> ThreeHits()
{
	std::vector<Command> commands {ClickTexts(), WaitTask("CheckForKhazarChallengeHighlightNotify")};
	TourPlayed(commands);
	IntroPlayed(commands);
	// the challenge's first wait ends once a fire miracle is held or every globe's seed is gone; a seed given to the
	// hand as a bubble's is not the fire miracle it looks for, so the three globes are tapped and thrown away from the
	// village, and the round that follows reads the huts
	// [real] each globe tapped into the hand and thrown away from the huts
	TapAndThrow(commands, k_Globe1, 1.0f, k_AwayTarget);
	commands.push_back(LogGlobals(k_Globals, k_Scripts, k_FlightSeconds));
	TapAndThrow(commands, k_Globe2, 1.0f, k_AwayTarget);
	commands.push_back(LogGlobals(k_Globals, k_Scripts, k_FlightSeconds));
	TapAndThrow(commands, k_Globe3, 1.0f, k_AwayTarget);
	commands.push_back(LogGlobals(k_Globals, k_Scripts, k_FlightSeconds));
	// [shortcut] the three huts hit, as three fireballs' hits leave them
	commands.push_back(HutHit(0));
	commands.push_back(HutHit(1, 0.2f));
	commands.push_back(HutHit(2, 0.2f));
	commands.push_back(WaitText(4536));
	ResultAndReminder(commands);
	return commands;
}

/// Lethys's home town on Land 2 (the land script's town 5), where the land's control script reads its owner
constexpr glm::vec2 k_LethysHomeTown {1333.36f, 3379.9f};
/// The globals and scripts the held-back death is read by
constexpr std::string_view k_DeathScripts = "FireBallChallenge KillKhazarMain";

/// On a natural Land 2 save, the land's control script running: the challenge taken up (Khazar busy), Lethys's home town
/// won so that the control script would start Khazar's death, a few minutes watched, then the challenge finished
std::vector<Command> KhazarDeathHeldBack()
{
	// with the land's control script started, the land's arrival film runs first: its end is waited for, the wide screen
	// let go, before the scroll is pressed
	std::vector<Command> commands {ClickTexts(),
	                               WaitTask("CheckForKhazarChallengeHighlightNotify"),
	                               WaitTask("EnterLand2", TaskWait::Finished),
	                               {.kind = Kind::WaitNoWideScreen, .delaySeconds = 2.0f, .waitUntilFree = true}};
	TourPlayed(commands);
	IntroPlayed(commands);
	// [shortcut] Lethys's home town won by belief, as a player's winning it leaves it: the control script now counts a
	// reason to kill Khazar, and holds it back while he is busy with the challenge
	commands.push_back({.kind = Kind::TownGainsBelief,
	                    .player = PlayerNames::PLAYER_ONE,
	                    .delaySeconds = 2.0f,
	                    .amount = 2.0f,
	                    .thing = testbed_land_timeline::ThingNear {
	                        .type = script::ObjectType::Town, .point = k_LethysHomeTown, .radius = 20.0f}});
	commands.push_back(LogGlobals(k_Globals, k_DeathScripts, 30.0f));
	commands.push_back(LogGlobals(k_Globals, k_DeathScripts, 90.0f));
	commands.push_back(LogGlobals(k_Globals, k_DeathScripts, 90.0f));
	// [shortcut] one hut hit, then [real] the globes used up away from the village: the round ends and the challenge
	// with it
	commands.push_back(HutHit(2));
	ThrowTheGlobes(commands, k_AwayTarget);
	commands.push_back(WaitText(4539));
	commands.push_back(WaitText(6921));
	commands.push_back(WaitTask("FireBallChallenge", TaskWait::NotRunning));
	commands.push_back(LogGlobals(k_Globals, k_DeathScripts, 1.0f));
	// the death starts once he is no longer busy
	commands.push_back(WaitTask("KillKhazarMain", TaskWait::Running));
	commands.push_back(LogGlobals(k_Globals, k_DeathScripts, 2.0f));
	return commands;
}

/// The three huts' health read through the script's native, so many seconds after the one before
void ReadHuts(std::vector<Command>& commands, float after)
{
	for (size_t hut = 0; hut < k_Huts.size(); ++hut)
	{
		commands.push_back({.kind = Kind::ScriptHealth, .delaySeconds = hut == 0 ? after : 0.1f, .thing = k_Huts.at(hut)});
	}
}

/// As ThreeHits, then the huts read just after the reward and again some minutes on
/// Where Khazar's fireball is thrown from, how high above the land, the place it is aimed at and its velocity: 30 in front
/// of the hand demo's camera, which the intro leaves looking down over the globes towards the huts, flying slowly across
/// its view so the hand can reach it
constexpr glm::vec3 k_RivalBallFrom {3240.0f, 20.0f, 3172.0f};
constexpr glm::vec2 k_RivalBallAt {3262.0f, 3150.0f};
constexpr glm::vec3 k_RivalBallVelocity {6.0f, 2.0f, -6.0f};
/// The advisor's line for a fire miracle held that no globe made
constexpr uint32_t k_HeldFireLine = 4534;

/// From the natural save at the Miracle Challenge's scroll: the tour and the hut's intro played, then, while the challenge
/// waits for a fire miracle in the hand, Khazar's fireball thrown across the view and caught by the hand
std::vector<Command> RivalFireballCaught()
{
	std::vector<Command> commands {ClickTexts(), WaitTask("CheckForKhazarChallengeHighlightNotify")};
	TourPlayed(commands);
	IntroPlayed(commands);
	// [shortcut] Khazar's fireball, as his hand throws one at the player's land
	commands.push_back({.kind = Kind::ThrowMiracle,
	                    .player = PlayerNames::PLAYER_TWO,
	                    .delaySeconds = 2.0f,
	                    .point = k_RivalBallAt,
	                    .value = static_cast<size_t>(MagicType::Fireball),
	                    .eye = k_RivalBallFrom,
	                    .look = k_RivalBallVelocity});
	// the empty hand clicks on the ball in flight: another player's is caught, a fire seed in the hand
	commands.push_back({.kind = Kind::HandTakeFireBall, .delaySeconds = 0.6f});
	commands.push_back(WaitText(k_HeldFireLine));
	commands.push_back(LogGlobals(k_Globals, k_Scripts, 2.0f));
	return commands;
}

std::vector<Command> HutsStayDamaged()
{
	auto commands = ThreeHits();
	ReadHuts(commands, 2.0f);
	ReadHuts(commands, k_HutsWatchedSeconds);
	return commands;
}
} // namespace

void testbed_scenarios::AddQuestKhazarsFireballScenarios(std::vector<Scenario>& all)
{
	std::vector<Command> commands {
	    ClickTexts(),
	    // the scroll's notifier runs once the challenge has made the scroll
	    WaitTask("CheckForKhazarChallengeHighlightNotify"),
	    LogGlobals(k_Globals, k_Scripts, 0.0f, 30),
	    // [camera] the scroll, raised over its spot
	    CameraOn(k_MiracleScroll, 25.0f, 30.0f, k_MiracleScrollHeight),
	};
	// [real] the Miracle Challenge scroll pressed on (the notifier's click test, in the land's setup)
	PressScroll(commands, k_MiracleScroll);
	// the tour: both challenges are started and Khazar shows their places; its last line (4488), then the film's end and
	// Khazar's release
	commands.push_back(WaitText(4488));
	commands.push_back(WaitTask("MiracleChallenges", TaskWait::NotRunning));
	// [camera] the middle hut, the fireball challenge's scroll on it
	commands.push_back(CameraOn(k_HutScroll, 25.0f, 30.0f, 3.0f));
	// [real] the hut's scroll pressed on (the same notifier's click test)
	PressScroll(commands, k_HutScroll);
	// the intro: Khazar's lines on the huts (4531) and the globes (4546), then the fireball hand demo's lines (5123 to
	// 5126); the film ends and the good advisor's tip is said at once (4532). The camera is left where the demo put it,
	// behind the globes looking out to the huts
	commands.push_back(WaitText(4531));
	commands.push_back(WaitText(4546));
	commands.push_back(WaitText(5126));
	commands.push_back(WaitText(4532));
	// [real] the hut's scroll pressed on again from where the demo left the camera, which looks out to the huts: the log
	// entry the intro recorded at 0 speaks its reminder through the advisor who owns the line
	land2_quests::ReplayReminder(commands, k_HutScroll, k_ReminderLine);
	// [real] the three globes tapped and thrown one at a time: a hand holding a seed takes no other. The first wait ends only
	// once all three globes are gone: a seed tapped from a globe is not the plain fire seed it looks for
	TapAndThrow(commands, k_Globe1);
	commands.push_back(LogGlobals(k_Globals, k_Scripts, k_FlightSeconds));
	TapAndThrow(commands, k_Globe2);
	commands.push_back(LogGlobals(k_Globals, k_Scripts, k_FlightSeconds));
	TapAndThrow(commands, k_Globe3);
	// the round is counted once the globes are gone and the hand is empty, 7 seconds on. A hit shows the huts and ends
	// on the fire-spreads line (4537), then the reward's dialogue ends on the evil advisor's line (6921). After a miss
	// (4540) new globes come instead, which this chapter does not
	// throw: the run then stops at this wait, which the round's log shows
	commands.push_back(WaitText(4537));
	commands.push_back(WaitText(6921));
	// the challenge ends in the turn its last line is read, often before this wait first looks, so the wait is for it
	// not running rather than for its end being seen
	commands.push_back(WaitTask("FireBallChallenge", TaskWait::NotRunning));
	commands.push_back(LogGlobals(k_Globals, k_Scripts, 2.0f));

	all.push_back({
	    .id = "quest.khazars_fireball_challenge",
	    .name = "Land 2 quest run: Khazar's Fireball Challenge",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start (quest=SetupLand2/MiracleChallenges(marker@3334.112;76.487;"
	                   "3165.987) on Land2.txt). The texts that wait for a click are clicked on. It presses on the "
	                   "Miracle Challenge scroll with the hand, lets Khazar's tour play, presses on the scroll on the "
	                   "middle target hut, lets the intro and the fireball hand demo play, presses on the hut's scroll "
	                   "again for its reminder, then taps each of the three "
	                   "fireball globes into the hand and throws it at the middle hut.",
	    .expected = "The tour starts both challenges and shows their places; the hut's scroll starts the intro: the "
	                "huts mended, the log at 0, three globes, the hand demo and the tap tip; the second press says the "
	                "reminder 2502 through the good advisor. A hut hit by a fireball "
	                "ends the round with the evil advisor's result and the fire-spreads line, then the Fireball miracle "
	                "is given to the home town, Khazar's three lines and the evil advisor's, and FireBallChallenge "
	                "finishes; the end check logs KhazarInScript=0. Unverified: that the throw reaches the huts "
	                "(a miss leaves the run at the wait for 4537, with new globes laid out), that the hand reaches the "
	                "scrolls (the hut's lies inside the anti-influence ring round the first hut), and that the hand "
	                "demo leaves the hand empty.",
	    .commands = std::move(commands),
	    .onLand = true,
	});
	// The same chapter for the real input path (tools/checks/realinput/khazars_fireball_throw.txt, replayed through
	// tools/checks/real_input_tap.sh): no pointer commands, so the replayed mouse alone drives the hand. The timeline
	// clicks the texts, places the camera on each scroll as the pointer chapter does and waits for the texts; the scrolls
	// are pressed, the globes tapped and the fireballs thrown by the recording, from the camera the hand demo leaves
	std::vector<Command> realThrow {
	    ClickTexts(),
	    WaitTask("CheckForKhazarChallengeHighlightNotify"),
	    LogGlobals(k_Globals, k_Scripts, 0.0f, 30),
	    // [camera] the scroll, raised over its spot
	    CameraOn(k_MiracleScroll, 25.0f, 30.0f, k_MiracleScrollHeight),
	    WaitText(4488),
	    WaitTask("MiracleChallenges", TaskWait::NotRunning),
	    // [camera] the middle hut, the fireball challenge's scroll on it
	    CameraOn(k_HutScroll, 25.0f, 30.0f, 3.0f),
	    WaitText(4531),
	    WaitText(4546),
	    WaitText(5126),
	    WaitText(4532),
	    LogGlobals(k_Globals, k_Scripts, 1.0f),
	    // a hit shows the huts and ends on the fire-spreads line, then the reward's dialogue
	    WaitText(4537),
	    WaitText(6921),
	    // the challenge ends in the turn the line is read: not running, not its end seen
	    WaitTask("FireBallChallenge", TaskWait::NotRunning),
	    LogGlobals(k_Globals, k_Scripts, 2.0f),
	};
	all.push_back({
	    .id = "quest.khazars_fireball_challenge_real_throw",
	    .name = "Land 2 quest run: Khazar's Fireball Challenge, played by hand",
	    .facet = Facet::Story,
	    .description = "Played after quest.khazars_fireball_challenge's quest run start, with the player's mouse from a "
	                   "recording. The timeline clicks the texts and only places the camera: on the Miracle Challenge "
	                   "scroll, then on the middle target hut's scroll once the tour is over; the camera the fireball "
	                   "hand demo leaves, behind the globes looking out to the huts, is kept for the throws.",
	    .expected = "The recorded presses start the tour and the intro; each globe tapped puts a fire seed in the hand, "
	                "and the seed pressed, moved towards the huts and let go is cast as a thrown fireball. The round "
	                "counts the huts the fireballs leave below full health.",
	    .commands = std::move(realThrow),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.khazars_fireball_challenge_khazar_dead",
	    .name = "Land 2 quest run: Khazar's challenges, Khazar dead before the scroll",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start that marks Khazar dead before the challenges' scroll is made "
	                   "(quest=SetupLand2/KhazarGone=1/MiracleChallenges(marker@3334.112;76.487;3165.987) on Land2.txt), "
	                   "as his death leaves the flag. It waits for the scroll's notifier and the challenges' script.",
	    .expected = "The notifier gives up at once and the scroll is made active; neither challenge is started, and "
	                "MiracleChallenges ends with no tour: the end check logs KhazarGone=1 and FireBallChallenge and "
	                "PhysicalShieldChallenge not running.",
	    .commands = KhazarDeadBefore(),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.khazars_fireball_challenge_khazar_dead_after_tour",
	    .name = "Land 2 quest run: Khazar's challenges, Khazar dead after the tour",
	    .facet = Facet::Story,
	    .description = "Played as quest.khazars_fireball_challenge's start: the Miracle Challenge scroll pressed on with "
	                   "the hand and the tour let play; then Khazar's death flag set by a script (KhazarGone=1), "
	                   "standing in for his death, before either hut's scroll is clicked.",
	    .expected = "Both huts' notifiers give up and make their scrolls active; neither challenge goes on: no intro, "
	                "no globes, no snapshot, and both challenge scripts end.",
	    .commands = KhazarDeadAfterTour(),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.khazars_fireball_challenge_two_hits",
	    .name = "Land 2 quest run: Khazar's Fireball Challenge, two huts hit",
	    .facet = Facet::Story,
	    .description = "Played as quest.khazars_fireball_challenge to the tap tip; then two huts hurt by a script's "
	                   "health of 0.5 standing in for fireballs' hits, the three globes tapped and thrown away from the "
	                   "village, and after the reward the challenge's entry replayed from the log.",
	    .expected = "No 4534 (no fire miracle was held); the round counts two huts: 4538 and 4537, the log at 1, the "
	                "Fireball miracle and Khazar's lines to 6921; the replay says the reminder 2502.",
	    .commands = TwoHits(),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.khazars_fireball_khazar_death_held",
	    .name = "Land 2: Khazar's death held back while his Fireball Challenge runs",
	    .facet = Facet::Story,
	    .description = "On Land 2 with the land's control script running (a quest run of LandControl2 and the Miracle "
	                   "Challenge's set-up, after the arrival film): the Miracle "
	                   "Challenge scroll and the hut's scroll pressed and the intro let play, so Khazar is busy; then "
	                   "Lethys's home town won by a belief standing in for the player's win, a few minutes watched, and "
	                   "the challenge finished (one hut hurt by a script's health, the globes used up).",
	    .expected = "While the challenge runs (KhazarInScript=1) the control script does not start KillKhazarMain; once "
	                "the challenge is finished (KhazarInScript=0) it starts it.",
	    .commands = KhazarDeathHeldBack(),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.khazars_fireball_rival_ball_caught",
	    .name = "Land 2: Khazar's Fireball Challenge, a rival's fireball caught in the hand",
	    .facet = Facet::Story,
	    .description = "Played from the natural save land2_miracle_challenge_scroll_1206 (nat_load with NAT_TIMELINE). The "
	                   "texts are clicked on, the Miracle Challenge scroll and the middle hut's scroll pressed, the intro "
	                   "let play to the tap tip; then a fireball of Khazar's (player two) is thrown across the view (a "
	                   "shortcut for his own throw) and the empty hand clicks on it as it flies.",
	    .expected = "The ball is caught, a fire seed in the hand that no globe made, so the challenge's wait for a fire "
	                "miracle in the hand finds it and the evil advisor steps out: \"Now throw it at a hut...\" (4534).",
	    .commands = RivalFireballCaught(),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.khazars_fireball_challenge_one_hit",
	    .name = "Land 2 quest run: Khazar's Fireball Challenge, one hut hit",
	    .facet = Facet::Story,
	    .description = "Played as quest.khazars_fireball_challenge to the tap tip; then the third hut hurt by a "
	                   "script's health of 0.5, standing in for a fireball's hit, the three globes thrown, and the "
	                   "entry replayed from the log.",
	    .expected = "The round counts one hut: 4539 and 4537, the log at 1 and the reward; the replay says 2502.",
	    .commands = OneHit(),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.khazars_fireball_challenge_three_hits",
	    .name = "Land 2 quest run: Khazar's Fireball Challenge, the three huts hit",
	    .facet = Facet::Story,
	    .description = "Played as quest.khazars_fireball_challenge to the tap tip; then the three globes tapped into the "
	                   "hand and thrown away from the village, which uses their seeds up and ends the first wait, then "
	                   "the three huts hurt by a script's health of 0.5, standing in for fireballs' hits, and the entry "
	                   "replayed from the log.",
	    .expected = "No 4534 (no fire miracle was held); the round ends at once with all three huts: 4536 and 4537, the "
	                "log at 1 and the reward; the replay says 2502.",
	    .commands = ThreeHits(),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.khazars_fireball_challenge_huts_stay_damaged",
	    .name = "Land 2 quest run: Khazar's Fireball Challenge, the huts left damaged after it",
	    .facet = Facet::Story,
	    .description = "Played as quest.khazars_fireball_challenge_three_hits; then the three huts' health is read "
	                   "through the script's native two seconds after the reminder and again four minutes later.",
	    .expected = "The huts keep the health the hits left them (0.5) at both reads: nothing mends them after the "
	                "challenge.",
	    .commands = HutsStayDamaged(),
	    .onLand = true,
	});
}
