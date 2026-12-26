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

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "BlockPrints.h"
#include "BlockShadows.h"

/// The prints step of a block's texture: what the game bakes into the block's own texels once they are painted, in its
/// order (docs/wiki/world/terrain.md#the-prints-the-16th-step). No render dependencies: the objects, their meshes and
/// the land's own footprints come in as plain data.
namespace openblack
{
class WorkerPool;
} // namespace openblack

namespace openblack::block_texture
{

/// A part of a mesh as the static shadow draws it: its vertices on the mesh and its triangles
struct ShadowPart
{
	std::span<const glm::vec3> vertices;
	std::span<const std::array<uint16_t, 3>> triangles;
	bool doubleSided {false};
	/// A skinned part: its runs of vertices and the bones' matrices that move them (none: the object's matrix)
	std::span<const BoneRun> runs;
	std::span<const std::array<float, 12>> bones;
};

/// An object over the block, in the order the bake reaches it (each object once)
struct BakeObject
{
	/// Its 3D object's matrix: right, up, forward and position
	std::array<float, 12> placement {};
	/// It casts a shadow on the land's textures; its mesh's parts that do (none for a part that is physics only or
	/// not drawn at the first level of detail)
	bool castsShadow {false};
	std::span<const ShadowPart> shadow;
	/// A tree's or a forest's: its shadow is its texture's alpha instead (block_texture::DrawTextureShadow), from these
	/// parts
	bool shadowFromAlpha {false};
	std::span<const TextureShadowPart> alphaShadow;
	/// It prints its footprint on the land's textures
	bool printsFootprint {false};
	/// Its mesh's footprint, when the mesh carries one: printed whenever the object casts a shadow or prints
	std::optional<PrintPicture> footprint;
	/// A temple's part: every triangle draws its shadow, whichever way it faces
	bool temple {false};
};

/// A footprint the land keeps of its own (a river bed and its channel, a waterfall): where it is, how it prints and
/// its box on the ground (min x, min z, max x, max z)
struct LandPrint
{
	PrintPicture picture;
	std::array<float, 12> placement {};
	PrintMode mode {PrintMode::Colour};
	uint32_t strength {k_DefaultPrintStrength};
	glm::vec4 box {0.0f};
};

/// (debug) The layers of the prints the bake puts in: all of them unless the Land Island window shows them one by one
constexpr uint8_t k_BakeShadows = 1;
constexpr uint8_t k_BakeFootprints = 2;
constexpr uint8_t k_BakeLandPrints = 4;
constexpr uint8_t k_BakeSnow = 8;
constexpr uint8_t k_BakeAll = 15;

/// What a block's prints come from
struct BakeSources
{
	std::span<const BakeObject> objects;
	/// In the order the land keeps them, the newest first
	std::span<const LandPrint> landPrints;
	/// None without the snow cover
	const SnowLayer* snow {nullptr};
	/// The low-resolution textures: the shadows half as dark
	bool lowResolution {false};
	/// (debug) Which layers go in (the k_Bake bits)
	uint8_t layers {k_BakeAll};
};

/// The scratch the bake keeps from one block to the next: the shadow mask (one byte a texel) and the rasteriser,
/// whose edge tables carry over as the game's do
struct BakeScratch
{
	explicit BakeScratch(int32_t size);
	/// With the worker pool the trees' shadows of a block with many are drawn on (a test's own); without one, the game's
	/// worker pools give one at the first such block
	BakeScratch(int32_t size, std::unique_ptr<WorkerPool> pool);
	~BakeScratch();
	BakeScratch(const BakeScratch&) = delete;
	BakeScratch& operator=(const BakeScratch&) = delete;
	int32_t size;
	std::vector<uint8_t> mask;
	ShadowRaster raster;
	TextureShadowScratch textureShadow;
	std::array<uint8_t, 256> table {};
	bool lowResolution {false};
	/// A lane of the pool: the texture shadows it draws go into its own mask, which is ORed into the block's after
	struct ShadowLane
	{
		std::vector<uint8_t> mask;
		TextureShadowScratch textureShadow;
		bool used {false};
	};
	std::unique_ptr<WorkerPool> pool;
	std::vector<ShadowLane> lanes;
};

/// (frame stats) The parts of a bake its caller may time (BakeTimer): the objects' shadows, their footprints, the land's
/// own prints, the snow and the shadows applied; and within the shadows, the meshes' shadows projected onto the ground,
/// their triangles rasterised, and the trees' shadows drawn from their textures
enum class BakePart : uint8_t
{
	Shadows,
	Footprints,
	Land,
	Snow,
	Apply,
	ShadowProject,
	ShadowRaster,
	ShadowTexture,
};
/// A caller's timer of a bake's parts, told as each run of a part begins and ends; nothing the bake makes reads it
struct BakeTimer
{
	void* context {nullptr};
	void (*begin)(void* context, BakePart part) {nullptr};
	void (*end)(void* context, BakePart part) {nullptr};
};

/// From this many objects a block's texture shadows are drawn on the worker pool's lanes, fewer on the calling thread
inline constexpr size_t k_ParallelTextureShadows = 8;

/// Bakes the prints of the block at (blockX, blockZ) (`mapPosition` its first corner, x and z) into its texels (ARGB
/// 4444, texel (x, z) at size x + z): each object's static shadow into the mask (cleared at the first) and then its
/// footprint, the land's footprints whose box meets the block, the snow, and last the shadows darken the texels
void BakePrints(std::span<uint16_t> texels, glm::uvec2 block, glm::vec2 mapPosition, const BakeSources& sources,
                BakeScratch& scratch, const BakeTimer* timer = nullptr);

/// A block's shadow mask for a bake in two passes (several blocks of a frame: BakeMeshShadows on the calling thread in
/// the blocks' order, then BakeRest on any thread), (size + 1)^2 bytes as the scratch's, and whether a shadow cleared it
struct BakeMask
{
	std::vector<uint8_t> mask;
	bool shadowed {false};
};

/// The first pass: the block's mesh shadows drawn into `out` by the scratch's rasteriser, whose edge tables carry over
/// from block to block as in BakePrints, so the blocks of a frame go through it in their order; `out` is cleared at the
/// first caster, as BakePrints clears the scratch's mask
void BakeMeshShadows(glm::uvec2 block, const BakeSources& sources, BakeScratch& scratch, BakeMask& out);

/// The second pass, on any thread: the block's texture shadows into the first pass's mask (drawn in turn, with
/// `textureShadow` as their scratch), each object's footprint in their order, the land's footprints, the snow, and last
/// the shadows' darkening. With the first pass, the texels BakePrints gives the block from the same rasteriser: no
/// texel step reads the mask but the darkening, and the mask is the OR of every shadow, the same in any order
void BakeRest(std::span<uint16_t> texels, glm::uvec2 block, glm::vec2 mapPosition, const BakeSources& sources, int32_t size,
              BakeMask& mask, TextureShadowScratch& textureShadow);
} // namespace openblack::block_texture
