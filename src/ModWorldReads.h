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
#include <span>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/LandIslandInterface.h"
#include "ModBiomes.h"
#include "ModGround.h"

/// What serapeum_library.land asks of the land at a point (docs/wiki/sdk/libraries.md#serapeum_libraryland): its biome, slope,
/// altitude, how near fresh water, its drawn colour's measures and how much of a figure painted in a material is there, from
/// the same reads the mods' nature reads (mod_biomes, mod_ground, mod_nature_land). Pure: the land's numbers are given
namespace openblack::mod_world
{

/// What the land gives of a point
struct Inputs
{
	/// the point (x and z in the game's units)
	glm::vec2 point {0.0f};
	/// the land's heights half a metre either side of it, along x then along z
	glm::vec2 heightsAlongX {0.0f};
	glm::vec2 heightsAlongZ {0.0f};
	/// its cell's altitude units (0 to 255) and flags (mod_ground::FlagsOf)
	float altitude {0.0f};
	uint32_t flags {0};
	/// metres from the point to the waterline of the fresh water (mod_nature_land::WaterlineAt)
	float freshWater {1.0e9f};
	/// the cell's two drawn materials, the land's materials (their small pictures) and the two's figure boxes; none for
	/// a cell with no block
	std::optional<mod_ground::DrawnMaterials> drawn;
	std::span<const LandMaterialInfo> materials;
	const std::vector<bool>* firstFigure {nullptr};
	const std::vector<bool>* secondFigure {nullptr};
	/// the land is volcanic (mod_nature_land::VolcanicLandOf): its generic ground is volcanic too
	bool volcanicLand {false};
	/// the words for the land's materials (sdk.define.ground_words: the Serapeum Library's defaults, a mod's, a renamed
	/// texture's), by material index: the biome (mod_biomes::Biome) and the ground (a terrain material type) they stand
	/// for, and the words themselves (indices of k_ModSdkBiomeWords and k_ModSdkGroundWords), -1 for none; empty
	/// without any
	std::span<const int> wordBiomes;
	std::span<const int> wordGrounds;
	std::span<const int> biomeWords;
	std::span<const int> groundWords;
};

/// What serapeum_library.land gives of a point
struct Reading
{
	mod_biomes::Biome biome {mod_biomes::Biome::Generic};
	/// degrees, the steepest way's rise over the metre about the point (mod_nature_land::SlopeDegrees)
	float slope {0.0f};
	float altitude {0.0f};
	float freshWater {1.0e9f};
	uint32_t flags {0};
	/// the colour the land draws there (its two materials mixed by their shares, no light) and what it is like
	glm::vec3 colour {0.0f};
	mod_biomes::Measures measures;
	/// how much of the point's ground is a figure painted in a material's texture, 0 to 1 (each material by its share)
	float figureShare {0.0f};
	/// the ground the words of the material drawn most there name (Inputs::wordGrounds); none, the game's own
	std::optional<uint32_t> ground;
	/// the words themselves of the material drawn most there (Inputs::biomeWords, groundWords); none without
	std::optional<uint32_t> biomeWord;
	std::optional<uint32_t> groundWord;
};

[[nodiscard]] Reading ReadingOf(const Inputs& inputs);

} // namespace openblack::mod_world
