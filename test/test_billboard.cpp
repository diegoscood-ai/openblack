/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The camera-facing modes of src/3D/Billboard.h against the original's formulas: the sprite (screen and horizontal),
// the bubble, the full particle sprite, UR_OrientSpriteWithVelocity and the yaw of the town centre's
// particle effects.

#include <cmath>
#include <cstdint>

#include <array>
#include <bit>
#include <numbers>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/matrix.hpp>
#include <gtest/gtest.h>

#include "3D/Billboard.h"
#include "ECS/Components/Sprite.h"

using namespace openblack::graphics;

namespace
{
constexpr float k_Epsilon = 1e-5f;

/// A camera at the origin looking down +z (lookAtLH): right +x, up +y, the view the identity
billboard::CameraFrame StraightFrame()
{
	billboard::CameraFrame frame;
	frame.nearZ = 1.0f;
	return frame;
}

void ExpectNear(const glm::vec3& a, const glm::vec3& b, float epsilon = k_Epsilon)
{
	EXPECT_NEAR(a.x, b.x, epsilon);
	EXPECT_NEAR(a.y, b.y, epsilon);
	EXPECT_NEAR(a.z, b.z, epsilon);
}
} // namespace

TEST(Billboard, screenQuadTurnsClockwiseAndSubtractsTheOrigin)
{
	const auto frame = StraightFrame();
	billboard::Sprite sprite;
	sprite.position = glm::vec3(0.0f, 0.0f, 10.0f);
	sprite.size = 1.0f;
	sprite.height = 2.0f;
	// no turn: v0 top left, v1 top right, v2 bottom right, v3 bottom left; y = +-h s
	auto quad = billboard::Screen(sprite, frame);
	ExpectNear(quad.corners[0], glm::vec3(-1.0f, 2.0f, 10.0f));
	ExpectNear(quad.corners[1], glm::vec3(1.0f, 2.0f, 10.0f));
	ExpectNear(quad.corners[2], glm::vec3(1.0f, -2.0f, 10.0f));
	ExpectNear(quad.corners[3], glm::vec3(-1.0f, -2.0f, 10.0f));
	// local x goes to (cos, -sin) on the screen; a quarter turn sends it down the screen
	sprite.angle = std::numbers::pi_v<float> * 0.5f;
	quad = billboard::Screen(sprite, frame);
	ExpectNear(quad.corners[1] - quad.corners[0], glm::vec3(0.0f, -2.0f, 0.0f));
	ExpectNear(quad.corners[0] - quad.corners[3], glm::vec3(4.0f, 0.0f, 0.0f)); // local y -> (sin, cos)
	// the fire's flames: oy = -2 size is subtracted, so the base is on the point
	sprite.angle = 0.0f;
	sprite.origin = glm::vec2(0.0f, -2.0f);
	quad = billboard::Screen(sprite, frame);
	EXPECT_NEAR(quad.corners[0].y, 4.0f, k_Epsilon);
	EXPECT_NEAR(quad.corners[3].y, 0.0f, k_Epsilon);
}

TEST(Billboard, screenQuadNearTestAndCells)
{
	const auto frame = StraightFrame();
	billboard::Sprite sprite;
	sprite.position = glm::vec3(0.0f, 0.0f, 1.0f); // at the near plane: not drawn
	EXPECT_FALSE(billboard::SpriteQuad(sprite, frame).has_value());
	sprite.position.z = 1.5f;
	ASSERT_TRUE(billboard::SpriteQuad(sprite, frame).has_value());
	// the horizontal sprite has no near test
	sprite.position.z = -5.0f;
	sprite.horizontal = true;
	EXPECT_TRUE(billboard::SpriteQuad(sprite, frame).has_value());
	// cell 9 of 8 per row: column 1, row 1
	const auto uv = billboard::CellUv(9, 8);
	EXPECT_FLOAT_EQ(uv[0].x, 0.125f);
	EXPECT_FLOAT_EQ(uv[0].y, 0.125f);
	EXPECT_FLOAT_EQ(uv[1].x, 0.25f);
	EXPECT_FLOAT_EQ(uv[2].y, 0.25f);
	EXPECT_FLOAT_EQ(uv[3].x, 0.125f);
	// only the low 6 bits are the cell
	EXPECT_FLOAT_EQ(billboard::CellUv(64 + 9, 8)[0].x, 0.125f);
}

TEST(Billboard, horizontalQuadIsRyOfTheAngle)
{
	billboard::Sprite sprite;
	sprite.position = glm::vec3(5.0f, 1.0f, 5.0f);
	sprite.size = 1.0f;
	sprite.height = 3.0f;
	sprite.horizontal = true;
	// a quarter turn: local x -> (0, 0, 1), local z -> (-1, 0, 0); v0 = (-s, -hs)
	sprite.angle = std::numbers::pi_v<float> * 0.5f;
	const auto quad = billboard::Horizontal(sprite);
	ExpectNear(quad.corners[0], glm::vec3(5.0f + 3.0f, 1.0f, 5.0f - 1.0f));
	ExpectNear(quad.corners[1], glm::vec3(5.0f + 3.0f, 1.0f, 5.0f + 1.0f));
	ExpectNear(quad.corners[2], glm::vec3(5.0f - 3.0f, 1.0f, 5.0f + 1.0f));
}

TEST(Billboard, spriteShaderModelIsTheScreenQuad)
{
	// vs_sprite: translation + u_invView (model (x, y, 0, 0)) on the plane -1..1, v = 0 at the top
	billboard::CameraFrame frame;
	frame.right = glm::normalize(glm::vec3(1.0f, 0.0f, 1.0f));
	frame.up = glm::vec3(0.0f, 1.0f, 0.0f);
	frame.forward = glm::cross(frame.right, frame.up) * -1.0f;
	billboard::Sprite sprite;
	sprite.position = glm::vec3(3.0f, 4.0f, 5.0f);
	sprite.size = 2.0f;
	sprite.angle = 0.7f;
	const auto quad = billboard::Screen(sprite, frame);
	const auto model = billboard::ScreenSpriteModel(sprite.position, glm::vec2(sprite.size), sprite.angle);
	const glm::mat3 invView(frame.right, frame.up, frame.forward);
	const auto corner = [&](float x, float y) {
		return glm::vec3(model[3]) + invView * glm::vec3(model * glm::vec4(x, y, 0.0f, 0.0f));
	};
	ExpectNear(corner(-1.0f, 1.0f), quad.corners[0], 1e-4f);
	ExpectNear(corner(1.0f, 1.0f), quad.corners[1], 1e-4f);
	ExpectNear(corner(1.0f, -1.0f), quad.corners[2], 1e-4f);
}

namespace
{
/// A screen sprite at the origin, seen by a camera whose world to camera matrix is the identity: its half width, its
/// stretch, its angle and its origin, and the original's four corners (x, y) on the screen plane, every float as its bits
struct TurnedCorners
{
	uint32_t size;
	uint32_t stretch;
	uint32_t angle;
	float originX;
	float originY;
	std::array<std::array<uint32_t, 2>, 4> corners;
};

/// The original's sprite draw run on each sprite, its corners read before the projection (from the exe oracle): a
/// square turned a quarter turn back, the bookmark's second picture at the pulse of 100 ms, a wide sprite turned a quarter
/// turn back, and no turn. The original's cosine and sine of the quarter turn back are -4.371139e-8 and -1 as floats
/// (0xB33BBD2E, 0xBF800000), the same bits as the float cosine and sine
constexpr std::array<TurnedCorners, 4> k_TurnedCorners {{
    {0x3F800000u,
     0x3F800000u,
     0xBFC90FDBu,
     0.0f,
     0.0f,
     {{{0xBF7FFFFFu, 0xBF800000u}, {0xBF800000u, 0x3F7FFFFFu}, {0x3F7FFFFFu, 0x3F800000u}, {0x3F800000u, 0xBF7FFFFFu}}}},
    {0x3F0D2BCDu,
     0x3F82EAD1u,
     0xBFC90FDBu,
     0.0f,
     0.0f,
     {{{0xBF106377u, 0xBF0D2BCDu}, {0xBF106377u, 0x3F0D2BCDu}, {0x3F106377u, 0x3F0D2BCDu}, {0x3F106377u, 0xBF0D2BCDu}}}},
    {0x40000000u,
     0x3F000000u,
     0xBFC90FDBu,
     0.0f,
     0.0f,
     {{{0xBF7FFFFFu, 0xC0000000u}, {0xBF800001u, 0x40000000u}, {0x3F7FFFFFu, 0x40000000u}, {0x3F800001u, 0xC0000000u}}}},
    {0x40000000u,
     0x3F000000u,
     0x00000000u,
     0.0f,
     0.0f,
     {{{0xC0000000u, 0x3F800000u}, {0x40000000u, 0x3F800000u}, {0x40000000u, 0xBF800000u}, {0xC0000000u, 0xBF800000u}}}},
}};
} // namespace

// The corners are scaled first, the origin taken off, and then turned about the sprite's position, as the original's
TEST(Billboard, screenQuadTurnsAsTheOriginalsCorners)
{
	// the quarter turn back's cosine and sine, bit for bit the original's
	const float quarterBack = std::bit_cast<float>(0xBFC90FDBu);
	EXPECT_EQ(std::bit_cast<uint32_t>(std::cos(quarterBack)), 0xB33BBD2Eu);
	EXPECT_EQ(std::bit_cast<uint32_t>(std::sin(quarterBack)), 0xBF800000u);
	const billboard::CameraFrame frame {};
	for (const auto& c : k_TurnedCorners)
	{
		billboard::Sprite sprite;
		sprite.size = std::bit_cast<float>(c.size);
		sprite.height = std::bit_cast<float>(c.stretch);
		sprite.angle = std::bit_cast<float>(c.angle);
		sprite.origin = glm::vec2(c.originX, c.originY);
		const auto quad = billboard::Screen(sprite, frame);
		for (size_t i = 0; i < quad.corners.size(); ++i)
		{
			EXPECT_EQ(std::bit_cast<uint32_t>(quad.corners[i].x), c.corners[i][0]) << std::hex << c.size << " corner " << i;
			EXPECT_EQ(std::bit_cast<uint32_t>(quad.corners[i].y), c.corners[i][1]) << std::hex << c.size << " corner " << i;
		}
	}
}

// A sprite turned a quarter turn back shows its width as its height, on the GPU as on the CPU
TEST(Billboard, spriteShaderModelSwapsTheSidesOfAQuarterTurn)
{
	billboard::CameraFrame frame;
	frame.right = glm::normalize(glm::vec3(1.0f, 0.0f, 1.0f));
	frame.up = glm::vec3(0.0f, 1.0f, 0.0f);
	frame.forward = glm::cross(frame.right, frame.up) * -1.0f;
	billboard::Sprite sprite;
	sprite.position = glm::vec3(3.0f, 4.0f, 5.0f);
	sprite.size = 2.0f;
	sprite.height = 0.25f;
	sprite.angle = -std::numbers::pi_v<float> * 0.5f;
	const auto quad = billboard::Screen(sprite, frame);
	const auto model =
	    billboard::ScreenSpriteModel(sprite.position, glm::vec2(sprite.size, sprite.size * sprite.height), sprite.angle);
	const glm::mat3 invView(frame.right, frame.up, frame.forward);
	const auto corner = [&](float x, float y) {
		return glm::vec3(model[3]) + invView * glm::vec3(model * glm::vec4(x, y, 0.0f, 0.0f));
	};
	ExpectNear(corner(-1.0f, 1.0f), quad.corners[0], 1e-4f);
	ExpectNear(corner(1.0f, 1.0f), quad.corners[1], 1e-4f);
	ExpectNear(corner(1.0f, -1.0f), quad.corners[2], 1e-4f);
	// the half width 2 runs up the screen and the half height 0.5 across it
	ExpectNear(quad.corners[1] - quad.corners[0], glm::vec3(0.0f, 4.0f, 0.0f), 1e-4f);
	ExpectNear(quad.corners[2] - quad.corners[1], frame.right * 1.0f, 1e-4f);
}

// Every sprite the game makes is drawn unturned unless it sets its angle
TEST(Billboard, aSpriteComponentIsUnturned)
{
	EXPECT_EQ(std::bit_cast<uint32_t>(openblack::ecs::components::Sprite {}.angle), 0u);
}

TEST(Billboard, bubbleLooksAtTheEye)
{
	// local +Y (= -D) towards the eye, about the box centre
	const glm::vec3 position(10.0f, 0.0f, 0.0f);
	const glm::vec3 centre(0.0f, 1.0f, 0.0f);
	const glm::vec3 eye(10.0f, 1.0f, -20.0f);
	auto look = billboard::LookAtCentre(position, glm::mat3(1.0f), centre, 1.0f, eye);
	ExpectNear(look.axes[1], glm::vec3(0.0f, 0.0f, -1.0f));
	ExpectNear(look.axes[2], glm::vec3(0.0f, 1.0f, 0.0f));
	// the centre stays where it is
	ExpectNear(look.axes * centre + position + look.offset, position + centre);
	// straight above: x is pushed to -1e-4, so the bubble still has a frame
	look = billboard::LookAtCentre(position, glm::mat3(1.0f), centre, 1.0f, position + centre + glm::vec3(0.0f, 30.0f, 0.0f));
	EXPECT_NEAR(look.axes[1].y, 1.0f, 1e-4f);
	EXPECT_NEAR(glm::length(look.axes[2]), 1.0f, 1e-4f);
}

TEST(Billboard, untouchedBubblePivotsOnItsUnturnedCentre)
{
	// an orb lying where it was made is drawn with the identity x its scale: the pivot is position + scale x c, to the
	// bit, as before the drawn rotation was taken into account
	const glm::vec3 position(12.5f, 3.25f, -7.0f);
	const glm::vec3 centre(0.125f, 1.5f, -0.25f);
	const glm::vec3 eye(40.0f, 30.0f, -60.0f);
	constexpr float k_Scale = 1.5f;
	const auto look = billboard::LookAtCentre(position, glm::mat3(k_Scale), centre, k_Scale, eye);
	const glm::vec3 scaled = k_Scale * centre;
	const glm::vec3 offset = scaled - look.axes * scaled;
	EXPECT_EQ(look.offset.x, offset.x);
	EXPECT_EQ(look.offset.y, offset.y);
	EXPECT_EQ(look.offset.z, offset.z);
	ExpectNear(glm::normalize(-look.axes[1]), glm::normalize(position + scaled - eye));
}

TEST(Billboard, thrownBubbleStaysRoundItsSeed)
{
	// a thrown orb tumbles: drawn with a turned matrix, its bubble is centred where that matrix puts the box centre,
	// which is where the seed inside is drawn, and not at position + scale x c, which circles the seed as it turns
	const glm::vec3 position(10.0f, 4.0f, 2.0f);
	const glm::vec3 centre(0.0f, 1.0f, 0.0f);
	const glm::vec3 eye(10.0f, 5.0f, -20.0f);
	constexpr float k_Scale = 2.0f;
	for (const float angle : {0.5f, 1.5f, 3.0f, 4.5f})
	{
		// the orb turned about z, as it tumbles in flight
		const float c = std::cos(angle);
		const float s = std::sin(angle);
		const glm::mat3 turn(glm::vec3(c, s, 0.0f), glm::vec3(-s, c, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f));
		const glm::mat3 drawnAxes = turn * glm::mat3(k_Scale);
		const auto look = billboard::LookAtCentre(position, drawnAxes, centre, k_Scale, eye);
		const glm::vec3 seed = position + drawnAxes * centre;
		const glm::vec3 bubbleCentre = look.axes * (k_Scale * centre) + position + look.offset;
		ExpectNear(bubbleCentre, seed, 1e-4f);
		// it looks at the eye from there
		ExpectNear(glm::normalize(-look.axes[1]), glm::normalize(seed - eye), 1e-4f);
		// the unturned pivot is off the seed by the turn
		EXPECT_GT(glm::length(position + k_Scale * centre - seed), 0.5f);
	}
}

TEST(Billboard, particleSpriteModesAndAngles)
{
	// the full sprite: +Y towards the eye, Z horizontal, x the scale
	const glm::vec3 p(0.0f);
	const glm::vec3 eye(3.0f, 4.0f, 0.0f);
	const auto axes = billboard::FullSprite(p, eye, 2.0f);
	ExpectNear(glm::normalize(axes[1]), glm::normalize(eye - p));
	EXPECT_NEAR(axes[2].y, 0.0f, k_Epsilon);
	EXPECT_NEAR(glm::length(axes[0]), 2.0f, 1e-4f);
	// the town centre's effects: local +Z points from the eye to the object in XZ
	const auto yaw = billboard::YawToEye(glm::vec3(0.0f), glm::vec3(0.0f, 5.0f, -10.0f));
	ExpectNear(yaw[2], glm::vec3(0.0f, 0.0f, 1.0f));
	// UR_OrientSpriteWithVelocity: a velocity up the screen gives angle 0 (the sprite's +y along it), to the right pi/2
	const glm::vec3 right(1.0f, 0.0f, 0.0f);
	const glm::vec3 up(0.0f, 1.0f, 0.0f);
	EXPECT_NEAR(billboard::ScreenVelocity(up, right, up), 0.0f, k_Epsilon);
	const float angle = billboard::ScreenVelocity(right, right, up);
	EXPECT_NEAR(angle, std::numbers::pi_v<float> * 0.5f, k_Epsilon);
	billboard::Sprite sprite;
	sprite.position = glm::vec3(0.0f, 0.0f, 10.0f);
	sprite.angle = angle;
	const auto quad = billboard::Screen(sprite, StraightFrame());
	ExpectNear(quad.corners[0] - quad.corners[3], glm::vec3(2.0f, 0.0f, 0.0f)); // local +y along the velocity
}

TEST(Billboard, mistShrinksWithoutClamp)
{
	// size / (1 + (k - 1)(1 - |d.y| / |d|)), also under 1 m from the eye
	EXPECT_NEAR(billboard::MistShrunkSize(1.0f, 3.0f, glm::vec3(0.0f, 0.3f, 0.4f)), 1.0f / 1.8f, k_Epsilon);
	EXPECT_NEAR(billboard::MistShrunkSize(2.0f, 3.0f, glm::vec3(0.0f, 0.0f, 50.0f)), 2.0f / 3.0f, k_Epsilon);
	EXPECT_NEAR(billboard::MistShrunkSize(2.0f, 3.0f, glm::vec3(0.0f, -50.0f, 0.0f)), 2.0f, k_Epsilon);
	// d = 0: the engine's inverse square root of 0 is finite (0x5F87C000), so the up part is 0 and the size is size / k,
	// as the original's
	EXPECT_EQ(std::bit_cast<uint32_t>(billboard::MistShrunkSize(2.0f, 3.0f, glm::vec3(0.0f))), 0x3F2AAAABu);
}

TEST(Billboard, ribbonSideAndHalfWidth)
{
	// side = (eye - joint) x segment, normalised; the vertices are joint +- side x scale
	// (the joint's PSR scale)
	const auto side = billboard::RibbonSide(glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, 10.0f));
	ASSERT_TRUE(side.has_value());
	EXPECT_NEAR(glm::distance(*side, glm::cross(glm::vec3(0.0f, 0.0f, 10.0f), glm::vec3(1.0f, 0.0f, 0.0f)) / 10.0f), 0.0f,
	            k_Epsilon);
	EXPECT_EQ(billboard::RibbonHalfWidth(2.5f), 2.5f);
}

TEST(Billboard, aMistAlwaysFacesTheCamera)
{
	// A camera looking along +x: screen right is -z, up is +y
	const auto view = glm::lookAtLH(glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	const auto axes = billboard::MistAxes(glm::inverse(view));
	// local x the screen's right, local y (the dome's axis) back at the camera, local z the screen's up
	ExpectNear(axes[0], glm::vec3(0.0f, 0.0f, -1.0f));
	ExpectNear(axes[1], glm::vec3(-1.0f, 0.0f, 0.0f));
	ExpectNear(axes[2], glm::vec3(0.0f, 1.0f, 0.0f));
	// for any camera: right, minus forward and up, the dome's axis along the line of sight
	const auto turned =
	    glm::lookAtLH(glm::vec3(10.0f, 40.0f, -20.0f), glm::vec3(300.0f, -15.0f, 120.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	const auto inverse = glm::inverse(turned);
	const auto turnedAxes = billboard::MistAxes(inverse);
	ExpectNear(turnedAxes[0], glm::vec3(inverse[0]));
	ExpectNear(turnedAxes[1], -glm::vec3(inverse[2]));
	ExpectNear(turnedAxes[2], glm::vec3(inverse[1]));
	const auto lineOfSight = glm::normalize(glm::vec3(300.0f, -15.0f, 120.0f) - glm::vec3(10.0f, 40.0f, -20.0f));
	ExpectNear(turnedAxes[1], -lineOfSight);
}
