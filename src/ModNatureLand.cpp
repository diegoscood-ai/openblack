/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModNatureLand.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <iterator>
#include <limits>
#include <optional>

#include <LNDFile.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include "3D/LandHeights.h"
#include "3D/LandIslandInterface.h"
#include "ModBiomes.h"
#include "ModGround.h"
#include "ModSdk/ModSdkScripts.h"
#include "ModWater.h"

using namespace openblack;
using namespace openblack::mod_nature_land;

namespace
{
/// A cell's side, metres
constexpr float k_CellSize = 10.0f;
} // namespace

glm::vec3 mod_nature_land::BiomeColour(mod_biomes::Biome biome)
{
	switch (biome)
	{
	case mod_biomes::Biome::Water:
		return {0.15f, 0.30f, 0.45f};
	case mod_biomes::Biome::Snow:
		return {0.88f, 0.89f, 0.92f};
	case mod_biomes::Biome::Mountain:
		return {0.45f, 0.45f, 0.43f};
	case mod_biomes::Biome::Beach:
		return {0.80f, 0.70f, 0.45f};
	case mod_biomes::Biome::Desert:
		return {0.78f, 0.62f, 0.38f};
	case mod_biomes::Biome::Forest:
		return {0.10f, 0.28f, 0.08f};
	case mod_biomes::Biome::Meadow:
		return {0.45f, 0.55f, 0.18f};
	case mod_biomes::Biome::Volcanic:
		return {0.20f, 0.17f, 0.16f};
	case mod_biomes::Biome::Generic:
		break;
	}
	return {0.40f, 0.36f, 0.33f};
}

bool mod_nature_land::GreenGround(glm::vec3 colour)
{
	const float most = std::max({colour.r, colour.g, colour.b});
	const float delta = most - std::min({colour.r, colour.g, colour.b});
	if (most <= 0.0f || delta <= 0.0f || delta / most < 0.5f)
	{
		return false;
	}
	// the hue in degrees, red 0, yellow 60, green 120, cyan 180
	float hue = 0.0f;
	if (most == colour.r)
	{
		hue = 60.0f * std::fmod(((colour.g - colour.b) / delta) + 6.0f, 6.0f);
	}
	else if (most == colour.g)
	{
		hue = 60.0f * (((colour.b - colour.r) / delta) + 2.0f);
	}
	else
	{
		hue = 60.0f * (((colour.r - colour.g) / delta) + 4.0f);
	}
	return hue >= 55.0f && hue <= 180.0f;
}

mod_biomes::Place mod_nature_land::PlaceOf(glm::vec3 colour, float altitude, float slope, float freshWater, uint32_t flags,
                                           std::optional<float> temperature)
{
	return {.colour = colour,
	        .altitude = altitude,
	        .slope = slope,
	        .freshWater = freshWater,
	        .water = (flags & k_ModSdkGroundWater) != 0,
	        .coast = (flags & k_ModSdkGroundCoast) != 0,
	        .ambient = (flags >> k_ModSdkAmbientShift) & 0xFU,
	        .temperature = temperature};
}

float mod_nature_land::DistanceToTriangle(glm::vec2 place, const PrintTriangle& triangle)
{
	const auto cross = [](glm::vec2 u, glm::vec2 v) { return (u.x * v.y) - (u.y * v.x); };
	const glm::vec2 ab = triangle.b - triangle.a;
	const glm::vec2 bc = triangle.c - triangle.b;
	const glm::vec2 ca = triangle.a - triangle.c;
	const float d1 = cross(ab, place - triangle.a);
	const float d2 = cross(bc, place - triangle.b);
	const float d3 = cross(ca, place - triangle.c);
	// inside (on the same side of all three edges, whichever way the triangle turns)
	if ((d1 >= 0.0f && d2 >= 0.0f && d3 >= 0.0f) || (d1 <= 0.0f && d2 <= 0.0f && d3 <= 0.0f))
	{
		return 0.0f;
	}
	// the nearest of its edges, by the squares of the distances, one root taken
	const auto toEdge = [](glm::vec2 p, glm::vec2 from, glm::vec2 to) {
		const glm::vec2 edge = to - from;
		const float length2 = (edge.x * edge.x) + (edge.y * edge.y);
		const float t =
		    length2 > 0.0f ? std::clamp(((p - from).x * edge.x + (p - from).y * edge.y) / length2, 0.0f, 1.0f) : 0.0f;
		const glm::vec2 away = p - (from + (edge * t));
		return (away.x * away.x) + (away.y * away.y);
	};
	return std::sqrt(std::min(
	    {toEdge(place, triangle.a, triangle.b), toEdge(place, triangle.b, triangle.c), toEdge(place, triangle.c, triangle.a)}));
}

float mod_nature_land::SlopeDegrees(glm::vec2 heightsAlongX, glm::vec2 heightsAlongZ)
{
	constexpr float k_Degrees = 57.2957795131f;
	const float alongX = heightsAlongX.y - heightsAlongX.x;
	const float alongZ = heightsAlongZ.y - heightsAlongZ.x;
	return std::atan(std::sqrt((alongX * alongX) + (alongZ * alongZ))) * k_Degrees;
}

mod_nature_land::MaterialWord mod_nature_land::WordsDrawnMost(const mod_ground::DrawnMaterials& drawn,
                                                              std::span<const MaterialWord> words)
{
	const auto& most = drawn.firstShare >= 0.5f ? drawn.firstIndex : drawn.secondIndex;
	return most.has_value() && *most < words.size() ? words[*most] : MaterialWord {};
}

mod_nature_land::RiverBedIndex mod_nature_land::RiverBedIndexOf(std::span<const glm::vec2> corners, float cellSize)
{
	RiverBedIndex index {.cellSize = cellSize};
	for (size_t i = 0; i + 2 < corners.size(); i += 3)
	{
		const PrintTriangle triangle {.a = corners[i], .b = corners[i + 1], .c = corners[i + 2]};
		const auto least = glm::min(glm::min(triangle.a, triangle.b), triangle.c) / cellSize;
		const auto most = glm::max(glm::max(triangle.a, triangle.b), triangle.c) / cellSize;
		const auto number = static_cast<uint32_t>(index.triangles.size());
		index.triangles.push_back(triangle);
		for (int x = std::max(0, static_cast<int>(std::floor(least.x))); x <= std::min(0xFFFF, static_cast<int>(most.x)); ++x)
		{
			for (int z = std::max(0, static_cast<int>(std::floor(least.y))); z <= std::min(0xFFFF, static_cast<int>(most.y));
			     ++z)
			{
				index.cells[(static_cast<uint32_t>(x) << 16U) | static_cast<uint32_t>(z)].push_back(number);
			}
		}
	}
	return index;
}

float mod_nature_land::DistanceToRiverBed(const RiverBedIndex& index, glm::vec2 place, WaterlineSearch* search)
{
	float nearest = k_FarFromFreshWater;
	const int cellX = static_cast<int>(std::floor(place.x / index.cellSize));
	const int cellZ = static_cast<int>(std::floor(place.y / index.cellSize));
	for (int x = cellX - 1; x <= cellX + 1; ++x)
	{
		for (int z = cellZ - 1; z <= cellZ + 1; ++z)
		{
			if (x < 0 || z < 0 || x > 0xFFFF || z > 0xFFFF)
			{
				continue;
			}
			const auto found = index.cells.find((static_cast<uint32_t>(x) << 16U) | static_cast<uint32_t>(z));
			if (found == index.cells.end())
			{
				continue;
			}
			if (search != nullptr)
			{
				search->pieces += static_cast<uint32_t>(found->second.size());
			}
			for (const auto number : found->second)
			{
				nearest = std::min(nearest, DistanceToTriangle(place, index.triangles[number]));
			}
		}
	}
	return nearest;
}

namespace
{
/// The metres from a place to a line from one end to the other (a point, both ends the same)
float DistanceToLine(glm::vec2 place, glm::vec2 from, glm::vec2 to)
{
	const glm::vec2 along = to - from;
	const float length = glm::dot(along, along);
	const float t = length > 0.0f ? std::clamp(glm::dot(place - from, along) / length, 0.0f, 1.0f) : 0.0f;
	return glm::length(place - (from + (along * t)));
}
} // namespace

mod_nature_land::ShoreIndex mod_nature_land::ShoreIndexOf(const std::function<std::optional<float>(int x, int z)>& drawnHeight,
                                                          const std::vector<bool>& fresh, int side, float cellSize)
{
	ShoreIndex index {.cellSize = cellSize, .side = std::max(side, 0)};
	index.blocksASide = (index.side + k_ShoreBlockCells - 1) / k_ShoreBlockCells;
	index.blocks.assign(static_cast<size_t>(index.blocksASide) * static_cast<size_t>(index.blocksASide), false);
	if (index.side == 0 || fresh.size() < static_cast<size_t>(index.side) * static_cast<size_t>(index.side))
	{
		return index;
	}
	// a corner: its height as drawn, whether it is fresh water's (drawn at the water and its cell fresh) and whether it
	// is dry (drawn above the water); one of the sea's, or off the land, is neither
	struct Corner
	{
		float height {0.0f};
		bool water {false};
		bool dry {false};
	};
	const auto cornerAt = [&](int x, int z) {
		const auto height = drawnHeight(x, z);
		if (!height.has_value())
		{
			return Corner {};
		}
		if (*height > k_SeaLevelFoot)
		{
			return Corner {.height = *height, .dry = true};
		}
		const bool inside = x >= 0 && z >= 0 && x < index.side && z < index.side;
		const auto at =
		    (static_cast<size_t>(std::max(x, 0)) * static_cast<size_t>(index.side)) + static_cast<size_t>(std::max(z, 0));
		return Corner {.height = *height, .water = inside && fresh[at]};
	};
	std::vector<Corner> row(static_cast<size_t>(index.side) + 1);
	std::vector<Corner> next(static_cast<size_t>(index.side) + 1);
	for (int z = 0; z <= index.side; ++z)
	{
		row[static_cast<size_t>(z)] = cornerAt(0, z);
	}
	for (int x = 0; x < index.side; ++x)
	{
		for (int z = 0; z <= index.side; ++z)
		{
			next[static_cast<size_t>(z)] = cornerAt(x + 1, z);
		}
		for (int z = 0; z < index.side; ++z)
		{
			// the square's corners in turn round it, and its edges from each to the next
			const std::array<Corner, 4> corners {row[static_cast<size_t>(z)], next[static_cast<size_t>(z)],
			                                     next[static_cast<size_t>(z) + 1], row[static_cast<size_t>(z) + 1]};
			if (std::ranges::none_of(corners, [](const Corner& corner) { return corner.water; }))
			{
				continue;
			}
			const glm::vec2 origin(static_cast<float>(x) * cellSize, static_cast<float>(z) * cellSize);
			constexpr std::array<glm::vec2, 4> k_Places {{{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}}};
			std::array<std::optional<glm::vec2>, 4> crossings;
			for (size_t e = 0; e < 4; ++e)
			{
				const auto& a = corners.at(e);
				const auto& b = corners.at((e + 1) % 4);
				if (!((a.water && b.dry) || (a.dry && b.water)))
				{
					continue;
				}
				const float t = (k_SeaLevelFoot - a.height) / (b.height - a.height);
				crossings.at(e) = origin + (glm::mix(k_Places.at(e), k_Places.at((e + 1) % 4), t) * cellSize);
			}
			const auto count =
			    static_cast<size_t>(std::ranges::count_if(crossings, [](const auto& c) { return c.has_value(); }));
			if (count == 0)
			{
				continue;
			}
			const auto first = static_cast<uint32_t>(index.ends.size() / 2);
			const auto piece = [&index](glm::vec2 from, glm::vec2 to) {
				index.ends.push_back(from);
				index.ends.push_back(to);
			};
			if (count == 2)
			{
				std::optional<glm::vec2> from;
				for (const auto& crossing : crossings)
				{
					if (crossing.has_value())
					{
						if (from.has_value())
						{
							piece(*from, *crossing);
						}
						from = crossing;
					}
				}
			}
			else if (count == 4)
			{
				// two opposite corners the water's: each dry corner's two edges joined when the four corners' mean is
				// the water's (the water joined through the middle), else each water corner's
				const float mean = (corners[0].height + corners[1].height + corners[2].height + corners[3].height) * 0.25f;
				const bool waterJoined = mean <= k_SeaLevelFoot;
				for (size_t c = 0; c < 4; ++c)
				{
					if (corners.at(c).water != waterJoined)
					{
						// the corner's edges: the one before it and its own
						piece(*crossings.at((c + 3) % 4), *crossings.at(c));
					}
				}
			}
			else
			{
				for (const auto& crossing : crossings)
				{
					if (crossing.has_value())
					{
						piece(*crossing, *crossing);
					}
				}
			}
			const auto pieces = static_cast<uint32_t>(index.ends.size() / 2) - first;
			index.cells[(static_cast<uint32_t>(x) << 16U) | static_cast<uint32_t>(z)] = {first, pieces};
			index.blocks[(static_cast<size_t>(x / k_ShoreBlockCells) * static_cast<size_t>(index.blocksASide)) +
			             static_cast<size_t>(z / k_ShoreBlockCells)] = true;
		}
		std::swap(row, next);
	}
	return index;
}

float mod_nature_land::DistanceToShore(const ShoreIndex& index, glm::vec2 place, float reach, WaterlineSearch* search)
{
	float nearest = k_FarFromFreshWater;
	if (index.side == 0 || !(index.cellSize > 0.0f))
	{
		return nearest;
	}
	const float most = std::max(reach, 0.0f);
	const auto cellOf = [&index](float metres) {
		return std::clamp(static_cast<int>(std::floor(metres / index.cellSize)), 0, index.side - 1);
	};
	const int x0 = cellOf(place.x - most);
	const int x1 = cellOf(place.x + most);
	const int z0 = cellOf(place.y - most);
	const int z1 = cellOf(place.y + most);
	for (int x = x0; x <= x1; ++x)
	{
		for (int z = z0; z <= z1; ++z)
		{
			if (!index.blocks[(static_cast<size_t>(x / k_ShoreBlockCells) * static_cast<size_t>(index.blocksASide)) +
			                  static_cast<size_t>(z / k_ShoreBlockCells)])
			{
				// (the rest of the block's row along z holds none either)
				z = std::min(z1, ((z / k_ShoreBlockCells) + 1) * k_ShoreBlockCells - 1);
				continue;
			}
			if (search != nullptr)
			{
				++search->squares;
			}
			const auto found = index.cells.find((static_cast<uint32_t>(x) << 16U) | static_cast<uint32_t>(z));
			if (found == index.cells.end())
			{
				continue;
			}
			const auto [first, count] = found->second;
			if (search != nullptr)
			{
				search->pieces += count;
			}
			for (uint32_t i = first; i < first + count; ++i)
			{
				nearest = std::min(nearest, DistanceToLine(place, index.ends[2 * i], index.ends[(2 * i) + 1]));
			}
		}
	}
	return nearest;
}

float mod_nature_land::WaterlineAt(const ShoreIndex& shore, const RiverBedIndex& beds, glm::vec2 place, float reach,
                                   WaterlineSearch* search)
{
	const float toShore = DistanceToShore(shore, place, reach, search);
	return std::min(toShore, DistanceToRiverBed(beds, place, search));
}

float mod_nature_land::WaterlineAt(const std::shared_ptr<const ShoreIndex>& shore,
                                   const std::shared_ptr<const RiverBedIndex>& beds, glm::vec2 place, float reach,
                                   WaterlineSearch* search)
{
	const float toShore = shore != nullptr ? DistanceToShore(*shore, place, reach, search) : k_FarFromFreshWater;
	return std::min(toShore, beds != nullptr ? DistanceToRiverBed(*beds, place, search) : k_FarFromFreshWater);
}

bool mod_nature_land::VolcanicLandOf(const LandReads& land)
{
	const auto side = static_cast<uint16_t>(std::clamp(land.side, 0, 0xFFFF));
	constexpr uint16_t k_Every = 4;
	uint32_t volcanic = 0;
	uint32_t counted = 0;
	for (uint16_t x = 0; x < side; x += k_Every)
	{
		for (uint16_t z = 0; z < side; z += k_Every)
		{
			const auto* cell = land.cell({x, z});
			if (cell == nullptr)
			{
				continue;
			}
			const auto altitude = std::min<uint16_t>(land.altitude(*cell), 255);
			if (altitude <= land_heights::k_SeaLevelAltitude || (mod_ground::FlagsOf(*cell) & k_ModSdkGroundWater) != 0)
			{
				continue;
			}
			const auto drawn = mod_ground::DrawnOf(
			    *cell, mod_ground::DrawnEntry(land.altitude(*cell), land.noise ? land.noise({x, z}) : uint8_t {0}),
			    land.countries, land.materials);
			const glm::vec2 middle((static_cast<float>(x) + 0.5f) * k_CellSize, (static_cast<float>(z) + 0.5f) * k_CellSize);
			if (const auto colour = mod_ground::DrawnColourAt(drawn, land.materials, middle); colour.has_value())
			{
				++counted;
				volcanic += mod_biomes::IsVolcanic(*colour) ? 1U : 0U;
			}
		}
	}
	return mod_biomes::IsVolcanicLand(volcanic, counted);
}

std::vector<bool> mod_nature_land::SeaNearMapOf(const LandReads& land)
{
	const int side = std::max(land.side, 0);
	constexpr int k_Reach = static_cast<int>(mod_biomes::k_SeaShoreDistance / 10.0f);
	std::vector<bool> sea(static_cast<size_t>(side) * side, false);
	for (int x = 0; x < side; ++x)
	{
		for (int z = 0; z < side; ++z)
		{
			const glm::u16vec2 at(static_cast<uint16_t>(x), static_cast<uint16_t>(z));
			const auto* landCell = land.cell(at);
			if (landCell == nullptr)
			{
				sea[(static_cast<size_t>(x) * side) + z] = true;
				continue;
			}
			const bool fresh = land.freshWater && land.freshWater(at);
			sea[(static_cast<size_t>(x) * side) + z] = !fresh && land.altitude(*landCell) <= land_heights::k_SeaLevelAltitude;
		}
	}
	// spread k_Reach cells along z, then along x
	const auto spread = [side](const std::vector<bool>& from, bool alongZ) {
		std::vector<bool> to(from.size(), false);
		for (int x = 0; x < side; ++x)
		{
			for (int z = 0; z < side; ++z)
			{
				for (int d = -k_Reach; d <= k_Reach; ++d)
				{
					const int ox = alongZ ? x : x + d;
					const int oz = alongZ ? z + d : z;
					if (ox >= 0 && oz >= 0 && ox < side && oz < side && from[(static_cast<size_t>(ox) * side) + oz])
					{
						to[(static_cast<size_t>(x) * side) + z] = true;
						break;
					}
				}
			}
		}
		return to;
	};
	return spread(spread(sea, true), false);
}

bool mod_nature_land::MapAt(const std::vector<bool>& map, int side, int x, int z)
{
	if (x < 0 || z < 0 || x >= side || z >= side)
	{
		return false;
	}
	const auto index = (static_cast<size_t>(x) * static_cast<size_t>(side)) + static_cast<size_t>(z);
	return index < map.size() && map[index];
}

std::optional<float> mod_nature_land::DrawnCornerHeight(const LandReads& land, int x, int z)
{
	if (x < 0 || z < 0 || x > 0xFFFF || z > 0xFFFF || !land.cell || !land.altitude)
	{
		return std::nullopt;
	}
	const auto* landCell = land.cell(glm::u16vec2(static_cast<uint16_t>(x), static_cast<uint16_t>(z)));
	if (landCell == nullptr)
	{
		return std::nullopt;
	}
	const auto altitude = static_cast<int64_t>(land.altitude(*landCell));
	return altitude > land_heights::k_SeaLevelAltitude ? static_cast<float>(altitude) * land_heights::k_HeightUnit : 0.0f;
}

mod_nature_land::LandMaps mod_nature_land::LandMapsOf(const LandReads& land, const mod_water::Rules& rules,
                                                      std::span<const glm::vec2> riverBeds, std::span<const glm::vec2> channels)
{
	LandMaps maps {.side = land.side};
	maps.fresh = FreshWaterMapOf(land, rules, riverBeds);
	maps.shore = std::make_shared<const ShoreIndex>(
	    ShoreIndexOf([&land](int x, int z) { return DrawnCornerHeight(land, x, z); }, maps.fresh, land.side, k_CellSize));
	maps.bedIndex = std::make_shared<const RiverBedIndex>(RiverBedIndexOf(channels));
	// (its own fresh water and sea's nearness read by the later passes)
	auto reads = land;
	const auto side = static_cast<size_t>(std::max(land.side, 0));
	reads.freshWater = [&maps, side](glm::u16vec2 at) {
		const auto index = (static_cast<size_t>(at.x) * side) + at.y;
		return index < maps.fresh.size() && maps.fresh[index];
	};
	maps.seaNear = SeaNearMapOf(reads);
	reads.seaNear = [&maps, side](glm::u16vec2 at) {
		const auto index = (static_cast<size_t>(at.x) * side) + at.y;
		return index < maps.seaNear.size() && maps.seaNear[index];
	};
	maps.volcanicLand = VolcanicLandOf(land);
	return maps;
}

std::vector<bool> mod_nature_land::FreshWaterMapOf(const LandReads& land, const mod_water::Rules& rules,
                                                   std::span<const glm::vec2> riverBeds)
{
	const int side = std::max(land.side, 0);
	std::vector<mod_water::Cell> cells(static_cast<size_t>(side) * side);
	for (int x = 0; x < side; ++x)
	{
		for (int z = 0; z < side; ++z)
		{
			const auto* landCell = land.cell(glm::u16vec2(static_cast<uint16_t>(x), static_cast<uint16_t>(z)));
			if (landCell == nullptr)
			{
				continue;
			}
			const auto flags = mod_ground::FlagsOf(*landCell);
			cells.at((static_cast<size_t>(x) * side) + static_cast<size_t>(z)) = {
			    .onLand = true,
			    .low = (flags & k_ModSdkGroundWater) != 0 || land.altitude(*landCell) <= land_heights::k_SeaLevelAltitude,
			    .freshAmbient = mod_ground::IsFreshWater(flags)};
		}
	}
	mod_water::MarkRiverBeds(cells, side, riverBeds, 10.0f);
	return mod_water::FreshWaterOf(cells, side, rules);
}
