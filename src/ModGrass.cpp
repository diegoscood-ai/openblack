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
#include <array>
#include <string>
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

namespace
{
/// A like's field: its value, its end and the share (percent) or the unit its number is in
struct LikeField
{
	std::string_view name;
	mod_habitat::Range mod_habitat::Likes::*range;
	float scale;
	int64_t least;
	int64_t most;
};
constexpr std::array<LikeField, 5> k_LikeFields {{
    {"fresh", &mod_habitat::Likes::fresh, 1.0f, 0, 64},
    {"sea", &mod_habitat::Likes::sea, 1.0f, 0, 64},
    {"sand", &mod_habitat::Likes::sand, 0.01f, 0, 100},
    {"slope", &mod_habitat::Likes::slope, 1.0f, 0, 90},
    {"fertility", &mod_habitat::Likes::fertility, 0.01f, 0, 100},
}};

/// One row's fields from the entries, `liked` set when any of its likes is
Row ReadRow(std::span<const mod_data::Entry> entries, const std::string& mod, const std::string& name,
            std::vector<std::string>& errors)
{
	Row row {.mod = mod, .name = name};
	const std::string where = "data.grass." + row.name + " (" + row.mod + ")";
	std::optional<int64_t> least;
	std::optional<int64_t> most;
	for (const auto& entry : entries)
	{
		if (!IsGrassEntry(entry) || entry.mod != mod || entry.row != name)
		{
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
			continue;
		}
		if (entry.field == "height_min" || entry.field == "height_max")
		{
			if (entry.value < k_LeastHeightCm || entry.value > k_MostHeightCm)
			{
				errors.push_back(where + ": " + entry.field + " " + std::to_string(entry.value) + " is not " +
				                 std::to_string(k_LeastHeightCm) + " to " + std::to_string(k_MostHeightCm) +
				                 " centimetres; left as it was");
				continue;
			}
			(entry.field == "height_min" ? least : most) = entry.value;
			continue;
		}
		if (entry.field == "over" || entry.field == "on_sand")
		{
			if (entry.value != 0 && entry.value != 1)
			{
				errors.push_back(where + ": " + entry.field + " " + std::to_string(entry.value) + " is not 0 or 1; left out");
				continue;
			}
			(entry.field == "over" ? row.over : row.onSand) = entry.value == 1;
			continue;
		}
		if (entry.field == "density")
		{
			if (entry.value < k_LeastDensity || entry.value > k_MostDensity)
			{
				errors.push_back(where + ": density " + std::to_string(entry.value) + " is not " +
				                 std::to_string(k_LeastDensity) + " to " + std::to_string(k_MostDensity) +
				                 " tufts per 100 square metres; left as it was");
				continue;
			}
			row.density = static_cast<float>(entry.value) * k_PerHundredSquareMetres;
			continue;
		}
		// a like: <value>_min or <value>_max
		const auto like = std::ranges::find_if(k_LikeFields, [&entry](const LikeField& field) {
			return entry.field == std::string(field.name) + "_min" || entry.field == std::string(field.name) + "_max";
		});
		if (like != k_LikeFields.end())
		{
			if (entry.value < like->least || entry.value > like->most)
			{
				errors.push_back(where + ": " + entry.field + " " + std::to_string(entry.value) + " is not " +
				                 std::to_string(like->least) + " to " + std::to_string(like->most) + "; left out");
				continue;
			}
			auto& range = row.likes.*(like->range);
			(entry.field.ends_with("_min") ? range.least : range.most) = static_cast<float>(entry.value) * like->scale;
			continue;
		}
		errors.push_back(where + ": " + entry.field +
		                 " is not a grass field (pictures, height_min, height_max, density, over, on_sand, and fresh, sea, "
		                 "sand, slope or fertility with _min or _max); left out");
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
	return row;
}
} // namespace

std::optional<Rows> RowsOf(std::span<const mod_data::Entry> entries, std::vector<std::string>& errors)
{
	const auto first = std::ranges::find_if(entries, IsGrassEntry);
	if (first == entries.end())
	{
		return std::nullopt;
	}
	// one mod's rows, in the order their first fields were set; another mod's are left out
	const std::string mod = first->mod;
	std::vector<std::string> names;
	std::vector<std::string> others;
	for (const auto& entry : entries)
	{
		if (!IsGrassEntry(entry))
		{
			continue;
		}
		if (entry.mod != mod)
		{
			const auto other = entry.mod + ":" + entry.row;
			if (std::ranges::find(others, other) == others.end())
			{
				others.push_back(other);
				errors.push_back("data.grass." + entry.row + " (" + entry.mod + "): only one mod's grass is drawn (" + mod +
				                 "'s); this one is left out");
			}
			continue;
		}
		if (std::ranges::find(names, entry.row) == names.end())
		{
			names.push_back(entry.row);
		}
	}
	std::optional<Row> catchAll;
	std::vector<Row> liked;
	std::vector<Row> over;
	for (const auto& name : names)
	{
		auto row = ReadRow(entries, mod, name, errors);
		const std::string where = "data.grass." + row.name + " (" + row.mod + ")";
		if (row.pictures.empty())
		{
			errors.push_back(where + ": no pictures; the row is left out");
			continue;
		}
		if (row.onSand && !row.over)
		{
			errors.push_back(where + ": on_sand is an over row's; left out");
			row.onSand = false;
		}
		// an over row, with likes or without: its own draw
		if (row.over)
		{
			if (over.size() >= k_MostOverRows)
			{
				errors.push_back(where + ": more than " + std::to_string(k_MostOverRows) + " over rows; left out");
				continue;
			}
			over.push_back(std::move(row));
			continue;
		}
		if (!row.likes.Any())
		{
			if (catchAll.has_value())
			{
				errors.push_back(where + ": a second row with no likes; only one catch-all is drawn (" + catchAll->name +
				                 "), this one is left out");
				continue;
			}
			catchAll = std::move(row);
			continue;
		}
		if (liked.size() >= mod_habitat::k_MostLikedRows)
		{
			errors.push_back(where + ": more than " + std::to_string(mod_habitat::k_MostLikedRows) +
			                 " rows with likes; left out");
			continue;
		}
		liked.push_back(std::move(row));
	}
	if (!catchAll.has_value())
	{
		if (liked.empty())
		{
			return std::nullopt;
		}
		errors.push_back("data.grass." + liked.front().name + " (" + mod +
		                 "): no row without likes, so this first one is the catch-all and its likes are dropped");
		catchAll = std::move(liked.front());
		catchAll->likes = {};
		liked.erase(liked.begin());
	}
	return Rows {.catchAll = std::move(*catchAll), .liked = std::move(liked), .over = std::move(over)};
}

std::optional<uint16_t> ClassHeightOf(uint32_t height)
{
	const auto found = std::ranges::find_if(k_ClassHeights, [height](uint16_t one) { return height <= one; });
	return found != k_ClassHeights.end() ? std::optional<uint16_t>(*found) : std::nullopt;
}

std::string ArrayNameOf(size_t array)
{
	return array == 0 ? std::string(k_ArrayName) : std::string(k_ArrayName) + ":" + std::to_string(array);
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
