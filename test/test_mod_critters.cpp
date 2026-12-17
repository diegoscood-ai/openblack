/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ModCritters.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack;

TEST(ModCritters, AKindIsMadeFromItsModsThousandths)
{
	std::string error;
	const auto bees = mod_critters::MakeKind("critters", "moving_bees", "assets/Moving_Bees", "bees", "", 40, 100, 250, 300,
	                                         k_ModSdkCritterDay, "swarms", error);
	ASSERT_TRUE(bees.has_value()) << error;
	EXPECT_EQ(bees->kind, mod_critters::Kind::Bees);
	EXPECT_EQ(bees->when, mod_critters::When::Day);
	EXPECT_FLOAT_EQ(bees->density, 40.0f);
	EXPECT_FLOAT_EQ(bees->sizeLeast, 0.1f);
	EXPECT_FLOAT_EQ(bees->sizeMost, 0.25f);
	EXPECT_FLOAT_EQ(bees->loop, 0.3f);
	EXPECT_EQ(bees->group, "swarms");
	const auto firefly = mod_critters::MakeKind("critters", "blue", "assets/Moving_Firefly_Blue", "firefly", "blue", 0, 400,
	                                            400, 1000, k_ModSdkCritterNight, "", error);
	ASSERT_TRUE(firefly.has_value()) << error;
	EXPECT_EQ(firefly->when, mod_critters::When::Night);
	EXPECT_EQ(firefly->colour, "blue");
	// a kind or a time the game does not know, and no size
	EXPECT_FALSE(
	    mod_critters::MakeKind("critters", "x", "assets/X", "spiders", "", 1, 100, 100, 1000, 1, "", error).has_value());
	EXPECT_EQ(error, "critters:x: no critter is a spiders");
	EXPECT_FALSE(mod_critters::MakeKind("critters", "x", "assets/X", "ants", "", 1, 100, 100, 1000, 7, "", error).has_value());
	EXPECT_FALSE(mod_critters::MakeKind("critters", "x", "assets/X", "ants", "", 1, 0, 100, 1000, 1, "", error).has_value());
}

TEST(ModCritters, AnAnimationsFrameFollowsItsDelaysLooped)
{
	const std::vector<uint32_t> delays {40, 80};
	EXPECT_EQ(mod_critters::FrameAt(delays, 0.0f), 0u);
	EXPECT_EQ(mod_critters::FrameAt(delays, 0.039f), 0u);
	EXPECT_EQ(mod_critters::FrameAt(delays, 0.04f), 1u);
	EXPECT_EQ(mod_critters::FrameAt(delays, 0.119f), 1u);
	EXPECT_EQ(mod_critters::FrameAt(delays, 0.12f), 0u);
	EXPECT_EQ(mod_critters::FrameAt(delays, 1.0f), 1u); // 1000 ms: 40 into the ninth loop
	EXPECT_EQ(mod_critters::FrameAt({}, 3.0f), 0u);
	EXPECT_EQ(mod_critters::FrameAt(delays, -1.0f), 0u);
}

TEST(ModCritters, AFramesBoxIsItsCellOfTheAtlas)
{
	const mod_critters::Frames frames {.frameWidth = 128, .frameHeight = 128, .columns = 8, .rows = 8};
	const auto box = mod_critters::BoxOf(frames, 9);
	EXPECT_FLOAT_EQ(box.u, 0.125f);
	EXPECT_FLOAT_EQ(box.v, 0.125f);
	EXPECT_FLOAT_EQ(box.width, 0.125f);
	EXPECT_FLOAT_EQ(box.height, 0.125f);
	const auto last = mod_critters::BoxOf(frames, 63);
	EXPECT_FLOAT_EQ(last.u, 0.875f);
	EXPECT_FLOAT_EQ(last.v, 0.875f);
}

// A top view draws the flap foreshortened: each frame's wings' angle is acos of its seen width over the widest's
TEST(ModCritters, EachFramesWingAngleIsReadFromItsSeenWidth)
{
	// three frames of 4 by 1 side by side: seen widths 4, 2 and 0
	mod_critters::Frames frames {.frameWidth = 4, .frameHeight = 1, .columns = 3, .rows = 1, .delays = {50, 20, 50}};
	std::vector<uint8_t> rgba(12 * 4, 0);
	for (const int x : {0, 1, 2, 3, 5, 6})
	{
		rgba[(static_cast<size_t>(x) * 4) + 3] = 255;
	}
	const auto widths = mod_critters::SeenWidthsOf(frames, rgba, 12, 1);
	EXPECT_EQ(widths, (std::vector<uint32_t> {4, 2, 0}));
	mod_critters::ReadWings(frames, widths);
	EXPECT_EQ(frames.widest, 0u);
	ASSERT_EQ(frames.wingAngles.size(), 3u);
	EXPECT_FLOAT_EQ(frames.wingAngles[0], 0.0f);
	EXPECT_NEAR(frames.wingAngles[1], 1.0471976f, 1.0e-5f);
	EXPECT_NEAR(frames.wingAngles[2], 1.5707964f, 1.0e-5f);
}

// A firefly's glowing abdomen is a body between its wings: the narrowest frame's core, the wings' angle from the
// widths less it
TEST(ModCritters, AWideBodyStaysFlatAndTheWingsAngleIsReadBesideIt)
{
	// two frames of 6 by 2: the first seen across all 6 columns, the second only its middle 2 (its body), and one more
	// pixel on a column beside them
	mod_critters::Frames frames {.frameWidth = 6, .frameHeight = 2, .columns = 2, .rows = 1, .delays = {20, 20}};
	std::vector<uint8_t> rgba(12 * 2 * 4, 0);
	const auto see = [&rgba](int x, int y) { rgba[((static_cast<size_t>(y) * 12) + x) * 4 + 3] = 255; };
	for (int x = 0; x < 6; ++x)
	{
		see(x, 0);
		see(x, 1);
	}
	for (const int x : {8, 9})
	{
		see(x, 0);
		see(x, 1);
	}
	see(10, 0);
	const auto widths = mod_critters::SeenWidthsOf(frames, rgba, 12, 2);
	EXPECT_EQ(widths, (std::vector<uint32_t> {6, 3}));
	const auto body = mod_critters::BodyWidthOf(frames, rgba, 12, 2, widths);
	EXPECT_EQ(body, 3u);
	mod_critters::ReadWings(frames, widths, body);
	EXPECT_EQ(frames.bodyWidth, 3u);
	EXPECT_FLOAT_EQ(frames.wingAngles[0], 0.0f);
	EXPECT_NEAR(frames.wingAngles[1], 1.5707964f, 1.0e-5f);
}

// A kind's words and movement as its mod gave them are set on it; none given leaves its own
TEST(ModCritters, AKindTakesItsModsWordsAndMovement)
{
	mod_critters::CritterKind kind;
	ApplyMovement(kind, ModSdkCritterMovement {.biomes = 0b11U,
	                                           .grounds = 0b1U,
	                                           .routine = k_ModSdkRoutineHover,
	                                           .speedLeast = 1500,
	                                           .speedMost = 2500,
	                                           .loop = 400,
	                                           .restLeast = 2000,
	                                           .restMost = 6000,
	                                           .reach = 15000,
	                                           .flee = 3000,
	                                           .sideways = 0});
	EXPECT_TRUE(kind.ByWords());
	EXPECT_TRUE(kind.wordBiomes.test(1));
	EXPECT_EQ(kind.movement.routine, mod_critters::Routine::Hover);
	EXPECT_FLOAT_EQ(*kind.movement.speedLeast, 1.5f);
	EXPECT_FLOAT_EQ(*kind.movement.loop, 0.4f);
	EXPECT_FLOAT_EQ(*kind.movement.restMost, 6.0f);
	EXPECT_FLOAT_EQ(*kind.movement.reach, 15.0f);
	EXPECT_EQ(kind.movement.sideways, false);
	mod_critters::CritterKind own;
	ApplyMovement(own, ModSdkCritterMovement {});
	EXPECT_FALSE(own.ByWords());
	EXPECT_EQ(own.movement.routine, mod_critters::Routine::Own);
	EXPECT_FALSE(own.movement.speedLeast.has_value());
	EXPECT_FALSE(own.movement.sideways.has_value());
}
