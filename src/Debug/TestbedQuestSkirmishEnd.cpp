/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// A skirmish's end as land timelines (docs/wiki/project/scenarios.md, "Playing a timeline on a land"), played after a
// quest run's start on the game's own Land 1: the timeline starts a playground land as a skirmish, as the skirmish
// box's Start Game does, and a god's temple then falls by a script's deletion of its heart with the temple's explosion,
// a shortcut for however a player would destroy it. The skirmish's own rule then decides who is out and how the game
// ends: an out god's message, the end box with its won or lost line, and Watch Game while two or more gods are left.

#include <cstddef>

#include <string_view>
#include <utility>
#include <vector>

#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
using Kind = Command::Kind;

/// Seconds after the skirmish's start before a temple falls: its first turns played
constexpr float k_SettleSeconds = 10.0f;
/// Seconds a temple takes to be destroyed, and the end box a little after it: the run waits this long after a fall
constexpr float k_FallSeconds = 30.0f;
/// Land 4's temple plan, where its land script plans the player's temple
constexpr glm::vec2 k_Land4TemplePlan {2292.83f, 2576.86f};
/// The end box's Watch Game arrow, as a share of the screen (its bottom left, on a 1024 by 768 screen)
constexpr glm::vec2 k_WatchGameArrow {0.148f, 0.823f};
/// The pointer's left button, which the end box's buttons take
constexpr size_t k_LeftButton = 1;
/// The idle skirmish's state logged this often, in seconds, while it goes on
constexpr size_t k_IdleLogPeriodSeconds = 60;

/// The skirmish started on a playground land (a script name with static storage, which the command keeps a view of)
Command Start(std::string_view land)
{
	return {.kind = Kind::StartSkirmish, .delaySeconds = 2.0f, .landScript = land};
}

/// The pointer moved to a point of the screen, as shares of its size
Command PointerTo(glm::vec2 point, float delay)
{
	return {.kind = Kind::PointerTo, .delaySeconds = delay, .point = point};
}
/// A pointer button pressed, and let go
Command Click(size_t button, float delay)
{
	return {.kind = Kind::PointerPress, .delaySeconds = delay, .value = button};
}
Command Release(size_t button, float delay)
{
	return {.kind = Kind::PointerRelease, .delaySeconds = delay, .value = button};
}
/// [shortcut] A god's temple deleted by a script with the temple's explosion, where a player would destroy it
Command Fall(PlayerNames god, float delay)
{
	return {.kind = Kind::ScriptDeleteTemple, .player = god, .delaySeconds = delay};
}

/// The run kept going a while after the last fall, so that the destruction, the out message and the end box are in
/// its log
Command After(float delay)
{
	return {.kind = Kind::LogGlobals, .delaySeconds = delay, .global = "GameEnded"};
}
/// (readout) Whether the story's game-over script runs, a while after the player's own temple has begun to fall: it never
/// does in a skirmish
Command GameOverRead(float delay)
{
	return {.kind = Kind::LogGlobals, .delaySeconds = delay, .script = "GameOver"};
}
} // namespace

void testbed_scenarios::AddQuestSkirmishEndScenarios(std::vector<Scenario>& all)
{
	all.push_back({
	    .id = "quest.skirmish_won",
	    .name = "Skirmish: Two Gods, the other god's temple falls",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start on Land1.txt. Starts Playgrounds/TwoGods.txt as a skirmish, as "
	                   "the skirmish box's Start Game does; ten seconds in, the other god's temple is deleted by a "
	                   "script with the temple's explosion (a shortcut), and the run goes on 30 seconds.",
	    .expected = "The other god has no temple once its heart is destroyed, so it is out: its mind stops and its "
	                "creature goes; with no other god left the game ends and the end box opens with "
	                "\"Congratulations! You've won the game!\".",
	    .commands = {Start("Playgrounds/TwoGods.txt"), Fall(PlayerNames::PLAYER_TWO, k_SettleSeconds), After(k_FallSeconds)},
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.skirmish_out_then_lost",
	    .name = "Skirmish: Three Gods, a rival out, then the player's temple falls",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start on Land1.txt. Starts Playgrounds/ThreeGods.txt as a skirmish; "
	                   "ten seconds in, player two's temple is deleted by a script with the temple's explosion, and 30 "
	                   "seconds later the player's own (shortcuts); the run goes on 30 seconds.",
	    .expected = "Player two is out: \"<name> is out of the game.\" is shown and the game goes on. Then the "
	                "player is out with one god left: the game ends and the end box says \"You have lost the game.\".",
	    .commands = {Start("Playgrounds/ThreeGods.txt"), Fall(PlayerNames::PLAYER_TWO, k_SettleSeconds),
	                 Fall(PlayerNames::PLAYER_ONE, k_FallSeconds), After(k_FallSeconds)},
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.skirmish_lost_watch",
	    .name = "Skirmish: Three Gods, the player's temple falls first",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start on Land1.txt. Starts Playgrounds/ThreeGods.txt as a skirmish; "
	                   "ten seconds in, the player's own temple is deleted by a script with the temple's explosion (a "
	                   "shortcut); the run goes on 30 seconds.",
	    .expected = "The player is out with two gods left: the end box says \"You have lost the game.\" with Watch "
	                "Game and Leave Game. The story's game-over script never runs (\"log script globals: GameOver does "
	                "not run\" 5 s after the fall).",
	    .commands = {Start("Playgrounds/ThreeGods.txt"), Fall(PlayerNames::PLAYER_ONE, k_SettleSeconds), GameOverRead(5.0f),
	                 After(k_FallSeconds)},
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.skirmish_lost_watch_pressed",
	    .name = "Skirmish: Three Gods, the player's temple falls first and the player watches",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start on Land1.txt. As quest.skirmish_lost_watch, then the pointer goes "
	                   "to the end box's Watch Game arrow, bottom left, and the left button clicks it; the run goes on "
	                   "10 seconds.",
	    .expected = "\"The end box: Watch Game closes it and play goes on\": the box closes and the other two gods play on.",
	    .commands = {Start("Playgrounds/ThreeGods.txt"), Fall(PlayerNames::PLAYER_ONE, k_SettleSeconds),
	                 PointerTo(k_WatchGameArrow, k_FallSeconds), Click(k_LeftButton, 1.0f), Release(k_LeftButton, 0.2f),
	                 After(10.0f)},
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.skirmish_idle_player",
	    .name = "Skirmish: Three Gods, the player idle",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start on Land1.txt. Starts Playgrounds/ThreeGods.txt as a skirmish "
	                   "and does nothing more: the player stays in the game, idle, and the two computer gods play on, "
	                   "their state logged every minute.",
	    .expected = "No end box holds the game: the computer gods build up, impress, attack and defend by their own "
	                "minds against the player's towns and each other's. Unverified: how soon each of their actions comes.",
	    .commands = {Start("Playgrounds/ThreeGods.txt"),
	                 {.kind = Kind::LogGlobals, .value = k_IdleLogPeriodSeconds, .global = "GameEnded"}},
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.skirmish_two_gods_idle",
	    .name = "Skirmish: Two Gods, the player idle",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start on Land1.txt. Starts Playgrounds/TwoGods.txt as a skirmish and "
	                   "does nothing more: the player stays in the game, idle, and the computer god plays on, its state "
	                   "logged every minute.",
	    .expected = "No end box holds the game: the computer god builds up, impresses, attacks and defends by its own "
	                "mind. Unverified: how soon each of its actions comes.",
	    .commands = {Start("Playgrounds/TwoGods.txt"),
	                 {.kind = Kind::LogGlobals, .value = k_IdleLogPeriodSeconds, .global = "GameEnded"}},
	    .onLand = true,
	});
	all.push_back({
	    .id = "quest.skirmish_four_gods_start",
	    .name = "Skirmish: Four Gods, its start",
	    .facet = Facet::Story,
	    .description = "Played after a quest run's start on Land1.txt. Starts Playgrounds/FourGods.txt as a skirmish and "
	                   "lets its first minute play, with nothing more done.",
	    .expected = "The four gods' home towns and the neutral towns are made with their worship sites and spell icons; "
	                "with OPENBLACK_WORSHIP_TRACE each icon's seed and site is logged as it is made.",
	    .commands = {Start("Playgrounds/FourGods.txt"), After(60.0f)},
	    .onLand = true,
	});
	// On a story land: the player's own temple felled once the land has begun, for the game over every land shares
	all.push_back({
	    .id = "story.player_temple_falls",
	    .name = "Story: the player's temple felled on the land the run is on",
	    .facet = Facet::Story,
	    .description = "Played on any story land (a land run with story=<n>). The texts that wait for a click are clicked "
	                   "on; once the land has played a while the player's temple is deleted by a script with its "
	                   "explosion, where the player's enemies would destroy it, and the run goes on a while after.",
	    .expected = "The temple's destruction ends the game on whichever land it is: the shared game-over script plays "
	                "once, the game is marked over and the automatic saves stop.",
	    .commands = {{.kind = Kind::ClickTexts, .value = 1},
	                 Fall(PlayerNames::PLAYER_ONE, k_SettleSeconds * 6.0f),
	                 After(k_FallSeconds * 2.0f)},
	    .onLand = true,
	});
	// On Land 4, whose temple starts as a site four fifths built that its villagers finish later: the temple built
	// first, then felled, for the same game over
	all.push_back({
	    .id = "story.land4_temple_built_then_falls",
	    .name = "Story: Land 4's temple built, then felled",
	    .facet = Facet::Story,
	    .description = "Played on Land 4 (a load of land4_arrival). The texts that wait for a click are clicked on; "
	                   "the player's temple is built at its plan, as its builders would finish it, then deleted by a script "
	                   "with its explosion, where the player's enemies would destroy it, and the run goes on a while after.",
	    .expected = "The temple's destruction ends the game on Land 4 as on every other land: the shared game-over script "
	                "plays once, the game is marked over and the automatic saves stop.",
	    .commands = {{.kind = Kind::ClickTexts, .value = 1},
	                 // [shortcut] the temple built at its plan, as its builders would finish it
	                 {.kind = Kind::ScriptBuildBuilding, .delaySeconds = 5.0f, .point = k_Land4TemplePlan, .amount = 1.0f},
	                 {.kind = Kind::TempleBuilt, .delaySeconds = 0.5f, .built = 1.0f},
	                 Fall(PlayerNames::PLAYER_ONE, k_SettleSeconds * 6.0f),
	                 After(k_FallSeconds * 2.0f)},
	    .onLand = true,
	});
}
