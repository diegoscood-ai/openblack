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

#include <array>
#include <bit>
#include <limits>
#include <memory>

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

#include "3D/Billboard.h"
#include "Camera/Camera.h"
#include "Camera/FieldOfView.h"
#include "Camera/NearClipping.h"

using openblack::Camera;

namespace
{

/// A point straight ahead of the camera at a depth along its view, in the view's space, which looks down positive z
glm::vec4 Clip(const Camera& camera, float depth)
{
	return camera.GetProjectionMatrix(Camera::Projection::ReversedZ) * glm::vec4(0.0f, 0.0f, depth, 1.0f);
}

/// Inside the depth range the renderer keeps: 0 to w
bool KeptByDepth(const glm::vec4& clip)
{
	return clip.z >= 0.0f && clip.z <= clip.w;
}

std::unique_ptr<Camera> MakeCamera(float nearClip, float farClip)
{
	auto camera = std::make_unique<Camera>();
	camera->SetProjectionMatrixPerspective(70.0f, 16.0f / 9.0f, nearClip, farClip);
	return camera;
}

} // namespace

// The game clips what is drawn at the camera's near plane and nowhere nearer to the camera
TEST(CameraProjection, ClipsAtTheNearPlane)
{
	for (const float nearClip : {0.1f, 0.3f, 1.0f, 3.5f})
	{
		const auto camera = MakeCamera(nearClip, 30000.0f);
		EXPECT_FALSE(KeptByDepth(Clip(*camera, nearClip * 0.99f))) << nearClip;
		EXPECT_TRUE(KeptByDepth(Clip(*camera, nearClip * 1.01f))) << nearClip;
		EXPECT_TRUE(KeptByDepth(Clip(*camera, nearClip * 1.9f))) << nearClip;
	}
}

// Depth is reversed: the near plane at 1 and the far plane at 0, nearer things deeper
TEST(CameraProjection, ReversedDepthRunsFromNearToFar)
{
	const auto camera = MakeCamera(3.5f, 30000.0f);
	const auto atNear = Clip(*camera, 3.5f);
	const auto atFar = Clip(*camera, 30000.0f);
	EXPECT_NEAR(atNear.z / atNear.w, 1.0f, 1e-5f);
	EXPECT_NEAR(atFar.z / atFar.w, 0.0f, 1e-5f);
	const auto closer = Clip(*camera, 6.0f);
	const auto further = Clip(*camera, 9.0f);
	EXPECT_GT(closer.z / closer.w, further.z / further.w);
}

// A projection handed over whole is reversed the same way
TEST(CameraProjection, AGivenProjectionClipsAtItsNearPlane)
{
	const auto source = MakeCamera(3.5f, 30000.0f);
	Camera camera;
	camera.SetProjectionMatrix(source->GetProjectionMatrix(Camera::Projection::Normal));
	EXPECT_FALSE(KeptByDepth(Clip(camera, 3.4f)));
	EXPECT_TRUE(KeptByDepth(Clip(camera, 3.6f)));
}

// A drawn camera frame as the region test's view: its eye and near plane, the screen and the half field of view's
// tangent, so a mist or a cloud is tested on the camera it is drawn with (an icon's own frame among them)
TEST(CameraProjection, AFramesViewTakesItsEyeNearPlaneScreenAndFieldOfView)
{
	openblack::graphics::billboard::CameraFrame frame;
	frame.eye = {10.0f, 20.0f, 30.0f};
	frame.nearZ = 2.5f;
	const auto view = openblack::field_of_view::ViewOf(frame, 1.2f, {1024, 768});
	EXPECT_EQ(view.eye, frame.eye);
	EXPECT_FLOAT_EQ(view.nearW, 2.5f);
	EXPECT_EQ(view.screen, glm::ivec2(1024, 768));
	EXPECT_EQ(view.meterWidth, openblack::field_of_view::MeterWidth(1.2f, 2.5f));
}

// A drawn frame's near plane is the one the camera was last given, bit for bit, as the game draws with the one it sets
// every frame: the projection is made with no far plane, so reading the near back from it loses nothing
TEST(CameraProjection, AFramesNearPlaneIsTheOneTheCameraWasGiven)
{
	for (const float height : {-1.0f, 0.0f, 0.37f, 1.0f, 2.9f, 7.25f, 13.6f, 19.99f, 20.0f, 64.0f})
	{
		for (const bool close : {false, true})
		{
			const float nearClip = openblack::near_clipping::NearPlane(height, close);
			const auto camera = MakeCamera(nearClip, std::numeric_limits<float>::infinity());
			const float drawn = openblack::graphics::billboard::CameraFrame::From(*camera).nearZ;
			EXPECT_EQ(std::bit_cast<uint32_t>(drawn), std::bit_cast<uint32_t>(nearClip)) << height;
		}
	}
}

// The near plane's half width as the game's cameras work it out: the tangent of half the field of view left unrounded
// times the near plane, rounded once. The original's own (tools/oracle on CameraModePath::SetUpNearClipping, its near
// plane 0.1, 0.2 and 2.5): each case one where rounding the tangent to a float first gives another float
TEST(CameraProjection, TheMeterWidthIsTheUnroundedTangentTimesTheNearPlaneRoundedOnce)
{
	constexpr std::array<std::array<uint32_t, 3>, 40> k_Cases {{
	    {0x4014EA26, 0x3DCCCCCD, 0x3E6D498E}, {0x3FE24A78, 0x3DCCCCCD, 0x3DF9BDAB}, {0x4002DB16, 0x3DCCCCCD, 0x3E279678},
	    {0x402657C2, 0x3DCCCCCD, 0x3EB81BC2}, {0x3F3B5E99, 0x3DCCCCCD, 0x3D1CF756}, {0x3FD1980D, 0x3DCCCCCD, 0x3DDAED64},
	    {0x3F65E57C, 0x3DCCCCCD, 0x3D455CDC}, {0x400F9AC4, 0x3DCCCCCD, 0x3E5496AE}, {0x3FD9B640, 0x3DCCCCCD, 0x3DE95611},
	    {0x3F8D1070, 0x3DCCCCCD, 0x3D7BB5BC}, {0x3EC58BAF, 0x3DCCCCCD, 0x3CA006D4}, {0x3F59C986, 0x3DCCCCCD, 0x3D398EFC},
	    {0x3F583010, 0x3DCCCCCD, 0x3D3804BE}, {0x3FFE72B2, 0x3DCCCCCD, 0x3E1D5F35}, {0x40174DCE, 0x3DCCCCCD, 0x3E7A03B6},
	    {0x3FCB01E2, 0x3E4CCCCD, 0x3E4FEFC4}, {0x3F9BC811, 0x3E4CCCCD, 0x3E0EB038}, {0x3F85E1C7, 0x3E4CCCCD, 0x3DEC2493},
	    {0x3F72BB89, 0x3E4CCCCD, 0x3DD22C59}, {0x3F65211E, 0x3E4CCCCD, 0x3DC49B6E}, {0x3F13B9FB, 0x3E4CCCCD, 0x3D7325B9},
	    {0x3E97F82C, 0x3E4CCCCD, 0x3CF4F3BB}, {0x40107760, 0x3E4CCCCD, 0x3ED84D21}, {0x4014332F, 0x3E4CCCCD, 0x3EE9B11C},
	    {0x3F7BDE05, 0x3E4CCCCD, 0x3DDB7DC9}, {0x3F7F3B93, 0x3E4CCCCD, 0x3DDEF819}, {0x3F29D0FF, 0x3E4CCCCD, 0x3D8D106A},
	    {0x3F9892F4, 0x3E4CCCCD, 0x3E0AE8DA}, {0x400B8597, 0x3E4CCCCD, 0x3EC4512C}, {0x3FDDCAA3, 0x40200000, 0x403C432B},
	    {0x3FC5689A, 0x40200000, 0x401B7F4E}, {0x3F85A78D, 0x40200000, 0x3FB81BA6}, {0x3F204BEF, 0x40200000, 0x3F4F2F4B},
	    {0x3FCED7C2, 0x40200000, 0x402764F2}, {0x40183753, 0x40200000, 0x40C75CE3}, {0x3E97F82C, 0x40200000, 0x3EBF5E6A},
	    {0x4017E703, 0x40200000, 0x40C5F529}, {0x3FD461AF, 0x40200000, 0x402ED073}, {0x3FFE4249, 0x40200000, 0x40757F28},
	    {0x3FDA5F62, 0x40200000, 0x40373EE2},
	}};
	for (const auto& [fov, nearW, meterWidth] : k_Cases)
	{
		EXPECT_EQ(std::bit_cast<uint32_t>(
		              openblack::field_of_view::MeterWidth(std::bit_cast<float>(fov), std::bit_cast<float>(nearW))),
		          meterWidth)
		    << std::hex << fov << " " << nearW;
	}
}
