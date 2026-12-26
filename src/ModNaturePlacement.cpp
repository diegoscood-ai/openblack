/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModNaturePlacement.h"

#include <cmath>

#include <algorithm>
#include <bit>
#include <numbers>

#include <glm/common.hpp>

using namespace openblack;
namespace placement = openblack::mod_nature::placement;

namespace
{
/// The streams of a cell's hash: one per thing a candidate draws
enum class Stream : uint32_t
{
	JitterX = 1,
	JitterZ = 2,
	Pick = 3,
	Variant = 4,
	Rotation = 5,
};

uint32_t Mix(uint32_t h)
{
	h ^= h >> 16u;
	h *= 0x7FEB352Du;
	h ^= h >> 15u;
	h *= 0x846CA68Bu;
	h ^= h >> 16u;
	return h;
}

/// The hash of a cell of the world's grid for a kind and a stream: the same for the same three on every machine
uint32_t CellHash(glm::ivec2 cell, uint32_t seed, Stream stream)
{
	uint32_t h = Mix(seed ^ (static_cast<uint32_t>(stream) * 0x9E3779B9u));
	h = Mix(h ^ static_cast<uint32_t>(cell.x));
	h = Mix(h ^ static_cast<uint32_t>(cell.y) * 0x85EBCA6Bu);
	return h;
}

/// A hash's top 24 bits as a share from 0 to 1, never 1
float Unit(uint32_t h)
{
	return static_cast<float>(h >> 8u) * (1.0f / 16777216.0f);
}

bool CellBefore(glm::ivec2 a, glm::ivec2 b)
{
	return a.x != b.x ? a.x < b.x : a.y < b.y;
}

void HashBytes(uint64_t& hash, uint32_t value)
{
	for (int i = 0; i < 4; ++i)
	{
		hash ^= (value >> (8 * i)) & 0xFFu;
		hash *= 0x100000001B3ull;
	}
}
} // namespace

placement::Box placement::BlockBox(glm::ivec2 block)
{
	const glm::vec2 min = glm::vec2(block) * k_BlockSize;
	return {.min = min, .max = min + k_BlockSize};
}

std::vector<placement::Box> placement::BlockPartsOf(const Box& box)
{
	std::vector<Box> parts;
	if (!(box.max.x > box.min.x) || !(box.max.y > box.min.y))
	{
		return parts;
	}
	const glm::ivec2 first(glm::floor(box.min / k_BlockSize));
	const glm::ivec2 last(glm::floor(box.max / k_BlockSize));
	for (int x = first.x; x <= last.x; ++x)
	{
		for (int z = first.y; z <= last.y; ++z)
		{
			const auto block = BlockBox({x, z});
			const Box part {.min = glm::max(block.min, box.min), .max = glm::min(block.max, box.max)};
			if (part.max.x > part.min.x && part.max.y > part.min.y)
			{
				parts.push_back(part);
			}
		}
	}
	return parts;
}

float placement::CellSide(float density)
{
	return 1.0f / std::sqrt(std::clamp(density, k_LeastDensity, k_MostDensity));
}

placement::Candidate placement::CandidateOf(const PlacementRule& rule, glm::ivec2 cell)
{
	const float side = CellSide(rule.density);
	const glm::vec2 jitter(Unit(CellHash(cell, rule.kindSeed, Stream::JitterX)),
	                       Unit(CellHash(cell, rule.kindSeed, Stream::JitterZ)));
	return {
	    .cell = cell,
	    .pos = (glm::vec2(cell) + jitter) * side,
	    .p = Unit(CellHash(cell, rule.kindSeed, Stream::Pick)),
	    .variant =
	        static_cast<uint8_t>(rule.variants > 1 ? CellHash(cell, rule.kindSeed, Stream::Variant) % rule.variants : 0u),
	    .rotation = Unit(CellHash(cell, rule.kindSeed, Stream::Rotation)) * (2.0f * std::numbers::pi_v<float>),
	};
}

std::vector<placement::Candidate> placement::CandidatesIn(const PlacementRule& rule, const Box& box)
{
	std::vector<Candidate> out;
	if (!(box.max.x > box.min.x) || !(box.max.y > box.min.y))
	{
		return out;
	}
	const float side = CellSide(rule.density);
	// every cell that may hold a place in the box, one more each side for a place rounded onto its cell's far edge
	const glm::ivec2 first = glm::ivec2(glm::floor(box.min / side)) - 1;
	const glm::ivec2 last = glm::ivec2(glm::floor(box.max / side)) + 1;
	for (int x = first.x; x <= last.x; ++x)
	{
		for (int z = first.y; z <= last.y; ++z)
		{
			const auto candidate = CandidateOf(rule, {x, z});
			if (box.Holds(candidate.pos))
			{
				out.push_back(candidate);
			}
		}
	}
	return out;
}

bool placement::StableBefore(const Plant& a, const Plant& b)
{
	return CellBefore(a.cell, b.cell);
}

std::vector<placement::Plant> placement::PlaceIn(const PlacementRule& rule, const Box& box, const HabitatField& habitat)
{
	std::vector<Plant> out;
	for (const auto& candidate : CandidatesIn(rule, box))
	{
		const float h = habitat(candidate.pos);
		if (candidate.p < h)
		{
			out.push_back({
			    .cell = candidate.cell,
			    .pos = candidate.pos,
			    .p = candidate.p,
			    .h = h,
			    .variant = candidate.variant,
			    .rotation = candidate.rotation,
			});
		}
	}
	// the candidates come in the stable order already; kept so whatever the walk above becomes
	std::ranges::sort(out, StableBefore);
	return out;
}

std::vector<placement::Plant> placement::PlaceOnGround(const ground::GroundSources& sources, const habitat::Habitat& habitat,
                                                       const PlacementRule& rule, const Box& box)
{
	return PlaceIn(rule, box, [&sources, &habitat](glm::vec2 point) { return habitat::HabitatAt(sources, habitat, point).h; });
}

float placement::SizeFactor(const SizeRule& rule, float h)
{
	return rule.edge + (rule.full - rule.edge) * std::clamp(h, 0.0f, 1.0f);
}

float placement::ThinPick(float p, float h)
{
	if (!(h > 0.0f))
	{
		return 1.0f;
	}
	// (below 1 for a kept plant, p < h; a rounding up to 1 kept just below it)
	return std::clamp(p / h, 0.0f, std::nextafter(1.0f, 0.0f));
}

uint64_t placement::PlacementHash(std::span<const Plant> plants)
{
	uint64_t hash = 0xCBF29CE484222325ull;
	for (const auto& plant : plants)
	{
		HashBytes(hash, static_cast<uint32_t>(plant.cell.x));
		HashBytes(hash, static_cast<uint32_t>(plant.cell.y));
		HashBytes(hash, std::bit_cast<uint32_t>(plant.pos.x));
		HashBytes(hash, std::bit_cast<uint32_t>(plant.pos.y));
		HashBytes(hash, std::bit_cast<uint32_t>(plant.p));
		HashBytes(hash, std::bit_cast<uint32_t>(plant.h));
		HashBytes(hash, plant.variant);
		HashBytes(hash, std::bit_cast<uint32_t>(plant.rotation));
	}
	return hash;
}
