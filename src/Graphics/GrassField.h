/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <array>
#include <limits>
#include <span>
#include <vector>

#include <glm/ext/vector_int2.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

/// The mods' grass's field (docs/wiki/sdk/grass.md), the grass pass's geometry: a grid fixed in the world, drawn as a
/// disc of its squares within the draw distance, in blocks culled to the view; each tuft's place, turn, size and pick
/// hashed from its square alone (vs_grass.sc), a cross of leaning planes through its foot. Pure
namespace openblack::graphics::grass_field
{

/// The planes (cards) a tuft is made of, crossing at its foot, evenly turned: two at right angles
inline constexpr size_t k_Cards = 2;
/// A card's lean from the upright along its face's normal (radians), even between the least and the most per tuft
/// (about 9 to 26 degrees), and its mean
inline constexpr float k_LeastLean = 0.15f;
inline constexpr float k_MostLean = 0.45f;
inline constexpr float k_Lean = 0.5f * (k_LeastLean + k_MostLean);
/// The grid holds this many squares for each tuft kept on average, so the densest patches can hold more (vs_grass.sc's
/// k_FieldPeak): enough for the densest patch's share (1 + k_MostClumping, asserted below) and no more, since every square
/// costs the GPU its vertices whether its tuft is kept or not
inline constexpr float k_FieldPeak = 1.5f;
/// The tussocks: the lattice cell (metres) whose jittered centres the tufts are drawn towards, and the most of the
/// way a tuft is drawn (its own share of it)
inline constexpr float k_ClusterCell = 2.5f;
inline constexpr float k_ClusterPull = 0.8f;
/// The patches' strength at its most (the grass mod's "patches" setting at 100%): how much the tufts gather in patches,
/// the clumping (0 even, every square kept by chance alike; the densest patches hold 1 + it times the row's density and
/// the gaps 1 - it), and the tufts' size in the gaps against the row's (the densest patches' 2 minus it)
inline constexpr float k_MostClumping = 0.5f;
inline constexpr float k_LeastSizeAtMost = 0.5f;
static_assert(1.0f + k_MostClumping <= k_FieldPeak, "the grid must hold the densest patch's tufts");
/// The patches at a strength from 0 (a uniform prairie: every tuft kept alike at its full size) to 1 (the clumping
/// k_MostClumping, the gaps' size k_LeastSizeAtMost), both along a straight line; the default is k_DefaultPatches. The
/// tussocks' pull follows too, but only past half the strength (0 up to it, k_ClusterPull at the most): drawn towards
/// a lattice's centres the tufts leave a net of gaps between the tussocks, which a wide meadow must not show
struct Patches
{
	float clumping {0.0f};
	float leastSize {1.0f};
	float pull {0.0f};
};
[[nodiscard]] constexpr Patches PatchesOf(float strength)
{
	const float s = strength < 0.0f ? 0.0f : (strength > 1.0f ? 1.0f : strength);
	const float past = s > 0.5f ? (s - 0.5f) / 0.5f : 0.0f;
	return {.clumping = k_MostClumping * s, .leastSize = 1.0f - (1.0f - k_LeastSizeAtMost) * s, .pull = k_ClusterPull * past};
}
inline constexpr float k_DefaultPatches = 0.3f;
/// How far a tuft's picture draw is shifted by its patch: towards the fullest pictures (the import orders them from
/// the sparsest to the fullest by their drawn area, grass_pictures::FullnessOrder) by up to half of it in the densest
/// patches, and towards the sparsest in the gaps
inline constexpr float k_PictureBias = 0.3f;

/// A row of the field as vs_grass.sc reads it: i_data0, its square's offset from the camera's square (x, z)
struct Row
{
	glm::vec4 a {0.0f};
};
static_assert(sizeof(Row) == 16);

/// The grid's side for a density (tufts a square metre, above 0): one over its square root
[[nodiscard]] float SpacingOf(float density);
/// The field's grid's side for a grass's density: k_FieldPeak squares a tuft kept
[[nodiscard]] float FieldSpacingOf(float density);
/// The square of the grid a point is in: its x and z over the spacing, rounded down
[[nodiscard]] glm::ivec2 SquareOf(glm::vec2 point, float spacing);
/// How many squares a side the field draws for a reach (metres each side of the camera) and a spacing: an even number,
/// enough to cover RowsRadiusFor's radius from any point of the camera's square, so the square never cuts the disc
[[nodiscard]] int32_t AcrossFor(float reach, float spacing);
/// The field's rows: one a square, its offset from the camera's square (x, z, from -across / 2 to across / 2 - 1), by
/// z then x; with a `radius` (in squares) only the squares some point of which lies within it of some point of the
/// camera's square, so the field is a disc rather than a square
[[nodiscard]] std::vector<Row> RowsOf(int32_t across, float radius = std::numeric_limits<float>::infinity());
/// A block of the field's squares, culled to the view as one: its squares' offsets from the camera's square (the least
/// and the most, each way) and its rows' run in the field's rows
struct Block
{
	glm::ivec2 least {0};
	glm::ivec2 most {0};
	uint32_t first {0};
	uint32_t count {0};
};
/// The field's rows laid block by block, each block's rows one run, and its blocks
struct BlockedRows
{
	std::vector<Row> rows;
	std::vector<Block> blocks;
};
/// The squares a block takes a side
inline constexpr int32_t k_BlockSide = 16;
/// RowsOf's squares (the same set), laid by blocks of k_BlockSide a side (by z then x), each block's squares by z then x;
/// a block with none is left out
[[nodiscard]] BlockedRows BlockedRowsOf(int32_t across, float radius = std::numeric_limits<float>::infinity());
/// A run of the field's rows to draw: its first row and how many
struct Run
{
	uint32_t first {0};
	uint32_t count {0};

	bool operator==(const Run&) const = default;
};
/// The runs of the blocks the view may see: a block is left out only when its box (its squares about the camera's
/// square `cameraSquare` at `spacing`, padded by `pad` metres each way, and from `lowest` to `highest` in height) lies
/// wholly outside one of the view's side planes or behind the eye (`viewProj` the view's, clip w > 0 in front), so no
/// tuft that could show is left out; neighbouring blocks' runs are joined
[[nodiscard]] std::vector<Run> SeenRuns(std::span<const Block> blocks, const glm::mat4& viewProj, glm::ivec2 cameraSquare,
                                        float spacing, float lowest, float highest, float pad);

/// The radius (in squares) a field's rows need for a reach (metres): the reach and the most a tuft's tussock draws it
/// (k_ClusterCell x 2, past the k_ClusterPull of the farthest jittered centre's distance), over the spacing
[[nodiscard]] float RowsRadiusFor(float reach, float spacing);

/// Three numbers from 0 to 1 from a point (a square of the grid and a stream), as vs_grass.sc's FieldHash, step for
/// step in floats: no sine, so no driver's own sine changes it
[[nodiscard]] glm::vec3 FieldHash(glm::vec3 p);
/// What a grass row gives the field's tufts: their height (metres) and lean (radians) ranges, the spacing (metres) and
/// how many pictures it has
struct Population
{
	float leastHeight {0.45f};
	float mostHeight {0.85f};
	float leastLean {k_LeastLean};
	float mostLean {k_MostLean};
	float spacing {1.0f};
	uint32_t pictures {1};
	float clumping {PatchesOf(k_DefaultPatches).clumping};
	/// the most of the way a tuft is drawn into its tussock (times its own share; PatchesOf's pull)
	float pull {PatchesOf(k_DefaultPatches).pull};
	/// the tufts' size by their patch: the gaps' least (1: every patch alike) and the scale holding the mean area
	/// (PatchSizeScale)
	float leastPatchSize {1.0f};
	float patchSizeScale {1.0f};
};
/// One tuft of the field as vs_grass.sc makes it from its square, before the draw distance: its foot's place on the
/// land (x, z), its turn (radians), height (metres: a triangle between the least and the most, the mean of two even
/// draws, so fewer at the ends), lean (radians, even), picture (0 to pictures - 1) and pick (0 to 1, the one distance
/// rule's)
struct Tuft
{
	glm::vec2 place {0.0f};
	float turn {0.0f};
	float height {0.0f};
	float lean {0.0f};
	uint32_t picture {0};
	float pick {0.0f};
	/// its patch's value at its own place (PatchAt, before its tussock draws it) and whether the patches keep it
	float patch {0.0f};
	bool kept {true};
};
/// The patch value at a point of the land (vs_grass.sc's PatchAt): three sizes of value noise (1.7, 6.1 and 23.3 m,
/// weighed 0.15, 0.45 and 0.4: the larger sizes lead, so the patches are broad and soft rather than small hard
/// islands), each on its own turned lattice, 0 to 1, even about 0.5
[[nodiscard]] float PatchAt(glm::vec2 xz);
/// A tuft's picture draw (0 to below 1, times the pictures for its index) from its own even draw and its patch's value
/// (vs_grass.sc's PictureDraw)
[[nodiscard]] float PictureDraw(float draw, float patch);
/// A point drawn `pull` of the way towards the nearest of the tussocks' jittered centres (vs_grass.sc's ClusterPull)
[[nodiscard]] glm::vec2 ClusterPull(glm::vec2 xz, float pull);
/// The share of the grid's squares the patches keep at a patch value and a clumping (vs_grass.sc's KeptShare): 1 /
/// k_FieldPeak on average over the patches
[[nodiscard]] float KeptShare(float patch, float clumping);
/// A tuft's size against the row's at a patch value (vs_grass.sc's PatchSize): from `leastSize` in the gaps to 2 minus
/// it in the densest patches by the patch's contrast, KeptShare's, times `scale`
[[nodiscard]] float PatchSize(float patch, float leastSize, float scale);
/// The scale that holds the field's mean tuft area at the row's: one over the square root of the mean of the size
/// squared over the land, each point weighed by the share its patch keeps, measured over a fixed grid of the patches
/// (400 x 400 points 1.37 m apart, so every size of the noise is sampled many times over)
[[nodiscard]] float PatchSizeScale(float clumping, float leastSize);
/// The tuft of a square of the grid (vs_grass.sc's, step for step; the CPU side, for the field's statistics)
[[nodiscard]] Tuft TuftOf(glm::ivec2 square, const Population& population);

/// A card's corner as vs_grass.sc reads it: x across from -0.5 to 0.5, y up from 0 (the ground) to 1, z the card's
/// number in the tuft's cross (0 to k_Cards - 1); four corners a card
using Corners = std::array<float, k_Cards * 4 * 3>;
[[nodiscard]] Corners CardCorners();
/// Two triangles a card, over CardCorners
using Triangles = std::array<uint16_t, k_Cards * 6>;
[[nodiscard]] Triangles CardTriangles();

} // namespace openblack::graphics::grass_field
