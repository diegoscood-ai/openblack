/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The mods' grass's distance: all drawn up to the last fifth of the draw distance from the camera, smoothly fewer to
// none at it; a thing drawn only while the share is over its pick, growing in over a short span.
// docs/wiki/sdk/grass.md#distance

#include <gtest/gtest.h>

#include "Graphics/NatureDistance.h"

using namespace openblack::graphics::nature_distance;

// Up to 0.8 of the draw distance all are drawn; halfway across the last fifth half; none from it on
TEST(NatureDistance, EveryThingIsDrawnNearThenFewerToTheDrawDistanceAndNonePastIt)
{
	EXPECT_FLOAT_EQ(Share(0.0f, 160.0f), 1.0f);
	EXPECT_FLOAT_EQ(Share(128.0f, 160.0f), 1.0f);
	EXPECT_NEAR(Share(144.0f, 160.0f), 0.5f, 1e-6f);
	EXPECT_FLOAT_EQ(Share(160.0f, 160.0f), 0.0f);
	EXPECT_FLOAT_EQ(Share(900.0f, 160.0f), 0.0f);
	EXPECT_FLOAT_EQ(Share(200.0f, 250.0f), 1.0f);
}

TEST(NatureDistance, TheShareNeverRisesWithTheDistance)
{
	float last = Share(0.0f, 160.0f);
	for (float along = 0.0f; along <= 300.0f; along += 0.5f)
	{
		const float share = Share(along, 160.0f);
		EXPECT_LE(share, last) << along;
		last = share;
	}
}

TEST(NatureDistance, AThingGrowsInOverAShortSpanAboveItsPick)
{
	EXPECT_FLOAT_EQ(DrawnScale(0.3f, 0.2f), 0.0f);
	EXPECT_FLOAT_EQ(DrawnScale(0.3f, 0.3f), 0.0f);
	EXPECT_NEAR(DrawnScale(0.3f, 0.34f), 0.5f, 1e-4f);
	EXPECT_FLOAT_EQ(DrawnScale(0.3f, 0.38f), 1.0f);
	EXPECT_FLOAT_EQ(DrawnScale(0.0f, 1.0f), 1.0f);
}

// So it comes and goes at one place as the camera moves
TEST(NatureDistance, AThingIsDrawnFromTheCameraToOneDistanceAndNeverAgainPastIt)
{
	for (const float pick : {0.05f, 0.14f, 0.5f, 0.9f})
	{
		bool gone = false;
		for (float along = 0.0f; along <= 300.0f; along += 0.5f)
		{
			const bool drawn = DrawnScale(pick, Share(along, 160.0f)) > 0.0f;
			EXPECT_FALSE(gone && drawn) << pick << " at " << along;
			gone = gone || !drawn;
		}
		EXPECT_TRUE(gone) << pick;
	}
}
