/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <algorithm>
#include <optional>

#include <glm/geometric.hpp>
#include <glm/gtx/norm.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "3D/AffineMatrix.h"
#include "3D/AxisAlignedBoundingBox.h"

/// openblack's one stand-in for the original's "region on screen" test (the one models, particle atoms, mists and the
/// SuperVillagers make before a draw). Header only. It was three copies of the same function (Renderer.cpp,
/// RendererMists.cpp, RendererSmoke.cpp).
/// SphereInView / BoxInView: (approximate) a sphere against the six planes, what the renderer's culls use.
/// ScreenView / PointOnScreen / SphereOnScreen: the faithful screen tests (a point's and the region's own) the scripts'
/// field of view needs (GAME_THING_FIELD_OF_VIEW 011 / POS_FIELD_OF_VIEW 012, Camera/FieldOfView.h)
namespace openblack::graphics::region_on_screen
{

/// Whether a sphere touches the view volume of a view-projection matrix (the planes of its rows, Gribb-Hartmann)
[[nodiscard]] inline bool SphereInView(const glm::mat4& viewProjection, const glm::vec3& centre, float radius)
{
	const glm::mat4 rows = glm::transpose(viewProjection);
	for (int plane = 0; plane < 6; ++plane)
	{
		const glm::vec4 p = rows[3] + (plane % 2 == 0 ? 1.0f : -1.0f) * rows[plane / 2];
		if (glm::dot(glm::vec3(p), centre) + p.w < -radius * glm::length(glm::vec3(p)))
		{
			return false;
		}
	}
	return true;
}

/// A mesh's bounding box under a drawn model matrix (Renderer.cpp's two culls: boned instances, particle mesh atoms): the
/// sphere round the box's centre with half its diagonal times the largest axis scale (column length) of the matrix
[[nodiscard]] inline bool BoxInView(const glm::mat4& viewProjection, const AxisAlignedBoundingBox& box, const glm::mat4& model)
{
	const float scale =
	    std::max({glm::length(glm::vec3(model[0])), glm::length(glm::vec3(model[1])), glm::length(glm::vec3(model[2]))});
	return SphereInView(viewProjection, glm::vec3(model * glm::vec4(box.Center(), 1.0f)),
	                    glm::length(box.Size()) * 0.5f * scale);
}

/// The drawn camera as the engine keeps it for the frame
struct ScreenView
{
	/// The world-to-clipping matrix as the original computes it (billboard::CameraFrame::clipMatrices,
	/// affine::FrameMatrices): a point through it gives (X, Y, Z), Z the camera depth
	affine::AffineMatrix worldToClipping;
	float nearW {1.0f};           ///< the near clip distance
	glm::ivec2 screen {640, 480}; ///< the screen size (the original also keeps the half size)
	glm::vec3 eye {0.0f};         ///< the camera position
	/// The near plane's half width, as the game's camera works it out: the tangent of half the horizontal field of view,
	/// left unrounded, times the near plane, rounded once (field_of_view::MeterWidth)
	float meterWidth {1.0f};
};

/// Z < near -> false; inv = 1 / Z; sx = trunc((X inv + 1) halfW), sy = trunc((1 - Y inv) halfH)
/// (truncated towards 0: a point under a pixel left of / above the screen still counts); on the screen when
/// 0 <= sx < W and 0 <= sy < H
[[nodiscard]] inline bool PointOnScreen(const ScreenView& view, const glm::vec3& point)
{
	// X, Y and Z, the depth
	const auto clip = affine::ToClipForScreenTest(view.worldToClipping, point);
	if (clip.z < view.nearW)
	{
		return false;
	}
	const float inv = 1.0f / clip.z;
	const glm::vec2 half = glm::vec2(view.screen) * 0.5f;
	const auto sx = static_cast<int32_t>((clip.x * inv + 1.0f) * half.x);
	const auto sy = static_cast<int32_t>((1.0f - clip.y * inv) * half.y);
	return sx >= 0 && sy >= 0 && sx < view.screen.x && sy < view.screen.y;
}

/// What the game's region test answers: whether the sphere shows on the screen, and whether the cursor is over it
struct RegionAnswer
{
	bool onScreen {false};
	bool selected {false};
};

/// The region test, its usual path, step for step as the original's (its FPU at float precision: each step a float):
/// `centre` = the box centre through the object's matrix, `radius` = the object's scale x the box's radius, `origin` =
/// the object's own position, `cursor` the selected pixel (none: no cursor test). Z + r < near -> off; the eye closer
/// than r to `origin` ((dx dx + dy dy) + dz dz < r r) -> on and selected; else rs = (((r near) inv) W) 0.5 / M, M the
/// view's meter width, round the centre's (sx, sy) (not truncated): off when
/// sx + rs < 0, sx - rs > W, sy + rs < 0 or sy - rs > H, else on, and selected when (py - sy)^2 + (px - sx)^2 < rs rs.
/// (not ported) its side effects: the last on-screen flag, the last selected box, the last distance and the 3D
/// object's notification
[[nodiscard]] inline RegionAnswer RegionOnScreen(const ScreenView& view, const glm::vec3& centre, float radius,
                                                 const glm::vec3& origin, std::optional<glm::ivec2> cursor)
{
	// `centre`: the callers' affine::BoxCentreThroughObject, (approximate) over openblack's model matrix
	const auto clip = affine::ToClipForBoxTest(view.worldToClipping, centre);
	if (clip.z + radius < view.nearW)
	{
		return {};
	}
	const glm::vec3 d = origin - view.eye;
	const float dx2 = d.x * d.x;
	const float dy2 = d.y * d.y;
	const float dz2 = d.z * d.z;
	if (radius * radius > (dx2 + dy2) + dz2)
	{
		return {.onScreen = true, .selected = true};
	}
	const float inv = 1.0f / clip.z;
	const glm::vec2 half = glm::vec2(view.screen) * 0.5f;
	const float sx = (clip.x * inv + 1.0f) * half.x;
	const float sy = (1.0f - clip.y * inv) * half.y;
	const auto width = static_cast<float>(view.screen.x);
	const auto height = static_cast<float>(view.screen.y);
	const float rs = (((radius * view.nearW) * inv) * width) * 0.5f / view.meterWidth;
	if (rs + sx < 0.0f || sx - rs > width || rs + sy < 0.0f || sy - rs > height)
	{
		return {};
	}
	if (!cursor.has_value())
	{
		return {.onScreen = true};
	}
	const float cx = static_cast<float>(cursor->x) - sx;
	const float cy = static_cast<float>(cursor->y) - sy;
	const float cy2 = cy * cy;
	const float cx2 = cx * cx;
	return {.onScreen = true, .selected = rs * rs > cy2 + cx2};
}

/// The region test's on-screen answer, the cursor playing no part (RegionOnScreen)
[[nodiscard]] inline bool SphereOnScreen(const ScreenView& view, const glm::vec3& centre, float radius, const glm::vec3& origin)
{
	return RegionOnScreen(view, centre, radius, origin, std::nullopt).onScreen;
}

/// A mesh's bounding box under a drawn model matrix through the game's region test (SphereOnScreen): the box's centre
/// through the object in the original's order, a radius of half the box's diagonal times the largest axis scale (column
/// length) of the matrix, the origin the matrix's translation
[[nodiscard]] inline bool BoxOnScreen(const ScreenView& view, const AxisAlignedBoundingBox& box, const glm::mat4& model)
{
	const float scale =
	    std::max({glm::length(glm::vec3(model[0])), glm::length(glm::vec3(model[1])), glm::length(glm::vec3(model[2]))});
	const glm::vec3 centre = affine::BoxCentreThroughObject(affine::FromModel(model), box.Center());
	return SphereOnScreen(view, centre, glm::length(box.Size()) * 0.5f * scale, glm::vec3(model[3]));
}

} // namespace openblack::graphics::region_on_screen
