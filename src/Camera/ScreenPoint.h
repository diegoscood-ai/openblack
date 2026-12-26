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

#include <optional>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/AffineMatrix.h"
#include "3D/Billboard.h"

/// Screen <-> 3D conversions, which work with the depth along the camera's forward axis (camera space z), not with a
/// ray length: the 3D point of a screen pixel and the projection used by sprites and point projection. Shared by the
/// falling spell (Magic/Objects/FallingSpell.cpp, in its own camera space) and the advisor spirits
/// (Help/SpiritsRuntime.cpp, in the world through the drawn camera). Pure maths, no Locator.
///
/// The lens: T = tan(fov / 2), fx = 1 / T, fy = aspect / T with aspect = W / H; the screen to 3D conversion uses near T
/// and near T / aspect.
namespace openblack::screen_point
{

struct Lens
{
	float halfW;
	float halfH;
	float tanHalf;
	float aspect;
};

/// The lens of a W x H screen and a horizontal field of view in radians (Camera::GetHorizontalFieldOfView)
[[nodiscard]] Lens LensOf(int width, int height, float horizontalFov);

/// The 3D point of a pixel in camera space: ((x - hW) near T / hW, (hH - y) near T / aspect / hH) x depth / near,
/// z = depth (the camera's rotation and position then take it to the world). (approximate) the near
/// cancels out; the original's rounding goes through it
[[nodiscard]] glm::vec3 CameraPointFromScreen(const Lens& lens, int32_t x, int32_t y, float depth);

/// The sprite projection without clipping: sx = (X / Z + 1) hW, sy = hH - Y / Z hH, X = fx x, Y = fy y
[[nodiscard]] glm::vec2 ProjectCamera(const Lens& lens, const glm::vec3& v);

/// The camera-space point of a world point: worldToCamera (p - eye)
[[nodiscard]] glm::vec3 ToCamera(const graphics::billboard::CameraFrame& frame, const glm::vec3& world);
/// The world point of a camera-space point: eye + right x + up y + forward z
[[nodiscard]] glm::vec3 ToWorld(const graphics::billboard::CameraFrame& frame, const glm::vec3& camera);

/// The 3D point of a pixel in the world: the pixel at that camera depth
[[nodiscard]] glm::vec3 PointFromScreen(const graphics::billboard::CameraFrame& frame, const Lens& lens, int32_t x, int32_t y,
                                        float depth);

/// What the point projection gives: the pixel and the camera depth. (inferred) nullopt for a point at or
/// behind the eye (z <= 0), where the division would fail; the original's other outputs are not read
struct Projected
{
	glm::vec2 pixel {0.0f};
	float depth {0.0f};
};
[[nodiscard]] std::optional<Projected> Project(const graphics::billboard::CameraFrame& frame, const Lens& lens,
                                               const glm::vec3& world);

/// The screen and the near plane as the game's own 3D transform keeps them, for the point of an integer pixel. Every
/// step of that transform is a float operation in the game's order (its FPU runs at 24 bits), so its points are
/// bit-identical to the game's
struct NearPlane
{
	/// Half the screen's width and height, in pixels
	float halfWidth;
	float halfHeight;
	float nearClip;
	/// Half the near plane's width (draw_list::NearHalfWidth), and that over the width-to-height ratio
	float nearHalfWidth;
	float nearHalfHeight;
};

/// The near plane of a screen of `screen` pixels, a horizontal field of view in radians and a near clip
[[nodiscard]] NearPlane NearPlaneOf(glm::ivec2 screen, float horizontalFov, float nearClip);

/// The world point of an integer pixel at a depth along the view, 0 for the near plane. The camera-space point is
/// ((x - half width) near half width / half width, (half height - y) near half height / half height, near clip),
/// scaled by depth / near clip when the depth is not 0. It goes to the world through the world-to-camera matrix's
/// rotation, its forward term first and its right term last, and the eye is added at the end
[[nodiscard]] glm::vec3 PixelPoint(const affine::AffineMatrix& worldToCamera, glm::vec3 eye, const NearPlane& plane,
                                   glm::ivec2 pixel, float depth);

/// A view the game's rays to the land start from: the eye, the world-to-camera matrix and the horizontal field of view
/// in radians
struct View
{
	glm::vec3 eye;
	affine::AffineMatrix worldToCamera;
	float horizontalFov;
};

/// The world point of an integer pixel on the near plane of a view (PixelPoint at depth 0)
[[nodiscard]] glm::vec3 PixelNearPoint(const View& view, glm::ivec2 screen, glm::ivec2 pixel, float nearClip);

/// The mouse ray's direction, as the game builds it: the pixel's point on the near plane less the eye, each axis in
/// floats, then one over the root of z² + y² + x² times each axis. A zero vector stays as it is
[[nodiscard]] glm::vec3 RayDirection(glm::vec3 eye, glm::vec3 nearPoint);

/// The way back from a drawn view's clip space to the world: the inverse of the view and projection matrices the GPU
/// draws with, and the projection alone for the depth. The view looks down its +z, as glm::lookAt's does in openblack's
/// left-handed world (GLM_FORCE_LEFT_HANDED)
struct ClipToWorld
{
	glm::dmat4 inverseViewProjection;
	glm::dmat4 projection;
};
[[nodiscard]] ClipToWorld ClipToWorldOf(const glm::mat4& view, const glm::mat4& projection);

/// A pre-transformed vertex at screen pixel x, y of a screen width by height, as the original's Direct3D 7 draws its
/// screen texts and boxes (pixel centres at whole coordinates), in the clip space of a renderer whose pixel centres are
/// half a pixel in (y up): the same pixels are covered and the same texels sampled
[[nodiscard]] glm::vec2 PretransformedToClip(float x, float y, float width, float height);

/// A 3D view's projection made to land its points where the original's Direct3D 7 lands them (pixel centres at whole
/// coordinates) on a renderer whose pixel centres are half a pixel in (y up), for a target of that size: every
/// projected point moves half a pixel right and half a pixel down, as PretransformedToClip moves a screen vertex
[[nodiscard]] glm::mat4 WithOriginalPixelCentres(const glm::mat4& projection, glm::vec2 size);

/// The original's own box draws (the setup screens' box, quad and line, which also draw the input prompt icons' glows,
/// key caps and arrows and the help bubble's scroll arrows) put each corner they are given half a pixel on before it is
/// a pre-transformed vertex
constexpr float k_BoxDrawHalfPixel = 0.5f;
/// A corner given to the original's box draw, as the pre-transformed vertex it becomes
[[nodiscard]] constexpr float BoxDrawCorner(float corner) noexcept
{
	return corner + k_BoxDrawHalfPixel;
}

/// The world point that a view draws at clip-space x, y (-1..1, y up) and at a depth in front of the eye along the
/// view: drawn through the same view and projection, it lands back on that point of the screen, at that depth
[[nodiscard]] glm::vec3 WorldAtDepth(const ClipToWorld& toWorld, glm::vec2 clip, float depth);

} // namespace openblack::screen_point
