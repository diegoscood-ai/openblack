/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModGround.h"

#include <cmath>

#include <algorithm>
#include <utility>
#include <vector>

#include <LNDFile.h>
#include <glm/common.hpp>

#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack;

bool mod_ground::CellOf(float x, float z, glm::u16vec2& cell)
{
	// the cell as the game finds a point's (its map coordinates' high words), on the map only
	const auto found = map_coords::CellOf(glm::vec2(x, z));
	if (x < 0.0f || z < 0.0f || found.x >= static_cast<int>(map_coords::k_MapCells) ||
	    found.y >= static_cast<int>(map_coords::k_MapCells))
	{
		return false;
	}
	cell = {static_cast<uint16_t>(found.x), static_cast<uint16_t>(found.y)};
	return true;
}

uint32_t mod_ground::FlagsOf(const lnd::LNDCell& cell)
{
	constexpr uint32_t k_AmbientBits = 0xF;
	uint32_t flags = 0;
	if (cell.properties.hasWater != 0)
	{
		flags |= k_ModSdkGroundWater;
	}
	if (cell.properties.coastLine != 0)
	{
		flags |= k_ModSdkGroundCoast;
	}
	// the cell's ambient type, bits 2 to 5 of its flags
	flags |= ((static_cast<uint32_t>(cell.flags) >> 2) & k_AmbientBits) << k_ModSdkAmbientShift;
	return flags;
}

mod_ground::GroundFamily mod_ground::FamilyOf(uint32_t material)
{
	// the colours as ImGui packs them: alpha, blue, green, red from the high byte down
	constexpr auto k_Colour = [](uint32_t red, uint32_t green, uint32_t blue) {
		constexpr uint32_t k_Alpha = 110;
		return (k_Alpha << 24U) | (blue << 16U) | (green << 8U) | red;
	};
	switch (material)
	{
	case 18: // grass
	case 19: // wet grass
		return {.name = "meadow", .colour = k_Colour(60, 220, 60)};
	case 20: // dry grass
	case 23: // corn
	case 24: // scrub
		return {.name = "dry grass", .colour = k_Colour(200, 200, 60)};
	case 25:
		return {.name = "heather", .colour = k_Colour(170, 80, 200)};
	case 22: // ferns
	case 26: // forest undergrowth
		return {.name = "forest", .colour = k_Colour(20, 120, 40)};
	case 42:
		return {.name = "jungle", .colour = k_Colour(0, 90, 60)};
	case 21:
		return {.name = "reeds", .colour = k_Colour(40, 180, 160)};
	case 3: // river mud
	case 4: // wet earth
	case 5: // earth
	case 6: // hard earth
		return {.name = "earth", .colour = k_Colour(150, 90, 40)};
	case 7: // sand
	case 8: // wet sand
		return {.name = "beach", .colour = k_Colour(250, 220, 120)};
	case 9:  // gravel
	case 10: // wet gravel
	case 11: // small rocks
	case 13: // small loose rocks on solid rock
	case 14: // large rocks
	case 15: // solid rock
	case 16: // wet solid rock
	case 17: // unstable solid rock
		return {.name = "rock", .colour = k_Colour(130, 130, 130)};
	case 27: // snow
	case 28: // pack ice
	case 29: // solid ice
	case 30: // snowy mountain tops
		return {.name = "snow", .colour = k_Colour(245, 245, 255)};
	case 1:  // deep water
	case 2:  // shallow water
	case 12: // small rocks in shallow water
		return {.name = "water", .colour = k_Colour(40, 90, 230)};
	case 31: // pavement
	case 32: // wet pavement
	case 33: // crystal
	case 34: // metal
	case 35: // hollow metal
	case 38: // timber
		return {.name = "built", .colour = k_Colour(150, 180, 210)};
	default:
		return {.name = "other", .colour = k_Colour(255, 0, 255)};
	}
}

uint16_t mod_ground::DrawnEntry(uint16_t altitude, uint8_t noise)
{
	constexpr int k_Last = 255;
	return static_cast<uint16_t>(std::min(((k_Last * static_cast<int>(altitude)) >> 8) + static_cast<int>(noise), k_Last));
}

mod_ground::DrawnMaterials mod_ground::DrawnOf(const lnd::LNDCell& cell, uint16_t materialEntry,
                                               std::span<const lnd::LNDCountry> countries,
                                               std::span<const LandMaterialInfo> materials)
{
	DrawnMaterials drawn;
	if (cell.properties.country >= countries.size())
	{
		return drawn;
	}
	const auto& entry = countries[cell.properties.country].materials.at(std::min<uint16_t>(materialEntry, 255));
	constexpr float k_Whole = 256.0f;
	drawn.firstShare = std::clamp(static_cast<float>(entry.coefficient) / k_Whole, 0.0f, 1.0f);
	if (entry.indices[0] < materials.size())
	{
		drawn.firstIndex = entry.indices[0];
		drawn.first = materials[entry.indices[0]].type;
		drawn.firstColour = materials[entry.indices[0]].colour;
	}
	if (entry.indices[1] < materials.size())
	{
		drawn.secondIndex = entry.indices[1];
		drawn.second = materials[entry.indices[1]].type;
		drawn.secondColour = materials[entry.indices[1]].colour;
	}
	return drawn;
}

bool mod_ground::IsFreshWater(uint32_t flags)
{
	constexpr uint32_t k_StillFreshWater = 2;
	constexpr uint32_t k_RunningWater = 9;
	const auto ambient = (flags >> k_ModSdkAmbientShift) & 0xFU;
	return ambient == k_StillFreshWater || ambient == k_RunningWater;
}

std::array<float, 9> mod_ground::FreshWaterAround(const std::function<uint32_t(int dx, int dz)>& flagsAt, int reach, float far)
{
	return FreshWaterNear([&flagsAt](int dx, int dz) { return IsFreshWater(flagsAt(dx, dz)); }, reach, far);
}

std::array<float, 9> mod_ground::FreshWaterNear(const std::function<bool(int dx, int dz)>& freshAt, int reach, float far)
{
	std::array<float, 9> distances {};
	distances.fill(far);
	if (reach < 0)
	{
		return distances;
	}
	constexpr float k_CellSize = 10.0f;
	// the fresh-water cells within reach of the cell, and of its neighbours a cell farther
	std::vector<std::pair<int, int>> fresh;
	for (int dz = -reach - 1; dz <= reach + 1; ++dz)
	{
		for (int dx = -reach - 1; dx <= reach + 1; ++dx)
		{
			if (freshAt(dx, dz))
			{
				fresh.emplace_back(dx, dz);
			}
		}
	}
	for (int nz = -1; nz <= 1; ++nz)
	{
		for (int nx = -1; nx <= 1; ++nx)
		{
			auto& nearest = distances.at(static_cast<size_t>(((nz + 1) * 3) + nx + 1));
			for (const auto& [x, z] : fresh)
			{
				const int alongX = x - nx;
				const int alongZ = z - nz;
				if (std::abs(alongX) > reach || std::abs(alongZ) > reach)
				{
					continue;
				}
				const float metres = k_CellSize * std::sqrt(static_cast<float>((alongX * alongX) + (alongZ * alongZ)));
				nearest = std::min(nearest, metres);
			}
		}
	}
	return distances;
}

namespace
{
constexpr int k_Boxes = 32;
constexpr float k_BlockSize = 160.0f;

/// The box of a material's small picture a place falls in, its index there: the texture's rows run along x, as the
/// block texture's texel index (x times 256 plus z)
size_t BoxAt(glm::vec2 place)
{
	const auto boxOf = [](float along) {
		const float inBlock = along - (std::floor(along / k_BlockSize) * k_BlockSize);
		return std::clamp(static_cast<int>(inBlock / k_BlockSize * k_Boxes), 0, k_Boxes - 1);
	};
	return static_cast<size_t>((boxOf(place.x) * k_Boxes) + boxOf(place.y));
}
} // namespace

std::vector<bool> mod_ground::FigureBoxesOf(std::span<const uint8_t> small)
{
	constexpr size_t k_Count = static_cast<size_t>(k_Boxes) * k_Boxes;
	if (small.size() < k_Count * 3)
	{
		return {};
	}
	std::vector<float> values(k_Count);
	std::vector<float> saturations(k_Count);
	for (size_t i = 0; i < k_Count; ++i)
	{
		const float r = static_cast<float>(small[i * 3]) / 255.0f;
		const float g = static_cast<float>(small[(i * 3) + 1]) / 255.0f;
		const float b = static_cast<float>(small[(i * 3) + 2]) / 255.0f;
		const float most = std::max({r, g, b});
		values[i] = most;
		saturations[i] = most > 0.0f ? (most - std::min({r, g, b})) / most : 0.0f;
	}
	auto sorted = values;
	std::ranges::nth_element(sorted, sorted.begin() + static_cast<std::ptrdiff_t>(k_Count / 2));
	const float median = sorted[k_Count / 2];
	std::vector<bool> boxes(k_Count, false);
	size_t figure = 0;
	for (size_t i = 0; i < k_Count; ++i)
	{
		if (saturations[i] < 0.3f && values[i] > median + 0.2f)
		{
			boxes[i] = true;
			++figure;
		}
	}
	if (static_cast<float>(figure) < k_FigureBoxShare * static_cast<float>(k_Count))
	{
		return {};
	}
	return boxes;
}

bool mod_ground::OnFigure(const std::vector<bool>& boxes, glm::vec2 place)
{
	const auto at = BoxAt(place);
	return at < boxes.size() && boxes[at];
}

std::optional<glm::vec3> mod_ground::DrawnColourAt(const DrawnMaterials& drawn, std::span<const LandMaterialInfo> materials,
                                                   glm::vec2 place)
{
	if (!drawn.firstIndex.has_value() || !drawn.secondIndex.has_value() || *drawn.firstIndex >= materials.size() ||
	    *drawn.secondIndex >= materials.size())
	{
		return std::nullopt;
	}
	return glm::mix(MaterialColourAt(materials[*drawn.secondIndex].small, place),
	                MaterialColourAt(materials[*drawn.firstIndex].small, place), drawn.firstShare);
}

LandMaterialInfo mod_ground::MaterialInfoOf(const lnd::LNDMaterial& material)
{
	glm::vec3 sum(0.0f);
	for (const auto& texel : material.texels)
	{
		sum += glm::vec3(texel.r, texel.g, texel.b);
	}
	const auto colour = sum / (31.0f * static_cast<float>(material.texels.size()));
	constexpr int k_Small = LandMaterialInfo::k_SmallSize;
	constexpr int k_Box = lnd::LNDMaterial::k_Width / k_Small;
	std::vector<uint8_t> small(static_cast<size_t>(k_Small) * k_Small * 3);
	for (int y = 0; y < k_Small; ++y)
	{
		for (int x = 0; x < k_Small; ++x)
		{
			glm::vec3 box(0.0f);
			for (int dy = 0; dy < k_Box; ++dy)
			{
				for (int dx = 0; dx < k_Box; ++dx)
				{
					const auto& texel = material.texels[static_cast<size_t>(y * k_Box + dy) * lnd::LNDMaterial::k_Width +
					                                    static_cast<size_t>(x * k_Box + dx)];
					box += glm::vec3(texel.r, texel.g, texel.b);
				}
			}
			box *= 255.0f / (31.0f * k_Box * k_Box);
			for (int c = 0; c < 3; ++c)
			{
				small[(static_cast<size_t>(y) * k_Small + x) * 3 + c] = static_cast<uint8_t>(box[c] + 0.5f);
			}
		}
	}
	return {material.type, colour, std::move(small)};
}

glm::vec3 mod_ground::MaterialColourAt(std::span<const uint8_t> small, glm::vec2 place)
{
	if (small.size() < static_cast<size_t>(k_Boxes * k_Boxes * 3))
	{
		return glm::vec3(0.0f);
	}
	const auto at = BoxAt(place) * 3;
	return glm::vec3(small[at], small[at + 1], small[at + 2]) / 255.0f;
}
