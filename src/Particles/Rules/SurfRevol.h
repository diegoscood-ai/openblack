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

#include <string>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/AffineMatrix.h"
#include "Particles/ParticleEffect.h"

// The surface-of-revolution rule: a create rule that makes one atom per collection carrying a textured surface of revolution (a
// mesh with rotating UVs): the teleport's vortex pool (S_TileLandscape.raw) and the spell dispensers' discs. The renderer draws
// it with Graphics/RendererRevolvedSurface.cpp. Wiki: docs/wiki/magic/teleport.md#sf_teleportvortex-and-zr_surfrevol.

namespace openblack::particles
{

/// The profiles of FunctionIndex: Eval(t) -> (radius, height) for t in 0..1
enum class SurfProfile : int
{
	Disk = 0,        ///< r = t, y = 0 (also any other index)
	Funnel = 1,      ///< r = t, y = 3 (sqrt t - 1)
	FunnelSpout = 2, ///< r = 1.5 t, y = 3 (sqrt 2t - 1)
	FunnelParab = 3, ///< r = t, y = 3 (t^2 - 1)
};

/// The mesh the rule builds: NumU x NumV vertices, row by row
struct SurfMesh
{
	int numU {0};
	int numV {0};
	std::vector<glm::vec3> positions; ///< local, radius 1 at t = 1
	std::vector<glm::vec2> uvs;
	std::vector<uint32_t> colours;   ///< ARGB
	std::vector<uint32_t> speculars; ///< ARGB
	std::vector<uint16_t> indices;   ///< triangles
	/// One a vertex with UseLighting (ComputeNormals), none otherwise: only a mesh with as many normals as positions is
	/// lit by the sun when it is drawn
	std::vector<glm::vec3> normals;
};

namespace manager
{
struct FrameInputs;
}

namespace surf_revol
{
/// Eval of the profile (radius, height)
[[nodiscard]] glm::vec2 Profile(int functionIndex, float t);

/// Vertex (i, j) at u = i / (NumU - 1), t = j / (NumV - 1): (r(t) cos 2 pi u, y(t), r(t) sin 2 pi u), uv (u, t).
/// With FadeAlphas: t < fadeIn -> RGB 255 t / fadeIn (alpha 255); t > 1 - fadeOut -> alpha 255 (1 - (t - (1 - fadeOut)) /
/// fadeOut) (RGB 255); the specular is the player colour x (1 - the RGB factor) with ChangeSpecColor. Without FadeAlphas
/// the colour is white and the specular 0. Triangles per row j and column i < NumU - 1: (b+U+i, b+i, b+U+1+i) and
/// (b+U+1+i, b+i, b+i+1), b = j U.
[[nodiscard]] SurfMesh Build(int numU, int numV, int functionIndex, bool fadeAlphas, float fadeIn, float fadeOut,
                             bool changeSpecColour, uint32_t playerColour);
/// The UVs x (TextureWidth / 256, TextureHeight / 256)
void ScaleUVs(SurfMesh& mesh, float u, float v);
/// UseLighting's normals, made once with the mesh: each triangle's (v1 - v0) x (v2 - v1) made one long (none for a face
/// of no area, which still counts for its corners) is added to its three corners, and a corner of more than one face
/// is made one long again
void ComputeNormals(SurfMesh& mesh);
/// The sun brought into the surface's own frame: its point through the inverse of the drawn matrix, in the engine's
/// order, then made one long unless it is zero
[[nodiscard]] glm::vec3 TowardsLight(const glm::mat4& drawn, glm::vec3 sun);
/// A lit vertex's colour, ABGR: the engine's light rule (model_light::Apply) on its facing, the light . normal with its
/// products added z, y then x, at the ambient
[[nodiscard]] uint32_t Lit(uint32_t abgr, glm::vec3 normal, glm::vec3 towardsLight, int ambient);
/// u += (1 - t_j)^2 x MaxUVChange x amount (from the saved UVs)
void TwistUVs(SurfMesh& mesh, const std::vector<glm::vec2>& original, float maxUVChange, float amount);
/// Each row turned about Y by t_j x MaxVertexChange x amount (from the saved positions)
void TwistVertices(SurfMesh& mesh, const std::vector<glm::vec3>& original, float maxVertexChange, float amount);
/// The player's 3D colour on a land from the player colour table at its colour index (ecs::player_colours), alpha
/// 0xFF; the neutral player's entry is 0xFF000000
[[nodiscard]] uint32_t PlayerColour(int player, int32_t landNumber);
/// The same on the current land
[[nodiscard]] uint32_t PlayerColour(int player);

/// One surface to draw this frame, in world space (draped over the land when the rule asks for it)
struct Surface
{
	std::string texture;      ///< the .raw base name ("S_TileLandscape")
	bool additive {false};    ///< UseAdditiveAlpha
	bool writeDepth {false};  ///< MaterialUpdateZBuffer
	bool doubleSided {false}; ///< MaterialSetDoubleSided
	/// MaterialUseTextureAlpha. Off and not additive, the material is mode 3 (8 without MaterialUpdateZBuffer), not 5 (6)
	bool useTextureAlpha {true};
	struct Vertex
	{
		glm::vec3 position;
		glm::vec2 uv;
		uint32_t abgr;     ///< the diffuse (vertex colour x the atom's colour and alpha)
		uint32_t specular; ///< ABGR, alpha = the diffuse alpha (not read: the draw adds the specular in the diffuse's pass)
	};
	std::vector<Vertex> vertices;
	std::vector<uint16_t> indices;
	/// The effect's origin: the key of a Queued effect's single Z object, which the surface is drawn inside. A light
	/// sheet's own place among what blends
	glm::vec3 origin {0.0f};
	/// Its effect's draw path. The surface's draw never queues itself on its own (the specular branch, see
	/// RendererRevolvedSurface.cpp): Sorted, drawn at once when its effect is drawn, unsorted; Queued / Immediate, at its
	/// place in its effect's items (manager::OrderedEffect, matched by `atom`)
	DrawPath path {DrawPath::Sorted};
	uint32_t effect {0};        ///< the effect's id
	const Atom* atom {nullptr}; ///< the surface-of-revolution atom
};
/// The creators of the effects that are gone go with them (once a frame, Renderer::PreDraw, before Collect)
void PruneCreators();
/// Every surface-of-revolution atom of the running effects (reads only), at the frame's turn fraction (the draw's)
[[nodiscard]] std::vector<Surface> Collect(const manager::FrameInputs& inputs);

/// The atom's matrix in its collection's hierarchy, as the original's atom gives it to the surface it raises: the atom's
/// own matrix (its turn's rows times its scales, the second row times its stretch as well, at its place); then, unless
/// the collection is in the effect's own coordinates, times the own matrix of every ancestor atom whose group passes its
/// frame down, the nearest first
[[nodiscard]] affine::AffineMatrix GlobalFrame(const Effect& effect, const Collection& collection, const Atom& atom);
/// A point of the surface's mesh through a matrix, as the original's mesh walk sums it: x' = ((x m0 + y m3) + z m6) +
/// m9, y' = ((y m4 + z m7) + x m1) + m10, z' = ((y m5 + z m8) + x m2) + m11
[[nodiscard]] glm::vec3 Through(const affine::AffineMatrix& matrix, const glm::vec3& p);
/// A mesh vertex's colour as the surface draws it with its atom's colour (both 0xAARRGGBB): unchanged when the atom's
/// colour is opaque white, else each channel the product of the two over 256 (so a full channel takes one level off)
[[nodiscard]] constexpr uint32_t ModulateColour(uint32_t vertex, uint32_t atom)
{
	if (atom == 0xFFFFFFFFu)
	{
		return vertex;
	}
	const auto channel = [vertex, atom](uint32_t shift) {
		return ((((vertex >> shift) & 0xFFu) * ((atom >> shift) & 0xFFu)) >> 8) << shift;
	};
	return channel(24) | channel(16) | channel(8) | channel(0);
}
} // namespace surf_revol

} // namespace openblack::particles
