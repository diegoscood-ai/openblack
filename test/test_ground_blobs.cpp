/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <gtest/gtest.h>

#include "Graphics/GroundBlobs.h"

using namespace openblack::graphics;

namespace
{
void ExpectNear(const glm::vec3& a, const glm::vec3& b)
{
	EXPECT_NEAR(a.x, b.x, 1e-5f);
	EXPECT_NEAR(a.y, b.y, 1e-5f);
	EXPECT_NEAR(a.z, b.z, 1e-5f);
}
} // namespace

TEST(GroundBlobs, FallsAlongTheDiagonalOnFlatLand)
{
	ExpectNear(ground_blobs::Fall({0.0f, 1.0f, 0.0f}, 1.0f), {1.41421356f, 0.0f, 1.41421356f});
	ExpectNear(ground_blobs::Fall({0.0f, 1.0f, 0.0f}, 2.0f), {2.82842712f, 0.0f, 2.82842712f});
}

TEST(GroundBlobs, FallLiesOnASlope)
{
	// On land tilted towards x, the fall loses the part of it into the land
	const glm::vec3 normal {0.6f, 0.8f, 0.0f};
	const auto fall = ground_blobs::Fall(normal, 1.0f);
	EXPECT_NEAR(glm::dot(fall, normal), 0.0f, 1e-5f);
}

TEST(GroundBlobs, QuadStartsBehindTheFootAndCrossesIt)
{
	const auto quad = ground_blobs::MakeQuad({10.0f, 5.0f, 20.0f}, {1.0f, 0.0f, 1.0f});
	const float a = 0.14142136f;
	ExpectNear(quad.corners[0], {10.0f - 0.02f + a, 5.0f, 20.0f - 0.02f - a});
	ExpectNear(quad.corners[1], {10.0f - 0.02f - a, 5.0f, 20.0f - 0.02f + a});
	ExpectNear(quad.corners[2], {11.0f - a, 5.0f, 21.0f + a});
	ExpectNear(quad.corners[3], {11.0f + a, 5.0f, 21.0f - a});
}

TEST(GroundBlobs, FeetLeanTowardsEachOther)
{
	const glm::vec3 first {0.0f, 0.0f, 0.0f};
	const glm::vec3 second {1.0f, 0.0f, 0.0f};
	const glm::vec3 fall {0.0f, 0.0f, 2.0f};
	const auto feet = ground_blobs::Feet(first, second, fall);
	// Each far end is the foot plus its fall, leaning half the way to the other foot
	ExpectNear((feet[0].corners[2] + feet[0].corners[3]) * 0.5f, first + fall + glm::vec3(0.5f, 0.0f, 0.0f));
	ExpectNear((feet[1].corners[2] + feet[1].corners[3]) * 0.5f, second + fall - glm::vec3(0.5f, 0.0f, 0.0f));
}

TEST(GroundBlobs, FeetComeFromThePoseItIsDrawnIn)
{
	const std::vector<glm::mat4> rest(3, glm::mat4(1.0f));
	const std::vector<glm::mat4> posed(3, glm::translate(glm::mat4(1.0f), glm::vec3(0.5f, 0.0f, 0.0f)));
	const auto bones = ground_blobs::FootBones(posed, rest);
	ASSERT_EQ(bones.size(), 3u);
	EXPECT_EQ(bones.data(), posed.data());
}

TEST(GroundBlobs, FeetComeFromTheRestingBonesWithoutAPose)
{
	const std::vector<glm::mat4> rest(3, glm::mat4(1.0f));
	EXPECT_EQ(ground_blobs::FootBones({}, rest).data(), rest.data());
	// A pose for another model is no pose for this one
	const std::vector<glm::mat4> other(2, glm::mat4(1.0f));
	EXPECT_EQ(ground_blobs::FootBones(other, rest).data(), rest.data());
}

TEST(GroundBlobs, AFarVillagersBlobIsOneWideQuadTwiceOverOnFlatLand)
{
	const glm::vec3 foot {10.0f, 5.5f, 20.0f};
	const auto far = ground_blobs::Far(foot, 1.0f);
	const float a = 0.14142136f * ground_blobs::k_FarWidening;
	const auto fall = ground_blobs::Fall({0.0f, 1.0f, 0.0f}, 1.0f);
	ExpectNear(far[0].corners[0], foot - 0.02f * fall + glm::vec3(a, 0.0f, -a));
	ExpectNear(far[0].corners[1], foot - 0.02f * fall + glm::vec3(-a, 0.0f, a));
	ExpectNear(far[0].corners[2], foot + fall + glm::vec3(-a, 0.0f, a));
	ExpectNear(far[0].corners[3], foot + fall + glm::vec3(a, 0.0f, -a));
	for (size_t i = 0; i < 4; ++i)
	{
		ExpectNear(far[1].corners.at(i), far[0].corners.at(i));
	}
}

TEST(GroundBlobs, TheFarSmudgeIsTheOriginalsSprite)
{
	// the original's sprite: 0.3 wide a side, three times as tall, 0.8 up a scale, black at 150 of 255, its blob 0.5 up
	// and three times as wide
	EXPECT_FLOAT_EQ(ground_blobs::k_SmudgeHalfWidth, 0.3f);
	EXPECT_FLOAT_EQ(ground_blobs::k_SmudgeTallness, 3.0f);
	EXPECT_FLOAT_EQ(ground_blobs::k_SmudgeRise, 0.8f);
	EXPECT_EQ(ground_blobs::k_SmudgeAlpha, 150);
	EXPECT_FLOAT_EQ(ground_blobs::k_FarLift, 0.5f);
	EXPECT_FLOAT_EQ(ground_blobs::k_FarWidening, 3.0f);
}
