/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModGrass.h"

#include <algorithm>
#include <string_view>

#include "Graphics/GrassField.h"

namespace openblack::mod_grass
{
namespace
{
constexpr float k_CentimetresToMetres = 0.01f;
constexpr float k_PerHundredSquareMetres = 0.01f;

/// The file names of a comma separated text, each trimmed of spaces; empty names left out
std::vector<std::string> NamesOf(std::string_view text)
{
	std::vector<std::string> names;
	size_t from = 0;
	while (from <= text.size())
	{
		const auto comma = text.find(',', from);
		auto name = text.substr(from, comma == std::string_view::npos ? std::string_view::npos : comma - from);
		while (!name.empty() && name.front() == ' ')
		{
			name.remove_prefix(1);
		}
		while (!name.empty() && name.back() == ' ')
		{
			name.remove_suffix(1);
		}
		if (!name.empty())
		{
			names.emplace_back(name);
		}
		if (comma == std::string_view::npos)
		{
			break;
		}
		from = comma + 1;
	}
	return names;
}
} // namespace

bool IsGrassEntry(const mod_data::Entry& entry)
{
	return entry.table == k_Table;
}

std::optional<Row> RowOf(std::span<const mod_data::Entry> entries, std::vector<std::string>& errors)
{
	const auto first = std::ranges::find_if(entries, IsGrassEntry);
	if (first == entries.end())
	{
		return std::nullopt;
	}
	Row row {.mod = first->mod, .name = first->row};
	const std::string where = "data.grass." + row.name + " (" + row.mod + ")";
	std::optional<int64_t> least;
	std::optional<int64_t> most;
	std::vector<std::string> otherRows;
	for (const auto& entry : entries)
	{
		if (!IsGrassEntry(entry))
		{
			continue;
		}
		if (entry.mod != row.mod || entry.row != row.name)
		{
			const auto other = entry.mod + ":" + entry.row;
			if (std::ranges::find(otherRows, other) == otherRows.end())
			{
				otherRows.push_back(other);
				errors.push_back("data.grass." + entry.row + " (" + entry.mod +
				                 "): only the first grass row is drawn for now; this one is left out");
			}
			continue;
		}
		if (entry.field == "pictures")
		{
			row.pictures = entry.text.has_value() ? NamesOf(*entry.text) : std::vector<std::string> {};
			if (row.pictures.size() > k_MostPictures)
			{
				errors.push_back(where + ": " + std::to_string(row.pictures.size()) + " pictures, the first " +
				                 std::to_string(k_MostPictures) + " are drawn");
				row.pictures.resize(k_MostPictures);
			}
		}
		else if (entry.field == "height_min" || entry.field == "height_max")
		{
			if (entry.value < k_LeastHeightCm || entry.value > k_MostHeightCm)
			{
				errors.push_back(where + ": " + entry.field + " " + std::to_string(entry.value) + " is not " +
				                 std::to_string(k_LeastHeightCm) + " to " + std::to_string(k_MostHeightCm) +
				                 " centimetres; left as it was");
				continue;
			}
			(entry.field == "height_min" ? least : most) = entry.value;
		}
		else if (entry.field == "density")
		{
			if (entry.value < k_LeastDensity || entry.value > k_MostDensity)
			{
				errors.push_back(where + ": density " + std::to_string(entry.value) + " is not " +
				                 std::to_string(k_LeastDensity) + " to " + std::to_string(k_MostDensity) +
				                 " tufts per 100 square metres; left as it was");
				continue;
			}
			row.density = static_cast<float>(entry.value) * k_PerHundredSquareMetres;
		}
		else
		{
			errors.push_back(where + ": " + entry.field +
			                 " is not a grass field (pictures, height_min, height_max, density); left out");
		}
	}
	if (least.has_value())
	{
		row.leastHeight = static_cast<float>(*least) * k_CentimetresToMetres;
	}
	if (most.has_value())
	{
		row.mostHeight = static_cast<float>(*most) * k_CentimetresToMetres;
	}
	if (row.mostHeight < row.leastHeight)
	{
		errors.push_back(where + ": height_max is below height_min; both taken as height_min");
		row.mostHeight = row.leastHeight;
	}
	if (row.pictures.empty())
	{
		errors.push_back(where + ": no pictures; the grass is left out");
		return std::nullopt;
	}
	return row;
}

float DensityScaleOf(int64_t percent)
{
	return static_cast<float>(std::clamp(percent, k_LeastDensityPercent, k_MostDensityPercent)) /
	       static_cast<float>(k_DefaultDensityPercent);
}

float SizeScaleOf(int64_t percent)
{
	return static_cast<float>(std::clamp(percent, k_LeastSizePercent, k_MostSizePercent)) / 100.0f;
}

float PatchesStrengthOf(int64_t percent)
{
	return static_cast<float>(std::clamp(percent, int64_t {0}, int64_t {100})) / 100.0f;
}

void SetPatches(Grass& grass, float strength)
{
	const auto patches = graphics::grass_field::PatchesOf(strength);
	grass.clumping = patches.clumping;
	grass.leastPatchSize = patches.leastSize;
	grass.pull = patches.pull;
	// it samples the patches' fixed grid, so its callers set the patches only when the setting changes
	grass.patchSizeScale = graphics::grass_field::PatchSizeScale(patches.clumping, patches.leastSize);
}

float DrawDistanceOf(int64_t metres)
{
	return static_cast<float>(std::clamp(metres, k_LeastDrawMetres, k_MostDrawMetres));
}

} // namespace openblack::mod_grass
