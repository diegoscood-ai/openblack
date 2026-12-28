/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <bit>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include <entt/entity/entity.hpp>
#include <gtest/gtest.h>

#include "ECS/ComputerPlayerStart.h"

using namespace openblack;
using namespace openblack::computer_player;
using openblack::ecs::components::ComputerPlayer;

namespace
{

/// A world of players, temples and creatures that the test sets
class FakeWorld final: public World
{
public:
	[[nodiscard]] PlayerNames LocalPlayer() const override { return PlayerNames::PLAYER_ONE; }
	[[nodiscard]] bool IsComputerPlayer(PlayerNames player) const override { return computerPlayers.contains(player); }
	[[nodiscard]] std::optional<entt::entity> Creature(PlayerNames player) const override
	{
		const auto found = creatures.find(player);
		return found != creatures.end() ? std::optional(found->second) : std::nullopt;
	}
	[[nodiscard]] bool ScriptControls(entt::entity creature) const override { return scripted.contains(creature); }
	[[nodiscard]] float DrawnSize(entt::entity creature) const override { return sizes.at(creature); }
	void SetSize(entt::entity creature, float size) override { sizes[creature] = size; }
	[[nodiscard]] bool HasTemple(PlayerNames player) const override { return temples.contains(player); }
	[[nodiscard]] std::optional<glm::vec3> Pen(PlayerNames player) const override
	{
		const auto found = pens.find(player);
		return found != pens.end() ? std::optional(found->second) : std::nullopt;
	}
	[[nodiscard]] bool Skirmish() const override { return skirmish; }
	[[nodiscard]] bool NetworkGame() const override { return network; }
	[[nodiscard]] CanCast Miracles(PlayerNames /*player*/) const override { return miracles; }
	void MakeCreature(PlayerNames player, CreatureType species, const glm::vec3& position) override
	{
		made.emplace_back(species, position);
		const auto creature = static_cast<entt::entity>(100 + made.size());
		creatures[player] = creature;
		sizes[creature] = 1.0f;
	}
	void Teach(entt::entity creature, MagicType miracle) override { taught.emplace_back(creature, miracle); }
	[[nodiscard]] std::optional<glm::vec3> TemplePlace(PlayerNames player) const override
	{
		const auto found = templePlaces.find(player);
		return found != templePlaces.end() ? std::optional(found->second) : std::nullopt;
	}
	void PlaceHand(PlayerNames player, const glm::vec3& point) override { handsPlaced.emplace_back(player, point); }
	uint32_t GameRand(uint32_t range) override
	{
		rangesAsked.push_back(range);
		return roll;
	}
	float GameFloatRand(float most) override
	{
		mostsAsked.push_back(most);
		return share;
	}

	std::map<PlayerNames, entt::entity> creatures;
	std::map<entt::entity, float> sizes;
	std::set<PlayerNames> temples;
	std::set<PlayerNames> computerPlayers {PlayerNames::PLAYER_TWO};
	std::map<PlayerNames, glm::vec3> pens;
	std::map<PlayerNames, glm::vec3> templePlaces;
	std::vector<std::pair<PlayerNames, glm::vec3>> handsPlaced;
	bool skirmish {true};
	bool network {false};
	CanCast miracles {};
	std::vector<std::pair<CreatureType, glm::vec3>> made;
	std::vector<std::pair<entt::entity, MagicType>> taught;
	std::set<entt::entity> scripted;
	std::vector<uint32_t> rangesAsked;
	std::vector<float> mostsAsked;
	uint32_t roll {0};
	float share {0.0f};
};

constexpr auto k_Person = static_cast<entt::entity>(1);
constexpr auto k_GodsCreature = static_cast<entt::entity>(2);

/// A mind that a land script switched on, with the local player named for the size of its creature
ComputerPlayer SwitchedOnLikeThePerson()
{
	ComputerPlayer mind;
	SwitchOn(mind, true);
	mind.creatureLike = PlayerNames::PLAYER_ONE;
	return mind;
}

} // namespace

TEST(ComputerPlayerStart, SwitchingOnMakesTheMindDueAndSwitchingOffStopsIt)
{
	ComputerPlayer mind;
	EXPECT_FALSE(DueToStart(mind));
	SwitchOn(mind, true);
	EXPECT_TRUE(mind.switchedOn);
	EXPECT_TRUE(DueToStart(mind));
	SwitchOn(mind, false);
	EXPECT_FALSE(mind.switchedOn);
	EXPECT_FALSE(DueToStart(mind));
}

TEST(ComputerPlayerStart, APausedMindWaitsToStartUntilItGoesOn)
{
	ComputerPlayer mind;
	SwitchOn(mind, true);
	Pause(mind, true);
	EXPECT_TRUE(mind.paused);
	EXPECT_FALSE(DueToStart(mind));
	Pause(mind, false);
	EXPECT_TRUE(DueToStart(mind));
}

TEST(ComputerPlayerStart, TheWideScreenHoldsTheMindUnlessAScriptMovesItsHand)
{
	EXPECT_FALSE(HeldByWideScreen(false, false));
	EXPECT_TRUE(HeldByWideScreen(true, false));
	EXPECT_FALSE(HeldByWideScreen(true, true));
	EXPECT_FALSE(HeldByWideScreen(false, true));
}

TEST(ComputerPlayerStart, TheMindStartsOneTimeOnTheLand)
{
	FakeWorld world;
	auto mind = SwitchedOnLikeThePerson();
	Start(world, PlayerNames::PLAYER_TWO, mind);
	EXPECT_TRUE(mind.started);
	EXPECT_FALSE(DueToStart(mind));
}

TEST(ComputerPlayerStart, TheCreatureIsNinetyToOneHundredAndTwentyPercentOfThePersonsDrawnSize)
{
	EXPECT_FLOAT_EQ(SizeLike(2.0f, 0.0f), 1.8f);
	EXPECT_FLOAT_EQ(SizeLike(2.0f, 0.3f), 2.4f);
	// The sum and then the product each round to a float, as the game's floating point unit at a float's precision
	EXPECT_EQ(std::bit_cast<uint32_t>(SizeLike(std::bit_cast<float>(0x400CDBFFu), std::bit_cast<float>(0x3E1D3B4Au))),
	          0x401466E1u);
	FakeWorld world;
	world.creatures = {{PlayerNames::PLAYER_ONE, k_Person}, {PlayerNames::PLAYER_TWO, k_GodsCreature}};
	world.sizes = {{k_Person, 1.5f}, {k_GodsCreature, 0.4f}};
	world.share = 0.1f;
	auto mind = SwitchedOnLikeThePerson();
	Start(world, PlayerNames::PLAYER_TWO, mind);
	ASSERT_EQ(world.mostsAsked, std::vector<float> {0.3f});
	EXPECT_FLOAT_EQ(world.sizes.at(k_GodsCreature), 1.5f);
	EXPECT_FLOAT_EQ(world.sizes.at(k_Person), 1.5f);
}

TEST(ComputerPlayerStart, NoNameOrNoCreatureOfThePersonKeepsTheSize)
{
	FakeWorld world;
	world.creatures = {{PlayerNames::PLAYER_TWO, k_GodsCreature}};
	world.sizes = {{k_GodsCreature, 0.4f}};
	auto mind = SwitchedOnLikeThePerson();
	Start(world, PlayerNames::PLAYER_TWO, mind);
	EXPECT_FLOAT_EQ(world.sizes.at(k_GodsCreature), 0.4f);

	FakeWorld named;
	named.creatures = {{PlayerNames::PLAYER_ONE, k_Person}, {PlayerNames::PLAYER_TWO, k_GodsCreature}};
	named.sizes = {{k_Person, 1.5f}, {k_GodsCreature, 0.4f}};
	ComputerPlayer unnamed;
	SwitchOn(unnamed, true);
	Start(named, PlayerNames::PLAYER_TWO, unnamed);
	EXPECT_FLOAT_EQ(named.sizes.at(k_GodsCreature), 0.4f);
	EXPECT_TRUE(named.mostsAsked.empty());
}

TEST(ComputerPlayerStart, AnyNamedPlayerSizesTheCreatureFromTheLocalPlayersCreature)
{
	FakeWorld world;
	world.creatures = {{PlayerNames::PLAYER_ONE, k_Person}, {PlayerNames::PLAYER_TWO, k_GodsCreature}};
	world.sizes = {{k_Person, 1.0f}, {k_GodsCreature, 0.4f}};
	auto mind = SwitchedOnLikeThePerson();
	mind.creatureLike = PlayerNames::NEUTRAL;
	Start(world, PlayerNames::PLAYER_TWO, mind);
	EXPECT_FLOAT_EQ(world.sizes.at(k_GodsCreature), 0.9f);
}

// A computer player's creature that a script controls learns none of its player's miracles, and still takes its size
TEST(ComputerPlayerStart, ACreatureThatAScriptControlsLearnsNoMiracleButTakesItsSize)
{
	FakeWorld world;
	world.creatures = {{PlayerNames::PLAYER_ONE, k_Person}, {PlayerNames::PLAYER_TWO, k_GodsCreature}};
	world.sizes = {{k_Person, 1.0f}, {k_GodsCreature, 0.4f}};
	world.temples = {PlayerNames::PLAYER_TWO};
	world.miracles.at(static_cast<size_t>(MagicType::Fireball)) = true;
	world.scripted = {k_GodsCreature};
	auto mind = SwitchedOnLikeThePerson();
	Start(world, PlayerNames::PLAYER_TWO, mind);
	EXPECT_TRUE(world.taught.empty());
	EXPECT_FLOAT_EQ(world.sizes.at(k_GodsCreature), 0.9f);
}

TEST(ComputerPlayerStart, TheCreatureLearnsThePlayersMiraclesAndHealFoodWoodAndWater)
{
	FakeWorld world;
	world.creatures = {{PlayerNames::PLAYER_TWO, k_GodsCreature}};
	world.sizes = {{k_GodsCreature, 0.4f}};
	world.temples = {PlayerNames::PLAYER_TWO};
	world.miracles.at(static_cast<size_t>(MagicType::Fireball)) = true;
	world.miracles.at(static_cast<size_t>(MagicType::Water)) = true;
	world.miracles.at(static_cast<size_t>(MagicType::CreatureSpellItchy)) = true;
	auto mind = SwitchedOnLikeThePerson();
	Start(world, PlayerNames::PLAYER_TWO, mind);
	const std::vector<std::pair<entt::entity, MagicType>> expected {
	    {k_GodsCreature, MagicType::Fireball}, {k_GodsCreature, MagicType::Heal},
	    {k_GodsCreature, MagicType::Food},     {k_GodsCreature, MagicType::Wood},
	    {k_GodsCreature, MagicType::Water},    {k_GodsCreature, MagicType::CreatureSpellItchy},
	};
	EXPECT_EQ(world.taught, expected);
}

TEST(ComputerPlayerStart, EveryMiracleIsLearntWhenThePlayerCanCastEveryMiracle)
{
	CanCast canCast {};
	canCast.fill(true);
	EXPECT_EQ(MiraclesToLearn(canCast, true).size(), canCast.size() - 1);
	EXPECT_TRUE(MiraclesToLearn(canCast, false).empty());
}

TEST(ComputerPlayerStart, NoTempleOrNotAComputerPlayerOrTheLocalPlayerTeachesNothing)
{
	FakeWorld world;
	world.creatures = {{PlayerNames::PLAYER_ONE, k_Person}, {PlayerNames::PLAYER_TWO, k_GodsCreature}};
	world.sizes = {{k_Person, 1.0f}, {k_GodsCreature, 0.4f}};
	auto mind = SwitchedOnLikeThePerson();
	Start(world, PlayerNames::PLAYER_TWO, mind);
	EXPECT_TRUE(world.taught.empty());

	world.temples = {PlayerNames::PLAYER_ONE, PlayerNames::PLAYER_TWO};
	world.computerPlayers.clear();
	ComputerPlayer human {.switchedOn = true};
	Start(world, PlayerNames::PLAYER_TWO, human);
	EXPECT_TRUE(world.taught.empty());

	world.computerPlayers = {PlayerNames::PLAYER_ONE};
	auto local = SwitchedOnLikeThePerson();
	Start(world, PlayerNames::PLAYER_ONE, local);
	EXPECT_TRUE(world.taught.empty());
	EXPECT_FLOAT_EQ(world.sizes.at(k_Person), 1.0f);
}

TEST(ComputerPlayerStart, InASkirmishAPlayerWithATempleButNoCreatureGetsOneOfSeventeenSpeciesAtThePen)
{
	FakeWorld world;
	world.temples = {PlayerNames::PLAYER_TWO};
	world.pens = {{PlayerNames::PLAYER_TWO, glm::vec3(10.0f, 2.0f, 20.0f)}};
	world.roll = 6;
	auto mind = SwitchedOnLikeThePerson();
	Start(world, PlayerNames::PLAYER_TWO, mind);
	ASSERT_EQ(world.rangesAsked, std::vector<uint32_t> {17});
	ASSERT_EQ(world.made.size(), 1);
	EXPECT_EQ(world.made[0].first, CreatureType::Horse);
	EXPECT_EQ(world.made[0].second, glm::vec3(10.0f, 2.0f, 20.0f));
	// The new creature learns the miracles that it always knows
	EXPECT_EQ(world.taught.size(), k_AlwaysKnown.size());
}

TEST(ComputerPlayerStart, OutsideASkirmishOrWithNoTempleNoCreatureIsMade)
{
	FakeWorld story;
	story.skirmish = false;
	story.temples = {PlayerNames::PLAYER_TWO};
	story.pens = {{PlayerNames::PLAYER_TWO, glm::vec3(0.0f)}};
	auto mind = SwitchedOnLikeThePerson();
	Start(story, PlayerNames::PLAYER_TWO, mind);
	EXPECT_TRUE(story.made.empty());

	FakeWorld noTemple;
	auto other = SwitchedOnLikeThePerson();
	Start(noTemple, PlayerNames::PLAYER_TWO, other);
	EXPECT_TRUE(noTemple.made.empty());
	EXPECT_TRUE(noTemple.rangesAsked.empty());
}

// In a network game the start makes no creature for a computer god, even one with a temple and a pen
TEST(ComputerPlayerStart, InANetworkGameNoCreatureIsMade)
{
	FakeWorld network;
	network.network = true;
	network.temples = {PlayerNames::PLAYER_TWO};
	network.pens = {{PlayerNames::PLAYER_TWO, glm::vec3(0.0f)}};
	auto mind = SwitchedOnLikeThePerson();
	Start(network, PlayerNames::PLAYER_TWO, mind);
	EXPECT_TRUE(network.made.empty());
	EXPECT_TRUE(network.rangesAsked.empty());
}

TEST(ComputerPlayerStart, TheSpeciesNumberZeroIsTheApe)
{
	EXPECT_EQ(SpeciesFor(0), CreatureType::GiantApe);
	EXPECT_EQ(SpeciesFor(16), CreatureType::Gorilla);
}

// As it starts, a computer player's hand is put at its temple, on the land, or without a temple at (2150, 0, 2620),
// before anything else of its start
TEST(ComputerPlayerStart, TheHandStartsAtTheTempleOrAtTheFixedPlace)
{
	FakeWorld world;
	auto mind = SwitchedOnLikeThePerson();
	Start(world, PlayerNames::PLAYER_TWO, mind);
	ASSERT_EQ(world.handsPlaced.size(), 1u);
	EXPECT_EQ(world.handsPlaced[0], std::pair(PlayerNames::PLAYER_TWO, glm::vec3(2150.0f, 0.0f, 2620.0f)));
	FakeWorld withTemple;
	withTemple.templePlaces[PlayerNames::PLAYER_TWO] = glm::vec3(1000.0f, 30.0f, 2000.0f);
	auto other = SwitchedOnLikeThePerson();
	Start(withTemple, PlayerNames::PLAYER_TWO, other);
	ASSERT_EQ(withTemple.handsPlaced.size(), 1u);
	EXPECT_EQ(withTemple.handsPlaced[0].second, glm::vec3(1000.0f, 30.0f, 2000.0f));
}
