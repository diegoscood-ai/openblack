/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LandDetail.h"

#include <cmath>

#include <algorithm>
#include <bit>

#include "3D/CoastAlpha.h"

using namespace openblack;

std::vector<land_detail::Share> land_detail::TexelShares(std::span<const lnd::LNDCountry> countries,
                                                         const std::array<uint16_t, 4>& altitudes,
                                                         const std::array<uint8_t, 4>& cornerCountries, uint8_t noise, int i,
                                                         int j)
{
	if (countries.empty() || i < 0 || j < 0 || i >= coast::k_TexelsPerCell || j >= coast::k_TexelsPerCell)
	{
		return {};
	}
	const auto& weights = coast::GetConeWeights().at(static_cast<size_t>(i * coast::k_TexelsPerCell + j));
	int32_t h = 0;
	for (size_t k = 0; k < altitudes.size(); ++k)
	{
		h += static_cast<int32_t>(weights.at(k)) * altitudes.at(k);
	}
	if (h < 0x100)
	{
		return {};
	}
	const auto level = static_cast<size_t>(std::min((h >> 8) + static_cast<int32_t>(noise), 255));
	std::vector<Share> shares;
	const auto add = [&shares](uint32_t material, uint32_t weight) {
		if (weight == 0)
		{
			return;
		}
		if (const auto found = std::ranges::find(shares, material, &Share::material); found != shares.end())
		{
			found->weight += weight;
			return;
		}
		shares.push_back({.material = material, .weight = weight});
	};
	for (size_t k = 0; k < cornerCountries.size(); ++k)
	{
		const auto& country = countries[std::min<size_t>(cornerCountries.at(k), countries.size() - 1)];
		const auto& entry = country.materials.at(level);
		const uint32_t w = weights.at(k);
		if (entry.indices[0] == entry.indices[1])
		{
			add(entry.indices[0], w * 256u);
			continue;
		}
		const uint32_t first = std::min<uint32_t>(entry.coefficient, 256u);
		add(entry.indices[0], w * first);
		add(entry.indices[1], w * (256u - first));
	}
	std::ranges::sort(shares, [](const Share& a, const Share& b) {
		return a.weight != b.weight ? a.weight > b.weight : a.material < b.material;
	});
	return shares;
}

glm::vec3 land_detail::DetailColour(const glm::vec3& block, std::span<const Sample> samples)
{
	if (samples.empty())
	{
		return block;
	}
	glm::vec3 high {0.0f};
	glm::vec3 low {0.0f};
	for (const auto& sample : samples)
	{
		high += sample.weight * sample.high;
		low += sample.weight * sample.low;
	}
	const float lowSum = std::max(low.x + low.y + low.z, 3.0f * k_RatioFloor);
	const float k = (block.x + block.y + block.z) / lowSum;
	return glm::clamp(block + ((high - low) * k), glm::vec3(0.0f), glm::vec3(1.0f));
}

std::expected<uint32_t, std::string> land_detail::SideOf(uint32_t width, uint32_t height, uint32_t cap)
{
	const auto size = std::to_string(width) + " x " + std::to_string(height);
	if (width != height)
	{
		return std::unexpected("it is " + size + ", not square");
	}
	if (!std::has_single_bit(width))
	{
		return std::unexpected("it is " + size + ": its side is not a power of two (64 to 4096)");
	}
	if (width < k_LeastSide || width > k_MostSide)
	{
		return std::unexpected("it is " + size + ": its side is 64 to 4096");
	}
	uint32_t side = width;
	while (cap > 0 && side > cap && side > k_LeastSide)
	{
		side /= 2;
	}
	return side;
}

std::vector<uint8_t> land_detail::CountryTable(std::span<const lnd::LNDCountry> countries)
{
	std::vector<uint8_t> table;
	table.reserve(countries.size() * 256 * 4);
	for (const auto& country : countries)
	{
		for (const auto& entry : country.materials)
		{
			const auto coefficient = std::min<uint32_t>(entry.coefficient, 256u);
			table.push_back(static_cast<uint8_t>(std::min<uint32_t>(entry.indices[0], 255u)));
			table.push_back(static_cast<uint8_t>(std::min<uint32_t>(entry.indices[1], 255u)));
			table.push_back(static_cast<uint8_t>(coefficient & 0xFFu));
			table.push_back(static_cast<uint8_t>(coefficient >> 8u));
		}
	}
	return table;
}

std::vector<uint8_t> land_detail::ConeTable()
{
	std::vector<uint8_t> table;
	table.reserve(coast::GetConeWeights().size() * 4);
	for (const auto& four : coast::GetConeWeights())
	{
		table.insert(table.end(), four.begin(), four.end());
	}
	return table;
}

std::array<uint8_t, 4> land_detail::CellTexel(const lnd::LNDCell& cell, uint8_t altitudeBits)
{
	const auto altitude = cell.Altitude(altitudeBits);
	return {static_cast<uint8_t>(altitude & 0xFFu), static_cast<uint8_t>(altitude >> 8u), cell.properties.country,
	        static_cast<uint8_t>((cell.flags & lnd::LNDCell::k_FullWaterFlag) != 0 ? 255 : 0)};
}

std::vector<uint8_t> land_detail::LinearResize(std::span<const uint8_t> rgba, uint32_t width, uint32_t height, uint32_t side)
{
	std::vector<uint8_t> resized(static_cast<size_t>(side) * side * 4);
	if (width == 0 || height == 0 || rgba.size() < static_cast<size_t>(width) * height * 4)
	{
		return resized;
	}
	const auto at = [&](uint32_t x, uint32_t y, size_t c) {
		return static_cast<float>(rgba[(static_cast<size_t>(y) * width + x) * 4 + c]);
	};
	for (uint32_t y = 0; y < side; ++y)
	{
		const float fy =
		    std::clamp(((static_cast<float>(y) + 0.5f) * static_cast<float>(height) / static_cast<float>(side)) - 0.5f, 0.0f,
		               static_cast<float>(height - 1));
		const auto y0 = static_cast<uint32_t>(fy);
		const uint32_t y1 = std::min(y0 + 1, height - 1);
		const float ty = fy - static_cast<float>(y0);
		for (uint32_t x = 0; x < side; ++x)
		{
			const float fx =
			    std::clamp(((static_cast<float>(x) + 0.5f) * static_cast<float>(width) / static_cast<float>(side)) - 0.5f, 0.0f,
			               static_cast<float>(width - 1));
			const auto x0 = static_cast<uint32_t>(fx);
			const uint32_t x1 = std::min(x0 + 1, width - 1);
			const float tx = fx - static_cast<float>(x0);
			for (size_t c = 0; c < 4; ++c)
			{
				const float top = (at(x0, y0, c) * (1.0f - tx)) + (at(x1, y0, c) * tx);
				const float bottom = (at(x0, y1, c) * (1.0f - tx)) + (at(x1, y1, c) * tx);
				resized[(static_cast<size_t>(y) * side + x) * 4 + c] =
				    static_cast<uint8_t>(std::lround((top * (1.0f - ty)) + (bottom * ty)));
			}
		}
	}
	return resized;
}
