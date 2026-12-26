/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The testbed's scenarios of the beam explosion at each of its levels, on land and on the water, of fire spreading, of
// the water putting it out and growing trees, of fireballs setting a building alight, and of a cow set alight inside the
// reach of its own fire's reaction

#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
/// The middle of the testbed's lake, from the middle of the map
constexpr glm::vec2 k_Lake {0.0f, 220.0f};
/// Where the blasts land on dry land
constexpr glm::vec2 k_Ground {0.0f, 40.0f};

/// A hut with a few of its people about it, some trees and a statue round a point
std::vector<ObjectSetup> Village(glm::vec2 at)
{
	return {
	    {.type = AbodeInfo::NorseHut, .offset = at + glm::vec2(6.0f, 4.0f), .yawDegrees = 200.0f},
	    {.type = TreeInfo::Oak, .offset = at + glm::vec2(-7.0f, 3.0f)},
	    {.type = TreeInfo::Beech, .offset = at + glm::vec2(-3.0f, -8.0f)},
	    {.type = TreeInfo::Conifer, .offset = at + glm::vec2(10.0f, -6.0f)},
	    {.type = TreeInfo::Pine, .offset = at + glm::vec2(-12.0f, 9.0f)},
	    {.type = FeatureInfo::AztcStatue, .offset = at + glm::vec2(2.0f, 10.0f)},
	    {.type = VillagerInfo::NorseFarmerMale, .offset = at + glm::vec2(3.0f, -3.0f), .joinTown = true},
	    {.type = VillagerInfo::NorseHousewifeFemale, .offset = at + glm::vec2(-4.0f, 2.0f), .joinTown = true},
	    {.type = VillagerInfo::NorseForesterMale, .offset = at + glm::vec2(14.0f, 12.0f), .joinTown = true},
	};
}

/// A forest of a few rows of trees, a few metres apart
std::vector<ObjectSetup> Forest(glm::vec2 at, int rows, int columns, float spacing)
{
	constexpr std::array k_Kinds {TreeInfo::Oak, TreeInfo::Beech, TreeInfo::Conifer, TreeInfo::Birch, TreeInfo::Pine};
	std::vector<ObjectSetup> trees;
	for (int z = 0; z < rows; ++z)
	{
		for (int x = 0; x < columns; ++x)
		{
			const auto kind = k_Kinds.at(static_cast<size_t>(x + z) % k_Kinds.size());
			trees.push_back({.type = kind,
			                 .offset = at + glm::vec2(static_cast<float>(x) - static_cast<float>(columns - 1) * 0.5f,
			                                          static_cast<float>(z)) *
			                                    spacing,
			                 .yawDegrees = static_cast<float>((x * 37 + z * 71) % 360)});
		}
	}
	return trees;
}

void AddBlasts(std::vector<Scenario>& all)
{
	// A blast's reach with a built wonder of its tribe: the player's Aztec wonder (the one tribe the blast's rows take
	// their power from) doubles the player's tribal power, and with it the wave's search radius
	all.push_back({
	    .id = "miracles.blast_with_aztec_wonder",
	    .name = "Blast with the player's Aztec wonder built",
	    .facet = Facet::Miracles,
	    .description = "An Aztec wonder is put down north of the middle as a plan of the testbed's town, finished after a "
	                   "second, and the town given 2 of belief in the player half a second later, so that it is the player's "
	                   "at its next turn; a blast is cast by hand 30 south of the middle at 4 seconds.",
	    .expected = "\"Wonder ...: its power 1.000 given to player 7 for tribe 2\" as the wonder is finished in the "
	                "testbed's neutral town, then \"taken from player 7\" and \"given to player 0\" as the town changes hands "
	                "at its next turn "
	                "player's; with "
	                "OPENBLACK_SPELL_TRACE the blast's \"Explosion: started ...\" line gives the caster's tribal power 2.000 "
	                "and a search radius twice the plain blast's.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, -60.0f}, {30.0f, 75.0f}}},
	    .objects = {{.type = AbodeInfo::AztecWonder, .offset = {0.0f, 50.0f}, .underConstruction = true}},
	    .miracles = {{.type = MagicType::ExplosionOne,
	                  .point = {0.0f, -30.0f},
	                  .handOffset = {0.0f, -30.0f},
	                  .handHeight = 15.0f,
	                  .delaySeconds = 4.0f,
	                  .byHand = true}},
	    .commands = {{.kind = Command::Kind::AbodeBuilt, .delaySeconds = 1.0f, .built = 1.0f},
	                 {.kind = Command::Kind::TownGainsBelief, .delaySeconds = 0.5f, .amount = 2.0f}},
	    .logBuildingsEvery = 1.0f,
	});
	all.push_back({
	    .id = "miracles.blast",
	    .name = "Blast in a village",
	    .facet = Facet::Miracles,
	    .description = "A blast cast by hand at the land by a hut, trees, a statue and three villagers, every 20 seconds.",
	    .expected =
	        "A white beam drops from high above onto the point in 0.4 s; it lands with a bang, the camera shakes "
	        "for 0.7 s and three cones spread across the land while a soft light flashes on it. Rubble (a heap of "
	        "roots) lies at the centre with a puff of brown dust, rock pieces fly out, and the wave spreading at "
	        "20 m/s shatters the trees, the statue, the hut and the villagers one a step: the trees, the statue and the "
	        "villagers it reaches break into pieces and go, the villagers with no death; the hut breaks into pieces too "
	        "but stays, with no life left. The heat may set a villager alight before the wave reaches it. Smoke rises "
	        "from 1.2 s for 4 s. The effect closes at 6 s.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {k_Ground - glm::vec2(25.0f), k_Ground + glm::vec2(25.0f)}},
	    .objects = Village(k_Ground),
	    .miracles = {{.type = MagicType::ExplosionOne,
	                  .point = k_Ground,
	                  .handOffset = k_Ground,
	                  .handHeight = 15.0f,
	                  .delaySeconds = 2.0f,
	                  .repeatSeconds = 20.0f,
	                  .byHand = true}},
	});

	all.push_back({
	    .id = "miracles.blast_meets_shield",
	    .name = "Blasts inside a shield and beside it",
	    .facet = Facet::Miracles,
	    .description = "A shield of 30 m over a village with an oak 26 m east under its edge; a blast cast by hand "
	                   "inside it at 4 seconds, then one 40 m east, outside it, at 7 seconds, whose wave reaches the "
	                   "oak.",
	    .expected = "The first blast's beam meets the dome on its way down and strikes it with a spark where it "
	                "enters; a shield with prayer power left holds and the blast stops there, the village untouched. "
	                "The second blast goes off outside; its wave reaches the oak under the dome and strikes the dome "
	                "with a spark there, pushed outward from the blast, the oak held while the shield lasts.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {k_Ground - glm::vec2(30.0f), k_Ground + glm::vec2(45.0f, 30.0f)}},
	    .objects =
	        [] {
		        auto objects = Village(k_Ground);
		        objects.push_back({.type = TreeInfo::Oak, .offset = k_Ground + glm::vec2(26.0f, 0.0f)});
		        return objects;
	        }(),
	    .miracles = {{.type = MagicType::Shield, .point = k_Ground, .delaySeconds = 0.5f},
	                 {.type = MagicType::ExplosionOne,
	                  .point = k_Ground,
	                  .handOffset = k_Ground,
	                  .handHeight = 15.0f,
	                  .delaySeconds = 4.0f,
	                  .byHand = true},
	                 {.type = MagicType::ExplosionOne,
	                  .point = k_Ground + glm::vec2(40.0f, 0.0f),
	                  .handOffset = k_Ground + glm::vec2(40.0f, 0.0f),
	                  .handHeight = 15.0f,
	                  .delaySeconds = 7.0f,
	                  .byHand = true}},
	});

	all.push_back({
	    .id = "miracles.blast_pu1",
	    .name = "Blast, first power-up",
	    .facet = Facet::Miracles,
	    .description = "The first power-up's blast at the land by a village: the centre and six more round it.",
	    .expected = "The centre blast as the plain one does, then six more, one every third of a second from 0.9 s, each "
	                "30 to 50 m out at random, each with its own beam, bang, shake, cones, rubble, smoke and wave. All "
	                "stop at 6 s, cutting the later ones' heat short.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview,
	                .include = {k_Ground - glm::vec2(55.0f), k_Ground + glm::vec2(55.0f)},
	                .distance = 1.2f},
	    .objects = Village(k_Ground),
	    .miracles = {{.type = MagicType::ExplosionOnePuOne,
	                  .point = k_Ground,
	                  .handOffset = k_Ground,
	                  .handHeight = 15.0f,
	                  .delaySeconds = 2.0f,
	                  .repeatSeconds = 20.0f}},
	});

	all.push_back({
	    .id = "miracles.blast_pu2",
	    .name = "Blast, extreme",
	    .facet = Facet::Miracles,
	    .description = "The extreme blast by a village: the centre with twice the reach, six more at 25 to 40 m, then a "
	                   "barrage of about 28 at 20 to 60 m from 6.9 s.",
	    .expected = "The centre blast, heat 800 over 10 m; six more at random intervals of half a second to a second from "
	                "0.9 s; then from 6.9 s blasts every quarter second on average all round, until the effect closes at "
	                "13.9 s. The late ones show only their beams.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview,
	                .include = {k_Ground - glm::vec2(65.0f), k_Ground + glm::vec2(65.0f)},
	                .distance = 1.3f},
	    .objects = Village(k_Ground),
	    .miracles = {{.type = MagicType::ExplosionOnePuTwo,
	                  .point = k_Ground,
	                  .handOffset = k_Ground,
	                  .handHeight = 15.0f,
	                  .delaySeconds = 2.0f,
	                  .repeatSeconds = 25.0f}},
	});

	all.push_back({
	    .id = "miracles.blast_water",
	    .name = "Blast on the water",
	    .facet = Facet::Miracles,
	    .description = "A blast at the middle of the testbed's lake, every 15 seconds.",
	    .expected = "The beam drops onto the water; instead of rubble three rings spread on the water to 5, 7 and 10 m "
	                "in 0.7 s, rock pieces fly up and fall into the water without rings or sounds, and white steam rises "
	                "from 1.2 s for 4 s.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {k_Lake - glm::vec2(25.0f), k_Lake + glm::vec2(25.0f)}},
	    .miracles = {{.type = MagicType::ExplosionOne,
	                  .point = k_Lake,
	                  .handOffset = k_Lake,
	                  .handHeight = 15.0f,
	                  .delaySeconds = 2.0f,
	                  .repeatSeconds = 15.0f}},
	});
}

void AddFire(std::vector<Scenario>& all)
{
	all.push_back({
	    .id = "miracles.forest_fire",
	    .name = "Fire spreading through a forest",
	    .facet = Facet::Miracles,
	    .description = "A fireball thrown into the front row of a forest of 35 trees, 6 m apart.",
	    .expected = "The trees the ball passes catch; flames lick at their lower branches, and over the next minutes the "
	                "fire spreads tree to tree through the forest as one blaze, the land lit and crackling. Trees that "
	                "burn down char grey and go; the fire dies out where nothing is left to burn.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-20.0f, 25.0f}, {20.0f, 70.0f}}},
	    .objects = Forest({0.0f, 30.0f}, 7, 5, 6.0f),
	    .miracles = {{.type = MagicType::Fireball,
	                  .point = {0.0f, 30.0f},
	                  .handOffset = {0.0f, -5.0f},
	                  .handHeight = 10.0f,
	                  .throwVelocity = {0.0f, 4.0f, 30.0f},
	                  .delaySeconds = 2.0f}},
	});

	all.push_back({
	    .id = "miracles.big_forest_fire",
	    .name = "Fire in a big forest",
	    .facet = Facet::Miracles,
	    .description = "A fireball thrown into a big forest, as the land scripts place one by a village (the Demon God "
	                   "playground's town under its storms).",
	    .expected = "The big forest catches where the ball lands and burns as one thing, its flames over its trees, the land "
	                "lit and crackling; the fire log names a new fire on the big forest.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-30.0f, 15.0f}, {30.0f, 75.0f}}},
	    .objects = {{.type = BigForestInfo::Info1, .offset = {0.0f, 45.0f}}},
	    .miracles = {{.type = MagicType::Fireball,
	                  .point = {0.0f, 45.0f},
	                  .handOffset = {0.0f, -5.0f},
	                  .handHeight = 10.0f,
	                  .throwVelocity = {0.0f, 4.0f, 30.0f},
	                  .delaySeconds = 2.0f}},
	});

	all.push_back({
	    .id = "miracles.fireball_building",
	    .name = "Fireball at a hut",
	    .facet = Facet::Miracles,
	    .description = "A fireball thrown at a hut with its people round it.",
	    .expected = "The ball rolls into the hut, which catches and burns with flames over its walls, lighting the land; "
	                "its people come out. The villagers nearby react: each first turns on the spot to face the burning "
	                "hut, an eighth of a turn every tenth of a second, then those of its town come to beat the fire out, "
	                "turning to it again before the first blow, and the rest keep their distance; a villager the fire "
	                "reaches runs about burning. The hut chars as its life runs down.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-15.0f, 25.0f}, {25.0f, 55.0f}}},
	    .objects = Village({0.0f, 40.0f}),
	    .miracles = {{.type = MagicType::Fireball,
	                  .point = {6.0f, 44.0f},
	                  .handOffset = {6.0f, 34.0f},
	                  .handHeight = 6.0f,
	                  .throwVelocity = {0.0f, 0.0f, 8.0f},
	                  .delaySeconds = 2.0f}},
	});

	// A town's people mourning one of theirs when the hut by them is set alight: the fire's reaction scores above the
	// death's, so each mourner who has mourned for ten seconds leaves the death for the fire. The game runs twice as fast
	// so that the scene's 900 frames hold the switch and what follows it
	using Kind = Command::Kind;
	constexpr glm::vec2 k_MournedHut {6.0f, 44.0f};
	all.push_back({
	    .id = "miracles.fire_draws_mourners",
	    .name = "Mourners leave the dead for a fire",
	    .facet = Facet::Miracles,
	    .description = "A villager of the player's town with no life left dies by a hut, and three of the town's people "
	                   "20 to 24 m from it mourn it. Four seconds in, a fireball is thrown at the hut. The game runs at "
	                   "twice its speed; the log lists each villager's state and the reaction it follows at 3, 9, 14, 20 "
	                   "and 26 seconds.",
	    .expected = "The three mourn the dead (react to death, 23, of object 1): they point at it, or walk up to it, "
	                "face it and mourn. The hut catches fire; a mourner who has mourned for less than ten seconds "
	                "goes on mourning, and once it has mourned for ten seconds the fire's reaction, scoring more than "
	                "the death's, takes it from the dead: from the 14 seconds line on it follows the fire (react to "
	                "fire, 10, of object 0) in a fire state, turning to face the hut or coming to beat its fire out, "
	                "without first finishing its mourning. With OPENBLACK_VILLAGER_TRACE=1 the villager trace says "
	                "\"react 10: ... switch from 23 -> setup\" at that turn. A mourner whose mourning ended before "
	                "then takes the fire up as one following no reaction does.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-40.0f, 0.0f}, {20.0f, 60.0f}}},
	    .objects = {{.type = AbodeInfo::NorseHut, .offset = k_MournedHut, .yawDegrees = 200.0f},
	                {.type = VillagerInfo::NorseFarmerMale, .offset = {-12.0f, 30.0f}, .joinTown = true, .life = 0.0f},
	                {.type = VillagerInfo::NorseHousewifeFemale, .offset = {-34.0f, 34.0f}, .joinTown = true},
	                {.type = VillagerInfo::NorseForesterMale, .offset = {-12.0f, 8.0f}, .joinTown = true},
	                {.type = VillagerInfo::NorseFishermanMale, .offset = {-12.0f, 54.0f}, .joinTown = true}},
	    .miracles = {{.type = MagicType::Fireball,
	                  .point = k_MournedHut,
	                  .handOffset = k_MournedHut - glm::vec2(0.0f, 10.0f),
	                  .handHeight = 6.0f,
	                  .throwVelocity = {0.0f, 0.0f, 8.0f},
	                  .delaySeconds = 4.0f}},
	    .commands = {{.kind = Kind::SetGameSpeed, .gameSpeed = 2.0f},
	                 {.kind = Kind::VillagerReactions, .delaySeconds = 3.0f},
	                 {.kind = Kind::VillagerReactions, .delaySeconds = 6.0f},
	                 {.kind = Kind::VillagerReactions, .delaySeconds = 5.0f},
	                 {.kind = Kind::VillagerReactions, .delaySeconds = 6.0f},
	                 {.kind = Kind::VillagerReactions, .delaySeconds = 6.0f}},
	});

	all.push_back({
	    .id = "miracles.burning_cow",
	    .name = "A cow set alight",
	    .facet = Facet::Miracles,
	    .description = "A cow set alight on open ground, with a second cow 8 m from it. The burning cow starts the "
	                   "fire's reaction and stands inside its reach, 35 m.",
	    .expected = "The cow catches and burns, charring as its life runs down. Its fire's reaction is offered to every "
	                "living thing within reach, the burning cow among them, as in the game, where nothing turns away the "
	                "one that started a reaction. (pending) The animals' reaction to a fire is not ported, so neither "
	                "cow takes it up yet; in the game an animal's priority for a fire is the fire's own, 210, whoever "
	                "is burning.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .distance = 0.6f},
	    .objects = {{.type = AnimalInfo::Cow, .offset = k_Ground},
	                {.type = AnimalInfo::Cow, .offset = k_Ground + glm::vec2(8.0f, 0.0f)}},
	    .fixtures = {.fires = {{.what = size_t {0}}}},
	});

	// The scenario's town is a Celtic town of the player's; the temple, built as the fixtures make it, opens the town's
	// worship site, which the map script's command builds at once. The villager's short walk ends in the state that
	// sends it to worship, out of the fire's reach
	constexpr glm::vec2 k_TownCentre {0.0f, 70.0f};
	constexpr glm::vec2 k_Worshipper {6.0f, 58.0f};
	constexpr glm::vec2 k_BurningHut {0.0f, 0.0f};
	constexpr glm::vec2 k_WorshipTemple {0.0f, -70.0f};
	all.push_back({
	    .id = "miracles.fire_walk_round",
	    .name = "A worshipper walks round a burning hut",
	    .facet = Facet::Miracles,
	    .description = "A hut set alight halfway between a Celtic town of the player's and the player's temple, whose "
	                   "worship site is built at one second. At three seconds the town's one villager sets off to "
	                   "worship, its way passing the burning hut.",
	    .expected = "The hut burns. As the villager comes within the fire's reach, 35 m, it does not stop or turn to "
	                "look at the fire: it turns aside at once and walks round the burning hut, keeping beyond the "
	                "flames, and once past it goes on to the worship site by the temple.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-25.0f, -75.0f}, {25.0f, 75.0f}}},
	    .objects = {{.type = AbodeInfo::CelticTownCentre, .offset = k_TownCentre},
	                {.type = VillagerInfo::CelticFarmerMale,
	                 .offset = k_Worshipper,
	                 .walkTo = k_Worshipper - glm::vec2(0.0f, 2.0f),
	                 .walkAfterSeconds = 3.0f,
	                 .walkFinal = VillagerStates::GotoWorshipSiteForWorship,
	                 .joinTown = true},
	                {.type = AbodeInfo::CelticHut, .offset = k_BurningHut}},
	    .commands = {{.kind = Command::Kind::CreateWorshipSite,
	                  .delaySeconds = 1.0f,
	                  .value = static_cast<size_t>(Tribe::CELTIC)}},
	    .fixtures = {.temples = {{.at = k_WorshipTemple}}, .fires = {{.what = size_t {2}}}},
	});

	all.push_back({
	    .id = "miracles.fireball_water",
	    .name = "Fireballs onto the lake",
	    .facet = Facet::Miracles,
	    .description = "The fireball and its two power-ups thrown onto the testbed's lake, one after the other.",
	    .expected = "Each ball makes its splash sound as it meets the bed of the water, leaves a ring and dies at once; "
	                "no cloud of steam rises, and its own fire, quenched below steam's heat in one turn, doesn't sizzle. "
	                "The first power-up throws three balls, the second eight.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {k_Lake - glm::vec2(30.0f, 60.0f), k_Lake + glm::vec2(30.0f)}},
	    .miracles = {{.type = MagicType::Fireball,
	                  .point = k_Lake,
	                  .handOffset = k_Lake - glm::vec2(0.0f, 40.0f),
	                  .handHeight = 10.0f,
	                  .throwVelocity = {0.0f, 2.0f, 40.0f},
	                  .delaySeconds = 1.0f},
	                 {.type = MagicType::FireballPowerUpOne,
	                  .point = k_Lake,
	                  .handOffset = k_Lake - glm::vec2(0.0f, 40.0f),
	                  .handHeight = 10.0f,
	                  .throwVelocity = {0.0f, 2.0f, 40.0f},
	                  .delaySeconds = 5.0f},
	                 {.type = MagicType::FireballPowerUpTwo,
	                  .point = k_Lake,
	                  .handOffset = k_Lake - glm::vec2(0.0f, 40.0f),
	                  .handHeight = 10.0f,
	                  .throwVelocity = {0.0f, 2.0f, 40.0f},
	                  .delaySeconds = 9.0f}},
	});
}

void AddWater(std::vector<Scenario>& all)
{
	all.push_back({
	    .id = "miracles.water_trees",
	    .name = "Water on young and full grown trees",
	    .facet = Facet::Miracles,
	    .description = "The water held over three young trees on the left, then the extreme water over three full grown "
	                   "ones on the right, each for eight seconds.",
	    .expected = "The rain cloud hangs over each group with its cone of rain for 6 s, the water's time, and its rain "
	                "loop plays while it pours and fades away after. Its drops leave coloured rings. The young trees, still "
	                "growing to their full size, grow a little with each drop near them, "
	                "rustling; the extreme water grows even the full grown trees, past their full size, ever more slowly.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-25.0f, 30.0f}, {25.0f, 50.0f}}},
	    .objects = {{.type = TreeInfo::Oak, .offset = {-18.0f, 38.0f}, .scale = 0.3f, .fullSize = 1.0f},
	                {.type = TreeInfo::Beech, .offset = {-15.0f, 42.0f}, .scale = 0.3f, .fullSize = 1.0f},
	                {.type = TreeInfo::Birch, .offset = {-12.0f, 38.0f}, .scale = 0.3f, .fullSize = 1.0f},
	                {.type = TreeInfo::Oak, .offset = {12.0f, 38.0f}},
	                {.type = TreeInfo::Beech, .offset = {15.0f, 42.0f}},
	                {.type = TreeInfo::Birch, .offset = {18.0f, 38.0f}}},
	    .miracles = {{.type = MagicType::Water,
	                  .point = {-15.0f, 40.0f},
	                  .handOffset = {-15.0f, 40.0f},
	                  .handHeight = 14.0f,
	                  .delaySeconds = 1.0f,
	                  .holdSeconds = 8.0f},
	                 {.type = MagicType::WaterPowerUpOne,
	                  .point = {15.0f, 40.0f},
	                  .handOffset = {15.0f, 40.0f},
	                  .handHeight = 14.0f,
	                  .delaySeconds = 11.0f,
	                  .holdSeconds = 8.0f}},
	});
}
} // namespace

void testbed_scenarios::AddBlastFireScenarios(std::vector<Scenario>& all)
{
	AddBlasts(all);
	AddFire(all);
	AddWater(all);
}
