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

#include <functional>
#include <span>
#include <vector>

#include <glm/vec2.hpp>

#include "ModNatureGround.h"
#include "ModNatureHabitat.h"

/// Where a kind of the mods' nature grows: one global grid of candidates over the world, a square cell per candidate
/// for the kind's density, each candidate jittered inside its cell and given a pick p from 0 to 1, all hashed from the
/// cell's world place and the kind's seed alone. A candidate is kept where its pick is below the habitat h there, and
/// its size comes from h (SizeFactor). A block (or any box) only filters the global grid by position, so the same
/// candidate comes out whichever block or box asks, in any order, with no seed of its own and nothing different at a
/// block's edge. Nothing here knows the camera, the distance or the frame rate: those thin what is drawn later, on the
/// GPU. Pure: no service is read. Mods only: nothing of the game reads it
namespace openblack::mod_nature::placement
{

/// The side of the land's blocks, metres
inline constexpr float k_BlockSize = 160.0f;
/// The density a kind may ask for, candidates a square metre
inline constexpr float k_LeastDensity = 1.0e-4f;
inline constexpr float k_MostDensity = 64.0f;

/// A box of the world, x and z, half open: a point is in it when min <= point < max on both
struct Box
{
	glm::vec2 min {0.0f};
	glm::vec2 max {0.0f};
	[[nodiscard]] bool Holds(glm::vec2 point) const
	{
		return point.x >= min.x && point.x < max.x && point.y >= min.y && point.y < max.y;
	}
};
/// A block's box by its place on the block grid
[[nodiscard]] Box BlockBox(glm::ivec2 block);
/// The parts of a box in each block it reaches, each block's box cut to it, by block x then z: together they cover the
/// box once, so placing them one after the other places the box
[[nodiscard]] std::vector<Box> BlockPartsOf(const Box& box);

/// A kind's placement: its seed (habitat::KindSeed), its candidates a square metre (clamped to k_LeastDensity to
/// k_MostDensity) and how many variants it has (none for 0 or 1)
struct PlacementRule
{
	uint32_t kindSeed {0};
	float density {1.0f};
	uint8_t variants {1};
};

/// The side of a candidate's cell, metres: one over the square root of the clamped density
[[nodiscard]] float CellSide(float density);

/// A candidate of the global grid: its cell (x, z counted from the world's origin), its place (the cell's corner plus a
/// jitter from 0 to 1 of the side on each axis), its pick from 0 to 1 (never 1), its variant (below the rule's variants)
/// and its turn about the vertical (0 to 2 pi), each from its own stream of the cell's hash
struct Candidate
{
	glm::ivec2 cell {0};
	glm::vec2 pos {0.0f};
	float p {0.0f};
	uint8_t variant {0};
	float rotation {0.0f};
};
[[nodiscard]] Candidate CandidateOf(const PlacementRule& rule, glm::ivec2 cell);

/// Every candidate whose place is in the box, by their stable order: cell x, then cell z
[[nodiscard]] std::vector<Candidate> CandidatesIn(const PlacementRule& rule, const Box& box);

/// A kept candidate and the habitat at its place
struct Plant
{
	glm::ivec2 cell {0};
	glm::vec2 pos {0.0f};
	float p {0.0f};
	float h {0.0f};
	uint8_t variant {0};
	float rotation {0.0f};
	bool operator==(const Plant&) const = default;
};

/// The stable order of plants (and of any list made from them): cell x, then cell z; one candidate a cell, so no two
/// of a kind tie
[[nodiscard]] bool StableBefore(const Plant& a, const Plant& b);

/// The habitat h of a kind at a point, from 0 to 1
using HabitatField = std::function<float(glm::vec2)>;

/// The candidates in the box kept by the habitat (p < h), in the stable order
[[nodiscard]] std::vector<Plant> PlaceIn(const PlacementRule& rule, const Box& box, const HabitatField& habitat);

/// The same with the habitat of a kind on a land's ground (habitat::HabitatAt's h)
[[nodiscard]] std::vector<Plant> PlaceOnGround(const ground::GroundSources& sources, const habitat::Habitat& habitat,
                                               const PlacementRule& rule, const Box& box);

/// A kept plant's size, as a share of the kind's full size: from `edge` where h is 0 to `full` where it is 1, in a
/// straight line of h (clamped to 0 to 1). The one size reduction placement makes
struct SizeRule
{
	float edge {0.5f};
	float full {1.0f};
};
[[nodiscard]] float SizeFactor(const SizeRule& rule, float h);

/// A kept plant's pick for the drawing's thinning, q = p / h, from 0 to below 1 (a kept plant has p < h, and the kept
/// ones' p are spread evenly below h, so their q are spread evenly below 1): a share s draws the plants whose q is below
/// it, so the drawn density is h x s wherever the habitat is h and the habitat's fade at an edge is kept at every
/// distance; 1 (never drawn) where h is not above 0
[[nodiscard]] float ThinPick(float p, float h);

/// A hash of a list of plants in its order (64-bit FNV-1a over each one's cell, place, pick, h, variant and turn, bit
/// for bit), to compare placements
[[nodiscard]] uint64_t PlacementHash(std::span<const Plant> plants);

} // namespace openblack::mod_nature::placement
