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
#include <cstdlib>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <memory>
#include <random>
#include <vector>

#include <LNDFile.h>

#include "ModNatureGround.h"

// Synthetic lands for the mods' nature's tests (habitat, placement): the land's cells by a function of their place on
// the whole grid, its countries, its noise map, as mod_nature::ground reads them
namespace openblack::test::synthetic_ground
{

inline constexpr int k_Side = 17;
inline constexpr size_t k_BlockCells = static_cast<size_t>(k_Side) * k_Side;

inline lnd::LNDCell Cell(uint8_t altitude, uint8_t country = 0, bool split = false)
{
	lnd::LNDCell cell {};
	cell.altitude = altitude;
	cell.properties.country = country;
	cell.properties.split = split ? 1 : 0;
	return cell;
}

/// A country that draws every altitude with the same pair of materials
inline lnd::LNDCountry Uniform(uint32_t first, uint32_t second, uint32_t coefficient)
{
	lnd::LNDCountry country {};
	for (auto& entry : country.materials)
	{
		entry.indices = {first, second};
		entry.coefficient = coefficient;
	}
	return country;
}

struct Land
{
	std::vector<std::vector<lnd::LNDCell>> blocks;
	std::vector<const lnd::LNDCell*> pointers;
	uint16_t blocksPerSide {0};
	std::vector<lnd::LNDCountry> countries;
	std::vector<uint8_t> noise = std::vector<uint8_t>(256 * 256, 0);
	std::vector<mod_nature::ground::MaterialClass> classes;
	mod_nature::ground::Warp warp;

	[[nodiscard]] mod_nature::ground::GroundSources Sources() const
	{
		return {
		    .blocks = pointers,
		    .blocksPerSide = blocksPerSide,
		    .countries = countries,
		    .noise = noise,
		    .altitudeBits = 8,
		    .classes = classes,
		    .warp = warp,
		};
	}
};

/// blocksPerSide x blocksPerSide blocks whose cell at (x, z) of the whole grid is cellAt(x, z), each block keeping the
/// next blocks' first row and column as a land file does
inline std::unique_ptr<Land> MakeLand(uint16_t blocksPerSide, const std::function<lnd::LNDCell(int, int)>& cellAt)
{
	auto land = std::make_unique<Land>();
	land->blocksPerSide = blocksPerSide;
	for (int bx = 0; bx < blocksPerSide; ++bx)
	{
		for (int bz = 0; bz < blocksPerSide; ++bz)
		{
			auto& cells = land->blocks.emplace_back(k_BlockCells);
			for (int x = 0; x < k_Side; ++x)
			{
				for (int z = 0; z < k_Side; ++z)
				{
					cells[static_cast<size_t>(x) * k_Side + static_cast<size_t>(z)] = cellAt(bx * 16 + x, bz * 16 + z);
				}
			}
		}
	}
	// [x * blocksPerSide + z], the order they were made in
	for (const auto& cells : land->blocks)
	{
		land->pointers.push_back(cells.data());
	}
	return land;
}

inline uint32_t Hash(int x, int z, uint32_t salt)
{
	auto h = static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(z) * 19349663u ^ salt * 83492791u;
	h ^= h >> 13u;
	h *= 0x5BD1E995u;
	h ^= h >> 15u;
	return h;
}

/// A varied land: altitudes 50 to 69 (33.5 to 46.2 m, all above the sea and the coast fade), four countries of random
/// pairs of ten materials (0 to 9), split bits and the noise at random
inline std::unique_ptr<Land> VariedLand(uint32_t salt, uint16_t blocksPerSide = 2)
{
	auto land = MakeLand(blocksPerSide, [salt](int x, int z) {
		const auto h = Hash(x, z, salt);
		return Cell(static_cast<uint8_t>(50 + h % 20), static_cast<uint8_t>((h >> 8) % 4), ((h >> 12) & 1u) != 0);
	});
	std::mt19937 random(salt);
	std::uniform_int_distribution<uint32_t> material(0, 9);
	std::uniform_int_distribution<uint32_t> coefficient(0, 256);
	std::uniform_int_distribution<int> byte(0, 255);
	for (int c = 0; c < 4; ++c)
	{
		auto& country = land->countries.emplace_back();
		for (auto& entry : country.materials)
		{
			entry.indices = {material(random), material(random)};
			entry.coefficient = coefficient(random);
		}
	}
	std::ranges::generate(land->noise, [&] { return static_cast<uint8_t>(byte(random)); });
	return land;
}

/// Land1.lnd of the game data (OPENBLACK_LAND1_LND, or OPENBLACK_GAME_PATH's Data/Landscape), empty without either
inline std::filesystem::path Land1Path()
{
	if (const char* env = std::getenv("OPENBLACK_LAND1_LND"))
	{
		return env;
	}
	if (const char* game = std::getenv("OPENBLACK_GAME_PATH"); game != nullptr && *game != '\0')
	{
		return std::filesystem::path(game) / "Data" / "Landscape" / "Land1.lnd";
	}
	return {};
}

} // namespace openblack::test::synthetic_ground
