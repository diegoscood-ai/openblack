/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// Leave through the vortex, Land 2's exit, as a quest run: started directly, the film of Lethys's temple falling and
// the vortex opening plays, then the gold scroll over the vortex is pressed on with the hand, which dives the camera in
// and ends the land's story. The points are map coordinates, taken from the place the challenge script names; not yet
// seen in a running game.
//
// The same exit as the story reaches it, as chapters of a story run on Land 1 (story_chain.sh, the start-of-game
// question answered to skip everything): the story's own top script carries the game from Land 1's skip branch to
// Land 2, and Land 2's control script starts Khazar's death, Lethys's theft of the creature and the exit itself as the
// land's state allows, then loads Land 3. Two things stand in for the player's play: Lethys's three towns are won by
// a gift of belief, and his temple's heart is brought down to a twentieth of its life, as the player's blows would
// once he has no towns to pass them on to.

#include <cstddef>
#include <cstdint>

#include <array>
#include <initializer_list>
#include <string_view>
#include <utility>
#include <vector>

#include "TestbedLand2Quests.h"
#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;
using namespace openblack::testbed_scenarios::land2_quests;

namespace
{
/// The vortex where Lethys's temple stood, and its scroll, raised 20 above it
constexpr glm::vec2 k_Vortex {1061.107f, 3597.965f};
constexpr float k_ScrollRaised = 20.0f;
/// How long a chapter played after a quick load waits before it acts: past the load at frame 300 of a 16 ms step
constexpr float k_AfterTheLoadSeconds = 8.0f;
/// Khazar's Miracle Challenge scroll, at the spot his worship lesson's end gives it, raised 6 above it (as
/// TestbedQuestKhazarsShield.cpp has it)
constexpr glm::vec2 k_MiracleChallengeScroll {3334.112f, 3165.987f};
constexpr float k_MiracleChallengeScrollHeight = 6.0f;
/// How long the land is watched, Khazar busy in his challenges, once Lethys's towns are won
constexpr float k_HeldWatchSeconds = 90.0f;
/// The island hut of Khazar's Shield Challenge, where the challenge's scroll is made (as TestbedQuestKhazarsShield.cpp has
/// it)
constexpr glm::vec2 k_ShieldChallengeHut {3619.57f, 3457.72f};
/// The middle target hut of Khazar's Fireball Challenge, where that challenge's scroll is made (as
/// TestbedQuestKhazarsFireball.cpp has it)
constexpr glm::vec2 k_FireballChallengeHut {3428.18f, 2975.42f};
/// What the held chapter logs: Khazar's busy and gone flags, and the control script, his death and the challenges
constexpr std::string_view k_HeldGlobals = "KhazarInScript KhazarGone";
constexpr std::string_view k_HeldScripts =
    "LandControl2 KillKhazarMain MiracleChallenges PhysicalShieldChallenge FireBallChallenge";
/// The challenge the scroll is made for
constexpr size_t k_Challenge = 59;
constexpr std::string_view k_VortexGlobals = "VortexOpen LeavingLandTwo";
constexpr std::string_view k_VortexScripts = "LeaveThroughVortexL2 ChallengeHighlightNotify";

/// Land 1's vortex in the skip branch, and its scroll raised 20 above it; the camera put south of it, looking at it, as
/// the Land 1 quest run puts it
constexpr glm::vec2 k_FirstVortex {1700.2275f, 2520.1829f};
constexpr glm::vec3 k_FirstVortexEye {k_FirstVortex.x, 40.0f, k_FirstVortex.y - 60.0f};
constexpr glm::vec3 k_FirstVortexLook {k_FirstVortex.x, 25.0f, k_FirstVortex.y};
/// Lethys's three towns, where the land makes them
constexpr std::array k_LethysTowns {glm::vec2 {1800.44f, 3024.32f}, glm::vec2 {1258.37f, 3022.56f},
                                    glm::vec2 {1333.36f, 3379.90f}};
/// The belief in the player a town of Lethys's takes to be won: more than the most the land lets it hold in Lethys
/// (three quarters), so its next fold makes it the player's
constexpr float k_WinningBelief = 2.0f;
/// The towns on the way from the player's home to Lethys's, each won in turn by the hand from the influence of those
/// before it: the Indian village by the store (12), the Indian village west of it (10), the Indian village beyond (11),
/// the Celtic village by it (14), the neutral Celtic village by Lethys (8), then Lethys's three, nearest first (4, 5, 3)
constexpr std::array k_TownsOnTheWayToLethys {glm::vec2 {2862.58f, 3448.27f}, glm::vec2 {2761.49f, 3102.94f},
                                              glm::vec2 {2196.11f, 3096.86f}, glm::vec2 {2134.70f, 3010.71f},
                                              glm::vec2 {1929.16f, 3166.76f}, glm::vec2 {1800.44f, 3024.32f},
                                              glm::vec2 {1333.36f, 3379.90f}, glm::vec2 {1258.37f, 3022.56f}};
/// How many food miracles are poured towards each town, how long each, and the pause before the next: the by-hand
/// Impress Village run's short pours, every ten seconds or so
constexpr int k_PoursPerTown = 30;
constexpr float k_ByHandPourSeconds = 2.0f;
constexpr float k_ByHandPourGap = 6.0f;
/// The camera over the hand's pour: back from the point and above it
constexpr float k_PourEyeAbove = 40.0f;
constexpr float k_PourEyeBack = 50.0f;
/// Lethys's temple heart, found as the land's control script finds it, within 10 of its marker
constexpr ThingNear k_LethysHeart {.type = script::ObjectType::Citadel, .point = {1010.74f, 3676.572f}, .radius = 10.0f};
/// The life the heart is brought down to: below the tenth the land's control script waits for
constexpr float k_HeartBroughtDown = 0.05f;
/// The exit's scroll is picked within this of the vortex, closer than Lethys's own scroll by his vortex, 12 away
constexpr float k_ExitScrollPickRadius = 5.0f;
/// The good advisor's last line of the exit's film, which waits for the player's click; the scroll is made after it
constexpr uint32_t k_ExitFilmLastText = 1822;
/// The highlight over Lethys's vortex that the player presses to follow him, where his script makes it, and his last
/// line before the chance to follow runs out
constexpr glm::vec2 k_LethysFollowHighlight {1073.1617f, 3597.9407f};
constexpr uint32_t k_ChanceLastText = 1811;
/// The fireballs thrown at Lethys's heart, the seconds between them, and the camera over his temple for the throws
constexpr size_t k_HeartFireballs = 12;
/// Three flings of a held fireball at Lethys's heart, which stands beyond the player's influence: each from this far
/// inside the influence's edge nearest the heart, where the press can cast it
constexpr float k_FlingInside = 40.0f;
/// Where that puts the hand, 40 inside the edge of the influence the three towns won give (read from a run)
constexpr glm::vec2 k_FlingFrom {1099.1f, 3595.3f};
constexpr int k_HeartFlings = 3;
constexpr float k_FireballGap = 3.0f;
constexpr float k_HeartEyeAbove = 120.0f;
constexpr float k_HeartEyeBack = 160.0f;
/// Lethys's vortex, which the creature he takes walks to, where his script puts it
constexpr glm::vec2 k_LethysVortex {1073.1617f, 3597.9407f};
/// The kidnapping film's last line, after which the creature cannot be hurt until it reaches the vortex
constexpr uint32_t k_KidnapFilmLastText = 1802;
/// Seconds after that line before the blow, a full life's worth, and how far from the vortex a creature is looked for:
/// the line is shown a little before the film ends and the creature is made unable to be hurt, about 3.2 seconds after
/// it in a story run, and it may reach the vortex 2.5 seconds later, so the blow comes between
constexpr float k_KidnapHitAfterSeconds = 4.0f;
constexpr float k_KidnapHit = 1.0f;
/// The creature's life just before the blow: low enough that the blow would take the last of it, so only the
/// kidnapping's protection keeps it alive, and how long before the blow it is set
constexpr float k_KidnapLowLife = 0.02f;
constexpr float k_KidnapLowLifeLead = 0.5f;
constexpr float k_AnyCreatureRadius = 3000.0f;
/// How often the land's state is logged while a chapter waits on the control script
constexpr size_t k_WatchPeriod = 30;
constexpr std::string_view k_LandGlobals =
    "KhazarInScript KhazarGone LethysGone ChanceMissed VortexOpen DoneExitLethysVortex LeavingLandTwo";
constexpr std::string_view k_LandScripts = "LandControlAll LandControl2 KillKhazarMain LethysVortex LeaveThroughVortexL2";

/// A town of Lethys's takes more belief in the player than he can hold in it
[[nodiscard]] Command TownWon(glm::vec2 town, float delay)
{
	return {.kind = Kind::TownGainsBelief,
	        .player = PlayerNames::PLAYER_ONE,
	        .delaySeconds = delay,
	        .amount = k_WinningBelief,
	        .thing = ThingNear {.type = script::ObjectType::Town, .point = town, .radius = 10.0f}};
}

/// The land's state, logged now and then every period until the chapter ends
[[nodiscard]] Command WatchLand()
{
	return {.kind = Kind::LogGlobals, .value = k_WatchPeriod, .global = k_LandGlobals, .script = k_LandScripts};
}

/// A gold scroll pressed on with the hand, picked within a radius of a point
void PressScrollWithin(std::vector<Command>& commands, glm::vec2 scroll, float radius)
{
	commands.push_back({.kind = Kind::PointerTo, .delaySeconds = 1.0f, .point = scroll, .value = 1});
	commands.push_back({.kind = Kind::PointerPress,
	                    .delaySeconds = 0.5f,
	                    .waitUntilFree = true,
	                    .value = k_ActionButton,
	                    .thing = ThingNear {.type = script::ObjectType::Highlight, .point = scroll, .radius = radius}});
	commands.push_back({.kind = Kind::PointerRelease, .delaySeconds = 0.2f, .value = k_ActionButton});
}

/// A food miracle given to the hand, as a bubble's would be, and poured for a moment at the edge of the player's
/// influence nearest a town, with the camera over the town: the hand held there, the Action button held, then let go
void PourAtTheEdgeTowards(std::vector<Command>& commands, glm::vec2 town)
{
	commands.push_back(
	    {.kind = Kind::HoldSeed, .delaySeconds = k_ByHandPourGap, .value = static_cast<size_t>(SpellSeedType::Food)});
	commands.push_back(CameraOn(town, k_PourEyeAbove, k_PourEyeBack, 0.0f));
	commands.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = town, .value = 2});
	commands.push_back({.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = k_ActionButton});
	commands.push_back({.kind = Kind::PointerRelease, .delaySeconds = k_ByHandPourSeconds, .value = k_ActionButton});
	commands.push_back({.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1});
}

void AddStoryExitScenarios(std::vector<Scenario>& all)
{
	// Land 1's skip branch opens the vortex and lays its scroll at once; pressing on it starts the dive, after which the
	// story's top script loads Land 2 and starts its control script
	std::vector<Command> firstLand {
	    ClickTexts(),
	    WaitGlobal("VortexOpen", 1.0f),
	    {.kind = Kind::CameraTo, .delaySeconds = 1.0f, .eye = k_FirstVortexEye, .look = k_FirstVortexLook},
	};
	PressScrollWithin(firstLand, k_FirstVortex, k_ScrollPickRadius);
	firstLand.push_back(WaitTask("LandControl2"));
	firstLand.push_back(LogGlobals("LeaveLandNow", k_LandScripts, 1.0f));
	all.push_back({
	    .id = "story.land1_skip_to_land2",
	    .name = "Story: from Land 1's skip branch to Land 2",
	    .facet = Facet::Story,
	    .description = "Played on Land 1 from a new game whose start-of-game question skips everything. The texts that "
	                   "wait for a click are clicked on from now on. Once the vortex is open, it puts the camera south "
	                   "of it and presses on its scroll with the hand, then waits for Land 2's control script.",
	    .expected = "The press starts the dive and the fade; the story's top script stops the land's scripts, loads "
	                "Land 2 and starts its control script, which the end check logs as running.",
	    .commands = std::move(firstLand),
	    .onLand = true,
	});

	// The same crossing with something in the hand as the land is cleared: a food miracle given to the hand once the
	// scroll is pressed, during the dive, for the land change's readout of what the hand holds
	std::vector<Command> holding {
	    ClickTexts(),
	    WaitGlobal("VortexOpen", 1.0f),
	    {.kind = Kind::CameraTo, .delaySeconds = 1.0f, .eye = k_FirstVortexEye, .look = k_FirstVortexLook},
	};
	PressScrollWithin(holding, k_FirstVortex, k_ScrollPickRadius);
	holding.push_back({.kind = Kind::HoldSeed, .delaySeconds = 1.0f, .value = static_cast<size_t>(SpellSeedType::Food)});
	holding.push_back(WaitTask("LandControl2"));
	holding.push_back(LogGlobals("LeaveLandNow", k_LandScripts, 1.0f));
	all.push_back({
	    .id = "story.land1_skip_to_land2_holding",
	    .name = "Story: from Land 1's skip branch to Land 2, a miracle in the hand",
	    .facet = Facet::Story,
	    .description = "As story.land1_skip_to_land2, with a food miracle given to the hand a second after the scroll "
	                   "is pressed, while the dive runs.",
	    .expected = "As story.land1_skip_to_land2; the land change's readout has the miracle in the hand as Land 1's "
	                "clear starts and nothing in it once Land 2 is loaded, the held miracle lost with the land.",
	    .commands = std::move(holding),
	    .onLand = true,
	});

	// Once the arrival is over, Lethys's three towns are won: each is a reason for Khazar's death on the control
	// script's next check, which starts it once Khazar is in none of his own scripts
	std::vector<Command> khazar {
	    ClickTexts(),
	    WaitTask("EnterLand2", TaskWait::Finished),
	    WatchLand(),
	};
	for (const auto town : k_LethysTowns)
	{
		khazar.push_back(TownWon(town, 1.0f));
	}
	khazar.push_back(WaitTask("KillKhazarMain"));
	khazar.push_back(WaitTask("KillKhazarMain", TaskWait::Finished));
	khazar.push_back(LogGlobals(k_LandGlobals, k_LandScripts, 2.0f));
	all.push_back({
	    .id = "story.land2_khazar_dies",
	    .name = "Story: Land 2's control script starts Khazar's death",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 after story.land1_skip_to_land2 in the same story run, with the land's control "
	                   "script running. The texts are clicked on. Once the arrival is over, Lethys's three towns take "
	                   "more belief in the player than he can hold in them (a shortcut for winning them); it then waits "
	                   "for the control script to start Khazar's death and for the film to end, logging the land's "
	                   "state every 30 seconds.",
	    .expected = "The towns become the player's. On its next 9-second check the control script counts the reasons "
	                "(Lethys's towns no longer his, and his town total down to none) and, once Khazar is in none of his "
	                "scripts, starts Khazar's death and waits for it; the land's last gold scroll starts after it. The "
	                "end check logs KhazarGone=1 and KillKhazarMain not running.",
	    .commands = std::move(khazar),
	    .onLand = true,
	});

	// The same from a saved game loaded mid-land, whose arrival finished before the load: Lethys's three towns are won
	// once the load is over, with no wait for the arrival. The timeline's clock starts with the land the launch makes,
	// and the saved game (nat_load.sh's quick load, at frame 300 of a 16 ms step) replaces that land a little later, so
	// the first town waits past it
	std::vector<Command> khazarLoaded {
	    ClickTexts(),
	    WatchLand(),
	};
	for (size_t i = 0; i < k_LethysTowns.size(); ++i)
	{
		khazarLoaded.push_back(TownWon(k_LethysTowns.at(i), i == 0 ? k_AfterTheLoadSeconds : 1.0f));
	}
	khazarLoaded.push_back(WaitTask("KillKhazarMain"));
	khazarLoaded.push_back(WaitTask("KillKhazarMain", TaskWait::Finished));
	khazarLoaded.push_back(LogGlobals(k_LandGlobals, k_LandScripts, 2.0f));
	all.push_back({
	    .id = "story.land2_khazar_dies_loaded",
	    .name = "Story: Land 2's control script starts Khazar's death, from a loaded game",
	    .facet = Facet::Story,
	    .description = "As story.land2_khazar_dies, played after a saved game of Land 2 is loaded (nat_load.sh with a "
	                   "land timeline), so with no wait for the arrival, which finished before the save: the texts are "
	                   "clicked on, Lethys's three towns take more belief in the player than he can hold in them, and it "
	                   "waits for the control script to start Khazar's death and for the film to end.",
	    .expected = "As story.land2_khazar_dies: the end check logs KhazarGone=1 and KillKhazarMain not running. "
	                "Unverified: that a save made with Khazar in one of his own scripts lets the control script start "
	                "his death once that script ends.",
	    .commands = std::move(khazarLoaded),
	    .onLand = true,
	});

	// The same from a saved game whose Miracle Challenge scroll is made and not yet pressed: the scroll is pressed on, so
	// Khazar is busy in his challenges from the click to their reward, and then Lethys's three towns are won. The control
	// script counts the reasons for his death but holds it back while he is busy: the challenges are left as they are
	std::vector<Command> held {
	    ClickTexts(),
	    WatchLand(),
	    {.kind = Kind::CameraTo,
	     .delaySeconds = k_AfterTheLoadSeconds,
	     .eye = {k_MiracleChallengeScroll.x, 25.0f, k_MiracleChallengeScroll.y - 30.0f},
	     .look = {k_MiracleChallengeScroll.x, k_MiracleChallengeScrollHeight, k_MiracleChallengeScroll.y}},
	};
	PressScrollWithin(held, k_MiracleChallengeScroll, k_ScrollPickRadius);
	// the tour alone keeps him free: he is busy from a challenge's own start, so once the tour is over the shield
	// challenge's scroll on the island hut is pressed on, as the player starts it, and its script is let start
	held.push_back(WaitTask("MiracleChallenges"));
	held.push_back(WaitTask("MiracleChallenges", TaskWait::NotRunning));
	held.push_back({.kind = Kind::CameraTo,
	                .delaySeconds = 1.0f,
	                .eye = {k_ShieldChallengeHut.x, 25.0f, k_ShieldChallengeHut.y - 30.0f},
	                .look = {k_ShieldChallengeHut.x, 3.0f, k_ShieldChallengeHut.y}});
	PressScrollWithin(held, k_ShieldChallengeHut, k_ScrollPickRadius);
	held.push_back(WaitTask("PhysicalShieldChallenge"));
	held.push_back(LogGlobals(k_HeldGlobals, k_HeldScripts, 1.0f));
	for (size_t i = 0; i < k_LethysTowns.size(); ++i)
	{
		held.push_back(TownWon(k_LethysTowns.at(i), 1.0f));
	}
	held.push_back(LogGlobals(k_HeldGlobals, k_HeldScripts, k_HeldWatchSeconds));
	all.push_back({
	    .id = "story.land2_khazar_held_by_challenge_loaded",
	    .name = "Story: Khazar's death held back while his challenge runs, from a loaded game",
	    .facet = Facet::Story,
	    .description = "Played after a saved game of Land 2 whose Miracle Challenge scroll is made and not yet pressed is "
	                   "loaded (nat_load.sh with a land timeline). The texts are clicked on; the scroll is pressed on with "
	                   "the hand, and once its tour is over the shield challenge's scroll on the island hut is pressed on; "
	                   "once that challenge's script runs, Lethys's three towns take more belief in the player than he can "
	                   "hold in them. The land's state is logged every 30 seconds and once more 90 seconds after the last "
	                   "town.",
	    .expected = "The tour keeps no one busy; from the shield challenge's start Khazar counts as busy (KhazarInScript=1), "
	                "so once the towns are the player's the control script still does not start his death: every log "
	                "after the challenge's start shows KhazarInScript=1, KhazarGone=0 and KillKhazarMain not running, "
	                "the challenge left unfinished.",
	    .commands = std::move(held),
	    .onLand = true,
	});

	// The same with Khazar's other challenge, the fireball one, started instead of the shield one
	std::vector<Command> heldByFireball {
	    ClickTexts(),
	    WatchLand(),
	    {.kind = Kind::CameraTo,
	     .delaySeconds = k_AfterTheLoadSeconds,
	     .eye = {k_MiracleChallengeScroll.x, 25.0f, k_MiracleChallengeScroll.y - 30.0f},
	     .look = {k_MiracleChallengeScroll.x, k_MiracleChallengeScrollHeight, k_MiracleChallengeScroll.y}},
	};
	PressScrollWithin(heldByFireball, k_MiracleChallengeScroll, k_ScrollPickRadius);
	// as above, with the fireball challenge: its scroll on the middle target hut pressed on once the tour is over
	heldByFireball.push_back(WaitTask("MiracleChallenges"));
	heldByFireball.push_back(WaitTask("MiracleChallenges", TaskWait::NotRunning));
	heldByFireball.push_back({.kind = Kind::CameraTo,
	                          .delaySeconds = 1.0f,
	                          .eye = {k_FireballChallengeHut.x, 25.0f, k_FireballChallengeHut.y - 30.0f},
	                          .look = {k_FireballChallengeHut.x, 3.0f, k_FireballChallengeHut.y}});
	PressScrollWithin(heldByFireball, k_FireballChallengeHut, k_ScrollPickRadius);
	heldByFireball.push_back(WaitTask("FireBallChallenge"));
	heldByFireball.push_back(LogGlobals(k_HeldGlobals, k_HeldScripts, 1.0f));
	for (size_t i = 0; i < k_LethysTowns.size(); ++i)
	{
		heldByFireball.push_back(TownWon(k_LethysTowns.at(i), 1.0f));
	}
	heldByFireball.push_back(LogGlobals(k_HeldGlobals, k_HeldScripts, k_HeldWatchSeconds));
	all.push_back({
	    .id = "story.land2_khazar_held_by_fireball_challenge_loaded",
	    .name = "Story: Khazar's death held back while his fireball challenge runs, from a loaded game",
	    .facet = Facet::Story,
	    .description =
	        "Played after a saved game of Land 2 whose Miracle Challenge scroll is made and not yet pressed is "
	        "loaded (nat_load.sh with a land timeline). The texts are clicked on; the scroll is pressed on with "
	        "the hand, and once its tour is over the fireball challenge's scroll on its middle target hut is pressed on; "
	        "once that challenge's script runs, Lethys's three towns take more belief in the player than he can "
	        "hold in them. The land's state is logged every 30 seconds and once more 90 seconds after the last "
	        "town.",
	    .expected = "The tour keeps no one busy; from the fireball challenge's start Khazar counts as busy (KhazarInScript=1), "
	                "so once the towns are the player's the control script still does not start his death: every log "
	                "after the challenge's start shows KhazarInScript=1, KhazarGone=0 and KillKhazarMain not running, "
	                "the challenge left unfinished.",
	    .commands = std::move(heldByFireball),
	    .onLand = true,
	});

	// The same, with the towns won by the hand: from the player's home village, one town after another on the way to
	// Lethys's, food is poured at the edge of the player's influence nearest the next town, as the by-hand Impress
	// Village run wins its village, until the towns between and then Lethys's three are the player's
	std::vector<Command> byHand {
	    ClickTexts(),
	    WaitTask("EnterLand2", TaskWait::Finished),
	    WatchLand(),
	};
	for (const auto town : k_TownsOnTheWayToLethys)
	{
		for (int i = 0; i < k_PoursPerTown; ++i)
		{
			PourAtTheEdgeTowards(byHand, town);
		}
	}
	byHand.push_back(WaitTask("KillKhazarMain"));
	byHand.push_back(WaitTask("KillKhazarMain", TaskWait::Finished));
	byHand.push_back(LogGlobals(k_LandGlobals, k_LandScripts, 2.0f));
	all.push_back({
	    .id = "story.land2_towns_won_by_hand",
	    .name = "Story: Land 2's towns won by the hand on the way to Lethys's, then Khazar's death",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 after story.land1_skip_to_land2 in the same story run, in place of "
	                   "story.land2_khazar_dies. The texts are clicked on. Once the arrival is over, for each town on the "
	                   "way from the player's home to Lethys's (the Indian villages by the store and to the west, the "
	                   "Indian and Celtic villages beyond, the neutral Celtic village by Lethys, then his three towns) "
	                   "the hand is given a food miracle and pours it at the edge of the player's influence nearest that "
	                   "town, again and again, as the by-hand Impress Village run wins its village; then it waits for the "
	                   "control script to start Khazar's death and for the film to end, logging the land's state every "
	                   "30 seconds.",
	    .expected = "Each town's belief in the player grows from the miracles its villagers see until its fold hands it to "
	                "the player, which moves the player's influence on towards the next. The first of Lethys's towns lost "
	                "(or a sixth town held) is a reason for Khazar's death on the control script's next check; the end "
	                "check logs KhazarGone=1. Unverified: whether the influence of each town won reaches far enough "
	                "towards the next for its villagers to see the pours (the gaps from the western Indian village to "
	                "the villages beyond, about 565, and from Lethys's nearest town to his other two, 540 and more, may "
	                "be too wide); each pour logs where the hand was put.",
	    .commands = std::move(byHand),
	    .onLand = true,
	});

	// The control script's next check starts Lethys's theft of the creature; nobody follows, so the chance runs out.
	// With no town left to him, the blows the player would deal his temple land on its heart: the heart is brought
	// down below a tenth of its life, which with no towns of his starts the exit on the next check
	std::vector<Command> temple {
	    ClickTexts(),
	    WatchLand(),
	    WaitTask("LethysVortex"),
	    WaitTask("LethysVortex", TaskWait::Finished),
	};
	for (const auto town : k_LethysTowns)
	{
		temple.push_back(TownWon(town, 1.0f));
	}
	temple.push_back(
	    {.kind = Kind::ScriptSetHealth, .delaySeconds = 2.0f, .amount = k_HeartBroughtDown, .thing = k_LethysHeart});
	temple.push_back(WaitTask("LeaveThroughVortexL2"));
	temple.push_back(LogGlobals(k_LandGlobals, k_LandScripts, 1.0f));
	all.push_back({
	    .id = "story.land2_lethys_temple_falls",
	    .name = "Story: Land 2's control script starts the exit through Lethys's temple",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 after story.land2_khazar_dies in the same story run. The texts are clicked on. "
	                   "It waits for the control script to start Lethys's theft of the creature, lets the chance to "
	                   "follow him run out, gives Lethys's three towns the belief again in case one went back to him, "
	                   "then brings his temple's heart down to a twentieth of its life (a shortcut for the player's "
	                   "blows) and waits for the control script to start the exit.",
	    .expected = "Lethys takes the creature into his vortex; with nobody following the chance is missed "
	                "(ChanceMissed=1). With Lethys holding no towns and his temple at a twentieth, the control script's "
	                "next check marks the exit done and starts LeaveThroughVortexL2, which the end check logs running "
	                "with DoneExitLethysVortex=1.",
	    .commands = std::move(temple),
	    .onLand = true,
	});

	// As the temple's fall above, with the creature struck hard while Lethys takes it: his film's last line read, the
	// creature cannot be hurt until it reaches his vortex
	std::vector<Command> kidnapHit {
	    ClickTexts(),
	    WatchLand(),
	    WaitTask("LethysVortex"),
	    WaitText(k_KidnapFilmLastText),
	    // [shortcut] its life brought low, as earlier blows would leave it
	    {.kind = Kind::ScriptSetHealth,
	     .delaySeconds = k_KidnapHitAfterSeconds - k_KidnapLowLifeLead,
	     .amount = k_KidnapLowLife,
	     .thing = ThingNear {.type = script::ObjectType::Creature, .point = k_LethysVortex, .radius = k_AnyCreatureRadius}},
	    {.kind = Kind::EffectHit,
	     .player = PlayerNames::PLAYER_THREE,
	     .delaySeconds = k_KidnapLowLifeLead,
	     .amount = k_KidnapHit,
	     .thing = ThingNear {.type = script::ObjectType::Creature, .point = k_LethysVortex, .radius = k_AnyCreatureRadius}},
	    WaitTask("LethysVortex", TaskWait::Finished),
	};
	for (const auto town : k_LethysTowns)
	{
		kidnapHit.push_back(TownWon(town, 1.0f));
	}
	kidnapHit.push_back(
	    {.kind = Kind::ScriptSetHealth, .delaySeconds = 2.0f, .amount = k_HeartBroughtDown, .thing = k_LethysHeart});
	kidnapHit.push_back(WaitTask("LeaveThroughVortexL2"));
	kidnapHit.push_back(LogGlobals(k_LandGlobals, k_LandScripts, 1.0f));
	all.push_back({
	    .id = "story.land2_kidnapped_creature_hit",
	    .name = "Story: Lethys takes the creature, which a blow cannot hurt on the way",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 after story.land2_khazar_dies in the same story run, in place of "
	                   "story.land2_lethys_temple_falls. As that scene, with two more steps: three and a half seconds "
	                   "after the kidnapping film's last line the creature's life is brought down to 0.02 (a shortcut "
	                   "for earlier blows), and half a second later an effect's hit of a full life strikes it as it "
	                   "walks to Lethys's vortex (a shortcut for a blow the player's or Lethys's miracles would deal).",
	    .expected = "The hit logs the creature's life before and after: a blow that would take the last of its life "
	                "neither kills it nor makes it faint, as the kidnapping made it unable to die; the rest as "
	                "story.land2_lethys_temple_falls.",
	    .commands = std::move(kidnapHit),
	    .onLand = true,
	});

	// As the temple's fall above, with the heart worn down by the player's fireballs in place of the script's health: with
	// his towns gone, the camera over his temple and a fireball thrown at its heart again and again, each as the player
	// throws it with the hand, until the control script's check starts the exit
	std::vector<Command> fireballs {
	    ClickTexts(),
	    WatchLand(),
	    WaitTask("LethysVortex"),
	    WaitTask("LethysVortex", TaskWait::Finished),
	};
	for (const auto town : k_LethysTowns)
	{
		fireballs.push_back(TownWon(town, 1.0f));
	}
	fireballs.push_back(CameraOn(k_LethysHeart.point, k_HeartEyeAbove, k_HeartEyeBack, 0.0f));
	for (size_t ball = 0; ball < k_HeartFireballs; ++ball)
	{
		// [shortcut] a fireball given to the hand, as if from a bubble; [real] thrown at the heart through the mouse
		fireballs.push_back(
		    {.kind = Kind::HoldSeed, .delaySeconds = k_FireballGap, .value = static_cast<size_t>(SpellSeedType::Fire)});
		fireballs.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_LethysHeart.point, .value = 2});
		fireballs.push_back({.kind = Kind::HandThrowAt, .delaySeconds = 1.0f, .point = k_LethysHeart.point});
		fireballs.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .value = 1});
	}
	fireballs.push_back(WaitTask("LeaveThroughVortexL2"));
	fireballs.push_back(LogGlobals(k_LandGlobals, k_LandScripts, 1.0f));
	all.push_back({
	    .id = "story.land2_lethys_heart_fireballed",
	    .name = "Story: Lethys's temple worn down by the player's fireballs, which starts the exit",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 after story.land2_khazar_dies in the same story run, in place of "
	                   "story.land2_lethys_temple_falls. As that scene, but in place of the script's health on the "
	                   "heart, the camera is put over Lethys's temple and twelve fireballs are thrown at its heart, each "
	                   "given to the hand as if from a bubble and thrown through the mouse as the player throws.",
	    .expected = "With no town left to Lethys, the heart takes the fireballs' harm itself: the control script's "
	                "checks read its health falling, and once it is a tenth or less the next check starts "
	                "LeaveThroughVortexL2. Unverified: that twelve are enough, and that each lands near the heart.",
	    .commands = std::move(fireballs),
	    .onLand = true,
	});

	// Lethys takes the creature and the player follows him: once his last line before the chance is read, the camera goes
	// over his vortex and the hand presses on its highlight, as the player does, before the chance runs out
	std::vector<Command> following {
	    ClickTexts(),
	    WatchLand(),
	    WaitTask("DecidedToGoThrough"),
	    WaitText(k_ChanceLastText),
	    CameraOn(k_LethysFollowHighlight, k_EyeAbove + k_ScrollRaised, k_EyeBack, k_ScrollRaised),
	};
	PressScrollWithin(following, k_LethysFollowHighlight, k_ExitScrollPickRadius);
	following.push_back(WaitGlobal("LeavingLandTwo", 1.0f));
	following.push_back(LogGlobals("ChanceMissed LeavingLandTwo VortexOpen", k_LandScripts));
	following.push_back(WaitTask("LandControl3"));
	following.push_back(LogGlobals(k_LandGlobals, "LandControlAll LandControl2 LandControl3", 2.0f));
	all.push_back({
	    .id = "story.land2_follow_lethys",
	    .name = "Story: the player follows Lethys into his vortex within the chance",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 after story.land2_khazar_dies in the same story run, in place of "
	                   "story.land2_lethys_temple_falls. The texts are clicked on. Once Lethys has taken the creature and "
	                   "his last line before the chance is read, the camera goes over his vortex and the hand presses "
	                   "on its highlight through the mouse, as the player does, then it waits for Land 3's control "
	                   "script.",
	    .expected = "The press within the chance: LeavingLandTwo=1 and ChanceMissed=0, the film into the vortex, then the "
	                "story's top script loads Land 3 with the player's creature not led, as Lethys has it.",
	    .commands = std::move(following),
	    .onLand = true,
	});

	// As the fireballs' scene, with each fireball flung by the pointer from well inside the player's influence, as the
	// player flings one, its fireball leaving pitched up from the hand's motion
	std::vector<Command> flicks {
	    ClickTexts(),
	    WatchLand(),
	    WaitTask("LethysVortex"),
	    WaitTask("LethysVortex", TaskWait::Finished),
	};
	for (const auto town : k_LethysTowns)
	{
		flicks.push_back(TownWon(town, 1.0f));
	}
	// the camera over where the hand presses, so that the pointer is over that land when the throw starts
	flicks.push_back(CameraOn(k_FlingFrom, k_HeartEyeAbove, k_HeartEyeBack, 0.0f));
	for (int fling = 0; fling < k_HeartFlings; ++fling)
	{
		// [shortcut] a fireball given to the hand, as if from a bubble; [real] the hand well inside the influence's edge
		// nearest the heart, the Action button pressed, the pointer moved towards the heart and the button let go
		flicks.push_back(
		    {.kind = Kind::HoldSeed, .delaySeconds = k_FireballGap, .value = static_cast<size_t>(SpellSeedType::Fire)});
		flicks.push_back(
		    {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_LethysHeart.point, .value = 2, .radius = k_FlingInside});
		flicks.push_back({.kind = Kind::HandThrowAt, .delaySeconds = 1.0f, .point = k_LethysHeart.point});
		flicks.push_back({.kind = Kind::HandOver, .delaySeconds = 3.0f, .value = 1});
	}
	flicks.push_back(WaitTask("LeaveThroughVortexL2"));
	flicks.push_back(LogGlobals(k_LandGlobals, k_LandScripts, 1.0f));
	all.push_back({
	    .id = "story.land2_lethys_heart_flicked",
	    .name = "Story: Lethys's temple struck by fireballs the player flicks at it",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 after story.land2_khazar_dies in the same story run, in place of "
	                   "story.land2_lethys_temple_falls. As story.land2_lethys_heart_fireballed, but each of three "
	                   "fireballs is flung: the hand 40 inside the influence's edge nearest the heart, the Action button "
	                   "pressed, the pointer moved towards the heart and let go, aimed for the "
	                   "thrown fireball's own gravity and damping.",
	    .expected = "A flick that reaches the heart harms it, with no town left to Lethys: the control script's checks "
	                "read its health falling. Unverified: the wind the fireball flies in and the hand's own climb, which the "
	                "aim leaves out.",
	    .commands = std::move(flicks),
	    .onLand = true,
	});

	// The exit's film, then the scroll over the vortex pressed on; the land is marked as being left, the control script
	// returns, and the story's top script stops the land's scripts and loads Land 3
	std::vector<Command> leaving {
	    ClickTexts(),
	    WaitText(k_ExitFilmLastText),
	    CameraOn(k_Vortex, k_EyeAbove + k_ScrollRaised, k_EyeBack, k_ScrollRaised),
	};
	leaving.back().delaySeconds = 3.0f;
	PressScrollWithin(leaving, k_Vortex, k_ExitScrollPickRadius);
	leaving.push_back(WaitGlobal("LeavingLandTwo", 1.0f));
	leaving.push_back(LogGlobals("VortexOpen LeavingLandTwo DoneExitLethysVortex", k_LandScripts));
	leaving.push_back(WaitTask("LandControl3"));
	leaving.push_back({.kind = Kind::ReplayChallenge, .delaySeconds = 1.0f, .value = k_Challenge});
	leaving.push_back(LogGlobals(k_LandGlobals, "LandControlAll LandControl2 LandControl3 LeaveThroughVortexL2", 2.0f));
	all.push_back({
	    .id = "story.land2_leave_through_the_vortex",
	    .name = "Story: leaving Land 2 through the vortex, into Land 3",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 after story.land2_lethys_temple_falls in the same story run. The texts are "
	                   "clicked on. Once the film's last line is read it puts the camera on the scroll over the vortex, "
	                   "presses on it with the hand (picking it within 5 of the vortex, away from Lethys's scroll), waits "
	                   "for the land's exit to be marked, then for Land 3's control script, and taps the scroll's "
	                   "challenge in the log.",
	    .expected = "The film: Lethys's temple explodes, the vortex opens and the advisors speak; the scroll appears 20 "
	                "above the vortex. The press switches it on and the camera dives into the vortex; the check logs "
	                "VortexOpen=0 and LeavingLandTwo=1. The control script returns, the story's top script stops every "
	                "other script and loads Land 3, whose control script runs; the log has no entry for the scroll.",
	    .commands = std::move(leaving),
	    .onLand = true,
	});
}

/// Lethys's temple, where his influence is the strongest on the land, and the camera put over it for his taunts
constexpr glm::vec2 k_LethysTemple {1010.74f, 3676.572f};
constexpr float k_TauntEyeAbove = 40.0f;
constexpr float k_TauntEyeBack = 50.0f;
/// Seconds the camera stays there: his first taunt, and the next a minute later
constexpr float k_TauntsSeconds = 75.0f;
/// The neutral Indian village by the store (town 12), Khazar's home town (town 1) and Lethys's nearest town (town 4),
/// each watched by the land's town-ownership script, where the land makes them
constexpr glm::vec2 k_NeutralVillage {2862.58f, 3448.27f};
constexpr glm::vec2 k_KhazarHome {2761.43f, 1980.72f};
constexpr glm::vec2 k_LethysNearTown {1800.44f, 3024.32f};
/// Seconds after each change of hands for the gods' visits to the camera and their lines to end
constexpr float k_ReactionSeconds = 40.0f;
constexpr std::string_view k_ReactionScripts = "KhazarAI LethysTauntAI KhazarConfrontPlayer LethysConfrontPlayer "
                                               "Land2TownTakeOver TownOwnershipCheck";

/// A town of the land won by a player, by a gift of belief in that player larger than any other belief it holds: its
/// next fold hands it over, and the town keeps to it. A take-over alone does not last, as the next fold hands the
/// town back to the player it believes in most. Each later change of the same town gives more than the one before
[[nodiscard]] Command TownTo(glm::vec2 town, PlayerNames player, float belief)
{
	return {.kind = Kind::TownGainsBelief,
	        .player = player,
	        .delaySeconds = 1.0f,
	        .amount = belief,
	        .thing = ThingNear {.type = script::ObjectType::Town, .point = town, .radius = 10.0f}};
}

void AddGodsReactToTownsScenario(std::vector<Scenario>& all)
{
	// Once the arrival is over: the camera over Lethys's temple for his taunts, then towns changing hands as the land's
	// town-ownership script watches them, each followed by the gods' lines
	std::vector<Command> commands {
	    ClickTexts(),
	    WaitTask("EnterLand2", TaskWait::Finished),
	    WatchLand(),
	    CameraOn(k_LethysTemple, k_TauntEyeAbove, k_TauntEyeBack, 0.0f),
	    LogGlobals(k_LandGlobals, k_ReactionScripts, k_TauntsSeconds),
	    CameraOn(k_NeutralVillage, k_TauntEyeAbove, k_TauntEyeBack, 0.0f),
	    // [shortcut] the neutral village won by the player, then lost to Lethys
	    TownTo(k_NeutralVillage, PlayerNames::PLAYER_ONE, 2.0f),
	    LogGlobals(k_LandGlobals, k_ReactionScripts, k_ReactionSeconds),
	    TownTo(k_NeutralVillage, PlayerNames::PLAYER_THREE, 4.0f),
	    LogGlobals(k_LandGlobals, k_ReactionScripts, k_ReactionSeconds),
	    // [shortcut] Khazar's home town lost to Lethys, given back to Khazar, then won by the player
	    TownTo(k_KhazarHome, PlayerNames::PLAYER_THREE, 4.0f),
	    LogGlobals(k_LandGlobals, k_ReactionScripts, k_ReactionSeconds),
	    TownTo(k_KhazarHome, PlayerNames::PLAYER_TWO, 8.0f),
	    LogGlobals(k_LandGlobals, k_ReactionScripts, k_ReactionSeconds),
	    TownTo(k_KhazarHome, PlayerNames::PLAYER_ONE, 16.0f),
	    LogGlobals(k_LandGlobals, k_ReactionScripts, k_ReactionSeconds),
	    // [shortcut] last, as it is a reason for Khazar's death: Lethys's nearest town won by the player
	    TownTo(k_LethysNearTown, PlayerNames::PLAYER_ONE, 2.0f),
	    LogGlobals(k_LandGlobals, k_ReactionScripts, k_ReactionSeconds),
	};
	all.push_back({
	    .id = "story.land2_gods_react_to_towns",
	    .name = "Story: Land 2's gods taunt the player and speak as towns change hands",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 after story.land1_skip_to_land2 in the same story run. The texts are clicked "
	                   "on. Once the arrival is over the camera is put over Lethys's temple for 75 seconds. Then, 40 "
	                   "seconds apart, towns change hands by gifts of belief larger than any they hold (shortcuts "
	                   "for winning and losing them): the neutral Indian village by the store to the player, then to "
	                   "Lethys; Khazar's home town to Lethys, back to Khazar, then to the player; and last Lethys's "
	                   "nearest town to the player.",
	    .expected = "Over his temple Lethys's influence is the stronger, so his hand comes to the camera and he taunts in "
	                "his own voice, and again a minute later. Khazar congratulates the player on the neutral village; "
	                "Lethys gloats when he takes it; Khazar laments his town lost to Lethys, says nothing when it comes "
	                "back, and complains when the player takes it; for Lethys's town Khazar praises the player and six "
	                "seconds later Lethys rages, and the town is a reason for Khazar's death on the control script's next "
	                "check. Unverified: whether the dialogue is free for each line (a line is said only then).",
	    .commands = std::move(commands),
	    .onLand = true,
	});
}

/// Khazar's Norse town on Land 2, its houses round its centre the fireballs are poured on, how far over the land his
/// creature is looked for (the creature other than the player's nearest his town) and where it is put, beside the town
constexpr glm::vec2 k_KhazarTown {2761.43f, 1980.72f};
constexpr std::array<glm::vec2, 6> k_LethysHouses {glm::vec2 {2700.0f, 1975.0f}, glm::vec2 {2730.0f, 2000.0f},
                                                   glm::vec2 {2680.0f, 2010.0f}, glm::vec2 {2760.0f, 1960.0f},
                                                   glm::vec2 {2720.0f, 1950.0f}, glm::vec2 {2690.0f, 2040.0f}};
constexpr float k_LethysHousePickRadius = 40.0f;
constexpr float k_KhazarTownPickRadius = 150.0f;
constexpr float k_KhazarInfluenceRadius = 150.0f;
constexpr float k_KhazarCreaturePickRadius = 1500.0f;
constexpr glm::vec2 k_KhazarCreatureBeside {2720.0f, 2060.0f};
/// How far from where it was put his creature is looked for to release it
constexpr float k_KhazarReleasePickRadius = 30.0f;
/// The camera over his town for the pours, seconds before the first step (the library save loaded by then, Ctrl+L at
/// frame 300), the belief given to the town and the seconds his mind's answers are watched
constexpr float k_KhazarEyeAbove = 80.0f;
constexpr float k_KhazarEyeBack = 100.0f;
constexpr float k_KhazarAfterTheSavesLoad = 15.0f;
constexpr float k_KhazarImpressingBelief = 0.5f;
constexpr float k_KhazarWatchSeconds = 600.0f;
constexpr float k_KhazarPourSeconds = 3.5f;

/// The player provokes Khazar on Land 2, whose towns worship: his creature put beside his town, influence given over it,
/// six fireballs poured on its houses and some belief taken from him, then his mind's answers watched
/// The provoking, with Khazar's creature put at the point first; with `released`, then given back to its own mind
std::vector<Command> KhazarProvokedCommands(glm::vec2 creatureAt, bool released)
{
	std::vector<Command> commands {
	    ClickTexts(),
	    CameraOn(k_KhazarTown, k_KhazarEyeAbove, k_KhazarEyeBack, 0.0f),
	};
	commands.back().delaySeconds = k_KhazarAfterTheSavesLoad;
	// [shortcut] his creature put beside his town, as one he keeps by it would stand
	commands.push_back({.kind = Kind::MoveThing,
	                    .delaySeconds = 0.5f,
	                    .point = creatureAt,
	                    .thing = ThingNear {.type = script::ObjectType::Creature,
	                                        .point = k_KhazarTown,
	                                        .radius = k_KhazarCreaturePickRadius,
	                                        .notPlayersCreature = true}});
	if (released)
	{
		// [shortcut] his creature given back to its own mind by a script's release, as the land's scripts hold it after the
		// load and a creature a script holds is not free for its god to send
		commands.push_back({.kind = Kind::ScriptRelease,
		                    .delaySeconds = 0.5f,
		                    .thing = ThingNear {.type = script::ObjectType::Creature,
		                                        .point = creatureAt,
		                                        .radius = k_KhazarReleasePickRadius,
		                                        .notPlayersCreature = true}});
	}
	// [shortcut] the player's influence over the town, as a town of the player's beside it would give it
	commands.push_back(
	    {.kind = Kind::ScriptInfluence, .delaySeconds = 0.5f, .point = k_KhazarTown, .radius = k_KhazarInfluenceRadius});
	for (const auto& at : k_LethysHouses)
	{
		// [shortcut] a fireball given to the hand, as if from a bubble; [real] the hand over a house, the Action button
		// held and let go, which pours it down on the house
		commands.push_back({.kind = Kind::HoldSeed, .delaySeconds = 1.0f, .value = static_cast<size_t>(SpellSeedType::Fire)});
		commands.push_back(
		    {.kind = Kind::HandOver,
		     .delaySeconds = 1.0f,
		     .thing = ThingNear {.type = script::ObjectType::Abode, .point = at, .radius = k_LethysHousePickRadius}});
		commands.push_back({.kind = Kind::PointerPress, .delaySeconds = 1.0f, .waitUntilFree = true, .value = k_ActionButton});
		commands.push_back({.kind = Kind::PointerRelease, .delaySeconds = k_KhazarPourSeconds, .value = k_ActionButton});
		commands.push_back({.kind = Kind::HandOver, .delaySeconds = 0.5f, .value = 1});
	}
	// [shortcut] the town takes some belief in the player, short of winning it
	commands.push_back(
	    {.kind = Kind::TownGainsBelief,
	     .player = PlayerNames::PLAYER_ONE,
	     .delaySeconds = 1.0f,
	     .amount = k_KhazarImpressingBelief,
	     .thing = ThingNear {.type = script::ObjectType::Town, .point = k_KhazarTown, .radius = k_KhazarTownPickRadius}});
	commands.push_back(LogGlobals("", "LandControl2", k_KhazarWatchSeconds));
	return commands;
}

/// The player's home town on Land 2 (its town centre's place) and a place 40 south of it where Khazar's creature is put
/// for the provoking whose answer may send it there
constexpr glm::vec2 k_PlayersHomeTown {3231.11f, 3398.02f};
constexpr glm::vec2 k_KhazarCreatureByPlayersTown {k_PlayersHomeTown.x, k_PlayersHomeTown.y - 40.0f};

/// Lethys's Celtic town nearest the Greek village the player won (land2_healer_village_creature_1210): three trees of the
/// village's edge, the point at the edge of the player's influence on the way to the town they are thrown from, the
/// houses they are thrown at, the camera close over each tree for its pick and the camera over the edge and the town
/// for the throw
constexpr std::array<glm::vec2, 3> k_VillageTrees {glm::vec2 {1950.19f, 2623.95f}, glm::vec2 {1944.83f, 2619.53f},
                                                   glm::vec2 {1953.27f, 2615.88f}};
constexpr glm::vec2 k_ThrownFrom {1868.0f, 2852.0f};
constexpr std::array<glm::vec2, 3> k_LethysTownHouses {glm::vec2 {1784.21f, 3036.84f}, glm::vec2 {1823.10f, 3013.43f},
                                                       glm::vec2 {1822.26f, 2983.14f}};
constexpr float k_TreeEyeAbove = 40.0f;
constexpr float k_TreeEyeBack = 60.0f;
constexpr glm::vec2 k_EdgeAndTown {1830.0f, 2940.0f};
constexpr float k_EdgeAndTownEyeAbove = 200.0f;
constexpr float k_EdgeAndTownEyeBack = 250.0f;
constexpr float k_TreePickRadius = 6.0f;
constexpr float k_TreeGrabHoldSeconds = 0.6f;

/// [real] Three trees of the player's village uprooted by the hand, each carried to the edge of the player's influence
/// and thrown at a house of Lethys's nearest town through the mouse as the player throws, then his mind's answers
/// watched; the camera put over each tree and then over the edge and the town is the one shortcut
void AddLethysTownHarmed(std::vector<Scenario>& all)
{
	std::vector<Command> commands {ClickTexts()};
	for (size_t i = 0; i < k_VillageTrees.size(); ++i)
	{
		const ThingNear tree {.type = script::ObjectType::Tree, .point = k_VillageTrees.at(i), .radius = k_TreePickRadius};
		commands.push_back(CameraOn(k_VillageTrees.at(i), k_TreeEyeAbove, k_TreeEyeBack, 0.0f));
		commands.back().delaySeconds = i == 0 ? k_KhazarAfterTheSavesLoad : 1.0f;
		commands.push_back({.kind = Kind::PointerTo, .delaySeconds = 1.0f, .thing = tree});
		commands.push_back(
		    {.kind = Kind::PointerPress, .delaySeconds = 0.3f, .waitUntilFree = true, .value = k_ActionButton, .thing = tree});
		commands.push_back({.kind = Kind::PointerRelease, .delaySeconds = k_TreeGrabHoldSeconds, .value = k_ActionButton});
		commands.push_back(CameraOn(k_EdgeAndTown, k_EdgeAndTownEyeAbove, k_EdgeAndTownEyeBack, 0.0f));
		commands.back().delaySeconds = 0.5f;
		commands.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_ThrownFrom});
		commands.push_back({.kind = Kind::HandThrowAt, .delaySeconds = 1.0f, .point = k_LethysTownHouses.at(i)});
	}
	commands.push_back(LogGlobals("", "LandControl2", k_KhazarWatchSeconds));
	all.push_back({
	    .id = "story.land2_lethys_town_harmed",
	    .name = "Land 2: Lethys's nearest town struck by trees the player throws",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 from land2_healer_village_creature_1210 (nat_load with NAT_TIMELINE). The texts "
	                   "are clicked on; three trees of the Greek village the player won are each uprooted by the hand "
	                   "with the camera close over it, then carried to the edge of the player's influence with the camera "
	                   "over the edge and Lethys's Celtic town to its north (the cameras are shortcuts) and thrown at the "
	                   "town's houses through the mouse; the run goes on ten minutes.",
	    .expected = "A tree that lands on a house harms it, and the town keeps the player's attack (its burn, crush and "
	                "hit and the turn), so Lethys's mind weighs shielding or defending the town and his anger at the "
	                "player rises. Unverified: whether the trees reach the houses from the edge, and which answer wins.",
	    .commands = std::move(commands),
	    .onLand = true,
	});
	// The town stands on a hill 35 above the edge, which a thrown tree, leaving level with the hand, cannot climb; a
	// fireball flies on its own launch
	std::vector<Command> fireball {
	    ClickTexts(),
	    // [shortcut] a fireball given to the hand, as if from a bubble
	    {.kind = Kind::HoldSeed, .delaySeconds = k_KhazarAfterTheSavesLoad, .value = static_cast<size_t>(SpellSeedType::Fire)},
	    CameraOn(k_EdgeAndTown, k_EdgeAndTownEyeAbove, k_EdgeAndTownEyeBack, 0.0f),
	    // [real] the hand held at the point of the player's influence nearest the house, then the fling at it
	    {.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_LethysTownHouses.at(0), .value = 2},
	    {.kind = Kind::HandThrowAt, .delaySeconds = 1.0f, .point = k_LethysTownHouses.at(0)},
	    LogGlobals("", "LandControl2", k_KhazarWatchSeconds),
	};
	all.push_back({
	    .id = "story.land2_lethys_town_fireballed",
	    .name = "Land 2: Lethys's nearest town struck by a fireball the player flings",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 from land2_healer_village_creature_1210 (nat_load with NAT_TIMELINE). The texts "
	                   "are clicked on and a fireball is given to the player's hand (a shortcut, as if from a bubble); "
	                   "with the camera over the edge of the player's influence and Lethys's Celtic town to its north (a "
	                   "shortcut), the hand is held at the point of the influence nearest one of the town's houses and "
	                   "flings the fireball at it through the mouse; the run goes on ten minutes.",
	    .expected = "The fireball lands on or by the house and burns it, and the town keeps the player's attack (its burn, "
	                "crush and hit and the turn), so Lethys's mind weighs shielding or defending the town and his anger "
	                "at the player rises. Unverified: whether the fling's aim reaches the house, and which answer wins.",
	    .commands = std::move(fireball),
	    .onLand = true,
	});
	// Khazar's Greek town south-east of the same village, on the flat land at the influence's edge: two fireballs flung
	// at two of its houses
	constexpr std::array<glm::vec2, 2> k_KhazarTownHouses {glm::vec2 {2258.82f, 2205.86f}, glm::vec2 {2246.18f, 2193.88f}};
	constexpr glm::vec2 k_EdgeAndKhazarTown {2200.0f, 2290.0f};
	std::vector<Command> fireballs {ClickTexts()};
	for (size_t i = 0; i < k_KhazarTownHouses.size(); ++i)
	{
		// [shortcut] a fireball given to the hand, as if from a bubble
		fireballs.push_back({.kind = Kind::HoldSeed,
		                     .delaySeconds = i == 0 ? k_KhazarAfterTheSavesLoad : 3.0f,
		                     .value = static_cast<size_t>(SpellSeedType::Fire)});
		fireballs.push_back(CameraOn(k_EdgeAndKhazarTown, k_EdgeAndTownEyeAbove, k_EdgeAndTownEyeBack, 0.0f));
		// [real] the hand held at the point of the player's influence nearest the house, then the fling at it
		fireballs.push_back({.kind = Kind::HandOver, .delaySeconds = 1.0f, .point = k_KhazarTownHouses.at(i), .value = 2});
		fireballs.push_back({.kind = Kind::HandThrowAt, .delaySeconds = 1.0f, .point = k_KhazarTownHouses.at(i)});
	}
	fireballs.push_back(LogGlobals("", "LandControl2", k_KhazarWatchSeconds));
	all.push_back({
	    .id = "story.land2_khazar_town_fireballed",
	    .name = "Land 2: Khazar's nearest town struck by fireballs the player flings",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 from land2_healer_village_creature_1210 (nat_load with NAT_TIMELINE). The texts "
	                   "are clicked on; twice a fireball is given to the player's hand (a shortcut, as if from a bubble), "
	                   "the camera put over the edge of the player's influence and Khazar's Greek town to its south-east "
	                   "(a shortcut), and the hand, held at the point of the influence nearest one of the town's houses, "
	                   "flings it at the house through the mouse; the run goes on ten minutes.",
	    .expected = "The fireballs land on or by the houses and burn them, and the town keeps the player's attack, so "
	                "Khazar's mind weighs defending the town; his site offers the physical shield and his worshippers "
	                "charge it, so he may cast it over the town. Unverified: whether the flings reach the houses, and "
	                "which answer wins.",
	    .commands = std::move(fireballs),
	    .onLand = true,
	});
}

void AddKhazarProvoked(std::vector<Scenario>& all)
{
	auto commands = KhazarProvokedCommands(k_KhazarCreatureBeside, false);
	all.push_back({
	    .id = "story.land2_khazar_provoked",
	    .name = "Land 2: Khazar provoked, his town burnt and impressed by the player, his creature beside it",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 from a save after Khazar's worship lesson (nat_load with NAT_TIMELINE, "
	                   "land2_after_worship_lesson). The texts are clicked on. The camera goes over Khazar's Norse town, "
	                   "his creature is put beside it and the player given influence over it (shortcuts), six fireballs "
	                   "are poured on its houses by the hand, and the town takes some belief in the player (a shortcut); "
	                   "the run goes on ten minutes.",
	    .expected = "His mind answers with what his worshipping towns give him: defending the town with his creature or "
	                "a miracle, putting out its fires, or going after the player's towns. Unverified: which answer wins.",
	    .commands = std::move(commands),
	    .onLand = true,
	});
	all.push_back({
	    .id = "story.land2_khazar_provoked_creature_by_player_town",
	    .name = "Land 2: Khazar provoked, his creature beside the player's home town",
	    .facet = Facet::Story,
	    .description = "As story.land2_khazar_provoked (land2_after_worship_lesson through nat_load with NAT_TIMELINE), but "
	                   "his creature is put 40 south of the player's home town (a shortcut, as one that walked there "
	                   "would stand) instead of beside his own, and given back to its own mind by a script's release (a "
	                   "shortcut, as the land's "
	                   "scripts hold it after the load); the town burnt and impressed by the player, then his mind's "
	                   "answers watched for ten minutes.",
	    .expected = "With his creature by the player's town, sending it to destroy that town (DestroytownWithCreature, "
	                "under DestroyTown) weighs as much as the creature's job there is worth, and may win: his hand puts "
	                "it on the angry leash tied to the town's store. Unverified: which answer wins.",
	    .commands = KhazarProvokedCommands(k_KhazarCreatureByPlayersTown, true),
	    .onLand = true,
	});
}
/// [setup] A land script's weights for a god's mind, as the land scripts set them (Land 5's battle strategy gives
/// Nemesis's "DestroyTown" and "DefeatPlayer" 1; Land 2's own computer script his "ExpandInfluence" 0.2), then his mind
/// traced: what he does after is his own mind's choice
std::vector<Command> GodWeights(size_t scriptPlayer, PlayerNames player, std::initializer_list<std::string_view> nodes)
{
	std::vector<Command> commands;
	for (const auto node : nodes)
	{
		commands.push_back({.kind = Kind::ScriptComputerPersonality,
		                    .delaySeconds = 0.5f,
		                    .value = scriptPlayer,
		                    .amount = 1.0f,
		                    .script = node});
	}
	commands.push_back({.kind = Kind::TraceComputerMind, .player = player, .delaySeconds = 0.5f, .value = 1});
	return commands;
}

void AddGodsWeighted(std::vector<Scenario>& all)
{
	// Khazar provoked with his creature by the player's town, his mind weighted towards destroying towns
	auto destroy = KhazarProvokedCommands(k_KhazarCreatureByPlayersTown, true);
	const auto destroyWeights = GodWeights(2, PlayerNames::PLAYER_TWO, {"DestroyTown", "DefeatPlayer"});
	destroy.insert(destroy.begin() + 2, destroyWeights.begin(), destroyWeights.end());
	all.push_back({
	    .id = "story.land2_khazar_weighted_to_destroy",
	    .name = "Land 2: Khazar provoked, his mind weighted towards destroying towns",
	    .facet = Facet::Story,
	    .description = "As story.land2_khazar_provoked_creature_by_player_town (land2_after_worship_lesson through nat_load "
	                   "with NAT_TIMELINE), with a land script's SET_COMPUTER_PLAYER_PERSONALITY first giving Khazar's "
	                   "\"DestroyTown\" and \"DefeatPlayer\" a weight of 1, as Land 5's battle strategy gives Nemesis's "
	                   "(setup), and his mind traced; then his answers watched for ten minutes. Run with "
	                   "OPENBLACK_COMPUTER_MIND_TRACE=1.",
	    .expected = "His own mind chooses among its actions with those weights: under DestroyTown a miracle cast at a town "
	                "(its best aggressive one), his creature sent to destroy it on the angry leash, or a thing thrown at "
	                "it. Unverified: which he chooses, and whether his prayer power lets him cast.",
	    .commands = std::move(destroy),
	    .onLand = true,
	});
	// Both gods weighted towards winning towns, with nothing provoked
	std::vector<Command> win {ClickTexts(), CameraOn(k_KhazarTown, k_KhazarEyeAbove, k_KhazarEyeBack, 0.0f)};
	win.back().delaySeconds = k_KhazarAfterTheSavesLoad;
	for (const auto& [scriptPlayer, player] :
	     {std::pair {size_t {2}, PlayerNames::PLAYER_TWO}, std::pair {size_t {3}, PlayerNames::PLAYER_THREE}})
	{
		const auto weights = GodWeights(scriptPlayer, player, {"TakeOverTown", "ExpandInfluence"});
		win.insert(win.end(), weights.begin(), weights.end());
	}
	win.push_back(LogGlobals("", "LandControl2", k_KhazarWatchSeconds));
	all.push_back({
	    .id = "story.land2_gods_weighted_to_win_towns",
	    .name = "Land 2: both gods' minds weighted towards winning towns",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 from land2_after_worship_lesson (nat_load with NAT_TIMELINE). The texts are "
	                   "clicked on; a land script's SET_COMPUTER_PLAYER_PERSONALITY gives both Khazar's and Lethys's "
	                   "\"TakeOverTown\" and \"ExpandInfluence\" a weight of 1, as the land scripts weight them (Land 2's "
	                   "own gives \"ExpandInfluence\" 0.2; setup), their minds traced; then ten minutes watched. Run with "
	                   "OPENBLACK_COMPUTER_MIND_TRACE=1.",
	    .expected = "Their own minds choose ways to win towns: impressive miracles cast at a town, its food or wood needs "
	                "met (food miracles, fields, fish farms, food or wood carried from another town), or their creatures "
	                "sent to help. Unverified: which they choose, and how far their prayer power goes.",
	    .commands = std::move(win),
	    .onLand = true,
	});
	// Lethys's towns with their fields and stores emptied of food, as a player's taking would, and nothing weighted
	// (setup); the fields of his three towns (player three's: towns 3, 4 and 5) and their stores in
	// land2_healer_village_creature_1210
	constexpr std::array<glm::vec2, 12> k_LethysFields {{{1796.01f, 2939.64f},
	                                                     {1786.18f, 2939.49f},
	                                                     {1775.63f, 2939.12f},
	                                                     {1764.55f, 2938.13f},
	                                                     {1246.87f, 2986.29f},
	                                                     {1235.85f, 2986.44f},
	                                                     {1246.68f, 2975.01f},
	                                                     {1234.45f, 2974.73f},
	                                                     {1334.05f, 3357.05f},
	                                                     {1314.10f, 3366.10f},
	                                                     {1323.17f, 3356.25f},
	                                                     {1314.00f, 3356.36f}}};
	constexpr std::array<glm::vec2, 3> k_LethysStores {{{1750.10f, 3035.58f}, {1324.07f, 3062.00f}, {1279.99f, 3358.53f}}};
	constexpr float k_AllTheirFood = 1000000.0f;
	std::vector<Command> hungry {ClickTexts(),
	                             CameraOn(glm::vec2 {1800.44f, 3024.32f}, k_KhazarEyeAbove, k_KhazarEyeBack, 0.0f)};
	hungry.back().delaySeconds = k_KhazarAfterTheSavesLoad;
	// [shortcut] each field's and store's food taken by a script's REMOVE_RESOURCE, as a player harvesting the fields and
	// carrying the stores' food off would leave them
	// a field answers to the abodes' script type, as the original's (its own type is 2)
	for (const auto& field : k_LethysFields)
	{
		hungry.push_back({.kind = Kind::ScriptRemoveResource,
		                  .delaySeconds = 0.1f,
		                  .value = 0,
		                  .amount = k_AllTheirFood,
		                  .thing = ThingNear {.type = script::ObjectType::Abode, .point = field, .radius = 4.0f}});
	}
	for (const auto& store : k_LethysStores)
	{
		hungry.push_back({.kind = Kind::ScriptRemoveResource,
		                  .delaySeconds = 0.1f,
		                  .value = 0,
		                  .amount = k_AllTheirFood,
		                  .thing = ThingNear {.type = script::ObjectType::Abode, .point = store, .radius = 10.0f}});
	}
	hungry.push_back({.kind = Kind::TraceComputerMind, .player = PlayerNames::PLAYER_THREE, .delaySeconds = 0.5f, .value = 1});
	hungry.push_back(LogGlobals("", "LandControl2", k_KhazarWatchSeconds));
	all.push_back({
	    .id = "story.land2_lethys_towns_without_food",
	    .name = "Land 2: Lethys's towns with their fields and stores emptied of food",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 from land2_healer_village_creature_1210 (nat_load with NAT_TIMELINE). The texts "
	                   "are clicked on; the twelve fields of Lethys's three towns and their three stores lose all their food "
	                   "to a script's REMOVE_RESOURCE, as a player harvesting them and carrying the food off would leave "
	                   "them (setup); his mind traced, nothing weighted or forced; then ten minutes watched. Run with "
	                   "OPENBLACK_COMPUTER_MIND_TRACE=nodes.",
	    .expected = "With no field food, his own mind feeds his creature, his worshippers and his towns from what is "
	                "left: the fish farms by his town by the lake, food from another town, or a food miracle. "
	                "Unverified: which of them wins, and whether his creature or worshippers grow hungry in the time.",
	    .commands = std::move(hungry),
	    .onLand = true,
	});
	// Lethys's town 4 with one of its houses set alight, as a player's fire would, and nothing weighted
	// (setup); land2_healer_village_creature_1210, his town 4 (player three's), the one of his whose water miracle is on
	constexpr ThingNear k_LethysHouse {.type = script::ObjectType::Abode, .point = {1784.21f, 3036.84f}, .radius = 6.0f};
	std::vector<Command> burning {ClickTexts(),
	                              CameraOn(glm::vec2 {1800.44f, 3024.32f}, k_KhazarEyeAbove, k_KhazarEyeBack, 0.0f)};
	burning.back().delaySeconds = k_KhazarAfterTheSavesLoad;
	// [shortcut] the house set alight by a script's SET_ON_FIRE, as a player's fireball would set it
	burning.push_back(
	    {.kind = Kind::ScriptSetOnFire, .delaySeconds = 0.5f, .value = 1, .amount = 1.0f, .thing = k_LethysHouse});
	burning.push_back({.kind = Kind::TraceComputerMind, .player = PlayerNames::PLAYER_THREE, .delaySeconds = 0.5f, .value = 1});
	burning.push_back(LogGlobals("", "LandControl2", k_KhazarWatchSeconds));
	all.push_back({
	    .id = "story.land2_lethys_house_burning",
	    .name = "Land 2: a house of Lethys's town 4 set alight",
	    .facet = Facet::Story,
	    .description = "Played on Land 2 from land2_healer_village_creature_1210 (nat_load with NAT_TIMELINE). The texts "
	                   "are clicked on; a house of Lethys's town 4 is set alight by a script's SET_ON_FIRE, as a player's "
	                   "fire would (setup); his mind traced, nothing weighted or forced; then ten minutes watched. Run with "
	                   "OPENBLACK_COMPUTER_MIND_TRACE=nodes.",
	    .expected = "His own mind finds the burning house of his town and answers it, a water miracle among its ways "
	                "while his water icon is charged. Unverified: which way wins, and whether the house burns out first.",
	    .commands = std::move(burning),
	    .onLand = true,
	});
}
} // namespace

void testbed_scenarios::land2_quests::AddLeaveVortexL2Scenarios(std::vector<Scenario>& all)
{
	std::vector<Command> commands {
	    ClickTexts(),
	    WaitTask("ChallengeHighlightNotify"),
	    CameraOn(k_Vortex, k_EyeAbove + k_ScrollRaised, k_EyeBack, k_ScrollRaised),
	};
	PressScroll(commands, k_Vortex);
	commands.push_back(WaitGlobal("LeavingLandTwo", 1.0f));
	commands.push_back(LogGlobals(k_VortexGlobals, k_VortexScripts, 1.0f));
	// the scroll's challenge tapped in the log, which has no entry for it
	commands.push_back({.kind = Kind::ReplayChallenge, .delaySeconds = 1.0f, .value = k_Challenge});
	all.push_back({
	    .id = "quest.leave_through_the_vortex_land_2",
	    .name = "Land 2 quest run: Leave through the vortex",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start (quest=SetupLand2/LeaveThroughVortexL2 on Land2.txt). The texts "
	                   "that wait for a click are clicked on. Once the film is over and the scroll's notifier runs, it "
	                   "puts the camera on the scroll over the vortex, presses on it with the hand and waits for the "
	                   "land's exit to be marked, then taps the scroll's challenge in the log.",
	    .expected = "The film: Lethys's temple explodes, the vortex opens and the advisors speak; the scroll appears 20 "
	                "above the vortex. The press switches it on, the camera flies the recorded dive into the vortex and "
	                "the screen fades to black; the end check logs VortexOpen=0 and LeavingLandTwo=1, and the log has no "
	                "entry for the scroll.",
	    .commands = std::move(commands),
	    .onLand = true,
	});
	AddStoryExitScenarios(all);
	AddGodsReactToTownsScenario(all);
	AddKhazarProvoked(all);
	AddLethysTownHarmed(all);
	AddGodsWeighted(all);
}
