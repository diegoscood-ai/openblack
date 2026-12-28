/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ScreenPoint.h"

#include <cmath>

#include <glm/matrix.hpp>

#include "ECS/DrawList/FrameInputs.h"

using namespace openblack;
using namespace openblack::screen_point;

Lens screen_point::LensOf(int width, int height, float horizontalFov)
{
	const float w = static_cast<float>(width);
	const float h = static_cast<float>(height);
	return {w * 0.5f, h * 0.5f, std::tan(horizontalFov * 0.5f), h != 0.0f ? w / h : 1.0f};
}

glm::vec3 screen_point::CameraPointFromScreen(const Lens& lens, int32_t x, int32_t y, float depth)
{
	const float vx = (static_cast<float>(x) - lens.halfW) * lens.tanHalf / lens.halfW;
	const float vy = (lens.halfH - static_cast<float>(y)) * (lens.tanHalf / lens.aspect) / lens.halfH;
	return {vx * depth, vy * depth, depth};
}

glm::vec2 screen_point::ProjectCamera(const Lens& lens, const glm::vec3& v)
{
	const float fx = 1.0f / lens.tanHalf;
	const float fy = lens.aspect / lens.tanHalf;
	return {(fx * v.x / v.z + 1.0f) * lens.halfW, lens.halfH - fy * v.y / v.z * lens.halfH};
}

glm::vec3 screen_point::ToCamera(const graphics::billboard::CameraFrame& frame, const glm::vec3& world)
{
	const glm::vec3 d = world - frame.eye;
	return {glm::dot(d, frame.right), glm::dot(d, frame.up), glm::dot(d, frame.forward)};
}

glm::vec3 screen_point::ToWorld(const graphics::billboard::CameraFrame& frame, const glm::vec3& camera)
{
	return frame.eye + frame.right * camera.x + frame.up * camera.y + frame.forward * camera.z;
}

glm::vec3 screen_point::PointFromScreen(const graphics::billboard::CameraFrame& frame, const Lens& lens, int32_t x, int32_t y,
                                        float depth)
{
	return ToWorld(frame, CameraPointFromScreen(lens, x, y, depth));
}

std::optional<Projected> screen_point::Project(const graphics::billboard::CameraFrame& frame, const Lens& lens,
                                               const glm::vec3& world)
{
	const glm::vec3 v = ToCamera(frame, world);
	if (!(v.z > 0.0f))
	{
		return std::nullopt;
	}
	return Projected {ProjectCamera(lens, v), v.z};
}

NearPlane screen_point::NearPlaneOf(glm::ivec2 screen, float horizontalFov, float nearClip)
{
	const float width = static_cast<float>(screen.x);
	const float height = static_cast<float>(screen.y);
	const float nearHalfWidth = ecs::draw_list::NearHalfWidth(horizontalFov, nearClip);
	return {
	    .halfWidth = width * 0.5f,
	    .halfHeight = height * 0.5f,
	    .nearClip = nearClip,
	    .nearHalfWidth = nearHalfWidth,
	    .nearHalfHeight = nearHalfWidth / (width / height),
	};
}

glm::vec3 screen_point::PixelPoint(const affine::AffineMatrix& worldToCamera, glm::vec3 eye, const NearPlane& plane,
                                   glm::ivec2 pixel, float depth)
{
	// Each step is one float operation, in the game's order
	float x = ((static_cast<float>(pixel.x) - plane.halfWidth) * plane.nearHalfWidth) / plane.halfWidth;
	float y = ((plane.halfHeight - static_cast<float>(pixel.y)) * plane.nearHalfHeight) / plane.halfHeight;
	float z = plane.nearClip;
	if (depth != 0.0f)
	{
		const float scale = depth / plane.nearClip;
		x = x * scale;
		y = y * scale;
		z = depth;
	}
	const auto& m = worldToCamera.m;
	return {
	    ((m[2] * z + m[1] * y) + m[0] * x) + eye.x,
	    ((m[5] * z + m[4] * y) + m[3] * x) + eye.y,
	    ((m[8] * z + m[7] * y) + m[6] * x) + eye.z,
	};
}

glm::vec3 screen_point::PixelNearPoint(const View& view, glm::ivec2 screen, glm::ivec2 pixel, float nearClip)
{
	return PixelPoint(view.worldToCamera, view.eye, NearPlaneOf(screen, view.horizontalFov, nearClip), pixel, 0.0f);
}

glm::vec3 screen_point::RayDirection(glm::vec3 eye, glm::vec3 nearPoint)
{
	const float x = nearPoint.x - eye.x;
	const float y = nearPoint.y - eye.y;
	const float z = nearPoint.z - eye.z;
	if (z == 0.0f && y == 0.0f && x == 0.0f)
	{
		return {x, y, z};
	}
	const float scale = 1.0f / std::sqrt((z * z + y * y) + x * x);
	return {scale * x, scale * y, scale * z};
}

ClipToWorld screen_point::ClipToWorldOf(const glm::mat4& view, const glm::mat4& projection)
{
	// in double precision, so that the way there and back on the GPU puts a point on its pixel
	const glm::dmat4 p(projection);
	return {glm::inverse(p * glm::dmat4(view)), p};
}

glm::vec2 screen_point::PretransformedToClip(float x, float y, float width, float height)
{
	return {2.0f * (x + 0.5f) / width - 1.0f, 1.0f - 2.0f * (y + 0.5f) / height};
}

glm::mat4 screen_point::WithOriginalPixelCentres(const glm::mat4& projection, glm::vec2 size)
{
	// clip x + w / width and clip y - w / height: after the divide, half a pixel right and half a pixel down
	glm::mat4 shifted = projection;
	for (int column = 0; column < 4; ++column)
	{
		shifted[column][0] += projection[column][3] / size.x;
		shifted[column][1] -= projection[column][3] / size.y;
	}
	return shifted;
}

glm::vec3 screen_point::WorldAtDepth(const ClipToWorld& toWorld, glm::vec2 clip, float depth)
{
	// the projected depth of a point that far in front of the eye (the view looks down its +z), then the clip-space
	// point back through both matrices
	const glm::dvec4 onAxis = toWorld.projection * glm::dvec4(0.0, 0.0, static_cast<double>(depth), 1.0);
	const glm::dvec4 world = toWorld.inverseViewProjection * glm::dvec4(clip.x, clip.y, onAxis.z / onAxis.w, 1.0);
	return glm::vec3(glm::dvec3(world) / world.w);
}
