/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cmath>
#include <cstdint>

#include <algorithm>
#include <array>
#include <bit>
#include <limits>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include "3D/ObjectMatrix.h"
#include "Common/GameAngle.h"
#include "Common/GameDistance.h"
#include "Common/GameRandom.h"
#include "Creature/CreatureActionAgendas.h"
#include "Creature/CreatureDecisionTree.h"
#include "Creature/CreatureDesires.h"
#include "Creature/CreatureDrink.h"
#include "Creature/CreatureEmoteAgendas.h"
#include "Creature/CreatureFace.h"
#include "Creature/CreatureHangAround.h"
#include "Creature/CreatureIdleMind.h"
#include "Creature/CreatureLayers.h"
#include "Creature/CreatureLocomotion.h"
#include "Creature/CreatureLook.h"
#include "Creature/CreaturePlanner.h"
#include "Creature/CreatureRestAndHome.h"
#include "Creature/CreatureTownHelp.h"

using namespace openblack;
using namespace openblack::creature_look;
using creature_desires::Desire;
using creature_desires::Desires;
namespace animations = creature_layers::animations;

namespace
{
constexpr float k_Tolerance = 1e-4f;
constexpr float k_Turn = 0.1f;
constexpr float k_TurnsPerSecond = 10.0f;

/// Always draws the same number, less than the range
creature_mind::Random Always(uint32_t value)
{
	return [value](uint32_t range) { return range == 0 ? 0u : std::min(value, range - 1); };
}

/// A body that plays each action it is told to for some turns
struct FakeBody
{
	int turnsLeft {0};
	bool looping {false};
	std::vector<size_t> played;
	int sits {0};

	[[nodiscard]] creature_mind::Senses Senses() const
	{
		return {.seconds = k_Turn, .bodyBusy = turnsLeft > 0 || looping, .bodyLooping = looping};
	}

	void Obey(const creature_mind::Commands& commands, int actionTurns)
	{
		if (turnsLeft > 0)
		{
			--turnsLeft;
		}
		if (commands.endSit)
		{
			looping = false;
		}
		if (commands.playOnce.has_value() && turnsLeft == 0 && !looping)
		{
			played.push_back(*commands.playOnce);
			turnsLeft = actionTurns;
		}
		if (commands.startSequence && turnsLeft == 0)
		{
			looping = true;
			++sits;
		}
	}
};

Desires OneDesire(Desire desire, float value, float threshold, float increaseSeconds, float max = 1.0f)
{
	Desires desires;
	for (auto& state : desires.desires)
	{
		state.activated = false;
	}
	auto& state = desires[desire];
	state.activated = true;
	state.max = max;
	state.decay = 0.9f;
	state.increaseSeconds = increaseSeconds;
	state.sources.push_back({.type = 1, .value = value, .threshold = threshold, .multiplier = 1.0f});
	return desires;
}
} // namespace

TEST(CreatureDesires, TheSigmoidSteps)
{
	const auto& table = game_math::k_Sigmoid;
	EXPECT_EQ(creature_desires::Sigmoid(0.5f, 0.0f), 0.0f);
	EXPECT_EQ(creature_desires::Sigmoid(0.5f, -0.5f), 0.0f);
	EXPECT_EQ(creature_desires::Sigmoid(1.0f, 0.9f), 0.0f);
	// Exactly at the threshold is the middle step, 0.5
	EXPECT_EQ(creature_desires::Sigmoid(0.5f, 0.5f), table[20]);
	EXPECT_EQ(table[20], 0.5f);
	EXPECT_EQ(creature_desires::Sigmoid(0.0f, 1.0f), table[40]);
	EXPECT_EQ(creature_desires::Sigmoid(0.9f, 0.1f), table[4]);
	EXPECT_LT(creature_desires::Sigmoid(0.9f, 0.1f), 1e-6f);
	// Without the cut off a value of 0 reads its step; a threshold of 1 still gives nothing
	EXPECT_EQ(creature_desires::SigmoidStep(0.5f, 0.0f), table[10]);
	EXPECT_EQ(creature_desires::SigmoidStep(1.0f, 0.9f), 0.0f);
	// Both are the shared game maths' sigmoids
	for (const float threshold : {-0.9f, -0.2f, 0.0f, 0.3f, 0.5f, 0.99f})
	{
		for (const float value : {-1.5f, -0.4f, 0.0f, 0.01f, 0.25f, 0.6f, 1.0f, 2.0f})
		{
			EXPECT_EQ(creature_desires::Sigmoid(threshold, value), game_math::CreatureSigmoidThreshold(threshold, value));
			EXPECT_EQ(creature_desires::SigmoidStep(threshold, value), game_math::SigmoidThreshold(threshold, value));
		}
	}
}

/// The table written as rounded decimals, as an earlier port of the creature had it, is not the game's: 14 of its 41
/// steps are a float or two off the bits stored in the game. The sigmoid uses the game's
TEST(CreatureDesires, ADecimalTableIsNotTheGames)
{
	constexpr std::array<float, 41> k_Decimal {
	    0.0f,         3.6e-9f,      1e-8f,       2.8e-8f,     7.78e-8f,     2.163e-7f,    6.018e-7f,
	    1.674e-6f,    4.6568e-6f,   1.29542e-5f, 3.60351e-5f, 1.002359e-4f, 2.787865e-4f, 7.751431e-4f,
	    0.002153319f, 0.005967208f, 0.01642494f, 0.04439174f, 0.1144373f,   0.2644244f,   0.5f,
	    0.7355757f,   0.8855627f,   0.9556082f,  0.9835750f,  0.9940328f,   0.9978467f,   0.9992248f,
	    0.9997212f,   0.9998997f,   0.9999639f,  0.9999871f,  0.9999954f,   0.9999983f,   0.9999994f,
	    0.9999998f,   0.9999999f,   1.0f,        1.0f,        1.0f,         1.0f,
	};
	constexpr std::array<size_t, 14> k_Differ {16, 18, 19, 23, 24, 26, 27, 29, 30, 31, 32, 33, 35, 36};
	const auto& table = game_math::k_Sigmoid;
	for (size_t i = 0; i < table.size(); ++i)
	{
		const auto ulps = std::abs(static_cast<int64_t>(std::bit_cast<uint32_t>(table.at(i))) -
		                           static_cast<int64_t>(std::bit_cast<uint32_t>(k_Decimal.at(i))));
		const bool listed = std::ranges::find(k_Differ, i) != k_Differ.end();
		EXPECT_EQ(ulps != 0, listed) << "step " << i;
		EXPECT_LE(ulps, 2) << "step " << i;
	}
}

TEST(CreatureDesires, ADesireGrowsByItsDriveOverItsIncreaseTime)
{
	// A source fully past its threshold drives the desire up by 1 in two seconds
	auto desires = OneDesire(Desire::Hunger, 1.0f, 0.0f, 2.0f);
	for (int i = 0; i < 10; ++i)
	{
		creature_desires::UpdateDesires(desires, k_TurnsPerSecond);
	}
	EXPECT_NEAR(desires[Desire::Hunger].value, 0.5f, k_Tolerance);
	EXPECT_NEAR(desires.sum, 0.5f, k_Tolerance);
	for (int i = 0; i < 20; ++i)
	{
		creature_desires::UpdateDesires(desires, k_TurnsPerSecond);
	}
	EXPECT_NEAR(desires[Desire::Hunger].value, 1.0f, k_Tolerance);
}

TEST(CreatureDesires, ADesireWithoutDriveFades)
{
	auto desires = OneDesire(Desire::Play, 0.0f, 0.5f, 5.0f);
	desires[Desire::Play].value = 1.0f;
	creature_desires::UpdateDesires(desires, k_TurnsPerSecond);
	EXPECT_NEAR(desires[Desire::Play].value, 0.9f, k_Tolerance);
}

TEST(CreatureDesires, NoIncreaseTimeAndAValueThatIsNoNumberGoAsTheGamesDo)
{
	// A drive over no time takes the desire to its cap
	auto driven = OneDesire(Desire::Hunger, 1.0f, 0.0f, 0.0f);
	driven[Desire::Hunger].value = 0.3f;
	creature_desires::UpdateDesires(driven, k_TurnsPerSecond);
	EXPECT_EQ(driven[Desire::Hunger].value, 1.0f);
	// No drive over no time is no number, so the desire decays
	auto idle = OneDesire(Desire::Hunger, 0.0f, 0.5f, 0.0f);
	idle[Desire::Hunger].value = 0.5f;
	creature_desires::UpdateDesires(idle, k_TurnsPerSecond);
	EXPECT_EQ(idle[Desire::Hunger].value, 0.5f * 0.9f);
	// A value that is no number takes the floor
	auto unknown = OneDesire(Desire::Hunger, 1.0f, 0.0f, 2.0f);
	unknown[Desire::Hunger].value = std::numeric_limits<float>::quiet_NaN();
	creature_desires::UpdateDesires(unknown, k_TurnsPerSecond);
	EXPECT_EQ(unknown[Desire::Hunger].value, 0.0f);
}

TEST(CreatureDesires, SuppressedForLongerItsPlanIsWorthNothing)
{
	auto desires = OneDesire(Desire::Anger, 1.0f, 0.0f, 1.0f);
	creature_desires::Suppress(desires, Desire::Anger, 2.0f, k_TurnsPerSecond);
	EXPECT_TRUE(desires[Desire::Anger].planVoided);
	desires[Desire::Anger].planVoided = false;
	// Not for a shorter suppression, nor one as long
	creature_desires::Suppress(desires, Desire::Anger, 1.0f, k_TurnsPerSecond);
	creature_desires::Suppress(desires, Desire::Anger, 2.0f, k_TurnsPerSecond);
	EXPECT_FALSE(desires[Desire::Anger].planVoided);
	creature_desires::Suppress(desires, Desire::Anger, 2.5f, k_TurnsPerSecond);
	EXPECT_TRUE(desires[Desire::Anger].planVoided);
}

TEST(CreatureDesires, ASuppressedDesireOnlyFades)
{
	auto desires = OneDesire(Desire::Anger, 1.0f, 0.0f, 1.0f);
	desires[Desire::Anger].value = 0.5f;
	creature_desires::Suppress(desires, Desire::Anger, 1.0f, k_TurnsPerSecond);
	for (int i = 0; i < 9; ++i)
	{
		creature_desires::UpdateDesires(desires, k_TurnsPerSecond);
	}
	const auto faded = desires[Desire::Anger].value;
	EXPECT_LT(faded, 0.5f);
	creature_desires::UpdateDesires(desires, k_TurnsPerSecond);
	EXPECT_NEAR(desires[Desire::Anger].value, faded + 0.1f, k_Tolerance);
	// A shorter suppression doesn't cut a longer one short
	creature_desires::Suppress(desires, Desire::Anger, 2.0f, k_TurnsPerSecond);
	creature_desires::Suppress(desires, Desire::Anger, 0.5f, k_TurnsPerSecond);
	EXPECT_EQ(desires[Desire::Anger].suppressedTurns, 20u);
}

TEST(CreatureDesires, SourcesReadTheirStateThenFade)
{
	auto desires = OneDesire(Desire::Tiredness, 0.4f, 0.5f, 2.0f);
	desires[Desire::Tiredness].sources.push_back({.type = 2, .value = 1.0f, .threshold = 0.5f, .multiplier = 0.5f});
	creature_desires::UpdateSources(desires, [](uint32_t type, const Desires&) -> std::optional<float> {
		return type == 1 ? std::optional(0.8f) : std::nullopt;
	});
	EXPECT_NEAR(desires[Desire::Tiredness].sources[0].value, 0.8f, k_Tolerance);
	EXPECT_NEAR(desires[Desire::Tiredness].sources[1].value, 0.5f, k_Tolerance);
	EXPECT_NEAR(*creature_desires::SourceValue(desires[Desire::Tiredness], 2), 0.5f, k_Tolerance);
	EXPECT_FALSE(creature_desires::SourceValue(desires[Desire::Tiredness], 3).has_value());
}

TEST(CreatureDesires, InnateSourcesReadThePersonalityAndMakingThemFullSetsIt)
{
	namespace sources = creature_desires::sources;
	// the five innate sources read the personality's first five values, in its order; no other source reads it
	EXPECT_EQ(creature_desires::InnateTrait(sources::k_InnateKindness), std::optional<size_t>(0));
	EXPECT_EQ(creature_desires::InnateTrait(sources::k_InnateAggression), std::optional<size_t>(1));
	EXPECT_EQ(creature_desires::InnateTrait(sources::k_InnateLethargy), std::optional<size_t>(2));
	EXPECT_EQ(creature_desires::InnateTrait(sources::k_InnateFriendliness), std::optional<size_t>(3));
	EXPECT_EQ(creature_desires::InnateTrait(sources::k_InnateCommunicativeness), std::optional<size_t>(4));
	EXPECT_FALSE(creature_desires::InnateTrait(sources::k_CompassionFromWatchingPlayer).has_value());
	EXPECT_FALSE(creature_desires::InnateTrait(sources::k_Sadness).has_value());

	Desires desires;
	desires[Desire::Compassion].sources = {
	    {.type = sources::k_InnateKindness, .value = 0.2f, .multiplier = 0.5f},
	    {.type = sources::k_CompassionFromWatchingPlayer, .value = 0.1f, .multiplier = 0.5f},
	};
	desires[Desire::Anger].sources = {{.type = sources::k_AngerFromDamage, .value = 0.1f, .multiplier = 0.5f}};
	std::array<float, 9> personality {0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f, 0.0f, 0.0f, 0.0f};
	const auto read = [&personality](uint32_t type, const Desires&) -> std::optional<float> {
		const auto trait = creature_desires::InnateTrait(type);
		return trait.has_value() ? std::optional(personality.at(*trait)) : std::nullopt;
	};
	// each turn the innate source reads its value again, then fades; the others only fade
	creature_desires::UpdateSources(desires, read);
	EXPECT_EQ(desires[Desire::Compassion].sources[0].value, 0.3f * 0.5f);
	EXPECT_EQ(desires[Desire::Compassion].sources[1].value, 0.1f * 0.5f);
	creature_desires::UpdateSources(desires, read);
	EXPECT_EQ(desires[Desire::Compassion].sources[0].value, 0.3f * 0.5f);

	// made full, every source is 1 and noted, but anger from being damaged, which stays and is not noted
	creature_desires::MakeSourcesFull(desires, Desire::Compassion);
	creature_desires::MakeSourcesFull(desires, Desire::Anger);
	EXPECT_EQ(desires[Desire::Compassion].sources[0].value, 1.0f);
	EXPECT_EQ(desires[Desire::Compassion].sources[1].value, 1.0f);
	EXPECT_EQ(desires[Desire::Anger].sources[0].value, 0.1f * 0.5f * 0.5f);
	EXPECT_TRUE(desires.madeFull.test(sources::k_InnateKindness));
	EXPECT_TRUE(desires.madeFull.test(sources::k_CompassionFromWatchingPlayer));
	EXPECT_FALSE(desires.madeFull.test(sources::k_AngerFromDamage));

	// taken by the mind, the innate one sets its personality value to all of it and the notes are cleared, so the
	// source reads full from then on
	creature_desires::TakeMadeFull(desires, personality);
	EXPECT_EQ(personality[0], 1.0f);
	EXPECT_EQ(personality[1], 0.4f);
	EXPECT_EQ(personality[5], 0.8f);
	EXPECT_TRUE(desires.madeFull.none());
	creature_desires::UpdateSources(desires, read);
	EXPECT_EQ(desires[Desire::Compassion].sources[0].value, 0.5f);
	EXPECT_EQ(desires[Desire::Compassion].sources[1].value, 0.5f);
}

TEST(CreatureDesires, TheWishToImpressVillagersGrowsByHalvesAndFadesWithTheSources)
{
	creature_desires::Desires desires;
	desires[Desire::Impress].sources.push_back(
	    {.type = creature_desires::sources::k_ImpressFromSeeingVillagers, .value = 1.0f, .multiplier = 0.999f});
	const auto read = [](uint32_t type, const Desires& d) -> std::optional<float> {
		return type == creature_desires::sources::k_ImpressFromSeeingVillagers ? std::optional(d.impressVillagers)
		                                                                       : std::nullopt;
	};
	// it starts at none, and a source of its kind reads it before it fades
	creature_desires::UpdateSources(desires, read);
	EXPECT_EQ(desires.impressVillagers, 0.0f);
	EXPECT_EQ(desires[Desire::Impress].sources[0].value, 0.0f);
	// each sighting adds a half, kept at 1 at most
	creature_desires::SeeVillagerToImpress(desires);
	EXPECT_EQ(desires.impressVillagers, 0.5f);
	creature_desires::SeeVillagerToImpress(desires);
	creature_desires::SeeVillagerToImpress(desires);
	EXPECT_EQ(desires.impressVillagers, 1.0f);
	// a turn of the sources: the source reads 1 and takes its own fade, then the wish fades by the game's 0.99
	creature_desires::UpdateSources(desires, read);
	EXPECT_EQ(desires[Desire::Impress].sources[0].value, 0.999f);
	EXPECT_EQ(desires.impressVillagers, 0.99f);
	creature_desires::UpdateSources(desires, read);
	EXPECT_EQ(desires[Desire::Impress].sources[0].value, 0.99f * 0.999f);
	EXPECT_EQ(desires.impressVillagers, 0.99f * 0.99f);
	// a sighting of a faded wish adds its half to what is left
	creature_desires::SeeVillagerToImpress(desires);
	EXPECT_EQ(desires.impressVillagers, 1.0f);
	desires.impressVillagers = 0.25f;
	creature_desires::SeeVillagerToImpress(desires);
	EXPECT_EQ(desires.impressVillagers, 0.75f);
}

TEST(CreatureDesires, ASourceBelongsToTheFirstDesireThatGrowsFromIt)
{
	creature_desires::Desires desires;
	desires[Desire::Compassion].sources = {{.type = 3}};
	desires[Desire::Anger].sources = {{.type = 7}, {.type = 3}};
	EXPECT_EQ(creature_desires::DesireOfSource(desires, 3), Desire::Compassion);
	EXPECT_EQ(creature_desires::DesireOfSource(desires, 7), Desire::Anger);
	EXPECT_FALSE(creature_desires::DesireOfSource(desires, 60).has_value());
}

TEST(CreatureDesires, CreatedFromTheSetup)
{
	std::array<creature_desires::DesireSetup, creature_desires::k_DesireCount> setup {};
	setup.at(static_cast<size_t>(Desire::Hunger)) = {
	    .max = 2.0f,
	    .decayMin = 0.9f,
	    .decayMax = 1.0f,
	    .increaseSeconds = 20.0f,
	    .sources = {{.type = 14, .value = 0.0f, .threshold = 0.4f, .multiplier = 1.0f},
	                {.type = creature_desires::k_NoSource, .value = 0.0f, .threshold = 0.0f, .multiplier = 1.0f}},
	};
	const auto desires = creature_desires::Create(setup, [](float low, float high) { return (low + high) / 2.0f; });
	const auto& hunger = desires[Desire::Hunger];
	EXPECT_FLOAT_EQ(hunger.max, 2.0f);
	EXPECT_FLOAT_EQ(hunger.decay, 0.95f);
	EXPECT_FLOAT_EQ(hunger.increaseSeconds, 20.0f);
	ASSERT_EQ(hunger.sources.size(), 1u);
	EXPECT_EQ(hunger.sources[0].type, 14u);
}

TEST(CreatureDesires, TheGatheringFlagCountsEveryDesireAsActivatedWhateverItsOwnSwitch)
{
	// A desire counts as activated by its own switch, or by the game's gathering flag (the playground island's)
	const std::array<creature_desires::DesireSetup, creature_desires::k_DesireCount> setup {};
	auto desires = creature_desires::Create(setup, [](float low, float) { return low; });
	EXPECT_FALSE(desires.everyDesireActivated);
	EXPECT_FALSE(desires.IsActivated(Desire::Hunger));
	desires[Desire::Anger].activated = true;
	EXPECT_TRUE(desires.IsActivated(Desire::Anger));
	desires.everyDesireActivated = true;
	for (size_t d = 0; d < creature_desires::k_DesireCount; ++d)
	{
		EXPECT_TRUE(desires.IsActivated(d)) << creature_desires::Name(static_cast<Desire>(d));
	}
	// its own switches are left as they were: off again with the flag, only anger stays on
	EXPECT_FALSE(desires[Desire::Hunger].activated);
	desires.everyDesireActivated = false;
	EXPECT_FALSE(desires.IsActivated(Desire::Hunger));
	EXPECT_TRUE(desires.IsActivated(Desire::Anger));

	// a creature made while the flag is on starts with every switch on, as the game's set-up reads the flag
	const auto made = creature_desires::Create(
	    setup, [](float low, float) { return low; }, true);
	EXPECT_TRUE(made.everyDesireActivated);
	EXPECT_TRUE(std::ranges::all_of(made.desires, &creature_desires::DesireState::activated));
}

TEST(CreatureDesires, EachDesireDrawsItsDecayOnceInDesireOrder)
{
	// The game draws once per desire, in desire order, whether or not the desire has sources; every desire starts at 0
	std::array<creature_desires::DesireSetup, creature_desires::k_DesireCount> setup {};
	for (size_t d = 0; d < setup.size(); ++d)
	{
		setup.at(d).decayMin = 0.5f + static_cast<float>(d) * 0.01f;
		setup.at(d).decayMax = setup.at(d).decayMin + 0.001f;
	}
	std::vector<std::pair<float, float>> draws;
	const auto desires = creature_desires::Create(setup, [&draws](float low, float high) {
		draws.emplace_back(low, high);
		return low;
	});
	ASSERT_EQ(draws.size(), creature_desires::k_DesireCount);
	for (size_t d = 0; d < draws.size(); ++d)
	{
		EXPECT_EQ(draws[d].first, setup.at(d).decayMin);
		EXPECT_EQ(draws[d].second, setup.at(d).decayMax);
		EXPECT_EQ(desires.desires.at(d).decay, setup.at(d).decayMin);
		EXPECT_EQ(desires.desires.at(d).value, 0.0f);
	}
}

TEST(CreatureDesires, GrowingUpBringsAndTakesDesires)
{
	Desires desires;
	desires[Desire::Fear].suppressedTurns = 50;
	const std::vector<creature_desires::PhaseDesires> phases {
	    {.add = {Desire::Fear, Desire::Tiredness}, .remove = {}},
	    {.add = {Desire::Hunger}, .remove = {Desire::Tiredness}},
	};
	creature_desires::ActivateForPhase(desires, phases, 0);
	EXPECT_TRUE(desires[Desire::Fear].activated);
	EXPECT_TRUE(desires[Desire::Tiredness].activated);
	EXPECT_FALSE(desires[Desire::Hunger].activated);
	EXPECT_EQ(desires[Desire::Fear].suppressedTurns, 0u);
	creature_desires::ActivateForPhase(desires, phases, 1);
	EXPECT_TRUE(desires[Desire::Hunger].activated);
	EXPECT_FALSE(desires[Desire::Tiredness].activated);
}

TEST(CreatureDesires, EachShowableDesireHasItsEmote)
{
	EXPECT_EQ(creature_desires::EmoteFor(Desire::Hunger), animations::k_Hungry);
	EXPECT_EQ(creature_desires::EmoteFor(Desire::AttractAttention), animations::k_FriendlyWave);
	EXPECT_EQ(creature_desires::EmoteFor(Desire::Tiredness), animations::k_Tired);
	EXPECT_EQ(creature_desires::EmoteFor(Desire::Impress), animations::k_Summon);
	EXPECT_EQ(creature_desires::EmoteFor(Desire::GetColder), animations::k_Hot);
	EXPECT_FALSE(creature_desires::EmoteFor(Desire::Wanderlust).has_value());
}

TEST(CreatureDesires, TheStrongestShowableDesire)
{
	Desires desires;
	desires[Desire::Wanderlust].value = 0.9f;
	desires[Desire::Hunger].value = 0.5f;
	desires[Desire::Play].value = 0.6f;
	desires[Desire::Play].activated = false;
	desires[Desire::Sadness].value = 0.3f;
	EXPECT_EQ(creature_desires::StrongestShowable(desires, 0.2f), Desire::Hunger);
	EXPECT_FALSE(creature_desires::StrongestShowable(desires, 0.55f).has_value());
}

TEST(CreatureDesires, ShowingItsStateSoonAfterAStrokeOrSlapShowsHowItFeelsUntilItHasShownItsStateOnce)
{
	Desires desires;
	desires[Desire::Hunger].value = 0.5f;
	constexpr uint32_t k_Window = 100;
	EXPECT_EQ(creature_desires::CommunicatedAction(desires, 99, k_Window, 0.0f), animations::k_Happy);
	EXPECT_EQ(creature_desires::CommunicatedAction(desires, 0, k_Window, -0.1f), animations::k_Sad);
	EXPECT_EQ(creature_desires::CommunicatedAction(desires, 0, k_Window, std::numeric_limits<float>::quiet_NaN()),
	          animations::k_Sad);
	// From the window's last turn on, or once it has carried a plan to show its state to its end, it shows a desire
	EXPECT_EQ(creature_desires::CommunicatedAction(desires, k_Window, k_Window, 0.5f), animations::k_Hungry);
	desires[Desire::ManifestState].completions = 1;
	EXPECT_EQ(creature_desires::CommunicatedAction(desires, 0, k_Window, 0.5f), animations::k_Hungry);
}

TEST(CreatureDesires, ShowingItsStateShowsItsStrongestShowableDesireOfAnyStrength)
{
	Desires desires;
	constexpr uint32_t k_Window = 100;
	constexpr uint32_t k_Long = 1000;
	// No desire it can show has any strength: nothing to show
	desires[Desire::Wanderlust].value = 0.9f;
	EXPECT_FALSE(creature_desires::CommunicatedAction(desires, k_Long, k_Window, 0.0f).has_value());
	// The weakest strength counts; one not activated does not
	desires[Desire::Sadness].value = 0.01f;
	desires[Desire::Play].value = 0.6f;
	desires[Desire::Play].activated = false;
	EXPECT_EQ(creature_desires::CommunicatedAction(desires, k_Long, k_Window, 0.0f), animations::k_Sad);
	// The first of equals by the desires' order
	desires[Desire::Hunger].value = 0.3f;
	desires[Desire::Tiredness].value = 0.3f;
	EXPECT_EQ(creature_desires::CommunicatedAction(desires, k_Long, k_Window, 0.0f), animations::k_Hungry);
}

TEST(CreatureIdleMind, ShowingItsStateTurnsToTheCameraFirst)
{
	using namespace creature_mind;
	const auto agenda = CommunicateState(glm::vec2 {3.0f, 4.0f}, glm::vec2 {7.0f, 8.0f});
	ASSERT_EQ(agenda.size(), 2u);
	EXPECT_EQ(agenda[0].kind, Step::Kind::Move);
	EXPECT_EQ(agenda[0].movement.kind, Movement::Kind::TurnToFace);
	EXPECT_EQ(agenda[0].movement.point, glm::vec2(3.0f, 4.0f));
	EXPECT_FALSE(agenda[0].main);
	EXPECT_EQ(agenda[1].kind, Step::Kind::CommunicateToPlayer);
	EXPECT_TRUE(agenda[1].main);
	for (const auto& step : agenda)
	{
		EXPECT_EQ(step.face, creature_face::Cue::AttitudeToPlayer);
		ASSERT_TRUE(step.gaze.has_value());
		EXPECT_TRUE(step.gaze->camera);
	}
	// with no camera seen the turn is still there, to where it stands, as the game's agenda has it
	const auto alone = CommunicateState(std::nullopt, glm::vec2 {7.0f, 8.0f});
	ASSERT_EQ(alone.size(), 2u);
	EXPECT_EQ(alone[0].movement.kind, Movement::Kind::TurnToFace);
	EXPECT_EQ(alone[0].movement.point, glm::vec2(7.0f, 8.0f));
	EXPECT_EQ(alone[1].kind, Step::Kind::CommunicateToPlayer);
}

TEST(CreatureIdleMind, ShowingItsStateHoldsBackTheDesireOnEveryTryAndPlaysWhatItHasToShow)
{
	using namespace creature_mind;
	IdleMind mind;
	// the showing step alone, the turn before it done
	Plan(mind, Activity::ShowDesire, {CommunicateState(std::nullopt, glm::vec2(0.0f)).back()});
	uint32_t draws = 0;
	const Random counting = [&draws](uint32_t) {
		++draws;
		return 0u;
	};
	Senses senses {.seconds = 0.1f, .bodyBusy = true, .communicated = animations::k_Hungry};
	// Refused while the body is busy: held back all the same, and its individual action draws for its mirror
	auto commands = Think(mind, senses, counting);
	EXPECT_TRUE(commands.holdBackShowingState);
	EXPECT_FALSE(commands.playOnce.has_value());
	EXPECT_EQ(draws, 1u);
	EXPECT_FALSE(mind.stepStarted);
	senses.bodyBusy = false;
	commands = Think(mind, senses, counting);
	EXPECT_TRUE(commands.holdBackShowingState);
	EXPECT_EQ(commands.playOnce, std::optional<size_t>(animations::k_Hungry));
	EXPECT_TRUE(mind.stepStarted);
	// Done once the body plays no action
	senses.bodyBusy = true;
	commands = Think(mind, senses, counting);
	EXPECT_FALSE(commands.holdBackShowingState);
	EXPECT_EQ(mind.step, 0u);
	senses.bodyBusy = false;
	Think(mind, senses, counting);
	EXPECT_EQ(mind.step, 1u);
	EXPECT_FALSE(mind.gaveUp);
}

TEST(CreatureIdleMind, ShowingItsStateWithNothingToShowGivesUpTheAgenda)
{
	using namespace creature_mind;
	for (const bool busy : {true, false})
	{
		IdleMind mind;
		std::vector<Step> agenda {CommunicateState(std::nullopt, glm::vec2(0.0f)).back()};
		agenda.push_back({.kind = Step::Kind::Wait, .seconds = 1.0f});
		Plan(mind, Activity::ShowDesire, agenda);
		const Senses senses {.seconds = 0.1f, .bodyBusy = busy};
		const auto commands = Think(mind, senses, Always(0));
		EXPECT_TRUE(commands.holdBackShowingState) << busy;
		EXPECT_FALSE(commands.playOnce.has_value()) << busy;
		EXPECT_TRUE(mind.gaveUp) << busy;
		EXPECT_EQ(mind.step, mind.agenda.size()) << busy;
	}
}

TEST(CreatureIdleMind, WaitingForAThingToLandEndsWhenItIsOnTheMapAndGivesUpWhenItIsGone)
{
	using namespace creature_mind;
	const std::vector<Step> agenda {{.kind = Step::Kind::WaitInMap, .object = 7}, {.kind = Step::Kind::Wait, .seconds = 1.0f}};
	IdleMind mind;
	Plan(mind, Activity::Planned, agenda);
	Senses senses {.seconds = 0.1f, .objectInMap = false};
	Think(mind, senses, Always(0));
	Think(mind, senses, Always(0));
	EXPECT_EQ(mind.step, 0u);
	senses.objectInMap = true;
	Think(mind, senses, Always(0));
	EXPECT_EQ(mind.step, 1u);
	EXPECT_FALSE(mind.gaveUp);
	// gone: the rest of the agenda is given up
	Plan(mind, Activity::Planned, agenda);
	senses.objectInMap.reset();
	Think(mind, senses, Always(0));
	Think(mind, senses, Always(0));
	EXPECT_EQ(mind.step, agenda.size());
	EXPECT_TRUE(mind.gaveUp);
}

TEST(CreatureIdleMind, LettingGoOfWhatThePlanActsOnIsDoneAsItStarts)
{
	using namespace creature_mind;
	const std::vector<Step> agenda {{.kind = Step::Kind::ClearObjectToActOn}, {.kind = Step::Kind::Wait, .seconds = 1.0f}};
	IdleMind mind;
	Plan(mind, Activity::Planned, agenda);
	int draws = 0;
	const Random counting = [&draws](uint32_t) {
		++draws;
		return 0u;
	};
	// it waits for the body like any step but a wait, then tells the mind and is done, with no face and no draw
	Senses senses {.seconds = 0.1f, .bodyBusy = true};
	auto commands = Think(mind, senses, counting);
	EXPECT_FALSE(commands.clearObjectToActOn);
	EXPECT_EQ(mind.step, 0u);
	senses.bodyBusy = false;
	commands = Think(mind, senses, counting);
	EXPECT_TRUE(commands.clearObjectToActOn);
	EXPECT_FALSE(commands.face.has_value());
	EXPECT_EQ(draws, 0);
	EXPECT_EQ(mind.step, 1u);
	EXPECT_FALSE(mind.stepStarted);
	EXPECT_FALSE(mind.gaveUp);
	// the next step starts on the next turn, and nothing more is let go of
	commands = Think(mind, senses, counting);
	EXPECT_FALSE(commands.clearObjectToActOn);
	EXPECT_TRUE(mind.stepStarted);
}

TEST(CreatureIdleMind, CoolingDownIsDoneAsItStarts)
{
	using namespace creature_mind;
	const std::vector<Step> agenda {{.kind = Step::Kind::CoolDown}, {.kind = Step::Kind::Wait, .seconds = 1.0f}};
	IdleMind mind;
	Plan(mind, Activity::Planned, agenda);
	int draws = 0;
	const Random counting = [&draws](uint32_t) {
		++draws;
		return 0u;
	};
	// it waits for the body like any step but a wait, then its fire stops once, with no face and no draw
	Senses senses {.seconds = 0.1f, .bodyBusy = true};
	auto commands = Think(mind, senses, counting);
	EXPECT_FALSE(commands.coolDown);
	senses.bodyBusy = false;
	commands = Think(mind, senses, counting);
	EXPECT_TRUE(commands.coolDown);
	EXPECT_FALSE(commands.face.has_value());
	EXPECT_EQ(draws, 0);
	EXPECT_EQ(mind.step, 1u);
	commands = Think(mind, senses, counting);
	EXPECT_FALSE(commands.coolDown);
	EXPECT_TRUE(mind.stepStarted);
}

// The casting pose starts as a static action does: its draw of one plays it left to right, unless a script set the
// body to real time, when the draw is made all the same (docs/wiki/creature/casting.md#the-pose)
TEST(CreatureIdleMind, TheCastingPosePlaysOnTheSideItsStartDrew)
{
	const auto start = [](uint32_t draw, bool realSpeed) {
		creature_mind::IdleMind mind;
		creature_mind::Plan(mind, creature_mind::Activity::Told,
		                    {{.kind = creature_mind::Step::Kind::Cast, .seconds = 3.0f, .sequence = {40, 41, 42}}});
		auto senses = FakeBody {}.Senses();
		senses.realSpeed = realSpeed;
		const auto commands = creature_mind::Think(mind, senses, Always(draw));
		EXPECT_TRUE(commands.startSequence.has_value());
		return commands.mirrored;
	};
	EXPECT_TRUE(start(1, false));
	EXPECT_FALSE(start(0, false));
	EXPECT_FALSE(start(1, true));
}

// A faint falls to the side its start draws, whatever the body's speed, and starts at once, a busy body or not
TEST(CreatureIdleMind, AFaintFallsToTheSideItsStartDrawsWhateverItsSpeed)
{
	const creature_mind::Step faint {.kind = creature_mind::Step::Kind::Static,
	                                 .sequence = {50, 50, 51},
	                                 .holdLoop = true,
	                                 .mirrorAtRandom = true,
	                                 .closedEyes = true,
	                                 .faint = true};
	const auto start = [&faint](uint32_t draw, bool realSpeed) {
		creature_mind::IdleMind mind;
		creature_mind::Plan(mind, creature_mind::Activity::Told, {faint});
		auto senses = FakeBody {}.Senses();
		senses.realSpeed = realSpeed;
		const auto commands = creature_mind::Think(mind, senses, Always(draw));
		EXPECT_TRUE(commands.startSequence.has_value());
		return commands.mirrored;
	};
	EXPECT_TRUE(start(1, false));
	EXPECT_FALSE(start(0, false));
	EXPECT_TRUE(start(1, true));
	// a busy body does not hold it back: it starts at once, with its one draw
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Told, {faint});
	creature_mind::Senses senses {.seconds = 0.1f, .turnsPerSecond = 10, .bodyBusy = true};
	uint32_t draws = 0;
	const creature_mind::Random counting = [&draws](uint32_t) {
		++draws;
		return 0u;
	};
	const auto commands = creature_mind::Think(mind, senses, counting);
	EXPECT_TRUE(commands.startSequence.has_value());
	EXPECT_TRUE(commands.fainted);
	EXPECT_EQ(draws, 1u);
	EXPECT_TRUE(mind.stepStarted);
}

TEST(CreatureIdleMind, BeingIdleIsWaitingThenYawningTwice)
{
	creature_mind::IdleMind mind;
	FakeBody body;
	// Draws of 1: waits of 1.001 seconds, faces from the grimace and mirrored actions
	const auto random = Always(1);
	creature_mind::Plan(mind, creature_mind::Activity::BeIdle, creature_mind::BeIdle(random));
	std::vector<int> actionTurns;
	std::vector<creature_mind::Eyes> eyes;
	for (int turn = 0; turn < 200 && body.played.size() < 2; ++turn)
	{
		const auto commands = creature_mind::Think(mind, body.Senses(), random);
		if (turn == 0)
		{
			EXPECT_EQ(mind.activity, creature_mind::Activity::BeIdle);
			EXPECT_EQ(mind.agenda.size(), 4u);
			ASSERT_TRUE(commands.face.has_value());
			EXPECT_EQ(commands.face->face, creature_face::Face::Grimace);
			EXPECT_TRUE(commands.lookAbout);
		}
		if (commands.playOnce.has_value())
		{
			actionTurns.push_back(turn);
			EXPECT_EQ(*commands.playOnce, animations::k_Tired);
			EXPECT_TRUE(commands.mirrored);
			// just woken, it looks about as it yawns
			EXPECT_TRUE(commands.lookAbout);
		}
		if (commands.eyes != creature_mind::Eyes::Unchanged)
		{
			eyes.push_back(commands.eyes);
		}
		body.Obey(commands, 30);
	}
	ASSERT_EQ(actionTurns.size(), 2u);
	// The wait is the whole turns of its second, ten, counted from its first turn, then the yawn starts
	EXPECT_EQ(actionTurns[0], 10);
	// The yawn keeps the body busy 30 turns; the mind sees it free the turn after, starts the next wait on the one after
	// that, and yawns again 10 turns on
	EXPECT_EQ(actionTurns[1], 10 + 31 + 1 + 10);
	// each yawn makes the eyes sleepy, and they stay so after it, as the game's, until it stops what it does
	ASSERT_EQ(eyes.size(), 2u);
	EXPECT_EQ(eyes[0], creature_mind::Eyes::Sleepy);
	EXPECT_EQ(eyes[1], creature_mind::Eyes::Sleepy);
}

TEST(CreatureIdleMind, FrightenedOnTheSpotItsEyesStayWideAndItLooksAboutAsItPlays)
{
	creature_mind::IdleMind mind;
	FakeBody body;
	const auto random = Always(0);
	creature_mind::Plan(mind, creature_mind::Activity::Planned, creature_mind::BeFrightenedOnTheSpot());
	std::vector<creature_mind::Eyes> eyes;
	bool lookedAboutPlaying = false;
	for (int turn = 0; turn < 400 && body.played.size() < 2; ++turn)
	{
		const auto commands = creature_mind::Think(mind, body.Senses(), random);
		if (commands.playOnce.has_value())
		{
			lookedAboutPlaying = lookedAboutPlaying || commands.lookAbout;
		}
		if (commands.eyes != creature_mind::Eyes::Unchanged)
		{
			eyes.push_back(commands.eyes);
		}
		body.Obey(commands, 30);
	}
	// as the game's frightened look: wide eyes looking about, never set back to normal as the clip ends
	EXPECT_TRUE(lookedAboutPlaying);
	ASSERT_EQ(eyes.size(), 2u);
	EXPECT_EQ(eyes[0], creature_mind::Eyes::Wide);
	EXPECT_EQ(eyes[1], creature_mind::Eyes::Wide);
}

TEST(CreatureIdleMind, IdleStepsPullAFaceAsTheyStartAndEveryFewSeconds)
{
	creature_mind::IdleMind mind;
	FakeBody body;
	creature_mind::Plan(mind, creature_mind::Activity::BeIdle, creature_mind::BeIdle(Always(1)));
	std::vector<int> pulled;
	for (int turn = 0; turn < 60; ++turn)
	{
		const auto commands = creature_mind::Think(mind, body.Senses(), Always(1));
		if (commands.face.has_value())
		{
			pulled.push_back(turn);
			EXPECT_FLOAT_EQ(commands.face->milliseconds, 3000.0f);
			EXPECT_EQ(commands.face->cue, creature_face::Cue::Idle);
		}
		// The mind lets the face go by itself: the body does, once its time is up
		EXPECT_FALSE(commands.relaxFace);
		body.Obey(commands, 100);
	}
	// Pulled as the wait starts and as the yawn starts, then again 42 turns into the long yawn, and not every turn
	ASSERT_EQ(pulled.size(), 3u);
	EXPECT_EQ(pulled[0], 0);
	EXPECT_EQ(pulled[1], 10);
	EXPECT_EQ(pulled[2], 10 + 42);
}

TEST(CreatureIdleMind, ItSleepsOnTheSpotInAClearPlaceElseAtHomeFacingDownTheSlope)
{
	using creature_mind::Movement;
	// A clear place: a yawn half the time, the walk there to within its 2D radius, the sleep and the waking
	const auto clear = creature_mind::SleepOnTheSpot(glm::vec2(10.0f, 20.0f), 3.0f, glm::vec2(0.0f), 30.0f, Always(0));
	ASSERT_EQ(clear.size(), 4u);
	EXPECT_EQ(clear[0].animation, animations::k_Tired);
	EXPECT_EQ(clear[1].movement.kind, Movement::Kind::ToPoint);
	EXPECT_EQ(clear[1].movement.point, glm::vec2(10.0f, 20.0f));
	EXPECT_FLOAT_EQ(clear[1].movement.maxDistance, 3.0f);
	EXPECT_TRUE(clear[2].untilRested);
	EXPECT_EQ(clear[3].animation, animations::k_Confused);
	// None: home to within its height, at most 5, then down the slope; no yawn the other half of the time
	const auto home = creature_mind::SleepOnTheSpot(std::nullopt, 3.0f, glm::vec2(40.0f, 50.0f), 30.0f, Always(1));
	ASSERT_EQ(home.size(), 4u);
	EXPECT_EQ(home[0].movement.point, glm::vec2(40.0f, 50.0f));
	EXPECT_FLOAT_EQ(home[0].movement.maxDistance, creature_mind::k_SleepAtHomeReach);
	EXPECT_EQ(home[1].movement.kind, Movement::Kind::FaceDownSlope);
	EXPECT_TRUE(home[2].untilRested);
	// Only the waking pulls a face, a grimace: the yawn, the walks and the turn down the slope pull none
	using creature_face::Cue;
	EXPECT_EQ(clear[0].face, Cue::None);
	EXPECT_EQ(clear[1].face, Cue::None);
	EXPECT_EQ(clear[2].face, Cue::None);
	EXPECT_EQ(clear[3].face, Cue::Grimace);
	EXPECT_EQ(home[0].face, Cue::None);
	EXPECT_EQ(home[1].face, Cue::None);
	EXPECT_EQ(home[3].face, Cue::Grimace);
}

TEST(CreatureIdleMind, AgendasPullTheFacesOfWhatTheyDo)
{
	using creature_face::Cue;
	const auto sleep = creature_mind::Sleep(Always(0));
	ASSERT_EQ(sleep.size(), 3u);
	EXPECT_EQ(sleep[0].face, Cue::Grimace);
	// Asleep with its eyes closed it pulls no face
	EXPECT_EQ(sleep[1].face, Cue::None);
	EXPECT_EQ(sleep[2].face, Cue::Grimace);
	EXPECT_EQ(creature_mind::DestroyThing(1).back().face, Cue::Anger);
	// Examining by picking up, only the look at the thing in its hand is curious, as the game's agenda gives its face
	// to that step alone; the pick-up looks at the thing on its way there
	const auto empty = creature_mind::ExamineByPickingUp(1, false, Always(0));
	ASSERT_EQ(empty.size(), 5u);
	EXPECT_EQ(empty.at(0).face, Cue::None);
	ASSERT_TRUE(empty.at(0).gaze.has_value());
	EXPECT_EQ(empty.at(0).gaze->object, std::optional<uint32_t>(1));
	EXPECT_TRUE(empty.at(0).gaze->goingTowards);
	EXPECT_EQ(empty.at(1).face, Cue::Curiosity);
	EXPECT_FALSE(empty.at(1).gaze.has_value());
	EXPECT_TRUE(empty.at(1).main);
	for (size_t i = 2; i < empty.size(); ++i)
	{
		EXPECT_EQ(empty.at(i).face, Cue::None);
	}
	// Holding something, it examines what it holds: no pick-up, the same examining and letting go
	const auto holding = creature_mind::ExamineByPickingUp(1, true, Always(0));
	ASSERT_EQ(holding.size() + 1, empty.size());
	EXPECT_EQ(holding.front().kind, empty.at(1).kind);
	EXPECT_EQ(holding.front().face, Cue::Curiosity);
	EXPECT_EQ(holding.back().face, Cue::None);
	EXPECT_EQ(creature_mind::ThrowAbout(1, Always(0)).back().face, Cue::Playfulness);
	EXPECT_EQ(creature_mind::Poo(Always(1)).back().face, Cue::Smile);
	EXPECT_EQ(creature_mind::Puke().back().face, Cue::Grimace);
	EXPECT_EQ(creature_mind::Emote(animations::k_Happy).back().face, Cue::AttitudeToPlayer);
	EXPECT_EQ(creature_hang_around::Agenda({}, Always(0)).at(1).face, Cue::Idle);
	EXPECT_EQ(creature_mind::LookAt({}, 1.0f).back().face, Cue::Amazed);
	EXPECT_EQ(creature_mind::LookAtCamera().back().face, Cue::Curiosity);
	EXPECT_EQ(creature_mind::Faint().back().face, Cue::None);
	EXPECT_EQ(creature_mind::PutDownHeld().back().face, Cue::None);
}

// Having let the thing go, the examination by picking up takes in its kind: a last step done at once whose effect is
// observing the thing (raffclar's d17619c98, the game's ObserveObject step)
TEST(CreatureIdleMind, ExaminingByPickingUpEndsByObservingTheThing)
{
	const auto agenda = creature_mind::ExamineByPickingUp(7, false, Always(0));
	ASSERT_FALSE(agenda.empty());
	EXPECT_EQ(agenda.back().kind, creature_mind::Step::Kind::Observe);
	EXPECT_EQ(agenda.back().object, std::optional<uint32_t>(7));
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Examine, {agenda.back()});
	const creature_mind::Senses senses {.seconds = 0.1f};
	const auto commands = creature_mind::Think(mind, senses, Always(0));
	EXPECT_EQ(commands.effect, creature_mind::Effect::Observed);
	EXPECT_EQ(commands.effectObject, std::optional<uint32_t>(7));
	std::ignore = creature_mind::Think(mind, senses, Always(0));
	EXPECT_GE(mind.step, mind.agenda.size());
}

// Having looked the thing over, the examination stops the eyes' sweep before it lets the thing go: a step done as it
// starts, the head looking about on that one turn with no face and no draw, the let-go starting on the next
TEST(CreatureIdleMind, ExaminingByPickingUpStopsLookingForATurnBeforeLettingGo)
{
	using namespace creature_mind;
	const auto agenda = ExamineByPickingUp(7, true, Always(0));
	ASSERT_EQ(agenda.size(), 4u);
	EXPECT_EQ(agenda[0].order.kind, ObjectOrder::Kind::Keep);
	EXPECT_EQ(agenda[1].kind, Step::Kind::StopLooking);
	EXPECT_EQ(agenda[2].kind, Step::Kind::Object);
	EXPECT_EQ(agenda[3].kind, Step::Kind::Observe);
	IdleMind mind;
	Plan(mind, Activity::Examine, {agenda[1], agenda[2]});
	int draws = 0;
	const Random counting = [&draws](uint32_t) {
		++draws;
		return 0u;
	};
	const Senses senses {.seconds = 0.1f};
	auto commands = Think(mind, senses, counting);
	EXPECT_TRUE(commands.lookAbout);
	EXPECT_FALSE(commands.face.has_value());
	EXPECT_FALSE(commands.object.has_value());
	EXPECT_EQ(draws, 0);
	EXPECT_EQ(mind.step, 1u);
	commands = Think(mind, senses, counting);
	ASSERT_TRUE(commands.object.has_value());
	EXPECT_EQ(commands.object->kind, agenda[2].order.kind);
	EXPECT_FALSE(commands.lookAbout);
}

// The stop of the eyes' sweep lasts until it stops what it is doing: it sees nothing new while the rest of the agenda
// runs, and sweeps again once the agenda is done or another is taken up
TEST(CreatureIdleMind, TheEyesSweepAgainOnceItStopsWhatItIsDoing)
{
	using namespace creature_mind;
	const auto agenda = ExamineByPickingUp(7, true, Always(0));
	IdleMind mind;
	EXPECT_FALSE(LookingOff(mind));
	Plan(mind, Activity::Examine, {agenda[1], agenda[2]});
	EXPECT_FALSE(LookingOff(mind));
	const Senses senses {.seconds = 0.1f};
	std::ignore = Think(mind, senses, Always(0));
	EXPECT_TRUE(LookingOff(mind));
	// the agenda run out: it sweeps again
	mind.step = mind.agenda.size();
	EXPECT_FALSE(LookingOff(mind));
	// a new agenda taken up: it sweeps again too
	Plan(mind, Activity::Examine, {agenda[1], agenda[2]});
	std::ignore = Think(mind, senses, Always(0));
	ASSERT_TRUE(LookingOff(mind));
	Plan(mind, Activity::Examine, {agenda[2]});
	EXPECT_FALSE(LookingOff(mind));
}

// Only an object is looked over as a kind, and curiosity then takes a thing of that kind at a hundredth, unless it is
// doing something new to it
TEST(CreaturePlanner, OnlyAnObjectIsLookedOverAsAKindAndCuriosityThenTakesItAtAHundredth)
{
	namespace types = creature_tree::belief_types;
	for (const auto kind : {types::k_Town, types::k_Forest, types::k_Citadel, types::k_Spell, types::k_Flock})
	{
		EXPECT_FALSE(creature_planner::IsLookedOverAsAKind(kind, false));
	}
	EXPECT_TRUE(creature_planner::IsLookedOverAsAKind(types::k_SpellSeed, false));
	EXPECT_FALSE(creature_planner::IsLookedOverAsAKind(types::k_SpellSeed, true));
	EXPECT_TRUE(creature_planner::IsLookedOverAsAKind(types::k_Other, false));
	EXPECT_FLOAT_EQ(creature_planner::ActOnFactor(creature_desires::Desire::Curiosity, {.kindLookedOver = true}), 0.01f);
	EXPECT_FLOAT_EQ(creature_planner::ActOnFactor(creature_desires::Desire::Hunger, {.kindLookedOver = true}), 1.0f);
}

TEST(CreaturePlanner, APlanAboutAWholeThingWhoseActionNeedsAThingToUseIsNotValid)
{
	using creature_desires::Desire;
	// An angry plan about a town, picking up a globe to cast that is not there: nothing to use, so not valid
	const creature_planner::Plan angry {.desire = Desire::Anger, .action = 12, .object = 5, .activityObject = 7};
	EXPECT_FALSE(creature_planner::IsValid(angry, true, true));
	// the same action with something to use, and an action that needs nothing, are valid
	auto withGlobe = angry;
	withGlobe.instrument = 9;
	EXPECT_TRUE(creature_planner::IsValid(withGlobe, true, true));
	EXPECT_TRUE(creature_planner::IsValid(angry, true, false));
	// compassion's plan about its town is valid only with the town
	const creature_planner::Plan kind {.desire = Desire::Compassion, .action = 12, .object = 5, .activityObject = 7};
	EXPECT_TRUE(creature_planner::IsValid(kind, true, false));
	auto noTown = kind;
	noTown.activityObject.reset();
	EXPECT_FALSE(creature_planner::IsValid(noTown, true, false));
}

TEST(CreatureIdleMind, ExaminingWhatItHoldsDrawsOneOfTheFourKeepActionsFromTheFirst)
{
	// As the game's held-object action: a draw of four added to the first of the four keep actions (100)
	for (const uint32_t drawn : {0u, 3u})
	{
		std::vector<uint32_t> bounds;
		const creature_mind::Random random = [&bounds, drawn](uint32_t bound) {
			bounds.push_back(bound);
			return std::min(drawn, bound - 1);
		};
		const auto agenda = creature_mind::ExamineByPickingUp(1, true, random);
		ASSERT_FALSE(bounds.empty());
		EXPECT_EQ(bounds.front(), 4u);
		ASSERT_FALSE(agenda.empty());
		EXPECT_EQ(agenda.front().order.kind, creature_mind::ObjectOrder::Kind::Keep);
		EXPECT_EQ(agenda.front().order.animation, 100u + drawn);
	}
}

TEST(CreatureIdleMind, BeingIdleWaitsASecondAndAFloatDrawAndTheSitTenSecondsAndAFloatDrawOfFive)
{
	// as the game's builders: 1 + GameFloatRand(1) for each wait, 10 + GameFloatRand(5) for the sit
	const auto random = Always(0x8000);
	const auto idle = creature_mind::BeIdle(random);
	ASSERT_FALSE(idle.empty());
	EXPECT_FLOAT_EQ(idle.front().seconds, 1.0f + creature_emote::FloatRandom(random, 1.0f));
	EXPECT_FLOAT_EQ(creature_mind::SitDown(random).seconds, 10.0f + creature_emote::FloatRandom(random, 5.0f));
	// a float draw, not a whole second
	EXPECT_NE(creature_mind::SitDown(random).seconds, std::round(creature_mind::SitDown(random).seconds));
}

TEST(CreatureIdleMind, LookingAtTheCameraTurnsOnlyWhenMoreThanARightAngleOffForFiveWholeSeconds)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::None, creature_mind::LookAtCamera());
	const glm::vec2 ahead = creature_locomotion::DirectionOf(0.0f) * 50.0f;
	creature_mind::Senses senses {
	    .seconds = 0.1f, .turnsPerSecond = 10, .camera = -ahead, .cameraDistance = 50.0f, .hasPlayer = true, .heading = 0.0f};
	// The first turn starts it; behind it, the camera is turned to every turn
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	const auto behind = creature_mind::Think(mind, senses, Always(0));
	ASSERT_TRUE(behind.move.has_value());
	EXPECT_EQ(behind.move->kind, creature_mind::Movement::Kind::TurnToFace);
	// within a right angle, not
	senses.camera = ahead;
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	// Done once more than five whole seconds are past
	for (int turn = 3; turn < 60; ++turn)
	{
		std::ignore = creature_mind::Think(mind, senses, Always(0));
		ASSERT_EQ(mind.step, 0u);
	}
	std::ignore = creature_mind::Think(mind, senses, Always(0));
	EXPECT_EQ(mind.step, 1u);
	// and at once with the camera farther than a hundred metres through the air, however near along the ground
	creature_mind::Plan(mind, creature_mind::Activity::None, creature_mind::LookAtCamera());
	senses.cameraDistance = 100.5f;
	std::ignore = creature_mind::Think(mind, senses, Always(0));
	std::ignore = creature_mind::Think(mind, senses, Always(0));
	EXPECT_EQ(mind.step, 1u);
	// but not at a hundred
	creature_mind::Plan(mind, creature_mind::Activity::None, creature_mind::LookAtCamera());
	senses.cameraDistance = 100.0f;
	std::ignore = creature_mind::Think(mind, senses, Always(0));
	std::ignore = creature_mind::Think(mind, senses, Always(0));
	EXPECT_EQ(mind.step, 0u);
	// The player's hand still for fifty turns (five seconds at ten a second) lets it go on, for fifty-one ends it
	senses.handStillTurns = 50;
	std::ignore = creature_mind::Think(mind, senses, Always(0));
	EXPECT_EQ(mind.step, 0u);
	senses.handStillTurns = 51;
	std::ignore = creature_mind::Think(mind, senses, Always(0));
	EXPECT_EQ(mind.step, 1u);
}

// The way to the camera less the creature's heading is wrapped once into a half turn each way, as the original's, so
// a heading two whole turns round from the camera's way is still a whole turn off after the wrap, and it turns
TEST(CreatureIdleMind, LookingAtTheCameraWrapsTheAngleOffOnceOnly)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::None, creature_mind::LookAtCamera());
	const glm::vec2 ahead = creature_locomotion::DirectionOf(0.0f) * 50.0f;
	const float way = creature_locomotion::HeadingOf(ahead);
	creature_mind::Senses senses {.seconds = 0.1f,
	                              .turnsPerSecond = 10,
	                              .camera = ahead,
	                              .cameraDistance = 50.0f,
	                              .hasPlayer = true,
	                              .heading = way + 4.0f * std::numbers::pi_v<float>};
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	const auto turned = creature_mind::Think(mind, senses, Always(0));
	ASSERT_TRUE(turned.move.has_value());
	EXPECT_EQ(turned.move->kind, creature_mind::Movement::Kind::TurnToFace);
	// facing the camera's way itself, it does not turn
	senses.heading = way;
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
}

// A creature without a player (the glade's) is done looking at the camera on its first turn after the start, without
// turning; one with a player, right on the camera along the ground, is done too
TEST(CreatureIdleMind, LookingAtTheCameraIsOverAtOnceWithoutAPlayer)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::None, creature_mind::LookAtCamera());
	const glm::vec2 behind = creature_locomotion::DirectionOf(0.0f) * -50.0f;
	creature_mind::Senses senses {
	    .seconds = 0.1f, .turnsPerSecond = 10, .camera = behind, .cameraDistance = 50.0f, .heading = 0.0f};
	std::ignore = creature_mind::Think(mind, senses, Always(0));
	EXPECT_EQ(mind.step, 0u);
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	EXPECT_EQ(mind.step, 1u);

	creature_mind::Plan(mind, creature_mind::Activity::None, creature_mind::LookAtCamera());
	senses.hasPlayer = true;
	senses.camera = glm::vec2(0.05f, 0.0f);
	std::ignore = creature_mind::Think(mind, senses, Always(0));
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	EXPECT_EQ(mind.step, 1u);
}

// In a cut scene the creature watches the camera for 21 turns, its first turn one of them, turning whenever the camera
// is more than a right angle off; neither the camera's distance nor a still hand ends it
TEST(CreatureIdleMind, WatchingTheCameraInACutSceneLastsTwentyOneTurnsWhateverTheCameraDoes)
{
	const creature_mind::Step watch {.kind = creature_mind::Step::Kind::LookAtCamera, .turns = 20};
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::None, {watch});
	const glm::vec2 ahead = creature_locomotion::DirectionOf(0.0f) * 50.0f;
	creature_mind::Senses senses {.seconds = 0.1f,
	                              .turnsPerSecond = 10,
	                              .camera = -ahead,
	                              .cameraDistance = 150.0f,
	                              .hasPlayer = true,
	                              .handStillTurns = 1000,
	                              .heading = 0.0f};
	// Its first turn turns it already
	const auto first = creature_mind::Think(mind, senses, Always(0));
	ASSERT_TRUE(first.move.has_value());
	EXPECT_EQ(first.move->kind, creature_mind::Movement::Kind::TurnToFace);
	EXPECT_EQ(mind.lookTurns, 1u);
	for (int turn = 2; turn <= 20; ++turn)
	{
		std::ignore = creature_mind::Think(mind, senses, Always(0));
		EXPECT_EQ(mind.step, 0u) << turn;
	}
	// Ahead of it there is no turn
	senses.camera = ahead;
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	EXPECT_EQ(mind.step, 1u);

	// Right on the camera along the ground it neither turns nor stops
	creature_mind::Plan(mind, creature_mind::Activity::None, {watch});
	senses.camera = glm::vec2(0.05f, 0.0f);
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	EXPECT_EQ(mind.step, 0u);
}

// Without a player the cut scene's watching is over on its first turn, without turning
TEST(CreatureIdleMind, WatchingTheCameraInACutSceneIsOverAtOnceWithoutAPlayer)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::None, {{.kind = creature_mind::Step::Kind::LookAtCamera, .turns = 20}});
	const glm::vec2 behind = creature_locomotion::DirectionOf(0.0f) * -50.0f;
	const creature_mind::Senses senses {.seconds = 0.1f, .turnsPerSecond = 10, .camera = behind, .heading = 0.0f};
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	EXPECT_EQ(mind.step, 1u);
}

// Talking plays on top of the body as it starts, and is done once nothing plays there
TEST(CreatureIdleMind, AnOverlayIsDoneOnceNothingPlaysOnTopOfTheBody)
{
	namespace animations = openblack::creature_layers::animations;
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::None,
	                    {{.kind = creature_mind::Step::Kind::Overlay, .animation = animations::k_Talk}});
	creature_mind::Senses senses {.seconds = 0.1f, .turnsPerSecond = 10};
	EXPECT_EQ(creature_mind::Think(mind, senses, Always(0)).playOverlay, animations::k_Talk);
	senses.overlayPlaying = true;
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).playOverlay.has_value());
	EXPECT_EQ(mind.step, 0u);
	senses.overlayPlaying = false;
	std::ignore = creature_mind::Think(mind, senses, Always(0));
	EXPECT_EQ(mind.step, 1u);
}

TEST(CreatureIdleMind, EachFacePulledMovesTheVarietyOn)
{
	creature_mind::IdleMind mind;
	const creature_mind::Senses senses {};
	const auto first = creature_mind::PullFace(mind, creature_face::Cue::Fear, senses, Always(3));
	ASSERT_TRUE(first.has_value());
	EXPECT_EQ(first->face, creature_face::Face::Scared);
	EXPECT_EQ(mind.faceVariety, 3u);
	const auto second = creature_mind::PullFace(mind, creature_face::Cue::Fear, senses, Always(3));
	ASSERT_TRUE(second.has_value());
	EXPECT_EQ(second->face, creature_face::Face::Ooh);
	EXPECT_EQ(mind.faceVariety, 6u);
	// A reason that pulls no face leaves it be
	EXPECT_FALSE(creature_mind::PullFace(mind, creature_face::Cue::None, senses, Always(3)).has_value());
	EXPECT_EQ(mind.faceVariety, 6u);
}

namespace
{
/// Records the range of every draw, and gives a fixed number below it
struct RecordedDraws
{
	std::vector<uint32_t> ranges;
	uint32_t value {0};

	[[nodiscard]] creature_mind::Random Draw()
	{
		return [this](uint32_t range) {
			ranges.push_back(range);
			return range == 0 ? 0u : std::min(value, range - 1);
		};
	}
};

/// A face pulled for a reason other than idling, at variety 0 and with no feeling for the player
struct OtherFace
{
	std::string_view name;
	creature_face::Cue cue {creature_face::Cue::None};
	creature_face::Face face {creature_face::Face::Smile};
	float milliseconds {0.0f};
};

class CreatureIdleMindOtherFace: public ::testing::TestWithParam<OtherFace>
{
};
} // namespace

// The idle face draws its pick of the first ten faces, held for three seconds, then the variety's step. The numbers
// are the original's, from two seeds of the game's stream
TEST(CreatureIdleMind, TheIdleFaceDrawsItsPickThenTheVarietyStep)
{
	struct Case
	{
		uint32_t seed;
		creature_face::Face face;
		uint32_t variety;
		uint32_t seedAfter;
	};
	constexpr std::array k_Cases {
	    Case {.seed = 0x88F89F, .face = creature_face::Face::Ooh, .variety = 5, .seedAfter = 0x5BAD6184},
	    Case {.seed = 0x12345, .face = creature_face::Face::Growl, .variety = 4, .seedAfter = 0x9A39EEA3},
	};
	for (const auto& c : k_Cases)
	{
		uint32_t seed = c.seed;
		std::vector<uint32_t> ranges;
		const creature_mind::Random seeded = [&seed, &ranges](uint32_t range) {
			ranges.push_back(range);
			return game_random::SeededRandom(range, seed);
		};
		creature_mind::IdleMind mind;
		const creature_mind::Senses senses {};
		const auto face = creature_mind::PullFace(mind, creature_face::Cue::Idle, senses, seeded);
		ASSERT_TRUE(face.has_value());
		EXPECT_EQ(face->face, c.face);
		EXPECT_FLOAT_EQ(face->milliseconds, 3000.0f);
		EXPECT_EQ(face->cue, creature_face::Cue::Idle);
		EXPECT_EQ(ranges, (std::vector<uint32_t> {creature_face::k_IdleFaceCount, creature_mind::k_FaceVarietyStep}));
		EXPECT_EQ(mind.faceVariety, c.variety);
		EXPECT_EQ(seed, c.seedAfter);
	}
}

// Every other face is set by the feelings alone: the only draw is the variety's step after it
TEST_P(CreatureIdleMindOtherFace, DrawsOnlyTheVarietyStep)
{
	const auto& c = GetParam();
	RecordedDraws draws {.value = 4};
	creature_mind::IdleMind mind;
	const creature_mind::Senses senses {};
	const auto face = creature_mind::PullFace(mind, c.cue, senses, draws.Draw());
	ASSERT_TRUE(face.has_value());
	EXPECT_EQ(face->face, c.face);
	EXPECT_FLOAT_EQ(face->milliseconds, c.milliseconds);
	EXPECT_EQ(face->cue, c.cue);
	EXPECT_EQ(draws.ranges, (std::vector<uint32_t> {creature_mind::k_FaceVarietyStep}));
	EXPECT_EQ(mind.faceVariety, 4u);
}

INSTANTIATE_TEST_SUITE_P(
    EachReason, CreatureIdleMindOtherFace,
    ::testing::Values(
        OtherFace {.name = "AttitudeToPlayer",
                   .cue = creature_face::Cue::AttitudeToPlayer,
                   .face = creature_face::Face::Smile,
                   .milliseconds = 2000.0f},
        OtherFace {.name = "Curiosity",
                   .cue = creature_face::Cue::Curiosity,
                   .face = creature_face::Face::Puzzled,
                   .milliseconds = 1000.0f},
        OtherFace {
            .name = "Anger", .cue = creature_face::Cue::Anger, .face = creature_face::Face::Growl, .milliseconds = 2000.0f},
        OtherFace {
            .name = "Fear", .cue = creature_face::Cue::Fear, .face = creature_face::Face::Scared, .milliseconds = 2000.0f},
        OtherFace {.name = "Compassion",
                   .cue = creature_face::Cue::Compassion,
                   .face = creature_face::Face::Smile,
                   .milliseconds = 2000.0f},
        OtherFace {.name = "Playfulness",
                   .cue = creature_face::Cue::Playfulness,
                   .face = creature_face::Face::Smile,
                   .milliseconds = 1000.0f},
        OtherFace {
            .name = "Smile", .cue = creature_face::Cue::Smile, .face = creature_face::Face::Smile, .milliseconds = 2000.0f},
        OtherFace {.name = "Grimace",
                   .cue = creature_face::Cue::Grimace,
                   .face = creature_face::Face::Grimace,
                   .milliseconds = 2000.0f},
        OtherFace {
            .name = "Amazed", .cue = creature_face::Cue::Amazed, .face = creature_face::Face::Amazed, .milliseconds = 3000.0f},
        OtherFace {.name = "Puzzled",
                   .cue = creature_face::Cue::Puzzled,
                   .face = creature_face::Face::Puzzled,
                   .milliseconds = 3000.0f},
        OtherFace {.name = "Frightened",
                   .cue = creature_face::Cue::Frightened,
                   .face = creature_face::Face::Scared,
                   .milliseconds = 2000.0f},
        OtherFace {.name = "Sad", .cue = creature_face::Cue::Sad, .face = creature_face::Face::Sad, .milliseconds = 2000.0f},
        OtherFace {.name = "Exhausted",
                   .cue = creature_face::Cue::Exhausted,
                   .face = creature_face::Face::Grimace,
                   .milliseconds = 1000.0f}),
    [](const ::testing::TestParamInfo<OtherFace>& info) { return std::string(info.param.name); });

// No reason pulls no face and draws nothing
TEST(CreatureIdleMind, NoReasonDrawsNothing)
{
	RecordedDraws draws;
	creature_mind::IdleMind mind;
	mind.faceVariety = 3;
	const creature_mind::Senses senses {};
	EXPECT_FALSE(creature_mind::PullFace(mind, creature_face::Cue::None, senses, draws.Draw()).has_value());
	EXPECT_TRUE(draws.ranges.empty());
	EXPECT_EQ(mind.faceVariety, 3u);
}

// The reasons whose faces are pulled elsewhere pull none here, and draw nothing
TEST(CreatureIdleMind, AReasonWhoseFaceIsPulledElsewhereDrawsNothingHere)
{
	for (const auto cue :
	     {creature_face::Cue::Stroked, creature_face::Cue::Tattooed, creature_face::Cue::Lost, creature_face::Cue::Told})
	{
		RecordedDraws draws;
		creature_mind::IdleMind mind;
		const creature_mind::Senses senses {};
		EXPECT_FALSE(creature_mind::PullFace(mind, cue, senses, draws.Draw()).has_value()) << creature_face::Name(cue);
		EXPECT_TRUE(draws.ranges.empty()) << creature_face::Name(cue);
		EXPECT_EQ(mind.faceVariety, 0u);
	}
}

// A step with another face draws only the variety's step, as it starts and again 42 turns on
TEST(CreatureIdleMind, AStepWithAnotherFaceDrawsOnlyTheVarietyStepAsItStartsAndAgain)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Planned,
	                    {{.kind = creature_mind::Step::Kind::Wait, .seconds = 10.0f, .face = creature_face::Cue::Smile}});
	FakeBody body;
	RecordedDraws draws;
	std::vector<int> pulled;
	for (int turn = 0; turn < 50; ++turn)
	{
		const auto commands = creature_mind::Think(mind, body.Senses(), draws.Draw());
		if (commands.face.has_value())
		{
			pulled.push_back(turn);
			EXPECT_EQ(commands.face->face, creature_face::Face::Smile);
		}
		body.Obey(commands, 100);
	}
	EXPECT_EQ(pulled, (std::vector<int> {0, 42}));
	EXPECT_EQ(std::ranges::count(draws.ranges, creature_face::k_IdleFaceCount), 0);
	EXPECT_EQ(std::ranges::count(draws.ranges, creature_mind::k_FaceVarietyStep), 2);
}

TEST(CreatureIdleMind, NothingStartsWhileTheBodyIsBusy)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Told,
	                    {{.kind = creature_mind::Step::Kind::Action, .seconds = 0.0f, .animation = 60, .sleepyEyes = false}});
	auto senses = FakeBody {}.Senses();
	senses.bodyBusy = true;
	for (int i = 0; i < 5; ++i)
	{
		EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).playOnce.has_value());
	}
	senses.bodyBusy = false;
	EXPECT_EQ(creature_mind::Think(mind, senses, Always(0)).playOnce, 60u);
}

TEST(CreatureIdleMind, AScriptsFocusTurnsItOnlyWhenItFacesMoreThanAnEighthOfARightAngleAway)
{
	uint32_t draws = 0;
	const creature_mind::Random counting = [&draws](uint32_t) {
		++draws;
		return 0u;
	};
	auto senses = FakeBody {}.Senses();
	senses.position = {0.0f, 0.0f};
	// facing the point to within 22.5 degrees each way, it does not turn, and is done on the next turn
	const glm::vec2 ahead {std::sin(0.3f) * 10.0f, std::cos(0.3f) * 10.0f};
	senses.heading = creature_locomotion::HeadingOf(ahead) - 0.3f;
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Told, creature_mind::TurnToFacePoint(ahead));
	EXPECT_FALSE(creature_mind::Think(mind, senses, counting).move.has_value());
	EXPECT_EQ(mind.step, 0u);
	static_cast<void>(creature_mind::Think(mind, senses, counting));
	EXPECT_EQ(mind.step, 1u);
	// further off, it turns to it, and is done once the turn is over
	senses.heading = creature_locomotion::HeadingOf(ahead) - 0.5f;
	creature_mind::Plan(mind, creature_mind::Activity::Told, creature_mind::TurnToFacePoint(ahead));
	const auto turn = creature_mind::Think(mind, senses, counting);
	ASSERT_TRUE(turn.move.has_value());
	EXPECT_EQ(turn.move->kind, creature_mind::Movement::Kind::TurnToFace);
	EXPECT_EQ(turn.move->point, ahead);
	senses.moving = true;
	static_cast<void>(creature_mind::Think(mind, senses, counting));
	EXPECT_EQ(mind.step, 0u);
	senses.moving = false;
	static_cast<void>(creature_mind::Think(mind, senses, counting));
	EXPECT_EQ(mind.step, 1u);
	// right on the point it has nothing to turn to
	creature_mind::Plan(mind, creature_mind::Activity::Told, creature_mind::TurnToFacePoint(senses.position));
	EXPECT_FALSE(creature_mind::Think(mind, senses, counting).move.has_value());
	// and it pulls no face, so nothing is drawn
	EXPECT_EQ(draws, 0u);
}

// A turn to face a point waits to start while the body moves, as every step but a wait does; standing, it asks the turn
// once, and then waits for the turn to be over
TEST(CreatureIdleMind, ATurnToFaceAPointWaitsForTheBodyToStandThenAsksOnce)
{
	auto senses = FakeBody {}.Senses();
	senses.position = {0.0f, 0.0f};
	const glm::vec2 ahead {0.0f, 10.0f};
	senses.heading = creature_locomotion::HeadingOf(ahead) + 1.0f;
	senses.moving = true;
	senses.bodyBusy = true;
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Told, creature_mind::TurnToFacePoint(ahead));
	// the body on the move: the step waits to start, and nothing is asked
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	EXPECT_EQ(mind.step, 0u);
	// standing: the step starts and asks the turn, which is taken
	senses.moving = false;
	senses.bodyBusy = false;
	EXPECT_TRUE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	EXPECT_EQ(mind.step, 0u);
	// turning: no more asks, and done once the turn is over
	senses.moving = true;
	senses.bodyBusy = true;
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	EXPECT_EQ(mind.step, 0u);
	senses.moving = false;
	static_cast<void>(creature_mind::Think(mind, senses, Always(0)));
	EXPECT_EQ(mind.step, 1u);
}

TEST(CreatureIdleMind, AScriptsFocusExactlyAnEighthOfARightAngleAwayNeedsNoTurn)
{
	auto senses = FakeBody {}.Senses();
	senses.position = {0.0f, 0.0f};
	const glm::vec2 ahead {0.0f, -10.0f};
	constexpr float k_Eighth = std::numbers::pi_v<float> / 8.0f;
	// the way to the point is 0 (straight on along -z), so a heading of minus an eighth of a right angle is exactly that
	// eighth off, which the single wrap keeps as it is
	const float heading = -k_Eighth;
	ASSERT_EQ(creature_locomotion::HeadingOf(ahead), 0.0f);
	ASSERT_EQ(affine::WrapAngle(creature_locomotion::HeadingOf(ahead) - heading), k_Eighth);
	senses.heading = heading;
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Told, creature_mind::TurnToFacePoint(ahead));
	EXPECT_FALSE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
	// a float further off, it turns
	senses.heading = std::nextafter(heading, -std::numeric_limits<float>::infinity());
	creature_mind::Plan(mind, creature_mind::Activity::Told, creature_mind::TurnToFacePoint(ahead));
	EXPECT_TRUE(creature_mind::Think(mind, senses, Always(0)).move.has_value());
}

TEST(CreatureIdleMind, ASitCountsItsTimeFromTheTurnAfterItStartsToTheTurnItIsAskedToEnd)
{
	FakeBody body;
	auto senses = body.Senses();
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Told, {creature_mind::SitDown(Always(0))});
	const auto& sit = mind.agenda.front();
	ASSERT_EQ(sit.sequence[1], animations::k_Sit);
	const auto turns = static_cast<int>(std::lround(sit.seconds / k_Turn));
	// not yet started, then the turn it starts: not counting
	EXPECT_FALSE(creature_mind::SitCounting(mind));
	body.Obey(creature_mind::Think(mind, senses, Always(0)), 3);
	// from the next turn on, while it sits down and sits, until the turn its end is asked for
	int counted = 0;
	for (int turn = 0; turn < turns + 5 && mind.step == 0; ++turn)
	{
		const bool counting = creature_mind::SitCounting(mind);
		counted += counting ? 1 : 0;
		const auto commands = creature_mind::Think(mind, body.Senses(), Always(0));
		if (commands.endSit)
		{
			EXPECT_TRUE(counting);
			EXPECT_FALSE(creature_mind::SitCounting(mind));
		}
		body.Obey(commands, 3);
	}
	EXPECT_EQ(counted, turns);
	// a static step of another loop never counts as a sit
	creature_mind::Plan(mind, creature_mind::Activity::Told,
	                    {{.kind = creature_mind::Step::Kind::Static, .seconds = 1.0f, .sequence = {28, 29, 30}}});
	body.Obey(creature_mind::Think(mind, body.Senses(), Always(0)), 3);
	EXPECT_FALSE(creature_mind::SitCounting(mind));
}

// A sit, a sleep, a poo and a puke start as static actions: each draws one of two for its mirror on every turn it
// tries to start, those its busy body refuses included, and the draw of the turn it starts mirrors it. A faint takes
// no draw for a mirror and is never mirrored
TEST(CreatureIdleMind, AStaticActionDrawsForItsMirrorOnEveryTryToStartAndAFaintNever)
{
	const auto tries = [](const creature_mind::Step& step) {
		creature_mind::IdleMind mind;
		creature_mind::Plan(mind, creature_mind::Activity::Told, {step});
		uint32_t mirrorDraws = 0;
		const auto random = [&mirrorDraws](uint32_t range) {
			// the faces' own draws are of other ranges
			mirrorDraws += range == 2 ? 1 : 0;
			return 1u;
		};
		creature_mind::Senses senses {.seconds = k_Turn, .turnsPerSecond = 10, .bodyBusy = true};
		for (int turn = 0; turn < 3; ++turn)
		{
			EXPECT_FALSE(creature_mind::Think(mind, senses, random).startSequence.has_value());
		}
		const auto refused = mirrorDraws;
		senses.bodyBusy = false;
		const auto start = creature_mind::Think(mind, senses, random);
		EXPECT_TRUE(start.startSequence.has_value());
		return std::array {refused, mirrorDraws, start.mirrored ? 1u : 0u};
	};
	using Tries = std::array<uint32_t, 3>;
	EXPECT_EQ(tries(creature_mind::SitDown(Always(0))), (Tries {3, 4, 1}));
	EXPECT_EQ(tries(creature_mind::Sleep(Always(1)).front()), (Tries {3, 4, 1}));
	EXPECT_EQ(tries(creature_mind::Poo(Always(1)).front()), (Tries {3, 4, 1}));
	EXPECT_EQ(tries(creature_mind::Puke().front()), (Tries {3, 4, 1}));
	EXPECT_EQ(tries(creature_mind::Faint().front()), (Tries {0, 0, 0}));
}

TEST(CreatureIdleMind, FacingDownTheSlopeIsDoneOnceTheBodyIsFree)
{
	auto senses = FakeBody {}.Senses();
	creature_mind::IdleMind mind;
	creature_mind::Plan(
	    mind, creature_mind::Activity::Told,
	    {{.kind = creature_mind::Step::Kind::Move, .movement = {.kind = creature_mind::Movement::Kind::FaceDownSlope}}});
	const auto start = creature_mind::Think(mind, senses, Always(0));
	ASSERT_TRUE(start.move.has_value());
	EXPECT_EQ(start.move->kind, creature_mind::Movement::Kind::FaceDownSlope);
	// turning, it is not done
	senses.moving = true;
	senses.bodyBusy = true;
	static_cast<void>(creature_mind::Think(mind, senses, Always(0)));
	EXPECT_EQ(mind.step, 0u);
	// the turn over, an action still playing keeps it going
	senses.moving = false;
	static_cast<void>(creature_mind::Think(mind, senses, Always(0)));
	EXPECT_EQ(mind.step, 0u);
	// the body free, it is done
	senses.bodyBusy = false;
	static_cast<void>(creature_mind::Think(mind, senses, Always(0)));
	EXPECT_EQ(mind.step, 1u);
}

TEST(CreatureIdleMind, WithNoPlanItChoosesNothingOfItsOwn)
{
	// The game's creature stands as it is when its agenda runs out
	creature_mind::IdleMind mind;
	auto senses = FakeBody {}.Senses();
	uint32_t draws = 0;
	const creature_mind::Random counting = [&draws](uint32_t) {
		++draws;
		return 0u;
	};
	for (int i = 0; i < 5; ++i)
	{
		const auto commands = creature_mind::Think(mind, senses, counting);
		EXPECT_FALSE(commands.playOnce.has_value());
		EXPECT_FALSE(commands.move.has_value());
		EXPECT_FALSE(commands.face.has_value());
	}
	EXPECT_TRUE(mind.agenda.empty());
	EXPECT_EQ(draws, 0u);
}

TEST(CreatureIdleMind, AnAbandonedSitEnds)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::BeIdle,
	                    {{.kind = creature_mind::Step::Kind::Wait, .seconds = 5.0f, .animation = 0, .sleepyEyes = false}});
	auto senses = FakeBody {}.Senses();
	senses.bodyBusy = true;
	senses.bodyLooping = true;
	EXPECT_TRUE(creature_mind::Think(mind, senses, Always(1)).endSit);
}

namespace
{
/// A random that draws the lot, the coin and every float as given
creature_mind::Random HangAroundDraws(uint32_t lot, uint32_t coin, uint32_t floatDraw)
{
	return [=](uint32_t range) {
		if (range == creature_hang_around::k_Lots)
		{
			return lot;
		}
		return range == 2 ? coin : floatDraw;
	};
}
} // namespace

TEST(CreatureHangAround, ItWalksHomeWaitsAndYawnsWithNoTemple)
{
	namespace hang = creature_hang_around;
	const auto agenda =
	    hang::Agenda({.home = {100.0f, 200.0f}, .height = 9.0f, .turnsPerSecond = 10.0f}, HangAroundDraws(5, 0, 0));
	ASSERT_EQ(agenda.size(), 3u);
	// Home to within its height, but no more than 5
	EXPECT_EQ(agenda[0].movement.kind, creature_mind::Movement::Kind::ToPoint);
	EXPECT_EQ(agenda[0].movement.point, glm::vec2(100.0f, 200.0f));
	EXPECT_FLOAT_EQ(agenda[0].movement.maxDistance, hang::k_HomeReach);
	EXPECT_FLOAT_EQ(hang::Agenda({.height = 3.0f}, HangAroundDraws(5, 0, 0))[0].movement.maxDistance, 3.0f);
	// Two seconds and a share of three more, in whole turns, idle
	EXPECT_EQ(agenda[1].kind, creature_mind::Step::Kind::Wait);
	EXPECT_FLOAT_EQ(agenda[1].seconds, 2.0f);
	EXPECT_EQ(agenda[1].face, creature_face::Cue::Idle);
	const auto longest = hang::Agenda({.turnsPerSecond = 10.0f}, HangAroundDraws(5, 0, game_random::k_FloatRandRange));
	EXPECT_FLOAT_EQ(
	    longest[1].seconds,
	    creature_emote::WholeTurnSeconds(
	        2.0f + (3.0f * static_cast<float>(game_random::k_FloatRandRange) * game_random::FloatRandScale()), 10.0f));
	// With no temple it yawns with sleepy eyes
	EXPECT_EQ(agenda[2].animation, creature_layers::animations::k_Tired);
	EXPECT_TRUE(agenda[2].sleepyEyes);
	EXPECT_TRUE(agenda[2].main);
}

TEST(CreatureHangAround, WithATempleItYawnsGoesOutOrSitsFacingTheTemple)
{
	namespace hang = creature_hang_around;
	const hang::Places places {
	    .home = {100.0f, 0.0f}, .templeHeart = glm::vec3(0.0f, 0.0f, 0.0f), .confinementRadius = 30.0f, .height = 9.0f};
	// The first lot yawns
	EXPECT_EQ(hang::Agenda(places, HangAroundDraws(0, 0, 0)).back().animation, creature_layers::animations::k_Tired);
	// The last lots turn to the temple and sit for ten seconds and a share of five more
	const auto facing = hang::Agenda(places, HangAroundDraws(9, 0, 0));
	ASSERT_EQ(facing.size(), 4u);
	EXPECT_EQ(facing[2].movement.kind, creature_mind::Movement::Kind::TurnToFace);
	EXPECT_EQ(facing[2].movement.point, glm::vec2(0.0f, 0.0f));
	EXPECT_EQ(facing[3].kind, creature_mind::Step::Kind::Static);
	EXPECT_EQ(facing[3].sequence[1], creature_layers::animations::k_Sit);
	EXPECT_FLOAT_EQ(facing[3].seconds, hang::k_SitSeconds);
	// The lots between go out from home away from the temple, eight tenths of the radius that holds it, and face 50 out;
	// then sit, or point at it, and go on as the last lots do: turn to the temple and sit
	const auto sitting = hang::Agenda(places, HangAroundDraws(3, 0, 0));
	ASSERT_EQ(sitting.size(), 7u);
	EXPECT_EQ(sitting[2].movement.point, glm::vec2(124.0f, 0.0f));
	EXPECT_FLOAT_EQ(sitting[2].movement.maxDistance, hang::k_OutReach);
	EXPECT_EQ(sitting[3].movement.point, glm::vec2(150.0f, 0.0f));
	EXPECT_EQ(sitting[4].kind, creature_mind::Step::Kind::Static);
	EXPECT_EQ(sitting[5].movement.kind, creature_mind::Movement::Kind::TurnToFace);
	EXPECT_EQ(sitting[5].movement.point, glm::vec2(0.0f, 0.0f));
	EXPECT_EQ(sitting[6].kind, creature_mind::Step::Kind::Static);
	const auto pointing = hang::Agenda(places, HangAroundDraws(7, 1, 0));
	ASSERT_EQ(pointing.size(), 7u);
	EXPECT_EQ(pointing[4].order.kind, creature_mind::ObjectOrder::Kind::PointAt);
	EXPECT_EQ(pointing[4].face, creature_face::Cue::Amazed);
	EXPECT_EQ(pointing[6].kind, creature_mind::Step::Kind::Static);
}

TEST(CreatureHangAround, TheWayOutKeepsHomeAtTheHeightOfTheSea)
{
	namespace hang = creature_hang_around;
	// The temple's height counts: from a heart 30 up, home 40 away along x is 50 away
	const auto way = hang::WayOut({40.0f, 0.0f}, glm::vec3(0.0f, 30.0f, 0.0f));
	EXPECT_FLOAT_EQ(way.x, 0.8f);
	EXPECT_FLOAT_EQ(way.y, -0.6f);
	EXPECT_FLOAT_EQ(way.z, 0.0f);
	// At the same spot on the ground it goes out along x
	EXPECT_EQ(hang::WayOut({5.0f, 5.0f}, glm::vec3(5.0f, 30.0f, 5.0f)), glm::vec3(1.0f, 0.0f, 0.0f));
}

TEST(CreatureNeedsMind, TheSleepStopsAsItStartsToGetUp)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Sleep, creature_mind::Sleep(Always(1)));
	FakeBody body;
	auto commands = creature_mind::Think(mind, body.Senses(), Always(1));
	body.Obey(commands, 1);
	commands = creature_mind::Think(mind, body.Senses(), Always(1));
	body.Obey(commands, 1);
	EXPECT_TRUE(creature_mind::IsAsleep(mind));
	auto senses = body.Senses();
	senses.rested = true;
	commands = creature_mind::Think(mind, senses, Always(1));
	ASSERT_TRUE(commands.endSit);
	// The game's sleep heals and rests the body no more once the creature starts to get up
	EXPECT_FALSE(creature_mind::IsAsleep(mind));
}

TEST(CreatureNeedsMind, TheTurnsTheSleepCouldNotStartCountAsTurnsOfTheSleep)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Sleep, creature_mind::Sleep(Always(1)));
	FakeBody body;
	auto senses = body.Senses();
	senses.bodyBusy = true;
	for (int turn = 0; turn < 3; ++turn)
	{
		const auto commands = creature_mind::Think(mind, senses, Always(1));
		EXPECT_FALSE(commands.startSequence.has_value());
		EXPECT_FALSE(creature_mind::IsAsleep(mind));
	}
	const auto commands = creature_mind::Think(mind, body.Senses(), Always(1));
	ASSERT_TRUE(commands.startSequence.has_value());
	EXPECT_TRUE(creature_mind::IsAsleep(mind));
	// Three turns that it could not lie down and the turn that it lies down
	EXPECT_EQ(mind.restTurns, 4u);
}

TEST(CreatureNeedsMind, ItSleepsWithItsEyesClosedUntilRested)
{
	creature_mind::IdleMind mind;
	// Draws of 1: no yawn first
	creature_mind::Plan(mind, creature_mind::Activity::Sleep, creature_mind::Sleep(Always(1)));
	ASSERT_EQ(mind.agenda.size(), 2u);
	FakeBody body;
	auto commands = creature_mind::Think(mind, body.Senses(), Always(1));
	ASSERT_TRUE(commands.startSequence.has_value());
	EXPECT_EQ((*commands.startSequence)[1], animations::k_Sleep);
	// The mind leaves the eyes to the sleep's body, which closes them as it loops (creature_layers::SleepEyes)
	EXPECT_EQ(commands.eyes, creature_mind::Eyes::Unchanged);
	EXPECT_TRUE(creature_mind::IsAsleep(mind));
	body.Obey(commands, 1);
	// However long it sleeps, it sleeps on until rested
	for (int turn = 0; turn < 1000; ++turn)
	{
		commands = creature_mind::Think(mind, body.Senses(), Always(1));
		EXPECT_FALSE(commands.endSit);
		EXPECT_FALSE(commands.lookAbout);
		body.Obey(commands, 1);
	}
	auto senses = body.Senses();
	senses.rested = true;
	commands = creature_mind::Think(mind, senses, Always(1));
	EXPECT_TRUE(commands.endSit);
	EXPECT_EQ(commands.effect, creature_mind::Effect::Slept);
	body.Obey(commands, 1);
	commands = creature_mind::Think(mind, body.Senses(), Always(1));
	EXPECT_EQ(commands.eyes, creature_mind::Eyes::Unchanged);
	EXPECT_FALSE(creature_mind::IsAsleep(mind));
	// Then a dazed look about with sleepy eyes
	commands = creature_mind::Think(mind, body.Senses(), Always(1));
	EXPECT_EQ(commands.playOnce, animations::k_Confused);
	EXPECT_EQ(commands.eyes, creature_mind::Eyes::Sleepy);
}

TEST(CreatureNeedsMind, ASleepWhoseBodyIsStoppedGoesOnUntilRested)
{
	creature_mind::IdleMind mind;
	// Draws of 1: no yawn first
	creature_mind::Plan(mind, creature_mind::Activity::Sleep, creature_mind::Sleep(Always(1)));
	FakeBody body;
	auto commands = creature_mind::Think(mind, body.Senses(), Always(1));
	ASSERT_TRUE(commands.startSequence.has_value());
	body.Obey(commands, 1);
	for (int turn = 0; turn < 10; ++turn)
	{
		body.Obey(creature_mind::Think(mind, body.Senses(), Always(1)), 1);
	}
	// Something else stops its body, as the hand's hold does: it sleeps on, taking no effect (its body's end opened its
	// eyes)
	body.looping = false;
	commands = creature_mind::Think(mind, body.Senses(), Always(1));
	EXPECT_EQ(commands.eyes, creature_mind::Eyes::Unchanged);
	EXPECT_EQ(commands.effect, creature_mind::Effect::None);
	EXPECT_TRUE(creature_mind::IsAsleep(mind));
	for (int turn = 0; turn < 1000; ++turn)
	{
		commands = creature_mind::Think(mind, body.Senses(), Always(1));
		EXPECT_EQ(commands.eyes, creature_mind::Eyes::Unchanged);
		EXPECT_EQ(commands.effect, creature_mind::Effect::None);
		EXPECT_FALSE(commands.endSit);
		EXPECT_FALSE(commands.startSequence.has_value());
		body.Obey(commands, 1);
	}
	EXPECT_TRUE(creature_mind::IsAsleep(mind));
	// Rested, it wakes there and then: its body is already up, so nothing is ended
	auto senses = body.Senses();
	senses.rested = true;
	commands = creature_mind::Think(mind, senses, Always(1));
	EXPECT_FALSE(commands.endSit);
	EXPECT_EQ(commands.effect, creature_mind::Effect::Slept);
	EXPECT_FALSE(creature_mind::IsAsleep(mind));
	commands = creature_mind::Think(mind, body.Senses(), Always(1));
	EXPECT_EQ(commands.playOnce, animations::k_Confused);
}

TEST(CreatureNeedsMind, ASleepThatItsBodyRefusesIsAskedAgainEachTurnUntilItStarts)
{
	creature_mind::IdleMind mind;
	// Draws of 1: no yawn first
	creature_mind::Plan(mind, creature_mind::Activity::Sleep, creature_mind::Sleep(Always(1)));
	FakeBody body;
	auto commands = creature_mind::Think(mind, body.Senses(), Always(1));
	ASSERT_TRUE(commands.startSequence.has_value());
	// The body refuses it twice: each next turn the sleep is asked for again, and nothing else happens
	for (int refusal = 0; refusal < 2; ++refusal)
	{
		commands = creature_mind::Think(mind, body.Senses(), Always(1));
		ASSERT_TRUE(commands.startSequence.has_value());
		EXPECT_EQ((*commands.startSequence)[1], animations::k_Sleep);
		EXPECT_EQ(commands.effect, creature_mind::Effect::None);
		EXPECT_TRUE(creature_mind::IsAsleep(mind));
	}
	// Taken up at last, it is not asked again, not even once the body is stopped
	body.Obey(commands, 1);
	commands = creature_mind::Think(mind, body.Senses(), Always(1));
	EXPECT_FALSE(commands.startSequence.has_value());
	body.looping = false;
	commands = creature_mind::Think(mind, body.Senses(), Always(1));
	EXPECT_FALSE(commands.startSequence.has_value());
	EXPECT_TRUE(creature_mind::IsAsleep(mind));
}

TEST(CreatureNeedsMind, ASleepWhoseBodyIsStoppedWakesWhenTold)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Sleep, creature_mind::Sleep(Always(1)));
	FakeBody body;
	body.Obey(creature_mind::Think(mind, body.Senses(), Always(1)), 1);
	body.Obey(creature_mind::Think(mind, body.Senses(), Always(1)), 1);
	body.looping = false;
	body.Obey(creature_mind::Think(mind, body.Senses(), Always(1)), 1);
	ASSERT_TRUE(creature_mind::IsAsleep(mind));
	mind.wakeWanted = true;
	const auto commands = creature_mind::Think(mind, body.Senses(), Always(1));
	EXPECT_EQ(commands.effect, creature_mind::Effect::Slept);
	EXPECT_FALSE(creature_mind::IsAsleep(mind));
}

TEST(CreatureNeedsMind, APooTakesFourSecondsAndDropsAsItEnds)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Poo, creature_mind::Poo(Always(1)));
	ASSERT_EQ(mind.agenda.size(), 1u);
	FakeBody body;
	std::optional<int> dropped;
	for (int turn = 0; turn < 100 && !dropped; ++turn)
	{
		const auto commands = creature_mind::Think(mind, body.Senses(), Always(1));
		if (turn == 0)
		{
			ASSERT_TRUE(commands.startSequence.has_value());
			EXPECT_EQ(*commands.startSequence,
			          (std::array<size_t, 3> {animations::k_StartPoo, animations::k_Poo, animations::k_EndPoo}));
		}
		if (commands.effect == creature_mind::Effect::Poo)
		{
			EXPECT_TRUE(commands.endSit);
			dropped = turn;
		}
		body.Obey(commands, 1);
	}
	// Four seconds of tenths, give or take a turn's rounding
	ASSERT_TRUE(dropped.has_value());
	EXPECT_GE(*dropped, 40);
	EXPECT_LE(*dropped, 41);
	// A third of the time it shows it needs one first
	EXPECT_EQ(creature_mind::Poo(Always(0)).front().animation, animations::k_NeedAPoo);
}

TEST(CreatureNeedsMind, ItPicksFoodUpAndEatsIt)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Eat, creature_mind::Eat(7u));
	FakeBody body;
	auto senses = body.Senses();
	// Its hands go and pick the food up
	auto commands = creature_mind::Think(mind, senses, Always(1));
	ASSERT_TRUE(commands.object.has_value());
	EXPECT_EQ(commands.object->kind, creature_mind::ObjectOrder::Kind::PickUp);
	EXPECT_EQ(commands.object->object, 7u);
	senses.hands = creature_mind::HandsState::Busy;
	EXPECT_EQ(creature_mind::Think(mind, senses, Always(1)).effect, creature_mind::Effect::None);
	// Having it, it examines it, then eats it; eaten, the desire is satisfied
	senses.hands = creature_mind::HandsState::Done;
	static_cast<void>(creature_mind::Think(mind, senses, Always(1)));
	commands = creature_mind::Think(mind, senses, Always(1));
	ASSERT_TRUE(commands.object.has_value());
	EXPECT_EQ(commands.object->kind, creature_mind::ObjectOrder::Kind::Keep);
	static_cast<void>(creature_mind::Think(mind, senses, Always(1)));
	commands = creature_mind::Think(mind, senses, Always(1));
	ASSERT_TRUE(commands.object.has_value());
	EXPECT_EQ(commands.object->kind, creature_mind::ObjectOrder::Kind::Eat);
	commands = creature_mind::Think(mind, senses, Always(1));
	EXPECT_EQ(commands.effect, creature_mind::Effect::Eat);
}

TEST(CreatureNeedsMind, FoodItCantPickUpIsGivenUpUneaten)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Eat, creature_mind::Eat(7u));
	FakeBody body;
	auto senses = body.Senses();
	static_cast<void>(creature_mind::Think(mind, senses, Always(1)));
	// Its hands couldn't get it: the rest of the agenda is no use, nothing is eaten, and the agenda was given up rather
	// than carried out, so the hunger it served is still wanted
	senses.hands = creature_mind::HandsState::Failed;
	EXPECT_EQ(creature_mind::Think(mind, senses, Always(1)).effect, creature_mind::Effect::None);
	EXPECT_GE(mind.step, mind.agenda.size());
	EXPECT_TRUE(mind.gaveUp);
	// The next agenda starts afresh
	creature_mind::Plan(mind, creature_mind::Activity::Eat, creature_mind::Eat(8u));
	EXPECT_FALSE(mind.gaveUp);
}

TEST(CreatureNeedsMind, FaintedItLiesStillThenComesRound)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Faint, creature_mind::Faint());
	FakeBody body;
	auto commands = creature_mind::Think(mind, body.Senses(), Always(1));
	ASSERT_TRUE(commands.startSequence.has_value());
	EXPECT_TRUE(commands.holdLoop);
	EXPECT_EQ((*commands.startSequence)[0], animations::k_Faint);
	EXPECT_EQ((*commands.startSequence)[2], animations::k_GetUp);
	EXPECT_TRUE(creature_mind::IsUnconscious(mind));
	body.Obey(commands, 1);
	std::optional<int> cameRound;
	for (int turn = 1; turn < 200 && !cameRound; ++turn)
	{
		commands = creature_mind::Think(mind, body.Senses(), Always(1));
		if (commands.effect == creature_mind::Effect::CameRound)
		{
			cameRound = turn;
		}
		body.Obey(commands, 1);
	}
	ASSERT_TRUE(cameRound.has_value());
	EXPECT_EQ(*cameRound, static_cast<int>(creature_mind::k_FaintSeconds * k_TurnsPerSecond));
}

TEST(CreatureNeedsMind, FaintedItIsGotUpOnlyOnceItLies)
{
	// A fall that outlasts the faint's time, as a big creature's slow fall does: the mind waits for it to lie
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Faint, creature_mind::Faint());
	FakeBody body;
	static_cast<void>(creature_mind::Think(mind, body.Senses(), Always(1)));
	auto falling = body.Senses();
	falling.bodyBusy = true;
	falling.bodyLooping = false;
	const auto turns = static_cast<int>(2.0f * creature_mind::k_FaintSeconds * k_TurnsPerSecond);
	for (int turn = 0; turn < turns; ++turn)
	{
		EXPECT_FALSE(creature_mind::Think(mind, falling, Always(1)).endSit) << turn;
	}
	// lying, its time long up, it is got up at once
	auto lying = falling;
	lying.bodyLooping = true;
	EXPECT_TRUE(creature_mind::Think(mind, lying, Always(1)).endSit);
}

TEST(CreatureLook, DovesAndTheCitadelCatchTheEyeMostAndFixedThingsLeast)
{
	EXPECT_GT(InterestOf(Interest::Dove), InterestOf(Interest::Creature));
	EXPECT_GT(InterestOf(Interest::Creature), InterestOf(Interest::Animal));
	EXPECT_GT(InterestOf(Interest::Animal), InterestOf(Interest::Villager));
	EXPECT_GT(InterestOf(Interest::Villager), InterestOf(Interest::Abode));
	EXPECT_GT(InterestOf(Interest::Abode), InterestOf(Interest::Tree));
	EXPECT_GT(InterestOf(Interest::Tree), InterestOf(Interest::Fixed));
	EXPECT_FLOAT_EQ(InterestOf(Interest::Dove), InterestOf(Interest::Citadel));
}

// The tests below are raffclar's, with his look slot (d328f0a80)
TEST(CreatureLook, InterestByKind)
{
	EXPECT_FLOAT_EQ(creature_look::InterestOf(creature_look::Interest::Creature), 0.85f);
	EXPECT_FLOAT_EQ(creature_look::InterestOf(creature_look::Interest::Villager), 0.5f);
	EXPECT_FLOAT_EQ(creature_look::InterestOf(creature_look::Interest::Tree), 0.3f);
	EXPECT_FLOAT_EQ(creature_look::InterestOf(creature_look::Interest::Fixed), 0.25f);
	EXPECT_FLOAT_EQ(creature_look::InterestOf(creature_look::Interest::Toy), 0.9f);
	EXPECT_FLOAT_EQ(creature_look::InterestOf(creature_look::Interest::Static), 0.4f);
	EXPECT_FLOAT_EQ(creature_look::InterestOf(creature_look::Interest::None), 0.0f);
}

TEST(CreatureLook, BiggerCreaturesLookFurther)
{
	EXPECT_FLOAT_EQ(creature_look::LookRange(1.0f), 150.0f);
	EXPECT_FLOAT_EQ(creature_look::LookRange(0.5f), 130.0f);
	EXPECT_FLOAT_EQ(creature_look::LookRange(2.0f), 170.0f);
}

TEST(CreatureLook, NearerIsMoreInteresting)
{
	EXPECT_FLOAT_EQ(creature_look::DistanceFactor(10.0f, 100.0f), 1.0f);
	EXPECT_FLOAT_EQ(creature_look::DistanceFactor(49.0f, 100.0f), 1.0f);
	EXPECT_FLOAT_EQ(creature_look::DistanceFactor(75.0f, 100.0f), 0.25f);
	// Past the range, less than nothing
	EXPECT_FLOAT_EQ(creature_look::DistanceFactor(150.0f, 100.0f), -0.5f);
}

TEST(CreatureLook, ItWatchesTheFirstThingThatItSees)
{
	creature_look::Target target;
	// With nothing watched, even a thing of no interest far past the range takes over
	EXPECT_TRUE(creature_look::Consider(target, {.id = 4, .kind = creature_look::Interest::None, .distance = 500.0f}, 0.0f,
	                                    150.0f, {.things = 0.999f}, 10));
	EXPECT_EQ(target.id, 4u);
	EXPECT_EQ(target.watchedTurns, 0u);
	creature_look::Watch(target, true);
	EXPECT_EQ(target.watchedTurns, 1u);
}

TEST(CreatureLook, AMoreInterestingThingTakesOver)
{
	creature_look::Target tree {.id = 1, .interest = 0.3f, .watchedTurns = 0};
	// The creature catches its eye more than the tree holds it
	EXPECT_TRUE(creature_look::Consider(tree, {.id = 2, .kind = creature_look::Interest::Creature, .distance = 40.0f}, 30.0f,
	                                    150.0f, {.things = 0.999f}, 10));
	EXPECT_EQ(tree.id, 2u);
	EXPECT_FLOAT_EQ(tree.interest, 0.85f);
	// A villager does not catch its eye more than the creature holds it
	EXPECT_FALSE(creature_look::Consider(tree, {.id = 3, .kind = creature_look::Interest::Villager, .distance = 10.0f}, 40.0f,
	                                     150.0f, {.things = 0.999f}, 10));
	EXPECT_EQ(tree.id, 2u);
}

TEST(CreatureLook, TheLongerItWatchesTheLessElseCatchesItsEye)
{
	// Watching a tree for 18 whole seconds: a creature catches its eye a tenth as much, 0.085 against 0.3
	creature_look::Target tree {.id = 1, .interest = 0.3f, .watchedTurns = 189};
	EXPECT_FALSE(creature_look::Consider(tree, {.id = 2, .kind = creature_look::Interest::Creature, .distance = 40.0f}, 30.0f,
	                                     150.0f, {.things = 0.999f}, 10));
	// At 5 whole seconds (59 turns), three quarters as much: 0.6375 against 0.3
	tree.watchedTurns = 59;
	EXPECT_TRUE(creature_look::Consider(tree, {.id = 2, .kind = creature_look::Interest::Creature, .distance = 40.0f}, 30.0f,
	                                    150.0f, {.things = 0.999f}, 10));
	// After twenty seconds, nothing else does
	creature_look::Target bored {.id = 1, .interest = 0.25f, .watchedTurns = 200};
	EXPECT_FALSE(creature_look::Consider(bored, {.id = 2, .kind = creature_look::Interest::Dove, .distance = 0.0f}, 140.0f,
	                                     150.0f, {.things = 0.999f}, 10));
}

TEST(CreatureLook, WhatItWatchesHoldsItLessFarAway)
{
	const creature_look::Target tree {.id = 1, .interest = 0.4f};
	EXPECT_FLOAT_EQ(creature_look::Hold(tree, 30.0f, 100.0f, 1.0f), 0.4f);
	EXPECT_FLOAT_EQ(creature_look::Hold(tree, 75.0f, 100.0f, 1.0f), 0.1f);
	// Held to the range: never less than nothing
	EXPECT_FLOAT_EQ(creature_look::Hold(tree, 300.0f, 100.0f, 1.0f), 0.0f);
	EXPECT_FLOAT_EQ(creature_look::Hold({}, 30.0f, 100.0f, 1.0f), 0.0f);
}

TEST(CreatureLook, TheMountainsOrTheWaterTakeOverByTheirOwnWeight)
{
	const creature_look::Weights weights {.things = 0.5f, .mountains = 0.5f, .water = 0.1f};
	// Watching nothing, the mountains take over even past the range
	creature_look::Target target;
	EXPECT_TRUE(creature_look::ConsiderLand(
	    target, {.sight = creature_look::Sight::Mountains, .place = {300.0f, 40.0f}, .distance = 400.0f}, 0.0f, 150.0f, weights,
	    10));
	EXPECT_TRUE(creature_look::Watches(target));
	EXPECT_FALSE(target.id.has_value());
	EXPECT_EQ(target.sight, creature_look::Sight::Mountains);
	EXPECT_FLOAT_EQ(target.interest, creature_look::k_LandInterest);
	// A villager near by catches its eye more (0.25) than the far mountains hold it (nothing at the range)
	EXPECT_TRUE(creature_look::Consider(target, {.id = 3, .kind = creature_look::Interest::Villager, .distance = 10.0f}, 400.0f,
	                                    150.0f, weights, 10));
	EXPECT_EQ(target.id, 3u);
	EXPECT_FALSE(target.place.has_value());
	// Near water does not catch its eye (0.05) more than the villager holds it (0.25)
	EXPECT_FALSE(creature_look::ConsiderLand(
	    target, {.sight = creature_look::Sight::Water, .place = {0.0f, 0.0f}, .distance = 20.0f}, 10.0f, 150.0f, weights, 10));
	EXPECT_EQ(target.id, 3u);
}

TEST(CreatureLook, WhatItWatchesHoldsItByTheWeightOfItsKind)
{
	// Watching water of weight 0.1 near by, it holds the creature at 0.05: a tree (0.3 x 0.5 = 0.15) takes over
	const creature_look::Weights weights {.things = 0.5f, .mountains = 0.5f, .water = 0.1f};
	creature_look::Target water;
	creature_look::ConsiderLand(water, {.sight = creature_look::Sight::Water, .place = {0.0f, 0.0f}, .distance = 20.0f}, 0.0f,
	                            150.0f, weights, 10);
	EXPECT_TRUE(creature_look::Consider(water, {.id = 9, .kind = creature_look::Interest::Tree, .distance = 20.0f}, 20.0f,
	                                    150.0f, weights, 10));
	EXPECT_EQ(water.id, 9u);
	// Out of view, the mountains are dropped as a thing is
	creature_look::Target mountains {.sight = creature_look::Sight::Mountains, .place = glm::vec2 {1.0f, 1.0f}};
	creature_look::Watch(mountains, true);
	EXPECT_EQ(mountains.watchedTurns, 1u);
	creature_look::Watch(mountains, false);
	EXPECT_FALSE(creature_look::Watches(mountains));
}

TEST(CreatureLook, WhatGoesOutOfViewIsDropped)
{
	creature_look::Target watching {.id = 7, .interest = 0.85f, .watchedTurns = 3};
	creature_look::Watch(watching, false);
	EXPECT_FALSE(watching.id.has_value());
	EXPECT_EQ(watching.watchedTurns, 0u);
}

TEST(CreatureLook, WithNothingToSeeItLooksAtItsDestination)
{
	const glm::vec3 destination {60.0f, 4.0f, 20.0f};
	const auto point = creature_look::LookAboutPoint({}, destination);
	EXPECT_EQ(point, destination);
	// What it watches comes first
	const creature_look::Target watching {.id = 7, .interest = 0.85f, .point = {1.0f, 2.0f, 3.0f}};
	EXPECT_EQ(creature_look::LookAboutPoint(watching, destination), watching.point);
}

TEST(CreatureIdleMind, LookingAtItsFeetLooksFourMetresAheadOfTheWayItFaces)
{
	// Facing the game's angle 0 (along +x), then a quarter turn on (along +z). Each axis is stepped and stored as a map
	// position again, truncated: 104 m is 681574.4 map units, which keeps 681574
	const glm::vec2 from {100.0f, 200.0f};
	const auto ahead = creature_mind::FeetLookPoint(from, game_math::GameAngleToPhysicsRadians(0));
	EXPECT_EQ(ahead.x, 103.99993896484375f);
	EXPECT_EQ(ahead.y, 200.0f);
	const auto turned = creature_mind::FeetLookPoint(from, game_math::GameAngleToPhysicsRadians(0x200));
	EXPECT_EQ(turned.x, 100.0f);
	EXPECT_EQ(turned.y, 203.99993896484375f);
	EXPECT_EQ(creature_mind::k_FeetLookMetres, 4.0f);
}

// A walk's look goes towards the step's own point, or, for the run from a place, where the walk is going, on the ground
// at the level of the sea; any other look has no point to go towards
TEST(CreatureIdleMind, AWalksLookGoesTowardsItsPointOrWhereTheRunIsGoing)
{
	const std::optional<glm::vec2> going = glm::vec2 {30.0f, -40.0f};
	const creature_mind::Gaze toPoint {.point = glm::vec3 {1.0f, 2.0f, 3.0f}, .goingTowards = true};
	EXPECT_EQ(creature_mind::WalkLookTowards(toPoint, going), glm::vec3(1.0f, 2.0f, 3.0f));
	const creature_mind::Gaze run {.goingTowards = true, .towardsWalkEnd = true};
	EXPECT_EQ(creature_mind::WalkLookTowards(run, going), glm::vec3(30.0f, 0.0f, -40.0f));
	// before the run has set off it has no point yet
	EXPECT_FALSE(creature_mind::WalkLookTowards(run, std::nullopt).has_value());
	// a walk to a thing, and a look that is not a walk's, do not take the walk's end
	EXPECT_FALSE(creature_mind::WalkLookTowards(creature_mind::Gaze {.goingTowards = true}, going).has_value());
	EXPECT_FALSE(creature_mind::WalkLookTowards(creature_mind::Gaze {.towardsWalkEnd = true}, going).has_value());
	EXPECT_FALSE(creature_mind::WalkLookTowards(creature_mind::Gaze {.point = glm::vec3 {1.0f}}, going).has_value());
}

// The game's wait step counts whole turns: the seconds times 10 in float, with the fraction cut off
TEST(CreatureIdleMind, AWaitIsTheWholeTurnsOfItsSeconds)
{
	EXPECT_EQ(creature_mind::WaitTurns(1.1f), 11);
	EXPECT_EQ(creature_mind::WaitTurns(3.0f), 30);
	EXPECT_EQ(creature_mind::WaitTurns(0.7f), 7);
	EXPECT_EQ(creature_mind::WaitTurns(1.0999f), 10);
	EXPECT_EQ(creature_mind::WaitTurns(0.0f), 0);
	EXPECT_EQ(creature_mind::WaitTurns(86400.0f), 864000);
	EXPECT_FALSE(creature_mind::WaitTurns(std::numeric_limits<float>::infinity()).has_value());
	// A wait of 0 or 1 turn is done on its first counted turn; an endless wait is never done
	EXPECT_TRUE(creature_mind::WaitDone(1, 0));
	EXPECT_TRUE(creature_mind::WaitDone(1, 1));
	EXPECT_FALSE(creature_mind::WaitDone(1, 2));
	EXPECT_TRUE(creature_mind::WaitDone(2, 2));
	EXPECT_FALSE(creature_mind::WaitDone(1000000, std::nullopt));
}

// A timed static pose ends its loop when its 16-bit count of whole turns goes down to 0
TEST(CreatureIdleMind, AStaticPoseEndsAfterTheWholeTurnsOfItsSeconds)
{
	// A squat of 4 seconds asks for its end on the 40th turn after it starts, not the 41st
	EXPECT_FALSE(creature_mind::StaticTimeUp(39, 4.0f));
	EXPECT_TRUE(creature_mind::StaticTimeUp(40, 4.0f));
	// A sit of 12.34 seconds is 123 whole turns
	EXPECT_FALSE(creature_mind::StaticTimeUp(122, 12.34f));
	EXPECT_TRUE(creature_mind::StaticTimeUp(123, 12.34f));
	// A count of 0 goes round first
	EXPECT_FALSE(creature_mind::StaticTimeUp(65535, 0.05f));
	EXPECT_TRUE(creature_mind::StaticTimeUp(65536, 0.05f));
}

// The game counts a wait from the first turn of the step, and the count stops while the body does an action or moves
TEST(CreatureIdleMind, AWaitCountsFromItsFirstTurnAndStopsWhileTheBodyActs)
{
	using creature_mind::Step;
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Planned,
	                    {{.kind = Step::Kind::Wait, .seconds = 1.1f}, {.kind = Step::Kind::Action, .animation = 0}});
	const creature_mind::Senses free {.seconds = k_Turn};
	auto busy = free;
	busy.bodyBusy = true;
	// The wait starts while the body still acts, but it does not count
	static_cast<void>(creature_mind::Think(mind, busy, Always(0)));
	EXPECT_TRUE(mind.stepStarted);
	static_cast<void>(creature_mind::Think(mind, busy, Always(0)));
	EXPECT_EQ(mind.watchTurns, 0u);
	// Then it counts 11 turns, and the 11th ends it
	for (int turn = 0; turn < 10; ++turn)
	{
		static_cast<void>(creature_mind::Think(mind, free, Always(0)));
		ASSERT_EQ(mind.step, 0u);
	}
	static_cast<void>(creature_mind::Think(mind, busy, Always(0)));
	EXPECT_EQ(mind.step, 0u);
	static_cast<void>(creature_mind::Think(mind, free, Always(0)));
	EXPECT_EQ(mind.step, 1u);
}

// A wait of no time is done on the first turn that the body is free, as the game's wait for a free body
TEST(CreatureIdleMind, AWaitOfNoTimeEndsOnTheFirstTurnThatTheBodyIsFree)
{
	using creature_mind::Step;
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Planned, {{.kind = Step::Kind::Wait, .seconds = 0.0f}});
	const creature_mind::Senses free {.seconds = k_Turn};
	static_cast<void>(creature_mind::Think(mind, free, Always(0)));
	EXPECT_EQ(mind.step, 1u);
}

// The wait of a creature lying dead counts on while its body lies, as the game's wait counts for a dead body
TEST(CreatureIdleMind, AWaitLyingDeadCountsWhileTheBodyLies)
{
	using creature_mind::Step;
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Planned,
	                    {{.kind = Step::Kind::Wait, .seconds = 0.3f, .staysDown = true}});
	const creature_mind::Senses lying {.seconds = k_Turn, .bodyBusy = true, .bodyLooping = true};
	static_cast<void>(creature_mind::Think(mind, lying, Always(0)));
	static_cast<void>(creature_mind::Think(mind, lying, Always(0)));
	EXPECT_EQ(mind.step, 0u);
	static_cast<void>(creature_mind::Think(mind, lying, Always(0)));
	EXPECT_EQ(mind.step, 1u);
}

// As the original: the player has seen enough of an action to teach it once its agenda reaches its main step (the last
// its builder names, else the last step), or once told what the creature wants; an empty agenda shows nothing
// (docs/wiki/creature/mind.md, the seen mark)
TEST(CreatureIdleMind, AnActionIsSeenEnoughToTeachFromItsMainStepOrOnceThePlayerIsTold)
{
	using Step = creature_mind::Step;
	EXPECT_FALSE(creature_mind::SeenEnoughToTeach({}, 0, true));
	// no step marked: the last is the main one
	const std::vector<Step> unmarked {{.kind = Step::Kind::Move}, {.kind = Step::Kind::Move}, {.kind = Step::Kind::Action}};
	EXPECT_FALSE(creature_mind::SeenEnoughToTeach(unmarked, 0, false));
	EXPECT_FALSE(creature_mind::SeenEnoughToTeach(unmarked, 1, false));
	EXPECT_TRUE(creature_mind::SeenEnoughToTeach(unmarked, 2, false));
	// the marked step and every one after it
	const std::vector<Step> marked {
	    {.kind = Step::Kind::Move}, {.kind = Step::Kind::Action, .main = true}, {.kind = Step::Kind::Move}};
	EXPECT_FALSE(creature_mind::SeenEnoughToTeach(marked, 0, false));
	EXPECT_TRUE(creature_mind::SeenEnoughToTeach(marked, 1, false));
	EXPECT_TRUE(creature_mind::SeenEnoughToTeach(marked, 2, false));
	// marked twice: the last mark is the main step, as each new mark replaces the one before
	const std::vector<Step> twice {{.kind = Step::Kind::Action, .main = true},
	                               {.kind = Step::Kind::Move},
	                               {.kind = Step::Kind::Action, .main = true},
	                               {.kind = Step::Kind::Move}};
	EXPECT_FALSE(creature_mind::SeenEnoughToTeach(twice, 1, false));
	EXPECT_TRUE(creature_mind::SeenEnoughToTeach(twice, 2, false));
	// told, any step
	EXPECT_TRUE(creature_mind::SeenEnoughToTeach(marked, 0, true));
}

// As the original's builders name them: the rest is the main step of resting to get better, also after the walk home,
// and the second of the silly faces is that action's (docs/wiki/creature/mind.md, the seen mark)
TEST(CreatureIdleMind, TheRestsAndTheSillyFacesNameTheOriginalsMainSteps)
{
	const auto mainOf = [](const std::vector<creature_mind::Step>& agenda) {
		return std::ranges::find_if(agenda, [](const creature_mind::Step& s) { return s.main; }) - agenda.begin();
	};
	const auto rest = creature_mind::RestToGetBetter();
	ASSERT_EQ(rest.size(), 3u);
	EXPECT_EQ(mainOf(rest), 1);
	const auto recover = creature_mind::GoHomeToRecover({100.0f, 100.0f}, 10.0f);
	ASSERT_EQ(recover.size(), 4u);
	EXPECT_EQ(mainOf(recover), 2);
	// with the playful action drawn: walk, face, playful, three faces; the main is the second face
	const auto faces = creature_mind::PullSillyFaces(7, 10.0f, Always(1));
	ASSERT_EQ(faces.size(), 6u);
	EXPECT_EQ(mainOf(faces), 4);
}

// As the original's builder names it: the stroke of the villager held is the main step of making a breeder disciple,
// before the making and the put-down (docs/wiki/creature/mind.md, the seen mark)
TEST(CreatureIdleMind, MakingABreederDiscipleHasTheStrokeAsItsMainStep)
{
	const auto agenda = creature_town_help::MakeBreeder(7);
	ASSERT_EQ(agenda.size(), 4U);
	EXPECT_TRUE(agenda[1].main);
	EXPECT_FALSE(agenda[0].main);
	EXPECT_FALSE(agenda[2].main);
	EXPECT_FALSE(agenda[3].main);
}
