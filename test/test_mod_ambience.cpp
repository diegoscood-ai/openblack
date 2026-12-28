/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <array>
#include <initializer_list>
#include <optional>
#include <utility>

#include <gtest/gtest.h>

#include "ModAmbience.h"

using namespace openblack;
using audio::AtmosType;
using mod_ambience::Place;

namespace
{
std::array<float, audio::k_AtmosTypeCount> With(std::initializer_list<std::pair<AtmosType, float>> zones)
{
	std::array<float, audio::k_AtmosTypeCount> volumes {};
	for (const auto& [type, volume] : zones)
	{
		volumes.at(static_cast<size_t>(type)) = volume;
	}
	return volumes;
}
} // namespace

TEST(ModAmbience, EachPlaceIsAWord)
{
	EXPECT_EQ(mod_ambience::PlaceOf("crickets"), Place::Crickets);
	EXPECT_EQ(mod_ambience::PlaceOf("ambience"), Place::Ambience);
	EXPECT_EQ(mod_ambience::PlaceOf("wind"), std::nullopt);
}

TEST(ModAmbience, EachPlaceFollowsItsZonesAndTheTimeOfDay)
{
	const auto fields = With({{AtmosType::Countryside, 0.8f}});
	// the crickets in the countryside at night only, the meadow's by day only
	EXPECT_FLOAT_EQ(mod_ambience::TargetOf(Place::Crickets, fields, 2.0f), 0.8f);
	EXPECT_FLOAT_EQ(mod_ambience::TargetOf(Place::Crickets, fields, 0.0f), 0.0f);
	EXPECT_FLOAT_EQ(mod_ambience::TargetOf(Place::Meadow, fields, 0.0f), 0.8f);
	EXPECT_FLOAT_EQ(mod_ambience::TargetOf(Place::Meadow, fields, 2.0f), 0.0f);
	// the frogs by still fresh water, six tenths of it by day, all of it from dusk
	const auto pond = With({{AtmosType::StillFreshWater, 1.0f}});
	EXPECT_FLOAT_EQ(mod_ambience::TargetOf(Place::Frogs, pond, 0.0f), 0.6f);
	EXPECT_FLOAT_EQ(mod_ambience::TargetOf(Place::Frogs, pond, 1.5f), 1.0f);
	// the general ambiences in the forests (the jungle's zone) away from the coast, never in the countryside's towns and
	// fields
	EXPECT_FLOAT_EQ(mod_ambience::TargetOf(Place::Ambience, fields, 0.0f), 0.0f);
	EXPECT_FLOAT_EQ(mod_ambience::TargetOf(Place::Ambience, With({{AtmosType::Jungle, 1.0f}}), 0.0f), 1.0f);
	EXPECT_FLOAT_EQ(
	    mod_ambience::TargetOf(Place::Ambience, With({{AtmosType::Jungle, 1.0f}, {AtmosType::Coastal, 0.75f}}), 0.0f), 0.25f);
	EXPECT_FLOAT_EQ(mod_ambience::TargetOf(Place::Ambience, With({{AtmosType::Sea, 1.0f}}), 0.0f), 0.0f);
}

TEST(ModAmbience, AVolumeMovesAFortiethATurnAndTheAmbiencesOfAPlaceTakeTurns)
{
	EXPECT_FLOAT_EQ(mod_ambience::StepTowards(0.0f, 1.0f), 0.025f);
	EXPECT_FLOAT_EQ(mod_ambience::StepTowards(0.5f, 0.51f), 0.51f);
	EXPECT_FLOAT_EQ(mod_ambience::StepTowards(0.5f, 0.0f), 0.475f);
	EXPECT_EQ(mod_ambience::TurnOf(2, 10.0, 60.0), 0u);
	EXPECT_EQ(mod_ambience::TurnOf(2, 70.0, 60.0), 1u);
	EXPECT_EQ(mod_ambience::TurnOf(2, 130.0, 60.0), 0u);
	EXPECT_EQ(mod_ambience::TurnOf(0, 5.0, 60.0), 0u);
}
