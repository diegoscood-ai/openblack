/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The story's chapters as land timelines: each is played on the game's own Land 1 through a land entry's timeline=
// (docs/wiki/project/scenarios.md, "Playing a timeline on a land"), drives the chapter as a player would, waits on the
// challenge script's own globals, tasks and texts, and ends by logging the globals that show the chapter is done. The
// points are map coordinates, taken from the places the challenge script names; those not yet seen in a running game
// say so.

#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <SDL_scancode.h>

#include "TestbedLand2Quests.h"
#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
using Kind = Command::Kind;
using testbed_land_timeline::Compare;
using testbed_land_timeline::ThingNear;

/// The waits for a task of a script: running, and none running after one was
constexpr size_t k_Running = 0;
constexpr size_t k_NoneRunning = 1;

Command WaitTask(std::string_view script, size_t wait = k_Running)
{
	return {.kind = Kind::WaitTask, .waitUntilFree = true, .value = wait, .script = script};
}

Command WaitText(uint32_t text, bool read)
{
	return {.kind = Kind::WaitText, .waitUntilFree = true, .value = text, .read = read};
}

Command WaitGlobal(std::string_view global, float value)
{
	return {.kind = Kind::WaitGlobal, .waitUntilFree = true, .amount = value, .global = global, .compare = Compare::Equal};
}

/// Logs the globals and scripts named, some seconds after the command before it
Command LogGlobals(std::string_view globals, std::string_view scripts, float delay = 0.0f)
{
	return {.kind = Kind::LogGlobals, .delaySeconds = delay, .global = globals, .script = scripts};
}

Command ClickTexts()
{
	return {.kind = Kind::ClickTexts, .value = 1};
}

Command KeyDown(SDL_Scancode key, float delay = 0.0f)
{
	return {.kind = Kind::KeyDown, .delaySeconds = delay, .value = static_cast<size_t>(key)};
}

Command KeyUp(SDL_Scancode key, float delay = 0.0f)
{
	return {.kind = Kind::KeyUp, .delaySeconds = delay, .value = static_cast<size_t>(key)};
}

/// The globals the opening's end is read by: the SkipBox's answer as the setup script keeps it, the land, the tiger
/// gate stone the welcome dance is held round, and the later steps of the tutorial, all still to come
constexpr std::string_view k_OpeningGlobals = "IsSkippingToCreatureSelect IsSkippingCreatureGuide IsKeepingOldCreature "
                                              "LandNumber GateKey2 ProtectGateKeysFlag PickupDemoPlayed CitadelBuiltL1";

/// Where the family waits for the player at the hand-over, and the end of the walk the player follows them on: the
/// focuses of the camera file's points the tutorial names for them
constexpr glm::vec2 k_StartPath {1494.03f, 2109.63f};
constexpr glm::vec2 k_EndMarker {1633.72f, 2307.98f};
/// The tutorial ends the follow once the camera is within 50 of the end marker; the camera is let go a little sooner,
/// so that the script's next test finds it in
constexpr float k_FollowLetGo = 45.0f;
/// The father, the mother and the son, the nearest villager to where they wait
constexpr ThingNear k_Family {.type = script::ObjectType::Villager, .point = k_StartPath, .radius = 15.0f};
/// The temple the tutorial builds, and the spot its lessons put the camera at
constexpr glm::vec2 k_Citadel {1915.05f, 2508.89f};
constexpr glm::vec2 k_TemplePos {1867.52f, 2539.12f};
/// The globals the tutorial's end is read by
constexpr std::string_view k_TutorialGlobals = "GateKey2 ProtectGateKeysFlag PickupDemoPlayed CitadelBuiltL1 StopTracking";

/// The tiger gate stone where the welcome dance is held, within the radius the challenge script finds it in (the
/// mobile static of the tiger stone's kind)
constexpr ThingNear k_TigerStone {
    .type = script::ObjectType::MobileStatic, .subtype = 52, .point = {1652.15f, 2322.91f}, .radius = 30.0f};
/// The gold scroll of Choose Your Creature, where the challenge script puts it
constexpr glm::vec2 k_ChooseScroll {1779.63f, 2805.83f};
/// The gate stone plinth: the point the challenge script finds it from (not yet seen in a running game)
constexpr glm::vec2 k_Plinth {1774.5f, 2793.3f};
/// The Lost Brother's places: his house (its scroll), his sister's soap box, and the brother himself at his sick bed
constexpr glm::vec2 k_LostBrotherHouse {1713.83f, 2592.59f};
constexpr glm::vec2 k_SoapBox {1700.36f, 2592.6f};
constexpr ThingNear k_LostBrother {
    .type = script::ObjectType::Villager, .subtype = 52, .point = {1368.27f, 2568.31f}, .radius = 20.0f};
/// The Sculptor's places: his scroll, the sculptor at his work, the quarry's blank rock, and the cow gate stone he
/// carves by him
constexpr glm::vec2 k_SculptorScroll {1760.61f, 2692.3f};
constexpr glm::vec2 k_Sculptor {1768.99f, 2690.71f};
constexpr ThingNear k_QuarryRock {
    .type = script::ObjectType::MobileStatic, .subtype = 50, .point = {1410.94f, 2349.51f}, .radius = 30.0f};
constexpr ThingNear k_CowStone {
    .type = script::ObjectType::MobileStatic, .subtype = 51, .point = {1768.99f, 2690.71f}, .radius = 30.0f};
/// The young ape in the glade beyond the gates, pressed on at the middle of its body as a player aims at it: aimed at
/// its feet, the button was let go of with the pointer at the edge of the ape, over no object, and the choice not made
constexpr ThingNear k_GladeApe {
    .type = script::ObjectType::Creature, .point = {2233.02f, 3152.32f}, .radius = 2.0f, .aimShare = 0.5f};
/// The ape gate stone, by the brother's house
constexpr ThingNear k_ApeStone {
    .type = script::ObjectType::MobileStatic, .subtype = 49, .point = {1713.83f, 2592.59f}, .radius = 20.0f};
/// The globals the tiger stone's end is read by
constexpr std::string_view k_TigerStoneGlobals =
    "GateKey2Present GateKey1Present HighlightGateKey2Active ChooseYourCreatureFinished LostBrotherFinished";
/// The creature's new home in the pen (the first lesson puts it there and makes it its home), and the spot in front
/// of the pen the later lessons walk it to (the second, third and fourth lessons move it there)
constexpr glm::vec2 k_CreatureHome {1896.5f, 2520.06f};
constexpr glm::vec2 k_CreatureSpot {1896.582f, 2526.114f};
/// The player's creature, found about the pen: the nearest creature within 30 of its spot (both points above are
/// within 7 of it)
constexpr ThingNear k_MyCreature {.type = script::ObjectType::Creature, .point = k_CreatureSpot, .radius = 30.0f};
/// The same creature with the hand put at its feet, in front of it, where it takes a gift from the hand rather than the
/// hand going onto its body
constexpr ThingNear k_MyCreatureFeet {
    .type = script::ObjectType::Creature, .point = k_CreatureSpot, .radius = 30.0f, .aimShare = 0.0f};
/// The lessons' gold scroll over the pen (the same point for the second to fourth lessons' scroll and the last
/// lesson's second scroll), raised 6. The did-you-know signs nearest it are 13 and 21 away, outside the pick's 5
constexpr glm::vec2 k_PenScroll {1894.8346f, 2514.7295f};
constexpr ThingNear k_PenScrollPick {.type = script::ObjectType::Highlight, .point = k_PenScroll, .radius = 5.0f};
/// The leash post the trainer points at in the leash lesson (at a height of 34.8624, about 5.4 above the pen's ground
/// at 29.48): the Leash of Learning's post itself, the temple mesh's second special point turned by the temple's angle
constexpr glm::vec2 k_LeashPost {1902.8757f, 2528.1145f};
constexpr float k_LeashPostHeight = 5.4f;
/// The palm tree the leash lessons plant (the one the last lesson ties the creature to), and the trainer's spot by
/// it
constexpr glm::vec2 k_LeashTree {1962.062f, 2523.358f};
constexpr glm::vec2 k_NearTree {1958.873f, 2527.082f};
/// The cow the creature is led to pick up (made again at the same point later in the lesson): an animal of the
/// cow's kind
constexpr glm::vec2 k_CowPoint {1963.887f, 2491.963f};
constexpr ThingNear k_Cow {.type = script::ObjectType::Animal, .subtype = 8, .point = k_CowPoint, .radius = 10.0f};
/// The food given in the eating lesson: a villager of the Norse village by the pen. A testbed choice: the lesson accepts
/// anything held within 50 of the creature and any eating
/// (in the village, away from the trainer, who is a villager too and the script's own)
constexpr ThingNear k_FoodVillager {.type = script::ObjectType::Villager, .point = {1865.61f, 2641.24f}, .radius = 40.0f};
/// The globals the lessons' end is read by
constexpr std::string_view k_LessonGlobals =
    "IsSkippingCreatureGuide ChooseYourCreatureFinished TrainerDeleted CreatureDevInterimReminderFlag LeashTree";
/// The scripts the lessons' end is read by
constexpr std::string_view k_LessonScripts =
    "CreatureDevelopmentSet CreatureDevSeeHome CreatureDevLearnToEat CreatureDevPunishment CreatureDevLeashIntro "
    "CreatureDevLeashAttachToHouse CreatureDevelopmentHighlightNotify CreatureDevelopmentHighlightNotifyTwo "
    "CreatureDevInterimReminder GetRidOfTrainer";

/// The Lost Brother's sister, a villager of her kind at her soap box once the introduction has walked her there; and
/// the brother's house, the abode at the scroll's point
constexpr uint32_t k_SisterSubtype = 49;
constexpr ThingNear k_Sister {
    .type = script::ObjectType::Villager, .subtype = k_SisterSubtype, .point = k_SoapBox, .radius = 5.0f};
constexpr ThingNear k_LostBrotherHouseAbode {.type = script::ObjectType::Abode, .point = k_LostBrotherHouse, .radius = 15.0f};
/// Health above the 0.4 the script gives the brother is his healing; the house below three quarters of its health is
/// the script's break-in
constexpr float k_HealedBrother = 0.6f;
constexpr float k_BrokenHouse = 0.5f;
/// The quest's globals and scripts its branches' ends are read by
constexpr std::string_view k_LostBrotherGlobals = "LostBrotherFinished LostBrotherKeyTaken LostBrotherGoingHome";
constexpr std::string_view k_LostBrotherScripts =
    "LostBrother LostBrotherHealed LostBrotherBreakIn LostBrotherSisterDead LostBrotherDead LostBrotherFoundDeadSister "
    "GiveReward";
/// How long the branch that ends on a timer is watched: the brother's death two minutes after his sister's, and the
/// scenes after it
constexpr float k_TimersSeconds = 480.0f;

/// The Lost Brother's start: the scroll by the house pressed on, then the wait for the introduction to be over, when
/// the script starts its watch for the advisors to spot the brother
void LostBrotherStart(std::vector<Command>& commands)
{
	commands.push_back(ClickTexts());
	commands.push_back(WaitTask("LostBrother"));
	commands.push_back({.kind = Kind::CameraTo,
	                    .delaySeconds = 1.0f,
	                    .eye = {k_LostBrotherHouse.x, 40.0f, k_LostBrotherHouse.y - 60.0f},
	                    .look = {k_LostBrotherHouse.x, 10.0f, k_LostBrotherHouse.y}});
	commands.push_back({.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = k_LostBrotherHouse, .value = 1});
	commands.push_back(
	    {.kind = Kind::PointerPress,
	     .delaySeconds = 0.5f,
	     .waitUntilFree = true,
	     .value = 3,
	     .thing = ThingNear {.type = script::ObjectType::Highlight, .point = k_LostBrotherHouse, .radius = 15.0f}});
	commands.push_back({.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3});
	commands.push_back(WaitTask("LostBrotherAdvisorSpottedHim"));
}

/// [shortcut] The sister killed by her soap box, as the player's blows would kill her
[[nodiscard]] Command KillSister()
{
	return {.kind = Kind::ScriptSetHealth, .delaySeconds = 2.0f, .amount = 0.0f, .thing = k_Sister};
}

/// The camera brought within 20 of a point, as the scripts that follow a dead villager's body wait for
[[nodiscard]] Command CameraClose(glm::vec2 point)
{
	return {.kind = Kind::CameraTo,
	        .delaySeconds = 1.0f,
	        .eye = {point.x, 10.0f, point.y - 8.0f},
	        .look = {point.x, 1.0f, point.y}};
}

/// The camera straight above a point, 25 up, for a hand let go of right over it
[[nodiscard]] Command CameraAbove(glm::vec2 point)
{
	return {.kind = Kind::CameraTo,
	        .delaySeconds = 1.0f,
	        .eye = {point.x, 25.0f, point.y - 0.5f},
	        .look = {point.x, 0.0f, point.y}};
}

/// The hand, holding something, let go of it over a point seen from straight above
void DropAt(std::vector<Command>& commands, glm::vec2 point)
{
	commands.push_back(CameraAbove(point));
	commands.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = point});
	commands.push_back({.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = 3});
	commands.push_back({.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3});
	commands.push_back({.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1});
}

/// The stone taken by the break-in, the brother carried near his house and healed there, so that he walks the last
/// few steps to it and stands; then his sister carried to him: the reunion starts with him standing still
void StandingReunion(std::vector<Command>& commands)
{
	const glm::vec2 besideHouse = k_LostBrotherHouse + glm::vec2(8.0f, 0.0f);
	LostBrotherStart(commands);
	commands.push_back(
	    {.kind = Kind::ScriptSetHealth, .delaySeconds = 2.0f, .amount = k_BrokenHouse, .thing = k_LostBrotherHouseAbode});
	commands.push_back(WaitGlobal("LostBrotherKeyTaken", 1.0f));
	commands.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 20.0f));
	commands.push_back({.kind = Kind::HandTake, .delaySeconds = 5.0f, .thing = k_LostBrother});
	DropAt(commands, besideHouse);
	// [shortcut] the brother's health raised above where it started, as a heal miracle on him would
	commands.push_back(
	    {.kind = Kind::ScriptSetHealth,
	     .delaySeconds = 2.0f,
	     .amount = k_HealedBrother,
	     .thing = ThingNear {
	         .type = script::ObjectType::Villager, .subtype = k_LostBrother.subtype, .point = besideHouse, .radius = 10.0f}});
	commands.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 20.0f));
	commands.push_back({.kind = Kind::HandTake, .delaySeconds = 2.0f, .thing = k_Sister});
	DropAt(commands, k_LostBrotherHouse + glm::vec2(4.0f, -5.0f));
}

/// The Lost Brother's other branches, each after quest.choose_your_creature in the same quest run as
/// quest.the_lost_brother
void AddLostBrotherBranches(std::vector<Scenario>& all)
{
	std::vector<Command> healed;
	LostBrotherStart(healed);
	// [shortcut] the brother's health raised above where it started, as a heal miracle on him would
	healed.push_back({.kind = Kind::ScriptSetHealth, .delaySeconds = 2.0f, .amount = k_HealedBrother, .thing = k_LostBrother});
	healed.push_back(WaitGlobal("LostBrotherKeyTaken", 1.0f));
	healed.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 20.0f));
	all.push_back({
	    .id = "quest.the_lost_brother_healed",
	    .name = "Land 1 quest run: The Lost Brother, the brother healed at his bed",
	    .facet = Facet::Story,
	    .description = "Played after quest.choose_your_creature in the same quest run. It presses on The Lost Brother's "
	                   "scroll by the house, lets its introduction play, then raises the sick brother's health above "
	                   "where it started (a shortcut of a heal miracle on him).",
	    .expected = "The brother sets off home and the healing's scene plays (the record at 70% with alignment +0.5, both "
	                "advisors); the sister, who still has the stone, goes home too and the stone is handed over.",
	    .commands = std::move(healed),
	    .onLand = true,
	});

	// The brother and sister let go by their script at the house after the reunion (HeadingHome's release; the healed
	// branch alone never lets the brother go, the quest's end deletes him), then made old: only now that no script
	// holds them does a villager's periodic look at the old reach them
	std::vector<Command> oldAge;
	StandingReunion(oldAge);
	oldAge.push_back(WaitTask("HeadingHome"));
	oldAge.push_back(WaitTask("HeadingHome", k_NoneRunning));
	// [shortcut] their years run out at once, as a long game's would: past any villager's oldest
	constexpr float k_PastTheOldest = 200.0f;
	constexpr ThingNear k_BrotherAtHome {
	    .type = script::ObjectType::Villager, .subtype = k_LostBrother.subtype, .point = k_LostBrotherHouse, .radius = 20.0f};
	constexpr ThingNear k_SisterAtHome {
	    .type = script::ObjectType::Villager, .subtype = k_SisterSubtype, .point = k_LostBrotherHouse, .radius = 20.0f};
	oldAge.push_back({.kind = Kind::ScriptSetAge, .delaySeconds = 1.0f, .amount = k_PastTheOldest, .thing = k_BrotherAtHome});
	oldAge.push_back({.kind = Kind::ScriptSetAge, .delaySeconds = 0.5f, .amount = k_PastTheOldest, .thing = k_SisterAtHome});
	oldAge.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 150.0f));
	all.push_back({
	    .id = "quest.the_lost_brother_old_age_released",
	    .name = "Land 1 quest run: The Lost Brother, the reunited brother and sister made old once their script has let "
	            "them go",
	    .facet = Facet::Story,
	    .description = "As quest.the_lost_brother_standing_reunion up to the sister set down by her brother; once "
	                   "HeadingHome has let both go at the house, makes each 200 years old by a script's SET_PROPERTY of "
	                   "the age, past any villager's oldest, and waits 150 seconds.",
	    .expected = "No script holds them any more (the quest's own script waits on the stone by the house), so a "
	                "villager's periodic checks reach them and the old age check has them die of old age within its 800 "
	                "turns (with OPENBLACK_VILLAGER_TRACE=1 the log says the old age check's \"-> die\"); held by a quest, "
	                "as in the earlier hermit run, a villager never has the check.",
	    .commands = std::move(oldAge),
	    .onLand = true,
	});

	std::vector<Command> breakIn;
	LostBrotherStart(breakIn);
	// [shortcut] the house brought below three quarters of its health, as the player's blows would
	breakIn.push_back(
	    {.kind = Kind::ScriptSetHealth, .delaySeconds = 2.0f, .amount = k_BrokenHouse, .thing = k_LostBrotherHouseAbode});
	breakIn.push_back(WaitGlobal("LostBrotherKeyTaken", 1.0f));
	breakIn.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 20.0f));
	all.push_back({
	    .id = "quest.the_lost_brother_break_in",
	    .name = "Land 1 quest run: The Lost Brother, the house broken into",
	    .facet = Facet::Story,
	    .description = "Played after quest.choose_your_creature in the same quest run. It presses on The Lost Brother's "
	                   "scroll by the house, lets its introduction play, then brings the house below three quarters of "
	                   "its health (a shortcut of the player's blows).",
	    .expected = "The break-in's scene: the sister faces the camera and waves, the stone is handed over at half "
	                "success with alignment -0.3, and her second line follows.",
	    .commands = std::move(breakIn),
	    .onLand = true,
	});

	std::vector<Command> sisterDead;
	LostBrotherStart(sisterDead);
	sisterDead.push_back(CameraClose(k_SoapBox));
	sisterDead.push_back(KillSister());
	sisterDead.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 15.0f));
	// the brother at his bed, where his body is followed once the two minutes have killed him
	sisterDead.push_back(CameraClose(k_LostBrother.point));
	sisterDead.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, k_TimersSeconds));
	all.push_back({
	    .id = "quest.the_lost_brother_sister_dead",
	    .name = "Land 1 quest run: The Lost Brother, the sister killed and the brother left to die",
	    .facet = Facet::Story,
	    .description = "Played after quest.choose_your_creature in the same quest run. It presses on The Lost Brother's "
	                   "scroll by the house, lets its introduction play, brings the camera to the sister at her soap "
	                   "box and kills her (a shortcut of the player's blows), then brings the camera to the brother at "
	                   "his bed and waits.",
	    .expected = "The sister's death is followed (the record at 50% with alignment -0.4, the evil advisor) and the "
	                "reminder is to wreck the house for the stone; two minutes later the brother dies and his body is "
	                "followed.",
	    .commands = std::move(sisterDead),
	    .onLand = true,
	});

	std::vector<Command> foundSister;
	LostBrotherStart(foundSister);
	foundSister.push_back(CameraClose(k_SoapBox));
	foundSister.push_back(KillSister());
	// her death's scene, which leaves the stone in the house
	foundSister.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 15.0f));
	// the living brother carried from his bed and laid by his sister's body
	foundSister.push_back({.kind = Kind::HandTake, .delaySeconds = 5.0f, .thing = k_LostBrother});
	foundSister.push_back(CameraClose(k_SoapBox));
	foundSister.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_SoapBox + glm::vec2(3.0f, 0.0f)});
	foundSister.push_back({.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = 3});
	foundSister.push_back({.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3});
	foundSister.push_back({.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1});
	foundSister.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 120.0f));
	all.push_back({
	    .id = "quest.the_lost_brother_found_dead_sister",
	    .name = "Land 1 quest run: The Lost Brother, the brother brought to his dead sister",
	    .facet = Facet::Story,
	    .description = "Played after quest.choose_your_creature in the same quest run. It presses on The Lost Brother's "
	                   "scroll by the house, lets its introduction play, kills the sister at her soap box (a shortcut "
	                   "of the player's blows), then takes the sick brother from his bed into the hand and lays him by "
	                   "her body.",
	    .expected = "The sister's death is followed; the brother by her body says \"My "
	                "Sister? Dead? How?\" and the lines after it, and dies.",
	    .commands = std::move(foundSister),
	    .onLand = true,
	});

	// the stone already taken by the break-in, then the brother healed: the reunion closes the record
	std::vector<Command> breakInHealed;
	LostBrotherStart(breakInHealed);
	breakInHealed.push_back(
	    {.kind = Kind::ScriptSetHealth, .delaySeconds = 2.0f, .amount = k_BrokenHouse, .thing = k_LostBrotherHouseAbode});
	breakInHealed.push_back(WaitGlobal("LostBrotherKeyTaken", 1.0f));
	breakInHealed.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 20.0f));
	// [shortcut] the brother's health raised above where it started, as a heal miracle on him would
	breakInHealed.push_back(
	    {.kind = Kind::ScriptSetHealth, .delaySeconds = 2.0f, .amount = k_HealedBrother, .thing = k_LostBrother});
	breakInHealed.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 120.0f));
	all.push_back({
	    .id = "quest.the_lost_brother_break_in_healed",
	    .name = "Land 1 quest run: The Lost Brother, the house broken into, then the brother healed",
	    .facet = Facet::Story,
	    .description = "As quest.the_lost_brother_break_in up to the stone handed over; then raises the brother's health "
	                   "above where it started (a shortcut of a heal miracle on him) and watches the reunion.",
	    .expected = "The break-in's scene and the stone at half success with alignment -0.3; the brother healed then walks "
	                "home and the reunion closes the record. Unverified: that the record's last update keeps -0.3.",
	    .commands = std::move(breakInHealed),
	    .onLand = true,
	});

	// [shortcut] the brother killed at his bed with his sister alive and holding the stone, then his body taken out of
	// the game by a script's delete
	std::vector<Command> bodyGone;
	LostBrotherStart(bodyGone);
	bodyGone.push_back(CameraClose(k_LostBrother.point));
	bodyGone.push_back({.kind = Kind::ScriptSetHealth, .delaySeconds = 2.0f, .amount = 0.0f, .thing = k_LostBrother});
	bodyGone.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 15.0f));
	bodyGone.push_back({.kind = Kind::ScriptDelete, .delaySeconds = 2.0f, .thing = k_LostBrother});
	bodyGone.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 30.0f));
	all.push_back({
	    .id = "quest.the_lost_brother_body_gone",
	    .name = "Land 1 quest run: The Lost Brother, the brother killed and his body gone, the stone still hers",
	    .facet = Facet::Story,
	    .description = "Played after quest.choose_your_creature in the same quest run. It presses on the scroll, lets the "
	                   "introduction play, kills the brother at his bed (a shortcut of the player's blows), then deletes "
	                   "his body by a script's delete.",
	    .expected = "With his body gone and the stone still hers, the record goes to 50% with alignment -0.3 and the evil "
	                "advisor points at the house: \"Now let's smash…\". Unverified: that the delete reads as the body "
	                "gone to the quest.",
	    .commands = std::move(bodyGone),
	    .onLand = true,
	});

	// the stone taken by the break-in, then the brother killed: five minutes later the record closes
	std::vector<Command> takenThenDead;
	LostBrotherStart(takenThenDead);
	takenThenDead.push_back(
	    {.kind = Kind::ScriptSetHealth, .delaySeconds = 2.0f, .amount = k_BrokenHouse, .thing = k_LostBrotherHouseAbode});
	takenThenDead.push_back(WaitGlobal("LostBrotherKeyTaken", 1.0f));
	takenThenDead.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 20.0f));
	takenThenDead.push_back(CameraClose(k_LostBrother.point));
	takenThenDead.push_back({.kind = Kind::ScriptSetHealth, .delaySeconds = 2.0f, .amount = 0.0f, .thing = k_LostBrother});
	takenThenDead.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 330.0f));
	all.push_back({
	    .id = "quest.the_lost_brother_taken_then_dead",
	    .name = "Land 1 quest run: The Lost Brother, the house broken into, then the brother killed",
	    .facet = Facet::Story,
	    .description = "As quest.the_lost_brother_break_in up to the stone handed over; then kills the brother at his bed "
	                   "(a shortcut of the player's blows) and watches for five and a half minutes.",
	    .expected = "Five minutes after his death, the stone taken, the record closes fully done with alignment -0.4.",
	    .commands = std::move(takenThenDead),
	    .onLand = true,
	});

	// the sister killed, then the living brother carried home and set down at the house
	std::vector<Command> homeSisterDead;
	LostBrotherStart(homeSisterDead);
	homeSisterDead.push_back(CameraClose(k_SoapBox));
	homeSisterDead.push_back(KillSister());
	homeSisterDead.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 15.0f));
	homeSisterDead.push_back({.kind = Kind::HandTake, .delaySeconds = 5.0f, .thing = k_LostBrother});
	// seen from straight above, so that the hand's point is the house's point rather than the side of what stands there
	// (from the side it was let go of 4.5 short)
	DropAt(homeSisterDead, k_LostBrotherHouse);
	homeSisterDead.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 100.0f));
	all.push_back({
	    .id = "quest.the_lost_brother_home_sister_dead",
	    .name = "Land 1 quest run: The Lost Brother, the sister killed, the brother set down at the house",
	    .facet = Facet::Story,
	    .description = "Played after quest.choose_your_creature in the same quest run. It presses on the scroll, lets the "
	                   "introduction play, kills the sister at her soap box (a shortcut of the player's blows), then takes "
	                   "the brother from his bed into the hand and lets him go at the house.",
	    .expected = "Set down at the house (within 1) with his sister dead and him alive, the quest simply ends "
	                "(LostBrotherFinished=42). Unverified: that the hand, let go of straight above the house's point, "
	                "sets him down within 1 of it.",
	    .commands = std::move(homeSisterDead),
	    .onLand = true,
	});

	std::vector<Command> standingReunion;
	StandingReunion(standingReunion);
	standingReunion.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 120.0f));
	all.push_back({
	    .id = "quest.the_lost_brother_standing_reunion",
	    .name = "Land 1 quest run: The Lost Brother, the stone taken, then a reunion at the house with the brother standing",
	    .facet = Facet::Story,
	    .description = "As quest.the_lost_brother_break_in up to the stone handed over; then carries the brother to 8 "
	                   "beside his house, raises his health above where it started there (a shortcut of a heal miracle on "
	                   "him) so that he walks to the house and stands, and carries his sister to him.",
	    .expected = "The healing's scene; the brother at the house, standing; the sister set down within 10 of him starts "
	                "the reunion, she reaches him and the scene plays to its end, closing the record with alignment -0.3. "
	                "Unverified: that the healed brother stands still once at the house.",
	    .commands = std::move(standingReunion),
	    .onLand = true,
	});

	// the brother hurt and carried near his house, not right at it, then the sister killed: once her death's scene is
	// over the quest finds him home with her dead (before the two minutes her death gives him start), says the visit's
	// line and closes the record 90 seconds later
	// 3 from the house: let go 6 away he lands rolling on to 10.5, outside the 10 the visit needs
	const glm::vec2 nearHouse = k_LostBrotherHouse + glm::vec2(3.0f, 0.0f);
	std::vector<Command> homeHurt;
	LostBrotherStart(homeHurt);
	// [shortcut] the brother's health brought below where it started, as a slap would
	homeHurt.push_back({.kind = Kind::ScriptSetHealth, .delaySeconds = 1.0f, .amount = 0.3f, .thing = k_LostBrother});
	homeHurt.push_back({.kind = Kind::HandTake, .delaySeconds = 2.0f, .thing = k_LostBrother});
	DropAt(homeHurt, nearHouse);
	homeHurt.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 10.0f));
	homeHurt.push_back(CameraClose(k_SoapBox));
	homeHurt.push_back(KillSister());
	homeHurt.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 130.0f));
	all.push_back({
	    .id = "quest.the_lost_brother_home_hurt_sister_dead",
	    .name = "Land 1 quest run: The Lost Brother, the sister killed, the brother brought home hurt",
	    .facet = Facet::Story,
	    .description = "Played after quest.choose_your_creature in the same quest run. It presses on the scroll, lets the "
	                   "introduction play, brings the brother's health below where it started (a shortcut of a slap), "
	                   "takes him from his bed into the hand and lets him go 3 from the house, within 10 of it but not at "
	                   "it; then kills the sister at her soap box (a shortcut of the player's blows).",
	    .expected = "Brought home hurt with his sister dead, the good advisor's line (the record at 50%, alignment -0.3); "
	                "90 seconds later the record closes fully done at -0.8 (LostBrotherFinished=77).",
	    .commands = std::move(homeHurt),
	    .onLand = true,
	});

	// the sister killed and the brother left to die; then the stone by the house picked up: the record closes
	std::vector<Command> deadThenStone;
	LostBrotherStart(deadThenStone);
	deadThenStone.push_back(CameraClose(k_SoapBox));
	deadThenStone.push_back(KillSister());
	deadThenStone.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 15.0f));
	deadThenStone.push_back(CameraClose(k_LostBrother.point));
	deadThenStone.push_back(WaitGlobal("LostBrotherFinished", 69.0f));
	deadThenStone.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 15.0f));
	deadThenStone.push_back({.kind = Kind::HandTake, .delaySeconds = 2.0f, .thing = k_ApeStone});
	deadThenStone.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 15.0f));
	all.push_back({
	    .id = "quest.the_lost_brother_dead_then_stone",
	    .name = "Land 1 quest run: The Lost Brother, the brother dead of grief, then the stone picked up",
	    .facet = Facet::Story,
	    .description = "As quest.the_lost_brother_sister_dead up to the brother's death two minutes after his sister's; then "
	                   "takes the ape stone by the house into the hand.",
	    .expected = "The two-minute death ends the quest (LostBrotherFinished=69, the record at 75% with -0.5); once the "
	                "stone is in the hand the scroll is cleared and the record is set fully done at -0.5.",
	    .commands = std::move(deadThenStone),
	    .onLand = true,
	});

	std::vector<Command> breakInDead;
	LostBrotherStart(breakInDead);
	// the sister killed with the camera kept away from her, so that her death's scene waits and the stone stays hers
	breakInDead.push_back(KillSister());
	breakInDead.push_back(
	    {.kind = Kind::ScriptSetHealth, .delaySeconds = 3.0f, .amount = k_BrokenHouse, .thing = k_LostBrotherHouseAbode});
	breakInDead.push_back(WaitGlobal("LostBrotherKeyTaken", 1.0f));
	breakInDead.push_back(LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 20.0f));
	all.push_back({
	    .id = "quest.the_lost_brother_break_in_sister_dead",
	    .name = "Land 1 quest run: The Lost Brother, the sister killed, then the house broken into",
	    .facet = Facet::Story,
	    .description = "Played after quest.choose_your_creature in the same quest run. It presses on The Lost Brother's "
	                   "scroll by the house, lets its introduction play, kills the sister at her soap box with the "
	                   "camera away from her, then brings the house below three quarters of its health (shortcuts of "
	                   "the player's blows).",
	    .expected = "The break-in with the sister dead: the stone is handed over fully done with alignment -0.7 and the "
	                "evil advisor speaks.",
	    .commands = std::move(breakInDead),
	    .onLand = true,
	});
}
} // namespace

void testbed_scenarios::AddStoryScenarios(std::vector<Scenario>& all)
{
	// the quest runs written in their own files
	AddQuestTempleFinishedScenarios(all);
	AddQuestVortexLand1Scenarios(all);
	AddQuestLosingScenarios(all);
	AddQuestKhazarsFireballScenarios(all);
	AddQuestKhazarsShieldScenarios(all);
	AddQuestCouldntBearScenarios(all);
	AddQuestLand3Scenarios(all);
	AddQuestUndeadVillageScenarios(all);
	AddQuestDefendingOgresScenarios(all);
	AddQuestLand4Scenarios(all);
	AddQuestLand5Scenarios(all);
	AddQuestBranchScenarios(all);
	AddQuestLand5SilverScenarios(all);
	AddQuestLand5SurpriseScenarios(all);
	AddQuestTutorialIslandScenarios(all);
	AddQuestTheseusMazeScenarios(all);
	AddQuestPuzzleRunScenarios(all);
	// The opening, up to the hand-over: the SkipBox answered 0 (play everything) by the land entry; the opening
	// cinematic, the welcome and the Drag hand demo play by themselves, and the texts that wait are clicked on
	all.push_back({
	    .id = "story.t1_opening",
	    .name = "Land 1: the opening to the hand-over",
	    .facet = Facet::Story,
	    .description = "Played on Land 1 with the SkipBox answered 0, as land:Land1.txt:<frames>:skip=0/30:"
	                   "timeline=story.t1_opening. The texts that wait for a click are clicked on as soon as they take it. "
	                   "It waits for the tutorial's script to run, logs the setup's globals, then waits for the welcome's "
	                   "last text and for the hand-over's text to be read.",
	    .expected = "The log shows FollowUs running from the start, IsSkippingToCreatureSelect=0, LandNumber=1 and GateKey2 "
	                "a thing's id; then texts 5192 and 5219 read, the hand given to the player (the cinema bars go), and "
	                "the end check: FollowUs still running, the tutorial's later steps (ProtectGateKeysFlag, "
	                "PickupDemoPlayed, CitadelBuiltL1) still 0, ChooseYourCreature not running. About four minutes of "
	                "play.",
	    .commands =
	        {
	            ClickTexts(),
	            WaitTask("FollowUs"),
	            LogGlobals(k_OpeningGlobals, "LandControl1 FollowUs"),
	            // the welcome's last text that waits for a click, before the Drag hand demo
	            WaitText(5192, true),
	            // the hand-over: once it is read, the tutorial gives the player the camera and the hand
	            WaitText(5219, true),
	            LogGlobals(k_OpeningGlobals, "LandControl1 FollowUs ChooseYourCreature", 2.0f),
	        },
	    .onLand = true,
	});

	// Following the family: the camera follows them as the player keeps them in view, along their walk to the welcome,
	// and is let go once it is near the walk's end
	all.push_back({
	    .id = "story.t2_follow",
	    .name = "Land 1: following the family",
	    .facet = Facet::Story,
	    .description = "Played on Land 1 after the opening, in the same timeline. The camera follows the family from where "
	                   "they wait for the player, a follow shot behind them, as they walk; once it is within 45 of the "
	                   "walk's end (the tutorial ends the follow at 50) it is let go.",
	    .expected = "The family walks at its full speed with the camera close behind; the follow ends near the welcome "
	                "dance and the second cinematic starts with text 5193. FollowUs still running, ProtectGateKeysFlag 0.",
	    .commands =
	        {
	            ClickTexts(),
	            {.kind = Kind::CameraFollow, .delaySeconds = 1.0f, .amount = 1.0f, .thing = k_Family},
	            {.kind = Kind::WaitCamera, .waitUntilFree = true, .point = k_EndMarker, .radius = k_FollowLetGo},
	            {.kind = Kind::CameraFollow, .value = 1},
	            WaitText(5193, false),
	            LogGlobals(k_TutorialGlobals, "FollowUs WeAreWayAhead LostTheMother"),
	        },
	    .onLand = true,
	});

	// The second cinematic and the way to the temple: the player brings the camera to the temple the people start to
	// build, then the cinema there
	all.push_back({
	    .id = "story.t3_tunnel",
	    .name = "Land 1: the second cinematic and the way to the temple",
	    .facet = Facet::Story,
	    .description = "Played on Land 1 after the family's follow. The cinematic's texts are clicked on; once the tutorial "
	                   "waits for the camera to reach the temple, the camera is put at the spot its lessons use, looking "
	                   "at it, and the texts of the scene there are clicked on.",
	    .expected = "The builders gather at the temple; the tutorial's wait for the camera ends at once (the spot is about "
	                "60 from the temple, within its 75). The crowd leaves, the family and the leader join the town, "
	                "ProtectGateKeysFlag becomes 1 and ProtectGateKeys runs; texts 5209, 5210, 5195 and 5196 play.",
	    .commands =
	        {
	            ClickTexts(),
	            WaitTask("TunnelOfUltimateDoom"),
	            {.kind = Kind::CameraTo,
	             .delaySeconds = 1.0f,
	             .eye = {k_TemplePos.x, 25.0f, k_TemplePos.y},
	             .look = {k_Citadel.x, 5.0f, k_Citadel.y}},
	            // the camera put there can end the wait in the scripts' same turn, before a wait for its end sees it run
	            WaitTask("TunnelOfUltimateDoom", 1),
	            WaitText(5196, true),
	            LogGlobals(k_TutorialGlobals, "FollowUs ProtectGateKeys"),
	        },
	    .onLand = true,
	});

	// The camera lessons: turning, tilting and zooming as each lesson asks, then the pick-up demo
	std::vector<Command> lessons {
	    ClickTexts(),
	    // turning: the turn key held until the lesson has counted enough turns
	    WaitTask("TeachRotate"),
	    KeyDown(SDL_SCANCODE_Z, 1.0f),
	    WaitTask("TeachRotate", 2),
	    KeyUp(SDL_SCANCODE_Z),
	    // tilting: the tilt key held once the lesson's demo is over, until it says the tilt is done
	    WaitTask("TeachPitch"),
	    WaitTask("Pitching", 2),
	    KeyDown(SDL_SCANCODE_A, 1.0f),
	    WaitText(5225, false),
	    KeyUp(SDL_SCANCODE_A),
	    // zooming: the zoom key held with the keys that move forwards and back, in and out again, until the lesson has
	    // counted more than fifteen turns of zooming. Keys rather than the wheel, which would take the pointer from the
	    // player for the rest of the timeline
	    WaitTask("TeachZoom"),
	    KeyDown(SDL_SCANCODE_RCTRL, 1.0f),
	    KeyDown(SDL_SCANCODE_UP, 0.1f),
	    KeyUp(SDL_SCANCODE_UP, 1.5f),
	    KeyDown(SDL_SCANCODE_DOWN),
	    WaitText(5234, false),
	    KeyUp(SDL_SCANCODE_DOWN),
	    KeyUp(SDL_SCANCODE_RCTRL),
	    WaitGlobal("PickupDemoPlayed", 1.0f),
	    LogGlobals(k_TutorialGlobals, "FollowUs TeachZoom TrackZoomUsage PreventCitadelCompletion", 1.0f),
	};
	all.push_back({
	    .id = "story.t4_lessons",
	    .name = "Land 1: the camera lessons and the pick-up demo",
	    .facet = Facet::Story,
	    .description = "Played on Land 1 after the way to the temple. The demos play by themselves and their texts are "
	                   "clicked on. The turn key (Z) is held through the turning lesson, the tilt key (A) through the "
	                   "tilting one, and the zoom key with the forward and back keys through the zooming one.",
	    .expected = "Each lesson ends on its count of game turns with the camera moving (more than 60 turning, 25 tilting, "
	                "15 zooming) and no nagging text; text 5234, then the pick-up demo; PickupDemoPlayed becomes 1 and "
	                "PreventCitadelCompletion stops.",
	    .commands = std::move(lessons),
	    .onLand = true,
	});

	// The temple built: the town's builders raise it once the tutorial sends them back to work, and the tutorial ends
	all.push_back({
	    .id = "story.t5_temple_built",
	    .name = "Land 1: the temple built",
	    .facet = Facet::Story,
	    .description = "Played on Land 1 after the camera lessons. Nothing is done: the tutorial disbands the builders, "
	                   "who go back to the town and finish the temple, and its check finds it built.",
	    .expected = "The builders finish the temple in about a minute and a half of play; at the tutorial's next check "
	                "(every 10 s) CitadelBuiltL1 becomes 1 and FollowUs returns: the temple's gold scroll scene "
	                "(CitadelGuide) starts.",
	    .commands =
	        {
	            ClickTexts(),
	            WaitTask("CheckCitadel"),
	            WaitGlobal("CitadelBuiltL1", 1.0f),
	            // the tutorial returns in the scripts' same turn as its check finds the temple built
	            WaitTask("FollowUs", 1),
	            LogGlobals(k_TutorialGlobals, "FollowUs CitadelGuide CitadelGuideCinema", 1.0f),
	        },
	    .onLand = true,
	});

	// The Temple Is Finished: the flight to the temple, the player taps its entrance, goes in and comes out again, and
	// the advisors show the first gold scroll. The way in and out is the player's own mouse and keys, recorded with
	// --record-input and played back with --replay-input: the timeline only clicks the texts and waits
	all.push_back({
	    .id = "story.t6_temple_finished",
	    .name = "Land 1: The Temple Is Finished",
	    .facet = Facet::Story,
	    .description = "Played on Land 1 after the temple is built. The texts are clicked on; going in through the "
	                   "entrance and out again with Escape are the player's, from a recording of their mouse and keys "
	                   "(--record-input, then --replay-input), since the timeline takes no part in them.",
	    .expected = "Texts 1998 and 2000, the player goes into the temple and out again, then 5212, 5213, 5199, 5206, "
	                "5207 and 5232; the scroll's bodge highlight is deleted and CitadelGuide returns; ChooseYourCreature "
	                "starts.",
	    .commands =
	        {
	            ClickTexts(),
	            WaitTask("CitadelGuideCinema"),
	            WaitText(2000, false),
	            WaitText(5212, false),
	            WaitText(5232, true),
	            WaitTask("CitadelGuide", 1),
	            LogGlobals(k_TutorialGlobals, "LandControl1 CitadelGuide ChooseYourCreature", 1.0f),
	        },
	    .onLand = true,
	});

	// Choose Your Creature's first stone. It follows the temple's chapter in a game played from the start (SkipBox
	// answer 0): the SkipBox's other answers delete the gate stones and go straight to the glade, so it can only be
	// played after the chapters before it, in the same timeline
	all.push_back({
	    .id = "story.c1_tiger_stone",
	    .name = "Land 1: Choose Your Creature's tiger stone",
	    .facet = Facet::Story,
	    .description = "Played on Land 1 once the temple's chapter is done, after it in the same timeline. It waits for "
	                   "Choose Your Creature to run, puts the camera on its gold scroll and taps it, waits for Sable's "
	                   "challenge to end, takes the tiger gate stone from the welcome's dance site into the hand, holds the "
	                   "hand over the plinth and presses the Action button there.",
	    .expected = "The scroll's tap starts Sable's cut-scene; once it is over the tiger stone is taken into the hand. "
	                "Pressed over the plinth, the stone leaves the hand and the plinth takes it (worth 2 to the script): "
	                "GateKey2Present becomes 1, Sable's next texts play and The Lost Brother starts. The end check logs "
	                "GateKey2Present=1, GateKey1Present=0, ChooseYourCreatureFinished=0, LostBrotherFinished=0, and "
	                "ChooseYourCreature and LostBrother running. Unverified: that the plinth's point is inside the "
	                "player's influence, which the hand's laying needs.",
	    .commands =
	        {
	            ClickTexts(),
	            WaitTask("ChooseYourCreature"),
	            {.kind = Kind::CameraTo,
	             .delaySeconds = 1.0f,
	             .eye = {k_ChooseScroll.x, 45.0f, k_ChooseScroll.y - 70.0f},
	             .look = {k_ChooseScroll.x, 10.0f, k_ChooseScroll.y}},
	            {.kind = Kind::TapHighlight, .delaySeconds = 1.0f, .point = k_ChooseScroll},
	            // the challenge's cut-scene is over once the advisor starts watching for the stone to be taken
	            WaitTask("AdvisorSpotsGateKey2"),
	            {.kind = Kind::HandTake, .delaySeconds = 1.0f, .thing = k_TigerStone},
	            {.kind = Kind::CameraTo,
	             .delaySeconds = 0.5f,
	             .eye = {k_Plinth.x, 40.0f, k_Plinth.y - 60.0f},
	             .look = {k_Plinth.x, 3.0f, k_Plinth.y}},
	            {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_Plinth},
	            {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = 3},
	            {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	            {.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1},
	            WaitGlobal("GateKey2Present", 1.0f),
	            WaitTask("LostBrother"),
	            LogGlobals(k_TigerStoneGlobals, "ChooseYourCreature LostBrother AdvisorSpotsGateKey2", 2.0f),
	        },
	    .onLand = true,
	});

	// The same quest started directly (a land entry's quest=SetupLand1/ChooseYourCreature): the gold scroll is
	// pressed on with the hand, as the script's click test asks, rather than tapped
	all.push_back({
	    .id = "quest.choose_your_creature",
	    .name = "Land 1 quest run: Choose Your Creature to the tiger stone",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start (quest=SetupLand1/ChooseYourCreature). It waits for the quest to "
	                   "run, puts the camera on its gold scroll, points the hand at the scroll and presses the Action "
	                   "button once the hand is over it, waits for Sable's challenge to end, then takes the tiger gate "
	                   "stone into the hand and presses over the plinth, as story.c1_tiger_stone does.",
	    .expected = "The press starts Sable's cut-scene (the native trace shows the quest's cinema, Sable made and her "
	                "lines); then GateKey2Present becomes 1 and The Lost Brother starts.",
	    .commands =
	        {
	            ClickTexts(),
	            WaitTask("ChooseYourCreature"),
	            {.kind = Kind::CameraTo,
	             .delaySeconds = 1.0f,
	             .eye = {k_ChooseScroll.x, 45.0f, k_ChooseScroll.y - 70.0f},
	             .look = {k_ChooseScroll.x, 10.0f, k_ChooseScroll.y}},
	            {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = k_ChooseScroll, .value = 1},
	            {.kind = Kind::PointerPress,
	             .delaySeconds = 0.5f,
	             .waitUntilFree = true,
	             .value = 3,
	             .thing = ThingNear {.type = script::ObjectType::Highlight, .point = k_ChooseScroll, .radius = 15.0f}},
	            {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	            WaitTask("AdvisorSpotsGateKey2"),
	            {.kind = Kind::HandTake, .delaySeconds = 1.0f, .thing = k_TigerStone},
	            {.kind = Kind::CameraTo,
	             .delaySeconds = 0.5f,
	             .eye = {k_Plinth.x, 40.0f, k_Plinth.y - 60.0f},
	             .look = {k_Plinth.x, 3.0f, k_Plinth.y}},
	            {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_Plinth},
	            {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = 3},
	            {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	            {.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1},
	            WaitGlobal("GateKey2Present", 1.0f),
	            WaitTask("LostBrother"),
	            LogGlobals(k_TigerStoneGlobals, "ChooseYourCreature LostBrother AdvisorSpotsGateKey2", 2.0f),
	        },
	    .onLand = true,
	});

	// Choose Your Creature's rock and the ape stone, in a quest run of the quest with its guards: the quarry's rock laid
	// by the plinth, taken up again and laid back; then the ape stone dropped far from its home and from the plinth
	{
		constexpr glm::vec2 k_FarFromTheApeHome {1780.0f, 2560.0f};
		const auto overPlinth = Command {.kind = Kind::CameraTo,
		                                 .delaySeconds = 0.5f,
		                                 .eye = {k_Plinth.x, 40.0f, k_Plinth.y - 60.0f},
		                                 .look = {k_Plinth.x, 3.0f, k_Plinth.y}};
		std::vector<Command> rock {
		    ClickTexts(),
		    WaitTask("ChooseYourCreature"),
		    {.kind = Kind::CameraTo,
		     .delaySeconds = 1.0f,
		     .eye = {k_ChooseScroll.x, 45.0f, k_ChooseScroll.y - 70.0f},
		     .look = {k_ChooseScroll.x, 10.0f, k_ChooseScroll.y}},
		    {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = k_ChooseScroll, .value = 1},
		    {.kind = Kind::PointerPress,
		     .delaySeconds = 0.5f,
		     .waitUntilFree = true,
		     .value = 3,
		     .thing = ThingNear {.type = script::ObjectType::Highlight, .point = k_ChooseScroll, .radius = 15.0f}},
		    {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
		    WaitTask("AdvisorSpotsGateKey2"),
		};
		// [shortcut] the quarry's rock taken into the hand at once, as the player's grab would, then laid by the plinth
		const auto layRock = [&rock, &overPlinth](float delay, const ThingNear& where) {
			rock.push_back({.kind = Kind::HandTake, .delaySeconds = delay, .thing = where});
			rock.push_back(overPlinth);
			rock.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_Plinth + glm::vec2(4.0f, 0.0f)});
			rock.push_back({.kind = Kind::HandDrop, .delaySeconds = 1.0f});
			rock.push_back({.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1});
		};
		layRock(1.0f, k_QuarryRock);
		rock.push_back(WaitGlobal("QuarryRockPresent", 1.0f));
		rock.push_back(LogGlobals("QuarryRockPresent", "ChooseYourCreature RemindAboutQuarryRock", 5.0f));
		// taken up again from where it was laid: the reminder ends and the rock is no longer present; laid back, it all
		// starts over
		layRock(20.0f,
		        ThingNear {.type = k_QuarryRock.type, .subtype = k_QuarryRock.subtype, .point = k_Plinth, .radius = 30.0f});
		rock.push_back(WaitGlobal("QuarryRockPresent", 1.0f));
		rock.push_back(LogGlobals("QuarryRockPresent", "ChooseYourCreature RemindAboutQuarryRock", 5.0f));
		all.push_back({
		    .id = "quest.choose_your_creature_rock_back",
		    .name = "Land 1 quest run: Choose Your Creature, the quarry's rock laid by the plinth, taken and laid again",
		    .facet = Facet::Story,
		    .description = "Played after a quest run's start (quest=SetupLand1/ProtectGateKeysFlag=1/ProtectGateKeys&/"
		                   "ChooseYourCreature). As quest.choose_your_creature to the advisor's pointing at the tiger "
		                   "stone; then the quarry's rock is taken into the hand (a shortcut for the player's grab) and "
		                   "dropped by the plinth, and twenty seconds after its scene, taken up and dropped there again.",
		    .expected = "Laid by the plinth uncarved, the rock's scene plays and QuarryRockPresent becomes 1, with its "
		                "reminder waiting; taken into the hand the reminder ends and QuarryRockPresent goes back to 0; "
		                "laid back by the plinth the scene plays again and QuarryRockPresent is 1 again.",
		    .commands = std::move(rock),
		    .onLand = true,
		});
		std::vector<Command> ape {
		    ClickTexts(),
		    // the ape stone's own guard, which runs on, as the script that starts the guards ends at once
		    WaitTask("ProtectGateKey1"),
		    // [shortcut] the ape stone taken into the hand at once, as the player's grab would, and dropped far from its
		    // home and from the plinth
		    {.kind = Kind::HandTake, .delaySeconds = 5.0f, .thing = k_ApeStone},
		    {.kind = Kind::CameraTo,
		     .delaySeconds = 0.5f,
		     .eye = {k_FarFromTheApeHome.x, 40.0f, k_FarFromTheApeHome.y - 60.0f},
		     .look = {k_FarFromTheApeHome.x, 3.0f, k_FarFromTheApeHome.y}},
		    {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_FarFromTheApeHome},
		    {.kind = Kind::HandDrop, .delaySeconds = 1.0f},
		    {.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1},
		    LogGlobals("GateKey1Present GateKey2Present", "ProtectGateKeys", 75.0f),
		};
		all.push_back({
		    .id = "quest.choose_your_creature_ape_stone_far",
		    .name = "Land 1 quest run: the ape gate stone dropped far from its home goes back",
		    .facet = Facet::Story,
		    .description = "Played after a quest run's start (quest=SetupLand1/ProtectGateKeysFlag=1/ProtectGateKeys&/"
		                   "ChooseYourCreature). The ape gate stone is taken into the hand (a shortcut for the player's "
		                   "grab) and dropped about 74 from its home by the brother's house and far from the plinth; it "
		                   "logs 75 seconds later.",
		    .expected = "Its guard, having seen it in the hand, starts its minute once it lies more than 50 from home and "
		                "more than 20 from the plinth, and when the minute is out makes the stone again at its home.",
		    .commands = std::move(ape),
		    .onLand = true,
		});
	}

	// Choose Your Creature's tiger stone played through the real input path (tools/checks/realinput/gate_stones.txt
	// through tools/checks/real_input_tap.sh): the timeline only clicks the texts, waits for the quest's tasks and puts
	// the camera where each of the player's acts is aimed, with no pointer commands, so the replayed mouse is the hand's:
	// over the gold scroll, over the tiger stone (the advisor's pointing at it), over the empty plinth for the clues,
	// over the stone again to take it, over a drop point away from its home and the plinth, over its home for it to be
	// taken again once it is back, and over the plinth to lay it
	constexpr glm::vec2 k_StoneDrop {1780.0f, 2560.0f};
	const auto over = [](glm::vec2 at, float delay) {
		return Command {
		    .kind = Kind::CameraTo, .delaySeconds = delay, .eye = {at.x, 40.0f, at.y - 60.0f}, .look = {at.x, 3.0f, at.y}};
	};
	all.push_back({
	    .id = "realinput.gate_stones",
	    .name = "Land 1 quest run: the tiger gate stone by hand",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start (quest=SetupLand1/ProtectGateKeysFlag=1/ProtectGateKeys/"
	                   "ChooseYourCreature), with the player's mouse and keys from a recording. The timeline clicks the "
	                   "texts and only places the camera: over the gold scroll, over the tiger stone once Sable's "
	                   "challenge is over, over the empty plinth for four minutes, over the stone, over a drop point far "
	                   "from its home and the plinth, over its home again and over the plinth.",
	    .expected = "The player presses on the scroll and Sable's scene plays; the advisor points at the stone; the "
	                "plinth's clues come every two minutes while it is empty; the stone taken and put down away from home "
	                "goes back home; taken again and laid on the plinth it goes into it and stays, GateKey2Present 1, and "
	                "the clues stop.",
	    .commands =
	        {
	            ClickTexts(),
	            WaitTask("ChooseYourCreature"),
	            over(k_ChooseScroll, 1.0f),
	            WaitTask("AdvisorSpotsGateKey2"),
	            over(k_TigerStone.point, 1.0f),
	            over(k_Plinth, 20.0f),
	            over(k_TigerStone.point, 235.0f),
	            over(k_StoneDrop, 6.0f),
	            over(k_TigerStone.point, 100.0f),
	            over(k_Plinth, 6.0f),
	            LogGlobals(k_TigerStoneGlobals, "ChooseYourCreature LostBrother AdvisorSpotsGateKey2 ProtectGateKeys", 10.0f),
	        },
	    .onLand = true,
	});

	// The Lost Brother, as Choose Your Creature's tiger stone starts it, then the ape stone it frees: the scroll by the
	// house pressed on, the cut-scene let play, the sick brother carried from his bed and laid by his sister, and once
	// the quest is over the ape stone taken to the plinth
	const std::vector<Command> lostBrother {
	    ClickTexts(),
	    WaitTask("LostBrother"),
	    {.kind = Kind::CameraTo,
	     .delaySeconds = 1.0f,
	     .eye = {k_LostBrotherHouse.x, 40.0f, k_LostBrotherHouse.y - 60.0f},
	     .look = {k_LostBrotherHouse.x, 10.0f, k_LostBrotherHouse.y}},
	    {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = k_LostBrotherHouse, .value = 1},
	    {.kind = Kind::PointerPress,
	     .delaySeconds = 0.5f,
	     .waitUntilFree = true,
	     .value = 3,
	     .thing = ThingNear {.type = script::ObjectType::Highlight, .point = k_LostBrotherHouse, .radius = 15.0f}},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	    // the cut-scene: the sister walks to her soap box and tells of her brother
	    {.kind = Kind::HandTake, .delaySeconds = 45.0f, .thing = k_LostBrother},
	    {.kind = Kind::CameraTo,
	     .delaySeconds = 0.5f,
	     .eye = {k_SoapBox.x, 35.0f, k_SoapBox.y - 50.0f},
	     .look = {k_SoapBox.x, 3.0f, k_SoapBox.y}},
	    {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_SoapBox + glm::vec2(3.0f, 0.0f)},
	    {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = 3},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	    {.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1},
	    {.kind = Kind::WaitGlobal,
	     .waitUntilFree = true,
	     .amount = 0.0f,
	     .global = "LostBrotherFinished",
	     .compare = Compare::NotEqual},
	    {.kind = Kind::HandTake, .delaySeconds = 2.0f, .thing = k_ApeStone},
	    {.kind = Kind::CameraTo,
	     .delaySeconds = 0.5f,
	     .eye = {k_Plinth.x, 40.0f, k_Plinth.y - 60.0f},
	     .look = {k_Plinth.x, 3.0f, k_Plinth.y}},
	    {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_Plinth},
	    {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = 3},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	    {.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1},
	    WaitGlobal("GateKey1Present", 1.0f),
	    LogGlobals(k_TigerStoneGlobals, "ChooseYourCreature LostBrother TheSculptor", 2.0f),
	};
	all.push_back({
	    .id = "quest.the_lost_brother",
	    .name = "Land 1 quest run: The Lost Brother and the ape stone",
	    .facet = Facet::Story,
	    .description = "Played after quest.choose_your_creature in the same quest run. It presses on The Lost Brother's "
	                   "scroll by the house, lets its cut-scene play, takes the sick brother from his bed into the hand, "
	                   "lays him by his sister at the soap box, waits for the quest to end, then takes the ape gate "
	                   "stone to the plinth.",
	    .expected = "The brother laid by his sister reunites them (LostBrotherFinished set), the ape stone can be picked "
	                "up, and on the plinth GateKey1Present becomes 1 and The Sculptor starts.",
	    .commands = lostBrother,
	    .onLand = true,
	});
	// The ape gate stone, given by the Lost Brother's end, dropped far from its home and the plinth before it is laid: the
	// Lost Brother's run to its end, its stone then taken into the hand and let go there
	{
		constexpr glm::vec2 k_FarFromTheApeHome {1780.0f, 2560.0f};
		const auto finished = std::ranges::find_if(
		    lostBrother, [](const Command& c) { return c.kind == Kind::WaitGlobal && c.global == "LostBrotherFinished"; });
		std::vector<Command> farFromHome(lostBrother.begin(), finished == lostBrother.end() ? finished : std::next(finished));
		// [shortcut] the ape stone taken into the hand at once, as the player's grab would, now that the Lost Brother's end
		// lets it be picked up
		farFromHome.push_back({.kind = Kind::HandTake, .delaySeconds = 2.0f, .thing = k_ApeStone});
		farFromHome.push_back({.kind = Kind::CameraTo,
		                       .delaySeconds = 0.5f,
		                       .eye = {k_FarFromTheApeHome.x, 40.0f, k_FarFromTheApeHome.y - 60.0f},
		                       .look = {k_FarFromTheApeHome.x, 3.0f, k_FarFromTheApeHome.y}});
		farFromHome.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_FarFromTheApeHome, .value = 2});
		farFromHome.push_back({.kind = Kind::HandDrop, .delaySeconds = 1.0f});
		farFromHome.push_back({.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1});
		farFromHome.push_back(LogGlobals("GateKey1Present GateKey2Present LostBrotherFinished", "ProtectGateKeys", 75.0f));
		all.push_back({
		    .id = "quest.the_lost_brother_ape_stone_far",
		    .name = "Land 1 quest run: The Lost Brother's ape stone dropped far from its home goes back",
		    .facet = Facet::Story,
		    .description = "Played after quest.choose_your_creature in the same quest run. As quest.the_lost_brother to the "
		                   "quest's end; then the ape gate stone, which the end lets be picked up, is taken into the hand "
		                   "(a shortcut for the player's grab) and dropped about 74 from its home and far from the plinth; it "
		                   "logs 75 seconds later.",
		    .expected = "The stone's guard, having seen it in the hand, starts its minute once it lies more than 50 from "
		                "home and more than 20 from the plinth, and when the minute is out makes the stone again at its "
		                "home.",
		    .commands = std::move(farFromHome),
		    .onLand = true,
		});
	}
	AddLostBrotherBranches(all);

	// The SkipBox's fourth answer, keeping the old creature, with a creature kept in the profile: the land's own control
	// script opens the gates, brings the kept creature and counts the creature's choice as done, so the scripts waiting
	// on it (the Missionaries) go on
	all.push_back({
	    .id = "story.c_keep_old_creature",
	    .name = "Land 1: the creature's choice counted done when the old creature is kept",
	    .facet = Facet::Story,
	    .description = "Played on the SkipBox's fourth answer (keep the old creature) with a creature kept in the "
	                   "profile; it waits for the creature's choice to be counted done, then for the Missionaries to start.",
	    .expected = "IsKeepingOldCreature=1 and ChooseYourCreatureFinished=1 with no glade scene; the Missionaries go "
	                "past their wait on it (MissionariesInitiated=1).",
	    .commands =
	        {
	            ClickTexts(),
	            WaitGlobal("ChooseYourCreatureFinished", 1.0f),
	            WaitGlobal("MissionariesInitiated", 1.0f),
	            LogGlobals("IsKeepingOldCreature IsSkippingToCreatureSelect ChooseYourCreatureFinished MissionariesInitiated",
	                       "CreaturesInGlade TheMissionaries", 1.0f),
	        },
	    .onLand = true,
	});

	// The Sculptor, as the ape stone starts it, then the cow stone it carves and the glade: the scroll by his house
	// pressed on, the cut-scene let play, the quarry's blank rock carried to him and laid by him, the carved cow stone
	// taken to the plinth once he is done; then, the glade's scene let play, the ape pressed on twice to choose it
	all.push_back({
	    .id = "quest.the_sculptor_and_glade",
	    .name = "Land 1 quest run: The Sculptor, the cow stone and the choice in the glade",
	    .facet = Facet::Story,
	    .description = "Played after quest.the_lost_brother in the same quest run. It presses on The Sculptor's scroll, lets "
	                   "its cut-scene play, carries the quarry's blank rock to the sculptor and lays it by him, waits for "
	                   "the cow stone he carves, takes it to the plinth, lets the gates and the glade's scene play, then "
	                   "presses on the ape twice to choose it.",
	    .expected = "The rock laid by the sculptor is carved (CreatureRetrieveFinished becomes 1); on the plinth "
	                "GateKey3Present becomes 1, the gates open and the three creatures show in the glade; the ape pressed "
	                "on twice is chosen (ChooseYourCreatureFinished becomes 1).",
	    .commands =
	        {
	            ClickTexts(),
	            WaitTask("TheSculptor"),
	            {.kind = Kind::CameraTo,
	             .delaySeconds = 1.0f,
	             .eye = {k_SculptorScroll.x, 40.0f, k_SculptorScroll.y - 60.0f},
	             .look = {k_SculptorScroll.x, 10.0f, k_SculptorScroll.y}},
	            {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = k_SculptorScroll, .value = 1},
	            {.kind = Kind::PointerPress,
	             .delaySeconds = 0.5f,
	             .waitUntilFree = true,
	             .value = 3,
	             .thing = ThingNear {.type = script::ObjectType::Highlight, .point = k_SculptorScroll, .radius = 15.0f}},
	            {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	            // the cut-scene: the sculptor tells of the stone he could carve
	            {.kind = Kind::HandTake, .delaySeconds = 45.0f, .thing = k_QuarryRock},
	            {.kind = Kind::CameraTo,
	             .delaySeconds = 0.5f,
	             .eye = {k_Sculptor.x, 35.0f, k_Sculptor.y - 50.0f},
	             .look = {k_Sculptor.x, 3.0f, k_Sculptor.y}},
	            {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_Sculptor + glm::vec2(5.0f, 0.0f)},
	            {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = 3},
	            {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	            {.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1},
	            WaitGlobal("CreatureRetrieveFinished", 1.0f),
	            {.kind = Kind::HandTake, .delaySeconds = 2.0f, .thing = k_CowStone},
	            {.kind = Kind::CameraTo,
	             .delaySeconds = 0.5f,
	             .eye = {k_Plinth.x, 40.0f, k_Plinth.y - 60.0f},
	             .look = {k_Plinth.x, 3.0f, k_Plinth.y}},
	            {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_Plinth},
	            {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = 3},
	            {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	            {.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1},
	            WaitGlobal("GateKey3Present", 1.0f),
	            // the gates and the glade's scene, then the choice: the ape pressed on, and again to be sure
	            // the choice is listened for once the scene is over, its last line the tiger's: the ape is pressed on a few
	            // seconds after that line is read
	            WaitText(4104, true),
	            {.kind = Kind::PointerTo, .delaySeconds = 5.0f, .thing = k_GladeApe},
	            // aimed again a second later, as the ape moves about: the hand has come over it by the press, whose
	            // release is what the choice hears
	            {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .thing = k_GladeApe},
	            // with the hand kept over the ape the good advisor's hint about it comes after a few rounds, and while it
	            // is up the glade listens for no click (a press then is kept, but a later one takes its place): the
	            // presses wait until the hint has been read
	            WaitText(4108, true),
	            {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = 3, .thing = k_GladeApe},
	            {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	            {.kind = Kind::PointerPress, .delaySeconds = 4.0f, .waitUntilFree = true, .value = 3, .thing = k_GladeApe},
	            {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	            WaitGlobal("ChooseYourCreatureFinished", 1.0f),
	            LogGlobals("GateKey1Present GateKey2Present GateKey3Present CreatureRetrieveFinished "
	                       "ChooseYourCreatureFinished",
	                       "ChooseYourCreature TheSculptor CreaturesInGlade", 2.0f),
	        },
	    .onLand = true,
	});

	// The same with the cow chosen in the glade in place of the ape: pressed on once its hint (the advisors' two lines) has
	// been read, then again to confirm
	{
		// where the glade's scene walks the cow to (its base place), not where it is made
		constexpr ThingNear k_GladeCow {
		    .type = script::ObjectType::Creature, .point = {2229.612f, 3154.966f}, .radius = 3.0f, .aimShare = 0.5f};
		auto cow = all.back();
		cow.id = "quest.the_sculptor_and_glade_cow";
		cow.name = "Land 1 quest run: The Sculptor, the cow stone and the cow chosen in the glade";
		cow.description = "As quest.the_sculptor_and_glade, with the cow in the glade pressed on twice in place of the ape, "
		                  "once the advisors' hint about it has been read.";
		cow.expected = "The cow pressed on twice is chosen (ChooseYourCreatureFinished becomes 1), and the player's "
		               "creature is a cow.";
		for (auto& command : cow.commands)
		{
			if (command.thing.has_value() && command.thing->point == k_GladeApe.point)
			{
				command.thing = k_GladeCow;
			}
			if (command.kind == Kind::WaitText && command.value == 4108)
			{
				command.value = 4107;
			}
		}
		// the cow's hint is two lines, and the dialogue still closes for a few seconds after the second is read: a press
		// then was lost, so the first press waits 4 seconds
		if (const auto hint = std::ranges::find_if(
		        cow.commands, [](const Command& c) { return c.kind == Kind::WaitText && c.value == 4107; });
		    hint != cow.commands.end() && std::next(hint) != cow.commands.end())
		{
			std::next(hint)->delaySeconds = 4.0f;
		}
		all.push_back(std::move(cow));
	}

	// The same with the tiger chosen in the glade. The glade's hint for the tiger is read off the ape's count of rounds
	// with the hand over it, which the hand over the tiger sets back to nothing each round, so no hint comes for it and
	// the presses are heard at once
	{
		constexpr ThingNear k_GladeTiger {
		    .type = script::ObjectType::Creature, .point = {2234.441f, 3148.074f}, .radius = 2.0f, .aimShare = 0.5f};
		auto tiger = all.at(all.size() - 2);
		tiger.id = "quest.the_sculptor_and_glade_tiger";
		tiger.name = "Land 1 quest run: The Sculptor, the cow stone and the tiger chosen in the glade";
		tiger.description = "As quest.the_sculptor_and_glade, with the tiger in the glade pressed on twice in place of the "
		                    "ape, with no wait for a hint.";
		tiger.expected = "The tiger pressed on twice is chosen (ChooseYourCreatureFinished becomes 1), and the player's "
		                 "creature is a tiger. Unverified: that the press, aimed at the tiger 4.5 from the ape, picks the "
		                 "tiger.";
		std::erase_if(tiger.commands, [](const Command& c) { return c.kind == Kind::WaitText && c.value == 4108; });
		for (auto& command : tiger.commands)
		{
			if (command.thing.has_value() && command.thing->point == k_GladeApe.point)
			{
				command.thing = k_GladeTiger;
			}
		}
		all.push_back(std::move(tiger));
	}

	// The glade alone, as a new game that skips to the creature's choice reaches it (quest=SetupLand1/CreaturesInGlade):
	// the glade's scene let play, then the ape pressed on twice to choose it
	all.push_back({
	    .id = "quest.glade_choice",
	    .name = "Land 1 quest run: the choice in the glade",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start of the glade's script. It lets the glade's scene play, then presses "
	                   "on the ape twice to choose it.",
	    .expected = "The ape pressed on twice is chosen (ChooseYourCreatureFinished becomes 1).",
	    .commands =
	        {
	            ClickTexts(),
	            // the temple built, as the story has it by the glade: a quest run has only its plan. The creature's
	            // lessons need it, since the Leash of Learning hangs on one of its leash posts by the pen
	            {.kind = Kind::ScriptBuildBuilding, .point = k_Citadel, .amount = 1.0f},
	            {.kind = Kind::TempleBuilt, .built = 1.0f},
	            WaitTask("CreaturesInGlade"),
	            // the scene's last line (the evil advisor's "If rather small at the moment."), after which the hand is the
	            // player's again
	            WaitText(4104, true),
	            // the camera is left on the choosing view by the scene
	            {.kind = Kind::PointerTo, .delaySeconds = 3.0f, .thing = k_GladeApe},
	            {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = 3, .thing = k_GladeApe},
	            {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	            {.kind = Kind::PointerPress, .delaySeconds = 4.0f, .waitUntilFree = true, .value = 3, .thing = k_GladeApe},
	            {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	            WaitGlobal("ChooseYourCreatureFinished", 1.0f),
	        },
	    .onLand = true,
	});

	// Choose Your Creature's reminder replayed: once Sable's challenge has taken the quest's log entry, its scroll pressed
	// on again, and its reminder said by the advisor who owns the line
	{
		std::vector<Command> commands {
		    ClickTexts(),
		    WaitTask("ChooseYourCreature"),
		    {.kind = Kind::CameraTo,
		     .delaySeconds = 1.0f,
		     .eye = {k_ChooseScroll.x, 45.0f, k_ChooseScroll.y - 70.0f},
		     .look = {k_ChooseScroll.x, 10.0f, k_ChooseScroll.y}},
		};
		land2_quests::PressScroll(commands, k_ChooseScroll);
		// the challenge's cut-scene is over once the advisor starts watching for the stone to be taken; the entry's
		// reminder is then the first clue's line
		commands.push_back(WaitTask("AdvisorSpotsGateKey2"));
		constexpr uint32_t k_FirstClueLine = 4258;
		// Sable's cut-scene left the camera elsewhere: back on the scroll first
		commands.push_back({.kind = Kind::CameraTo,
		                    .delaySeconds = 1.0f,
		                    .eye = {k_ChooseScroll.x, 45.0f, k_ChooseScroll.y - 70.0f},
		                    .look = {k_ChooseScroll.x, 10.0f, k_ChooseScroll.y}});
		land2_quests::ReplayReminder(commands, k_ChooseScroll, k_FirstClueLine);
		commands.push_back(LogGlobals(k_TigerStoneGlobals, "ChooseYourCreature StandardReminder", 2.0f));
		all.push_back({
		    .id = "quest.cyc_reminder",
		    .name = "Land 1 quest run: Choose Your Creature's reminder replayed",
		    .facet = Facet::Story,
		    .description = "Played after a quest run's start (quest=SetupLand1/ChooseYourCreature). The gold scroll is "
		                   "pressed on and Sable's challenge let play; then the scroll is pressed on again.",
		    .expected = "The second press replays the entry's reminder: the good advisor steps out and says 4258.",
		    .commands = std::move(commands),
		    .onLand = true,
		});
	}

	// The Creature's Learning: the trainer's five lessons, started as CreatureDevelopmentSet runs them (the land's
	// control script runs the same five in the same order). The pen's scroll is pressed on for each lesson after the
	// first; the creature is held and stroked, fed, held and slapped, put on the Leash of Learning and pulled to the
	// tree, sent to the cow, and tied to the tree with a double click
	std::vector<Command> learning {
	    ClickTexts(),
	    // [shortcut] the temple built, as the story has it before the glade (its builders raise it in the land's first
	    // tutorial, which a quest run doesn't play): a quest run has only its plan. A temple's leash posts show, and can
	    // be tapped, only once it is fully built, and the leash lesson waits for the Leash of Learning picked at its post
	    {.kind = Kind::ScriptBuildBuilding, .point = k_Citadel, .amount = 1.0f},
	    {.kind = Kind::TempleBuilt, .built = 1.0f},
	    {.kind = Kind::StartScript, .script = "CreatureDevelopmentSet"},
	    WaitTask("CreatureDevSeeHome"),
	    LogGlobals(k_LessonGlobals, k_LessonScripts),

	    // ---- Lesson 1, the new home: no scroll to press; the cut-scene plays and its texts are clicked on. Then the
	    // creature is held for over two seconds (a locked hold of it) and stroked within two minutes (a stroke's
	    // strength above 0 gives 3858)
	    // the trainer's line once the cut-scene is over, then the nag starts as the hold is waited for
	    WaitText(6866, true),
	    WaitTask("CreatureDevInterimReminder"),
	    // [camera] the pen from the west, as the lesson's own last view of it looks
	    {.kind = Kind::CameraTo,
	     .delaySeconds = 1.0f,
	     .eye = {1872.0f, 14.0f, 2532.0f},
	     .look = {k_CreatureHome.x, 3.0f, k_CreatureHome.y}},
	    // [real] the Action button pressed on the creature and held: the hand's locked select of its own creature
	    {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .thing = k_MyCreature},
	    {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = 3, .thing = k_MyCreature},
	    // held past the lesson's two-second test, through its two lines (3857, 3861)
	    WaitText(3861, true),
	    // [real] the held hand moved gently to and fro over the body: strokes, given to the creature's mind as the
	    // hand lets go
	    {.kind = Kind::PointerSweep, .delaySeconds = 0.5f, .point = {0.03f, 0.0f}, .amount = 0.8f},
	    {.kind = Kind::PointerSweep, .delaySeconds = 0.1f, .point = {-0.03f, 0.0f}, .amount = 0.8f},
	    {.kind = Kind::PointerSweep, .delaySeconds = 0.1f, .point = {0.03f, 0.0f}, .amount = 0.8f},
	    {.kind = Kind::PointerSweep, .delaySeconds = 0.1f, .point = {-0.03f, 0.0f}, .amount = 0.8f},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.5f, .value = 3},
	    // the stroke's line (3858; a slap would give 3859), then the trainer leaves (3860)
	    WaitText(3860, true),
	    LogGlobals(k_LessonGlobals, "CreatureDevSeeHome CreatureDevLearnToEat"),

	    // ---- Lesson 2, learning to eat: after the 31 s pause the trainer walks out and calls until the scroll or she
	    // is clicked
	    WaitTask("CreatureDevelopmentHighlightNotify"),
	    // [camera]
	    {.kind = Kind::CameraTo,
	     .delaySeconds = 1.0f,
	     .eye = {1870.0f, 15.0f, 2525.0f},
	     .look = {k_PenScroll.x, 6.0f, k_PenScroll.y}},
	    // [real] the scroll pressed on with the hand, as the quests before press theirs
	    {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = k_PenScroll, .value = 1},
	    {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = 3, .thing = k_PenScrollPick},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	    // the cut-scene's last line (3864), then the advisors' comments on what the hand is over start
	    WaitText(3864, true),
	    WaitTask("CheckForCommentOnFoodItems"),
	    // [shortcut] a villager of the Norse village put straight into the hand (a store's food pile can't be held): the
	    // lesson waits for anything held within 50 of the creature, and for any eating
	    {.kind = Kind::HandTake, .delaySeconds = 3.0f, .thing = k_FoodVillager},
	    // "Give him the food by keeping your hand in front of him" (3865), said to its end as the script's wait until
	    // read takes it: only then does the lesson set the creature wanting only food, so a gift before it would meet the
	    // creature's own desires (a sad creature tosses it away)
	    {.kind = Kind::WaitText, .waitUntilFree = true, .value = 3865, .read = true, .voice = true},
	    // [real] the hand moved in front of the creature: a gift is called off as soon as the hand is too far from
	    // where the creature takes it
	    {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .thing = k_MyCreatureFeet},
	    // [hand] the hand gives the creature what it holds, as the Action button held over it does; the pointer's way
	    // of giving (the press over the creature with something in the hand) is not checked to give rather than take
	    // hold of the creature
	    {.kind = Kind::HandGive, .delaySeconds = 1.0f},
	    // eaten once (the eating actions' counts), then the cut-scene (3867, 3866)
	    WaitText(3867, false),
	    WaitText(3866, true),
	    LogGlobals(k_LessonGlobals, "CreatureDevLearnToEat CreatureDevPunishment CreatureDevelopmentTrainerGoesBack"),

	    // ---- Lesson 3, punishment: after the 61 s pause, the scroll pressed on; the cut-scene has the creature throw
	    // the trainer (and waits for her to fly); then the creature is held and slapped (any change of the hand's
	    // stroke or slap strength after the lesson clears it counts)
	    WaitTask("CreatureDevelopmentHighlightNotify"),
	    // [camera]
	    {.kind = Kind::CameraTo,
	     .delaySeconds = 1.0f,
	     .eye = {1870.0f, 15.0f, 2525.0f},
	     .look = {k_PenScroll.x, 6.0f, k_PenScroll.y}},
	    // [real]
	    {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = k_PenScroll, .value = 1},
	    {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = 3, .thing = k_PenScrollPick},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	    // the cut-scene's last line (4040), read for four seconds before it is clicked on: clicked on at once, the
	    // trainer is sent back to her spot while she still flies from the throw, and a thing in flight takes no such
	    // order, so she would never get there
	    WaitText(4040, false),
	    {.kind = Kind::ClickTexts, .value = 0},
	    {.kind = Kind::ClickTexts, .delaySeconds = 4.0f, .value = 1},
	    WaitText(4040, true),
	    // [camera]
	    {.kind = Kind::CameraTo,
	     .delaySeconds = 4.0f,
	     .eye = {1872.0f, 14.0f, 2536.0f},
	     .look = {k_CreatureSpot.x, 3.0f, k_CreatureSpot.y}},
	    // [real] the creature held; the lesson says "Now slap him" once it finds it held (4042), which shows its
	    // wait has begun after the feedback was cleared. The hold waits for the lesson's first "Now slap him" nag
	    // (4041), which comes once the cut-scene is over: a press while the cut-scene still has the camera is lost
	    WaitText(4041, true),
	    {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .thing = k_MyCreature},
	    {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = 3, .thing = k_MyCreature},
	    WaitText(4042, true),
	    // [real] quick sweeps from side to side across the middle of the screen: slaps, a second after taking hold;
	    // no slow move, which would stroke
	    {.kind = Kind::PointerSweep, .delaySeconds = 1.5f, .point = {-0.3f, 0.0f}, .amount = 0.1f},
	    {.kind = Kind::PointerSweep, .delaySeconds = 0.1f, .point = {0.6f, 0.0f}, .amount = 0.1f},
	    {.kind = Kind::PointerSweep, .delaySeconds = 0.1f, .point = {-0.3f, 0.0f}, .amount = 0.1f},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.3f, .value = 3},
	    // the slap's lines (4043, 4046) or, when the sweeps cross the creature lengthwise and read as a stroke, the
	    // stroke's (4044, 4045): whichever was felt, the lesson then sends the trainer back
	    WaitTask("CreatureDevelopmentTrainerGoesBack"),
	    LogGlobals(k_LessonGlobals, "CreatureDevPunishment CreatureDevLeashIntro CreatureDevelopmentTrainerGoesBack"),

	    // ---- Lesson 4, the Leash of Learning: after the 61 s pause, the scroll pressed on; the Leash of Learning
	    // picked at its post (the hand's leash of the learning kind), put on the creature (the creature leashed), the
	    // creature pulled to within 20 of the tree, then sent to the cow until it holds it (what the creature holds)
	    WaitTask("CreatureDevelopmentHighlightNotify"),
	    // [camera]
	    {.kind = Kind::CameraTo,
	     .delaySeconds = 1.0f,
	     .eye = {1870.0f, 15.0f, 2525.0f},
	     .look = {k_PenScroll.x, 6.0f, k_PenScroll.y}},
	    // [real]
	    {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = k_PenScroll, .value = 1},
	    {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = 3, .thing = k_PenScrollPick},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	    // "Please click on it" (4051)
	    WaitText(4051, true),
	    // [camera] the leash post in the middle of the screen
	    {.kind = Kind::CameraTo,
	     .delaySeconds = 1.0f,
	     .eye = {1890.0f, 15.0f, 2545.0f},
	     .look = {k_LeashPost.x, k_LeashPostHeight, k_LeashPost.y}},
	    // [real] the post tapped with the pointer in the middle of the screen, as leash.double_click_tie aims at its
	    // pillar; a leash post has no script type for a pick, so the screen's middle is the only aim
	    {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = {0.5f, 0.5f}},
	    {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .value = 3},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.1f, .value = 3},
	    // "Good! Now click on your Creature." (4049)
	    WaitText(4049, true),
	    // [hand] the picked leash put on the creature, as the Action button's tap on it does; the pointer's press on
	    // the creature with the leash picked starts the hand's hold of it instead (the wait for a tap first is not
	    // ported in the hand)
	    {.kind = Kind::HandTapLeash, .delaySeconds = 1.0f},
	    // the leashed cut-scene, to its last line (4055)
	    WaitText(4055, true),
	    // the cut-scene over: the lesson's reminder starts as it gives the camera back, so the camera below is not
	    // undone by the cut-scene's own last move (from where the leash post's rope stands between the hand and the tree)
	    WaitTask("CreatureDevInterimReminder"),
	    // [camera] the pen and the tree in view, from east of the post
	    {.kind = Kind::CameraTo, .delaySeconds = 1.0f, .eye = {1925.0f, 35.0f, 2560.0f}, .look = {1955.0f, 0.0f, 2525.0f}},
	    // [real] the hand, with the leash, held 10 short of the tree on the creature's side, and the Action button
	    // tapped on the ground there: the creature walks to the point, and a second tap on its way makes it run, as the
	    // trainer advises (4055)
	    {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_LeashTree - glm::vec2(10.0f, 0.0f)},
	    {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = 3},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.1f, .value = 3},
	    {.kind = Kind::PointerPress, .delaySeconds = 2.0f, .value = 3},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.1f, .value = 3},
	    // the creature within 20 of the tree and the trainer at her spot by it: the cut-scene's first line (4056), then
	    // its last (4061)
	    WaitText(4056, false),
	    WaitText(4061, true),
	    {.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1},
	    // the cut-scene over: the lesson's reminder starts again as it gives the camera back
	    WaitTask("CreatureDevInterimReminder"),
	    // [camera] from south-east of the cow, so that the creature, come from the tree on the north, stands behind it
	    // rather than between the camera and the cow
	    {.kind = Kind::CameraTo,
	     .delaySeconds = 1.0f,
	     .eye = {1985.0f, 25.0f, 2470.0f},
	     .look = {k_CowPoint.x, 1.0f, k_CowPoint.y}},
	    // [real] the hand with the leash over the cow (the lesson lets it be picked up once the hand is within 10) and
	    // the Action button clicked on it: the leash's order on a thing; the camera has two seconds to arrive
	    {.kind = Kind::PointerTo, .delaySeconds = 2.0f, .thing = k_Cow},
	    {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .waitUntilFree = true, .value = 3, .thing = k_Cow},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.1f, .value = 3},
	    // the creature holds the cow: the cut-scene (4062 to 4064)
	    WaitText(4062, false),
	    WaitText(4064, true),
	    LogGlobals(k_LessonGlobals, "CreatureDevLeashIntro CreatureDevLeashAttachToHouse"),

	    // ---- Lesson 5, tying the leash: after the 31 s pause, the trainer by the tree and two scrolls, either pressed
	    // on (a click on either); then the creature tied to the tree with a double click (its leash tied to the tree)
	    WaitTask("CreatureDevLeashAttachToHouse"),
	    // [real] the leash shaken off the hand first, so that the press on the scroll is a plain tap rather than the
	    // leash's order on a thing (the lesson tells of the shake in 4064)
	    {.kind = Kind::LeashShake, .delaySeconds = 1.0f},
	    WaitTask("CreatureDevelopmentHighlightNotifyTwo"),
	    // [camera]
	    {.kind = Kind::CameraTo,
	     .delaySeconds = 1.0f,
	     .eye = {1870.0f, 15.0f, 2525.0f},
	     .look = {k_PenScroll.x, 6.0f, k_PenScroll.y}},
	    // [real] the pen's scroll, the lesson's second
	    {.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = k_PenScroll, .value = 1},
	    {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = 3, .thing = k_PenScrollPick},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
	    // "With the Leash attached to your hand, move it over the tree." (4068)
	    WaitText(4068, true),
	    // [hand] the creature leashed again, as in lesson 4
	    {.kind = Kind::HandTapLeash, .delaySeconds = 1.0f},
	    // [camera]
	    {.kind = Kind::CameraTo,
	     .delaySeconds = 1.0f,
	     .eye = {1940.0f, 20.0f, 2540.0f},
	     .look = {k_LeashTree.x, 2.0f, k_LeashTree.y}},
	    // [real] the hand over the tree's foot and the Action button clicked, then clicked again as a double click, as
	    // leash.double_click_tie ties its leash to a pillar
	    {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_LeashTree},
	    {.kind = Kind::PointerPress, .delaySeconds = 2.0f, .value = 3},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.1f, .value = 3},
	    {.kind = Kind::PointerDoubleClick, .delaySeconds = 0.1f},
	    {.kind = Kind::PointerRelease, .delaySeconds = 0.1f, .value = 3},
	    {.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1},
	    // tied: the cut-scene (4070), the farewell and the good advisor's last line (6096)
	    WaitText(4070, false),
	    WaitText(6096, true),
	    // the set is done once the last lesson returns
	    WaitTask("CreatureDevelopmentSet", static_cast<size_t>(testbed_land_timeline::TaskWait::Finished)),
	    LogGlobals(k_LessonGlobals, k_LessonScripts, 2.0f),
	};
	// The same lessons with the creature also held and stroked as soon as it is given the food, while it may still hold
	// it: a stroke for holding something in the eating lesson's stage teaches it to eat what it holds
	auto learningEatStroke = learning;
	if (const auto give = std::ranges::find_if(learningEatStroke, [](const Command& c) { return c.kind == Kind::HandGive; });
	    give != learningEatStroke.end())
	{
		const std::vector<Command> stroke {
		    {.kind = Kind::PointerTo, .delaySeconds = 0.3f, .thing = k_MyCreature},
		    {.kind = Kind::PointerPress, .delaySeconds = 0.2f, .value = 3, .thing = k_MyCreature},
		    {.kind = Kind::PointerSweep, .delaySeconds = 0.5f, .point = {0.03f, 0.0f}, .amount = 0.8f},
		    {.kind = Kind::PointerSweep, .delaySeconds = 0.1f, .point = {-0.03f, 0.0f}, .amount = 0.8f},
		    {.kind = Kind::PointerSweep, .delaySeconds = 0.1f, .point = {0.03f, 0.0f}, .amount = 0.8f},
		    {.kind = Kind::PointerSweep, .delaySeconds = 0.1f, .point = {-0.03f, 0.0f}, .amount = 0.8f},
		    {.kind = Kind::PointerRelease, .delaySeconds = 0.5f, .value = 3},
		};
		learningEatStroke.insert(std::next(give), stroke.begin(), stroke.end());
	}
	all.push_back({
	    .id = "quest.the_creatures_learning_eat_stroke",
	    .name = "Land 1 quest run: The Creature's Learning, the creature stroked as it is given the food",
	    .facet = Facet::Story,
	    .description = "As quest.the_creatures_learning, and in the eating lesson the creature is held and stroked just "
	                   "after the food in the hand is given to it.",
	    .expected = "As quest.the_creatures_learning; the stroke comes while the creature holds the food, so it learns to "
	                "eat what it holds and eats it. Unverified: that the stroke lands before it has eaten.",
	    .commands = std::move(learningEatStroke),
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.the_creatures_learning",
	    .name = "Land 1 quest run: The Creature's Learning, the trainer's five lessons",
	    .facet = Facet::Story,
	    .description = "Played after quest.the_sculptor_and_glade in the same quest run, with the ape the player's creature. "
	                   "It starts CreatureDevelopmentSet, clicks the texts, holds the creature and strokes it, presses on "
	                   "the pen's scroll for each later lesson, gives the creature a food pile put in the hand, holds and "
	                   "slaps it, taps the Leash of Learning's post, leashes the creature, pulls it to the tree, sends it "
	                   "to the cow, shakes the leash off, presses on the pen's scroll again, leashes it and double-clicks "
	                   "the tree.",
	    .expected = "Each lesson ends on what it waits for: the stroke (3858, then 3860), the food eaten (3867), the slap "
	                "(4043, 4046), the leash picked (4049), the creature leashed and at the tree (4056), holding the cow "
	                "(4062), tied to the tree (4070), and the farewell (6096). CreatureDevelopmentSet finishes; the end "
	                "check logs TrainerDeleted=0 and the five lessons not running. Unverified: "
	                "that the forced throw makes the trainer fly (the punishment lesson waits for it), and that the "
	                "hand's sweeps give a stroke and a slap.",
	    .commands = std::move(learning),
	    .onLand = true,
	});
	// The eating lesson's scroll pressed in a game loaded from a save made before it, with the creature as the save left
	// it (busy pointing the scroll out to the player, as a creature waiting for its lesson does): its two presses, soon
	// after the load and a few seconds later
	const auto addLoadedLesson = [&all](std::string_view id, float wait) {
		// past the load at frame 300 of a 16 ms step
		constexpr float k_AfterTheLoadSeconds = 8.0f;
		std::vector<Command> commands {
		    ClickTexts(),
		    // [camera]
		    {.kind = Kind::CameraTo,
		     .delaySeconds = k_AfterTheLoadSeconds,
		     .eye = {1870.0f, 15.0f, 2525.0f},
		     .look = {k_PenScroll.x, 6.0f, k_PenScroll.y}},
		    // [real] the scroll pressed on with the hand
		    {.kind = Kind::PointerTo, .delaySeconds = wait, .point = k_PenScroll, .value = 1},
		    {.kind = Kind::PointerPress, .delaySeconds = 0.5f, .waitUntilFree = true, .value = 3, .thing = k_PenScrollPick},
		    {.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = 3},
		    LogGlobals(k_LessonGlobals, "CreatureDevLearnToEat", 30.0f),
		    LogGlobals(k_LessonGlobals, "CreatureDevLearnToEat", 30.0f),
		    LogGlobals(k_LessonGlobals, "CreatureDevLearnToEat", 30.0f),
		};
		all.push_back({
		    .id = id,
		    .name = "Land 1: the eating lesson's scroll pressed in a game loaded just before it",
		    .facet = Facet::Story,
		    .description = "Played after a load of a Land 1 save whose eating lesson waits on its scroll (nat_load.sh with "
		                   "NAT_TIMELINE on Land1.txt): 8 seconds in, past the load, the camera is put over the pen's "
		                   "scroll and the hand presses on it, at once or 6 seconds later; then the lesson's state is "
		                   "logged for a minute and a half.",
		    .expected = "The lesson's cut-scene walks the creature to its place by the trainer and goes on (text 3862 on), "
		                "whatever the creature was doing as the scroll was pressed.",
		    .commands = std::move(commands),
		    .onLand = true,
		});
	};
	addLoadedLesson("quest.the_creatures_learning_eat_scroll_loaded_soon", 0.5f);
	addLoadedLesson("quest.the_creatures_learning_eat_scroll_loaded_later", 6.0f);

	// MISSING: none. Every lesson can be driven with existing kinds; the steps not driven by the player's own input are
	// the food (HandTake, a shortcut), the giving (HandGive) and the two leashings (HandTapLeash), marked
	// above. Kinds that would make them real inputs: a pick of the temple's leash posts for PointerTo (a post has no
	// script type, so it is aimed at the screen's middle), and the hand taking food from the village store under a held
	// press (the pointer path, not a command, is what is unchecked there).
	// Land 2's gods with their minds on, traced: each turn of Khazar's and Lethys's minds writes one line to the log, what
	// their hands did, the queued action they forced and what their weighing chose (a debug control: the trace is off
	// in play)
	all.push_back({
	    .id = "story.land2_computer_minds",
	    .name = "Land 2: the gods' minds, traced",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 from its start. The traces of the two computer players' minds are switched on, "
	                   "and the texts are clicked on; nothing else is done, so the land's scripts and the gods' own minds "
	                   "play as they would.",
	    .expected = "A line a turn for each god whose mind is on, free and not held: its hand's steps, the queued action it "
	                "forced, or what its weighing chose; a chosen node whose action openblack lacks is told in a debug line. "
	                "The lines give the actions the gods choose, by how often.",
	    .commands =
	        {
	            ClickTexts(),
	            {.kind = Kind::TraceComputerMind, .player = PlayerNames::PLAYER_TWO, .value = 1},
	            {.kind = Kind::TraceComputerMind, .player = PlayerNames::PLAYER_THREE, .value = 1},
	            LogGlobals("LandNumber", "LandControl2", 1.0f),
	        },
	    .onLand = true,
	});

	// The same traces as the first thing of a land timeline, so that a quest run after it logs every turn of the gods'
	// minds from the land's start (a debug control: the trace is off in play)
	all.push_back({
	    .id = "story.land2_computer_minds_first",
	    .name = "Land 2: the gods' minds traced first",
	    .facet = Facet::Story,
	    .description = "Put first in a land timeline on Land 2: the traces of the two computer players' minds are switched "
	                   "on at once, and the timeline goes on to the next scene; nothing else is done.",
	    .expected = "From then on a line a turn for each god whose mind is on, free and not held, as in "
	                "story.land2_computer_minds: the lines give every action the gods choose on the land, by how often.",
	    .commands =
	        {
	            {.kind = Kind::TraceComputerMind, .player = PlayerNames::PLAYER_TWO, .value = 1},
	            {.kind = Kind::TraceComputerMind, .player = PlayerNames::PLAYER_THREE, .value = 1},
	        },
	    .onLand = true,
	});

	// Land 1's two gold scrolls played through the real input path (tools/checks/realinput/lost_brother_*.txt and
	// quarry_rock.txt through tools/checks/real_input_tap.sh): each timeline only clicks the texts, waits for the quests'
	// tasks and puts the camera where the player's acts are aimed, over a point (40 above the ground and 60 back, the
	// point at the middle of the screen and the ground under it at (512, 410)) or behind a person (the follow shot, a
	// villager's middle near (512, 449)); it has no pointer commands, so the replayed mouse is the hand's
	const auto overPoint = [](glm::vec2 at, float delay) {
		return Command {
		    .kind = Kind::CameraTo, .delaySeconds = delay, .eye = {at.x, 40.0f, at.y - 60.0f}, .look = {at.x, 3.0f, at.y}};
	};
	const auto follow = [](ThingNear thing, float delay) {
		return Command {.kind = Kind::CameraFollow, .delaySeconds = delay, .amount = 1.0f, .thing = thing};
	};
	const auto letGo = [](float delay) { return Command {.kind = Kind::CameraFollow, .delaySeconds = delay, .value = 1}; };
	// The sister by her soap box, and the brother wherever he lies once thrown or carried (the only Norse farmer within
	// reach of his sick bed)
	constexpr ThingNear k_LostSister {
	    .type = script::ObjectType::Villager, .subtype = 49, .point = {1700.36f, 2592.6f}, .radius = 12.0f};
	constexpr ThingNear k_BrotherFar {
	    .type = script::ObjectType::Villager, .subtype = 52, .point = {1368.27f, 2568.31f}, .radius = 300.0f};
	// Where the good advisor's look for the brother is seen from (the spot by the pass on the screen, the camera within
	// 200 of the sister), where the stone is handed over, and the brother's sick bed
	constexpr glm::vec2 k_PassView {1590.0f, 2600.0f};
	constexpr glm::vec2 k_GivenStone {1704.38f, 2594.82f};
	constexpr glm::vec2 k_SickBed {1368.27f, 2568.31f};
	constexpr std::string_view k_LostBrotherGlobals =
	    "LostBrotherFinished LostBrotherKeyTaken LostBrotherGoingHome GateKey1Present GateKey2Present";
	constexpr std::string_view k_LostBrotherScripts =
	    "LostBrother LostBrotherAdvisorSpottedHim LostBrotherQuickly LostBrotherDead LostBrotherDeadSisterFoundHim "
	    "LostBrotherReunitedAwayFromHouse GiveReward ChooseYourCreature";
	all.push_back({
	    .id = "realinput.lost_brother_reunion",
	    .name = "Land 1 quest run: the tiger stone, the lost brother carried to his sister and the ape stone, by hand",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start (quest=SetupLand1/ProtectGateKeysFlag=1/ProtectGateKeys/"
	                   "ChooseYourCreature), with the player's mouse from a recording. The timeline clicks the texts and "
	                   "only places the camera: over Choose Your Creature's scroll, the tiger stone and the plinth; over The "
	                   "Lost Brother's house; over the pass once its scene is over, then behind the brother, then behind "
	                   "his sister; over the handed-over ape stone, and over the plinth.",
	    .expected = "The tiger stone goes into the plinth and The Lost Brother starts; the house pressed on plays its scene; "
	                "both advisors point the brother out; carried to his sister she turns to him, and laid by her they "
	                "are reunited and the ape stone is given; taken to the plinth it goes in, GateKey1Present 1.",
	    .commands =
	        {
	            ClickTexts(),
	            {.kind = Kind::LogGlobals, .value = 30, .global = k_LostBrotherGlobals, .script = k_LostBrotherScripts},
	            WaitTask("ChooseYourCreature"),
	            overPoint(k_ChooseScroll, 1.0f),
	            WaitTask("AdvisorSpotsGateKey2"),
	            overPoint(k_TigerStone.point, 1.0f),
	            overPoint(k_Plinth, 6.0f),
	            WaitTask("LostBrother"),
	            overPoint(k_LostBrotherHouse, 1.0f),
	            WaitTask("LostBrotherAdvisorSpottedHim"),
	            overPoint(k_PassView, 1.0f),
	            follow(k_LostBrother, 20.0f),
	            letGo(34.0f),
	            follow(k_LostSister, 5.0f),
	            letGo(12.0f),
	            {.kind = Kind::WaitGlobal,
	             .waitUntilFree = true,
	             .amount = 0.0f,
	             .global = "LostBrotherFinished",
	             .compare = Compare::NotEqual},
	            overPoint(k_GivenStone, 6.0f),
	            overPoint(k_Plinth, 9.0f),
	            LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 10.0f),
	        },
	    .onLand = true,
	});
	all.push_back({
	    .id = "realinput.lost_brother_deaths",
	    .name = "Land 1 quest run: the lost brother thrown until he dies, and his body taken to his sister, by hand",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start (quest=SetupLand1/ProtectGateKeysFlag=1/ProtectGateKeys/"
	                   "LostBrother), with the player's mouse from a recording. The timeline clicks the texts and only "
	                   "places the camera: over the house, behind the brother once the scene is over, over his sick bed for "
	                   "the first throw, behind him again after each throw, then behind his body and behind his sister.",
	    .expected = "Hurt by the first throw, the evil advisor tells the player to get him home quickly and he groans; once "
	                "dead the camera follows his body, the record goes to 50% and the evil advisor points at the body; "
	                "laid by his sister she mourns him and gives the stone, and once out of view she goes back to the village.",
	    .commands =
	        {
	            ClickTexts(),
	            {.kind = Kind::LogGlobals, .value = 30, .global = k_LostBrotherGlobals, .script = k_LostBrotherScripts},
	            WaitTask("LostBrother"),
	            overPoint(k_LostBrotherHouse, 1.0f),
	            WaitTask("LostBrotherAdvisorSpottedHim"),
	            follow(k_LostBrother, 1.0f),
	            letGo(12.0f),
	            overPoint(k_SickBed, 3.0f),
	            follow(k_BrotherFar, 6.0f),
	            letGo(14.0f),
	            follow(k_BrotherFar, 6.0f),
	            letGo(14.0f),
	            follow(k_BrotherFar, 6.0f),
	            letGo(4.0f),
	            follow(k_BrotherFar, 31.5f),
	            letGo(10.0f),
	            follow(k_LostSister, 3.0f),
	            letGo(9.0f),
	            // away from both once her scene is over, so that she goes back to the village out of view
	            overPoint(k_SickBed, 30.0f),
	            LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 30.0f),
	        },
	    .onLand = true,
	});
	all.push_back({
	    .id = "realinput.lost_brother_deaths_look_away",
	    .name = "Land 1 quest run: the lost brother thrown until he dies, his body taken to his sister, then the camera away",
	    .facet = Facet::Story,
	    .description =
	        "Played after a quest run's start (quest=SetupLand1/ProtectGateKeysFlag=1/ProtectGateKeys/"
	        "LostBrother), with the player's mouse from a recording. The timeline clicks the texts and only "
	        "places the camera: over the house, behind the brother once the scene is over, over his sick bed for "
	        "the first throw, behind him again after each throw, then behind his body and behind his sister; once the "
	        "quest is finished, over his sick bed, far from both.",
	    .expected = "Hurt by the first throw, the evil advisor tells the player to get him home quickly and he groans; once "
	                "dead the camera follows his body, the record goes to 50% and the evil advisor points at the body; "
	                "laid by his sister she mourns him and gives the stone, and once out of view she goes back to the village.",
	    .commands =
	        {
	            ClickTexts(),
	            {.kind = Kind::LogGlobals, .value = 30, .global = k_LostBrotherGlobals, .script = k_LostBrotherScripts},
	            WaitTask("LostBrother"),
	            overPoint(k_LostBrotherHouse, 1.0f),
	            WaitTask("LostBrotherAdvisorSpottedHim"),
	            follow(k_LostBrother, 1.0f),
	            letGo(12.0f),
	            overPoint(k_SickBed, 3.0f),
	            follow(k_BrotherFar, 6.0f),
	            letGo(14.0f),
	            follow(k_BrotherFar, 6.0f),
	            letGo(14.0f),
	            follow(k_BrotherFar, 6.0f),
	            letGo(4.0f),
	            follow(k_BrotherFar, 31.5f),
	            letGo(10.0f),
	            follow(k_LostSister, 3.0f),
	            letGo(9.0f),
	            // once her scene is over and its camera has come back, away from both, so that she goes back to the
	            // village out of view
	            WaitGlobal("LostBrotherFinished", 111.0f),
	            overPoint(k_SickBed, 2.0f),
	            LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 30.0f),
	        },
	    .onLand = true,
	});
	// The sister wherever she lies once thrown (the only Norse woman of her kind within reach of her soap box)
	constexpr ThingNear k_SisterFar {
	    .type = script::ObjectType::Villager, .subtype = 49, .point = {1700.36f, 2592.6f}, .radius = 300.0f};
	all.push_back({
	    .id = "realinput.lost_brother_sister_death",
	    .name = "Land 1 quest run: the lost brother's sister thrown until she dies, by hand",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start (quest=SetupLand1/ProtectGateKeysFlag=1/ProtectGateKeys/"
	                   "LostBrother), with the player's mouse from a recording. The timeline clicks the texts and only "
	                   "places the camera: over the house, behind the sister once the scene is over, over her soap box for "
	                   "the first throw and behind her again after each throw, then waits two and a half minutes.",
	    .expected = "Once dead the camera follows her body and the record goes to 50% with its reminder; two minutes "
	                "later the brother dies where he is and the record goes to 75%, the stone still in the house.",
	    .commands =
	        {
	            ClickTexts(),
	            {.kind = Kind::LogGlobals, .value = 30, .global = k_LostBrotherGlobals, .script = k_LostBrotherScripts},
	            WaitTask("LostBrother"),
	            overPoint(k_LostBrotherHouse, 1.0f),
	            WaitTask("LostBrotherAdvisorSpottedHim"),
	            follow(k_LostSister, 1.0f),
	            letGo(12.0f),
	            overPoint(k_LostSister.point, 3.0f),
	            follow(k_SisterFar, 6.0f),
	            letGo(14.0f),
	            follow(k_SisterFar, 6.0f),
	            letGo(14.0f),
	            follow(k_SisterFar, 6.0f),
	            letGo(4.0f),
	            LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 150.0f),
	        },
	    .onLand = true,
	});
	// The tree 5 south of the sister's house (Land1.txt's CREATE_NEW_TREE), thrown north at the house
	constexpr glm::vec2 k_HouseTree {1715.76f, 2587.58f};
	all.push_back({
	    .id = "realinput.lost_brother_house",
	    .name = "Land 1 quest run: a tree thrown at the lost brother's sister's house, by hand",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start (quest=SetupLand1/ProtectGateKeysFlag=1/ProtectGateKeys/"
	                   "LostBrother), with the player's mouse from a recording. The timeline clicks the texts and only "
	                   "places the camera: over the house, then over the tree south of it once the scene is over, for "
	                   "the take and the throw, then over the house for a minute.",
	    .expected = "Hit below three quarters of its health while the sister has the stone, the house plays the break-in "
	                "scene: she waves for attention and hands the stone over, the record at 50%.",
	    .commands =
	        {
	            ClickTexts(),
	            {.kind = Kind::LogGlobals, .value = 30, .global = k_LostBrotherGlobals, .script = k_LostBrotherScripts},
	            WaitTask("LostBrother"),
	            overPoint(k_LostBrotherHouse, 1.0f),
	            WaitTask("LostBrotherAdvisorSpottedHim"),
	            overPoint(k_HouseTree, 1.0f),
	            overPoint(k_LostBrotherHouse, 12.0f),
	            LogGlobals(k_LostBrotherGlobals, k_LostBrotherScripts, 60.0f),
	        },
	    .onLand = true,
	});
	// The quarry's blank rock thrown from south of the gates at them, landing by the plinth
	constexpr glm::vec2 k_GatesThrow {1777.0f, 2770.0f};
	all.push_back({
	    .id = "realinput.quarry_rock",
	    .name = "Land 1 quest run: the quarry's blank rock thrown at the creature gates, by hand",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start (quest=SetupLand1/ProtectGateKeysFlag=1/ProtectGateKeys/"
	                   "ChooseYourCreature), with the player's mouse from a recording. The timeline clicks the texts and "
	                   "only places the camera: over the gold scroll, over the quarry's rock once Sable's challenge is over, "
	                   "south of the gates for the throw, then over the plinth for a minute and a half.",
	    .expected = "The press starts Sable's scene; the rock thrown at the gates hits them (the good advisor's line on "
	                "battering the gates); landing within 20 of the plinth Sable comes out puzzled; a minute after it was "
	                "dropped it goes back to the quarry.",
	    .commands =
	        {
	            ClickTexts(),
	            {.kind = Kind::LogGlobals,
	             .value = 30,
	             .global = "GateKey2Present",
	             .script = "ChooseYourCreature ProtectQuarryRock RemindAboutQuarryRock"},
	            WaitTask("ChooseYourCreature"),
	            overPoint(k_ChooseScroll, 1.0f),
	            WaitTask("AdvisorSpotsGateKey2"),
	            overPoint(k_QuarryRock.point, 1.0f),
	            overPoint(k_GatesThrow, 5.0f),
	            overPoint(k_Plinth, 4.0f),
	            LogGlobals("GateKey2Present", "ChooseYourCreature ProtectQuarryRock RemindAboutQuarryRock", 95.0f),
	        },
	    .onLand = true,
	});
	// The Sculptor given his rock, then taken from it by the hand and put down away from it, by hand; where he stands
	// at the rock laid by his house
	constexpr glm::vec2 k_SculptorAtRock {1775.3f, 2690.3f};
	all.push_back({
	    .id = "realinput.sculptor_moved",
	    .name = "Land 1 quest run: the sculptor taken from his rock and put down away from it, by hand",
	    .facet = Facet::Story,
	    .description = "Played after quest.the_lost_brother in the same quest run, with the player's mouse from a "
	                   "recording. The timeline clicks the texts and only places the camera: over The Sculptor's scroll, "
	                   "over the quarry's blank rock once his scene is over, over the sculptor's house for the rock to be "
	                   "laid by him, then over the sculptor at the rock for a minute and a half.",
	    .expected = "The rock laid by him, he walks to it and starts on it; taken and put down away from it, he walks back "
	                "to it facing the way he walks.",
	    .commands =
	        {
	            ClickTexts(),
	            {.kind = Kind::LogGlobals,
	             .value = 30,
	             .global = "CreatureRetrieveFinished StartedSculpting Sculpting",
	             .script = "TheSculptor CreatureRetrieveRockReturned SculptorSculpting"},
	            WaitTask("TheSculptor"),
	            overPoint(k_SculptorScroll, 1.0f),
	            overPoint(k_QuarryRock.point, 45.0f),
	            overPoint(k_Sculptor + glm::vec2(5.0f, 0.0f), 5.0f),
	            overPoint(k_SculptorAtRock, 20.0f),
	            LogGlobals("CreatureRetrieveFinished StartedSculpting Sculpting",
	                       "TheSculptor CreatureRetrieveRockReturned SculptorSculpting", 90.0f),
	        },
	    .onLand = true,
	});
}

testbed_scenarios::QuestChapter::QuestChapter(std::vector<testbed_land_timeline::QuestScript> scripts)
    : _scripts(std::move(scripts))
{
	_name = "Quest run:";
	for (const auto& script : _scripts)
	{
		_name += " " + script.name;
	}
	_scenario = {
	    .id = "quest",
	    .name = _name,
	    .facet = Facet::Story,
	    .description = "A land entry's quest=: the land's story script is not started; these are, one after the other.",
	    .onLand = true,
	};
	for (size_t i = 0; i < _scripts.size(); ++i)
	{
		const std::string_view script = _scripts[i].name;
		if (_scripts[i].globalValue.has_value())
		{
			_scenario.commands.push_back({.kind = Kind::SetGlobal, .amount = *_scripts[i].globalValue, .global = script});
			continue;
		}
		_scenario.commands.push_back({.kind = Kind::StartScript, .script = script, .scriptArguments = _scripts[i].arguments});
		// a started script's task is there at once, before the scripts run: the next starts once none of it is left
		// (a script may end within its first turn, before a wait could see it running)
		if (i + 1 < _scripts.size() && !_scripts[i].background)
		{
			_scenario.commands.push_back(WaitTask(script, static_cast<size_t>(testbed_land_timeline::TaskWait::NotRunning)));
		}
	}
}
