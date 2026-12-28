/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <string_view>
#include <vector>

#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
using Kind = Command::Kind;

/// The lines of a land that give player two a computer mind, a temple and a Celtic town that offers the fireball
/// miracle, half of whose people worship; player one has a Celtic town 160 metres to the east of it, with a storage pit
/// and four abodes of people (the land of raffclar's computer war scenes, and its worship site built at once by the
/// land's own line once its town is made, as a land script puts one down; the centre's worship rate, given before the
/// site is there, is not kept, as the original's, so the scenes set the share once the site stands)
constexpr std::string_view k_WarScript = R"(TOGGLE_COMPUTER_PLAYER("PLAYER_TWO", 1)
CREATE_CITADEL("0.0,-90.0", 0, "PLAYER_TWO", 5690, 1000)
CREATE_TOWN(900, "0.0,40.0", "PLAYER_TWO", 0, "CELTIC")
SET_TOWN_BELIEF_CAP(900, "PLAYER_TWO", 2.0)
CREATE_NEW_TOWN_SPELL(900, "FIRE")
SET_TOWN_BELIEF(900, "PLAYER_TWO", 1.0)
CREATE_TOWN_CENTRE(900, "-4.0,41.0", "CELTIC_ABODE_TOWN_CENTRE", 0, 1000, 500)
CREATE_ABODE(900, "10.0,90.0", "CELTIC_ABODE_STORAGE_PIT", 6282, 1000, 0, 3000)
CREATE_ABODE(900, "-40.0,60.0", "CELTIC_ABODE_F", 4328, 1095, 0, 0)
CREATE_VILLAGER_POS("-44.0,62.0", "-40.0,60.0", "CELTIC_HOUSEWIFE", 20)
CREATE_VILLAGER_POS("-44.0,62.0", "-40.0,60.0", "CELTIC_FORESTER", 20)
CREATE_VILLAGER_POS("-44.0,62.0", "-40.0,60.0", "CELTIC_HOUSEWIFE", 20)
CREATE_VILLAGER_POS("-44.0,62.0", "-40.0,60.0", "CELTIC_FORESTER", 20)
CREATE_ABODE(900, "-60.0,60.0", "CELTIC_ABODE_F", 4328, 1095, 0, 0)
CREATE_VILLAGER_POS("-64.0,62.0", "-60.0,60.0", "CELTIC_HOUSEWIFE", 20)
CREATE_VILLAGER_POS("-64.0,62.0", "-60.0,60.0", "CELTIC_FORESTER", 20)
CREATE_VILLAGER_POS("-64.0,62.0", "-60.0,60.0", "CELTIC_HOUSEWIFE", 20)
CREATE_VILLAGER_POS("-64.0,62.0", "-60.0,60.0", "CELTIC_FORESTER", 20)
CREATE_WORSHIP_SITE("30.0,-60.0", 0, "PLAYER_TWO", "CELTIC", 5690, 1000)
CREATE_TOWN(901, "160.0,40.0", "PLAYER_ONE", 0, "CELTIC")
SET_TOWN_BELIEF(901, "PLAYER_ONE", 1.0)
CREATE_TOWN_CENTRE(901, "156.0,41.0", "CELTIC_ABODE_TOWN_CENTRE", 0, 1000, 0)
CREATE_ABODE(901, "170.0,90.0", "CELTIC_ABODE_STORAGE_PIT", 6282, 1000, 0, 3000)
CREATE_ABODE(901, "190.0,60.0", "CELTIC_ABODE_F", 4328, 1095, 0, 0)
CREATE_VILLAGER_POS("186.0,62.0", "190.0,60.0", "CELTIC_HOUSEWIFE", 20)
CREATE_VILLAGER_POS("186.0,62.0", "190.0,60.0", "CELTIC_FORESTER", 20)
CREATE_ABODE(901, "210.0,60.0", "CELTIC_ABODE_F", 4328, 1095, 0, 0)
CREATE_VILLAGER_POS("206.0,62.0", "210.0,60.0", "CELTIC_HOUSEWIFE", 20)
CREATE_VILLAGER_POS("206.0,62.0", "210.0,60.0", "CELTIC_FORESTER", 20)
CREATE_ABODE(901, "130.0,60.0", "CELTIC_ABODE_F", 4328, 1095, 0, 0)
CREATE_VILLAGER_POS("126.0,62.0", "130.0,60.0", "CELTIC_HOUSEWIFE", 20)
CREATE_VILLAGER_POS("126.0,62.0", "130.0,60.0", "CELTIC_FORESTER", 20)
CREATE_ABODE(901, "110.0,60.0", "CELTIC_ABODE_F", 4328, 1095, 0, 0)
CREATE_VILLAGER_POS("106.0,62.0", "110.0,60.0", "CELTIC_HOUSEWIFE", 20)
CREATE_VILLAGER_POS("106.0,62.0", "110.0,60.0", "CELTIC_FORESTER", 20)
)";

/// The town of player one, by its script id
constexpr uint32_t k_RivalTown = 901;
/// Player two as the scripts number it
constexpr size_t k_ScriptPlayerTwo = 2;
/// The god gets its action 60 seconds in: the worshippers have come to the site, and a creature its hand tied to its
/// leash as the land started is free for a job again (450 turns after the tie)
constexpr float k_QueueAfterSeconds = 60.0f;

/// The view of both towns and the temple
Framing BothTowns()
{
	return {.shot = Shot::Overview, .include = {glm::vec2(-80.0f, -110.0f), glm::vec2(230.0f, 100.0f)}};
}

/// Player two's mind traced from the start, its town's worship share set a second in, then, 60 seconds in, a land
/// script's queue of the action on the town of player one, as Land 5's battle strategy queues its town actions
std::vector<Command> QueuedOnTheRivalTown(std::string_view action)
{
	return {
	    {.kind = Kind::TraceComputerMind, .player = PlayerNames::PLAYER_TWO, .delaySeconds = 0.5f, .value = 1},
	    // its town's worship share, which its centre's line gave before the site was there to keep it, set as a hand
	    // letting go of the town's totem sets it
	    {.kind = Kind::SetWorshipShare, .delaySeconds = 1.0f, .amount = 0.5f},
	    {.kind = Kind::ScriptQueueComputerAction,
	     .delaySeconds = k_QueueAfterSeconds,
	     .value = k_ScriptPlayerTwo,
	     .subtype = k_RivalTown,
	     .script = action},
	};
}
} // namespace

void testbed_scenarios::AddComputerGodWarScenarios(std::vector<Scenario>& all)
{
	all.push_back({
	    .id = "mind.computer_god_destroy_town_with_spell",
	    .name = "A computer god told to destroy a town, with only a miracle to do it with",
	    .facet = Facet::Mind,
	    .description = "Lines of a land switch on the computer mind of player two. Player two has a temple to the south "
	                   "and a town that offers the fireball miracle, half of whose people worship; player one has a town "
	                   "to the east. Player two has no creature and no thing to throw. 60 seconds in, a land script's "
	                   "QUEUE_COMPUTER_PLAYER_ACTION gives the god \"DestroyTown\" on the town of player one, as Land 5's "
	                   "battle strategy does; which way it destroys the town is its mind's. Run with 6000 frames.",
	    .expected = "The mind takes the queued DestroyTown and, with only the fireball to hand, chooses "
	                "DestroytownWithSpell: the hand goes to the fireball icon, the worshippers charge it, and the god "
	                "throws the fireball at a building or field of player one's town (the mind trace names each).",
	    .environment = {.dispenserGrid = false},
	    .framing = BothTowns(),
	    .commands = QueuedOnTheRivalTown("DestroyTown"),
	    .landScript = k_WarScript,
	});
	all.push_back({
	    .id = "mind.computer_god_destroy_town_with_creature",
	    .name = "A computer god told to destroy a town, with its creature by its temple",
	    .facet = Facet::Mind,
	    .description = "The land of mind.computer_god_destroy_town_with_spell, with player two's tiger standing between the "
	                   "temple and the towns. 60 seconds in, a land script's QUEUE_COMPUTER_PLAYER_ACTION gives the god "
	                   "\"DestroyTown\" on the town of player one; which way it destroys the town is its mind's. Run with "
	                   "9000 frames: once its fireball icon is charged, the mind chooses the miracle way too.",
	    .expected = "The mind takes the queued DestroyTown and chooses a way to destroy the town: with the tiger to hand, "
	                "DestroytownWithCreature sends it on the evil leash, tied to a building of player one's town, to "
	                "attack it (the mind trace names the choice, and the hand's steps).",
	    .environment = {.dispenserGrid = false},
	    .framing = BothTowns(),
	    .creatures = {{.label = "player two's", .offset = {60.0f, -20.0f}, .owner = PlayerNames::PLAYER_TWO, .size = 1.0f}},
	    .commands = QueuedOnTheRivalTown("DestroyTown"),
	    .landScript = k_WarScript,
	});
}
